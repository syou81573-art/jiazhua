#include "tactile.h"
#include "gw_sensor_drivers.h"
void gw_tactile_service(uint64_t now_us) { gw_paxini3025_service(now_us); }
