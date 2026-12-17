#include "gw_core.h"
#include "gw_port.h"
#include <string.h>
typedef struct { bool ready; gw_report_t report; } mailbox_t;
static mailbox_t boxes[GW_STREAM_COUNT];
static bool enabled;
static void report_copy(gw_report_t *out,const gw_report_t *in)
{
 out->sample.meta=in->sample.meta;
 out->created_us=in->created_us;out->deadline_us=in->deadline_us;
 out->report_seq=in->report_seq;out->new_sample_count=in->new_sample_count;out->stream=in->stream;
 if(in->stream==GW_IMU)out->sample.value.imu=in->sample.value.imu;
 else if(in->stream==GW_FORCE)memcpy(out->sample.value.force,in->sample.value.force,sizeof(in->sample.value.force));
 else memcpy(out->tactile,in->tactile,sizeof(in->tactile));
}
static void group_dropped(unsigned stream)
{
 if(stream==GW_TACT1_ARRAY) ++gw_stats.tactile_group_dropped[0];
 else if(stream==GW_TACT2_ARRAY) ++gw_stats.tactile_group_dropped[1];
}
void gw_mailbox_init(void) { memset(boxes,0,sizeof(boxes)); enabled=true; }
void gw_mailbox_enable(bool on)
{ gw_irq_key_t k=gw_port_lock(); enabled=on; gw_port_unlock(k); }
void gw_mailbox_clear(void)
{
 unsigned i; gw_irq_key_t k=gw_port_lock();
 for(i=0;i<GW_STREAM_COUNT;i++) {
  if(boxes[i].ready) { ++gw_stats.report_dropped[i]; group_dropped(i); }
  boxes[i].ready=false;
 }
 gw_port_unlock(k);
}
gw_mail_result_t gw_mailbox_publish(const gw_report_t *r)
{
 gw_irq_key_t k; mailbox_t *b; bool replaced;
 if(!r || r->stream>=GW_STREAM_COUNT) return GW_REPORT_DISABLED;
 k=gw_port_lock();
 if(!enabled) { gw_port_unlock(k); return GW_REPORT_DISABLED; }
 b=&boxes[r->stream]; replaced=b->ready;
 report_copy(&b->report,r);
 if(replaced) {
  ++gw_stats.ready_replaced[r->stream]; ++gw_stats.report_dropped[r->stream];
  group_dropped(r->stream);
  b->report.sample.meta.flags|=GW_DROPPED;
 }
 b->ready=true;
 gw_stats.ready_highwater[r->stream]=1; /* A mailbox has one READY slot by contract. */
 gw_port_unlock(k);
 return replaced?GW_REPORT_REPLACED:GW_REPORT_ACCEPTED;
}
bool gw_mailbox_take(uint8_t stream,gw_report_t *out)
{
 gw_irq_key_t k;
 if(stream>=GW_STREAM_COUNT || !out) return false;
 k=gw_port_lock();
 if(!boxes[stream].ready) { gw_port_unlock(k); return false; }
 report_copy(out,&boxes[stream].report);boxes[stream].ready=false;
 gw_port_unlock(k); return true;
}
