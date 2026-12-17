#ifndef GW_HEMM_IDENTITY_H
#define GW_HEMM_IDENTITY_H
#include "gw_types.h"
#define GW_HEMM_IDENTITY 0x1e0u
typedef struct {
    uint64_t rx_us;
    uint32_t application_version, boot_version, board_id;
    uint8_t region, application_valid, uid[12], node;
    bool valid;
} gw_hemm_identity_t;
void gw_hemm_identity_request(gw_frame_t *frame, uint8_t node);
bool gw_hemm_decode_identity(const gw_frame_t *frame, uint8_t node, gw_hemm_identity_t *out);
/* COMM-owned snapshot. A syntactically valid boot-region reply is diagnostic
 * evidence, but does not authorize motion. */
bool gw_motor_identity(gw_hemm_identity_t *out);
#endif
