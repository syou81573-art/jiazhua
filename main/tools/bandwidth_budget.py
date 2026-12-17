#!/usr/bin/env python3
"""Reproduce section 1.2 of the v0x21 design; payload and wire occupancy differ."""
import argparse
import json


def budget(nominal_bps=1_000_000, data_bps=5_000_000, tactile_hz=83.3,
           imu_hz=200, force_hz=200, motor_hz=200, management_hz=40):
    if min(nominal_bps, data_bps) <= 0 or min(tactile_hz, imu_hz, force_hz, motor_hz, management_hz) < 0:
        raise ValueError("bitrates must be positive and frequencies nonnegative")
    definitions = (("two tactile arrays", tactile_hz*2*5, 64),
                   ("two tactile sums", tactile_hz*2, 16), ("IMU", imu_hz, 48),
                   ("six-axis force", force_hz, 48), ("motor commands", motor_hz, 48),
                   ("motor results", motor_hz, 64), ("management budget", management_hz, 32))
    rows = []
    for name, rate, length in definitions:
        crc_bits = 33 if length <= 16 else 38
        lower = 29/nominal_bps + (8*length + crc_bits)/data_bps
        upper = 33/nominal_bps + (10*length + crc_bits + 1)/data_bps
        rows.append(dict(name=name, frames_per_second=rate, bytes=length,
                         payload_bytes_per_second=rate*length, conservative_frame_us=upper*1e6,
                         occupancy_percent=rate*upper*100, low_occupancy_percent=rate*lower*100))
    return dict(rows=rows, frames_per_second=sum(r["frames_per_second"] for r in rows),
                payload_bytes_per_second=sum(r["payload_bytes_per_second"] for r in rows),
                occupancy_percent=sum(r["occupancy_percent"] for r in rows),
                nominal_bps=nominal_bps, data_bps=data_bps,
                limitation="Capacity estimate including framing/stuffing; excludes error retransmissions, other devices and deadline guarantees.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--nominal-bps", type=int, default=1_000_000)
    p.add_argument("--data-bps", type=int, default=5_000_000)
    p.add_argument("--tactile-hz", type=float, default=83.3)
    p.add_argument("--imu-hz", type=float, default=200)
    p.add_argument("--force-hz", type=float, default=200)
    p.add_argument("--motor-hz", type=float, default=200)
    p.add_argument("--management-hz", type=float, default=40)
    p.add_argument("--json", action="store_true")
    args = vars(p.parse_args())
    output_json = args.pop("json")
    try:
        result = budget(**args)
    except ValueError as exc:
        p.error(str(exc))
    if output_json:
        print(json.dumps(result, indent=2, allow_nan=False))
    else:
        for row in result["rows"]:
            print(f'{row["name"]:22} {row["frames_per_second"]:8.1f} frame/s {row["bytes"]:2} B '
                  f'{row["payload_bytes_per_second"]:10.1f} B/s {row["occupancy_percent"]:7.3f}%')
        print(f'TOTAL: {result["frames_per_second"]:.1f} frame/s; '
              f'{result["payload_bytes_per_second"]:.1f} B/s; {result["occupancy_percent"]:.2f}%')
        print(result["limitation"])


if __name__ == "__main__":
    main()
