#ifndef GW_NV_H
#define GW_NV_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool gw_nv_load(void *data, size_t length);
/* COMM owner. First call copies candidate. 0=pending, 1=verified, -1=failed.
 * Call again with the same candidate until terminal; no long erase polling. */
int gw_nv_save_poll(const void *data, size_t length);
bool gw_board_reboot(void);
bool gw_board_uid(uint32_t uid[4]);
extern volatile uint32_t gw_nv_diag[12];
#endif
