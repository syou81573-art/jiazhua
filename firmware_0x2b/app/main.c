#include "gw_core.h"
#include "gw_port.h"
#include "gw_os_freertos.h"
#if GW_LOG_ENABLED
#include "gw_heartbeat_log.h"
#endif
int main(void)
{
#if GW_LOG_ENABLED
 gw_heartbeat_log_init();
#endif
 if(!gw_port_init()) for(;;) gw_port_idle();
#if GW_LOG_ENABLED
 gw_heartbeat_log_status("BOOT peripherals initialized\n");
#endif
 gw_os_start();
 for(;;) gw_port_idle(); /* Scheduler must not return. */
}
