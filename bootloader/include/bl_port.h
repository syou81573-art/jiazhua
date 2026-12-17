#ifndef BL_PORT_H
#define BL_PORT_H
#include "bl_core.h"

/* HPM integration contract only. No hardware implementation is supplied yet. */
extern const bl_flash_ops_t bl_hpm_flash;
bool bl_port_init(void);
void bl_port_idle(void);
void bl_port_reset(void);
/* TODO: HPM RNG-backed nonzero session; not UID or deterministic reset timer alone. */
bool bl_port_new_session(uint32_t *session);
/* Must quiesce Boot peripherals, copy via ILM system alias, write mailbox, fence.i,
 * then jump to assembly _start. Never return, never call App main() directly. */
void bl_port_load_and_jump(uint32_t slot, const bl_image_t *image, bool trial);
/* Starts Boot-only CAN service, node=state.node or recovery default 1.
 * Protocol writer is a TODO; this interface does not imply working CAN upgrade. */
void bl_update_service(const bl_state_t *state, int state_index);
#endif
