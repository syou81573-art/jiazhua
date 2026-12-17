#include "gw_motor.h"
#include "gw_hemm.h"
#include "gw_hemm_identity.h"
#include "gw_protocol.h"
#include "gw_core.h"
#include "product_profile.h"
#include <float.h>
#include <math.h>
#include <string.h>

/* The latest logical target is repeated. There is no ARM/session, command
 * watchdog, sensor-ready dependency, or backlog of old motion commands. */
typedef enum { TX_NONE,TX_IDENTITY,TX_PARAMETER,TX_STATUS,TX_MOTION,TX_DISABLE,TX_CLEAR } tx_kind_t;
typedef struct { uint16_t base,seq; float value[5]; bool valid; } target_t;
typedef struct { uint16_t base,seq; uint64_t submitted_us; float q; bool valid,saturated; } submitted_t;
typedef struct { uint16_t reason,seq; } error_t;
static const uint16_t parameter_keys[3]={0x0003u,0x0104u,0x0105u};
static struct {
 uint8_t node,parameter_index;
 gw_motor_state_t state;
 bool healthy,inhibited,stop_requested,cancel,submitted,completed,early_valid;
 bool clear_requested,clear_verify,action_ready,soft_enable;
 int action_status;
 uint32_t faults,action_faults,control_mhz,feedback_mhz;
 uint64_t next_control,next_poll,tx_deadline,tx_complete_us,stop_deadline;
 float reference,zero,soft_min,soft_max,max_speed,max_velocity,max_acceleration;
 tx_kind_t kind;
 uint16_t tx_function;
 gw_frame_t tx,early;
 target_t target,prepared,accepted;
 submitted_t record,previous;
 bool prepared_saturated;
 gw_hemm_identity_t identity;
 gw_hemm_status_t latest;
 gw_motor_snapshot_t snapshot;
 error_t errors[8]; unsigned error_head,error_count;
} m;

static uint32_t period_us(uint32_t mhz) { return mhz?1000000000u/mhz:GW_MOTOR_PERIOD_US; }
static float abs_float(float v) { return v<0.0f?-v:v; }
static void max_us(uint32_t *v,uint64_t n) { uint32_t x=n>UINT32_MAX?UINT32_MAX:(uint32_t)n; if(x>*v)*v=x; }
static bool fresh(uint64_t now) { return m.latest.valid && now>=m.latest.rx_us && now-m.latest.rx_us<=GW_MOTOR_STATUS_STALE_US; }
static float product_position(void) { return GW_MOTOR_OPEN_SIGN*((float)m.latest.position_millirad*0.001f-m.reference); }
static float logical_position(void) { return product_position()-m.zero; }
static void push_error(uint16_t reason)
{
 unsigned i;
 if(m.error_count==8u) { ++gw_stats.motor_error_overflow; return; }
 i=(m.error_head+m.error_count)%8u;
 m.errors[i].reason=reason; m.errors[i].seq=m.record.valid?m.record.seq:0u;
 ++m.error_count;
 if(m.error_count>gw_stats.motor_error_highwater)gw_stats.motor_error_highwater=m.error_count;
}
static uint32_t fault_map(uint16_t alarms)
{
 uint32_t f=0;
 if(alarms&0x0004u)f|=1u<<2; /* overcurrent / overload */
 if(alarms&0x0008u)f|=(1u<<3)|(1u<<4); /* backend does not distinguish voltage polarity */
 if(alarms&0x0010u)f|=1u<<7;
 if(alarms&0x0020u)f|=(1u<<5)|(1u<<6); /* backend combines both overtemperatures */
 if(alarms&0x0080u)f|=1u<<11;
 if(alarms&0x0800u)f|=1u<<9;
 if(alarms&(uint16_t)~0x08bcu)f|=1u<<15;
 return f;
}
static void clear_tx(void) { m.kind=TX_NONE; m.submitted=m.completed=m.early_valid=false; }
static bool stationary(uint64_t now)
{
 return fresh(now) && m.latest.mode==0u &&
  m.latest.velocity_centirad_s>=-2 && m.latest.velocity_centirad_s<=2;
}
bool gw_motor_stop_confirmed(uint64_t now) { return stationary(now) && !m.stop_requested && !m.cancel; }
bool gw_motor_control_allowed(uint64_t now)
{
 return m.healthy && !m.inhibited && !m.faults && !m.stop_requested && !m.cancel &&
  m.identity.valid && !m.identity.region && m.identity.application_valid &&
  m.parameter_index==3u && fresh(now) && !m.latest.alarms &&
  (m.state==GW_MOTOR_IDLE || m.state==GW_MOTOR_ACTIVE);
}
bool gw_motor_inhibited(void) { return m.inhibited; }

void gw_motor_caps(gw_motor_caps_t *out)
{
 if(!out)return;
 memset(out,0,sizeof(*out));
 out->control_mask=7u;
 out->max_control_mhz=GW_MOTOR_MAX_CONTROL_MHZ; out->max_feedback_mhz=GW_MOTOR_MAX_FEEDBACK_MHZ;
 /* Finite input domain, not a mechanical travel claim. Native MIT keeps its
  * own +/-1000 rad format check; enabled user soft limits are independent. */
 out->min_position=-FLT_MAX;
 out->max_position=FLT_MAX;
 out->max_velocity=m.max_velocity>0?m.max_velocity:GW_MOTOR_BACKEND_VELOCITY_MAX;
 out->max_acceleration=m.max_acceleration>0?m.max_acceleration:GW_MOTOR_BACKEND_ACCELERATION_MAX;
 out->max_torque=GW_MOTOR_BACKEND_TORQUE_MAX;out->max_kp=GW_MOTOR_BACKEND_KP_MAX;out->max_kd=GW_MOTOR_BACKEND_KD_MAX;
 out->stale_us=GW_MOTOR_STATUS_STALE_US;
 /* Iq is not DC bus current. The temperature is board NTC, not winding. */
 out->physical_mask=0xc7u;
}
void gw_motor_init(uint8_t node,uint32_t boot_id,uint64_t now)
{
 (void)boot_id;
 memset(&m,0,sizeof(m));
 m.node=node;m.healthy=true;m.state=GW_MOTOR_IDLE;
 m.control_mhz=m.feedback_mhz=200000u;
 m.reference=GW_MOTOR_PRODUCT_NATIVE_ZERO;
 m.soft_min=GW_MOTOR_DEFAULT_SOFT_MIN_RAD;m.soft_max=GW_MOTOR_DEFAULT_SOFT_MAX_RAD;
 m.max_speed=m.max_velocity=GW_MOTOR_BACKEND_VELOCITY_MAX;
 m.max_acceleration=GW_MOTOR_BACKEND_ACCELERATION_MAX;
 m.next_control=m.next_poll=now;
 if(!node || node==255u) { m.state=GW_MOTOR_FAULT;m.faults=1u;m.inhibited=true; }
}
int gw_motor_configure(uint32_t control_mhz,uint32_t feedback_mhz,float lo,float hi,bool enabled,float speed)
{
 gw_motor_caps_t c;gw_motor_caps(&c);
 if(control_mhz<1000u || control_mhz>c.max_control_mhz || feedback_mhz<1000u ||
    feedback_mhz>c.max_feedback_mhz || feedback_mhz>control_mhz ||
    !isfinite(lo)||!isfinite(hi)||lo>=hi||
    !isfinite(speed)||speed<=0||speed>c.max_velocity)return GW_BAD_PARAMETER;
 m.control_mhz=control_mhz;m.feedback_mhz=feedback_mhz;
 m.soft_min=lo;m.soft_max=hi;m.soft_enable=enabled;m.max_speed=speed;
 return GW_OK;
}
static bool target_valid(const target_t *t)
{
 gw_motor_caps_t c; unsigned i; float q=t->value[0];
 float native_q=m.reference+GW_MOTOR_OPEN_SIGN*(q+m.zero);
 gw_motor_caps(&c);
 for(i=0;i<5;i++)if(!isfinite(t->value[i]))return false;
 if(!isfinite(native_q) || (m.soft_enable&&(q<m.soft_min || q>m.soft_max)))return false;
 if(t->base==0x100u)return t->value[1]>0 && t->value[1]<=m.max_speed &&
  t->value[2]>0 && t->value[2]<=c.max_acceleration && t->value[3]>0 && t->value[3]<=c.max_acceleration;
 if(t->base==0x120u)return native_q>=-1000.0f && native_q<=1000.0f && abs_float(t->value[1])<=m.max_speed &&
  t->value[2]>=0 && t->value[2]<=c.max_kp && t->value[3]>=0 && t->value[3]<=c.max_kd &&
  abs_float(t->value[4])<=c.max_torque;
 return false;
}
int gw_motor_accept(uint16_t base,uint16_t seq,const float values[5],uint64_t now)
{
 target_t t;
 if(!values)return GW_BAD_PARAMETER;
 memset(&t,0,sizeof(t));t.base=base;t.seq=seq;t.valid=true;memcpy(t.value,values,sizeof(t.value));
 if(m.accepted.valid && m.accepted.seq==seq) {
  if(m.accepted.base==base && memcmp(m.accepted.value,values,sizeof(t.value))==0)return GW_OK;
  ++gw_stats.motor_rejected;return GW_BAD_SEQUENCE;
 }
 if(!target_valid(&t)) { ++gw_stats.motor_rejected;return GW_BAD_PARAMETER; }
 if(!gw_motor_control_allowed(now)) { ++gw_stats.motor_rejected;return GW_BAD_STATE; }
 /* Latest arrival wins, including sequence wrap; 0x2B has no execute time. */
 if(!m.target.valid)m.next_control=now;
 m.target=m.accepted=t;++gw_stats.motor_command_accepted;
 gw_stats.motor_command_highwater=1u;
 return GW_OK;
}
void gw_motor_stop(uint16_t reason,uint64_t now)
{
 if(reason!=GW_OK)push_error(reason);
 m.inhibited=true;m.target.valid=false;
 if(reason==GW_BUS_FAULT || reason==GW_RESULT_UNKNOWN)m.faults|=1u;
 if(reason==GW_BAD_LENGTH || reason==GW_BAD_VERSION)m.faults|=2u;
 if(!m.stop_requested) {
  m.stop_deadline=now+GW_MOTOR_STOP_TIMEOUT_US;m.stop_requested=true;
 }
 if(m.kind!=TX_NONE)m.cancel=true;
 m.state=m.faults?GW_MOTOR_FAULT:GW_MOTOR_STOPPING;
}
static void action_done(int status)
{
 m.clear_requested=m.clear_verify=false;m.action_ready=true;
 m.action_status=status;m.action_faults=m.faults|fault_map(m.latest.alarms);
}
int gw_motor_clear_fault(uint64_t now)
{
 if(m.clear_requested || m.clear_verify)return GW_BUSY;
 if(!m.healthy || !stationary(now) || m.stop_requested || m.cancel)return GW_BAD_STATE;
 m.target.valid=false;
 if(m.latest.alarms) {
  m.clear_requested=true;m.inhibited=true;
  return GW_IN_PROGRESS;
 }
 m.faults=0;m.inhibited=false;m.state=GW_MOTOR_IDLE;
 return GW_OK;
}
bool gw_motor_action_result(int *status,uint32_t *axis_fault)
{
 if(!m.action_ready || !status || !axis_fault)return false;
 *status=m.action_status;*axis_fault=m.action_faults;m.action_ready=false;return true;
}
int gw_motor_set_zero(uint64_t now)
{
 float offset,delta,lo,hi;
 if(!gw_motor_stop_confirmed(now) || m.latest.alarms || m.clear_requested || m.clear_verify)return GW_BAD_STATE;
 offset=product_position();
 if(!isfinite(offset))return GW_DEVICE_REJECTED;
 delta=offset-m.zero;lo=m.soft_min-delta;hi=m.soft_max-delta;
 if(!isfinite(delta)||!isfinite(lo)||!isfinite(hi)||lo>=hi)return GW_BAD_PARAMETER;
 m.zero=offset;m.soft_min=lo;m.soft_max=hi;
 m.target.valid=false;m.record.valid=false;m.previous.valid=false;
 /* Existing sample is in the previous coordinate frame; rebuild immediately. */
 m.snapshot.values[0]=0;m.snapshot.values[7]=0;
 m.snapshot.valid_mask&=(uint16_t)~0x80u;m.snapshot.command_base=0;m.snapshot.cmd_seq=0;m.snapshot.command_submit_us=0;
 return GW_OK;
}
float gw_motor_zero_offset(void) { return m.zero; }
void gw_motor_restore_zero(float offset) { if(isfinite(offset))m.zero=offset; }
void gw_motor_set_reference(float reference) { if(isfinite(reference))m.reference=reference; }
float gw_motor_reference(void) { return m.reference; }

static void capture_status(const gw_hemm_status_t *s,uint64_t now)
{
 submitted_t *record=&m.record;
 gw_motor_snapshot_t *v=&m.snapshot;
 m.latest=*s;
 if(record->valid && record->submitted_us>s->rx_us)record=&m.previous;
 memset(v,0,sizeof(*v));v->sample_us=s->rx_us;
 v->control_mode=s->mode==3u?3u:(s->mode==5u?5u:0u);
 v->valid_mask=0x47u;v->values[0]=logical_position();
 v->values[1]=GW_MOTOR_OPEN_SIGN*(float)s->velocity_centirad_s*0.01f;
 v->values[2]=GW_MOTOR_OPEN_SIGN*(float)s->torque_millnm*0.001f;
 v->values[6]=(float)s->temperature_decic*0.1f;
 v->flags=GW_VALID;
 if(record->valid && record->submitted_us<=s->rx_us) {
  v->command_base=record->base;v->cmd_seq=record->seq;v->command_submit_us=record->submitted_us;
  v->values[7]=record->q-v->values[0];v->valid_mask|=0x80u;
  if(record->saturated)v->flags|=GW_SATURATED;
 }
 ++gw_stats.motor_results;
 if(s->alarms) {
  m.faults|=fault_map(s->alarms);
  if(!m.stop_requested)gw_motor_stop(GW_OK,now);
 }
 if(m.stop_requested && s->mode==0u && s->velocity_centirad_s>=-2 && s->velocity_centirad_s<=2) {
  m.stop_requested=false;m.state=m.faults?GW_MOTOR_FAULT:GW_MOTOR_IDLE;
 }
 if(m.clear_verify) {
  if(s->alarms || s->mode!=0u)action_done(GW_DEVICE_REJECTED);
  else { m.faults=0;m.inhibited=false;m.state=GW_MOTOR_IDLE;action_done(GW_OK); }
 }
 if(!m.target.valid && !m.stop_requested && !m.faults && s->mode!=0u) {
  /* A warm MCU restart cannot inherit an enabled drive's old target. */
  gw_motor_stop(GW_OK,now);
 }
 v->state=(uint8_t)m.state;v->axis_fault_mask=m.faults|fault_map(s->alarms);
}
bool gw_motor_snapshot(gw_motor_snapshot_t *out,uint64_t now)
{
 uint8_t status=0;
 if(!out)return false;
 *out=m.snapshot;out->state=(uint8_t)m.state;out->axis_fault_mask=m.faults|fault_map(m.latest.alarms);
 if(!fresh(now)) { out->flags=(uint8_t)((out->flags&~GW_VALID)|GW_STALE); }
 if(out->axis_fault_mask)out->flags|=GW_SOURCE_FAULT;
 if(gw_motor_stop_confirmed(now))status|=1u;
 if(fresh(now)&&m.latest.mode!=0u)status|=2u;
 if(m.identity.valid && !m.identity.region && m.identity.application_valid && !(m.latest.alarms&0x0090u))status|=4u;
 if(fresh(now))status|=8u;
 if(out->axis_fault_mask)status|=16u;
 if(m.inhibited)status|=32u;
 out->axis_status=status;
 return m.latest.valid;
}
static uint32_t expected_function(void)
{
 if(m.kind==TX_IDENTITY)return GW_HEMM_IDENTITY+0x100u;
 if(m.kind==TX_PARAMETER)return GW_HEMM_PARAMETER+0x100u;
 if(m.kind==TX_STATUS)return GW_HEMM_STATUS+0x100u;
 if(m.kind==TX_CLEAR)return GW_HEMM_CLEAR+0x100u;
 if(m.kind==TX_MOTION || m.kind==TX_DISABLE)return (uint32_t)m.tx_function+0x100u;
 return 0u;
}
void gw_motor_on_rx(const gw_frame_t *rx,uint64_t now)
{
 gw_hemm_status_t s;gw_hemm_identity_t id;float value;uint32_t function;
 tx_kind_t kind=m.kind;
 if(!rx || !rx->extended || !rx->fd || rx->brs || (rx->id&0xffu)!=m.node)return;
 function=rx->id>>8;
 if(m.cancel || !m.submitted || function!=expected_function())return;
 if(!m.completed) { if(!m.early_valid) { m.early=*rx;m.early_valid=true; }return; }
 if(rx->time_us<m.tx_complete_us || rx->time_us>m.tx_deadline) { ++gw_stats.motor_late;return; }
 if(kind==TX_IDENTITY) {
  if(!gw_hemm_decode_identity(rx,m.node,&id))return;
  m.identity=id;clear_tx();m.next_poll=now;
  if(id.region || !id.application_valid) { m.faults|=1u<<13;m.inhibited=true;m.state=GW_MOTOR_FAULT; }
  return;
 }
 if(kind==TX_PARAMETER) {
  if(rx->len!=8u || rx->data[0]!=7u || gw_get_u16(rx->data+1)!=parameter_keys[m.parameter_index] ||
     (rx->data[7]!=1u && rx->data[7]!=4u))return;
  value=gw_get_f32(rx->data+3);
  if(!isfinite(value)||value<=0) { clear_tx();m.faults|=2u;m.inhibited=true;m.state=GW_MOTOR_FAULT;return; }
  if(m.parameter_index<2u) { if(value<m.max_velocity)m.max_velocity=value; }
  else if(value<m.max_acceleration)m.max_acceleration=value;
  if(m.max_speed>m.max_velocity)m.max_speed=m.max_velocity;
  ++m.parameter_index;clear_tx();m.next_poll=now;return;
 }
 if(kind==TX_CLEAR) {
  if(rx->len!=8u || rx->data[0]!=1u)return;
  clear_tx();m.next_poll=now;
  if(rx->data[1])action_done(GW_DEVICE_REJECTED);
  else { m.clear_requested=false;m.clear_verify=true; }
  return;
 }
 if(kind==TX_STATUS) {
  if(!gw_hemm_decode_status(rx,m.node,&s))return;
 } else {
  if(!gw_hemm_decode_motion(rx,m.node,m.tx_function,&s))return;
 }
 max_us(&gw_stats.motor_response_max_us,rx->time_us-m.tx_complete_us);
 clear_tx();capture_status(&s,now);
 if(s.result) { m.faults|=1u<<12;gw_motor_stop(GW_DEVICE_REJECTED,now); }
}
static void make_motion(void)
{
 uint8_t native[24]={0};
 float tau,cap;
 native[0]=21u;native[1]=1u;
 m.prepared=m.target;m.prepared_saturated=false;
 m.tx_function=m.target.base==0x100u?GW_HEMM_POSITION:GW_HEMM_MIT;
 gw_put_f32(native+2,m.reference+GW_MOTOR_OPEN_SIGN*(m.target.value[0]+m.zero));
 if(m.tx_function==GW_HEMM_POSITION) {
  gw_put_f32(native+6,0);gw_put_f32(native+10,m.target.value[1]);
  gw_put_f32(native+14,m.target.value[2]);gw_put_f32(native+18,m.target.value[3]);
 } else {
  /* HEMM native Kp/Kd has no per-command TOTAL torque cap. Calculate the
   * impedance in COMM from fresh feedback and transmit bounded torque using
   * native MIT Kp=Kd=0; this enforces 0x0044 on the total requested output. */
  tau=m.target.value[2]*(m.target.value[0]-logical_position())+
      m.target.value[3]*(m.target.value[1]-GW_MOTOR_OPEN_SIGN*(float)m.latest.velocity_centirad_s*0.01f)+m.target.value[4];
  cap=GW_MOTOR_BACKEND_TORQUE_MAX;
  if(tau>cap) { tau=cap;m.prepared_saturated=true; }
  if(tau< -cap) { tau=-cap;m.prepared_saturated=true; }
  gw_put_f32(native+6,0);gw_put_f32(native+10,0);gw_put_f32(native+14,0);
  gw_put_f32(native+18,GW_MOTOR_OPEN_SIGN*tau);
 }
 gw_hemm_request(&m.tx,m.node,m.tx_function,native);
 m.kind=TX_MOTION;
}
void gw_motor_tick(uint64_t now,bool healthy)
{
 m.healthy=healthy;
 if(!healthy) {
  if(!(m.faults&1u))gw_motor_stop(GW_BUS_FAULT,now);
  m.state=GW_MOTOR_FAULT;return;
 }
 if(m.cancel)return;
 if(m.kind!=TX_NONE && now>m.tx_deadline) {
  ++gw_stats.motor_timeout;
  if(m.clear_requested || m.clear_verify)action_done(GW_RESULT_UNKNOWN);
  if(m.submitted && !m.completed)m.cancel=true;
  if(m.kind==TX_MOTION || m.kind==TX_DISABLE || m.kind==TX_STATUS)gw_motor_stop(GW_RESULT_UNKNOWN,now);
  else if(!m.cancel) { clear_tx();m.next_poll=now+10000u; }
  return;
 }
 if(m.stop_requested && now>m.stop_deadline) {
  m.faults|=1u;m.state=GW_MOTOR_FAULT;
 }
 if(m.target.valid && !fresh(now)) { gw_motor_stop(GW_RESULT_UNKNOWN,now);return; }
 if(m.target.valid && !target_valid(&m.target)) {
  m.faults|=1u<<8;gw_motor_stop(GW_BAD_PARAMETER,now);return;
 }
 if(m.kind!=TX_NONE || m.stop_requested || m.clear_requested || m.clear_verify)return;
 if(m.target.valid && now>=m.next_control) {
  uint32_t period=period_us(m.control_mhz);
  max_us(&gw_stats.motor_submit_lateness_max_us,now-m.next_control);
  /* 0x0317 is command-timeout stops, not skipped scheduling boundaries.
   * This latest-target implementation has no host-command watchdog. */
  m.next_control+=((now-m.next_control)/period+1u)*period;
  make_motion();m.tx_deadline=now+GW_MOTOR_ACK_US;
 }
}
bool gw_motor_next_tx(gw_frame_t *out,uint64_t now)
{
 uint8_t native[24]={0};
 if(!out || !m.healthy || m.cancel || m.submitted)return false;
 if(m.kind==TX_NONE) {
  if(m.stop_requested) {
   native[0]=21u;native[1]=0u;
   if(m.latest.valid)gw_put_f32(native+2,(float)m.latest.position_millirad*0.001f);
   m.tx_function=(m.latest.mode==5u)?GW_HEMM_MIT:GW_HEMM_POSITION;
   if(m.tx_function==GW_HEMM_POSITION) { gw_put_f32(native+10,1);gw_put_f32(native+14,2);gw_put_f32(native+18,2); }
   gw_hemm_request(&m.tx,m.node,m.tx_function,native);m.kind=TX_DISABLE;
  } else if(m.clear_requested) {
   gw_hemm_request(&m.tx,m.node,GW_HEMM_CLEAR,0);m.kind=TX_CLEAR;
  } else if(now>=m.next_poll) {
   if(!m.identity.valid) { gw_hemm_identity_request(&m.tx,m.node);m.kind=TX_IDENTITY; }
   else if(m.parameter_index<3u) {
    native[0]=2u;gw_put_u16(native+1,parameter_keys[m.parameter_index]);
    gw_hemm_request(&m.tx,m.node,GW_HEMM_PARAMETER,native);m.kind=TX_PARAMETER;
   } else { gw_hemm_request(&m.tx,m.node,GW_HEMM_STATUS,0);m.kind=TX_STATUS; }
   m.next_poll=now+period_us(m.feedback_mhz);
  } else return false;
  m.tx_deadline=now+((m.kind==TX_IDENTITY || m.kind==TX_PARAMETER)?100000u:GW_MOTOR_ACK_US);
 }
 *out=m.tx;return true;
}
void gw_motor_tx_submitted(uint64_t now)
{
 if(m.kind==TX_NONE || m.submitted || m.cancel)return;
 m.submitted=true;(void)now;
}
void gw_motor_tx_complete(uint64_t now,bool ok)
{
 gw_frame_t early;
 if(!m.submitted || m.cancel)return;
 if(!ok) { gw_motor_stop(GW_BUS_FAULT,now);return; }
 m.completed=true;m.tx_complete_us=now;
 m.tx_deadline=now+((m.kind==TX_IDENTITY || m.kind==TX_PARAMETER)?100000u:GW_MOTOR_ACK_US);
 if(m.kind==TX_MOTION) {
  m.previous=m.record;m.record.valid=true;m.record.base=m.prepared.base;m.record.seq=m.prepared.seq;
  m.record.q=m.prepared.value[0];m.record.submitted_us=now;m.record.saturated=m.prepared_saturated;
  m.state=GW_MOTOR_ACTIVE;
 }
 if(m.early_valid) { early=m.early;m.early_valid=false;gw_motor_on_rx(&early,now); }
}
bool gw_motor_needs_cancel(void) { return m.cancel; }
void gw_motor_cancel_complete(uint64_t now)
{
 if(!m.cancel)return;
 clear_tx();m.cancel=false;m.next_poll=now;
}
bool gw_motor_error_pop(uint16_t *reason,uint16_t *seq,uint32_t *unused)
{
 error_t *e;
 if(!m.error_count || !reason || !seq || !unused)return false;
 e=&m.errors[m.error_head];*reason=e->reason;*seq=e->seq;*unused=0;
 m.error_head=(m.error_head+1u)%8u;--m.error_count;return true;
}
gw_motor_state_t gw_motor_state(void) { return m.state; }
bool gw_motor_latest(gw_hemm_status_t *out) { if(!out)return false;*out=m.latest;return out->valid; }
bool gw_motor_identity(gw_hemm_identity_t *out) { if(!out)return false;*out=m.identity;return out->valid; }
uint32_t gw_motor_background_budget_us(uint64_t now)
{
 uint64_t due=m.target.valid?m.next_control:m.next_poll;
 if(m.cancel || (m.kind!=TX_NONE && !m.submitted))return 0u;
 if(due<=now)return 0u;
 return due-now>UINT32_MAX?UINT32_MAX:(uint32_t)(due-now);
}
