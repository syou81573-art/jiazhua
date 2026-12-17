#ifndef GW_OS_FREERTOS_H
#define GW_OS_FREERTOS_H
#include <stdbool.h>
/* No FreeRTOS type leaks into the portable core. */
void gw_os_start(void);
void gw_os_notify_comm(void);
void gw_os_notify_sensor(void);
void gw_os_notify_comm_from_isr(void);
void gw_os_notify_sensor_from_isr(void);
void gw_os_fatal(void);
#endif
