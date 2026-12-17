"""Offline management-page behavior: real widget commands, no serial/device access."""
from copy import deepcopy
import os
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PySide6.QtCore import QPoint, Qt
from PySide6.QtGui import QFont, QFontDatabase
from PySide6.QtTest import QTest
from PySide6.QtWidgets import QApplication, QPushButton, QScrollArea

from gripper_studio.management import ConfigPage, DevicePage, DiagnosticsPage
from gripper_studio.protocol import wire
from gripper_studio.theme import STYLE


def state():
    # Deliberately independent of catalog defaults: these are simulated device values.
    values = {
        1: (200000, 0), 2: (200000, 0), 3: (83300, 0), 4: (83300, 0),
        5: (15, 0), 6: (200000, 0), 7: (200000, 0), 8: (200000, 200000),
        0x10: (1, 0), 0x20: (-1.7453292608261108, 2.4434609413146973),
        0x21: (0, 0), 0x22: (2.0, 0),
    }
    return {
        "connected": True, "node": 1, "revision": 7,
        "caps": {"status": 0, "max_control_mHz": 500000, "max_feedback_mHz": 400000,
                 "position_min": -1.7453292608261108, "position_max": 2.4434609413146973,
                 "velocity_max": 8.0},
        "config": {key: {"key": key, "operation": 0, "status": 0, "seq": 11,
                         "value0": values[0], "value1": values[1], "cfg_revision": 7}
                   for key, values in values.items()},
    }


class ManagementTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        cls.app.setStyleSheet(STYLE)
        font_file = Path("C:/Windows/Fonts/msyh.ttc")
        if font_file.exists():
            font_id = QFontDatabase.addApplicationFont(str(font_file))
            families = QFontDatabase.applicationFontFamilies(font_id)
            if families:
                cls.app.setFont(QFont(families[0], 10))

    def setUp(self):
        self.pages = []

    def tearDown(self):
        for page in self.pages:
            page.close()
            page.deleteLater()
        self.app.processEvents()

    def make(self, page_class):
        page = page_class()
        self.pages.append(page)
        commands = []
        page.command.connect(lambda name, arguments: commands.append((name, arguments)))
        return page, commands

    @staticmethod
    def edit(editor, value):
        editor.clear()
        QTest.keyClicks(editor, str(value))

    @staticmethod
    def button(page, label):
        return next(button for button in page.findChildren(QPushButton) if button.text() == label)

    def test_twelve_configuration_keys_reach_wire_units(self):
        page, commands = self.make(ConfigPage)
        page.apply_snapshot(state())
        # UI input (Hz where applicable), expected wire pair, expected wire type.
        cases = {
            1: (("0.001",), (1, 0), 0),
            2: (("125.125",), (125125, 0), 0),
            3: (("40",), (40000, 0), 0),
            4: (("83.3",), (83300, 0), 0),
            5: ((10,), (10, 0), 0),
            6: (("250",), (250000, 0), 0),
            7: (("100",), (100000, 0), 0),
            8: (("300", "125"), (300000, 125000), 3),
            0x10: (("7",), (7, 0), 0),
            0x20: (("-1", "2"), (-1.0, 2.0), 2),
            0x21: ((1,), (1, 0), 0),
            0x22: (("1.25",), (1.25, 0), 1),
        }
        self.assertEqual(set(page.rows), set(cases))
        for key, (inputs, expected, typ) in cases.items():
            with self.subTest(key=f"0x{key:04X}"):
                row = page.rows[key]
                if key == 5:
                    for bit, check in enumerate(row.checks):
                        check.setChecked(bool(inputs[0] & (1 << bit)))
                elif key == 0x21:
                    row.toggle.setCurrentIndex(inputs[0])
                else:
                    for editor, value in zip(row.editors, inputs):
                        self.edit(editor, value)
                for save, button in ((False, row.write_button), (True, row.save_button)):
                    before = len(commands)
                    button.click()
                    self.assertEqual(len(commands), before + 1)
                    name, arguments = commands[-1]
                    self.assertEqual(name, "write_config")
                    self.assertEqual(arguments, dict(key=key, value0=expected[0], value1=expected[1], save=save))
                    frame = wire.config_request(key, seq=9, operation=2 if save else 1, revision=7,
                                                value0=arguments["value0"], value1=arguments["value1"],
                                                boot_id=20, action_id=4)
                    self.assertEqual(struct.unpack_from("<HBBI", frame.data, 8), (key, 2 if save else 1, typ, 7))
                    self.assertEqual(struct.unpack_from("<ff" if typ in (1, 2) else "<II", frame.data, 16), expected)

    def test_polling_does_not_overwrite_edits_but_explicit_read_does(self):
        page, commands = self.make(ConfigPage)
        snapshot = state()
        page.apply_snapshot(snapshot)
        editor = page.rows[1].editors[0]
        self.edit(editor, "123.456")
        update = deepcopy(snapshot)
        update["config"][1].update(seq=12, value0=100000, operation=1)
        page.apply_snapshot(update)
        self.assertEqual(editor.text(), "123.456")
        self.assertEqual(page.rows[1].current.text(), "100 Hz")
        page.rows[1].read_button.click()
        self.assertEqual(commands[-1], ("read_config", {"key": 1}))
        page.apply_snapshot(update)  # cached response is not a newly completed read
        self.assertEqual(editor.text(), "123.456")
        newer = deepcopy(update)
        newer["config"][1].update(seq=13, value0=250000, operation=0)
        page.apply_snapshot(newer)
        self.assertEqual(editor.text(), "250")

    def test_unsent_edit_before_first_response_is_preserved(self):
        page, _ = self.make(ConfigPage)
        self.edit(page.rows[1].editors[0], "88")
        page.apply_snapshot(state())
        self.assertEqual(page.rows[1].editors[0].text(), "88")
        self.assertEqual(page.rows[2].editors[0].text(), "200")

    def test_failed_read_finishes_pending_read_and_preserves_draft(self):
        page, _ = self.make(ConfigPage)
        snapshot = state()
        snapshot["config_results"] = {1: deepcopy(snapshot["config"][1])}
        page.apply_snapshot(snapshot)
        row = page.rows[1]
        self.edit(row.editors[0], "123.456")
        row.read_button.click()
        failed = deepcopy(snapshot)
        failed["config_results"][1] = {"key": 1, "operation": 0, "seq": 12,
                                       "status": 16, "status_name": "UNSUPPORTED",
                                       "received_us": 1000, "value0": 0, "value1": 0}
        page.apply_snapshot(failed)
        self.assertNotIn(1, page.pending_reads)
        self.assertEqual(row.editors[0].text(), "123.456")
        self.assertEqual(row.current.text(), "不支持")
        self.assertIn("读取失败", row.error.text())
        self.assertEqual(page.snapshot["config"][1]["value0"], 200000)
        # A successful explicit retry may refresh the draft; failed READ must not.
        row.read_button.click()
        recovered = deepcopy(failed)
        recovered["config_results"][1] = dict(snapshot["config"][1], seq=13, value0=250000)
        recovered["config"][1] = recovered["config_results"][1]
        page.apply_snapshot(recovered)
        self.assertEqual(row.editors[0].text(), "250")
        self.assertFalse(row.error.text())

    def test_read_timeout_is_not_shown_as_cached_success(self):
        page, _ = self.make(ConfigPage)
        snapshot = state()
        page.apply_snapshot(snapshot)
        row = page.rows[1]
        self.edit(row.editors[0], "88")
        row.read_button.click()
        snapshot["config_results"] = {1: {"key": 1, "operation": 0, "seq": 14,
                                          "status": -1, "status_name": "TIMEOUT",
                                          "request_command": "read_config", "received_us": 2000,
                                          "message": "未收到响应"}}
        page.apply_snapshot(snapshot)
        self.assertNotIn(1, page.pending_reads)
        self.assertEqual(row.editors[0].text(), "88")
        self.assertEqual(row.current.text(), "读取超时")
        self.assertIn("读取超时", row.error.text())

    def test_new_successful_write_remains_visible_after_older_successful_read(self):
        page, _ = self.make(ConfigPage)
        snapshot = state()
        snapshot["config_results"] = {1: deepcopy(snapshot["config"][1])}
        page.apply_snapshot(snapshot)
        snapshot["config"][1] = dict(snapshot["config"][1], operation=1, seq=12, value0=125000)
        page.apply_snapshot(snapshot)
        self.assertEqual(page.rows[1].current.text(), "125 Hz")

    def test_invalid_edits_never_emit_write(self):
        page, commands = self.make(ConfigPage)
        page.apply_snapshot(state())
        invalid = ((1, ("NaN",)), (1, ("0",)), (1, ("0.0001",)),
                   (1, ("800.001",)), (8, ("100", "101")),
                   (8, ("500", "450")), (0x10, ("32",)),
                   (0x20, ("2", "1")), (0x20, ("-2", "2")),
                   (0x22, ("0",)), (0x22, ("9",)), (0x22, ("inf",)))
        for key, values in invalid:
            with self.subTest(key=key, values=values):
                row = page.rows[key]
                for editor, value in zip(row.editors, values):
                    self.edit(editor, value)
                row.write_button.click()
                self.assertTrue(row.error.text())
        self.assertEqual(commands, [])

    def test_missing_capability_is_not_replaced_by_invented_limit(self):
        page, commands = self.make(ConfigPage)
        snapshot = state()
        snapshot["caps"] = {}
        page.apply_snapshot(snapshot)
        for key in (6, 8, 0x20, 0x22):
            page.rows[key].write_button.click()
            self.assertIn("设备能力", page.rows[key].error.text())
        self.assertEqual(commands, [])

    def test_device_float32_boundary_can_be_written_back_unchanged(self):
        page, commands = self.make(ConfigPage)
        snapshot = state()
        page.apply_snapshot(snapshot)
        page.rows[0x20].write_button.click()
        self.assertEqual(commands[-1][1]["value0"], snapshot["caps"]["position_min"])
        self.assertEqual(commands[-1][1]["value1"], snapshot["caps"]["position_max"])

    def test_device_queries_and_six_actions_are_explicit(self):
        page, commands = self.make(DevicePage)
        page.apply_snapshot(state())
        self.assertEqual(commands, [])
        for button_text, command in (("读取设备身份", "query_identity"),
                                     ("读取控制能力", "query_caps"),
                                     ("查询时间", "query_time"), ("读取 SN", "read_sn")):
            self.button(page, button_text).click()
            self.assertEqual(commands[-1], (command, {}))
        for action in range(1, 7):
            page.action_buttons[action].click()
            self.assertEqual(commands[-1], ("action", {"action": action}))

    def test_sn_validation_checks_calendar_and_nonzero_sequence(self):
        page, commands = self.make(DevicePage)
        button = self.button(page, "写入待生效 SN")
        for value in ("JZ25022900000001", "JZ26133200000001", "JZ26121500000000",
                      "JZ261215ABC00001", "jz26121500000001", "JZ2612150000001"):
            page.sn_edit.setText(value)
            button.click()
            self.assertTrue(page.sn_error.text())
        self.assertEqual(commands, [])
        for value in ("JZ24022900000001", "JZ26121500000001"):
            page.sn_edit.setText(value)
            button.click()
            self.assertEqual(commands[-1], ("write_sn", {"serial_number": value}))

    def test_time_shows_raw_timestamps_and_estimate_without_clock_change(self):
        page, commands = self.make(DevicePage)
        page.apply_snapshot({"latest": {"TIME": {"t1": 100, "t2": 160, "t3": 170, "received_us": 140}}})
        table = page.tables["time"]
        values = {table.item(row, 0).toolTip(): table.item(row, 1).text() for row in range(table.rowCount())}
        self.assertEqual({key: values[key] for key in ("t1", "t2", "t3", "t4")},
                         {"t1": "100", "t2": "160", "t3": "170", "t4": "140"})
        self.assertEqual(values["round_trip_us"], "30")
        self.assertEqual(values["offset_us"], "45")
        self.assertEqual(commands, [])

    def test_diagnostics_reads_all_184_and_selection_respects_filter(self):
        page, commands = self.make(DiagnosticsPage)
        self.assertEqual(page.table.rowCount(), 184)
        self.assertEqual(commands, [])
        self.button(page, "全部读取 · 184").click()
        self.assertEqual(commands[-1][0], "read_all")
        keys = commands[-1][1]["keys"]
        self.assertEqual(len(keys), 184)
        self.assertEqual(len(set(keys)), 184)
        self.assertTrue({1, 8, 0x20, 0x42, 0x100, 0x109, 0x230, 0x31E, 0x372}.issubset(keys))
        page.search.setText("0x0350")
        visible = [row for row in range(184) if not page.table.isRowHidden(row)]
        self.assertEqual(len(visible), 1)
        page.table.selectRow(visible[0])
        self.button(page, "读取选中项").click()
        self.assertEqual(commands[-1], ("read_all", {"keys": [0x350]}))

    def test_diagnostics_csv_exports_visible_rows_with_values(self):
        import csv
        import tempfile
        page, commands = self.make(DiagnosticsPage)
        page.apply_snapshot({"config": {0x350: {"status": 0, "value0": 123, "cfg_revision": 8}}})
        page.search.setText("0x0350")
        with tempfile.TemporaryDirectory() as folder:
            filename = str(Path(folder) / "diagnostics.csv")
            with patch("gripper_studio.management.QFileDialog.getSaveFileName", return_value=(filename, "CSV 文件 (*.csv)")):
                self.button(page, "导出筛选项 CSV").click()
            with open(filename, encoding="utf-8-sig", newline="") as stream:
                rows = list(csv.reader(stream))
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[1][0], "0x0350")
        self.assertEqual(rows[1][4], "123")
        self.assertEqual(rows[1][-1], "8")
        self.assertEqual(commands, [])

    def test_diagnostics_prefers_latest_read_error_and_recovers(self):
        page, _ = self.make(DiagnosticsPage)
        cached = {"key": 0x350, "operation": 0, "status": 0, "seq": 1, "value0": 123, "cfg_revision": 8}
        snapshot = {"config": {0x350: cached}, "config_results": {0x350: cached}}
        page.apply_snapshot(snapshot)
        row = page.rows[0x350]
        self.assertEqual(page.table.item(row, 4).text(), "123")
        for status, status_name, expected in ((16, "UNSUPPORTED", "不支持"),
                                               (-1, "TIMEOUT", "读取超时"),
                                               (-1, "INVALID", "请求无效"),
                                               (-1, "CANCELLED", "读取取消")):
            with self.subTest(result=status_name):
                snapshot["config_results"][0x350] = {"key": 0x350, "operation": 0, "seq": 2,
                                                     "status": status, "status_name": status_name}
                page.apply_snapshot(snapshot)
                self.assertEqual(page.table.item(row, 4).text(), "—")
                self.assertEqual(page.table.item(row, 5).text(), expected)
                self.assertEqual(snapshot["config"][0x350]["value0"], 123)
        snapshot["config_results"][0x350] = dict(cached, seq=3, value0=321)
        page.apply_snapshot(snapshot)
        self.assertEqual(page.table.item(row, 4).text(), "321")
        self.assertEqual(page.table.item(row, 5).text(), "成功")

    def test_pages_fit_available_window_and_last_controls_are_reachable(self):
        for page_class in (ConfigPage, DevicePage, DiagnosticsPage):
            with self.subTest(page=page_class.__name__):
                page, _ = self.make(page_class)
                page.resize(1170, 780)
                page.show()
                self.app.processEvents()
                self.assertLessEqual(page.minimumSizeHint().width(), 1170)
                if isinstance(page, DiagnosticsPage):
                    self.assertGreater(page.table.viewport().height(), 300)
                    self.assertEqual(page.table.horizontalScrollBar().maximum(), 0)
                    continue
                scroll = page.findChild(QScrollArea)
                self.assertGreater(scroll.verticalScrollBar().maximum(), 0)
                self.assertEqual(scroll.horizontalScrollBar().maximum(), 0)
                last = page.rows[0x10].save_button if isinstance(page, ConfigPage) else page.action_buttons[6]
                scroll.ensureWidgetVisible(last, 0, 0)
                self.app.processEvents()
                rect = last.rect().translated(last.mapTo(scroll.viewport(), QPoint(0, 0)))
                self.assertTrue(scroll.viewport().rect().contains(rect), (rect, scroll.viewport().rect()))


if __name__ == "__main__":
    unittest.main()
