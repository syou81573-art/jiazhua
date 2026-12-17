#!/usr/bin/env python3
"""CAN0 v0x21 codec and explicit CLI. Standard library only unless 'listen'/'send'.

JSONL transport record: {"id":"0x241","data":"2101...","fd":true,
"brs":true,"extended":false,"time_us":1234}. time_us is host arrival time,
never a replacement for the source timestamp embedded in the frame.
Command construction writes JSON only. No command is sent automatically.
"""
import argparse
from dataclasses import dataclass
import json
import math
import struct
import sys
import time

VERSION = 0x21
VALID, STALE, SATURATED, SOURCE_FAULT, DROPPED, TIME_APPROX, REPEATED = (1, 2, 4, 8, 16, 32, 64)
NAMES = {0: "STOP", 0x20: "EVENT", 0x40: "TIME_REQ", 0x60: "TIME_RSP", 0x80: "ACK",
         0xA0: "KEEPALIVE", 0xC0: "ARM", 0x100: "POSITION", 0x120: "MIT", 0x180: "MOTOR_RESULT",
         0x200: "FORCE", 0x240: "IMU", 0x280: "TACT1_SUM", 0x2A0: "TACT2_SUM",
         0x300: "TACT1_ARRAY", 0x320: "TACT2_ARRAY", 0x600: "CONFIG_REQ", 0x620: "CONFIG_RSP",
         0x700: "HEARTBEAT"}
LENGTHS = {0: 16, 0x20: 32, 0x40: 16, 0x60: 32, 0x80: 32, 0xA0: 16, 0xC0: 32,
           0x100: 48, 0x120: 48, 0x180: 64, 0x200: 48, 0x240: 48, 0x280: 16,
           0x2A0: 16, 0x300: 64, 0x320: 64, 0x600: 32, 0x620: 32, 0x700: 32}
HOST_BASES = {0, 0x40, 0xA0, 0xC0, 0x100, 0x120, 0x600}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def integer(value):
    return int(value, 0) if isinstance(value, str) else int(value)


def bounded(value, bits, name):
    require(isinstance(value, int) and 0 <= value < (1 << bits), name + " is out of range")
    return value


@dataclass(frozen=True)
class Frame:
    id: int
    data: bytes
    extended: bool = False
    fd: bool = True
    brs: bool = True
    time_us: int = 0

    @classmethod
    def from_dict(cls, obj):
        flags = [obj.get(k, d) for k, d in (("extended", False), ("fd", True), ("brs", True))]
        require(all(isinstance(v, bool) for v in flags), "CAN flags must be JSON booleans")
        return cls(integer(obj["id"]), bytes.fromhex(obj["data"]), *flags, integer(obj.get("time_us", 0)))

    def to_dict(self):
        return {"id": f"0x{self.id:03X}", "data": self.data.hex(), "extended": self.extended,
                "fd": self.fd, "brs": self.brs, "time_us": self.time_us}


def header(base, node, seq, timestamp=0, flags=0):
    require(base in LENGTHS and (1 <= node <= 31 or base == 0 and node == 0), "invalid ID/node")
    bounded(seq, 16, "sequence")
    bounded(timestamp, 32, "timestamp")
    bounded(flags, 7, "flags")
    return bytearray(struct.pack("<BBHI", VERSION, flags, seq, timestamp) + bytes(LENGTHS[base] - 8))


def zero(data, start, end):
    require(not any(data[start:end]), f"reserved bytes {start}:{end} must be zero")


def unwrap_time(low, now):
    """Nearest uint64 epoch; reject exactly half a wrap and overflow/underflow."""
    bounded(low, 32, "low timestamp")
    bounded(now, 64, "reference timestamp")
    delta = (low - (now & 0xFFFFFFFF)) & 0xFFFFFFFF
    require(delta != 0x80000000, "ambiguous half-wrap timestamp")
    if delta > 0x80000000:
        delta -= 1 << 32
    out = now + delta
    bounded(out, 64, "unwrapped timestamp")
    return out


def estimate_clock(t1, t2, t3, t4):
    """Software NTP-style estimate: HPM time ~= host monotonic time + offset."""
    for name, value in (("t1", t1), ("t2", t2), ("t3", t3), ("t4", t4)):
        bounded(value, 64, name)
    require(t4 >= t1 and t3 >= t2, "clock interval must not go backward")
    round_trip = (t4-t1)-(t3-t2)
    require(round_trip >= 0, "inconsistent time exchange or excessive clock drift")
    return {"hpm_minus_host_us": ((t2-t1)+(t3-t4))/2,
            "round_trip_us": round_trip, "symmetric_delay_uncertainty_us": round_trip/2,
            "note": "Software timestamp estimate; queue asymmetry adds error. Use ARM first tick for motion scheduling."}


def motion_native(mode, values):
    require(mode in (3, 5) and len(values) == 5, "mode must be POSITION=3 or MIT=5, with five values")
    values = tuple(float(v) for v in values)
    require(all(math.isfinite(v) for v in values), "motion values must be finite")
    p, v, x, y, z = values
    if mode == 3:
        require(v == 0 and 0 < x <= 9 and y > 0 and z > 0, "POSITION: reserved=0, 0<vmax<=9, accel/decel>0")
    else:
        require(abs(p) <= 1000 and abs(v) <= 9 and 0 <= x <= 50 and 0 <= y <= 5 and abs(z) <= 3,
                "MIT limit: |p|<=1000, |v|<=9, Kp 0..50, Kd 0..5, |torque|<=3")
    try:
        return struct.pack("<BB5f2x", 21, 1, *values)
    except (OverflowError, struct.error) as exc:
        raise ValueError("motion value does not fit float32") from exc


def decode_motion(native, mode):
    require(len(native) == 24 and native[0] == 21 and native[1] == 1, "invalid native motion envelope")
    zero(native, 22, 24)
    values = struct.unpack_from("<5f", native, 2)
    motion_native(mode, values)  # Same range/finite validation as construction.
    names = ("position_rad", "reserved", "vmax_rad_s", "accel_rad_s2", "decel_rad_s2") if mode == 3 else (
             "position_rad", "velocity_rad_s", "kp", "kd", "torque_nm")
    return dict(zip(names, values))


def decode_frame(frame):
    require(not frame.extended and frame.fd and frame.brs and 0 <= frame.id <= 0x7FF,
            "CAN0 requires standard ID, FD and BRS=1")
    base, node = frame.id & ~31, frame.id & 31
    require(base in LENGTHS and (node != 0 or frame.id == 0), "unknown base or reserved node zero")
    p = frame.data
    require(len(p) == LENGTHS[base], "wrong frame data length")
    version, flags, seq, stamp = struct.unpack_from("<BBHI", p)
    require(version == VERSION and not flags & 0x80, "bad version or reserved flag")
    if base in HOST_BASES:
        require(flags == 0, "host command flags must be zero")
        if base not in (0x100, 0x120):
            require(stamp == 0, "management request header timestamp must be zero")
    out = {"type": NAMES[base], "node": node, "seq": seq, "timestamp_us_low": stamp,
           "flags": flags, "valid": bool(flags & VALID), "repeated": bool(flags & REPEATED)}
    if base == 0x240:
        a = struct.unpack_from("<3i", p, 8)
        g = struct.unpack_from("<3i", p, 20)
        temperature, mask, cfg, source, count = struct.unpack_from("<hHIIH", p, 32)
        require(not mask & ~0x7F, "invalid IMU axis mask")
        zero(p, 46, 48)
        out.update(accel_m_s2=[v/1e6 for v in a], gyro_rad_s=[v/1e6 for v in g],
                   temperature_c=temperature/100, valid_mask=mask, cfg_revision=cfg,
                   source_sample_seq=source, new_sample_count=count)
    elif base == 0x200:
        axes = struct.unpack_from("<6f", p, 8)
        source, cfg, count = struct.unpack_from("<IIH", p, 32)
        mask, = struct.unpack_from("<H", p, 44)
        require(not mask & ~0x3F and all(math.isfinite(v) for v in axes), "invalid force axes/mask")
        zero(p, 42, 44); zero(p, 46, 48)
        out.update(force_n=list(axes[:3]), torque_nm=list(axes[3:]), valid_mask=mask,
                   cfg_revision=cfg, source_sample_seq=source, new_sample_count=count)
    elif base in (0x300, 0x320):
        index, count, first, points, fmt, cfg = struct.unpack_from("<BBHBBH", p, 8)
        require(index < 5 and count == 5 and first == index*16 and points == (13 if index == 4 else 16)
                and fmt == 0, "invalid tactile fragment layout")
        zero(p, 16 + points*3, 64)
        out.update(fragment_index=index, fragment_count=count, first_point=first, point_count=points,
                   cfg_tag=cfg, points=[list(struct.unpack_from("<bbB", p, 16 + i*3)) for i in range(points)])
    elif base in (0x280, 0x2A0):
        fx, fy, fz, status, cfg = struct.unpack_from("<bbBBH", p, 8)
        zero(p, 14, 16)
        out.update(raw_sum=[fx, fy, fz], device_status=status, cfg_tag=cfg)
    elif base in (0x100, 0x120):
        session, deadline = struct.unpack_from("<II", p, 8)
        zero(p, 40, 48)
        out.update(session_id=session, deadline_us_low=deadline,
                   native=decode_motion(p[16:40], 3 if base == 0x100 else 5))
    elif base == 0x180:
        session, function, motor_node, length = struct.unpack_from("<IHBB", p, 8)
        require(function in (0x110, 0x115) and 1 <= motor_node <= 255 and length == 48 and p[16] == 32,
                "invalid motor-result envelope")
        zero(p, 49, 64)
        mode, alarms, position, velocity, torque, temperature, rec, tec = struct.unpack_from("<BHihhhBB", p, 18)
        enc_motor, enc_gearbox, iq_measured, iq_target = struct.unpack_from("<4f", p, 33)
        require(all(math.isfinite(v) for v in (enc_motor, enc_gearbox, iq_measured, iq_target)),
                "nonfinite native motor status")
        out.update(session_id=session, native_function=function, motor_node=motor_node,
                   native_result=p[17], native_hex=p[16:].hex(),
                   native_state=dict(mode=mode, alarms=alarms, position_rad=position/1000,
                                     velocity_rad_s=velocity/100, torque_nm=torque/1000,
                                     board_temperature_c=temperature/10, rec=rec, tec=tec,
                                     motor_encoder=enc_motor, gearbox_encoder=enc_gearbox,
                                     measured_iq=iq_measured, target_iq=iq_target))
    elif base == 0:
        reason, reserved, session = struct.unpack_from("<HHI", p, 8)
        require(reserved == 0, "STOP reserved field")
        out.update(reason=reason, session_id=session)
    elif base == 0x40:
        out["host_t1_us"], = struct.unpack_from("<Q", p, 8)
    elif base == 0x60:
        out["host_t1_us"], out["hpm_t2_us"], out["hpm_t3_us"] = struct.unpack_from("<QQQ", p, 8)
    elif base == 0xA0:
        out["session_id"], out["host_counter"] = struct.unpack_from("<II", p, 8)
    elif base == 0xC0:
        boot, nonce, mode, policy, period, cfg = struct.unpack_from("<IIBBHI", p, 8)
        require(mode in (3, 5) and policy == 0 and period == 5000, "invalid ARM mode/policy/period")
        zero(p, 24, 32)
        out.update(boot_id=boot, host_nonce=nonce, mode=mode, policy=policy, period_us=period, cfg_revision=cfg)
    elif base == 0x80:
        session, request, status, detail, value0, value1 = struct.unpack_from("<IHHIII", p, 8)
        require(status <= 11 and request in HOST_BASES, "invalid ACK status/request")
        zero(p, 28, 32)
        out.update(session_id=session, request_base=request, status=status, detail=detail, value0=value0, value1=value1)
    elif base in (0x600, 0x620):
        key, op, typ, cfg = struct.unpack_from("<HBBI", p, 8)
        status, = struct.unpack_from("<H", p, 24)
        require(op <= 1 and typ <= 3 and status <= 11 and (base != 0x600 or status == 0), "invalid CONFIG enum/status")
        zero(p, 26, 32)
        fmt = ("<I", "<i", "<f", "<Q")[typ]
        value, = struct.unpack_from(fmt, p, 16)
        require(typ != 2 or math.isfinite(value), "nonfinite CONFIG float")
        if typ != 3:
            zero(p, 20, 24)
        out.update(key=key, operation=op, value_type=typ, cfg_revision=cfg, value=value, status=status)
    elif base == 0x700:
        boot, uptime, ready, faults, cfg, runtime, motor = struct.unpack_from("<IIIIIBB", p, 8)
        zero(p, 30, 32)
        out.update(boot_id=boot, uptime_ms=uptime, ready_mask=ready, fault_mask=faults,
                   cfg_revision=cfg, runtime_state=runtime, motor_state=motor)
    elif base == 0x20:
        code, source, severity, count, d0, d1, session = struct.unpack_from("<HBBIIII", p, 8)
        zero(p, 28, 32)
        out.update(event_code=code, source=source, severity=severity, counter=count,
                   detail0=d0, detail1=d1, session_id=session)
    return out


class TactileReassembler:
    """One incomplete group per array ID; no cross-sequence mixing or stale replay.

    All five immutable headers must match. Identical duplicate fragments are
    ignored, conflicting duplicates discard the entire group. reset() is required
    on a changed boot ID/session after reconnection (the CLI tracks HEARTBEAT).
    """
    def __init__(self, timeout_us=30000):
        require(timeout_us > 0, "timeout must be positive")
        self.timeout_us = timeout_us
        self.pending = {}
        self.last_seq = {}
        self.boot_ids = {}
        self.dropped = 0
        self.duplicates = 0

    def reset(self, node=None):
        if node is None:
            self.pending.clear(); self.last_seq.clear(); self.boot_ids.clear()
        else:
            for mapping in (self.pending, self.last_seq):
                for key in list(mapping):
                    if key & 31 == node:
                        del mapping[key]
            self.boot_ids.pop(node, None)

    def expire(self, now_us):
        for key, group in list(self.pending.items()):
            require(now_us >= group["started"], "arrival clock moved backward")
            if now_us - group["started"] >= self.timeout_us:
                del self.pending[key]
                self.last_seq[key] = group["identity"][0]
                self.dropped += 1

    def push(self, frame, now_us=None):
        parsed = decode_frame(frame)
        now_us = frame.time_us if now_us is None else now_us
        self.expire(now_us)
        if parsed["type"] == "HEARTBEAT":
            node = parsed["node"]
            previous = self.boot_ids.get(node)
            if previous is not None and previous != parsed["boot_id"]:
                self.reset(node)
            self.boot_ids[node] = parsed["boot_id"]
            return None
        if parsed["type"] not in ("TACT1_ARRAY", "TACT2_ARRAY"):
            return None
        key = frame.id
        seq = parsed["seq"]
        previous = self.last_seq.get(key)
        if previous is not None:
            delta = (seq - previous) & 0xFFFF
            if delta == 0:
                self.duplicates += 1
                return None
            require(delta < 0x8000, "old or ambiguous tactile sequence")
        identity = (seq, parsed["timestamp_us_low"], parsed["cfg_tag"], parsed["flags"])
        group = self.pending.get(key)
        if group and group["identity"] != identity:
            delta = (seq - group["identity"][0]) & 0xFFFF
            if delta == 0:
                del self.pending[key]; self.dropped += 1
                self.last_seq[key] = seq
                raise ValueError("inconsistent tactile group metadata")
            require(delta < 0x8000, "old or ambiguous tactile sequence")
            del self.pending[key]; self.dropped += 1
            group = None
        if group is None:
            group = {"identity": identity, "started": now_us, "fragments": {}}
            self.pending[key] = group
        index = parsed["fragment_index"]
        fragments = group["fragments"]
        if index in fragments:
            if fragments[index].data != frame.data:
                del self.pending[key]; self.dropped += 1
                self.last_seq[key] = seq
                raise ValueError("conflicting tactile duplicate")
            self.duplicates += 1
            return None
        fragments[index] = frame
        if len(fragments) != 5:
            return None
        points = []
        for index in range(5):
            points.extend(decode_frame(fragments[index])["points"])
        del self.pending[key]
        self.last_seq[key] = seq
        return {"type": parsed["type"] + "_COMPLETE", "node": parsed["node"], "seq": seq,
                "timestamp_us_low": parsed["timestamp_us_low"], "cfg_tag": parsed["cfg_tag"],
                "flags": parsed["flags"], "points": points}


def make_command(kind, node=1, seq=0, **args):
    bases = {"stop": 0, "time": 0x40, "keepalive": 0xA0, "arm": 0xC0,
             "position": 0x100, "mit": 0x120, "config": 0x600}
    base = bases[kind]
    execute = args.get("execute_us", 0)
    p = header(base, node, seq, execute & 0xFFFFFFFF)
    if kind == "stop":
        struct.pack_into("<HHI", p, 8, bounded(args.get("reason", 0), 16, "reason"), 0,
                         bounded(args.get("session", 0), 32, "session"))
    elif kind == "time":
        struct.pack_into("<Q", p, 8, bounded(args["t1_us"], 64, "t1_us"))
    elif kind == "keepalive":
        struct.pack_into("<II", p, 8, bounded(args["session"], 32, "session"),
                         bounded(args["counter"], 32, "counter"))
    elif kind == "arm":
        mode = 3 if args["mode"] == "position" else 5 if args["mode"] == "mit" else -1
        require(mode > 0, "invalid ARM mode")
        struct.pack_into("<IIBBHI", p, 8, bounded(args["boot_id"], 32, "boot_id"),
                         bounded(args["nonce"], 32, "nonce"), mode, 0, 5000,
                         bounded(args["cfg_revision"], 32, "cfg_revision"))
    elif kind in ("position", "mit"):
        bounded(execute, 64, "execute_us")
        deadline = bounded(args["deadline_us"], 64, "deadline_us")
        require(0 < deadline - execute < 0x80000000, "deadline must follow execute within half wrap")
        require(args["session"] != 0, "motion requires nonzero ARM session")
        struct.pack_into("<II", p, 8, bounded(args["session"], 32, "session"), deadline & 0xFFFFFFFF)
        values = (args["position"], 0, args["vmax"], args["accel"], args["decel"]) if kind == "position" else (
                  args["position"], args["velocity"], args["kp"], args["kd"], args["torque"])
        p[16:40] = motion_native(3 if kind == "position" else 5, values)
    elif kind == "config":
        op = 0 if args["operation"] == "read" else 1
        struct.pack_into("<HBBII", p, 8, bounded(args["key"], 16, "key"), op, 0,
                         bounded(args["cfg_revision"], 32, "cfg_revision"),
                         bounded(args.get("value", 0), 32, "value"))
    frame = Frame(base+node, bytes(p))
    decode_frame(frame)
    return frame


def json_lines(path):
    stream = sys.stdin if path == "-" else open(path, encoding="utf-8-sig")
    try:
        for number, line in enumerate(stream, 1):
            if line.strip():
                try:
                    yield Frame.from_dict(json.loads(line))
                except (ValueError, KeyError, TypeError) as exc:
                    raise ValueError(f"line {number}: {exc}") from exc
    finally:
        if stream is not sys.stdin:
            stream.close()


def print_json(obj):
    print(json.dumps(obj, ensure_ascii=False, allow_nan=False))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    decode = sub.add_parser("decode", help="decode JSONL and reassemble complete tactile groups")
    decode.add_argument("input", nargs="?", default="-")
    decode.add_argument("--complete-only", action="store_true", help="omit individual tactile fragments")
    clock = sub.add_parser("clock", help="estimate HPM minus host clock offset from one TIME_REQ/RSP exchange")
    for field in ("t1", "t2", "t3", "t4"):
        clock.add_argument("--"+field+"-us", type=integer, required=True)
    generate = sub.add_parser("command", help="write one command as JSON; does not transmit")
    gen = generate.add_subparsers(dest="kind", required=True)
    for kind in ("stop", "time", "keepalive", "arm", "position", "mit", "config"):
        p = gen.add_parser(kind)
        p.add_argument("--node", type=integer, default=1)
        p.add_argument("--seq", type=integer, default=0)
        if kind == "stop":
            p.add_argument("--reason", type=integer, default=0); p.add_argument("--session", type=integer, default=0)
        if kind == "time":
            p.add_argument("--t1-us", type=integer, required=True, help="host monotonic timestamp")
        if kind in ("keepalive", "position", "mit"):
            p.add_argument("--session", type=integer, required=True)
        if kind == "keepalive":
            p.add_argument("--counter", type=integer, required=True)
        if kind == "arm":
            p.add_argument("--boot-id", type=integer, required=True); p.add_argument("--nonce", type=integer, required=True)
            p.add_argument("--mode", choices=("position", "mit"), required=True)
        if kind in ("arm", "config"):
            p.add_argument("--cfg-revision", type=integer, required=True)
        if kind in ("position", "mit"):
            p.add_argument("--execute-us", type=integer, required=True, help="HPM time from ARM first tick + n*5000")
            p.add_argument("--deadline-us", type=integer, required=True, help="absolute HPM time; usually execute+4000")
            p.add_argument("--position", type=float, required=True)
        if kind == "position":
            for opt in ("vmax", "accel", "decel"):
                p.add_argument("--"+opt, type=float, required=True)
        if kind == "mit":
            for opt in ("velocity", "kp", "kd", "torque"):
                p.add_argument("--"+opt, type=float, required=True)
        if kind == "config":
            p.add_argument("--key", type=integer, required=True, help="1 IMU,2 force,3 tactile1,4 tactile2")
            p.add_argument("--operation", choices=("read", "write"), required=True)
            p.add_argument("--value", type=integer, default=0, help="rate in millihertz for WRITE")
    for operation in ("listen", "send"):
        p = sub.add_parser(operation, help="optional python-can; controller must be configured for 1M/5M FD")
        p.add_argument("--interface", required=True); p.add_argument("--channel", required=True)
        p.add_argument("--seconds", type=float, default=10.0)
        if operation == "send":
            p.add_argument("input", help="JSONL commands (generated explicitly); sends exactly once, no repeats")
    args = parser.parse_args()
    try:
        if args.command == "command":
            kw = vars(args).copy()
            del kw["command"]; kind = kw.pop("kind"); node = kw.pop("node"); seq = kw.pop("seq")
            print_json(make_command(kind, node, seq, **kw).to_dict())
        elif args.command == "clock":
            print_json(estimate_clock(args.t1_us, args.t2_us, args.t3_us, args.t4_us))
        elif args.command == "decode":
            assembler = TactileReassembler()
            for frame in json_lines(args.input):
                parsed = decode_frame(frame)
                if not args.complete_only or "fragment_index" not in parsed:
                    print_json(parsed)
                completed = assembler.push(frame)
                if completed:
                    print_json(completed)
        else:
            try:
                import can
            except ImportError as exc:
                raise ValueError("install python-can to use live CAN; offline commands need no dependencies") from exc
            # No live connection is opened by any other subcommand.
            with can.Bus(interface=args.interface, channel=args.channel, fd=True,
                         bitrate=1_000_000, data_bitrate=5_000_000) as bus:
                if args.command == "send":
                    frames = list(json_lines(args.input))
                    for frame in frames:
                        decode_frame(frame)
                        require((frame.id & ~31) in HOST_BASES, "send accepts only host request IDs")
                    for frame in frames:
                        bus.send(can.Message(arbitration_id=frame.id, data=frame.data, is_extended_id=False,
                                             is_fd=True, bitrate_switch=True), timeout=0.05)
                else:
                    require(args.seconds > 0, "seconds must be positive")
                    end = time.monotonic() + args.seconds
                    while time.monotonic() < end:
                        msg = bus.recv(timeout=min(0.1, max(0, end-time.monotonic())))
                        if msg is not None and not msg.is_error_frame and not msg.is_remote_frame:
                            print_json(Frame(msg.arbitration_id, bytes(msg.data), msg.is_extended_id, msg.is_fd,
                                             msg.bitrate_switch, time.monotonic_ns()//1000).to_dict())
        return 0
    except (ValueError, KeyError, TypeError, OSError, struct.error) as exc:
        parser.exit(2, f"error: {exc}\n")


if __name__ == "__main__":
    sys.exit(main())
