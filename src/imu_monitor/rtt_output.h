#ifndef GRIPPER_RTT_OUTPUT_H
#define GRIPPER_RTT_OUTPUT_H
#include "imu.h"
#include <stdint.h>
void rtt_output_init(void);
void rtt_output_error(const char *stage, int result);
void rtt_output_sample(uint64_t time_us, const inv_imu_sensor_data_t *sample,
                       uint32_t samples, uint32_t errors);
#endif
