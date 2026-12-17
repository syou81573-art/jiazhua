"""Read HEMM XQ2 identity over Elmue SLCAN 2.5; never send motion or writes.

CAN FD, extended IDs, 1 Mbit/s nominal/data, no BRS. Only motor functions
0x1F0 (enumeration) and 0x1E0 (identity) are allowed. Adapter settings are
temporary and reset by C on exit. USB feedback/echo never counts as identity.
"""
import argparse
import datetime as dt
import json
from pathlib import Path
import struct
import time

import serial
from serial.tools import list_ports

DLC_LENGTH = (0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64)
TIMINGS = {80.0: (4, 31, 8, 8), 75.0: (4, 29, 10, 10),
           87.5: (5, 27, 4, 4)}


class Link:
    def __init__(self, port, log):
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=0.03,
                                    write_timeout=1)
        self.serial.port = port
        self.serial.dtr = False
        self.serial.rts = False
        self.serial.open()
        self.log = log
        self.buffer = b""
        self.events = []
        self.start = time.monotonic()

    def record(self, direction, line):
        event = {"seconds": round(time.monotonic() - self.start, 6),
                 "direction": direction, "line": line}
        self.events.append(event)
        self.log.write(json.dumps(event) + "\n")
        self.log.flush()
        print(direction, repr(line), flush=True)

    def read(self, seconds):
        lines = []
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.buffer += self.serial.read(4096)
            if len(self.buffer) > 65536:
                raise RuntimeError("Oversized unterminated serial response")
            while b"\r" in self.buffer:
                raw, self.buffer = self.buffer.split(b"\r", 1)
                line = raw.decode("ascii", errors="backslashreplace")
                self.record("rx", line)
                lines.append(line)
        return lines

    def command(self, command, seconds=0.2, feedback=True):
        self.record("tx", command)
        self.serial.write((command + "\r").encode("ascii"))
        lines = self.read(seconds)
        if feedback:
            bad = [x for x in lines if x.startswith("#") and x != "#"]
            if bad or "#" not in lines or any("\x07" in x for x in lines):
                raise RuntimeError(f"Adapter rejected/unacknowledged {command!r}: {lines}")
        return lines

    def query(self, function, node, marker):
        if function not in (0x1F0, 0x1E0) or not 1 <= node <= 255:
            raise ValueError("Only read-only identity functions allowed")
        if node == 255 and function != 0x1F0:
            raise ValueError("Only enumeration permits broadcast")
        can_id = (function << 8) | node
        # D = extended FD, BRS off. N=0 and seven padding bytes; marker != 0.
        return self.command(f"D{can_id:08X}8{'00' * 8}{marker:02X}", 0.7)


def identity(line):
    if not line.startswith("D") or len(line) < 10:
        return None
    try:
        can_id = int(line[1:9], 16)
        length = DLC_LENGTH[int(line[9], 16)]
        if (can_id >> 8) not in (0x2E0, 0x2F0):
            return None
        end = 10 + length * 2
        if len(line) < end or line[end:] not in ("", "S"):
            return None
        data = bytes.fromhex(line[10:end])
        if len(data) < 28 or data[0] != 27 or data[0] + 1 > len(data):
            return None
        node = can_id & 255
        if not 1 <= node <= 254 or data[27] != node or data[13] not in (0, 1):
            return None
        app, boot, chip = struct.unpack_from("<III", data, 1)
        return {"node": node, "uid": data[15:27].hex().upper(),
                "response_id": f"0x{can_id:08X}", "data_hex": data.hex().upper(),
                "app_version_hex": f"0x{app:08X}",
                "boot_version_hex": f"0x{boot:08X}", "chip_id_hex": f"0x{chip:08X}",
                "region": "app" if data[13] == 0 else "boot",
                "app_valid": data[14], "fd": True, "brs": False,
                "error_passive": line[end:] == "S"}
    except (ValueError, IndexError):
        return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", default="207A305B53305008")
    parser.add_argument("--sample-point", type=float, choices=TIMINGS, default=80.0)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    out = args.out or Path("captures") / dt.datetime.now().strftime("hemm_id_%Y%m%d_%H%M%S")
    out.mkdir(parents=True, exist_ok=False)
    summary = {"started": dt.datetime.now().astimezone().isoformat(),
               "nominal_bitrate": 1000000, "data_bitrate": 1000000,
               "sample_point_percent": args.sample_point,
               "sample_point_note": "Host test setting; motor manual does not specify it",
               "brs": False, "motion_or_parameter_writes": False,
               "enumeration_responses": [], "identity_confirmations": [], "passed": False}
    link = None
    with (out / "serial.jsonl").open("w", encoding="utf-8") as log:
        try:
            ports = [p for p in list_ports.comports() if p.vid == 0x16D0
                     and p.pid == 0x117E and p.serial_number == args.serial]
            if len(ports) != 1:
                raise RuntimeError(f"Expected one matching SLCAN adapter; got {len(ports)}")
            summary["port"] = ports[0].device
            summary["adapter_serial"] = args.serial
            link = Link(ports[0].device, log)
            link.command("\rC", feedback=False)
            version = link.command("V", feedback=False)
            info = next((x for x in version if x.startswith("+Board:")), None)
            if info is None:
                raise RuntimeError("Expected Elmue SLCAN version information")
            fields = dict(x.split(": ", 1) for x in info[1:].split("\t"))
            summary["adapter"] = fields
            if fields.get("Clock") != "160" or int(fields.get("Slcan", "0")) < 100:
                raise RuntimeError("Adapter does not match verified 160 MHz SLCAN timing")
            link.command("MF")
            link.command("MDEMS")  # Debug, CAN errors, Tx markers, ESI.
            link.command("Ma")  # One shot: no unbounded automatic retries.
            timing = TIMINGS[args.sample_point]
            summary["timing_brp_seg1_seg2_sjw"] = timing
            parameters = ",".join(map(str, timing))
            link.command("s" + parameters)
            link.command("y" + parameters)  # Enables CAN FD.
            link.command("ON")  # Normal mode, never loopback.
            link.read(0.2)
            devices = {}
            for marker in range(1, 4):
                lines = link.query(0x1F0, 255, marker)
                found = [x for line in lines if (x := identity(line))
                         and x["response_id"].startswith("0x0002F0")]
                summary["enumeration_responses"].extend(found)
                for item in found:
                    devices[item["uid"]] = item
                if devices:
                    break
            for index, device in enumerate(devices.values()):
                for repeat in range(2):
                    lines = link.query(0x1E0, device["node"], 16 + index * 2 + repeat)
                    matches = [x for line in lines if (x := identity(line))
                               and x["response_id"] == f"0x{(0x2E0 << 8) | device['node']:08X}"
                               and x["uid"] == device["uid"] and x["node"] == device["node"]]
                    summary["identity_confirmations"].extend(matches)
                    if not matches:
                        raise RuntimeError(f"Identity readback failed at node {device['node']}")
            summary["devices"] = list(devices.values())
            summary["passed"] = bool(devices)
            if not devices:
                summary["error"] = "No valid HEMM identity replies received"
        except Exception as exc:
            summary["error"] = str(exc)
            print("ERROR", str(exc), flush=True)
        finally:
            if link:
                try:
                    link.command("C", feedback=False)
                    summary["adapter_closed"] = True
                except Exception as exc:
                    summary["close_error"] = str(exc)
                finally:
                    link.serial.close()
                summary["can_error_reports"] = [x for x in link.events
                                                if x["direction"] == "rx" and x["line"].startswith("E")]
            summary["finished"] = dt.datetime.now().astimezone().isoformat()
            (out / "summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
            print(json.dumps(summary, indent=2), flush=True)
            print("SAVED", out.resolve(), flush=True)
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
