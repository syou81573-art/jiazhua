"""J-Link firmware dialog. Hardware work begins only after the CAN owner releases it."""
from __future__ import annotations

from datetime import datetime
import json
from pathlib import Path

from PySide6.QtCore import Qt, QThread, Signal, QUrl
from PySide6.QtGui import QDesktopServices, QFont
from PySide6.QtWidgets import (QApplication, QCheckBox, QDialog, QFileDialog,
    QGridLayout, QHBoxLayout, QLabel, QLineEdit, QPlainTextEdit, QProgressBar,
    QPushButton, QVBoxLayout)

from .widgets import button, card, label


class FlashWorker(QThread):
    progress = Signal(int, str)
    log = Signal(str)
    result_ready = Signal(dict)
    failed = Signal(str)

    def __init__(self, operation, image, reset, output_dir, parent=None, *, serial=None):
        super().__init__(parent)
        self.operation = operation
        self.image = image
        self.reset = reset
        self.output_dir = Path(output_dir)
        self.serial = serial or None

    def run(self):
        try:
            from .flashing import FlashEngine, resolve_toolchain
            self.progress.emit(2, '检查烧录工具')
            tools = resolve_toolchain()
            engine = FlashEngine(tools, self.output_dir,
                                 on_progress=self.progress.emit, on_log=self.log.emit, serial=self.serial)
            result = engine.probe() if self.operation == 'probe' else engine.program(self.image, reset=self.reset)
            self.result_ready.emit(result)
        except Exception as exc:
            self.failed.emit(str(exc) or type(exc).__name__)


class FirmwareDialog(QDialog):
    operation_requested = Signal(str, object, bool, str)
    operation_finished = Signal(bool, dict)

    def __init__(self, parent=None, *, demo=False, log_root=None, inspector=None, worker_factory=None):
        super().__init__(parent)
        self.demo = demo
        self.log_root = Path(log_root or '.')
        self.inspector = inspector
        self.worker_factory = worker_factory or FlashWorker
        self.image = None
        self.worker = None
        self.busy = False
        self.last_output_dir = None
        self.last_result = {}
        self._operation = ''
        self._outcome = False
        self._error = ''
        self.setWindowTitle('固件烧录 · J-Link / HPM6264')
        self.setWindowModality(Qt.WindowModality.WindowModal)
        self.resize(1000, 790)
        self.setMinimumSize(880, 720)
        outer = QVBoxLayout(self)
        outer.setContentsMargins(24, 20, 24, 18)
        outer.setSpacing(10)

        header = QHBoxLayout()
        titles = QVBoxLayout()
        titles.setSpacing(5)
        titles.addWidget(label('固件烧录', 'PageTitle'))
        titles.addWidget(label('HPM6264 夹爪项目 · ILM 固件写入与校验', 'Muted'))
        header.addLayout(titles, 1)
        self.state = label('演示模式' if demo else '等待操作', 'Pill')
        header.addWidget(self.state, 0, Qt.AlignmentFlag.AlignTop)
        outer.addLayout(header)

        image_card, image_layout = card('01  选择固件')
        image_layout.setContentsMargins(18, 12, 18, 12)
        image_layout.setSpacing(8)
        file_row = QHBoxLayout()
        file_row.setSpacing(10)
        self.path_edit = QLineEdit()
        self.path_edit.setPlaceholderText('选择本项目的 .bin 或 .elf 固件文件')
        self.path_edit.setAccessibleName('固件文件路径')
        self.path_edit.editingFinished.connect(self.inspect_path)
        self.browse_button = button('选择文件…', self.browse)
        self.browse_button.setMinimumWidth(112)
        file_row.addWidget(self.path_edit, 1)
        file_row.addWidget(self.browse_button)
        image_layout.addLayout(file_row)
        metadata = QGridLayout()
        metadata.setHorizontalSpacing(18)
        metadata.setVerticalSpacing(8)
        self.format_value = label('—')
        self.size_value = label('—')
        self.hash_value = label('—')
        self.hash_value.setFont(QFont('Consolas', 10))
        self.hash_value.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        self.hash_value.setWordWrap(True)
        self.hash_value.setMinimumWidth(0)
        metadata.addWidget(label('文件格式', 'Muted'), 0, 0)
        metadata.addWidget(self.format_value, 0, 1)
        metadata.addWidget(label('固件大小', 'Muted'), 0, 2)
        metadata.addWidget(self.size_value, 0, 3)
        metadata.addWidget(label('镜像 SHA-256', 'Muted'), 1, 0)
        metadata.addWidget(self.hash_value, 1, 1, 1, 3)
        metadata.setColumnStretch(1, 1)
        metadata.setColumnStretch(3, 1)
        image_layout.addLayout(metadata)
        outer.addWidget(image_card)

        target_card, target_layout = card('02  设备与启动')
        target_layout.setContentsMargins(18, 12, 18, 12)
        target_layout.setSpacing(8)
        target_row = QHBoxLayout()
        target_row.setSpacing(16)
        self.target_value = label('HPM6264 · 尚未检测 J-Link')
        self.target_value.setWordWrap(True)
        target_row.addWidget(self.target_value, 1)
        self.probe_button = button('检测 J-Link', lambda: self.request_operation('probe'))
        self.probe_button.setMinimumWidth(136)
        target_row.addWidget(self.probe_button)
        target_layout.addLayout(target_row)
        serial_row = QHBoxLayout()
        serial_row.setSpacing(12)
        serial_row.addWidget(label('J-Link 序列号', 'Muted'))
        self.serial_edit = QLineEdit()
        self.serial_edit.setPlaceholderText('留空：自动选择唯一探针')
        self.serial_edit.setAccessibleName('J-Link 序列号')
        self.serial_edit.setToolTip('连接多台 J-Link 时，填写需要使用的探针序列号。')
        serial_row.addWidget(self.serial_edit, 1)
        target_layout.addLayout(serial_row)
        self.uid_value = label('芯片 UID  —', 'Muted')
        self.uid_value.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        self.uid_value.setWordWrap(True)
        target_layout.addWidget(self.uid_value)
        self.boot_value = label('Flash 自动启动请使用 BOOT 00；检测显示当前引脚电平。01 / 10 可写入，写入成功不代表应用已启动。', 'Muted')
        self.boot_value.setWordWrap(True)
        target_layout.addWidget(self.boot_value)
        self.reset_check = QCheckBox('烧录完成后复位设备')
        self.reset_check.setChecked(True)
        target_layout.addWidget(self.reset_check)
        outer.addWidget(target_card)

        progress_row = QHBoxLayout()
        self.stage = label('选择固件后点击开始烧录。', 'SectionTitle')
        self.stage.setWordWrap(True)
        progress_row.addWidget(self.stage, 1)
        self.percent = label('0%', 'Muted')
        progress_row.addWidget(self.percent)
        outer.addLayout(progress_row)
        self.progress_bar = QProgressBar()
        self.progress_bar.setRange(0, 100)
        self.progress_bar.setValue(0)
        self.progress_bar.setTextVisible(False)
        self.progress_bar.setFixedHeight(9)
        self.progress_bar.setStyleSheet('QProgressBar {border: 0; border-radius: 4px; background: #dce7ed;} QProgressBar::chunk {border-radius: 4px; background: #119487;}')
        outer.addWidget(self.progress_bar)
        self.notice = label('操作前自动停止连续目标并断开 CAN；结束后可手动重新连接。', 'Muted')
        self.notice.setWordWrap(True)
        outer.addWidget(self.notice)

        log_header = QHBoxLayout()
        log_header.addWidget(label('执行记录', 'SectionTitle'), 1)
        self.copy_button = button('复制日志', self.copy_log)
        self.folder_button = button('打开记录文件夹', self.open_log_folder)
        self.folder_button.setEnabled(False)
        log_header.addWidget(self.copy_button)
        log_header.addWidget(self.folder_button)
        outer.addLayout(log_header)
        self.log_text = QPlainTextEdit()
        self.log_text.setReadOnly(True)
        self.log_text.setFont(QFont('Consolas', 10))
        self.log_text.setMinimumHeight(90)
        self.log_text.setMaximumBlockCount(3000)
        self.log_text.setPlaceholderText('检测结果、烧录进度和校验结果会显示在这里。')
        outer.addWidget(self.log_text, 1)
        footer = QHBoxLayout()
        footer.addStretch()
        self.close_button = button('关闭', self.reject)
        self.close_button.setMinimumWidth(100)
        self.program_button = button('开始烧录', lambda: self.request_operation('program'), 'primary')
        self.program_button.setMinimumWidth(176)
        footer.addWidget(self.close_button)
        footer.addWidget(self.program_button)
        outer.addLayout(footer)
        if demo:
            self.notice.setText('演示模式：可查看界面与固件信息，检测和烧录不会访问硬件。')
        self._update_actions()

    def _update_actions(self):
        self.path_edit.setEnabled(not self.busy)
        self.browse_button.setEnabled(not self.busy)
        self.reset_check.setEnabled(not self.busy)
        self.serial_edit.setEnabled(not self.busy)
        self.probe_button.setEnabled(not self.busy and not self.demo)
        self.program_button.setEnabled(not self.busy and not self.demo and self.image is not None)
        self.close_button.setEnabled(not self.busy)
        self.folder_button.setEnabled(self.last_output_dir is not None and self.last_output_dir.is_dir())

    def browse(self):
        path, _ = QFileDialog.getOpenFileName(self, '选择 HPM 固件', self.path_edit.text(),
                                             '固件文件 (*.bin *.elf);;所有文件 (*)')
        if path:
            self.path_edit.setText(path)
            self.inspect_path()

    def inspect_path(self):
        if self.busy:
            return False
        self.image = None
        self.format_value.setText('—')
        self.size_value.setText('—')
        self.hash_value.setText('—')
        path = self.path_edit.text().strip()
        if not path:
            self._update_actions()
            return False
        try:
            if self.inspector is None:
                from .flashing import inspect_firmware
                inspector = inspect_firmware
            else:
                inspector = self.inspector
            self.image = inspector(path)
            image_format = str(self.image.format)
            friendly = {'elf': 'ELF · ILM 程序', 'elf32': 'ELF32 · ILM 程序', 'elf32-riscv': 'ELF32 · ILM 程序',
                        'raw-bin': 'BIN · ILM 裸镜像', 'boot-bin': 'BIN · Flash 启动镜像',
                        'raw_bin': 'BIN · ILM 裸镜像', 'raw': 'BIN · ILM 裸镜像',
                        'boot_bin': 'BIN · Flash 启动镜像', 'boot': 'BIN · Flash 启动镜像'}
            self.format_value.setText(friendly.get(image_format.lower(), image_format + ' · HPM6264 ILM'))
            self.format_value.setWordWrap(True)
            self.size_value.setText(f'{len(self.image.payload):,} B  ·  烧录镜像 {len(self.image.flash_image):,} B')
            self.hash_value.setText(self.image.sha256)
            self.stage.setText('固件已就绪')
            self.notice.setText('点击开始烧录，将自动断开 CAN 并写入选中的固件。' if not self.demo else '演示模式：检测和烧录不会访问硬件。')
            self.notice.setStyleSheet('')
        except Exception as exc:
            self.show_error(f'固件检查失败：{exc}')
        self._update_actions()
        return self.image is not None

    def request_operation(self, operation):
        if self.busy or self.demo or operation not in ('probe', 'program'):
            return
        # Re-read the selected file so a changed path or replaced file cannot use stale bytes.
        if operation == 'program' and not self.inspect_path():
            return
        self.busy = True
        self._operation = operation
        self._outcome = False
        self._error = ''
        self.last_result = {}
        self.state.setText('准备连接')
        self.stage.setText('正在停止连续目标并断开 CAN…')
        self.progress_bar.setValue(0)
        self.percent.setText('0%')
        self.notice.setStyleSheet('')
        self.notice.setText('等待 CAN 通信线程确认断开。')
        self.append_log('\n' + datetime.now().strftime('%Y-%m-%d %H:%M:%S') + ('  检测 J-Link' if operation == 'probe' else '  开始烧录'))
        self._update_actions()
        self.operation_requested.emit(operation, self.image, self.reset_check.isChecked(), self.serial_edit.text().strip())

    def begin_worker(self, operation, image, reset, serial=''):
        if not self.busy or self.worker is not None or self.demo:
            return
        self.last_output_dir = self.log_root / ('firmware_' + datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
        self.state.setText('检测中' if operation == 'probe' else '烧录中')
        self.notice.setText('CAN 已断开。请等待本次操作完成。')
        try:
            self.worker = self.worker_factory(operation, image, reset, self.last_output_dir, self, serial=serial or None)
            self.worker.progress.connect(self.on_progress)
            self.worker.log.connect(self.append_log)
            self.worker.result_ready.connect(self.on_result)
            self.worker.failed.connect(self.on_failure)
            self.worker.finished.connect(self._worker_finished)
            self.worker.start()
        except Exception as exc:
            self.worker = None
            self.abort_preparation(str(exc))

    def on_progress(self, value, message):
        value = min(100, max(0, int(value)))
        self.progress_bar.setValue(value)
        self.percent.setText(f'{value}%')
        self.stage.setText(message)
        self._update_actions()

    def append_log(self, text):
        self.log_text.appendPlainText(str(text).rstrip('\r\n'))

    def on_result(self, result):
        self.last_result = dict(result)
        self._outcome = True
        self.target_value.setText(f"{result.get('target', 'HPM6264')} · J-Link {result.get('probe_serial', '已连接')}")
        uid = result.get('uid_hex') or ' '.join(f'{value:08X}' if isinstance(value, int) else str(value)
                                              for value in result.get('uid', [])) or '—'
        self.uid_value.setText('芯片 UID  ' + str(uid))
        mode = result.get('boot_mode')
        if result.get('boot_hint'):
            self.boot_value.setText(str(result['boot_hint']))
        elif isinstance(mode, int) and result.get('boot_pins_valid', False):
            self.boot_value.setText(f"BOOT 引脚当前 {mode:02b} · {result.get('boot_mode_name', '启动选择')} · 当前电平，不是 ROM 锁存结果")
        self.append_log(json.dumps(result, ensure_ascii=False, indent=2, default=str))

    def on_failure(self, message):
        self._outcome = False
        self._error = message
        self.append_log('失败：' + message)

    def _worker_finished(self):
        worker = self.worker
        self.worker = None
        if worker is not None:
            worker.deleteLater()
        self.busy = False
        if self._outcome:
            self.progress_bar.setValue(100)
            self.percent.setText('100%')
            self.state.setText('检测完成' if self._operation == 'probe' else '烧录完成')
            self.stage.setText('J-Link 与芯片连接正常' if self._operation == 'probe' else '固件写入与回读校验完成')
            if self._operation == 'probe':
                self.notice.setText('检测完成。CAN 保持断开，可继续烧录或关闭后手动重连。')
            else:
                reset_sent = self.last_result.get('reset_sent', self.last_result.get('software_reset', False))
                reset_text = '已发送复位。' if reset_sent else '未复位，芯片保持暂停；复位或重新上电后运行。'
                mode = self.last_result.get('boot_mode')
                hint = ('请将 BOOT 设为 00 后复位。' if self.last_result.get('boot_pins_valid', False) and mode not in (None, 0)
                        else '请手动重连 CAN，确认心跳与传感器数据。' if reset_sent else '')
                self.notice.setText(reset_text + hint + ' 应用运行状态尚未验证。')
        else:
            self.state.setText('操作未完成')
            self.show_error(self._error or '操作未返回结果，请查看日志。')
        self._update_actions()
        self.operation_finished.emit(self._outcome, self.last_result)

    def abort_preparation(self, message):
        if self.worker is not None:
            return
        self._outcome = False
        self._error = message
        self._worker_finished()

    def show_error(self, message):
        self.stage.setText('请检查后重试')
        self.notice.setText(message)
        self.notice.setStyleSheet('color: #b33849;')

    def copy_log(self):
        QApplication.clipboard().setText(self.log_text.toPlainText())

    def open_log_folder(self):
        if self.last_output_dir is not None and self.last_output_dir.is_dir():
            QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.last_output_dir.resolve())))

    def done(self, result):
        if self.busy:
            return
        super().done(result)

    def reject(self):
        if not self.busy:
            super().reject()

    def closeEvent(self, event):
        if self.busy:
            self.notice.setText('操作进行中，请等待结束后关闭。')
            event.ignore()
        else:
            event.accept()
