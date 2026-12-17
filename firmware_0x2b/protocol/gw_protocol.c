#include "gw_protocol.h"
#include "gw_motor.h"
#include <float.h>
#include <math.h>
#include <string.h>

typedef char gw_float_binary32_required[(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24)?1:-1];

uint16_t gw_get_u16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8)); }
uint32_t gw_get_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
uint64_t gw_get_u64(const uint8_t *p) { return (uint64_t)gw_get_u32(p) | ((uint64_t)gw_get_u32(p+4) << 32); }
float gw_get_f32(const uint8_t *p) { uint32_t bits=gw_get_u32(p); float v; memcpy(&v,&bits,4); return v; }
void gw_put_u16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
void gw_put_u32(uint8_t *p,uint32_t v) { for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8u*i)); }
void gw_put_u64(uint8_t *p,uint64_t v) { gw_put_u32(p,(uint32_t)v); gw_put_u32(p+4,(uint32_t)(v>>32)); }
void gw_put_f32(uint8_t *p,float v) { uint32_t bits; memcpy(&bits,&v,4); gw_put_u32(p,bits); }

/* Nearest epoch, only within an OPEN +/- 2^31 us window. */
bool gw_unwrap_time(uint32_t low,uint64_t now,uint64_t *out) {
    uint32_t d=low-(uint32_t)now;
    if(!out || d==UINT32_C(0x80000000)) return false;
    if(d<UINT32_C(0x80000000)) {
        if(UINT64_MAX-now<(uint64_t)d) return false;
        *out=now+d;
    } else {
        uint64_t back=UINT64_C(0x100000000)-(uint64_t)d;
        if(now<back) return false;
        *out=now-back;
    }
    return true;
}

void gw_encode_header(gw_frame_t *f,uint16_t base,uint8_t node,uint8_t len,
                      uint8_t flags,uint16_t seq,uint32_t time) {
    memset(f,0,sizeof(*f));
    f->id=(uint32_t)base+node; f->len=len; f->fd=true; f->brs=true;
    f->data[0]=GW_VERSION; f->data[1]=flags;
    gw_put_u16(f->data+2,seq); gw_put_u32(f->data+4,time);
}


bool gw_encode_report(const gw_report_t *r,uint8_t node,uint8_t fragment,gw_frame_t *out){
 if(!r||!out||node<1||node>31)return false;
 bool tactile=r->stream==GW_TACT1_ARRAY||r->stream==GW_TACT2_ARRAY;
 if(tactile){
  if(fragment>=8)return false;
  gw_encode_header(out,r->stream==GW_TACT1_ARRAY?GW_BASE_TACT1_ARRAY:GW_BASE_TACT2_ARRAY,node,64,r->sample.meta.flags,r->report_seq,(uint32_t)r->created_us);
  out->data[8]=fragment;out->data[9]=8;unsigned offset=54u*fragment,n=417u-offset;if(n>54)n=54;memcpy(out->data+10,r->tactile+offset,n);return true;
 }
 if(fragment||r->stream>1)return false;
 const gw_sample_t *s=&r->sample;gw_encode_header(out,r->stream==GW_IMU?GW_BASE_IMU:GW_BASE_FORCE,node,48,s->meta.flags,r->report_seq,(uint32_t)s->meta.sample_us);uint8_t *p=out->data;
 if(r->stream==GW_IMU){uint16_t mask=s->meta.valid_mask&127;
  for(unsigned i=0;i<3;i++){gw_put_u32(p+8+i*4,(mask&(1u<<i))?s->value.imu.a[i]:0);gw_put_u32(p+20+i*4,(mask&(1u<<(i+3)))?s->value.imu.g[i]:0);}
  gw_put_u16(p+32,(mask&64)?s->value.imu.temp:0);gw_put_u16(p+34,mask);gw_put_u32(p+36,s->meta.cfg_revision);gw_put_u32(p+40,s->meta.sample_seq);gw_put_u16(p+44,r->new_sample_count);
 }else{
  uint16_t mask=s->meta.valid_mask&63;for(unsigned i=0;i<6;i++){float v=s->value.force[i];if(!isfinite(v)){mask&=~(1u<<i);p[1]|=GW_SOURCE_FAULT;}gw_put_f32(p+8+i*4,(mask&(1u<<i))?v:0);}
  if(!mask)p[1]&=~GW_VALID;
  gw_put_u32(p+32,s->meta.sample_seq);gw_put_u32(p+36,s->meta.cfg_revision);gw_put_u16(p+40,r->new_sample_count);gw_put_u16(p+44,mask);
 }
 return true;
}
static bool zero(const uint8_t *p,size_t n){while(n--)if(*p++)return false;return true;}
int gw_decode_host(const gw_frame_t *f,uint8_t node,uint16_t *base){
 if(!f||!base||node<1||node>31||f->extended||!f->fd||!f->brs||f->id>0x7ff)return GW_BAD_PARAMETER;
 uint16_t b=f->id&~31u;if(f->id!=0&&(f->id&31u)!=node)return GW_BAD_PARAMETER;
 if(f->id==0&&b!=GW_BASE_STOP)return GW_BAD_PARAMETER;
 uint8_t len=0;switch(b){case GW_BASE_IDENTITY_REQ:case GW_BASE_CAPS_REQ:len=8;break;case GW_BASE_STOP:case GW_BASE_TIME_REQ:len=16;break;case GW_BASE_CONFIG_REQ:case GW_BASE_SN_REQ:case GW_BASE_ACTION_REQ:len=32;break;case GW_BASE_POSITION:case GW_BASE_MIT:len=48;break;default:return GW_BAD_PARAMETER;}
 *base=b;if(f->len!=len)return GW_BAD_LENGTH;
 if(b==GW_BASE_IDENTITY_REQ)return zero(f->data,2)&&zero(f->data+4,4)?GW_OK:GW_BAD_PARAMETER;
 if(f->data[0]!=GW_VERSION)return GW_BAD_VERSION;
 if(f->data[1]||!zero(f->data+4,4))return GW_BAD_PARAMETER;
 if(b==GW_BASE_STOP&&!zero(f->data+10,6))return GW_BAD_PARAMETER;
 if((b==GW_BASE_POSITION||b==GW_BASE_MIT)&&(!zero(f->data+8,8)||!zero(f->data+(b==GW_BASE_POSITION?32:36),b==GW_BASE_POSITION?16:12)))return GW_BAD_PARAMETER;
 if(b==GW_BASE_CONFIG_REQ){unsigned op=f->data[10],type=f->data[11];if(op>2||type>3)return GW_BAD_PARAMETER;if(op!=2&&!zero(f->data+24,8))return GW_BAD_PARAMETER;if(op==0&&(!zero(f->data+12,12)))return GW_BAD_PARAMETER;if(type<2&&!zero(f->data+20,4))return GW_BAD_PARAMETER;if(op&&(type==1||type==2)&&(!isfinite(gw_get_f32(f->data+16))||(type==2&&!isfinite(gw_get_f32(f->data+20)))))return GW_BAD_PARAMETER;}
 if(b==GW_BASE_SN_REQ&&(f->data[8]>1||!zero(f->data+9,3)||(f->data[8]==0&&!zero(f->data+12,20))))return GW_BAD_PARAMETER;
 if(b==GW_BASE_ACTION_REQ&&(!zero(f->data+10,2)||!zero(f->data+24,8)))return GW_BAD_PARAMETER;
 return GW_OK;
}
int gw_decode_motor(const gw_frame_t *f,uint8_t node,uint64_t now,gw_motor_command_t *out){(void)f;(void)node;(void)now;(void)out;return GW_UNSUPPORTED;}
