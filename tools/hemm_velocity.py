"""Run the verified HEMM motor at a fixed output-shaft RPM until STOP is created.

No persistent parameters, calibration, fault resets, or ID changes are written.
Defaults to inspection; motion requires --run. Exits on missing replies/faults.
"""
import argparse
import datetime as dt
import json
import logging
from logging.handlers import RotatingFileHandler
import math
import os
from pathlib import Path
import signal
import struct
import time

import serial
from serial.tools import list_ports
from hemm_id_scan import DLC_LENGTH, identity

ADAPTER_SERIAL = "207A305B53305008"
MOTOR_UID = "200011000C4B353438383630"
NODE = 1
PARAMETERS = {0x0001: "actual_current_limit_A", 0x0003: "max_output_speed_rad_s",
              0x0103: "global_iq_limit_A", 0x0104: "output_speed_cap_rad_s",
              0x0105: "output_acceleration_limit_rad_s2", 0x0106: "gear_ratio",
              0x010C: "continuous_current_A", 0x010D: "peak_current_A",
              0x010E: "peak_duration_s"}


def now():
    return dt.datetime.now().astimezone().isoformat()


def decode_frame(line):
    if not line.startswith("D") or len(line) < 10:
        return None
    try:
        can_id = int(line[1:9], 16)
        length = DLC_LENGTH[int(line[9], 16)]
        end = 10 + 2 * length
        if len(line) < end or line[end:] not in ("", "S"):
            return None
        data = bytes.fromhex(line[10:end])
        if not data or data[0] + 1 > len(data):
            return None
        return can_id, data
    except (ValueError, IndexError):
        return None


def decode_status(data):
    if data[0] not in (15, 31, 63) or len(data) < data[0] + 1:
        raise RuntimeError("Unsupported/incomplete status length")
    velocity = struct.unpack_from("<h", data, 8)[0] / 100
    result = {"mode": data[1], "alarms": struct.unpack_from("<H", data, 2)[0],
              "position_rad": struct.unpack_from("<i", data, 4)[0] / 1000,
              "velocity_rad_s": velocity, "rpm": velocity * 60 / (2 * math.pi),
              "model_torque_Nm": struct.unpack_from("<h", data, 10)[0] / 1000,
              "board_temperature_C": struct.unpack_from("<h", data, 12)[0] / 10,
              "can_rec": data[14], "can_tec": data[15]}
    if data[0] >= 31:
        result["measured_iq_A"] = struct.unpack_from("<f", data, 24)[0]
        result["target_iq_A"] = struct.unpack_from("<f", data, 28)[0]
    return result


def motion_payload(enable, rpm, acceleration):
    if enable not in (0, 1) or not all(math.isfinite(x) for x in (rpm, acceleration)):
        raise ValueError("Invalid velocity command")
    if not 0 < acceleration <= 10 or abs(rpm) > 30:
        raise ValueError("This controller is limited to 30 RPM and 10 rad/s2")
    return struct.pack("<Bfff", enable, rpm * 2 * math.pi / 60, acceleration, acceleration)


class Connection:
    def __init__(self, logger):
        ports = [p for p in list_ports.comports() if p.vid == 0x16D0
                 and p.pid == 0x117E and p.serial_number == ADAPTER_SERIAL]
        if len(ports) != 1:
            raise RuntimeError("Verified SLCAN adapter missing or ambiguous")
        self.port = ports[0].device
        self.log = logger
        self.buffer = b""
        self.last_frames = []
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=0.01, write_timeout=0.2)
        self.serial.port = self.port
        self.serial.dtr = self.serial.rts = False
        self.serial.open()

    def send(self, command):
        self.log.info("TX %s", command)
        self.serial.write((command + "\r").encode("ascii"))

    def poll(self):
        self.buffer += self.serial.read(max(1, self.serial.in_waiting))
        if len(self.buffer) > 65536:
            raise RuntimeError("Invalid oversized serial response")
        lines = []
        while b"\r" in self.buffer:
            raw, self.buffer = self.buffer.split(b"\r", 1)
            line = raw.decode("ascii", errors="strict")
            self.log.info("RX %s", line)
            lines.append(line)
        return lines

    def exchange(self, command, response_id=None, version=False, timeout=0.3):
        self.send(command)
        deadline = time.monotonic() + timeout
        feedback = False
        response = None
        self.last_frames = []
        while time.monotonic() < deadline:
            for line in self.poll():
                if line == "#":
                    feedback = True
                elif line.startswith("#") or "\x07" in line:
                    raise RuntimeError(f"SLCAN rejected {command!r}: {line!r}")
                elif line.startswith("E") and line != "E00000000":
                    raise RuntimeError(f"CAN error report: {line}")
                elif version and line.startswith("+Board:"):
                    return line
                else:
                    frame = decode_frame(line)
                    if frame:
                        self.last_frames.append(line)
                        if frame[0] == response_id:
                            response = frame[1]
            if feedback and (response_id is None or response is not None):
                return response
        raise TimeoutError(f"No confirmed reply to {command!r}")

    def initialize(self):
        self.send("\rC")
        deadline = time.monotonic() + 0.1
        while time.monotonic() < deadline:
            self.poll()
        info = self.exchange("V", version=True)
        fields = dict(x.split(": ", 1) for x in info[1:].split("\t"))
        if fields.get("Clock") != "160" or int(fields.get("Slcan", "0")) < 100:
            raise RuntimeError("Adapter clock/protocol differs from verified configuration")
        for command in ("MF", "MDE", "Ma", "s4,31,8,8", "y4,31,8,8", "ON"):
            self.exchange(command)
        return fields

    def request(self, function, payload=b""):
        if function not in (0x1E0, 0x120, 0x1A0, 0x111):
            raise ValueError("Function is outside this controller's scope")
        data = bytes([len(payload)]) + payload
        length = next(n for n in DLC_LENGTH if n >= max(8, len(data)))
        data = data.ljust(length, b"\0")
        packet = f"D{(function << 8) | NODE:08X}{DLC_LENGTH.index(length):X}{data.hex().upper()}"
        return self.exchange(packet, ((function + 0x100) << 8) | NODE)

    def status(self):
        return decode_status(self.request(0x120))

    def velocity(self, enable, rpm, acceleration):
        reply = self.request(0x111, motion_payload(enable, rpm, acceleration))
        if reply[0] != 32 or len(reply) < 33:
            raise RuntimeError("Invalid motion reply length")
        if reply[1] != 0:
            raise RuntimeError(f"Motor rejected velocity command: result={reply[1]}")
        return decode_status(bytes([31]) + reply[2:33])

    def close(self):
        try:
            self.send("C")
        finally:
            self.serial.close()


def check_ready(identity_record, status, parameters, rpm):
    if not identity_record or identity_record["uid"] != MOTOR_UID or identity_record["node"] != NODE:
        raise RuntimeError("Motor UID/node mismatch")
    if identity_record["region"] != "app" or identity_record["app_valid"] != 1:
        raise RuntimeError("Motor application is not valid/running")
    if status["alarms"]:
        raise RuntimeError(f"Motor faults present: 0x{status['alarms']:04X}; no automatic clearing")
    if status["mode"] != 0 or abs(status["velocity_rad_s"]) > 0.02:
        raise RuntimeError("Motor must be in stationary standby before starting")
    target = abs(rpm * 2 * math.pi / 60)
    for key in ("max_output_speed_rad_s", "output_speed_cap_rad_s"):
        cap = parameters[key]["value"]
        if not math.isfinite(cap) or cap <= 0 or target > cap + 1e-6:
            raise RuntimeError(f"Requested speed exceeds {key}={cap}; limits left unchanged")
    for key in ("actual_current_limit_A", "global_iq_limit_A", "continuous_current_A", "peak_current_A"):
        value = parameters[key]["value"]
        if not math.isfinite(value) or value <= 0:
            raise RuntimeError(f"Invalid current limit {key}={value}")


def preflight(connection, rpm):
    connection.request(0x1E0)
    ident = next((item for line in connection.last_frames if (item := identity(line))), None)
    status = connection.status()
    parameters = {}
    for number, name in PARAMETERS.items():
        data = connection.request(0x1A0, struct.pack("<H", number))
        if data[0] != 7 or len(data) < 8 or struct.unpack_from("<H", data, 1)[0] != number or data[7] == 255:
            raise RuntimeError(f"Invalid parameter readback for 0x{number:04X}")
        parameters[name] = {"number": f"0x{number:04X}",
                            "value": struct.unpack_from("<f", data, 3)[0], "attribute": data[7]}
    result = {"identity": ident, "status": status, "parameters": parameters}
    check_ready(ident, status, parameters, rpm)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", action="store_true")
    parser.add_argument("--rpm", type=float, default=30)
    parser.add_argument("--acceleration", type=float, default=2)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    motion_payload(1, args.rpm, args.acceleration)
    args.out.mkdir(parents=True, exist_ok=False)
    state_path = args.out / "state.json"
    stop_file = args.out / "STOP"
    logger = logging.getLogger("hemm_velocity")
    logger.setLevel(logging.INFO)
    handler = RotatingFileHandler(args.out / "can.log", maxBytes=4 * 1024 * 1024,
                                  backupCount=3, encoding="utf-8")
    handler.setFormatter(logging.Formatter("%(asctime)s %(message)s"))
    logger.addHandler(handler)
    state = {"pid": os.getpid(), "started": now(), "phase": "preflight", "target_rpm": args.rpm,
             "target_rad_s": args.rpm * 2 * math.pi / 60, "acceleration_rad_s2": args.acceleration,
             "nominal_bitrate": 1000000, "data_bitrate": 1000000, "sample_point_percent": 80,
             "brs": False, "command_period_s": 0.1, "motion_commands": 0,
             "stop_file": str(stop_file.resolve()), "persistent_parameter_writes": False}

    def save():
        state["updated"] = now()
        temporary = state_path.with_suffix(".tmp")
        temporary.write_text(json.dumps(state, indent=2), encoding="utf-8")
        temporary.replace(state_path)

    stop_requested = False

    def on_signal(*_):
        nonlocal stop_requested
        stop_requested = True

    signal.signal(signal.SIGINT, on_signal)
    signal.signal(signal.SIGTERM, on_signal)
    connection = None
    motion_attempted = False
    exit_code = 0
    save()
    try:
        connection = Connection(logger)
        state["port"] = connection.port
        state["adapter"] = connection.initialize()
        details = preflight(connection, args.rpm)
        state["preflight"] = details
        (args.out / "preflight.json").write_text(json.dumps(details, indent=2), encoding="utf-8")
        if not args.run:
            state["phase"] = "ready"
            print(json.dumps(details, indent=2), flush=True)
            return 0
        state["phase"] = "starting"
        save()
        print(f"Starting motor {NODE}, UID {MOTOR_UID}, {args.rpm} RPM. Stop file: {stop_file.resolve()}", flush=True)
        began = next_send = time.monotonic()
        last_sent = None
        last_save = 0
        while not stop_requested and not stop_file.exists():
            current = time.monotonic()
            if current < next_send:
                time.sleep(min(next_send - current, 0.01))
                continue
            if last_sent is not None and current - last_sent > 0.5:
                raise RuntimeError("Motion heartbeat delayed over 0.5 seconds")
            last_sent = current
            motion_attempted = True
            feedback = connection.velocity(1, args.rpm, args.acceleration)
            state["motion_commands"] += 1
            if feedback["alarms"]:
                raise RuntimeError(f"Motor fault after command: 0x{feedback['alarms']:04X}")
            status = connection.status()
            state["feedback"] = status
            state["last_feedback"] = now()
            elapsed = time.monotonic() - began
            if status["alarms"]:
                raise RuntimeError(f"Motor fault: 0x{status['alarms']:04X}")
            if elapsed > 2 and status["mode"] != 2:
                raise RuntimeError(f"Unexpected motor mode {status['mode']}")
            target = state["target_rad_s"]
            if abs(status["velocity_rad_s"]) > abs(target) * 1.25 + 0.1:
                raise RuntimeError("Measured speed exceeded requested speed tolerance")
            if elapsed > 10 and abs(status["velocity_rad_s"] - target) > max(0.5, abs(target) * 0.15):
                raise RuntimeError("Motor failed to track target speed; stopping")
            state["phase"] = "running" if status["mode"] == 2 and abs(status["rpm"] - args.rpm) < 1 else "starting"
            if time.monotonic() - last_save >= 0.5:
                save()
                last_save = time.monotonic()
            next_send = max(next_send + 0.1, time.monotonic())
        state["stop_reason"] = "STOP file" if stop_file.exists() else "process signal"
    except Exception as exc:
        state["error"] = str(exc)
        state["phase"] = "error"
        logger.exception("Controller stopped")
        print("ERROR", str(exc), flush=True)
        exit_code = 1
    finally:
        if connection and motion_attempted:
            state["phase"] = "stopping"
            save()
            deadline = time.monotonic() + 5
            state["stop_confirmed"] = False
            while time.monotonic() < deadline:
                try:
                    connection.velocity(0, 0, args.acceleration)
                    stopped = connection.status()
                    state["feedback"] = stopped
                    state["last_feedback"] = now()
                    if stopped["mode"] == 0 and abs(stopped["velocity_rad_s"]) <= 0.02:
                        state["stop_confirmed"] = True
                        break
                except Exception as exc:
                    state["stop_error"] = str(exc)
                time.sleep(0.1)
            state["phase"] = "stopped" if state["stop_confirmed"] else "stop_unconfirmed"
        if connection:
            try:
                connection.close()
                state["adapter_closed"] = True
            except Exception as exc:
                state["close_error"] = str(exc)
        state["finished"] = now()
        save()
        print(json.dumps(state, indent=2), flush=True)
        handler.close()
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
