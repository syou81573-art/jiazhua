#include "gw_heartbeat.h"
#include "gw_protocol.h"
#include <assert.h>
#include <string.h>

static void reject_unchanged(gw_frame_t *out,uint8_t node,
                              const gw_heartbeat_snapshot_t *state) {
    gw_frame_t before;
    memcpy(&before,out,sizeof(before));
    assert(!gw_encode_heartbeat(out,node,1,1000,state));
    assert(memcmp(out,&before,sizeof(before))==0);
}

int test_heartbeat(void) {
    static const uint8_t expected[20]={
        0x27,0x00,0xcd,0xab,0x88,0x77,0x66,0x55,
        0x78,0x56,0x34,0x12,0xef,0xcd,0xab,0x00,
        0xa5,0x11,0x01,0x01
    };
    gw_heartbeat_snapshot_t state;
    memset(&state,0,sizeof(state));
    state.boot_id=UINT32_C(0x12345678); state.uptime_ms=UINT32_C(0x00abcdef);
    state.ready_mask=0xa5; state.runtime_state=GW_HEARTBEAT_RUNTIME_READY;
    state.motor_state=GW_HEARTBEAT_MOTOR_ACTIVE; state.fault_mask=0x101;
    gw_frame_t frame;
    memset(&frame,0xff,sizeof(frame));
    assert(gw_encode_heartbeat(&frame,1,0xabcd,UINT64_C(0x1122334455667788),&state));
    assert(frame.id==0x701 && frame.len==20 && !frame.extended && frame.fd && frame.brs);
    assert(frame.time_us==UINT64_C(0x1122334455667788));
    assert(memcmp(frame.data,expected,sizeof(expected))==0);
    for(unsigned i=20;i<sizeof(frame.data);i++) assert(frame.data[i]==0);
    assert(GW_HEARTBEAT_PERIOD_US==100000u);

    /* Every defined combination keeps the two enum values independent. */
    for(uint8_t runtime=0;runtime<=2;runtime++) {
        for(uint8_t motor=0;motor<=3;motor++) {
            state.runtime_state=runtime; state.motor_state=motor;
            assert(gw_encode_heartbeat(&frame,31,0,0,&state));
            assert(frame.id==0x71f && frame.data[17]==(uint8_t)((motor<<4)|runtime));
            assert((frame.data[17]&0x0fu)==runtime && (frame.data[17]>>4)==motor);
        }
    }

    state.boot_id=UINT32_MAX; state.uptime_ms=UINT32_MAX;
    state.ready_mask=UINT8_MAX; state.fault_mask=0x1ff;
    assert(gw_encode_heartbeat(&frame,31,UINT16_MAX,UINT64_MAX,&state));
    assert(gw_get_u16(frame.data+2)==UINT16_MAX && gw_get_u32(frame.data+4)==UINT32_MAX);
    assert(gw_get_u32(frame.data+8)==UINT32_MAX && gw_get_u32(frame.data+12)==UINT32_MAX);
    assert(frame.data[16]==0xff && frame.data[18]==0xff && frame.data[19]==0x01);
    assert(frame.time_us==UINT64_MAX);
    memset(&state,0,sizeof(state));
    assert(gw_encode_heartbeat(&frame,1,0,UINT64_C(0x100000000),&state));
    assert(gw_get_u16(frame.data+2)==0 && gw_get_u32(frame.data+4)==0);
    assert(frame.time_us==UINT64_C(0x100000000));
    for(unsigned i=8;i<20;i++) assert(frame.data[i]==0);
    assert(gw_encode_heartbeat(&frame,1,0,0,&state) && frame.time_us==0);

    /* Bit 8 is a defined fault bit; bits 9..15 must never enter the wire frame. */
    state.fault_mask=0x100;
    assert(gw_encode_heartbeat(&frame,1,0,0,&state));
    assert(frame.data[18]==0 && frame.data[19]==1);
    for(unsigned bit=9;bit<16;bit++) {
        state.fault_mask=(uint16_t)(1u<<bit);
        reject_unchanged(&frame,1,&state);
    }
    state.fault_mask=0;
    reject_unchanged(&frame,0,&state);
    reject_unchanged(&frame,32,&state);
    reject_unchanged(&frame,255,&state);
    state.runtime_state=3; reject_unchanged(&frame,1,&state);
    state.runtime_state=255; reject_unchanged(&frame,1,&state);
    state.runtime_state=0; state.motor_state=4; reject_unchanged(&frame,1,&state);
    state.motor_state=255; reject_unchanged(&frame,1,&state);
    state.motor_state=0;
    reject_unchanged(&frame,1,NULL);
    assert(!gw_encode_heartbeat(NULL,1,0,0,&state));

    /* Adding the heartbeat format must not silently change other frame versions. */
    gw_encode_header(&frame,GW_BASE_EVENT,1,32,0,0,0);
    assert(frame.data[0]==GW_VERSION);
    return 0;
}
