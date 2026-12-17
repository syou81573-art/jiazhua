#define GW_NV_UNIT_TEST 1
#include "../config/nv_store.c"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"NV line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t flash_bytes[8192],pending_data[256],idle_level;
static uint32_t pending_address,pending_length;
static unsigned busy_count,pending_op,erase_calls,program_calls;
static uint64_t time_us;
static bool corrupt_program,fail_erase;
uint64_t gw_port_now_us(void){return time_us;}
static void finish_pending(void)
{
 unsigned off=pending_address-NV_BASE;
 if(pending_op==1)memset(flash_bytes+off,0xff,NV_SECTOR);
 if(pending_op==2){for(unsigned i=0;i<pending_length;i++)flash_bytes[off+i]&=pending_data[i];if(corrupt_program){flash_bytes[off+16]^=1;corrupt_program=false;}}
 pending_op=0;
}
hpm_stat_t rom_xpi_nor_auto_config(void *b,xpi_nor_config_t *c,xpi_nor_config_option_t *o)
{(void)b;CHECK(o->header.U==0xfcf90002u&&o->option1.U==0x1000u);c->device_info.busy_offset=0;c->device_info.busy_polarity=0;return 0;}
hpm_stat_t rom_xpi_nor_get_property(void *b,xpi_nor_config_t *c,int p,uint32_t *v)
{(void)b;(void)c;*v=p==xpi_nor_property_total_size?0x400000u:p==xpi_nor_property_sector_size?4096u:256u;return 0;}
hpm_stat_t rom_xpi_nor_read(void *b,int ch,xpi_nor_config_t *c,uint32_t *v,uint32_t a,uint32_t n)
{(void)b;(void)ch;(void)c;CHECK(!busy_count);CHECK(a>=NV_BASE&&a+n<=NV_BASE+8192u);memcpy(v,flash_bytes+a-NV_BASE,n);return 0;}
hpm_stat_t rom_xpi_nor_get_status(void *b,int ch,xpi_nor_config_t *c,uint32_t a,uint16_t *v)
{(void)b;(void)ch;(void)c;(void)a;*v=idle_level;if(busy_count){--busy_count;*v=(uint16_t)!idle_level;if(!busy_count)finish_pending();}return 0;}
hpm_stat_t rom_xpi_nor_erase_sector_nonblocking(void *b,int ch,xpi_nor_config_t *c,uint32_t a)
{(void)b;(void)ch;(void)c;CHECK(!busy_count);erase_calls++;if(fail_erase){fail_erase=false;return status_fail;}pending_op=1;pending_address=a;busy_count=2;return 0;}
hpm_stat_t rom_xpi_nor_page_program_nonblocking(void *b,int ch,xpi_nor_config_t *c,const uint32_t *v,uint32_t a,uint32_t n)
{(void)b;(void)ch;(void)c;CHECK(!busy_count);CHECK(n<=256u&&(a&255u)+n<=256u);program_calls++;pending_op=2;pending_address=a;pending_length=n;memcpy(pending_data,v,n);busy_count=2;return 0;}
static void restart(void)
{initialized=false;selected=-1;generation=phase=0;operation_deadline=0;busy_count=pending_op=0;memset(&nor,0,sizeof(nor));}
static int save(const void *p,size_t length)
{int result=0;unsigned count=0;do{time_us+=1000;result=gw_nv_save_poll(p,length);CHECK(++count<100);}while(!result);return result;}
static void suite(uint8_t level)
{
 uint32_t a[4]={1,2,3,4},b[4]={5,6,7,8},got[4]={0};uint8_t old[4096];
 idle_level=level;time_us=1000;erase_calls=program_calls=0;memset(flash_bytes,0xff,sizeof(flash_bytes));restart();
 CHECK(!gw_nv_load(got,sizeof(got)));
 CHECK(save(a,sizeof(a))==1);CHECK(erase_calls==1&&program_calls==2);CHECK(gw_nv_diag[10]>=6u);
 memcpy(old,flash_bytes,4096);restart();CHECK(gw_nv_load(got,sizeof(got)));CHECK(!memcmp(got,a,sizeof(a)));
 /* The inactive sector may be erased/programmed; selected data never changes. */
 CHECK(gw_nv_save_poll(b,sizeof(b))==0);CHECK(phase==1);
 while(phase!=4){time_us+=1000;CHECK(gw_nv_save_poll(b,sizeof(b))==0);}
 CHECK(!memcmp(old,flash_bytes,4096));restart();
 CHECK(gw_nv_load(got,sizeof(got)));CHECK(!memcmp(got,a,sizeof(a)));
 fail_erase=true;CHECK(save(b,sizeof(b))==-1);CHECK(!memcmp(old,flash_bytes,4096));
 corrupt_program=true;CHECK(save(b,sizeof(b))==-1);restart();
 CHECK(gw_nv_load(got,sizeof(got)));CHECK(!memcmp(got,a,sizeof(a)));
 CHECK(save(b,sizeof(b))==1);CHECK(!memcmp(old,flash_bytes,4096));restart();
 CHECK(gw_nv_load(got,sizeof(got)));CHECK(!memcmp(got,b,sizeof(b)));
 CHECK(generation==2u);
}
int main(void){suite(0);suite(1);puts("NV 0x2B: idle polarities, async busy, power loss and inactive-slot failures passed");return 0;}
