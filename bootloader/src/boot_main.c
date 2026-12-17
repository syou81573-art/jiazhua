/* Integration skeleton; deliberately excluded from the portable-core CMake target. */
#include "bl_port.h"

void bl_boot_main(void)
{
    uint8_t raw[2][BL_RECORD_SIZE];
    bl_slot_info_t slots[2];
    bl_state_t state;
    bl_decision_t decision;
    int index, written_index;
    bool trial;
    if (!bl_port_init()) for (;;) bl_port_idle();
    /* Treat a read error as recovery, not as an empty/older metadata sector. */
    if (!bl_hpm_flash.read(BL_STATE0_OFFSET, raw[0], BL_RECORD_SIZE) ||
        !bl_hpm_flash.read(BL_STATE1_OFFSET, raw[1], BL_RECORD_SIZE)) {
        /* TODO: report IO_ERROR and allow retry/reset. Do not confuse unreadable
         * metadata with two successfully read but invalid records. */
        for (;;) bl_port_idle();
    }
    index = bl_state_select(raw[0], raw[1], &state);
    bl_image_verify(&bl_hpm_flash, 0, &slots[0]);
    bl_image_verify(&bl_hpm_flash, 1, &slots[1]);
    decision = bl_boot_decide(index < 0 ? 0 : &state, slots);
    if (decision.write_state) {
        if (bl_state_store(&bl_hpm_flash, index, &state, &decision.next, &written_index)) {
            state = decision.next; index = written_index;
        } else {
            /* A failed readback can follow a successful commit. Do not keep writing
             * with cached metadata. Boot only verified old App or reset/recover. */
            if (decision.mode == BL_RUN_APP && decision.fallback_slot <= 1u) {
                bl_port_load_and_jump(decision.fallback_slot, &slots[decision.fallback_slot].image, false);
            }
            for (;;) bl_port_idle(); /* TODO: read-only error status + explicit reset */
        }
    }
    if (decision.mode == BL_RUN_APP) {
        trial = state.phase == BL_TRIAL && decision.slot == state.candidate_slot;
        bl_port_load_and_jump(decision.slot, &slots[decision.slot].image, trial);
    }
    bl_update_service(index < 0 ? 0 : &state, index);
    for (;;) bl_port_idle();
}
