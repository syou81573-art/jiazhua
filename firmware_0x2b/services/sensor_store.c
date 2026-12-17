#include "gw_core.h"
#include "gw_port.h"
#include <string.h>
#include <math.h>
static gw_sample_t samples[GW_STREAM_COUNT];
static uint64_t counted[GW_STREAM_COUNT];
static uint32_t last_seq[GW_STREAM_COUNT];
static size_t value_size(unsigned stream)
{
 if(stream==GW_IMU)return sizeof(samples[0].value.imu);
 if(stream==GW_FORCE)return sizeof(samples[0].value.force);
 if(stream&1u)return sizeof(samples[0].value.sum);
 return stream==GW_TACT1_2015_ARRAY||stream==GW_TACT2_2015_ARRAY?156u:231u;
}
void gw_store_init(void) { memset(samples,0,sizeof(samples)); memset(counted,0,sizeof(counted)); memset(last_seq,0,sizeof(last_seq)); }
void gw_store_invalidate(void)
{
 gw_irq_key_t key=gw_port_lock();
 memset(samples,0,sizeof(samples));
 gw_port_unlock(key);
}
bool gw_store_update(uint8_t stream,const gw_sample_t *in)
{
 gw_irq_key_t key; gw_sample_meta_t meta; uint64_t delta;
 unsigned i;
 if(stream>=GW_STREAM_COUNT || !in || !in->meta.present) return false;
 if(stream==GW_FORCE) for(i=0;i<6;i++) {
  if(!isfinite(in->value.force[i])) { gw_app_sensor_error(stream); return false; }
 }
 meta=in->meta;
 key=gw_port_lock();
 /* A DMA batch may contain many real samples. Preserve its cumulative count. */
 if(meta.valid_rx_count==0) {
  meta.valid_rx_count=counted[stream]+1u;
  meta.sample_seq=last_seq[stream]+1u;
 }
 /* Configuration invalidates published data, not already counted input. */
 delta=meta.valid_rx_count>=counted[stream]
       ?meta.valid_rx_count-counted[stream]:meta.valid_rx_count;
 counted[stream]=meta.valid_rx_count; last_seq[stream]=meta.sample_seq;
 meta.cfg_revision=gw_config.revision;
 samples[stream].meta=meta;
 memcpy(&samples[stream].value,&in->value,value_size(stream));
 gw_stats.input_valid[stream]+=(uint32_t)delta;
 gw_port_unlock(key);
 return true;
}
bool gw_store_copy(uint8_t stream,gw_sample_t *out)
{
 gw_irq_key_t key; bool exists;
 if(stream>=GW_STREAM_COUNT || !out) return false;
 key=gw_port_lock(); out->meta=samples[stream].meta;
 memcpy(&out->value,&samples[stream].value,value_size(stream));exists=out->meta.present;
 gw_port_unlock(key); return exists;
}
bool gw_store_meta(uint8_t stream,gw_sample_meta_t *out)
{
 if(stream>=GW_STREAM_COUNT||!out)return false;
 gw_irq_key_t key=gw_port_lock();*out=samples[stream].meta;gw_port_unlock(key);
 return out->present;
}
void gw_store_fault(uint8_t stream,bool fault)
{
 gw_irq_key_t key;
 if(stream>=GW_STREAM_COUNT) return;
 key=gw_port_lock();
 if(fault) { samples[stream].meta.flags|=GW_SOURCE_FAULT; samples[stream].meta.ready=false; }
 else samples[stream].meta.flags&=(uint8_t)~GW_SOURCE_FAULT;
 gw_port_unlock(key);
}
