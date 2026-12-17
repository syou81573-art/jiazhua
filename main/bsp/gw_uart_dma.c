#include "gw_uart_dma.h"
#include "gw_port.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_dma_drv.h"
#include "hpm_dmamux_drv.h"
#include "hpm_uart_drv.h"
#include <string.h>

#define RX_CHANNEL_MASK (1u << GW_UART_DMA_CHANNEL)
#define RX_IRQS DMA_CHANNEL_IRQ_STATUS(GW_UART_DMA_CHANNEL)
#define RX_TC DMA_CHANNEL_IRQ_STATUS_TC(GW_UART_DMA_CHANNEL)
#define RX_DMA_ERRORS (DMA_CHANNEL_IRQ_STATUS_ERROR(GW_UART_DMA_CHANNEL) | \
                       DMA_CHANNEL_IRQ_STATUS_ABORT(GW_UART_DMA_CHANNEL))
#define RX_UART_ERRORS (UART_LSR_OE_MASK | UART_LSR_PE_MASK | UART_LSR_FE_MASK | UART_LSR_LBREAK_MASK)
#define RX_MASK (GW_UART_DMA_RING_BYTES - 1u)
/* A consumer is never allowed this close to the producer lapping it.
 * At 460800 baud the margin is 1.39 ms, much longer than the short IRQ lock
 * containing a coherent snapshot and one byte copy. DMA itself is not stopped. */
#define RX_GUARD_BYTES 64u
#define RX_SPANS 256u

ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(HPM_L1C_CACHELINE_SIZE)
static uint8_t rx_ring[GW_UART_DMA_RING_BYTES];
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(DMA_LINKED_DESCRIPTOR_ALIGN)
static dma_linked_descriptor_t descriptors[2];
extern uint8_t __noncacheable_start__[], __noncacheable_end__[];

typedef struct { uint64_t end, observed_us; } rx_span_t;
/* CPU-only metadata. Retaining a timestamp for each observed span avoids
 * assigning a fresh timestamp to old bytes left behind by a delayed parser. */
static rx_span_t spans[RX_SPANS];
static unsigned span_head, span_tail, span_count;
static uint64_t produced, consumed, last_observation_us;
static uint32_t previous_position, configured_baud;
static bool pending_line_gap, consumer_gap;
static gw_uart_dma_status_t state;

static void dma_fence(void) { __asm volatile("fence iorw,iorw" ::: "memory"); }

static bool noncacheable(const void *p, unsigned size, unsigned alignment)
{
    uintptr_t start = (uintptr_t)p;
    return start >= (uintptr_t)__noncacheable_start__ &&
        start + size <= (uintptr_t)__noncacheable_end__ && !(start & (alignment - 1u));
}

/* Missing SAMPLE counts cannot be inferred from missing UART bytes. Keep
 * unknown_loss as an event counter, not a fabricated number of lost samples. */
static void discard_locked(uint64_t now_us, bool overflow, bool metadata)
{
    state.bytes_discarded += produced - consumed;
    consumed = produced;
    span_head = span_tail = span_count = 0;
    ++state.loss_epoch;
    ++state.unknown_loss_events;
    if (overflow) ++state.overflow_events;
    if (metadata) ++state.metadata_overflow_events;
    state.last_activity_us = now_us;
    pending_line_gap = false;
    consumer_gap = true;
}

static uint32_t line_status_locked(uint64_t now_us)
{
    uint32_t lsr = uart_get_status(HPM_UART2);
    if (lsr & (UART_LSR_DR_MASK | RX_UART_ERRORS)) state.last_activity_us = now_us;
    if (lsr & RX_UART_ERRORS) {
        ++state.uart_errors;
        pending_line_gap = true;
    }
    return lsr;
}

static void fault_locked(uint64_t now_us, uint32_t flags)
{
    dma_clear_irq_status(HPM_HDMA, flags & RX_IRQS);
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, GW_UART_DMA_CHANNEL),
                  HPM_DMA_SRC_UART2_RX, false);
    dma_disable_channel_interrupt(HPM_HDMA, GW_UART_DMA_CHANNEL, DMA_INTERRUPT_MASK_ALL);
    dma_disable_channel(HPM_HDMA, GW_UART_DMA_CHANNEL);
    /* No restart/reallocation: even an in-flight DMA beat still references
     * this permanent private array. Faulted RX must never qualify as idle. */
    state.ready = false;
    state.fault = true;
    ++state.dma_errors;
    discard_locked(now_us, false, false);
}

/* All callers hold the same short machine-IRQ lock, including the ISR.
 * Reading status before/after TRANSIZE avoids pairing a pre-wrap cursor with
 * a post-wrap TC. Only flags actually observed are W1C-cleared. Two linked
 * descriptors each target the SAME ring, as in the SDK UART-circle example;
 * no racing combination of LLP and a half-buffer remaining count is needed. */
static bool refresh_locked(uint64_t now_us, uint32_t *lsr_out)
{
    if (!state.ready) return false;
    uint32_t lsr = line_status_locked(now_us);
    if (lsr_out) *lsr_out = lsr;
    uint32_t flags = 0, remaining = 0;
    bool coherent = false;
    for (unsigned tries = 0; tries < 3; ++tries) {
        uint32_t before = dma_get_irq_status(HPM_HDMA) & RX_IRQS;
        remaining = dma_get_remaining_transfer_size(HPM_HDMA, GW_UART_DMA_CHANNEL);
        flags = dma_get_irq_status(HPM_HDMA) & RX_IRQS;
        if (flags & RX_DMA_ERRORS) { fault_locked(now_us, flags); return false; }
        /* TRANSIZE=0 is a brief descriptor reload boundary; defer instead of
         * guessing whether the next transfer has started. Never busy-wait. */
        if (before == flags && remaining && remaining <= GW_UART_DMA_RING_BYTES) {
            coherent = true;
            break;
        }
    }
    if (!coherent) return false;
    uint32_t position = GW_UART_DMA_RING_BYTES - remaining;
    if (position < previous_position && !(flags & RX_TC)) return false;
    uint32_t delta = position + ((flags & RX_TC) ? GW_UART_DMA_RING_BYTES : 0u) - previous_position;

    /* TC is a sticky bit, not an interrupt counter. If interrupts/polling
     * were absent long enough for another complete ring to fit on the wire,
     * its lap count is unknowable. Detect this and discard, never silently
     * present overwritten bytes as new samples. 8N1, +10% rate tolerance and
     * 32 bytes of UART/DMA in-flight slack form a conservative upper bound. */
    bool unknown_wrap = false;
    if (flags & RX_TC) {
        uint64_t elapsed = now_us >= last_observation_us ? now_us - last_observation_us : UINT64_MAX;
        uint64_t max_bytes = elapsed > 100000000u ? UINT64_MAX :
            (elapsed * configured_baud * 110u + 999999999u) / 1000000000u + 32u;
        unknown_wrap = max_bytes >= (uint64_t)delta + GW_UART_DMA_RING_BYTES;
    }
    if (flags) dma_clear_irq_status(HPM_HDMA, flags);
    if (flags & RX_TC) ++state.full_events;
    previous_position = position;
    last_observation_us = now_us;
    if (delta) {
        uint64_t old_produced = produced;
        produced += delta;
        state.bytes_observed += delta;
        state.half_events += (uint32_t)(produced / (GW_UART_DMA_RING_BYTES / 2u) -
                                       old_produced / (GW_UART_DMA_RING_BYTES / 2u));
        state.last_activity_us = now_us;
    }
    uint64_t pending = produced - consumed;
    uint32_t depth = pending > GW_UART_DMA_RING_BYTES ? GW_UART_DMA_RING_BYTES : (uint32_t)pending;
    if (depth > state.highwater) state.highwater = depth;
    if (unknown_wrap || pending_line_gap) {
        discard_locked(now_us, pending > GW_UART_DMA_RING_BYTES - RX_GUARD_BYTES, false);
    } else if (pending > GW_UART_DMA_RING_BYTES - RX_GUARD_BYTES) {
        discard_locked(now_us, true, false);
    } else if (delta) {
        if (span_count == RX_SPANS) {
            discard_locked(now_us, true, true);
        } else {
            spans[span_head].end = produced;
            spans[span_head].observed_us = now_us;
            span_head = (span_head + 1u) % RX_SPANS;
            ++span_count;
        }
    }
    dma_fence();
    return true;
}

bool gw_uart_dma_init(uint32_t baud)
{
    if (state.initialized) return state.ready;
    if (!baud || baud > 5000000u ||
        !noncacheable(rx_ring, sizeof(rx_ring), HPM_L1C_CACHELINE_SIZE) ||
        !noncacheable(descriptors, sizeof(descriptors), DMA_LINKED_DESCRIPTOR_ALIGN)) return false;
    clock_add_to_group(clock_hdma, 0);
    if (dma_check_enabled_channel(HPM_HDMA, RX_CHANNEL_MASK)) return false;
    memset(&state, 0, sizeof(state));
    produced = consumed = 0;
    previous_position = 0;
    span_head = span_tail = span_count = 0;
    pending_line_gap = consumer_gap = false;
    configured_baud = baud;
    state.initialized = true;
    state.last_activity_us = last_observation_us = gw_port_now_us();
    dma_channel_config_t cfg = {0};
    dma_default_channel_config(HPM_HDMA, &cfg);
    cfg.src_addr = (uint32_t)(uintptr_t)&HPM_UART2->RBR;
    cfg.src_width = DMA_TRANSFER_WIDTH_BYTE;
    cfg.src_addr_ctrl = DMA_ADDRESS_CONTROL_FIXED;
    cfg.src_mode = DMA_HANDSHAKE_MODE_HANDSHAKE;
    cfg.dst_addr = core_local_mem_to_sys_address(HPM_CORE0, (uint32_t)(uintptr_t)rx_ring);
    cfg.dst_width = DMA_TRANSFER_WIDTH_BYTE;
    cfg.dst_addr_ctrl = DMA_ADDRESS_CONTROL_INCREMENT;
    cfg.dst_mode = DMA_HANDSHAKE_MODE_NORMAL;
    cfg.src_burst_size = DMA_NUM_TRANSFER_PER_BURST_1T;
    cfg.size_in_byte = GW_UART_DMA_RING_BYTES;
    cfg.interrupt_mask = DMA_INTERRUPT_MASK_NONE;
    cfg.linked_ptr = core_local_mem_to_sys_address(HPM_CORE0, (uint32_t)(uintptr_t)&descriptors[1]);
    if (dma_config_linked_descriptor(HPM_HDMA, &descriptors[0], GW_UART_DMA_CHANNEL, &cfg)) goto fail;
    cfg.linked_ptr = core_local_mem_to_sys_address(HPM_CORE0, (uint32_t)(uintptr_t)&descriptors[0]);
    if (dma_config_linked_descriptor(HPM_HDMA, &descriptors[1], GW_UART_DMA_CHANNEL, &cfg)) goto fail;
    dmamux_config(HPM_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(HPM_HDMA, GW_UART_DMA_CHANNEL),
                  HPM_DMA_SRC_UART2_RX, true);
    dma_fence();
    if (dma_setup_channel(HPM_HDMA, GW_UART_DMA_CHANNEL, &cfg, true)) goto fail;
    state.ready = true;
    return true;
fail:
    fault_locked(gw_port_now_us(), dma_get_irq_status(HPM_HDMA) & RX_IRQS);
    return false;
}

void gw_uart_dma_poll(uint64_t now_us)
{
    gw_irq_key_t key = gw_port_lock();
    (void)refresh_locked(now_us, 0);
    gw_port_unlock(key);
}

bool gw_uart_dma_pop(uint8_t *byte, uint64_t *observed_us)
{
    if (!byte || !observed_us) return false;
    gw_irq_key_t key = gw_port_lock();
    /* Do not release the lock between the overwrite guard and the byte read:
     * a higher-priority COMM task could otherwise delay the read by a lap. */
    bool coherent = refresh_locked(gw_port_now_us(), 0);
    /* A loss may happen in the HDMA ISR between two parser calls. End this
     * drain pass before handing out post-gap bytes, so the BSP's next-pass
     * loss_epoch check can reset a partial frame. Never stitch across a gap. */
    if (consumer_gap) {
        consumer_gap = false;
        gw_port_unlock(key);
        return false;
    }
    if (!coherent || consumed == produced || !span_count) {
        gw_port_unlock(key);
        return false;
    }
    *byte = rx_ring[(unsigned)consumed & RX_MASK];
    *observed_us = spans[span_tail].observed_us;
    ++consumed;
    ++state.bytes_popped;
    if (consumed == spans[span_tail].end) {
        span_tail = (span_tail + 1u) % RX_SPANS;
        --span_count;
    }
    gw_port_unlock(key);
    return true;
}

bool gw_uart_dma_idle_for(uint64_t now_us, uint32_t quiet_us)
{
    gw_irq_key_t key = gw_port_lock();
    uint32_t lsr = 0;
    bool idle = refresh_locked(now_us, &lsr) && consumed == produced &&
        !(lsr & UART_LSR_DR_MASK) && now_us >= state.last_activity_us &&
        now_us - state.last_activity_us >= quiet_us;
    gw_port_unlock(key);
    return idle;
}

bool gw_uart_dma_irq(void)
{
    gw_irq_key_t key = gw_port_lock();
    bool event = (dma_get_irq_status(HPM_HDMA) & RX_IRQS) != 0;
    if (event && state.ready) (void)refresh_locked(gw_port_now_us(), 0);
    else if (event) dma_clear_irq_status(HPM_HDMA, dma_get_irq_status(HPM_HDMA) & RX_IRQS);
    gw_port_unlock(key);
    return event;
}

bool gw_uart_dma_uart_irq(void)
{
    gw_irq_key_t key = gw_port_lock();
    uint32_t before = state.uart_errors;
    if (state.ready) (void)refresh_locked(gw_port_now_us(), 0);
    else (void)uart_get_status(HPM_UART2); /* clear a pending line-status cause */
    bool event = state.uart_errors != before;
    gw_port_unlock(key);
    return event;
}

uint32_t gw_uart_dma_line_status(uint64_t now_us)
{
    gw_irq_key_t key = gw_port_lock();
    uint32_t status = line_status_locked(now_us);
    gw_port_unlock(key);
    return status;
}

void gw_uart_dma_status(gw_uart_dma_status_t *out)
{
    if (!out) return;
    gw_irq_key_t key = gw_port_lock();
    *out = state;
    gw_port_unlock(key);
}
