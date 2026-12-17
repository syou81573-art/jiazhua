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

bool gw_encode_report(const gw_report_t *r,uint8_t node,uint8_t fragment,gw_frame_t *out) {
    static const uint16_t bases[GW_STREAM_COUNT]={GW_BASE_IMU,GW_BASE_FORCE,GW_BASE_TACT1_ARRAY,
                                                 GW_BASE_TACT1_SUM,GW_BASE_TACT2_ARRAY,GW_BASE_TACT2_SUM};
    if(!r || !out || node<1 || node>31 || r->stream>=GW_STREAM_COUNT || (r->sample.meta.flags&0x80u)) return false;
    const gw_sample_t *s=&r->sample;
    bool array=r->stream==GW_TACT1_ARRAY || r->stream==GW_TACT2_ARRAY;
    bool sum=r->stream==GW_TACT1_SUM || r->stream==GW_TACT2_SUM;
    if((array && fragment>=5) || (!array && fragment!=0)) return false;
    gw_encode_header(out,bases[r->stream],node,array?64:(sum?16:48),s->meta.flags,
                     r->report_seq,(uint32_t)s->meta.sample_us);
    out->time_us=s->meta.sample_us;
    uint8_t *p=out->data;
    if(array) {
        uint8_t count=fragment==4?13:16;
        uint16_t first=(uint16_t)fragment*16u;
        p[8]=fragment; p[9]=5; gw_put_u16(p+10,first); p[12]=count; p[13]=0;
        gw_put_u16(p+14,(uint16_t)s->meta.cfg_revision);
        memcpy(p+16,s->value.points+(size_t)first*3,(size_t)count*3);
    } else if(sum) {
        memcpy(p+8,s->value.sum.xyz,3); p[11]=s->value.sum.status;
        gw_put_u16(p+12,(uint16_t)s->meta.cfg_revision);
    } else if(r->stream==GW_IMU) {
        uint16_t mask=s->meta.valid_mask&0x7fu;
        for(unsigned i=0;i<3;i++) {
            gw_put_u32(p+8+4*i,(mask&(1u<<i))?(uint32_t)s->value.imu.a[i]:0);
            gw_put_u32(p+20+4*i,(mask&(1u<<(i+3)))?(uint32_t)s->value.imu.g[i]:0);
        }
        gw_put_u16(p+32,(mask&0x40u)?(uint16_t)s->value.imu.temp:0);
        gw_put_u16(p+34,mask); gw_put_u32(p+36,s->meta.cfg_revision);
        gw_put_u32(p+40,s->meta.sample_seq); gw_put_u16(p+44,r->new_sample_count);
    } else {
        uint16_t mask=s->meta.valid_mask&0x3fu;
        for(unsigned i=0;i<6;i++) {
            float value=s->value.force[i];
            if(!isfinite(value)) { mask=(uint16_t)(mask&~(1u<<i)); out->data[1]|=GW_SOURCE_FAULT; }
            gw_put_f32(p+8+4*i,(mask&(1u<<i))?value:0.0f);
        }
        if(!mask) out->data[1]=(uint8_t)(out->data[1]&~GW_VALID);
        gw_put_u32(p+32,s->meta.sample_seq); gw_put_u32(p+36,s->meta.cfg_revision);
        gw_put_u16(p+40,r->new_sample_count); gw_put_u16(p+44,mask);
    }
    return true;
}

static bool zero(const uint8_t *p,size_t n) { while(n--) if(*p++) return false; return true; }

int gw_decode_host(const gw_frame_t *f,uint8_t node,uint16_t *base) {
    if(!f || !base || node<1 || node>31 || f->extended || !f->fd || !f->brs || f->id>0x7ffu) return GW_BAD_PARAMETER;
    uint16_t b=(uint16_t)(f->id&~31u);
    if(f->id!=0 && (f->id&31u)!=node) return GW_BAD_PARAMETER;
    uint8_t len;
    switch(b) {
    case GW_BASE_STOP: case GW_BASE_TIME_REQ: case GW_BASE_KEEPALIVE: len=16; break;
    case GW_BASE_ARM: case GW_BASE_CONFIG_REQ: len=32; break;
    case GW_BASE_POSITION: case GW_BASE_MIT: len=48; break;
    default: return GW_BAD_PARAMETER;
    }
    if(f->len!=len) return GW_BAD_LENGTH;
    if(f->data[0]!=GW_VERSION) return GW_BAD_VERSION;
    if(f->data[1]) return GW_BAD_PARAMETER;
    /* Zero is an envelope requirement, never a management clock/admission check. */
    if(b!=GW_BASE_POSITION && b!=GW_BASE_MIT && !zero(f->data+4,4)) return GW_BAD_PARAMETER;
    if(b==GW_BASE_STOP && !zero(f->data+10,2)) return GW_BAD_PARAMETER;
    if(b==GW_BASE_ARM && ((f->data[16]!=3 && f->data[16]!=5) || f->data[17]!=0 ||
                         gw_get_u16(f->data+18)!=5000 || !zero(f->data+24,8))) return GW_BAD_PARAMETER;
    if(b==GW_BASE_CONFIG_REQ && (f->data[10]>1 || f->data[11]>3 ||
                                !zero(f->data+24,8))) return GW_BAD_PARAMETER;
    if(b==GW_BASE_CONFIG_REQ && ((f->data[11]!=3 && !zero(f->data+20,4)) ||
        (f->data[11]==2 && !isfinite(gw_get_f32(f->data+16))))) return GW_BAD_PARAMETER;
    if((b==GW_BASE_POSITION || b==GW_BASE_MIT) && !zero(f->data+40,8)) return GW_BAD_PARAMETER;
    *base=b;
    return GW_OK;
}

int gw_decode_motor(const gw_frame_t *f,uint8_t node,uint64_t now,gw_motor_command_t *out) {
    uint16_t b=0;
    if(!out) return GW_BAD_PARAMETER;
    int status=gw_decode_host(f,node,&b);
    if(status!=GW_OK) return status;
    if(b!=GW_BASE_POSITION && b!=GW_BASE_MIT) return GW_BAD_PARAMETER;
    uint16_t function=b==GW_BASE_POSITION?0x110:0x115;
    if(f->data[17]!=1 || !gw_hemm_motion_valid(function,f->data+16)) return GW_BAD_PARAMETER;
    uint64_t execute,deadline;
    if(!gw_unwrap_time(gw_get_u32(f->data+4),now,&execute) ||
       !gw_unwrap_time(gw_get_u32(f->data+12),now,&deadline) || deadline<=execute) return GW_BAD_PARAMETER;
    if(deadline<=now) return GW_EXPIRED;
    memset(out,0,sizeof(*out));
    out->session=gw_get_u32(f->data+8); out->seq=gw_get_u16(f->data+2); out->function=function;
    out->execute_us=execute; out->deadline_us=deadline;
    memcpy(out->native,f->data+16,24);
    return GW_OK;
}
