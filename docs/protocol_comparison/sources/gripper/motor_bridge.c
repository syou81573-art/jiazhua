#include "gw_motor.h"
#include "gw_hemm.h"
#include "gw_hemm_identity.h"
#include "gw_protocol.h"
#include "gw_core.h"
#include <string.h>

#define STOP_TIMEOUT_US 500000u
#define PROBE_INTERVAL_US 10000u
#define IDLE_PROBE_US 100000u
#define QUIET_US 20000u
#define ERROR_CAPACITY 8u
#define IDENTITY_ACK_US 100000u
#define IDENTITY_MAX_ATTEMPTS 3u
typedef enum { TX_NONE,TX_MOTION,TX_DISABLE,TX_STATUS,TX_IDENTITY } tx_kind_t;
typedef struct { gw_frame_t frame; uint32_t session; uint16_t seq,function; } result_t;
typedef struct { uint16_t reason,seq; uint32_t session; } error_t;
static struct {
 gw_motor_state_t state; uint8_t node,mode; uint32_t boot,session,session_counter;
 uint64_t next_tick,last_execute,ack_deadline,probe_due,stage_deadline,quiet_until;
 uint64_t submitted_us,completed_us; bool healthy,cancel_required,stop_intent;
 bool have_seq,submitted,completed,early_rx_valid; uint16_t last_seq,stop_function;
 unsigned stopped_count; tx_kind_t tx_kind;
 gw_frame_t tx,early_rx; gw_motor_command_t active,commands[GW_MOTOR_COMMAND_CAPACITY];
 uint8_t stop_native[24]; unsigned cmd_head,cmd_count;
 result_t results[GW_MOTOR_RESULT_CAPACITY]; unsigned result_head,result_count;
 error_t errors[ERROR_CAPACITY]; unsigned error_head,error_count;
 gw_hemm_status_t latest;
 gw_hemm_identity_t identity; unsigned identity_attempts;
} m;

static uint64_t earlier(uint64_t a,uint64_t b) { return a<b?a:b; }
static void maximum_us(uint32_t *value,uint64_t duration)
{
 uint32_t clipped=duration>UINT32_MAX?UINT32_MAX:(uint32_t)duration;
 if(clipped>*value) *value=clipped;
}
static void missed_due(uint64_t now)
{
 /* Count scheduled slots already due at the one transition to STOP. No
  * extrapolation after STOP, and no claim that a timed-out command never ran. */
 uint64_t count=now>=m.next_tick?(now-m.next_tick)/GW_MOTOR_PERIOD_US+1u:1u;
 gw_stats.motor_missed_cycles+=(uint32_t)(count>UINT32_MAX?UINT32_MAX:count);
}
static void error_push(uint16_t reason,uint16_t seq,uint32_t session)
{
 unsigned at;
 /* The oldest diagnostic is retained; this mailbox is independent of results. */
 if(m.error_count==ERROR_CAPACITY) { ++gw_stats.motor_error_overflow; return; }
 at=(m.error_head+m.error_count)%ERROR_CAPACITY;
 m.errors[at].reason=reason; m.errors[at].seq=seq; m.errors[at].session=session; m.error_count++;
 if(m.error_count>gw_stats.motor_error_highwater) gw_stats.motor_error_highwater=m.error_count;
}
static void clear_tx(void)
{
 m.tx_kind=TX_NONE; m.submitted=false; m.completed=false; m.early_rx_valid=false;
}
static void default_disable(uint8_t mode)
{
 memset(m.stop_native,0,sizeof(m.stop_native)); m.stop_native[0]=21;
 m.stop_function=mode==GW_HEMM_MODE_MIT?GW_HEMM_MIT:GW_HEMM_POSITION;
 if(m.stop_function==GW_HEMM_POSITION) {
  gw_put_f32(m.stop_native+10,1.0f); gw_put_f32(m.stop_native+14,2.0f); gw_put_f32(m.stop_native+18,2.0f);
 }
}

void gw_motor_init(uint8_t node,uint32_t boot_id,uint64_t now)
{
 memset(&m,0,sizeof(m)); m.node=node; m.boot=boot_id; m.healthy=true;
 m.state=(node>0 && node<255)?GW_MOTOR_BOOT:GW_MOTOR_FAULT;
 m.probe_due=now; m.stage_deadline=now+STOP_TIMEOUT_US; default_disable(GW_HEMM_MODE_POSITION);
}

int gw_motor_arm(uint32_t boot_id,uint8_t mode,uint64_t now,uint32_t *session,uint64_t *first_tick)
{
 if(boot_id!=m.boot) return GW_BAD_SESSION;
 if(mode!=GW_HEMM_MODE_POSITION && mode!=GW_HEMM_MODE_MIT) return GW_BAD_PARAMETER;
 if(!session || !first_tick) return GW_BAD_PARAMETER;
 if(m.state!=GW_MOTOR_DISARMED || !m.healthy || m.cancel_required || m.tx_kind!=TX_NONE
    || m.result_count || !m.identity.valid || m.identity.region || !m.identity.application_valid
    || !m.latest.valid || m.latest.mode || m.latest.alarms
    || m.latest.velocity_centirad_s < -2 || m.latest.velocity_centirad_s > 2
    || now<m.latest.rx_us || now-m.latest.rx_us>IDLE_PROBE_US+GW_MOTOR_ACK_US) return GW_BAD_STATE;
 m.session_counter++;
 m.session=m.boot+(m.session_counter*0x9e3779b9u); if(!m.session) m.session=++m.session_counter;
 m.mode=mode; m.next_tick=((now/GW_MOTOR_PERIOD_US)+2u)*GW_MOTOR_PERIOD_US;
 m.have_seq=false; m.cmd_count=0; m.cmd_head=0; m.last_execute=0;
 m.stop_intent=false; default_disable(mode); m.state=GW_MOTOR_ARMED;
 *session=m.session; *first_tick=m.next_tick; return GW_OK;
}

void gw_motor_stop(uint16_t reason,uint64_t now)
{
 uint32_t old_session=m.session; uint16_t seq=m.tx_kind==TX_MOTION?m.active.seq:m.last_seq;
 if(reason!=GW_OK) error_push(reason,seq,old_session);
 if(m.stop_intent) return; /* Repeated STOP must not extend its deadline. */
 m.stop_intent=true; m.session=0; m.cmd_count=0; m.cmd_head=0; m.have_seq=false;
 m.cancel_required=true; m.stopped_count=0; m.stage_deadline=now+STOP_TIMEOUT_US;
 m.quiet_until=now+QUIET_US; m.latest.valid=false;
 /* Keep controller ownership until cancel_complete, including a prepared frame. */
 m.state=m.healthy?GW_MOTOR_STOPPING:GW_MOTOR_FAULT;
}

int gw_motor_enqueue(const gw_motor_command_t *cmd,uint64_t now)
{
 uint64_t expected; unsigned at;
 if(!cmd) return GW_BAD_PARAMETER;
 if(cmd->session!=m.session || !m.session) return GW_BAD_SESSION;
 if(m.state!=GW_MOTOR_ARMED && m.state!=GW_MOTOR_RUN) return GW_BAD_STATE;
 if((m.mode==GW_HEMM_MODE_POSITION && cmd->function!=GW_HEMM_POSITION)
    || (m.mode==GW_HEMM_MODE_MIT && cmd->function!=GW_HEMM_MIT)
    || !gw_hemm_motion_valid(cmd->function,cmd->native) || cmd->native[1]!=1u) return GW_BAD_PARAMETER;
 if(cmd->execute_us<=now || cmd->execute_us<m.next_tick || cmd->deadline_us<=now) {
  gw_motor_stop(GW_EXPIRED,now); return GW_EXPIRED;
 }
 if(cmd->deadline_us<=cmd->execute_us || cmd->deadline_us-cmd->execute_us>GW_MOTOR_ACK_US
    || cmd->execute_us-now>GW_MOTOR_COMMAND_CAPACITY*GW_MOTOR_PERIOD_US) return GW_BAD_PARAMETER;
 expected=m.have_seq?m.last_execute+GW_MOTOR_PERIOD_US:m.next_tick;
 if(cmd->execute_us!=expected || (m.have_seq && cmd->seq!=(uint16_t)(m.last_seq+1u))) return GW_BAD_SEQUENCE;
 if(m.cmd_count==GW_MOTOR_COMMAND_CAPACITY) { ++gw_stats.motor_command_full; gw_motor_stop(GW_QUEUE_FULL,now); return GW_QUEUE_FULL; }
 at=(m.cmd_head+m.cmd_count)%GW_MOTOR_COMMAND_CAPACITY; m.commands[at]=*cmd; m.cmd_count++;
 ++gw_stats.motor_command_accepted;
 if(m.cmd_count>gw_stats.motor_command_highwater) gw_stats.motor_command_highwater=m.cmd_count;
 m.have_seq=true; m.last_seq=cmd->seq; m.last_execute=cmd->execute_us; return GW_OK;
}

static void identity_received(const gw_frame_t *rx)
{
 gw_hemm_identity_t identity;
 if(!gw_hemm_decode_identity(rx,m.node,&identity)) return;
 if(rx->time_us<m.completed_us || rx->time_us>m.ack_deadline) return;
 m.identity=identity; clear_tx();
 if(identity.region!=0 || !identity.application_valid) {
  error_push(GW_SOURCE_NOT_READY,0,0); m.state=GW_MOTOR_FAULT; return;
 }
 m.probe_due=rx->time_us; m.stopped_count=0;
}

static void status_received(const gw_frame_t *rx)
{
 gw_hemm_status_t status;
 if(!gw_hemm_decode_status(rx,m.node,&status)) return;
 if(rx->time_us<m.completed_us || rx->time_us>m.ack_deadline) return;
 m.latest=status; clear_tx();
 m.probe_due=rx->time_us+(m.state==GW_MOTOR_DISARMED?IDLE_PROBE_US:PROBE_INTERVAL_US);
 if(status.mode==0 && status.alarms==0 && status.velocity_centirad_s>=-2 && status.velocity_centirad_s<=2)
  m.stopped_count++;
 else m.stopped_count=0;
 if((m.state==GW_MOTOR_BOOT || m.state==GW_MOTOR_VERIFY_STOP) && m.stopped_count>=2
    && m.identity.valid && !m.identity.region && m.identity.application_valid
    && rx->time_us>=m.quiet_until) {
  m.state=GW_MOTOR_DISARMED; m.stop_intent=false; m.probe_due=rx->time_us+IDLE_PROBE_US;
 }
 /* Read-only polling cannot silently re-enable anything; unexpected movement
    while disarmed invalidates ARM eligibility and asks for an explicit STOP. */
 else if(m.state==GW_MOTOR_DISARMED && !m.stopped_count) m.state=GW_MOTOR_FAULT;
}

static void motion_received(const gw_frame_t *rx,uint64_t now)
{
 gw_hemm_status_t status; unsigned at;
 if(!gw_hemm_decode_motion(rx,m.node,m.active.function,&status)) return;
 if(rx->time_us<m.completed_us) return;
 if(rx->time_us>m.ack_deadline) { ++gw_stats.motor_late; ++gw_stats.motor_timeout; gw_motor_stop(GW_RESULT_UNKNOWN,now); return; }
 maximum_us(&gw_stats.motor_response_max_us,rx->time_us-m.completed_us);
 status.session=m.active.session; status.seq=m.active.seq; m.latest=status;
 if(m.result_count==GW_MOTOR_RESULT_CAPACITY) { ++gw_stats.motor_result_full; gw_motor_stop(GW_QUEUE_FULL,now); return; }
 at=(m.result_head+m.result_count)%GW_MOTOR_RESULT_CAPACITY;
 m.results[at].frame=*rx; m.results[at].session=m.active.session;
 m.results[at].seq=m.active.seq; m.results[at].function=m.active.function; m.result_count++;
 ++gw_stats.motor_results;
 if(m.result_count>gw_stats.motor_result_highwater) gw_stats.motor_result_highwater=m.result_count;
 clear_tx();
 if(status.result!=0 || status.alarms!=0 || status.mode!=m.mode) gw_motor_stop(GW_BAD_STATE,now);
}

void gw_motor_on_rx(const gw_frame_t *rx,uint64_t now)
{
 uint32_t function;
 if(!rx || !rx->extended || !rx->fd || rx->brs || (rx->id&0xffu)!=m.node) return;
 function=rx->id>>8;
 if(function==GW_HEMM_POSITION+0x100u || function==GW_HEMM_MIT+0x100u) {
  gw_hemm_status_t decoded;
  /* HEMM has no transaction sequence. After retirement, a motion/disable ACK
   * cannot be distinguished; count valid unmatched responses, never results. */
  if((m.cancel_required || !m.submitted || m.tx_kind!=TX_MOTION ||
      function!=(uint32_t)m.active.function+0x100u) &&
      gw_hemm_decode_motion(rx,m.node,(uint16_t)(function-0x100u),&decoded)) ++gw_stats.motor_late;
 }
 if(m.cancel_required || m.state==GW_MOTOR_STOPPING || m.state==GW_MOTOR_VERIFY_STOP || m.state==GW_MOTOR_DISARMED) {
  if(function==GW_HEMM_POSITION+0x100u || function==GW_HEMM_MIT+0x100u) {
   m.quiet_until=now+QUIET_US; /* Never use a motion/disable ACK to prove stopped. */
   if(m.state==GW_MOTOR_DISARMED) { m.state=GW_MOTOR_VERIFY_STOP; m.stage_deadline=now+STOP_TIMEOUT_US; m.stopped_count=0; m.probe_due=now; }
   return;
  }
 }
 if(!m.submitted || m.cancel_required) return;
 if((m.tx_kind==TX_STATUS && function!=GW_HEMM_STATUS+0x100u)
    || (m.tx_kind==TX_IDENTITY && function!=GW_HEMM_IDENTITY+0x100u)
    || (m.tx_kind==TX_MOTION && function!=(uint32_t)m.active.function+0x100u)
    || (m.tx_kind!=TX_STATUS && m.tx_kind!=TX_MOTION && m.tx_kind!=TX_IDENTITY)) return;
 if(!m.completed) {
  /* RX ISR may precede the foreground TX-event drain. Defer until the actual
     TX completion timestamp is available; never base age on processing time. */
  if(!m.early_rx_valid) { m.early_rx=*rx; m.early_rx_valid=true; } return;
 }
 if(m.tx_kind==TX_STATUS) status_received(rx);
 else if(m.tx_kind==TX_IDENTITY) identity_received(rx);
 else motion_received(rx,now);
}

void gw_motor_tick(uint64_t now,bool bus_healthy)
{
 m.healthy=bus_healthy;
 if(!bus_healthy) {
  if(m.state!=GW_MOTOR_FAULT || !m.stop_intent) gw_motor_stop(GW_BUS_FAULT,now);
  m.state=GW_MOTOR_FAULT; return;
 }
 if(m.stop_intent && m.state==GW_MOTOR_FAULT && now<m.stage_deadline) m.state=GW_MOTOR_STOPPING;
 if(m.cancel_required) return;
 if((m.state==GW_MOTOR_BOOT || m.state==GW_MOTOR_STOPPING || m.state==GW_MOTOR_VERIFY_STOP)
    && now>m.stage_deadline) {
  error_push(GW_RESULT_UNKNOWN,0,0); m.state=GW_MOTOR_FAULT;
  if(m.tx_kind!=TX_NONE) m.cancel_required=true;
  return;
 }
 if(m.tx_kind==TX_MOTION) {
  uint64_t deadline=m.completed?m.ack_deadline:m.active.deadline_us;
  if(now>deadline) { ++gw_stats.motor_timeout; gw_motor_stop(GW_RESULT_UNKNOWN,now); }
  return;
 }
 if((m.tx_kind==TX_STATUS || m.tx_kind==TX_IDENTITY) && now>m.ack_deadline) {
  /* A timed-out request may still reside in hardware: cancel before reuse. */
  if(m.submitted && !m.completed) { m.cancel_required=true; m.state=GW_MOTOR_FAULT; return; }
  if(m.tx_kind==TX_IDENTITY && m.identity_attempts>=IDENTITY_MAX_ATTEMPTS) {
   clear_tx(); error_push(GW_SOURCE_NOT_READY,0,0); m.state=GW_MOTOR_FAULT; return;
  }
  clear_tx(); m.stopped_count=0; m.probe_due=now+PROBE_INTERVAL_US;
 }
 if(m.state!=GW_MOTOR_ARMED && m.state!=GW_MOTOR_RUN) return;
 if(now<m.next_tick) return;
 if(now-m.next_tick>=GW_MOTOR_PERIOD_US || !m.cmd_count || m.tx_kind!=TX_NONE) { missed_due(now); gw_motor_stop(GW_EXPIRED,now); return; }
 m.active=m.commands[m.cmd_head]; m.cmd_head=(m.cmd_head+1u)%GW_MOTOR_COMMAND_CAPACITY; m.cmd_count--;
 if(m.active.execute_us!=m.next_tick || now>=m.active.deadline_us) { missed_due(now); gw_motor_stop(GW_EXPIRED,now); return; }
 m.next_tick+=GW_MOTOR_PERIOD_US; m.state=GW_MOTOR_RUN;
 gw_hemm_request(&m.tx,m.node,m.active.function,m.active.native); m.tx_kind=TX_MOTION;
 m.submitted=false; m.completed=false; m.early_rx_valid=false;
 memcpy(m.stop_native,m.active.native,24); m.stop_native[1]=0; m.stop_function=m.active.function;
}

bool gw_motor_next_tx(gw_frame_t *out,uint64_t now)
{
 if(!out || !m.healthy || m.cancel_required || m.submitted) return false;
 if(m.tx_kind==TX_MOTION && now>=m.active.deadline_us) { ++gw_stats.motor_missed_cycles; gw_motor_stop(GW_EXPIRED,now); return false; }
 if(m.tx_kind==TX_NONE) {
  if(m.state==GW_MOTOR_STOPPING) {
   if(now>m.stage_deadline) return false;
   gw_hemm_request(&m.tx,m.node,m.stop_function,m.stop_native); m.tx_kind=TX_DISABLE;
  } else if((m.state==GW_MOTOR_BOOT || m.state==GW_MOTOR_VERIFY_STOP || m.state==GW_MOTOR_DISARMED)
             && now>=m.probe_due) {
   if(!m.identity.valid) {
    if(m.identity_attempts>=IDENTITY_MAX_ATTEMPTS) {
     error_push(GW_SOURCE_NOT_READY,0,0); m.state=GW_MOTOR_FAULT; return false;
    }
    gw_hemm_identity_request(&m.tx,m.node); m.tx_kind=TX_IDENTITY;
    ++m.identity_attempts; m.ack_deadline=now+IDENTITY_ACK_US;
   } else {
    gw_hemm_request(&m.tx,m.node,GW_HEMM_STATUS,0); m.tx_kind=TX_STATUS; m.ack_deadline=now+GW_MOTOR_ACK_US;
   }
  } else return false;
 }
 *out=m.tx; return true;
}

void gw_motor_tx_submitted(uint64_t now)
{
 if(m.tx_kind==TX_NONE || m.submitted || m.cancel_required) return;
 m.submitted=true; m.submitted_us=now;
 if(m.tx_kind==TX_MOTION && now>=m.active.execute_us)
  maximum_us(&gw_stats.motor_submit_lateness_max_us,now-m.active.execute_us);
}

void gw_motor_tx_complete(uint64_t now,bool ok)
{
 gw_frame_t early;
 if(!m.submitted || m.cancel_required) return;
 if(!ok) { gw_motor_stop(GW_BUS_FAULT,now); return; }
 m.completed=true; m.completed_us=now;
 if(m.tx_kind==TX_DISABLE) {
  clear_tx(); m.state=GW_MOTOR_VERIFY_STOP; m.stopped_count=0; m.probe_due=now; return;
 }
 if(m.tx_kind==TX_MOTION) m.ack_deadline=earlier(now+GW_MOTOR_ACK_US,m.active.deadline_us);
 else if(m.tx_kind==TX_STATUS) m.ack_deadline=now+GW_MOTOR_ACK_US;
 else if(m.tx_kind==TX_IDENTITY) m.ack_deadline=now+IDENTITY_ACK_US;
 if(m.early_rx_valid) { early=m.early_rx; m.early_rx_valid=false; gw_motor_on_rx(&early,now); }
 if(m.tx_kind==TX_MOTION && now>m.active.deadline_us) {
  if(!m.cancel_required) ++gw_stats.motor_timeout;
  gw_motor_stop(GW_RESULT_UNKNOWN,now);
 }
}

bool gw_motor_needs_cancel(void) { return m.cancel_required; }
void gw_motor_cancel_complete(uint64_t now)
{
 if(!m.cancel_required) return;
 clear_tx(); m.cancel_required=false; m.quiet_until=now+QUIET_US; m.probe_due=now;
 if(m.stop_intent && m.healthy && now<m.stage_deadline) m.state=GW_MOTOR_STOPPING;
}
bool gw_motor_result_pop(gw_frame_t *native,uint32_t *session,uint16_t *seq,uint16_t *function)
{
 result_t *r;
 if(!m.result_count || !native || !session || !seq || !function) return false;
 r=&m.results[m.result_head]; *native=r->frame; *session=r->session; *seq=r->seq; *function=r->function;
 m.result_head=(m.result_head+1u)%GW_MOTOR_RESULT_CAPACITY; m.result_count--; return true;
}
bool gw_motor_error_pop(uint16_t *reason,uint16_t *seq,uint32_t *session)
{
 error_t *e;
 if(!m.error_count || !reason || !seq || !session) return false;
 e=&m.errors[m.error_head]; *reason=e->reason; *seq=e->seq; *session=e->session;
 m.error_head=(m.error_head+1u)%ERROR_CAPACITY; m.error_count--; return true;
}
gw_motor_state_t gw_motor_state(void) { return m.state; }
uint32_t gw_motor_session(void) { return m.session; }
bool gw_motor_latest(gw_hemm_status_t *out) { if(!out) return false; *out=m.latest; return out->valid; }
bool gw_motor_identity(gw_hemm_identity_t *out) { if(!out) return false; *out=m.identity; return out->valid; }
uint32_t gw_motor_background_budget_us(uint64_t now)
{
 uint64_t remaining,limit;
 if(m.cancel_required || m.state==GW_MOTOR_STOPPING) return 0;
 if(m.tx_kind==TX_MOTION) {
  if(!m.submitted) return 0;
  /* CAN ISR captures replies while bounded SPI work executes. A 3-4 ms
   * legitimate reply must not starve sensor acquisition every 5 ms cycle.
   * The caller drains timestamped RX before evaluating the deadline. */
  limit=earlier(m.next_tick,m.completed?m.ack_deadline:m.active.deadline_us);
  if(now>=limit) return 0;
  remaining=limit-now;
  return remaining>UINT32_MAX?UINT32_MAX:(uint32_t)remaining;
 }
 if(m.tx_kind!=TX_NONE) return 0;
 if(m.state!=GW_MOTOR_ARMED && m.state!=GW_MOTOR_RUN) return UINT32_MAX;
 if(now>=m.next_tick) return 0;
 remaining=m.next_tick-now; return remaining>UINT32_MAX?UINT32_MAX:(uint32_t)remaining;
}
