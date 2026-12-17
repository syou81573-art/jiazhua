"""Main-window integration with a fake worker; never opens serial/CAN hardware."""
from copy import deepcopy
import os
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PySide6.QtCore import QObject, QPoint, Signal
from PySide6.QtWidgets import QScrollArea

from gripper_studio.app import prepare_app
from gripper_studio.demo import snapshot as demo_snapshot
from gripper_studio.window import MainWindow, PAGE_NAMES


class FakeBackend(QObject):
    snapshot = Signal(dict)
    response = Signal(dict)
    notice = Signal(str, str)
    connection = Signal(bool, str)

    def __init__(self):
        super().__init__()
        self.commands = []
        self.started = 0
        self.running = False
        self.shutdown_calls = []
        self.accept = True

    def submit(self, command, **arguments):
        self.commands.append((command, arguments))
        return self.accept

    def start(self):
        self.started += 1
        self.running = True

    def isRunning(self):
        return self.running

    def shutdown(self, timeout):
        self.shutdown_calls.append(timeout)
        self.running = False
        return True


class WindowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = prepare_app([])

    def setUp(self):
        self.windows = []
        self.port_patch = patch("gripper_studio.window.list_ports.comports", return_value=[
            SimpleNamespace(device="COM6", description="Simulated CAN adapter"),
            SimpleNamespace(device="COM8", description="Simulated serial adapter"),
        ])
        self.port_patch.start()

    def tearDown(self):
        for window in self.windows:
            window.close()
            window.deleteLater()
        self.app.processEvents()
        self.port_patch.stop()

    def make(self, *, demo=False):
        backend = FakeBackend()
        window = MainWindow(demo=demo, backend=backend, log_root="C:/fake-test-logs")
        self.windows.append(window)
        return window, backend

    def online(self, window, backend):
        value = demo_snapshot(10)
        value.pop("demo", None)
        backend.connection.emit(True, "Fake connection ready")
        backend.snapshot.emit(value)
        backend.commands.clear()  # exclude the documented bootstrap reads
        return value

    def test_demo_never_starts_worker_or_submits_commands(self):
        window, backend = self.make(demo=True)
        backend.snapshot.emit(demo_snapshot(10))
        window.connect_port("COM6", 2)
        window.stop_button.click()
        for index in range(8):
            window.select_page(index)
            if hasattr(window.pages[index], "command"):
                window.pages[index].command.emit("action", {"action": 6})
        self.assertEqual(backend.started, 0)
        self.assertFalse(backend.isRunning())
        self.assertEqual(backend.commands, [])
        self.assertIn("演示", window.message.text())
        self.assertFalse(window.connect_button.isEnabled())

    def test_disconnected_pages_and_permanent_stop_do_not_submit(self):
        window, backend = self.make()
        self.assertEqual(backend.started, 1)
        self.assertEqual(backend.commands, [])
        for index in (2, 3, 4, 5):
            window.pages[index].command.emit("read_all", {"keys": [1]})
        window.stop_button.click()
        self.assertEqual(backend.commands, [])
        self.assertIn("请先连接", window.message.text())

    def test_connection_carries_selected_port_and_node_and_prevents_duplicate_start(self):
        window, backend = self.make()
        window.port.setEditText("COM19")
        window.node.setValue(7)
        window.connect_button.click()
        self.assertEqual(len(backend.commands), 1)
        name, arguments = backend.commands[0]
        self.assertEqual(name, "connect")
        self.assertEqual(arguments["port"], "COM19")
        self.assertEqual(arguments["node"], 7)
        self.assertEqual(Path(arguments["log_dir"]), Path("C:/fake-test-logs"))
        self.assertFalse(window.connect_button.isEnabled())
        window.toggle_connection()
        self.assertEqual(len(backend.commands), 1)
        backend.connection.emit(True, "ready")
        backend.snapshot.emit({"connected": True, "node": 7, "boot_id": 15})
        self.assertFalse(window.port.isEnabled())
        self.assertFalse(window.node.isEnabled())
        window.connect_button.click()
        self.assertEqual(backend.commands[-1], ("disconnect", {}))

    def test_bootstrap_reads_all_twelve_keys_once_per_identified_boot(self):
        window, backend = self.make()
        value = demo_snapshot(5)
        value["metadata_ready"] = False
        backend.snapshot.emit(value)
        self.assertEqual(backend.commands, [])
        value["metadata_ready"] = True
        backend.snapshot.emit(value)
        self.assertEqual(len(backend.commands), 1)
        name, arguments = backend.commands[0]
        self.assertEqual(name, "read_all")
        expected = {1, 2, 3, 4, 5, 6, 7, 8, 0x10, 0x20, 0x21, 0x22, 0x30, 0x31, 0x41, 0x46}
        self.assertEqual(set(arguments["keys"]), expected)
        self.assertEqual(len(arguments["keys"]), len(expected))
        for _ in range(5):
            backend.snapshot.emit(deepcopy(value))
        self.assertEqual(len(backend.commands), 1)
        value["boot_id"] += 1
        backend.snapshot.emit(value)
        self.assertEqual(len(backend.commands), 2)
        value["connected"] = False
        value["boot_id"] += 1
        backend.snapshot.emit(value)
        self.assertEqual(len(backend.commands), 2)

    def test_all_command_pages_route_arguments_and_all_twelve_configuration_keys(self):
        window, backend = self.make()
        self.online(window, backend)
        self.assertEqual(len(window.pages), 8)
        motor, config, device, diagnostics = (window.pages[i] for i in (2, 3, 4, 5))
        # Validation belongs to each page; this verifies the actual cross-widget
        # signal wiring into the sole transport owner, without replacing dispatch.
        routes = [
            (motor, "position", {"position": 0, "velocity": .05, "acceleration": .1, "deceleration": .1}),
            (motor, "mit", {"position": 0, "velocity": 0, "kp": 0, "kd": 0, "torque": 0}),
            (motor, "stop", {"broadcast": True}),
            (config, "read_config", {"key": 1}),
            (config, "query_caps", {}),
            (device, "query_identity", {}), (device, "query_caps", {}),
            (device, "query_time", {}), (device, "read_sn", {}),
            (device, "write_sn", {"serial_number": "JZ26121500000001"}),
            (diagnostics, "read_all", {"keys": [0x100, 0x350]}),
        ]
        routes += [(config, "write_config", {"key": key, "value0": 0, "value1": 0, "save": False})
                   for key in (1, 2, 3, 4, 5, 6, 7, 8, 0x10, 0x20, 0x21, 0x22)]
        routes += [(device, "action", {"action": action}) for action in range(1, 7)]
        for page, name, arguments in routes:
            page.command.emit(name, arguments)
            self.assertEqual(backend.commands[-1], (name, arguments))
        self.assertEqual(len(backend.commands), len(routes))

    def test_navigation_and_stop_remain_available_on_every_page(self):
        window, backend = self.make()
        self.online(window, backend)
        window.show()
        for index, name in enumerate(PAGE_NAMES):
            with self.subTest(page=name):
                window.nav.button(index).click()
                self.app.processEvents()
                self.assertEqual(window.stack.currentIndex(), index)
                self.assertTrue(window.nav.button(index).isChecked())
                self.assertTrue(window.stop_button.isVisible())
                self.assertTrue(window.stop_button.isEnabled())
                window.stop_button.click()
                self.assertEqual(backend.commands[-1], ("stop", {}))
        self.assertEqual(len(backend.commands), 8)

    def test_smallest_window_has_no_horizontal_page_overflow(self):
        window, backend = self.make(demo=True)
        backend.snapshot.emit(demo_snapshot(10))
        window.resize(1180, 760)
        window.show()
        for index, name in enumerate(PAGE_NAMES):
            with self.subTest(page=name):
                window.select_page(index)
                self.app.processEvents()
                self.assertEqual(window.width(), 1180)
                self.assertEqual(window.height(), 760)
                outer_scroll = window.stack.widget(index)
                self.assertEqual(outer_scroll.horizontalScrollBar().maximum(), 0)
                for scroll in window.pages[index].findChildren(QScrollArea):
                    self.assertEqual(scroll.horizontalScrollBar().maximum(), 0)
                stop_rect = window.stop_button.rect().translated(window.stop_button.mapTo(window, QPoint(0, 0)))
                self.assertTrue(window.rect().contains(stop_rect))
        self.assertEqual(backend.commands, [])

    def test_queue_rejection_and_worker_errors_are_visible(self):
        window, backend = self.make()
        self.online(window, backend)
        backend.accept = False
        window.stop_button.click()
        self.assertIn("队列已满", window.message.text())
        backend.notice.emit("error", "模拟串口断开")
        self.assertEqual(window.message.text(), "模拟串口断开")
        self.assertIn("模拟串口断开", window.pages[6].operations.toPlainText())
        backend.response.emit({"request_command": "write_config", "status": 8, "status_name": "BAD_PARAMETER", "key": 1})
        self.assertIn("BAD_PARAMETER", window.message.text())
        self.assertIn("0x0001", window.pages[6].operations.toPlainText())

    def test_closing_shuts_down_worker(self):
        window, backend = self.make()
        self.assertTrue(backend.isRunning())
        window.close()
        self.assertFalse(backend.isRunning())
        self.assertEqual(backend.shutdown_calls, [100])


if __name__ == "__main__":
    unittest.main()
