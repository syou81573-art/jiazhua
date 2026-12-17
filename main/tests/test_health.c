#include "gw_health.h"
#include "fake_port.h"
#include <stdio.h>
#define CHECK(x) do { if(!(x)) { printf("health FAILED line %d: %s\n",__LINE__,#x); return 1; } } while(0)
int gw_test_health(void)
{
 gw_health_metrics_t measured,out;
 fake_reset();
 CHECK(!gw_health_metrics_copy(&out) && !out.valid);
 measured=out; measured.stack_free_words[1]=256; measured.cpu_permille[0]=200;
 measured.idle_permille=700; measured.sequence=1; measured.valid=true;
 gw_health_metrics_publish(&measured); measured.stack_free_words[1]=99;
 CHECK(gw_health_metrics_copy(&out)); CHECK(out.stack_free_words[1]==256 && out.cpu_permille[0]==200);
 CHECK(!gw_health_metrics_copy(0));
 CHECK(!gw_health_feed_due(10000));
 gw_health_progress(GW_PROGRESS_COMM,10000);
 CHECK(!gw_health_feed_due(10000));
 gw_health_progress(GW_PROGRESS_SENSOR,10000);
 CHECK(gw_health_feed_due(10000)); CHECK(gw_health_feeds()==1);
 CHECK(!gw_health_feed_due(10001));
 gw_health_progress(GW_PROGRESS_COMM,20000);
 CHECK(!gw_health_feed_due(20000));
 gw_health_progress(GW_PROGRESS_SENSOR,20000);
 CHECK(gw_health_feed_due(20000));
 /* One busy task cannot hide the other task's stalled work. */
 gw_health_progress(GW_PROGRESS_COMM,40000);
 gw_health_progress(GW_PROGRESS_COMM,60000);
 CHECK(!gw_health_feed_due(70001));
 CHECK(gw_health_fault_mask()==(1u<<GW_PROGRESS_SENSOR));
 gw_health_progress(GW_PROGRESS_SENSOR,70002);
 gw_health_progress(GW_PROGRESS_COMM,70002);
 CHECK(!gw_health_feed_due(70002)); CHECK(gw_health_feeds()==2);
 /* A delayed health task must not forgive a late progress pulse. */
 gw_health_init(100000);
 CHECK(!gw_health_metrics_copy(&out));
 gw_health_progress(GW_PROGRESS_COMM,150001);
 gw_health_progress(GW_PROGRESS_SENSOR,150001);
 CHECK(gw_health_fault_mask()==3); CHECK(!gw_health_feed_due(150001));
 /* Reset is the only unlatch. A backwards clock is a fault too. */
 gw_health_init(200000); gw_health_progress(GW_PROGRESS_COMM,199999);
 CHECK(gw_health_fault_mask()==1);
 gw_health_init(300000); CHECK(!gw_health_feed_due(299999)); CHECK(gw_health_fault_mask()==3);
 gw_health_init(400000);
 gw_health_progress(GW_PROGRESS_COMM,410000); gw_health_progress(GW_PROGRESS_SENSOR,410000);
 CHECK(gw_health_feed_due(410000)); CHECK(!gw_health_fault_mask());
 puts("health tests PASS"); return 0;
}
