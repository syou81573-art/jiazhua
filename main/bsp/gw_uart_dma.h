#ifndef GW_UART_DMA_H
#define GW_UART_DMA_H

#include <stdbool.h>
#include <stdint.h>

/* UART2 RX owns HDMA channel 4; SPI0/SPI3 own channels 0..3. UART TX is
 * deliberately independent: the BSP retains PIO TX, TEMT and RS485 DE.
 * Configure UART2 for 8N1, DMA enabled, RX trigger not_empty before init.
 * Enable only UART line-status IRQ; no other code may consume UART2 RBR.
 * The BSP owns the shared HDMA ISR and IRQ enable/FreeRTOS notification. */
#define GW_UART_DMA_CHANNEL 4u
#define GW_UART_DMA_RING_BYTES 2048u

typedef struct {
    uint64_t bytes_observed, bytes_popped, bytes_discarded;
    uint64_t last_activity_us;
    uint32_t full_events, half_events, overflow_events, metadata_overflow_events;
    uint32_t unknown_loss_events, dma_errors, uart_errors, loss_epoch, highwater;
    bool initialized, ready, fault;
} gw_uart_dma_status_t;

/* Boot-only; never resets the shared controller or reuses a faulted DMA area. */
bool gw_uart_dma_init(uint32_t baud);
/* SENSOR task calls at least once per 250 us service pass. There is no UART
 * hardware IDLE interrupt on HPM6200. Polling exposes partial DMA blocks. */
void gw_uart_dma_poll(uint64_t now_us);
/* SENSOR-only consumer. Time is the observation time of this byte's span,
 * not a sensor sampling time; retain GW_SAMPLE_TIME_APPROX in the parser.
 * A loss_epoch change requires dropping any partial protocol frame. */
bool gw_uart_dma_pop(uint8_t *byte, uint64_t *observed_us);
/* Includes unread DMA data, UART RX DR, hardware faults and bus quiet time.
 * Caller additionally checks TX/DE while holding its own short IRQ lock. */
bool gw_uart_dma_idle_for(uint64_t now_us, uint32_t quiet_us);
/* Bounded ISR work, no parsing, blocking, allocation or OS calls. Consume
 * only channel 4 status. A true return requests a SENSOR task notification. */
bool gw_uart_dma_irq(void);
bool gw_uart_dma_uart_irq(void);
/* UART LSR is read-to-clear for RX errors. The BSP TX/TEMT service must use
 * this single read, rather than clearing RX errors via uart_get_status().
 * Returns the complete LSR, preserving THRE/TEMT for the TX caller. */
uint32_t gw_uart_dma_line_status(uint64_t now_us);
void gw_uart_dma_status(gw_uart_dma_status_t *out);

#endif
