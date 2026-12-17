/* Standalone host runner; production codec accessors have identical byte order. */
#include "gw_core.h"
#include "gw_protocol.h"
#include <string.h>
gw_stats_t gw_stats;
uint16_t gw_get_u16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
uint32_t gw_get_u32(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
float gw_get_f32(const uint8_t *p) { float v;uint32_t u=gw_get_u32(p);memcpy(&v,&u,4);return v; }
void gw_put_u16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8); }
void gw_put_u32(uint8_t *p,uint32_t v) { p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24); }
void gw_put_f32(uint8_t *p,float v) { uint32_t u;memcpy(&u,&v,4);gw_put_u32(p,u); }
int test_motor_0x2b(void);
int main(void) { return test_motor_0x2b()?1:0; }
