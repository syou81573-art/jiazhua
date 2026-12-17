/* Passive binary request/reply diagnostic for the custom board's TP1 RS-485.
 * No sensor commands, unsolicited output, motor control, or persistent writes.
 */
#include "rs485_test.h"

#if GRIPPER_RS485_TEST
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_uart_drv.h"
#include <stdbool.h>
#include <string.h>

__attribute__((section(".fast_ram.bss")))
volatile rs485_test_diag_t rs485_test_diag;

#define RX_ERROR_MASK (UART_LSR_OE_MASK | UART_LSR_PE_MASK | \
                       UART_LSR_FE_MASK | UART_LSR_LBREAK_MASK)
#define RX_SERVICE_LIMIT 64u

static uint8_t partial[RS485_TEST_FRAME_SIZE];
static unsigned partial_length;
static uint32_t core_hz;
static uint64_t last_byte_cycle;
static bool initialized;

static void barrier(void)
{
    __asm volatile("fence iorw, iorw" ::: "memory");
}

static uint64_t cycles_for_us(uint32_t us)
{
    return ((uint64_t)core_hz * us + 999999u) / 1000000u;
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void write_le32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8u * i));
}

/* IEEE reflected CRC32, same initial/final XOR and result as zlib.crc32. */
static uint32_t frame_crc32(const uint8_t *p, unsigned length)
{
    uint32_t crc = 0xffffffffu;
    while (length--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((0u - (crc & 1u)) & 0xedb88320u);
    }
    return crc ^ 0xffffffffu;
}

static void set_direction(uint32_t level)
{
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 12, level);
    barrier();
    rs485_test_diag.de_output =
        (HPM_GPIO0->DO[GPIO_DO_GPIOC].VALUE >> 12) & 1u;
    rs485_test_diag.de_level = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOC, 12);
}

/* LSR reads may clear flags, so all runtime reads go through this function,
 * including transmit waits. UART RX interrupts are deliberately disabled. */
static uint32_t sample_status(void)
{
    uint32_t status = uart_get_status(HPM_UART2);
    rs485_test_diag.last_lsr = status;
    if (status & UART_LSR_OE_MASK) ++rs485_test_diag.overrun;
    if (status & UART_LSR_PE_MASK) ++rs485_test_diag.parity;
    if (status & UART_LSR_FE_MASK) ++rs485_test_diag.framing;
    if (status & UART_LSR_LBREAK_MASK) ++rs485_test_diag.breaks;
    if (status & UART_LSR_ERRF_MASK) ++rs485_test_diag.fifo_error_events;
    return status;
}

static void snapshot_pins(void)
{
    rs485_test_diag.de_output =
        (HPM_GPIO0->DO[GPIO_DO_GPIOC].VALUE >> 12) & 1u;
    rs485_test_diag.de_level = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOC, 12);
    rs485_test_diag.rx_pin_level = gpio_read_pin(HPM_GPIO0, GPIO_DI_GPIOB, 27);
    rs485_test_diag.partial_length = partial_length;
}

int rs485_test_init(uint32_t cpu_hz)
{
    initialized = false;
    core_hz = cpu_hz;
    partial_length = 0;
    last_byte_cycle = 0;
    memset((void *)&rs485_test_diag, 0, sizeof(rs485_test_diag));
    rs485_test_diag.magic = RS485_TEST_DIAG_MAGIC;
    rs485_test_diag.version = 1u;
    rs485_test_diag.size_bytes = sizeof(rs485_test_diag);
    rs485_test_diag.snapshot_seq = 1u;
    rs485_test_diag.init_result = (uint32_t)-1;
    rs485_test_diag.baud = 115200u;
    rs485_test_diag.cpu_hz = cpu_hz;

    /* Set the output latch before enabling the GPIO mux to avoid a DE pulse.
     * PC12 is not a UART2 DE alternate-function pin on this MCU. */
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 12, 0);
    HPM_IOC->PAD[IOC_PAD_PC12].FUNC_CTL =
        IOC_PC12_FUNC_CTL_GPIO_C_12 | IOC_PAD_FUNC_CTL_LOOP_BACK_MASK;
    set_direction(0);

    hpm_stat_t rc = clock_set_source_divider(clock_uart2, clk_src_osc24m, 1);
    if (rc != status_success) goto done;
    clock_add_to_group(clock_uart2, 0);
    rs485_test_diag.source_hz = clock_get_frequency(clock_uart2);
    if (rs485_test_diag.source_hz != 24000000u || core_hz < 1000000u) {
        rc = status_invalid_argument;
        goto done;
    }

    uart_config_t config = {0};
    uart_default_config(HPM_UART2, &config);
    config.src_freq_in_hz = rs485_test_diag.source_hz;
    config.baudrate = rs485_test_diag.baud;
    config.word_length = word_length_8_bits;
    config.parity = parity_none;
    config.num_of_stop_bits = stop_bits_1;
    config.fifo_enable = true;
    config.dma_enable = false;
    config.modem_config.auto_flow_ctrl_en = false;
    config.modem_config.loop_back_en = false;
    rc = uart_init(HPM_UART2, &config);
    if (rc != status_success) goto done;

    rs485_test_diag.fifo_size = uart_get_fifo_size(HPM_UART2);
    if (rs485_test_diag.fifo_size < RS485_TEST_FRAME_SIZE) {
        rc = status_invalid_argument;
        goto done;
    }
    uart_reset_all_fifo(HPM_UART2);
    HPM_IOC->PAD[IOC_PAD_PB26].FUNC_CTL = IOC_PB26_FUNC_CTL_UART2_TXD;
    HPM_IOC->PAD[IOC_PAD_PB27].FUNC_CTL = IOC_PB27_FUNC_CTL_UART2_RXD;
    rs485_test_diag.uart_cfg = HPM_UART2->CFG;
    rs485_test_diag.uart_lcr = HPM_UART2->LCR;
    rs485_test_diag.uart_gpr = HPM_UART2->GPR;
    rs485_test_diag.uart_ier = HPM_UART2->IER;
    sample_status();
    initialized = true;

done:
    set_direction(0);
    snapshot_pins();
    rs485_test_diag.init_result = (uint32_t)rc;
    barrier();
    rs485_test_diag.snapshot_seq = 2u;
    return rc;
}

static bool before_deadline(uint64_t started, uint64_t limit)
{
    return hpm_csr_get_core_cycle() - started < limit;
}

static bool send_reply(uint32_t sequence, uint32_t nonce)
{
    uint8_t reply[RS485_TEST_FRAME_SIZE] = {'H', '4', '8', '5'};
    write_le32(reply + 4, sequence);
    write_le32(reply + 8, nonce ^ RS485_TEST_NONCE_XOR);
    write_le32(reply + 12, frame_crc32(reply, 12));
    rs485_test_diag.last_reply_nonce = nonce ^ RS485_TEST_NONCE_XOR;

    uint64_t started = hpm_csr_get_core_cycle();
    uint64_t deadline = cycles_for_us(10000u);
    set_direction(0);

    /* Allow a USB adapter's automatic TX direction to release the bus. */
    while (hpm_csr_get_core_cycle() - started < cycles_for_us(100u)) {
        if (!before_deadline(started, deadline)) goto timeout;
    }
    while (!(sample_status() & UART_LSR_TEMT_MASK)) {
        if (!before_deadline(started, deadline)) goto timeout;
    }
    if (!before_deadline(started, deadline)) goto timeout;

    set_direction(1);
    uint64_t asserted = hpm_csr_get_core_cycle();
    while (hpm_csr_get_core_cycle() - asserted < cycles_for_us(2u)) {
        if (!before_deadline(started, deadline)) goto timeout;
    }
    /* TEMT above guarantees an empty FIFO. A fixed 16-byte frame fits the
     * HPM6200 FIFO even if no byte shifts out during these writes. */
    for (unsigned i = 0; i < sizeof(reply); ++i) {
        uart_write_byte(HPM_UART2, reply[i]);
        ++rs485_test_diag.tx_bytes;
    }
    barrier();
    while (!(sample_status() & UART_LSR_TEMT_MASK)) {
        if (!before_deadline(started, deadline)) goto timeout;
    }
    if (!before_deadline(started, deadline)) goto timeout;
    set_direction(0);
    ++rs485_test_diag.tx_frames;
    return true;

timeout:
    /* On a stuck transmitter relinquish the shared bus, discard queued TX,
     * and record failure. A truncated reply never increments tx_frames. */
    set_direction(0);
    uart_reset_tx_fifo(HPM_UART2);
    ++rs485_test_diag.tx_timeouts;
    return false;
}

static void discard_prefix_byte(void)
{
    if (!partial_length) return;
    --partial_length;
    memmove(partial, partial + 1, partial_length);
    ++rs485_test_diag.rx_discarded;
}

static bool consume_byte(uint8_t value)
{
    static const uint8_t prefix[4] = {'R', '4', '8', '5'};
    partial[partial_length++] = value;

    /* Retain only a prefix-aligned candidate, including a trailing partial
     * magic string when recovering from a CRC failure or arbitrary noise. */
    while (partial_length && memcmp(partial, prefix,
            partial_length < sizeof(prefix) ? partial_length : sizeof(prefix)))
        discard_prefix_byte();
    if (partial_length != sizeof(partial)) return false;

    if (read_le32(partial + 12) != frame_crc32(partial, 12)) {
        ++rs485_test_diag.crc_errors;
        discard_prefix_byte();
        while (partial_length && memcmp(partial, prefix,
                partial_length < sizeof(prefix) ? partial_length : sizeof(prefix)))
            discard_prefix_byte();
        return false;
    }

    uint32_t sequence = read_le32(partial + 4);
    uint32_t nonce = read_le32(partial + 8);
    partial_length = 0;
    ++rs485_test_diag.rx_valid;
    rs485_test_diag.last_seq = sequence;
    rs485_test_diag.last_nonce = nonce;
    send_reply(sequence, nonce);
    return true;
}

void rs485_test_service(uint64_t now)
{
    if (!initialized) return;
    ++rs485_test_diag.snapshot_seq;
    barrier();
    ++rs485_test_diag.service_calls;
    rs485_test_diag.now_lo = (uint32_t)now;
    rs485_test_diag.now_hi = (uint32_t)(now >> 32);

    if (partial_length && now - last_byte_cycle >= cycles_for_us(20000u)) {
        ++rs485_test_diag.partial_timeouts;
        rs485_test_diag.rx_discarded += partial_length;
        partial_length = 0;
    }
    for (unsigned i = 0; i < RX_SERVICE_LIMIT; ++i) {
        uint32_t status = sample_status();
        if (status & RX_ERROR_MASK) {
            rs485_test_diag.rx_discarded += partial_length;
            partial_length = 0;
        }
        if (!(status & UART_LSR_DR_MASK)) break;
        uint8_t value = uart_read_byte(HPM_UART2);
        ++rs485_test_diag.rx_bytes;
        last_byte_cycle = hpm_csr_get_core_cycle();
        if (status & RX_ERROR_MASK) {
            ++rs485_test_diag.rx_error_bytes;
            ++rs485_test_diag.rx_discarded;
            continue;
        }
        if (consume_byte(value)) break;
    }
    snapshot_pins();
    barrier();
    ++rs485_test_diag.snapshot_seq;
}
#endif
