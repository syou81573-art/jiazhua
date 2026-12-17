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
 uint32_t tactile_valid[4], tactile_crc_error[4], tactile_io_error[4];
 uint32_t tactile_array_error[4], tactile_sum_error[4];
 uint32_t tactile_source_crc[8], tactile_source_io[8];
 uint32_t force_valid, force_bad_frame, force_crc_error;
 int32_t imu_init_result;
 uint32_t max_service_us;
 uint32_t tactile_address[4];
 uint32_t tactile_scan_tried_mask, tactile_scan_identity_mask, tactile_scan_data_mask;
 uint32_t imu_init_stage, imu_failed_stage, imu_register, imu_observed;
 uint32_t imu_expected, imu_mask, imu_retries, imu_verify_index;
 int32_t tactile_scan_identity_result[7]; /* Index=selector; -1 IO, -2 CRC. */
 uint8_t tactile_scan_identity_raw[7][84]; /* 82 wire bytes + 2 padding. */
 uint32_t imu_header_error, imu_axis_invalid, imu_resync_count;
 uint32_t imu_bad_header, imu_bad_axis_mask, imu_bad_fifo_count, imu_bad_time_us;
 int32_t imu_bad_axes[6];
 uint32_t imu_bad_temp_raw, imu_bad_timestamp;
} gw_board_diag_t;
extern volatile gw_board_diag_t gw_board_diag;
#endif
