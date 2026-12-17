#ifndef GW_FORCE_PROFILE_H
#define GW_FORCE_PROFILE_H
/* The manual confirms a 16-byte active-upload S16_LE frame and its example CRC.
 * It separately labels the 1000 Hz mode as float while the active-frame text
 * says int16. This does not establish the wire layout of that float mode.
 * The default 1000 Hz active-stream framing therefore remains unverified.
 * Supply the documented prefix/offsets/CRC range/axis_scale/startup request here, then set
 * GW_FORCE_PROFILE_CONFIRMED=1. An all-zero/partial profile cannot be enabled.
 * axis_scale is mandatory for each axis: use {1,1,1,1,1,1} only if the verified
 * wire units and signs already match Fx/Fy/Fz in N and Mx/My/Mz in N.m.
 * For torque in N.mm the corresponding scale is 0.001f. Offset order defines
 * axis mapping; negative scales may implement a confirmed sign convention.
 * Set allow_cold_start=true and max_start_attempts=1 (at most 2) only after the
 * exact startup request is confirmed too. Empty startup is passive-only;
 * the driver never synthesizes a command from a receive profile.
 * Even when permitted, boot listens for 100 ms first. Existing valid upload
 * attaches without any command; unknown traffic prevents DE assertion.
 * Cold startup accepts only the documented 0x019A=3 request (1000 Hz), and
 * validates the matching Modbus ACK separately from measurement packets.
 * Do NOT substitute a Modbus 1 Hz polling reply or guess a 28/29-byte frame. */
#define GW_FORCE_PROFILE_INITIALIZER { GW_FORCE_PROFILE_CONFIRMED, false, 0, 0, \
    {0}, {0}, {0}, 0, 0, 0, 0, {0}, false, 0, GW_FT_FORMAT_FLOAT32 }
/* Manual section 3.3.1, printed pp.9-10: 20 4E, six signed int16 LE,
 * force /100 N, torque /1000 N.m, CRC16/MODBUS of bytes 0..13, CRC LE.
 * Explicitly select this receive-only profile only for that documented mode;
 * no startup request, rate claim, automatic detection, tare or NVM action. */
#define GW_FORCE_MANUAL_INT16_PROFILE_INITIALIZER { true, false, 16, 2, \
    {0x20,0x4e}, {2,4,6,8,10,12}, {0.01f,0.01f,0.01f,0.001f,0.001f,0.001f}, \
    0, 14, 14, 0, {0}, false, 0, GW_FT_FORMAT_S16_LE }
#endif
