#include "gw_core.h"
#include "gw_port.h"
#include "gw_protocol.h"
#include "gw_motor.h"
#include "gw_startup.h"
#include "gw_health.h"
#include "gw_nv.h"
#if GW_LOG_ENABLED
#include "gw_heartbeat_log.h"
#endif
#include "../modules/force/force.h"
#include "../modules/motor/product_profile.h"
#include <string.h>
#include <math.h>
#define DEPTH 8u
static gw_frame_t queue[DEPTH],event_frame,heartbeat,motor_frame,inflight;
static unsigned qhead,qcount;
static bool event_ready,heartbeat_ready,motor_ready,tx_pending,motor_pending,can0_fault;
static uint8_t tx_kind,tx_stream;
static uint64_t boot_us,next_heartbeat,next_motor_report,reboot_due,tx_deadline;
static uint64_t next_diagnostics,next_sensor_transfer,next_startup_refresh;
/* Sample one in 64 COMM iterations. [0] samples; [1..8] section total us:
 * diagnostics, TX polls, RX, sensor transfer, motor, management/startup,
 * reports, final schedule. [9..11] startup/transfer/diagnostic run counts. */
volatile uint32_t gw_app_profile[16];
static uint32_t profile_gate;
static uint16_t heartbeat_seq,event_seq,motor_seq;
static uint32_t event_count,last_action_id,last_axis_fault;
typedef struct{bool valid;uint8_t fragment;uint64_t entered;gw_report_t report;} active_t;
static active_t active[GW_STREAM_COUNT];
static const uint8_t outputs[4]={GW_IMU,GW_FORCE,GW_TACT1_ARRAY,GW_TACT2_ARRAY};
enum{TX_NONE,TX_QUEUE,TX_EVENT,TX_MOTOR,TX_SENSOR,TX_HEARTBEAT};
enum{JOB_NONE,JOB_WRITE_SAVE,JOB_SAVE,JOB_FT,JOB_MOTOR};
static unsigned job;
static gw_frame_t accepted_request,last_response;
static bool last_result;
static gw_config_t candidate;
static gw_persist_t persist;
static uint64_t job_deadline;
static void event(uint16_t code,uint8_t source,uint32_t detail,uint64_t now){gw_encode_header(&event_frame,GW_BASE_EVENT,gw_config.node,32,0,event_seq++,now);gw_put_u16(event_frame.data+8,code);event_frame.data[10]=source;event_frame.data[11]=2;gw_put_u32(event_frame.data+12,++event_count);gw_put_u32(event_frame.data+16,detail);event_ready=true;}
static bool push(const gw_frame_t *f){if(qcount>=DEPTH)return false;queue[(qhead+qcount)%DEPTH]=*f;qcount++;if(qcount>gw_stats.management_highwater)gw_stats.management_highwater=qcount;return true;}
static void motor_configure(void){gw_motor_configure(gw_config.motor_control_mhz,gw_config.motor_feedback_mhz,gw_config.soft_min,gw_config.soft_max,gw_config.soft_enabled!=0,gw_config.max_speed);next_motor_report=gw_port_now_us();}
#include "app_diag.inc"
static bool key_read(const gw_config_t *c,uint16_t key,uint8_t type,uint32_t *v0,uint32_t *v1){
 gw_motor_caps_t caps;gw_motor_caps(&caps);*v0=*v1=0;unsigned expect=0;
 if(key==8)expect=3;else if(key==0x20||key==0x42||key==0x43||key==0x45)expect=2;else if(key==0x22||key==0x44)expect=1;
 if(type!=expect)return false;
 if(key>=1&&key<=4){*v0=c->rate_millihz[outputs[key-1]];return true;}
 switch(key){
 case 5:*v0=c->output_mask;break;case 6:*v0=c->motor_control_mhz;break;case 7:*v0=c->motor_feedback_mhz;break;case 8:*v0=c->motor_control_mhz;*v1=c->motor_feedback_mhz;break;
 case 0x10:*v0=c->pending_node;break;case 0x20:memcpy(v0,&c->soft_min,4);memcpy(v1,&c->soft_max,4);break;case 0x21:*v0=c->soft_enabled;break;case 0x22:memcpy(v0,&c->max_speed,4);break;
 case 0x30:*v0=gw_config_status();break;case 0x31:*v0=last_action_id;break;
 case 0x40:*v0=caps.control_mask;break;case 0x41:*v0=caps.max_control_mhz;break;
 case 0x42:memcpy(v0,&caps.min_position,4);memcpy(v1,&caps.max_position,4);break;
 case 0x43:memcpy(v0,&caps.max_velocity,4);memcpy(v1,&caps.max_acceleration,4);break;
 case 0x44:memcpy(v0,&caps.max_torque,4);break;case 0x45:memcpy(v0,&caps.max_kp,4);memcpy(v1,&caps.max_kd,4);break;
 case 0x46:*v0=caps.max_feedback_mhz;break;case 0x47:*v0=caps.stale_us;break;case 0x48:*v0=caps.physical_mask;break;
 case 0x320:case 0x321:{gw_motor_snapshot_t s;memset(&s,0,sizeof(s));gw_motor_snapshot(&s,gw_port_now_us());*v0=key==0x320?s.axis_status:s.axis_fault_mask;break;}
 default:return key>=0x100&&stat_value(key,v0);
 }
 return true;
}
static bool candidate_write(const gw_frame_t *f,gw_config_t *c){
 uint16_t key=gw_get_u16(f->data+8);uint32_t a=gw_get_u32(f->data+16),b=gw_get_u32(f->data+20),old0,old1;float x=gw_get_f32(f->data+16),y=gw_get_f32(f->data+20);gw_motor_caps_t caps;gw_motor_caps(&caps);
 *c=gw_config;if(!key_read(c,key,f->data[11],&old0,&old1))return false;
 if(key>=1&&key<=4){if(!a||a>(key<=2?800000u:83300u))return false;c->rate_millihz[outputs[key-1]]=a;}
 else switch(key){
 case 5:if(a>15)return false;c->output_mask=a;break;
 case 6:if(a<1000||a>caps.max_control_mhz||a<c->motor_feedback_mhz)return false;c->motor_control_mhz=a;break;
 case 7:if(a<1000||a>caps.max_feedback_mhz||a>c->motor_control_mhz)return false;c->motor_feedback_mhz=a;break;
 case 8:if(a<1000||a>caps.max_control_mhz||b<1000||b>caps.max_feedback_mhz||b>a)return false;c->motor_control_mhz=a;c->motor_feedback_mhz=b;break;
 case 0x10:if(a<1||a>31)return false;c->pending_node=a;break;
 case 0x20:if(!isfinite(x)||!isfinite(y)||x>=y)return false;c->soft_min=x;c->soft_max=y;break;
 case 0x21:if(a>1)return false;c->soft_enabled=a;break;
 case 0x22:if(!isfinite(x)||x<=0||x>caps.max_velocity)return false;c->max_speed=x;break;
 default:return false;
 }
 gw_persist_t p0,p1;gw_config_export(&gw_config,&p0);gw_config_export(c,&p1);if(memcmp(&p0,&p1,sizeof(p0)))c->revision++;
 return true;
}
static void config_reply(const gw_frame_t *f,int status,uint64_t now,gw_frame_t *out){
 gw_encode_header(out,GW_BASE_CONFIG_RSP,gw_config.node,32,0,gw_get_u16(f->data+2),now);memcpy(out->data+8,f->data+8,4);gw_put_u32(out->data+12,gw_config.revision);
 uint32_t a=0,b=0;if(status==GW_OK&&!key_read(&gw_config,gw_get_u16(f->data+8),f->data[11],&a,&b))status=GW_BAD_PARAMETER;
 if(status==GW_OK){gw_put_u32(out->data+16,a);gw_put_u32(out->data+20,b);}gw_put_u16(out->data+24,status);
}
static void action_reply(const gw_frame_t *f,int status,uint32_t r0,uint32_t r1,uint64_t now,gw_frame_t *out){gw_encode_header(out,GW_BASE_ACTION_RSP,gw_config.node,32,0,gw_get_u16(f->data+2),now);gw_put_u16(out->data+8,gw_get_u16(f->data+8));gw_put_u16(out->data+10,status);gw_put_u32(out->data+12,gw_config.boot_id);gw_put_u32(out->data+16,gw_get_u32(f->data+16));gw_put_u32(out->data+20,gw_config.revision);gw_put_u32(out->data+24,r0);gw_put_u32(out->data+28,r1);}
static int action_check(const gw_frame_t *f,bool config,uint64_t now){
 uint32_t boot=gw_get_u32(f->data+(config?24:12)),id=gw_get_u32(f->data+(config?28:16));
 if(boot!=gw_config.boot_id)return GW_BAD_BOOT;
 if(id<=last_action_id){
  if(id==last_action_id&&f->id==accepted_request.id&&f->len==accepted_request.len&&!memcmp(f->data,accepted_request.data,f->len)){
   if(last_result){gw_frame_t reply=last_response;gw_put_u32(reply.data+4,(uint32_t)now);push(&reply);}return -1;
  }return GW_BAD_SEQUENCE;
 }
 if(job)return GW_BUSY;
 return GW_OK;
}
static void accept_action(const gw_frame_t *f,bool config){accepted_request=*f;last_action_id=gw_get_u32(f->data+(config?28:16));last_result=false;}
static void finish_job(int status,uint32_t r0,uint32_t r1,uint64_t now){
 if((accepted_request.id&~31u)==GW_BASE_CONFIG_REQ)config_reply(&accepted_request,status,now,&last_response);
 else action_reply(&accepted_request,status,r0,r1,now,&last_response);
 last_result=true;job=JOB_NONE;push(&last_response);
}
static void config_request(const gw_frame_t *f,int status,uint64_t now){
 unsigned op=f->data[10];gw_frame_t out;
 if(status==GW_OK&&op==2){status=action_check(f,true,now);if(status<0)return;}
 if(status==GW_OK&&op&&job)status=GW_BUSY;
 if(status==GW_OK&&op&&gw_get_u32(f->data+12)!=gw_config.revision)status=GW_BAD_PARAMETER;
 if(status==GW_OK&&op&&!candidate_write(f,&candidate))status=GW_BAD_PARAMETER;
 if(status==GW_OK&&op==1){gw_config_committed(&candidate,now);motor_configure();}
 if(status==GW_OK&&op==2){accept_action(f,true);gw_config_export(&candidate,&persist);job=JOB_WRITE_SAVE;return;}
 config_reply(f,status,now,&out);push(&out);
}
static void sn_request(const gw_frame_t *f,int status,uint64_t now){
 unsigned op=f->data[8];gw_frame_t out;
 if(status==GW_OK&&op&&job)status=GW_BUSY;
 if(status==GW_OK&&op&&(gw_get_u32(f->data+12)!=gw_config.revision||!gw_config_sn_valid((const char *)f->data+16)))status=GW_BAD_PARAMETER;
 if(status==GW_OK&&op&&memcmp(gw_config.pending_sn,f->data+16,16)){memcpy(gw_config.pending_sn,f->data+16,16);gw_config.revision++;}
 gw_encode_header(&out,GW_BASE_SN_RSP,gw_config.node,32,0,gw_get_u16(f->data+2),now);out.data[8]=op;gw_put_u16(out.data+10,status);gw_put_u32(out.data+12,gw_config.revision);if(status==GW_OK)memcpy(out.data+16,gw_config.pending_sn,16);push(&out);
}
static void action_request(const gw_frame_t *f,int status,uint64_t now){
 gw_frame_t out;uint16_t action=gw_get_u16(f->data+8);uint32_t r0=0,r1=0;
 if(status==GW_OK){status=action_check(f,false,now);if(status<0)return;}
 if(status==GW_OK&&(action<1||action>6))status=GW_UNSUPPORTED;
 if(status==GW_OK&&gw_get_u32(f->data+20)!=(action==3?0:gw_config.revision))status=GW_BAD_PARAMETER;
 if(status!=GW_OK){action_reply(f,status,0,0,now,&out);push(&out);return;}
 accept_action(f,false);
 if(action==1){float old=gw_motor_zero_offset();status=gw_motor_set_zero(now);if(status==GW_OK){float offset=gw_motor_zero_offset();if(offset!=old){gw_config.zero_offset=offset;gw_config.soft_min-=offset-old;gw_config.soft_max-=offset-old;gw_config.revision++;motor_configure();}}}
 else if(action==2){if(gw_force_zero_request()){job=JOB_FT;job_deadline=now+1000000;return;}status=GW_SOURCE_NOT_READY;}
 else if(action==3){status=gw_motor_clear_fault(now);if(status==GW_IN_PROGRESS){job=JOB_MOTOR;job_deadline=now+1500000;return;}r0=status==GW_OK?0:gw_fault_mask();}
 else if(action==4){gw_config_export(&gw_config,&persist);job=JOB_SAVE;return;}
 else if(action==5){
  candidate=gw_config;for(unsigned i=0;i<4;i++)candidate.rate_millihz[outputs[i]]=i<2?200000:83300;
  candidate.output_mask=15;candidate.motor_control_mhz=candidate.motor_feedback_mhz=200000;candidate.pending_node=1;candidate.soft_enabled=0;
  gw_motor_caps_t caps;gw_motor_caps(&caps);
  candidate.soft_min=GW_MOTOR_DEFAULT_SOFT_MIN_RAD-gw_motor_zero_offset();
  candidate.soft_max=GW_MOTOR_DEFAULT_SOFT_MAX_RAD-gw_motor_zero_offset();
  if(!isfinite(candidate.soft_min)||!isfinite(candidate.soft_max)||candidate.soft_min>=candidate.soft_max){action_reply(f,GW_BAD_PARAMETER,0,0,now,&last_response);last_result=true;push(&last_response);return;}
  candidate.max_speed=caps.max_velocity<1?caps.max_velocity:1;
  gw_persist_t a,b;gw_config_export(&candidate,&a);gw_config_export(&gw_config,&b);if(memcmp(&a,&b,sizeof(a)))candidate.revision++;
  gw_config_committed(&candidate,now);motor_configure();
 }else if(action==6){gw_motor_stop(0,now);r0=gw_config_reboot_node();r1=100;}
 action_reply(f,status,r0,r1,now,&last_response);last_result=true;push(&last_response);
}
static void service_job(uint64_t now){
 if(job==JOB_WRITE_SAVE||job==JOB_SAVE){int rc=gw_nv_save_poll(&persist,sizeof(persist));if(!rc)return;if(rc>0){if(job==JOB_WRITE_SAVE){gw_config_committed(&candidate,now);motor_configure();}gw_config_saved(&persist);}finish_job(rc>0?GW_OK:GW_STORE_FAILED,rc>0?gw_config.revision:0,0,now);}
 else if(job==JOB_FT){int rc=gw_force_zero_poll();if(!rc&&now<job_deadline)return;finish_job(rc>0?GW_OK:GW_SOURCE_NOT_READY,0,0,now);}
 else if(job==JOB_MOTOR){int status;uint32_t faults;if(gw_motor_action_result(&status,&faults))finish_job(status,status==GW_OK?0:faults,0,now);else if(now>=job_deadline)finish_job(GW_RESULT_UNKNOWN,0,0,now);}
}
void gw_app_receive_can0(const gw_frame_t *f,uint64_t now){
 if(!f||f->extended||!f->fd||f->id>0x7ff||f->len<8||(f->id!=0&&(f->id&31u)!=gw_config.node))return;
 uint16_t base=f->id&~31u;int status=gw_decode_host(f,gw_config.node,&base);gw_frame_t out;uint16_t seq=gw_get_u16(f->data+2);
 if(base==GW_BASE_STOP){if(status==GW_OK){gw_motor_stop(gw_get_u16(f->data+8),now);event(0x100,0,gw_get_u16(f->data+8),now);}else event(status,0,base,now);return;}
 if(base==GW_BASE_POSITION||base==GW_BASE_MIT){float values[5]={0};if(status==GW_OK){for(unsigned i=0;i<(base==GW_BASE_POSITION?4u:5u);i++)values[i]=gw_get_f32(f->data+16+4*i);status=gw_motor_accept(base,seq,values,now);}else ++gw_stats.motor_rejected;if(status!=GW_OK)event(status,1,seq,now);return;}
 if(base!=GW_BASE_IDENTITY_REQ&&base!=GW_BASE_CAPS_REQ&&base!=GW_BASE_TIME_REQ&&base!=GW_BASE_CONFIG_REQ&&base!=GW_BASE_SN_REQ&&base!=GW_BASE_ACTION_REQ)return;
 if(qcount>=DEPTH-(job?1u:0u)){event(GW_QUEUE_FULL,0,base,now);return;}
 if(base==GW_BASE_CONFIG_REQ){config_request(f,status,now);return;}
 if(base==GW_BASE_SN_REQ){sn_request(f,status,now);return;}
 if(base==GW_BASE_ACTION_REQ){action_request(f,status,now);return;}
 if(base==GW_BASE_CAPS_REQ){
  gw_encode_header(&out,GW_BASE_CAPS_RSP,gw_config.node,64,0,seq,now);gw_put_u16(out.data+8,status);gw_put_u32(out.data+12,gw_config.revision);
  if(status==GW_OK){static const uint16_t keys[]={0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48};unsigned offset=16;for(unsigned i=0;i<9;i++){uint32_t a,b;uint8_t t=(keys[i]==0x42||keys[i]==0x43||keys[i]==0x45)?2:keys[i]==0x44?1:0;key_read(&gw_config,keys[i],t,&a,&b);gw_put_u32(out.data+offset,a);offset+=4;if(t==2){gw_put_u32(out.data+offset,b);offset+=4;}}}push(&out);return;
 }
 if(status!=GW_OK){event(status,0,base,now);return;}
 if(base==GW_BASE_TIME_REQ){gw_encode_header(&out,GW_BASE_TIME_RSP,gw_config.node,32,0,seq,now);memcpy(out.data+8,f->data+8,8);gw_put_u64(out.data+16,f->time_us?f->time_us:now);push(&out);return;}
 if(base==GW_BASE_IDENTITY_REQ){uint32_t uid[4];uint8_t mask=1|4|16;gw_encode_header(&out,GW_BASE_IDENTITY_RSP,gw_config.node,64,1,seq,now);out.data[8]=gw_config.node;gw_put_u32(out.data+12,1);gw_put_u32(out.data+16,0x00010000);if(gw_board_uid(uid)){mask|=8;for(unsigned i=0;i<4;i++)gw_put_u32(out.data+20+4*i,uid[i]);}if(gw_config_sn_valid(gw_config.sn)){mask|=2;memcpy(out.data+36,gw_config.sn,16);}out.data[9]=mask;gw_put_u32(out.data+52,gw_config.boot_id);gw_put_u32(out.data+56,gw_config.revision);gw_put_u32(out.data+60,last_action_id);push(&out);}
}
static void release(unsigned stream,uint64_t now,bool dropped){active_t *a=&active[stream];if(!a->valid)return;uint64_t age=now-a->entered;if(age>gw_stats.active_residence_max_us[stream])gw_stats.active_residence_max_us[stream]=(uint32_t)age;if(dropped){gw_stats.report_dropped[stream]++;if(stream>=2)gw_stats.tactile_group_dropped[stream==GW_TACT2_ARRAY]++;}a->valid=false;}
static void tx_complete(bool ok,uint64_t now){
 if(!tx_pending)return;
 if(!ok){gw_stats.tx_error[0]++;event(GW_BUS_FAULT,0,tx_kind,now);}
 if(tx_kind==TX_SENSOR){active_t *a=&active[tx_stream];if(ok&&tx_stream>=2&&a->fragment<7)a->fragment++;else release(tx_stream,now,!ok);}
 if(ok&&tx_kind==TX_QUEUE&&(inflight.id&~31u)==GW_BASE_ACTION_RSP&&gw_get_u16(inflight.data+8)==6&&gw_get_u16(inflight.data+10)==GW_OK&&!reboot_due)reboot_due=now+100000;
 tx_pending=false;tx_kind=TX_NONE;
}
static void schedule(uint64_t now){
 static unsigned cursor;gw_frame_t f;unsigned kind=TX_NONE,stream=0;
 if(tx_pending||can0_fault)return;
 if(event_ready){f=event_frame;kind=TX_EVENT;}
 else if(qcount){f=queue[qhead];kind=TX_QUEUE;if((f.id&~31u)==GW_BASE_TIME_RSP){gw_put_u32(f.data+4,(uint32_t)now);gw_put_u64(f.data+24,now);}}
 else if(heartbeat_ready){f=heartbeat;kind=TX_HEARTBEAT;}
 else if(motor_ready){f=motor_frame;kind=TX_MOTOR;}
 else for(unsigned n=0;n<4;n++){
  unsigned k=(cursor+n)%4;stream=outputs[k];active_t *a=&active[stream];
  if(!a->valid&&gw_mailbox_take(stream,&a->report)){a->valid=true;a->fragment=0;a->entered=now;}
  if(!a->valid)continue;
  if(now>a->report.deadline_us){release(stream,now,true);gw_stats.report_expired[stream]++;continue;}
  if(gw_encode_report(&a->report,gw_config.node,a->fragment,&f)){kind=TX_SENSOR;cursor=(k+1)%4;break;}
 }
 if(!kind)return;
 int rc=gw_port_can_send(0,&f);if(rc==0){gw_stats.tx_busy[0]++;return;}if(rc<0){gw_stats.tx_error[0]++;return;}
 gw_stats.tx_submitted[0]++;inflight=f;tx_pending=true;tx_kind=kind;tx_stream=stream;tx_deadline=now+100000;
 if(kind==TX_SENSOR)tx_deadline=active[stream].report.deadline_us;
 else if(kind==TX_QUEUE){qhead=(qhead+1)%DEPTH;qcount--;}
 else if(kind==TX_EVENT)event_ready=false;else if(kind==TX_MOTOR)motor_ready=false;else if(kind==TX_HEARTBEAT)heartbeat_ready=false;
}
static void make_heartbeat(uint64_t now){
 if(now<next_heartbeat)return;
 gw_startup_step(now); /* Construct heartbeat from current source metadata. */
 next_heartbeat+=((now-next_heartbeat)/100000+1)*100000;
 gw_encode_header(&heartbeat,GW_BASE_HEARTBEAT,gw_config.node,20,0,heartbeat_seq++,now);
 gw_put_u32(heartbeat.data+8,gw_config.boot_id);gw_put_u32(heartbeat.data+12,(uint32_t)((now-boot_us)/1000));heartbeat.data[16]=gw_ready_mask();
 heartbeat.data[17]=((uint8_t)gw_motor_state()<<4)|(gw_motor_stop_confirmed(now)?8:0)|(gw_control_ready(now)?4:0)|(gw_fault_mask()?2:gw_ready_mask()==255?1:0);
 gw_put_u16(heartbeat.data+18,gw_fault_mask()&0x1ff);heartbeat_ready=true;
#if GW_LOG_ENABLED
 gw_heartbeat_log(&heartbeat,gw_stats.tx_completed[0],gw_stats.tx_error[0]);
#endif
}
static void make_motor_report(uint64_t now){
 static uint64_t previous_sample;uint32_t rate=gw_config.motor_feedback_mhz;if(!rate||now<next_motor_report)return;
 uint64_t period=1000000000ull/rate;next_motor_report+=((now-next_motor_report)/period+1)*period;
 gw_motor_snapshot_t s;memset(&s,0,sizeof(s));if(!gw_motor_snapshot(&s,now)){s.flags=GW_STALE;s.state=gw_motor_state();}
 if(s.axis_fault_mask!=last_axis_fault){last_axis_fault=s.axis_fault_mask;event(0x102,1,last_axis_fault,now);}
 if(s.sample_us&&s.sample_us==previous_sample)s.flags|=GW_REPEATED;
 previous_sample=s.sample_us;
 if(motor_ready){gw_stats.motor_result_full++;s.flags|=GW_DROPPED;}gw_stats.motor_result_highwater=1;
 gw_encode_header(&motor_frame,GW_BASE_RESULT,gw_config.node,64,s.flags,motor_seq++,s.sample_us);
 gw_put_u16(motor_frame.data+12,s.command_base);motor_frame.data[14]=s.control_mode;motor_frame.data[15]=s.state;gw_put_u16(motor_frame.data+16,s.cmd_seq);gw_put_u16(motor_frame.data+18,s.valid_mask);gw_put_u32(motor_frame.data+20,s.axis_fault_mask);
 for(unsigned i=0;i<8;i++)gw_put_f32(motor_frame.data+24+i*4,(s.valid_mask&(1u<<i))?s.values[i]:0);
 gw_put_u32(motor_frame.data+56,(uint32_t)s.command_submit_us);gw_put_u32(motor_frame.data+60,gw_config.revision);motor_ready=true;
}
void gw_app_rx_overflow(unsigned bus){if(bus<2)gw_stats.rx_overflow[bus]++;}
void gw_app_sensor_error(uint8_t stream){if(stream<GW_STREAM_COUNT){gw_stats.input_error[stream]++;gw_store_fault(stream,true);}}
void gw_app_init(uint32_t boot_id,uint64_t now){
 gw_config_defaults(boot_id);gw_persist_t p;if(gw_nv_load(&p,sizeof(p)))gw_config_apply_persist(&p,true);
 gw_store_init();gw_mailbox_init();gw_report_init(now);gw_startup_init(now);gw_motor_init(gw_config.motor_node,boot_id,now);gw_motor_restore_zero(gw_config.zero_offset);motor_configure();
 memset(active,0,sizeof(active));qhead=qcount=0;event_ready=heartbeat_ready=motor_ready=tx_pending=motor_pending=can0_fault=false;tx_kind=TX_NONE;next_heartbeat=next_motor_report=boot_us=now;reboot_due=0;
 next_diagnostics=next_sensor_transfer=next_startup_refresh=now;profile_gate=0;memset((void *)gw_app_profile,0,sizeof(gw_app_profile));
 heartbeat_seq=event_seq=motor_seq=0;event_count=last_action_id=last_axis_fault=0;job=JOB_NONE;last_result=false;
}
void gw_app_step(uint64_t now){
 uint64_t completed;gw_frame_t f;gw_sample_t s;unsigned i;int rc;uint16_t reason,seq;uint32_t unused;
 bool profile=(++profile_gate&63u)==0u;uint64_t profile_last=0;
 if(profile){++gw_app_profile[0];profile_last=gw_port_now_us();}
#define PROFILE_SECTION(slot) do { if(profile){uint64_t stamp=gw_port_now_us();gw_app_profile[slot]+=(uint32_t)(stamp-profile_last);profile_last=stamp;} }while(0)
 if(now>=next_diagnostics){gw_port_drain_diagnostics();next_diagnostics=now+1000u;++gw_app_profile[11];}
 PROFILE_SECTION(1);
 rc=gw_port_can_tx_poll(0,&completed);if(rc){if(rc>0)gw_stats.tx_completed[0]++;tx_complete(rc>0,completed);}
 /* Refill the single CAN slot immediately. Peripheral transmission overlaps
  * subsequent bookkeeping instead of waiting for all sensor maintenance. */
 schedule(now);
 rc=gw_port_can_tx_poll(1,&completed);if(rc&&motor_pending){if(rc>0)gw_stats.tx_completed[1]++;else gw_stats.tx_error[1]++;motor_pending=false;gw_motor_tx_complete(completed,rc>0);}
 PROFILE_SECTION(2);
 for(i=0;i<32&&gw_port_can_receive(1,&f);i++)gw_motor_on_rx(&f,now);
 for(i=0;i<32&&gw_port_can_receive(0,&f);i++)gw_app_receive_can0(&f,now);
 PROFILE_SECTION(3);
 if(now>=next_sensor_transfer){
  for(i=0;i<GW_STREAM_COUNT;i++)if(gw_port_sensor_take(i,&s))gw_store_update(i,&s);
  next_sensor_transfer=now+500u;++gw_app_profile[10];
 }
 PROFILE_SECTION(4);
 now=gw_port_now_us();
 bool healthy=gw_port_can_healthy(0);
 if(!healthy&&!can0_fault){gw_stats.bus_off[0]++;can0_fault=true;gw_motor_stop(GW_BUS_FAULT,now);}
 if(can0_fault&&gw_port_can_cancel(0)){tx_pending=false;for(i=0;i<4;i++)release(outputs[i],now,true);gw_mailbox_clear();can0_fault=!healthy;}
 if(tx_pending&&now>tx_deadline&&gw_port_can_cancel(0))tx_complete(false,now);
 gw_motor_tick(now,gw_port_can_healthy(1));
 if(gw_motor_needs_cancel()&&gw_port_can_cancel(1)){motor_pending=false;gw_motor_cancel_complete(now);}
 if(!motor_pending&&!gw_motor_needs_cancel()&&gw_motor_next_tx(&f,now)){rc=gw_port_can_send(1,&f);if(rc>0){gw_stats.tx_submitted[1]++;motor_pending=true;gw_motor_tx_submitted(now);}else if(rc<0){gw_stats.tx_error[1]++;gw_motor_stop(GW_BUS_FAULT,now);}else gw_stats.tx_busy[1]++;}
 for(i=0;i<8&&gw_motor_error_pop(&reason,&seq,&unused);i++)event(reason,1,seq,now);
 PROFILE_SECTION(5);
 service_job(now);
 if(now>=next_startup_refresh){gw_startup_step(now);next_startup_refresh=now+4000u;++gw_app_profile[9];}
 PROFILE_SECTION(6);
 now=gw_port_now_us();gw_report_run_due(now);make_motor_report(now);make_heartbeat(now);
 PROFILE_SECTION(7);
 schedule(now);
 PROFILE_SECTION(8);
 if(reboot_due&&now>=reboot_due){gw_board_reboot();reboot_due=now+100000;}
#undef PROFILE_SECTION
}
