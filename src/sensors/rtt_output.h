#ifndef GRIPPER_TACTILE_RTT_OUTPUT_H
#define GRIPPER_TACTILE_RTT_OUTPUT_H
#include <stdint.h>
void tactile_rtt_init(void);
void tactile_rtt_error(const char *stage, int result);
/* Caller supplies the text (e.g. "# DUAL_STATUS ..."); CRLF is added once. */
void tactile_rtt_info(const char *text);
void tactile_rtt_port_sample(unsigned port, uint64_t time_ms, const uint8_t force[3], int fresh,
                             uint32_t valid, uint32_t errors);
void tactile_rtt_sample(uint64_t time_ms, const uint8_t force[3], int fresh,
                        uint32_t valid, uint32_t errors);
#endif
