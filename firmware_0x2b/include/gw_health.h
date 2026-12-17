#ifndef GW_HEALTH_H
#define GW_HEALTH_H
#include "gw_types.h"
typedef struct {
 uint32_t stack_free_words[3],cpu_permille[3],idle_permille,sequence;
 bool valid;
} gw_health_metrics_t; /* COMM, SENSOR, HEALTH. Values describe a measured window. */
void gw_health_metrics_publish(const gw_health_metrics_t *metrics);
bool gw_health_metrics_copy(gw_health_metrics_t *out);
void gw_health_init(uint64_t now);
#endif
