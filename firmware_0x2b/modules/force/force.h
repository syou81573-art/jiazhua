#ifndef GW_MODULE_FORCE_H
#define GW_MODULE_FORCE_H
#include "gw_types.h"
void gw_force_init(void);
void gw_force_service(uint64_t now_us);
/* COMM request/result mailbox; result 0 pending, 1 success, -1 no fresh sample. */
bool gw_force_zero_request(void);
int gw_force_zero_poll(void);
/* Backend passes a physical, CRC-checked SI sample; module applies RAM tare. */
void gw_force_publish(const gw_sample_t *sample);
#endif
