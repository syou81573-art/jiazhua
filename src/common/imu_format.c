#include "imu_format.h"
#include <stdio.h>

static int32_t scale_round(int16_t raw, int32_t scale, int32_t denominator)
{
    int64_t n = (int64_t)raw * scale;
    return n >= 0 ? (n + denominator / 2) / denominator : -((-n + denominator / 2) / denominator);
}

static void fixed(char *out, size_t size, int32_t value, unsigned decimals, int plus)
{
    uint32_t magnitude = value < 0 ? (uint32_t)-value : (uint32_t)value;
    unsigned divisor = 1, i;
    for (i = 0; i < decimals; ++i) divisor *= 10;
    snprintf(out, size, "%s%lu.%0*lu", value < 0 ? "-" : (plus ? "+" : ""),
             (unsigned long)(magnitude / divisor), (int)decimals, (unsigned long)(magnitude % divisor));
}

static void timestamp(char *out, size_t size, uint64_t us)
{
    snprintf(out, size, "%lu.%06lu", (unsigned long)(us / 1000000), (unsigned long)(us % 1000000));
}

int format_imu_text(char *out, size_t capacity, uint32_t sequence,
                    uint64_t time_us, const int16_t raw[7])
{
    char values[7][16], time[32];
    unsigned i;
    timestamp(time, sizeof(time), time_us);
    for (i = 0; i < 3; ++i) {
        fixed(values[i], sizeof(values[i]), scale_round(raw[i], 40000, 32768), 4, 1);
        fixed(values[i + 3], sizeof(values[i + 3]), scale_round(raw[i + 3], 1000000, 32768), 3, 1);
    }
    fixed(values[6], sizeof(values[6]), 2500 + scale_round(raw[6], 100, 128), 2, 0);
    return snprintf(out, capacity, "IMU %8lu %12s %7s %7s %7s %9s %9s %9s %7s\r\n",
        (unsigned long)sequence, time, values[0], values[1], values[2], values[3], values[4], values[5], values[6]);
}
