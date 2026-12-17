#ifndef JIAZHUA_PLATFORM_H
#define JIAZHUA_PLATFORM_H
#include <stddef.h>
#include <stdint.h>
#include "tactile_config.h"
/* Physical SPI controllers on the custom two-finger gripper PCB. */
#define PLATFORM_TACTILE_BUS 0
#define PLATFORM_IMU_BUS 3
void platform_delay_us(uint32_t us);
void platform_tactile_select(uint8_t address);
void platform_imu_select(int active);
int platform_spi_write(unsigned bus, const uint8_t *data, size_t len);
int platform_spi_read(unsigned bus, uint8_t *data, size_t len);
#endif
