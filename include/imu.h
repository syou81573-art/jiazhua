#ifndef JIAZHUA_IMU_H
#define JIAZHUA_IMU_H
#include "inv_imu_driver.h"
#define IMU_ERR_ID (-100)
#define IMU_ERR_CONFIG (-101)
#define IMU_ERR_INVALID_SAMPLE (-102)
int imu_init(uint8_t *whoami);
/* 1 = new valid sample, 0 = not ready, negative = communication/data error. */
int imu_poll(inv_imu_sensor_data_t *sample);
#endif
