#ifndef FAKE_FORCE_IO_H
#define FAKE_FORCE_IO_H
#include "gw_types.h"
extern unsigned fake_force_published;
extern gw_sample_t fake_force_latest;
extern bool fake_force_tx_allowed;
extern unsigned fake_force_tx_count;
extern uint8_t fake_force_last_tx[64];
extern size_t fake_force_last_tx_length;
void fake_force_io_reset(void);
void fake_force_feed(const uint8_t *bytes,size_t length,uint64_t start_us,uint64_t step_us);
void fake_force_advance(uint64_t now_us);
void fake_force_tx_complete(int result, uint64_t completed_us);
#endif
