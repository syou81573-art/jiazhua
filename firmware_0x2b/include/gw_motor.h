#ifndef GW_MOTOR_H
#define GW_MOTOR_H
#include "gw_types.h"
/* One owner: COMM. Motor work never runs in an ISR. */
typedef enum { GW_MOTOR_IDLE=0, GW_MOTOR_ACTIVE=1, GW_MOTOR_STOPPING=2, GW_MOTOR_FAULT=3 } gw_motor_state_t;
#define GW_MOTOR_BOOT GW_MOTOR_IDLE
#define GW_MOTOR_DISARMED GW_MOTOR_IDLE
#define GW_MOTOR_ARMED GW_MOTOR_ACTIVE
#define GW_MOTOR_RUN GW_MOTOR_ACTIVE
#define GW_MOTOR_VERIFY_STOP GW_MOTOR_STOPPING
typedef struct {
 uint64_t sample_us, command_submit_us;
 uint16_t command_base, cmd_seq, valid_mask;
 uint32_t axis_fault_mask;
 uint8_t control_mode, state, flags, axis_status;
 float values[8];
} gw_motor_snapshot_t;
typedef struct {
 uint32_t control_mask, max_control_mhz, max_feedback_mhz, stale_us, physical_mask;
 float min_position,max_position,max_velocity,max_acceleration,max_torque,max_kp,max_kd;
} gw_motor_caps_t;
void gw_motor_init(uint8_t node,uint32_t boot_id,uint64_t now);
int gw_motor_configure(uint32_t control_mhz,uint32_t feedback_mhz,float soft_min,float soft_max,bool soft_enable,float max_speed);
int gw_motor_accept(uint16_t base,uint16_t seq,const float values[5],uint64_t now);
void gw_motor_stop(uint16_t reason,uint64_t now);
int gw_motor_clear_fault(uint64_t now);
int gw_motor_set_zero(uint64_t now);
bool gw_motor_action_result(int *status,uint32_t *axis_fault);
float gw_motor_zero_offset(void);
void gw_motor_restore_zero(float offset);
/* Factory calibration, distinct from the user offset. */
void gw_motor_set_reference(float native_product_zero);
float gw_motor_reference(void);
void gw_motor_caps(gw_motor_caps_t *out);
bool gw_motor_snapshot(gw_motor_snapshot_t *out,uint64_t now);
bool gw_motor_control_allowed(uint64_t now);
bool gw_motor_stop_confirmed(uint64_t now);
bool gw_motor_inhibited(void);
void gw_motor_tick(uint64_t now,bool bus_healthy);
bool gw_motor_next_tx(gw_frame_t *out,uint64_t now);
void gw_motor_tx_submitted(uint64_t now);
void gw_motor_tx_complete(uint64_t now,bool ok);
void gw_motor_on_rx(const gw_frame_t *rx,uint64_t now);
bool gw_motor_error_pop(uint16_t *reason,uint16_t *seq,uint32_t *unused);
gw_motor_state_t gw_motor_state(void);
bool gw_motor_needs_cancel(void);
void gw_motor_cancel_complete(uint64_t now);
uint32_t gw_motor_background_budget_us(uint64_t now);
bool gw_hemm_motion_valid(uint16_t function,const uint8_t native[24]);
#endif
