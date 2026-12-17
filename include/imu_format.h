#ifndef GRIPPER_IMU_FORMAT_H
#define GRIPPER_IMU_FORMAT_H
#include <stddef.h>
#include <stdint.h>

/* raw = accel XYZ, gyro XYZ, temperature; configured for +/-4g and +/-1000dps. */
int format_imu_text(char *out, size_t capacity, uint32_t sequence,
                    uint64_t time_us, const int16_t raw[7]);
#endif
