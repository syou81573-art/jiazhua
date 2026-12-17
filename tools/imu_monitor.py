"""Download the custom-board IMU RAM image and print 1-Hz physical values via J-Link RTT."""
import argparse
import csv
import datetime as dt
import json
from pathlib import Path
import re
import socket
import subprocess
import sys
import time

# The SDK embeds Python with an isolated ._pth; include the project helpers.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import (ROOT, DEFAULT_SDK, RttReader, validate_image, free_port,
                          stop_server, jtag_khz, configure_jtag_speed)
from rtt_stats import SampleStats, parse_imu


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-root", type=Path, default=DEFAULT_SDK)
    parser.add_argument("--seconds", type=float, default=0, help="0: continuous until Ctrl+C")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--tcl-port", type=int, default=6666)
    parser.add_argument("--jtag-khz", type=jtag_khz, default=14000,
                        help="Requested JTAG clock in kHz, 1..25000 (default: 14000)")
    parser.add_argument("--attach", action="store_true", help="Validate and read the running IMU image without reloading")
    args = parser.parse_args(argv)
    if args.seconds < 0:
        parser.error("seconds must be non-negative")
    sdk = args.sdk_root.resolve()
    firmware = ROOT / "build/imu/output/demo.bin"
    elf = firmware.with_suffix(".elf")
    validate_image(elf, firmware.read_bytes())
    free_port(args.tcl_port)
    toolchain = sdk / "toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin"
    nm = subprocess.check_output([str(toolchain / "riscv32-unknown-elf-nm.exe"), "-n", str(elf)], text=True)
    match = re.search(r"^([0-9a-fA-F]+)\s+B\s+_SEGGER_RTT$", nm, re.M)
    if not match:
        raise ValueError("Firmware has no RTT control block")
    address = int(match[1], 16)
    diagnostic = re.search(r"^([0-9a-fA-F]+)\s+B\s+imu_diag$", nm, re.M)
    if not diagnostic:
        raise ValueError("Firmware has no IMU diagnostic block")
    diagnostic_address = int(diagnostic[1], 16)
    if not 0x01080000 <= address < 0x010A0000:
        raise ValueError("RTT must be in noncacheable AXI SRAM")
    folder = (args.out or ROOT / "captures" / dt.datetime.now().strftime("imu_rtt_%Y%m%d_%H%M%S")).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    base = (ROOT / "config/jlink.cfg").read_text()
    base = configure_jtag_speed(base, args.jtag_khz)
    base = base.replace("gdb port 3333", "gdb port disabled")
    base = base.replace("tcl port disabled", f"tcl port {args.tcl_port}")
    download = f'''
halt 5000
load_image {{{firmware.as_posix()}}} 0 bin
verify_image {{{firmware.as_posix()}}} 0 bin
echo IMU_IMAGE_VERIFIED
resume 0
sleep 300
'''
    config = base + ("" if args.attach else download) + '''
# Bare-metal physical SRAM access: no CPU pause for RTT polling.
riscv set_mem_access sysbus
riscv virt2phys_mode off
echo IMU_RTT_READY
'''
    cfg = folder / "jlink-rtt.cfg"
    cfg.write_text(config, encoding="utf-8")
    proc = None
    stats = SampleStats()
    status_rows = []
    invalid = 0
    error = None
    validated_version = False
    started = time.monotonic()
    action = "attaching to running RTT firmware" if args.attach else "downloading and verifying RAM firmware"
    print(f"J-Link: {action}; requested JTAG clock {args.jtag_khz} kHz. Logs: {folder}", flush=True)
    try:
        with (folder / "openocd.log").open("w", encoding="utf-8") as debug_log:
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
                try:
                    client = socket.create_connection(("127.0.0.1", args.tcl_port), timeout=0.2)
                    break
                except OSError:
                    time.sleep(0.2)
            print("IMU live | acceleration: g | angular velocity: deg/s | temperature: C | Ctrl+C to stop", flush=True)
            with client, (folder / "imu.txt").open("w", encoding="utf-8") as raw, \
                    (folder / "imu.csv").open("w", encoding="utf-8", newline="") as csv_file:
                writer = csv.writer(csv_file)
                writer.writerow(["received_at", "row", "time_s", "ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps", "temp_C"])
                reader = RttReader(client, address)
                if reader.read_words(diagnostic_address, 2) != [0x494D5533, 1]:
                    raise ValueError("Expected running IMU diagnostic magic 0x494D5533, version 1")
                validated_version = True
                if reader.command("hpm6264.cpu0 curstate") != "running":
                    raise RuntimeError("CPU is not running")
                if args.attach:
                    # A live viewer starts with fresh rows, not disconnected-time backlog.
                    reader.discard_pending()
                    header = "#   {:>8} {:>12} {:>7} {:>7} {:>7} {:>9} {:>9} {:>9} {:>7}".format(
                        "Row", "Time(s)", "Ax(g)", "Ay(g)", "Az(g)",
                        "Gx(dps)", "Gy(dps)", "Gz(dps)", "Temp(C)")
                    print(header, flush=True)
                    raw.write(header + "\n")
                stream_start = last_data = time.monotonic()
                pending = b""
                while not args.seconds or time.monotonic() - stream_start < args.seconds:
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
                        line = line_bytes.rstrip(b"\r").decode("ascii")
                        print(line, flush=True)
                        raw.write(line + "\n")
                        raw.flush()
                        if line.startswith("IMU "):
                            try:
                                sequence, stamp, values = parse_imu(line)
                            except ValueError:
                                invalid += 1
                                continue
                            stats.add(sequence, stamp)
                            writer.writerow([dt.datetime.now().astimezone().isoformat(), sequence,
                                             f"{stamp / 1e6:.6f}", *values])
                            csv_file.flush()
                        elif line.startswith("# STATUS "):
                            status = {key: int(value) for key, value in re.findall(r"(\w+)=(\d+)", line)}
                            status["time_us"] = status["time_ms"] * 1000 if "time_ms" in status else None
                            status_rows.append(status)
                        elif line.startswith(("# ERROR", "# IMU NO_NEW_DATA")):
                            raise RuntimeError(line)
                if reader.command("hpm6264.cpu0 curstate") != "running":
                    raise RuntimeError("CPU stopped while streaming")
    except KeyboardInterrupt:
        print("\nViewer stopped; the RAM application continues sampling.", flush=True)
    except Exception as exc:
        error = str(exc)
        print(f"ERROR: {error}", file=sys.stderr, flush=True)
    finally:
        stop_server(proc, args.tcl_port)
        summary = stats.summary()
        summary.update({"transport": "J-Link / OpenOCD RTT / physical sysbus",
                        "requested_jtag_khz": args.jtag_khz,
                        "configured_odr_hz": 800, "configured_print_hz": 1,
                        "invalid_lines": invalid, "status_rows": status_rows, "error": error,
                        "attach_only": args.attach, "discarded_backlog_on_attach": args.attach and validated_version,
                        "diagnostic_version_verified": 1 if validated_version else None,
                        "flash_written": False})
        if len(status_rows) >= 2 and status_rows[0]["time_us"] is not None and status_rows[-1]["time_us"] is not None:
            interval = status_rows[-1]["time_us"] - status_rows[0]["time_us"]
            if interval > 0:
                summary["approximate_sample_hz"] = (status_rows[-1]["samples"] - status_rows[0]["samples"]) * 1e6 / interval
        (folder / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
        print(f"Saved {stats.samples} IMU rows: {folder}", flush=True)
    return 1 if error or invalid or not stats.samples else 0


if __name__ == "__main__":
    raise SystemExit(main())
