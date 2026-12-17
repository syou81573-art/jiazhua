#include "gw_port.h"
#include "gw_board_config.h"
#include "gw_board_io.h"
#include "gw_sensor_drivers.h"
#include "gw_core.h"
#if GW_HEARTBEAT_ONLY
#include "gw_heartbeat.h"
#define GW_STOP_VERSION GW_HEARTBEAT_VERSION
#else
#define GW_STOP_VERSION GW_VERSION
#endif
#include "gw_hemm.h"
#include "gw_os_freertos.h"
#include "gw_imu_startup.h"
#include "ft_stream.h"
#include "gw_spi_dma.h"
#include "gw_uart_dma.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_spi_drv.h"
#include "hpm_uart_drv.h"
#include "hpm_mcan_drv.h"
#include "hpm_rng_drv.h"
#include "hpm_wdg_drv.h"
#include "hpm_gptmr_drv.h"
#include "hpm_interrupt.h"
#include <string.h>

#define TACTILE_CS_MASK ((7u << 17) | (7u << 22))
#define CAN_IRQS (MCAN_INT_RXFIFO0_NEW_MSG | MCAN_INT_RXFIFO0_MSG_LOST | MCAN_INT_TX_COMPLETED | \
                  MCAN_INT_TX_CANCEL_FINISHED | MCAN_INT_BUS_OFF_STATUS)
volatile gw_board_diag_t gw_board_diag;
static uint32_t cpu_hz, boot_id;
static bool timebase_ready;
static MCAN_Type *const can[2] = {HPM_MCAN0, HPM_MCAN1};
static bool can_initialized[2];
typedef struct {
    bool active, failed, waiting_join;
    uint8_t attempts;
    uint64_t next_request_us, prepare_deadline_us;
} can_recovery_t;
static can_recovery_t can_recovery[2]; /* COMM-owned, never changed by an ISR. */
static gw_frame_t rx_queue[2][GW_CAN_RX_DEPTH];
static volatile unsigned rx_head[2], rx_tail[2];
static volatile uint32_t rx_highwater[2];
static volatile uint8_t tx_state[2]; /* 0 free, 1 submitted, 2 completed, 3 failed */
static volatile uint64_t tx_completed[2];
static gw_sample_t sensor_latest[GW_STREAM_COUNT];
static bool sensor_changed[GW_STREAM_COUNT];
static gw_device_status_t sensor_boot[GW_STREAM_COUNT];
static uint64_t motor_budget_until;
static gw_frame_t stop_frame;
static volatile bool stop_pending;
static bool spi_initialized[2], uart_initialized;
static uint32_t uart_loss_epoch;
static uint32_t uart_tx_errors;
static uint8_t uart_tx[64];
static volatile unsigned uart_tx_size, uart_tx_offset;
static volatile uint64_t uart_tx_deadline;
static volatile uint64_t uart_tx_completed_us;
static volatile int uart_tx_result;
static void uart_tx_service(void);

gw_irq_key_t gw_port_lock(void) { return disable_global_irq(CSR_MSTATUS_MIE_MASK); }
void gw_port_unlock(gw_irq_key_t key) { restore_global_irq((uint32_t)key & CSR_MSTATUS_MIE_MASK); }
uint64_t gw_port_now_us(void)
{
    if (!timebase_ready) return 0;
    /* MCYCLE may stop with the core in WFI. MCHTMR/OSC24M continues running.
     * RV32 must retry a high/low/high read at the 32-bit low-word wrap. */
    volatile uint32_t *mtime = (volatile uint32_t *)(uintptr_t)HPM_MCHTMR_BASE;
    uint32_t high, low, checked;
    do { high = mtime[1]; low = mtime[0]; checked = mtime[1]; } while (high != checked);
    return (((uint64_t)high << 32) | low) / 24u;
}
uint32_t gw_port_boot_id(void) { return boot_id; }
void gw_board_delay_us(uint32_t us) { clock_cpu_delay_us(us); }

static uint8_t can_length(unsigned dlc)
{
    static const uint8_t lengths[16] = {0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64};
    return lengths[dlc & 15u];
}
static int can_dlc(unsigned length)
{
    for (unsigned i = 0; i < 16; ++i) if (can_length(i) == length) return (int)i;
    return -1;
}
static void can_interrupt(unsigned bus)
{
    MCAN_Type *hw = can[bus];
    uint32_t flags = mcan_get_interrupt_flags(hw);
    uint64_t now = gw_port_now_us();
    if ((flags & MCAN_INT_BUS_OFF_STATUS) && (hw->PSR & MCAN_PSR_BO_MASK))
        ++gw_board_diag.bus_off[bus]; /* BO interrupt also signals leaving bus-off. */
    if (flags & MCAN_INT_RXFIFO0_MSG_LOST) ++gw_board_diag.can_rx_overflow[bus];
    /* One hardware TX slot: never infer completion merely from submit success. */
    if (tx_state[bus] == 1 && !(hw->TXBRP & 1u)) {
        if (hw->TXBTO & 1u) {
            tx_completed[bus] = now; /* TC interrupt observation, bounded IRQ latency. */
            tx_state[bus] = 2;
            ++gw_board_diag.can_tx[bus];
        } else {
            tx_completed[bus] = now; /* Failure/cancellation needs its own observation time. */
            tx_state[bus] = 3;
            ++gw_board_diag.can_error[bus];
        }
    }
    mcan_clear_interrupt_flags(hw, flags);
    for (unsigned budget = 0; budget < 24; ++budget) {
        mcan_rx_message_t message;
        hpm_stat_t rc = mcan_read_rxfifo(hw, 0, &message);
        if (rc == status_mcan_rxfifo_empty) break;
        if (rc) { ++gw_board_diag.can_error[bus]; break; }
        if (message.rtr || (!message.canfd_frame && message.dlc > 8u)) continue;
        /* STOP has its own slot: full normal RX queues cannot hide a valid STOP.
         * Authentication/session/parameter validation remains COMM-owned. */
        if (bus == 0 && !message.use_ext_id && message.canfd_frame && message.bitrate_switch &&
            (message.std_id == 0u || message.std_id == gw_config.node) &&
            can_length(message.dlc) == 16u && message.data_8[0] == GW_STOP_VERSION &&
            message.data_8[1] == 0u && message.data_8[4] == 0u && message.data_8[5] == 0u &&
            message.data_8[6] == 0u && message.data_8[7] == 0u &&
            message.data_8[10] == 0u && message.data_8[11] == 0u) {
            if (!stop_pending) {
                stop_frame.id = message.std_id; stop_frame.len = 16;
                stop_frame.fd = true; stop_frame.brs = true; stop_frame.extended = false;
                stop_frame.time_us = now; memcpy(stop_frame.data, message.data_8, 16);
                __asm volatile("fence rw, rw" ::: "memory");
                stop_pending = true;
                unsigned used = (rx_head[0] + GW_CAN_RX_DEPTH - rx_tail[0]) % GW_CAN_RX_DEPTH + 1u;
                if (used > rx_highwater[0]) rx_highwater[0] = used;
            }
            ++gw_board_diag.can_rx[bus];
            continue;
        }
        unsigned head = rx_head[bus], next = (head + 1u) % GW_CAN_RX_DEPTH;
        if (next == rx_tail[bus]) { ++gw_board_diag.can_rx_overflow[bus]; continue; }
        gw_frame_t *frame = &rx_queue[bus][head];
        frame->id = message.use_ext_id ? message.ext_id : message.std_id;
        frame->extended = message.use_ext_id;
        frame->fd = message.canfd_frame;
        frame->brs = message.bitrate_switch;
        frame->len = can_length(message.dlc);
        frame->time_us = now;
        memcpy(frame->data, message.data_8, frame->len);
        __asm volatile("fence rw, rw" ::: "memory");
        rx_head[bus] = next;
        unsigned used = (next + GW_CAN_RX_DEPTH - rx_tail[bus]) % GW_CAN_RX_DEPTH;
        if (bus == 0 && stop_pending) ++used;
        if (used > rx_highwater[bus]) rx_highwater[bus] = used;
        ++gw_board_diag.can_rx[bus];
    }
    gw_os_notify_comm_from_isr();
}
SDK_DECLARE_EXT_ISR_M(IRQn_MCAN0, gw_can0_isr)
void gw_can0_isr(void) { can_interrupt(0); }
SDK_DECLARE_EXT_ISR_M(IRQn_MCAN1, gw_can1_isr)
void gw_can1_isr(void) { can_interrupt(1); }

SDK_DECLARE_EXT_ISR_M(IRQn_UART2, gw_uart2_isr)
void gw_uart2_isr(void)
{
    if (gw_uart_dma_uart_irq()) gw_os_notify_sensor_from_isr();
}
SDK_DECLARE_EXT_ISR_M(IRQn_HDMA, gw_hdma_isr)
void gw_hdma_isr(void)
{
    gw_spi_dma_irq();
    if (gw_uart_dma_irq()) gw_os_notify_sensor_from_isr();
}

/* HPM6200 UART lacks a TX line-idle IRQ. A 10 us GPTMR service is active only
 * while transmitting, then releases DE on TEMT without a foreground busy wait. */
SDK_DECLARE_EXT_ISR_M(IRQn_GPTMR0, gw_uart_tx_timer_isr)
void gw_uart_tx_timer_isr(void)
{
    gptmr_clear_status(HPM_GPTMR0, GPTMR_CH_RLD_STAT_MASK(0));
    uart_tx_service();
    if (!uart_tx_size) {
        gptmr_stop_counter(HPM_GPTMR0, 0);
        gw_os_notify_sensor_from_isr();
    }
}

static int init_can(unsigned bus)
{
    unsigned standby = bus ? 23u : 16u;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOA, standby, 1);
    HPM_IOC->PAD[bus ? IOC_PAD_PA23 : IOC_PAD_PA16].FUNC_CTL = 0;
    clock_name_t clock = bus ? clock_can1 : clock_can0;
    if (clock_set_source_divider(clock, clk_src_pll0_clk0, 5)) return -1;
    clock_add_to_group(clock, 0);
    uint32_t clock_hz = clock_get_frequency(clock);
    if (clock_hz != 80000000u) return -2;
    mcan_config_t cfg;
    mcan_get_default_config(can[bus], &cfg);
    cfg.use_lowlevel_timing_setting = true;
    cfg.can_timing = (mcan_bit_timing_param_t){.prescaler=4, .num_seg1=15, .num_seg2=4, .num_sjw=4};
    cfg.canfd_timing = bus ? cfg.can_timing :
        (mcan_bit_timing_param_t){.prescaler=1, .num_seg1=11, .num_seg2=4, .num_sjw=4};
    cfg.enable_canfd = true;
    cfg.enable_tdc = !bus;
    cfg.tdc_config.ssp_offset = 12;
    cfg.tdc_config.filter_window_length = 0;
    cfg.enable_non_iso_mode = false;
    cfg.disable_auto_retransmission = false; /* Foreground deadline cancels this single slot. */
    cfg.mode = mcan_mode_normal;
    cfg.all_filters_config.std_id_filter_list.filter_elem_list = NULL;
    cfg.all_filters_config.std_id_filter_list.mcan_filter_elem_count = 0;
    cfg.all_filters_config.ext_id_filter_list.filter_elem_list = NULL;
    cfg.all_filters_config.ext_id_filter_list.mcan_filter_elem_count = 0;
    cfg.all_filters_config.global_filter_config.accept_non_matching_std_frame_option = bus ?
        MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_REJECT : MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_IN_RXFIFO0;
    cfg.all_filters_config.global_filter_config.accept_non_matching_ext_frame_option = bus ?
        MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_IN_RXFIFO0 : MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_REJECT;
    cfg.all_filters_config.global_filter_config.reject_remote_std_frame = true;
    cfg.all_filters_config.global_filter_config.reject_remote_ext_frame = true;
    memset(&cfg.ram_config, 0, sizeof(cfg.ram_config));
    cfg.ram_config.enable_txbuf = true;
    cfg.ram_config.txbuf_dedicated_txbuf_elem_count = 1;
    cfg.ram_config.txbuf_data_field_size = MCAN_DATA_FIELD_SIZE_64BYTES;
    cfg.ram_config.rxfifos[0].enable = true;
    cfg.ram_config.rxfifos[0].elem_count = 24;
    cfg.ram_config.rxfifos[0].watermark = 12;
    cfg.ram_config.rxfifos[0].operation_mode = MCAN_FIFO_OPERATION_MODE_BLOCKING;
    cfg.ram_config.rxfifos[0].data_field_size = MCAN_DATA_FIELD_SIZE_64BYTES;
    cfg.interrupt_mask = CAN_IRQS;
    cfg.txbuf_trans_interrupt_mask = 1;
    cfg.txbuf_cancel_finish_interrupt_mask = 1;
    if (bus) {
        HPM_IOC->PAD[IOC_PAD_PA25].FUNC_CTL = IOC_PA25_FUNC_CTL_MCAN1_TXD;
        HPM_IOC->PAD[IOC_PAD_PA26].FUNC_CTL = IOC_PA26_FUNC_CTL_MCAN1_RXD;
    } else {
        HPM_IOC->PAD[IOC_PAD_PB12].FUNC_CTL = IOC_PB12_FUNC_CTL_MCAN0_TXD;
        HPM_IOC->PAD[IOC_PAD_PB21].FUNC_CTL = IOC_PB21_FUNC_CTL_MCAN0_RXD;
    }
    int rc = mcan_init(can[bus], &cfg, clock_hz);
    if (rc) return rc;
    intc_m_enable_irq_with_priority(bus ? IRQn_MCAN1 : IRQn_MCAN0, 2);
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOA, standby, 0);
    can_initialized[bus] = true;
    return 0;
}
bool gw_port_can_healthy(unsigned bus)
{
    return bus < 2 && can_initialized[bus] && !can_recovery[bus].active &&
        !(can[bus]->PSR & MCAN_PSR_BO_MASK) &&
        !(can[bus]->CCCR & MCAN_CCCR_INIT_MASK);
}
int gw_port_can_send(unsigned bus, const gw_frame_t *frame)
{
    if (!frame || !gw_port_can_healthy(bus)) return -1;
    int dlc = can_dlc(frame->len);
    if (dlc < 0 || (!frame->fd && (frame->len > 8u || frame->brs)) ||
        frame->id > (frame->extended ? 0x1fffffffu : 0x7ffu) ||
        (bus == 0 && (frame->extended || !frame->fd || !frame->brs)) ||
        (bus == 1 && (!frame->extended || frame->brs))) return -1;
    gw_irq_key_t key = gw_port_lock();
    if (tx_state[bus] || (can[bus]->TXBRP & 1u)) { gw_port_unlock(key); return 0; }
    mcan_tx_frame_t tx = {0};
    tx.use_ext_id = frame->extended;
    if (frame->extended) tx.ext_id = frame->id; else tx.std_id = frame->id;
    tx.canfd_frame = frame->fd;
    tx.bitrate_switch = frame->brs;
    tx.dlc = (uint32_t)dlc;
    memcpy(tx.data_8, frame->data, frame->len);
    tx_state[bus] = 1;
    int rc = mcan_transmit_via_txbuf_nonblocking(can[bus], 0, &tx);
    if (rc) tx_state[bus] = 0;
    gw_port_unlock(key);
    return rc ? -1 : 1;
}
int gw_port_can_tx_poll(unsigned bus, uint64_t *completed_us)
{
    if (bus >= 2) return -1;
    gw_irq_key_t key = gw_port_lock();
    uint8_t state = tx_state[bus];
    int result = 0;
    if (state == 2 || state == 3) {
        if (completed_us) *completed_us = tx_completed[bus];
        tx_state[bus] = 0;
        result = state == 2 ? 1 : -1;
    }
    gw_port_unlock(key);
    return result;
}
bool gw_port_can_cancel(unsigned bus)
{
    if (bus >= 2 || !can_initialized[bus]) return false;
    gw_irq_key_t key = gw_port_lock();
    if (can[bus]->TXBRP & 1u) {
        mcan_cancel_tx_buf_send_request(can[bus], 0);
        gw_port_unlock(key);
        return false; /* Cancellation is asynchronous; keep ownership until finished. */
    }
    tx_state[bus] = 0;
    if (bus == 1) {
        /* Discard responses that belonged to the cancelled transaction.
         * A response that arrives later still needs the bridge's timeout quarantine. */
        rx_tail[bus] = rx_head[bus];
        mcan_rx_message_t discard_rx;
        for (unsigned i = 0; i < 24; ++i)
            if (mcan_read_rxfifo(can[bus], 0, &discard_rx)) break;
        mcan_clear_interrupt_flags(can[bus], MCAN_INT_TX_COMPLETED | MCAN_INT_TX_CANCEL_FINISHED);
    }
    gw_port_unlock(key);
    return true;
}
bool gw_port_can_receive(unsigned bus, gw_frame_t *out)
{
    if (bus >= 2 || !out) return false;
    gw_irq_key_t key = gw_port_lock();
    if (bus == 0 && stop_pending) {
        *out = stop_frame; stop_pending = false;
        gw_port_unlock(key); return true;
    }
    unsigned tail = rx_tail[bus];
    if (tail == rx_head[bus]) { gw_port_unlock(key); return false; }
    *out = rx_queue[bus][tail];
    rx_tail[bus] = (tail + 1u) % GW_CAN_RX_DEPTH;
    gw_port_unlock(key);
    return true;
}

static int init_spi(unsigned bus, uint32_t speed)
{
    SPI_Type *spi = bus ? HPM_SPI3 : HPM_SPI0;
    clock_name_t clock = bus ? clock_spi3 : clock_spi0;
    if (clock_set_source_divider(clock, clk_src_osc24m, 1)) return -1;
    clock_add_to_group(clock, 0);
    spi_timing_config_t timing;
    spi_master_get_default_timing_config(&timing);
    timing.master_config.clk_src_freq_in_hz = clock_get_frequency(clock);
    timing.master_config.sclk_freq_in_hz = speed;
    if (spi_master_timing_init(spi, &timing)) return -1;
    spi_format_config_t format;
    spi_master_get_default_format_config(&format);
    format.common_config.data_len_in_bits = 8;
    format.common_config.mode = spi_master_mode;
    format.common_config.cpol = spi_sclk_high_idle;
    format.common_config.cpha = spi_sclk_sampling_even_clk_edges;
    format.common_config.lsb = false;
    spi_format_init(spi, &format);
    if (bus) {
        HPM_IOC->PAD[IOC_PAD_PC19].FUNC_CTL = IOC_PC19_FUNC_CTL_SPI3_MISO;
        HPM_IOC->PAD[IOC_PAD_PC20].FUNC_CTL = IOC_PC20_FUNC_CTL_SPI3_SCLK | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
        HPM_IOC->PAD[IOC_PAD_PC21].FUNC_CTL = IOC_PC21_FUNC_CTL_SPI3_MOSI;
    } else {
        HPM_IOC->PAD[IOC_PAD_PA29].FUNC_CTL = IOC_PA29_FUNC_CTL_SPI0_MISO;
        HPM_IOC->PAD[IOC_PAD_PA30].FUNC_CTL = IOC_PA30_FUNC_CTL_SPI0_SCLK | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
        HPM_IOC->PAD[IOC_PAD_PA31].FUNC_CTL = IOC_PA31_FUNC_CTL_SPI0_MOSI;
    }
    return 0;
}
int gw_board_spi_write(unsigned bus, const uint8_t *data, size_t length) { return gw_spi_dma_write(bus, data, length); }
int gw_board_spi_read(unsigned bus, uint8_t *data, size_t length) { return gw_spi_dma_read(bus, data, length); }
void gw_board_imu_select(bool active) { gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 18, !active); }
bool gw_board_tactile_select(unsigned connector, uint8_t address)
{
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, TACTILE_CS_MASK);
    if (connector > 1 || address > 7) return false;
    uint32_t low = 0;
    const unsigned bits[2][3] = {{23,24,22},{17,18,19}};
    for (unsigned i = 0; i < 3; ++i) if (!(address & (1u << i))) low |= 1u << bits[connector][i];
    gpio_set_port_low_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, low);
    __asm volatile("fence iorw, iorw" ::: "memory");
    return !((gpio_read_port(HPM_GPIO0, GPIO_DI_GPIOB) ^ HPM_GPIO0->DO[GPIO_DO_GPIOB].VALUE) & TACTILE_CS_MASK);
}

static int init_uart(void)
{
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 12, 0);
    HPM_IOC->PAD[IOC_PAD_PC12].FUNC_CTL = IOC_PC12_FUNC_CTL_GPIO_C_12;
    if (clock_set_source_divider(clock_uart2, clk_src_osc24m, 1)) return -1;
    clock_add_to_group(clock_uart2, 0);
    uart_config_t cfg;
    uart_default_config(HPM_UART2, &cfg);
    cfg.src_freq_in_hz = clock_get_frequency(clock_uart2);
    cfg.baudrate = GW_FORCE_BAUD;
    cfg.word_length = word_length_8_bits;
    cfg.parity = parity_none;
    cfg.num_of_stop_bits = stop_bits_1;
    cfg.fifo_enable = true;
    cfg.dma_enable = true;
    cfg.rx_fifo_level = uart_rx_fifo_trg_not_empty;
    cfg.modem_config.auto_flow_ctrl_en = false;
    cfg.modem_config.loop_back_en = false;
    if (uart_init(HPM_UART2, &cfg)) return -1;
    uart_disable_irq(HPM_UART2, 0xffffffffu);
    uart_reset_all_fifo(HPM_UART2);
    HPM_IOC->PAD[IOC_PAD_PB26].FUNC_CTL = IOC_PB26_FUNC_CTL_UART2_TXD;
    HPM_IOC->PAD[IOC_PAD_PB27].FUNC_CTL = IOC_PB27_FUNC_CTL_UART2_RXD;
    if (!gw_uart_dma_init(GW_FORCE_BAUD)) return -1;
    uart_enable_irq(HPM_UART2, uart_intr_rx_line_stat);
    intc_m_enable_irq_with_priority(IRQn_UART2, 3);
    if (clock_set_source_divider(clock_gptmr0, clk_src_osc24m, 1)) return -1;
    clock_add_to_group(clock_gptmr0, 0);
    gptmr_channel_config_t timer_cfg;
    gptmr_channel_get_default_config(HPM_GPTMR0, &timer_cfg);
    timer_cfg.reload = clock_get_frequency(clock_gptmr0) / 100000u;
    timer_cfg.enable_cmp_output = false;
    if (gptmr_channel_config(HPM_GPTMR0, 0, &timer_cfg, false)) return -1;
    gptmr_clear_status(HPM_GPTMR0, GPTMR_CH_RLD_STAT_MASK(0));
    gptmr_enable_irq(HPM_GPTMR0, GPTMR_CH_RLD_IRQ_MASK(0));
    intc_m_enable_irq_with_priority(IRQn_GPTMR0, 3);
    return 0;
}
static bool uart_dma_sync(void)
{
    gw_uart_dma_status_t status;
    gw_uart_dma_status(&status);
    /* Called only by SENSOR, including after pop: a gap discovered while
     * draining must invalidate the parser before a following byte is used. */
    bool gap = uart_loss_epoch != status.loss_epoch;
    if (gap) {
        uart_loss_epoch = status.loss_epoch;
        gw_ft_stream_transport_loss();
    }
    gw_irq_key_t key = gw_port_lock();
    gw_board_diag.uart_rx = (uint32_t)status.bytes_observed;
    gw_board_diag.uart_overflow = status.overflow_events;
    gw_board_diag.uart_error = status.uart_errors + uart_tx_errors;
    gw_board_diag.uart_loss_unknown = status.unknown_loss_events;
    gw_board_diag.uart_dma_error = status.dma_errors;
    gw_board_diag.uart_dma_highwater = status.highwater;
    gw_port_unlock(key);
    return gap;
}
bool gw_board_uart_pop(uint8_t *byte, uint64_t *rx_us)
{
    bool available = gw_uart_dma_pop(byte, rx_us);
    bool gap = uart_dma_sync();
    /* A gap ISR may have run after pop copied a pre-gap byte. Drop that byte
     * as well as the partial frame so it cannot seed a post-gap candidate. */
    return available && !gap;
}
static bool uart_idle_locked(uint64_t now_us, uint32_t quiet_us)
{
    return uart_initialized && !uart_tx_size && gw_uart_dma_idle_for(now_us, quiet_us);
}
bool gw_board_uart_idle_for(uint64_t now_us, uint32_t quiet_us)
{
    gw_irq_key_t key = gw_port_lock();
    bool idle = uart_idle_locked(now_us, quiet_us);
    gw_port_unlock(key); return idle;
}
bool gw_board_uart_start_tx_idle(const uint8_t *bytes, size_t length, uint32_t quiet_us)
{
    if (!bytes || !length || length > sizeof(uart_tx)) return false;
    gw_irq_key_t key = gw_port_lock();
    if (!uart_idle_locked(gw_port_now_us(), quiet_us)) { gw_port_unlock(key); return false; }
    memcpy(uart_tx, bytes, length);
    uart_tx_size = length;
    uart_tx_offset = 0;
    uart_tx_result = 0;
    uart_tx_deadline = gw_port_now_us() + 20000u;
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 12, 1);
    /* Transceiver enable setup only; never wait for a byte/frame here. */
    gw_board_delay_us(2);
    uart_tx_service();
    gptmr_channel_reset_count(HPM_GPTMR0, 0);
    gptmr_clear_status(HPM_GPTMR0, GPTMR_CH_RLD_STAT_MASK(0));
    gptmr_start_counter(HPM_GPTMR0, 0);
    gw_port_unlock(key);
    return true;
}
bool gw_board_uart_start_tx(const uint8_t *bytes, size_t length)
{
    return gw_board_uart_start_tx_idle(bytes, length, 0);
}
int gw_board_uart_tx_poll(uint64_t *completed_us)
{
    gw_irq_key_t key = gw_port_lock();
    int result = uart_tx_result;
    if (result) {
        if (completed_us) *completed_us = uart_tx_completed_us;
        uart_tx_result = 0;
    }
    gw_port_unlock(key); return result;
}
static void uart_tx_service(void)
{
    if (!uart_tx_size) return;
    if (gw_port_now_us() >= uart_tx_deadline) {
        uart_reset_tx_fifo(HPM_UART2);
        gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 12, 0);
        uart_tx_size = 0;
        uart_tx_result = -1;
        uart_tx_completed_us = gw_port_now_us();
        ++uart_tx_errors;
        return;
    }
    /* THRE means FIFO empty on this SoC. Fill at most one hardware FIFO. */
    uint32_t status = gw_uart_dma_line_status(gw_port_now_us());
    if (uart_tx_offset < uart_tx_size && (status & UART_LSR_THRE_MASK)) {
        unsigned count = uart_get_fifo_size(HPM_UART2);
        if (count > uart_tx_size - uart_tx_offset) count = uart_tx_size - uart_tx_offset;
        for (unsigned i = 0; i < count; ++i) uart_write_byte(HPM_UART2, uart_tx[uart_tx_offset++]);
    } else if (uart_tx_offset == uart_tx_size && (status & UART_LSR_TEMT_MASK)) {
        gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 12, 0);
        uart_tx_size = 0;
        uart_tx_completed_us = gw_port_now_us();
        uart_tx_result = 1;
    }
}

void gw_board_sensor_publish(uint8_t stream, const gw_sample_t *sample)
{
    if (!sample || stream >= GW_STREAM_COUNT) return;
    gw_irq_key_t key = gw_port_lock();
    sensor_latest[stream] = *sample;
    sensor_changed[stream] = true;
    gw_port_unlock(key);
    gw_os_notify_comm();
}
bool gw_port_sensor_take(uint8_t stream, gw_sample_t *out)
{
    if (!out || stream >= GW_STREAM_COUNT) return false;
    gw_irq_key_t key = gw_port_lock();
    if (!sensor_changed[stream]) { gw_port_unlock(key); return false; }
    *out = sensor_latest[stream];
    sensor_changed[stream] = false;
    gw_port_unlock(key);
    return true;
}
int gw_port_sensor_probe(uint8_t stream)
{
    if (stream >= GW_STREAM_COUNT) return -1;
    gw_irq_key_t key = gw_port_lock();
    uint8_t stage = sensor_boot[stream].stage;
    bool ready = sensor_latest[stream].meta.ready;
    gw_port_unlock(key);
    if (stage == GW_DEV_FAILED || stage == GW_DEV_UNVERIFIED) return -1;
    return ready ? 1 : 0;
}
bool gw_port_sensor_boot(uint8_t stream, gw_device_status_t *out)
{
    if (!out || stream >= GW_STREAM_COUNT) return false;
    gw_irq_key_t key = gw_port_lock();
    *out = sensor_boot[stream];
    gw_port_unlock(key); return true;
}
void gw_port_publish_motor_budget(uint64_t now_us, uint32_t budget_us)
{
    gw_irq_key_t key = gw_port_lock();
    motor_budget_until = now_us + budget_us;
    gw_port_unlock(key);
}
uint32_t gw_port_sensor_budget_us(uint64_t now_us)
{
    gw_irq_key_t key = gw_port_lock();
    uint64_t until = motor_budget_until;
    gw_port_unlock(key);
    uint64_t remaining = until > now_us ? until - now_us : 0;
    return remaining > UINT32_MAX ? UINT32_MAX : (uint32_t)remaining;
}
bool gw_port_watchdog_start(void)
{
    clock_add_to_group(clock_watchdog0, 0);
    /* Use the WDG IP's external 32 kHz clock (CLKSEL=0), as in the SDK
     * watchdog sample. CLKSEL=1 is PCLK on this HPM6264; an 8K interval
     * there reset the real board before its first RTOS tick. */
    wdg_disable(HPM_WDG0);
    /* SDK 1.12.1 clock_set_wdg_source() decodes a clock_name with the
     * clk_src macro and rejects clock_watchdog0 (0x012e0300). wdg_init()
     * below writes CLKSEL under WREN itself; verify its actual readback. */
    wdg_control_t cfg = {
        .reset_interval = reset_interval_clock_period_mult_128,
        .interrupt_interval = interrupt_interval_clock_period_multi_8k,
        .reset_enable = true, .interrupt_enable = false,
        .clksrc = wdg_clksrc_extclk, .wdg_enable = false
    };
    if (wdg_init(HPM_WDG0, &cfg) != status_success) return false;
    const uint32_t source_hz = WDG_EXT_CLK_FREQ;
    /* Verify register-derived source and interval BEFORE enabling reset. SDK
     * helper floors to integer microseconds: 250000 + 3906 = 253906 us. */
    if (WDG_CTRL_CLKSEL_GET(HPM_WDG0->CTRL) != 0u ||
        wdg_get_total_reset_interval_in_us(HPM_WDG0, source_hz) != 253906u) return false;
    wdg_restart(HPM_WDG0); /* Initial full window; subsequent feeds are health-gated. */
    wdg_enable(HPM_WDG0);
    if (WDG_CTRL_CLKSEL_GET(HPM_WDG0->CTRL) != 0u ||
        wdg_get_total_reset_interval_in_us(HPM_WDG0, source_hz) != 253906u) {
        wdg_disable(HPM_WDG0);
        return false;
    }
    return true;
}
void gw_port_watchdog_feed(void) { wdg_restart(HPM_WDG0); }

static bool rng_boot_id(void)
{
    clock_add_to_group(clock_rng, 0);
    /* SDK rng_init() waits indefinitely: use the same register sequence with a deadline. */
    HPM_RNG->CMD |= RNG_CMD_CLRERR_MASK;
    HPM_RNG->CMD |= RNG_CMD_GENSD_MASK;
    uint64_t deadline = gw_port_now_us() + 100000u;
    while (!(HPM_RNG->STA & RNG_STA_FSDDN_MASK)) {
        if ((HPM_RNG->STA & RNG_STA_FUNCERR_MASK) || gw_port_now_us() >= deadline) return false;
    }
    HPM_RNG->CTRL |= RNG_CTRL_AUTRSD_MASK;
    do {
        if (rng_rand_no_wait(HPM_RNG, &boot_id, sizeof(boot_id)) == status_success && boot_id) return true;
    } while (gw_port_now_us() < deadline);
    return false;
}
bool gw_port_init(void)
{
    memset((void *)&gw_board_diag, 0, sizeof(gw_board_diag));
    gw_board_diag.magic = 0x47574250u;
    clock_connect_group_to_cpu(0, 0);
    clock_add_to_group(clock_ahbp, 0);
    clock_add_to_group(clock_gpio, 0);
    clock_update_core_clock();
    cpu_hz = gw_board_diag.cpu_hz = clock_get_frequency(clock_cpu0);
    if (cpu_hz < 1000000u) { gw_board_diag.init_failure = 1; return false; }
    if (clock_set_source_divider(clock_mchtmr0, clk_src_osc24m, 1)) {
        gw_board_diag.init_failure = 1; return false;
    }
    clock_add_to_group(clock_mchtmr0, 0);
    if (clock_get_frequency(clock_mchtmr0) != 24000000u) {
        gw_board_diag.init_failure = 1; return false;
    }
    timebase_ready = true;
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, TACTILE_CS_MASK);
    gpio_enable_port_output_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, TACTILE_CS_MASK);
    const unsigned pads[] = {IOC_PAD_PB17,IOC_PAD_PB18,IOC_PAD_PB19,IOC_PAD_PB22,IOC_PAD_PB23,IOC_PAD_PB24};
    for (unsigned i = 0; i < 6; ++i) HPM_IOC->PAD[pads[i]].FUNC_CTL = IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 18, 1);
    HPM_IOC->PAD[IOC_PAD_PC18].FUNC_CTL = IOC_PC18_FUNC_CTL_GPIO_C_18;
    if (!rng_boot_id()) { gw_board_diag.init_failure = 2; return false; }
    gw_board_diag.boot_id = boot_id;
    /* CAN0 diagnostics and CAN1 are configured before any slow sensor sequence.
     * Global IRQ enable is owned by the FreeRTOS scheduler startup. */
    if (init_can(0)) { gw_board_diag.init_failure = 4; return false; }
    if (init_can(1)) gw_board_diag.init_failure = 4;
    spi_initialized[0] = init_spi(0, GW_TACTILE_SPI_HZ) == 0;
    spi_initialized[1] = init_spi(3, GW_IMU_SPI_HZ) == 0;
    if (spi_initialized[0] && spi_initialized[1] && !gw_spi_dma_init())
        spi_initialized[0] = spi_initialized[1] = false;
    else if (!spi_initialized[0] || !spi_initialized[1])
        spi_initialized[0] = spi_initialized[1] = false;
    uart_initialized = init_uart() == 0;
    intc_m_enable_irq_with_priority(IRQn_HDMA, 3);
    if (!spi_initialized[0] || !spi_initialized[1] || !uart_initialized)
        gw_board_diag.init_failure = 3;
    /* begin() records deadlines only. No gyro settle delay before CAN0 serves. */
    gw_icm45686_init_begin(gw_port_now_us());
    gw_board_diag.imu_init_result = 1; /* pending, not legacy success */
    gw_ft_stream_init();
    return true; /* Per-sensor missing/not-ready is handled by startup state machine. */
}
static void refresh_sensor_boot(void)
{
    gw_device_status_t states[GW_STREAM_COUNT] = {0};
    gw_spi_dma_status_t spi_status[2];
    gw_uart_dma_status_t uart_status;
    (void)gw_spi_dma_status(0, &spi_status[0]);
    (void)gw_spi_dma_status(3, &spi_status[1]);
    gw_uart_dma_status(&uart_status);
    gw_imu_startup_status_t imu;
    gw_icm45686_startup_status(&imu);
    states[GW_IMU].retries = imu.retries;
    states[GW_IMU].error = (uint16_t)(imu.error < 0 ? -imu.error : imu.error);
    states[GW_IMU].since_us = imu.since_us;
    if (!spi_initialized[1] || spi_status[1].quarantined) { states[GW_IMU].stage = GW_DEV_FAILED; states[GW_IMU].error = GW_BUS_FAULT; }
    else if (imu.stage == GW_IMU_INIT_FAILED) states[GW_IMU].stage = GW_DEV_FAILED;
    else if (imu.stage == GW_IMU_INIT_READY) states[GW_IMU].stage = GW_DEV_VERIFY_STREAM;
    else if (imu.stage == GW_IMU_INIT_OFF || imu.stage == GW_IMU_INIT_POWER_WAIT)
        states[GW_IMU].stage = GW_DEV_POWER_WAIT;
    else if (imu.stage == GW_IMU_INIT_RETRY_WAIT)
        states[GW_IMU].stage = imu.failed_stage <= GW_IMU_INIT_RESET_VERIFY ? GW_DEV_PROBE : GW_DEV_CONFIGURE;
    else if (imu.stage <= GW_IMU_INIT_RESET_VERIFY) states[GW_IMU].stage = GW_DEV_PROBE;
    else states[GW_IMU].stage = GW_DEV_CONFIGURE;

    gw_ft_status_t force;
    gw_ft_stream_status(&force);
    states[GW_FORCE].retries = force.retries;
    states[GW_FORCE].error = (uint16_t)force.error;
    states[GW_FORCE].since_us = force.since_us;
    if (!uart_initialized || uart_status.fault) { states[GW_FORCE].stage = GW_DEV_FAILED; states[GW_FORCE].error = GW_BUS_FAULT; }
    else if (force.stage == GW_FT_UNVERIFIED) states[GW_FORCE].stage = GW_DEV_UNVERIFIED;
    else if (force.stage == GW_FT_FAILED) states[GW_FORCE].stage = GW_DEV_FAILED;
    else if (force.stage == GW_FT_READY || force.stage == GW_FT_WAIT_VALID) states[GW_FORCE].stage = GW_DEV_VERIFY_STREAM;
    else if (force.stage == GW_FT_LISTEN_EXISTING || force.stage == GW_FT_QUIET_WAIT) states[GW_FORCE].stage = GW_DEV_PROBE;
    else states[GW_FORCE].stage = GW_DEV_CONFIGURE;

    gw_irq_key_t key = gw_port_lock();
    for (unsigned stream = GW_TACT1_ARRAY; stream < GW_STREAM_COUNT; ++stream) {
        states[stream].stage = !spi_initialized[0] || spi_status[0].quarantined ? GW_DEV_FAILED :
            !GW_TACTILE_ADDRESS_CONFIRMED ? GW_DEV_UNVERIFIED :
            sensor_latest[stream].meta.present ? GW_DEV_VERIFY_STREAM : GW_DEV_PROBE;
        states[stream].error = !spi_initialized[0] || spi_status[0].quarantined ? GW_BUS_FAULT : 0;
        states[stream].since_us = states[stream].stage == sensor_boot[stream].stage ?
            sensor_boot[stream].since_us : gw_port_now_us();
    }
    memcpy(sensor_boot, states, sizeof(states));
    gw_port_unlock(key);
}
void gw_port_service(void)
{
    uint64_t started = gw_port_now_us();
    if (uart_initialized) {
        gw_uart_dma_poll(started);
        uart_dma_sync();
        gw_ft_stream_service();
    }
    if (spi_initialized[1]) {
        int result = gw_icm45686_init_step(gw_port_now_us());
        gw_board_diag.imu_init_result = result == 1 ? 0 : result == 0 ? 1 : result;
        if (result == 1) gw_icm45686_service();
    }
    /* SENSOR is preemptible by COMM. The former foreground budget gate would
     * starve acquisition when every motor response takes most of 5 ms. */
    if (spi_initialized[0])
        gw_paxini3025_service(gw_port_now_us());
    refresh_sensor_boot();
    uint32_t elapsed = (uint32_t)(gw_port_now_us() - started);
    if (elapsed > gw_board_diag.max_service_us) gw_board_diag.max_service_us = elapsed;
}
static void recovery_flush_rx(unsigned bus)
{
    /* Controller is offline or application admission remains disabled. At most
     * its configured 24 FIFO elements are discarded, never an open-ended loop. */
    gw_irq_key_t key = gw_port_lock();
    rx_tail[bus] = rx_head[bus];
    if (bus == 0) stop_pending = false; /* Bus fault has already latched motor stop. */
    mcan_rx_message_t discarded;
    for (unsigned i = 0; i < 24; ++i)
        if (mcan_read_rxfifo(can[bus], 0, &discarded)) break;
    tx_state[bus] = 0;
    gw_port_unlock(key);
}
static void can_recovery_service(unsigned bus, uint64_t now)
{
    if (!can_initialized[bus]) return;
    MCAN_Type *hw = can[bus];
    can_recovery_t *recovery = &can_recovery[bus];
    if (!recovery->active) {
        if (!(hw->PSR & MCAN_PSR_BO_MASK)) return;
        recovery->active = true;
        recovery->failed = recovery->waiting_join = false;
        recovery->attempts = 0;
        recovery->next_request_us = now + 100000u;
        recovery->prepare_deadline_us = now + 300000u;
        /* COMM invalidates session/queued targets before any restart attempt. */
        gw_motor_stop(GW_BUS_FAULT, now);
        mcan_enter_init_mode(hw);
        if (hw->TXBRP & 1u) mcan_cancel_tx_buf_send_request(hw, 0);
        return;
    }
    if (recovery->failed) return;
    if (recovery->waiting_join) {
        if (!(hw->PSR & MCAN_PSR_BO_MASK) && !(hw->CCCR & MCAN_CCCR_INIT_MASK)) {
            /* No pending TX was allowed before INIT exit, so no cached motion
             * can transmit on recovery. Discard pre-admission RX as well. */
            if (hw->TXBRP & 1u) { recovery->failed = true; mcan_enter_init_mode(hw); return; }
            recovery_flush_rx(bus);
            recovery->active = false;
            return;
        }
        if (now < recovery->next_request_us) return;
        if (recovery->attempts >= 3u) {
            recovery->failed = true;
            mcan_enter_init_mode(hw); /* Latched offline until explicit board reset. */
            return;
        }
        mcan_enter_init_mode(hw);
        recovery->waiting_join = false;
        recovery->prepare_deadline_us = now + 100000u;
        return;
    }
    /* Split SDK mcan_recover_from_busoff's blocking INIT waits across visits. */
    if (!(hw->CCCR & MCAN_CCCR_INIT_MASK) || (hw->TXBRP & 1u)) {
        if (hw->TXBRP & 1u) mcan_cancel_tx_buf_send_request(hw, 0);
        if (now >= recovery->prepare_deadline_us) {
            recovery->failed = true;
            mcan_enter_init_mode(hw);
        }
        return;
    }
    if (now < recovery->next_request_us) return;
    recovery_flush_rx(bus);
    mcan_clear_interrupt_flags(hw, UINT32_MAX);
    mcan_enter_normal_mode(hw); /* One register request, no polling loop. */
    ++recovery->attempts;
    recovery->waiting_join = true;
    recovery->next_request_us = now + 100000u;
}
void gw_port_drain_diagnostics(void)
{
    static uint32_t previous_rx_overflow[2], previous_imu_error, previous_tactile_error[2][2], previous_force_error;
    static gw_board_diag_t classified;
    gw_board_diag_t diag;
    uint32_t highwater[2];
    uint64_t now = gw_port_now_us();
    can_recovery_service(0, now);
    can_recovery_service(1, now);
    gw_irq_key_t key = gw_port_lock();
    memcpy(&diag, (const void *)&gw_board_diag, sizeof(diag));
    highwater[0] = rx_highwater[0]; highwater[1] = rx_highwater[1];
    gw_port_unlock(key);
    gw_stats.input_crc_error[GW_FORCE] += diag.force_crc_error - classified.force_crc_error;
    gw_stats.input_format_error[GW_FORCE] += diag.force_bad_frame - classified.force_bad_frame;
    gw_stats.input_format_error[GW_IMU] += diag.imu_invalid - classified.imu_invalid;
    gw_stats.input_fifo_overflow[GW_IMU] += diag.imu_fifo_overflow - classified.imu_fifo_overflow;
    gw_stats.input_loss_unknown[GW_IMU] += diag.imu_fifo_overflow - classified.imu_fifo_overflow;
    gw_stats.input_fifo_overflow[GW_FORCE] += diag.uart_overflow - classified.uart_overflow;
    gw_stats.input_loss_unknown[GW_FORCE] += diag.uart_loss_unknown - classified.uart_loss_unknown;
    gw_stats.crc_errors += diag.force_crc_error - classified.force_crc_error;
    gw_stats.bus_off[1] += diag.bus_off[1] - classified.bus_off[1];
    for (unsigned p = 0; p < 2; ++p) {
        /* Legacy tactile driver has one combined CRC count per physical device;
         * do not invent array-versus-sum attribution. Preserve aggregate count. */
        gw_stats.crc_errors += diag.tactile_crc_error[p] - classified.tactile_crc_error[p];
        if (highwater[p] > gw_stats.rx_highwater[p]) gw_stats.rx_highwater[p] = highwater[p];
    }
    classified = diag;
    /* Only COMM calls application functions. SENSOR and ISRs update counters. */
    for (unsigned bus = 0; bus < 2; ++bus) {
        uint32_t count = diag.can_rx_overflow[bus];
        if (count != previous_rx_overflow[bus]) { previous_rx_overflow[bus] = count; gw_app_rx_overflow(bus); }
    }
    uint32_t imu_error = diag.imu_io_error + diag.imu_invalid + diag.imu_fifo_overflow;
    if (imu_error != previous_imu_error) { previous_imu_error = imu_error; gw_app_sensor_error(GW_IMU); }
    for (unsigned p = 0; p < 2; ++p) {
        uint32_t error = diag.tactile_array_error[p];
        if (error != previous_tactile_error[p][0]) {
            previous_tactile_error[p][0] = error;
            gw_app_sensor_error(p ? GW_TACT2_ARRAY : GW_TACT1_ARRAY);
        }
        error = diag.tactile_sum_error[p];
        if (error != previous_tactile_error[p][1]) {
            previous_tactile_error[p][1] = error;
            gw_app_sensor_error(p ? GW_TACT2_SUM : GW_TACT1_SUM);
        }
    }
    uint32_t force_error = diag.force_crc_error + diag.force_bad_frame +
                           diag.uart_error + diag.uart_overflow + diag.uart_dma_error + diag.uart_loss_unknown;
    if (force_error != previous_force_error) { previous_force_error = force_error; gw_app_sensor_error(GW_FORCE); }
}
void gw_port_idle(void) { __asm volatile("wfi"); }
