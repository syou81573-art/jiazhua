#ifndef GW_HEARTBEAT_H
#define GW_HEARTBEAT_H
#include "gw_types.h"

/* The compact heartbeat is versioned separately from legacy protocol frames. */
#define GW_HEARTBEAT_VERSION 0x27u
#define GW_HEARTBEAT_LENGTH 20u
#define GW_HEARTBEAT_PERIOD_US 100000u
#define GW_HEARTBEAT_FAULT_MASK 0x01ffu

enum {
    GW_HEARTBEAT_RUNTIME_INITIALIZING=0,
    GW_HEARTBEAT_RUNTIME_READY=1,
    GW_HEARTBEAT_RUNTIME_FAULT=2
};
enum {
    GW_HEARTBEAT_MOTOR_IDLE=0,
    GW_HEARTBEAT_MOTOR_ACTIVE=1,
    GW_HEARTBEAT_MOTOR_STOPPING=2,
    GW_HEARTBEAT_MOTOR_FAULT=3
};

typedef struct {
    uint32_t boot_id, uptime_ms;
    uint8_t ready_mask, runtime_state, motor_state;
    uint16_t fault_mask;
} gw_heartbeat_snapshot_t;

/* Reject invalid fields without changing out. All multibyte fields are LE. */
bool gw_encode_heartbeat(gw_frame_t *out,uint8_t node,uint16_t seq,uint64_t now_us,
                         const gw_heartbeat_snapshot_t *state);
#endif
