#ifndef GW_HEARTBEAT_LOG_H
#define GW_HEARTBEAT_LOG_H
#include "gw_types.h"
void gw_heartbeat_log_init(void);
void gw_heartbeat_log_status(const char *message);
void gw_heartbeat_log(const gw_frame_t *frame,uint32_t tx_ok,uint32_t tx_error);
#endif
