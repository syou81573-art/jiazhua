#ifndef FORCE485_PROTOCOL_H
#define FORCE485_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>

#define FORCE485_REPLY_SIZE 29u
enum { FORCE485_OK = 0, FORCE485_BAD_FRAME = -1,
       FORCE485_BAD_CRC = -2, FORCE485_NONFINITE = -3 };
uint16_t force485_crc(const uint8_t *data, size_t length);
void force485_request(uint8_t station, uint8_t request[8]);
/* 29-byte function-04 reply, six big-endian IEEE754 floats, CRC low byte first.
 * Positive return values are Modbus exception codes. Output is unchanged on error. */
int force485_decode(const uint8_t *data, size_t length, uint8_t station, float values[6]);
#endif
