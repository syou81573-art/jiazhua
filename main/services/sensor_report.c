#include "gw_core.h"
#include <string.h>
#include <limits.h>
typedef struct {
 uint64_t epoch, next_us, index, last_rx;
 uint32_t last_cfg, last_errors, last_drops;
 uint16_t seq; bool baseline;
} report_clock_t;
static report_clock_t clocks[GW_STREAM_COUNT];
void gw_report_init(uint64_t now)
{
 unsigned i; memset(clocks,0,sizeof(clocks));
 for(i=0;i<GW_STREAM_COUNT;i++) {
  clocks[i].epoch=now+((i>=GW_TACT2_ARRAY)?6002u:0u);
  clocks[i].next_us=clocks[i].epoch;
 }
}
static void make_report(unsigned stream,uint64_t now)
{
 report_clock_t *c=&clocks[stream]; gw_report_t r; uint64_t delta=0;
 bool present; uint8_t flags;
 memset(&r,0,sizeof(r));
 present=gw_store_copy((uint8_t)stream,&r.sample);
 r.stream=(uint8_t)stream; r.created_us=now;
 r.deadline_us=now+gw_config.residence_us[stream]; r.report_seq=c->seq++;
 flags=r.sample.meta.flags&(GW_SATURATED|GW_SOURCE_FAULT|GW_TIME_APPROX|GW_DROPPED);
 if(!present) {
  memset(&r.sample,0,sizeof(r.sample)); flags|=GW_STALE;
  r.sample.meta.cfg_revision=gw_config.revision;
  if(gw_fault_mask()&(1u<<stream)) flags|=GW_SOURCE_FAULT;
  c->baseline=false;
 } else {
  if(c->baseline && c->last_cfg==r.sample.meta.cfg_revision) {
   if(r.sample.meta.valid_rx_count>=c->last_rx) delta=r.sample.meta.valid_rx_count-c->last_rx;
   if(r.sample.meta.valid_rx_count==c->last_rx) flags|=GW_REPEATED;
  }
  if(now<r.sample.meta.sample_us || now-r.sample.meta.sample_us>gw_config.stale_us[stream]) flags|=GW_STALE;
  if(r.sample.meta.ready && (gw_ready_mask()&(1u<<stream)) && !(flags&(GW_STALE|GW_SOURCE_FAULT)) && r.sample.meta.valid_mask) flags|=GW_VALID;
  c->last_rx=r.sample.meta.valid_rx_count; c->last_cfg=r.sample.meta.cfg_revision; c->baseline=true;
 }
 if(c->last_errors!=gw_stats.input_error[stream] || c->last_drops!=gw_stats.report_dropped[stream]) flags|=GW_DROPPED;
 c->last_errors=gw_stats.input_error[stream]; c->last_drops=gw_stats.report_dropped[stream];
 r.new_sample_count=(uint16_t)(delta>65535u?65535u:delta);
 r.sample.meta.flags=flags; ++gw_stats.reports[stream];
 if(flags&GW_REPEATED) ++gw_stats.report_repeated[stream];
 if(flags&GW_STALE) ++gw_stats.report_stale[stream];
 if(gw_mailbox_publish(&r)==GW_REPORT_DISABLED) {
  ++gw_stats.report_dropped[stream]; ++gw_stats.report_rejected[stream];
  if(stream==GW_TACT1_ARRAY || stream==GW_TACT2_ARRAY) ++gw_stats.tactile_group_dropped[stream==GW_TACT2_ARRAY];
 }
}
void gw_report_run_due(uint64_t now)
{
 unsigned i;
 for(i=0;i<GW_STREAM_COUNT;i++) {
  report_clock_t *c=&clocks[i]; uint64_t next_index, elapsed;
  uint32_t rate=gw_config.rate_millihz[i];
  if(!rate || now<c->next_us) continue;
  {
   uint64_t delay=now-c->next_us;
   uint32_t bounded=(uint32_t)(delay>UINT32_MAX?UINT32_MAX:delay);
   if(bounded>gw_stats.report_delay_max_us[i]) gw_stats.report_delay_max_us[i]=bounded;
  }
  make_report(i,now);
  elapsed=now-c->epoch;
  /* Rational absolute schedule: 83.3 Hz remains 83.3, not rounded to 12 ms. */
  next_index=((elapsed+1u)*(uint64_t)rate+999999999u)/1000000000u;
  if(next_index<=c->index) next_index=c->index+1u;
  if(next_index>c->index+1u) gw_stats.missed_period[i]+=(uint32_t)(next_index-c->index-1u);
  c->index=next_index; c->next_us=c->epoch+(next_index*1000000000u)/rate;
 }
}
