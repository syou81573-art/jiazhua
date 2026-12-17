#ifndef NV_TEST_PORT_H
#define NV_TEST_PORT_H
#include <stdint.h>
#include <stdbool.h>
typedef int hpm_stat_t;
enum { status_success=0,status_fail=1,status_timeout=2 };
enum { xpi_nor_property_total_size,xpi_nor_property_sector_size,xpi_nor_property_page_size };
#define HPM_XPI0 ((void *)0)
#define xpi_xfer_channel_auto 0
typedef struct { struct { uint32_t U; } header,option0,option1; } xpi_nor_config_option_t;
typedef struct { struct { uint8_t busy_offset,busy_polarity; } device_info; } xpi_nor_config_t;
uint64_t gw_port_now_us(void);
hpm_stat_t rom_xpi_nor_auto_config(void *,xpi_nor_config_t *,xpi_nor_config_option_t *);
hpm_stat_t rom_xpi_nor_get_property(void *,xpi_nor_config_t *,int,uint32_t *);
hpm_stat_t rom_xpi_nor_read(void *,int,xpi_nor_config_t *,uint32_t *,uint32_t,uint32_t);
hpm_stat_t rom_xpi_nor_get_status(void *,int,xpi_nor_config_t *,uint32_t,uint16_t *);
hpm_stat_t rom_xpi_nor_erase_sector_nonblocking(void *,int,xpi_nor_config_t *,uint32_t);
hpm_stat_t rom_xpi_nor_page_program_nonblocking(void *,int,xpi_nor_config_t *,const uint32_t *,uint32_t,uint32_t);
#endif
