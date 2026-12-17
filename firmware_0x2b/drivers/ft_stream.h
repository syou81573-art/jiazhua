#ifndef GW_FT_STREAM_H
#define GW_FT_STREAM_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef enum {
    GW_FT_FORMAT_FLOAT32 = 0, /* Backward-compatible zero-initialized profile. */
    GW_FT_FORMAT_S16_LE = 1
} gw_ft_value_format_t;
typedef struct {
    bool verified, float_big_endian;
    uint8_t frame_length, prefix_length, prefix[8];
    uint8_t axis_offset[6];
    float axis_scale[6]; /* Convert to Fx/Fy/Fz N and Mx/My/Mz N.m, including axis signs. */
    uint8_t crc_begin, crc_length, crc_offset;
    uint8_t startup_length, startup[64]; /* Exact documented Modbus RTU request incl CRC. */
    /* Explicit cold-start profile; 0x019A=2 is the verified 500 Hz mode. */
    bool allow_cold_start;
    uint8_t max_start_attempts; /* 1..2 initial attempts before slow no-response recovery. */
    gw_ft_value_format_t value_format; /* Appended: old positional initializers remain FLOAT32. */
} gw_ft_profile_t;
typedef enum {
    GW_FT_UNVERIFIED, GW_FT_LISTEN_EXISTING, GW_FT_QUIET_WAIT,
    GW_FT_START_TX, GW_FT_WAIT_VALID, GW_FT_READY, GW_FT_FAILED
} gw_ft_stage_t;
typedef enum {
    GW_FT_ERROR_NONE, GW_FT_ERROR_PROFILE, GW_FT_ERROR_COLD_DISABLED,
    GW_FT_ERROR_BUS_ACTIVITY, GW_FT_ERROR_TX, GW_FT_ERROR_ACK_TIMEOUT,
    GW_FT_ERROR_BAD_ACK, GW_FT_ERROR_EXCEPTION, GW_FT_ERROR_STREAM_TIMEOUT,
    GW_FT_ERROR_TRANSPORT
} gw_ft_error_t;
typedef struct {
    gw_ft_stage_t stage;
    gw_ft_error_t error;
    uint8_t retries, attempts, exception_code; /* Retry/attempt counters saturate at 255. */
    bool ack_received;
    uint64_t since_us, first_valid_us, last_valid_us, valid_count;
} gw_ft_status_t;
/* Board cold-start allowance: keep receiving immediately, delay active start. */
#define GW_FT_POWERUP_LISTEN_US 3000000u
#define GW_FT_RETRY_WAIT_US 1000000u
#define GW_FT_RECOVERY_WAIT_US 5000000u
#define GW_FT_LISTEN_US 100000u
#define GW_FT_QUIET_US 5000u
#define GW_FT_TX_TIMEOUT_US 30000u
#define GW_FT_ACK_TIMEOUT_US 50000u
#define GW_FT_STREAM_TIMEOUT_US 50000u
extern const gw_ft_profile_t gw_force_profile;
/* Manual's 20 4E + six LE int16 + Modbus CRC, passive-only. This confirms the
 * 16-byte decoder, not that the separately named 1000 Hz float mode uses it. */
extern const gw_ft_profile_t gw_ft_manual_int16_profile;
uint16_t gw_ft_modbus_crc(const uint8_t *data, size_t length);
bool gw_ft_profile_valid(const gw_ft_profile_t *profile);
/* Copies the verified profile; foreground only. Empty/unverified disables input. */
bool gw_ft_stream_init_profile(const gw_ft_profile_t *profile);
void gw_ft_stream_status(gw_ft_status_t *out);
/* SENSOR-only: call before exposing any post-loss byte to the stream parser.
 * Clear measurement/ACK fragments and prevent cold takeover after unknown RX. */
void gw_ft_stream_transport_loss(void);
/* 1 decoded; -1 shape/nonfinite; -2 CRC. Leaves values unchanged on error. */
int gw_ft_decode(const gw_ft_profile_t *profile, const uint8_t *frame, size_t length, float values[6]);
/* Build a Modbus write-multiple-registers request for one 32-bit float parameter.
 * Use only with the vendor-confirmed register address and value. */
size_t gw_ft_modbus_write_float(uint8_t station, uint16_t address, float value, uint8_t out[13]);
size_t gw_ft_modbus_start_1000hz(uint8_t station, uint8_t out[11]);
size_t gw_ft_modbus_start_500hz(uint8_t station, uint8_t out[11]);
#endif
