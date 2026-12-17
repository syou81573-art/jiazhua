#ifndef GW_BOARD_CONFIG_H
#define GW_BOARD_CONFIG_H
/* Two-finger gripper V1.0 / HPM6264IEP3, CPU0.
 * Device transport profiles are taken from the December 14 physical captures. */
#ifndef GW_TACTILE_ADDRESS_CONFIRMED
#define GW_TACTILE_ADDRESS_CONFIRMED 1
#endif
#ifndef GW_TACTILE1_ADDRESS
#define GW_TACTILE1_ADDRESS 1u
#endif
#ifndef GW_TACTILE2_ADDRESS
#define GW_TACTILE2_ADDRESS 1u
#endif
#ifndef GW_TACTILE1_2015_ADDRESS
#define GW_TACTILE1_2015_ADDRESS 3u
#endif
#ifndef GW_TACTILE2_2015_ADDRESS
#define GW_TACTILE2_2015_ADDRESS 3u
#endif
/* CP-M3025-Core factory CS3/CS2/CS1 = 001 (manual V1.0.5 section 5.3.1).
 * Separate connector CS triplets permit both modules to retain address 1.
 * Override only for modules whose address was changed using the vendor tool.
 * All three CS pins MUST already be pulled high when each sensor powers up. */
#if GW_TACTILE1_ADDRESS < 1 || GW_TACTILE1_ADDRESS > 6 || GW_TACTILE2_ADDRESS < 1 || GW_TACTILE2_ADDRESS > 6
#error "Paxini SPI chip-select address must be 1..6 (7 is deselected)"
#endif
#define GW_TACTILE_PERIOD_US 12000u
#define GW_TACTILE_STARTUP_QUIET_US 3000000u /* Match the verified board startup sequence. */
#define GW_TACTILE_SPI_HZ 1000000u
#define GW_IMU_SPI_HZ 12000000u
#define GW_IMU_FIFO_BUDGET 32u
#ifndef GW_FORCE_BAUD
#define GW_FORCE_BAUD 115200u
#endif
#ifndef GW_FORCE_STATION
#define GW_FORCE_STATION 1u
#endif
#ifndef GW_FORCE_PROFILE_CONFIRMED
#define GW_FORCE_PROFILE_CONFIRMED 1
#endif
#define GW_CAN_RX_DEPTH 32u
#define GW_UART_RX_DEPTH 2048u
#endif
