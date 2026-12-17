#ifndef GW_UART_DMA_H
#define GW_UART_DMA_H

#include <stdbool.h>
#include <stdint.h>

/* Historical API filename retained. UART2 uses FIFO RX IRQ and a static ring.
 * BSP owns TX/TEMT/DE; configure 8N1 with DMA disabled and enable RX/line IRQs. */
#define GW_UART_DMA_CHANNEL 4u
#define GW_UART_DMA_RING_BYTES 2048u

typedef struct {
    uint64_t bytes_observed, bytes_popped, bytes_discarded;
    uint64_t last_activity_us;
    uint32_t full_events, half_events, overflow_events, metadata_overflow_events;
    uint32_t unknown_loss_events, dma_errors, uart_errors, loss_epoch, highwater;
    bool initialized, ready, fault;
} gw_uart_dma_status_t;

/* Boot-only ring initialization. */
bool gw_uart_dma_init(uint32_t baud);
/* SENSOR fallback FIFO drain; normal data arrives through the UART ISR. */
void gw_uart_dma_poll(uint64_t now_us);
/* SENSOR-only consumer. Time is the observation time of this byte's span,
 * not a sensor sampling time; retain GW_SAMPLE_TIME_APPROX in the parser.
 * A loss_epoch change requires dropping any partial protocol frame. */
bool gw_uart_dma_pop(uint8_t *byte, uint64_t *observed_us);
/* Includes unread ring data, UART RX DR and bus quiet time.
 * Caller additionally checks TX/DE while holding its own short IRQ lock. */
bool gw_uart_dma_idle_for(uint64_t now_us, uint32_t quiet_us);
/* Bounded FIFO drain; true requests SENSOR notification. HDMA hook is empty. */
bool gw_uart_dma_irq(void);
bool gw_uart_dma_uart_irq(void);
/* UART LSR is read-to-clear for RX errors. The BSP TX/TEMT service must use
 * this single read, rather than clearing RX errors via uart_get_status().
 * Returns the complete LSR, preserving THRE/TEMT for the TX caller. */
uint32_t gw_uart_dma_line_status(uint64_t now_us);
void gw_uart_dma_status(gw_uart_dma_status_t *out);

#endif
