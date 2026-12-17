#ifndef GW_SPI_DMA_H
#define GW_SPI_DMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Historical API filename retained. Implementation uses bounded SDK PIO.
 * Call init after configuring both SPI peripherals, before the scheduler.
 * read/write are half-duplex, SENSOR-task-only, maximum 512 bytes per call.
 * CS selection and the device's inter-transaction delays remain caller-owned. */
bool gw_spi_dma_init(void);
int gw_spi_dma_write(unsigned bus, const uint8_t *data, size_t length);
int gw_spi_dma_read(unsigned bus, uint8_t *data, size_t length);

/* Compatibility hook; no HDMA interrupt is enabled by this implementation. */
void gw_spi_dma_irq(void);

typedef struct {
    uint32_t completed, errors, timeouts, cancel_faults;
    bool initialized, busy, quarantined;
} gw_spi_dma_status_t;
bool gw_spi_dma_status(unsigned bus, gw_spi_dma_status_t *out);

#endif
