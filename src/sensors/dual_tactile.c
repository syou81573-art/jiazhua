/* Sequential shared-SPI acquisition; the other CS bank stays deselected.
 * No sensor configuration, zeroing, or reduction of vendor timing minima.
 */
#include "dual_tactile.h"
#include "hpm_soc.h"
#include "hpm_clock_drv.h"
#include "paxini.h"
#include "rtt_output.h"
#include "canfd_force.h"
#include "can0_test.h"
#include "rs485_test.h"
#include <stdio.h>
#include <string.h>

__attribute__((section(".fast_ram.bss"))) volatile dual_tactile_diag_t dual_tactile_diag;
static uint32_t core_hz;
static uint32_t duration_ms;
static uint64_t started, next_pair, last_valid[2], next_print;
static uint8_t latest[2][3];
static int latest_ok[2];
static uint32_t prior_hash[2];

static uint32_t microseconds(uint64_t cycles)
{
    return (uint32_t)(cycles / core_hz * 1000000ULL + cycles % core_hz * 1000000ULL / core_hz);
}

static uint32_t payload_hash(const uint8_t *data, unsigned length)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < length; ++i) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

static void configure(void)
{
    volatile dual_tactile_diag_t *d = &dual_tactile_diag;
    d->phase = 1;
    d->command = 0;
    uint32_t divisor = d->request_divisor, mode = d->request_mode;
    uint32_t pair_hz = d->request_pair_hz, requested_duration_ms = d->request_duration_ms;
    uint32_t points[2] = {d->request_points[0], d->request_points[1]};
    int result = -3;
    if (mode <= 1 && pair_hz <= 10000 && requested_duration_ms <= 60000 &&
        points[0] && points[0] <= DUAL_POINTS_MAX && points[1] && points[1] <= DUAL_POINTS_MAX)
        result = gripper_dual_config_spi(divisor);
    d->config_result = (uint32_t)result;
    if (result) { d->phase = 4; return; }
    d->source_hz = clock_get_frequency(clock_spi0);
    d->timing = HPM_SPI0->TIMING;
    uint32_t div_field = SPI_TIMING_SCLK_DIV_GET(d->timing);
    d->spi_hz = d->source_hz / (2u * (div_field + 1u));
    d->mode = mode;
    d->pair_hz = pair_hz;
    duration_ms = requested_duration_ms;
    d->elapsed_us = d->pairs = 0;
    for (unsigned port = 0; port < 2; ++port) {
        d->points[port] = points[port];
        d->attempts[port] = d->valid[port] = d->errors[port] = 0;
        d->crc_errors[port] = d->io_errors[port] = d->cs_errors[port] = d->changes[port] = 0;
        d->first_crc_response_length[port] = 0;
        d->first_crc_reg[port] = d->first_crc_length[port] = d->first_crc_elapsed_us[port] = 0;
        for (unsigned i = 0; i < 720; ++i) d->first_crc_response[port * 720 + i] = 0;
        d->transaction_us_min[port] = UINT32_MAX;
        d->transaction_us_max[port] = 0;
        latest_ok[port] = 0;
        prior_hash[port] = 0;
    }
    started = next_pair = hpm_csr_get_core_cycle();
    ++d->generation;
    d->phase = 3;
}

static void latch_first_crc(unsigned port, uint32_t reg, uint32_t length, uint64_t now)
{
    volatile dual_tactile_diag_t *d = &dual_tactile_diag;
    uint32_t response_length = d->response_length[port];
    /* PAXINI_ERR_CRC is returned only after a successful complete SPI read.
     * The matching length check also prevents copying an unrelated old reply
     * if that contract is ever broken. Never publish truncated raw evidence. */
    if (d->first_crc_response_length[port] || !length || length > PAXINI_MAX_BLOCK ||
        response_length != length + 2u || response_length > 720u)
        return;
    d->first_crc_reg[port] = reg;
    d->first_crc_length[port] = length;
    d->first_crc_elapsed_us[port] = microseconds(now - started);
    for (unsigned i = 0; i < response_length; ++i)
        d->first_crc_response[port * 720 + i] = d->last_response[port * 720 + i];
    __asm__ volatile ("fence rw, rw" ::: "memory");
    d->first_crc_response_length[port] = response_length;
}

static void read_port(unsigned port)
{
    volatile dual_tactile_diag_t *d = &dual_tactile_diag;
    uint8_t resultant[3], points[DUAL_POINT_BYTES], status;
    uint64_t begin = hpm_csr_get_core_cycle();
    uint32_t current_reg = 1008, current_length = 3;
    int rc = gripper_dual_read(port, current_reg, current_length, resultant, &status);
    unsigned length = d->points[port] * 3u;
    if (!rc && d->mode) {
        for (unsigned offset = 0; offset < length;) {
            unsigned count = length - offset;
            if (count > PAXINI_MAX_BLOCK) count = PAXINI_MAX_BLOCK;
            current_reg = 1038 + offset;
            current_length = count;
            rc = gripper_dual_read(port, current_reg, current_length, points + offset, &status);
            if (rc) break;
            offset += count;
        }
    }
    uint64_t now = hpm_csr_get_core_cycle();
    uint32_t duration = microseconds(now - begin);
    if (duration < d->transaction_us_min[port]) d->transaction_us_min[port] = duration;
    if (duration > d->transaction_us_max[port]) d->transaction_us_max[port] = duration;
    ++d->attempts[port];
    d->last_result[port] = (uint32_t)rc;
    latest_ok[port] = !rc;
    if (rc) {
        ++d->errors[port];
        if (rc == PAXINI_ERR_CRC) {
            if (!d->crc_errors[port]) latch_first_crc(port, current_reg, current_length, now);
            ++d->crc_errors[port];
        }
        else if (rc == -5) ++d->cs_errors[port];
        else ++d->io_errors[port];
        return;
    }
    uint32_t hash = payload_hash(d->mode ? points : resultant, d->mode ? length : 3);
    if (d->valid[port] && hash != prior_hash[port]) ++d->changes[port];
    prior_hash[port] = hash;
    d->point_hash[port] = hash;
    d->last_status[port] = status;
    memcpy(latest[port], resultant, 3);
    for (unsigned i = 0; i < 3; ++i) d->latest_force[port * 3 + i] = resultant[i];
    if (d->mode)
        for (unsigned i = 0; i < length; ++i) d->latest_points[port * DUAL_POINT_BYTES + i] = points[i];
    ++d->valid[port];
    last_valid[port] = now;
}

void dual_tactile_run(uint32_t cpu_hz)
{
    core_hz = cpu_hz;
    dual_tactile_diag.magic = 0x44544143; /* DTAC */
    dual_tactile_diag.version = 2;
    dual_tactile_diag.size_bytes = sizeof(dual_tactile_diag);
    dual_tactile_diag.request_divisor = 80; /* 80MHz / 80 = 1MHz baseline */
    dual_tactile_diag.request_mode = 1;
    dual_tactile_diag.request_pair_hz = 100;
    dual_tactile_diag.request_points[0] = dual_tactile_diag.request_points[1] = 116;
    dual_tactile_diag.command = 1;
    const uint64_t run_started = hpm_csr_get_core_cycle();
    next_print = run_started + core_hz;
    for (;;) {
        uint64_t now = hpm_csr_get_core_cycle();
        rs485_test_service(now);
        can0_test_service(now);
        canfd_force_service(now);
        now = hpm_csr_get_core_cycle();
        if (dual_tactile_diag.command == 1) configure();
        else if (dual_tactile_diag.command == 2) {
            if (dual_tactile_diag.phase == 3)
                dual_tactile_diag.elapsed_us = microseconds(now - started);
            /* A pause request must not hide a failed controller recovery. */
            if (dual_tactile_diag.phase != 4) dual_tactile_diag.phase = 2;
            dual_tactile_diag.command = 0;
        }
        if (dual_tactile_diag.phase == 3 && now >= next_pair) {
            read_port(0);
            if (dual_tactile_diag.phase == 3) {
                /* Service CAN between sensors, without interleaving SPI transactions. */
                now = hpm_csr_get_core_cycle();
                rs485_test_service(now);
                can0_test_service(now);
                canfd_force_service(now);
                read_port(1);
            }
            now = hpm_csr_get_core_cycle();
            if (dual_tactile_diag.phase == 3) {
                ++dual_tactile_diag.pairs;
                dual_tactile_diag.elapsed_us = microseconds(now - started);
                if (duration_ms && dual_tactile_diag.elapsed_us / 1000 >= duration_ms)
                    dual_tactile_diag.phase = 2;
                if (dual_tactile_diag.pair_hz) {
                    next_pair += core_hz / dual_tactile_diag.pair_hz;
                    if (next_pair < now) next_pair = now;
                } else next_pair = now;
            }
        }
        if (now >= next_print) {
            uint64_t elapsed_cycles = now - run_started;
            uint64_t uptime_ms = elapsed_cycles / core_hz * 1000ULL +
                                 elapsed_cycles % core_hz * 1000ULL / core_hz;
            for (unsigned port = 0; port < 2; ++port) {
                int fresh = dual_tactile_diag.phase == 3 && latest_ok[port] &&
                            now - last_valid[port] < core_hz / 4;
                tactile_rtt_port_sample(port, uptime_ms, latest[port], fresh,
                                       dual_tactile_diag.valid[port], dual_tactile_diag.errors[port]);
            }
            canfd_rtt_sample(uptime_ms, now);
            char line[256];
            snprintf(line, sizeof(line), "# DUAL_STATUS generation=%lu phase=%lu spi_hz=%lu mode=%lu pairs=%lu elapsed_us=%lu U7_valid=%lu U7_errors=%lu U9_valid=%lu U9_errors=%lu",
                (unsigned long)dual_tactile_diag.generation, (unsigned long)dual_tactile_diag.phase,
                (unsigned long)dual_tactile_diag.spi_hz, (unsigned long)dual_tactile_diag.mode,
                (unsigned long)dual_tactile_diag.pairs, (unsigned long)dual_tactile_diag.elapsed_us,
                (unsigned long)dual_tactile_diag.valid[0], (unsigned long)dual_tactile_diag.errors[0],
                (unsigned long)dual_tactile_diag.valid[1], (unsigned long)dual_tactile_diag.errors[1]);
            tactile_rtt_info(line);
            next_print = now + core_hz;
        }
        if (dual_tactile_diag.phase != 3 || (dual_tactile_diag.pair_hz && next_pair > now + core_hz / 50000))
            clock_cpu_delay_us(10);
    }
}
