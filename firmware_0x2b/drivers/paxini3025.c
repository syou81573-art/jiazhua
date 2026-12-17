#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
#include "gw_board_config.h"
#include "gw_port.h"
#include <string.h>
/* CRC lookup reproduced from the supplied Paxini GEN3 SPI example. */
static const uint8_t crc_table[256] = {
    0x00,0xC0,0xC1,0x01,0xC3,0x03,0x02,0xC2,0xC6,0x06,0x07,0xC7,0x05,0xC5,0xC4,0x04,
    0xCC,0x0C,0x0D,0xCD,0x0F,0xCF,0xCE,0x0E,0x0A,0xCA,0xCB,0x0B,0xC9,0x09,0x08,0xC8,
    0xD8,0x18,0x19,0xD9,0x1B,0xDB,0xDA,0x1A,0x1E,0xDE,0xDF,0x1F,0xDD,0x1D,0x1C,0xDC,
    0x14,0xD4,0xD5,0x15,0xD7,0x17,0x16,0xD6,0xD2,0x12,0x13,0xD3,0x11,0xD1,0xD0,0x10,
    0xF0,0x30,0x31,0xF1,0x33,0xF3,0xF2,0x32,0x36,0xF6,0xF7,0x37,0xF5,0x35,0x34,0xF4,
    0x3C,0xFC,0xFD,0x3D,0xFF,0x3F,0x3E,0xFE,0xFA,0x3A,0x3B,0xFB,0x39,0xF9,0xF8,0x38,
    0x28,0xE8,0xE9,0x29,0xEB,0x2B,0x2A,0xEA,0xEE,0x2E,0x2F,0xEF,0x2D,0xED,0xEC,0x2C,
    0xE4,0x24,0x25,0xE5,0x27,0xE7,0xE6,0x26,0x22,0xE2,0xE3,0x23,0xE1,0x21,0x20,0xE0,
    0xA0,0x60,0x61,0xA1,0x63,0xA3,0xA2,0x62,0x66,0xA6,0xA7,0x67,0xA5,0x65,0x64,0xA4,
    0x6C,0xAC,0xAD,0x6D,0xAF,0x6F,0x6E,0xAE,0xAA,0x6A,0x6B,0xAB,0x69,0xA9,0xA8,0x68,
    0x78,0xB8,0xB9,0x79,0xBB,0x7B,0x7A,0xBA,0xBE,0x7E,0x7F,0xBF,0x7D,0xBD,0xBC,0x7C,
    0xB4,0x74,0x75,0xB5,0x77,0xB7,0xB6,0x76,0x72,0xB2,0xB3,0x73,0xB1,0x71,0x70,0xB0,
    0x50,0x90,0x91,0x51,0x93,0x53,0x52,0x92,0x96,0x56,0x57,0x97,0x55,0x95,0x94,0x54,
    0x9C,0x5C,0x5D,0x9D,0x5F,0x9F,0x9E,0x5E,0x5A,0x9A,0x9B,0x5B,0x99,0x59,0x58,0x98,
    0x88,0x48,0x49,0x89,0x4B,0x8B,0x8A,0x4A,0x4E,0x8E,0x8F,0x4F,0x8D,0x4D,0x4C,0x8C,
    0x44,0x84,0x85,0x45,0x87,0x47,0x46,0x86,0x82,0x42,0x43,0x83,0x41,0x81,0x80,0x40
};

static uint8_t paxini_crc(uint8_t seed, const uint8_t *data, size_t len)
{
    while (len--) seed = crc_table[seed ^ *data++];
    return seed;
}

static uint64_t next_poll[4];
static gw_sample_t arrays[4], sums[4];
static uint8_t addresses[4] = {
    GW_TACTILE1_ADDRESS, GW_TACTILE1_2015_ADDRESS,
    GW_TACTILE2_ADDRESS, GW_TACTILE2_2015_ADDRESS
};
static const uint16_t point_count[4] = {77, 52, 77, 52};
/* One read-only startup sweep if U9/2015 is absent at its configured selector. */
static uint8_t scan_address, scan_done;

static int read_block(unsigned device, uint16_t reg, uint16_t length, uint8_t *data, uint8_t *status)
{
    uint8_t header[5];
    header[0] = 0xfb;
    header[1] = (uint8_t)reg; header[2] = (uint8_t)(reg >> 8);
    header[3] = (uint8_t)length; header[4] = (uint8_t)(length >> 8);
    uint8_t response[GW_POINTS * 3u + 2u];
    if (!length || length > GW_POINTS * 3u) return -1;
    unsigned connector = device / 2u;
    if (!gw_board_tactile_select(connector, addresses[device])) {
        /* Selection may have reached the pins before its readback failed. */
        (void)gw_board_tactile_select(connector, 7);
        gw_board_delay_us(8);
        return -1;
    }
    gw_board_delay_us(8);
    int rc = gw_board_spi_write(0, header, sizeof(header));
    gw_board_delay_us(25);
    if (!rc) rc = gw_board_spi_read(0, response, length + 2u);
    gw_board_delay_us(25);
    bool deselected = gw_board_tactile_select(connector, 7);
    gw_board_delay_us(8);
    if (rc || !deselected) return -1;
    if (device == 3u && reg == 6020u && length == 80u && addresses[3] <= 6u)
        memcpy((void *)gw_board_diag.tactile_scan_identity_raw[addresses[3]], response, 82u);
    if (paxini_crc(paxini_crc(0xff, header, sizeof(header)), response, length + 2u)) return -2;
    *status = response[0];
    memcpy(data, response + 1, length);
    return 0;
}

static void count_crc(unsigned device, uint16_t reg)
{
    ++gw_board_diag.tactile_crc_error[device];
    ++gw_board_diag.tactile_source_crc[device * 2u + (reg == 1008u ? 1u : 0u)];
}

static int read_sample_block(unsigned device, uint16_t reg, uint16_t length,
                             uint8_t *data, uint8_t *status)
{
    int rc = read_block(device, reg, length, data, status);
    if (rc == -2) {
        count_crc(device, reg);
        /* One fresh transaction after CRC failure: CS was already released
         * and its normal idle delay completed. Never retry in an open loop,
         * mask interrupts, or publish the rejected response. */
        rc = read_block(device, reg, length, data, status);
        if (rc == -2) count_crc(device, reg);
    }
    return rc;
}

static void scan_u9_2015(void)
{
    uint8_t identity[80], sum[3], points[52u * 3u], status;
    uint8_t original = addresses[3], candidate = scan_address++ - 1u;
    if (scan_address == 2u) ++scan_address; /* Selector1 belongs to the 3025. */
    uint32_t bit = 1u << candidate;
    addresses[3] = candidate;
    gw_board_diag.tactile_scan_tried_mask |= bit;
    /* G012GM is the vendor identity captured from the actual 2015 module.
     * Requiring identity and both sample CRCs excludes floating bus replies
     * and accidentally treating the 3025 at another selector as the 2015. */
    int rc = read_block(3, 6020, sizeof(identity), identity, &status);
    gw_board_diag.tactile_scan_identity_result[candidate] = rc;
    if (!rc && !memcmp(identity, "TOUCHSEN_G012GM_", 16u)) {
        gw_board_diag.tactile_scan_identity_mask |= bit;
        rc = read_block(3, 1008, sizeof(sum), sum, &status);
        if (!rc) rc = read_block(3, 1038, sizeof(points), points, &status);
        if (!rc) {
            gw_board_diag.tactile_scan_data_mask |= bit;
            gw_board_diag.tactile_address[3] = candidate;
            scan_done = 1;
            scan_address = 0;
            return;
        }
    }
    addresses[3] = original;
    if (scan_address > 7u) { scan_done = 1; scan_address = 0; }
}

void gw_paxini3025_service(uint64_t now_us)
{
    if (!GW_TACTILE_ADDRESS_CONFIRMED) return;
    /* One physical device per SENSOR visit; SPI0 has two independent CS banks. */
    static unsigned preferred;
    for (unsigned n = 0; n < 4; ++n) {
        unsigned p = (preferred + n) & 3u;
        if (now_us < next_poll[p]) continue;
        preferred = (p + 1u) & 3u;
        if (!next_poll[p]) next_poll[p] = now_us;
        next_poll[p] += ((now_us - next_poll[p]) / GW_TACTILE_PERIOD_US + 1u) * GW_TACTILE_PERIOD_US;
        gw_board_diag.tactile_address[p] = addresses[p];
        if (p == 3u && scan_address) { scan_u9_2015(); return; }
        uint8_t sum[3], points[GW_POINTS * 3u], sum_status, array_status;
        gw_sample_t *a = &arrays[p], *s = &sums[p];
        int rc = read_sample_block(p, 1008, sizeof(sum), sum, &sum_status);
        bool sum_ok = rc == 0;
        if (!rc) {
            s->meta.present = s->meta.ready = true;
            s->meta.sample_us = gw_port_now_us();
            s->meta.flags = GW_VALID | GW_TIME_APPROX;
            s->meta.valid_mask = 7;
            ++s->meta.sample_seq;
            ++s->meta.valid_rx_count;
            memcpy(s->value.sum.xyz, sum, 3);
            s->value.sum.status = sum_status;
            gw_board_sensor_publish((uint8_t)(GW_TACT1_ARRAY + p * 2u + 1u), s);
        } else {
            ++gw_board_diag.tactile_sum_error[p];
            if (rc != -2) {
                ++gw_board_diag.tactile_io_error[p];
                ++gw_board_diag.tactile_source_io[p * 2u + 1u];
            }
        }
        unsigned bytes = point_count[p] * 3u;
        rc = read_sample_block(p, 1038, (uint16_t)bytes, points, &array_status);
        if (!rc) {
            (void)array_status; /* Vendor debug byte, no undocumented success value assumed. */
            a->meta.present = a->meta.ready = true;
            a->meta.sample_us = gw_port_now_us();
            a->meta.flags = GW_VALID | GW_TIME_APPROX;
            a->meta.valid_mask = 0xffffu;
            ++a->meta.sample_seq;
            ++a->meta.valid_rx_count;
            memcpy(a->value.points, points, bytes);
            ++gw_board_diag.tactile_valid[p];
            gw_board_sensor_publish((uint8_t)(GW_TACT1_ARRAY + p * 2u), a);
        } else {
            ++gw_board_diag.tactile_array_error[p];
            if (rc != -2) {
                ++gw_board_diag.tactile_io_error[p];
                ++gw_board_diag.tactile_source_io[p * 2u];
            }
        }
        if (p == 3u && !scan_done) {
            if (sum_ok && !rc) scan_done = 1;
            else scan_address = 1u;
        }
        return;
    }
}

