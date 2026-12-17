#include "gw_core.h"
#include "gw_heartbeat.h"
#include "gw_health.h"
#include "gw_hemm.h"
#include "gw_motor.h"
#include "gw_protocol.h"
#include "gw_startup.h"
#include "fake_port.h"
#include <stdio.h>
#include <string.h>

#if !defined(GW_HEARTBEAT_ONLY) || !GW_HEARTBEAT_ONLY
#error This integration test requires the heartbeat-only profile.
#endif
#define CHECK(x) do { if(!(x)) { printf("heartbeat runtime FAILED line %d: %s\n",__LINE__,#x); return 1; } } while(0)
#define TEST_BOOT_ID UINT32_C(0x12345678)
static gw_frame_t logged[32];
static uint32_t logged_ok[32],logged_error[32];
static unsigned log_count;

void gw_heartbeat_log(const gw_frame_t *frame,uint32_t tx_ok,uint32_t tx_error)
{
 if(log_count<32) { logged[log_count]=*frame; logged_ok[log_count]=tx_ok; logged_error[log_count]=tx_error; }
 ++log_count;
}
static void reset_app(uint64_t start)
{
 fake_reset(); fake_now=start; gw_health_init(start); gw_app_init(TEST_BOOT_ID,start);
 memset(logged,0,sizeof(logged)); memset(logged_ok,0,sizeof(logged_ok));
 memset(logged_error,0,sizeof(logged_error)); log_count=0;
}
static void step(uint64_t now) { fake_now=now; gw_app_step(now); }
static int heartbeat_is_valid(const gw_frame_t *f)
{
 CHECK(f->id==0x701 && f->len==20 && !f->extended && f->fd && f->brs);
 CHECK(f->data[0]==0x27 && f->data[1]==0);
 CHECK(gw_get_u32(f->data+8)==TEST_BOOT_ID);
 CHECK((gw_get_u16(f->data+18)&0xfe00u)==0);
 return 0;
}
static int immediate_and_absolute_schedule(void)
{
 const uint64_t start=UINT64_C(1234567);
 reset_app(start); step(start);
 CHECK(log_count==1 && fake_sent[0]==1);
 CHECK(heartbeat_is_valid(&logged[0])==0 && heartbeat_is_valid(&fake_last[0])==0);
 CHECK(gw_get_u16(logged[0].data+2)==0 && gw_get_u32(logged[0].data+4)==(uint32_t)start);
 CHECK(gw_get_u32(logged[0].data+12)==0);
 CHECK(logged[0].data[16]==0x80 && logged[0].data[17]==0x20);
 CHECK(gw_get_u16(logged[0].data+18)==0);
 CHECK(logged_ok[0]==0 && logged_error[0]==0);
 fake_complete(0,1); step(start+99999); CHECK(log_count==1 && fake_sent[0]==1);
 step(start+100007); CHECK(log_count==2 && fake_sent[0]==2);
 CHECK(gw_get_u16(logged[1].data+2)==1 && gw_get_u32(logged[1].data+12)==100);
 CHECK(logged_ok[1]==1);
 fake_complete(0,1); step(start+199999); CHECK(log_count==2);
 step(start+200000); CHECK(log_count==3);
 CHECK(gw_get_u16(logged[2].data+2)==2 && gw_get_u32(logged[2].data+12)==200);
 fake_complete(0,1); step(start+950000); CHECK(log_count==4);
 CHECK(gw_get_u16(logged[3].data+2)==3 && gw_get_u32(logged[3].data+12)==950);
 fake_complete(0,1); step(start+999999); CHECK(log_count==4);
 step(start+1000000); CHECK(log_count==5);
 CHECK(gw_get_u16(logged[4].data+2)==4 && gw_get_u32(logged[4].data+12)==1000);
 CHECK(fake_last[0].id==0x701);
 return 0;
}
static int pending_and_unhealthy_bus(void)
{
 const uint64_t start=UINT64_C(7654321);
 reset_app(start); step(start);
 /* No completion: the next snapshot is still generated while TX owns its slot. */
 step(start+100000);
 CHECK(log_count==2 && fake_sent[0]==1);
 CHECK(gw_get_u16(logged[1].data+2)==1 && gw_get_u32(logged[1].data+12)==100);
 CHECK(gw_get_u16(fake_last[0].data+2)==0);
 fake_bus(0,false); step(start+200000);
 CHECK(log_count==3 && fake_sent[0]==1);
 CHECK(!(logged[2].data[16]&0x80u));
 CHECK(gw_get_u16(logged[2].data+18)&0x80u);
 CHECK((logged[2].data[17]&0x0fu)==GW_HEARTBEAT_RUNTIME_FAULT);
 step(start+300000); CHECK(log_count==4 && fake_sent[0]==1);
 CHECK(gw_get_u16(logged[3].data+2)==3);
 fake_bus(0,true); step(start+400000);
 CHECK(log_count==5 && fake_sent[0]==2);
 CHECK(fake_last[0].id==0x701 && gw_get_u16(fake_last[0].data+2)==4);
 CHECK(heartbeat_is_valid(&fake_last[0])==0);
 return 0;
}
static void sensor_samples(uint64_t now,uint64_t elapsed)
{
 unsigned i; gw_sample_t s;
 for(i=0;i<GW_STREAM_COUNT;i++) {
  memset(&s,0,sizeof(s)); s.meta.present=s.meta.ready=true; s.meta.sample_us=now;
  s.meta.valid_rx_count=1+elapsed*(i==GW_IMU?6400u:i==GW_FORCE?1000u:83u)/1000000u;
  s.meta.sample_seq=(uint32_t)s.meta.valid_rx_count; s.meta.valid_mask=0x3f;
  gw_store_update((uint8_t)i,&s);
 }
}
static int stopped_probe(uint64_t now)
{
 gw_frame_t tx,rx;
 gw_motor_tick(now,true); CHECK(gw_motor_next_tx(&tx,now) && tx.id==0x12001u);
 gw_motor_tx_submitted(now); gw_motor_tx_complete(now+100,true);
 memset(&rx,0,sizeof(rx)); rx.extended=rx.fd=true; rx.id=0x22001u;
 rx.len=16; rx.data[0]=15; rx.time_us=now+200; gw_motor_on_rx(&rx,now+200);
 return 0;
}
static int prepare_ready(uint64_t start)
{
 gw_frame_t tx,rx; uint64_t now=start+249000;
 reset_app(start); sensor_samples(start,0); gw_startup_step(start);
 gw_motor_tick(now,true); CHECK(gw_motor_next_tx(&tx,now) && tx.id==0x1e001u);
 gw_motor_tx_submitted(now); gw_motor_tx_complete(now+100,true);
 memset(&rx,0,sizeof(rx)); rx.extended=rx.fd=true; rx.id=0x2e001u;
 rx.len=32; rx.data[0]=27; rx.data[14]=1; rx.data[27]=1; rx.time_us=now+200;
 gw_motor_on_rx(&rx,now+200);
 CHECK(stopped_probe(now+300)==0 && stopped_probe(now+10500)==0);
 CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 sensor_samples(start+260000,260000); step(start+260000);
 CHECK(log_count==1 && logged[0].data[16]==0xff);
 CHECK(logged[0].data[17]==0x01 && gw_get_u16(logged[0].data+18)==0);
 CHECK(gw_control_ready(start+260000));
 return 0;
}
static int readiness_and_fault_truth(void)
{
 const uint64_t start=UINT64_C(2000000);
 CHECK(prepare_ready(start)==0);
 fake_complete(0,1); sensor_samples(start+300000,300000);
 fake_sensor_boot(GW_FORCE,GW_DEV_FAILED,0x123); step(start+300000);
 CHECK(log_count==2 && !(logged[1].data[16]&(1u<<GW_FORCE)));
 CHECK(logged[1].data[17]==0x02 && (gw_get_u16(logged[1].data+18)&2u));
 /* Losing fresh motor feedback cannot continue to advertise IDLE/READY. */
 CHECK(prepare_ready(start)==0);
 fake_complete(0,1); sensor_samples(start+400000,400000); step(start+400000);
 CHECK(log_count==2 && gw_motor_state()==GW_MOTOR_DISARMED);
 CHECK(!(logged[1].data[16]&0x40u));
 CHECK(logged[1].data[17]==0x32 && (gw_get_u16(logged[1].data+18)&0x40u));
 /* Task progress is bit 8, so the fault field must stay sixteen bits wide. */
 reset_app(start); gw_health_progress(GW_PROGRESS_COMM,start+50001); step(start+50001);
 CHECK(log_count==1 && (gw_get_u16(logged[0].data+18)&0x100u));
 CHECK((logged[0].data[17]&0x0fu)==GW_HEARTBEAT_RUNTIME_FAULT);
 return 0;
}
static int host_commands_do_not_activate_motion(void)
{
 const uint64_t start=UINT64_C(3000000), now=start+260001;
 gw_frame_t request; uint8_t versions[2]; unsigned v,i;
 static const uint16_t bases[]={GW_BASE_TIME_REQ,GW_BASE_KEEPALIVE,GW_BASE_CONFIG_REQ};
 CHECK(prepare_ready(start)==0); versions[0]=GW_VERSION; versions[1]=GW_HEARTBEAT_VERSION;
 for(v=0;v<2;v++) {
  gw_encode_header(&request,GW_BASE_ARM,1,32,0,9,0);
  request.data[0]=versions[v]; gw_put_u32(request.data+8,TEST_BOOT_ID);
  request.data[16]=3; gw_put_u16(request.data+18,5000); gw_put_u32(request.data+20,gw_config.revision);
  gw_app_receive_can0(&request,now);
  CHECK(gw_motor_state()==GW_MOTOR_DISARMED && gw_motor_session()==0);
  gw_encode_header(&request,GW_BASE_POSITION,1,48,0,10,(uint32_t)(now+10000));
  request.data[0]=versions[v]; gw_put_u32(request.data+8,1); gw_put_u32(request.data+12,(uint32_t)(now+14000));
  request.data[16]=21; request.data[17]=1; gw_put_f32(request.data+26,1.0f);
  gw_put_f32(request.data+30,2.0f); gw_put_f32(request.data+34,2.0f);
  gw_app_receive_can0(&request,now);
  CHECK(gw_stats.motor_command_accepted==0 && gw_motor_session()==0);
  for(i=0;i<sizeof(bases)/sizeof(bases[0]);i++) {
   gw_encode_header(&request,bases[i],1,bases[i]==GW_BASE_CONFIG_REQ?32:16,0,(uint16_t)(11+i),0);
   request.data[0]=versions[v]; gw_app_receive_can0(&request,now);
  }
  CHECK(gw_motor_state()==GW_MOTOR_DISARMED && gw_motor_session()==0);
 }
 fake_complete(0,1); step(now);
 CHECK(fake_sent[0]==1 && log_count==1);
 sensor_samples(start+300000,300000); step(start+300000);
 CHECK(fake_sent[0]==2 && fake_last[0].id==0x701 && log_count==2);
 CHECK(gw_stats.motor_command_accepted==0 && gw_motor_session()==0);
 /* STOP remains available in the diagnostic profile, using the new version. */
 gw_encode_header(&request,GW_BASE_STOP,1,16,0,20,0);
 gw_app_receive_can0(&request,start+300001);
 CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 request.data[0]=GW_HEARTBEAT_VERSION; request.data[10]=1;
 gw_app_receive_can0(&request,start+300001);
 CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 request.data[10]=0; gw_app_receive_can0(&request,start+300001);
 CHECK(gw_motor_state()==GW_MOTOR_STOPPING && gw_motor_session()==0);
 fake_complete(0,1); step(start+300001);
 CHECK(fake_sent[0]==2 && log_count==2);
 sensor_samples(start+400000,400000); step(start+400000);
 CHECK(fake_sent[0]==3 && fake_last[0].id==0x701 && log_count==3);
 return 0;
}
int test_heartbeat(void);
int main(void)
{
 if(test_heartbeat() || immediate_and_absolute_schedule() || pending_and_unhealthy_bus() ||
    readiness_and_fault_truth() || host_commands_do_not_activate_motion()) return 1;
 puts("heartbeat encoder and runtime profile tests PASS"); return 0;
}
