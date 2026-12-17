/* HPM6264IEP3, custom gripper V1.0 schematic pages 4/8.
 * ICM45686 U18: CS=PC18, MISO=PC19, SCLK=PC20, MOSI=PC21.
 * Reuses the existing 800-Hz TDK driver, with a new SPI3 platform.
 * Continuously samples the IMU and prints 1-Hz J-Link RTT text from RAM.
 * No UART, CAN or Flash setup.
 */
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_spi_drv.h"
#include "platform.h"
#include "imu.h"
#include <string.h>
#include "rtt_output.h"

typedef struct {
    uint32_t magic, version, phase, cpu_hz, spi_source_hz, spi_hz;
    int32_t spi_init_result, imu_init_result;
    uint32_t whoami, valid_samples, poll_errors, not_ready;
    uint32_t tx_count, rx_count, last_tx_status, last_rx_status;
    uint32_t last_tx_len, last_rx_len, idle_cs;
    uint32_t trap_cause, trap_pc, trap_value;
    uint8_t last_tx[16], last_rx[16];
    inv_imu_sensor_data_t samples[64];
} imu_diagnostic_t;

__attribute__((section(".fast_ram.bss"))) volatile imu_diagnostic_t imu_diag;

long exception_handler(long cause, long epc)
{
    imu_diag.trap_cause = cause;
    imu_diag.trap_pc = epc;
    imu_diag.trap_value = read_csr(CSR_MTVAL);
    imu_diag.phase = 0xeeee;
    for (;;) { __asm volatile("nop"); }
    return epc;
}

void platform_imu_select(int active)
{
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 18, !active);
}

void platform_delay_us(uint32_t us) { clock_cpu_delay_us(us); }

static hpm_stat_t transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    spi_control_config_t control = {0};
    spi_master_get_default_control_config(&control);
    control.master_config.cmd_enable = false;
    control.master_config.addr_enable = false;
    control.common_config.trans_mode = tx ? spi_trans_write_only : spi_trans_read_only;
    return spi_transfer(HPM_SPI3, &control, NULL, NULL,
        (uint8_t *)tx, tx ? len : 0, rx, rx ? len : 0);
}

int platform_spi_write(unsigned bus, const uint8_t *data, size_t len)
{
    if (bus != PLATFORM_IMU_BUS || !len || len > 512) return -1;
    imu_diag.last_tx_len = len;
    for (unsigned i = 0; i < len && i < 16; ++i) imu_diag.last_tx[i] = data[i];
    hpm_stat_t status = transfer(data, NULL, len);
    imu_diag.last_tx_status = status;
    ++imu_diag.tx_count;
    return status == status_success ? 0 : -1;
}

int platform_spi_read(unsigned bus, uint8_t *data, size_t len)
{
    if (bus != PLATFORM_IMU_BUS || !len || len > 512) return -1;
    memset(data, 0xa5, len);
    hpm_stat_t status = transfer(NULL, data, len);
    imu_diag.last_rx_len = len;
    imu_diag.last_rx_status = status;
    for (unsigned i = 0; i < len && i < 16; ++i) imu_diag.last_rx[i] = data[i];
    ++imu_diag.rx_count;
    return status == status_success ? 0 : -1;
}

static hpm_stat_t setup(void)
{
    clock_connect_group_to_cpu(0, 0);
    clock_add_to_group(clock_ahbp, 0);
    clock_add_to_group(clock_gpio, 0);
    /* Keep the connected tactile sensor unselected throughout this test. */
    const uint32_t tactile_cs = (7u << 17) | (7u << 22);
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, tactile_cs);
    gpio_enable_port_output_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, tactile_cs);
    const unsigned pads[] = {IOC_PAD_PB17, IOC_PAD_PB18, IOC_PAD_PB19,
                            IOC_PAD_PB22, IOC_PAD_PB23, IOC_PAD_PB24};
    for (unsigned i = 0; i < 6; ++i) HPM_IOC->PAD[pads[i]].FUNC_CTL = 0;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 18, 1);
    HPM_IOC->PAD[IOC_PAD_PC18].FUNC_CTL = IOC_PC18_FUNC_CTL_GPIO_C_18;
    clock_update_core_clock();
    imu_diag.cpu_hz = clock_get_frequency(clock_cpu0);
    hpm_stat_t status = clock_set_source_divider(clock_spi3, clk_src_osc24m, 1);
    if (status != status_success) return status;
    clock_add_to_group(clock_spi3, 0);
    imu_diag.spi_source_hz = clock_get_frequency(clock_spi3);
    if (imu_diag.spi_source_hz != 24000000 || !imu_diag.cpu_hz) return status_fail;
    spi_timing_config_t timing = {0};
    spi_format_config_t format = {0};
    spi_master_get_default_timing_config(&timing);
    timing.master_config.clk_src_freq_in_hz = imu_diag.spi_source_hz;
    timing.master_config.sclk_freq_in_hz = 1000000;
    status = spi_master_timing_init(HPM_SPI3, &timing);
    if (status != status_success) return status;
    spi_master_get_default_format_config(&format);
    format.common_config.data_len_in_bits = 8;
    format.common_config.mode = spi_master_mode;
    format.common_config.cpol = spi_sclk_high_idle;
    format.common_config.cpha = spi_sclk_sampling_even_clk_edges;
    format.common_config.lsb = false;
    spi_format_init(HPM_SPI3, &format);
    HPM_IOC->PAD[IOC_PAD_PC19].FUNC_CTL = IOC_PC19_FUNC_CTL_SPI3_MISO;
    HPM_IOC->PAD[IOC_PAD_PC20].FUNC_CTL = IOC_PC20_FUNC_CTL_SPI3_SCLK | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PC21].FUNC_CTL = IOC_PC21_FUNC_CTL_SPI3_MOSI;
    imu_diag.spi_hz = 1000000;
    return status_success;
}

int main(void)
{
    imu_diag.magic = 0x494d5533;
    imu_diag.version = 1;
    imu_diag.phase = 1;
    imu_diag.imu_init_result = -999;
    rtt_output_init();
    imu_diag.spi_init_result = setup();
    if (imu_diag.spi_init_result) {
        rtt_output_error("SPI_INIT", imu_diag.spi_init_result);
        goto done;
    }
    imu_diag.phase = 2;
    uint8_t whoami = 0;
    imu_diag.imu_init_result = imu_init(&whoami);
    imu_diag.whoami = whoami;
    if (imu_diag.imu_init_result) {
        rtt_output_error("IMU_INIT", imu_diag.imu_init_result);
        goto done;
    }
    imu_diag.phase = 3;
    uint64_t start = hpm_csr_get_core_cycle();
    uint64_t next_print = start + imu_diag.cpu_hz;
    inv_imu_sensor_data_t latest = {0};
    for (;;) {
        inv_imu_sensor_data_t sample;
        int rc = imu_poll(&sample);
        if (rc == 1) {
            imu_diag.samples[imu_diag.valid_samples % 64] = sample;
            ++imu_diag.valid_samples;
            latest = sample;
        } else if (rc < 0) {
            ++imu_diag.poll_errors;
        } else {
            ++imu_diag.not_ready;
        }
        uint64_t now = hpm_csr_get_core_cycle();
        if (now >= next_print) {
            uint64_t elapsed = now - start;
            uint64_t time_us = elapsed / imu_diag.cpu_hz * 1000000ULL +
                              elapsed % imu_diag.cpu_hz * 1000000ULL / imu_diag.cpu_hz;
            rtt_output_sample(time_us, &latest, imu_diag.valid_samples, imu_diag.poll_errors);
            next_print += imu_diag.cpu_hz;
            if (next_print <= now) next_print = now + imu_diag.cpu_hz;
        }
        platform_delay_us(100);
    }
    imu_diag.phase = 4;
done:
    platform_imu_select(0);
    imu_diag.idle_cs = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOC, 18);
    for (;;) { __asm volatile("nop"); }
}
