#ifndef GW_IMU_STARTUP_H
#define GW_IMU_STARTUP_H
#include <stdint.h>

/* Hardware configuration stages. READY means register readback has passed;
 * application startup must still qualify continuous FIFO data and measured ODR. */
typedef enum {
    GW_IMU_INIT_OFF = 0, GW_IMU_INIT_POWER_WAIT, GW_IMU_INIT_PROBE,
    GW_IMU_INIT_SAVE_INTF, GW_IMU_INIT_SAVE_DRIVE, GW_IMU_INIT_RESET,
    GW_IMU_INIT_RESET_WAIT, GW_IMU_INIT_RESTORE_DRIVE, GW_IMU_INIT_RESTORE_INTF,
    GW_IMU_INIT_RESET_VERIFY, GW_IMU_INIT_CONFIG_READ, GW_IMU_INIT_CONFIG_WRITE,
    GW_IMU_INIT_ACCEL_WAIT, GW_IMU_INIT_GYRO_ENABLE, GW_IMU_INIT_GYRO_SETTLE,
    GW_IMU_INIT_FIFO_READ, GW_IMU_INIT_FIFO_WRITE, GW_IMU_INIT_FLUSH_READ,
    GW_IMU_INIT_FLUSH_WRITE, GW_IMU_INIT_FLUSH_WAIT, GW_IMU_INIT_VERIFY,
    GW_IMU_INIT_READY, GW_IMU_INIT_FAILED, GW_IMU_INIT_RETRY_WAIT
} gw_imu_init_stage_t;

enum {
    GW_IMU_INIT_ERR_ID = -100, GW_IMU_INIT_ERR_FLUSH = -102,
    GW_IMU_INIT_ERR_RESET = -103, GW_IMU_INIT_ERR_READBACK = -104,
    GW_IMU_INIT_ERR_TIMEOUT = -105
};
typedef struct {
    uint8_t stage, failed_stage, retries, verify_index;
    int32_t error;
    uint64_t since_us, deadline_us;
    uint32_t register_address;
    uint8_t expected, observed, mask;
} gw_imu_startup_status_t;

void gw_icm45686_init_begin(uint64_t now_us);
/* One bounded register transaction or one timer transition per call. No wait
 * loops or millisecond sleeps. 0=pending, 1=readback passed, <0=terminal fault. */
int gw_icm45686_init_step(uint64_t now_us);
void gw_icm45686_startup_status(gw_imu_startup_status_t *out);

#endif
