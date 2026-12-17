#include <stdio.h>
int gw_test_core(void);
int gw_test_protocol(void);
int gw_test_motor(void);
int gw_test_force(void);
int gw_test_startup(void);
int gw_test_health(void);
int gw_test_imu_startup(void);
int test_heartbeat(void);
int main(void) { int failures=0; failures+=gw_test_protocol(); failures+=test_heartbeat(); failures+=gw_test_motor(); failures+=gw_test_core(); failures+=gw_test_force(); failures+=gw_test_startup(); failures+=gw_test_health(); failures+=gw_test_imu_startup(); if(failures) return 1; puts("all native tests PASS"); return 0; }
