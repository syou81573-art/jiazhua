#ifndef GW_MOTOR_H
#define GW_MOTOR_H
#include "gw_types.h"
typedef enum { GW_MOTOR_BOOT=0,GW_MOTOR_DISARMED,GW_MOTOR_ARMED,GW_MOTOR_RUN,GW_MOTOR_STOPPING,GW_MOTOR_VERIFY_STOP,GW_MOTOR_FAULT } gw_motor_state_t;
/* Agent-owned implementation; foreground-only, no direct controller access. */
void gw_motor_init(uint8_t node,uint32_t boot_id,uint64_t now);
int gw_motor_arm(uint32_t boot_id,uint8_t mode,uint64_t now,uint32_t *session,uint64_t *first_tick);
int gw_motor_enqueue(const gw_motor_command_t *cmd,uint64_t now);
void gw_motor_stop(uint16_t reason,uint64_t now);
void gw_motor_tick(uint64_t now,bool bus_healthy);
bool gw_motor_next_tx(gw_frame_t *out,uint64_t now);
void gw_motor_tx_submitted(uint64_t now);
void gw_motor_tx_complete(uint64_t now,bool ok);
void gw_motor_on_rx(const gw_frame_t *rx,uint64_t now);
bool gw_motor_result_pop(gw_frame_t *native,uint32_t *session,uint16_t *seq,uint16_t *function);
bool gw_motor_error_pop(uint16_t *reason,uint16_t *seq,uint32_t *session);
gw_motor_state_t gw_motor_state(void);
uint32_t gw_motor_session(void);
bool gw_motor_needs_cancel(void);
void gw_motor_cancel_complete(uint64_t now);
/* Validate/encode raw HEMM payloads using actual manual field offsets. */
bool gw_hemm_motion_valid(uint16_t function,const uint8_t native[24]);
#endif
