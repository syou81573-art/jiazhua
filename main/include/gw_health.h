#ifndef GW_HEALTH_H
#define GW_HEALTH_H
#include "gw_types.h"
enum { GW_PROGRESS_COMM=0, GW_PROGRESS_SENSOR=1, GW_PROGRESS_COUNT=2 };
typedef struct {
 uint32_t stack_free_words[3],cpu_permille[3],idle_permille,sequence;
 bool valid;
} gw_health_metrics_t; /* COMM, SENSOR, HEALTH. Values describe a measured window. */
void gw_health_metrics_publish(const gw_health_metrics_t *metrics);
bool gw_health_metrics_copy(gw_health_metrics_t *out);
/* All operations use the short port lock. A task pulse means its complete work
 * iteration returned; a live sensor is not required to prove task progress. */
void gw_health_init(uint64_t now);
void gw_health_progress(uint8_t task,uint64_t now);
/* Called by health task. True only if BOTH tasks progressed since last feed.
 * Once a task misses its deadline, the failure remains latched until reset. */
bool gw_health_feed_due(uint64_t now);
uint32_t gw_health_fault_mask(void);
uint32_t gw_health_feeds(void);
#endif
