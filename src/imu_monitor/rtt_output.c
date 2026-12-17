#include "rtt_output.h"
#include "SEGGER_RTT.h"
#include "imu_format.h"
#include <stdio.h>
#include <string.h>

static uint32_t row, dropped_lines, last_samples;
/* RTT host accesses AXI SRAM via the system bus, not CPU-local ILM strings. */
static char channel_name[] = "IMU";

static void send_line(const char *line, int length, size_t capacity)
{
    if (length <= 0 || (size_t)length >= capacity ||
        SEGGER_RTT_Write(0, line, (unsigned)length) != (unsigned)length)
        ++dropped_lines;
}

void rtt_output_init(void)
{
    SEGGER_RTT_Init();
    SEGGER_RTT_SetFlagsUpBuffer(0, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
    SEGGER_RTT_SetNameUpBuffer(0, channel_name);
    SEGGER_RTT_SetNameDownBuffer(0, channel_name);
    const char text[] = "# HPM6264 ICM45686 | J-Link RTT | ODR=800Hz PRINT=1Hz | accel=+/-4g gyro=+/-1000dps\r\n";
    send_line(text, sizeof(text) - 1, sizeof(text));
}

void rtt_output_error(const char *stage, int result)
{
    char line[128];
    int n = snprintf(line, sizeof(line), "# ERROR %s result=%d\r\n", stage, result);
    send_line(line, n, sizeof(line));
}

void rtt_output_sample(uint64_t time_us, const inv_imu_sensor_data_t *sample,
                       uint32_t samples, uint32_t errors)
{
    char line[256];
    int n;
    if (!(row % 10)) {
        n = snprintf(line, sizeof(line), "#   %8s %12s %7s %7s %7s %9s %9s %9s %7s\r\n",
                     "Row", "Time(s)", "Ax(g)", "Ay(g)", "Az(g)",
                     "Gx(dps)", "Gy(dps)", "Gz(dps)", "Temp(C)");
        send_line(line, n, sizeof(line));
    }
    if (samples != last_samples) {
        int16_t raw[7];
        for (unsigned i = 0; i < 3; ++i) {
            raw[i] = sample->accel_data[i];
            raw[i + 3] = sample->gyro_data[i];
        }
        raw[6] = sample->temp_data;
        n = format_imu_text(line, sizeof(line), row, time_us, raw);
    } else {
        n = snprintf(line, sizeof(line), "# IMU NO_NEW_DATA row=%lu errors=%lu\r\n",
                     (unsigned long)row, (unsigned long)errors);
    }
    send_line(line, n, sizeof(line));
    last_samples = samples;
    if (!(row % 10)) {
        n = snprintf(line, sizeof(line),
                     "# STATUS row=%lu time_ms=%lu samples=%lu errors=%lu RTT_dropped_lines=%lu\r\n",
                     (unsigned long)row, (unsigned long)(time_us / 1000),
                     (unsigned long)samples, (unsigned long)errors,
                     (unsigned long)dropped_lines);
        send_line(line, n, sizeof(line));
    }
    ++row;
}
