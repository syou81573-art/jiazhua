#include "gw_core.h"
#include "gw_protocol.h"
#include "gw_motor.h"
#include "gw_hemm_identity.h"
#include "fake_port.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do { if(!(x)) { printf("core FAILED line %d: %s\n",__LINE__,#x); return 1; } } while(0)
static gw_sample_t sample(uint64_t time,uint64_t count)
{
 gw_sample_t s; memset(&s,0,sizeof(s)); s.meta.present=s.meta.ready=true;
 s.meta.sample_us=time; s.meta.valid_rx_count=count; s.meta.sample_seq=(uint32_t)count; s.meta.valid_mask=0x3f;
 s.value.imu.a[0]=12345; return s;
}
static int motor_stopped_probe(uint64_t now)
{
 gw_frame_t tx,r;
 gw_motor_tick(now,true); CHECK(gw_motor_next_tx(&tx,now)); CHECK(tx.id==0x12001u);
 gw_motor_tx_submitted(now); gw_motor_tx_complete(now+100,true);
 memset(&r,0,sizeof(r)); r.extended=r.fd=true; r.id=0x22001u; r.len=16; r.data[0]=15; r.time_us=now+200;
 gw_motor_on_rx(&r,now+200); return 0;
}
static void prime_sensor_rates(void)
{
 unsigned i; gw_sample_t s;
 for(i=0;i<GW_STREAM_COUNT;i++) { s=sample(0,1); gw_store_update((uint8_t)i,&s); }
 gw_startup_step(0);
 for(i=0;i<GW_STREAM_COUNT;i++) { s=sample(250000,i==GW_IMU?1601:i==GW_FORCE?251:22); gw_store_update((uint8_t)i,&s); }
 gw_startup_step(250000);
}
static int queue_motor_result(void)
{
 gw_motor_command_t c; gw_frame_t tx,r; uint32_t session; uint64_t first;
 prime_sensor_rates();
 gw_motor_tick(299700,true); CHECK(gw_motor_next_tx(&tx,299700)); CHECK(tx.id==0x1e001);
 gw_motor_tx_submitted(299700); gw_motor_tx_complete(299800,true);
 memset(&r,0,sizeof(r)); r.extended=r.fd=true; r.id=0x2e001; r.len=32;
 r.data[0]=27; r.data[14]=1; r.data[27]=1; r.time_us=299900; gw_motor_on_rx(&r,299900);
 CHECK(motor_stopped_probe(300000)==0); CHECK(motor_stopped_probe(310200)==0);
 CHECK(gw_motor_arm(123,3,310500,&session,&first)==GW_OK); CHECK(first==320000);
 memset(&c,0,sizeof(c)); c.session=session; c.seq=12; c.function=0x110; c.execute_us=first; c.deadline_us=first+4000;
 c.native[0]=21; c.native[1]=1; gw_put_f32(c.native+10,1); gw_put_f32(c.native+14,2); gw_put_f32(c.native+18,2);
 CHECK(gw_motor_enqueue(&c,319000)==GW_OK); gw_motor_tick(first,true); CHECK(gw_motor_next_tx(&tx,first));
 gw_motor_tx_submitted(first); gw_motor_tx_complete(first+100,true);
 memset(&r,0,sizeof(r)); r.extended=r.fd=true; r.id=0x21001u; r.len=48; r.data[0]=32; r.data[2]=3; r.time_us=320300;
 gw_motor_on_rx(&r,320300); return 0;
}
int gw_test_core(void)
{
 gw_sample_t s,out; gw_report_t report,held; gw_frame_t f; unsigned i; uint32_t seq;
 fake_reset(); gw_app_init(123,100); s=sample(100,32); CHECK(gw_store_update(GW_IMU,&s));
 gw_report_run_due(100); CHECK(gw_mailbox_take(GW_IMU,&report));
 CHECK(!(report.sample.meta.flags&GW_VALID)); CHECK(report.sample.meta.sample_us==100); CHECK(report.new_sample_count==0);
 gw_report_run_due(5100); CHECK(gw_mailbox_take(GW_IMU,&report));
 CHECK(report.sample.meta.flags&GW_REPEATED); CHECK(!(report.sample.meta.flags&GW_VALID)); CHECK(report.sample.meta.sample_seq==32);
 CHECK(gw_stats.report_repeated[GW_IMU]==1);
 gw_report_run_due(16100); CHECK(gw_mailbox_take(GW_IMU,&report)); CHECK(report.sample.meta.flags&GW_STALE); CHECK(!(report.sample.meta.flags&GW_VALID)); CHECK(gw_stats.missed_period[GW_IMU]==1);
 CHECK(gw_stats.report_stale[GW_IMU]==1); CHECK(gw_stats.report_delay_max_us[GW_IMU]==6000);
 s=sample(20100,160); CHECK(gw_store_update(GW_IMU,&s)); gw_report_run_due(20100); CHECK(gw_mailbox_take(GW_IMU,&report)); CHECK(report.new_sample_count==128);
 CHECK(gw_store_copy(GW_IMU,&out)); CHECK(out.meta.sample_seq==160 && out.meta.sample_us==20100 && out.meta.valid_rx_count==160);
 gw_store_invalidate(); CHECK(!gw_store_copy(GW_IMU,&out));
 s=sample(20200,161); CHECK(gw_store_update(GW_IMU,&s)); CHECK(gw_stats.input_valid[GW_IMU]==161);
 /* ACTIVE copy cannot change when READY is replaced. */
 held=report; gw_mailbox_publish(&report); report.sample.value.imu.a[0]=67890; CHECK(gw_mailbox_publish(&report)==GW_REPORT_REPLACED);
 CHECK(held.sample.value.imu.a[0]==12345); CHECK(gw_mailbox_take(GW_IMU,&report)); CHECK(report.sample.meta.flags&GW_DROPPED); CHECK(gw_stats.ready_replaced[GW_IMU]==1);
 gw_mailbox_enable(false); CHECK(gw_mailbox_publish(&report)==GW_REPORT_DISABLED); gw_mailbox_enable(true);
 /* Physical non-finite input must never become a VALID force record. */
 s=sample(21000,1); for(i=0;i<6;i++) s.value.force[i]=1.0f;
 { uint32_t nan_bits=0x7fc00000u; memcpy(&s.value.force[2],&nan_bits,4); }
 CHECK(!gw_store_update(GW_FORCE,&s)); CHECK(gw_stats.input_error[GW_FORCE]==1);
 fake_reset(); gw_app_init(123,0);
 for(i=0;i<=1000000;i+=100) gw_report_run_due(i);
 CHECK(gw_stats.reports[GW_IMU]==201); CHECK(gw_stats.reports[GW_TACT1_ARRAY]==84); CHECK(gw_stats.reports[GW_TACT2_ARRAY]==83);
 CHECK(gw_stats.missed_period[GW_TACT1_ARRAY]==0);
 /* No fabricating historical frames after a foreground stall. */
 seq=gw_stats.reports[GW_IMU]; gw_report_run_due(2000000); CHECK(gw_stats.reports[GW_IMU]==seq+1); CHECK(gw_stats.missed_period[GW_IMU]==199);
 /* A busy controller holds an immutable copy; snapshots continue replacing READY. */
 fake_reset(); gw_app_init(123,0); gw_app_step(0); CHECK(fake_sent[0]==1);
 CHECK(fake_last[0].id==GW_BASE_FORCE+1); CHECK(!(fake_last[0].data[1]&GW_VALID));
 s=sample(5000,1); for(i=0;i<6;i++) s.value.force[i]=2.0f; gw_store_update(GW_FORCE,&s);
 fake_now=5000; gw_app_step(fake_now); CHECK(fake_sent[0]==1); CHECK(!(fake_last[0].data[1]&GW_VALID));
 fake_complete(0,1); fake_now=5100; gw_app_step(fake_now); CHECK(fake_sent[0]==2); CHECK(!(fake_last[0].data[1]&GW_VALID)); CHECK(gw_get_f32(fake_last[0].data+8)==2.0f);
 CHECK(gw_stats.tx_submitted[0]==2 && gw_stats.tx_completed[0]==1); CHECK(gw_stats.active_residence_max_us[GW_FORCE]==5100);
 /* Extended diagnostics are real CONFIG responses with the normal envelope. */
 fake_reset(); gw_app_init(123,0); gw_stats.motor_response_max_us=3210;
 gw_encode_header(&f,GW_BASE_CONFIG_REQ,1,32,0,9,0); gw_put_u16(f.data+8,0x319);
 gw_app_receive_can0(&f,0); gw_app_step(0); CHECK(fake_last[0].id==GW_BASE_CONFIG_RSP+1);
 CHECK(gw_get_u32(fake_last[0].data+16)==3210 && gw_get_u16(fake_last[0].data+24)==GW_OK);
 /* Time exchange records RX time and actual submit attempt, not queue time. */
 fake_reset(); gw_app_init(123,0); gw_encode_header(&f,GW_BASE_TIME_REQ,1,16,0,42,0); gw_put_u64(f.data+8,987654); f.time_us=100;
 gw_app_receive_can0(&f,100); fake_now=123; gw_app_step(fake_now);
 CHECK(fake_last[0].id==GW_BASE_TIME_RSP+1); CHECK(gw_get_u64(fake_last[0].data+8)==987654); CHECK(gw_get_u64(fake_last[0].data+16)==100); CHECK(gw_get_u64(fake_last[0].data+24)==123);
 /* Unknown sensor profiles cannot ARM even with a valid envelope. */
 fake_reset(); gw_app_init(123,0); gw_encode_header(&f,GW_BASE_ARM,1,32,0,7,0);
 gw_put_u32(f.data+8,123); f.data[16]=3; gw_put_u16(f.data+18,5000); gw_put_u32(f.data+20,1);
 gw_app_receive_can0(&f,0); gw_app_step(0); CHECK(fake_last[0].id==GW_BASE_ACK+1); CHECK(gw_get_u16(fake_last[0].data+14)==GW_SOURCE_NOT_READY);
 /* A validated native response carries VALID independently of its result code. */
 fake_reset(); gw_app_init(123,0); CHECK(queue_motor_result()==0);
 for(i=0;i<GW_STREAM_COUNT;i++) { s=sample(320300,2000); CHECK(gw_store_update((uint8_t)i,&s)); }
 fake_now=320300; gw_app_step(fake_now); CHECK(fake_last[0].id==GW_BASE_RESULT+1);
 CHECK(fake_last[0].data[1]&GW_VALID); CHECK(gw_get_u16(fake_last[0].data+2)==12);
 CHECK(gw_get_u32(fake_last[0].data+4)==320300 && fake_last[0].data[16]==32);
 /* A FIFO result already expired before READY must never enter CAN0 hardware. */
 fake_reset(); gw_app_init(123,0); CHECK(queue_motor_result()==0);
 seq=gw_motor_session();
 gw_motor_stop(GW_OK,320301); gw_motor_cancel_complete(320302);
 CHECK(gw_motor_next_tx(&f,320303)); CHECK(f.data[1]==0); gw_motor_tx_submitted(320303); gw_motor_tx_complete(320403,true);
 CHECK(motor_stopped_probe(320404)==0); CHECK(motor_stopped_probe(330604)==0); CHECK(motor_stopped_probe(340804)==0);
 CHECK(gw_motor_state()==GW_MOTOR_DISARMED);
 for(i=0;i<GW_STREAM_COUNT;i++) { s=sample(341004,2000); CHECK(gw_store_update((uint8_t)i,&s)); }
 fake_now=341004; gw_app_step(fake_now); CHECK(fake_last[0].id==GW_BASE_EVENT+1);
 CHECK(gw_get_u16(fake_last[0].data+8)==GW_RESULT_UNKNOWN);
 CHECK(gw_get_u32(fake_last[0].data+24)==seq && gw_motor_session()==0);
 /* A timeout EVENT identifies the retired session, not the now-zero session. */
 fake_reset(); gw_app_init(123,0); CHECK(queue_motor_result()==0); seq=gw_motor_session();
 {
  gw_motor_command_t command;
  memset(&command,0,sizeof(command)); command.session=seq; command.seq=13; command.function=0x110;
  command.execute_us=325000; command.deadline_us=329000; command.native[0]=21; command.native[1]=1;
  gw_put_f32(command.native+10,1); gw_put_f32(command.native+14,2); gw_put_f32(command.native+18,2);
  CHECK(gw_motor_enqueue(&command,324000)==GW_OK); gw_motor_tick(325000,true);
  CHECK(gw_motor_next_tx(&f,325000)); gw_motor_tx_submitted(325000); gw_motor_tx_complete(325100,true);
  gw_motor_tick(329001,true);
 }
 for(i=0;i<GW_STREAM_COUNT;i++) { s=sample(329001,2000); CHECK(gw_store_update((uint8_t)i,&s)); }
 fake_now=329001; gw_app_step(fake_now); CHECK(fake_last[0].id==GW_BASE_EVENT+1);
 CHECK(gw_get_u16(fake_last[0].data+8)==GW_RESULT_UNKNOWN);
 CHECK(gw_get_u32(fake_last[0].data+24)==seq && gw_motor_session()==0);
 /* A CAN0 outage purges pending reports and cannot silently resume motion. */
 fake_reset(); gw_app_init(123,0);
 fake_bus(0,false); fake_now=100; gw_app_step(fake_now); CHECK(gw_stats.bus_off[0]==1);
 fake_bus(0,true); fake_now=200; gw_app_step(fake_now); CHECK(gw_motor_state()!=GW_MOTOR_RUN && gw_motor_state()!=GW_MOTOR_ARMED);
 puts("core tests PASS"); return 0;
}
