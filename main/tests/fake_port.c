#include "gw_port.h"
#include "fake_port.h"
#include "gw_startup.h"
#include "gw_health.h"
#include <string.h>
uint64_t fake_now;
unsigned fake_sent[2];
gw_frame_t fake_last[2];
static bool pending[2],healthy[2];
static int completion[2];
static gw_device_status_t boot_state[GW_STREAM_COUNT];
void fake_reset(void) { unsigned i; fake_now=0; memset(fake_sent,0,sizeof(fake_sent)); memset(fake_last,0,sizeof(fake_last)); memset(pending,0,sizeof(pending)); memset(completion,0,sizeof(completion)); healthy[0]=healthy[1]=true; memset(boot_state,0,sizeof(boot_state)); for(i=0;i<GW_STREAM_COUNT;i++) boot_state[i].stage=GW_DEV_VERIFY_STREAM; gw_health_init(0); }
void fake_sensor_boot(uint8_t s,uint8_t stage,uint16_t error) { boot_state[s].stage=stage; boot_state[s].error=error; }
bool gw_port_sensor_boot(uint8_t s,gw_device_status_t *out) { if(s>=GW_STREAM_COUNT || !out) return false; *out=boot_state[s]; return true; }
void gw_port_drain_diagnostics(void) {}
void fake_complete(unsigned b,int result) { completion[b]=result; pending[b]=false; }
void fake_bus(unsigned b,bool h) { healthy[b]=h; }
gw_irq_key_t gw_port_lock(void) { return 0; }
void gw_port_unlock(gw_irq_key_t k) { (void)k; }
uint64_t gw_port_now_us(void) { return fake_now; }
bool gw_port_init(void) { fake_reset(); return true; }
uint32_t gw_port_boot_id(void) { return 0x12345678u; }
int gw_port_can_send(unsigned b,const gw_frame_t *f) { if(!healthy[b]) return -1; if(pending[b]) return 0; fake_last[b]=*f; ++fake_sent[b]; pending[b]=true; return 1; }
int gw_port_can_tx_poll(unsigned b,uint64_t *time) { int c=completion[b]; completion[b]=0; *time=fake_now; return c; }
bool gw_port_can_cancel(unsigned b) { pending[b]=false; completion[b]=0; return true; }
bool gw_port_can_receive(unsigned b,gw_frame_t *f) { (void)b; (void)f; return false; }
bool gw_port_can_healthy(unsigned b) { return healthy[b]; }
void gw_port_service(void) {}
bool gw_port_sensor_take(uint8_t s,gw_sample_t *out) { (void)s; (void)out; return false; }
int gw_port_sensor_probe(uint8_t s) { (void)s; return 1; }
void gw_port_idle(void) {}
