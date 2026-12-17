#ifndef GW_FORCE_PROFILE_H
#define GW_FORCE_PROFILE_H
/* Verified captures/force500_live_20261214_193604: 115200 8N1,
 * 0x019A=2 selects 500 Hz; 20 4E + six LE int16 + Modbus CRC.
 * Attach to an existing stream; otherwise issue this volatile start request. */
#define GW_FORCE_PROFILE_INITIALIZER { GW_FORCE_PROFILE_CONFIRMED, false, 16, 2, \
    {0x20,0x4e}, {2,4,6,8,10,12}, {0.01f,0.01f,0.01f,0.001f,0.001f,0.001f}, \
    0, 14, 14, 11, {1,0x10,1,0x9a,0,1,2,0,2,0x2a,0xab}, true, 2, GW_FT_FORMAT_S16_LE }
/* Manual section 3.3.1, printed pp.9-10: 20 4E, six signed int16 LE,
 * force /100 N, torque /1000 N.m, CRC16/MODBUS of bytes 0..13, CRC LE.
 * Explicitly select this receive-only profile only for that documented mode;
 * no startup request, rate claim, automatic detection, tare or NVM action. */
#define GW_FORCE_MANUAL_INT16_PROFILE_INITIALIZER { true, false, 16, 2, \
    {0x20,0x4e}, {2,4,6,8,10,12}, {0.01f,0.01f,0.01f,0.001f,0.001f,0.001f}, \
    0, 14, 14, 0, {0}, false, 0, GW_FT_FORMAT_S16_LE }
#endif
