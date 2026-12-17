#ifndef GW_PROTOCOL_H
#define GW_PROTOCOL_H
#include "gw_types.h"
uint16_t gw_get_u16(const uint8_t *p);
uint32_t gw_get_u32(const uint8_t *p);
uint64_t gw_get_u64(const uint8_t *p);
float gw_get_f32(const uint8_t *p);
void gw_put_u16(uint8_t *p,uint16_t v);
void gw_put_u32(uint8_t *p,uint32_t v);
void gw_put_u64(uint8_t *p,uint64_t v);
void gw_put_f32(uint8_t *p,float v);
bool gw_unwrap_time(uint32_t low,uint64_t now,uint64_t *out);
bool gw_encode_report(const gw_report_t *r,uint8_t node,uint8_t fragment,gw_frame_t *out);
void gw_encode_header(gw_frame_t *f,uint16_t base,uint8_t node,uint8_t len,uint8_t flags,uint16_t seq,uint32_t time);
/* Validate host envelope and native command; does not mutate motor state. */
int gw_decode_host(const gw_frame_t *f,uint8_t node,uint16_t *base);
int gw_decode_motor(const gw_frame_t *f,uint8_t node,uint64_t now,gw_motor_command_t *out);
#endif
