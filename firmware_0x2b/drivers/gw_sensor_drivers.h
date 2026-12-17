#ifndef GW_SENSOR_DRIVERS_H
#define GW_SENSOR_DRIVERS_H
#include "gw_types.h"
int gw_icm45686_init(void);
void gw_icm45686_service(void);
void gw_paxini3025_service(uint64_t now_us);
void gw_ft_stream_init(void);
void gw_ft_stream_service(void);
bool gw_ft_stream_profile_ready(void);
#endif
