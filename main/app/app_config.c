#include "gw_core.h"
#include <string.h>
gw_config_t gw_config;
gw_stats_t gw_stats;
void gw_config_defaults(uint32_t boot_id)
{
 unsigned i;
 memset(&gw_config,0,sizeof(gw_config));
 memset(&gw_stats,0,sizeof(gw_stats));
 gw_config.node=1; gw_config.motor_node=1; gw_config.revision=1;
 gw_config.boot_id=boot_id;
 for(i=0;i<GW_STREAM_COUNT;i++) {
  gw_config.rate_millihz[i]=(i<2)?200000u:83300u;
  gw_config.stale_us[i]=(i<2)?10000u:36000u;
  gw_config.residence_us[i]=(i<2)?15000u:24000u;
 }
}
