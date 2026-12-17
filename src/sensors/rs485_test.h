#ifndef GRIPPER_RS485_TEST_H
#define GRIPPER_RS485_TEST_H

#include <stdint.h>

#ifndef GRIPPER_RS485_TEST
#define GRIPPER_RS485_TEST 0
#endif

#define RS485_TEST_DIAG_MAGIC 0x52343835u
#define RS485_TEST_FRAME_SIZE 16u
#define RS485_TEST_NONCE_XOR 0xa5c39e71u

/* Every field is a uint32_t. Read snapshot_seq around the full structure and
 * accept equal, even values. init_result is the unsigned representation of
 * the returned status (zero means success). Error counters count observed
 * LSR flags, not a guaranteed count of corrupted bytes. tx_bytes counts bytes
 * submitted to hardware; tx_frames requires TEMT before DE is released.
 * Counters wrap modulo 2^32. No debugger write command is implemented.
 */
typedef struct {
    uint32_t magic, version, size_bytes, snapshot_seq;
    uint32_t init_result, baud, source_hz, cpu_hz, fifo_size;
    uint32_t service_calls, now_lo, now_hi;
    uint32_t rx_bytes, rx_valid, crc_errors, partial_timeouts;
    uint32_t overrun, parity, framing, breaks, fifo_error_events;
    uint32_t rx_discarded, rx_error_bytes, partial_length;
    uint32_t tx_frames, tx_bytes, tx_timeouts;
    uint32_t last_seq, last_nonce, last_reply_nonce;
    uint32_t de_level, de_output, rx_pin_level;
    uint32_t last_lsr, uart_cfg, uart_lcr, uart_gpr, uart_ier;
} rs485_test_diag_t;

#if GRIPPER_RS485_TEST
extern volatile rs485_test_diag_t rs485_test_diag;

/* Custom board TP1: 1=GND, 2=24V, 3=A, 4=B. UART2 PB26 TX/PB27 RX;
 * PC12 drives tied SP3485 DE and /RE (0=receive, 1=transmit). Default 115200
 * 8N1, 24 MHz UART source, 16-byte RX FIFO. No UART interrupt or global IRQ
 * configuration is enabled/changed. Call after GPIO clocks are available.
 */
int rs485_test_init(uint32_t cpu_hz);

/* Pass hpm_csr_get_core_cycle(). Host must send one 16-byte request then wait
 * for its reply: 'R485' + LE32 sequence + LE32 nonce + LE32 zlib CRC32(first
 * 12 bytes). Reply is 'H485' + same sequence + LE32(nonce ^ 0xA5C39E71) + CRC.
 * Only valid requests produce output; loopback is disabled. Each call drains
 * at most 64 bytes and sends at most one reply. Partial-frame idle timeout is
 * 20 ms. A reply blocks normally ~1.5 ms, with a 10 ms overall deadline.
 * DE stays low for 100 us before every reply and returns low after TEMT.
 */
void rs485_test_service(uint64_t now);
#else
static inline int rs485_test_init(uint32_t cpu_hz)
{
    (void)cpu_hz;
    return 0;
}
static inline void rs485_test_service(uint64_t now)
{
    (void)now;
}
#endif

#endif
