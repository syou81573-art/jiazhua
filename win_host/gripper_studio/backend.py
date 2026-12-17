"""Thread-owned CAN-FD transport and nonblocking protocol transactions.

TransportEngine is independent of the Qt event loop so its timing, request
correlation and motor streaming rules can be tested without hardware.
"""
from __future__ import annotations

from collections import Counter, deque
from dataclasses import dataclass
from datetime import datetime
import heapq
import itertools
import json
from pathlib import Path
import queue
import struct
import time
from typing import Callable

from PySide6.QtCore import QThread, Signal

from .protocol import wire


@dataclass
class Transaction:
    command: str
    arguments: dict
    frame: object
    response_base: int
    seq: int
    deadline: float
    hard_deadline: float
    retries: int = 0
    retry_allowed: bool = False
    action_id: int = 0


class _WireSink:
    def __init__(self, engine):
        self.engine = engine

    def write(self, value):
        self.engine._log_text("wire", value)


class TransportEngine:
    """All methods except submit() are called by the single transport thread."""

    RESPONSE_BASES = {
        "query_identity": 0x420, "query_caps": 0x460, "query_time": 0x4A0,
        "read_config": 0x620, "write_config": 0x620,
        "read_sn": 0x660, "write_sn": 0x660, "action": 0x6A0,
    }
    RATE_NAMES = {"HEARTBEAT", "MOTOR_STATE", "IMU", "FT", "TACT1", "TACT2"}
    RATE_KEYS = {"IMU": 1, "FT": 2, "TACT1": 3, "TACT2": 4, "MOTOR_STATE": 7}

    def __init__(self, emit: Callable, adapter_factory=None, clock=None):
        self.emit = emit
        self.adapter_factory = adapter_factory or wire.Adapter
        # On some Windows/Python 3.12 builds monotonic() has a 15.6 ms quantum.
        # perf_counter uses QPC: preserve sub-millisecond receive and stream timing.
        # All engine JSON timestamps and TIME_REQ t1 use this same clock; the
        # vendored adapter's text wire.log uses its own monotonic timestamp.
        self.clock = clock or time.perf_counter
        self.commands = queue.PriorityQueue(maxsize=512)
        self._serial_order = itertools.count()
        self.adapter = None
        self.connected = False
        self.node = 1
        self.seq = 0
        self.boot_id = 0
        self.revision = 0
        self.last_action_id = 0
        self.identity = {}
        self.caps = {}
        self.sn = {}
        self.config = {}
        self.config_results = {}
        self.latest = {}
        self.counts = Counter()
        self.errors = deque(maxlen=100)
        self.recent_frames = deque(maxlen=80)
        self.recent_events = deque(maxlen=100)
        self.reassembler = wire.Reassembler()
        self.rate_samples = {}
        self.pending = None
        self.waiting = deque()
        self.stream = None
        self._control_sent = False
        self._metadata_ready = False
        self._bootstrap_at = None
        self._rebooting = False
        self._reboot_deadline = None
        self._stop_sent_us = None
        self._stop_deadline = None
        self._disconnect_at = None
        self._firmware_token = None
        self._firmware_ready_sent = False
        self._firmware_close_failed = False
        self.shutdown_requested = False
        self.log_dir = ""
        self.log_error = ""
        self._logs = {}
        self._snapshot_at = 0.0
        self._flush_at = 0.0
        self._last_error_notice = {}
        self._last_heartbeat_at = self.clock()

    def submit(self, command, **kwargs):
        if self._firmware_token is not None and command not in (
                "prepare_firmware", "release_firmware", "stop", "disconnect", "shutdown"):
            return False
        priority = 0 if command in ("stop", "disconnect", "shutdown", "prepare_firmware", "release_firmware") else 10
        try:
            self.commands.put_nowait((priority, next(self._serial_order), command, kwargs))
            return True
        except queue.Full:
            # STOP must still be admitted when an overactive UI fills the queue.
            if priority == 0:
                with self.commands.mutex:
                    self.commands.queue.clear()
                    self.commands.queue.append((priority, next(self._serial_order), command, kwargs))
                    heapq.heapify(self.commands.queue)
                return True
            self._notice("error", "操作队列已满，请等待当前请求完成。")
            return False

    def _notice(self, level, text):
        self.emit("notice", level, text)

    def _error(self, message):
        message = str(message)
        self.errors.append(message)
        now = self.clock()
        if now - self._last_error_notice.get(message, -1000) >= 1:
            self._last_error_notice[message] = now
            if len(self._last_error_notice) > 64:
                self._last_error_notice.clear()
            self._notice("error", message)

    def _log_text(self, name, text):
        handle = self._logs.get(name)
        if handle is not None:
            try:
                handle.write(text)
            except (OSError, ValueError) as exc:
                self._logs.pop(name, None)
                self.log_error = f"日志写入失败（{name}）：{exc}"
                self._error(self.log_error)
                try:
                    handle.close()
                except OSError:
                    pass

    def _log_json(self, name, record):
        self._log_text(name, json.dumps(record, ensure_ascii=False, separators=(",", ":")) + "\n")

    def _open_logs(self, root):
        root = Path(root).expanduser()
        root.mkdir(parents=True, exist_ok=True)
        folder = root / datetime.now().strftime("session_%Y%m%d_%H%M%S_%f")
        folder.mkdir()
        self.log_dir = str(folder.resolve())
        self.log_error = ""
        for key, filename in (("wire", "wire.log"), ("frames", "frames.jsonl"),
                              ("decoded", "decoded.jsonl"), ("operations", "operations.jsonl")):
            self._logs[key] = (folder / filename).open("w", encoding="utf-8", buffering=65536)

    def _flush_logs(self):
        for key, handle in list(self._logs.items()):
            try:
                handle.flush()
            except (OSError, ValueError) as exc:
                self._logs.pop(key, None)
                self.log_error = f"日志刷新失败（{key}）：{exc}"
                self._error(self.log_error)
                try:
                    handle.close()
                except OSError:
                    pass

    def _close_logs(self):
        self._flush_logs()
        for handle in self._logs.values():
            try:
                handle.close()
            except OSError as exc:
                self._error(f"日志关闭失败：{exc}")
        self._logs.clear()

    def _next_seq(self):
        self.seq = (self.seq + 1) & 0xFFFF
        return self.seq

    def _reset_metadata(self, clear_boot=True):
        if clear_boot:
            self.boot_id = 0
        self.revision = 0
        self.last_action_id = 0
        self.identity = {}
        self.caps = {}
        self.sn = {}
        self.config = {}
        self.config_results = {}
        self.latest = {}
        self.rate_samples = {}
        self.reassembler = wire.Reassembler()
        self._metadata_ready = False

    def _connect(self, port, node=1, log_dir=None):
        if self.connected:
            raise ValueError("请先断开当前连接。")
        wire.require(1 <= int(node) <= 31, "节点号必须为 1..31")
        wire.require(bool(log_dir), "请选择日志工作目录")
        self.node = int(node)
        self.seq = 0
        self._reset_metadata()
        self.counts.clear()
        self.errors.clear()
        self.recent_frames.clear()
        self.recent_events.clear()
        self.waiting.clear()
        self.pending = None
        self.stream = None
        self._control_sent = False
        self._stop_sent_us = self._stop_deadline = None
        self._disconnect_at = None
        self._rebooting = False
        self._reboot_deadline = None
        self._last_heartbeat_at = self.clock()
        try:
            self._open_logs(log_dir)
            self.adapter = self.adapter_factory(port, _WireSink(self), self.on_line)
            # poll() must not impose the Adapter's CLI-oriented 10 ms read wait.
            if hasattr(self.adapter, "serial"):
                self.adapter.serial.timeout = 0
            self.adapter.configure()
            self.connected = True
            self._queue_bootstrap()
            self.emit("connection", True, f"{port} · 节点 {self.node} · CAN-FD 1M/5M")
            self._notice("success", f"已连接；日志：{self.log_dir}")
        except Exception:
            self._close_transport("连接失败")
            raise

    def _queue_bootstrap(self):
        self._bootstrap_at = None
        # Queries only: opening/switching a connection never writes or moves.
        for command in reversed(("query_identity", "query_caps", "read_sn")):
            self.waiting.appendleft((command, {}))

    def _queue_refresh(self, keys=(), *, caps=False):
        """Prioritize a finite set of reads; merge matching already queued reads."""
        keys = tuple(dict.fromkeys(int(key) for key in keys))
        self.waiting = deque((command, arguments) for command, arguments in self.waiting
                             if not (command == "query_caps" and caps) and not (
                                 command == "read_config" and int(arguments["key"]) in keys))
        refresh = [("query_caps", {})] if caps else []
        refresh.extend(("read_config", {"key": key}) for key in keys)
        self.waiting.extendleft(reversed(refresh))

    def _refresh_after_mutation(self, transaction):
        """Only successful writes/actions schedule reads, so reads cannot recurse."""
        command, arguments = transaction.command, transaction.arguments
        if command == "write_config":
            key = int(arguments["key"])
            related = (6, 7) if key == 8 else ((8,) if key in (6, 7) else ())
            for related_key in related:
                self.config.pop(related_key, None)
                for name, rate_key in self.RATE_KEYS.items():
                    if rate_key == related_key:
                        self.rate_samples.pop(name, None)
            self._queue_refresh((*related, 0x30, *((0x31,) if arguments.get("save") else ())))
        elif command == "write_sn":
            self._queue_refresh((0x30,))
        elif command == "action":
            action = int(arguments["action"])
            if action == 1:
                self.caps = {}
                self.config.pop(0x20, None)
                self._queue_refresh((0x20, 0x30, 0x31), caps=True)
            elif action == 5:
                self.caps = {}
                for key in wire.WRITABLE_KEYS:
                    self.config.pop(key, None)
                self.rate_samples.clear()
                self._queue_refresh((*wire.WRITABLE_KEYS, 0x30, 0x31), caps=True)
            elif action == 4:
                self._queue_refresh((0x30, 0x31))

    def _cancel_requests(self, reason):
        if self.pending:
            self._failure_response(self.pending.command, self.pending.arguments,
                                   "CANCELLED", reason, self.pending.seq)
        self.pending = None
        if self.waiting:
            self._notice("warning", f"{reason}，已取消 {len(self.waiting)} 个排队请求。")
        self.waiting.clear()

    def _failure_response(self, command, arguments, status_name, message, seq=None):
        out = dict(request_command=command, status=-1, status_name=status_name,
                   message=message, received_us=int(self.clock()*1e6))
        if seq is not None:
            out["seq"] = seq
        if command == "read_config":
            try:
                key = int(arguments["key"])
            except (KeyError, TypeError, ValueError):
                pass
            else:
                out.update(key=key, operation=0)
                self.config_results[key] = out
        self.emit("response", out)
        self._log_json("operations", dict(response=out))
        return out

    def _report_period_us(self, name):
        if name == "HEARTBEAT":
            return 100_000
        key = self.RATE_KEYS.get(name)
        fallback = 83300 if name in ("TACT1", "TACT2") else 200000
        millihertz = self.config.get(key, {}).get("value0", fallback)
        try:
            return 1e9 / float(millihertz) if float(millihertz) > 0 else 1_000_000
        except (TypeError, ValueError):
            return 1e9 / fallback

    def _clear_queued_controls(self):
        with self.commands.mutex:
            self.commands.queue[:] = [item for item in self.commands.queue
                                      if item[2] not in ("position", "mit")]
            heapq.heapify(self.commands.queue)

    def _cancel_stream(self):
        self.stream = None
        self._clear_queued_controls()

    def _close_transport(self, reason):
        self._cancel_stream()
        self._cancel_requests(reason)
        adapter, self.adapter = self.adapter, None
        self.connected = False
        self._disconnect_at = None
        self._stop_sent_us = self._stop_deadline = None
        self._bootstrap_at = None
        self._rebooting = False
        self._metadata_ready = False
        self.latest = {}
        self.rate_samples = {}
        if adapter:
            try:
                adapter.close()
            except Exception as exc:
                if self._firmware_token is not None:
                    self._firmware_close_failed = True
                self._error(f"串口关闭：{exc}")
        self._close_logs()
        self.emit("connection", False, reason)
        self._firmware_ready()

    def _firmware_ready(self):
        if (self._firmware_token is not None and not self._firmware_ready_sent
                and not self._firmware_close_failed and not self.connected and self.adapter is None):
            self._firmware_ready_sent = True
            self.emit("firmware_ready", self._firmware_token)

    def _prepare_firmware(self, token):
        wire.require(isinstance(token, str) and 0 < len(token) <= 128, "烧录操作标识无效")
        wire.require(self._firmware_token in (None, token), "已有烧录操作正在进行")
        if self._firmware_token == token:
            return
        self._firmware_token = token
        self._firmware_ready_sent = False
        self._firmware_close_failed = False
        # Discard requests accepted before the exclusive handoff, including connect.
        with self.commands.mutex:
            self.commands.queue[:] = [item for item in self.commands.queue
                                      if item[2] == "shutdown" or
                                      (item[2] == "release_firmware" and item[3].get("token") == token)]
            heapq.heapify(self.commands.queue)
        self._cancel_stream()
        self._cancel_requests("准备固件操作")
        if self.connected:
            self._send_stop()
            self._disconnect_at = self.clock() + 1.2
        else:
            self._close_transport("固件操作：CAN 已断开")

    def _release_firmware(self, token):
        if self._firmware_token != token:
            return
        self._firmware_token = None
        self._firmware_ready_sent = False
        self._firmware_close_failed = False

    def _send(self, frame):
        if not self.adapter:
            raise RuntimeError("串口尚未连接")
        self.adapter.send_frame(frame)
        self.counts["transmitted"] += 1
        self._log_json("frames", dict(direction="TX", id=frame.id,
                                      data=frame.data.hex(), received_us=int(self.clock() * 1e6)))
        self.recent_frames.append(dict(direction="TX", id=frame.id, raw=frame.data.hex(),
                                       length=len(frame.data), time=int(self.clock()*1e6),
                                       name=wire.NAMES.get(frame.id & ~31, "")))

    def _send_stop(self, broadcast=False, reason=0):
        self._cancel_stream()
        wire.require(0 <= int(reason) <= 65535, "停止原因必须为 uint16")
        self._send(wire.stop_request(0 if broadcast else self.node, self._next_seq(), int(reason)))
        self._control_sent = False
        self._stop_sent_us = int(self.clock() * 1e6)
        self._stop_deadline = self.clock() + 2
        self._notice("info", "STOP 已发送，等待心跳确认停止。")

    def _disconnect(self, shutting_down=False):
        if shutting_down:
            self.shutdown_requested = True
        self._clear_queued_controls()
        if self.connected and (self.stream or self._control_sent):
            self._send_stop()
            self._disconnect_at = self.clock() + 1.2
            self._cancel_requests("正在断开连接")
        else:
            self._close_transport("已断开")

    def _switch_node(self, node):
        wire.require(1 <= int(node) <= 31, "节点号必须为 1..31")
        if self.stream or self._control_sent:
            self._send_stop()
        self._cancel_stream()
        self._cancel_requests("已切换节点")
        self.node = int(node)
        self._reset_metadata()
        self._stop_sent_us = self._stop_deadline = None
        self._queue_bootstrap()
        self._notice("info", f"切换到节点 {self.node}，正在重新读取身份。")

    def _control_frame(self, kind, arguments):
        values = dict(arguments)
        values.pop("continuous", None)
        values.pop("rate_hz", None)
        function = wire.position_request if kind == "position" else wire.mit_request
        return function(node=self.node, seq=self._next_seq(), **values)

    def _control(self, command, arguments):
        wire.require(not self._rebooting, "设备正在重启，请等待身份刷新")
        rate = float(arguments.get("rate_hz", 100))
        wire.require(10 <= rate <= 200, "连续指令频率必须在 10..200 Hz")
        frame = self._control_frame(command, arguments)
        self._send(frame)
        self._control_sent = True
        continuous = bool(arguments.get("continuous", False))
        self.stream = dict(kind=command, arguments=dict(arguments), period=1/rate,
                           next=self.clock()+1/rate) if continuous else None
        self.emit("response", dict(request_command=command, status=0, status_name="SENT",
                                   seq=self.seq, continuous=continuous,
                                   message="已发送；执行情况请查看电机反馈与事件。"))

    def _handle_command(self, command, arguments):
        self._log_json("operations", dict(command=command, arguments=arguments,
                                          time_us=int(self.clock()*1e6)))
        if command == "prepare_firmware":
            self._prepare_firmware(**arguments)
            return
        if command == "release_firmware":
            self._release_firmware(**arguments)
            return
        if command in ("disconnect", "shutdown"):
            self._disconnect(command == "shutdown")
            return
        wire.require(self._firmware_token is None or command == "stop", "正在进行固件操作，CAN 已暂停")
        if command == "connect":
            self._connect(**arguments)
            return
        wire.require(self.connected, "请先连接串口")
        if command == "stop":
            self._send_stop(**arguments)
            return
        wire.require(self._disconnect_at is None, "正在断开连接")
        if command == "switch_node":
            self._switch_node(**arguments)
        elif command in ("position", "mit"):
            self._control(command, arguments)
        elif command == "read_all":
            keys = list(dict.fromkeys(int(key) for key in arguments["keys"]))
            wire.require(len(keys) <= 512 and len(self.waiting)+len(keys) <= 512,
                         "待读取项目过多，请等待当前批次完成")
            wire.require(all(0 <= key <= 65535 for key in keys), "配置键必须为 uint16")
            self.waiting.extend(("read_config", {"key": key}) for key in keys)
        elif command in self.RESPONSE_BASES:
            wire.require(len(self.waiting) < 512, "请求队列已满")
            if command == "action" and int(arguments["action"]) == 6:
                if self.stream or self._control_sent:
                    self._send_stop()
                self._cancel_stream()
            self.waiting.append((command, arguments))
        else:
            raise ValueError(f"未知操作：{command}")

    def _start_request(self, command, arguments):
        seq = self._next_seq()
        aid = 0
        retry = command in ("query_identity", "query_caps", "query_time", "read_config", "read_sn")
        if command.startswith("query_"):
            base = {"query_identity": 0x400, "query_caps": 0x440, "query_time": 0x480}[command]
            frame = wire.query_request(base, self.node, seq, t1=int(self.clock()*1e6))
        elif command == "read_config":
            frame = wire.config_request(int(arguments["key"]), self.node, seq)
        elif command == "write_config":
            wire.require(self._metadata_ready, "尚未收到设备身份；请先查询身份")
            save = bool(arguments.get("save", False))
            if save:
                aid = self.last_action_id + 1
            frame = wire.config_request(int(arguments["key"]), self.node, seq,
                                        2 if save else 1, self.revision,
                                        arguments["value0"], arguments.get("value1", 0),
                                        self.boot_id, aid)
            retry = save
        elif command == "read_sn":
            frame = wire.sn_request(self.node, seq)
        elif command == "write_sn":
            wire.require(self._metadata_ready, "尚未收到设备身份；请先查询身份")
            frame = wire.sn_request(self.node, seq, arguments["serial_number"], self.revision)
        else:
            wire.require(self._metadata_ready, "尚未收到设备身份；请先查询身份")
            if int(arguments["action"]) == 6:
                # A reboot can have waited behind another management request.
                # Cancel any target explicitly started during that wait as well.
                if self.stream or self._control_sent:
                    self._send_stop()
                self._cancel_stream()
            aid = self.last_action_id + 1
            wire.require(aid <= 0xFFFFFFFF, "动作编号已耗尽，请重启设备")
            frame = wire.action_request(int(arguments["action"]), self.boot_id, aid,
                                        self.revision, self.node, seq)
            retry = True
        if aid:
            self.last_action_id = aid  # Never reuse an uncertain or rejected transaction ID.
        now = self.clock()
        timeout = 5 if aid else 2
        self.pending = Transaction(command, dict(arguments), frame, self.RESPONSE_BASES[command],
                                   seq, now+timeout, now+15, retry_allowed=retry, action_id=aid)
        self._send(frame)

    def _matches(self, out):
        p = self.pending
        if not p or out["base"] != p.response_base or out["seq"] != p.seq:
            return False
        if p.response_base == 0x620:
            return out["key"] == int(p.arguments["key"]) and out["operation"] == (
                (2 if p.arguments.get("save") else 1) if p.command == "write_config" else 0)
        if p.response_base == 0x660:
            return out["operation"] == (1 if p.command == "write_sn" else 0)
        if p.response_base == 0x6A0:
            return (out["action"] == int(p.arguments["action"]) and
                    out["action_id"] == p.action_id and out["boot_id"] == self.boot_id)
        if p.response_base == 0x4A0:
            return out["t1"] == struct.unpack_from("<Q", p.frame.data, 8)[0]
        return True

    def _handle_boot(self, out):
        if out["base"] not in (0x160, 0x420):
            return
        boot = out["boot_id"]
        changed = bool(self.boot_id and boot != self.boot_id)
        if changed:
            keep_identity = self.pending if out["base"] == 0x420 and self._matches(out) else None
            if keep_identity:
                self.pending = None
            self._cancel_stream()
            self._cancel_requests("设备 boot_id 已变化")
            self._reset_metadata()
            self.pending = keep_identity
            self._control_sent = False
            self._stop_sent_us = self._stop_deadline = None
            self._notice("warning", "检测到设备重新启动；旧请求和运动目标已取消。")
            if not keep_identity:
                self._queue_bootstrap()
            else:
                self.waiting.extend((("query_caps", {}), ("read_sn", {})))
        self.boot_id = boot
        if changed:
            self._rebooting = False
            self._reboot_deadline = None
            self._bootstrap_at = None

    def _finish_response(self, out):
        p = self.pending
        if not p:
            return
        out = dict(out, request_command=p.command)
        if out.get("status") == 12:
            p.deadline = min(self.clock()+5, p.hard_deadline)
            self.emit("response", out)
            return
        self.pending = None
        status = out.get("status", 0)
        if "cfg_revision" in out:
            self.revision = out["cfg_revision"]
        if out["base"] == 0x420:
            self.identity = out
            self.last_action_id = max(self.last_action_id, out["last_action_id"])
            self._metadata_ready = True
        elif out["base"] == 0x460 and not status:
            self.caps = out
        elif out["base"] == 0x660 and not status:
            self.sn = out
        elif out["base"] == 0x620 and not status:
            previous = self.config.get(out["key"])
            if previous is not None and previous.get("value0") != out["value0"]:
                for name, key in self.RATE_KEYS.items():
                    if key == out["key"]:
                        self.rate_samples.pop(name, None)
            self.config[out["key"]] = out
            if out["key"] == 0x31:
                self.last_action_id = max(self.last_action_id, int(out["value0"]))
        elif out["base"] == 0x4A0:
            t4 = out["received_us"]
            out.update(t4=t4, round_trip_us=(t4-out["t1"])-(out["t3"]-out["t2"]),
                       offset_us=((out["t2"]-out["t1"])+(out["t3"]-t4))/2,
                       time_note="软件收发时刻估算；未修改设备时钟。")
            self.latest["TIME"] = out
        if p.command == "read_config":
            self.config_results[out["key"]] = out
        self.emit("response", out)
        self._log_json("operations", dict(response=out))
        if status:
            self._notice("error", f"{p.command}：{out.get('status_name', status)}（{status}）")
        if p.command == "action" and p.arguments["action"] == 6 and not status:
            target = int(out["result0"])
            if not 1 <= target <= 31:
                self._error("重启响应给出了无效的新节点号。")
                return
            self._cancel_stream()
            self._cancel_requests("设备正在重启")
            self.node = target
            self._reset_metadata(clear_boot=False)
            self._rebooting = True
            self._reboot_deadline = self.clock()+8
            self._bootstrap_at = self.clock()+max(0.15, out["result1"]/1000+0.05)
            self._notice("info", f"重启已受理，等待节点 {target} 的新启动。")
        elif not status:
            self._refresh_after_mutation(p)

    def on_line(self, line):
        if (line.startswith("E") and line != "E00000000") or "\x07" in line or (
                line.startswith("#") and line != "#"):
            self.counts["adapter_errors"] += 1
            self._error(f"适配器报告：{line!r}")
        try:
            frame = wire.Frame.parse_slcan(line, received_us=int(self.clock()*1e6))
            if frame is None:
                return
            self.counts["frames"] += 1
            self._log_json("frames", dict(direction="RX", id=frame.id, data=frame.data.hex(),
                                          received_us=frame.received_us))
            self.recent_frames.append(dict(direction="RX", id=frame.id, raw=frame.data.hex(),
                                           length=len(frame.data), time=frame.received_us,
                                           name=wire.NAMES.get(frame.id & ~31, "")))
            if frame.id & 31 != self.node:
                return
            decoded = wire.decode(frame)
            self._handle_boot(decoded)
            out = self.reassembler.feed(decoded)
            if out is None:
                return
            name = out["name"]
            self.latest[name] = out
            self.counts[name] += 1
            self._log_json("decoded", out)
            if name in self.RATE_NAMES:
                stamps = self.rate_samples.setdefault(name, deque(maxlen=4096))
                stamps.append(out["received_us"])
                window_us = max(2_000_000, 3*self._report_period_us(name))
                while len(stamps)>1 and stamps[-1]-stamps[0]>window_us:
                    stamps.popleft()
                if out.get("flags", 0)&1:
                    self.counts[name+"_valid"] += 1
                if out.get("flags", 0)&2:
                    self.counts[name+"_stale"] += 1
            if name == "EVENT":
                self.recent_events.append(out)
                self.emit("frame", out)
            if name == "HEARTBEAT":
                self._last_heartbeat_at = self.clock()
            if self._matches(out):
                self._finish_response(out)
            if (name == "HEARTBEAT" and self._stop_sent_us is not None and
                    out["received_us"] >= self._stop_sent_us and out["stop_confirmed"] and
                    not out["control_allowed"]):
                self._stop_sent_us = self._stop_deadline = None
                self.emit("response", dict(request_command="stop", status=0,
                                           status_name="OK", confirmed=True, heartbeat=out))
                if self._disconnect_at is not None:
                    self._disconnect_at = self.clock()
        except (ValueError, UnicodeError, struct.error) as exc:
            self.counts["parse_errors"] += 1
            self._error(f"解析失败：{exc}")

    def snapshot_data(self):
        now_us = int(self.clock()*1e6)
        rates = {}
        for name, samples in self.rate_samples.items():
            stale_us = max(1_000_000, 3*self._report_period_us(name))
            if len(samples)>1 and samples[-1]>samples[0] and now_us-samples[-1] < stale_us:
                rates[name] = (len(samples)-1)*1e6/(samples[-1]-samples[0])
            else:
                rates[name] = 0.0
        return dict(connected=self.connected, node=self.node, boot_id=self.boot_id,
                    revision=self.revision, last_action_id=self.last_action_id,
                    latest=dict(self.latest), rates=rates, counts=dict(self.counts),
                    config=dict(self.config), config_results=dict(self.config_results),
                    identity=dict(self.identity), caps=dict(self.caps),
                    sn=dict(self.sn), streaming=bool(self.stream),
                    stream_kind=self.stream["kind"] if self.stream else "",
                    log_dir=self.log_dir, log_error=self.log_error,
                    error=self.errors[-1] if self.errors else "", errors=list(self.errors),
                    tactile_drops=self.reassembler.dropped,
                    pending=self.pending.command if self.pending else "",
                    queued=len(self.waiting), rebooting=self._rebooting,
                    metadata_ready=self._metadata_ready, now_us=now_us,
                    recent_frames=list(self.recent_frames), recent_events=list(self.recent_events))

    def step(self):
        """One short iteration. No request or receive wait blocks another channel."""
        for _ in range(64):
            try:
                _, _, command, arguments = self.commands.get_nowait()
            except queue.Empty:
                break
            try:
                self._handle_command(command, arguments)
            except (ValueError, TypeError, KeyError, struct.error) as exc:
                self._error(str(exc))
                self._failure_response(command, arguments, "INVALID", str(exc))
            except Exception as exc:
                self._error(f"通信操作失败：{exc}")
                self._close_transport("通信已断开")
        now = self.clock()
        if self.connected:
            try:
                self.adapter.poll()
                if self._disconnect_at is not None and now >= self._disconnect_at:
                    if self._stop_sent_us is not None:
                        self._notice("warning", "断开前未收到停止确认；STOP 已发送。")
                    self._close_transport("已断开")
                if self.connected:
                    self._service_timers(now)
            except Exception as exc:
                self._error(f"串口通信中断：{exc}；连续指令已取消。")
                self._close_transport("通信已断开")
        if now >= self._flush_at:
            self._flush_logs()
            self._flush_at = now+1
        if now >= self._snapshot_at:
            self.emit("snapshot", self.snapshot_data())
            self._snapshot_at = now+0.1

    def _service_timers(self, now):
        if self.stream and now-self._last_heartbeat_at > 1:
            self._send_stop()
            self._error("超过 1 秒未收到心跳，连续目标已取消并发送 STOP；恢复通信后需手动重新发送。")
        if self._stop_deadline is not None and now >= self._stop_deadline:
            self._stop_deadline = self._stop_sent_us = None
            self._notice("warning", "STOP 已发送，但 2 秒内未观察到心跳停机确认。")
        if self._bootstrap_at is not None and now >= self._bootstrap_at:
            self._queue_bootstrap()
        if self._reboot_deadline is not None and now >= self._reboot_deadline:
            self._reboot_deadline = None
            self._rebooting = False
            self._error("未在 8 秒内观察到新的 boot_id，请检查节点号或重新连接。")
        if self.pending and now >= self.pending.deadline:
            p = self.pending
            if p.retry_allowed and p.retries == 0 and now < p.hard_deadline:
                p.retries += 1
                p.deadline = min(now+5, p.hard_deadline)
                self._send(p.frame)  # Byte-for-byte retry, including seq and action_id.
            else:
                self.pending = None
                self._error(f"{p.command} 请求超时；seq={p.seq}，设备执行结果未知。")
                self._failure_response(p.command, p.arguments, "TIMEOUT",
                                       "未收到最终响应，执行结果未知", p.seq)
                if p.action_id or p.command in ("write_config", "write_sn"):
                    self._metadata_ready = False
                    self.waiting.appendleft(("query_identity", {}))
        if self.pending is None and self.waiting and self._disconnect_at is None:
            command, arguments = self.waiting.popleft()
            try:
                self._start_request(command, arguments)
            except (ValueError, TypeError, KeyError, struct.error) as exc:
                self.pending = None
                self._error(f"{command}：{exc}")
                self._failure_response(command, arguments, "INVALID", str(exc), self.seq)
        if self.stream and now >= self.stream["next"]:
            self._send(self._control_frame(self.stream["kind"], self.stream["arguments"]))
            self._control_sent = True
            # Skip overdue slots; never burst stale targets after a scheduling pause.
            self.stream["next"] = now+self.stream["period"]


class Backend(QThread):
    snapshot = Signal(dict)
    response = Signal(dict)
    notice = Signal(str, str)
    connection = Signal(bool, str)
    frame = Signal(dict)
    firmware_ready = Signal(str)

    def __init__(self, parent=None, *, adapter_factory=None, clock=None):
        super().__init__(parent)
        self.engine = TransportEngine(self._emit, adapter_factory=adapter_factory, clock=clock)
        self.setObjectName("Gripper CAN-FD transport")

    def _emit(self, kind, *values):
        getattr(self, kind).emit(*values)

    def submit(self, command: str, **kwargs):
        return self.engine.submit(command, **kwargs)

    def run(self):
        try:
            while not (self.engine.shutdown_requested and not self.engine.connected):
                self.engine.step()
                self.msleep(1)
        finally:
            if self.engine.connected:
                self.engine._close_transport("后台线程结束")

    def shutdown(self, timeout_ms=3000):
        """Ask the owner thread to STOP an active stream, close, then terminate."""
        if not self.isRunning():
            return True
        self.submit("shutdown")
        return self.wait(timeout_ms)
