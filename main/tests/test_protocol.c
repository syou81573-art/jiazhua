#include "gw_protocol.h"
#include <assert.h>
#include <math.h>
#include <string.h>

static gw_frame_t position_request(void) {
    gw_frame_t f;
    gw_encode_header(&f,GW_BASE_POSITION,1,48,0,65535,10000);
    gw_put_u32(f.data+8,123); gw_put_u32(f.data+12,14000);
    f.data[16]=21; f.data[17]=1;
    gw_put_f32(f.data+18,0.5f); gw_put_f32(f.data+22,0.0f);
    gw_put_f32(f.data+26,1.0f); gw_put_f32(f.data+30,2.0f); gw_put_f32(f.data+34,2.0f);
    return f;
}

int gw_test_protocol(void) {
    uint8_t bytes[8];
    uint64_t time;
    gw_put_u64(bytes,UINT64_C(0xFEDCBA9876543210));
    assert(bytes[0]==0x10 && bytes[7]==0xFE && gw_get_u64(bytes)==UINT64_C(0xFEDCBA9876543210));
    gw_put_f32(bytes,-12.5f); assert(bytes[3]==0xC1 && gw_get_f32(bytes)==-12.5f);
    assert(gw_unwrap_time(20,UINT64_C(0xFFFFFFF0),&time) && time==UINT64_C(0x100000014));
    assert(gw_unwrap_time(0xFFFFFFF0,UINT64_C(0x100000014),&time) && time==UINT64_C(0xFFFFFFF0));
    assert(!gw_unwrap_time(0x80000000,0,&time));
    assert(!gw_unwrap_time(0xFFFFFFFF,0,&time));
    assert(!gw_unwrap_time(0,UINT64_MAX,&time));

    gw_report_t r; memset(&r,0,sizeof(r));
    r.stream=GW_IMU; r.report_seq=0xABCD; r.new_sample_count=32;
    r.sample.meta.sample_us=UINT64_C(0x100001234); r.sample.meta.flags=GW_VALID|GW_TIME_APPROX;
    r.sample.meta.valid_mask=0x7f; r.sample.meta.cfg_revision=0x12345678; r.sample.meta.sample_seq=99;
    r.sample.value.imu.a[0]=-1234567; r.sample.value.imu.g[2]=12345; r.sample.value.imu.temp=-100;
    gw_frame_t f; assert(gw_encode_report(&r,31,0,&f));
    assert(f.id==0x25f && f.len==48 && f.fd && f.brs && !f.extended);
    assert(f.data[0]==0x21 && gw_get_u16(f.data+2)==0xABCD && gw_get_u32(f.data+4)==0x1234);
    assert(gw_get_u32(f.data+8)==(uint32_t)-1234567 && gw_get_u16(f.data+32)==(uint16_t)-100);
    assert(gw_get_u32(f.data+36)==0x12345678 && gw_get_u32(f.data+40)==99 && gw_get_u16(f.data+44)==32);
    assert(f.data[46]==0 && f.data[47]==0);
    assert(!gw_encode_report(&r,0,0,&f) && !gw_encode_report(&r,1,1,&f));

    r.stream=GW_FORCE; r.sample.meta.valid_mask=0x3f;
    for(unsigned i=0;i<6;i++) r.sample.value.force[i]=(float)i+0.25f;
    r.sample.value.force[2]=NAN;
    assert(gw_encode_report(&r,1,0,&f));
    assert(f.len==48 && gw_get_f32(f.data+8)==0.25f && gw_get_f32(f.data+16)==0.0f);
    assert((gw_get_u16(f.data+44)&4)==0 && (f.data[1]&GW_SOURCE_FAULT));
    assert(gw_get_u16(f.data+40)==32 && f.data[42]==0 && f.data[46]==0);

    r.stream=GW_TACT1_ARRAY;
    for(unsigned i=0;i<GW_POINTS*3u;i++) r.sample.value.points[i]=(uint8_t)i;
    for(uint8_t index=0;index<5;index++) {
        assert(gw_encode_report(&r,1,index,&f));
        assert(f.id==0x301 && f.len==64 && f.data[8]==index && f.data[9]==5);
        assert(gw_get_u16(f.data+10)==index*16 && f.data[12]==(index==4?13:16));
        assert(memcmp(f.data+16,r.sample.value.points+index*48,f.data[12]*3)==0);
        for(unsigned offset=16+f.data[12]*3;offset<64;offset++) assert(f.data[offset]==0);
    }
    assert(!gw_encode_report(&r,1,5,&f));
    r.stream=GW_TACT2_ARRAY; assert(gw_encode_report(&r,1,0,&f) && f.id==0x321);
    r.stream=GW_TACT1_SUM; r.sample.value.sum.xyz[0]=0xFE; r.sample.value.sum.status=3;
    assert(gw_encode_report(&r,1,0,&f) && f.id==0x281 && f.len==16 && f.data[8]==0xFE && f.data[11]==3);
    r.stream=GW_TACT2_SUM; assert(gw_encode_report(&r,1,0,&f) && f.id==0x2A1);

    uint16_t base=0;
    gw_motor_command_t command;
    f=position_request();
    assert(gw_decode_host(&f,1,&base)==GW_OK && base==GW_BASE_POSITION);
    assert(gw_decode_motor(&f,1,5000,&command)==GW_OK);
    assert(command.session==123 && command.seq==65535 && command.function==0x110 &&
           command.execute_us==10000 && command.deadline_us==14000);
    assert(gw_decode_motor(&f,1,14000,&command)==GW_EXPIRED);
    f.data[47]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER); f.data[47]=0;
    f.extended=true; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER); f.extended=false;
    f.fd=false; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER); f.fd=true;
    f.brs=false; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER); f.brs=true;
    assert(gw_decode_host(&f,2,&base)==GW_BAD_PARAMETER);
    f.len=64; assert(gw_decode_host(&f,1,&base)==GW_BAD_LENGTH); f.len=48;
    f.data[0]=0x20; assert(gw_decode_host(&f,1,&base)==GW_BAD_VERSION); f.data[0]=0x21;
    f.data[1]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER); f.data[1]=0;
    f.data[17]=0; assert(gw_decode_motor(&f,1,5000,&command)==GW_BAD_PARAMETER); f.data[17]=1;
    gw_put_f32(f.data+18,INFINITY); assert(gw_decode_motor(&f,1,5000,&command)==GW_BAD_PARAMETER);
    f=position_request(); gw_put_u32(f.data+4,0x80001388);
    assert(gw_decode_motor(&f,1,5000,&command)==GW_BAD_PARAMETER);
    f=position_request(); f.id=GW_BASE_MIT+1;
    gw_put_f32(f.data+26,10.0f); gw_put_f32(f.data+30,1.0f); gw_put_f32(f.data+34,0.0f);
    assert(gw_decode_motor(&f,1,5000,&command)==GW_OK && command.function==0x115);

    gw_encode_header(&f,GW_BASE_STOP,0,16,0,1,0);
    assert(gw_decode_host(&f,1,&base)==GW_OK && base==GW_BASE_STOP);
    f.data[10]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    f.data[10]=0; f.data[4]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    gw_encode_header(&f,GW_BASE_ARM,1,32,0,1,0); f.data[16]=3; gw_put_u16(f.data+18,5000);
    assert(gw_decode_host(&f,1,&base)==GW_OK);
    f.data[16]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    f.data[16]=5; f.data[24]=1; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    gw_encode_header(&f,GW_BASE_CONFIG_REQ,1,32,0,1,0);
    assert(gw_decode_host(&f,1,&base)==GW_OK);
    f.data[10]=2; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    f.data[10]=0; f.data[11]=4; assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    f.data[11]=2; gw_put_f32(f.data+16,NAN); assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    gw_encode_header(&f,GW_BASE_HEARTBEAT,1,32,0,1,0);
    assert(gw_decode_host(&f,1,&base)==GW_BAD_PARAMETER);
    return 0;
}
