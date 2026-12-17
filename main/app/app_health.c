#include "gw_health.h"
#include "gw_port.h"
#include <string.h>
#define PROGRESS_TIMEOUT_US 50000u
#define FEED_INTERVAL_US 10000u
static struct {
 uint64_t last[GW_PROGRESS_COUNT],next_feed;
 uint32_t pulses[GW_PROGRESS_COUNT],fed[GW_PROGRESS_COUNT],fault,feeds;
} health;
static gw_health_metrics_t metrics;
void gw_health_metrics_publish(const gw_health_metrics_t *in)
{
 gw_irq_key_t key; if(!in) return;
 key=gw_port_lock(); metrics=*in; gw_port_unlock(key);
}
bool gw_health_metrics_copy(gw_health_metrics_t *out)
{
 gw_irq_key_t key; bool valid;
 if(!out) return false;
 key=gw_port_lock(); *out=metrics; valid=metrics.valid; gw_port_unlock(key); return valid;
}
void gw_health_init(uint64_t now)
{
 unsigned i; gw_irq_key_t key=gw_port_lock(); memset(&health,0,sizeof(health));
 memset(&metrics,0,sizeof(metrics));
 for(i=0;i<GW_PROGRESS_COUNT;i++) health.last[i]=now;
 health.next_feed=now+FEED_INTERVAL_US; gw_port_unlock(key);
}
void gw_health_progress(uint8_t task,uint64_t now)
{
 gw_irq_key_t key; if(task>=GW_PROGRESS_COUNT) return;
 key=gw_port_lock();
 if(now<health.last[task] || now-health.last[task]>PROGRESS_TIMEOUT_US) health.fault|=1u<<task;
 health.last[task]=now; ++health.pulses[task]; gw_port_unlock(key);
}
bool gw_health_feed_due(uint64_t now)
{
 unsigned i; bool ok=true; gw_irq_key_t key=gw_port_lock();
 for(i=0;i<GW_PROGRESS_COUNT;i++) {
  if(now<health.last[i] || now-health.last[i]>PROGRESS_TIMEOUT_US) health.fault|=1u<<i;
  if(health.pulses[i]==health.fed[i]) ok=false;
 }
 if(health.fault || now<health.next_feed) ok=false;
 if(ok) {
  for(i=0;i<GW_PROGRESS_COUNT;i++) health.fed[i]=health.pulses[i];
  health.next_feed=now+FEED_INTERVAL_US; ++health.feeds;
 }
 gw_port_unlock(key); return ok;
}
uint32_t gw_health_fault_mask(void) { uint32_t v; gw_irq_key_t key=gw_port_lock(); v=health.fault; gw_port_unlock(key); return v; }
uint32_t gw_health_feeds(void) { uint32_t v; gw_irq_key_t key=gw_port_lock(); v=health.feeds; gw_port_unlock(key); return v; }
