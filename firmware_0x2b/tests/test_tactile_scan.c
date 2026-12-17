#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../drivers/paxini3025.c"

volatile gw_board_diag_t gw_board_diag;
static uint64_t test_now;
static uint8_t selected = 7, connector, request[5];
static unsigned published[GW_STREAM_COUNT], probe_array4, probe_sum2;
static unsigned sum_attempts, bad_sum_crc, bad_sum_io;
static unsigned write_calls, read_calls, bad_select, bad_write;
static gw_sample_t last_published[GW_STREAM_COUNT];

uint64_t gw_port_now_us(void) { return test_now; }
void gw_board_delay_us(uint32_t us) { test_now += us; }
bool gw_board_tactile_select(unsigned port, uint8_t address)
{
    assert(address == 7 ? selected != 7 : selected == 7);
    connector = (uint8_t)port; selected = address;
    /* Model GPIO selection taking effect before its readback reports failure. */
    if (address != 7 && bad_select) { --bad_select; return false; }
    return true;
}
int gw_board_spi_write(unsigned bus, const uint8_t *data, size_t length)
{
    assert(bus == 0 && length == 5 && data[0] == 0xfb);
    assert(selected != 7); /* Every command is a read; no configuration writes. */
    ++write_calls;
    if (bad_write) { --bad_write; return -1; }
    memcpy(request, data, 5); return 0;
}
int gw_board_spi_read(unsigned bus, uint8_t *data, size_t length)
{
    unsigned reg = request[1] | (unsigned)request[2] << 8;
    unsigned payload = request[3] | (unsigned)request[4] << 8;
    bool valid = connector == 0 || selected == 1 || selected == 2 || selected == 4 || selected == 5;
    assert(bus == 0 && length == payload + 2 && selected != 7);
    ++read_calls;
    if (connector == 0 && selected == 3 && reg == 1008) {
        ++sum_attempts;
        if (bad_sum_io) { --bad_sum_io; return -1; }
        if (bad_sum_crc) { --bad_sum_crc; valid = false; }
    }
    memset(data, 0, length); data[0] = 1;
    if (reg == 6020) {
        assert(payload == 80);
        memcpy(data + 1, selected == 2 ? "TOUCHSEN_G048C3_" : "TOUCHSEN_G012GM_", 16);
    } else {
        assert(reg == 1008 || reg == 1038);
        data[1] = 2; data[2] = 3; data[3] = 4;
        if (connector == 1 && selected == 2 && reg == 1008) ++probe_sum2;
        if (connector == 1 && selected == 4 && reg == 1038) { ++probe_array4; valid = false; }
    }
    /* Complete a correct vendor CRC, then corrupt only the requested failure. */
    for (unsigned crc = 0; crc < 256; ++crc) {
        data[length - 1] = (uint8_t)crc;
        if (!paxini_crc(paxini_crc(0xff, request, 5), data, length)) break;
    }
    if (!valid) data[length - 1] ^= 1;
    return 0;
}
void gw_board_sensor_publish(uint8_t stream, const gw_sample_t *sample)
{
    assert(stream >= GW_TACT1_ARRAY && stream < GW_STREAM_COUNT);
    assert(sample->meta.flags & GW_VALID); ++published[stream];
    last_published[stream] = *sample;
}
static void visit_device(unsigned device)
{
    for (unsigned i = 0; i < 4; ++i) next_poll[i] = UINT64_MAX;
    next_poll[device] = 0;
    test_now += 12000;
    gw_paxini3025_service(test_now);
}
static void visit_u7_2015(void) { visit_device(1); }
static void failure_releases_selection(bool select_failure)
{
    unsigned before[GW_STREAM_COUNT];
    memcpy(before, published, sizeof(before));
    unsigned writes = write_calls, reads = read_calls;
    uint64_t started = test_now;
    /* Fail both the sum and array so this visit must publish nothing. */
    bad_select = select_failure ? 2u : 0u;
    bad_write = select_failure ? 0u : 2u;
    visit_u7_2015();
    assert(selected == 7 && !bad_select && !bad_write);
    assert(write_calls == writes + (select_failure ? 0u : 2u));
    assert(read_calls == reads);
    assert(!memcmp(before, published, sizeof(before)));
    if (select_failure) assert(test_now == started + 12000u + 2u * 8u);

    /* The other connector can transact immediately after either failure. */
    visit_device(2);
    assert(selected == 7);
    assert(published[GW_TACT2_ARRAY] == before[GW_TACT2_ARRAY] + 1);
    assert(published[GW_TACT2_SUM] == before[GW_TACT2_SUM] + 1);
    assert(read_calls == reads + 2);

    /* A later successful visit also recovers the originally failing device. */
    visit_u7_2015();
    assert(selected == 7);
    assert(published[GW_TACT1_2015_ARRAY] == before[GW_TACT1_2015_ARRAY] + 1);
    assert(published[GW_TACT1_2015_SUM] == before[GW_TACT1_2015_SUM] + 1);
    assert(read_calls == reads + 4);
}
int main(void)
{
    for (unsigned i = 0; i < 300; ++i) {
        test_now = (uint64_t)i * 1000u;
        gw_paxini3025_service(test_now);
    }
    assert(gw_board_diag.tactile_address[3] == 5);
    assert(gw_board_diag.tactile_scan_tried_mask == ((1u<<0)|(1u<<2)|(1u<<3)|(1u<<4)|(1u<<5)));
    assert(gw_board_diag.tactile_scan_identity_mask == ((1u<<4)|(1u<<5)));
    assert(gw_board_diag.tactile_scan_data_mask == (1u<<5));
    assert(probe_sum2 == 0); /* Wrong model never gets accepted or sampled. */
    assert(probe_array4 == 1); /* Identity alone is insufficient. */
    for (unsigned i = GW_TACT1_ARRAY; i < GW_STREAM_COUNT; ++i) assert(published[i] > 0);
    assert(selected == 7 && addresses[3] == 5);

    /* CRC retry publishes exactly one newly read sample and retains wire loss. */
    unsigned stream = GW_TACT1_2015_SUM;
    unsigned before = published[stream], reads = sum_attempts;
    uint64_t count = last_published[stream].meta.valid_rx_count;
    uint32_t seq = last_published[stream].meta.sample_seq;
    bad_sum_crc = 1;
    visit_u7_2015();
    assert(sum_attempts == reads + 2 && selected == 7);
    assert(published[stream] == before + 1);
    assert(last_published[stream].meta.valid_rx_count == count + 1);
    assert(last_published[stream].meta.sample_seq == seq + 1);
    assert(gw_board_diag.tactile_sum_error[1] == 0);
    assert(gw_board_diag.tactile_source_crc[3] == 1);
    assert(gw_board_diag.tactile_crc_error[1] == 1);

    /* Persistent CRC corruption stops after two attempts and publishes none. */
    before = published[stream]; reads = sum_attempts; bad_sum_crc = 2;
    visit_u7_2015();
    assert(sum_attempts == reads + 2 && published[stream] == before);
    assert(gw_board_diag.tactile_sum_error[1] == 1);
    assert(gw_board_diag.tactile_source_crc[3] == 3);
    assert(gw_board_diag.tactile_crc_error[1] == 3);

    /* IO failure is not a CRC retry trigger. */
    reads = sum_attempts; bad_sum_io = 1;
    visit_u7_2015();
    assert(sum_attempts == reads + 1 && published[stream] == before && selected == 7);
    assert(gw_board_diag.tactile_sum_error[1] == 2);
    assert(gw_board_diag.tactile_source_io[3] == 1);
    assert(gw_board_diag.tactile_source_crc[3] == 3);
    failure_releases_selection(true);
    failure_releases_selection(false);
    puts("tactile scan, bounded CRC retry, selection/header failure cleanup tests: PASS"); return 0;
}
