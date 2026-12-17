#ifndef GW_SPI_DMA_H
#define GW_SPI_DMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* HPM6264 HDMA channel ownership: SPI0 RX/TX = 0/1; SPI3 RX/TX = 2/3.
 * Channel 4 belongs to UART2. Never reset the shared HDMA controller.
 * Call init after configuring both SPI peripherals, before the scheduler.
 * read/write are half-duplex, SENSOR-task-only, maximum 512 bytes per call.
 * CS selection and the device's inter-transaction delays remain caller-owned. */
bool gw_spi_dma_init(void);
int gw_spi_dma_write(unsigned bus, const uint8_t *data, size_t length);
int gw_spi_dma_read(unsigned bus, uint8_t *data, size_t length);

/* Call from the single shared HDMA ISR. Consumes only channels 0..3 flags.
 * The BSP enables IRQn_HDMA; this module owns SPI0/SPI3 end/error IRQs. */
void gw_spi_dma_irq(void);

typedef struct {
    uint32_t completed, errors, timeouts, cancel_faults;
    bool initialized, busy, quarantined;
} gw_spi_dma_status_t;
bool gw_spi_dma_status(unsigned bus, gw_spi_dma_status_t *out);

#endif
