#ifndef GRIPPER_CANFD_FORCE_H
#define GRIPPER_CANFD_FORCE_H
#include <stdint.h>
typedef struct {
    uint32_t magic;
    int32_t init_result;
    uint32_t source_hz, frames, valid, bad_frames, other_frames;
    uint32_t tx_queued, tx_acked, tx_failed, rx_lost, error_events;
    uint32_t psr, ecr, nbtp, dbtp, tdcr, last_id, last_dlc, last_flags;
    uint8_t payload[24];
    float native[6], si[6];
    uint32_t polling_mode;
} canfd_diagnostic_t;
extern volatile canfd_diagnostic_t canfd_diag;
int canfd_force_init(uint32_t cpu_hz);
void canfd_force_service(uint64_t now);
int canfd_force_fresh(uint64_t now);
void canfd_rtt_sample(uint64_t time_ms, uint64_t now);
#endif
