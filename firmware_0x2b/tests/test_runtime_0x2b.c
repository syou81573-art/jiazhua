#include "gw_core.h"
#include "gw_protocol.h"
#include "gw_port.h"
#include "gw_motor.h"
#include "gw_health.h"
#include "gw_nv.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>
#include <math.h>
static uint64_t now_us=1000000;
static gw_frame_t sent[8192];static unsigned sent_count;static bool tx_done;
static int nv_result=1,nv_phase,nv_calls,clear_calls,zero_calls;static bool inhibited,rebooted;static float offset;
#define CHECK(x) do{if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
gw_irq_key_t gw_port_lock(void){return 0;}void gw_port_unlock(gw_irq_key_t k){(void)k;}
uint64_t gw_port_now_us(void){return now_us;}
int gw_port_can_send(unsigned bus,const gw_frame_t *f){if(bus)return 1;CHECK(sent_count<8192);sent[sent_count++]=*f;tx_done=true;return 1;}
int gw_port_can_tx_poll(unsigned bus,uint64_t *completed){if(bus||!tx_done)return 0;tx_done=false;*completed=now_us;return 1;}
bool gw_port_can_cancel(unsigned bus){(void)bus;tx_done=false;return true;}
bool gw_port_can_receive(unsigned bus,gw_frame_t *f){(void)bus;(void)f;return false;}
bool gw_port_can_healthy(unsigned bus){(void)bus;return true;}
void gw_port_drain_diagnostics(void){}
bool gw_port_sensor_take(uint8_t s,gw_sample_t *p){(void)s;(void)p;return false;}
bool gw_port_sensor_boot(uint8_t s,gw_device_status_t *p){(void)s;memset(p,0,sizeof(*p));p->stage=GW_DEV_VERIFY_STREAM;return true;}
void gw_motor_init(uint8_t node,uint32_t boot,uint64_t now){(void)node;(void)boot;(void)now;inhibited=false;offset=0;}
int gw_motor_configure(uint32_t c,uint32_t f,float lo,float hi,bool en,float sp){(void)c;(void)f;(void)lo;(void)hi;(void)en;(void)sp;return GW_OK;}
int gw_motor_accept(uint16_t b,uint16_t s,const float v[5],uint64_t n){(void)b;(void)s;(void)v;(void)n;return inhibited?GW_BAD_STATE:GW_OK;}
void gw_motor_stop(uint16_t r,uint64_t n){(void)r;(void)n;inhibited=true;}
int gw_motor_clear_fault(uint64_t n){(void)n;clear_calls++;inhibited=false;return GW_OK;}
int gw_motor_set_zero(uint64_t n){(void)n;offset=0.25f;return GW_OK;}
bool gw_motor_action_result(int *s,uint32_t *f){(void)s;(void)f;return false;}
float gw_motor_zero_offset(void){return offset;}void gw_motor_restore_zero(float v){offset=v;}
void gw_motor_caps(gw_motor_caps_t *p){memset(p,0,sizeof(*p));p->control_mask=7;p->max_control_mhz=p->max_feedback_mhz=200000;p->min_position=-FLT_MAX;p->max_position=FLT_MAX;p->max_velocity=9;p->max_acceleration=100;p->max_torque=3;p->max_kp=50;p->max_kd=5;p->stale_us=10000;p->physical_mask=0xc7;}
bool gw_motor_snapshot(gw_motor_snapshot_t *p,uint64_t n){(void)n;memset(p,0,sizeof(*p));p->axis_status=inhibited?0x2d:0x0d;return false;}
bool gw_motor_control_allowed(uint64_t n){(void)n;return !inhibited;}bool gw_motor_stop_confirmed(uint64_t n){(void)n;return true;}bool gw_motor_inhibited(void){return inhibited;}
void gw_motor_tick(uint64_t n,bool b){(void)n;(void)b;}bool gw_motor_next_tx(gw_frame_t *f,uint64_t n){(void)f;(void)n;return false;}
void gw_motor_tx_submitted(uint64_t n){(void)n;}void gw_motor_tx_complete(uint64_t n,bool b){(void)n;(void)b;}void gw_motor_on_rx(const gw_frame_t *f,uint64_t n){(void)f;(void)n;}
bool gw_motor_error_pop(uint16_t *r,uint16_t *s,uint32_t *u){(void)r;(void)s;(void)u;return false;}
gw_motor_state_t gw_motor_state(void){return GW_MOTOR_IDLE;}bool gw_motor_needs_cancel(void){return false;}void gw_motor_cancel_complete(uint64_t n){(void)n;}
bool gw_health_metrics_copy(gw_health_metrics_t *p){memset(p,0,sizeof(*p));return false;}
bool gw_nv_load(void *p,size_t n){(void)p;(void)n;return false;}
int gw_nv_save_poll(const void *p,size_t n){(void)p;CHECK(n==sizeof(gw_persist_t));if(!nv_phase){nv_phase=3;nv_calls++;return 0;}if(--nv_phase)return 0;return nv_result;}
bool gw_board_reboot(void){rebooted=true;return true;}bool gw_board_uid(uint32_t p[4]){for(unsigned i=0;i<4;i++)p[i]=i+1;return true;}
bool gw_force_zero_request(void){zero_calls++;return true;}int gw_force_zero_poll(void){return 1;}
static void tick(unsigned n){while(n--){now_us+=100;gw_app_step(now_us);}}
static gw_frame_t request(unsigned base,unsigned seq,unsigned len){gw_frame_t f;gw_encode_header(&f,base,1,len,0,seq,0);return f;}
static gw_frame_t config(unsigned key,unsigned op,unsigned type,uint32_t a,uint32_t b,unsigned seq){gw_frame_t f=request(GW_BASE_CONFIG_REQ,seq,32);gw_put_u16(f.data+8,key);f.data[10]=op;f.data[11]=type;gw_put_u32(f.data+12,op?gw_config.revision:0);gw_put_u32(f.data+16,a);gw_put_u32(f.data+20,b);return f;}
static gw_frame_t action(unsigned action,unsigned id,unsigned seq){gw_frame_t f=request(GW_BASE_ACTION_REQ,seq,32);gw_put_u16(f.data+8,action);gw_put_u32(f.data+12,gw_config.boot_id);gw_put_u32(f.data+16,id);gw_put_u32(f.data+20,action==3?0:gw_config.revision);return f;}
static const gw_frame_t *find(unsigned base,unsigned seq){for(unsigned i=sent_count;i>0;i--)if(sent[i-1].id==base+1&&gw_get_u16(sent[i-1].data+2)==seq)return &sent[i-1];return NULL;}
static const gw_frame_t *roundtrip(gw_frame_t *f,unsigned rsp){gw_app_receive_can0(f,now_us);tick(20);const gw_frame_t *r=find(rsp,gw_get_u16(f->data+2));CHECK(r);return r;}
static uint32_t bits(float f){uint32_t v;memcpy(&v,&f,4);return v;}
static void soft_limit_contract(void){
 unsigned seq=200,original_enabled=gw_config.soft_enabled;uint32_t revision=gw_config.revision;
 gw_frame_t f=config(0x20,1,2,bits(-3),bits(4),seq++);const gw_frame_t *r=roundtrip(&f,GW_BASE_CONFIG_RSP);
 CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_config.revision==revision+1);
 CHECK(gw_get_f32(r->data+16)==-3&&gw_get_f32(r->data+20)==4&&gw_config.soft_enabled==original_enabled);
 f=config(0x20,0,2,0,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
 CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_get_f32(r->data+16)==-3&&gw_get_f32(r->data+20)==4);

 /* Configured soft limits must not become fixed CAPS limits. */
 f=request(GW_BASE_CAPS_REQ,seq++,8);r=roundtrip(&f,GW_BASE_CAPS_RSP);
 CHECK(gw_get_u16(r->data+8)==GW_OK&&isfinite(gw_get_f32(r->data+24))&&isfinite(gw_get_f32(r->data+28)));
 CHECK(gw_get_f32(r->data+24)==-FLT_MAX&&gw_get_f32(r->data+28)==FLT_MAX);
 f=config(0x42,0,2,0,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
 CHECK(gw_get_u16(r->data+24)==GW_OK&&isfinite(gw_get_f32(r->data+16))&&isfinite(gw_get_f32(r->data+20)));
 CHECK(gw_get_f32(r->data+16)==-FLT_MAX&&gw_get_f32(r->data+20)==FLT_MAX);

 const unsigned enabled_values[]={1,0};
 for(unsigned i=0;i<2;i++){
  unsigned enabled=enabled_values[i];
  f=config(0x21,1,0,enabled,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
  CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_get_u32(r->data+16)==enabled);
  CHECK(gw_config.soft_enabled==enabled&&gw_config.soft_min==-3&&gw_config.soft_max==4);
  f=config(0x21,0,0,0,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
  CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_get_u32(r->data+16)==enabled);
  f=config(0x20,0,2,0,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
  CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_get_f32(r->data+16)==-3&&gw_get_f32(r->data+20)==4);
 }

 /* Both endpoints must stay finite and ordered, even with soft limits disabled. */
 const uint32_t invalid[][2]={ /* IEEE754 payloads: -3=c0400000, 4=40800000, 1=3f800000. */
  {0x7fc00000u,0x40800000u},{0xc0400000u,0x7fc00000u},
  {0x7f800000u,0x40800000u},{0xc0400000u,0x7f800000u},
  {0xff800000u,0x40800000u},{0xc0400000u,0xff800000u},
  {0x40800000u,0xc0400000u},{0x3f800000u,0x3f800000u}
 };
 for(unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++){
  gw_persist_t before,after;gw_config_export(&gw_config,&before);revision=gw_config.revision;
  f=config(0x20,1,2,invalid[i][0],invalid[i][1],seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
  CHECK(gw_get_u16(r->data+24)==GW_BAD_PARAMETER&&gw_get_u32(r->data+12)==revision&&gw_config.revision==revision);
  gw_config_export(&gw_config,&after);CHECK(!memcmp(&before,&after,sizeof(before)));
 }
 f=config(0x20,0,2,0,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
 CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_get_f32(r->data+16)==-3&&gw_get_f32(r->data+20)==4);
 f=config(0x20,1,2,bits(-1),bits(1),seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_get_u16(r->data+24)==GW_OK);
 f=config(0x21,1,0,original_enabled,0,seq++);r=roundtrip(&f,GW_BASE_CONFIG_RSP);
 CHECK(gw_get_u16(r->data+24)==GW_OK&&gw_config.soft_min==-1&&gw_config.soft_max==1&&gw_config.soft_enabled==original_enabled);
}
static void tactile_vector(void){
 gw_sample_t s;memset(&s,0,sizeof(s));s.meta.present=s.meta.ready=true;s.meta.valid_mask=1;s.meta.flags=GW_VALID|GW_TIME_APPROX;s.meta.valid_rx_count=1;s.meta.sample_seq=1;
 unsigned ids[4]={2,4,3,5};for(unsigned n=0;n<4;n++){s.meta.sample_us=999000+n*100;memset(&s.value,0,sizeof(s.value));if(n<2){unsigned points=n?52:77;for(unsigned j=0;j<points;j++){s.value.points[3*j]=(uint8_t)(j-(n?26:38));s.value.points[3*j+1]=(uint8_t)((n?26:38)-j);s.value.points[3*j+2]=j;}}else{s.value.sum.xyz[0]=n==2?2:(uint8_t)-4;s.value.sum.xyz[1]=n==2?(uint8_t)-3:5;s.value.sum.xyz[2]=n==2?10:20;}CHECK(gw_store_update(ids[n],&s));}
 gw_report_init(1000000);gw_report_run_due(1000000);gw_report_t r;CHECK(gw_mailbox_take(2,&r));CHECK(r.sample.meta.flags==0x21);CHECK(gw_get_u32(r.tactile)==999000);CHECK(gw_get_u32(r.tactile+4)==999100);CHECK(gw_get_u32(r.tactile+8)==999200);CHECK(gw_get_u32(r.tactile+12)==999300);
 uint8_t joined[432];for(unsigned i=0;i<8;i++){gw_frame_t f;CHECK(gw_encode_report(&r,1,i,&f));CHECK(f.id==0x701&&f.len==64&&f.data[8]==i&&f.data[9]==8);memcpy(joined+54*i,f.data+10,54);if(i==0){CHECK(f.data[34]==(uint8_t)-38);CHECK(f.data[35]==38);}}
 CHECK(!memcmp(joined,r.tactile,417));for(unsigned i=417;i<432;i++)CHECK(joined[i]==0);CHECK(joined[411]==2&&joined[416]==20);
}
int main(void){
 gw_app_init(0x12345678,now_us);tactile_vector();
 gw_frame_t f=request(GW_BASE_IDENTITY_REQ,1,8);f.data[0]=0;const gw_frame_t *r=roundtrip(&f,GW_BASE_IDENTITY_RSP);CHECK(r->len==64&&r->data[0]==0x2b&&r->data[9]==0x1d&&gw_get_u32(r->data+52)==0x12345678);
 f=request(GW_BASE_CAPS_REQ,2,8);r=roundtrip(&f,GW_BASE_CAPS_RSP);CHECK(!gw_get_u16(r->data+8)&&gw_get_u32(r->data+20)==200000&&gw_get_u32(r->data+60)==0xc7);
 f=request(GW_BASE_TIME_REQ,3,16);gw_put_u64(f.data+8,123456789);r=roundtrip(&f,GW_BASE_TIME_RSP);CHECK(gw_get_u64(r->data+8)==123456789&&gw_get_u64(r->data+24)>=gw_get_u64(r->data+16));
 unsigned keys[]={1,2,3,4,5,6,7,8,0x10,0x20,0x21,0x22,0x30,0x31,0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x100,0x109,0x133,0x209,0x300,0x301,0x320,0x321,0x352,0x362,0x372};
 for(unsigned i=0;i<sizeof(keys)/sizeof(keys[0]);i++){unsigned k=keys[i],type=k==8?3:(k==0x20||k==0x42||k==0x43||k==0x45)?2:(k==0x22||k==0x44)?1:0;f=config(k,0,type,0,0,100+i);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_get_u16(r->data+24)==0);}
 f=config(8,1,3,100000,150000,10);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_get_u16(r->data+24)==GW_BAD_PARAMETER&&gw_config.revision==1&&gw_config.motor_control_mhz==200000);
 f=config(8,1,3,150000,100000,11);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(!gw_get_u16(r->data+24)&&gw_config.revision==2&&gw_config.motor_feedback_mhz==100000);
 f=config(8,1,3,150000,100000,12);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_config.revision==2);
 f=config(0x20,1,2,bits(-1),bits(1),13);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(!gw_get_u16(r->data+24));
 soft_limit_contract();
 f=config(1,2,0,400000,0,20);gw_put_u32(f.data+24,gw_config.boot_id);gw_put_u32(f.data+28,1);uint32_t revision=gw_config.revision;
 gw_app_receive_can0(&f,now_us);CHECK(gw_config.rate_millihz[0]==200000);gw_frame_t read=config(1,0,0,0,0,21);gw_app_receive_can0(&read,now_us);tick(20);r=find(GW_BASE_CONFIG_RSP,21);CHECK(r&&gw_get_u32(r->data+16)==200000);r=find(GW_BASE_CONFIG_RSP,20);CHECK(r&&!gw_get_u16(r->data+24)&&gw_config.rate_millihz[0]==400000&&gw_config.revision==revision+1&&!(gw_config_status()&1));
 unsigned saves=nv_calls;r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(nv_calls==saves&&gw_get_u32(r->data+12)==revision+1);
 f.data[2]++;r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_get_u16(r->data+24)==GW_BAD_SEQUENCE);
 nv_result=-1;f=config(1,2,0,500000,0,23);gw_put_u32(f.data+24,gw_config.boot_id);gw_put_u32(f.data+28,2);revision=gw_config.revision;r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(gw_get_u16(r->data+24)==GW_STORE_FAILED&&gw_config.rate_millihz[0]==400000&&gw_config.revision==revision&&!gw_get_u32(r->data+16)&&!(gw_config_status()&1));nv_result=1;
 f=action(3,3,24);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&clear_calls==1);gw_motor_stop(0,now_us);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(clear_calls==1&&inhibited);
 f=action(2,4,25);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&zero_calls==1);
 f=request(GW_BASE_SN_REQ,26,32);f.data[8]=1;gw_put_u32(f.data+12,gw_config.revision);memcpy(f.data+16,"JZ26121400000001",16);r=roundtrip(&f,GW_BASE_SN_RSP);CHECK(!gw_get_u16(r->data+10)&&gw_config_status()==5);
 f=config(0x10,1,0,2,0,27);r=roundtrip(&f,GW_BASE_CONFIG_RSP);CHECK(!gw_get_u16(r->data+24)&&gw_config.node==1&&gw_config_status()==7);
 f=action(4,5,28);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&gw_config_status()==6&&gw_config_reboot_node()==2);
 f=action(1,6,29);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&gw_config.zero_offset==0.25f&&gw_config.soft_min==-1.25f);
 f=action(5,7,30);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&gw_config.rate_millihz[0]==200000&&gw_config.pending_node==1);
 f=action(6,8,31);r=roundtrip(&f,GW_BASE_ACTION_RSP);CHECK(!gw_get_u16(r->data+10)&&gw_get_u32(r->data+24)==2&&!rebooted);tick(980);CHECK(!rebooted);tick(30);CHECK(rebooted);
 printf("PASS protocol0x2b: vectors,allkeys,atomicrates,softlimits,finiteCAPS,savecommit/failure/replay,SNpending,actions,rebootTXdelay (%uframes)\n",sent_count);return 0;
}
