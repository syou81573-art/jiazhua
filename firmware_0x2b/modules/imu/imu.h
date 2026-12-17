#ifndef GW_MODULE_IMU_H
#define GW_MODULE_IMU_H
#include "gw_imu_startup.h"
void gw_imu_init(uint64_t now_us);
void gw_imu_service(uint64_t now_us);
void gw_imu_status(gw_imu_startup_status_t *out);
#endif
