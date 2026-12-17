#include "bl_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t nor[BL_FLASH_SIZE];
static int checks, cut_after = -1, changed;
static bool power_lost;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static bool read_flash(uint32_t off, void *out, size_t len)
{
    if (power_lost || off >= BL_FLASH_SIZE || len > BL_FLASH_SIZE - off) return false;
    memcpy(out, nor + off, len); return true;
}
static bool change_byte(uint32_t off, uint8_t value)
{
    if (cut_after >= 0 && changed >= cut_after) { power_lost = true; return false; }
    nor[off] = value; ++changed; return true;
}
static bool erase_flash(uint32_t off)
{
    unsigned i;
    if (power_lost || (off != BL_STATE0_OFFSET && off != BL_STATE1_OFFSET)) return false;
    for (i = 0; i < BL_SECTOR_SIZE; ++i) if (!change_byte(off + i, 255)) return false;
    return true;
}
static bool program_flash(uint32_t off, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    size_t i;
    if (power_lost || off < BL_STATE0_OFFSET || off >= BL_NV0_OFFSET || len > BL_NV0_OFFSET - off) return false;
    for (i = 0; i < len; ++i) {
        if ((nor[off + i] & p[i]) != p[i]) return false;
        if (!change_byte(off + (uint32_t)i, p[i])) return false;
    }
    return true;
}
static const bl_flash_ops_t flash = { read_flash, erase_flash, program_flash };
static void seal(uint8_t *raw) { bl_put_le32(raw + 56, bl_crc32(raw, 56)); }
static void make_image(uint32_t slot, uint32_t version)
{
    uint32_t base = bl_slot_offset(slot);
    uint8_t *h = nor + base, *p = h + BL_PAYLOAD_OFFSET;
    unsigned i;
    for (i = 0; i < 513; ++i) p[i] = (uint8_t)(i + version);
    memset(h, 0, BL_RECORD_SIZE);
    bl_put_le32(h, BL_IMAGE_MAGIC); bl_put_le32(h + 4, BL_FORMAT_VERSION);
    bl_put_le32(h + 8, BL_PRODUCT_ID); bl_put_le32(h + 12, version);
    bl_put_le32(h + 16, 513); bl_put_le32(h + 20, bl_crc32(p, 513));
    bl_put_le32(h + 24, BL_APP_LOAD_ADDR); bl_put_le32(h + 28, BL_APP_ENTRY_ADDR);
    bl_put_le32(h + 32, BL_CONFIG_FORMAT); bl_put_le32(h + 36, BL_VERSION);
    seal(h); bl_put_le32(h + 60, BL_COMMIT);
}
int main(int argc, char **argv)
{
    uint8_t a[64], b[64], c[64];
    bl_slot_info_t slots[2];
    bl_state_t stable = { 7, 0, 0, BL_SLOT_NONE, 0, BL_STABLE, 0, 1 };
    bl_state_t ready, trial, next, decoded, old;
    bl_decision_t decision;
    int index, result;
    unsigned i;
    static const int cuts[] = {0, 1, 2048, 4095, 4096, 4097, 4128, 4151, 4152, 4159, 4160, 4161, 4162, 4163, 4164};
    CHECK(bl_crc32("123456789", 9) == UINT32_C(0xcbf43926));
    CHECK(bl_crc32("", 0) == 0);
    memset(nor, 255, sizeof(nor));
    make_image(0, 1); make_image(1, 2);
    CHECK(bl_image_verify(&flash, 0, &slots[0]));
    CHECK(bl_image_verify(&flash, 1, &slots[1]));
    nor[BL_SLOT_B_OFFSET + BL_PAYLOAD_OFFSET + 256] ^= 1;
    CHECK(!bl_image_verify(&flash, 1, &slots[1]));
    make_image(1, 2); CHECK(bl_image_verify(&flash, 1, &slots[1]));
    memcpy(c, nor + BL_SLOT_A_OFFSET, sizeof(c));
    bl_put_le32(c + 16, BL_APP_MAX_SIZE + 1); seal(c);
    CHECK(!bl_image_decode(c, &slots[0].image));
    CHECK(bl_image_verify(&flash, 0, &slots[0]));
    CHECK(!bl_image_verify(&flash, BL_SLOT_NONE, &slots[0]));
    CHECK(bl_image_verify(&flash, 0, &slots[0]));
    stable.confirmed_id = slots[0].image.header_crc;
    CHECK(bl_state_encode(&stable, a, true));
    for (i = 0; i < sizeof(a); ++i) {
        memcpy(c, a, sizeof(c)); c[i] ^= 1;
        CHECK(!bl_state_decode(c, &decoded));
    }
    CHECK(bl_state_encode(&stable, b, false));
    CHECK(bl_state_select(a, b, &decoded) == 0);
    CHECK(bl_state_select(b, b, &decoded) == -1);
    next = stable; next.generation = 8;
    CHECK(bl_state_encode(&next, b, true)); CHECK(bl_state_select(a, b, &decoded) == 1);
    next.generation = stable.generation; next.node = 2;
    CHECK(bl_state_encode(&next, b, true)); CHECK(bl_state_select(a, b, &decoded) == -1);
    next = stable; next.generation = 0; old = stable; old.generation = UINT32_C(0xffffffff);
    CHECK(bl_state_encode(&old, a, true)); CHECK(bl_state_encode(&next, b, true));
    CHECK(bl_state_select(a, b, &decoded) == 1);
    old.generation = UINT32_C(0x80000000);
    CHECK(bl_state_encode(&old, a, true)); CHECK(bl_state_select(a, b, &decoded) == -1);
    decision = bl_boot_decide(&stable, slots);
    CHECK(decision.mode == BL_RUN_APP && decision.slot == 0 && !decision.write_state);
    ready = stable; ready.phase = BL_READY; ready.candidate_slot = 1; ready.candidate_id = slots[1].image.header_crc;
    decision = bl_boot_decide(&ready, slots);
    CHECK(decision.mode == BL_RUN_APP && decision.slot == 1 && decision.write_state && decision.next.phase == BL_TRIAL);
    trial = decision.next;
    decision = bl_boot_decide(&trial, slots);
    CHECK(decision.slot == 0 && decision.write_state && decision.next.phase == BL_STABLE);
    CHECK(!bl_make_confirmation(&trial, 0, stable.confirmed_id, &next));
    CHECK(!bl_make_confirmation(&trial, 1, trial.candidate_id ^ 1u, &next));
    CHECK(bl_make_confirmation(&trial, 1, trial.candidate_id, &next));
    CHECK(next.phase == BL_STABLE && next.confirmed_slot == 1 && next.candidate_slot == BL_SLOT_NONE);
    CHECK(!bl_make_confirmation(&next, 1, trial.candidate_id, &decoded));
    slots[1].valid = false; decision = bl_boot_decide(&ready, slots);
    CHECK(decision.slot == 0 && decision.next.phase == BL_STABLE);
    slots[0].valid = false; decision = bl_boot_decide(&stable, slots);
    CHECK(decision.mode == BL_RECOVERY);
    CHECK(bl_image_verify(&flash, 0, &slots[0])); CHECK(bl_image_verify(&flash, 1, &slots[1]));
    next = stable; next.flags = BL_REQUEST_UPDATE; decision = bl_boot_decide(&next, slots);
    CHECK(decision.mode == BL_UPDATE && decision.write_state && decision.next.flags == 0);
    decision = bl_boot_decide(NULL, slots); CHECK(decision.mode == BL_RECOVERY);
    next = ready; next.confirmed_slot = BL_SLOT_NONE; next.confirmed_id = 0;
    decision = bl_boot_decide(&next, slots); CHECK(decision.slot == 1 && decision.fallback_slot == BL_SLOT_NONE);
    next.phase = BL_TRIAL; decision = bl_boot_decide(&next, slots); CHECK(decision.mode == BL_RECOVERY);
    CHECK(bl_update_range_allowed(1, 0, BL_SLOT_B_OFFSET, BL_SLOT_SIZE));
    CHECK(!bl_update_range_allowed(0, 0, BL_SLOT_A_OFFSET, 1));
    CHECK(!bl_update_range_allowed(1, 0, BL_SLOT_B_OFFSET - 1, 1));
    CHECK(!bl_update_range_allowed(1, 0, BL_SLOT_B_OFFSET + BL_SLOT_SIZE - 1, 2));
    CHECK(!bl_update_range_allowed(1, 0, BL_NV0_OFFSET, 4));
    CHECK(!bl_update_range_allowed(1, 0, 0, BL_BOOT_SIZE));
    CHECK(!bl_update_range_allowed(1, 0, BL_SLOT_B_OFFSET, (size_t)-1));
    for (i = 0; i < sizeof(cuts) / sizeof(cuts[0]); ++i) {
        memset(nor + BL_STATE0_OFFSET, 255, BL_SECTOR_SIZE * 2);
        CHECK(bl_state_encode(&stable, nor + BL_STATE0_OFFSET, true));
        old = stable; old.generation = 6;
        CHECK(bl_state_encode(&old, nor + BL_STATE1_OFFSET, true));
        cut_after = cuts[i]; changed = 0; power_lost = false;
        next = ready; index = -1;
        result = bl_state_store(&flash, 0, &stable, &next, &index);
        CHECK(result == (cuts[i] == 4164));
        power_lost = false; cut_after = -1;
        result = bl_state_select(nor + BL_STATE0_OFFSET, nor + BL_STATE1_OFFSET, &decoded);
        CHECK(result >= 0);
        CHECK(decoded.phase == BL_STABLE || decoded.phase == BL_READY);
        CHECK(decoded.confirmed_slot == 0 && decoded.confirmed_id == stable.confirmed_id);
        if (cuts[i] < 4164) CHECK(result == 0 && decoded.generation == 7);
        else CHECK(result == 1 && decoded.generation == 8 && decoded.phase == BL_READY);
    }
    printf("PASS: %d checks; image integrity, A/B policy, confirmation, bounds, 15 simulated power cuts\n", checks);
    if (argc == 2) {
        FILE *file = fopen(argv[1], "rb");
        uint32_t size;
        CHECK(file != NULL);
        CHECK(fread(nor + BL_SLOT_A_OFFSET, 1, 64, file) == 64);
        CHECK(bl_image_decode(nor + BL_SLOT_A_OFFSET, &slots[0].image));
        size = slots[0].image.payload_size;
        CHECK(fread(nor + BL_SLOT_A_OFFSET + BL_PAYLOAD_OFFSET, 1, size, file) == size);
        CHECK(fgetc(file) == EOF);
        fclose(file);
        CHECK(bl_image_verify(&flash, 0, &slots[0]));
        printf("PASS: Python package verified by C core; payload=%lu bytes, image_id=0x%08lx\n",
               (unsigned long)size, (unsigned long)slots[0].image.header_crc);
    }
    return 0;
}
