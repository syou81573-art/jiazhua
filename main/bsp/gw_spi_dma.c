#include "gw_spi_dma.h"
#include "gw_board_config.h"
#include "gw_port.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_spi_drv.h"
#include "hpm_dma_drv.h"
#include "hpm_dmamux_drv.h"
#include "hpm_interrupt.h"
#include <string.h>

#define SPI_BUFFER_BYTES 512u
#define SPI_IRQS (spi_end_int | spi_rx_fifo_overflow_int | spi_tx_fifo_underflow_int)
#define SPI_ERRORS (spi_rx_fifo_overflow_int | spi_tx_fifo_underflow_int)
#define DMA_OWNED_CHANNELS 0x0fu
#define DMA_OWNED_FLAGS (DMA_CHANNEL_IRQ_STATUS(0) | DMA_CHANNEL_IRQ_STATUS(1) | \
                         DMA_CHANNEL_IRQ_STATUS(2) | DMA_CHANNEL_IRQ_STATUS(3))
#define TRANSFER_MARGIN_US 2000u
#define CANCEL_TIMEOUT_US 1000u

/* SDK HPM6200/HPM6280 ram.ld maps .noncacheable.bss into AXI SRAM at
 * 0x01080000. A caller's buffer may be in core-local RAM or on the task stack;
 * it is NEVER exposed to DMA. Half-duplex permits one staging buffer per SPI.
 * 64-byte alignment also keeps future cache maintenance on private lines. */
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(HPM_L1C_CACHELINE_SIZE)
static uint8_t staging[2][SPI_BUFFER_BYTES];
extern uint8_t __noncacheable_start__[], __noncacheable_end__[];

typedef struct {
    SPI_Type *hw;
    uint32_t hz;
    uint8_t rx_channel, tx_channel;
    StaticSemaphore_t semaphore_storage;
    SemaphoreHandle_t semaphore;
    volatile uint32_t dma_events, spi_events;
    volatile uint8_t active_channel;
    volatile bool active;
    gw_spi_dma_status_t status;
} spi_bus_t;

static spi_bus_t buses[2] = {
    {.hw = HPM_SPI0, .hz = GW_TACTILE_SPI_HZ, .rx_channel = 0, .tx_channel = 1},
    {.hw = HPM_SPI3, .hz = GW_IMU_SPI_HZ, .rx_channel = 2, .tx_channel = 3}
};
static bool initialized;

static int bus_index(unsigned bus) { return bus == 0 ? 0 : bus == 3 ? 1 : -1; }
static void dma_fence(void) { __asm volatile("fence iorw,iorw" ::: "memory"); }

/* Task-side sampling and IRQ-side sampling share the W1C flags. The task
 * disables IRQs for these few register accesses, so an event cannot be lost
 * between sampling and clearing. Neither path consumes another module's bits. */
static void collect_events(spi_bus_t *bus)
{
    uint32_t flags = dma_get_irq_status(HPM_HDMA) & DMA_CHANNEL_IRQ_STATUS(bus->active_channel);
    if (flags) {
        bus->dma_events |= flags;
        dma_clear_irq_status(HPM_HDMA, flags);
    }
    flags = spi_get_interrupt_status(bus->hw) & SPI_IRQS;
    if (flags) {
        bus->spi_events |= flags;
        spi_clear_interrupt_status(bus->hw, flags);
    }
}

void gw_spi_dma_irq(void)
{
    uint32_t flags = dma_get_irq_status(HPM_HDMA) & DMA_OWNED_FLAGS;
    if (!flags) return;
    dma_clear_irq_status(HPM_HDMA, flags);
    BaseType_t wake = pdFALSE;
    for (unsigned i = 0; i < 2; ++i) {
        spi_bus_t *bus = &buses[i];
        uint32_t event = flags & DMA_CHANNEL_IRQ_STATUS(bus->active_channel);
        if (bus->active && event) {
            bus->dma_events |= event;
            (void)xSemaphoreGiveFromISR(bus->semaphore, &wake);
        }
    }
    portYIELD_FROM_ISR(wake);
}

static void spi_irq(spi_bus_t *bus)
{
    uint32_t flags = spi_get_interrupt_status(bus->hw) & SPI_IRQS;
    if (!flags) return;
    spi_clear_interrupt_status(bus->hw, flags);
    if (bus->active) {
        BaseType_t wake = pdFALSE;
        bus->spi_events |= flags;
        (void)xSemaphoreGiveFromISR(bus->semaphore, &wake);
        portYIELD_FROM_ISR(wake);
    }
}
SDK_DECLARE_EXT_ISR_M(IRQn_SPI0, gw_spi0_dma_isr)
void gw_spi0_dma_isr(void) { spi_irq(&buses[0]); }
SDK_DECLARE_EXT_ISR_M(IRQn_SPI3, gw_spi3_dma_isr)
void gw_spi3_dma_isr(void) { spi_irq(&buses[1]); }

bool gw_spi_dma_init(void)
{
    if (initialized) return true;
    uintptr_t start = (uintptr_t)&staging[0][0];
    uintptr_t end = start + sizeof(staging);
    if (start < (uintptr_t)__noncacheable_start__ || end > (uintptr_t)__noncacheable_end__ ||
        (start & (HPM_L1C_CACHELINE_SIZE - 1u))) return false;
    clock_add_to_group(clock_hdma, 0);
    /* Reinitializing an active/unknown owner would violate buffer ownership. */
    if (dma_check_enabled_channel(HPM_HDMA, DMA_OWNED_CHANNELS)) return false;
    for (unsigned i = 0; i < 2; ++i) {
        spi_bus_t *bus = &buses[i];
        bus->semaphore = xSemaphoreCreateBinaryStatic(&bus->semaphore_storage);
        if (!bus->semaphore) return false;
        spi_disable_dma(bus->hw, spi_tx_dma_enable | spi_rx_dma_enable);
        spi_disable_interrupt(bus->hw, SPI_IRQS);
        spi_clear_interrupt_status(bus->hw, SPI_IRQS);
        dma_disable_channel_interrupt(HPM_HDMA, bus->rx_channel, DMA_INTERRUPT_MASK_ALL);
        dma_disable_channel_interrupt(HPM_HDMA, bus->tx_channel, DMA_INTERRUPT_MASK_ALL);
        dma_clear_irq_status(HPM_HDMA, DMA_CHANNEL_IRQ_STATUS(bus->rx_channel) |
                                      DMA_CHANNEL_IRQ_STATUS(bus->tx_channel));
        bus->status.initialized = true;
    }
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, 0), HPM_DMA_SRC_SPI0_RX, true);
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, 1), HPM_DMA_SRC_SPI0_TX, true);
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, 2), HPM_DMA_SRC_SPI3_RX, true);
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, 3), HPM_DMA_SRC_SPI3_TX, true);
    intc_m_enable_irq_with_priority(IRQn_SPI0, 3);
    intc_m_enable_irq_with_priority(IRQn_SPI3, 3);
    initialized = true;
    return true;
}

/* Acknowledged termination AND CHEN=0 are required before the static staging
 * buffer is reusable. Merely clearing ENABLE is not cancellation. If hardware
 * does not retire, quarantine the whole SPI and keep its buffer forever;
 * the caller can still return safely because DMA never references its memory. */
static bool cancel_transfer(spi_bus_t *bus, bool armed)
{
    uint8_t ch = bus->active_channel;
    uint32_t mask = 1u << ch;
    gw_irq_key_t key = gw_port_lock();
    spi_disable_dma(bus->hw, spi_tx_dma_enable | spi_rx_dma_enable);
    spi_disable_interrupt(bus->hw, SPI_IRQS);
    collect_events(bus);
    if (armed && dma_check_enabled_channel(HPM_HDMA, mask)) {
        /* CHABORT is WO: use a masked WRITE, not the SDK helper's |= read-
         * modify-write. In particular never accidentally abort UART channel 4. */
        HPM_HDMA->CHABORT = DMA_CHABORT_CHABORT_SET(mask);
        dma_fence();
    }
    gw_port_unlock(key);
    uint64_t until = gw_port_now_us() + CANCEL_TIMEOUT_US;
    bool retired;
    do {
        key = gw_port_lock();
        collect_events(bus);
        retired = !dma_check_enabled_channel(HPM_HDMA, mask) &&
                  (!armed || (bus->dma_events & DMA_CHANNEL_IRQ_STATUS(ch)) != 0);
        gw_port_unlock(key);
        if (retired) break;
        if (gw_port_now_us() >= until) break;
        (void)xSemaphoreTake(bus->semaphore, 1);
    } while (true);
    key = gw_port_lock();
    dma_disable_channel_interrupt(HPM_HDMA, ch, DMA_INTERRUPT_MASK_ALL);
    bus->active = false;
    gw_port_unlock(key);
    if (!retired) return false;
    dma_fence();
    bus->hw->CTRL |= spi_reset_all;
    return spi_poll_reset_complete(bus->hw, spi_reset_all, HPM_SPI_DRV_DEFAULT_RETRY_COUNT) == status_success;
}

static int transfer(unsigned bus_number, const uint8_t *tx, uint8_t *rx, size_t length)
{
    int i = bus_index(bus_number);
    if (i < 0 || !initialized || !length || length > SPI_BUFFER_BYTES || (!tx && !rx) ||
        (tx && rx) || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) return -1;
    spi_bus_t *bus = &buses[i];
    uint8_t ch = tx ? bus->tx_channel : bus->rx_channel;
    gw_irq_key_t key = gw_port_lock();
    if (bus->status.busy || bus->status.quarantined) { gw_port_unlock(key); return -1; }
    bus->status.busy = true;
    /* An unknown active channel is never overwritten, including the opposite
     * direction sharing the same staging buffer. */
    if (dma_check_enabled_channel(HPM_HDMA, (1u << bus->rx_channel) | (1u << bus->tx_channel))) {
        bus->status.quarantined = true;
        bus->status.busy = false;
        ++bus->status.cancel_faults;
        ++bus->status.errors;
        gw_port_unlock(key);
        return -1;
    }
    bus->active_channel = ch;
    bus->dma_events = bus->spi_events = 0;
    spi_disable_dma(bus->hw, spi_tx_dma_enable | spi_rx_dma_enable);
    spi_disable_interrupt(bus->hw, SPI_IRQS);
    spi_clear_interrupt_status(bus->hw, SPI_IRQS);
    dma_clear_irq_status(HPM_HDMA, DMA_CHANNEL_IRQ_STATUS(ch));
    gw_port_unlock(key);
    while (xSemaphoreTake(bus->semaphore, 0) == pdTRUE) { }
    if (tx) memcpy(staging[i], tx, length);

    dma_channel_config_t config = {0};
    dma_default_channel_config(HPM_HDMA, &config);
    config.src_width = DMA_TRANSFER_WIDTH_BYTE;
    config.dst_width = DMA_TRANSFER_WIDTH_BYTE;
    config.size_in_byte = (uint32_t)length;
    config.src_addr = (uint32_t)(uintptr_t)(tx ? (void *)staging[i] : (void *)&bus->hw->DATA);
    config.dst_addr = (uint32_t)(uintptr_t)(tx ? (void *)&bus->hw->DATA : (void *)staging[i]);
    if (tx) {
        config.dst_mode = DMA_HANDSHAKE_MODE_HANDSHAKE;
        config.dst_addr_ctrl = DMA_ADDRESS_CONTROL_FIXED;
    } else {
        config.src_mode = DMA_HANDSHAKE_MODE_HANDSHAKE;
        config.src_addr_ctrl = DMA_ADDRESS_CONTROL_FIXED;
    }
    /* The SDK master-default helper leaves slave_config untouched, while
     * spi_control_init still reads slave_data_only for master transfers. */
    spi_control_config_t control = {0};
    spi_master_get_default_control_config(&control);
    control.master_config.cmd_enable = false;
    control.master_config.addr_enable = false;
    control.common_config.tx_dma_enable = tx != NULL;
    control.common_config.rx_dma_enable = rx != NULL;
    control.common_config.trans_mode = tx ? spi_trans_write_only : spi_trans_read_only;

    bool armed = false, success = false, timed_out = false;
    uint64_t until = gw_port_now_us() +
                     ((uint64_t)length * 8000000u + bus->hz - 1u) / bus->hz + TRANSFER_MARGIN_US;
    dma_fence();
    key = gw_port_lock();
    bus->active = true;
    hpm_stat_t result = dma_setup_channel(HPM_HDMA, ch, &config, true);
    armed = result == status_success;
    if (armed) spi_enable_interrupt(bus->hw, spi_end_int |
                                  (tx ? spi_tx_fifo_underflow_int : spi_rx_fifo_overflow_int));
    gw_port_unlock(key);
    if (armed) result = spi_setup_dma_transfer(bus->hw, &control, NULL, NULL,
                                              tx ? (uint32_t)length : 0, rx ? (uint32_t)length : 0);
    if (result == status_success) {
        for (;;) {
            key = gw_port_lock();
            collect_events(bus);
            bool error = (bus->dma_events & (DMA_CHANNEL_IRQ_STATUS_ERROR(ch) |
                                            DMA_CHANNEL_IRQ_STATUS_ABORT(ch))) ||
                         (bus->spi_events & SPI_ERRORS);
            success = !error && (bus->dma_events & DMA_CHANNEL_IRQ_STATUS_TC(ch)) &&
                      (bus->spi_events & spi_end_int) &&
                      !dma_check_enabled_channel(HPM_HDMA, 1u << ch) && !spi_is_active(bus->hw);
            gw_port_unlock(key);
            if (success || error) break;
            if (gw_port_now_us() >= until) { timed_out = true; break; }
            /* IRQs normally wake immediately, including sub-tick IMU transfers.
             * One-tick fallback catches missing IRQs and bounds timeout overshoot
             * to one tick (currently 250 us) plus higher-priority task runtime. */
            (void)xSemaphoreTake(bus->semaphore, 1);
        }
    }
    if (success) {
        key = gw_port_lock();
        spi_disable_dma(bus->hw, spi_tx_dma_enable | spi_rx_dma_enable);
        spi_disable_interrupt(bus->hw, SPI_IRQS);
        dma_disable_channel_interrupt(HPM_HDMA, ch, DMA_INTERRUPT_MASK_ALL);
        bus->active = false;
        gw_port_unlock(key);
        dma_fence();
        if (rx) memcpy(rx, staging[i], length);
    } else if (!cancel_transfer(bus, armed)) {
        key = gw_port_lock();
        bus->status.quarantined = true;
        ++bus->status.cancel_faults;
        gw_port_unlock(key);
    }
    key = gw_port_lock();
    if (success) ++bus->status.completed;
    else ++bus->status.errors;
    if (timed_out) ++bus->status.timeouts;
    bus->status.busy = false;
    gw_port_unlock(key);
    return success ? 0 : -1;
}

int gw_spi_dma_write(unsigned bus, const uint8_t *data, size_t length)
{ return transfer(bus, data, NULL, length); }
int gw_spi_dma_read(unsigned bus, uint8_t *data, size_t length)
{ return transfer(bus, NULL, data, length); }
bool gw_spi_dma_status(unsigned bus, gw_spi_dma_status_t *out)
{
    int i = bus_index(bus);
    if (i < 0 || !out) return false;
    gw_irq_key_t key = gw_port_lock();
    *out = buses[i].status;
    gw_port_unlock(key);
    return true;
}
