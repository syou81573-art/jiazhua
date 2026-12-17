#include "force.h"
#include "gw_port.h"
#include "gw_board_io.h"
#include "gw_sensor_drivers.h"
#include <string.h>

static float offset[6];
static uint8_t zero_state; /* 0 idle, 1 requested, 2 complete, 3 failed, 4 applying */
static uint64_t zero_requested_us;

void gw_force_init(void)
{
    memset(offset, 0, sizeof(offset));
    zero_state = 0;
    gw_ft_stream_init();
}
bool gw_force_zero_request(void)
{
    gw_irq_key_t key = gw_port_lock();
    if (zero_state) { gw_port_unlock(key); return false; }
    zero_requested_us = gw_port_now_us();
    zero_state = 1;
    gw_port_unlock(key);
    return true;
}
int gw_force_zero_poll(void)
{
    gw_irq_key_t key = gw_port_lock();
    int result = zero_state == 2 ? 1 : zero_state == 3 ? -1 : 0;
    if (result) zero_state = 0;
    gw_port_unlock(key);
    return result;
}
void gw_force_publish(const gw_sample_t *sample)
{
    gw_sample_t output = *sample;
    gw_irq_key_t key = gw_port_lock();
    bool apply = zero_state == 1 && sample->meta.ready &&
        (sample->meta.flags & GW_VALID) && sample->meta.sample_us >= zero_requested_us;
    if (apply) {
        memcpy(offset, sample->value.force, sizeof(offset));
        zero_state = 4;
    }
    gw_port_unlock(key);
    for (unsigned i = 0; i < 6; ++i) output.value.force[i] -= offset[i];
    gw_board_sensor_publish(GW_FORCE, &output);
    if (apply) {
        key = gw_port_lock();
        zero_state = 2;
        gw_port_unlock(key);
    }
}
void gw_force_service(uint64_t now_us)
{
    gw_ft_stream_service();
    gw_irq_key_t key = gw_port_lock();
    if (zero_state == 1 && now_us >= zero_requested_us &&
        now_us - zero_requested_us >= 100000u) zero_state = 3;
    gw_port_unlock(key);
}
