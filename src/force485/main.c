/* TP1 six-axis sensor: UART2 PB26/PB27, PC12 DE+/RE, Modbus function 04.
 * Query 1 Hz, print 1 Hz over RTT. No tare or sensor configuration writes. */
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_uart_drv.h"
#include "SEGGER_RTT.h"
#include "force485_protocol.h"
#include "force485_app.h"
#include <stdio.h>
#include <string.h>

#ifndef FORCE485_BAUD
#define FORCE485_BAUD 115200u
#endif
#ifndef FORCE485_STATION
#define FORCE485_STATION 1u
#endif
#ifndef FORCE485_PARITY
#define FORCE485_PARITY 0
#endif
#ifndef FORCE485_STOP_BITS
#define FORCE485_STOP_BITS 1
#endif
#define RX_ERRORS (UART_LSR_OE_MASK | UART_LSR_PE_MASK | UART_LSR_FE_MASK | UART_LSR_LBREAK_MASK)

typedef struct {
    uint32_t magic, version, phase, cpu_hz, baud, station, init_result;
    uint32_t queries, valid, timeouts, crc_errors, uart_errors, exceptions;
    uint32_t tx_errors, invalid_values, rx_bytes, last_length, last_exception;
    uint32_t dropped_lines, de_output, last_lsr, trap_cause, trap_pc, trap_value;
    float values[6];
    uint8_t last_reply[32];
} force485_diag_t;
__attribute__((section(".fast_ram.bss"))) volatile force485_diag_t force485_diag;
/* Physical TX/DE input readback, captured without interrupting the UART.
 * Each transition records core cycles since the FIFO write and pin level. */
typedef struct {
    uint32_t sequence, count, de_high, de_low, elapsed_cycles, cpu_hz;
    uint32_t transitions[96][2];
} force485_tx_trace_t;
__attribute__((section(".fast_ram.bss"))) volatile force485_tx_trace_t force485_tx_trace;
static uint32_t core_hz;
static uint8_t partial[FORCE485_REPLY_SIZE];
static unsigned partial_length;
static int waiting;
static uint64_t deadline;
static const char *sample_state = "WAIT";
static float latest[6];
static char channel_name[] = "FORCE485";
/* Embedded applications can keep other buses serviced while UART TX drains. */
__attribute__((weak)) void force485_background_service(void) {}

long exception_handler(long cause, long epc)
{
    force485_diag.trap_cause = cause;
    force485_diag.trap_pc = epc;
    force485_diag.trap_value = read_csr(CSR_MTVAL);
    force485_diag.phase = 0xeeee;
    for (;;) { __asm volatile("nop"); }
    return epc;
}

static uint64_t cycles_us(uint32_t us) { return (uint64_t)core_hz * us / 1000000u; }
static void direction(unsigned transmit)
{
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 12, transmit);
    __asm volatile("fence iorw, iorw" ::: "memory");
    force485_diag.de_output = transmit;
}
static uint32_t uart_status(void)
{
    uint32_t status = uart_get_status(HPM_UART2);
    force485_diag.last_lsr = status;
    if (status & RX_ERRORS) ++force485_diag.uart_errors;
    return status;
}

static int setup(void)
{
    clock_connect_group_to_cpu(0, 0);
    clock_add_to_group(clock_ahbp, 0);
    clock_add_to_group(clock_gpio, 0);
    /* Leave both tactile connectors and the onboard IMU deselected. */
    uint32_t cs = (7u << 17) | (7u << 22);
    gpio_set_port_high_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, cs);
    gpio_enable_port_output_with_mask(HPM_GPIO0, GPIO_DO_GPIOB, cs);
    const unsigned pads[] = {IOC_PAD_PB17, IOC_PAD_PB18, IOC_PAD_PB19,
                            IOC_PAD_PB22, IOC_PAD_PB23, IOC_PAD_PB24};
    for (unsigned i = 0; i < 6; ++i) HPM_IOC->PAD[pads[i]].FUNC_CTL = 0;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 18, 1);
    HPM_IOC->PAD[IOC_PAD_PC18].FUNC_CTL = IOC_PC18_FUNC_CTL_GPIO_C_18;
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 12, 0);
    HPM_IOC->PAD[IOC_PAD_PC12].FUNC_CTL = IOC_PC12_FUNC_CTL_GPIO_C_12 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    direction(0);
    clock_update_core_clock();
    core_hz = force485_diag.cpu_hz = clock_get_frequency(clock_cpu0);
    if (core_hz < 1000000u) return -1;
    int rc = clock_set_source_divider(clock_uart2, clk_src_osc24m, 1);
    if (rc) return rc;
    clock_add_to_group(clock_uart2, 0);
    uart_config_t config = {0};
    uart_default_config(HPM_UART2, &config);
    config.src_freq_in_hz = clock_get_frequency(clock_uart2);
    config.baudrate = FORCE485_BAUD;
    config.word_length = word_length_8_bits;
    config.parity = FORCE485_PARITY == 2 ? parity_even : FORCE485_PARITY == 1 ? parity_odd : parity_none;
    config.num_of_stop_bits = FORCE485_STOP_BITS == 2 ? stop_bits_2 : stop_bits_1;
    config.fifo_enable = true;
    config.dma_enable = false;
    config.modem_config.auto_flow_ctrl_en = false;
    config.modem_config.loop_back_en = false;
    rc = uart_init(HPM_UART2, &config);
    if (rc) return rc;
    uart_disable_irq(HPM_UART2, 0xffffffffu);
    uart_reset_all_fifo(HPM_UART2);
    HPM_IOC->PAD[IOC_PAD_PB26].FUNC_CTL = IOC_PB26_FUNC_CTL_UART2_TXD | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    HPM_IOC->PAD[IOC_PAD_PB27].FUNC_CTL = IOC_PB27_FUNC_CTL_UART2_RXD;
    return 0;
}

static void query(void)
{
    uint8_t request[8];
    force485_request(FORCE485_STATION, request);
    partial_length = 0;
    waiting = 0;
    sample_state = "WAIT";
    force485_diag.last_length = 0;
    uart_reset_rx_fifo(HPM_UART2);
    uint64_t started = hpm_csr_get_core_cycle();
    uint64_t limit = cycles_us(50000u);
    while (!(uart_status() & UART_LSR_TEMT_MASK)) {
        force485_background_service();
        if (hpm_csr_get_core_cycle() - started >= limit) goto tx_failed;
    }
    direction(1);
    clock_cpu_delay_us(2);
    ++force485_tx_trace.sequence;
    force485_tx_trace.count = 0;
    force485_tx_trace.cpu_hz = core_hz;
    force485_tx_trace.de_high = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOC, 12);
    unsigned last_tx = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOB, 26);
    uint64_t trace_start = hpm_csr_get_core_cycle();
    force485_tx_trace.transitions[0][0] = 0;
    force485_tx_trace.transitions[0][1] = last_tx;
    force485_tx_trace.count = 1;
    for (unsigned i = 0; i < sizeof(request); ++i) uart_write_byte(HPM_UART2, request[i]);
    __asm volatile("fence iorw, iorw" ::: "memory");
    while (!(uart_status() & UART_LSR_TEMT_MASK)) {
        force485_background_service();
        unsigned tx = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOB, 26);
        unsigned index = force485_tx_trace.count;
        if (tx != last_tx && index < 96) {
            force485_tx_trace.transitions[index][0] = (uint32_t)(hpm_csr_get_core_cycle() - trace_start);
            force485_tx_trace.transitions[index][1] = tx;
            force485_tx_trace.count = index + 1;
            last_tx = tx;
        }
        if (hpm_csr_get_core_cycle() - started >= limit) goto tx_failed;
    }
    force485_tx_trace.elapsed_cycles = (uint32_t)(hpm_csr_get_core_cycle() - trace_start);
    direction(0);
    force485_tx_trace.de_low = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOC, 12);
    __asm volatile("fence rw, rw" ::: "memory");
    ++force485_tx_trace.sequence;
    ++force485_diag.queries;
    deadline = hpm_csr_get_core_cycle() + cycles_us(200000u);
    waiting = 1;
    return;
tx_failed:
    direction(0);
    uart_reset_tx_fifo(HPM_UART2);
    ++force485_diag.tx_errors;
    sample_state = "TX_ERROR";
}

static void discard_byte(void)
{
    --partial_length;
    memmove(partial, partial + 1, partial_length);
}

static void receive(void)
{
    for (unsigned budget = 0; waiting && budget < 64; ++budget) {
        uint32_t status = uart_status();
        if (status & RX_ERRORS) { partial_length = 0; sample_state = "UART"; }
        if (!(status & UART_LSR_DR_MASK)) break;
        uint8_t byte = uart_read_byte(HPM_UART2);
        ++force485_diag.rx_bytes;
        if (force485_diag.last_length < sizeof(force485_diag.last_reply))
            force485_diag.last_reply[force485_diag.last_length++] = byte;
        if (status & RX_ERRORS) continue;
        partial[partial_length++] = byte;
        while (partial_length) {
            if (partial[0] != FORCE485_STATION ||
                (partial_length >= 2 && partial[1] != 4 && partial[1] != 0x84) ||
                (partial_length >= 3 && partial[1] == 4 && partial[2] != 24)) {
                discard_byte();
                continue;
            }
            unsigned expected = partial_length >= 2 && partial[1] == 0x84 ? 5 : FORCE485_REPLY_SIZE;
            if (partial_length < expected) break;
            int rc = force485_decode(partial, expected, FORCE485_STATION, latest);
            if (rc == FORCE485_OK) {
                for (unsigned i = 0; i < 6; ++i) force485_diag.values[i] = latest[i];
                ++force485_diag.valid;
                sample_state = "OK";
                waiting = 0;
            } else if (rc > 0) {
                ++force485_diag.exceptions;
                force485_diag.last_exception = rc;
                sample_state = "EXCEPTION";
                waiting = 0;
            } else {
                if (rc == FORCE485_BAD_CRC) { ++force485_diag.crc_errors; sample_state = "CRC"; }
                else { ++force485_diag.invalid_values; sample_state = "INVALID"; }
                discard_byte();
                continue;
            }
            partial_length = 0;
            break;
        }
    }
    if (waiting && hpm_csr_get_core_cycle() >= deadline) {
        waiting = 0;
        ++force485_diag.timeouts;
        if (!strcmp(sample_state, "WAIT")) sample_state = "TIMEOUT";
    }
}

static void send_line(const char *line, int length, size_t capacity)
{
    if (length <= 0 || (size_t)length >= capacity ||
        SEGGER_RTT_Write(0, line, (unsigned)length) != (unsigned)length)
        ++force485_diag.dropped_lines;
}

static void print_sample(uint32_t row, uint32_t seconds)
{
    char line[384], values[6][32];
    int n;
    if (!(row % 20)) {
        n = snprintf(line, sizeof(line), "%-5s %6s %10s %12s %12s %12s %12s %12s %12s %10s\r\n",
                     "#", "Row", "Time(s)", "Fx(N)", "Fy(N)", "Fz(N)", "Mx(N.m)", "My(N.m)", "Mz(N.m)", "Status");
        send_line(line, n, sizeof(line));
    }
    for (unsigned i = 0; i < 6; ++i) {
        if (!strcmp(sample_state, "OK")) {
            n = snprintf(values[i], sizeof(values[i]), "%+.4f", (double)latest[i]);
            if (n > 12) snprintf(values[i], sizeof(values[i]), "%+.4e", (double)latest[i]);
        } else strcpy(values[i], "--");
    }
    n = snprintf(line, sizeof(line), "%-5s %6lu %10lu %12s %12s %12s %12s %12s %12s %10s\r\n",
                 "FT485", (unsigned long)row, (unsigned long)seconds,
                 values[0], values[1], values[2], values[3], values[4], values[5], sample_state);
    send_line(line, n, sizeof(line));
    if (!(row % 10)) {
        n = snprintf(line, sizeof(line), "# STATUS queries=%lu valid=%lu timeout=%lu crc=%lu uart=%lu exceptions=%lu exception_code=%lu tx_error=%lu invalid=%lu rx_bytes=%lu dropped=%lu\r\n",
            (unsigned long)force485_diag.queries, (unsigned long)force485_diag.valid,
            (unsigned long)force485_diag.timeouts, (unsigned long)force485_diag.crc_errors,
            (unsigned long)force485_diag.uart_errors, (unsigned long)force485_diag.exceptions,
            (unsigned long)force485_diag.last_exception, (unsigned long)force485_diag.tx_errors,
            (unsigned long)force485_diag.invalid_values, (unsigned long)force485_diag.rx_bytes,
            (unsigned long)force485_diag.dropped_lines);
        send_line(line, n, sizeof(line));
    }
}

static uint64_t start, next_query, next_print;
static uint32_t row;

int force485_app_init(void)
{
    force485_diag.magic = 0x46343835;
    force485_diag.version = 1;
    force485_diag.phase = 1;
    force485_diag.baud = FORCE485_BAUD;
    force485_diag.station = FORCE485_STATION;
    SEGGER_RTT_Init();
    SEGGER_RTT_SetFlagsUpBuffer(0, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
    SEGGER_RTT_SetNameUpBuffer(0, channel_name);
    SEGGER_RTT_SetNameDownBuffer(0, channel_name);
    int rc = setup();
    force485_diag.init_result = rc;
    char line[192];
    int n = snprintf(line, sizeof(line), "# FORCE485 baud=%u 8%c%u station=%u QUERY=1Hz PRINT=1Hz init=%d\r\n",
                     (unsigned)FORCE485_BAUD, FORCE485_PARITY == 2 ? 'E' : FORCE485_PARITY == 1 ? 'O' : 'N',
                     (unsigned)FORCE485_STOP_BITS, (unsigned)FORCE485_STATION, rc);
    send_line(line, n, sizeof(line));
    if (rc) return rc;
    force485_diag.phase = 2;
    start = hpm_csr_get_core_cycle();
    next_query = start + cycles_us(700000u);
    next_print = start + core_hz;
    row = 0;
    return 0;
}

void force485_app_service(void)
{
    if (force485_diag.phase != 2) return;
    uint64_t now = hpm_csr_get_core_cycle();
    if (now >= next_query) { query(); next_query += core_hz; }
    receive();
    now = hpm_csr_get_core_cycle();
    if (now >= next_print) {
        print_sample(row++, (uint32_t)((next_print - start) / core_hz));
        next_print += core_hz;
    }
}

#ifndef FORCE485_EMBEDDED
int main(void)
{
    if (force485_app_init()) { for (;;) { __asm volatile("nop"); } }
    for (;;) force485_app_service();
}
#endif
