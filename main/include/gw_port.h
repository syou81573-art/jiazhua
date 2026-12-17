#ifndef GW_PORT_H
#define GW_PORT_H
#include "gw_types.h"
#include "gw_startup.h"
/* Single-core COMM task owns application state; SENSOR owns acquisition.
 * These enter/leave hooks protect a short complete copy, never an I/O wait. */
typedef uintptr_t gw_irq_key_t;
gw_irq_key_t gw_port_lock(void);
void gw_port_unlock(gw_irq_key_t key);
uint64_t gw_port_now_us(void);
bool gw_port_init(void);
uint32_t gw_port_boot_id(void);
/* 1 accepted, 0 busy, -1 fault. Only one hardware frame per bus is outstanding. */
int gw_port_can_send(unsigned bus, const gw_frame_t *frame);
/* 1 completed, 0 pending/idle, -1 error; supplies actual hardware completion time. */
int gw_port_can_tx_poll(unsigned bus, uint64_t *completed_us);
bool gw_port_can_cancel(unsigned bus); /* true only once no pending HW reference */
bool gw_port_can_receive(unsigned bus, gw_frame_t *out);
bool gw_port_can_healthy(unsigned bus);
void gw_port_service(void);
/* COMM-only: transfer BSP counters to business logic. */
void gw_port_drain_diagnostics(void);
void gw_port_publish_motor_budget(uint64_t now_us, uint32_t budget_us);
uint32_t gw_port_sensor_budget_us(uint64_t now_us);
bool gw_port_watchdog_start(void);
void gw_port_watchdog_feed(void);
/* Returns a completed, valid sample; no generated/simulated data on real board. */
bool gw_port_sensor_take(uint8_t stream, gw_sample_t *out);
/* startup: 0 pending, 1 verified stream, -1 failed/unverified. */
int gw_port_sensor_probe(uint8_t stream);
bool gw_port_sensor_boot(uint8_t stream, gw_device_status_t *out);
void gw_port_idle(void);
#endif
