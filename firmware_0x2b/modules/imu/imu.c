#include "imu.h"
#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
void gw_imu_init(uint64_t now_us) { gw_icm45686_init_begin(now_us); }
void gw_imu_service(uint64_t now_us)
{
    int result = gw_icm45686_init_step(now_us);
    gw_board_diag.imu_init_result = result == 1 ? 0 : result == 0 ? 1 : result;
    if (result == 1) gw_icm45686_service();
}
void gw_imu_status(gw_imu_startup_status_t *out) { gw_icm45686_startup_status(out); }
