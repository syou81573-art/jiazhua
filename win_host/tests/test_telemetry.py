"""Offline display/command regressions; no serial ports or hardware are opened."""
from copy import deepcopy
import os
from pathlib import Path
import sys
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PySide6.QtWidgets import QApplication

from gripper_studio.demo import snapshot
from gripper_studio.motor import MotorPage
from gripper_studio.telemetry import OverviewPage, SensorsPage, fresh, heartbeat


class TelemetryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        self.pages = []
        self.state = snapshot(3)

    def tearDown(self):
        for page in self.pages:
            page.close()
            page.deleteLater()
        self.app.processEvents()

    def make(self, page_type):
        page = page_type()
        self.pages.append(page)
        return page

    def motor(self, state=None):
        page = self.make(MotorPage)
        commands = []
        page.command.connect(lambda name, arguments: commands.append((name, arguments)))
        page.apply_snapshot(state if state is not None else self.state)
        self.assertEqual(commands, [], "Receiving telemetry must not send a motor target")
        return page, commands

    def test_heartbeat_expires_at_one_second(self):
        overview = self.make(OverviewPage)
        motor, commands = self.motor()
        self.state["latest"]["HEARTBEAT"].update(control_allowed=True, stop_confirmed=True)
        for age in (999_999, 1_000_000, 2_000_000):
            with self.subTest(age=age):
                self.state["latest"]["HEARTBEAT"]["received_us"] = self.state["now_us"] - age
                overview.apply_snapshot(self.state)
                motor.apply_snapshot(self.state)
                if age < 1_000_000:
                    self.assertTrue(heartbeat(self.state))
                    self.assertEqual(overview.hero_state.text(), "全部就绪")
                    self.assertIn("STOP已确认", motor.status.text())
                    self.assertIn("允许控制", motor.status.text())
                else:
                    self.assertFalse(heartbeat(self.state))
                    self.assertNotIn("全部就绪", overview.hero_state.text())
                    self.assertNotIn("STOP 已确认", overview.motor_state.text())
                    self.assertNotIn("STOP已确认", motor.status.text())
                    self.assertNotIn("允许控制", motor.status.text())
        self.assertEqual(commands, [])

    def test_disconnected_snapshot_never_claims_ready(self):
        overview = self.make(OverviewPage)
        self.state["connected"] = False
        overview.apply_snapshot(self.state)
        self.assertFalse(heartbeat(self.state))
        self.assertNotIn("全部就绪", overview.hero_state.text())
        self.assertNotIn("STOP 已确认", overview.motor_state.text())
        self.assertEqual(overview.motor_pos.text(), "—")

    def test_invalid_imu_fields_are_hidden_and_not_plotted(self):
        page = self.make(SensorsPage)
        self.state["latest"]["IMU"]["values"] = [11, 22, 33, 44, 55, 66, 77]
        # Ax and temperature are invalid. Valid angular velocity remains visible.
        self.state["latest"]["IMU"]["valid_mask"] = 0x3E
        page.apply_snapshot(self.state)
        _, labels, acceleration, gyro = page.sensor_widgets["IMU"]
        self.assertEqual(labels[0].text(), "—")
        self.assertEqual(labels[6].text(), "—")
        self.assertNotEqual(labels[1].text(), "—")
        self.assertIsNone(acceleration.samples[-1])
        self.assertEqual(gyro.samples[-1], (44, 55, 66))

    def test_invalid_force_components_are_hidden_in_both_views(self):
        sensors = self.make(SensorsPage)
        overview = self.make(OverviewPage)
        self.state["latest"]["FT"].update(values=[11, 22, 33, 44, 55, 66],
                                            force=[11, 22, 33], torque=[44, 55, 66], valid_mask=0x3B)
        sensors.apply_snapshot(self.state)
        overview.apply_snapshot(self.state)
        _, labels, force, torque = sensors.sensor_widgets["FT"]
        self.assertEqual(labels[2].text(), "—")
        self.assertNotEqual(labels[0].text(), "—")
        self.assertIsNone(force.samples[-1])
        self.assertIsNone(overview.force_plot.samples[-1])
        self.assertEqual(torque.samples[-1], (44, 55, 66))

    def test_invalid_source_flags_suppress_even_nonzero_mask(self):
        page = self.make(SensorsPage)
        for source in ("IMU", "FT"):
            self.state["latest"][source]["flags"] = 0x0A  # STALE | SOURCE_FAULT
        page.apply_snapshot(self.state)
        for source in ("IMU", "FT"):
            with self.subTest(source=source):
                _, labels, first, second = page.sensor_widgets[source]
                self.assertTrue(all(item.text() == "—" for item in labels))
                self.assertIsNone(first.samples[-1])
                self.assertIsNone(second.samples[-1])

    def test_tactile_module_validity_is_independent(self):
        page = self.make(SensorsPage)
        self.state["latest"]["TACT2"].update(flags=0x1A, source_flags=[0x21, 0x1A, 0x21, 0x1A])
        page.apply_snapshot(self.state)
        maps = {(name, module): (heatmap, label) for name, module, _, heatmap, label in page.maps}
        valid_map, valid_label = maps[("TACT2", "3025")]
        invalid_map, invalid_label = maps[("TACT2", "2015")]
        self.assertTrue(valid_map.valid)
        self.assertFalse(invalid_map.valid)
        self.assertIn("合力 Fx/Fy/Fz：1 / 2 / 38", valid_label.text())
        self.assertIn("合力 Fx/Fy/Fz：—", invalid_label.text())
        self.assertTrue(maps[("TACT1", "3025")][0].valid)
        self.assertTrue(maps[("TACT1", "2015")][0].valid)

    def test_low_rate_data_uses_three_period_age(self):
        for source, key in (("IMU", 1), ("FT", 2), ("TACT1", 3), ("TACT2", 4), ("MOTOR_STATE", 7)):
            with self.subTest(source=source):
                state = deepcopy(self.state)
                state["config"][key]["value0"] = 1000  # 1 Hz -> three periods = 3 seconds
                data = state["latest"][source]
                data["received_us"] = state["now_us"] - 2_999_999
                self.assertTrue(fresh(source, state, data))
                data["received_us"] -= 1
                self.assertFalse(fresh(source, state, data))
                data["received_us"] = state["now_us"]
                state["connected"] = False
                self.assertFalse(fresh(source, state, data))

    def test_zero_mit_is_explicitly_sendable(self):
        page, commands = self.motor()
        page.tabs.setCurrentIndex(1)
        page.send(False)
        self.assertEqual(len(commands), 1)
        name, payload = commands[0]
        self.assertEqual(name, "mit")
        for field in ("position", "velocity", "kp", "kd", "torque"):
            self.assertEqual(payload[field], 0)
        self.assertFalse(payload["continuous"])
        commands.clear()
        page.send(True)
        self.assertTrue(commands[0][1]["continuous"])
        self.assertEqual(commands[0][1]["rate_hz"], 100)

    def test_disconnected_motor_does_not_emit_target(self):
        self.state["connected"] = False
        page, commands = self.motor()
        for tab in (0, 1):
            page.tabs.setCurrentIndex(tab)
            page.send(False)
            page.send(True)
        self.assertEqual(commands, [])
        self.assertIn("连接", page.error.text())

    def test_motor_respects_declared_mode_and_limits(self):
        cases = (
            ("unsupported_position", 0, None, None, {"control_capabilities": 2}, "模式"),
            ("unsupported_mit", 1, None, None, {"control_capabilities": 1}, "模式"),
            ("mechanical_position", 0, "position", 3, {}, "位置"),
            ("maximum_velocity", 0, "velocity", 1.1, {}, "速度"),
            ("zero_velocity", 0, "velocity", 0, {}, "大于0"),
            ("zero_acceleration", 0, "acceleration", 0, {}, "大于0"),
            ("maximum_acceleration", 0, "acceleration", 11, {}, "能力"),
            ("maximum_deceleration", 0, "deceleration", 11, {}, "能力"),
            ("mit_negative_velocity", 1, "velocity", -1.1, {}, "速度"),
            ("mit_kp", 1, "kp", 501, {}, "kp"),
            ("mit_kd", 1, "kd", 5.1, {}, "kd"),
            ("mit_positive_torque", 1, "torque", 2.1, {}, "torque"),
            ("mit_negative_torque", 1, "torque", -2.1, {}, "torque"),
        )
        for title, tab, field, value, caps, message in cases:
            with self.subTest(case=title):
                state = deepcopy(self.state)
                state["caps"].update(caps)
                page, commands = self.motor(state)
                page.tabs.setCurrentIndex(tab)
                if field is not None:
                    page.inputs["position" if tab == 0 else "mit"][field].setValue(value)
                page.send(False)
                self.assertEqual(commands, [])
                self.assertIn(message, page.error.text())

    def test_enabled_soft_limit_applies_to_both_modes(self):
        self.state["config"][0x21]["value0"] = 1
        self.state["config"][0x20].update(value0=-0.1, value1=0.1)
        page, commands = self.motor()
        for tab, kind in ((0, "position"), (1, "mit")):
            with self.subTest(kind=kind):
                page.tabs.setCurrentIndex(tab)
                page.inputs[kind]["position"].setValue(0.2)
                page.send(False)
                self.assertEqual(commands, [])
                self.assertIn("软限位", page.error.text())

    def test_motor_feedback_invalid_fields_are_hidden(self):
        self.state["latest"]["MOTOR_STATE"].update(valid_mask=1, position=0.25, velocity=123)
        page, _ = self.motor()
        self.assertNotEqual(page.feedback.item(0, 1).text(), "—")
        self.assertEqual(page.feedback.item(1, 1).text(), "—")


if __name__ == "__main__":
    unittest.main()
