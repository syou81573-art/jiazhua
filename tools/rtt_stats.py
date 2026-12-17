"""Parsers and per-stream counters shared by the gripper RTT viewers."""
import math
import re


def time_us(text):
    if not re.fullmatch(r"\d+\.\d{6}", text):
        raise ValueError("Invalid timestamp")
    seconds, fraction = text.split(".")
    return int(seconds) * 1000000 + int(fraction)


def parse_imu(line):
    fields = line.split()
    if len(fields) != 10 or fields[0] != "IMU" or not fields[1].isdigit():
        raise ValueError("Invalid IMU line")
    sequence, stamp = int(fields[1]), time_us(fields[2])
    values = tuple(float(v) for v in fields[3:])
    if sequence > 0xFFFFFFFF or not all(math.isfinite(v) for v in values):
        raise ValueError("Invalid numeric value")
    if any(abs(v) > 4 for v in values[:3]) or any(abs(v) > 1000 for v in values[3:6]):
        raise ValueError("Value outside configured full scale")
    if not -231 <= values[6] <= 281:
        raise ValueError("Invalid temperature")
    return sequence, stamp, values


class SampleStats:
    def __init__(self):
        self.samples = self.gaps = self.sessions = self.intervals = self.elapsed_us = 0
        self.last_sequence = self.last_time = None
        self.min_us = self.max_us = None

    def add(self, sequence, stamp):
        if self.last_time is None or stamp < self.last_time:
            self.sessions += 1
            self.last_sequence = self.last_time = None
        if self.last_time is not None:
            interval = stamp - self.last_time
            self.elapsed_us += interval
            self.intervals += 1
            self.min_us = min(self.min_us, interval) if self.min_us is not None else interval
            self.max_us = max(self.max_us, interval) if self.max_us is not None else interval
            self.gaps += (sequence - self.last_sequence - 1) & 0xFFFFFFFF
        self.last_sequence, self.last_time = sequence, stamp
        self.samples += 1

    def summary(self):
        return {"imu_rows": self.samples, "imu_row_sequence_gaps": self.gaps, "sessions": self.sessions,
                "print_measured_hz": self.intervals * 1e6 / self.elapsed_us if self.elapsed_us else None,
                "print_interval_min_us": self.min_us, "print_interval_max_us": self.max_us}


