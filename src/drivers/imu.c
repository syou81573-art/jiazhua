#include "imu.h"
#include "platform.h"
#include <limits.h>
#include <string.h>
static inv_imu_device_t device;

static int read_regs(uint8_t reg, uint8_t *data, uint32_t len)
{
    uint8_t cmd = reg | 0x80;
    int rc;
    if (!len || len > 512) return INV_IMU_ERROR_BAD_ARG;
    platform_imu_select(1);
    platform_delay_us(1);
    rc = platform_spi_write(PLATFORM_IMU_BUS, &cmd, 1);
    if (!rc) rc = platform_spi_read(PLATFORM_IMU_BUS, data, len);
    platform_imu_select(0);
    platform_delay_us(1);
    return rc ? INV_IMU_ERROR_TRANSPORT : 0;
}

static int write_regs(uint8_t reg, const uint8_t *data, uint32_t len)
{
    /* Match the supplied TDK port: separate transaction per written register. */
    for (uint32_t i = 0; i < len; ++i) {
        uint8_t tx[2] = {(reg + i) & 0x7F, data[i]};
        platform_imu_select(1);
        platform_delay_us(1);
        int rc = platform_spi_write(PLATFORM_IMU_BUS, tx, sizeof(tx));
        platform_imu_select(0);
        platform_delay_us(1);
        if (rc) return INV_IMU_ERROR_TRANSPORT;
    }
    return 0;
}

#define CHECK(call) do { int rc_ = (call); if (rc_) return rc_; } while (0)
int imu_init(uint8_t *whoami)
{
    inv_imu_int_state_t interrupts = {0};
    drive_config0_t drive = {0};
    uint8_t cfg[2], power;
    memset(&device, 0, sizeof(device));
    device.transport.read_reg = read_regs;
    device.transport.write_reg = write_regs;
    device.transport.serif_type = UI_SPI4;
    device.transport.sleep_us = platform_delay_us;
    *whoami = 0;
    platform_delay_us(3000);
    CHECK(inv_imu_get_who_am_i(&device, whoami));
    if (*whoami != INV_IMU_WHOAMI) return IMU_ERR_ID;
    CHECK(inv_imu_soft_reset(&device));
    CHECK(inv_imu_read_reg(&device, DRIVE_CONFIG0, 1, (uint8_t *)&drive));
    drive.pads_spi_slew = DRIVE_CONFIG0_PADS_SPI_SLEW_TYP_10NS;
    CHECK(inv_imu_write_reg(&device, DRIVE_CONFIG0, 1, (uint8_t *)&drive));
    platform_delay_us(2);
    interrupts.INV_UI_DRDY = INV_IMU_ENABLE;
    CHECK(inv_imu_set_config_int(&device, INV_IMU_INT1, &interrupts));
    CHECK(inv_imu_set_accel_fsr(&device, ACCEL_CONFIG0_ACCEL_UI_FS_SEL_4_G));
    CHECK(inv_imu_set_gyro_fsr(&device, GYRO_CONFIG0_GYRO_UI_FS_SEL_1000_DPS));
    CHECK(inv_imu_set_accel_frequency(&device, ACCEL_CONFIG0_ACCEL_ODR_800_HZ));
    CHECK(inv_imu_set_gyro_frequency(&device, GYRO_CONFIG0_GYRO_ODR_800_HZ));
    CHECK(inv_imu_set_accel_ln_bw(&device, IPREG_SYS2_REG_131_ACCEL_UI_LPFBW_DIV_4));
    CHECK(inv_imu_set_gyro_ln_bw(&device, IPREG_SYS1_REG_172_GYRO_UI_LPFBW_DIV_4));
    CHECK(inv_imu_set_accel_mode(&device, PWR_MGMT0_ACCEL_MODE_LN));
    platform_delay_us(200);
    CHECK(inv_imu_set_gyro_mode(&device, PWR_MGMT0_GYRO_MODE_LN));
    /* Gyro startup is 70 ms. Discard startup data before publishing. */
    platform_delay_us(GYR_STARTUP_TIME_US + 10000);
    CHECK(inv_imu_read_reg(&device, ACCEL_CONFIG0, 2, cfg));
    CHECK(inv_imu_read_reg(&device, PWR_MGMT0, 1, &power));
    if ((cfg[0] & 0x7F) != 0x36 || cfg[1] != 0x26 || (power & 15) != 15)
        return IMU_ERR_CONFIG;
    CHECK(inv_imu_get_int_status(&device, INV_IMU_INT1, &interrupts));
    return 0;
}

int imu_poll(inv_imu_sensor_data_t *sample)
{
    inv_imu_int_state_t status = {0};
    uint8_t whoami;
    CHECK(inv_imu_get_int_status(&device, INV_IMU_INT1, &status));
    if (!status.INV_UI_DRDY) return 0;
    /* A disconnected SPI bus can read 0xFF, including a false DRDY bit. */
    CHECK(inv_imu_get_who_am_i(&device, &whoami));
    if (whoami != INV_IMU_WHOAMI) return IMU_ERR_ID;
    CHECK(inv_imu_get_register_data(&device, sample));
    for (unsigned i = 0; i < 3; ++i)
        if (sample->accel_data[i] == INT16_MIN || sample->gyro_data[i] == INT16_MIN)
            return IMU_ERR_INVALID_SAMPLE;
    return 1;
}
