"""Firmware UI tests with fake CAN ownership and fake J-Link workers; no hardware."""
from __future__ import annotations

import os
from pathlib import Path
import sys
import tempfile
import threading
import time
from types import SimpleNamespace
import unittest
from unittest.mock import patch

os.environ.setdefault('QT_QPA_PLATFORM', 'offscreen')
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PySide6.QtCore import QObject, QPoint, Signal
from PySide6.QtTest import QTest

from gripper_studio.app import prepare_app
from gripper_studio.firmware import FirmwareDialog, FlashWorker
from gripper_studio.window import MainWindow


class FakeBackend(QObject):
    snapshot = Signal(dict)
    response = Signal(dict)
    notice = Signal(str, str)
    connection = Signal(bool, str)
    firmware_ready = Signal(str)

    def __init__(self):
        super().__init__()
        self.commands = []
        self.running = False
        self.accept = True
        self.shutdown_calls = 0

    def start(self):
        self.running = True

    def submit(self, command, **arguments):
        self.commands.append((command, arguments))
        return self.accept

    def isRunning(self):
        return self.running

    def shutdown(self, timeout):
        self.shutdown_calls += 1
        self.running = False
        return True


class ControlledWorker(QObject):
    progress = Signal(int, str)
    log = Signal(str)
    result_ready = Signal(dict)
    failed = Signal(str)
    finished = Signal()

    def __init__(self, operation, image, reset, output_dir, parent=None, *, serial=None):
        super().__init__(parent)
        self.operation, self.image, self.reset = operation, image, reset
        self.output_dir, self.serial = Path(output_dir), serial
        self.started = False

    def start(self):
        self.started = True
        self.output_dir.mkdir(parents=True)


def image(path):
    return SimpleNamespace(path=Path(path), format='raw-bin', payload=b'x' * 4096,
                           flash_image=b'f' * 8192, sha256='0123456789abcdef' * 4)


def result(*, boot=0, reset=True):
    return dict(success=True, programmed=True, verified=True, reset_sent=reset,
                application_started=None, boot_mode=boot, boot_pins_valid=True,
                boot_hint=f'BOOT 引脚当前 {boot:02b}；不是 ROM 锁存结果。',
                uid=[1, 2, 3, 4], probe_serial='600107328', target='HPM6264')


class FirmwareUiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = prepare_app([])

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.widgets = []
        self.workers = []
        self.ports = patch('gripper_studio.window.list_ports.comports', return_value=[])
        self.ports.start()

    def tearDown(self):
        for widget in self.widgets:
            dialog = widget._firmware_dialog if isinstance(widget, MainWindow) else widget
            if dialog and dialog.worker:
                worker = dialog.worker
                if isinstance(worker, ControlledWorker):
                    worker.failed.emit('test cleanup')
                    worker.finished.emit()
                else:
                    worker.wait(3000)
                    self.app.processEvents()
            if dialog and dialog.busy:
                dialog.abort_preparation('test cleanup')
            widget.close()
            widget.deleteLater()
        self.app.processEvents()
        self.ports.stop()
        self.temp.cleanup()

    def factory(self, *args, **kwargs):
        worker = ControlledWorker(*args, **kwargs)
        self.workers.append(worker)
        return worker

    def make_window(self, demo=False):
        backend = FakeBackend()
        window = MainWindow(backend=backend, demo=demo, log_root=self.temp.name)
        self.widgets.append(window)
        window.open_firmware()
        dialog = window._firmware_dialog
        dialog.inspector = image
        dialog.worker_factory = self.factory
        return window, backend, dialog

    def choose_image(self, dialog):
        dialog.path_edit.setText(str(Path(self.temp.name) / 'selected.bin'))
        self.assertTrue(dialog.inspect_path())

    def start(self, dialog, backend, operation='probe'):
        dialog.request_operation(operation)
        token = backend.commands[-1][1]['token']
        self.assertEqual(backend.commands[-1][0], 'prepare_firmware')
        backend.firmware_ready.emit(token)
        self.assertEqual(len(self.workers), 1)
        return self.workers[-1], token

    def finish(self, worker, value=None):
        worker.result_ready.emit(value or result())
        worker.finished.emit()
        self.app.processEvents()

    def test_disconnected_entry_preserves_all_eight_pages(self):
        window, backend, dialog = self.make_window()
        self.assertEqual(len(window.pages), 8)
        self.assertEqual(window.stack.count(), 8)
        self.assertTrue(window.firmware_button.isEnabled())
        self.assertTrue(dialog.probe_button.isEnabled())
        self.assertFalse(dialog.program_button.isEnabled())
        self.assertTrue(dialog.reset_check.isChecked())
        self.assertEqual(backend.commands, [])

    def test_file_metadata_and_invalid_replacement_clear_previous_image(self):
        _, _, dialog = self.make_window()
        self.choose_image(dialog)
        self.assertIn('ILM', dialog.format_value.text())
        self.assertIn('4,096', dialog.size_value.text())
        self.assertEqual(dialog.hash_value.text(), '0123456789abcdef' * 4)
        dialog.inspector = lambda path: (_ for _ in ()).throw(ValueError('不支持的镜像'))
        dialog.path_edit.setText('invalid.elf')
        dialog.request_operation('program')
        self.assertIsNone(dialog.image)
        self.assertFalse(dialog.program_button.isEnabled())
        self.assertFalse(dialog.busy)
        self.assertIn('不支持的镜像', dialog.notice.text())
        self.assertEqual(self.workers, [])

    def test_demo_never_prepares_can_or_starts_hardware(self):
        window, backend, dialog = self.make_window(demo=True)
        self.choose_image(dialog)
        dialog.request_operation('probe')
        dialog.request_operation('program')
        self.assertFalse(dialog.probe_button.isEnabled())
        self.assertFalse(dialog.program_button.isEnabled())
        self.assertEqual(backend.commands, [])
        self.assertEqual(self.workers, [])
        self.assertFalse(window._firmware_busy)

    def test_only_matching_fresh_owner_token_starts_worker(self):
        window, backend, dialog = self.make_window()
        backend.snapshot.emit({'connected': True, 'node': 1, 'boot_id': 1})
        self.choose_image(dialog)
        dialog.serial_edit.setText('600107328')
        dialog.request_operation('program')
        token = backend.commands[-1][1]['token']
        self.assertEqual(self.workers, [])
        backend.connection.emit(False, 'a queued old disconnection')
        backend.firmware_ready.emit('old-token')
        self.assertEqual(self.workers, [])
        self.assertFalse(window.connect_button.isEnabled())
        self.assertFalse(dialog.serial_edit.isEnabled())
        dialog.serial_edit.setText('a programmatic later edit')
        window.connect_port('COM6')
        window.dispatch('position', {'continuous': True})
        dialog.request_operation('program')
        backend.snapshot.emit({'connected': True, 'metadata_ready': True, 'node': 1, 'boot_id': 2})
        self.assertEqual(len(backend.commands), 1)
        self.assertFalse(window.pages[2].isEnabled())
        self.assertFalse(window.connect_button.isEnabled())
        backend.firmware_ready.emit(token)
        self.assertEqual(len(self.workers), 1)
        self.assertEqual(self.workers[0].serial, '600107328')
        backend.firmware_ready.emit(token)
        self.assertEqual(len(self.workers), 1)
        self.finish(self.workers[0])

    def test_thread_exit_releases_can_and_success_does_not_claim_app_started(self):
        window, backend, dialog = self.make_window()
        self.choose_image(dialog)
        worker, token = self.start(dialog, backend, 'program')
        worker.progress.emit(65, '正在校验')
        worker.log.emit('readback verified')
        self.assertEqual(dialog.progress_bar.value(), 65)
        self.assertTrue(dialog.folder_button.isEnabled())
        worker.result_ready.emit(result(boot=1))
        self.assertTrue(window._firmware_busy)
        self.assertTrue(dialog.busy)
        self.assertEqual(len(backend.commands), 1)
        worker.finished.emit()
        self.assertFalse(window._firmware_busy)
        self.assertFalse(dialog.busy)
        self.assertEqual(backend.commands[-1], ('release_firmware', {'token': token}))
        self.assertFalse(window.snapshot['connected'])
        self.assertTrue(window.connect_button.isEnabled())
        self.assertIn('BOOT 设为 00', dialog.notice.text())
        self.assertIn('尚未验证', dialog.notice.text())
        dialog.copy_log()
        self.assertIn('readback verified', self.app.clipboard().text())

    def test_no_reset_explicitly_reports_halted_chip(self):
        _, backend, dialog = self.make_window()
        self.choose_image(dialog)
        dialog.reset_check.setChecked(False)
        worker, _ = self.start(dialog, backend, 'program')
        self.assertFalse(worker.reset)
        self.finish(worker, result(reset=False))
        self.assertIn('芯片保持暂停', dialog.notice.text())
        self.assertIn('复位或重新上电', dialog.notice.text())

    def test_failed_prepare_and_late_ready_never_start_worker(self):
        window, backend, dialog = self.make_window()
        dialog.request_operation('probe')
        token = backend.commands[-1][1]['token']
        window._firmware_prepare_timeout()
        self.assertFalse(window._firmware_busy)
        self.assertIn('未启动 J-Link', dialog.notice.text())
        self.assertEqual(backend.commands[-1], ('release_firmware', {'token': token}))
        backend.firmware_ready.emit(token)
        self.assertEqual(self.workers, [])
        backend.accept = False
        backend.snapshot.emit({'connected': True})
        dialog.request_operation('probe')
        self.assertFalse(window._firmware_busy)
        self.assertTrue(window.snapshot['connected'])
        self.assertIn('无法请求断开', dialog.notice.text())
        self.assertEqual(self.workers, [])

    def test_close_waits_for_worker_finish_without_forced_termination(self):
        window, backend, dialog = self.make_window()
        window.show()
        worker, _ = self.start(dialog, backend)
        dialog.reject()
        self.assertTrue(dialog.isVisible())
        window.close()
        self.assertTrue(window.isVisible())
        self.assertEqual(backend.shutdown_calls, 0)
        worker.failed.emit('J-Link 连接失败')
        worker.finished.emit()
        self.app.processEvents()
        self.assertEqual(backend.shutdown_calls, 1)
        self.assertFalse(window.isVisible())
        self.assertIn('J-Link 连接失败', dialog.notice.text())

    def test_uid_strings_and_invalid_boot_pin_mux_are_not_misreported(self):
        _, backend, dialog = self.make_window()
        worker, _ = self.start(dialog, backend)
        value = result(boot=1)
        value.update(uid=['ABCDEF01', '01234567'], boot_pins_valid=False,
                     boot_hint='BOOT 引脚已复用，无法判断启动选择。')
        self.finish(worker, value)
        self.assertIn('ABCDEF01', dialog.uid_value.text())
        self.assertEqual(dialog.boot_value.text(), value['boot_hint'])

    def test_dialog_alignment_at_minimum_size(self):
        _, _, dialog = self.make_window()
        self.choose_image(dialog)
        dialog.resize(880, 720)
        dialog.show()
        self.app.processEvents()
        self.assertEqual(dialog.width(), 880)
        for widget in (dialog.path_edit, dialog.browse_button, dialog.probe_button,
                       dialog.serial_edit, dialog.log_text, dialog.program_button,
                       dialog.hash_value, dialog.close_button):
            rect = widget.rect().translated(widget.mapTo(dialog, QPoint(0, 0)))
            self.assertTrue(dialog.rect().contains(rect), widget.objectName() or type(widget).__name__)
        self.assertGreater(dialog.serial_edit.y(), dialog.probe_button.geometry().bottom())
        self.assertGreater(dialog.uid_value.y(), dialog.serial_edit.geometry().bottom())

    def test_real_qthread_reports_missing_tools_and_cleans_up(self):
        window, backend, dialog = self.make_window()
        dialog.worker_factory = FlashWorker
        with patch('gripper_studio.flashing.resolve_toolchain', side_effect=RuntimeError('找不到 OpenOCD')):
            dialog.request_operation('probe')
            backend.firmware_ready.emit(backend.commands[-1][1]['token'])
            deadline = time.monotonic() + 3
            while dialog.busy and time.monotonic() < deadline:
                QTest.qWait(10)
        self.assertFalse(dialog.busy)
        self.assertIsNone(dialog.worker)
        self.assertFalse(window._firmware_busy)
        self.assertIn('找不到 OpenOCD', dialog.notice.text())

    def test_real_qthread_passes_selected_probe_and_reset_to_engine_off_ui_thread(self):
        window, backend, dialog = self.make_window()
        dialog.worker_factory = FlashWorker
        self.choose_image(dialog)
        dialog.serial_edit.setText('600107328')
        dialog.reset_check.setChecked(False)
        calls = []

        class Engine:
            def __init__(self, tools, output_dir, *, on_progress, on_log, serial):
                calls.append(('engine', tools, serial, threading.get_ident()))
                Path(output_dir).mkdir(parents=True)
                self.progress, self.log = on_progress, on_log

            def program(self, selected, reset=True):
                calls.append(('program', selected, reset))
                self.progress(80, 'fake readback')
                self.log('offline engine completed')
                return result(reset=reset)

        with patch('gripper_studio.flashing.resolve_toolchain', return_value='offline tools'), \
                patch('gripper_studio.flashing.FlashEngine', Engine):
            dialog.request_operation('program')
            backend.firmware_ready.emit(backend.commands[-1][1]['token'])
            deadline = time.monotonic() + 3
            while dialog.busy and time.monotonic() < deadline:
                QTest.qWait(10)
        self.assertFalse(dialog.busy)
        self.assertFalse(window._firmware_busy)
        self.assertEqual(calls[0][1:3], ('offline tools', '600107328'))
        self.assertNotEqual(calls[0][3], threading.get_ident())
        self.assertIs(calls[1][1], dialog.image)
        self.assertFalse(calls[1][2])
        self.assertIn('芯片保持暂停', dialog.notice.text())
        self.assertIn('offline engine completed', dialog.log_text.toPlainText())


if __name__ == '__main__':
    unittest.main()
