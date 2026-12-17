#include "gw_health.h"
#include "gw_port.h"
#include <string.h>
static gw_health_metrics_t metrics;
void gw_health_metrics_publish(const gw_health_metrics_t *in)
{
 if(!in) return;
 gw_irq_key_t key=gw_port_lock(); metrics=*in; gw_port_unlock(key);
}
bool gw_health_metrics_copy(gw_health_metrics_t *out)
{
 if(!out) return false;
 gw_irq_key_t key=gw_port_lock(); *out=metrics; gw_port_unlock(key);
 return out->valid;
}
void gw_health_init(uint64_t now)
{
 (void)now; memset(&metrics,0,sizeof(metrics));
}
