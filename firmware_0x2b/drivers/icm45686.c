#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
#include "gw_board_config.h"
#include "gw_port.h"
#include "gw_imu_startup.h"
#include "inv_imu_driver.h"
#include <limits.h>
#include <string.h>

static inv_imu_device_t imu;
static bool initialized, time_valid;
static bool flush_needed, flush_pending;
static uint64_t flush_deadline;
static uint16_t last_sensor_time;
static uint64_t source_us;
static gw_sample_t latest;
static gw_imu_startup_status_t startup;
static uint64_t startup_deadline, attempt_deadline, wait_until;
static uint8_t saved_intf, saved_drive, write_value, powered_accel;
static unsigned config_index;

typedef struct { uint32_t reg; uint8_t mask, value; } register_setting_t;
/* Reserved bits are preserved. Each entry uses separate read/write visits.
 * Register positions follow the bundled TDK ICM-45686 map. */
static const register_setting_t sensor_settings[] = {
    {DRIVE_CONFIG0, 0x0e, DRIVE_CONFIG0_PADS_SPI_SLEW_TYP_10NS << 1},
    {SREG_CTRL, 0x02, SREG_CTRL_SREG_DATA_LITTLE_ENDIAN << 1},
    {ACCEL_CONFIG0, 0x7f, (ACCEL_CONFIG0_ACCEL_UI_FS_SEL_4_G << 4) | ACCEL_CONFIG0_ACCEL_ODR_6400_HZ},
    {GYRO_CONFIG0, 0xff, (GYRO_CONFIG0_GYRO_UI_FS_SEL_1000_DPS << 4) | GYRO_CONFIG0_GYRO_ODR_6400_HZ},
    {IPREG_SYS2_REG_131, 0x07, IPREG_SYS2_REG_131_ACCEL_UI_LPFBW_NO_FILTER},
    {IPREG_SYS1_REG_172, 0x07, IPREG_SYS1_REG_172_GYRO_UI_LPFBW_NO_FILTER},
    {TMST_WOM_CONFIG, 0x60, 0}, /* 1 us timestamp, absolute counter */
    {ODR_DECIMATE_CONFIG, 0xff, 0}, /* Every accel + gyro sample enters FIFO. */
    {DMP_EXT_SEN_ODR_CFG, 0x40, 0},
    {FSYNC_CONFIG0, 0x0f, 0}, /* FIFO field contains timestamp, not FSYNC. */
    {PWR_MGMT0, 0x0f, PWR_MGMT0_ACCEL_MODE_LN}
};
static const register_setting_t fifo_settings[] = {
    {FIFO_CONFIG3, 0x3f, 0}, /* Disable interface before reconfiguration. */
    {FIFO_CONFIG0, 0xff, FIFO_CONFIG0_FIFO_DEPTH_MAX}, /* Bypass. */
    {FIFO_CONFIG1_0, 0xff, 8}, {FIFO_CONFIG1_1, 0xff, 0},
    {FIFO_CONFIG2, 0x88, 0x08}, /* Watermark >= 8 records; no flush yet. */
    {FIFO_CONFIG3, 0x3f, 0x06}, /* Accel + gyro, no hires or external packets. */
    {FIFO_CONFIG4, 0x3f, 0x02}, /* Timestamp on; compression disabled. */
    {SMC_CONTROL_0, 0x0f, 0x01}, /* Timestamp on; temperature on. */
    {FIFO_CONFIG0, 0xff, (FIFO_CONFIG0_FIFO_MODE_STREAM << 6) | FIFO_CONFIG0_FIFO_DEPTH_MAX},
    {FIFO_CONFIG3, 0x3f, 0x07},
    {INT1_CONFIG0, 0xff, 0x03}, {INT1_CONFIG1, 0x7f, 0}
};
static const register_setting_t verify_settings[] = {
    {WHO_AM_I, 0xff, INV_IMU_WHOAMI},
    {DRIVE_CONFIG0, 0x0e, DRIVE_CONFIG0_PADS_SPI_SLEW_TYP_10NS << 1},
    {SREG_CTRL, 0x02, SREG_CTRL_SREG_DATA_LITTLE_ENDIAN << 1},
    {ACCEL_CONFIG0, 0x7f, (ACCEL_CONFIG0_ACCEL_UI_FS_SEL_4_G << 4) | ACCEL_CONFIG0_ACCEL_ODR_6400_HZ},
    {GYRO_CONFIG0, 0xff, (GYRO_CONFIG0_GYRO_UI_FS_SEL_1000_DPS << 4) | GYRO_CONFIG0_GYRO_ODR_6400_HZ},
    {PWR_MGMT0, 0x0f, (PWR_MGMT0_GYRO_MODE_LN << 2) | PWR_MGMT0_ACCEL_MODE_LN},
    {IPREG_SYS2_REG_131, 0x07, IPREG_SYS2_REG_131_ACCEL_UI_LPFBW_NO_FILTER},
    {IPREG_SYS1_REG_172, 0x07, IPREG_SYS1_REG_172_GYRO_UI_LPFBW_NO_FILTER},
    {TMST_WOM_CONFIG, 0x60, 0}, {ODR_DECIMATE_CONFIG, 0xff, 0},
    {DMP_EXT_SEN_ODR_CFG, 0x40, 0}, {FSYNC_CONFIG0, 0x0f, 0},
    {FIFO_CONFIG0, 0xff, (FIFO_CONFIG0_FIFO_MODE_STREAM << 6) | FIFO_CONFIG0_FIFO_DEPTH_MAX},
    {FIFO_CONFIG1_0, 0xff, 8}, {FIFO_CONFIG1_1, 0xff, 0},
    {FIFO_CONFIG2, 0x88, 0x08}, {FIFO_CONFIG3, 0x3f, 0x07},
    {FIFO_CONFIG4, 0x3f, 0x02}, {SMC_CONTROL_0, 0x0f, 0x01},
    {INT1_CONFIG0, 0xff, 0x03}, {INT1_CONFIG1, 0x7f, 0}
};
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

static int read_regs(uint8_t reg, uint8_t *data, uint32_t length)
{
    uint8_t command = reg | 0x80u;
    if (!length || length > 512u) return INV_IMU_ERROR_BAD_ARG;
    gw_board_imu_select(true);
    gw_board_delay_us(1);
    int rc = gw_board_spi_write(3, &command, 1);
    if (!rc) rc = gw_board_spi_read(3, data, length);
    gw_board_imu_select(false);
    gw_board_delay_us(1);
    return rc ? INV_IMU_ERROR_TRANSPORT : 0;
}
static int write_regs(uint8_t reg, const uint8_t *data, uint32_t length)
{
    uint8_t tx[512];
    if (!length || length >= sizeof(tx)) return INV_IMU_ERROR_BAD_ARG;
    /* The vendor indirect transport writes address-high, address-low and
     * first data together. Preserve that burst under one CS assertion. */
    tx[0] = reg & 0x7fu;
    memcpy(tx + 1, data, length);
    gw_board_imu_select(true);
    gw_board_delay_us(1);
    int rc = gw_board_spi_write(3, tx, length + 1u);
    gw_board_imu_select(false);
    gw_board_delay_us(1);
    return rc ? INV_IMU_ERROR_TRANSPORT : 0;
}
static void set_stage(gw_imu_init_stage_t stage, uint64_t now, uint64_t deadline)
{
    startup.stage = (uint8_t)stage;
    startup.since_us = now;
    startup.deadline_us = deadline;
    gw_board_diag.imu_init_stage = startup.stage;
    gw_board_diag.imu_failed_stage = startup.failed_stage;
    gw_board_diag.imu_register = startup.register_address;
    gw_board_diag.imu_observed = startup.observed;
    gw_board_diag.imu_expected = startup.expected;
    gw_board_diag.imu_mask = startup.mask;
    gw_board_diag.imu_retries = startup.retries;
    gw_board_diag.imu_verify_index = startup.verify_index;
}

static uint64_t after_io(uint64_t requested_now)
{
    uint64_t completed = gw_port_now_us();
    return completed > requested_now ? completed : requested_now;
}

static int init_failed(int error, uint64_t now)
{
    initialized = false;
    startup.failed_stage = startup.stage;
    startup.error = error;
    gw_board_diag.imu_init_result = error;
    if (startup.retries < 2u && now < startup_deadline) {
        ++startup.retries;
        wait_until = now + 10000u;
        set_stage(GW_IMU_INIT_RETRY_WAIT, now, wait_until);
        return 0;
    }
    set_stage(GW_IMU_INIT_FAILED, now, startup_deadline);
    return error;
}

void gw_icm45686_init_begin(uint64_t now)
{
    initialized = time_valid = false;
    flush_needed = flush_pending = false;
    memset(&imu, 0, sizeof(imu));
    memset(&latest, 0, sizeof(latest));
    memset(&startup, 0, sizeof(startup));
    imu.transport.read_reg = read_regs;
    imu.transport.write_reg = write_regs;
    imu.transport.serif_type = UI_SPI4;
    imu.transport.sleep_us = gw_board_delay_us;
    gw_board_diag.imu_init_result = 1; /* Pending, never success before verification. */
    config_index = 0;
    startup_deadline = now + 4500000u;
    attempt_deadline = now + 1400000u;
    wait_until = now + 3000u;
    set_stage(GW_IMU_INIT_POWER_WAIT, now, wait_until);
}

int gw_icm45686_init(void)
{
    gw_icm45686_init_begin(gw_port_now_us());
    return 1; /* Legacy entry starts work; caller must use init_step(). */
}

void gw_icm45686_startup_status(gw_imu_startup_status_t *out)
{
    if (out) *out = startup;
}

static int config_step(const register_setting_t *settings, unsigned count,
                       gw_imu_init_stage_t read_stage, gw_imu_init_stage_t write_stage,
                       uint64_t now)
{
    const register_setting_t *s = &settings[config_index];
    int rc;
    startup.register_address = s->reg;
    startup.mask = s->mask; startup.expected = s->value;
    if (startup.stage == read_stage) {
        rc = inv_imu_read_reg(&imu, s->reg, 1, &write_value);
        if (rc) return init_failed(rc, now);
        startup.observed = write_value;
        write_value = (uint8_t)((write_value & (uint8_t)~s->mask) | s->value);
        set_stage(write_stage, now, attempt_deadline);
    } else {
        rc = inv_imu_write_reg(&imu, s->reg, 1, &write_value);
        if (rc) return init_failed(rc, now);
        if (s->reg == PWR_MGMT0) powered_accel = write_value;
        if (++config_index == count) return 1;
        set_stage(read_stage, now, attempt_deadline);
    }
    return 0;
}

int gw_icm45686_init_step(uint64_t now)
{
    uint8_t value = 0;
    int rc = 0;
    if (startup.stage == GW_IMU_INIT_READY) return 1;
    if (startup.stage == GW_IMU_INIT_FAILED) return startup.error;
    if (startup.stage == GW_IMU_INIT_OFF) return 0;
    if (now >= startup_deadline) {
        return init_failed(GW_IMU_INIT_ERR_TIMEOUT, now);
    }
    if (startup.stage != GW_IMU_INIT_RETRY_WAIT && now >= attempt_deadline)
        return init_failed(GW_IMU_INIT_ERR_TIMEOUT, now);

    switch ((gw_imu_init_stage_t)startup.stage) {
    case GW_IMU_INIT_POWER_WAIT:
        if (now >= wait_until) set_stage(GW_IMU_INIT_PROBE, now, attempt_deadline);
        break;
    case GW_IMU_INIT_RETRY_WAIT:
        if (now >= wait_until) {
            config_index = 0;
            attempt_deadline = now + 1400000u;
            set_stage(GW_IMU_INIT_PROBE, now, attempt_deadline);
        }
        break;
    case GW_IMU_INIT_PROBE:
        startup.register_address = WHO_AM_I;
        rc = inv_imu_get_who_am_i(&imu, &value);
        if (rc) break;
        startup.observed = value; startup.expected = INV_IMU_WHOAMI; startup.mask = 0xff;
        if (value != INV_IMU_WHOAMI) { rc = GW_IMU_INIT_ERR_ID; break; }
        set_stage(GW_IMU_INIT_SAVE_INTF, now, attempt_deadline);
        break;
    case GW_IMU_INIT_SAVE_INTF:
        startup.register_address = INTF_CONFIG1_OVRD;
        rc = inv_imu_read_reg(&imu, INTF_CONFIG1_OVRD, 1, &saved_intf);
        if (!rc) set_stage(GW_IMU_INIT_SAVE_DRIVE, now, attempt_deadline);
        break;
    case GW_IMU_INIT_SAVE_DRIVE:
        startup.register_address = DRIVE_CONFIG0;
        rc = inv_imu_read_reg(&imu, DRIVE_CONFIG0, 1, &saved_drive);
        if (!rc) set_stage(GW_IMU_INIT_RESET, now, attempt_deadline);
        break;
    case GW_IMU_INIT_RESET:
        startup.register_address = REG_MISC2; value = 0x02; /* SOFT_RST bit 1 */
        rc = inv_imu_write_reg(&imu, REG_MISC2, 1, &value);
        if (!rc) {
            now = after_io(now);
            wait_until = now + 1000u;
            set_stage(GW_IMU_INIT_RESET_WAIT, now, wait_until);
        }
        break;
    case GW_IMU_INIT_RESET_WAIT:
        if (now >= wait_until) set_stage(GW_IMU_INIT_RESTORE_DRIVE, now, attempt_deadline);
        break;
    case GW_IMU_INIT_RESTORE_DRIVE:
        startup.register_address = DRIVE_CONFIG0;
        rc = inv_imu_write_reg(&imu, DRIVE_CONFIG0, 1, &saved_drive);
        if (!rc) set_stage(GW_IMU_INIT_RESTORE_INTF, now, attempt_deadline);
        break;
    case GW_IMU_INIT_RESTORE_INTF:
        startup.register_address = INTF_CONFIG1_OVRD;
        rc = inv_imu_write_reg(&imu, INTF_CONFIG1_OVRD, 1, &saved_intf);
        if (!rc) set_stage(GW_IMU_INIT_RESET_VERIFY, now, attempt_deadline);
        break;
    case GW_IMU_INIT_RESET_VERIFY:
        startup.register_address = INT1_STATUS0;
        rc = inv_imu_read_reg(&imu, INT1_STATUS0, 1, &value);
        if (!rc && !(value & 0x80)) rc = GW_IMU_INIT_ERR_RESET;
        if (!rc) { config_index = 0; set_stage(GW_IMU_INIT_CONFIG_READ, now, attempt_deadline); }
        break;
    case GW_IMU_INIT_CONFIG_READ:
    case GW_IMU_INIT_CONFIG_WRITE:
        rc = config_step(sensor_settings, COUNT_OF(sensor_settings),
                         GW_IMU_INIT_CONFIG_READ, GW_IMU_INIT_CONFIG_WRITE, now);
        if (rc == 1) {
            now = after_io(now);
            imu.endianness_data = SREG_CTRL_SREG_DATA_LITTLE_ENDIAN;
            wait_until = now + 200u;
            set_stage(GW_IMU_INIT_ACCEL_WAIT, now, wait_until);
        }
        return rc < 0 ? rc : 0;
    case GW_IMU_INIT_ACCEL_WAIT:
        if (now >= wait_until) set_stage(GW_IMU_INIT_GYRO_ENABLE, now, attempt_deadline);
        break;
    case GW_IMU_INIT_GYRO_ENABLE:
        startup.register_address = PWR_MGMT0;
        value = (uint8_t)(powered_accel | (PWR_MGMT0_GYRO_MODE_LN << 2));
        rc = inv_imu_write_reg(&imu, PWR_MGMT0, 1, &value);
        if (!rc) {
            now = after_io(now);
            wait_until = now + GYR_STARTUP_TIME_US + 10000u;
            set_stage(GW_IMU_INIT_GYRO_SETTLE, now, wait_until);
        }
        break;
    case GW_IMU_INIT_GYRO_SETTLE:
        if (now >= wait_until) { config_index = 0; set_stage(GW_IMU_INIT_FIFO_READ, now, attempt_deadline); }
        break;
    case GW_IMU_INIT_FIFO_READ:
    case GW_IMU_INIT_FIFO_WRITE:
        rc = config_step(fifo_settings, COUNT_OF(fifo_settings),
                         GW_IMU_INIT_FIFO_READ, GW_IMU_INIT_FIFO_WRITE, now);
        if (rc == 1) set_stage(GW_IMU_INIT_FLUSH_READ, now, attempt_deadline);
        return rc < 0 ? rc : 0;
    case GW_IMU_INIT_FLUSH_READ:
        startup.register_address = FIFO_CONFIG2;
        rc = inv_imu_read_reg(&imu, FIFO_CONFIG2, 1, &write_value);
        if (!rc) { write_value |= 0x80; set_stage(GW_IMU_INIT_FLUSH_WRITE, now, attempt_deadline); }
        break;
    case GW_IMU_INIT_FLUSH_WRITE:
        rc = inv_imu_write_reg(&imu, FIFO_CONFIG2, 1, &write_value);
        if (!rc) {
            now = after_io(now);
            flush_deadline = now + 1000000u;
            wait_until = now + 10u;
            set_stage(GW_IMU_INIT_FLUSH_WAIT, now, flush_deadline);
        }
        break;
    case GW_IMU_INIT_FLUSH_WAIT:
        if (now >= flush_deadline) { rc = GW_IMU_INIT_ERR_FLUSH; break; }
        if (now < wait_until) break;
        rc = inv_imu_read_reg(&imu, FIFO_CONFIG2, 1, &value);
        if (!rc && !(value & 0x80)) {
            config_index = 0;
            set_stage(GW_IMU_INIT_VERIFY, now, attempt_deadline);
        } else wait_until = now + 100u;
        break;
    case GW_IMU_INIT_VERIFY: {
        const register_setting_t *s = &verify_settings[config_index];
        startup.register_address = s->reg;
        startup.verify_index = (uint8_t)config_index;
        startup.mask = s->mask; startup.expected = s->value;
        rc = inv_imu_read_reg(&imu, s->reg, 1, &value);
        if (rc) break;
        startup.observed = value;
        if ((value & s->mask) != s->value) { rc = GW_IMU_INIT_ERR_READBACK; break; }
        if (++config_index == COUNT_OF(verify_settings)) {
            imu.fifo_frame_size = 16;
            initialized = true;
            startup.error = 0;
            gw_board_diag.imu_init_result = 0;
            set_stage(GW_IMU_INIT_READY, now, 0);
            return 1;
        }
        break;
    }
    default: return init_failed(GW_IMU_INIT_ERR_TIMEOUT, now);
    }
    return rc ? init_failed(rc, now) : 0;
}

static int32_t scaled(int16_t raw, int32_t fullscale)
{
    int64_t n = (int64_t)raw * fullscale;
    return (int32_t)(n >= 0 ? (n + 16384) / 32768 : -((-n + 16384) / 32768));
}
void gw_icm45686_service(void)
{
    if (!initialized) return;
    /* The vendor synchronous flush can wait up to one second. Runtime recovery
     * is split across foreground visits so motor deadlines remain serviceable. */
    if (flush_needed || flush_pending) {
        fifo_config2_t cfg;
        if (inv_imu_read_reg(&imu, FIFO_CONFIG2, 1, (uint8_t *)&cfg)) { ++gw_board_diag.imu_io_error; return; }
        if (flush_needed) {
            cfg.fifo_flush = 1;
            if (inv_imu_write_reg(&imu, FIFO_CONFIG2, 1, (uint8_t *)&cfg)) { ++gw_board_diag.imu_io_error; return; }
            ++gw_board_diag.imu_resync_count;
            flush_needed = false;
            flush_pending = true;
            flush_deadline = gw_port_now_us() + 1000000u;
        } else if (!cfg.fifo_flush) flush_pending = false;
        else if (gw_port_now_us() >= flush_deadline) {
            initialized = false;
            gw_board_diag.imu_init_result = -102;
            startup.failed_stage = GW_IMU_INIT_FLUSH_WAIT;
            startup.error = GW_IMU_INIT_ERR_FLUSH;
            set_stage(GW_IMU_INIT_FAILED, gw_port_now_us(), flush_deadline);
            ++gw_board_diag.imu_io_error;
        }
        return;
    }
    inv_imu_int_state_t status = {0};
    uint16_t count = 0;
    if (inv_imu_get_int_status(&imu, INV_IMU_INT1, &status) || inv_imu_get_frame_count(&imu, &count)) {
        ++gw_board_diag.imu_io_error;
        return;
    }
    if (status.INV_FIFO_FULL) {
        ++gw_board_diag.imu_fifo_overflow;
        time_valid = false;
        latest.meta.flags |= GW_DROPPED;
    }
    if (count > 512u) { /* Corrupt/disconnected SPI must never create a giant drain. */
        ++gw_board_diag.imu_io_error;
        time_valid = false;
        flush_needed = true;
        return;
    }
    uint64_t batch_us = gw_port_now_us();
    unsigned budget = count < GW_IMU_FIFO_BUDGET ? count : GW_IMU_FIFO_BUDGET;
    bool valid = false;
    for (unsigned i = 0; i < budget; ++i) {
        inv_imu_fifo_data_t frame;
        if (inv_imu_get_fifo_frame(&imu, &frame)) {
            ++gw_board_diag.imu_io_error;
            time_valid = false;
            flush_needed = true;
            break;
        }
        /* Fixed 16-byte accel+gyro+timestamp, FSYNC/hires/extended disabled.
         * Only the low two ODR-change bits may differ from header 0x68. */
        bool header_ok = (frame.header.Byte & 0xfcu) == 0x68u;
        uint8_t invalid_axes = 0;
        for (unsigned a = 0; a < 3; ++a) {
            if (frame.byte_16.accel_data[a] == INT16_MIN) invalid_axes |= 1u << a;
            if (frame.byte_16.gyro_data[a] == INT16_MIN) invalid_axes |= 1u << (a + 3u);
        }
        if (!header_ok || invalid_axes) {
            ++gw_board_diag.imu_invalid;
            if (!header_ok) ++gw_board_diag.imu_header_error;
            if (invalid_axes) ++gw_board_diag.imu_axis_invalid;
            gw_board_diag.imu_bad_header = frame.header.Byte;
            gw_board_diag.imu_bad_axis_mask = invalid_axes;
            gw_board_diag.imu_bad_fifo_count = count;
            gw_board_diag.imu_bad_time_us = (uint32_t)gw_port_now_us();
            for (unsigned a = 0; a < 3; ++a) {
                gw_board_diag.imu_bad_axes[a] = frame.byte_16.accel_data[a];
                gw_board_diag.imu_bad_axes[a + 3u] = frame.byte_16.gyro_data[a];
            }
            gw_board_diag.imu_bad_temp_raw = (uint8_t)frame.byte_16.temp_data;
            gw_board_diag.imu_bad_timestamp = frame.byte_16.timestamp;
            /* A damaged/shifted FIFO frame cannot be recovered by reading the
             * next 16 bytes repeatedly. Discard this batch and asynchronously
             * flush once before accepting a new frame boundary. */
            valid = false;
            time_valid = false;
            latest.meta.flags |= GW_DROPPED;
            flush_needed = true;
            break;
        }
        uint16_t ts = frame.byte_16.timestamp;
        uint16_t delta = (uint16_t)(ts - last_sensor_time);
        uint64_t backlog_us = (uint64_t)(count - i - 1u) * 1000000u / 6400u;
        uint64_t expected_us = batch_us > backlog_us ? batch_us - backlog_us : 0;
        if (!time_valid || delta > 32000u || !delta) {
            source_us = expected_us;
            time_valid = true;
        } else source_us += delta;
        /* Independent oscillators drift. Re-anchor the timestamp mapping if
         * it disagrees with current FIFO occupancy by >1ms; no data filtering. */
        uint64_t time_error = source_us > expected_us ? source_us - expected_us : expected_us - source_us;
        if (time_error > 1000u) source_us = expected_us;
        last_sensor_time = ts;
        /* Host anchor is estimated from FIFO occupancy; retain TIME_APPROX.
         * Hardware FIFO timestamps preserve intervals, not host clock sync. */
        uint64_t read_us = gw_port_now_us();
        if (source_us > read_us) source_us = read_us; /* Bound drift of the independent sensor clock. */
        latest.meta.sample_us = source_us;
        latest.meta.present = latest.meta.ready = true;
        latest.meta.flags = GW_VALID | GW_TIME_APPROX | (latest.meta.flags & GW_DROPPED);
        latest.meta.valid_mask = 0x003fu;
        for (unsigned a = 0; a < 3; ++a) {
            latest.value.imu.a[a] = scaled(frame.byte_16.accel_data[a], 39226600);
            latest.value.imu.g[a] = scaled(frame.byte_16.gyro_data[a], 17453293);
        }
        if (frame.byte_16.temp_data != INVALID_VALUE_FIFO_1B) {
            latest.value.imu.temp = (int16_t)(2500 + (int16_t)frame.byte_16.temp_data * 50);
            latest.meta.valid_mask |= 0x0040u;
        } else latest.value.imu.temp = 0;
        ++latest.meta.sample_seq;
        ++latest.meta.valid_rx_count;
        ++gw_board_diag.imu_valid;
        valid = true;
    }
    if (valid) {
        gw_board_sensor_publish(GW_IMU, &latest);
        latest.meta.flags &= (uint8_t)~GW_DROPPED;
    }
}
