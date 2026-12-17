#include "ft_stream.h"
#include "gw_sensor_drivers.h"
#include "gw_board_io.h"
#include "gw_protocol.h"
#include "fake_force_io.h"
#include <assert.h>
#include <math.h>
#include <float.h>
#include <string.h>

/* Artificial test framing, never a claim about the unconfirmed device format. */
static gw_ft_profile_t fixture_profile(bool big_endian) {
    gw_ft_profile_t p; memset(&p,0,sizeof(p));
    p.verified=true; p.float_big_endian=big_endian;
    p.frame_length=29; p.prefix_length=3; p.prefix[0]=0xA5; p.prefix[1]=0x5A; p.prefix[2]=0x18;
    for(unsigned i=0;i<6;i++) { p.axis_offset[i]=(uint8_t)(3+4*i); p.axis_scale[i]=1.0f; }
    p.crc_begin=0; p.crc_length=27; p.crc_offset=27;
    return p;
}
static void fixture_crc(uint8_t *frame) { gw_put_u16(frame+27,gw_ft_modbus_crc(frame,27)); }
static void fixture_frame(const gw_ft_profile_t *p,uint8_t frame[29]) {
    memcpy(frame,p->prefix,3);
    for(unsigned i=0;i<6;i++) {
        uint8_t encoded[4]; gw_put_f32(encoded,((float)i-3.0f)*0.5f);
        for(unsigned j=0;j<4;j++) frame[p->axis_offset[i]+j]=encoded[p->float_big_endian?3-j:j];
    }
    fixture_crc(frame);
}
static gw_ft_status_t boot_status(void) { gw_ft_status_t s; gw_ft_stream_status(&s); return s; }
static gw_ft_profile_t cold_profile(void) {
    gw_ft_profile_t p=fixture_profile(false);
    p.allow_cold_start=true; p.max_start_attempts=2;
    p.startup_length=(uint8_t)gw_ft_modbus_start_1000hz(1,p.startup);
    return p;
}
static void fixture_ack(const gw_ft_profile_t *p,uint8_t ack[8]) {
    memcpy(ack,p->startup,6); gw_put_u16(ack+6,gw_ft_modbus_crc(ack,6));
}
static void cold_start_until_tx(const gw_ft_profile_t *p) {
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(p));
    assert(boot_status().stage==GW_FT_LISTEN_EXISTING && fake_force_tx_count==0);
    fake_force_advance(GW_FT_LISTEN_US); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_QUIET_WAIT && fake_force_tx_count==0);
    fake_force_advance(GW_FT_LISTEN_US+GW_FT_QUIET_US); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_START_TX && fake_force_tx_count==1);
    assert(fake_force_last_tx_length==11 && memcmp(fake_force_last_tx,p->startup,11)==0);
}
static void legacy_poll_capture(void) {
    /* Real D45 Modbus polling capture, not a claimed 1000 Hz stream profile:
     * D:/project/jiazhua/captures/force485_retry_20261201_01/summary.json
     * final_diagnostic.last_reply_hex, captured 2026-12-01 at 115200 8N1. */
    const uint8_t raw[29]={1,4,0x18,0xbf,0x0f,0x18,0x59,0x3f,0x11,0x66,0xb1,
        0x3f,0x7b,0x68,0x96,0xba,0xcf,0x59,0x36,0xb9,0xd8,0x99,0xc4,
        0x3c,0xb7,0x93,0xd2,0x70,0x8b};
    const float expected[6]={-0.558965265750885f,0.5679731965065002f,0.9820646047592163f,
        -0.0015819433610886335f,-0.00041313294786959887f,0.022409353405237198f};
    gw_ft_profile_t p=fixture_profile(true); float decoded[6];
    p.prefix[0]=1; p.prefix[1]=4; p.prefix[2]=0x18;
    assert(gw_ft_modbus_crc(raw,27)==0x8b70);
    assert(gw_ft_decode(&p,raw,sizeof(raw),decoded)==1);
    for(unsigned i=0;i<6;i++) assert(decoded[i]==expected[i]);
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(raw,10,1000,87); gw_ft_stream_service(); assert(fake_force_published==0);
    fake_force_feed(raw+10,19,1870,87); gw_ft_stream_service();
    assert(fake_force_published==1 && fake_force_tx_count==0);
    for(unsigned i=0;i<6;i++) assert(fake_force_latest.value.force[i]==expected[i]);
}
static const uint8_t manual_int16_frame[16]={
    0x20,0x4e,0xff,0xff,0x22,0x01,0x01,0x00,
    0x00,0xfe,0x02,0x00,0x00,0x00,0x42,0x3d
};
static void manual_int16_decode_and_stream(void) {
    const float expected[6]={-0.01f,2.90f,0.01f,-0.512f,0.002f,0.0f};
    gw_ft_profile_t p=gw_ft_manual_int16_profile;
    uint8_t frame[16]; float values[6];
    assert(p.verified && p.value_format==GW_FT_FORMAT_S16_LE);
    assert(!p.allow_cold_start && !p.startup_length && gw_ft_profile_valid(&p));
    assert(!gw_ft_profile_valid(&gw_force_profile)); /* 1000 Hz format stays unverified. */
    assert(gw_ft_modbus_crc(manual_int16_frame,14)==0x3d42);
    assert(gw_ft_decode(&p,manual_int16_frame,16,values)==1);
    for(unsigned i=0;i<6;i++) assert(fabsf(values[i]-expected[i])<0.000001f);

    /* Exact int16 range/sign extension and separate force/torque scaling. */
    const int32_t raw[6]={-32768,32767,-1,0,1,-12345};
    memcpy(frame,manual_int16_frame,sizeof(frame));
    for(unsigned i=0;i<6;i++) gw_put_u16(frame+2+2*i,(uint16_t)raw[i]);
    gw_put_u16(frame+14,gw_ft_modbus_crc(frame,14));
    assert(gw_ft_decode(&p,frame,16,values)==1);
    for(unsigned i=0;i<6;i++)
        assert(fabsf(values[i]-(float)raw[i]*(i<3?0.01f:0.001f))<0.000001f);
    for(unsigned i=0;i<6;i++) values[i]=91.0f;
    frame[14]^=1;
    assert(gw_ft_decode(&p,frame,16,values)==-2);
    for(unsigned i=0;i<6;i++) assert(values[i]==91.0f);
    assert(gw_ft_decode(&p,manual_int16_frame,15,values)==-1);
    p.value_format=(gw_ft_value_format_t)99; assert(!gw_ft_profile_valid(&p));
    p=gw_ft_manual_int16_profile; p.axis_offset[1]=3; assert(!gw_ft_profile_valid(&p));
    p=gw_ft_manual_int16_profile; p.axis_offset[5]=13; assert(!gw_ft_profile_valid(&p));

    p=gw_ft_manual_int16_profile;
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(manual_int16_frame,7,1000,20); gw_ft_stream_service();
    assert(fake_force_published==0);
    fake_force_feed(manual_int16_frame+7,9,1140,20); gw_ft_stream_service();
    assert(fake_force_published==1 && fake_force_latest.meta.sample_us==1300);
    assert(boot_status().stage==GW_FT_READY && fake_force_tx_count==0);
    for(unsigned i=0;i<6;i++) assert(fabsf(fake_force_latest.value.force[i]-expected[i])<0.000001f);
    fake_force_feed(manual_int16_frame,16,2000,20);
    fake_force_feed(manual_int16_frame,16,2320,20); gw_ft_stream_service();
    assert(fake_force_published==3 && boot_status().valid_count==3);

    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    const uint8_t noise[]={0x20,0,0xff,0x20};
    memcpy(frame,manual_int16_frame,sizeof(frame)); frame[8]^=1;
    fake_force_feed(noise,sizeof(noise),1000,20);
    fake_force_feed(frame,16,1080,20);
    fake_force_feed(manual_int16_frame,7,1400,20);
    fake_force_feed(manual_int16_frame+8,8,1540,20); /* one dropped byte */
    fake_force_feed(manual_int16_frame,16,1700,20); gw_ft_stream_service();
    assert(fake_force_published==1 && gw_board_diag.force_crc_error>=1 && fake_force_tx_count==0);
}
static void transport_loss_resets_fragments(void) {
    gw_ft_profile_t p=gw_ft_manual_int16_profile;
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(manual_int16_frame,8,1000,20); gw_ft_stream_service();
    gw_ft_stream_transport_loss();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_TRANSPORT);
    /* The intact suffix has a valid CRC only together with the pre-gap prefix.
     * The transport gap is shorter than the normal 10 ms inter-byte timeout. */
    fake_force_feed(manual_int16_frame+8,8,1160,20); gw_ft_stream_service();
    assert(fake_force_published==0);
    fake_force_feed(manual_int16_frame,16,2000,20); gw_ft_stream_service();
    assert(fake_force_published==1 && boot_status().stage==GW_FT_READY && fake_force_tx_count==0);
    fake_force_feed(manual_int16_frame,8,2400,20); gw_ft_stream_service();
    gw_ft_stream_transport_loss();
    fake_force_feed(manual_int16_frame+8,8,2560,20); gw_ft_stream_service();
    assert(fake_force_published==1 && boot_status().stage==GW_FT_FAILED);
    fake_force_feed(manual_int16_frame,16,3000,20); gw_ft_stream_service();
    assert(fake_force_published==2 && fake_force_latest.meta.ready && boot_status().stage==GW_FT_READY);

    /* A loss cannot authorize unknown framing or cold takeover after silence. */
    fake_force_io_reset(); gw_ft_stream_init(); gw_ft_stream_transport_loss();
    assert(boot_status().stage==GW_FT_UNVERIFIED && boot_status().error==GW_FT_ERROR_PROFILE);
    fake_force_feed(manual_int16_frame,16,1000,20); gw_ft_stream_service();
    assert(fake_force_published==0 && fake_force_tx_count==0);
    p=cold_profile(); fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    gw_ft_stream_transport_loss(); fake_force_advance(1000000); gw_ft_stream_service();
    assert(boot_status().error==GW_FT_ERROR_TRANSPORT && fake_force_tx_count==0);

    /* A partial command ACK cannot bridge a loss or permit retries/readiness. */
    uint8_t ack[8], frame[29]; fixture_ack(&p,ack); fixture_frame(&p,frame);
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fake_force_feed(ack,4,107100,20); gw_ft_stream_service();
    gw_ft_stream_transport_loss();
    fake_force_feed(ack+4,4,107180,20);
    fake_force_feed(frame,29,108000,20); gw_ft_stream_service();
    assert(!boot_status().ack_received && boot_status().stage==GW_FT_FAILED);
    assert(boot_status().error==GW_FT_ERROR_TRANSPORT && !fake_force_latest.meta.ready);
    fake_force_advance(1000000); gw_ft_stream_service(); assert(fake_force_tx_count==1);
}
int gw_test_force(void) {
    legacy_poll_capture();
    manual_int16_decode_and_stream();
    transport_loss_resets_fragments();
    const uint8_t known[]={0x01,0x03,0x00,0x00,0x00,0x0A};
    assert(gw_ft_modbus_crc(known,sizeof(known))==0xCDC5);
    assert(gw_ft_modbus_crc((const uint8_t *)"123456789",9)==0x4B37);
    gw_ft_profile_t p=fixture_profile(false);
    uint8_t frame[29], request[13]; float values[6];
    assert(gw_ft_profile_valid(&p));
    for(unsigned endian=0;endian<2;endian++) {
        p.float_big_endian=endian!=0; fixture_frame(&p,frame);
        assert(gw_ft_decode(&p,frame,29,values)==1);
        for(unsigned i=0;i<6;i++) assert(values[i]==((float)i-3.0f)*0.5f);
    }
    p=fixture_profile(false); fixture_frame(&p,frame);
    for(unsigned i=0;i<6;i++) values[i]=99.0f;
    frame[8]^=1; assert(gw_ft_decode(&p,frame,29,values)==-2);
    for(unsigned i=0;i<6;i++) assert(values[i]==99.0f);
    fixture_frame(&p,frame); gw_put_u32(frame+3,0x7FC00000); fixture_crc(frame);
    assert(gw_ft_decode(&p,frame,29,values)==-1 && values[0]==99.0f);
    gw_put_u32(frame+3,0xFF800000); fixture_crc(frame);
    assert(gw_ft_decode(&p,frame,29,values)==-1);
    fixture_frame(&p,frame); frame[0]^=1;
    assert(gw_ft_decode(&p,frame,29,values)==-1);
    assert(gw_ft_decode(&p,frame,28,values)==-1);
    p.verified=false; assert(!gw_ft_profile_valid(&p));
    assert(gw_ft_decode(&p,frame,29,values)==-1);
    p=fixture_profile(false); p.axis_offset[1]=p.axis_offset[0]+1; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.crc_length=28; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.axis_offset[5]=25; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.prefix_length=9; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.axis_scale[0]=0; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.axis_scale[0]=NAN; assert(!gw_ft_profile_valid(&p));
    p=fixture_profile(false); p.axis_scale[0]=-1; p.axis_scale[4]=0.001f;
    fixture_frame(&p,frame);
    assert(gw_ft_decode(&p,frame,29,values)==1 && values[0]==1.5f);
    assert(fabsf(values[4]-0.0005f)<0.0000001f); /* N.mm -> N.m */
    p.axis_scale[0]=FLT_MAX;
    assert(gw_ft_decode(&p,frame,29,values)==-1); /* Finite input and scale, product overflow. */

    assert(gw_ft_modbus_write_float(1,0x1234,2.5f,request)==13);
    assert(request[0]==1 && request[1]==0x10 && request[2]==0x12 && request[3]==0x34);
    assert(request[7]==0x40 && request[8]==0x20 && request[9]==0 && request[10]==0);
    assert(gw_get_u16(request+11)==gw_ft_modbus_crc(request,11));
    assert(gw_ft_modbus_write_float(0,0x1234,2.5f,request)==0);
    assert(gw_ft_modbus_write_float(248,0x1234,2.5f,request)==0);
    p=fixture_profile(false); p.startup_length=13; memcpy(p.startup,request,13);
    assert(!gw_ft_profile_valid(&p)); /* Generic register writes are never startup policy. */
    p=cold_profile(); assert(gw_ft_profile_valid(&p));
    p.startup[10]^=1; assert(!gw_ft_profile_valid(&p));
    p.startup_length=1; assert(!gw_ft_profile_valid(&p));
    p=cold_profile(); p.max_start_attempts=0; assert(!gw_ft_profile_valid(&p));
    p=cold_profile(); p.max_start_attempts=3; assert(!gw_ft_profile_valid(&p));
    p=cold_profile(); p.startup_length=0; assert(!gw_ft_profile_valid(&p));

    /* Production default refuses unknown framing even when valid-looking bytes arrive. */
    fake_force_io_reset(); gw_ft_stream_init();
    assert(!gw_ft_stream_profile_ready());
    p=fixture_profile(false); fixture_frame(&p,frame);
    fake_force_feed(frame,29,1000,20); gw_ft_stream_service();
    assert(fake_force_published==0);

    const uint8_t expected_start[]={1,0x10,1,0x9A,0,1,2,0,3,0xEB,0x6B};
    assert(gw_ft_modbus_start_1000hz(1,request)==11);
    assert(memcmp(request,expected_start,11)==0);
    assert(gw_ft_modbus_start_1000hz(0,request)==0);

    /* Actual streaming service: arbitrary transport splits, no premature publish. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    p.prefix[0]=0; /* Init takes an owned copy; subsequent caller edits have no effect. */
    fake_force_feed(frame,11,1000,20); gw_ft_stream_service();
    assert(fake_force_published==0);
    fake_force_feed(frame+11,18,1220,20); gw_ft_stream_service();
    assert(fake_force_published==1 && fake_force_latest.meta.sample_us==1560);
    assert(fake_force_latest.meta.valid_rx_count==1 && fake_force_latest.meta.sample_seq==1);
    assert(fake_force_latest.value.force[0]==-1.5f && fake_force_latest.meta.flags==(GW_VALID|GW_TIME_APPROX));

    p=fixture_profile(false); fixture_frame(&p,frame);
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(frame,29,1000,20); fake_force_feed(frame,29,1580,20);
    gw_ft_stream_service();
    assert(fake_force_published==2 && fake_force_latest.meta.valid_rx_count==2);

    /* A dropped byte/corrupt frame is rejected; scan resynchronizes to next prefix. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    const uint8_t noise[]={0,0xff,0xA5,0};
    fake_force_feed(noise,4,1000,20);
    fake_force_feed(frame,10,1080,20); fake_force_feed(frame+11,18,1280,20);
    fake_force_feed(frame,29,1640,20); gw_ft_stream_service();
    assert(fake_force_published==1 && gw_board_diag.force_crc_error>=1);

    /* CRC-valid NaN never publishes or poisons the next complete sample. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    gw_put_u32(frame+3,0x7FC00000); fixture_crc(frame);
    fake_force_feed(frame,29,1000,20);
    fixture_frame(&p,frame); fake_force_feed(frame,29,1580,20);
    gw_ft_stream_service();
    assert(fake_force_published==1 && gw_board_diag.force_bad_frame==1);

    /* A long inter-byte gap discards the incomplete prior frame. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(frame,15,1000,20); gw_ft_stream_service();
    fake_force_feed(frame+15,14,20000,20); gw_ft_stream_service();
    assert(fake_force_published==0);
    fake_force_feed(frame,29,30000,20); gw_ft_stream_service();
    assert(fake_force_published==1);

    /* Bounded work still resumes partial frames on the next service call. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    for(unsigned i=0;i<9;i++) fake_force_feed(frame,29,1000+i*580,20);
    gw_ft_stream_service(); assert(fake_force_published==8);
    gw_ft_stream_service(); assert(fake_force_published==9);

    /* RX can attach even when the transmitter is unavailable: hot HPM restart
     * never sends a configuration command into an existing stream. */
    p=cold_profile(); fixture_frame(&p,frame);
    fake_force_io_reset(); fake_force_tx_allowed=false;
    assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(frame,29,1000,20); gw_ft_stream_service();
    assert(fake_force_published==1 && fake_force_tx_count==0 && boot_status().stage==GW_FT_READY);
    assert(boot_status().valid_count==1 && boot_status().last_valid_us==1560);
    fake_force_advance(200000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_STREAM_TIMEOUT);
    fake_force_feed(frame,29,201000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_READY && fake_force_tx_count==0); /* passive recovery */

    /* No startup request is inferred from a verified receive-only profile. */
    p=fixture_profile(false); fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_advance(GW_FT_LISTEN_US); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_COLD_DISABLED && fake_force_tx_count==0);

    /* Unknown traffic prevents DE assertion even after that traffic pauses. */
    p=cold_profile(); fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_feed(noise,sizeof(noise),10000,20); gw_ft_stream_service();
    fake_force_advance(100000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_BUS_ACTIVITY);
    fake_force_advance(1000000); gw_ft_stream_service(); assert(fake_force_tx_count==0);

    /* A bus byte arriving between listen and planned TX also prevents takeover. */
    fake_force_io_reset(); assert(gw_ft_stream_init_profile(&p));
    fake_force_advance(100000); gw_ft_stream_service();
    fake_force_feed(noise,sizeof(noise),104999,1); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && fake_force_tx_count==0);

    /* Cold boot waits for real TX completion, matching ACK and measurement.
     * ACK parsing is independent; ACK alone never publishes sensor data. */
    uint8_t ack[8]; p=cold_profile(); fixture_ack(&p,ack); fixture_frame(&p,frame);
    cold_start_until_tx(&p);
    fake_force_advance(106000); gw_ft_stream_service(); assert(boot_status().stage==GW_FT_START_TX);
    fake_force_tx_complete(1,107000); gw_ft_stream_service(); assert(boot_status().stage==GW_FT_WAIT_VALID);
    fake_force_feed(ack,3,107100,20); gw_ft_stream_service(); assert(!boot_status().ack_received);
    fake_force_feed(ack+3,5,107160,20); gw_ft_stream_service();
    assert(boot_status().ack_received && fake_force_published==0 && boot_status().stage==GW_FT_WAIT_VALID);
    fake_force_feed(frame,29,108000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_READY && fake_force_latest.meta.ready && fake_force_tx_count==1);

    /* Measurement cannot impersonate the command acknowledgement. */
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fake_force_feed(frame,29,108000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_WAIT_VALID && !fake_force_latest.meta.ready && !boot_status().ack_received);
    fake_force_advance(157000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_ACK_TIMEOUT && fake_force_tx_count==1);

    /* CRC-valid ACK to a different register is an explicit failure. */
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fixture_ack(&p,ack); ack[3]^=1; gw_put_u16(ack+6,gw_ft_modbus_crc(ack,6));
    fake_force_feed(ack,8,108000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_BAD_ACK);
    fake_force_feed(frame,29,109000,20); gw_ft_stream_service();
    assert(!fake_force_latest.meta.ready && fake_force_tx_count==1);

    /* Modbus exception is distinct from a CRC error or a measurement. */
    uint8_t exception[5]={1,0x90,2,0,0}; gw_put_u16(exception+3,gw_ft_modbus_crc(exception,3));
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fake_force_feed(exception,5,108000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_EXCEPTION && boot_status().exception_code==2);

    /* A corrupt ACK never arms the stream. A late ACK never extends its deadline. */
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fixture_ack(&p,ack); ack[7]^=1; fake_force_feed(ack,8,108000,20); gw_ft_stream_service();
    assert(!boot_status().ack_received);
    fixture_ack(&p,ack); fake_force_feed(ack,8,158000,20); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_ACK_TIMEOUT);

    /* No ACK and no traffic allow one bounded retry, with a new quiet window. */
    cold_start_until_tx(&p); fake_force_tx_complete(1,107000); gw_ft_stream_service();
    fake_force_advance(157000); gw_ft_stream_service(); assert(boot_status().stage==GW_FT_QUIET_WAIT);
    fake_force_advance(161999); gw_ft_stream_service(); assert(fake_force_tx_count==1);
    fake_force_advance(162000); gw_ft_stream_service(); assert(fake_force_tx_count==2 && boot_status().retries==1);
    fake_force_tx_complete(1,164000); gw_ft_stream_service();
    fake_force_advance(214000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_ACK_TIMEOUT);
    fake_force_advance(1000000); gw_ft_stream_service(); assert(fake_force_tx_count==2);

    /* Unknown completion cannot cause overlapping retries; BSP owns DE timeout. */
    cold_start_until_tx(&p); fake_force_advance(135000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_TX && fake_force_tx_count==1);

    /* A terminal TX error may retry only once and only on an idle RX bus. */
    cold_start_until_tx(&p); fake_force_tx_complete(-1,107000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_QUIET_WAIT);
    fake_force_advance(112000); gw_ft_stream_service(); assert(fake_force_tx_count==2);
    fake_force_tx_complete(-1,113000); gw_ft_stream_service();
    assert(boot_status().stage==GW_FT_FAILED && boot_status().error==GW_FT_ERROR_TX);

    assert(!gw_ft_stream_init_profile(NULL));
    assert(boot_status().stage==GW_FT_UNVERIFIED);
    return 0;
}
