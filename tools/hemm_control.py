"""HEMM XQ2 position / velocity / MIT CLI for Elmue SLCAN 2.5.

Standalone: Python 3.11+ and `pip install pyserial`. See --help / MODE --help.
CAN FD extended IDs, 1M/1M, BRS off, verified 80% sample point (160 MHz).
Output-shaft units: degrees, RPM, model Nm. No persistent motor writes.
Active commands repeat at 200 Hz (5 ms); terminal/CSV refresh at 10 Hz.
Ctrl+C, duration, stop request or errors
disable motion and verify standby. Monitor only reads; it never enables motion.
"""

import argparse
from collections import deque
import csv
import datetime as dt
import json
import math
import os
from pathlib import Path
import signal
import struct
import sys
import threading
import time
import uuid

DLC_LENGTH = (0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64)
ADAPTER_SERIAL = "207A305B53305008"
MODE_NAMES = {0: "standby", 1: "torque", 2: "velocity", 3: "position", 4: "current", 5: "MIT"}
FUNCTIONS = {"position": 0x110, "velocity": 0x111, "mit": 0x115}
WIRE_MODES = {"position": 3, "velocity": 2, "mit": 5}
COMMAND_HZ = 200
COMMAND_PERIOD = 1 / COMMAND_HZ
DISPLAY_PERIOD = 0.1
RPM_TO_RAD = 2 * math.pi / 60
CSV_FIELDS = ("timestamp", "elapsed_s", "node", "mode", "rpm", "model_torque_Nm",
              "position_deg", "measured_iq_A", "board_temperature_C", "alarms", "can_rec", "can_tec",
              "tx_hz", "skipped_slots")
FAULT_NAMES = {0x0004: "current/overload", 0x0008: "voltage", 0x0010: "encoder",
               0x0020: "temperature", 0x0080: "calibration", 0x0100: "driver",
               0x0800: "overspeed", 0x4000: "guard latch"}


def finite(value):
    result = float(value)
    if not math.isfinite(result):
        raise argparse.ArgumentTypeError("Value must be finite")
    return result


def uid_value(value):
    value = value.upper()
    if len(value) != 24 or any(c not in "0123456789ABCDEF" for c in value):
        raise argparse.ArgumentTypeError("UID must contain 24 hexadecimal digits")
    return value


def fault_text(bits):
    names = [name for mask, name in FAULT_NAMES.items() if bits & mask]
    return f"0x{bits:04X}" + (" (" + ", ".join(names) + ")" if names else "")


def encode_frame(function, node, payload=b""):
    if not 1 <= node <= 254:
        raise ValueError("Only unicast motor IDs 1..254 are supported")
    if function not in (0x110, 0x111, 0x115, 0x120, 0x1A0, 0x1E0):
        raise ValueError("Unsupported function")
    if len(payload) > 63:
        raise ValueError("Payload exceeds CAN FD frame capacity")
    data = bytes([len(payload)]) + payload
    length = next(n for n in DLC_LENGTH if n >= max(8, len(data)))
    return f"D{(function << 8) | node:08X}{DLC_LENGTH.index(length):X}" + data.ljust(length, b"\0").hex().upper()


def decode_frame(line):
    if not line.startswith("D") or len(line) < 10:
        return None
    try:
        can_id = int(line[1:9], 16)
        length = DLC_LENGTH[int(line[9], 16)]
        end = 10 + 2 * length
        if can_id > 0x1FFFFFFF or len(line) < end or line[end:] not in ("", "S"):
            return None
        data = bytes.fromhex(line[10:end])
        if len(data) != length or not data or data[0] + 1 > len(data):
            return None
        return can_id, data
    except (ValueError, IndexError):
        return None


def decode_identity(data, node):
    if len(data) < 28 or data[0] != 27 or data[27] != node or data[13] not in (0, 1):
        raise RuntimeError("Invalid identity response")
    return {"node": node, "uid": data[15:27].hex().upper(), "region": data[13],
            "app_valid": data[14], "app_version": f"0x{struct.unpack_from('<I', data, 1)[0]:08X}"}


def decode_status(data):
    if not data or data[0] not in (15, 31, 63) or len(data) < data[0] + 1:
        raise RuntimeError("Unsupported/incomplete status response")
    velocity = struct.unpack_from("<h", data, 8)[0] / 100
    position = struct.unpack_from("<i", data, 4)[0] / 1000
    result = {"mode": data[1], "alarms": struct.unpack_from("<H", data, 2)[0],
              "position_rad": position, "position_deg": math.degrees(position),
              "velocity_rad_s": velocity, "rpm": velocity / RPM_TO_RAD,
              "model_torque_Nm": struct.unpack_from("<h", data, 10)[0] / 1000,
              "board_temperature_C": struct.unpack_from("<h", data, 12)[0] / 10,
              "can_rec": data[14], "can_tec": data[15], "measured_iq_A": None}
    if data[0] >= 31:
        iq = struct.unpack_from("<f", data, 24)[0]
        if not math.isfinite(iq):
            raise RuntimeError("Invalid current feedback")
        result["measured_iq_A"] = iq
    return result


def decode_motion(data):
    if len(data) < 33 or data[0] != 32:
        raise RuntimeError("Invalid motion reply length")
    if data[1] != 0:
        reason = {2: "invalid command", 9: "not ready"}.get(data[1], "rejected")
        raise RuntimeError(f"Motor rejected command: result={data[1]} ({reason})")
    return decode_status(bytes([31]) + data[2:33])


def make_motion(args, current_position):
    """Resolve a relative target ONCE; caller repeats the returned immutable bytes."""
    if args.mode == "velocity":
        values = (args.rpm * RPM_TO_RAD, args.accel, args.decel)
    else:
        if args.deg is None:
            position = current_position if args.kp > 0 else 0.0
        else:
            position = math.radians(args.deg) + (current_position if args.relative else 0)
        if args.mode == "position":
            values = (position, 0.0, args.speed_rpm * RPM_TO_RAD, args.accel, args.decel)
        else:
            if abs(position) > 1000:
                raise ValueError(f"MIT target {math.degrees(position):.3f} deg exceeds +/-1000 rad "
                                 "(+/-57295.780 deg). Check the accumulated coordinate; no zero is changed.")
            values = (position, args.rpm * RPM_TO_RAD, args.kp, args.kd, args.torque_nm)
    if not all(math.isfinite(x) for x in values):
        raise ValueError("Motion values must be finite")
    try:
        payload = struct.pack("<B" + "f" * len(values), 1, *values)
    except (OverflowError, struct.error) as exc:
        raise ValueError("Motion value is outside float32 range") from exc
    # Overflow can round a near-boundary Python float to an infinite float32.
    if not all(math.isfinite(x) for x in struct.unpack("<" + "f" * len(values), payload[1:])):
        raise ValueError("Motion value is outside finite float32 range")
    return FUNCTIONS[args.mode], payload


class Connection:
    def __init__(self, args):
        try:
            import serial
            from serial.tools import list_ports
        except ImportError as exc:
            raise RuntimeError("Install dependency: python -m pip install pyserial") from exc
        ports = [p for p in list_ports.comports() if p.vid == 0x16D0 and p.pid == 0x117E
                 and p.serial_number == args.adapter_serial]
        if args.port:
            ports = [p for p in ports if p.device.upper() == args.port.upper()]
        if len(ports) != 1:
            raise RuntimeError("SLCAN 2.5 adapter missing/ambiguous; use ports, --port and --adapter-serial")
        self.port = ports[0].device
        self.node = args.id
        self.buffer = b""
        self.wire_log = None
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=0.01, write_timeout=0.2)
        self.serial.port = self.port
        self.serial.dtr = self.serial.rts = False
        try:
            self.serial.open()
            if args.wire_log:
                args.wire_log.parent.mkdir(parents=True, exist_ok=True)
                self.wire_log = args.wire_log.open("x", encoding="utf-8", buffering=1)
        except Exception:
            self.serial.close()
            raise

    def record(self, direction, line):
        if self.wire_log:
            try:
                self.wire_log.write(f"{dt.datetime.now().isoformat(timespec='milliseconds')} {direction} {line!r}\n")
            except OSError:
                # Disable broken logging so disk errors cannot obstruct stop verification.
                try:
                    self.wire_log.close()
                except OSError:
                    pass
                self.wire_log = None
                raise

    def send(self, command):
        # Log AFTER transmission: a full log disk must not prevent a stop frame.
        self.serial.write((command + "\r").encode("ascii"))
        self.record("TX", command)

    def poll(self):
        self.buffer += self.serial.read(max(1, self.serial.in_waiting))
        if len(self.buffer) > 65536:
            raise RuntimeError("Oversized serial response")
        lines = []
        while b"\r" in self.buffer:
            raw, self.buffer = self.buffer.split(b"\r", 1)
            line = raw.decode("ascii")
            self.record("RX", line)
            lines.append(line)
        return lines

    def exchange(self, command, response_id=None, version=False, timeout=0.3):
        self.send(command)
        deadline = time.perf_counter() + timeout
        feedback, response = False, None
        while time.perf_counter() < deadline:
            for line in self.poll():
                if line == "#":
                    feedback = True
                elif line.startswith("#") or "\x07" in line:
                    raise RuntimeError(f"SLCAN rejected command: {line!r}")
                elif line.startswith("E") and line != "E00000000":
                    raise RuntimeError(f"CAN error: {line}")
                elif version and line.startswith("+Board:"):
                    return line
                else:
                    frame = decode_frame(line)
                    if frame and frame[0] == response_id:
                        response = frame[1]
            if feedback and (response_id is None or response is not None):
                return response
        raise TimeoutError(f"No confirmed reply to {command!r}")

    def initialize(self):
        self.send("\rC")
        deadline = time.perf_counter() + 0.1
        while time.perf_counter() < deadline:
            self.poll()
        info = self.exchange("V", version=True)
        fields = dict(x.split(": ", 1) for x in info[1:].split("\t"))
        if fields.get("Clock") != "160" or int(fields.get("Slcan", "0")) < 100:
            raise RuntimeError("Adapter clock/protocol differs from verified SLCAN 2.5 configuration")
        for command in ("MF", "MDE", "Ma", "s4,31,8,8", "y4,31,8,8", "ON"):
            self.exchange(command)

    def request(self, function, payload=b""):
        return self.exchange(encode_frame(function, self.node, payload), ((function + 0x100) << 8) | self.node)

    def status(self):
        return decode_status(self.request(0x120))

    def motion(self, function, payload):
        return decode_motion(self.request(function, payload))

    def parameter(self, number):
        data = self.request(0x1A0, struct.pack("<H", number))
        if len(data) < 8 or data[0] != 7 or struct.unpack_from("<H", data, 1)[0] != number or data[7] not in (1, 4):
            raise RuntimeError(f"Invalid parameter reply 0x{number:04X}")
        value = struct.unpack_from("<f", data, 3)[0]
        if not math.isfinite(value) or value <= 0:
            raise RuntimeError(f"Invalid configured limit 0x{number:04X}={value}")
        return value

    def close(self):
        try:
            self.send("C")
        finally:
            self.serial.close()
            if self.wire_log:
                self.wire_log.close()


def check_identity(connection, args):
    ident = decode_identity(connection.request(0x1E0), args.id)
    if args.uid is not None and ident["uid"] != args.uid:
        raise RuntimeError(f"Motor UID mismatch: got {ident['uid']}, expected {args.uid}")
    if ident["region"] != 0 or ident["app_valid"] != 1:
        raise RuntimeError("Motor application is not valid/running")
    return ident


def check_motion_limits(connection, args, status):
    if status["alarms"]:
        raise RuntimeError("Motor faults: " + fault_text(status["alarms"]))
    if status["mode"] != 0 or abs(status["velocity_rad_s"]) > 0.02:
        raise RuntimeError("Start requires stationary standby; use stop first")
    caps = [connection.parameter(n) for n in (0x0003, 0x0104)]
    requested = abs(args.speed_rpm if args.mode == "position" else args.rpm) * RPM_TO_RAD
    if requested > min(caps):
        raise ValueError(f"Requested speed exceeds motor limit {min(caps) / RPM_TO_RAD:.3f} RPM")
    if args.mode != "mit":
        acceleration_cap = connection.parameter(0x0105)
        if max(args.accel, args.decel) > acceleration_cap:
            raise ValueError(f"Acceleration/deceleration exceeds motor limit {acceleration_cap:g} rad/s^2")
    for number in (0x0001, 0x0103, 0x010C, 0x010D):
        connection.parameter(number)


class Telemetry:
    HEADER = (f"{'TIME(s)':>9} {'ID':>3} {'MODE':>8} {'RPM':>10} {'TORQUE*(Nm)':>12} "
              f"{'POSITION(deg)':>17} {'Iq(A)':>10} {'TEMP(C)':>8} {'FAULT':>8} {'REC/TEC':>7} {'TX(Hz)':>8} {'SKIP':>6}")

    def __init__(self, args):
        self.node = args.id
        self.inline = sys.stdout.isatty() and not args.scroll
        self.rows = 0
        self.file = None
        self.writer = None
        if args.csv:
            args.csv.parent.mkdir(parents=True, exist_ok=True)
            self.file = args.csv.open("x", encoding="utf-8-sig", newline="")
            self.writer = csv.DictWriter(self.file, fieldnames=CSV_FIELDS)
            self.writer.writeheader()

    @staticmethod
    def row(status, node, elapsed):
        iq = "--" if status["measured_iq_A"] is None else f"{status['measured_iq_A']:.3f}"
        return (f"{elapsed:9.2f} {node:3d} {MODE_NAMES.get(status['mode'], str(status['mode'])):>8} "
                f"{status['rpm']:10.3f} {status['model_torque_Nm']:12.3f} {status['position_deg']:17.3f} "
                f"{iq:>10} {status['board_temperature_C']:8.1f} {'0x' + format(status['alarms'], '04X'):>8} "
                f"{status['can_rec']:3d}/{status['can_tec']:<3d} {status.get('tx_hz', 0):8.1f} {status.get('skipped_slots', 0):6d}")

    def show(self, status, elapsed):
        if self.rows == 0 or (not self.inline and self.rows % 30 == 0):
            print(self.HEADER, flush=True)
        print(("\r" if self.inline else "") + self.row(status, self.node, elapsed),
              end="" if self.inline else "\n", flush=True)
        self.rows += 1
        if self.writer:
            record = {name: status.get(name) for name in CSV_FIELDS}
            record.update(timestamp=dt.datetime.now().astimezone().isoformat(timespec="milliseconds"),
                          elapsed_s=round(elapsed, 4), node=self.node)
            self.writer.writerow(record)
            self.file.flush()

    def finish_line(self):
        if self.inline and self.rows:
            print(flush=True)
        self.rows = 0

    def close(self):
        try:
            self.finish_line()
        finally:
            if self.file:
                self.file.close()


class Session:
    """Small local stop mailbox; the exclusive serial handle owns the session.

    Create only AFTER opening the serial port, so another process cannot overwrite
    the active owner. Unique stop tokens prevent old requests affecting a new run.
    """
    def __init__(self, args, port):
        args.state_dir.mkdir(parents=True, exist_ok=True)
        self.path = state_path(args)
        self.data = {"token": uuid.uuid4().hex, "pid": os.getpid(), "port": port,
                     "node": args.id, "uid": None, "expected_uid": args.uid,
                     "adapter_serial": args.adapter_serial,
                     "mode": args.mode, "phase": "preflight", "stop_confirmed": False}
        self.stop_path = self.path.with_name(self.data["token"] + ".stop")
        self.last_write = 0.0
        self.update()

    def update(self, **values):
        self.data.update(values, updated=time.time())
        temporary = self.path.with_suffix(".tmp")
        temporary.write_text(json.dumps(self.data, indent=2), encoding="utf-8")
        temporary.replace(self.path)
        self.last_write = time.perf_counter()

    def requested(self):
        return self.stop_path.exists()

    def cleanup_request(self):
        self.stop_path.unlink(missing_ok=True)


def state_path(args):
    # Validated hex serial/UID; no user-controlled separators in filenames.
    return args.state_dir / f"{args.adapter_serial}_{args.id}.json"


def stop_running_session(args):
    """Return False if no fresh motion owner exists; otherwise wait for its stop."""
    path = state_path(args)
    try:
        state = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return False
    if state["phase"] not in ("preflight", "running", "stopping") or time.time() - state["updated"] > 3:
        return False
    if state["mode"] not in FUNCTIONS:
        raise RuntimeError("A monitor owns the adapter; close that monitor before using stop")
    if state["node"] != args.id or (args.uid is not None and state["uid"] != args.uid):
        raise RuntimeError("Active session motor identity differs from stop target")
    token = state["token"]
    if len(token) != 32 or any(c not in "0123456789abcdef" for c in token):
        raise RuntimeError("Invalid session stop token")
    stop_path = path.with_name(token + ".stop")
    stop_path.write_text("stop\n", encoding="ascii")
    print(f"Stop requested: motor {args.id}, controller PID {state['pid']}", flush=True)
    deadline = time.perf_counter() + 8
    while time.perf_counter() < deadline:
        state = json.loads(path.read_text(encoding="utf-8"))
        if state["token"] != token:
            raise RuntimeError("Controller session changed; stop was not confirmed")
        if state["phase"] in ("stopped", "stop_unconfirmed", "closed", "error"):
            if not state["stop_confirmed"]:
                raise RuntimeError("Controller exited without a confirmed motor stop")
            print(f"STOP confirmed: standby, {state['feedback']['rpm']:.3f} RPM", flush=True)
            return True
        time.sleep(0.1)
    raise TimeoutError("Controller did not confirm stop within 8 seconds")


def stop_motor(connection, function=0x111, payload=None):
    """Disable in the active mode, then verify using independent status reads."""
    payload = b"\0" + payload[1:] if payload is not None else struct.pack("<Bfff", 0, 0, 2, 2)
    deadline = time.perf_counter() + 5
    last_error = "standby/zero speed not yet observed"
    while time.perf_counter() < deadline:
        try:
            connection.motion(function, payload)
        except Exception as exc:
            last_error = str(exc)
        # A lost disable reply must not prevent independent stop verification.
        try:
            status = connection.status()
            if status["mode"] == 0 and abs(status["velocity_rad_s"]) <= 0.02:
                return status
        except Exception as exc:
            last_error = str(exc)
        time.sleep(0.1)
    raise RuntimeError("STOP UNCONFIRMED: " + last_error)


def run_loop(connection, args, initial, session, display, cancelled):
    """Serial worker owns 200 Hz control and stop; UI/disk work stays off it.

    Windows/USB is not hard real time. Advance absolute deadlines, skip missed
    slots instead of bursting, and expose actual TX rate and missed slots.
    Even an unacknowledged enable attempt is followed by disable in finally.
    """
    active = args.mode in FUNCTIONS
    function, payload = make_motion(args, initial["position_rad"]) if active else (None, None)
    period = COMMAND_PERIOD if active else 1 / args.poll_hz
    cancel_event, done = threading.Event(), threading.Event()
    if cancelled() or session.requested():
        cancel_event.set()
    lock = threading.Lock()
    shared = {"status": initial.copy(), "elapsed": 0.0}
    result = {"attempted": False, "stop_confirmed": False}

    def worker():
        # Python 3.12 monotonic() uses a coarse Windows tick; perf_counter uses QPC.
        began = next_send = time.perf_counter()
        send_times = deque()
        skipped = 0
        try:
            while not cancel_event.is_set() and not cancelled():
                current = time.perf_counter()
                if args.duration and current - began >= args.duration:
                    break
                if current < next_send:
                    time.sleep(min(next_send - current, 0.001))
                    continue
                if active and send_times and current - send_times[-1] > 0.5:
                    raise RuntimeError("Motion heartbeat delayed over 0.5 seconds")
                send_times.append(current)
                while len(send_times) > 2 and current - send_times[0] > 2:
                    send_times.popleft()
                if active:
                    result["attempted"] = True
                    status = connection.motion(function, payload)
                else:
                    status = connection.status()
                elapsed = time.perf_counter() - began
                status["tx_hz"] = ((len(send_times) - 1) / (send_times[-1] - send_times[0])
                                   if len(send_times) > 1 else 0.0)
                next_send += period
                finished = time.perf_counter()
                if finished > next_send:
                    missed = int((finished - next_send) // period) + 1
                    skipped += missed
                    next_send += missed * period
                status["skipped_slots"] = skipped
                with lock:
                    shared.update(status=status, elapsed=elapsed)
                if active and status["alarms"]:
                    raise RuntimeError("Motor fault: " + fault_text(status["alarms"]))
                if active and elapsed > 1 and status["mode"] != WIRE_MODES[args.mode]:
                    raise RuntimeError(f"Unexpected mode {status['mode']}; stopping")
        except BaseException as exc:
            result["error"] = exc
        finally:
            if result["attempted"]:
                try:
                    stopped = stop_motor(connection, function, payload)
                    stopped.update(tx_hz=shared["status"].get("tx_hz", 0), skipped_slots=skipped)
                    result.update(stop_confirmed=True, stopped=stopped)
                    with lock:
                        shared.update(status=stopped, elapsed=time.perf_counter() - began)
                except BaseException as exc:
                    result["error"] = exc
            done.set()

    thread = threading.Thread(target=worker, name="HEMM-200Hz", daemon=False)
    thread.start()
    next_display = time.perf_counter()
    try:
        while not done.is_set():
            if cancelled() or session.requested():
                cancel_event.set()
            current = time.perf_counter()
            with lock:
                status, elapsed = shared["status"].copy(), shared["elapsed"]
            if current >= next_display:
                display.show(status, elapsed)
                next_display = current + DISPLAY_PERIOD
            if current - session.last_write >= 0.5:
                session.update(phase="stopping" if cancel_event.is_set() else "running", feedback=status)
            time.sleep(0.01)
    finally:
        cancel_event.set()
        thread.join()  # Bounded serial timeouts + five-second stop verification.
        if result["attempted"]:
            session.update(phase="stopped" if result["stop_confirmed"] else "stop_unconfirmed",
                           stop_confirmed=result["stop_confirmed"], feedback=shared["status"])
        else:
            # A cancelled preflight may never enable the motor; independently
            # confirm standby so another terminal's stop can still succeed.
            if active and session.requested():
                stopped = stop_motor(connection)
                shared["status"] = stopped
                session.update(phase="stopped", stop_confirmed=True, feedback=stopped)
            else:
                session.update(phase="closed", feedback=shared["status"])
    display.finish_line()
    display.show(shared["status"], shared["elapsed"])
    if "error" in result:
        raise result["error"]


def build_parser():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    modes = parser.add_subparsers(dest="mode", required=True)
    modes.add_parser("ports", help="List USB serial adapters (no CAN commands)")
    for name, help_text in (("monitor", "Read-only live feedback"), ("position", "Position trajectory, degrees"),
                            ("velocity", "Continuous output-shaft RPM"), ("mit", "MIT impedance control"),
                            ("stop", "Disable and verify stopped; works from a second terminal")):
        sub = modes.add_parser(name, help=help_text)
        sub.add_argument("--port", help="COM port (default: detect the selected adapter)")
        sub.add_argument("--adapter-serial", default=ADAPTER_SERIAL, type=uid_adapter)
        sub.add_argument("--id", type=int, default=1, help="Unicast motor ID, default 1")
        sub.add_argument("--uid", type=uid_value,
                         help="Optional expected UID (24 hex digits); default: identify the motor at --id")
        sub.add_argument("--state-dir", type=Path, default=Path(__file__).resolve().parent / ".hemm_control",
                         help="Local stop mailbox; use the same directory in both terminals")
        sub.add_argument("--wire-log", type=Path, help="New raw TX/RX log file (optional)")
        if name != "stop":
            sub.add_argument("--duration", type=finite, default=0, help="Seconds; 0 = until Ctrl+C/stop")
            sub.add_argument("--csv", type=Path, help="New telemetry CSV file (optional)")
            sub.add_argument("--scroll", action="store_true", help="Print rows instead of refreshing the terminal line")
        if name == "monitor":
            sub.add_argument("--poll-hz", type=finite, default=10,
                             help="Read-only query rate, 1..200 Hz (default 10); display remains 10 Hz")
        if name in ("position", "velocity"):
            sub.add_argument("--accel", type=finite, default=2, help="Positive acceleration, rad/s^2 (default 2)")
            sub.add_argument("--decel", type=finite, default=2, help="Positive deceleration, rad/s^2 (default 2)")
        if name in ("position", "mit"):
            sub.add_argument("--deg", type=finite, required=name == "position",
                             help="Output target degrees, absolute unless --relative. MIT default: current if Kp>0, else 0")
            sub.add_argument("--relative", action="store_true", help="Resolve --deg from current position once")
        if name == "position":
            sub.add_argument("--speed-rpm", type=finite, default=10, help="Positive profile speed limit (default 10 RPM)")
        if name in ("velocity", "mit"):
            sub.add_argument("--rpm", type=finite, required=name == "velocity", default=0, help="Signed output-shaft RPM")
        if name == "mit":
            sub.add_argument("--kp", type=finite, default=0, help="Position stiffness, 0..50 Nm/rad")
            sub.add_argument("--kd", type=finite, default=0.2, help="Damping, 0..5 Nm*s/rad (default 0.2)")
            sub.add_argument("--torque-nm", type=finite, default=0, help="Feedforward model torque, -3..3 Nm")
    return parser


def uid_adapter(value):
    if not value or any(c not in "0123456789abcdefABCDEF" for c in value):
        raise argparse.ArgumentTypeError("Adapter serial must be hexadecimal")
    return value.upper()


def validate_args(args):
    if args.mode == "ports":
        return
    if not 1 <= args.id <= 254:
        raise ValueError("Motor ID must be 1..254; broadcast motion is not supported")
    if args.mode != "stop" and args.duration < 0:
        raise ValueError("Duration must be >=0")
    if args.mode == "monitor" and not 1 <= args.poll_hz <= 200:
        raise ValueError("Read-only poll rate must be 1..200 Hz")
    if args.mode in ("position", "velocity") and (args.accel <= 0 or args.decel <= 0):
        raise ValueError("Acceleration and deceleration must be positive")
    if args.mode == "position" and args.speed_rpm <= 0:
        raise ValueError("Position profile speed must be positive")
    if args.mode == "mit":
        if not 0 <= args.kp <= 50 or not 0 <= args.kd <= 5 or abs(args.torque_nm) > 3:
            raise ValueError("MIT requires Kp=0..50, Kd=0..5, torque=-3..3 Nm")
        if args.relative and args.deg is None:
            raise ValueError("--relative requires --deg")


def main(argv=None):
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        validate_args(args)
    except ValueError as exc:
        parser.error(str(exc))
    if args.mode == "ports":
        try:
            from serial.tools import list_ports
            for port in list_ports.comports():
                print(f"{port.device:<10} VID:PID={port.vid or 0:04X}:{port.pid or 0:04X} "
                      f"SERIAL={port.serial_number or '-'}  {port.description}")
            return 0
        except ImportError:
            print("Install dependency: python -m pip install pyserial", file=sys.stderr)
            return 1
    connection = session = display = None
    stop_requested = False
    exit_code = 0

    def on_signal(*_):
        nonlocal stop_requested
        stop_requested = True

    previous_handlers = {s: signal.signal(s, on_signal) for s in (signal.SIGINT, signal.SIGTERM)}
    try:
        if args.mode == "stop" and stop_running_session(args):
            return 0
        connection = Connection(args)
        if args.mode != "stop":
            session = Session(args, connection.port)
        connection.initialize()
        ident = check_identity(connection, args)
        if session:
            # Record the connected motor, including when no UID pin was requested.
            session.update(uid=ident["uid"], identity=ident)
        print(f"{connection.port} | Motor {args.id} | UID {ident['uid']} | FW {ident['app_version']}", flush=True)
        print("CAN FD 1M/1M, BRS off, sample point 80%/80%. Feedback: output shaft; torque = model estimate.", flush=True)
        if args.mode == "stop":
            status = stop_motor(connection)
            print(f"STOP confirmed: standby, {status['rpm']:.3f} RPM", flush=True)
        else:
            initial = connection.status()
            if args.mode in FUNCTIONS:
                check_motion_limits(connection, args, initial)
                # Check target packing before creating any motion command.
                function, payload = make_motion(args, initial["position_rad"])
                values = struct.unpack("<" + "f" * ((len(payload) - 1) // 4), payload[1:])
                if args.mode in ("position", "mit"):
                    print(f"Target position = {math.degrees(values[0]):.3f} deg (existing user zero).", flush=True)
                print(f"{args.mode}: control = 200 Hz (5 ms), display/CSV = 10 Hz. "
                      "Ctrl+C or another terminal: hemm_control.py stop", flush=True)
            else:
                print(f"Read-only queries at {args.poll_hz:g} Hz; display/CSV = 10 Hz. Ctrl+C exits monitoring.", flush=True)
            display = Telemetry(args)
            run_loop(connection, args, initial, session, display, lambda: stop_requested)
    except Exception as exc:
        exit_code = 1
        if display:
            try:
                display.finish_line()
            except OSError:
                pass
        print("ERROR:", str(exc), file=sys.stderr, flush=True)
        if session:
            try:
                phase = session.data["phase"] if session.data["phase"] in ("stopped", "stop_unconfirmed") else "error"
                session.update(phase=phase, error=str(exc))
            except OSError:
                pass
    finally:
        if connection:
            try:
                connection.close()
            except Exception as exc:
                print("Close error:", exc, file=sys.stderr)
                exit_code = 1
        if session:
            try:
                session.cleanup_request()
            except OSError:
                pass
        if display:
            try:
                display.close()
            except OSError:
                exit_code = 1
        for sig, handler in previous_handlers.items():
            signal.signal(sig, handler)
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
