#include "gw_hemm.h"
#include "gw_protocol.h"
#include <math.h>
#include <string.h>

bool gw_hemm_motion_valid(uint16_t function,const uint8_t native[24])
{
 float v[5]; unsigned i;
 if(!native || native[0]!=21u || native[1]>1u || native[22] || native[23]) return false;
 if(function!=GW_HEMM_POSITION && function!=GW_HEMM_MIT) return false;
 for(i=0;i<5;i++) { v[i]=gw_get_f32(native+2u+4u*i); if(!isfinite(v[i])) return false; }
 if(function==GW_HEMM_POSITION)
  return v[1]==0.0f && v[2]>0.0f && v[2]<=9.0f && v[3]>0.0f && v[4]>0.0f;
 return v[0]>=-1000.0f && v[0]<=1000.0f && v[1]>=-9.0f && v[1]<=9.0f
        && v[2]>=0.0f && v[2]<=50.0f && v[3]>=0.0f && v[3]<=5.0f && v[4]>=-3.0f && v[4]<=3.0f;
}

void gw_hemm_request(gw_frame_t *f,uint8_t node,uint16_t function,const uint8_t *native)
{
 memset(f,0,sizeof(*f)); f->id=((uint32_t)function<<8)|node;
 f->extended=true; f->fd=true; f->brs=false;
 f->len=(function==GW_HEMM_POSITION || function==GW_HEMM_MIT)?24u:8u;
 if(native) memcpy(f->data,native,f->len);
}

static bool envelope(const gw_frame_t *f,uint8_t node,uint16_t fn)
{
 return f && f->extended && f->fd && !f->brs && node>0u && node<255u
        && f->id==(((uint32_t)fn+0x100u)<<8|node);
}

/* s points at mode, i.e. Byte1 of status and Byte2 of motion response. */
static bool status_fields(const uint8_t *s,unsigned n,uint64_t time,gw_hemm_status_t *out)
{
 unsigned i;
 if(s[0]>5u) return false;
 if(n>=31u) for(i=15;i<31;i+=4) if(!isfinite(gw_get_f32(s+i))) return false;
 if(n==63u) for(i=31;i<63;i+=4) if(!isfinite(gw_get_f32(s+i))) return false;
 memset(out,0,sizeof(*out)); out->rx_us=time; out->mode=s[0];
 out->alarms=gw_get_u16(s+1); out->position_millirad=(int32_t)gw_get_u32(s+3);
 out->velocity_centirad_s=(int16_t)gw_get_u16(s+7); out->torque_millnm=(int16_t)gw_get_u16(s+9);
 out->temperature_decic=(int16_t)gw_get_u16(s+11); out->rec=s[13]; out->tec=s[14];
 out->has_iq=n>=31u; if(out->has_iq) out->measured_iq=gw_get_f32(s+23);
 out->valid=true; return true;
}

bool gw_hemm_decode_status(const gw_frame_t *f,uint8_t node,gw_hemm_status_t *out)
{
 uint8_t n;
 if(!out || !envelope(f,node,GW_HEMM_STATUS)) return false;
 n=f->data[0];
 if(!((n==15u && f->len==16u)||(n==31u && f->len==32u)||(n==63u && f->len==64u))) return false;
 return status_fields(f->data+1,n,f->time_us,out);
}

bool gw_hemm_decode_motion(const gw_frame_t *f,uint8_t node,uint16_t function,gw_hemm_status_t *out)
{
 if(!out || (function!=GW_HEMM_POSITION && function!=GW_HEMM_MIT) || !envelope(f,node,function)
    || f->len!=48u || f->data[0]!=32u) return false;
 if(!status_fields(f->data+2,31u,f->time_us,out)) return false;
 out->result=f->data[1]; out->from_motion=true; return true;
}
