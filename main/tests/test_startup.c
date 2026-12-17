#include "gw_core.h"
#include "gw_startup.h"
#include "gw_health.h"
#include "fake_port.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { printf("startup FAILED line %d: %s\n",__LINE__,#x); return 1; } } while(0)
static void input(uint8_t stream,uint64_t now,uint64_t count)
{
 gw_sample_t s; memset(&s,0,sizeof(s)); s.meta.present=s.meta.ready=true;
 s.meta.sample_us=now; s.meta.valid_rx_count=count; s.meta.sample_seq=(uint32_t)count; s.meta.valid_mask=0x3f;
 gw_store_update(stream,&s);
}
int gw_test_startup(void)
{
 unsigned i; gw_device_status_t status; gw_report_t report;
 fake_reset(); gw_app_init(123,0);
 for(i=0;i<GW_STREAM_COUNT;i++) input((uint8_t)i,0,1);
 gw_startup_step(0); CHECK((gw_ready_mask()&0x3f)==0);
 for(i=0;i<GW_STREAM_COUNT;i++) input((uint8_t)i,250000,i==GW_IMU?1601:i==GW_FORCE?251:22);
 gw_startup_step(250000); CHECK((gw_ready_mask()&0x3f)==0x3f);
 CHECK(!gw_control_ready(250000)); /* no motor stopped-status verification */
 CHECK(gw_startup_status(GW_IMU,&status)); CHECK(status.stage==GW_DEV_READY && status.measured_millihz==6400000);
 CHECK(gw_startup_status(GW_FORCE,&status)); CHECK(status.measured_millihz==1000000);
 gw_report_run_due(250000); CHECK(gw_mailbox_take(GW_IMU,&report)); CHECK(report.sample.meta.flags&GW_VALID);
 gw_startup_step(261000); CHECK(!(gw_ready_mask()&3));
 CHECK(gw_startup_status(GW_IMU,&status)); CHECK(status.stage==GW_DEV_FAILED);
 CHECK(gw_ready_mask()&(1u<<GW_TACT1_ARRAY)); /* tactile has longer freshness */
 /* Restored fresh input requires another full observation window. */
 input(GW_IMU,262000,1678); gw_startup_step(262000); CHECK(!(gw_ready_mask()&1));
 input(GW_IMU,512000,3278); gw_startup_step(512000); CHECK(gw_ready_mask()&1);
 /* Errors reset verification even if a newer record has cleared source-fault. */
 gw_app_sensor_error(GW_IMU); input(GW_IMU,513000,3284); gw_startup_step(513000); CHECK(!(gw_ready_mask()&1));
 input(GW_IMU,763000,4884); gw_startup_step(763000); CHECK(gw_ready_mask()&1);
 /* Source counter reset cannot masquerade as a huge valid rate. */
 input(GW_IMU,764000,1); gw_startup_step(764000); CHECK(!(gw_ready_mask()&1));
 input(GW_IMU,1014000,1601); gw_startup_step(1014000); CHECK(gw_ready_mask()&1);
 /* A new count with an old timestamp invalidates readiness immediately. */
 input(GW_IMU,1014000,1602); gw_startup_step(1015000); CHECK(!(gw_ready_mask()&1));
 CHECK(gw_startup_status(GW_IMU,&status)); CHECK(status.error==0x102);
 /* Profiles are not validated by receiving plausible bytes alone. */
 fake_sensor_boot(GW_IMU,GW_DEV_UNVERIFIED,77); gw_startup_step(1016000);
 CHECK(gw_startup_status(GW_IMU,&status)); CHECK(status.stage==GW_DEV_UNVERIFIED && status.error==77);
 CHECK(gw_fault_mask()&1);
 fake_reset(); gw_app_init(123,0); input(GW_IMU,0,1); input(GW_FORCE,0,1); gw_startup_step(0);
 input(GW_IMU,250000,801); input(GW_FORCE,250000,501); gw_startup_step(250000);
 CHECK(!(gw_ready_mask()&3)); CHECK((gw_fault_mask()&3)==3);
 CHECK(gw_startup_status(GW_IMU,&status)); CHECK(status.measured_millihz==3200000 && status.error==0x100);
 CHECK(gw_startup_status(GW_FORCE,&status)); CHECK(status.measured_millihz==2000000);
 /* A successful device register init without a stream reaches a finite failure. */
 fake_reset(); gw_app_init(123,0); gw_startup_step(5000001);
 CHECK(gw_startup_status(GW_FORCE,&status)); CHECK(status.stage==GW_DEV_FAILED && status.error==0x103);
 CHECK(!gw_startup_status(GW_STREAM_COUNT,&status)); CHECK(!gw_startup_status(0,0));
 puts("startup tests PASS"); return 0;
}
