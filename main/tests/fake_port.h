#ifndef FAKE_PORT_H
#define FAKE_PORT_H
#include "gw_types.h"
extern uint64_t fake_now;
extern unsigned fake_sent[2];
extern gw_frame_t fake_last[2];
void fake_reset(void);
void fake_complete(unsigned bus,int result);
void fake_bus(unsigned bus,bool healthy);
void fake_sensor_boot(uint8_t stream,uint8_t stage,uint16_t error);
#endif
