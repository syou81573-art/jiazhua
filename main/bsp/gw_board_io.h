#ifndef GW_BOARD_IO_H
#define GW_BOARD_IO_H
#include "gw_types.h"
void gw_board_delay_us(uint32_t us);
int gw_board_spi_write(unsigned bus, const uint8_t *data, size_t length);
int gw_board_spi_read(unsigned bus, uint8_t *data, size_t length);
void gw_board_imu_select(bool active);
bool gw_board_tactile_select(unsigned connector, uint8_t address);
void gw_board_sensor_publish(uint8_t stream, const gw_sample_t *sample);
bool gw_board_uart_pop(uint8_t *byte, uint64_t *rx_us);
/* Only for an explicitly confirmed startup profile, never cyclic polling. */
bool gw_board_uart_start_tx(const uint8_t *bytes, size_t length);
/* Rechecks the RX queue, hardware RX and recent bus activity atomically before DE. */
bool gw_board_uart_start_tx_idle(const uint8_t *bytes, size_t length, uint32_t quiet_us);
bool gw_board_uart_idle_for(uint64_t now_us, uint32_t quiet_us);
/* Consume completion after TEMT and DE release; 1 done, 0 pending/idle, -1 error. */
int gw_board_uart_tx_poll(uint64_t *completed_us);
typedef struct {
 uint32_t magic, cpu_hz, boot_id, init_failure;
 uint32_t can_rx[2], can_rx_overflow[2], can_tx[2], can_error[2], bus_off[2];
 uint32_t uart_rx, uart_overflow, uart_error;
 uint32_t uart_loss_unknown, uart_dma_error, uart_dma_highwater;
 uint32_t imu_valid, imu_invalid, imu_fifo_overflow, imu_io_error;
 uint32_t tactile_valid[2], tactile_crc_error[2], tactile_io_error[2];
 uint32_t tactile_array_error[2], tactile_sum_error[2];
 uint32_t force_valid, force_bad_frame, force_crc_error;
 int32_t imu_init_result;
 uint32_t max_service_us;
} gw_board_diag_t;
extern volatile gw_board_diag_t gw_board_diag;
#endif
