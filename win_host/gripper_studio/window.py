from __future__ import annotations
import os
from uuid import uuid4
from pathlib import Path
from PySide6.QtCore import Qt,QTimer
from PySide6.QtWidgets import (QMainWindow,QWidget,QFrame,QVBoxLayout,QHBoxLayout,QComboBox,
    QSpinBox,QStackedWidget,QButtonGroup,QScrollArea,QPushButton)
from serial.tools import list_ports
from .backend import Backend
from .catalog import CONFIG_FIELDS
from .widgets import label,button
from .telemetry import OverviewPage,SensorsPage
from .motor import MotorPage
from .management import ConfigPage,DevicePage,DiagnosticsPage
from .monitor import EventsPage,ProtocolPage
from .firmware import FirmwareDialog

PAGE_NAMES=('运行总览','传感器','电机控制','参数配置','设备维护','诊断查询','事件与报文','协议总表')

class MainWindow(QMainWindow):
    def __init__(self,*,demo=False,backend=None,log_root=None):
        super().__init__();self.demo=demo;self.snapshot={};self._read_boot=None;self._connecting=False;self._closing=False
        self._firmware_dialog=None;self._firmware_busy=False;self._firmware_token=None;self._firmware_pending=None
        self._firmware_can_released=False
        self._firmware_prepare_timer=QTimer(self);self._firmware_prepare_timer.setSingleShot(True)
        self._firmware_prepare_timer.timeout.connect(self._firmware_prepare_timeout)
        self.setWindowTitle('Gripper Studio · 二指夹爪 CAN FD 上位机'+(' · 演示模式' if demo else ''))
        self.resize(1440,920);self.setMinimumSize(1180,760)
        self.log_root=Path(log_root or Path(os.environ.get('LOCALAPPDATA',Path.home()))/'GripperStudio'/'logs')
        root=QWidget();self.setCentralWidget(root);row=QHBoxLayout(root);row.setContentsMargins(0,0,0,0);row.setSpacing(0)
        sidebar=QFrame();sidebar.setObjectName('Sidebar');sidebar.setFixedWidth(204);sv=QVBoxLayout(sidebar);sv.setContentsMargins(16,28,16,20);sv.setSpacing(8)
        sv.addWidget(label('GRIPPER','Brand'));sv.addWidget(label('STUDIO  /  0x2B','BrandSub'));sv.addSpacing(28)
        self.nav=QButtonGroup(self);self.nav.setExclusive(True)
        for i,name in enumerate(PAGE_NAMES):
            b=QPushButton(f'{i+1:02d}    {name}');b.setObjectName('NavButton');b.setCheckable(True);self.nav.addButton(b,i);sv.addWidget(b)
        self.nav.button(0).setChecked(True);sv.addStretch()
        self.sidebar_state=label('未连接设备');self.sidebar_state.setWordWrap(True);sv.addWidget(self.sidebar_state)
        sv.addWidget(label('CAN FD  1M / 5M'));sv.addWidget(label('HPM · 二指夹爪'));row.addWidget(sidebar)
        right=QVBoxLayout();right.setSpacing(0);right.setContentsMargins(0,0,0,0);row.addLayout(right,1)
        top=QFrame();top.setObjectName('Topbar');tv=QHBoxLayout(top);tv.setContentsMargins(24,16,24,16);tv.setSpacing(10)
        tv.addWidget(label('串口','Muted'));self.port=QComboBox();self.port.setEditable(True);self.port.setMinimumWidth(170);self.port.setMaximumWidth(270);tv.addWidget(self.port)
        self.refresh_button=button('刷新',self.refresh_ports);tv.addWidget(self.refresh_button)
        tv.addWidget(label('节点','Muted'));self.node=QSpinBox();self.node.setRange(1,31);self.node.setMinimumWidth(65);tv.addWidget(self.node)
        self.connect_button=button('连接设备',self.toggle_connection,'primary');tv.addWidget(self.connect_button)
        tv.addStretch();self.connection_label=label('未连接','Pill');tv.addWidget(self.connection_label)
        self.stop_button=button('■  STOP',lambda:self.dispatch('stop',{}));self.stop_button.setObjectName('EmergencyStop');self.stop_button.setToolTip('向当前节点发送 STOP，取消连续目标');tv.addWidget(self.stop_button);right.addWidget(top)
        self.stack=QStackedWidget();right.addWidget(self.stack,1)
        self.pages=[OverviewPage(),SensorsPage(),MotorPage(),ConfigPage(),DevicePage(),DiagnosticsPage(),EventsPage(),ProtocolPage()]
        firmware_bar=QFrame();firmware_bar.setObjectName('Card');firmware_row=QHBoxLayout(firmware_bar)
        firmware_row.setContentsMargins(18,12,18,12);firmware_row.setSpacing(16)
        firmware_text=label('J-Link 固件更新 · 选择 .bin / .elf，写入并校验','Muted');firmware_text.setWordWrap(True)
        firmware_row.addWidget(firmware_text,1)
        self.firmware_button=button('固件烧录',self.open_firmware,'primary');self.firmware_button.setMinimumWidth(130)
        firmware_row.addWidget(self.firmware_button);self.pages[4].layout().insertWidget(1,firmware_bar)
        for p in self.pages:
            scroll=QScrollArea();scroll.setWidgetResizable(True);scroll.setWidget(p);scroll.setFrameShape(QFrame.Shape.NoFrame);self.stack.addWidget(scroll)
            if hasattr(p,'command'):p.command.connect(self.dispatch)
        self.nav.idClicked.connect(self.select_page)
        foot=QFrame();fl=QHBoxLayout(foot);fl.setContentsMargins(24,8,24,10)
        self.message=label('选择串口并连接，开始接收数据。','Muted');self.message.setWordWrap(True);fl.addWidget(self.message,1)
        self.queue_status=label('协议 0x2B','Muted');fl.addWidget(self.queue_status);right.addWidget(foot)
        self.backend=backend or Backend(self);self.backend.snapshot.connect(self.on_snapshot);self.backend.response.connect(self.on_response)
        self.backend.notice.connect(self.on_notice);self.backend.connection.connect(self.on_connection)
        if hasattr(self.backend,'firmware_ready'):self.backend.firmware_ready.connect(self._firmware_ready)
        self.refresh_ports()
        if not demo:self.backend.start()
        else:
            self.connection_label.setText('演示 · 模拟数据');self.connect_button.setText('演示模式');self.connect_button.setEnabled(False)
            self.port.setEnabled(False);self.node.setEnabled(False);self.refresh_button.setEnabled(False)
            self.on_notice('info','演示模式：数据为模拟值，操作不会发送到设备。')

    def select_page(self,index):
        self.stack.setCurrentIndex(index);self.nav.button(index).setChecked(True)
        if self.snapshot:self.pages[index].apply_snapshot(self.snapshot)

    def refresh_ports(self):
        current=self.port.currentData() or self.port.currentText().split(' · ')[0]
        self.port.clear()
        for p in list_ports.comports():self.port.addItem(f'{p.device} · {p.description}',p.device)
        index=self.port.findData(current)
        if index>=0:self.port.setCurrentIndex(index)
        elif current:self.port.setEditText(current)

    def connect_port(self,port,node=1):
        if self.demo or self._firmware_busy or self._closing:return
        index=self.port.findData(port)
        if index>=0:self.port.setCurrentIndex(index)
        else:self.port.setEditText(port)
        self.node.setValue(node);self.toggle_connection()

    def toggle_connection(self):
        if self.demo or self._connecting or self._firmware_busy or self._closing:return
        if self.snapshot.get('connected'):
            self.backend.submit('disconnect');return
        port=self.port.currentData() if self.port.currentText()==self.port.itemText(self.port.currentIndex()) else None
        port=port or self.port.currentText().split(' · ')[0].strip()
        if not port:self.on_notice('warning','未找到串口，请接入 CAN USB 适配器后刷新。');return
        self._connecting=True;self.connect_button.setEnabled(False);self.connect_button.setText('连接中…')
        self.backend.submit('connect',port=port,node=self.node.value(),log_dir=str(self.log_root))

    def dispatch(self,command,args):
        if self.demo:self.on_notice('info','演示模式：此操作未发送。请关闭演示窗口并连接真实设备。');return
        if self._firmware_busy or self._closing:
            self.on_notice('warning','固件操作期间 CAN 已暂停，请等待操作完成。');return
        if not self.snapshot.get('connected'):
            self.on_notice('warning','请先连接设备。');return
        if not self.backend.submit(command,**args):self.on_notice('error','操作队列已满，请等待当前请求结束。')

    def on_connection(self,connected,text):
        self.snapshot={**self.snapshot,'connected':connected}
        self._connecting=False;self.connect_button.setEnabled(not self._firmware_busy and not self.demo);self.connect_button.setText('断开连接' if connected else '连接设备')
        editable=not connected and not self._firmware_busy and not self.demo
        self.port.setEnabled(editable);self.node.setEnabled(editable);self.refresh_button.setEnabled(editable)
        if not connected:self._read_boot=None
        self.on_notice('info' if connected else 'warning',text)

    def on_notice(self,level,text):
        self.message.setText(text);self.message.setStyleSheet('color:'+('#b33849' if level=='error' else '#aa7526' if level=='warning' else '#60778a'))
        self.pages[6].log(level,text)

    def on_response(self,d):
        status=d.get('status',0);name=d.get('request_command',d.get('name','响应'))
        detail=f' · key 0x{d["key"]:04X}' if 'key'in d else f' · action {d["action"]}' if 'action'in d else ''
        self.pages[6].log('error' if status else 'info',name+detail+' · '+str(d.get('message') or d.get('status_name','OK')))
        if status:self.on_notice('error',name+detail+'：'+str(d.get('message') or d.get('status_name',status)))

    def on_snapshot(self,s):
        self.snapshot=s;connected=s.get('connected',False)
        if not self.demo:
            self.connection_label.setText('已连接' if connected else '未连接');self.node.setValue(s.get('node',self.node.value())) if connected else None
        self.sidebar_state.setText(('模拟数据 · 演示' if self.demo else '设备在线' if connected else '未连接设备')+f'\nNODE {s.get("node",self.node.value()):02d}   ·   BOOT {s.get("boot_id",0):08X}')
        self.queue_status.setText(f'配置 v{s.get("revision",0)}   ·   队列 {s.get("queued",0)}'+('  / 请求中' if s.get('pending') else ''))
        for p in self.pages:p.apply_snapshot(s)
        boot=(s.get('node'),s.get('boot_id'))
        if not self.demo and not self._firmware_busy and not self._closing and connected and s.get('metadata_ready') and self._read_boot!=boot:
            self._read_boot=boot;self.backend.submit('read_all',keys=[f['key'] for f in CONFIG_FIELDS]+[0x30,0x31,0x41,0x46])

    def open_firmware(self):
        if self._closing:return
        if self._firmware_dialog is None:
            dialog=FirmwareDialog(self,demo=self.demo,log_root=self.log_root)
            dialog.operation_requested.connect(self._prepare_firmware)
            dialog.operation_finished.connect(self._firmware_finished)
            self._firmware_dialog=dialog
        self._firmware_dialog.show();self._firmware_dialog.raise_();self._firmware_dialog.activateWindow()

    def _set_firmware_busy(self,busy):
        self._firmware_busy=busy
        connected=bool(self.snapshot.get('connected'))
        self.connect_button.setEnabled(not busy and not self.demo and not self._connecting)
        self.port.setEnabled(not busy and not self.demo and not connected)
        self.node.setEnabled(not busy and not self.demo and not connected)
        self.refresh_button.setEnabled(not busy and not self.demo and not connected)
        self.stop_button.setEnabled(not busy)
        for index in (2,3,4,5):self.pages[index].setEnabled(not busy)

    def _prepare_firmware(self,operation,image,reset,serial=''):
        if self.demo or self._firmware_busy or self._closing:
            self._firmware_dialog.abort_preparation('当前状态无法开始固件操作。');return
        self._set_firmware_busy(True)
        self._firmware_can_released=False
        self._firmware_token=uuid4().hex
        self._firmware_pending=(operation,image,reset,serial)
        if not hasattr(self.backend,'firmware_ready'):
            self._firmware_dialog.abort_preparation('通信后端不支持固件操作，请更新上位机。');return
        if not self.backend.submit('prepare_firmware',token=self._firmware_token):
            self._firmware_dialog.abort_preparation('无法请求断开 CAN，请稍后重试。');return
        self._firmware_prepare_timer.start(10000)

    def _firmware_ready(self,token):
        if token!=self._firmware_token or self._firmware_pending is None or not self._firmware_busy:return
        self._firmware_prepare_timer.stop()
        pending=self._firmware_pending;self._firmware_pending=None
        self._firmware_can_released=True
        self.snapshot={**self.snapshot,'connected':False}
        self._connecting=False;self._read_boot=None
        self.connect_button.setText('连接设备');self.connection_label.setText('未连接')
        self._firmware_dialog.begin_worker(*pending)

    def _firmware_prepare_timeout(self):
        if self._firmware_pending is not None and self._firmware_dialog is not None:
            self._firmware_dialog.abort_preparation('CAN 断开未完成，未启动 J-Link。请检查串口状态后重试。')

    def _firmware_finished(self,success,result):
        self._firmware_prepare_timer.stop()
        token=self._firmware_token
        self._firmware_token=None;self._firmware_pending=None
        if token is not None:self.backend.submit('release_firmware',token=token)
        if self._firmware_can_released:self.snapshot={**self.snapshot,'connected':False}
        self._firmware_can_released=False
        self._connecting=False;self._read_boot=None
        connected=bool(self.snapshot.get('connected'))
        self.connect_button.setText('断开连接' if connected else '连接设备');self.connection_label.setText('已连接' if connected else '未连接')
        self._set_firmware_busy(False)
        self.on_notice('info' if success else 'error',self._firmware_dialog.notice.text())
        if self._closing:QTimer.singleShot(0,self.close)

    def closeEvent(self,event):
        self._closing=True
        if self._firmware_busy:
            self.on_notice('warning','正在等待固件操作完成，完成后将关闭窗口。');event.ignore();return
        if self.backend.isRunning() and not self.backend.shutdown(100):
            event.ignore();QTimer.singleShot(150,self.close)
        else:event.accept()
