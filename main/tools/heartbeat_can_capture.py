"""Receive HPM 20-byte heartbeats through COM6 SLCAN 2.5 in normal ACK mode.

Only temporary adapter configuration commands are sent. This program never
transmits CAN application frames, enables motors, or changes persistent settings.
"""
import argparse
import datetime as dt
import json
import math
from pathlib import Path
import re
import struct
import sys
import time


ROOT = Path(__file__).resolve().parents[2]
ADAPTER_SERIAL = "207A305B53305008"
ADAPTER_VID, ADAPTER_PID = 0x16D0, 0x117E
DLC_LENGTH = (0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64)
RUNTIME_NAMES = ("INITIALIZING", "READY", "FAULT")
MOTOR_NAMES = ("IDLE", "ACTIVE", "STOPPING", "FAULT")
CONFIG_COMMANDS = ("MF", "MDES", "Ma", "s1,127,32,32", "y1,23,8,8", "ON")
ALLOWED_COMMANDS = frozenset(("\rC", "C", "V", *CONFIG_COMMANDS))


def decode_heartbeat(line, node=1):
    """Return one external standard FD+BRS heartbeat, None for other traffic."""
    prefix = "b" + format(0x700 + node, "03X")
    if line[:4].upper() != prefix.upper() or not line.startswith("b"):
        return None
    if not re.fullmatch(r"b[0-9A-Fa-f]{3}B[0-9A-Fa-f]{40}S?", line):
        raise ValueError("Heartbeat must be standard FD+BRS with DLC B and exactly 20 bytes")
    raw = bytes.fromhex(line[5:45])
    version, flags, seq, stamp, boot, uptime, ready, state, faults = struct.unpack("<BBHIIIBBH", raw)
    runtime, motor = state & 15, state >> 4
    if version != 0x27 or flags != 0:
        raise ValueError("Heartbeat requires version 0x27 and flags=0")
    if runtime >= len(RUNTIME_NAMES) or motor >= len(MOTOR_NAMES):
        raise ValueError("Undefined heartbeat state enum")
    if faults & ~0x01FF:
        raise ValueError("Reserved fault_mask bits must be zero")
    return {
        "id": int(line[1:4], 16), "fd": True, "brs": True, "extended": False,
        "dlc": 11, "data_length": 20, "version": version, "flags": flags,
        "seq": seq, "time_us": stamp, "boot_id": boot, "uptime_ms": uptime,
        "ready_mask": ready, "state": state, "runtime_state": runtime,
        "runtime_name": RUNTIME_NAMES[runtime], "motor_state": motor,
        "motor_name": MOTOR_NAMES[motor], "fault_mask": faults,
        "error_passive": line.endswith("S"), "raw": raw.hex().upper(),
    }


def decode_error(line):
    if not re.fullmatch(r"E[0-9A-Fa-f]{8}", line):
        return None
    return {"raw": line, "bus_status": int(line[1], 16),
            "last_protocol_error": int(line[2], 16),
            "firmware_error_flags": int(line[3:5], 16),
            "tx_error_count": int(line[5:7], 16), "rx_error_count": int(line[7:9], 16)}


class Capture:
    def __init__(self, summary):
        self.summary = summary
        self.previous = None

    def add(self, frame):
        s = self.summary
        s["received_heartbeats"] += 1
        s["error_passive_heartbeats"] += int(frame["error_passive"])
        if self.previous is None:
            s["first_heartbeat"] = frame
        elif frame["boot_id"] != self.previous["boot_id"]:
            s["observed_restarts"] += 1
        else:
            step = (frame["seq"] - self.previous["seq"]) & 0xFFFF
            elapsed = (frame["time_us"] - self.previous["time_us"]) & 0xFFFFFFFF
            if step == 0:
                s["duplicate_sequences"] += 1
            elif step >= 0x8000:
                s["out_of_order_sequences"] += 1
            else:
                s["missing_sequences"] += step - 1
                error = abs(elapsed - step * 100000)
                s["max_interval_error_us"] = max(s["max_interval_error_us"], error)
                if error > 2000 * step:
                    s["bad_time_intervals"] += 1
                if 0 < elapsed < 0x80000000:
                    s["sequence_steps"] += step
                    s["interval_total_us"] += elapsed
                    s["observed_intervals"] += 1
        self.previous = frame
        s["last_heartbeat"] = frame
        total = s["interval_total_us"]
        s["frame_generation_hz"] = s["sequence_steps"] * 1e6 / total if total else None
        s["received_record_hz"] = s["observed_intervals"] * 1e6 / total if total else None


class Adapter:
    def __init__(self, port, wire_log, callback):
        import serial
        self.port = serial.Serial(port=None, baudrate=115200, timeout=0.05, write_timeout=1)
        self.port.port = port
        self.port.dtr = self.port.rts = False
        self.wire_log, self.callback, self.pending = wire_log, callback, b""
        self.port.open()

    def record(self, direction, line):
        stamp = dt.datetime.now().astimezone().isoformat()
        self.wire_log.write(stamp + " " + direction + " " + repr(line) + "\n")
        self.wire_log.flush()
        if direction == "RX":
            self.callback(line, stamp)

    def send(self, command):
        if command not in ALLOWED_COMMANDS:
            raise ValueError("Only adapter configuration commands are permitted")
        # Do not let a logging failure prevent the adapter-close command.
        self.port.write((command + "\r").encode("ascii"))
        self.record("TX", command)

    def read(self):
        self.pending += self.port.read(max(1, self.port.in_waiting))
        if len(self.pending) > 65536:
            raise RuntimeError("Oversized unterminated SLCAN response")
        lines = []
        while b"\r" in self.pending:
            raw, self.pending = self.pending.split(b"\r", 1)
            line = raw.decode("ascii", errors="replace")
            self.record("RX", line)
            lines.append(line)
        return lines

    def command(self, command, version=False, close=False):
        self.send(command)
        deadline = time.monotonic() + (0.15 if close else 1.0)
        while time.monotonic() < deadline:
            for line in self.read():
                if version and line.startswith("+Board:"):
                    return dict(field.split(": ", 1) for field in line[1:].split("\t"))
                if not version and not close and line == "#":
                    return None
                if "\x07" in line or (line.startswith("#") and line != "#"):
                    raise RuntimeError("SLCAN command rejected: " + repr(line))
        if not close:
            raise TimeoutError("No confirmed adapter reply to " + repr(command))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM6")
    parser.add_argument("--seconds", type=float, default=30,
                        help="Duration in seconds; 0 continues until Ctrl+C or stop marker")
    parser.add_argument("--out", type=Path, help="New capture directory, must not exist")
    parser.add_argument("--stop-file", type=Path)
    parser.add_argument("--node", type=int, default=1)
    args = parser.parse_args(argv)
    if not math.isfinite(args.seconds) or args.seconds < 0:
        parser.error("seconds must be finite and nonnegative")
    if not 1 <= args.node <= 31:
        parser.error("node must be 1..31")
    folder = (args.out or ROOT / "captures" /
              dt.datetime.now().strftime("heartbeat_can_%Y%m%d_%H%M%S_%f")).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    summary = {
        "started_at": dt.datetime.now().astimezone().isoformat(), "port": args.port,
        "adapter_serial": ADAPTER_SERIAL, "nominal_bitrate": 1000000,
        "data_bitrate": 5000000, "nominal_sample_point_percent": 80,
        "data_sample_point_percent": 75, "nominal_timing": [1, 127, 32, 32],
        "data_timing": [1, 23, 8, 8], "mode": "normal_receive_with_CAN_ACK",
        "application_frames_transmitted": 0, "flash_written": False,
        "heartbeat_id": "0x%03X" % (0x700 + args.node),
        "serial_lines": 0, "received_heartbeats": 0, "malformed_heartbeats": 0,
        "error_passive_heartbeats": 0, "missing_sequences": 0,
        "duplicate_sequences": 0, "out_of_order_sequences": 0,
        "observed_restarts": 0, "bad_time_intervals": 0,
        "max_interval_error_us": 0, "time_tolerance_us": 2000,
        "sequence_steps": 0, "observed_intervals": 0, "interval_total_us": 0,
        "adapter_error_reports": 0, "adapter_error_examples": [],
        "parse_error_examples": [], "adapter_opened": False, "adapter_closed": False,
        "error": None,
    }
    capture = Capture(summary)

    def checkpoint():
        (folder / "summary.json").write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
                                             encoding="utf-8")

    checkpoint()
    adapter = None
    print("CAN heartbeat capture: " + str(folder), flush=True)
    try:
        from serial.tools import list_ports
        ports = [p for p in list_ports.comports()
                 if p.device.upper() == args.port.upper() and p.vid == ADAPTER_VID
                 and p.pid == ADAPTER_PID and p.serial_number == ADAPTER_SERIAL]
        if len(ports) != 1:
            raise RuntimeError("Expected verified SLCAN adapter 16D0:117E / " + ADAPTER_SERIAL +
                               " on " + args.port)
        with (folder / "heartbeat_can.txt").open("w", encoding="utf-8") as wire_log, \
                (folder / "heartbeat_frames.jsonl").open("w", encoding="utf-8") as frames_log:
            def on_line(line, stamp):
                summary["serial_lines"] += 1
                error = decode_error(line)
                if error is not None:
                    summary["last_adapter_error"] = error
                    if line != "E00000000":
                        summary["adapter_error_reports"] += 1
                        if len(summary["adapter_error_examples"]) < 100:
                            summary["adapter_error_examples"].append(error)
                    print("CAN " + line, flush=True)
                    checkpoint()
                    return
                try:
                    frame = decode_heartbeat(line, args.node)
                except ValueError as exc:
                    summary["malformed_heartbeats"] += 1
                    if len(summary["parse_error_examples"]) < 20:
                        summary["parse_error_examples"].append({"line": line, "error": str(exc)})
                    checkpoint()
                    return
                if frame is None:
                    return
                frame["received_at"] = stamp
                capture.add(frame)
                frames_log.write(json.dumps(frame, ensure_ascii=False) + "\n")
                frames_log.flush()
                print("CAN RX id=0x{id:03X} seq={seq} uptime_ms={uptime_ms} "
                      "ready=0x{ready_mask:02X} runtime={runtime_name} motor={motor_name} "
                      "fault=0x{fault_mask:04X} raw={raw}".format(**frame), flush=True)
                checkpoint()

            try:
                adapter = Adapter(args.port, wire_log, on_line)
                adapter.command("\rC", close=True)
                info = adapter.command("V", version=True)
                summary["adapter"] = info
                if (info.get("Clock") != "160" or info.get("Serial") != ADAPTER_SERIAL or
                        info.get("MCU") != "STM32G431" or int(info.get("Slcan", "0")) < 100):
                    raise RuntimeError("Adapter identity/clock differs from validated SLCAN hardware")
                limits = [int(x) for x in info.get("Limits", "").split(",") if x]
                required = [1, 127, 32, 32, 1, 23, 8, 8]
                if len(limits) != 8 or any(limit < need for limit, need in zip(limits, required)):
                    raise RuntimeError("Adapter timing limits do not support requested 1M/5M configuration")
                for command in CONFIG_COMMANDS:
                    adapter.command(command)
                summary["adapter_opened"] = True
                checkpoint()
                print("CAN FD 1M/5M normal mode: receive + ACK; application TX disabled.", flush=True)
                started = time.monotonic()
                try:
                    while not args.seconds or time.monotonic() - started < args.seconds:
                        if args.stop_file and args.stop_file.exists():
                            summary["stopped_by_marker"] = True
                            break
                        adapter.read()
                finally:
                    summary["capture_elapsed_s"] = time.monotonic() - started
            finally:
                if adapter:
                    try:
                        adapter.command("C", close=True)
                        summary["adapter_closed"] = True
                    except Exception as exc:
                        summary["adapter_close_error"] = str(exc)
                    finally:
                        adapter.port.close()
    except KeyboardInterrupt:
        summary["stopped_by_keyboard"] = True
    except Exception as exc:
        summary["error"] = str(exc)
        print("ERROR: " + str(exc), file=sys.stderr, flush=True)
    finally:
        summary["finished_at"] = dt.datetime.now().astimezone().isoformat()
        summary["external_CAN_heartbeat_received"] = bool(summary["received_heartbeats"])
        summary["passed"] = bool(summary["received_heartbeats"] and not any(summary[key] for key in
            ("error", "malformed_heartbeats", "duplicate_sequences", "out_of_order_sequences",
             "bad_time_intervals", "adapter_error_reports")) and summary["adapter_closed"])
        checkpoint()
        print("Saved {received_heartbeats} external CAN heartbeat frames: ".format(**summary) + str(folder), flush=True)
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
