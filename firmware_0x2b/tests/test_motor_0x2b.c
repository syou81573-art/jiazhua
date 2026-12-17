#include "gw_motor.h"
#include "gw_hemm.h"
#include "gw_protocol.h"
#include "gw_core.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"motor 0x2B line %d: %s\n",__LINE__,#x); ++failures; } } while(0)
#define CLOSE(a,b) CHECK(fabsf((a)-(b))<0.0002f)
static gw_frame_t reply(uint32_t function,uint64_t stamp,uint8_t n,uint8_t length)
{
 gw_frame_t r;memset(&r,0,sizeof(r));r.extended=r.fd=true;
 r.id=((function+0x100u)<<8)|1u;r.time_us=stamp;r.len=length;r.data[0]=n;return r;
}
static void submit(uint64_t now,uint32_t function)
{
 gw_frame_t tx;
 gw_motor_tick(now,true);CHECK(gw_motor_next_tx(&tx,now));CHECK(tx.id==((function<<8)|1u));
 gw_motor_tx_submitted(now);gw_motor_tx_complete(now+100u,true);
}
static void status(uint64_t now,uint8_t mode,int32_t q,uint16_t faults)
{
 gw_frame_t r=reply(GW_HEMM_STATUS,now+200u,15u,16u);
 submit(now,GW_HEMM_STATUS);r.data[1]=mode;gw_put_u16(r.data+2,faults);gw_put_u32(r.data+4,(uint32_t)q);
 gw_put_u16(r.data+12,382u);gw_motor_on_rx(&r,now+200u);
}
static uint64_t boot(void)
{
 unsigned i;gw_frame_t r;uint64_t t=1000u;
 memset(&gw_stats,0,sizeof(gw_stats));gw_motor_init(1,0x1234u,t);
 CHECK(!gw_motor_control_allowed(t));
 submit(t,0x1e0u);r=reply(0x1e0u,t+200u,27u,32u);r.data[14]=1;r.data[27]=1;gw_motor_on_rx(&r,t+200u);
 for(i=0;i<3;i++) {
  uint16_t key=i==0?3u:(i==1?0x104u:0x105u);t+=1000u;
  submit(t,GW_HEMM_PARAMETER);r=reply(GW_HEMM_PARAMETER,t+200u,7u,8u);
  gw_put_u16(r.data+1,key);gw_put_f32(r.data+3,i<2?14.0f:100.0f);r.data[7]=i==0?1u:4u;
  gw_motor_on_rx(&r,t+200u);
 }
 t+=1000u;gw_motor_set_reference(103.264f);status(t,0,103664,0);
 CHECK(gw_motor_control_allowed(t+200u));CHECK(gw_motor_stop_confirmed(t+200u));
 return t+200u;
}
static gw_frame_t motion(uint64_t now,uint16_t function,uint8_t mode,int32_t q)
{
 gw_frame_t tx,r=reply(function,now+200u,32u,48u);
 gw_motor_tick(now,true);CHECK(gw_motor_next_tx(&tx,now));
 CHECK(tx.id==(((uint32_t)function<<8)|1u));CHECK(tx.len==24u && tx.data[0]==21u && tx.data[1]==1u);
 gw_motor_tx_submitted(now);gw_motor_tx_complete(now+100u,true);
 r.data[2]=mode;gw_put_u32(r.data+5,(uint32_t)q);gw_put_u16(r.data+13,382u);
 gw_motor_on_rx(&r,now+200u);return tx;
}
int test_motor_0x2b(void)
{
 uint64_t t=boot();gw_motor_caps_t c;gw_motor_snapshot_t s;
 float position[5]={0,1,2,2,0},mit[5]={0,0,0,0,0};gw_frame_t tx,r;
 int result;uint32_t faults;
 CHECK(gw_motor_set_zero(t)==GW_OK);
 CLOSE(gw_motor_zero_offset(),0.4f);gw_motor_caps(&c);
 CHECK(c.min_position==-FLT_MAX && c.max_position==FLT_MAX);
 CHECK(c.physical_mask==0xc7u && c.max_control_mhz==200000u);
 CHECK(gw_motor_configure(200000u,200000u,c.min_position,c.max_position,true,1.0f)==GW_OK);
 CHECK(gw_motor_configure(100000u,200000u,c.min_position,c.max_position,true,1.0f)==GW_BAD_PARAMETER);
 CHECK(gw_motor_accept(0x100u,65535u,position,t)==GW_OK);
 CHECK(gw_motor_accept(0x100u,65535u,position,t)==GW_OK);
 CHECK(gw_stats.motor_command_accepted==1u);
 position[0]=0.1f;CHECK(gw_motor_accept(0x100u,65535u,position,t)==GW_BAD_SEQUENCE);position[0]=0;
 tx=motion(t+100u,GW_HEMM_POSITION,3u,103664);CLOSE(gw_get_f32(tx.data+2),103.664f);
 CHECK(gw_motor_snapshot(&s,t+300u));CHECK(s.command_base==0x100u && s.cmd_seq==65535u && s.command_submit_us==t+200u);
 CHECK(s.valid_mask==0xc7u && s.values[3]==0 && s.values[4]==0 && s.values[5]==0);
 CLOSE(s.values[0],0);CLOSE(s.values[6],38.2f);
 /* Receiving a newer target does not change the submitted-command record. */
 CHECK(gw_motor_accept(0x100u,0u,position,t+400u)==GW_OK);
 gw_motor_snapshot(&s,t+400u);CHECK(s.cmd_seq==65535u);
 tx=motion(t+5100u,GW_HEMM_POSITION,3u,103664);gw_motor_snapshot(&s,t+5300u);CHECK(s.cmd_seq==0u);
 /* Repeated targets are submitted periodically without additional host frames. */
 tx=motion(t+10100u,GW_HEMM_POSITION,3u,103664);gw_motor_snapshot(&s,t+10300u);CHECK(s.cmd_seq==0u);
 mit[0]=1;mit[2]=50;
 CHECK(gw_motor_accept(0x120u,1u,mit,t+10400u)==GW_OK);
 tx=motion(t+15100u,GW_HEMM_MIT,5u,103664);
 CLOSE(gw_get_f32(tx.data+10),0);CLOSE(gw_get_f32(tx.data+14),0);CLOSE(gw_get_f32(tx.data+18),3);
 gw_motor_snapshot(&s,t+15300u);CHECK((s.flags&GW_SATURATED)!=0u);
 /* STOP cancels prepared/in-flight work and CLEAR cannot revive the old target. */
 gw_motor_stop(GW_OK,t+15400u);CHECK(gw_motor_inhibited());CHECK(!gw_motor_control_allowed(t+15400u));
 if(gw_motor_needs_cancel())gw_motor_cancel_complete(t+15400u);
 gw_motor_tick(t+15500u,true);CHECK(gw_motor_next_tx(&tx,t+15500u));CHECK(tx.data[1]==0u);
 gw_motor_tx_submitted(t+15500u);gw_motor_tx_complete(t+15600u,true);
 r=reply(GW_HEMM_MIT,t+15700u,32u,48u);gw_put_u32(r.data+5,103664u);
 gw_motor_on_rx(&r,t+15700u);CHECK(gw_motor_stop_confirmed(t+15700u));
 CHECK(gw_motor_clear_fault(t+15700u)==GW_OK);
 CHECK(gw_motor_accept(0x120u,1u,mit,t+15700u)==GW_OK);
 gw_motor_tick(t+15800u,true);CHECK(gw_motor_next_tx(&tx,t+15800u));CHECK(tx.id==0x12001u);
 gw_motor_tx_submitted(t+15800u);gw_motor_tx_complete(t+15900u,true);
 r=reply(GW_HEMM_STATUS,t+16000u,15u,16u);gw_put_u32(r.data+4,103664u);
 gw_motor_on_rx(&r,t+16000u);CHECK(gw_motor_state()==GW_MOTOR_IDLE);
 CHECK(!gw_motor_stop_confirmed(t+40001u));gw_motor_snapshot(&s,t+40001u);
 CHECK((s.flags&GW_STALE)!=0u && !(s.flags&GW_VALID));
 /* Native CLEAR_FAULT completes only after reply and fresh no-fault status. */
 t=boot();status(t+5000u,0,103664u,0x4000u);t+=5200u;
 CHECK(gw_motor_stop_confirmed(t));CHECK(gw_motor_clear_fault(t)==GW_IN_PROGRESS);
 submit(t+100u,GW_HEMM_CLEAR);r=reply(GW_HEMM_CLEAR,t+300u,1u,8u);
 gw_motor_on_rx(&r,t+300u);CHECK(!gw_motor_action_result(&result,&faults));
 status(t+400u,0,103664u,0);CHECK(gw_motor_action_result(&result,&faults));
 CHECK(result==GW_OK && faults==0 && gw_motor_control_allowed(t+600u));
 /* Removing the fixed travel must work for both modes and both directions. */
 t=boot();position[0]=3;position[1]=1;
 CHECK(gw_motor_accept(0x100u,10,position,t)==GW_OK);
 position[0]=-3;CHECK(gw_motor_accept(0x100u,11,position,t)==GW_OK);
 mit[0]=3;CHECK(gw_motor_accept(0x120u,12,mit,t)==GW_OK);
 mit[0]=-3;CHECK(gw_motor_accept(0x120u,13,mit,t)==GW_OK);
 /* User soft limits remain independent, editable, inclusive and switchable. */
 CHECK(gw_motor_configure(200000,200000,-1,1,true,1)==GW_OK);
 CHECK(gw_motor_accept(0x100u,14,position,t)==GW_BAD_PARAMETER);
 CHECK(gw_motor_accept(0x120u,15,mit,t)==GW_BAD_PARAMETER);
 position[0]=-1;CHECK(gw_motor_accept(0x100u,16,position,t)==GW_OK);
 mit[0]=1;CHECK(gw_motor_accept(0x120u,17,mit,t)==GW_OK);
 CHECK(gw_motor_configure(200000,200000,-3,4,true,1)==GW_OK);
 position[0]=4;CHECK(gw_motor_accept(0x100u,18,position,t)==GW_OK);
 mit[0]=-3;CHECK(gw_motor_accept(0x120u,19,mit,t)==GW_OK);
 position[0]=4.1f;CHECK(gw_motor_accept(0x100u,20,position,t)==GW_BAD_PARAMETER);
 mit[0]=-3.1f;CHECK(gw_motor_accept(0x120u,21,mit,t)==GW_BAD_PARAMETER);
 tx=motion(t+100u,GW_HEMM_MIT,5u,103664);
 CLOSE(gw_get_f32(tx.data+2),100.264f); /* Rejected targets did not replace -3. */
 CHECK(gw_motor_configure(200000,200000,-3,4,false,1)==GW_OK);
 CHECK(gw_motor_accept(0x100u,22,position,t+300u)==GW_OK);
 CHECK(gw_motor_accept(0x120u,23,mit,t+300u)==GW_OK);
 CHECK(gw_motor_configure(200000,200000,4,-3,true,1)==GW_BAD_PARAMETER);
 CHECK(gw_motor_configure(200000,200000,-INFINITY,4,true,1)==GW_BAD_PARAMETER);
 /* Numeric/native format checks remain; position mode has no MIT angle cap. */
 gw_motor_set_reference(0);mit[0]=1000;
 CHECK(gw_motor_accept(0x120u,24,mit,t+300u)==GW_OK);
 mit[0]=-1000;CHECK(gw_motor_accept(0x120u,25,mit,t+300u)==GW_OK);
 mit[0]=1001;CHECK(gw_motor_accept(0x120u,26,mit,t+300u)==GW_BAD_PARAMETER);
 mit[0]=-1001;CHECK(gw_motor_accept(0x120u,27,mit,t+300u)==GW_BAD_PARAMETER);
 position[0]=1001;CHECK(gw_motor_accept(0x100u,28,position,t+300u)==GW_OK);
 position[0]=NAN;CHECK(gw_motor_accept(0x100u,29,position,t+300u)==GW_BAD_PARAMETER);
 position[0]=INFINITY;CHECK(gw_motor_accept(0x100u,30,position,t+300u)==GW_BAD_PARAMETER);
 position[0]=0;position[1]=0;CHECK(gw_motor_accept(0x100u,31,position,t+300u)==GW_BAD_PARAMETER);
 position[0]=FLT_MAX;position[1]=1;gw_motor_restore_zero(FLT_MAX);
 CHECK(gw_motor_accept(0x100u,32,position,t+300u)==GW_BAD_PARAMETER);
 /* A zero shift must not corrupt finite soft limits by overflowing them. */
 t=boot();CHECK(gw_motor_configure(200000,200000,-FLT_MAX,FLT_MAX,false,1)==GW_OK);
 gw_motor_restore_zero(FLT_MAX);CHECK(gw_motor_set_zero(t)==GW_BAD_PARAMETER);
 CHECK(gw_motor_zero_offset()==FLT_MAX);
 printf("motor 0x2B: %s\n",failures?"FAILED":"passed");
 return failures;
}
