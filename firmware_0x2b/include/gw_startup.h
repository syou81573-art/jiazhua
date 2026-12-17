#ifndef GW_STARTUP_H
#define GW_STARTUP_H
#include "gw_types.h"
typedef enum {
 GW_DEV_POWER_WAIT=0, GW_DEV_BUS_INIT=1, GW_DEV_PROBE=2, GW_DEV_CONFIGURE=3,
 GW_DEV_VERIFY_STREAM=4, GW_DEV_READY=5, GW_DEV_FAILED=6, GW_DEV_UNVERIFIED=7
} gw_device_stage_t;
typedef struct {
 uint8_t stage,retries; uint16_t error;
 uint32_t measured_millihz; uint64_t since_us;
} gw_device_status_t;
/* Snapshot consumed by COMM only; BSP supplies hardware stage, app supplies rate verification. */
bool gw_startup_status(uint8_t stream,gw_device_status_t *out);
#endif
