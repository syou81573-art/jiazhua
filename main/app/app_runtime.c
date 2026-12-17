#include "gw_core.h"
#include "gw_port.h"
#include "gw_protocol.h"
#include "gw_motor.h"
#include "gw_startup.h"
#include "gw_health.h"
#include "gw_hemm_identity.h"
#if GW_HEARTBEAT_ONLY
#include "gw_heartbeat.h"
#include "gw_heartbeat_log.h"
#include "gw_hemm.h"
static uint64_t heartbeat_boot_us;
#endif
#include <string.h>

#define MANAGEMENT_DEPTH 8u
#define RESULT_RESIDENCE_US 15000u
typedef struct { bool valid; uint8_t fragment; uint64_t entered_us; gw_report_t report; } active_report_t;
enum { TX_NONE, TX_MANAGEMENT, TX_EVENT, TX_RESULT, TX_SENSOR, TX_HEARTBEAT, TX_ACK };
static active_report_t active[GW_STREAM_COUNT];
static gw_frame_t event_frame, heartbeat, result_frame;
#if !GW_HEARTBEAT_ONLY
static gw_frame_t management[MANAGEMENT_DEPTH], ack_frame;
#endif
static unsigned mq_head,mq_count;
static bool event_ready,heartbeat_ready,result_ready,ack_ready,tx_pending,can0_fault,motor_pending;
static uint8_t tx_kind,tx_stream;
static uint64_t result_deadline,next_heartbeat,next_management,tx_deadline;
static uint16_t heartbeat_seq,event_seq;
static uint32_t event_count;
static uint32_t health_notified;

static void event(uint16_t code,uint8_t source,uint32_t detail,uint64_t now)
{
 gw_encode_header(&event_frame,GW_BASE_EVENT,gw_config.node,32,0,event_seq++,now);
 gw_put_u16(event_frame.data+8,code); event_frame.data[10]=source; event_frame.data[11]=2;
 gw_put_u32(event_frame.data+12,++event_count); gw_put_u32(event_frame.data+16,detail);
 gw_put_u32(event_frame.data+24,gw_motor_session()); event_ready=true;
}
/* Once a frame enters hardware, only completion or confirmed cancellation may
 * release that slot. Events arriving meanwhile coalesce in a separate READY. */
#if !GW_HEARTBEAT_ONLY
static bool management_push(const gw_frame_t *f)
{
 if(mq_count==MANAGEMENT_DEPTH) return false;
 management[(mq_head+mq_count)%MANAGEMENT_DEPTH]=*f; ++mq_count;
 if(mq_count>gw_stats.management_highwater) gw_stats.management_highwater=mq_count;
 return true;
}
static void ack(uint16_t base,uint16_t seq,uint16_t status,uint32_t detail,uint32_t v0,uint32_t v1,uint64_t now)
{
 gw_frame_t f; gw_encode_header(&f,GW_BASE_ACK,gw_config.node,32,0,seq,now);
 gw_put_u32(f.data+8,gw_motor_session()); gw_put_u16(f.data+12,base); gw_put_u16(f.data+14,status);
 gw_put_u32(f.data+16,detail); gw_put_u32(f.data+20,v0); gw_put_u32(f.data+24,v1);
 if(ack_ready) event(GW_QUEUE_FULL,0,base,now);
 else { ack_frame=f; ack_ready=true; }
}
#endif
void gw_app_rx_overflow(unsigned bus)
{
 if(bus<2) { ++gw_stats.rx_overflow[bus]; gw_motor_stop(GW_QUEUE_FULL,gw_port_now_us()); }
}
void gw_app_sensor_error(uint8_t stream)
{
 if(stream<GW_STREAM_COUNT) { ++gw_stats.input_error[stream]; gw_store_fault(stream,true); }
}
#if !GW_HEARTBEAT_ONLY
static bool outputs_idle(void)
{
 unsigned i; if(tx_pending) return false;
 for(i=0;i<GW_STREAM_COUNT;i++) if(active[i].valid) return false;
 return true;
}
static bool stat_value(uint16_t key,uint32_t *out)
{
 unsigned index=key&15u,limit=GW_STREAM_COUNT; const uint32_t *values=0;
 gw_device_status_t device;
 if((key&0xfff0u)==0x200u || (key&0xfff0u)==0x210u) {
  if(!gw_startup_status((uint8_t)index,&device)) return false;
  *out=(key&0xfff0u)==0x200u?(uint32_t)device.stage|((uint32_t)device.retries<<8)|((uint32_t)device.error<<16):device.measured_millihz;
  return true;
 }
 if(key==0x300u) { *out=gw_health_fault_mask(); return true; }
 if(key==0x301u) { *out=gw_health_feeds(); return true; }
 if((key>=0x350u && key<=0x352u) || (key>=0x360u && key<=0x362u) || (key>=0x370u && key<=0x372u)) {
  gw_health_metrics_t metrics; gw_health_metrics_copy(&metrics);
  if(key<=0x352u) *out=metrics.stack_free_words[key-0x350u];
  else if(key<=0x362u) *out=metrics.cpu_permille[key-0x360u];
  else *out=key==0x370u?metrics.idle_permille:key==0x371u?metrics.valid:metrics.sequence;
  return true;
 }
 if(key>=0x330u && key<=0x336u) {
  gw_hemm_identity_t identity;
  if(!gw_motor_identity(&identity)) { *out=0; return true; }
  switch(key) {
  case 0x330: *out=identity.application_version; break;
  case 0x331: *out=identity.boot_version; break;
  case 0x332: *out=identity.board_id; break;
  case 0x333: *out=identity.region|((uint32_t)identity.application_valid<<8)|((uint32_t)identity.node<<16)|((uint32_t)identity.valid<<24); break;
  default: *out=gw_get_u32(identity.uid+(key-0x334u)*4u); break;
  }
  return true;
 }
 if(key>=0x310u && key<=0x31eu) {
  switch(key) {
  case 0x310: *out=gw_stats.management_highwater; break;
  case 0x311: *out=gw_stats.motor_command_highwater; break;
  case 0x312: *out=gw_stats.motor_result_highwater; break;
  case 0x313: *out=gw_stats.motor_error_highwater; break;
  case 0x314: *out=gw_stats.motor_command_full; break;
  case 0x315: *out=gw_stats.motor_result_full; break;
  case 0x316: *out=gw_stats.motor_error_overflow; break;
  case 0x317: *out=gw_stats.motor_missed_cycles; break;
  case 0x318: *out=gw_stats.motor_command_accepted; break;
  case 0x319: *out=gw_stats.motor_response_max_us; break;
  case 0x31a: *out=gw_stats.motor_submit_lateness_max_us; break;
  case 0x31b: *out=gw_stats.motor_rejected; break;
  case 0x31c: *out=gw_stats.motor_timeout; break;
  case 0x31d: *out=gw_stats.motor_late; break;
  default: *out=gw_stats.motor_results; break;
  }
  return true;
 }
 switch(key&0xfff0u) {
 case 0x100: values=gw_stats.input_valid; break;
 case 0x110: values=gw_stats.input_error; break;
 case 0x120: values=gw_stats.ready_replaced; break;
 case 0x130: values=gw_stats.report_dropped; break;
 case 0x140: values=gw_stats.missed_period; break;
 case 0x150: values=gw_stats.reports; break;
 case 0x160: values=gw_stats.report_repeated; break;
 case 0x170: values=gw_stats.report_stale; break;
 case 0x180: values=gw_stats.report_rejected; break;
 case 0x190: values=gw_stats.report_expired; break;
 case 0x1a0: values=gw_stats.active_residence_max_us; break;
 case 0x1b0: values=gw_stats.report_delay_max_us; break;
 case 0x1c0: values=gw_stats.ready_highwater; break;
 case 0x1d0: values=gw_stats.input_crc_error; break;
 case 0x1e0: values=gw_stats.input_format_error; break;
 case 0x1f0: values=gw_stats.input_fifo_overflow; break;
 case 0x220: values=gw_stats.input_loss_unknown; break;
 case 0x230: values=gw_stats.tx_busy; limit=2; break;
 case 0x240: values=gw_stats.tx_submitted; limit=2; break;
 case 0x250: values=gw_stats.tx_completed; limit=2; break;
 case 0x260: values=gw_stats.tx_error; limit=2; break;
 case 0x270: values=gw_stats.rx_highwater; limit=2; break;
 case 0x280: values=gw_stats.rx_overflow; limit=2; break;
 case 0x290: values=gw_stats.bus_off; limit=2; break;
 case 0x2a0: values=gw_stats.tactile_group_dropped; limit=2; break;
 default: return false;
 }
 if(index>=limit) return false;
 *out=values[index]; return true;
}
static void config_request(const gw_frame_t *f,uint64_t now)
{
 uint16_t key=gw_get_u16(f->data+8),status=GW_OK;
 uint8_t op=f->data[10],type=f->data[11]; uint32_t value=gw_get_u32(f->data+16);
 unsigned stream=0; gw_frame_t out;
 if(key>=0x100) { if(op!=0 || type!=0 || !stat_value(key,&value)) status=GW_BAD_PARAMETER; }
 else if(key<1 || key>4 || type!=0 || op>1) status=GW_BAD_PARAMETER;
 else {
  stream=key==1?GW_IMU:key==2?GW_FORCE:key==3?GW_TACT1_ARRAY:GW_TACT2_ARRAY;
  if(op==1) {
   gw_motor_state_t state=gw_motor_state();
   if(gw_get_u32(f->data+12)!=gw_config.revision) status=GW_BAD_PARAMETER;
   else if(state!=GW_MOTOR_DISARMED || !outputs_idle()) status=GW_BAD_STATE;
   else if(!value || value>(stream<GW_TACT1_ARRAY?200000u:83300u) || gw_get_u32(f->data+20)) status=GW_BAD_PARAMETER;
   else {
    gw_config.rate_millihz[stream]=value;
    if(stream>=GW_TACT1_ARRAY) gw_config.rate_millihz[stream+1]=value;
    ++gw_config.revision;
    gw_mailbox_clear(); gw_store_invalidate(); gw_report_init(now);
   }
  }
  value=gw_config.rate_millihz[stream];
 }
 gw_encode_header(&out,GW_BASE_CONFIG_RSP,gw_config.node,32,0,gw_get_u16(f->data+2),now);
 gw_put_u16(out.data+8,key); out.data[10]=op; out.data[11]=type;
 gw_put_u32(out.data+12,gw_config.revision); gw_put_u32(out.data+16,value); gw_put_u16(out.data+24,status);
 management_push(&out);
}
#endif
void gw_app_receive_can0(const gw_frame_t *f,uint64_t now)
{
#if GW_HEARTBEAT_ONLY
 /* This diagnostic profile accepts only a valid 0x27 STOP. The legacy
  * session/ARM/motion/config implementation is not a 0x27 control endpoint. */
 gw_frame_t stop; uint16_t stop_base;
 if(!f || f->data[0]!=GW_HEARTBEAT_VERSION || (f->id&~31u)!=GW_BASE_STOP) return;
 stop=*f; stop.data[0]=GW_VERSION;
 if(gw_decode_host(&stop,gw_config.node,&stop_base)==GW_OK)
  gw_motor_stop(gw_get_u16(stop.data+8),now);
#else
 uint16_t base=(uint16_t)(f->id&~31u),seq; int status=gw_decode_host(f,gw_config.node,&base);
 uint32_t session=0; uint64_t first=0; gw_frame_t reply; gw_motor_command_t command;
 if(f->extended || !f->fd || f->len<8 || f->id>0x7ffu) return;
 /* Do not answer traffic addressed to another node or our own TX IDs. */
 if(f->id!=0 && (f->id&31u)!=gw_config.node) return;
 if(base!=GW_BASE_STOP && base!=GW_BASE_TIME_REQ && base!=GW_BASE_KEEPALIVE &&
    base!=GW_BASE_ARM && base!=GW_BASE_POSITION && base!=GW_BASE_MIT && base!=GW_BASE_CONFIG_REQ) return;
 seq=gw_get_u16(f->data+2);
 if(status!=GW_OK) { ack(base,seq,(uint16_t)status,0,0,0,now); return; }
 if(base==GW_BASE_STOP) {
  gw_motor_stop(gw_get_u16(f->data+8),now);
  event(0x100u,0,gw_get_u16(f->data+8),now); return;
 }
 if(base==GW_BASE_POSITION || base==GW_BASE_MIT) {
  status=gw_decode_motor(f,gw_config.node,now,&command);
  if(status==GW_OK) status=gw_motor_enqueue(&command,now);
  if(status!=GW_OK) { ++gw_stats.motor_rejected; ack(base,seq,(uint16_t)status,0,0,0,now); }
  return;
 }
 if(base==GW_BASE_KEEPALIVE) {
  if(gw_get_u32(f->data+8)!=gw_motor_session() || !gw_motor_session()) ack(base,seq,GW_BAD_SESSION,0,0,0,now);
  return; /* KEEPALIVE never extends a missing motion command deadline. */
 }
 if((base==GW_BASE_ARM && ack_ready) || (base!=GW_BASE_ARM && mq_count==MANAGEMENT_DEPTH)) { event(GW_QUEUE_FULL,0,base,now); return; }
 if(base==GW_BASE_TIME_REQ) {
  gw_encode_header(&reply,GW_BASE_TIME_RSP,gw_config.node,32,0,seq,now);
  memcpy(reply.data+8,f->data+8,8); gw_put_u64(reply.data+16,f->time_us?f->time_us:now);
  management_push(&reply); return;
 }
 if(base==GW_BASE_CONFIG_REQ) { config_request(f,now); return; }
 if(base==GW_BASE_ARM) {
  if(gw_get_u32(f->data+20)!=gw_config.revision) status=GW_BAD_PARAMETER;
  else if(!gw_control_ready(now)) status=GW_SOURCE_NOT_READY;
  else status=gw_motor_arm(gw_get_u32(f->data+8),f->data[16],now,&session,&first);
  ack(base,seq,(uint16_t)status,0,(uint32_t)first,5000u,now);
 }
#endif
}
static void active_release(unsigned stream,uint64_t now,bool dropped,bool expired)
{
 active_report_t *a=&active[stream]; uint64_t age;
 if(!a->valid) return;
 age=now>=a->entered_us?now-a->entered_us:0;
 if(age>gw_stats.active_residence_max_us[stream]) gw_stats.active_residence_max_us[stream]=(uint32_t)(age>UINT32_MAX?UINT32_MAX:age);
 if(dropped) {
  ++gw_stats.report_dropped[stream];
  if(stream==GW_TACT1_ARRAY || stream==GW_TACT2_ARRAY) ++gw_stats.tactile_group_dropped[stream==GW_TACT2_ARRAY];
 }
 if(expired) ++gw_stats.report_expired[stream];
 a->valid=false;
}
static void tx_completed(bool ok,uint64_t now)
{
 if(!tx_pending) return;
 if(!ok) { ++gw_stats.tx_error[0]; gw_motor_stop(GW_BUS_FAULT,now); event(GW_BUS_FAULT,0,tx_kind,now); }
 if(tx_kind==TX_SENSOR) {
  active_report_t *a=&active[tx_stream];
  if(ok && (tx_stream==GW_TACT1_ARRAY || tx_stream==GW_TACT2_ARRAY) && a->fragment<4) ++a->fragment;
  else active_release(tx_stream,now,!ok,!ok && now>a->report.deadline_us);
 }
 /* Management/event/result buffers were copied out or removed at submission;
  * the port owns its immutable hardware copy until this completion. */
 if(tx_kind==TX_RESULT && !ok) event(GW_RESULT_UNKNOWN,1,0,now);
 tx_pending=false; tx_kind=TX_NONE;
}
static void clear_output(uint64_t now)
{
 unsigned i;
 for(i=0;i<GW_STREAM_COUNT;i++) active_release(i,now,true,false);
 gw_mailbox_clear(); result_ready=ack_ready=false; mq_head=mq_count=0; heartbeat_ready=false;
 event(GW_BUS_FAULT,0,0,now);
}
static void maintain_can0(uint64_t now)
{
 bool healthy=gw_port_can_healthy(0); unsigned i;
 if(!healthy) {
  if(!can0_fault) { ++gw_stats.bus_off[0]; can0_fault=true; gw_mailbox_enable(false); gw_motor_stop(GW_BUS_FAULT,now); }
  if(gw_port_can_cancel(0)) { tx_pending=false; tx_kind=TX_NONE; clear_output(now); }
  return;
 }
 if(can0_fault) {
  if(!gw_port_can_cancel(0)) return;
  tx_pending=false; tx_kind=TX_NONE; clear_output(now); can0_fault=false; gw_mailbox_enable(true);
 }
 if(tx_pending && now>tx_deadline && gw_port_can_cancel(0)) {
  tx_completed(false,now);
 }
 for(i=0;i<GW_STREAM_COUNT;i++) if(active[i].valid && now>active[i].report.deadline_us) {
  if(tx_pending && tx_kind==TX_SENSOR && tx_stream==i) {
   if(!gw_port_can_cancel(0)) continue;
   tx_pending=false; tx_kind=TX_NONE;
  }
  active_release(i,now,true,true);
 }
 if(result_ready && now>result_deadline) {
  result_ready=false; gw_motor_stop(GW_RESULT_UNKNOWN,now); event(GW_RESULT_UNKNOWN,1,0,now);
  gw_put_u32(event_frame.data+24,gw_get_u32(result_frame.data+8));
 }
}
#if !GW_HEARTBEAT_ONLY
static void prepare_result(uint64_t now)
{
 gw_frame_t raw; uint32_t session; uint16_t seq,function;
 if(result_ready || (tx_pending && tx_kind==TX_RESULT)) return;
 if(!gw_motor_result_pop(&raw,&session,&seq,&function)) return;
 if(raw.len!=48 || raw.data[0]!=32) { gw_motor_stop(GW_BAD_LENGTH,now); event(GW_BAD_LENGTH,1,raw.len,now); return; }
 result_deadline=raw.time_us+RESULT_RESIDENCE_US;
 if(now>result_deadline) {
  gw_motor_stop(GW_RESULT_UNKNOWN,now); event(GW_RESULT_UNKNOWN,1,seq,now);
  gw_put_u32(event_frame.data+24,session); return;
 }
 gw_encode_header(&result_frame,GW_BASE_RESULT,gw_config.node,64,GW_VALID,seq,raw.time_us);
 gw_put_u32(result_frame.data+8,session); gw_put_u16(result_frame.data+12,function);
 result_frame.data[14]=gw_config.motor_node; result_frame.data[15]=48;
 memcpy(result_frame.data+16,raw.data,48); result_ready=true;
}
#endif
static void schedule_can0(uint64_t now)
{
#if !GW_HEARTBEAT_ONLY
 static const uint8_t priority[]={GW_FORCE,GW_IMU,GW_TACT1_SUM,GW_TACT2_SUM,GW_TACT1_ARRAY,GW_TACT2_ARRAY};
 unsigned j;
#endif
 gw_frame_t f; uint8_t kind=TX_NONE,stream=0; int rc;
 if(tx_pending || can0_fault) return;
#if GW_HEARTBEAT_ONLY
 if(!heartbeat_ready) return;
 f=heartbeat; kind=TX_HEARTBEAT;
#else
 if(event_ready) { f=event_frame; kind=TX_EVENT; }
 else if(ack_ready) { f=ack_frame; kind=TX_ACK; }
 else if(result_ready) { f=result_frame; kind=TX_RESULT; }
 else if(mq_count && now>=next_management) {
  f=management[mq_head]; kind=TX_MANAGEMENT;
  if((f.id&~31u)==GW_BASE_TIME_RSP) gw_put_u64(f.data+24,now);
 } else {
  for(j=0;j<GW_STREAM_COUNT;j++) {
   stream=priority[j];
   if(!active[stream].valid && gw_mailbox_take(stream,&active[stream].report)) { active[stream].valid=true; active[stream].fragment=0; active[stream].entered_us=now; }
   if(!active[stream].valid) continue;
   if(now>active[stream].report.deadline_us) { active_release(stream,now,true,true); continue; }
   if(gw_encode_report(&active[stream].report,gw_config.node,active[stream].fragment,&f)) { kind=TX_SENSOR; break; }
   active_release(stream,now,true,false); ++gw_stats.report_rejected[stream];
  }
  if(kind==TX_NONE && heartbeat_ready) { f=heartbeat; kind=TX_HEARTBEAT; }
 }
#endif
 if(kind==TX_NONE) return;
 rc=gw_port_can_send(0,&f);
 if(rc==0) { ++gw_stats.tx_busy[0]; return; }
 if(rc<0) { ++gw_stats.tx_error[0]; gw_motor_stop(GW_BUS_FAULT,now); return; }
 tx_pending=true; tx_kind=kind; tx_stream=stream;
 ++gw_stats.tx_submitted[0];
 tx_deadline=kind==TX_SENSOR?active[stream].report.deadline_us:kind==TX_RESULT?result_deadline:now+100000u;
 if(kind==TX_EVENT) event_ready=false;
 else if(kind==TX_ACK) ack_ready=false;
 else if(kind==TX_RESULT) result_ready=false;
 else if(kind==TX_HEARTBEAT) heartbeat_ready=false;
 else if(kind==TX_MANAGEMENT) { mq_head=(mq_head+1)%MANAGEMENT_DEPTH; --mq_count; next_management=now+50000u; }
}
static void make_heartbeat(uint64_t now)
{
 if(now<next_heartbeat) return;
#if GW_HEARTBEAT_ONLY
 {
  gw_heartbeat_snapshot_t snapshot; gw_hemm_status_t motor;
  gw_hemm_identity_t identity; gw_motor_state_t state=gw_motor_state();
  bool motor_ready=gw_port_can_healthy(1) && gw_motor_identity(&identity) &&
    !identity.region && identity.application_valid && gw_motor_latest(&motor) &&
    now>=motor.rx_us && now-motor.rx_us<=110000u && !motor.alarms;
  /* Absolute deadlines avoid adding task scheduling jitter to every period.
   * Skip missed slots instead of producing a burst of stale heartbeats. */
  next_heartbeat+=((now-next_heartbeat)/GW_HEARTBEAT_PERIOD_US+1u)*GW_HEARTBEAT_PERIOD_US;
  snapshot.boot_id=gw_config.boot_id;
  snapshot.uptime_ms=(uint32_t)((now-heartbeat_boot_us)/1000u);
  snapshot.ready_mask=(uint8_t)(gw_ready_mask()&0x3fu);
  snapshot.fault_mask=(uint16_t)(gw_fault_mask()&0x13fu);
  if(motor_ready && state!=GW_MOTOR_FAULT) snapshot.ready_mask|=0x40u;
  if(gw_port_can_healthy(0)) snapshot.ready_mask|=0x80u;
  else snapshot.fault_mask|=0x80u;
  switch(state) {
  case GW_MOTOR_DISARMED:
   snapshot.motor_state=motor_ready && !motor.mode && motor.velocity_centirad_s>=-2 && motor.velocity_centirad_s<=2
     ?GW_HEARTBEAT_MOTOR_IDLE:GW_HEARTBEAT_MOTOR_FAULT; break;
  case GW_MOTOR_ARMED: case GW_MOTOR_RUN: snapshot.motor_state=GW_HEARTBEAT_MOTOR_ACTIVE; break;
  case GW_MOTOR_FAULT: snapshot.motor_state=GW_HEARTBEAT_MOTOR_FAULT; break;
  default: snapshot.motor_state=GW_HEARTBEAT_MOTOR_STOPPING; break;
  }
  if(snapshot.motor_state==GW_HEARTBEAT_MOTOR_FAULT) {
   snapshot.fault_mask|=0x40u; snapshot.ready_mask&=(uint8_t)~0x40u;
  }
  snapshot.runtime_state=snapshot.fault_mask?GW_HEARTBEAT_RUNTIME_FAULT:
    snapshot.ready_mask==0xffu?GW_HEARTBEAT_RUNTIME_READY:GW_HEARTBEAT_RUNTIME_INITIALIZING;
  heartbeat_ready=gw_encode_heartbeat(&heartbeat,gw_config.node,heartbeat_seq++,now,&snapshot);
  if(heartbeat_ready) gw_heartbeat_log(&heartbeat,gw_stats.tx_completed[0],gw_stats.tx_error[0]);
 }
#else
 next_heartbeat=now+100000u;
 gw_encode_header(&heartbeat,GW_BASE_HEARTBEAT,gw_config.node,32,0,heartbeat_seq++,now);
 gw_put_u32(heartbeat.data+8,gw_config.boot_id); gw_put_u32(heartbeat.data+12,(uint32_t)(now/1000));
 gw_put_u32(heartbeat.data+16,gw_ready_mask()); gw_put_u32(heartbeat.data+20,gw_fault_mask());
 gw_put_u32(heartbeat.data+24,gw_config.revision); heartbeat.data[28]=(uint8_t)gw_runtime_state(); heartbeat.data[29]=(uint8_t)gw_motor_state();
 heartbeat_ready=true;
#endif
}
void gw_app_init(uint32_t boot_id,uint64_t now)
{
 gw_config_defaults(boot_id); gw_store_init(); gw_mailbox_init(); gw_report_init(now); gw_startup_init(now);
 gw_motor_init(gw_config.motor_node,boot_id,now);
 memset(active,0,sizeof(active)); mq_head=mq_count=0; event_ready=heartbeat_ready=result_ready=ack_ready=tx_pending=motor_pending=can0_fault=false;
 tx_kind=TX_NONE; next_heartbeat=next_management=now; event_seq=heartbeat_seq=0; event_count=0;
 health_notified=0;
#if GW_HEARTBEAT_ONLY
 heartbeat_boot_us=now;
#endif
}
void gw_app_step(uint64_t now)
{
 unsigned i; int rc; uint64_t completed; gw_frame_t f; gw_sample_t s; uint16_t reason,seq; uint32_t session;
 gw_port_drain_diagnostics();
 if(gw_health_fault_mask() && !health_notified) {
  health_notified=gw_health_fault_mask(); gw_motor_stop(GW_SOURCE_NOT_READY,now); event(0x101u,0,health_notified,now);
 }
 /* Drain completion before RX: a very fast reply may share this iteration. */
 rc=gw_port_can_tx_poll(0,&completed); if(rc) { if(rc>0) ++gw_stats.tx_completed[0]; tx_completed(rc>0,completed); }
 rc=gw_port_can_tx_poll(1,&completed);
 if(rc && motor_pending) { if(rc>0) ++gw_stats.tx_completed[1]; else ++gw_stats.tx_error[1]; motor_pending=false; gw_motor_tx_complete(completed,rc>0); }
 for(i=0;i<32 && gw_port_can_receive(1,&f);i++) gw_motor_on_rx(&f,now);
 for(i=0;i<32 && gw_port_can_receive(0,&f);i++) gw_app_receive_can0(&f,now);
 for(i=0;i<GW_STREAM_COUNT;i++) if(gw_port_sensor_take((uint8_t)i,&s)) gw_store_update((uint8_t)i,&s);
 gw_startup_step(now);
 if((gw_motor_state()==GW_MOTOR_ARMED || gw_motor_state()==GW_MOTOR_RUN) && !gw_control_ready(now)) gw_motor_stop(GW_SOURCE_NOT_READY,now);
 maintain_can0(now);
 gw_motor_tick(now,gw_port_can_healthy(1));
 if(gw_motor_needs_cancel() && gw_port_can_cancel(1)) { motor_pending=false; gw_motor_cancel_complete(now); }
 if(!motor_pending && !gw_motor_needs_cancel() && gw_motor_next_tx(&f,now)) {
  rc=gw_port_can_send(1,&f);
  if(rc>0) { ++gw_stats.tx_submitted[1]; motor_pending=true; gw_motor_tx_submitted(now); }
  else if(rc<0) { ++gw_stats.tx_error[1]; gw_motor_stop(GW_BUS_FAULT,now); }
  else ++gw_stats.tx_busy[1];
 }
 for(i=0;i<8 && gw_motor_error_pop(&reason,&seq,&session);i++) {
  event(reason,1,seq,now); gw_put_u32(event_frame.data+24,session);
 }
#if !GW_HEARTBEAT_ONLY
 prepare_result(now); gw_report_run_due(now);
#endif
 make_heartbeat(now); schedule_can0(now);
}
