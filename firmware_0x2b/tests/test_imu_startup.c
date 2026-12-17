#include "gw_imu_startup.h"
#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
#include "inv_imu_driver.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef GW_IMU_STARTUP_STANDALONE
static uint64_t fake_now;
volatile gw_board_diag_t gw_board_diag;
static unsigned publications;
static gw_sample_t published_sample;
uint64_t gw_port_now_us(void) { return fake_now; }
void gw_board_sensor_publish(uint8_t stream, const gw_sample_t *sample)
{ assert(stream == GW_IMU); published_sample = *sample; ++publications; }
#else
#include "fake_port.h"
#endif

/* Real TDK transport is linked: this mock emulates both direct SPI registers
 * and the indirect-address window. It does not mock init_step or readback. */
static uint8_t registers[65536], read_address, who_value;
static uint16_t indirect;
static bool selected, stuck_flush, missing_reset_done;
static unsigned spi_calls, max_delay, reset_count, fail_transfers;
static uint32_t corrupt_register;
static uint8_t corrupt_mask;
static uint64_t flush_clear_at;
static uint8_t fifo_bytes[64];
static unsigned fifo_length, fifo_position, fifo_reads;

static void hardware_reset(void)
{
    memset(registers, 0, sizeof(registers));
    registers[WHO_AM_I] = who_value;
    registers[INT1_STATUS0] = missing_reset_done ? 0 : 0x80;
    indirect = 0;
    flush_clear_at = 0;
    fifo_length = fifo_position = 0;
}
static void test_reset(void)
{
    fake_now = 0;
    selected = stuck_flush = missing_reset_done = false;
    spi_calls = max_delay = reset_count = fail_transfers = 0;
    fifo_reads = 0;
#ifdef GW_IMU_STARTUP_STANDALONE
    publications = 0;
    memset(&published_sample, 0, sizeof(published_sample));
#endif
    who_value = INV_IMU_WHOAMI;
    corrupt_register = 0xffffffffu;
    corrupt_mask = 1;
    memset((void *)&gw_board_diag, 0, sizeof(gw_board_diag));
    hardware_reset();
    registers[INTF_CONFIG1_OVRD] = 0x09;
    registers[DRIVE_CONFIG0] = 0xc2;
}
void gw_board_delay_us(uint32_t us)
{
    if (us > max_delay) max_delay = us;
    assert(us <= 4); /* No startup sleep may become a millisecond busy-wait. */
    fake_now += us;
}
void gw_board_imu_select(bool active)
{
    assert(active != selected);
    selected = active;
}
int gw_board_spi_write(unsigned bus, const uint8_t *data, size_t length)
{
    uint32_t address;
    assert(bus == 3 && selected && data);
    ++spi_calls;
    if (fail_transfers) { --fail_transfers; return -1; }
    if (length == 1) {
        assert(data[0] & 0x80);
        read_address = data[0] & 0x7f;
        return 0;
    }
    assert(length >= 2 && !(data[0] & 0x80));
    address = data[0];
    if (address == IREG_ADDR_15_8) assert(length == 3 || length == 4);
    for (size_t i = 1; i < length; ++i) {
        uint32_t target = address++;
        if (target == IREG_ADDR_15_8) { indirect = (uint16_t)((indirect & 0xff) | ((uint16_t)data[i] << 8)); continue; }
        if (target == IREG_ADDR_7_0) { indirect = (uint16_t)((indirect & 0xff00) | data[i]); continue; }
        if (target == IREG_DATA) target = indirect++;
        if (target == REG_MISC2 && (data[i] & 0x02)) {
            ++reset_count;
            hardware_reset();
            return 0;
        }
        registers[target] = data[i] ^ (target == corrupt_register ? corrupt_mask : 0u);
        if (target == FIFO_CONFIG2 && (data[i] & 0x80)) {
            flush_clear_at = fake_now + 10;
            fifo_length = fifo_position = 0;
        }
    }
    return 0;
}
int gw_board_spi_read(unsigned bus, uint8_t *data, size_t length)
{
    assert(bus == 3 && selected && data);
    ++spi_calls;
    if (fail_transfers) { --fail_transfers; return -1; }
    if (read_address == FIFO_COUNT_0) {
        unsigned count = (fifo_length - fifo_position) / 16u;
        assert(length == 2); data[0] = (uint8_t)count; data[1] = (uint8_t)(count >> 8);
        return 0;
    }
    if (read_address == FIFO_DATA) {
        assert(length == 16 && fifo_length - fifo_position >= length);
        memcpy(data, fifo_bytes + fifo_position, length); fifo_position += (unsigned)length;
        ++fifo_reads; return 0;
    }
    for (size_t i = 0; i < length; ++i) {
        uint32_t address = read_address == IREG_DATA ? indirect++ : read_address++;
        if (address == FIFO_CONFIG2 && flush_clear_at && fake_now >= flush_clear_at && !stuck_flush)
            registers[address] &= (uint8_t)~0x80;
        data[i] = registers[address];
        if (address == INT1_STATUS0) registers[address] = 0;
    }
    return 0;
}
static int step(void)
{
    unsigned before = spi_calls;
    int result = gw_icm45686_init_step(fake_now);
    assert(!selected);
    assert(spi_calls - before <= 4); /* At most one indirect register transaction. */
    return result;
}
static int run_to_end(void)
{
    int rc;
    for (unsigned visits = 0; visits < 50000; ++visits) {
        rc = step();
        if (rc) return rc;
        fake_now += 100;
    }
    assert(0); return 0;
}
static gw_imu_startup_status_t get_status(void)
{
    gw_imu_startup_status_t s;
    gw_icm45686_startup_status(&s);
    return s;
}

#ifdef GW_IMU_STARTUP_STANDALONE
static void fifo_frame(uint8_t header, int16_t az, uint16_t timestamp)
{
    int16_t axes[6] = {100, -200, 0, 1, -2, 3};
    uint8_t *p = fifo_bytes + fifo_length;
    assert(fifo_length + 16u <= sizeof(fifo_bytes));
    axes[2] = az; p[0] = header;
    for (unsigned a = 0; a < 6; ++a) {
        p[1 + a * 2] = (uint8_t)axes[a];
        p[2 + a * 2] = (uint8_t)((uint16_t)axes[a] >> 8);
    }
    p[13] = 2; p[14] = (uint8_t)timestamp; p[15] = (uint8_t)(timestamp >> 8);
    fifo_length += 16u;
}
static void finish_flush(void)
{
    unsigned before = fifo_reads;
    fake_now += 100;
    gw_icm45686_service(); /* Issue flush; never synchronously wait. */
    fake_now += 100;
    gw_icm45686_service(); /* Observe completion; no FIFO reads this visit. */
    assert(fifo_reads == before && fifo_length == 0 && !selected);
}
static void test_fifo_recovery(void)
{
    test_reset(); gw_icm45686_init_begin(0); assert(run_to_end() == 1);
    fifo_frame(0x68, 8192, 1000);
    fifo_frame(0x00, 8192, 1156); /* A shifted/malformed header. */
    fifo_frame(0x68, 8192, 1312);
    gw_icm45686_service();
    assert(fifo_reads == 2 && publications == 0); /* Do not publish suspect batch. */
    assert(gw_board_diag.imu_invalid == 1 && gw_board_diag.imu_header_error == 1);
    assert(gw_board_diag.imu_axis_invalid == 0 && gw_board_diag.imu_bad_header == 0);
    assert(gw_board_diag.imu_bad_fifo_count == 3 && gw_board_diag.imu_resync_count == 0);
    finish_flush();
    assert(gw_board_diag.imu_resync_count == 1);
    fifo_frame(0x6b, 8192, 2000); /* Both ODR-change bits are legitimate. */
    gw_icm45686_service();
    assert(publications == 1 && (published_sample.meta.flags & GW_VALID));
    assert(published_sample.meta.flags & GW_DROPPED);
    assert(published_sample.value.imu.a[2] == 9806650);

    fifo_length = fifo_position = 0;
    fifo_frame(0x68, INT16_MIN, 2156);
    gw_icm45686_service();
    assert(publications == 1 && gw_board_diag.imu_invalid == 2);
    assert(gw_board_diag.imu_axis_invalid == 1 && gw_board_diag.imu_bad_axis_mask == 4);
    assert(gw_board_diag.imu_bad_axes[2] == INT16_MIN);
    finish_flush();
    assert(gw_board_diag.imu_resync_count == 2);
    fifo_frame(0x68, 8192, 3000);
    gw_icm45686_service();
    assert(publications == 2 && (published_sample.meta.flags & GW_VALID));
    assert(published_sample.meta.flags & GW_DROPPED);

    fifo_length = fifo_position = 0;
    fifo_frame(0x6c, 8192, 3156); /* FSYNC is not configured. */
    gw_icm45686_service();
    assert(publications == 2 && gw_board_diag.imu_header_error == 2);
    assert(gw_board_diag.imu_bad_header == 0x6c);
    finish_flush();
    assert(gw_board_diag.imu_resync_count == 3);
}
#endif

int gw_test_imu_startup(void)
{
    gw_imu_startup_status_t s;
    unsigned before;
    test_reset();
    assert(gw_icm45686_init() == 1);
    assert(gw_board_diag.imu_init_result == 1);
    assert(get_status().stage == GW_IMU_INIT_POWER_WAIT);
    before = spi_calls;
    assert(step() == 0);
    gw_icm45686_service();
    assert(spi_calls == before);
    fake_now = 2999;
    assert(step() == 0 && spi_calls == before);
    assert(run_to_end() == 1);
    assert(fake_now >= 83200 && fake_now < 250000);
    s = get_status();
    assert(s.stage == GW_IMU_INIT_READY && s.retries == 0 && s.error == 0);
    assert(gw_board_diag.imu_init_result == 0 && reset_count == 1);
    assert(registers[INTF_CONFIG1_OVRD] == 0x09);
    assert((registers[DRIVE_CONFIG0] & 0xf0) == 0xc0); /* Preserve reserved / I2C bits. */
    assert(registers[ACCEL_CONFIG0] == 0x33 && registers[GYRO_CONFIG0] == 0x23);
    assert((registers[PWR_MGMT0] & 15) == 15);
    assert(registers[FIFO_CONFIG0] == 0x5e && registers[FIFO_CONFIG3] == 7);
    assert(registers[FIFO_CONFIG4] == 2 && registers[ODR_DECIMATE_CONFIG] == 0);
    before = spi_calls;
    assert(step() == 1 && spi_calls == before);

    /* Transient bus failure retries after a delay, then revalidates everything. */
    test_reset(); fail_transfers = 1;
    gw_icm45686_init_begin(0);
    assert(run_to_end() == 1);
    s = get_status();
    assert(s.retries == 1 && s.failed_stage == GW_IMU_INIT_PROBE && !s.error);

    /* Missing hardware terminates after exactly three probes, with no reset. */
    test_reset(); who_value = 0; hardware_reset();
    gw_icm45686_init_begin(0);
    assert(run_to_end() == GW_IMU_INIT_ERR_ID);
    s = get_status();
    assert(s.stage == GW_IMU_INIT_FAILED && s.failed_stage == GW_IMU_INIT_PROBE && s.retries == 2);
    assert(reset_count == 0 && fake_now < 100000);
    before = spi_calls;
    assert(step() == GW_IMU_INIT_ERR_ID && spi_calls == before);

    test_reset(); missing_reset_done = true;
    gw_icm45686_init_begin(0);
    assert(run_to_end() == GW_IMU_INIT_ERR_RESET);
    assert(get_status().failed_stage == GW_IMU_INIT_RESET_VERIFY && reset_count == 3);

    /* Transport success alone cannot authorize a mismatched ODR / FSR / FIFO. */
    {
        static const struct { uint32_t reg; uint8_t mask; } bad[] = {
            {ACCEL_CONFIG0, 1}, {GYRO_CONFIG0, 1}, {FIFO_CONFIG3, 1},
            {FIFO_CONFIG4, 1}, {ODR_DECIMATE_CONFIG, 1}, {IPREG_SYS1_REG_172, 1},
            {IPREG_SYS2_REG_131, 1}, {SREG_CTRL, 2}, {TMST_WOM_CONFIG, 0x20},
            {SMC_CONTROL_0, 1}
        };
        for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
            test_reset(); corrupt_register = bad[i].reg; corrupt_mask = bad[i].mask;
            gw_icm45686_init_begin(0);
            assert(run_to_end() == GW_IMU_INIT_ERR_READBACK);
            s = get_status();
            assert(s.failed_stage == GW_IMU_INIT_VERIFY && s.register_address == bad[i].reg);
            assert(s.retries == 2 && reset_count == 3);
        }
    }
    test_reset(); stuck_flush = true;
    gw_icm45686_init_begin(0);
    assert(run_to_end() == GW_IMU_INIT_ERR_FLUSH);
    s = get_status();
    assert(s.failed_stage == GW_IMU_INIT_FLUSH_WAIT && s.retries == 2);
    assert(fake_now > 3000000 && fake_now < 4500000);

    /* A scheduler gap cannot postpone the overall deadline indefinitely. */
    test_reset(); gw_icm45686_init_begin(0);
    fake_now = 4500000;
    assert(step() == GW_IMU_INIT_ERR_TIMEOUT);
    assert(get_status().stage == GW_IMU_INIT_FAILED && !spi_calls);
    puts("IMU asynchronous startup tests PASS");
    return 0;
}
#ifdef GW_IMU_STARTUP_STANDALONE
int main(void) { int rc = gw_test_imu_startup(); test_fifo_recovery(); puts("IMU bounded FIFO recovery tests PASS"); return rc; }
#endif
