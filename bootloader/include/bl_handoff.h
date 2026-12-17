#ifndef BL_HANDOFF_H
#define BL_HANDOFF_H
#include "bl_layout.h"

/* Proposed 64-byte little-endian mailbox. Both linker scripts must reserve it.
 * Do not place it in ordinary BSS. Encoder/decoder and App hook remain TODO. */
#define BL_HANDOFF_MAGIC UINT32_C(0x31485a4a) /* JZH1 */
enum {
    BL_HO_MAGIC = 0, BL_HO_FORMAT = 4,
    BL_HO_SLOT = 8, BL_HO_IMAGE_ID = 12,
    BL_HO_TRIAL = 16, BL_HO_STATE_GENERATION = 20,
    BL_HO_NODE = 24, BL_HO_BOOT_VERSION = 28, BL_HO_APP_VERSION = 32,
    /* reserved zero: 36..55 */
    BL_HO_CRC = 56, BL_HO_COMMIT = 60
};
#endif
