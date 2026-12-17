#ifndef BL_UPDATE_PROTOCOL_H
#define BL_UPDATE_PROTOCOL_H
#include <stdint.h>

/* Proposed extension to protocol 0x2B; not implemented in the existing App/GUI. */
#define BL_CAN_REQUEST_BASE  UINT32_C(0x6c0)
#define BL_CAN_RESPONSE_BASE UINT32_C(0x6e0)
#define BL_CAN_FRAME_BYTES 64u
#define BL_CAN_DATA_BYTES 44u
#define BL_APP_ENTER_ACTION 7u
enum {
    BL_CMD_HELLO = 1, BL_CMD_BEGIN = 2, BL_CMD_DATA = 3,
    BL_CMD_END = 4, BL_CMD_STATUS = 5, BL_CMD_ABORT = 6, BL_CMD_REBOOT = 7
};
enum {
    BL_STATUS_OK = 0, BL_STATUS_BUSY = 1, BL_STATUS_BAD_FORMAT = 2,
    BL_STATUS_BAD_SESSION = 3, BL_STATUS_BAD_OFFSET = 4,
    BL_STATUS_BAD_IMAGE = 5, BL_STATUS_FLASH_ERROR = 6,
    BL_STATUS_NOT_ALLOWED = 7, BL_STATUS_NOT_IMPLEMENTED = 8
};
/* Mode wire values match BL_RECOVERY/BL_RUN_APP/BL_UPDATE in bl_core.h. */
enum { BL_DL_IDLE = 0, BL_DL_ERASING = 1, BL_DL_RECEIVING = 2,
       BL_DL_VERIFYING = 3, BL_DL_READY = 4, BL_DL_ERROR = 5 };
enum {
    BL_APP_KEY_VERSION = 0x380, BL_APP_KEY_SLOT = 0x381,
    BL_APP_KEY_IMAGE_ID = 0x382, BL_APP_KEY_CONFIRMED = 0x383,
    BL_APP_KEY_BOOT_VERSION = 0x384, BL_APP_KEY_CONFIRMED_SLOT = 0x385,
    BL_APP_KEY_CANDIDATE_SLOT = 0x386, BL_APP_KEY_BOOT_PHASE = 0x387
};
/* All frames exactly 64 bytes, zero-padded, standard CAN FD + BRS.
 * 0: u8 version=0x2B; 1: flags=0; 2: u16 sequence; 4: u32 sender_us
 * 8: u8 command; 9: u8 status (request=0); 10: u16 payload_length<=44
 * 12: u32 session; 16: u32 offset; 20..63: payload
 * DATA offset is relative to raw App byte 0, NOT a Flash address.
 * Every response echoes sequence/command and reports next expected offset.
 * BEGIN payload: nine u32 values in this order:
 * product, version, length, payload_crc, load, entry, config_format,
 * minimum_boot_version, header_crc. Header magic/format/flags/commit are fixed.
 * Non-DATA request offset must be zero; no broadcast updates.
 * HELLO/STATUS response payload: ten u32 values:
 * boot_version, mode, phase, confirmed_slot, candidate_slot, target_slot,
 * next_offset, image_length, last_error, download_image_id.
 * HELLO preserves the current session. Successful ABORT rotates it; keep the last
 * ABORT request/response to answer retransmission without rotating it again.
 */
typedef struct {
    uint32_t session, target_slot, next_offset, image_length;
    uint32_t image_crc, image_id;
    unsigned phase; /* IDLE / ERASING / RECEIVING / VERIFYING / READY / ERROR */
} bl_download_t;
/* Decoder, duplicate handling and Flash writer remain TODO; see design document. */
#endif
