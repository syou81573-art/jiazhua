/* Passive classic-CAN echo test for the custom gripper's CAN0 input port.
 * CAN0 message RAM/clock/pins only; CAN1 and tactile sampling remain independent.
 */
#include "can0_test.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "hpm_gpio_drv.h"
#include "hpm_mcan_drv.h"
#include <string.h>

__attribute__((section(".fast_ram.bss"))) volatile can0_test_diag_t can0_test_diag;

#define TX_SLOTS 32u
#define ERROR_FLAGS (MCAN_EVENT_ERROR | MCAN_INT_ACCESS_TO_RESERVED_ADDR | \
    MCAN_INT_WATCHDOG_INT | MCAN_INT_ERROR_LOGGING_OVERFLOW | \
    MCAN_INT_BIT_ERROR_CORRECTED | MCAN_INT_MSG_RAM_ACCESS_FAILURE)

static uint8_t reply_queue[CAN0_TEST_QUEUE_SIZE][8];
static uint32_t queue_head, queue_tail, queue_count;
static uint32_t tx_active, tx_cancelled, core_hz;
static uint32_t tx_sequence[TX_SLOTS];
static uint64_t tx_started[TX_SLOTS], ready_at;

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int can0_test_init(uint32_t cpu_hz)
{
    memset((void *)&can0_test_diag, 0, sizeof(can0_test_diag));
    can0_test_diag.magic = CAN0_TEST_DIAG_MAGIC;
    can0_test_diag.version = 1;
    can0_test_diag.size_bytes = sizeof(can0_test_diag);
    can0_test_diag.init_result = -1;
    core_hz = cpu_hz;
    queue_head = queue_tail = queue_count = tx_active = tx_cancelled = 0;

    /* PA16's alternate MCAN1_STBY function does NOT match this board's CAN0
     * transceiver connection. Drive its standby input explicitly as GPIO. */
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOA, 16, 1);
    HPM_IOC->PAD[IOC_PAD_PA16].FUNC_CTL = IOC_PA16_FUNC_CTL_GPIO_A_16;
    hpm_stat_t rc = clock_set_source_divider(clock_can0, clk_src_pll0_clk0, 5);
    if (rc != status_success) return can0_test_diag.init_result = rc;
    clock_add_to_group(clock_can0, 0);
    can0_test_diag.source_hz = clock_get_frequency(clock_can0);
    if (can0_test_diag.source_hz != 80000000u || core_hz < 1000u)
        return can0_test_diag.init_result = -2;

    mcan_config_t config;
    mcan_get_default_config(HPM_MCAN0, &config);
    config.use_lowlevel_timing_setting = true;
    config.can_timing = (mcan_bit_timing_param_t){
        .prescaler = 1, .num_seg1 = 63, .num_seg2 = 16, .num_sjw = 4
    };
    config.enable_canfd = false;
    config.enable_tdc = false;
    config.enable_non_iso_mode = false;
    /* Losing arbitration to request ID 0x6A0 is normal. DAR would cancel that
     * reply without a protocol error; let hardware retry, bounded below by
     * the 200 ms pending-request cancellation deadline. */
    config.disable_auto_retransmission = false;
    config.mode = mcan_mode_normal;

    const mcan_filter_elem_t filter = {
        .filter_type = MCAN_FILTER_TYPE_CLASSIC_FILTER,
        .filter_config = MCAN_FILTER_ELEM_CFG_STORE_IN_RX_FIFO0_IF_MATCH,
        .can_id_type = MCAN_CAN_ID_TYPE_STANDARD,
        .filter_id = CAN0_TEST_REQUEST_ID,
        .filter_mask = 0x7ffu
    };
    config.all_filters_config.std_id_filter_list.filter_elem_list = &filter;
    config.all_filters_config.std_id_filter_list.mcan_filter_elem_count = 1;
    config.all_filters_config.ext_id_filter_list.filter_elem_list = NULL;
    config.all_filters_config.ext_id_filter_list.mcan_filter_elem_count = 0;
    config.all_filters_config.global_filter_config.accept_non_matching_std_frame_option =
        MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_REJECT;
    config.all_filters_config.global_filter_config.accept_non_matching_ext_frame_option =
        MCAN_ACCEPT_NON_MATCHING_FRAME_OPTION_REJECT;
    config.all_filters_config.global_filter_config.reject_remote_std_frame = true;
    config.all_filters_config.global_filter_config.reject_remote_ext_frame = true;

    /* 4 bytes filter + 32*16 bytes TX + 64*16 bytes RX = 1540 bytes,
     * within CAN0's own 2560-byte message RAM. Hardware FIFO keeps reply order. */
    memset(&config.ram_config, 0, sizeof(config.ram_config));
    config.ram_config.enable_std_filter = true;
    config.ram_config.std_filter_elem_count = 1;
    config.ram_config.enable_txbuf = true;
    config.ram_config.txbuf_fifo_or_queue_elem_count = TX_SLOTS;
    config.ram_config.txfifo_or_txqueue_mode = MCAN_TXBUF_OPERATION_MODE_FIFO;
    config.ram_config.txbuf_data_field_size = MCAN_DATA_FIELD_SIZE_8BYTES;
    config.ram_config.rxfifos[0].enable = true;
    config.ram_config.rxfifos[0].elem_count = 64;
    config.ram_config.rxfifos[0].watermark = 32;
    config.ram_config.rxfifos[0].operation_mode = MCAN_FIFO_OPERATION_MODE_BLOCKING;
    config.ram_config.rxfifos[0].data_field_size = MCAN_DATA_FIELD_SIZE_8BYTES;

    HPM_IOC->PAD[IOC_PAD_PB12].FUNC_CTL = IOC_PB12_FUNC_CTL_MCAN0_TXD;
    HPM_IOC->PAD[IOC_PAD_PB21].FUNC_CTL = IOC_PB21_FUNC_CTL_MCAN0_RXD;
    rc = mcan_init(HPM_MCAN0, &config, can0_test_diag.source_hz);
    can0_test_diag.init_result = rc;
    if (rc != status_success) return rc;
    can0_test_diag.bitrate = 1000000u;
    can0_test_diag.nbtp = HPM_MCAN0->NBTP;
    can0_test_diag.cccr = HPM_MCAN0->CCCR;
    gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOA, 16, 0);
    /* Allow at least 100 us for the standby-to-normal transition; no busy wait. */
    ready_at = hpm_csr_get_core_cycle() + core_hz / 10000u + 1u;
    return 0;
}

static void capture_status(void)
{
    uint32_t flags = mcan_get_interrupt_flags(HPM_MCAN0);
    uint32_t psr = HPM_MCAN0->PSR;
    uint32_t ecr = HPM_MCAN0->ECR;
    can0_test_diag.last_ir = flags;
    can0_test_diag.ir_seen |= flags;
    can0_test_diag.psr = psr;
    can0_test_diag.ecr = ecr;
    can0_test_diag.cccr = HPM_MCAN0->CCCR;
    /* ECR reads clear CEL, not TEC/REC. Accumulate before the next read. */
    can0_test_diag.cel_total += MCAN_ECR_CEL_GET(ecr);
    uint32_t tec = MCAN_ECR_TEC_GET(ecr), rec = MCAN_ECR_REC_GET(ecr);
    if (tec > can0_test_diag.tec_max) can0_test_diag.tec_max = tec;
    if (rec > can0_test_diag.rec_max) can0_test_diag.rec_max = rec;
    if (flags) {
        for (unsigned i = 0; i < 32; ++i)
            if (flags & (1u << i)) ++can0_test_diag.ir_bit_events[i];
        if (flags & ERROR_FLAGS) {
            ++can0_test_diag.error_events;
            can0_test_diag.error_ir_seen |= flags & ERROR_FLAGS;
            can0_test_diag.last_error_ir = flags;
            can0_test_diag.last_error_psr = psr;
            can0_test_diag.last_error_ecr = ecr;
        }
        if (flags & MCAN_INT_PROTOCOL_ERR_IN_ARB_PHASE)
            ++can0_test_diag.lec_events[MCAN_PSR_LEC_GET(psr)];
        if (flags & MCAN_INT_PROTOCOL_ERR_IN_DATA_PHASE)
            ++can0_test_diag.dlec_events[MCAN_PSR_DLEC_GET(psr)];
        if (flags & (MCAN_INT_RXFIFO0_MSG_LOST | MCAN_INT_RXFIFO1_MSG_LOST))
            ++can0_test_diag.rx_lost_events;
        mcan_clear_interrupt_flags(HPM_MCAN0, flags);
    }
}

static void collect_completed_tx(uint64_t now)
{
    uint32_t pending = HPM_MCAN0->TXBRP;
    uint32_t completed = tx_active & ~pending;
    uint32_t sent = HPM_MCAN0->TXBTO;
    for (unsigned i = 0; i < TX_SLOTS; ++i) {
        uint32_t bit = 1u << i;
        if (completed & bit) {
            if (sent & bit) {
                ++can0_test_diag.tx_acked;
                can0_test_diag.last_acked_seq = tx_sequence[i];
            } else {
                ++can0_test_diag.tx_failed;
            }
            tx_active &= ~bit;
            tx_cancelled &= ~bit;
        } else if ((tx_active & bit) && !(tx_cancelled & bit) &&
                   now - tx_started[i] > core_hz / 5u) {
            mcan_cancel_tx_buf_send_request(HPM_MCAN0, i);
            tx_cancelled |= bit;
            ++can0_test_diag.tx_timeout_requests;
        }
    }
}

static void receive_requests(void)
{
    uint32_t fill = mcan_get_rxfifo_fill_level(HPM_MCAN0, 0);
    if (fill > can0_test_diag.rx_fifo_high_water)
        can0_test_diag.rx_fifo_high_water = fill;
    for (unsigned n = 0; n < 64; ++n) {
        mcan_rx_message_t frame;
        hpm_stat_t rc = mcan_read_rxfifo(HPM_MCAN0, 0, &frame);
        if (rc == status_mcan_rxfifo_empty) break;
        if (rc != status_success) {
            can0_test_diag.last_api_result = rc;
            ++can0_test_diag.rx_read_errors;
            break;
        }
        ++can0_test_diag.rx_frames;
        can0_test_diag.last_id = frame.use_ext_id ? frame.ext_id : frame.std_id;
        can0_test_diag.last_dlc = frame.dlc;
        can0_test_diag.last_frame_flags = frame.use_ext_id | (frame.rtr << 1) |
            (frame.canfd_frame << 2) | (frame.bitrate_switch << 3);
        if (frame.use_ext_id || frame.std_id != CAN0_TEST_REQUEST_ID) {
            ++can0_test_diag.rx_other;
            continue;
        }
        if (frame.rtr || frame.canfd_frame || frame.bitrate_switch || frame.dlc != 8) {
            ++can0_test_diag.rx_bad;
            continue;
        }
        uint32_t seq = read_le32(frame.data_8);
        uint32_t complement = read_le32(frame.data_8 + 4);
        can0_test_diag.last_payload[0] = seq;
        can0_test_diag.last_payload[1] = complement;
        if ((seq ^ complement) != UINT32_MAX) {
            ++can0_test_diag.rx_bad;
            continue;
        }
        ++can0_test_diag.rx_valid;
        can0_test_diag.last_rx_seq = seq;
        if (queue_count == CAN0_TEST_QUEUE_SIZE) {
            ++can0_test_diag.sw_dropped;
            continue;
        }
        memcpy(reply_queue[queue_head], frame.data_8, 8);
        queue_head = (queue_head + 1u) % CAN0_TEST_QUEUE_SIZE;
        ++queue_count;
        if (queue_count > can0_test_diag.sw_high_water)
            can0_test_diag.sw_high_water = queue_count;
    }
}

static void submit_replies(uint64_t now)
{
    /* Do not restart a bus-off or RAM-error-stopped controller automatically. */
    if ((can0_test_diag.psr & MCAN_PSR_BO_MASK) || (HPM_MCAN0->CCCR & MCAN_CCCR_INIT_MASK))
        return;
    /* Reuse the recorded PSR snapshot: another read here would clear LEC/DLEC.
     * A new RX starting afterward is handled by the SDK's bounded workaround. */
    if (MCAN_PSR_ACT_GET(can0_test_diag.psr) == mcan_activity_receiver)
        return;
    for (unsigned n = 0; n < TX_SLOTS && queue_count; ++n) {
        if (mcan_is_txfifo_full(HPM_MCAN0)) break;
        uint32_t index = mcan_get_txfifo_put_index(HPM_MCAN0);
        /* A slot may have finished since collect_completed_tx(). Account for
         * its previous result on the next service call before resetting TXBTO. */
        if (index >= TX_SLOTS || (tx_active & (1u << index))) break;
        mcan_tx_frame_t frame = {0};
        frame.std_id = CAN0_TEST_REPLY_ID;
        frame.dlc = 8;
        memcpy(frame.data_8, reply_queue[queue_tail], 8);
        hpm_stat_t rc = mcan_transmit_via_txfifo_nonblocking(HPM_MCAN0, &frame, &index);
        if (rc == status_mcan_txfifo_full) break;
        can0_test_diag.last_api_result = rc;
        /* SDK failures occur before TXBAR; do not silently retry this reply. */
        if (rc == status_success) {
            tx_active |= 1u << index;
            tx_started[index] = now;
            tx_sequence[index] = read_le32(frame.data_8);
            can0_test_diag.last_tx_seq = tx_sequence[index];
            ++can0_test_diag.tx_queued;
        } else {
            ++can0_test_diag.tx_submit_errors;
            ++can0_test_diag.tx_failed;
        }
        queue_tail = (queue_tail + 1u) % CAN0_TEST_QUEUE_SIZE;
        --queue_count;
        if (rc != status_success) break;
    }
}

void can0_test_service(uint64_t now)
{
    if (can0_test_diag.magic != CAN0_TEST_DIAG_MAGIC || can0_test_diag.init_result || now < ready_at)
        return;
    ++can0_test_diag.snapshot_seq;
    __asm__ volatile ("fence rw, rw" ::: "memory");
    ++can0_test_diag.service_calls;
    can0_test_diag.now_lo = (uint32_t)now;
    can0_test_diag.now_hi = (uint32_t)(now >> 32);
    capture_status();
    collect_completed_tx(now);
    receive_requests();
    submit_replies(now);
    can0_test_diag.sw_pending = queue_count;
    can0_test_diag.tx_pending_mask = tx_active;
    __asm__ volatile ("fence rw, rw" ::: "memory");
    ++can0_test_diag.snapshot_seq;
}
