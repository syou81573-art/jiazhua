/* CN1 six-axis interface: CAN1 PA25 TX, PA26 RX, PA23 GPIO STB.
 * The schematic STB net deliberately does not match the pin's CAN0_STBY mux.
 * Protocol: CAN FD standard ID 0x123 command, 0x124 response, 24-byte LE float.
 * No zeroing, ID change, persistent configuration, or application-layer CRC.
 */
#include "canfd_force.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_mcan_drv.h"
#include <string.h>

__attribute__((section(".fast_ram.bss"))) volatile canfd_diagnostic_t canfd_diag;
static uint32_t core_hz, command_stage;
static uint64_t next_command, tx_started, last_valid;
static int tx_waiting, last_frame_valid;

int canfd_force_init(uint32_t cpu_hz)
{
    core_hz = cpu_hz;
    canfd_diag.magic = 0x43414e46;
    canfd_diag.init_result = -1;
    /* Keep the transceiver in standby until CAN timing and TX are ready. */
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOA, 23, 1);
    HPM_IOC->PAD[IOC_PAD_PA23].FUNC_CTL = IOC_PA23_FUNC_CTL_GPIO_A_23;
    hpm_stat_t rc = clock_set_source_divider(clock_can1, clk_src_pll0_clk0, 5);
    if (rc != status_success) return canfd_diag.init_result = rc;
    clock_add_to_group(clock_can1, 0);
    canfd_diag.source_hz = clock_get_frequency(clock_can1);
    if (canfd_diag.source_hz != 80000000 || !core_hz) return canfd_diag.init_result = -2;
    mcan_config_t config;
    mcan_get_default_config(HPM_MCAN1, &config);
    config.use_lowlevel_timing_setting = true;
    /* 80MHz / (1 + 63 + 16) = 1Mbps, sample point 64/80 = 80%. */
    config.can_timing = (mcan_bit_timing_param_t){.prescaler=1, .num_seg1=63, .num_seg2=16, .num_sjw=4};
    /* 80MHz / (1 + 11 + 4) = 5Mbps, sample point 12/16 = 75%. */
    config.canfd_timing = (mcan_bit_timing_param_t){.prescaler=1, .num_seg1=11, .num_seg2=4, .num_sjw=4, .enable_tdc=true};
    config.enable_canfd = true;
    config.enable_tdc = true;
    config.tdc_config.ssp_offset = 12;
    config.tdc_config.filter_window_length = 0;
    config.enable_non_iso_mode = false;
    config.disable_auto_retransmission = true;
    config.mode = mcan_mode_normal;
    config.all_filters_config.global_filter_config.reject_remote_std_frame = true;
    config.all_filters_config.global_filter_config.reject_remote_ext_frame = true;
    mcan_get_default_ram_config(HPM_MCAN1, &config.ram_config, true);
    rc = mcan_init(HPM_MCAN1, &config, canfd_diag.source_hz);
    canfd_diag.init_result = rc;
    if (rc != status_success) return rc;
    HPM_IOC->PAD[IOC_PAD_PA25].FUNC_CTL = IOC_PA25_FUNC_CTL_MCAN1_TXD;
    HPM_IOC->PAD[IOC_PAD_PA26].FUNC_CTL = IOC_PA26_FUNC_CTL_MCAN1_RXD;
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOA, 23, 0);
    canfd_diag.nbtp = HPM_MCAN1->NBTP;
    canfd_diag.dbtp = HPM_MCAN1->DBTP;
    canfd_diag.tdcr = HPM_MCAN1->TDCR;
    next_command = hpm_csr_get_core_cycle() + core_hz / 100;
    return 0;
}

static void receive_frame(const mcan_rx_message_t *frame, uint64_t now)
{
    ++canfd_diag.frames;
    canfd_diag.last_id = frame->use_ext_id ? frame->ext_id : frame->std_id;
    canfd_diag.last_dlc = frame->dlc;
    canfd_diag.last_flags = frame->use_ext_id | (frame->rtr << 1) |
                           (frame->canfd_frame << 2) | (frame->bitrate_switch << 3);
    if (frame->use_ext_id || frame->std_id != 0x124) { ++canfd_diag.other_frames; return; }
    last_frame_valid = 0;
    if (frame->rtr || !frame->canfd_frame || !frame->bitrate_switch ||
        mcan_get_message_size_from_dlc(frame->dlc) != 24) { ++canfd_diag.bad_frames; return; }
    float native[6], si[6];
    for (unsigned i = 0; i < 24; ++i) canfd_diag.payload[i] = frame->data_8[i];
    for (unsigned i = 0; i < 6; ++i) {
        const uint8_t *p = frame->data_8 + 4 * i;
        uint32_t bits = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
        if ((bits & 0x7f800000u) == 0x7f800000u) { ++canfd_diag.bad_frames; return; }
        memcpy(&native[i], &bits, 4);
        /* Vendor says kg and kg*m: treat as kgf and kgf*m; no software tare. */
        si[i] = native[i] * 9.80665f;
        if (!__builtin_isfinite(si[i])) { ++canfd_diag.bad_frames; return; }
    }
    for (unsigned i = 0; i < 6; ++i) { canfd_diag.native[i] = native[i]; canfd_diag.si[i] = si[i]; }
    ++canfd_diag.valid;
    last_valid = now;
    last_frame_valid = 1;
}

void canfd_force_service(uint64_t now)
{
    if (canfd_diag.init_result) return;
    uint32_t flags = mcan_get_interrupt_flags(HPM_MCAN1);
    if (flags & MCAN_EVENT_ERROR) ++canfd_diag.error_events;
    if (flags & (MCAN_INT_RXFIFO0_MSG_LOST | MCAN_INT_RXFIFO1_MSG_LOST)) ++canfd_diag.rx_lost;
    mcan_clear_interrupt_flags(HPM_MCAN1, flags);
    canfd_diag.psr = HPM_MCAN1->PSR;
    canfd_diag.ecr = HPM_MCAN1->ECR;
    /* Drain both FIFOs: the SDK default filter can route matching IDs to FIFO1. */
    for (unsigned fifo = 0; fifo < 2; ++fifo) {
        for (unsigned i = 0; i < 64; ++i) {
            mcan_rx_message_t frame;
            hpm_stat_t rc = mcan_read_rxfifo(HPM_MCAN1, fifo, &frame);
            if (rc == status_mcan_rxfifo_empty) break;
            if (rc != status_success) { ++canfd_diag.bad_frames; break; }
            receive_frame(&frame, now);
        }
    }
    if (tx_waiting) {
        if (!(HPM_MCAN1->TXBRP & 1u)) {
            if (HPM_MCAN1->TXBTO & 1u) ++canfd_diag.tx_acked;
            else ++canfd_diag.tx_failed;
            tx_waiting = 0;
            if (command_stage < 3) ++command_stage;
            next_command = canfd_diag.polling_mode ? tx_started + core_hz / 100 : now + core_hz / 50;
        } else if (now - tx_started > core_hz / 5) {
            mcan_cancel_tx_buf_send_request(HPM_MCAN1, 0);
        }
    }
    /* This sensor acknowledged 0x46 but did not keep streaming in the first
     * hardware test. Fall back to the documented 0x49 single-read command. */
    if (!tx_waiting && command_stage >= 3 && !canfd_diag.polling_mode &&
        now >= next_command + core_hz / 2 &&
        (!canfd_diag.valid || now - last_valid > core_hz / 2)) {
        canfd_diag.polling_mode = 1;
        next_command = now;
    }
    if (!tx_waiting && (command_stage < 3 || canfd_diag.polling_mode) && now >= next_command) {
        mcan_tx_frame_t tx = {0};
        tx.std_id = 0x123;
        tx.dlc = 1;
        tx.canfd_frame = 1;
        tx.bitrate_switch = 1;
        tx.data_8[0] = command_stage < 2 || canfd_diag.polling_mode ? 0x49 : 0x46;
        hpm_stat_t rc = mcan_transmit_via_txbuf_nonblocking(HPM_MCAN1, 0, &tx);
        if (rc == status_success) {
            ++canfd_diag.tx_queued;
            tx_waiting = 1;
            tx_started = now;
        } else {
            ++canfd_diag.tx_failed;
            if (command_stage < 3) ++command_stage;
            next_command = now + core_hz / 50;
        }
    }
}

int canfd_force_fresh(uint64_t now)
{
    return !canfd_diag.init_result && last_frame_valid && canfd_diag.valid &&
           now - last_valid < core_hz / 4 && !(canfd_diag.psr & MCAN_PSR_BO_MASK);
}
