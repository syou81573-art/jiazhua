#!/usr/bin/env python3
"""Offline latest-value reference replay; this is NOT a physical device emulator.

Without --input generates deterministic synthetic samples at IMU 6400 Hz, force
1000 Hz and two tactile arrays/sums 83.3 Hz. --input accepts chronological JSONL:
{"stream":"imu","timestamp_us":123,"a":[1,2,3],"g":[4,5,6],"temp":2500}
{"stream":"force","timestamp_us":123,"axes":[1,2,3,0.1,0.2,0.3]}
{"stream":"tact1_array","timestamp_us":123,"points":[[0,0,1],...(77 points)]}
{"stream":"tact1_sum","timestamp_us":123,"xyz":[0,0,1],"status":0}
Optional cfg_revision defaults to 1. IMU a/g use micro SI units, temp centi-C;
force is N/Nm; tactile is raw int8/int8/uint8. Input timestamps must start from
the same zero reference as --duration. Valid source frames have already been
parsed before this input boundary; unknown force wire formats are not invented.
Output is CAN0 JSONL, readily piped to can0_host.py decode.
"""
import argparse
import bisect
import json
import math
import struct
import sys
from can0_host import Frame, header, require, VALID, STALE, REPEATED, TIME_APPROX

STREAMS = ("imu", "force", "tact1_array", "tact1_sum", "tact2_array", "tact2_sum")
BASES = (0x240, 0x200, 0x300, 0x280, 0x320, 0x2A0)


def synthetic_samples(duration_us):
    sources = []
    for stream_index, stream in enumerate(STREAMS):
        rate_millihz = 6_400_000 if stream_index == 0 else 1_000_000 if stream_index == 1 else 83300
        for index in range(duration_us*rate_millihz//1_000_000_000 + 1):
            stamp = index*1_000_000_000//rate_millihz
            row = dict(stream=stream, timestamp_us=stamp, cfg_revision=1)
            if stream == "imu":
                row.update(a=[index, -index, 9806650], g=[index*2, 0, -index], temp=2500)
            elif stream == "force":
                row["axes"] = [index/100, -index/100, 1.0, 0.1, -0.2, 0.3]
            elif "array" in stream:
                row["points"] = [[(point+index)%255-127, (index-point)%255-127, (point+index)%256] for point in range(77)]
            else:
                row.update(xyz=[index%127, -(index%127), index%256], status=0)
            sources.append(row)
    return sorted(sources, key=lambda r: r["timestamp_us"])


def validate_sample(row):
    require(row["stream"] in STREAMS, "unknown source stream")
    require(isinstance(row["timestamp_us"], int) and 0 <= row["timestamp_us"] < 1 << 64, "invalid source timestamp")
    cfg = row.get("cfg_revision", 1)
    require(isinstance(cfg, int) and 0 <= cfg < 1 << 32, "invalid cfg_revision")
    stream = row["stream"]
    try:
        if stream == "imu":
            require(len(row["a"]) == len(row["g"]) == 3, "IMU needs 3 acceleration and 3 gyro axes")
            struct.pack("<6ih", *row["a"], *row["g"], row["temp"])
        elif stream == "force":
            require(len(row["axes"]) == 6 and all(math.isfinite(v) for v in row["axes"]), "force needs six finite axes")
            struct.pack("<6f", *row["axes"])
        elif "array" in stream:
            require(len(row["points"]) == 77, "tactile array needs all 77 points")
            for point in row["points"]:
                struct.pack("<bbB", *point)
        else:
            struct.pack("<bbBB", *row["xyz"], row.get("status", 0))
    except (struct.error, OverflowError, TypeError) as exc:
        raise ValueError(f"invalid {stream} sample values: {exc}") from exc


def encode_snapshot(stream_index, row, source_seq, report_seq, new_count, flags, now_us, node=1):
    base = BASES[stream_index]
    cfg = row.get("cfg_revision", 1) if row else 0
    stamp = row["timestamp_us"] if row else 0
    frames = []
    for fragment in range(5 if stream_index in (2, 4) else 1):
        p = header(base, node, report_seq & 0xFFFF, stamp & 0xFFFFFFFF, flags)
        if stream_index == 0:
            struct.pack_into("<6ihHIIH", p, 8, *(row["a"]+row["g"] if row else [0]*6),
                             row["temp"] if row else 0, 0x7F if row else 0, cfg, source_seq & 0xFFFFFFFF, new_count)
        elif stream_index == 1:
            struct.pack_into("<6fIIH", p, 8, *(row["axes"] if row else [0]*6), source_seq & 0xFFFFFFFF, cfg, new_count)
            struct.pack_into("<H", p, 44, 0x3F if row else 0)
        elif stream_index in (2, 4):
            first = fragment*16
            count = 13 if fragment == 4 else 16
            struct.pack_into("<BBHBBH", p, 8, fragment, 5, first, count, 0, cfg & 0xFFFF)
            for offset in range(count):
                struct.pack_into("<bbB", p, 16+offset*3, *(row["points"][first+offset] if row else [0]*3))
        else:
            struct.pack_into("<bbBBH", p, 8, *(row["xyz"] if row else [0]*3),
                             row.get("status", 0) if row else 0, cfg & 0xFFFF)
        frames.append(Frame(base+node, bytes(p), time_us=now_us))
    return frames


def replay(samples, duration_us, node=1):
    require(1 <= node <= 31 and duration_us > 0, "invalid node/duration")
    by_stream = {key: [] for key in STREAMS}
    previous_stamp = -1
    for sample in samples:
        validate_sample(sample)
        require(sample["timestamp_us"] >= previous_stamp, "input must be in chronological order")
        previous_stamp = sample["timestamp_us"]
        by_stream[sample["stream"]].append(sample)
    reports = []
    for stream_index, stream in enumerate(STREAMS):
        rows = by_stream[stream]
        stamps = [row["timestamp_us"] for row in rows]
        rate = 200000 if stream_index < 2 else 83300
        stale_us = 10000 if stream_index < 2 else 36000
        previous_count = None
        report_seq = 0
        for tick in range(1, duration_us*rate//1_000_000_000+1):
            now = tick*1_000_000_000//rate
            count = bisect.bisect_right(stamps, now)
            row = rows[count-1] if count else None
            flags = TIME_APPROX  # Synthetic/replay arrival timestamps; no hardware synchronization claim.
            if row is not None and now-row["timestamp_us"] <= stale_us:
                flags |= VALID
            else:
                flags |= STALE
            if row is not None and previous_count is not None and count == previous_count:
                flags |= REPEATED
            new_count = min(count-previous_count, 65535) if previous_count is not None else 0
            if row is not None:
                previous_count = count
            reports.extend(encode_snapshot(stream_index, row, count, report_seq, new_count, flags, now, node))
            report_seq += 1
    return sorted(reports, key=lambda frame: (frame.time_us, frame.id))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--input", help="source JSONL instead of deterministic synthetic data")
    p.add_argument("--duration", type=float, default=1.0, help="seconds from source time zero")
    p.add_argument("--node", type=int, default=1)
    args = p.parse_args()
    try:
        require(math.isfinite(args.duration) and 0 < args.duration <= 3600, "duration must be 0..3600 seconds")
        duration_us = int(args.duration*1_000_000)
        if args.input:
            with open(args.input, encoding="utf-8-sig") as source:
                samples = [json.loads(line) for line in source if line.strip()]
        else:
            samples = synthetic_samples(duration_us)
        frames = replay(samples, duration_us, args.node)
        for frame in frames:
            print(json.dumps(frame.to_dict(), allow_nan=False))
        print(f"offline replay: {len(samples)} parsed source samples, {len(frames)} CAN0 frames; no bus opened", file=sys.stderr)
    except (ValueError, KeyError, OSError, TypeError) as exc:
        p.error(str(exc))


if __name__ == "__main__":
    main()
