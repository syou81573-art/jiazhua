"""Print the gripper dual-tactile and CAN six-axis firmware via J-Link RTT; polling is not sensor ODR."""
import argparse
from contextlib import ExitStack
import csv
import datetime as dt
import json
import math
from pathlib import Path
import re
import socket
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import (DEFAULT_SDK, ROOT, RttReader, configure_jtag_speed,
                       free_port, jtag_khz, stop_server, validate_image)
from rtt_stats import SampleStats

HEADER = "{:<5} {:>8} {:>12} {:<4} {} {:>10} {:>10}".format(
    "#Type", "Row", "Time(s)", "Port",
    " ".join(f"{label:>10}" for label in ("Fx(N)", "Fy(N)", "Fz(N)", "Mx(Nm)", "My(Nm)", "Mz(Nm)")),
    "Valid", "Err/Evt")
UINT32_MAX = 0xFFFFFFFF
FORCE = r"(?:[+-]?\d+\.\d|--)"
ROW = re.compile(rf"TAC\s+(\d+)\s+(\d+)\.(\d{{3}})\s+(U[79])\s+"
                 rf"({FORCE})\s+({FORCE})\s+({FORCE})\s+(\d+)\s+(\d+)\s*")
ALIGNED_FORCE = r"(?:[+-]?\d+\.\d{3}|--)"
ALIGNED_ROW = re.compile(rf"TAC\s+(\d+)\s+(\d+)\.(\d{{3}})\s+(U[79])\s+"
                         rf"({ALIGNED_FORCE})\s+({ALIGNED_FORCE})\s+({ALIGNED_FORCE})"
                         r"\s+--\s+--\s+--\s+(\d+)\s+(\d+)\s*")
SIXAXIS_VALUE = r"(?:[+-]\d+\.\d{3}|--)"
SIXAXIS_ROW = re.compile(r"FT\s+(\d+)\s+(\d+)\.(\d{3})\s+(CAN[01])\s+"
                         + "\\s+".join(f"({SIXAXIS_VALUE})" for _ in range(6))
                         + r"\s+(\d+)\s+(\d+)\s*")


def parse_tactile(line):
    """Accept legacy TAC or aligned TAC; moment placeholders never become sensor data."""
    match = ALIGNED_ROW.fullmatch(line) or ROW.fullmatch(line)
    if not match:
        raise ValueError("Malformed TAC line")
    row, seconds, millis, port, fx, fy, fz, valid, errors = match.groups()
    row, seconds, millis, valid, errors = map(int, (row, seconds, millis, valid, errors))
    if any(value > UINT32_MAX for value in (row, seconds, valid, errors)):
        raise ValueError("TAC integer exceeds uint32")
    force = (fx, fy, fz)
    missing = tuple(value == "--" for value in force)
    if any(missing) and not all(missing):
        raise ValueError("Partial missing-force TAC line")
    values = None if all(missing) else tuple(float(value) for value in force)
    if values is not None and not all(math.isfinite(value) for value in values):
        raise ValueError("Non-finite force")
    return {"row": row, "time_ms": seconds * 1000 + millis, "port": port,
            "force": values, "total_valid": valid, "total_errors": errors}


def parse_status(line):
    parts = line.split()
    fields = {}
    if parts[:2] != ["#", "STATUS"]:
        raise ValueError("Malformed tactile STATUS line")
    for item in parts[2:]:
        key, separator, value = item.partition("=")
        if not separator or key in fields:
            raise ValueError("Malformed or duplicate tactile STATUS field")
        fields[key] = value
    port = fields.pop("port", "U9")
    required = {"row", "time_ms", "valid", "errors", "RTT_dropped_lines"}
    if port not in ("U7", "U9") or set(fields) != required:
        raise ValueError("Unexpected tactile STATUS port or fields")
    if any(not re.fullmatch(r"\d+", value) or int(value) > UINT32_MAX for value in fields.values()):
        raise ValueError("Invalid STATUS uint32 value")
    return {"port": port, **{key: int(value) for key, value in fields.items()}}


class TactileStats:
    """Never feed interleaved U7/U9 row numbers into one SampleStats instance."""
    def __init__(self):
        self.samples = 0
        self.ports = {}

    def add(self, row):
        port = self.ports.setdefault(row["port"], {"stats": SampleStats(), "first_row": row,
                                                  "valid_data_rows": 0, "invalid_data_rows": 0})
        port["stats"].add(row["row"], row["time_ms"] * 1000)
        port["last_row"] = row
        key = "valid_data_rows" if row["force"] is not None else "invalid_data_rows"
        port[key] += 1
        self.samples += 1

    def has_valid(self, port):
        return self.ports.get(port, {}).get("valid_data_rows", 0) > 0

    def summary(self):
        by_port = {}
        for name, port in self.ports.items():
            details = port["stats"].summary()
            details["tactile_rows"] = details.pop("imu_rows")
            details["row_sequence_gaps"] = details.pop("imu_row_sequence_gaps")
            details.update({key: port[key] for key in
                            ("valid_data_rows", "invalid_data_rows", "first_row", "last_row")})
            by_port[name] = details
        # Legacy single-port timing fields stay meaningful. With two ports, consult by_port.
        summary = SampleStats().summary()
        summary.pop("imu_rows")
        summary.pop("imu_row_sequence_gaps")
        timing_keys = ("sessions", "print_measured_hz", "print_interval_min_us", "print_interval_max_us")
        if len(by_port) == 1:
            only_port = next(iter(by_port.values()))
            summary.update({key: only_port[key] for key in timing_keys})
        elif len(by_port) > 1:
            summary.update({key: None for key in timing_keys})
        summary.update(tactile_rows=self.samples, by_port=by_port,
                       row_sequence_gaps=sum(port["row_sequence_gaps"] for port in by_port.values()),
                       timing_scope="by_port" if len(by_port) > 1 else "single_port")
        return summary


def parse_sixaxis(line):
    """Parse one FT display row; an unavailable wrench must have all six '--' fields."""
    match = SIXAXIS_ROW.fullmatch(line)
    if not match:
        raise ValueError("Malformed FT line")
    fields = match.groups()
    row, seconds, millis = map(int, fields[:3])
    valid, errors = map(int, fields[-2:])
    if any(value > UINT32_MAX for value in (row, seconds, valid, errors)):
        raise ValueError("FT integer exceeds uint32")
    text_values = fields[4:10]
    missing = tuple(value == "--" for value in text_values)
    if any(missing) and not all(missing):
        raise ValueError("Partial missing-axis FT line")
    values = None if all(missing) else tuple(float(value) for value in text_values)
    if values is not None and not all(math.isfinite(value) for value in values):
        raise ValueError("Non-finite six-axis value")
    return {"row": row, "time_ms": seconds * 1000 + millis, "bus": fields[3],
            "axes": values, "total_valid": valid, "total_errors": errors}


def parse_can_status(line):
    """Preserve extensible CAN diagnostics, including fields not defined by this viewer."""
    values = {}
    for key, value in re.findall(r"([A-Za-z_]\w*)=([^\s]+)", line):
        if re.fullmatch(r"[+-]?0[xX][0-9a-fA-F]+", value):
            values[key] = int(value, 16)
        elif re.fullmatch(r"[+-]?\d+", value):
            values[key] = int(value, 10)
        elif re.fullmatch(r"[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?", value):
            number = float(value)
            if math.isfinite(number):
                values[key] = number
    return {"raw": line, "values": values}


class SixAxisStats:
    """Keep FT row sequences and firmware counters separate for each CAN bus and TAC."""
    def __init__(self):
        self.rows = self.valid_rows = self.missing_rows = self.invalid_lines = 0
        self.buses = {}

    def add(self, row):
        if row["bus"] not in self.buses:
            self.buses[row["bus"]] = {"stats": SampleStats(), "first_row": row,
                                      "valid_data_rows": 0, "invalid_data_rows": 0}
        bus = self.buses[row["bus"]]
        bus["stats"].add(row["row"], row["time_ms"] * 1000)
        bus["last_row"] = row
        self.rows += 1
        if row["axes"] is None:
            self.missing_rows += 1
            bus["invalid_data_rows"] += 1
        else:
            self.valid_rows += 1
            bus["valid_data_rows"] += 1

    def summary(self):
        by_bus = {}
        for name, bus in self.buses.items():
            details = bus["stats"].summary()
            details["rows"] = details.pop("imu_rows")
            details["row_sequence_gaps"] = details.pop("imu_row_sequence_gaps")
            first, last = bus["first_row"], bus["last_row"]
            details.update({key: bus[key] for key in
                            ("valid_data_rows", "invalid_data_rows", "first_row", "last_row")})
            # These are firmware-reported cumulative frame counters, not the 1-Hz row count.
            details["frame_counters"] = {
                "valid_first": first["total_valid"], "valid_last": last["total_valid"],
                "errors_first": first["total_errors"], "errors_last": last["total_errors"],
                "valid_delta": ((last["total_valid"] - first["total_valid"]) & UINT32_MAX)
                               if details["sessions"] == 1 else None,
                "errors_delta": ((last["total_errors"] - first["total_errors"]) & UINT32_MAX)
                                if details["sessions"] == 1 else None}
            by_bus[name] = details
        return {"rows": self.rows, "valid_data_rows": self.valid_rows,
                "invalid_data_rows": self.missing_rows, "invalid_lines": self.invalid_lines,
                "row_sequence_gaps": sum(bus["row_sequence_gaps"] for bus in by_bus.values()),
                "by_bus": by_bus}


def symbol_address(nm_output, symbol):
    matches = re.findall(rf"^([0-9a-fA-F]+)\s+[BbDd]\s+{re.escape(symbol)}$", nm_output, re.M)
    if len(matches) != 1:
        raise ValueError(f"Expected exactly one firmware symbol {symbol}")
    address = int(matches[0], 16)
    if address & 3:
        raise ValueError(f"Unaligned firmware symbol {symbol}")
    return address


def final_cpu_state(port):
    """Use a fresh RPC connection, including after Ctrl+C interrupted another read."""
    with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
        client.sendall(b"hpm6264.cpu0 curstate\x1a")
        response = b""
        while b"\x1a" not in response:
            part = client.recv(4096)
            if not part or len(response) > 4096:
                raise ConnectionError("Cannot confirm final CPU state")
            response += part
        return response.split(b"\x1a", 1)[0].decode("ascii").strip()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-root", type=Path, default=DEFAULT_SDK)
    parser.add_argument("--seconds", type=float, default=0, help="0: continuous until Ctrl+C")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--stop-file", type=Path,
                        help="Stop the viewer cleanly when this marker file exists")
    parser.add_argument("--tcl-port", type=int, default=6666)
    parser.add_argument("--jtag-khz", type=jtag_khz, default=14000,
                        help="Requested JTAG clock in kHz, 1..25000 (default: 14000)")
    parser.add_argument("--attach", action="store_true",
                        help="Validate and read the matching running version without halting or reloading")
    args = parser.parse_args(argv)
    if not math.isfinite(args.seconds) or args.seconds < 0:
        parser.error("seconds must be finite and non-negative")
    if not 1 <= args.tcl_port <= 65535:
        parser.error("tcl-port must be between 1 and 65535")

    sdk = args.sdk_root.resolve()
    firmware = ROOT / "build/sensors/output/demo.bin"
    expected_version = 6
    elf = firmware.with_suffix(".elf")
    validate_image(elf, firmware.read_bytes())
    free_port(args.tcl_port)
    toolchain = sdk / "toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin"
    nm = subprocess.check_output([str(toolchain / "riscv32-unknown-elf-nm.exe"), "-n", str(elf)], text=True)
    address = symbol_address(nm, "_SEGGER_RTT")
    diag_address = symbol_address(nm, "gripper_diag")
    if not 0x01080000 <= address < 0x010A0000:
        raise ValueError("RTT must be in noncacheable AXI SRAM")
    folder = (args.out or ROOT / "captures" / dt.datetime.now().strftime("tactile_rtt_%Y%m%d_%H%M%S")).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    base = (ROOT / "config/jlink.cfg").read_text()
    base = configure_jtag_speed(base, args.jtag_khz)
    base = base.replace("gdb port 3333", "gdb port disabled")
    base = base.replace("tcl port disabled", f"tcl port {args.tcl_port}")
    download = f"""
halt 5000
load_image {{{firmware.as_posix()}}} 0 bin
verify_image {{{firmware.as_posix()}}} 0 bin
echo TACTILE_IMAGE_VERIFIED
resume 0
sleep 300
"""
    config = base + '\nif {![hpm6264.cpu0 was_examined]} { error "CPU0 examination failed; check target power and JTAG connection" }\n' + ("" if args.attach else download) + """
# Bare-metal physical SRAM access; RTT polling never pauses the CPU.
riscv set_mem_access sysbus
riscv virt2phys_mode off
echo TACTILE_RTT_READY
"""
    cfg = folder / "jlink-rtt.cfg"
    cfg.write_text(config, encoding="utf-8")
    proc = None
    stats = TactileStats()
    sixaxis_stats = SixAxisStats()
    can_status_rows = []
    dual_status_rows = []
    status_rows, firmware_errors = [], []
    valid_rows = missing_rows = malformed = 0
    first_row = last_row = None
    error = cpu_state = None
    interrupted = False
    validated_version = False
    started = time.monotonic()
    action = "attaching without halt/reload" if args.attach else "downloading and verifying RAM firmware"
    print(f"J-Link: {action}; requested JTAG {args.jtag_khz} kHz. Logs: {folder}", flush=True)
    print(f"Gripper firmware version {expected_version}: dual tactile, CAN1 six-axis, CAN0 and RS-485. "
          "CAN0/RS-485 test counters are read separately via J-Link RAM.", flush=True)
    try:
        log_path = folder / "openocd.log"
        with log_path.open("w", encoding="utf-8") as debug_log:
            proc = subprocess.Popen([
                str(sdk / "tools/openocd/openocd.exe"),
                "-s", str(sdk / "hpm_sdk/boards/openocd"),
                "-s", str(sdk / "tools/openocd/tcl"), "-f", str(cfg)
            ], cwd=ROOT, stdout=debug_log, stderr=subprocess.STDOUT,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            while True:
                if proc.poll() is not None:
                    raise RuntimeError("OpenOCD exited during startup; inspect openocd.log")
                if time.monotonic() - started > 240:
                    raise TimeoutError("Firmware/RTT startup exceeded 240 seconds")
                if "TACTILE_RTT_READY" not in log_path.read_text(encoding="utf-8", errors="replace"):
                    time.sleep(0.1)
                    continue
                try:
                    client = socket.create_connection(("127.0.0.1", args.tcl_port), timeout=0.2)
                    break
                except OSError:
                    time.sleep(0.1)
            with client, (folder / "tactile.txt").open("w", encoding="utf-8") as raw, \
                    (folder / "tactile.csv").open("w", encoding="utf-8", newline="") as csv_file, \
                    ExitStack() as extra_files:
                writer = csv.writer(csv_file)
                writer.writerow(["received_at", "row", "time_s", "port", "Fx_N", "Fy_N", "Fz_N",
                                 "data_valid", "total_valid", "total_errors"])
                sixaxis_file = extra_files.enter_context(
                    (folder / "sixaxis.csv").open("w", encoding="utf-8", newline=""))
                sixaxis_writer = csv.writer(sixaxis_file)
                sixaxis_writer.writerow(["received_at", "row", "time_s", "bus", "Fx_N", "Fy_N", "Fz_N",
                                         "Mx_Nm", "My_Nm", "Mz_Nm", "data_valid", "total_valid", "total_errors"])
                reader = RttReader(client, address)
                if reader.read_words(diag_address, 2) != [0x47535049, expected_version]:
                    raise ValueError(f"Expected running diagnostic magic 0x47535049, version {expected_version}")
                validated_version = True
                if reader.command("hpm6264.cpu0 curstate") != "running":
                    raise RuntimeError("CPU is not running")
                if args.attach:
                    reader.discard_pending()
                    print(HEADER, flush=True)
                    raw.write(HEADER + "\n")
                print("U7/U9 tactile | force: N | SPI/polling: runtime-configured (not sensor ODR) | Ctrl+C to stop", flush=True)
                print("CAN six-axis | force: N | torque: Nm | missing axes: --", flush=True)
                stream_start = last_data = time.monotonic()
                pending = b""
                while not args.seconds or time.monotonic() - stream_start < args.seconds:
                    if args.stop_file and args.stop_file.exists():
                        print("Stop marker received; leaving the RAM application running.", flush=True)
                        break
                    chunk = reader.read()
                    if not chunk:
                        if time.monotonic() - last_data > 10:
                            raise TimeoutError("No RTT text for 10 seconds")
                        time.sleep(0.1)
                        continue
                    last_data = time.monotonic()
                    pending += chunk
                    if len(pending) > 16384:
                        raise ValueError("RTT text has no line terminator")
                    while b"\n" in pending:
                        line_bytes, pending = pending.split(b"\n", 1)
                        try:
                            line = line_bytes.rstrip(b"\r").decode("ascii")
                        except UnicodeDecodeError:
                            malformed += 1
                            raw.write(line_bytes.decode("ascii", errors="backslashreplace") + "\n")
                            raw.flush()
                            continue
                        print(line, flush=True)
                        raw.write(line + "\n")
                        raw.flush()
                        if line.startswith("TAC"):
                            try:
                                row = parse_tactile(line)
                            except ValueError:
                                malformed += 1
                                continue
                            stats.add(row)
                            first_row = row if first_row is None else first_row
                            last_row = row
                            values = row["force"]
                            if values is None:
                                missing_rows += 1
                            else:
                                valid_rows += 1
                            force_fields = [""] * 3 if values is None else [f"{value:.1f}" for value in values]
                            stamp = f"{row['time_ms'] // 1000}.{row['time_ms'] % 1000:03d}"
                            writer.writerow([dt.datetime.now().astimezone().isoformat(), row["row"],
                                             stamp, row["port"], *force_fields, int(values is not None),
                                             row["total_valid"], row["total_errors"]])
                            csv_file.flush()
                        elif line.startswith("FT"):
                            try:
                                row = parse_sixaxis(line)
                            except ValueError:
                                sixaxis_stats.invalid_lines += 1
                                continue
                            sixaxis_stats.add(row)
                            values = row["axes"]
                            axis_fields = [""] * 6 if values is None else [f"{value:.3f}" for value in values]
                            stamp = f"{row['time_ms'] // 1000}.{row['time_ms'] % 1000:03d}"
                            sixaxis_writer.writerow([dt.datetime.now().astimezone().isoformat(), row["row"],
                                                     stamp, row["bus"], *axis_fields, int(values is not None),
                                                     row["total_valid"], row["total_errors"]])
                            sixaxis_file.flush()
                        elif line.startswith("# CAN_STATUS"):
                            can_status_rows.append(parse_can_status(line))
                        elif line.startswith("# DUAL_STATUS"):
                            dual_status_rows.append(parse_can_status(line))
                        elif line.startswith("# STATUS"):
                            try:
                                status_rows.append(parse_status(line))
                            except ValueError:
                                malformed += 1
                        elif line.startswith("# ERROR"):
                            # Preserve errors, then keep receiving so a recovered sensor can report again.
                            firmware_errors.append(line)
    except KeyboardInterrupt:
        interrupted = True
        print("\nViewer stopped; checking CPU state without halting it.", flush=True)
    except Exception as exc:
        error = str(exc)
        print(f"ERROR: {error}", file=sys.stderr, flush=True)
    finally:
        if proc is not None and proc.poll() is None:
            try:
                cpu_state = final_cpu_state(args.tcl_port)
                if cpu_state != "running" and error is None:
                    error = f"CPU final state is {cpu_state!r}"
            except Exception as exc:
                if error is None:
                    error = f"Cannot confirm final CPU state: {exc}"
        stop_server(proc, args.tcl_port)
        summary = stats.summary()
        summary.update({"transport": "J-Link / OpenOCD RTT / physical sysbus",
                        "requested_jtag_khz": args.jtag_khz,
                        "configured_request_hz": None, "configured_print_hz": 1,
                        "rate_note": "Request polling rate is not sensor internal sampling or fresh-data rate.",
                        "valid_data_rows": valid_rows, "invalid_data_rows": missing_rows,
                        "invalid_lines": malformed, "status_rows": status_rows,
                        "firmware_error_lines": firmware_errors, "error": error,
                        "attach_only": args.attach, "discarded_backlog_on_attach": args.attach and validated_version,
                        "diagnostic_version_verified": expected_version if validated_version else None,
                        "sixaxis_enabled": True,
                        "can0_test_enabled": True,
                        "dual_tactile_enabled": True, "rs485_enabled": True, "dual_status_rows": dual_status_rows,
                        "sixaxis": sixaxis_stats.summary(), "can_status_rows": can_status_rows,
                        "final_cpu_state": cpu_state, "interrupted": interrupted,
                        "stop_file": str(args.stop_file) if args.stop_file else None,
                        "flash_written": False, "first_row": first_row, "last_row": last_row})
        (folder / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
        print(f"Saved {stats.samples} tactile rows ({valid_rows} valid, {missing_rows} missing); CPU={cpu_state}: {folder}", flush=True)
        print(f"Saved {sixaxis_stats.rows} six-axis rows ({sixaxis_stats.valid_rows} valid, "
              f"{sixaxis_stats.missing_rows} missing).", flush=True)
    failed_sixaxis = not sixaxis_stats.valid_rows or sixaxis_stats.invalid_lines
    failed_dual = not all(stats.has_valid(port) for port in ("U7", "U9"))
    return 1 if error or malformed or failed_sixaxis or failed_dual or (not valid_rows and not interrupted) else 0


if __name__ == "__main__":
    raise SystemExit(main())
