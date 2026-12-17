#ifndef GW_MODULE_TACTILE_H
#define GW_MODULE_TACTILE_H
#include <stdint.h>
/* Both fingers: 3025 array/sum and 2015 array/sum are independent sources. */
void gw_tactile_service(uint64_t now_us);
#endif
