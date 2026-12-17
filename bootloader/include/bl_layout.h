#ifndef BL_LAYOUT_H
#define BL_LAYOUT_H
#include <stdint.h>

/* Design v1: offsets below are relative to the NOR device, NOT CPU addresses. */
#define BL_FLASH_BASE       UINT32_C(0x80000000)
#define BL_FLASH_SIZE       UINT32_C(0x00400000)
#define BL_SECTOR_SIZE      UINT32_C(0x00001000)
#define BL_BOOT_SIZE        UINT32_C(0x00010000)
#define BL_ROM_PREFIX_SIZE  UINT32_C(0x00003000)
#define BL_BOOT_CODE_LIMIT  (BL_BOOT_SIZE - BL_ROM_PREFIX_SIZE)
#define BL_SLOT_A_OFFSET    UINT32_C(0x00010000)
#define BL_SLOT_B_OFFSET    UINT32_C(0x00050000)
#define BL_SLOT_SIZE        UINT32_C(0x00040000)
#define BL_PAYLOAD_OFFSET   BL_SECTOR_SIZE
#define BL_STATE0_OFFSET    UINT32_C(0x003fc000)
#define BL_STATE1_OFFSET    UINT32_C(0x003fd000)
#define BL_NV0_OFFSET       UINT32_C(0x003fe000)
#define BL_NV1_OFFSET       UINT32_C(0x003ff000)

/* RAM placement is proposed; ROM loading and handoff still need board tests. */
#define BL_BOOT_RAM_BASE    UINT32_C(0x010a0000)
#define BL_BOOT_RAM_SIZE    UINT32_C(0x00010000)
#define BL_APP_LOAD_ADDR    UINT32_C(0x00000000)
#define BL_APP_ENTRY_ADDR   UINT32_C(0x00000000)
#define BL_APP_WRITE_ALIAS  UINT32_C(0x01040000)
#define BL_APP_MAX_SIZE     UINT32_C(0x00020000)
#define BL_MAILBOX_ADDR     UINT32_C(0x010bffc0)
#define BL_MAILBOX_SIZE     UINT32_C(64)

#define BL_PRODUCT_ID       UINT32_C(0x62642b01) /* Project-assigned, not HPM's chip ID. */
#define BL_VERSION          UINT32_C(1)
#define BL_CONFIG_FORMAT    UINT32_C(0x2b000001)
#define BL_FORMAT_VERSION   UINT32_C(1)
#define BL_IMAGE_MAGIC      UINT32_C(0x31495a4a) /* LE: JZI1 */
#define BL_STATE_MAGIC      UINT32_C(0x31425a4a) /* LE: JZB1 */
#define BL_COMMIT           UINT32_C(0xc04d17ed)
#define BL_RECORD_SIZE      64u
#define BL_SLOT_NONE        UINT32_C(0xffffffff)

static inline uint32_t bl_slot_offset(uint32_t slot)
{
    return slot == 0u ? BL_SLOT_A_OFFSET :
           slot == 1u ? BL_SLOT_B_OFFSET : BL_FLASH_SIZE;
}
#endif
