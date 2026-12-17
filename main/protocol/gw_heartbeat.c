#include "gw_heartbeat.h"
#include "gw_protocol.h"

bool gw_encode_heartbeat(gw_frame_t *out,uint8_t node,uint16_t seq,uint64_t now_us,
                         const gw_heartbeat_snapshot_t *state) {
    if(!out || !state || node<1 || node>31 ||
       state->runtime_state>GW_HEARTBEAT_RUNTIME_FAULT ||
       state->motor_state>GW_HEARTBEAT_MOTOR_FAULT ||
       (state->fault_mask&~GW_HEARTBEAT_FAULT_MASK)) return false;

    gw_encode_header(out,GW_BASE_HEARTBEAT,node,GW_HEARTBEAT_LENGTH,0,seq,(uint32_t)now_us);
    out->data[0]=GW_HEARTBEAT_VERSION;
    out->time_us=now_us;
    gw_put_u32(out->data+8,state->boot_id);
    gw_put_u32(out->data+12,state->uptime_ms);
    out->data[16]=state->ready_mask;
    out->data[17]=(uint8_t)((state->motor_state<<4)|state->runtime_state);
    gw_put_u16(out->data+18,state->fault_mask);
    return true;
}
