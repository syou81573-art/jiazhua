"""Configuration, device maintenance and diagnostic pages for protocol 0x2B.

Pages emit commands; the communication worker owns all hardware access.
"""
from __future__ import annotations

import csv
import datetime as dt
import json
import math
import re
import struct
from decimal import Decimal, InvalidOperation

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QAbstractItemView, QCheckBox, QComboBox, QFileDialog, QFrame,
    QGridLayout, QHBoxLayout, QHeaderView, QLabel, QLineEdit, QPushButton,
    QScrollArea, QSizePolicy, QTableWidget, QTableWidgetItem, QTabWidget,
    QVBoxLayout, QWidget,
)

from .catalog import ACTIONS, CONFIG_FIELDS, DIAGNOSTICS, status_name, startup_text


def _button(text, callback, kind="secondary"):
    button = QPushButton(text)
    button.setProperty("kind", kind)
    button.setMinimumHeight(36)
    button.clicked.connect(callback)
    return button


def _label(text="", muted=False):
    label = QLabel(text)
    label.setWordWrap(True)
    label.setStyleSheet("font-size: 13px; color: #64748b;" if muted else "font-size: 13px;")
    return label


def _heading(title, subtitle):
    box = QVBoxLayout()
    heading = QLabel(title)
    heading.setStyleSheet("font-size: 24px; font-weight: 700; color: #142d50;")
    box.addWidget(heading)
    box.addWidget(_label(subtitle, True))
    box.setSpacing(6)
    return box


def _card(title=None):
    frame = QFrame()
    frame.setObjectName("Card")
    layout = QVBoxLayout(frame)
    layout.setContentsMargins(20, 18, 20, 18)
    layout.setSpacing(16)
    if title:
        label = _label(title)
        label.setStyleSheet("font-size: 16px; font-weight: 600; color: #142d50;")
        layout.addWidget(label)
    return frame, layout


def _scroll_page(page, title, subtitle):
    outer = QVBoxLayout(page)
    outer.setContentsMargins(24, 24, 24, 24)
    outer.setSpacing(16)
    outer.addLayout(_heading(title, subtitle))
    scroll = QScrollArea()
    scroll.setWidgetResizable(True)
    scroll.setFrameShape(QFrame.Shape.NoFrame)
    scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
    content = QWidget()
    content.setObjectName("PageBody")
    layout = QVBoxLayout(content)
    layout.setContentsMargins(0, 0, 6, 0)
    layout.setSpacing(16)
    scroll.setWidget(content)
    outer.addWidget(scroll)
    return layout


def _config(snapshot, key):
    values = snapshot.get("config", {})
    return values.get(key, values.get(str(key), {})) or {}


def _read_result(snapshot, key):
    values = snapshot.get("config_results", {})
    result = values.get(key, values.get(str(key), {}))
    if result:
        return result
    cached = _config(snapshot, key)
    return cached if cached.get("operation", 0) == 0 else {}


def _result_status(value):
    status = value.get("status", -1)
    if status == -1:
        local = {"TIMEOUT": "读取超时", "INVALID": "请求无效", "CANCELLED": "读取取消"}
        return local.get(value.get("status_name"), value.get("message") or value.get("status_name") or "读取失败")
    return status_name(status)


def _success(value):
    return isinstance(value, dict) and value.get("status", 0) == 0 and "value0" in value


def _signature(value):
    return json.dumps(value or {}, sort_keys=True, ensure_ascii=False, default=str)


def _number(value):
    if isinstance(value, float):
        return f"{value:.9g}"
    return str(value)


def _current(field, value, *, frequency_hz=True):
    if not _success(value):
        return "—" if not value else _result_status(value)
    v0, v1 = value["value0"], value.get("value1", 0)
    if field["key"] == 5:
        names = [name for i, name in enumerate(("IMU", "六维力", "手指 1", "手指 2")) if int(v0) & (1 << i)]
        return " / ".join(names) if names else "全部关闭"
    if field["key"] == 0x21:
        return "开启" if v0 else "关闭"
    if field["unit"] == "mHz" and frequency_hz:
        values = [_number(v0 / 1000)]
        if field["value_type"] == 3:
            values.append(_number(v1 / 1000))
        return " / ".join(values) + " Hz"
    values = [_number(v0)]
    if field["value_type"] in (2, 3):
        values.append(_number(v1))
    suffix = "" if field["unit"] in ("开关", "位掩码", "节点", "编号", "次", "条", "组", "帧", "位字段") else " " + field["unit"]
    return " / ".join(values) + suffix


def _capability(snapshot, name, key, index=0):
    caps = snapshot.get("caps") or {}
    if caps.get("status", 0) == 0 and name in caps:
        return caps[name]
    value = _config(snapshot, key)
    if _success(value):
        return value.get(f"value{index}")
    return None


def validate_config_values(field, values, snapshot):
    """Return wire values from UI strings; raise a concise, actionable ValueError."""
    key = field["key"]
    count = 2 if field["value_type"] in (2, 3) else 1
    result = []
    for index in range(count):
        text = str(values[index]).strip()
        if not text:
            raise ValueError("请先读取当前配置，或填写编辑值。")
        try:
            if field["unit"] == "mHz":
                decimal = Decimal(text) * 1000
                if not decimal.is_finite() or decimal != decimal.to_integral_value():
                    raise ValueError("频率须为有限数，最多 3 位小数（精度 0.001 Hz）。")
                value = int(decimal)
            elif field["value_type"] in (0, 3):
                if not re.fullmatch(r"[+]?[0-9]+", text):
                    raise ValueError("此项需要非负整数。")
                value = int(text)
            else:
                value = float(text)
                if not math.isfinite(value):
                    raise ValueError("物理量必须为有限数。")
                value = struct.unpack("<f", struct.pack("<f", value))[0]
        except (InvalidOperation, OverflowError):
            raise ValueError("请输入有效数值。") from None
        except ValueError as exc:
            if str(exc).startswith("could not convert"):
                raise ValueError("请输入有效数值。") from None
            raise
        low, high = field.get(f"min{index}"), field.get(f"max{index}")
        if low is not None and value < low or high is not None and value > high:
            scale = 1000 if field["unit"] == "mHz" else 1
            low_text = "不限" if low is None else _number(low / scale)
            high_text = "不限" if high is None else _number(high / scale)
            raise ValueError(f"数值须在 {low_text}～{high_text} {'Hz' if scale == 1000 else field['unit']} 内。")
        result.append(value)
    if count == 1:
        result.append(0)
    if key in (6, 7, 8):
        control_max = _capability(snapshot, "max_control_mHz", 0x41)
        feedback_max = _capability(snapshot, "max_feedback_mHz", 0x46)
        if (key in (6, 8) and control_max is None) or (key in (7, 8) and feedback_max is None):
            raise ValueError("请先读取设备能力，确认电机频率上限。")
        control = result[0] if key != 7 else _config(snapshot, 6).get("value0")
        feedback = result[1] if key == 8 else result[0] if key == 7 else _config(snapshot, 7).get("value0")
        if control is None or feedback is None:
            raise ValueError("请先读取控制/反馈频率，或使用双值原子修改。")
        if feedback > control:
            raise ValueError("反馈频率不得高于控制频率；两者调整请用双值原子修改。")
        if key in (6, 8) and control > control_max:
            raise ValueError(f"控制频率不得超过设备能力 {control_max / 1000:g} Hz。")
        if key in (7, 8) and feedback > feedback_max:
            raise ValueError(f"反馈频率不得超过设备能力 {feedback_max / 1000:g} Hz。")
    if key == 0x20:
        low = _capability(snapshot, "position_min", 0x42, 0)
        high = _capability(snapshot, "position_max", 0x42, 1)
        if low is None or high is None:
            raise ValueError("请先读取设备能力，确认当前逻辑位置范围。")
        if result[0] >= result[1]:
            raise ValueError("软限位下限必须小于上限。")
        if result[0] < low or result[1] > high:
            raise ValueError(f"软限位须在当前逻辑行程 [{low:g}, {high:g}] rad 内。")
    if key == 0x22:
        maximum = _capability(snapshot, "velocity_max", 0x43)
        if maximum is None:
            raise ValueError("请先读取设备能力，确认最大速度。")
        if result[0] <= 0 or result[0] > maximum:
            raise ValueError(f"最大速度须大于 0 且不超过 {maximum:g} rad/s。")
    return tuple(result)


class _ConfigRow(QFrame):
    read_requested = Signal(int)
    write_requested = Signal(int, bool)

    def __init__(self, field):
        super().__init__()
        self.field = field
        self.editors = []
        self.checks = []
        self.has_loaded = False
        self.dirty = False
        self.error_kind = None
        self.setObjectName("ConfigRow")
        layout = QGridLayout(self)
        layout.setContentsMargins(0, 8, 0, 12)
        layout.setHorizontalSpacing(16)
        layout.setVerticalSpacing(8)
        title = _label(field["name"])
        title.setStyleSheet("font-size: 14px; font-weight: 600; color: #142d50;")
        title.setToolTip(field["help"])
        layout.addWidget(title, 0, 0)
        layout.addWidget(_label(f"0x{field['key']:04X}", True), 1, 0)
        self.current = _label("—", True)
        self.current.setToolTip("设备当前值；不受正在编辑的值影响")
        layout.addWidget(self.current, 0, 1, 2, 1)
        editors = QWidget()
        edit_layout = QGridLayout(editors) if field["key"] == 5 else QHBoxLayout(editors)
        edit_layout.setContentsMargins(0, 0, 0, 0)
        edit_layout.setSpacing(8)
        if field["key"] == 5:
            for index, name in enumerate(("IMU", "六维力", "手指 1", "手指 2")):
                check = QCheckBox(name)
                check.toggled.connect(self._edited)
                self.checks.append(check)
                edit_layout.addWidget(check, index // 2, index % 2)
        elif field["key"] == 0x21:
            self.toggle = QComboBox()
            self.toggle.addItems(["关闭", "开启"])
            self.toggle.setMinimumHeight(36)
            self.toggle.currentIndexChanged.connect(self._edited)
            edit_layout.addWidget(self.toggle)
        else:
            count = 2 if field["value_type"] in (2, 3) else 1
            for index in range(count):
                editor = QLineEdit()
                editor.setMinimumHeight(36)
                editor.setMinimumWidth(66)
                editor.setMaximumWidth(200)
                editor.setAlignment(Qt.AlignmentFlag.AlignRight)
                editor.setAccessibleName(field["name"] + (" value0" if index == 0 else " value1"))
                placeholder = ("控制 Hz", "反馈 Hz") if field["key"] == 8 else ("下限 rad", "上限 rad")
                editor.setPlaceholderText(placeholder[index] if count == 2 else "Hz" if field["unit"] == "mHz" else field["unit"])
                editor.textEdited.connect(self._edited)
                self.editors.append(editor)
                edit_layout.addWidget(editor)
            if count == 1:
                edit_layout.addWidget(_label("Hz" if field["unit"] == "mHz" else field["unit"], True))
        layout.addWidget(editors, 0, 2, 2, 1)
        actions = QHBoxLayout()
        actions.setSpacing(8)
        key = field["key"]
        self.read_button = _button("读取", lambda: self.read_requested.emit(key))
        self.write_button = _button("写入 RAM", lambda: self.write_requested.emit(key, False))
        self.save_button = _button("写入并保存", lambda: self.write_requested.emit(key, True), "primary")
        actions.addWidget(self.read_button)
        actions.addWidget(self.write_button)
        actions.addWidget(self.save_button)
        layout.addLayout(actions, 2, 1, 1, 2)
        self.error = _label("")
        self.error.setStyleSheet("color: #b42318; font-size: 12px;")
        self.error.hide()
        layout.addWidget(self.error, 3, 0, 1, 3)
        layout.setColumnStretch(0, 4)
        layout.setColumnStretch(1, 3)
        layout.setColumnStretch(2, 5)

    def _edited(self, *_):
        self.dirty = True
        self.error.hide()

    def set_error(self, message, kind="input"):
        self.error_kind = kind if message else None
        self.error.setText(message)
        self.error.setVisible(bool(message))

    def load(self, value):
        if not _success(value):
            return
        key = self.field["key"]
        if key == 5:
            for bit, check in enumerate(self.checks):
                check.setChecked(bool(int(value["value0"]) & (1 << bit)))
        elif key == 0x21:
            self.toggle.setCurrentIndex(int(value["value0"]))
        else:
            for index, editor in enumerate(self.editors):
                raw = value[f"value{index}"]
                editor.setText(_number(raw / 1000 if self.field["unit"] == "mHz" else raw))
        self.has_loaded = True
        self.dirty = False
        self.set_error("")

    def values(self):
        if self.field["key"] == 5:
            return [sum(1 << bit for bit, check in enumerate(self.checks) if check.isChecked())]
        if self.field["key"] == 0x21:
            return [self.toggle.currentIndex()]
        return [editor.text() for editor in self.editors]


class ConfigPage(QWidget):
    command = Signal(str, dict)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.snapshot = {}
        self.rows = {}
        self.pending_reads = {}
        self.read_signatures = {}
        layout = _scroll_page(self, "参数配置", "设备当前值与编辑值分别显示。频率使用 Hz，发送时自动转换为协议 mHz。")
        toolbar, top = _card()
        bar = QHBoxLayout()
        self.revision = _label("配置版本 —", True)
        bar.addWidget(self.revision)
        bar.addStretch()
        bar.addWidget(_button("读取设备能力", lambda: self.command.emit("query_caps", {})))
        bar.addWidget(_button("读取全部配置", self._read_all, "primary"))
        top.addLayout(bar)
        top.addWidget(_label("写入 RAM 立即修改运行参数；写入并保存会保存全部待保存配置。节点号与 SN 保存后重启生效。", True))
        layout.addWidget(toolbar)
        for group in ("传感器", "电机", "设备"):
            card, card_layout = _card(group)
            headers = QGridLayout()
            headers.setHorizontalSpacing(16)
            for column, (title, stretch) in enumerate((("参数", 4), ("设备当前值", 3), ("编辑值", 5))):
                headers.addWidget(_label(title, True), 0, column)
                headers.setColumnStretch(column, stretch)
            card_layout.addLayout(headers)
            for field in CONFIG_FIELDS:
                if field["group"] != group:
                    continue
                row = _ConfigRow(field)
                row.read_requested.connect(self._read)
                row.write_requested.connect(self._write)
                self.rows[field["key"]] = row
                card_layout.addWidget(row)
            layout.addWidget(card)
        layout.addStretch()

    def _read(self, key):
        self.pending_reads[key] = _signature(_read_result(self.snapshot, key))
        self.rows[key].set_error("")
        self.command.emit("read_config", {"key": key})

    def _read_all(self):
        for key in self.rows:
            self.pending_reads[key] = _signature(_read_result(self.snapshot, key))
        self.command.emit("read_all", {"keys": list(self.rows)})

    def _write(self, key, save):
        row = self.rows[key]
        try:
            value0, value1 = validate_config_values(row.field, row.values(), self.snapshot)
        except ValueError as exc:
            row.set_error(str(exc))
            return
        row.set_error("")
        self.command.emit("write_config", dict(key=key, value0=value0, value1=value1, save=save))

    def apply_snapshot(self, snapshot):
        self.snapshot = snapshot
        revision = snapshot.get("revision")
        self.revision.setText(f"配置版本 {revision if revision is not None else '—'}")
        for key, row in self.rows.items():
            value = _config(snapshot, key)
            result = _read_result(snapshot, key)
            # A failed READ supersedes the displayed success, while the separate
            # successful-value cache remains available for capability validation.
            display = result if result and not _success(result) else value or result
            row.current.setText(_current(row.field, display))
            signature = _signature(result)
            fresh_read = bool(result) and key in self.pending_reads and signature != self.pending_reads[key]
            if fresh_read:
                self.pending_reads.pop(key, None)
            if self.read_signatures.get(key) != signature:
                self.read_signatures[key] = signature
                if result and not _success(result):
                    row.set_error("读取失败：" + _result_status(result), kind="read")
                elif row.error_kind == "read":
                    row.set_error("")
            if fresh_read and _success(result):
                row.load(result)
            elif _success(display) and not row.has_loaded and not row.dirty:
                row.load(display)


FIELD_NAMES = {
    "id": "CAN ID", "base": "CAN 基址", "node": "当前节点号", "name": "报文类型", "version": "协议版本",
    "flags": "公共标志", "seq": "报文序号", "time_us": "设备时间 / μs", "received_us": "主机接收时间 / μs",
    "raw": "原始字节", "error_passive": "总线被动错误", "status": "结果码", "status_name": "结果",
    "identity_valid_mask": "身份字段有效掩码", "product_id": "产品型号", "app_version": "固件版本", "uid": "芯片 UID",
    "serial_number": "序列号 SN", "boot_id": "本次启动标识", "cfg_revision": "配置版本", "last_action_id": "动作编号高水位",
    "control_capabilities": "控制能力掩码", "max_control_mHz": "最高控制频率 / mHz", "position_min": "逻辑位置下限 / rad",
    "position_max": "逻辑位置上限 / rad", "velocity_max": "最高速度 / rad/s", "acceleration_max": "最高加速度 / rad/s²",
    "torque_max": "最大输出转矩 / N·m", "kp_max": "最大 Kp / N·m/rad", "kd_max": "最大 Kd / N·m·s/rad",
    "max_feedback_mHz": "最高反馈频率 / mHz", "feedback_fresh_us": "反馈新鲜度门限 / μs", "physical_quantity_mask": "物理量支持掩码",
    "t1": "t1 · 主机发送 / μs", "t2": "t2 · 设备接收 / μs", "t3": "t3 · 设备回复 / μs", "t4": "t4 · 主机接收 / μs",
    "round_trip_us": "估算往返延迟 / μs", "rtt_us": "估算往返延迟 / μs", "offset_us": "估算时钟偏移 / μs",
    "estimated_offset_us": "估算时钟偏移 / μs", "operation": "操作", "action": "维护动作", "action_id": "动作编号",
    "result0": "结果 value0", "result1": "结果 value1", "time_note": "估算说明",
}


def _field_value(name, value):
    if name == "status":
        return f"{value} · {status_name(value)}"
    if name in ("id", "base", "version", "flags", "identity_valid_mask", "control_capabilities", "physical_quantity_mask"):
        return f"0x{value:X}" if isinstance(value, int) else str(value)
    if name == "uid" and isinstance(value, (list, tuple)):
        return " ".join(f"{word:08X}" for word in value)
    if isinstance(value, (dict, list, tuple)):
        return json.dumps(value, ensure_ascii=False)
    if value is None or value == "":
        return "—"
    return _number(value)


def _table(columns):
    table = QTableWidget(0, len(columns))
    table.setHorizontalHeaderLabels(columns)
    table.verticalHeader().hide()
    table.verticalHeader().setDefaultSectionSize(40)
    table.setAlternatingRowColors(True)
    table.setShowGrid(False)
    table.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
    table.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
    table.horizontalHeader().setStretchLastSection(True)
    table.setStyleSheet("QTableWidget { font-size: 13px; }")
    return table


class DevicePage(QWidget):
    command = Signal(str, dict)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.snapshot = {}
        self.signatures = {}
        layout = _scroll_page(self, "设备与维护", "身份、能力、对时、序列号和六项维护动作。操作结果同步显示在此页与通信日志。")
        card, card_layout = _card()
        tabs = QTabWidget()
        self.tables = {}
        for name, title, command in (("identity", "设备身份", "query_identity"), ("caps", "控制能力", "query_caps"), ("time", "时间查询", "query_time")):
            panel = QWidget()
            panel_layout = QVBoxLayout(panel)
            panel_layout.setContentsMargins(8, 16, 8, 8)
            panel_layout.setSpacing(12)
            tools = QHBoxLayout()
            description = "t1 / t4 使用主机时钟，t2 / t3 使用设备时钟；往返与偏移仅为估算，不修改时钟。" if name == "time" else "展示完整响应字段；能力用于配置和控制参数检查。" if name == "caps" else "节点号与 SN 为本次启动已经生效的身份。"
            tools.addWidget(_label(description, True), 1)
            tools.addWidget(_button("查询时间" if name == "time" else "读取" + title, lambda checked=False, cmd=command: self.command.emit(cmd, {}), "primary"))
            panel_layout.addLayout(tools)
            table = _table(["字段", "当前值"])
            table.horizontalHeader().setSectionResizeMode(0, QHeaderView.ResizeMode.ResizeToContents)
            table.setMinimumHeight(260)
            table.setMaximumHeight(340)
            self.tables[name] = table
            panel_layout.addWidget(table)
            tabs.addTab(panel, title)
        card_layout.addWidget(tabs)
        layout.addWidget(card)
        sn_card, sn_layout = _card("序列号")
        current_row = QHBoxLayout()
        self.active_sn = _label("已生效 SN  —", True)
        self.pending_sn = _label("待生效 SN  —", True)
        current_row.addWidget(self.active_sn)
        current_row.addWidget(self.pending_sn)
        sn_layout.addLayout(current_row)
        sn_row = QHBoxLayout()
        self.sn_edit = QLineEdit()
        self.sn_edit.setMinimumHeight(36)
        self.sn_edit.setMaxLength(16)
        self.sn_edit.setPlaceholderText("JZ + YYMMDD + 8 位非零流水号")
        self.sn_edit.setAccessibleName("新序列号 SN")
        sn_row.addWidget(self.sn_edit, 1)
        sn_row.addWidget(_button("读取 SN", lambda: self.command.emit("read_sn", {})))
        sn_row.addWidget(_button("写入待生效 SN", self._write_sn, "primary"))
        sn_layout.addLayout(sn_row)
        sn_layout.addWidget(_label("例如 JZ26121500000001。写入后执行“保存全部配置”，再“重启设备”生效。", True))
        self.sn_error = _label("")
        self.sn_error.setStyleSheet("color: #b42318; font-size: 12px;")
        self.sn_error.hide()
        sn_layout.addWidget(self.sn_error)
        layout.addWidget(sn_card)
        action_card, action_layout = _card("维护动作")
        action_grid = QGridLayout()
        action_grid.setHorizontalSpacing(24)
        action_grid.setVerticalSpacing(16)
        self.action_buttons = {}
        for index, (number, item) in enumerate(ACTIONS.items()):
            cell = QVBoxLayout()
            cell.setSpacing(6)
            button = _button(item["name"], lambda checked=False, action=number: self.command.emit("action", {"action": action}), "danger" if number == 6 else "secondary")
            self.action_buttons[number] = button
            cell.addWidget(button)
            cell.addWidget(_label(item["description"], True))
            action_grid.addLayout(cell, index // 2, index % 2)
        action_grid.setColumnStretch(0, 1)
        action_grid.setColumnStretch(1, 1)
        action_layout.addLayout(action_grid)
        self.action_result = _label("最近动作：—", True)
        self.action_result.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        action_layout.addWidget(self.action_result)
        layout.addWidget(action_card)
        layout.addStretch()

    def _write_sn(self):
        value = self.sn_edit.text().strip()
        try:
            if not re.fullmatch(r"JZ[0-9]{14}", value):
                raise ValueError("SN 格式应为 JZ + YYMMDD + 8 位数字。")
            dt.date(2000 + int(value[2:4]), int(value[4:6]), int(value[6:8]))
            if int(value[8:]) == 0:
                raise ValueError("SN 的 8 位流水号不能全为 0。")
        except ValueError as exc:
            message = str(exc)
            self.sn_error.setText(message if message.startswith("SN") else "SN 中的年月日不是有效日期。")
            self.sn_error.show()
            return
        self.sn_error.hide()
        self.command.emit("write_sn", {"serial_number": value})

    def _fill(self, name, value):
        signature = _signature(value)
        if self.signatures.get(name) == signature:
            return
        self.signatures[name] = signature
        table = self.tables[name]
        table.setRowCount(len(value))
        for row, (key, item) in enumerate(value.items()):
            label = FIELD_NAMES.get(key, key)
            field = QTableWidgetItem(label)
            field.setToolTip(key)
            content = QTableWidgetItem(_field_value(key, item))
            content.setToolTip(content.text())
            table.setItem(row, 0, field)
            table.setItem(row, 1, content)

    def apply_snapshot(self, snapshot):
        self.snapshot = snapshot
        identity = snapshot.get("identity") or {}
        caps = snapshot.get("caps") or {}
        latest = snapshot.get("latest") or {}
        time_value = dict(latest.get("TIME") or {})
        if time_value and all(key in time_value for key in ("t1", "t2", "t3")):
            t4 = time_value.get("t4", time_value.get("received_us"))
            if t4 is not None and t4 >= time_value["t1"]:
                time_value.setdefault("t4", t4)
                if "round_trip_us" not in time_value and "rtt_us" not in time_value:
                    time_value["round_trip_us"] = t4 - time_value["t1"] - (time_value["t3"] - time_value["t2"])
                if "offset_us" not in time_value and "estimated_offset_us" not in time_value:
                    time_value["offset_us"] = ((time_value["t2"] - time_value["t1"]) + (time_value["t3"] - t4)) / 2
        self._fill("identity", identity)
        self._fill("caps", caps)
        self._fill("time", time_value)
        self.active_sn.setText("已生效 SN  " + (identity.get("serial_number") or "—"))
        sn = snapshot.get("sn") or latest.get("SN") or {}
        if isinstance(sn, str):
            sn = {"serial_number": sn}
        sn_text = (sn.get("serial_number") or "空") if sn else "—"
        if sn.get("status", 0):
            sn_text = status_name(sn["status"])
        self.pending_sn.setText("待生效 SN  " + sn_text)
        action = latest.get("ACTION") or {}
        if action:
            name = ACTIONS.get(action.get("action"), {}).get("name", str(action.get("action")))
            self.action_result.setText(f"最近动作：{name} · {status_name(action.get('status', -1))} · 编号 {action.get('action_id', '—')} · 结果 {action.get('result0', '—')} / {action.get('result1', '—')} · 配置版本 {action.get('cfg_revision', '—')}")


class DiagnosticsPage(QWidget):
    command = Signal(str, dict)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.snapshot = {}
        self.fields = sorted(CONFIG_FIELDS + DIAGNOSTICS, key=lambda field: field["key"])
        self.rows = {field["key"]: row for row, field in enumerate(self.fields)}
        layout = QVBoxLayout(self)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)
        layout.addLayout(_heading("诊断索引", "184 项配置与诊断读取。可按分组、名称或十六进制索引查找；数值使用协议原单位。"))
        card, card_layout = _card()
        toolbar = QHBoxLayout()
        toolbar.setSpacing(12)
        self.search = QLineEdit()
        self.search.setMinimumHeight(36)
        self.search.setPlaceholderText("搜索名称、索引或说明…")
        self.search.textChanged.connect(self._filter)
        toolbar.addWidget(self.search, 1)
        self.group = QComboBox()
        self.group.setMinimumHeight(36)
        self.group.addItem("所有分组")
        self.group.addItems(list(dict.fromkeys(field["group"] for field in self.fields)))
        self.group.currentTextChanged.connect(self._filter)
        toolbar.addWidget(self.group)
        card_layout.addLayout(toolbar)
        tools = QHBoxLayout()
        self.count = _label("184 项", True)
        tools.addWidget(self.count, 1)
        tools.addWidget(_button("导出筛选项 CSV", self._export))
        tools.addWidget(_button("读取选中项", self._read_selected))
        tools.addWidget(_button("全部读取 · 184", self._read_all, "primary"))
        card_layout.addLayout(tools)
        self.table = _table(["索引", "分组", "名称", "单位", "当前值", "结果"])
        self.table.setSelectionMode(QAbstractItemView.SelectionMode.ExtendedSelection)
        self.table.setRowCount(len(self.fields))
        self.table.horizontalHeader().setSectionResizeMode(2, QHeaderView.ResizeMode.Stretch)
        self.table.horizontalHeader().setSectionResizeMode(4, QHeaderView.ResizeMode.Stretch)
        self.table.setColumnWidth(0, 82)
        self.table.setColumnWidth(1, 100)
        self.table.setColumnWidth(3, 90)
        self.table.setColumnWidth(5, 100)
        for row, field in enumerate(self.fields):
            for col, text in enumerate((f"0x{field['key']:04X}", field["group"], field["name"], field["unit"], "—", "未读取")):
                item = QTableWidgetItem(text)
                item.setToolTip(text + "\n" + field.get("help", ""))
                self.table.setItem(row, col, item)
        card_layout.addWidget(self.table, 1)
        self.notice = _label("点击读取后更新。多选：Ctrl 或 Shift。", True)
        card_layout.addWidget(self.notice)
        layout.addWidget(card, 1)
        self._filter()

    def _filter(self, *_):
        query = self.search.text().strip().lower()
        group = self.group.currentText()
        visible = 0
        for row, field in enumerate(self.fields):
            text = f"0x{field['key']:04x} {field['name']} {field['group']} {field.get('help', '')}".lower()
            show = (group == "所有分组" or field["group"] == group) and (not query or query in text)
            self.table.setRowHidden(row, not show)
            visible += show
        self.count.setText(f"显示 {visible} / {len(self.fields)} 项")

    def _read_selected(self):
        keys = [self.fields[index.row()]["key"] for index in self.table.selectionModel().selectedRows() if not self.table.isRowHidden(index.row())]
        if not keys:
            self.notice.setText("请先选择要读取的行。")
            return
        self.notice.setText(f"已请求读取 {len(keys)} 项。")
        self.command.emit("read_all", {"keys": keys})

    def _read_all(self):
        self.notice.setText(f"已请求读取全部 {len(self.fields)} 项。")
        self.command.emit("read_all", {"keys": [field["key"] for field in self.fields]})

    def _export(self):
        filename, _ = QFileDialog.getSaveFileName(self, "导出诊断数据", "夹爪诊断.csv", "CSV 文件 (*.csv)")
        if not filename:
            return
        try:
            with open(filename, "w", encoding="utf-8-sig", newline="") as stream:
                writer = csv.writer(stream)
                writer.writerow(["索引", "分组", "名称", "单位", "当前值", "结果", "配置版本"])
                count = 0
                for row, field in enumerate(self.fields):
                    if self.table.isRowHidden(row):
                        continue
                    value = _read_result(self.snapshot, field["key"]) or _config(self.snapshot, field["key"])
                    writer.writerow([self.table.item(row, col).text() for col in range(6)] + [value.get("cfg_revision", "")])
                    count += 1
            self.notice.setText(f"已导出 {count} 项：{filename}")
        except OSError as exc:
            self.notice.setText(f"导出失败：{exc}")

    def apply_snapshot(self, snapshot):
        self.snapshot = snapshot
        for field in self.fields:
            row = self.rows[field["key"]]
            value = _read_result(snapshot, field["key"]) or _config(snapshot, field["key"])
            if not value:
                text, status = "—", "未读取"
            elif not _success(value):
                text, status = "—", _result_status(value)
            else:
                values = [_number(value["value0"])]
                if field["value_type"] in (2, 3):
                    values.append(_number(value.get("value1", 0)))
                text = " / ".join(values)
                status = status_name(value.get("status", 0))
                if field["unit"] == "位掩码":
                    text += f" (0x{int(value['value0']):X})"
                if 0x200 <= field["key"] < 0x20A:
                    text += " · " + startup_text(int(value["value0"]))
            for column, item_text in ((4, text), (5, status)):
                item = self.table.item(row, column)
                if item.text() != item_text:
                    item.setText(item_text)
                    item.setToolTip(item_text + "\n" + value.get("message", "") + "\n" + field.get("help", ""))
