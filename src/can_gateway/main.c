/* CAN0 (XT30 host) <-> CAN1 (CN1 motor), preserving CAN data frames.
 * HEM: extended CAN FD 1M/1M, no BRS. No locally generated motor commands.
 * RS485 six-axis polling runs alongside this bridge. */
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_mcan_drv.h"
#include "SEGGER_RTT.h"
#include "force485_app.h"
#include "can_gateway_queue.h"
#include <string.h>
#include <stdio.h>

#define TX_SLOTS 8u
#define ERROR_FLAGS (MCAN_EVENT_ERROR | MCAN_INT_ACCESS_TO_RESERVED_ADDR | \
    MCAN_INT_WATCHDOG_INT | MCAN_INT_ERROR_LOGGING_OVERFLOW | \
    MCAN_INT_BIT_ERROR_CORRECTED | MCAN_INT_MSG_RAM_ACCESS_FAILURE)
typedef struct {
    uint32_t init_result, source_hz, nbtp, dbtp, cccr;
    uint32_t rx, rx_bytes, rx_bad, rx_lost, rx_read_errors;
    uint32_t tx_queued, tx_acked, tx_bytes, tx_failed, tx_submit_errors;
    uint32_t tx_timeout, queue_full, expired, queue_pending, queue_max;
    uint32_t tx_pending, error_events, bus_off_events, cel_peak, tec_max, rec_max;
    uint32_t psr, ecr, last_error_ir, last_error_psr, last_rx_id, last_rx_flags, last_rx_dlc;
} port_diag_t;
typedef struct {
    uint32_t magic, version, size, phase, cpu_hz, max_age_us, service_calls, dropped_lines;
    port_diag_t port[2];
} gateway_diag_t;
__attribute__((section(".fast_ram.bss"))) volatile gateway_diag_t gateway_diag;
static MCAN_Type *const ports[2] = {HPM_MCAN0, HPM_MCAN1};
static gateway_queue_t queues[2]; /* indexed by destination port */
static uint32_t active[2], cancelled[2], tx_bytes[2][TX_SLOTS], core_hz;
static uint64_t received_at[2][TX_SLOTS], max_age;

static int init_port(unsigned p)
{
    MCAN_Type *can = ports[p];
    volatile port_diag_t *d = &gateway_diag.port[p];
    unsigned standby = p ? 23 : 16;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOA, standby, 1);
    HPM_IOC->PAD[p ? IOC_PAD_PA23 : IOC_PAD_PA16].FUNC_CTL = 0;
    clock_name_t clock = p ? clock_can1 : clock_can0;
    int rc = clock_set_source_divider(clock, clk_src_pll0_clk0, 5);
    if (rc) return rc;
    clock_add_to_group(clock, 0);
    d->source_hz = clock_get_frequency(clock);
    if (d->source_hz != 80000000u) return -2;
    mcan_config_t config;
    mcan_get_default_config(can, &config);
    config.use_lowlevel_timing_setting = true;
    /* 80MHz / (4 * (1+15+4)) = 1Mbps; sample point 80% for both phases. */
    config.can_timing = (mcan_bit_timing_param_t){.prescaler=4, .num_seg1=15, .num_seg2=4, .num_sjw=4};
    config.canfd_timing = config.can_timing;
    config.enable_canfd = true;
    config.enable_tdc = false;
    config.enable_non_iso_mode = false;
    config.disable_auto_retransmission = false;
    config.mode = mcan_mode_normal;
    config.all_filters_config.std_id_filter_list.filter_elem_list = NULL;
    config.all_filters_config.std_id_filter_list.mcan_filter_elem_count = 0;
    config.all_filters_config.ext_id_filter_list.filter_elem_list = NULL;
    config.all_filters_config.ext_id_filter_list.mcan_filter_elem_count = 0;
    config.all_filters_config.global_filter_config.accept_non_matching_std_frame_option = MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_IN_RXFIFO0;
    config.all_filters_config.global_filter_config.accept_non_matching_ext_frame_option = MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_IN_RXFIFO0;
    config.all_filters_config.global_filter_config.reject_remote_std_frame = true;
    config.all_filters_config.global_filter_config.reject_remote_ext_frame = true;
    /* Separate 2560-byte RAM per CAN: (8 TX + 24 RX) * 72 = 2304 bytes. */
    memset(&config.ram_config, 0, sizeof(config.ram_config));
    config.ram_config.enable_txbuf = true;
    config.ram_config.txbuf_fifo_or_queue_elem_count = TX_SLOTS;
    config.ram_config.txfifo_or_txqueue_mode = MCAN_TXBUF_OPERATION_MODE_FIFO;
    config.ram_config.txbuf_data_field_size = MCAN_DATA_FIELD_SIZE_64BYTES;
    config.ram_config.rxfifos[0].enable = true;
    config.ram_config.rxfifos[0].elem_count = 24;
    config.ram_config.rxfifos[0].watermark = 12;
    config.ram_config.rxfifos[0].operation_mode = MCAN_FIFO_OPERATION_MODE_BLOCKING;
    config.ram_config.rxfifos[0].data_field_size = MCAN_DATA_FIELD_SIZE_64BYTES;
    if (p) {
        HPM_IOC->PAD[IOC_PAD_PA25].FUNC_CTL = IOC_PA25_FUNC_CTL_MCAN1_TXD;
        HPM_IOC->PAD[IOC_PAD_PA26].FUNC_CTL = IOC_PA26_FUNC_CTL_MCAN1_RXD;
    } else {
        HPM_IOC->PAD[IOC_PAD_PB12].FUNC_CTL = IOC_PB12_FUNC_CTL_MCAN0_TXD;
        HPM_IOC->PAD[IOC_PAD_PB21].FUNC_CTL = IOC_PB21_FUNC_CTL_MCAN0_RXD;
    }
    rc = mcan_init(can, &config, d->source_hz);
    if (rc) return rc;
    d->nbtp = can->NBTP;
    d->dbtp = can->DBTP;
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOA, standby, 0);
    return 0;
}

static void status_and_complete(unsigned p, uint64_t now)
{
    MCAN_Type *can = ports[p];
    volatile port_diag_t *d = &gateway_diag.port[p];
    uint32_t flags = mcan_get_interrupt_flags(can);
    d->psr = can->PSR;
    d->ecr = can->ECR;
    d->cccr = can->CCCR;
    /* This target retains CEL across repeated word reads. Record its peak;
     * summing snapshots would count the same hardware error repeatedly. */
    uint32_t cel = MCAN_ECR_CEL_GET(d->ecr);
    if (cel > d->cel_peak) d->cel_peak = cel;
    uint32_t tec = MCAN_ECR_TEC_GET(d->ecr), rec = MCAN_ECR_REC_GET(d->ecr);
    if (tec > d->tec_max) d->tec_max = tec;
    if (rec > d->rec_max) d->rec_max = rec;
    if (flags & ERROR_FLAGS) {
        ++d->error_events; d->last_error_ir = flags; d->last_error_psr = d->psr;
    }
    if (flags & MCAN_INT_BUS_OFF_STATUS) ++d->bus_off_events;
    if (flags & MCAN_INT_RXFIFO0_MSG_LOST) ++d->rx_lost;
    if (flags) mcan_clear_interrupt_flags(can, flags);
    uint32_t pending = can->TXBRP, sent = can->TXBTO;
    for (unsigned i = 0; i < TX_SLOTS; ++i) {
        uint32_t bit = 1u << i;
        if (!(active[p] & bit)) continue;
        if (!(pending & bit)) {
            if (sent & bit) { ++d->tx_acked; d->tx_bytes += tx_bytes[p][i]; }
            else ++d->tx_failed;
            active[p] &= ~bit; cancelled[p] &= ~bit;
        } else if (!(cancelled[p] & bit) && now - received_at[p][i] >= max_age) {
            mcan_cancel_tx_buf_send_request(can, i);
            cancelled[p] |= bit; ++d->tx_timeout;
        }
    }
}

static void receive_port(unsigned p)
{
    volatile port_diag_t *d = &gateway_diag.port[p];
    unsigned dest = p ^ 1u;
    for (unsigned n = 0; n < 24; ++n) {
        mcan_rx_message_t rx;
        int rc = mcan_read_rxfifo(ports[p], 0, &rx);
        if (rc == status_mcan_rxfifo_empty) break;
        if (rc) { ++d->rx_read_errors; break; }
        ++d->rx;
        gateway_frame_t frame = {0};
        frame.id = rx.use_ext_id ? rx.ext_id : rx.std_id;
        frame.dlc = rx.dlc;
        frame.flags = (rx.use_ext_id ? GATEWAY_EXT : 0) |
            (rx.canfd_frame ? GATEWAY_FD : 0) | (rx.bitrate_switch ? GATEWAY_BRS : 0);
        d->last_rx_id = frame.id; d->last_rx_dlc = frame.dlc; d->last_rx_flags = frame.flags;
        unsigned bytes = gateway_length(frame.dlc);
        d->rx_bytes += bytes;
        if (rx.rtr) { ++d->rx_bad; continue; }
        memcpy(frame.data, rx.data_8, bytes);
        rc = gateway_push(&queues[dest], &frame, hpm_csr_get_core_cycle());
        if (rc == -1) ++d->rx_bad;
        if (rc == -2) ++gateway_diag.port[dest].queue_full;
        if (queues[dest].count > gateway_diag.port[dest].queue_max)
            gateway_diag.port[dest].queue_max = queues[dest].count;
    }
}

static void send_port(unsigned p, uint64_t now)
{
    MCAN_Type *can = ports[p];
    volatile port_diag_t *d = &gateway_diag.port[p];
    d->expired += gateway_expire(&queues[p], now, max_age);
    if ((d->psr & MCAN_PSR_BO_MASK) || (d->cccr & MCAN_CCCR_INIT_MASK) ||
        MCAN_PSR_ACT_GET(d->psr) == mcan_activity_receiver) return;
    for (unsigned n = 0; n < TX_SLOTS && queues[p].count; ++n) {
        if (mcan_is_txfifo_full(can)) break;
        uint32_t slot = mcan_get_txfifo_put_index(can);
        if (slot >= TX_SLOTS || (active[p] & (1u << slot))) break;
        gateway_entry_t *entry = gateway_front(&queues[p]);
        mcan_tx_frame_t tx = {0};
        tx.use_ext_id = !!(entry->frame.flags & GATEWAY_EXT);
        if (tx.use_ext_id) tx.ext_id = entry->frame.id; else tx.std_id = entry->frame.id;
        tx.canfd_frame = !!(entry->frame.flags & GATEWAY_FD);
        tx.bitrate_switch = !!(entry->frame.flags & GATEWAY_BRS);
        tx.dlc = entry->frame.dlc;
        unsigned bytes = gateway_length(tx.dlc);
        memcpy(tx.data_8, entry->frame.data, bytes);
        int rc = mcan_transmit_via_txfifo_nonblocking(can, &tx, &slot);
        if (rc == status_mcan_txfifo_full) break;
        if (!rc) {
            active[p] |= 1u << slot;
            received_at[p][slot] = entry->received;
            tx_bytes[p][slot] = bytes;
            ++d->tx_queued;
        } else { ++d->tx_submit_errors; ++d->tx_failed; }
        gateway_pop(&queues[p]);
        if (rc) break;
    }
}

static void report(void)
{
    for (unsigned p = 0; p < 2; ++p) {
        volatile port_diag_t *d = &gateway_diag.port[p];
        char line[384];
        int n = snprintf(line, sizeof(line), "# GW port=%u rx=%lu tx=%lu pending=%lu drop=%lu expired=%lu fail=%lu timeout=%lu errors=%lu busoff=%lu tec=%lu rec=%lu\r\n",
            p, (unsigned long)d->rx, (unsigned long)d->tx_acked,
            (unsigned long)(d->queue_pending + __builtin_popcount(d->tx_pending)),
            (unsigned long)(d->queue_full + d->rx_lost), (unsigned long)d->expired,
            (unsigned long)d->tx_failed, (unsigned long)d->tx_timeout,
            (unsigned long)d->error_events, (unsigned long)d->bus_off_events,
            (unsigned long)MCAN_ECR_TEC_GET(d->ecr), (unsigned long)MCAN_ECR_REC_GET(d->ecr));
        if (n <= 0 || (size_t)n >= sizeof(line) || SEGGER_RTT_Write(0, line, n) != (unsigned)n)
            ++gateway_diag.dropped_lines;
    }
}

void force485_background_service(void)
{
    if (gateway_diag.phase != 2) return;
    uint64_t now = hpm_csr_get_core_cycle();
    ++gateway_diag.service_calls;
    for (unsigned p = 0; p < 2; ++p) status_and_complete(p, now);
    receive_port(0); receive_port(1);
    for (unsigned p = 0; p < 2; ++p) {
        send_port(p, hpm_csr_get_core_cycle());
        gateway_diag.port[p].queue_pending = queues[p].count;
        gateway_diag.port[p].tx_pending = active[p];
    }
}

int main(void)
{
    int force_rc = force485_app_init();
    core_hz = clock_get_frequency(clock_cpu0);
    gateway_diag.magic = 0x47575459u;
    gateway_diag.version = 1;
    gateway_diag.size = sizeof(gateway_diag);
    gateway_diag.cpu_hz = core_hz;
    gateway_diag.max_age_us = 20000;
    max_age = (uint64_t)core_hz / 50;
    gateway_diag.phase = 1;
    int rc0 = init_port(0), rc1 = init_port(1);
    gateway_diag.port[0].init_result = rc0;
    gateway_diag.port[1].init_result = rc1;
    char banner[160];
    int n = snprintf(banner, sizeof(banner), "# GATEWAY CAN0_XT30 <-> CAN1_CN1 1M/1M SP=80%% init0=%d init1=%d force=%d\r\n", rc0, rc1, force_rc);
    if (n > 0 && (size_t)n < sizeof(banner)) SEGGER_RTT_Write(0, banner, n);
    if (rc0 || rc1) { gateway_diag.phase = 0xeeee; for (;;) { __asm volatile("nop"); } }
    clock_cpu_delay_us(100);
    gateway_diag.phase = 2;
    uint64_t next_report = hpm_csr_get_core_cycle() + core_hz;
    for (;;) {
        uint64_t now = hpm_csr_get_core_cycle();
        force485_background_service();
        force485_app_service();
        if (now >= next_report) { report(); next_report += core_hz; }
    }
}
