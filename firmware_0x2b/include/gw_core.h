#ifndef GW_CORE_H
#define GW_CORE_H
#include "gw_types.h"
typedef enum { GW_BOOT=0,GW_DIAGNOSTIC_READY=1,GW_SENSOR_READY=2,GW_CONTROL_READY=3,GW_ARMED=4,GW_RUN=5,GW_DEGRADED=6,GW_STOPPING=7,GW_FAULT=8 } gw_runtime_state_t;
typedef struct {
 uint8_t node, motor_node; uint32_t revision, boot_id;
 uint32_t rate_millihz[GW_STREAM_COUNT];
 uint32_t stale_us[GW_STREAM_COUNT], residence_us[GW_STREAM_COUNT];
 uint32_t output_mask,motor_control_mhz,motor_feedback_mhz;
 uint8_t pending_node,soft_enabled;
 char sn[16],pending_sn[16];
 float soft_min,soft_max,max_speed,zero_offset;
} gw_config_t;
typedef struct {
 uint32_t format,rate_millihz[4],output_mask,motor_control_mhz,motor_feedback_mhz;
 uint32_t node,soft_enabled;
 char sn[16];
 float soft_min,soft_max,max_speed,zero_offset;
} gw_persist_t;
extern gw_config_t gw_config;
extern gw_stats_t gw_stats;
void gw_config_defaults(uint32_t boot_id);
void gw_config_export(const gw_config_t *cfg,gw_persist_t *out);
void gw_config_apply_persist(const gw_persist_t *in,bool boot);
void gw_config_committed(const gw_config_t *candidate,uint64_t now);
void gw_config_saved(const gw_persist_t *saved);
uint8_t gw_config_reboot_node(void);
uint32_t gw_config_status(void);
bool gw_config_sn_valid(const char sn[16]);
void gw_store_init(void);
bool gw_store_update(uint8_t stream,const gw_sample_t *sample);
bool gw_store_copy(uint8_t stream,gw_sample_t *out);
bool gw_store_meta(uint8_t stream,gw_sample_meta_t *out);
void gw_store_fault(uint8_t stream,bool fault);
void gw_store_invalidate(void);
void gw_report_init(uint64_t now);
void gw_report_reconfigure(uint64_t now);
void gw_report_run_due(uint64_t now);
typedef enum { GW_REPORT_ACCEPTED, GW_REPORT_REPLACED, GW_REPORT_DISABLED } gw_mail_result_t;
void gw_mailbox_init(void);
gw_mail_result_t gw_mailbox_publish(const gw_report_t *report);
bool gw_mailbox_take(uint8_t stream,gw_report_t *out);
void gw_mailbox_clear(void);
void gw_mailbox_enable(bool enable);
void gw_startup_init(uint64_t now);
void gw_startup_step(uint64_t now);
uint32_t gw_ready_mask(void);
uint32_t gw_fault_mask(void);
gw_runtime_state_t gw_runtime_state(void);
bool gw_control_ready(uint64_t now);
void gw_app_init(uint32_t boot_id,uint64_t now);
void gw_app_step(uint64_t now);
void gw_app_receive_can0(const gw_frame_t *frame,uint64_t now);
/* A BSP-detected loss cannot silently disappear behind the most recent sample. */
void gw_app_rx_overflow(unsigned bus);
void gw_app_sensor_error(uint8_t stream);
#endif
