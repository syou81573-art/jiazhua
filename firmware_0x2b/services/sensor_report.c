#include "gw_core.h"
#include "gw_protocol.h"
#include <string.h>
#include <limits.h>
typedef struct{uint64_t epoch,next_us,index,last_rx;uint32_t last_drops,last_errors;uint16_t seq;bool baseline;} clock_t;
static clock_t clocks[GW_STREAM_COUNT];
static const uint8_t outputs[4]={GW_IMU,GW_FORCE,GW_TACT1_ARRAY,GW_TACT2_ARRAY};
void gw_report_init(uint64_t now){memset(clocks,0,sizeof(clocks));for(unsigned i=0;i<GW_STREAM_COUNT;i++){clocks[i].epoch=now+(i>=GW_TACT2_ARRAY?6002u:0u);clocks[i].next_us=clocks[i].epoch;}}
void gw_report_reconfigure(uint64_t now){for(unsigned i=0;i<GW_STREAM_COUNT;i++){clocks[i].epoch=now+(i>=GW_TACT2_ARRAY?6002u:0u);clocks[i].next_us=clocks[i].epoch;clocks[i].index=0;}}
static void source(unsigned stream,uint64_t now,gw_sample_t *s,uint16_t *count){
 clock_t *c=&clocks[stream];uint64_t delta=0;uint8_t flags;
 bool present=gw_store_copy(stream,s);flags=s->meta.flags&(GW_SATURATED|GW_SOURCE_FAULT|GW_TIME_APPROX|GW_DROPPED);
 if(!present){memset(s,0,sizeof(*s));flags|=GW_STALE;c->baseline=false;}
 else{
  if(c->baseline){if(s->meta.valid_rx_count>=c->last_rx)delta=s->meta.valid_rx_count-c->last_rx;if(s->meta.valid_rx_count==c->last_rx)flags|=GW_REPEATED;}
  if(now<s->meta.sample_us||now-s->meta.sample_us>gw_config.stale_us[stream])flags|=GW_STALE;
  if(s->meta.ready&&s->meta.valid_mask&&!(flags&(GW_STALE|GW_SOURCE_FAULT)))flags|=GW_VALID;
  c->last_rx=s->meta.valid_rx_count;c->baseline=true;
 }
 if(c->last_errors!=gw_stats.input_error[stream])flags|=GW_DROPPED;
 c->last_errors=gw_stats.input_error[stream];s->meta.flags=flags;s->meta.cfg_revision=gw_config.revision;
 *count=delta>65535?65535:(uint16_t)delta;
}
static void make_report(unsigned stream,uint64_t now){
 clock_t *c=&clocks[stream];gw_report_t r;memset(&r.sample.meta,0,sizeof(r.sample.meta));r.new_sample_count=0;r.stream=stream;r.created_us=now;r.deadline_us=now+gw_config.residence_us[stream];r.report_seq=c->seq++;
 if(stream<2)source(stream,now,&r.sample,&r.new_sample_count);
 else{
  gw_sample_t s;uint16_t count;uint8_t all=GW_VALID|GW_REPEATED,any=0;
  for(unsigned j=0;j<4;j++){
   source(stream+(j==0?0:j==1?2:j==2?1:3),now,&s,&count);if(s.meta.present)s.meta.flags|=GW_TIME_APPROX;
   gw_put_u32(r.tactile+4*j,(uint32_t)s.meta.sample_us);r.tactile[16+j]=s.meta.flags;
   all&=s.meta.flags;any|=s.meta.flags;
   if(j==0)memcpy(r.tactile+24,s.value.points,231);
   else if(j==1)memcpy(r.tactile+255,s.value.points,156);
   else{memcpy(r.tactile+411+(j-2)*3,s.value.sum.xyz,3);r.tactile[22+j-2]=s.value.sum.status;}
  }
  gw_put_u16(r.tactile+20,(uint16_t)gw_config.revision);
  r.sample.meta.sample_us=now;r.sample.meta.flags=(all&(GW_VALID|GW_REPEATED))|(any&~(GW_VALID|GW_REPEATED));
 }
 if(c->last_drops!=gw_stats.report_dropped[stream])r.sample.meta.flags|=GW_DROPPED;
 c->last_drops=gw_stats.report_dropped[stream];++gw_stats.reports[stream];
 if(r.sample.meta.flags&GW_REPEATED)++gw_stats.report_repeated[stream];
 if(r.sample.meta.flags&GW_STALE)++gw_stats.report_stale[stream];
 if(gw_mailbox_publish(&r)==GW_REPORT_DISABLED){++gw_stats.report_dropped[stream];++gw_stats.report_rejected[stream];if(stream>=2)++gw_stats.tactile_group_dropped[stream==GW_TACT2_ARRAY];}
}
void gw_report_run_due(uint64_t now){
 for(unsigned k=0;k<4;k++){
  unsigned i=outputs[k];clock_t *c=&clocks[i];uint32_t rate=gw_config.rate_millihz[i];
  if(!(gw_config.output_mask&(1u<<k))||!rate||now<c->next_us)continue;
  uint64_t delay=now-c->next_us;if(delay>gw_stats.report_delay_max_us[i])gw_stats.report_delay_max_us[i]=delay>UINT32_MAX?UINT32_MAX:(uint32_t)delay;
  make_report(i,now);uint64_t next=((now-c->epoch+1)*rate+999999999ull)/1000000000ull;if(next<=c->index)next=c->index+1;
  if(next>c->index+1)gw_stats.missed_period[i]+=(uint32_t)(next-c->index-1);
  c->index=next;c->next_us=c->epoch+next*1000000000ull/rate;
 }
}
