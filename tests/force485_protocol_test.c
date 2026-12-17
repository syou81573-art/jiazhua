#include "force485_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void add_crc(uint8_t *data, size_t size)
{
    uint16_t crc = force485_crc(data, size - 2);
    data[size - 2] = (uint8_t)crc;
    data[size - 1] = (uint8_t)(crc >> 8);
}
int main(void)
{
    /* Exact read command and float reply supplied in the sensor manual. */
    const uint8_t request[] = {1, 4, 0, 0, 0, 12, 0xf0, 0x0f};
    const uint8_t example[] = {1,4,24,0x40,6,0x66,0x66,0x40,6,0x66,0x66,
        0x40,5,0xc2,0x8f,0x40,6,0x66,0x66,0x40,6,0x66,0x66,0x40,5,0xc2,0x8f,0xf2,0x0d};
    uint8_t generated[8], frame[29], exception[] = {1,0x84,2,0,0};
    float values[6], saved[6];
    force485_request(1, generated);
    assert(!memcmp(generated, request, 8));
    assert(force485_crc(example, sizeof(example)) == 0);
    assert(force485_decode(example, sizeof(example), 1, values) == FORCE485_OK);
    assert(values[0] > 2.0999f && values[0] < 2.1001f);
    assert(values[2] > 2.0899f && values[2] < 2.0901f);
    assert(values[3] == values[0] && values[5] == values[2]);
    memcpy(saved, values, sizeof(saved));
    memcpy(frame, example, sizeof(frame));
    frame[5] ^= 1;
    assert(force485_decode(frame, sizeof(frame), 1, values) == FORCE485_BAD_CRC);
    assert(!memcmp(values, saved, sizeof(values)));
    for (size_t length = 0; length < sizeof(example); ++length)
        assert(force485_decode(example, length, 1, values) != FORCE485_OK);
    assert(force485_decode(example, sizeof(example), 9, values) == FORCE485_BAD_FRAME);
    assert(force485_decode(NULL, sizeof(example), 1, values) == FORCE485_BAD_FRAME);
    memcpy(frame, example, sizeof(frame));
    frame[3] = 0xc0; frame[4] = 0x20; frame[5] = frame[6] = 0; /* -2.5 */
    add_crc(frame, sizeof(frame));
    assert(force485_decode(frame, sizeof(frame), 1, values) == 0 && values[0] == -2.5f);
    memcpy(saved, values, sizeof(saved));
    frame[3] = 0x7f; frame[4] = 0x80; /* infinity must not be printed as data */
    add_crc(frame, sizeof(frame));
    assert(force485_decode(frame, sizeof(frame), 1, values) == FORCE485_NONFINITE);
    assert(!memcmp(values, saved, sizeof(values)));
    frame[4] = 0xc0; /* NaN */
    add_crc(frame, sizeof(frame));
    assert(force485_decode(frame, sizeof(frame), 1, values) == FORCE485_NONFINITE);
    add_crc(exception, sizeof(exception));
    assert(force485_decode(exception, sizeof(exception), 1, values) == 2);
    assert(!memcmp(values, saved, sizeof(values)));
    puts("force485 protocol: vendor CRC/float vector, negative values, errors and exceptions passed");
    return 0;
}
