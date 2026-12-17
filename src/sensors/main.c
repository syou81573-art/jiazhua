/* Two-finger gripper V1.0, HPM6264IEP3. Shared SPI0 tactile U7/U9,
 * CAN1 force sensor, passive CAN0 echo and UART2 RS-485 diagnostics.
 * RAM application; no motor control, Flash writes or PLL initialization.
 */
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_spi_drv.h"
#include "paxini.h"
#include "platform.h"
#include "rtt_output.h"
#include "dual_tactile.h"
#include "canfd_force.h"
#include "can0_test.h"
#include "rs485_test.h"
#include <string.h>

static int dual_spi_ready;
static uint32_t dual_spi_divisor = 80;

#define CS_MASK ((7u << 17) | (7u << 22))
#define READS_PER_PORT 20
#define RECORD_COUNT (2 * READS_PER_PORT)

typedef struct {
    uint32_t connector; /* 0 = U7 / 1_CS*, 1 = U9 / 2_CS* */
    int32_t result;
    uint32_t tx_status, rx_status, spi_status;
    uint32_t selected_gpio, idle_gpio;
    uint32_t selected_output, idle_output;
    uint8_t request[5], response[5];
    uint8_t sensor_status, resultant[3];
} record_t;

typedef struct {
    uint32_t magic, version, phase, run_count, command;
    uint32_t cpu_hz, spi_source_hz, spi_hz, spi_init_status;
    uint32_t completed, valid[2], errors[2], idle_gpio;
    uint32_t trap_cause, trap_pc, trap_value;
    record_t records[RECORD_COUNT];
} diagnostic_t;

__attribute__((section(".fast_ram.bss"))) volatile diagnostic_t gripper_diag;
static unsigned active_connector;
static volatile record_t *current_record;

long exception_handler(long cause, long epc)
{
    gripper_diag.trap_cause = cause;
    gripper_diag.trap_pc = epc;
    gripper_diag.trap_value = read_csr(CSR_MTVAL);
    gripper_diag.phase = 0xeeee;
    for (;;) { __asm volatile("nop"); }
    return epc;
}

static void cs_init_early(void)
{
    clock_connect_group_to_cpu(0, 0);
    clock_add_to_group(clock_ahbp, 0);
    clock_add_to_group(clock_gpio, 0);
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, CS_MASK);
    gpio_enable_port_output_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, CS_MASK);
    /* Keep the pad input path enabled so DI diagnoses the physical CS level. */
    HPM_IOC->PAD[IOC_PAD_PB17].FUNC_CTL = IOC_PB17_FUNC_CTL_GPIO_B_17 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB18].FUNC_CTL = IOC_PB18_FUNC_CTL_GPIO_B_18 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB19].FUNC_CTL = IOC_PB19_FUNC_CTL_GPIO_B_19 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB22].FUNC_CTL = IOC_PB22_FUNC_CTL_GPIO_B_22 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB23].FUNC_CTL = IOC_PB23_FUNC_CTL_GPIO_B_23 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB24].FUNC_CTL = IOC_PB24_FUNC_CTL_GPIO_B_24 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
}

static uint32_t gpio_inputs(void)
{
    return gpio_read_port(HPM_GPIO0, GPIO_DI_GPIOB);
}

void platform_tactile_select(uint8_t address)
{
    /* First deselect BOTH banks. Then clear only selected address bits. */
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, CS_MASK);
    uint32_t low = 0;
    if (active_connector == 0) {
        if (!(address & 1)) low |= 1u << 23; /* U7 CS1 */
        if (!(address & 2)) low |= 1u << 24; /* U7 CS2 */
        if (!(address & 4)) low |= 1u << 22; /* U7 CS3 */
    } else {
        if (!(address & 1)) low |= 1u << 17; /* U9 CS1 */
        if (!(address & 2)) low |= 1u << 18; /* U9 CS2 */
        if (!(address & 4)) low |= 1u << 19; /* U9 CS3 */
    }
    if (low) gpio_set_port_low_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, low);
}

void platform_delay_us(uint32_t us) { clock_cpu_delay_us(us); }

static hpm_stat_t transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    spi_control_config_t control = {0};
    spi_master_get_default_control_config(&control);
    control.master_config.cmd_enable = false;
    control.master_config.addr_enable = false;
    control.common_config.trans_mode = tx ? spi_trans_write_only : spi_trans_read_only;
    return spi_transfer(HPM_SPI0, &control, NULL, NULL,
        (uint8_t *)tx, tx ? len : 0, rx, rx ? len : 0);
}

int platform_spi_write(unsigned bus, const uint8_t *data, size_t len)
{
    if (bus != PLATFORM_TACTILE_BUS) return -1;
    for (unsigned i = 0; i < len && i < 5; ++i) current_record->request[i] = data[i];
    current_record->selected_gpio = gpio_inputs();
    current_record->selected_output = HPM_GPIO0->DO[GPIO_DO_GPIOB].VALUE;
    if ((current_record->selected_gpio ^ current_record->selected_output) & CS_MASK) {
        current_record->tx_status = status_fail;
        return -1; /* Do not clock data when the physical chip selects disagree. */
    }
    hpm_stat_t status = transfer(data, NULL, len);
    current_record->tx_status = status;
    return status == status_success ? 0 : -1;
}

int platform_spi_read(unsigned bus, uint8_t *data, size_t len)
{
    if (bus != PLATFORM_TACTILE_BUS) return -1;
    memset(data, 0xa5, len);
    if ((gpio_inputs() ^ HPM_GPIO0->DO[GPIO_DO_GPIOB].VALUE) & CS_MASK)
        return -1;
    hpm_stat_t status = transfer(NULL, data, len);
    current_record->rx_status = status;
    current_record->spi_status = HPM_SPI0->STATUS;
    for (unsigned i = 0; i < len && i < 5; ++i) current_record->response[i] = data[i];
    dual_tactile_diag.response_length[active_connector] = len;
    for (unsigned i = 0; i < len && i < 720; ++i)
        dual_tactile_diag.last_response[active_connector * 720 + i] = data[i];
    return status == status_success ? 0 : -1;
}

static hpm_stat_t init_spi(void)
{
    hpm_stat_t status = clock_set_source_divider(clock_spi0, clk_src_osc24m, 1);
    if (status != status_success) return status;
    clock_add_to_group(clock_spi0, 0);
    gripper_diag.spi_source_hz = clock_get_frequency(clock_spi0);
    if (gripper_diag.spi_source_hz != 24000000) return status_fail;
    spi_timing_config_t timing = {0};
    spi_format_config_t format = {0};
    spi_master_get_default_timing_config(&timing);
    timing.master_config.clk_src_freq_in_hz = gripper_diag.spi_source_hz;
    timing.master_config.sclk_freq_in_hz = 1000000;
    status = spi_master_timing_init(HPM_SPI0, &timing);
    if (status != status_success) return status;
    spi_master_get_default_format_config(&format);
    format.common_config.data_len_in_bits = 8;
    format.common_config.mode = spi_master_mode;
    format.common_config.cpol = spi_sclk_high_idle;
    format.common_config.cpha = spi_sclk_sampling_even_clk_edges;
    format.common_config.lsb = false;
    spi_format_init(HPM_SPI0, &format);
    HPM_IOC->PAD[IOC_PAD_PA29].FUNC_CTL = IOC_PA29_FUNC_CTL_SPI0_MISO;
    HPM_IOC->PAD[IOC_PAD_PA30].FUNC_CTL = IOC_PA30_FUNC_CTL_SPI0_SCLK | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PA31].FUNC_CTL = IOC_PA31_FUNC_CTL_SPI0_MOSI;
    gripper_diag.spi_hz = 1000000;
    return status_success;
}

int gripper_dual_config_spi(uint32_t divisor)
{
    if (divisor < 2 || divisor > 510 || (divisor & 1)) return -3;
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, CS_MASK);
    dual_spi_ready = 0;
    HPM_SPI0->CTRL |= spi_reset_all;
    hpm_stat_t rc = spi_poll_reset_complete(HPM_SPI0, spi_reset_all, 200000);
    if (rc || spi_is_active(HPM_SPI0)) return -1;
    rc = clock_set_source_divider(clock_spi0, clk_src_pll0_clk0, 5);
    if (rc) return rc;
    clock_add_to_group(clock_spi0, 0);
    uint32_t source = clock_get_frequency(clock_spi0);
    if (source != 80000000u) return -2;
    spi_timing_config_t timing;
    spi_master_get_default_timing_config(&timing);
    timing.master_config.clk_src_freq_in_hz = source;
    timing.master_config.sclk_freq_in_hz = 1000000;
    rc = spi_master_timing_init(HPM_SPI0, &timing);
    if (rc) return rc;
    /* Use the documented divider field to include fractional-MHz settings.
     * SCLK=source/(2*(SCLK_DIV+1)); readback is recorded, never assumed. */
    HPM_SPI0->TIMING = (HPM_SPI0->TIMING & ~SPI_TIMING_SCLK_DIV_MASK) |
                        SPI_TIMING_SCLK_DIV_SET(divisor / 2 - 1);
    spi_format_config_t format;
    spi_master_get_default_format_config(&format);
    format.common_config.data_len_in_bits = 8;
    format.common_config.mode = spi_master_mode;
    format.common_config.cpol = spi_sclk_high_idle;
    format.common_config.cpha = spi_sclk_sampling_even_clk_edges;
    format.common_config.lsb = false;
    spi_format_init(HPM_SPI0, &format);
    if ((gpio_inputs() & CS_MASK) != CS_MASK || spi_is_active(HPM_SPI0)) return -5;
    gripper_diag.spi_source_hz = source;
    gripper_diag.spi_hz = source / divisor;
    dual_spi_divisor = divisor;
    dual_spi_ready = 1;
    return 0;
}

int gripper_dual_read(unsigned port, uint16_t reg, uint16_t len, uint8_t *data, uint8_t *status)
{
    if (port > 1 || !dual_spi_ready) return PAXINI_ERR_IO;
    if (spi_is_active(HPM_SPI0)) {
        if (gripper_dual_config_spi(dual_spi_divisor)) {
            dual_tactile_diag.phase = 4;
            return PAXINI_ERR_IO;
        }
    }
    active_connector = port;
    current_record = &gripper_diag.records[port];
    current_record->connector = port;
    current_record->rx_status = 0xffffffff;
    int rc = paxini_read_block(reg, len, data, status);
    uint32_t idle = gpio_inputs(), output = HPM_GPIO0->DO[GPIO_DO_GPIOB].VALUE;
    current_record->idle_gpio = idle;
    current_record->idle_output = output;
    dual_tactile_diag.selected_input[port] = current_record->selected_gpio;
    dual_tactile_diag.selected_output[port] = current_record->selected_output;
    dual_tactile_diag.idle_input[port] = idle;
    dual_tactile_diag.idle_output[port] = output;
    dual_tactile_diag.last_spi_status[port] = HPM_SPI0->STATUS;
    if ((idle & CS_MASK) != CS_MASK ||
        ((current_record->selected_gpio ^ current_record->selected_output) & CS_MASK)) rc = -5;
    current_record->result = rc;
    if (rc == PAXINI_ERR_IO || spi_is_active(HPM_SPI0)) {
        if (gripper_dual_config_spi(dual_spi_divisor)) dual_tactile_diag.phase = 4;
    }
    ++gripper_diag.completed;
    if (rc) ++gripper_diag.errors[port]; else ++gripper_diag.valid[port];
    return rc;
}


int main(void)
{
    cs_init_early();
    gripper_diag.magic = 0x47535049;
    gripper_diag.version = 6;
    gripper_diag.phase = 1;
    tactile_rtt_init();
    clock_update_core_clock();
    gripper_diag.cpu_hz = clock_get_frequency(clock_cpu0);
    gripper_diag.spi_init_status = init_spi();
    if (gripper_diag.spi_init_status != status_success || !gripper_diag.cpu_hz) {
        gripper_diag.phase = 0xffff;
        tactile_rtt_error("SPI_INIT", gripper_diag.spi_init_status);
        for (;;) { __asm volatile("nop"); }
    }
    current_record = &gripper_diag.records[0];
    platform_tactile_select(7);
    gripper_diag.phase = 2;
    clock_cpu_delay_ms(3000);
    gripper_diag.phase = 3;
    int rc = canfd_force_init(gripper_diag.cpu_hz);
    if (rc) tactile_rtt_error("CAN1_INIT", rc);
    rc = can0_test_init(gripper_diag.cpu_hz);
    if (rc) tactile_rtt_error("CAN0_TEST_INIT", rc);
    rc = rs485_test_init(gripper_diag.cpu_hz);
    if (rc) tactile_rtt_error("RS485_INIT", rc);
    dual_tactile_run(gripper_diag.cpu_hz);
    return 0;
}
