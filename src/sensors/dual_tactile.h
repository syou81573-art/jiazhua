#ifndef GRIPPER_DUAL_TACTILE_H
#define GRIPPER_DUAL_TACTILE_H
#include <stdint.h>

#define DUAL_POINTS_MAX 239u
#define DUAL_POINT_BYTES (DUAL_POINTS_MAX * 3u)
/* All members are uint32 words, including byte-valued capture arrays.
 * Host writes only request_* then command=1. command=2 pauses tactile reads.
 * phase: 1 configuring, 2 paused, 3 sampling, 4 configuration/recovery failed.
 * Read a stable result after phase=2. CAN0/CAN1 continue while paused.
 */
typedef struct {
    uint32_t magic, version, size_bytes, command, phase, generation;
    uint32_t request_divisor, request_mode, request_pair_hz, request_duration_ms;
    uint32_t request_points[2];
    uint32_t config_result, source_hz, spi_hz, timing, mode, pair_hz;
    uint32_t points[2];
    uint32_t elapsed_us, pairs, attempts[2], valid[2], errors[2];
    uint32_t crc_errors[2], io_errors[2], cs_errors[2], changes[2];
    uint32_t transaction_us_min[2], transaction_us_max[2];
    uint32_t last_result[2], last_status[2], selected_input[2], selected_output[2];
    uint32_t idle_input[2], idle_output[2], last_spi_status[2];
    uint32_t response_length[2], latest_force[6], point_hash[2];
    uint32_t last_response[1440]; /* two banks of 720 byte-valued words */
    uint32_t latest_points[1434]; /* two banks of 717 byte-valued words */
    /* Version 2 append-only fields. first_crc_response_length == 0 means not latched;
     * a nonzero length is published only after metadata and all bytes are set.
     * reg/length describe the failed request; response includes status + CRC.
     * These records are cleared on each successful configuration. */
    uint32_t first_crc_reg[2], first_crc_length[2];
    uint32_t first_crc_response_length[2], first_crc_elapsed_us[2];
    uint32_t first_crc_response[1440]; /* two banks of 720 byte-valued words */
} dual_tactile_diag_t;
extern volatile dual_tactile_diag_t dual_tactile_diag;

int gripper_dual_config_spi(uint32_t divisor);
int gripper_dual_read(unsigned port, uint16_t reg, uint16_t len, uint8_t *data, uint8_t *status);
void dual_tactile_run(uint32_t cpu_hz);
#endif
