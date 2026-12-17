#include "gw_core.h"
#include "../modules/motor/product_profile.h"
#include <string.h>
#include <math.h>
gw_config_t gw_config;
gw_stats_t gw_stats;
static gw_persist_t saved_config;
static const uint8_t sources[4]={GW_IMU,GW_FORCE,GW_TACT1_ARRAY,GW_TACT2_ARRAY};
void gw_config_export(const gw_config_t *c,gw_persist_t *p) {
 memset(p,0,sizeof(*p));p->format=0x2b000001u;
 for(unsigned i=0;i<4;i++)p->rate_millihz[i]=c->rate_millihz[sources[i]];
 p->output_mask=c->output_mask;p->motor_control_mhz=c->motor_control_mhz;p->motor_feedback_mhz=c->motor_feedback_mhz;
 p->node=c->pending_node;p->soft_enabled=c->soft_enabled;memcpy(p->sn,c->pending_sn,16);
 p->soft_min=c->soft_min;p->soft_max=c->soft_max;p->max_speed=c->max_speed;p->zero_offset=c->zero_offset;
}
void gw_config_defaults(uint32_t boot_id) {
 memset(&gw_config,0,sizeof(gw_config));memset(&gw_stats,0,sizeof(gw_stats));
 gw_config.node=gw_config.pending_node=gw_config.motor_node=1;gw_config.revision=1;gw_config.boot_id=boot_id;
 gw_config.output_mask=15;gw_config.motor_control_mhz=gw_config.motor_feedback_mhz=200000;
 gw_config.soft_min=GW_MOTOR_DEFAULT_SOFT_MIN_RAD;gw_config.soft_max=GW_MOTOR_DEFAULT_SOFT_MAX_RAD;gw_config.max_speed=1;
 for(unsigned i=0;i<GW_STREAM_COUNT;i++){gw_config.rate_millihz[i]=i<2?200000:83300;gw_config.stale_us[i]=i<2?20000:60000;gw_config.residence_us[i]=i<2?15000:24000;}
 gw_config_export(&gw_config,&saved_config);
}
void gw_config_apply_persist(const gw_persist_t *p,bool boot) {
 if(p->format!=0x2b000001u||p->node<1||p->node>31||p->output_mask>15||p->soft_enabled>1||p->motor_control_mhz<1000||p->motor_control_mhz>200000||p->motor_feedback_mhz<1000||p->motor_feedback_mhz>p->motor_control_mhz||!isfinite(p->soft_min)||!isfinite(p->soft_max)||p->soft_min>=p->soft_max||!isfinite(p->max_speed)||p->max_speed<=0||!isfinite(p->zero_offset))return;
 for(unsigned i=0;i<4;i++)if(!p->rate_millihz[i]||p->rate_millihz[i]>(i<2?800000u:83300u))return;
 for(unsigned i=0;i<4;i++)gw_config.rate_millihz[sources[i]]=p->rate_millihz[i];
 gw_config.output_mask=p->output_mask;gw_config.motor_control_mhz=p->motor_control_mhz;gw_config.motor_feedback_mhz=p->motor_feedback_mhz;
 gw_config.pending_node=p->node;gw_config.soft_enabled=p->soft_enabled;memcpy(gw_config.pending_sn,p->sn,16);
 gw_config.soft_min=p->soft_min;gw_config.soft_max=p->soft_max;gw_config.max_speed=p->max_speed;gw_config.zero_offset=p->zero_offset;
 if(boot){gw_config.node=gw_config.pending_node;memcpy(gw_config.sn,gw_config.pending_sn,16);saved_config=*p;}
}
void gw_config_committed(const gw_config_t *c,uint64_t now){gw_config=*c;gw_mailbox_clear();gw_report_reconfigure(now);}
void gw_config_saved(const gw_persist_t *p){saved_config=*p;}
uint8_t gw_config_reboot_node(void){return (uint8_t)saved_config.node;}
uint32_t gw_config_status(void){gw_persist_t p;gw_config_export(&gw_config,&p);return(memcmp(&p,&saved_config,sizeof(p))?1u:0u)|(gw_config.pending_node!=gw_config.node?2u:0u)|(memcmp(gw_config.pending_sn,gw_config.sn,16)?4u:0u);}
bool gw_config_sn_valid(const char sn[16]){
 if(sn[0]!='J'||sn[1]!='Z')return false;
 for(unsigned i=2;i<16;i++)if(sn[i]<'0'||sn[i]>'9')return false;
 unsigned yy=(sn[2]-'0')*10+sn[3]-'0',mm=(sn[4]-'0')*10+sn[5]-'0',dd=(sn[6]-'0')*10+sn[7]-'0';
 static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(mm<1||mm>12||dd<1||dd>(unsigned)days[mm-1]+(unsigned)(mm==2&&yy%4==0))return false;
 for(unsigned i=8;i<16;i++)if(sn[i]!='0')return true;
 return false;
}
