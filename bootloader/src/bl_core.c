#include "bl_core.h"
#include <string.h>

uint32_t bl_get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
void bl_put_le32(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}
uint32_t bl_crc32_update(uint32_t crc, const void *data, size_t size)
{
    const uint8_t *p = (const uint8_t *)data;
    unsigned i;
    while (size--) {
        crc ^= *p++;
        for (i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((0u - (crc & 1u)) & UINT32_C(0xedb88320));
    }
    return crc;
}
uint32_t bl_crc32(const void *data, size_t size)
{
    return ~bl_crc32_update(UINT32_C(0xffffffff), data, size);
}
static bool record_valid(const uint8_t *raw, uint32_t magic)
{
    return bl_get_le32(raw) == magic && bl_get_le32(raw + 4) == BL_FORMAT_VERSION &&
           bl_get_le32(raw + 60) == BL_COMMIT && bl_get_le32(raw + 56) == bl_crc32(raw, 56);
}
bool bl_image_decode(const uint8_t raw[BL_RECORD_SIZE], bl_image_t *out)
{
    uint32_t size;
    unsigned i;
    if (!raw || !out || !record_valid(raw, BL_IMAGE_MAGIC)) return false;
    size = bl_get_le32(raw + 16);
    if (bl_get_le32(raw + 8) != BL_PRODUCT_ID || size < 4u || size > BL_APP_MAX_SIZE ||
        size > BL_SLOT_SIZE - BL_PAYLOAD_OFFSET ||
        bl_get_le32(raw + 24) != BL_APP_LOAD_ADDR || bl_get_le32(raw + 28) != BL_APP_ENTRY_ADDR ||
        bl_get_le32(raw + 32) != BL_CONFIG_FORMAT || bl_get_le32(raw + 36) > BL_VERSION) return false;
    for (i = 40; i < 56; i += 4) if (bl_get_le32(raw + i) != 0) return false;
    out->version = bl_get_le32(raw + 12);
    out->payload_size = size;
    out->payload_crc = bl_get_le32(raw + 20);
    out->header_crc = bl_get_le32(raw + 56);
    return true;
}
bool bl_image_verify(const bl_flash_ops_t *flash, uint32_t slot, bl_slot_info_t *info)
{
    uint8_t buffer[256];
    uint32_t offset, remaining, crc = UINT32_C(0xffffffff);
    size_t count;
    if (!info) return false;
    memset(info, 0, sizeof(*info));
    if (!flash || !flash->read || slot > 1u) return false;
    offset = bl_slot_offset(slot);
    if (!flash->read(offset, buffer, BL_RECORD_SIZE) || !bl_image_decode(buffer, &info->image)) return false;
    offset += BL_PAYLOAD_OFFSET;
    remaining = info->image.payload_size;
    while (remaining) {
        count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        if (!flash->read(offset, buffer, count)) return false;
        crc = bl_crc32_update(crc, buffer, count);
        offset += (uint32_t)count;
        remaining -= (uint32_t)count;
    }
    info->valid = (~crc == info->image.payload_crc);
    return info->valid;
}
static bool state_fields_valid(const bl_state_t *s)
{
    if (s->node < 1u || s->node > 31u || s->phase > BL_TRIAL || (s->flags & ~BL_REQUEST_UPDATE)) return false;
    if (s->confirmed_slot > 1u && s->confirmed_slot != BL_SLOT_NONE) return false;
    if (s->confirmed_slot == BL_SLOT_NONE && s->confirmed_id != 0) return false;
    if (s->phase == BL_STABLE) return s->candidate_slot == BL_SLOT_NONE && s->candidate_id == 0;
    return s->candidate_slot <= 1u && s->candidate_slot != s->confirmed_slot && s->flags == 0;
}
bool bl_state_decode(const uint8_t raw[BL_RECORD_SIZE], bl_state_t *s)
{
    unsigned i;
    if (!raw || !s || !record_valid(raw, BL_STATE_MAGIC)) return false;
    for (i = 40; i < 56; i += 4) if (bl_get_le32(raw + i) != 0) return false;
    s->generation = bl_get_le32(raw + 8);
    s->confirmed_slot = bl_get_le32(raw + 12); s->confirmed_id = bl_get_le32(raw + 16);
    s->candidate_slot = bl_get_le32(raw + 20); s->candidate_id = bl_get_le32(raw + 24);
    s->phase = bl_get_le32(raw + 28); s->flags = bl_get_le32(raw + 32); s->node = bl_get_le32(raw + 36);
    return state_fields_valid(s);
}
bool bl_state_encode(const bl_state_t *s, uint8_t raw[BL_RECORD_SIZE], bool committed)
{
    if (!s || !raw || !state_fields_valid(s)) return false;
    memset(raw, 0, BL_RECORD_SIZE);
    bl_put_le32(raw, BL_STATE_MAGIC); bl_put_le32(raw + 4, BL_FORMAT_VERSION);
    bl_put_le32(raw + 8, s->generation);
    bl_put_le32(raw + 12, s->confirmed_slot); bl_put_le32(raw + 16, s->confirmed_id);
    bl_put_le32(raw + 20, s->candidate_slot); bl_put_le32(raw + 24, s->candidate_id);
    bl_put_le32(raw + 28, s->phase); bl_put_le32(raw + 32, s->flags); bl_put_le32(raw + 36, s->node);
    bl_put_le32(raw + 56, bl_crc32(raw, 56));
    bl_put_le32(raw + 60, committed ? BL_COMMIT : UINT32_C(0xffffffff));
    return true;
}
int bl_state_select(const uint8_t a[BL_RECORD_SIZE], const uint8_t b[BL_RECORD_SIZE], bl_state_t *s)
{
    bl_state_t sa, sb;
    bool va, vb;
    uint32_t diff;
    if (!a || !b || !s) return -1;
    va = bl_state_decode(a, &sa); vb = bl_state_decode(b, &sb);
    if (!va && !vb) return -1;
    if (!vb) { *s = sa; return 0; }
    if (!va) { *s = sb; return 1; }
    diff = sa.generation - sb.generation;
    if (diff == UINT32_C(0x80000000) || (diff == 0 && memcmp(a, b, BL_RECORD_SIZE))) return -1;
    if (diff < UINT32_C(0x80000000)) { *s = sa; return 0; }
    *s = sb; return 1;
}
bool bl_state_store(const bl_flash_ops_t *flash, int current_index,
                    const bl_state_t *current, bl_state_t *next, int *new_index)
{
    uint8_t raw[BL_RECORD_SIZE], check[BL_RECORD_SIZE];
    uint32_t offset;
    bl_state_t staged;
    int index;
    if (!flash || !flash->read || !flash->erase_sector || !flash->program || !next || !new_index ||
        current_index < -1 || current_index > 1 || (current_index >= 0 && !current) ||
        (current_index == -1 && current)) return false;
    staged = *next;
    staged.generation = current ? current->generation + 1u : 1u;
    if (!bl_state_encode(&staged, raw, false)) return false;
    index = current_index == 0 ? 1 : 0;
    offset = index == 0 ? BL_STATE0_OFFSET : BL_STATE1_OFFSET;
    if (!flash->erase_sector(offset) || !flash->program(offset, raw, sizeof(raw)) ||
        !flash->read(offset, check, sizeof(check)) || memcmp(raw, check, sizeof(raw))) return false;
    bl_put_le32(raw + 60, BL_COMMIT);
    if (!flash->program(offset + 60, raw + 60, 4) ||
        !flash->read(offset, check, sizeof(check)) || memcmp(raw, check, sizeof(raw))) return false;
    *next = staged; *new_index = index;
    return true;
}
static bool slot_matches(const bl_slot_info_t slots[2], uint32_t slot, uint32_t id)
{
    return slot <= 1u && slots[slot].valid && slots[slot].image.header_crc == id;
}
static void clear_candidate(bl_state_t *s)
{
    s->phase = BL_STABLE; s->candidate_slot = BL_SLOT_NONE; s->candidate_id = 0;
}
bl_decision_t bl_boot_decide(const bl_state_t *s, const bl_slot_info_t slots[2])
{
    bl_decision_t d;
    memset(&d, 0, sizeof(d));
    d.mode = BL_RECOVERY; d.slot = d.fallback_slot = BL_SLOT_NONE;
    if (!s || !slots || !state_fields_valid(s)) return d;
    d.next = *s;
    if (slot_matches(slots, s->confirmed_slot, s->confirmed_id)) d.fallback_slot = s->confirmed_slot;
    if (s->flags & BL_REQUEST_UPDATE) {
        d.mode = BL_UPDATE; d.next.flags = 0; d.write_state = true; return d;
    }
    d.slot = d.fallback_slot;
    if (s->phase == BL_READY) {
        d.write_state = true;
        if (slot_matches(slots, s->candidate_slot, s->candidate_id)) {
            d.slot = s->candidate_slot; d.next.phase = BL_TRIAL;
        } else clear_candidate(&d.next);
    } else if (s->phase == BL_TRIAL) {
        d.write_state = true; clear_candidate(&d.next);
    }
    if (d.slot != BL_SLOT_NONE) d.mode = BL_RUN_APP;
    return d;
}
bool bl_make_confirmation(const bl_state_t *s, uint32_t slot, uint32_t id, bl_state_t *next)
{
    if (!s || !next || !state_fields_valid(s) || s->phase != BL_TRIAL ||
        s->candidate_slot != slot || s->candidate_id != id) return false;
    *next = *s; next->confirmed_slot = slot; next->confirmed_id = id; clear_candidate(next);
    return true;
}
bool bl_update_range_allowed(uint32_t target, uint32_t confirmed, uint32_t offset, size_t length)
{
    uint32_t base;
    if (target > 1u || target == confirmed || (confirmed > 1u && confirmed != BL_SLOT_NONE) || !length) return false;
    base = bl_slot_offset(target);
    return offset >= base && offset - base < BL_SLOT_SIZE && length <= BL_SLOT_SIZE - (offset - base);
}
