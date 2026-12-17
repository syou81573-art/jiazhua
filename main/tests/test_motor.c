#include "gw_motor.h"
#include "gw_hemm.h"
#include "gw_hemm_identity.h"
#include "gw_protocol.h"
#include "gw_core.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"motor:%d: %s\n",__LINE__,#x); failures++; } } while(0)

static gw_frame_t identity_reply(uint64_t time)
{
 gw_frame_t r; unsigned i; memset(&r,0,sizeof(r)); r.extended=r.fd=true;
 r.id=0x2e001u; r.len=32; r.data[0]=27; r.data[14]=1; r.data[27]=1; r.time_us=time;
 gw_put_u32(r.data+1,0x01020131u); gw_put_u32(r.data+5,0x00010001u); gw_put_u32(r.data+9,0x6264u);
 for(i=0;i<12;i++) r.data[15+i]=(uint8_t)(i+1);
 return r;
}
static void identity_probe(uint64_t now)
{
 gw_frame_t tx,r=identity_reply(now+200);
 gw_motor_tick(now,true); CHECK(gw_motor_next_tx(&tx,now)); CHECK(tx.id==0x1e001u);
 CHECK(tx.len==8 && tx.data[0]==0); gw_motor_tx_submitted(now); gw_motor_tx_complete(now+100,true);
 gw_motor_on_rx(&r,now+200);
}

static gw_frame_t status_reply(uint64_t time,uint8_t mode)
{
 gw_frame_t r; memset(&r,0,sizeof(r)); r.extended=true; r.fd=true;
 r.id=((GW_HEMM_STATUS+0x100u)<<8)|1u; r.len=16; r.data[0]=15; r.data[1]=mode; r.time_us=time; return r;
}
static gw_frame_t motion_reply(uint64_t time,uint16_t function,uint8_t mode,uint8_t result)
{
 gw_frame_t r; memset(&r,0,sizeof(r)); r.extended=true; r.fd=true;
 r.id=(((uint32_t)function+0x100u)<<8)|1u; r.len=48; r.data[0]=32;
 r.data[1]=result; r.data[2]=mode; r.time_us=time; return r;
}
static gw_motor_command_t command(uint32_t session,uint16_t seq,uint64_t execute,uint8_t mode)
{
 gw_motor_command_t c; memset(&c,0,sizeof(c)); c.session=session; c.seq=seq;
 c.execute_us=execute; c.deadline_us=execute+GW_MOTOR_ACK_US;
 c.function=mode==3?GW_HEMM_POSITION:GW_HEMM_MIT; c.native[0]=21; c.native[1]=1;
 if(mode==3) { gw_put_f32(c.native+10,1); gw_put_f32(c.native+14,2); gw_put_f32(c.native+18,2); }
 return c;
}
static void probe(uint64_t now,uint8_t mode)
{
 gw_frame_t tx,r=status_reply(now+200,mode);
 gw_motor_tick(now,true); CHECK(gw_motor_next_tx(&tx,now)); CHECK(tx.id==0x12001u);
 CHECK(tx.len==8 && tx.data[0]==0); gw_motor_tx_submitted(now); gw_motor_tx_complete(now+100,true);
 gw_motor_on_rx(&r,now+200);
}
static uint64_t boot_and_arm(uint8_t mode,uint32_t *session)
{
 uint64_t first=0; gw_motor_init(1,0x1234u,0);
 CHECK(gw_motor_arm(0x1234,mode,0,session,&first)==GW_BAD_STATE);
 identity_probe(0); probe(300,0); CHECK(gw_motor_state()==GW_MOTOR_BOOT); probe(10500,0);
 CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 CHECK(gw_motor_arm(0x1234,mode,10800,session,&first)==GW_OK);
 CHECK(first==20000 && *session!=0); return first;
}
static void execute(gw_motor_command_t *c,uint8_t mode,uint8_t result)
{
 gw_frame_t tx,r=motion_reply(c->execute_us+300,c->function,mode,result);
 CHECK(gw_motor_enqueue(c,c->execute_us-1000)==GW_OK); gw_motor_tick(c->execute_us,true);
 CHECK(gw_motor_next_tx(&tx,c->execute_us)); CHECK(tx.id==((uint32_t)c->function<<8|1u));
 CHECK(tx.len==24 && tx.data[0]==21 && tx.data[1]==1);
 gw_motor_tx_submitted(c->execute_us); gw_motor_tx_complete(c->execute_us+100,true); gw_motor_on_rx(&r,c->execute_us+300);
}

int gw_test_motor(void)
{
 uint32_t s,rs,prior; uint64_t first; uint16_t seq,fn; gw_frame_t tx,r,raw;
 gw_motor_command_t c,c2; gw_hemm_status_t state; gw_hemm_identity_t identity; unsigned i;
 failures=0;
 memset(&gw_stats,0,sizeof(gw_stats));
 c=command(1,1,10000,3); CHECK(gw_hemm_motion_valid(c.function,c.native));
 gw_put_f32(c.native+6,1); CHECK(!gw_hemm_motion_valid(c.function,c.native));
 c=command(1,1,10000,5); gw_put_f32(c.native+10,51); CHECK(!gw_hemm_motion_valid(c.function,c.native));
 gw_put_f32(c.native+10,50); gw_put_f32(c.native+2,NAN); CHECK(!gw_hemm_motion_valid(c.function,c.native));
 r=motion_reply(100,0x110,3,0); gw_put_u32(r.data+5,1234); gw_put_u16(r.data+9,(uint16_t)-321);
 gw_put_f32(r.data+25,0.75f); CHECK(gw_hemm_decode_motion(&r,1,0x110,&state));
 CHECK(state.position_millirad==1234 && state.velocity_centirad_s==-321 && state.measured_iq==0.75f);
 r.id^=1; CHECK(!gw_hemm_decode_motion(&r,1,0x110,&state));

 /* Identity is read before status. Wrong node, malformed payload, and a boot
  * region cannot masquerade as a usable application. Padding is ignored. */
 r=identity_reply(200); CHECK(gw_hemm_decode_identity(&r,1,&identity));
 CHECK(identity.application_version==0x01020131u && identity.board_id==0x6264u);
 CHECK(identity.uid[0]==1 && identity.uid[11]==12 && identity.node==1 && identity.valid);
 r.data[31]=0xff; CHECK(gw_hemm_decode_identity(&r,1,&identity));
 r.data[27]=2; CHECK(!gw_hemm_decode_identity(&r,1,&identity));
 r=identity_reply(200); r.len=24; CHECK(!gw_hemm_decode_identity(&r,1,&identity));
 r=identity_reply(200); r.data[0]=26; CHECK(!gw_hemm_decode_identity(&r,1,&identity));
 r=identity_reply(200); r.brs=true; CHECK(!gw_hemm_decode_identity(&r,1,&identity));
 r=identity_reply(200); r.id=0x2e002; CHECK(!gw_hemm_decode_identity(&r,1,&identity));
 gw_motor_init(1,0x1234,0); CHECK(!gw_motor_identity(&identity));
 CHECK(gw_motor_next_tx(&tx,0) && tx.id==0x1e001u); gw_motor_tx_submitted(0);
 r=identity_reply(200); gw_motor_on_rx(&r,200); CHECK(!gw_motor_identity(&identity));
 gw_motor_tx_complete(100,true); CHECK(gw_motor_identity(&identity));
 CHECK(gw_motor_state()==GW_MOTOR_BOOT); CHECK(gw_motor_arm(0x1234,3,250,&s,&first)==GW_BAD_STATE);
 for(i=0;i<2;i++) {
  gw_motor_init(1,0x1234,0); CHECK(gw_motor_next_tx(&tx,0)); gw_motor_tx_submitted(0); gw_motor_tx_complete(100,true);
  r=identity_reply(200); if(i==0) r.data[13]=1; else r.data[14]=0;
  gw_motor_on_rx(&r,200); CHECK(gw_motor_state()==GW_MOTOR_FAULT);
  CHECK(gw_motor_identity(&identity)); CHECK(!gw_motor_next_tx(&tx,300));
 }
 /* No identity response: exactly three bounded read-only attempts, no enable. */
 gw_motor_init(1,0x1234,0);
 for(i=0;i<3;i++) {
  uint64_t at=(uint64_t)i*110101u;
  gw_motor_tick(at,true); CHECK(gw_motor_next_tx(&tx,at) && tx.id==0x1e001u);
  gw_motor_tx_submitted(at); gw_motor_tx_complete(at+100,true);
  gw_motor_tick(at+100101,true);
 }
 CHECK(gw_motor_state()==GW_MOTOR_FAULT && !gw_motor_next_tx(&tx,400000));

 /* Identity and two stopped status queries are read-only; mode IDs are 3/5. */
 first=boot_and_arm(3,&s); CHECK(gw_motor_arm(0x1234,1,11000,&rs,&first)==GW_BAD_PARAMETER);
 c=command(s,65535,first,3); c2=command(s,0,first+5000,3);
 CHECK(gw_motor_enqueue(&c,11000)==GW_OK); CHECK(gw_motor_enqueue(&c,11001)==GW_BAD_SEQUENCE);
 CHECK(gw_motor_enqueue(&c2,11002)==GW_OK);
 CHECK(gw_stats.motor_command_highwater==2 && gw_stats.motor_command_accepted==2);
 gw_motor_tick(first-1,true); CHECK(!gw_motor_next_tx(&tx,first-1)); gw_motor_tick(first,true);
 CHECK(gw_motor_next_tx(&tx,first)); gw_motor_tx_submitted(first); gw_motor_tx_complete(first+100,true);
 r=motion_reply(first+300,0x110,3,0); gw_motor_on_rx(&r,first+300);
 CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(rs==s && seq==65535 && fn==0x110);
 gw_motor_tick(first+5000,true); CHECK(gw_motor_next_tx(&tx,first+5000)); gw_motor_tx_submitted(first+5000);
 gw_motor_tx_complete(first+5100,true); r=motion_reply(first+5200,0x110,3,0); gw_motor_on_rx(&r,first+5200);
 CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(seq==0);
 CHECK(gw_stats.motor_result_highwater==1 && gw_stats.motor_results==2);
 CHECK(gw_stats.motor_response_max_us==200);
 gw_motor_tick(first+10000,true); CHECK(gw_motor_state()==GW_MOTOR_STOPPING && gw_motor_needs_cancel());
 CHECK(gw_stats.motor_missed_cycles==1);
 gw_motor_tick(first+20000,true); CHECK(gw_stats.motor_missed_cycles==1); /* One stop cannot recount missed slots. */

 /* An on-time response processed after its absolute deadline is still valid. */
 first=boot_and_arm(3,&s); c=command(s,1,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first)); CHECK(gw_motor_background_budget_us(first)==0);
 gw_motor_tx_submitted(first); CHECK(gw_motor_background_budget_us(first)==4000);
 gw_motor_tx_complete(first+100,true); CHECK(gw_motor_background_budget_us(first+100)==3900);
 CHECK(gw_motor_background_budget_us(first+3000)==1000); CHECK(gw_motor_background_budget_us(c.deadline_us)==0);
 r=motion_reply(c.deadline_us,0x110,3,0); gw_motor_on_rx(&r,c.deadline_us+700);
 CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(raw.time_us==c.deadline_us && gw_motor_state()==GW_MOTOR_RUN);

 /* RX can be processed before the TX-completion event, preserving wire time. */
 first=boot_and_arm(5,&s); c=command(s,2,first,5); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first)); gw_motor_tx_submitted(first);
 r=motion_reply(first+300,0x115,5,0); gw_motor_on_rx(&r,first+400); CHECK(!gw_motor_result_pop(&raw,&rs,&seq,&fn));
 gw_motor_tx_complete(first+100,true); CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(seq==2 && fn==0x115);

 /* Timeout invalidates the session. Late motion ACK cannot confirm STOP. */
 first=boot_and_arm(3,&s); c=command(s,3,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first)); gw_motor_tx_submitted(first); gw_motor_tx_complete(first+100,true);
 prior=gw_stats.motor_timeout;
 gw_motor_tick(c.deadline_us+1,true); CHECK(gw_motor_session()==0 && gw_motor_needs_cancel());
 CHECK(gw_stats.motor_timeout==prior+1);
 gw_motor_tick(c.deadline_us+2,true); CHECK(gw_stats.motor_timeout==prior+1);
 prior=gw_stats.motor_late;
 r=motion_reply(c.deadline_us+2,0x110,0,0); gw_motor_on_rx(&r,c.deadline_us+2);
 CHECK(gw_stats.motor_late==prior+1);
 CHECK(!gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(!gw_motor_next_tx(&tx,c.deadline_us+3));
 gw_motor_cancel_complete(c.deadline_us+4); CHECK(gw_motor_next_tx(&tx,c.deadline_us+4)); CHECK(tx.len==24 && tx.data[1]==0);
 gw_motor_tx_submitted(c.deadline_us+4); gw_motor_tx_complete(c.deadline_us+100,true);
 CHECK(gw_motor_state()==GW_MOTOR_VERIFY_STOP); gw_motor_on_rx(&r,c.deadline_us+101);
 CHECK(gw_motor_state()==GW_MOTOR_VERIFY_STOP);
 probe(c.deadline_us+200,0); probe(c.deadline_us+10400,0); CHECK(gw_motor_state()==GW_MOTOR_VERIFY_STOP);
 probe(c.deadline_us+20600,0); CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 CHECK(gw_motor_arm(0x1234,3,c.deadline_us+20900,&rs,&first)==GW_OK && rs!=s);
 c=command(s,4,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_BAD_SESSION);

 /* A real native refusal must be forwarded before entering STOP. */
 first=boot_and_arm(3,&s); c=command(s,5,first,3); execute(&c,0,9);
 CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn) && raw.data[1]==9); CHECK(gw_motor_state()==GW_MOTOR_STOPPING);

 /* The result FIFO preserves its first eight entries and stops on overflow. */
 first=boot_and_arm(5,&s);
 for(i=0;i<9;i++) { c=command(s,(uint16_t)i,first+i*5000u,5); execute(&c,5,0); }
 CHECK(gw_motor_state()==GW_MOTOR_STOPPING);
 CHECK(gw_stats.motor_result_highwater==8 && gw_stats.motor_result_full==1);
 for(i=0;i<8;i++) { CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn)); CHECK(seq==i && rs==s); }
 CHECK(!gw_motor_result_pop(&raw,&rs,&seq,&fn));

 /* No replay after a missed control period, no transfer before cancel ACK. */
 first=boot_and_arm(3,&s); c=command(s,9,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 prior=gw_stats.motor_missed_cycles;
 gw_motor_tick(first+5000,true); CHECK(gw_motor_needs_cancel()); CHECK(!gw_motor_next_tx(&tx,first+5000));
 CHECK(gw_stats.motor_missed_cycles==prior+2);
 first=boot_and_arm(3,&s); c=command(s,10,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first)); gw_motor_tx_submitted(first); gw_motor_stop(GW_OK,first+10);
 gw_motor_tx_complete(first+100,true); CHECK(!gw_motor_next_tx(&tx,first+200));
 gw_motor_cancel_complete(first+300); CHECK(gw_motor_next_tx(&tx,first+300) && tx.data[1]==0);

 /* FIFO counters distinguish accepted commands, capacity rejection and
  * diagnostic overflow; repeated STOP does not extend timing or recount loss. */
 first=boot_and_arm(3,&s); prior=gw_stats.motor_command_accepted;
 for(i=0;i<4;i++) { c=command(s,(uint16_t)i,first+i*5000u,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK); }
 CHECK(gw_stats.motor_command_highwater==4 && gw_stats.motor_command_accepted==prior+4);
 c=command(s,4,first+20000,3); CHECK(gw_motor_enqueue(&c,first+1)==GW_QUEUE_FULL);
 CHECK(gw_stats.motor_command_full==1);
 prior=gw_stats.motor_error_overflow;
 for(i=0;i<10;i++) gw_motor_stop(GW_BUS_FAULT,first+2+i);
 CHECK(gw_stats.motor_error_highwater==8 && gw_stats.motor_error_overflow==prior+3);

 /* Hardware submission and native response timing use physical timestamps,
  * not the later foreground parsing time. */
 first=boot_and_arm(3,&s); c=command(s,0,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first+150)); gw_motor_tx_submitted(first+150);
 gw_motor_tx_complete(first+300,true); r=motion_reply(first+3500,0x110,3,0);
 gw_motor_on_rx(&r,first+3900); CHECK(gw_motor_result_pop(&raw,&rs,&seq,&fn));
 CHECK(gw_stats.motor_submit_lateness_max_us==150);
 /* An earlier test observed 3900 us; this 3200 us response does not lower max. */
 CHECK(gw_stats.motor_response_max_us==3900);

 /* An already timestamped late response deferred behind TX completion causes
  * only one timeout, even when completion is drained after its deadline. */
 first=boot_and_arm(3,&s); c=command(s,0,first,3); CHECK(gw_motor_enqueue(&c,first-1000)==GW_OK);
 gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first)); gw_motor_tx_submitted(first);
 r=motion_reply(c.deadline_us+2,0x110,3,0); gw_motor_on_rx(&r,c.deadline_us+3);
 prior=gw_stats.motor_timeout; gw_motor_tx_complete(c.deadline_us+1,true);
 CHECK(gw_stats.motor_timeout==prior+1);
 return failures;
}
