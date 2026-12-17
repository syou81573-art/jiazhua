#ifndef GRIPPER_CAN0_TEST_H
#define GRIPPER_CAN0_TEST_H

#include <stdint.h>

#define CAN0_TEST_REQUEST_ID 0x6a0u
#define CAN0_TEST_REPLY_ID   0x6a1u
#define CAN0_TEST_QUEUE_SIZE 128u
#define CAN0_TEST_DIAG_MAGIC 0x43414e30u

/* All fields are 32-bit words for a stable J-Link-readable layout.
 * Read snapshot_seq before and after the structure; accept only equal, even
 * values. Counters wrap modulo 2^32. No debugger write command is implemented.
 * IR counters count observations of latched bits, not exact lost/error frames.
 */
typedef struct {
    uint32_t magic, version, size_bytes, snapshot_seq;
    int32_t init_result;
    uint32_t source_hz, bitrate, nbtp, cccr;
    uint32_t service_calls, now_lo, now_hi;
    uint32_t rx_frames, rx_valid, rx_bad, rx_other, rx_read_errors;
    uint32_t tx_queued, tx_acked, tx_failed, tx_submit_errors;
    uint32_t tx_timeout_requests, sw_dropped, sw_pending, sw_high_water;
    uint32_t tx_pending_mask, rx_fifo_high_water, rx_lost_events;
    uint32_t last_rx_seq, last_tx_seq, last_acked_seq;
    uint32_t last_id, last_dlc, last_frame_flags, last_payload[2];
    int32_t last_api_result;
    uint32_t last_ir, ir_seen, error_events, error_ir_seen;
    uint32_t last_error_ir, last_error_psr, last_error_ecr;
    uint32_t psr, ecr, cel_total, tec_max, rec_max;
    uint32_t ir_bit_events[32];
    uint32_t lec_events[8], dlec_events[8];
} can0_test_diag_t;

extern volatile can0_test_diag_t can0_test_diag;

/* Call once after board clocks are configured. CAN0 only: PB12 TX, PB21 RX,
 * PA16 GPIO STB. Classic CAN, 1 Mbit/s, 80% sample point; no CAN FD or BRS.
 * A valid request is standard data ID 0x6A0, DLC 8, LE32 seq then LE32 ~seq.
 * Reply: standard data ID 0x6A1 with the same eight bytes. No unsolicited TX.
 */
int can0_test_init(uint32_t cpu_hz);

/* Call frequently from the main loop, with hpm_csr_get_core_cycle(). Work is
 * bounded to 64 RX entries and 32 TX submissions per call. SDK retains its
 * bounded HPM6200 TX-access erratum workaround. No waiting for TX completion.
 * 128 software entries + 32 hardware TX FIFO slots; replies retain FIFO order.
 * Hardware automatically retries unsuccessful transmissions, including lost
 * arbitration. Requests still pending after 200 ms are cancelled and counted
 * when cancellation completes. SDK submission failures are not requeued;
 * bus-off is reported, not auto-reset.
 */
void can0_test_service(uint64_t now);

#endif
