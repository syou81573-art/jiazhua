#include "gw_hemm_identity.h"
#include "gw_protocol.h"
#include <string.h>

void gw_hemm_identity_request(gw_frame_t *frame, uint8_t node)
{
    memset(frame, 0, sizeof(*frame));
    frame->id = ((uint32_t)GW_HEMM_IDENTITY << 8) | node;
    frame->extended = frame->fd = true;
    frame->len = 8; /* Empty payload N=0; legal native CAN FD padding. */
}

bool gw_hemm_decode_identity(const gw_frame_t *frame, uint8_t node, gw_hemm_identity_t *out)
{
    gw_hemm_identity_t identity;
    if (!frame || !out || !node || node == 255 || !frame->extended || !frame->fd || frame->brs ||
        frame->id != (((uint32_t)GW_HEMM_IDENTITY + 0x100u) << 8 | node) ||
        (frame->len != 32 && frame->len != 48 && frame->len != 64) || frame->data[0] != 27 ||
        frame->data[27] != node || frame->data[13] > 1 || frame->data[14] > 1) return false;
    memset(&identity, 0, sizeof(identity));
    identity.application_version = gw_get_u32(frame->data + 1);
    identity.boot_version = gw_get_u32(frame->data + 5);
    identity.board_id = gw_get_u32(frame->data + 9);
    identity.region = frame->data[13];
    identity.application_valid = frame->data[14];
    memcpy(identity.uid, frame->data + 15, 12);
    identity.node = frame->data[27];
    identity.rx_us = frame->time_us;
    identity.valid = true;
    *out = identity;
    return true;
}
