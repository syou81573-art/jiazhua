"""Load the HPM heartbeat RAM image and print verified 20-byte RTT frame records.

RTT records prove frame construction. Only the separately reported tx_ok counter
represents firmware-observed CAN transmission completion; this tool does not
receive or acknowledge CAN frames on the physical bus.
"""
import argparse
import csv
import datetime as dt
import hashlib
import json
import math
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[2]
# The SDK Python uses an isolated ._pth and needs this explicit helper path.
sys.path.insert(0, str(ROOT / "tools"))
from jlink_common import (DEFAULT_SDK, RttReader, configure_jtag_speed, free_port,
                          jtag_khz, stop_server, validate_image)


PERIOD_US = 100000
TIME_TOLERANCE_US = 2000
RUNTIME_NAMES = ("INITIALIZING", "READY", "FAULT")
MOTOR_NAMES = ("IDLE", "ACTIVE", "STOPPING", "FAULT")
HB_PATTERN = re.compile(
    r"HB id=(0x[0-9A-Fa-f]+) seq=(\d+) time_us=(\d+) "
    r"boot=(0x[0-9A-Fa-f]+) uptime_ms=(\d+) ready=(0x[0-9A-Fa-f]+) "
    r"runtime=(\d+) motor=(\d+) fault=(0x[0-9A-Fa-f]+) "
    r"tx_ok=(\d+) tx_error=(\d+) raw=([0-9A-F]{40})")
CSV_FIELDS = ("received_at", "id", "seq", "time_us", "boot_id", "uptime_ms",
              "ready_mask", "runtime_state", "runtime_name", "motor_state",
              "motor_name", "fault_mask", "tx_ok", "tx_error", "raw")


def parse_heartbeat(line):
    """Decode a firmware line and cross-check every on-wire field it repeats."""
    match = HB_PATTERN.fullmatch(line)
    if not match:
        raise ValueError("Malformed HB record; expected named fields and 40 uppercase hex digits")
    fields = match.groups()
    values = [int(value, 16 if value.startswith("0x") else 10) for value in fields[:-1]]
    (can_id, sequence, stamp, boot, uptime, ready, runtime, motor, fault,
     tx_ok, tx_error) = values
    raw = bytes.fromhex(fields[-1])
    version, flags, raw_seq, raw_stamp, raw_boot, raw_uptime, raw_ready, state, raw_fault = \
        struct.unpack("<BBHIIIBBH", raw)
    if version != 0x27 or flags != 0:
        raise ValueError("Expected heartbeat version 0x27 with flags=0")
    if not 0x701 <= can_id <= 0x71F:
        raise ValueError("Heartbeat CAN ID must be 0x700 + node 1..31")
    if runtime >= len(RUNTIME_NAMES) or motor >= len(MOTOR_NAMES):
        raise ValueError("Unknown runtime_state or motor_state")
    if fault & ~0x01FF:
        raise ValueError("Reserved fault_mask bits must be zero")
    if tx_ok > 0xFFFFFFFF or tx_error > 0xFFFFFFFF:
        raise ValueError("TX counters must fit uint32")
    stated = (sequence, stamp, boot, uptime, ready, runtime, motor, fault)
    decoded = (raw_seq, raw_stamp, raw_boot, raw_uptime, raw_ready,
               state & 0x0F, state >> 4, raw_fault)
    if stated != decoded:
        raise ValueError("Named HB fields disagree with the raw 20-byte frame")
    return dict(zip(CSV_FIELDS[1:], (
        can_id, sequence, stamp, boot, uptime, ready, runtime, RUNTIME_NAMES[runtime],
        motor, MOTOR_NAMES[motor], fault, tx_ok, tx_error, fields[-1])))


def symbol_address(nm, name):
    match = re.search(r"^([0-9a-fA-F]+)\s+[BbDd]\s+" + re.escape(name) + r"$", nm, re.M)
    if not match:
        raise ValueError("Firmware has no " + name + " symbol")
    return int(match[1], 16)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-root", type=Path, default=DEFAULT_SDK)
    parser.add_argument("--elf", type=Path,
                        default=ROOT / "main/build/heartbeat/output/demo.elf")
    parser.add_argument("--seconds", type=float, default=20,
                        help="Capture duration, default 20; 0 continues until Ctrl+C")
    parser.add_argument("--out", type=Path, help="New output directory; it must not exist")
    parser.add_argument("--attach", action="store_true",
                        help="Verify the running RAM image and read RTT without halt/reload")
    parser.add_argument("--jtag-khz", type=jtag_khz, default=14000)
    parser.add_argument("--tcl-port", type=int, default=6666)
    parser.add_argument("--stop-file", type=Path, help="Stop cleanly when this file exists")
    args = parser.parse_args(argv)
    if not math.isfinite(args.seconds) or args.seconds < 0:
        parser.error("seconds must be finite and nonnegative")
    if not 1 <= args.tcl_port <= 65535:
        parser.error("tcl-port must be 1..65535")
    sdk, elf = args.sdk_root.resolve(), args.elf.resolve()
    firmware = elf.with_suffix(".bin")
    binary = firmware.read_bytes()
    validate_image(elf, binary)
    # Paths are inserted into Tcl brace quoting. Reject Tcl metacharacters that
    # would terminate that quoting rather than interpreting a crafted path.
    if any(char in firmware.as_posix() for char in "{}\r\n"):
        raise ValueError("Firmware path contains unsupported Tcl quoting characters")
    free_port(args.tcl_port)
    nm_exe = sdk / "toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe"
    nm = subprocess.check_output([str(nm_exe), "-n", str(elf)], text=True)
    rtt_address = symbol_address(nm, "_SEGGER_RTT")
    if not 0x01080000 <= rtt_address < 0x010A0000:
        raise ValueError("RTT control block must be in noncacheable AXI SRAM")
    folder = (args.out or ROOT / "captures" /
              dt.datetime.now().strftime("heartbeat_%Y%m%d_%H%M%S_%f")).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    config = configure_jtag_speed((ROOT / "config/jlink.cfg").read_text(encoding="utf-8"),
                                  args.jtag_khz)
    config = config.replace("gdb port 3333", "gdb port disabled")
    config = config.replace("tcl port disabled", "tcl port " + str(args.tcl_port))
    config += '\nif {![hpm6264.cpu0 was_examined]} { error "CPU examination failed" }\n'
    if args.attach:
        # Use physical system-bus reads, including image verification. There is
        # no halt, reset, load_image or resume in the attach command sequence.
        config += 'riscv set_mem_access sysbus\nriscv virt2phys_mode off\n'
        config += f'verify_image {{{firmware.as_posix()}}} 0 bin\necho HEARTBEAT_IMAGE_VERIFIED\n'
    else:
        # The running main image has an active watchdog. Pause it immediately
        # after halt so RAM load/verify cannot be interrupted by a reset into
        # the previous Flash application. New firmware initializes it again.
        config += f'''halt 5000
mww 0xF0090018 0x5AA5
mww 0xF0090010 0
load_image {{{firmware.as_posix()}}} 0 bin
verify_image {{{firmware.as_posix()}}} 0 bin
echo HEARTBEAT_IMAGE_VERIFIED
resume 0
sleep 300
riscv set_mem_access sysbus
riscv virt2phys_mode off
'''
    config += 'echo HEARTBEAT_RTT_READY\n'
    cfg = folder / "jlink-rtt.cfg"
    cfg.write_text(config, encoding="utf-8")
    log_path = folder / "openocd.log"
    summary = {
        "pid": os.getpid(), "started_at": dt.datetime.now().astimezone().isoformat(),
        "transport": "J-Link / OpenOCD RTT / physical system bus",
        "elf": str(elf), "image_sha256": hashlib.sha256(binary).hexdigest(),
        "attach_only": args.attach, "flash_written": False,
        "watchdog_paused_for_ram_download": not args.attach,
        "requested_jtag_khz": args.jtag_khz, "frame_bytes": 20, "dlc": 11,
        "version": "0x27", "configured_heartbeat_hz": 10,
        "time_tolerance_us": TIME_TOLERANCE_US,
        "heartbeat_lines": 0, "valid_heartbeats": 0, "malformed_heartbeats": 0,
        "missing_sequences": 0, "duplicate_sequences": 0,
        "out_of_order_sequences": 0, "bad_time_intervals": 0,
        "observed_restarts": 0, "counter_discontinuities": 0,
        "sequence_steps": 0, "observed_intervals": 0, "interval_total_us": 0,
        "max_interval_error_us": 0, "tx_ok_delta": 0, "tx_error_delta": 0,
        "ram_image_verified": False, "discarded_backlog_on_attach": False,
        "can_bus_capture_performed": False,
        "tx_counter_meaning": "Firmware-reported CAN completion/error counters; RTT output alone is not CAN delivery",
        "parse_errors": [], "error": None,
    }
    previous = None
    proc = None

    def checkpoint():
        total = summary["interval_total_us"]
        summary["frame_generation_hz"] = summary["sequence_steps"] * 1e6 / total if total else None
        summary["observed_record_hz"] = summary["observed_intervals"] * 1e6 / total if total else None
        summary["can_tx_completion_observed"] = bool(summary["tx_ok_delta"])
        (folder / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2) + "\n",
                                             encoding="utf-8")

    print("HEARTBEAT: " + ("attach + read-only RAM verification" if args.attach else "RAM download + verify") +
          "; logs: " + str(folder), flush=True)
    print("RTT shows generated frames; tx_ok/tx_error are separate firmware CAN counters.", flush=True)
    checkpoint()
    try:
        with log_path.open("w", encoding="utf-8") as debug_log:
            proc = subprocess.Popen([str(sdk / "tools/openocd/openocd.exe"),
                                     "-s", str(sdk / "hpm_sdk/boards/openocd"),
                                     "-s", str(sdk / "tools/openocd/tcl"), "-f", str(cfg)],
                                    cwd=ROOT, stdout=debug_log, stderr=subprocess.STDOUT,
                                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            started = time.monotonic()
            while True:
                startup = log_path.read_text(encoding="utf-8", errors="replace")
                if "Error:" in startup:
                    raise RuntimeError("OpenOCD reported an error; inspect openocd.log")
                if "HEARTBEAT_RTT_READY" in startup:
                    break
                if proc.poll() is not None:
                    raise RuntimeError("OpenOCD exited during startup; inspect openocd.log")
                if time.monotonic() - started > 90:
                    raise TimeoutError("OpenOCD startup exceeded 90 seconds")
                time.sleep(0.1)
            if "HEARTBEAT_IMAGE_VERIFIED" not in startup:
                raise RuntimeError("RAM image verification was not confirmed")
            summary["ram_image_verified"] = True
            with socket.create_connection(("127.0.0.1", args.tcl_port), timeout=3) as client, \
                    (folder / "heartbeat.txt").open("w", encoding="utf-8") as raw_file, \
                    (folder / "heartbeat.csv").open("w", encoding="utf-8", newline="") as csv_file:
                reader = RttReader(client, rtt_address)
                if reader.command("hpm6264.cpu0 curstate") != "running":
                    raise RuntimeError("CPU is not running")
                if args.attach:
                    reader.discard_pending()
                    summary["discarded_backlog_on_attach"] = True
                writer = csv.DictWriter(csv_file, fieldnames=CSV_FIELDS)
                writer.writeheader()
                stream_start = last_heartbeat = time.monotonic()
                pending = b""
                try:
                    while not args.seconds or time.monotonic() - stream_start < args.seconds:
                        if args.stop_file and args.stop_file.exists():
                            summary["stopped_by_marker"] = True
                            break
                        if proc.poll() is not None:
                            raise RuntimeError("OpenOCD exited during capture")
                        if time.monotonic() - last_heartbeat > 10:
                            raise TimeoutError("No valid heartbeat RTT record for 10 seconds")
                        chunk = reader.read()
                        if not chunk:
                            time.sleep(0.025)
                            continue
                        pending += chunk
                        if len(pending) > 16384:
                            raise ValueError("RTT line exceeded 16384 bytes")
                        while b"\n" in pending:
                            line_bytes, pending = pending.split(b"\n", 1)
                            line = line_bytes.rstrip(b"\r").decode("ascii", errors="replace")
                            print(line, flush=True)
                            raw_file.write(line + "\n")
                            raw_file.flush()
                            if not line.startswith("HB "):
                                continue
                            summary["heartbeat_lines"] += 1
                            try:
                                row = parse_heartbeat(line)
                            except ValueError as exc:
                                summary["malformed_heartbeats"] += 1
                                if len(summary["parse_errors"]) < 20:
                                    summary["parse_errors"].append(str(exc))
                                checkpoint()
                                continue
                            last_heartbeat = time.monotonic()
                            row["received_at"] = dt.datetime.now().astimezone().isoformat()
                            writer.writerow(row)
                            csv_file.flush()
                            summary["valid_heartbeats"] += 1
                            if previous is None:
                                summary["first_heartbeat"] = row
                            elif row["boot_id"] != previous["boot_id"]:
                                summary["observed_restarts"] += 1
                            else:
                                step = (row["seq"] - previous["seq"]) & 0xFFFF
                                elapsed = (row["time_us"] - previous["time_us"]) & 0xFFFFFFFF
                                if step == 0:
                                    summary["duplicate_sequences"] += 1
                                elif step >= 0x8000:
                                    summary["out_of_order_sequences"] += 1
                                else:
                                    summary["missing_sequences"] += step - 1
                                    error = abs(elapsed - step * PERIOD_US)
                                    summary["max_interval_error_us"] = max(summary["max_interval_error_us"], error)
                                    if error > TIME_TOLERANCE_US * step:
                                        summary["bad_time_intervals"] += 1
                                    if 0 < elapsed < 0x80000000:
                                        summary["sequence_steps"] += step
                                        summary["observed_intervals"] += 1
                                        summary["interval_total_us"] += elapsed
                                for name in ("tx_ok", "tx_error"):
                                    delta = (row[name] - previous[name]) & 0xFFFFFFFF
                                    if delta < 0x80000000:
                                        summary[name + "_delta"] += delta
                                    else:
                                        summary["counter_discontinuities"] += 1
                            previous = row
                            summary["last_heartbeat"] = row
                            summary["last_state"] = {
                                key: row[key] for key in ("runtime_state", "runtime_name", "motor_state", "motor_name",
                                                         "ready_mask", "fault_mask", "boot_id", "uptime_ms")}
                            summary["last_tx_ok"] = row["tx_ok"]
                            summary["last_tx_error"] = row["tx_error"]
                            checkpoint()
                finally:
                    summary["capture_elapsed_s"] = time.monotonic() - stream_start
                    # Preserve the original capture failure if the debugger also
                    # becomes unavailable during this final read-only check.
                    try:
                        summary["final_cpu_state"] = reader.command("hpm6264.cpu0 curstate")
                    except Exception as exc:
                        summary["final_cpu_state_error"] = str(exc)
                if summary.get("final_cpu_state") != "running":
                    raise RuntimeError("CPU running state could not be confirmed at capture end")
    except KeyboardInterrupt:
        summary["stopped_by_keyboard"] = True
        print("\nViewer stopped; no CPU halt/reset requested.", flush=True)
    except Exception as exc:
        summary["error"] = str(exc)
        print("ERROR: " + str(exc), file=sys.stderr, flush=True)
    finally:
        stop_server(proc, args.tcl_port)
        summary["finished_at"] = dt.datetime.now().astimezone().isoformat()
        summary["heartbeat_records_valid"] = bool(summary["valid_heartbeats"] and not summary["malformed_heartbeats"])
        checkpoint()
        print("Saved {valid_heartbeats}/{heartbeat_lines} valid heartbeat records: ".format(**summary) +
              str(folder), flush=True)
        print("CAN TX counter changes: completed={tx_ok_delta}, errors={tx_error_delta}; "
              "external CAN reception was not measured.".format(**summary), flush=True)
    return int(bool(summary["error"] or not summary["heartbeat_records_valid"] or
                    summary["duplicate_sequences"] or summary["out_of_order_sequences"] or
                    summary["bad_time_intervals"]))


if __name__ == "__main__":
    raise SystemExit(main())
