#include "gw_nv.h"
#ifdef GW_NV_UNIT_TEST
#include "nv_test_port.h"
#else
#include "gw_port.h"
#include "hpm_romapi.h"
#include "hpm_ppor_drv.h"
#endif
#include <string.h>

/* Last two 4 KiB sectors of the HPM6264 4 MiB package flash.
 * Firmware executes from ILM, including after ROM boot copies the RAM image.
 * Never execute XIP code while this flash has an erase/program in progress. */
#define NV_BASE 0x003fe000u
#define NV_SECTOR 4096u
#define NV_BYTES 256u
#define NV_MAGIC 0x32424743u
#define NV_COMMIT 0xc04d17edu
#define NV_MAX_DATA (NV_BYTES - 20u)
static xpi_nor_config_t nor;
static uint32_t record[64], verify_buf[64];
static uint32_t generation, destination, phase;
static int selected = -1;
static bool initialized;
static uint8_t idle_busy_bit;
static uint64_t operation_deadline;
volatile uint32_t gw_nv_diag[12];

static uint32_t crc32(const void *data, size_t length)
{
    const uint8_t *bytes = data;
    uint32_t crc = ~0u;
    while (length--) {
        crc ^= *bytes++;
        for (unsigned i=0;i<8;i++) crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
    }
    return ~crc;
}
static bool flash_init(void)
{
    if (initialized) return true;
    xpi_nor_config_option_t option = {0};
    option.header.U=0xfcf90002u;
    option.option0.U=0x00000001u;
    option.option1.U=0x00001000u;
    hpm_stat_t status=rom_xpi_nor_auto_config(HPM_XPI0,&nor,&option);
    gw_nv_diag[0]=status;
    if (status != status_success) return false;
    uint32_t total=0,sector=0,page=0;
    if (rom_xpi_nor_get_property(HPM_XPI0,&nor,xpi_nor_property_total_size,&total)!=status_success ||
        rom_xpi_nor_get_property(HPM_XPI0,&nor,xpi_nor_property_sector_size,&sector)!=status_success ||
        rom_xpi_nor_get_property(HPM_XPI0,&nor,xpi_nor_property_page_size,&page)!=status_success) return false;
    gw_nv_diag[1]=total; gw_nv_diag[2]=sector; gw_nv_diag[3]=page;
    if (total!=0x400000u || sector!=NV_SECTOR || page<NV_BYTES) return false;
    /* auto_config has completed initialization before returning success.
     * Capture the idle level instead of guessing whether the ROM's
     * busy_polarity field means active-high or an inversion selector. */
    uint16_t idle_status=0;
    if (nor.device_info.busy_offset>=16u) return false;
    status=rom_xpi_nor_get_status(HPM_XPI0,xpi_xfer_channel_auto,&nor,NV_BASE,&idle_status);
    if (status!=status_success) { gw_nv_diag[0]=status; return false; }
    idle_busy_bit=(uint8_t)((idle_status>>nor.device_info.busy_offset)&1u);
    gw_nv_diag[8]=nor.device_info.busy_offset|((uint32_t)nor.device_info.busy_polarity<<8)|((uint32_t)idle_busy_bit<<16);
    gw_nv_diag[9]=idle_status;
    initialized=true;
    return true;
}
static bool read_slot(unsigned slot,uint32_t *out)
{
    return rom_xpi_nor_read(HPM_XPI0,xpi_xfer_channel_auto,&nor,out,
                           NV_BASE+slot*NV_SECTOR,NV_BYTES)==status_success;
}
static bool valid_record(const uint32_t *data,size_t length)
{
    return data[0]==NV_MAGIC && data[2]==length && data[63]==NV_COMMIT &&
           data[3]==crc32(data+4,length);
}
bool gw_nv_load(void *data,size_t length)
{
    if (!data || !length || length>NV_MAX_DATA || !flash_init()) return false;
    selected=-1; generation=0;
    for (unsigned slot=0;slot<2;slot++) {
        if (read_slot(slot,verify_buf) && valid_record(verify_buf,length) &&
            (selected<0 || (int32_t)(verify_buf[1]-generation)>0)) {
            selected=(int)slot; generation=verify_buf[1];
            memcpy(data,verify_buf+4,length);
        }
    }
    gw_nv_diag[4]=(uint32_t)selected; gw_nv_diag[5]=generation;
    return selected>=0;
}
static int failed(hpm_stat_t status)
{
    gw_nv_diag[0]=status; gw_nv_diag[6]=phase; phase=0;
    return -1;
}
static int ready(void)
{
    uint16_t status=0;
    hpm_stat_t result=rom_xpi_nor_get_status(HPM_XPI0,xpi_xfer_channel_auto,&nor,destination,&status);
    if (result!=status_success) { gw_nv_diag[0]=result; return -1; }
    gw_nv_diag[9]=status;
    bool is_ready=((status>>nor.device_info.busy_offset)&1u)==idle_busy_bit;
    if (is_ready) ++gw_nv_diag[11]; else ++gw_nv_diag[10];
    return is_ready?1:0;
}
int gw_nv_save_poll(const void *data,size_t length)
{
    hpm_stat_t status;
    if (!data || !length || length>NV_MAX_DATA || !flash_init()) return -1;
    if (phase && (record[2]!=length || memcmp(record+4,data,length)!=0)) return -1;
    if (phase && gw_port_now_us()>operation_deadline) return failed(status_timeout);
    switch (phase) {
    case 0:
        /* A previous failed operation may still be busy in the device.
         * Do not submit another erase/program until a later caller retries. */
        destination=NV_BASE+((selected==0)?NV_SECTOR:0u);
        if (ready()!=1) return failed(status_fail);
        memset(record,0xff,sizeof(record));
        record[0]=NV_MAGIC; record[1]=generation+1u; record[2]=(uint32_t)length;
        memcpy(record+4,data,length); record[3]=crc32(data,length);
        operation_deadline=gw_port_now_us()+2000000u;
        status=rom_xpi_nor_erase_sector_nonblocking(HPM_XPI0,xpi_xfer_channel_auto,&nor,destination);
        if (status!=status_success) return failed(status);
        phase=1; break;
    case 1:
    case 3:
    case 5: {
        int result=ready();
        if (result<0) return failed(status_fail);
        if (result>0) ++phase;
        break;
    }
    case 2:
        status=rom_xpi_nor_page_program_nonblocking(HPM_XPI0,xpi_xfer_channel_auto,&nor,record,destination,NV_BYTES);
        if (status!=status_success) return failed(status);
        phase=3; break;
    case 4:
        status=rom_xpi_nor_read(HPM_XPI0,xpi_xfer_channel_auto,&nor,verify_buf,destination,NV_BYTES);
        if (status!=status_success || memcmp(record,verify_buf,NV_BYTES)!=0) return failed(status_fail);
        record[63]=NV_COMMIT;
        status=rom_xpi_nor_page_program_nonblocking(HPM_XPI0,xpi_xfer_channel_auto,&nor,record+63,destination+252u,4);
        if (status!=status_success) return failed(status);
        phase=5; break;
    case 6:
        status=rom_xpi_nor_read(HPM_XPI0,xpi_xfer_channel_auto,&nor,verify_buf,destination,NV_BYTES);
        if (status!=status_success || memcmp(record,verify_buf,NV_BYTES)!=0) return failed(status_fail);
        selected=(destination==NV_BASE)?0:1; generation=record[1];
        gw_nv_diag[0]=status_success;
        gw_nv_diag[4]=(uint32_t)selected; gw_nv_diag[5]=generation; gw_nv_diag[7]++;
        phase=0; gw_nv_diag[6]=0;
        return 1;
    default: return failed(status_fail);
    }
    gw_nv_diag[6]=phase;
    return 0;
}
bool gw_board_reboot(void)
{
#ifdef GW_NV_UNIT_TEST
    return false;
#else
    ppor_sw_reset(HPM_PPOR,1000);
    for (;;) __asm volatile("wfi");
#endif
}
