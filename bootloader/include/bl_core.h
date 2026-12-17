#ifndef BL_CORE_H
#define BL_CORE_H
#include "bl_layout.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    /* Calls complete only when NOR is idle; program splits across page boundaries.
     * Implementations must execute entirely in RAM/ROM, with bounded timeouts. */
    bool (*read)(uint32_t offset, void *out, size_t length);
    bool (*erase_sector)(uint32_t offset);
    bool (*program)(uint32_t offset, const void *data, size_t length);
} bl_flash_ops_t;

typedef struct {
    uint32_t version, payload_size, payload_crc, header_crc;
} bl_image_t;
typedef struct { bool valid; bl_image_t image; } bl_slot_info_t;
enum { BL_STABLE = 0, BL_READY = 1, BL_TRIAL = 2 };
enum { BL_REQUEST_UPDATE = 1 };
typedef struct {
    uint32_t generation;
    uint32_t confirmed_slot, confirmed_id;
    uint32_t candidate_slot, candidate_id;
    uint32_t phase, flags, node;
} bl_state_t;
enum { BL_RECOVERY = 0, BL_RUN_APP = 1, BL_UPDATE = 2 };
typedef struct {
    unsigned mode;
    uint32_t slot, fallback_slot;
    bool write_state;
    bl_state_t next;
} bl_decision_t;

uint32_t bl_get_le32(const uint8_t *p);
void bl_put_le32(uint8_t *p, uint32_t v);
uint32_t bl_crc32_update(uint32_t accumulator, const void *data, size_t size);
uint32_t bl_crc32(const void *data, size_t size);
bool bl_image_decode(const uint8_t raw[BL_RECORD_SIZE], bl_image_t *image);
bool bl_image_verify(const bl_flash_ops_t *flash, uint32_t slot, bl_slot_info_t *info);
bool bl_state_decode(const uint8_t raw[BL_RECORD_SIZE], bl_state_t *state);
bool bl_state_encode(const bl_state_t *state, uint8_t raw[BL_RECORD_SIZE], bool committed);
/* -1 means no unambiguous valid record. Equal generation but different bytes fails. */
int bl_state_select(const uint8_t a[BL_RECORD_SIZE], const uint8_t b[BL_RECORD_SIZE], bl_state_t *state);
/* Alternates sectors; increments generation itself. current_index=-1 is recovery provisioning. */
bool bl_state_store(const bl_flash_ops_t *flash, int current_index,
                    const bl_state_t *current, bl_state_t *next, int *new_index);
/* No writes or jumps here. Caller must persist decision.next before trying candidate. */
bl_decision_t bl_boot_decide(const bl_state_t *state, const bl_slot_info_t slots[2]);
bool bl_make_confirmation(const bl_state_t *current, uint32_t running_slot,
                          uint32_t running_image_id, bl_state_t *next);
/* Only the inactive slot is eligible for the update writer. Always excludes Boot/NV/state. */
bool bl_update_range_allowed(uint32_t target_slot, uint32_t confirmed_slot,
                             uint32_t offset, size_t length);
#endif
