/* Native tests exercise the same firmware C used on HPM, with mocked SPI. */
#include "paxini.h"
#include "imu_format.h"
#include "platform.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t header[5];
static unsigned selected, transaction_count, read_count, delays[4], delay_count;
static unsigned mode, bad_transaction;
static uint16_t addresses[4], lengths[4];

void platform_tactile_select(uint8_t address) { selected = address; }
void platform_delay_us(uint32_t us) { if (delay_count < 4) delays[delay_count++] = us; }
int platform_spi_write(unsigned bus, const uint8_t *data, size_t len)
{
    assert(bus == PLATFORM_TACTILE_BUS && selected == TACTILE_ADDRESS && len == 5);
    memcpy(header, data, 5);
    assert(header[0] == 0xFB);
    addresses[transaction_count] = header[1] | header[2] << 8;
    lengths[transaction_count] = header[3] | header[4] << 8;
    ++transaction_count;
    return mode == 2 ? -1 : 0;
}
int platform_spi_read(unsigned bus, uint8_t *data, size_t len)
{
    size_t i;
    uint8_t crc;
    assert(bus == PLATFORM_TACTILE_BUS && selected == TACTILE_ADDRESS && len <= 482);
    ++read_count;
    if (mode == 3) return -1;
    data[0] = 0;
    for (i = 1; i < len - 1; ++i) data[i] = (uint8_t)(i + addresses[transaction_count - 1]);
    crc = paxini_crc(0xFF, header, 5);
    data[len - 1] = paxini_crc(crc, data, len - 1);
    if (mode == 1 || transaction_count == bad_transaction) data[len - 1] ^= 1;
    return 0;
}
static void reset_mock(unsigned new_mode)
{
    mode = new_mode; transaction_count = 0; read_count = 0;
    selected = 7; delay_count = 0; bad_transaction = 0;
}
int main(void)
{
    /* Recorded vendor-protocol frames: request + status + three data bytes + CRC. */
    const uint8_t valid_frame[] = {0xFB, 0xF0, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3A};
    const uint8_t bad_frame[] = {0xFB, 0xF0, 0x03, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0E};
    uint8_t data[480], status;
    paxini_sample_t sample;
    unsigned m;
    char text[128];
    int16_t imu_raw[7] = {-8192, 0, 8192, -16384, 32767, 0, 128};
    int text_len = format_imu_text(text, sizeof(text), 42, 123456789, imu_raw);
    assert(text_len > 0 && text_len < 100);
    assert(strstr(text, "123.456789") && strstr(text, "-1.0000 +0.0000 +1.0000"));
    assert(strstr(text, "-500.000") && strstr(text, "+999.969") && strstr(text, "26.00\r\n"));
    imu_raw[0] = -1; imu_raw[6] = -3201;
    format_imu_text(text, sizeof(text), 0, 0, imu_raw);
    assert(strstr(text, "-0.0001") && strstr(text, "-0.01\r\n"));
    assert(PLATFORM_TACTILE_BUS == 0 && PLATFORM_IMU_BUS == 3);
    assert(paxini_crc(0xFF, valid_frame, 9) == 0x3A);
    assert(paxini_crc(0xFF, valid_frame, sizeof(valid_frame)) == 0);
    assert(paxini_crc(0xFF, bad_frame, sizeof(bad_frame)) == 0xDB);
    reset_mock(0);
    assert(!paxini_read_block(1008, 3, data, &status));
    assert(selected == 7 && header[1] == 0xF0 && header[2] == 3 && header[3] == 3 && header[4] == 0);
    assert(delays[0] == 8 && delays[1] == 25 && delays[2] == 25 && delays[3] == 8);
    for (m = 1; m <= 3; ++m) {
        reset_mock(m);
        memset(data, 0xAA, sizeof(data));
        assert(paxini_read_block(1008, 3, data, &status) == (m == 1 ? -2 : -1));
        assert(selected == 7 && data[0] == 0xAA);
        assert(delay_count == 4 && delays[0] == 8 && delays[1] == 25 && delays[2] == 25 && delays[3] == 8);
        assert(read_count == (m == 2 ? 0 : 1));
    }
    reset_mock(0);
    assert(!paxini_read_sample(239, &sample));
    assert(transaction_count == 3);
    assert(addresses[0] == 1008 && lengths[0] == 3);
    assert(addresses[1] == 1038 && lengths[1] == 480);
    assert(addresses[2] == 1518 && lengths[2] == 237);
    reset_mock(0); bad_transaction = 3;
    assert(paxini_read_sample(239, &sample) == PAXINI_ERR_CRC);
    reset_mock(0);
    assert(paxini_read_sample(240, &sample) == PAXINI_ERR_ARGUMENT && transaction_count == 0);
    assert(paxini_read_block(1008, 481, data, &status) == PAXINI_ERR_ARGUMENT);
    assert(paxini_read_block(1008, 0, data, &status) == PAXINI_ERR_ARGUMENT);
    assert(paxini_read_block(1008, 3, NULL, &status) == PAXINI_ERR_ARGUMENT);
    assert(paxini_read_block(1008, 3, data, NULL) == PAXINI_ERR_ARGUMENT);
    assert(paxini_read_sample(116, NULL) == PAXINI_ERR_ARGUMENT);
    assert(transaction_count == 0 && selected == 7);
    puts("PASS: IMU physical-value formatting, vendor SPI CRC vectors, CS cleanup, timing, bounds, chunking, partial-error handling");
    return 0;
}
