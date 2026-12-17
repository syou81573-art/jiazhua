#include "gw_core.h"
#include "gw_port.h"
#include "gw_motor.h"
#include "gw_hemm.h"
#include "gw_startup.h"
#include "gw_health.h"
#include <string.h>

#define VERIFY_WINDOW_US 250000u
#define STARTUP_DEADLINE_US 5000000u
enum { BOOT_ERROR_RATE=0x100, BOOT_ERROR_STALE=0x101, BOOT_ERROR_TIME=0x102, BOOT_ERROR_TIMEOUT=0x103 };
typedef struct {
 gw_device_status_t status;
 uint64_t deadline,window_start,window_count,last_count,last_sample_us;
 uint32_t cfg,errors;
 bool observing,verified;
} boot_device_t;
static boot_device_t boot[GW_STREAM_COUNT];
static uint32_t ready_mask,fault_mask;
static uint64_t next_health;
static const uint32_t expected_millihz[GW_STREAM_COUNT]={6400000u,1000000u,83300u,83300u,83300u,83300u};
void gw_startup_init(uint64_t now)
{
 unsigned i; memset(boot,0,sizeof(boot)); ready_mask=fault_mask=0; next_health=now;
 for(i=0;i<GW_STREAM_COUNT;i++) { boot[i].deadline=now+STARTUP_DEADLINE_US; boot[i].status.since_us=now; }
}
static void stage(boot_device_t *b,uint8_t next,uint16_t error,uint64_t now)
{
 if(b->status.stage!=next || b->status.error!=error) b->status.since_us=now;
 b->status.stage=next; b->status.error=error;
}
static void observe(unsigned i,uint64_t now)
{
 boot_device_t *b=&boot[i]; gw_sample_t s; gw_device_status_t hardware;
 bool present=gw_store_copy((uint8_t)i,&s),fresh;
 memset(&hardware,0,sizeof(hardware)); gw_port_sensor_boot((uint8_t)i,&hardware);
 b->status.retries=hardware.retries;
 fresh=present && s.meta.ready && !(s.meta.flags&GW_SOURCE_FAULT) && s.meta.valid_mask &&
       now>=s.meta.sample_us && now-s.meta.sample_us<=gw_config.stale_us[i];
 if(hardware.stage==GW_DEV_FAILED || hardware.stage==GW_DEV_UNVERIFIED) {
  stage(b,hardware.stage,hardware.error,now); b->observing=b->verified=false;
 } else if(hardware.stage<GW_DEV_VERIFY_STREAM) {
  stage(b,hardware.stage,hardware.error,now); b->observing=b->verified=false;
  if(now>b->deadline) stage(b,GW_DEV_FAILED,BOOT_ERROR_TIMEOUT,now);
 } else if(!fresh) {
  bool was_ready=b->verified,was_failed=b->status.stage==GW_DEV_FAILED;
  uint16_t previous_error=b->status.error;
  b->observing=b->verified=false;
  stage(b,(was_ready || was_failed || now>b->deadline)?GW_DEV_FAILED:GW_DEV_VERIFY_STREAM,
       was_ready?BOOT_ERROR_STALE:was_failed?previous_error:now>b->deadline?BOOT_ERROR_TIMEOUT:0,now);
 } else {
  bool restart=!b->observing || b->cfg!=s.meta.cfg_revision || b->errors!=gw_stats.input_error[i] ||
     s.meta.valid_rx_count<b->last_count;
  /* A UART DMA observation may cover several complete frames. Approximate
   * arrival timestamps may tie; backwards time is never accepted. */
  bool bad_time=b->observing && s.meta.valid_rx_count>b->last_count &&
     (s.meta.sample_us<b->last_sample_us ||
      (s.meta.sample_us==b->last_sample_us && (i==GW_IMU || !(s.meta.flags&GW_TIME_APPROX))));
  if(restart || bad_time) {
   b->window_start=now; b->window_count=s.meta.valid_rx_count; b->observing=true; b->verified=false;
   b->cfg=s.meta.cfg_revision; b->errors=gw_stats.input_error[i];
   stage(b,bad_time?GW_DEV_FAILED:GW_DEV_VERIFY_STREAM,bad_time?BOOT_ERROR_TIME:0,now);
  }
  b->last_count=s.meta.valid_rx_count; b->last_sample_us=s.meta.sample_us;
  if(now-b->window_start>=VERIFY_WINDOW_US) {
   uint64_t elapsed=now-b->window_start,delta=s.meta.valid_rx_count-b->window_count;
   uint64_t rate=delta>UINT64_MAX/1000000000u?UINT32_MAX:delta*1000000000u/elapsed;
   unsigned tolerance=i<GW_TACT1_ARRAY?10u:20u;
   b->status.measured_millihz=(uint32_t)(rate>UINT32_MAX?UINT32_MAX:rate);
   b->verified=rate>=(uint64_t)expected_millihz[i]*(100u-tolerance)/100u &&
      rate<=(uint64_t)expected_millihz[i]*(100u+tolerance)/100u;
   stage(b,b->verified?GW_DEV_READY:GW_DEV_FAILED,b->verified?0:BOOT_ERROR_RATE,now);
   b->window_start=now; b->window_count=s.meta.valid_rx_count;
  }
 }
 if(b->verified) { ready_mask|=1u<<i; fault_mask&=~(1u<<i); }
 else {
  ready_mask&=~(1u<<i);
  if(b->status.stage==GW_DEV_FAILED || b->status.stage==GW_DEV_UNVERIFIED) fault_mask|=1u<<i;
  else fault_mask&=~(1u<<i);
 }
}
void gw_startup_step(uint64_t now)
{
 unsigned i; gw_hemm_status_t motor; gw_motor_state_t motor_state;
 if(now<next_health) return;
 next_health=now+1000u;
 for(i=0;i<GW_STREAM_COUNT;i++) observe(i,now);
 motor_state=gw_motor_state();
 if((motor_state==GW_MOTOR_DISARMED || motor_state==GW_MOTOR_ARMED || motor_state==GW_MOTOR_RUN) && gw_port_can_healthy(1) &&
    gw_motor_latest(&motor) && now>=motor.rx_us && now-motor.rx_us<=110000u) ready_mask|=1u<<6;
 else ready_mask&=~(1u<<6);
 if(gw_motor_state()==GW_MOTOR_FAULT) fault_mask|=1u<<6; else fault_mask&=~(1u<<6);
 if(gw_port_can_healthy(0)) { ready_mask|=1u<<7; fault_mask&=~(1u<<7); }
 else { ready_mask&=~(1u<<7); fault_mask|=1u<<7; }
 if(gw_health_fault_mask()) fault_mask|=1u<<8; else fault_mask&=~(1u<<8);
}
uint32_t gw_ready_mask(void) { return ready_mask; }
uint32_t gw_fault_mask(void) { return fault_mask; }
bool gw_startup_status(uint8_t stream,gw_device_status_t *out)
{
 if(stream>=GW_STREAM_COUNT || !out) return false;
 *out=boot[stream].status; return true;
}
bool gw_control_ready(uint64_t now)
{
 unsigned i; gw_sample_t s;
 if(!gw_config.boot_id || (ready_mask&0xffu)!=0xffu || gw_health_fault_mask()) return false;
 for(i=0;i<GW_STREAM_COUNT;i++) if(!gw_store_copy((uint8_t)i,&s) || !s.meta.ready || !s.meta.valid_mask ||
    boot[i].errors!=gw_stats.input_error[i] || boot[i].cfg!=s.meta.cfg_revision ||
    (s.meta.flags&GW_SOURCE_FAULT) || now<s.meta.sample_us || now-s.meta.sample_us>gw_config.stale_us[i]) return false;
 return true;
}
gw_runtime_state_t gw_runtime_state(void)
{
 switch(gw_motor_state()) {
 case GW_MOTOR_FAULT: return GW_FAULT;
 case GW_MOTOR_STOPPING: case GW_MOTOR_VERIFY_STOP: return GW_STOPPING;
 case GW_MOTOR_RUN: return GW_RUN;
 case GW_MOTOR_ARMED: return GW_ARMED;
 default: break;
 }
 if(fault_mask) return GW_DEGRADED;
 if((ready_mask&0xffu)==0xffu) return GW_CONTROL_READY;
 if((ready_mask&0x3fu)==0x3fu) return GW_SENSOR_READY;
 return GW_DIAGNOSTIC_READY;
}
