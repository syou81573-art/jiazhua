#ifndef GW_HEMM_H
#define GW_HEMM_H
#include "gw_motor.h"
#define GW_HEMM_POSITION 0x110u
#define GW_HEMM_MIT 0x115u
#define GW_HEMM_STATUS 0x120u
#define GW_HEMM_MODE_POSITION 3u
#define GW_HEMM_MODE_MIT 5u
#define GW_MOTOR_PERIOD_US 5000u
#define GW_MOTOR_ACK_US 4000u
#define GW_MOTOR_COMMAND_CAPACITY 4u
#define GW_MOTOR_RESULT_CAPACITY 8u
/* A complete foreground-owned snapshot. Units follow the HEMM wire manual. */
typedef struct {
 uint64_t rx_us; uint32_t session; uint16_t seq, alarms;
 int32_t position_millirad; int16_t velocity_centirad_s, torque_millnm;
 int16_t temperature_decic; uint8_t mode, rec, tec, result;
 float measured_iq; bool valid, from_motion, has_iq;
} gw_hemm_status_t;
bool gw_hemm_decode_status(const gw_frame_t *f,uint8_t node,gw_hemm_status_t *out);
bool gw_hemm_decode_motion(const gw_frame_t *f,uint8_t node,uint16_t function,gw_hemm_status_t *out);
void gw_hemm_request(gw_frame_t *f,uint8_t node,uint16_t function,const uint8_t *native);
/* Call from the same foreground owner as gw_motor_tick, not an interrupt. */
bool gw_motor_latest(gw_hemm_status_t *out);
/* Foreground budget before the next motor deadline; 0 while TX/RX is active. */
uint32_t gw_motor_background_budget_us(uint64_t now);
#endif
