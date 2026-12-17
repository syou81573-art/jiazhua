#include "ft_stream.h"
#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
#include "gw_board_config.h"
#include "gw_force_profile.h"
#include "gw_port.h"
#include "../modules/force/force.h"
#include <string.h>

const gw_ft_profile_t gw_force_profile = GW_FORCE_PROFILE_INITIALIZER;
const gw_ft_profile_t gw_ft_manual_int16_profile = GW_FORCE_MANUAL_INT16_PROFILE_INITIALIZER;
static gw_ft_profile_t active_profile;
static uint8_t partial[64];
static size_t partial_count;
static uint64_t previous_byte_us;
static bool ready_profile;
static gw_sample_t latest;
static gw_ft_status_t boot;
static uint64_t state_deadline, tx_completed_us, quiet_not_before_us;
static bool received_any_byte, received_attempt_byte, received_ever_byte, accepted_stream;
static uint8_t ack_partial[8];
static unsigned ack_count;

uint16_t gw_ft_modbus_crc(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xffffu;
    while (length--) {
        crc ^= *data++;
        for (unsigned i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((crc & 1u) ? 0xa001u : 0u);
    }
    return crc;
}
bool gw_ft_profile_valid(const gw_ft_profile_t *p)
{
    if (!p || (p->value_format != GW_FT_FORMAT_FLOAT32 && p->value_format != GW_FT_FORMAT_S16_LE)) return false;
    unsigned width = p->value_format == GW_FT_FORMAT_S16_LE ? 2u : 4u;
    if (!p->verified || p->frame_length < 6u * width + 2u || p->frame_length > 64 ||
        !p->prefix_length || p->prefix_length > sizeof(p->prefix) || p->prefix_length > p->frame_length ||
        !p->crc_length || (unsigned)p->crc_begin + p->crc_length > p->frame_length ||
        (unsigned)p->crc_offset + 2u != p->frame_length ||
        (unsigned)p->crc_begin + p->crc_length > p->crc_offset || p->startup_length > sizeof(p->startup)) return false;
    for (unsigned i = 0; i < 6; ++i) {
        unsigned off = p->axis_offset[i];
        uint32_t scale_bits;
        memcpy(&scale_bits, &p->axis_scale[i], sizeof(scale_bits));
        if ((scale_bits & 0x7fffffffu) == 0 || (scale_bits & 0x7f800000u) == 0x7f800000u) return false;
        if (off < p->prefix_length || off < p->crc_begin || off + width > (unsigned)p->crc_begin + p->crc_length) return false;
        for (unsigned j = 0; j < i; ++j) {
            unsigned prior = p->axis_offset[j];
            if (off < prior + width && prior < off + width) return false;
        }
    }
    if (p->startup_length) {
        uint8_t confirmed[11];
        size_t length = p->value_format == GW_FT_FORMAT_S16_LE ?
            gw_ft_modbus_start_500hz(p->startup[0], confirmed) :
            gw_ft_modbus_start_1000hz(p->startup[0], confirmed);
        if (p->startup_length != sizeof(confirmed) || length != sizeof(confirmed) ||
            memcmp(p->startup, confirmed, sizeof(confirmed))) return false;
    }
    if (p->allow_cold_start && (!p->startup_length || !p->max_start_attempts || p->max_start_attempts > 2)) return false;
    return true;
}
int gw_ft_decode(const gw_ft_profile_t *p, const uint8_t *frame, size_t length, float values[6])
{
    if (!frame || !values || !gw_ft_profile_valid(p) || length != p->frame_length ||
        memcmp(frame, p->prefix, p->prefix_length)) return -1;
    uint16_t crc = gw_ft_modbus_crc(frame + p->crc_begin, p->crc_length);
    if (frame[p->crc_offset] != (uint8_t)crc || frame[p->crc_offset+1u] != (uint8_t)(crc >> 8)) return -2;
    float decoded[6];
    for (unsigned i = 0; i < 6; ++i) {
        const uint8_t *b = frame + p->axis_offset[i];
        uint32_t bits;
        if (p->value_format == GW_FT_FORMAT_S16_LE) {
            uint32_t raw = (uint32_t)b[0] | (uint32_t)b[1] << 8;
            /* Explicit sign extension, independent of host int16 casts. */
            int32_t signed_value = (int32_t)raw - ((raw & 0x8000u) ? 65536 : 0);
            decoded[i] = (float)signed_value;
        } else {
            bits = p->float_big_endian ?
                (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3] :
                (uint32_t)b[3] << 24 | (uint32_t)b[2] << 16 | (uint32_t)b[1] << 8 | b[0];
            if ((bits & 0x7f800000u) == 0x7f800000u) return -1;
            memcpy(&decoded[i], &bits, sizeof(bits));
        }
        decoded[i] *= p->axis_scale[i];
        memcpy(&bits, &decoded[i], sizeof(bits));
        if ((bits & 0x7f800000u) == 0x7f800000u) return -1;
    }
    memcpy(values, decoded, sizeof(decoded));
    return 1;
}
size_t gw_ft_modbus_write_float(uint8_t station, uint16_t address, float value, uint8_t out[13])
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    if (!out || !station || station > 247 || (bits & 0x7f800000u) == 0x7f800000u) return 0;
    out[0] = station; out[1] = 0x10; out[2] = (uint8_t)(address >> 8); out[3] = (uint8_t)address;
    out[4] = 0; out[5] = 2; out[6] = 4;
    out[7] = (uint8_t)(bits >> 24); out[8] = (uint8_t)(bits >> 16);
    out[9] = (uint8_t)(bits >> 8); out[10] = (uint8_t)bits;
    uint16_t crc = gw_ft_modbus_crc(out, 11);
    out[11] = (uint8_t)crc; out[12] = (uint8_t)(crc >> 8);
    return 13;
}
void gw_ft_stream_init(void)
{
    (void)gw_ft_stream_init_profile(&gw_force_profile);
}
bool gw_ft_stream_init_profile(const gw_ft_profile_t *profile)
{
    partial_count = 0;
    previous_byte_us = 0;
    ready_profile = gw_ft_profile_valid(profile);
    memset(&latest, 0, sizeof(latest));
    memset(&boot, 0, sizeof(boot));
    memset(&active_profile, 0, sizeof(active_profile));
    received_any_byte = received_attempt_byte = received_ever_byte = accepted_stream = false;
    ack_count = 0;
    tx_completed_us = quiet_not_before_us = 0;
    boot.since_us = gw_port_now_us();
    state_deadline = boot.since_us + GW_FT_POWERUP_LISTEN_US;
    boot.stage = ready_profile ? GW_FT_LISTEN_EXISTING : GW_FT_UNVERIFIED;
    boot.error = ready_profile ? GW_FT_ERROR_NONE : GW_FT_ERROR_PROFILE;
    if (ready_profile) {
        active_profile = *profile;
    }
    return ready_profile;
}
size_t gw_ft_modbus_start_1000hz(uint8_t station, uint8_t out[11])
{
    if (!out || !station || station > 247) return 0;
    /* Supplied six-axis manual section 3.3.1 (printed p9), no tare/NVM write.
     * Station 1: 01 10 01 9A 00 01 02 00 03 EB 6B. */
    const uint8_t body[9] = {0,0x10,0x01,0x9a,0,1,2,0,3};
    memcpy(out, body, sizeof(body));
    out[0] = station;
    uint16_t crc = gw_ft_modbus_crc(out, sizeof(body));
    out[9] = (uint8_t)crc; out[10] = (uint8_t)(crc >> 8);
    return 11;
}
bool gw_ft_stream_profile_ready(void) { return ready_profile; }
size_t gw_ft_modbus_start_500hz(uint8_t station, uint8_t out[11])
{
    if (!gw_ft_modbus_start_1000hz(station, out)) return 0;
    out[8] = 2;
    uint16_t crc = gw_ft_modbus_crc(out, 9);
    out[9] = (uint8_t)crc; out[10] = (uint8_t)(crc >> 8);
    return 11;
}
void gw_ft_stream_status(gw_ft_status_t *out) { if (out) *out = boot; }
static void enter(gw_ft_stage_t stage, gw_ft_error_t error, uint64_t now)
{
    boot.stage = stage;
    boot.error = error;
    boot.since_us = now;
}
void gw_ft_stream_transport_loss(void)
{
    partial_count = ack_count = 0;
    previous_byte_us = 0;
    received_any_byte = received_attempt_byte = received_ever_byte = true;
    boot.ack_received = false;
    latest.meta.ready = false;
    latest.meta.flags = GW_TIME_APPROX | GW_SOURCE_FAULT;
    /* Retain accepted_stream: a previously established stream can recover
     * passively, but an interrupted cold-start exchange must not be retried. */
    if (ready_profile) enter(GW_FT_FAILED, GW_FT_ERROR_TRANSPORT, gw_port_now_us());
}
static void fail_or_retry(gw_ft_error_t error, uint64_t now)
{
    /* A retry is permitted only when no device byte followed the prior attempt.
     * An ACK or unknown stream may mean that the device is transmitting. */
    if (!received_attempt_byte && active_profile.allow_cold_start &&
        boot.attempts < active_profile.max_start_attempts) {
        enter(GW_FT_QUIET_WAIT, error, now);
        quiet_not_before_us = now + GW_FT_RETRY_WAIT_US;
        state_deadline = quiet_not_before_us + GW_FT_LISTEN_US;
    } else enter(GW_FT_FAILED, error, now);
}
static void ack_discard(void)
{
    --ack_count;
    memmove(ack_partial, ack_partial + 1, ack_count);
}
static void consume_ack(uint8_t byte, uint64_t rx_us)
{
    if (boot.stage != GW_FT_WAIT_VALID || boot.ack_received || rx_us < tx_completed_us) return;
    if (rx_us > state_deadline) {
        enter(GW_FT_FAILED, GW_FT_ERROR_ACK_TIMEOUT, rx_us);
        return;
    }
    /* Never search an established measurement payload for an ACK lookalike.
     * Both parsers may inspect the initial shared prefix, then function bytes
     * disambiguate the packet; each retains its own CRC/length checks. */
    if (!ack_count && partial_count >= active_profile.prefix_length) return;
    ack_partial[ack_count++] = byte;
    while (ack_count) {
        if (ack_partial[0] != active_profile.startup[0]) { ack_discard(); continue; }
        if (ack_count < 2) break;
        unsigned length;
        if (ack_partial[1] == 0x10) length = 8;
        else if (ack_partial[1] == 0x90) length = 5;
        else { ack_discard(); continue; }
        if (ack_count < length) break;
        uint16_t crc = gw_ft_modbus_crc(ack_partial, length - 2u);
        if (ack_partial[length - 2u] != (uint8_t)crc || ack_partial[length - 1u] != (uint8_t)(crc >> 8)) {
            ack_discard(); continue;
        }
        if (length == 5) {
            boot.exception_code = ack_partial[2];
            enter(GW_FT_FAILED, GW_FT_ERROR_EXCEPTION, rx_us);
        } else if (memcmp(ack_partial, active_profile.startup, 6)) {
            enter(GW_FT_FAILED, GW_FT_ERROR_BAD_ACK, rx_us);
        } else {
            boot.ack_received = true;
            state_deadline = rx_us + GW_FT_STREAM_TIMEOUT_US;
            /* The next actual measurement publishes readiness; ACK is not data. */
        }
        ack_count = 0;
        break;
    }
}
static void service_start(uint64_t now)
{
    if (boot.stage == GW_FT_START_TX) {
        uint64_t completed;
        int tx = gw_board_uart_tx_poll(&completed);
        if (tx == 1) {
            tx_completed_us = completed;
            ack_count = 0;
            enter(GW_FT_WAIT_VALID, GW_FT_ERROR_NONE, now);
            state_deadline = completed + GW_FT_ACK_TIMEOUT_US;
        } else if (tx < 0) fail_or_retry(GW_FT_ERROR_TX, now);
        else if (now >= state_deadline) {
            /* BSP independently bounds DE assertion; do not retry a TX whose
             * completion is unknown, since that could overlap an active driver. */
            enter(GW_FT_FAILED, GW_FT_ERROR_TX, now);
        }
    }
}
static void service_deadlines(uint64_t now)
{
    if (boot.stage == GW_FT_LISTEN_EXISTING && now >= state_deadline) {
        if (received_any_byte && !gw_board_uart_idle_for(now, GW_FT_QUIET_US))
            state_deadline = now + GW_FT_LISTEN_US;
        else if (!active_profile.allow_cold_start) enter(GW_FT_FAILED, GW_FT_ERROR_COLD_DISABLED, now);
        else {
            received_any_byte = received_attempt_byte = false;
            partial_count = ack_count = 0;
            enter(GW_FT_QUIET_WAIT, GW_FT_ERROR_NONE, now);
            quiet_not_before_us = now + GW_FT_QUIET_US;
            state_deadline = now + GW_FT_LISTEN_US;
        }
        return;
    }
    if (boot.stage == GW_FT_QUIET_WAIT) {
        /* Any bytes at boot not decoded as a valid stream forbid active takeover.
         * After a sent command the equivalent fence is received_attempt_byte. */
        if ((!boot.attempts && received_any_byte) || (boot.attempts && received_attempt_byte)) {
            enter(GW_FT_FAILED, GW_FT_ERROR_BUS_ACTIVITY, now);
        } else if (now >= state_deadline) enter(GW_FT_FAILED, GW_FT_ERROR_TX, now);
        else if (now >= quiet_not_before_us && gw_board_uart_idle_for(now, GW_FT_QUIET_US) &&
            gw_board_uart_start_tx_idle(active_profile.startup, active_profile.startup_length, GW_FT_QUIET_US)) {
            if (boot.attempts && boot.retries < UINT8_MAX) ++boot.retries;
            if (boot.attempts < UINT8_MAX) ++boot.attempts;
            boot.ack_received = false;
            received_attempt_byte = false;
            enter(GW_FT_START_TX, GW_FT_ERROR_NONE, now);
            state_deadline = now + GW_FT_TX_TIMEOUT_US;
        }
    } else if (boot.stage == GW_FT_WAIT_VALID && now >= state_deadline) {
        if (boot.ack_received) enter(GW_FT_FAILED, GW_FT_ERROR_STREAM_TIMEOUT, now);
        else fail_or_retry(GW_FT_ERROR_ACK_TIMEOUT, now);
    } else if (boot.stage == GW_FT_READY && now >= boot.last_valid_us &&
        now - boot.last_valid_us > GW_FT_STREAM_TIMEOUT_US) {
        enter(GW_FT_FAILED, GW_FT_ERROR_STREAM_TIMEOUT, now);
    } else if (boot.stage == GW_FT_FAILED && boot.error == GW_FT_ERROR_ACK_TIMEOUT &&
        active_profile.allow_cold_start && !accepted_stream && !received_ever_byte &&
        !received_attempt_byte && now >= boot.since_us &&
        now - boot.since_us >= GW_FT_RECOVERY_WAIT_US &&
        gw_board_uart_idle_for(now, GW_FT_RECOVERY_WAIT_US)) {
        /* The sensor may power up after the initial attempts. Retry only a
         * completely silent, unanswered startup; never interrupt observed RX,
         * a rejected command, a transport error, or an established stream. */
        enter(GW_FT_QUIET_WAIT, GW_FT_ERROR_ACK_TIMEOUT, now);
        quiet_not_before_us = now + GW_FT_QUIET_US;
        state_deadline = now + GW_FT_LISTEN_US;
    }
}
static void discard(void)
{
    --partial_count;
    memmove(partial, partial + 1, partial_count);
}
void gw_ft_stream_service(void)
{
    uint8_t byte;
    uint64_t rx_us;
    service_start(gw_port_now_us());
    for (unsigned budget = 0; budget < 256 && gw_board_uart_pop(&byte, &rx_us); ++budget) {
        if (!ready_profile) continue; /* Diagnostic UART still drains; no fabricated sample. */
        received_ever_byte = true;
        received_any_byte = true;
        if (boot.attempts) received_attempt_byte = true;
        if (rx_us < previous_byte_us || rx_us - previous_byte_us > 10000u) { partial_count = 0; ack_count = 0; }
        previous_byte_us = rx_us;
        consume_ack(byte, rx_us);
        partial[partial_count++] = byte;
        while (partial_count) {
            size_t prefix = partial_count < active_profile.prefix_length ? partial_count : active_profile.prefix_length;
            if (memcmp(partial, active_profile.prefix, prefix)) { discard(); continue; }
            if (partial_count < active_profile.frame_length) break;
            float axes[6];
            int rc = gw_ft_decode(&active_profile, partial, partial_count, axes);
            if (rc != 1) {
                if (rc == -2) ++gw_board_diag.force_crc_error;
                else ++gw_board_diag.force_bad_frame;
                discard();
                continue;
            }
            ++boot.valid_count;
            if (boot.valid_count == 1) boot.first_valid_us = rx_us;
            boot.last_valid_us = rx_us;
            if (boot.stage == GW_FT_WAIT_VALID && boot.ack_received && rx_us > state_deadline)
                enter(GW_FT_FAILED, GW_FT_ERROR_STREAM_TIMEOUT, rx_us);
            if (accepted_stream || (!boot.attempts && (boot.stage == GW_FT_LISTEN_EXISTING ||
                boot.stage == GW_FT_QUIET_WAIT || boot.stage == GW_FT_FAILED)) ||
                (boot.stage == GW_FT_WAIT_VALID && boot.ack_received && rx_us >= tx_completed_us)) {
                accepted_stream = true;
                if (boot.stage != GW_FT_READY) enter(GW_FT_READY, GW_FT_ERROR_NONE, rx_us);
            }
            latest.meta.present = true;
            latest.meta.ready = boot.stage == GW_FT_READY;
            latest.meta.flags = GW_TIME_APPROX | (latest.meta.ready ? GW_VALID : GW_SOURCE_FAULT);
            latest.meta.sample_us = rx_us; /* Last-byte transport observation, not sensor sample time. */
            latest.meta.valid_mask = 0x3fu;
            ++latest.meta.sample_seq;
            ++latest.meta.valid_rx_count;
            memcpy(latest.value.force, axes, sizeof(axes));
            ++gw_board_diag.force_valid;
            gw_force_publish(&latest);
            partial_count = 0;
        }
    }
    service_deadlines(gw_port_now_us());
}
