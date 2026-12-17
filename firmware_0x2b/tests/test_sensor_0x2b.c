#include "gw_port.h"
#include "gw_board_io.h"
#include "ft_stream.h"
#include "fake_force_io.h"
#include "../modules/force/force.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

uint64_t fake_now;
gw_irq_key_t gw_port_lock(void) { return 0; }
void gw_port_unlock(gw_irq_key_t key) { (void)key; }
uint64_t gw_port_now_us(void) { return fake_now; }

/* Real 2026-12-14 500 Hz captured frame; no synthetic data in board firmware. */
static const uint8_t captured[16] = {
    0x20,0x4e,0xdb,0xff,0x96,0x00,0x15,0x00,
    0x06,0x00,0x01,0x00,0x0b,0x00,0x57,0x26
};
static void feed_at(uint64_t time_us)
{
    fake_force_feed(captured, sizeof(captured), time_us, 87);
    gw_force_service(fake_now);
}
static void passive_and_tare(void)
{
    fake_force_io_reset();
    gw_force_init();
    feed_at(10000);
    assert(fake_force_tx_count == 0 && fake_force_published == 1);
    assert(fake_force_latest.meta.ready);
    assert(fabsf(fake_force_latest.value.force[0] + 0.37f) < 0.00001f);
    assert(fabsf(fake_force_latest.value.force[5] - 0.011f) < 0.00001f);
    assert(gw_force_zero_request());
    assert(!gw_force_zero_request());
    assert(gw_force_zero_poll() == 0);
    feed_at(14000);
    assert(gw_force_zero_poll() == 1);
    for (unsigned i = 0; i < 6; ++i) assert(fake_force_latest.value.force[i] == 0.0f);
    feed_at(18000);
    for (unsigned i = 0; i < 6; ++i) assert(fake_force_latest.value.force[i] == 0.0f);
    uint8_t bad[16]; memcpy(bad, captured, sizeof(bad)); bad[7] ^= 1;
    fake_force_feed(bad, sizeof(bad), 22000, 87);
    gw_force_service(fake_now);
    assert(fake_force_published == 3 && gw_board_diag.force_crc_error == 1);
    assert(gw_force_zero_request());
    fake_force_advance(fake_now + 100001);
    gw_force_service(fake_now);
    assert(gw_force_zero_poll() == -1);
    gw_force_init(); /* RAM tare resets at boot. */
    feed_at(fake_now + 10000);
    assert(fabsf(fake_force_latest.value.force[0] + 0.37f) < 0.00001f);
}
static const uint8_t expected_start[11] = {1,0x10,1,0x9a,0,1,2,0,2,0x2a,0xab};
static void start_first_attempt_input(bool early_unknown)
{
    const uint64_t early[] = {100000, 500000, 1000000, 2999999};
    gw_ft_status_t status;
    fake_force_io_reset(); gw_force_init();
    if (early_unknown) {
        const uint8_t unknown = 0xaa;
        fake_force_feed(&unknown, 1, 10000, 0); gw_force_service(fake_now);
    }
    for (unsigned i = 0; i < sizeof(early) / sizeof(early[0]); ++i) {
        fake_force_advance(early[i]); gw_force_service(fake_now);
        gw_ft_stream_status(&status);
        assert(fake_force_tx_count == 0 && status.stage == GW_FT_LISTEN_EXISTING);
    }
    fake_force_advance(3000000); gw_force_service(fake_now);
    fake_force_advance(3000000 + GW_FT_QUIET_US - 1); gw_force_service(fake_now);
    assert(fake_force_tx_count == 0);
    fake_force_advance(3000000 + GW_FT_QUIET_US); gw_force_service(fake_now);
    assert(fake_force_tx_count == 1 && fake_force_last_tx_length == 11);
    assert(memcmp(expected_start, fake_force_last_tx, 11) == 0);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_START_TX && status.attempts == 1);
}
static void start_first_attempt(void) { start_first_attempt_input(false); }
static void acknowledge_and_stream(void)
{
    gw_ft_status_t status;
    uint8_t ack[8]; memcpy(ack, expected_start, 6);
    uint16_t crc = gw_ft_modbus_crc(ack, 6);
    ack[6] = (uint8_t)crc; ack[7] = (uint8_t)(crc >> 8);
    fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
    fake_force_feed(ack, sizeof(ack), fake_now + 1000, 87); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.ack_received && status.stage == GW_FT_WAIT_VALID && fake_force_published == 0);
    feed_at(fake_now + 2000);
    assert(fake_force_published == 1 && fake_force_latest.meta.ready);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_READY && status.error == GW_FT_ERROR_NONE);
}
static void cold_start(void)
{
    start_first_attempt();
    acknowledge_and_stream();
}
static void cold_retry(bool late_response)
{
    gw_ft_status_t status;
    start_first_attempt();
    fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_ACK_TIMEOUT_US); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_QUIET_WAIT && status.error == GW_FT_ERROR_ACK_TIMEOUT);
    uint64_t retry_at = fake_now + 1000000;
    fake_force_advance(retry_at - 1); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(fake_force_tx_count == 1 && status.stage == GW_FT_QUIET_WAIT);
    fake_force_advance(retry_at); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(fake_force_tx_count == 2 && status.stage == GW_FT_START_TX);
    assert(status.attempts == 2 && status.retries == 1);
    assert(fake_force_last_tx_length == 11 && memcmp(expected_start, fake_force_last_tx, 11) == 0);
    if (late_response) {
        acknowledge_and_stream();
    } else {
        fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
        fake_force_advance(fake_now + GW_FT_ACK_TIMEOUT_US); gw_force_service(fake_now);
        gw_ft_stream_status(&status);
        assert(status.stage == GW_FT_FAILED && status.error == GW_FT_ERROR_ACK_TIMEOUT);
        assert(!status.ack_received && status.valid_count == 0 && fake_force_published == 0);
        fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US - 1); gw_force_service(fake_now);
        gw_ft_stream_status(&status);
        assert(fake_force_tx_count == 2 && status.stage == GW_FT_FAILED);
    }
}
static void recover_silent_failure(void)
{
    gw_ft_status_t status;
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_FAILED && status.error == GW_FT_ERROR_ACK_TIMEOUT);
    unsigned before = fake_force_tx_count;
    uint64_t retry_at = status.since_us + GW_FT_RECOVERY_WAIT_US;
    fake_force_advance(retry_at - 1); gw_force_service(fake_now);
    assert(fake_force_tx_count == before);
    fake_force_advance(retry_at); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_QUIET_WAIT && fake_force_tx_count == before);
    fake_force_advance(retry_at + GW_FT_QUIET_US - 1); gw_force_service(fake_now);
    assert(fake_force_tx_count == before);
    fake_force_advance(retry_at + GW_FT_QUIET_US); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_START_TX && fake_force_tx_count == before + 1);
    assert(fake_force_last_tx_length == 11 && memcmp(expected_start, fake_force_last_tx, 11) == 0);
}
static void late_sensor_powerup(void)
{
    gw_ft_status_t status;
    cold_retry(false);
    recover_silent_failure();
    acknowledge_and_stream();
    gw_ft_stream_status(&status);
    assert(status.attempts == 3 && status.retries == 2);
    /* Even a later stream timeout must not restart an established transmitter. */
    fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    assert(fake_force_tx_count == 3);
    feed_at(fake_now + 1000);
    assert(fake_force_latest.meta.ready && fake_force_tx_count == 3);
}
static void silent_recovery_counters(void)
{
    gw_ft_status_t status;
    cold_retry(false);
    for (unsigned i = 0; i < 260; ++i) {
        recover_silent_failure();
        fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
        fake_force_advance(fake_now + GW_FT_ACK_TIMEOUT_US); gw_force_service(fake_now);
    }
    gw_ft_stream_status(&status);
    assert(fake_force_tx_count == 262 && status.attempts == 255 && status.retries == 255);
    assert(status.stage == GW_FT_FAILED && status.error == GW_FT_ERROR_ACK_TIMEOUT);
    assert(!status.ack_received && !status.valid_count && !fake_force_published);
}
static void unknown_byte_blocks_recovery(bool during_quiet_wait)
{
    gw_ft_status_t status;
    const uint8_t unknown = 0xaa;
    cold_retry(false);
    if (during_quiet_wait) {
        gw_ft_stream_status(&status);
        fake_force_advance(status.since_us + GW_FT_RECOVERY_WAIT_US); gw_force_service(fake_now);
    }
    fake_force_feed(&unknown, 1, fake_now + 1, 0); gw_force_service(fake_now);
    for (unsigned i = 0; i < 3; ++i) {
        fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    }
    assert(fake_force_tx_count == 2 && fake_force_published == 0);
}
static void rejected_start_is_not_retried(bool exception)
{
    gw_ft_status_t status;
    uint8_t reply[8] = {1, 0x10, 1, 0x9b, 0, 1, 0, 0};
    size_t length = exception ? 5u : 8u;
    if (exception) { reply[1] = 0x90; reply[2] = 2; }
    uint16_t crc = gw_ft_modbus_crc(reply, length - 2);
    reply[length - 2] = (uint8_t)crc; reply[length - 1] = (uint8_t)(crc >> 8);
    start_first_attempt();
    fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
    fake_force_feed(reply, length, fake_now + 1000, 87); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_FAILED);
    assert(status.error == (exception ? GW_FT_ERROR_EXCEPTION : GW_FT_ERROR_BAD_ACK));
    assert(fake_force_tx_count == 1 && !fake_force_published);
}
static void transport_loss_is_not_retried(void)
{
    gw_ft_status_t status;
    cold_retry(false);
    gw_ft_stream_transport_loss();
    fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_FAILED && status.error == GW_FT_ERROR_TRANSPORT);
    assert(fake_force_tx_count == 2 && !fake_force_published);
}
static void early_unknown_blocks_slow_recovery(void)
{
    gw_ft_status_t status;
    /* Preserve the original initial-start policy, but do not forget old RX
     * when deciding whether endless silent late-power recovery is allowed. */
    start_first_attempt_input(true);
    fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_ACK_TIMEOUT_US); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_RETRY_WAIT_US); gw_force_service(fake_now);
    assert(fake_force_tx_count == 2);
    fake_force_tx_complete(1, fake_now + 1000); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_ACK_TIMEOUT_US); gw_force_service(fake_now);
    fake_force_advance(fake_now + GW_FT_RECOVERY_WAIT_US * 2u); gw_force_service(fake_now);
    gw_ft_stream_status(&status);
    assert(status.stage == GW_FT_FAILED && status.error == GW_FT_ERROR_ACK_TIMEOUT);
    assert(fake_force_tx_count == 2 && !fake_force_published);
}
int main(void)
{
    assert(gw_ft_profile_valid(&gw_force_profile));
    passive_and_tare(); cold_start(); cold_retry(true); cold_retry(false);
    late_sensor_powerup(); silent_recovery_counters();
    unknown_byte_blocks_recovery(false); unknown_byte_blocks_recovery(true);
    rejected_start_is_not_retried(false); rejected_start_is_not_retried(true);
    transport_loss_is_not_retried(); early_unknown_blocks_slow_recovery();
    puts("sensor 0x2B: 3s cold start, 1s retry, 5s silent late-power recovery, saturated counters, RX/rejection/loss fences, CRC, RAM tare PASS");
    return 0;
}
