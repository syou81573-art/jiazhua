#include "gw_core.h"
#include "gw_port.h"
#include "gw_motor.h"
#include "gw_startup.h"
#include <string.h>
static gw_device_status_t states[GW_STREAM_COUNT];
static uint64_t last_count[GW_STREAM_COUNT],last_time[GW_STREAM_COUNT];
static uint32_t ready_mask,fault_mask;
void gw_startup_init(uint64_t now){(void)now;memset(states,0,sizeof(states));memset(last_count,0,sizeof(last_count));memset(last_time,0,sizeof(last_time));ready_mask=fault_mask=0;}
void gw_startup_step(uint64_t now){
 uint32_t ready=0,fault=0;
 for(unsigned i=0;i<GW_STREAM_COUNT;i++){
  gw_sample_meta_t s;gw_device_status_t hw;memset(&hw,0,sizeof(hw));gw_port_sensor_boot(i,&hw);
  bool present=gw_store_meta(i,&s),fresh=present&&s.ready&&s.valid_mask&&now>=s.sample_us&&now-s.sample_us<=gw_config.stale_us[i];
  uint32_t rate=states[i].measured_millihz;states[i]=hw;states[i].measured_millihz=rate;
  if(fresh&&!(s.flags&GW_SOURCE_FAULT)){ready|=1u<<i;states[i].stage=GW_DEV_READY;states[i].error=0;}
  else if(hw.stage==GW_DEV_FAILED||hw.stage==GW_DEV_UNVERIFIED||(present&&(s.flags&GW_SOURCE_FAULT)))fault|=1u<<i;
  else if(present&&!fresh){fault|=1u<<i;states[i].stage=GW_DEV_FAILED;states[i].error=0x101;}
  if(present&&now-last_time[i]>=250000){if(last_time[i]&&s.valid_rx_count>=last_count[i])states[i].measured_millihz=(uint32_t)((s.valid_rx_count-last_count[i])*1000000000ull/(now-last_time[i]));last_time[i]=now;last_count[i]=s.valid_rx_count;}
 }
 ready_mask=ready&3u;fault_mask=fault&3u;
 for(unsigned finger=0;finger<2;finger++)for(unsigned kind=0;kind<2;kind++){unsigned a=2+finger*4+kind,b=a+2,bit=2+finger*2+kind;if((ready&(1u<<a))&&(ready&(1u<<b)))ready_mask|=1u<<bit;if(fault&((1u<<a)|(1u<<b)))fault_mask|=1u<<bit;}
 if(gw_motor_control_allowed(now)||gw_motor_stop_confirmed(now))ready_mask|=64;
 if(gw_motor_state()==GW_MOTOR_FAULT)fault_mask|=64;
 if(gw_port_can_healthy(0))ready_mask|=128;else fault_mask|=128;
}
uint32_t gw_ready_mask(void){return ready_mask;}
uint32_t gw_fault_mask(void){return fault_mask;}
bool gw_startup_status(uint8_t stream,gw_device_status_t *out){if(stream>=GW_STREAM_COUNT||!out)return false;*out=states[stream];return true;}
bool gw_control_ready(uint64_t now){return gw_port_can_healthy(0)&&gw_motor_control_allowed(now);}
gw_runtime_state_t gw_runtime_state(void){return fault_mask?GW_FAULT:ready_mask==255?GW_CONTROL_READY:GW_BOOT;}
