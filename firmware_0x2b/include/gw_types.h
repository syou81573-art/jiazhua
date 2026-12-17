#ifndef GW_TYPES_H
#define GW_TYPES_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define GW_VERSION 0x2Bu
#define GW_POINTS 77u
#define GW_POINTS_2015 52u
#define GW_STREAM_COUNT 10u
#define GW_OUTPUT_COUNT 4u
#define GW_VALID 1u
#define GW_STALE 2u
#define GW_SATURATED 4u
#define GW_SOURCE_FAULT 8u
#define GW_DROPPED 16u
#define GW_TIME_APPROX 32u
#define GW_REPEATED 64u
enum { GW_IMU=0, GW_FORCE=1, GW_TACT1_ARRAY=2, GW_TACT1_SUM=3, GW_TACT1_2015_ARRAY=4, GW_TACT1_2015_SUM=5, GW_TACT2_ARRAY=6, GW_TACT2_SUM=7, GW_TACT2_2015_ARRAY=8, GW_TACT2_2015_SUM=9 };
#define GW_TACT1_3025_ARRAY GW_TACT1_ARRAY
#define GW_TACT1_3025_SUM GW_TACT1_SUM
#define GW_TACT2_3025_ARRAY GW_TACT2_ARRAY
#define GW_TACT2_3025_SUM GW_TACT2_SUM
enum { GW_OK=0, GW_BAD_LENGTH, GW_BAD_VERSION, GW_BAD_STATE, GW_BAD_BOOT, GW_BAD_SEQUENCE, GW_COMMAND_TIMEOUT, GW_QUEUE_FULL, GW_BAD_PARAMETER, GW_SOURCE_NOT_READY, GW_RESULT_UNKNOWN, GW_BUS_FAULT, GW_IN_PROGRESS, GW_BUSY, GW_STORE_FAILED, GW_DEVICE_REJECTED, GW_UNSUPPORTED };
#define GW_BAD_SESSION GW_BAD_BOOT
#define GW_EXPIRED GW_COMMAND_TIMEOUT
enum { GW_BASE_STOP=0, GW_BASE_EVENT=0x20, GW_BASE_TIME_REQ=0x480, GW_BASE_TIME_RSP=0x4a0,
 GW_BASE_ACK=0x80, GW_BASE_KEEPALIVE=0xa0, GW_BASE_ARM=0xc0,
 GW_BASE_POSITION=0x100, GW_BASE_MIT=0x120, GW_BASE_RESULT=0x180,
 GW_BASE_FORCE=0x200, GW_BASE_IMU=0x240, GW_BASE_TACT1_SUM=0x280, GW_BASE_TACT2_SUM=0x2a0,
 GW_BASE_TACT1_ARRAY=0x700, GW_BASE_TACT2_ARRAY=0x720,
 GW_BASE_IDENTITY_REQ=0x400,GW_BASE_IDENTITY_RSP=0x420,GW_BASE_CAPS_REQ=0x440,GW_BASE_CAPS_RSP=0x460,
 GW_BASE_CONFIG_REQ=0x600, GW_BASE_CONFIG_RSP=0x620,GW_BASE_SN_REQ=0x640,GW_BASE_SN_RSP=0x660,GW_BASE_ACTION_REQ=0x680,GW_BASE_ACTION_RSP=0x6a0, GW_BASE_HEARTBEAT=0x160 };
typedef struct { uint32_t id; uint8_t len; bool extended, fd, brs; uint8_t data[64]; uint64_t time_us; } gw_frame_t;
typedef struct {
 uint64_t sample_us, valid_rx_count; uint32_t sample_seq, cfg_revision;
 uint16_t valid_mask; uint8_t flags; bool present, ready;
} gw_sample_meta_t;
/* IMU is already converted to wire units (micro m/s2, micro rad/s, centi-C). */
typedef struct {
 gw_sample_meta_t meta;
 union {
  struct { int32_t a[3], g[3]; int16_t temp; } imu;
  float force[6];
  uint8_t points[GW_POINTS * 3u];
  struct { uint8_t xyz[3], status; } sum;
 } value;
} gw_sample_t;
typedef struct {
 gw_sample_t sample; uint64_t created_us, deadline_us;
 uint16_t report_seq, new_sample_count; uint8_t stream;
 /* Frozen 417-byte tactile logical payload; never read live sources per fragment. */
 uint8_t tactile[417];
} gw_report_t;
typedef struct {
 uint32_t session; uint16_t seq, function; uint64_t execute_us, deadline_us;
 uint8_t native[24];
} gw_motor_command_t;
typedef struct {
 uint32_t input_valid[GW_STREAM_COUNT], input_error[GW_STREAM_COUNT];
 uint32_t input_crc_error[GW_STREAM_COUNT], input_format_error[GW_STREAM_COUNT];
 uint32_t input_fifo_overflow[GW_STREAM_COUNT], input_loss_unknown[GW_STREAM_COUNT]; /* Events, not guessed missing-sample counts. */
 uint32_t reports[GW_STREAM_COUNT], ready_replaced[GW_STREAM_COUNT], report_dropped[GW_STREAM_COUNT];
 uint32_t report_repeated[GW_STREAM_COUNT], report_stale[GW_STREAM_COUNT];
 uint32_t report_rejected[GW_STREAM_COUNT], report_expired[GW_STREAM_COUNT], tactile_group_dropped[2];
 uint32_t active_residence_max_us[GW_STREAM_COUNT], report_delay_max_us[GW_STREAM_COUNT], ready_highwater[GW_STREAM_COUNT];
 uint32_t missed_period[GW_STREAM_COUNT], crc_errors, rx_overflow[2], tx_error[2], bus_off[2];
 uint32_t tx_busy[2], tx_submitted[2], tx_completed[2], rx_highwater[2];
 uint32_t management_highwater, motor_command_highwater, motor_result_highwater, motor_error_highwater;
 uint32_t motor_command_full, motor_result_full, motor_error_overflow, motor_missed_cycles;
 uint32_t motor_command_accepted, motor_response_max_us, motor_submit_lateness_max_us;
 uint32_t motor_rejected, motor_timeout, motor_late, motor_results;
} gw_stats_t;
#endif
