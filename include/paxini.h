#ifndef JIAZHUA_PAXINI_H
#define JIAZHUA_PAXINI_H
#include <stddef.h>
#include <stdint.h>
#include "tactile_config.h"
#define PAXINI_MAX_POINTS 239
#define PAXINI_MAX_BLOCK 480
#define PAXINI_ERR_IO (-1)
#define PAXINI_ERR_CRC (-2)
#define PAXINI_ERR_ARGUMENT (-3)
#define PAXINI_ERR_FRAME (-4)
typedef struct {
    uint8_t status;
    uint8_t resultant[3]; /* Fx/Fy signed 8-bit; Fz unsigned 8-bit */
    uint8_t points[PAXINI_MAX_POINTS * 3];
} paxini_sample_t;
uint8_t paxini_crc(uint8_t seed, const uint8_t *data, size_t len);
int paxini_read_block(uint16_t reg, uint16_t len, uint8_t *data, uint8_t *status);
int paxini_read_sample(uint16_t point_count, paxini_sample_t *sample);
#endif
