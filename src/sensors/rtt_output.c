#include "rtt_output.h"
#include "SEGGER_RTT.h"
#include <stdio.h>
#include <string.h>
#include "canfd_force.h"
#include "hpm_soc.h"

static uint32_t row[2], dropped_lines;
static char channel_name[] = "Tactile U7/U9";

static void send_line(const char *line, int length, size_t capacity)
{
    if (length <= 0 || (size_t)length >= capacity ||
        SEGGER_RTT_Write(0, line, (unsigned)length) != (unsigned)length)
        ++dropped_lines;
}

void tactile_rtt_init(void)
{
    SEGGER_RTT_Init();
    SEGGER_RTT_SetFlagsUpBuffer(0, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
    SEGGER_RTT_SetNameUpBuffer(0, channel_name);
    SEGGER_RTT_SetNameDownBuffer(0, channel_name);
    const char text[] = "# HPM6264 GEN3 U7/U9 | J-Link RTT | SPI/POLL=runtime-configured | PRINT=1Hz | force=N\r\n"
                        "# Poll rate is host requests, not sensor internal sampling rate. Startup quiet: 3s.\r\n";
    send_line(text, sizeof(text) - 1, sizeof(text));
    const char can_text[] = "# CN1 CAN1 | arbitration=1Mbps/80% data=5Mbps/75% | PRINT=1Hz | force=N torque=Nm\r\n"
                            "# Vendor kg/kg*m interpreted as kgf/kgf*m, multiplied by 9.80665. No tare applied.\r\n";
    send_line(can_text, sizeof(can_text) - 1, sizeof(can_text));
}

void tactile_rtt_error(const char *stage, int result)
{
    char line[128];
    int n = snprintf(line, sizeof(line), "# ERROR %s result=%d\r\n", stage, result);
    send_line(line, n, sizeof(line));
}

void tactile_rtt_info(const char *text)
{
    char line[512];
    if (!text) return;
    size_t length = strlen(text);
    while (length && (text[length - 1] == '\r' || text[length - 1] == '\n')) --length;
    if (length > sizeof(line) - 3) {
        ++dropped_lines;
        return;
    }
    int n = snprintf(line, sizeof(line), "%.*s\r\n", (int)length, text);
    send_line(line, n, sizeof(line));
}

static void force_text(char *out, size_t size, int tenths)
{
    unsigned magnitude = tenths < 0 ? (unsigned)-tenths : (unsigned)tenths;
    /* Match the six-axis display precision; sensor resolution remains 0.1 N. */
    snprintf(out, size, "%c%u.%u00", tenths < 0 ? '-' : '+', magnitude / 10, magnitude % 10);
}

void tactile_rtt_port_sample(unsigned port, uint64_t time_ms, const uint8_t force[3], int fresh,
                             uint32_t valid, uint32_t errors)
{
    if (port > 1) return;
    const char *port_name = port ? "U9" : "U7";
    uint32_t current_row = row[port];
    char line[256], values[3][12] = {"--", "--", "--"}, timestamp[32];
    int n;
    if (!(current_row % 10) && port == 0u) {
        n = snprintf(line, sizeof(line), "%-5s %8s %12s %-4s %10s %10s %10s %10s %10s %10s %10s %10s\r\n",
                     "#Type", "Row", "Time(s)", "Port", "Fx(N)", "Fy(N)", "Fz(N)",
                     "Mx(Nm)", "My(Nm)", "Mz(Nm)", "Valid", "Err/Evt");
        send_line(line, n, sizeof(line));
    }
    if (fresh) {
        force_text(values[0], sizeof(values[0]), force[0] < 128 ? force[0] : (int)force[0] - 256);
        force_text(values[1], sizeof(values[1]), force[1] < 128 ? force[1] : (int)force[1] - 256);
        force_text(values[2], sizeof(values[2]), force[2]);
    }
    snprintf(timestamp, sizeof(timestamp), "%lu.%03lu", (unsigned long)(time_ms / 1000),
             (unsigned long)(time_ms % 1000));
    n = snprintf(line, sizeof(line), "%-5s %8lu %12s %-4s %10s %10s %10s %10s %10s %10s %10lu %10lu\r\n",
                 "TAC", (unsigned long)current_row, timestamp, port_name, values[0], values[1], values[2],
                 "--", "--", "--",
                 (unsigned long)valid, (unsigned long)errors);
    send_line(line, n, sizeof(line));
    if (!(current_row % 10)) {
        n = snprintf(line, sizeof(line),
                     "# STATUS port=%s row=%lu time_ms=%lu valid=%lu errors=%lu RTT_dropped_lines=%lu\r\n",
                     port_name,
                     (unsigned long)current_row, (unsigned long)time_ms, (unsigned long)valid,
                     (unsigned long)errors, (unsigned long)dropped_lines);
        send_line(line, n, sizeof(line));
    }
    ++row[port];
}

void tactile_rtt_sample(uint64_t time_ms, const uint8_t force[3], int fresh,
                        uint32_t valid, uint32_t errors)
{
    tactile_rtt_port_sample(1, time_ms, force, fresh, valid, errors);
}

void canfd_rtt_sample(uint64_t time_ms, uint64_t now)
{
    static uint32_t force_row;
    char line[384], values[6][32], stamp[32];
    int fresh = canfd_force_fresh(now), n;
    for (unsigned i = 0; i < 6; ++i) {
        n = fresh ? snprintf(values[i], sizeof(values[i]), "%+.3f", (double)canfd_diag.si[i]) :
                    snprintf(values[i], sizeof(values[i]), "--");
        if (n <= 0 || (size_t)n >= sizeof(values[i])) fresh = 0;
    }
    if (!fresh) for (unsigned i = 0; i < 6; ++i) snprintf(values[i], sizeof(values[i]), "--");
    snprintf(stamp, sizeof(stamp), "%lu.%03lu", (unsigned long)(time_ms / 1000), (unsigned long)(time_ms % 1000));
    uint32_t errors = canfd_diag.bad_frames + canfd_diag.tx_failed + canfd_diag.rx_lost + canfd_diag.error_events;
    n = snprintf(line, sizeof(line), "%-5s %8lu %12s %-4s %10s %10s %10s %10s %10s %10s %10lu %10lu\r\n",
                 "FT", (unsigned long)force_row, stamp, "CAN1", values[0], values[1], values[2], values[3], values[4], values[5],
                 (unsigned long)canfd_diag.valid, (unsigned long)errors);
    send_line(line, n, sizeof(line));
    if (!(force_row % 10)) {
        n = snprintf(line, sizeof(line),
                     "# CAN_STATUS bus=1 rx=%lu valid=%lu bad=%lu other=%lu tx_ok=%lu tx_failed=%lu fifo_lost=%lu bus_errors=%lu bus_off=%lu tec=%lu rec=%lu query_mode=%lu RTT_dropped_lines=%lu\r\n",
                     (unsigned long)canfd_diag.frames, (unsigned long)canfd_diag.valid, (unsigned long)canfd_diag.bad_frames,
                     (unsigned long)canfd_diag.other_frames, (unsigned long)canfd_diag.tx_acked, (unsigned long)canfd_diag.tx_failed,
                     (unsigned long)canfd_diag.rx_lost, (unsigned long)canfd_diag.error_events,
                     (unsigned long)!!(canfd_diag.psr & MCAN_PSR_BO_MASK),
                     (unsigned long)MCAN_ECR_TEC_GET(canfd_diag.ecr), (unsigned long)MCAN_ECR_REC_GET(canfd_diag.ecr),
                     (unsigned long)canfd_diag.polling_mode,
                     (unsigned long)dropped_lines);
        send_line(line, n, sizeof(line));
    }
    ++force_row;
}
