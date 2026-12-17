#include "force485_protocol.h"
#include <string.h>

uint16_t force485_crc(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xffff;
    while (length--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
    return crc;
}

void force485_request(uint8_t station, uint8_t request[8])
{
    uint8_t body[6] = {0, 0x04, 0, 0, 0, 12};
    body[0] = station;
    memcpy(request, body, 6);
    uint16_t crc = force485_crc(request, 6);
    request[6] = (uint8_t)crc;
    request[7] = (uint8_t)(crc >> 8);
}

int force485_decode(const uint8_t *data, size_t length, uint8_t station, float values[6])
{
    float decoded[6];
    if (!data || !values || !station || station > 247 || length < 5 ||
        data[0] != station) return FORCE485_BAD_FRAME;
    if (!((length == 5 && data[1] == 0x84 && data[2] != 0) ||
          (length == FORCE485_REPLY_SIZE && data[1] == 4 && data[2] == 24)))
        return FORCE485_BAD_FRAME;
    uint16_t crc = force485_crc(data, length - 2);
    if (data[length - 2] != (uint8_t)crc || data[length - 1] != (uint8_t)(crc >> 8))
        return FORCE485_BAD_CRC;
    if (data[1] == 0x84) return data[2];
    for (unsigned i = 0; i < 6; ++i) {
        const uint8_t *p = data + 3 + 4 * i;
        uint32_t bits = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
                        (uint32_t)p[2] << 8 | p[3];
        if ((bits & 0x7f800000u) == 0x7f800000u) return FORCE485_NONFINITE;
        memcpy(&decoded[i], &bits, sizeof(bits));
    }
    memcpy(values, decoded, sizeof(decoded));
    return FORCE485_OK;
}
