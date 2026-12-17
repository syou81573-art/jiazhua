from __future__ import annotations
import json
from datetime import datetime
from pathlib import Path
from PySide6.QtCore import Qt, QUrl
from PySide6.QtGui import QDesktopServices
from PySide6.QtWidgets import (QWidget,QVBoxLayout,QHBoxLayout,QLineEdit,QComboBox,
    QTabWidget,QPlainTextEdit,QTableWidgetItem,QFileDialog,QHeaderView)
from .widgets import heading,label,button,table,show_json
from .catalog import CAN_MESSAGES


class EventsPage(QWidget):
    def __init__(self,parent=None):
        super().__init__(parent);self.snapshot={};self.paused=False;self.shown_frames=[];self.shown_events=[]
        v=QVBoxLayout(self);v.setContentsMargins(24,22,24,22);v.setSpacing(16)
        heading(v,'事件与报文','原始收发全量落盘；界面显示最近报文与事件。')
        row=QHBoxLayout();self.path=label('连接后自动记录会话日志','Muted');self.path.setWordWrap(True);row.addWidget(self.path,1)
        row.addWidget(button('打开日志目录',self.open_logs));row.addWidget(button('导出当前快照',self.export_snapshot));v.addLayout(row)
        tabs=QTabWidget();v.addWidget(tabs)
        p=QWidget();pv=QVBoxLayout(p);pv.setContentsMargins(0,16,0,0)
        self.event_table=table(['设备时间 / μs','事件码','源','级别','累计次数','detail0']);pv.addWidget(self.event_table)
        self.event_table.cellDoubleClicked.connect(lambda r,c:show_json('EVENT',self.shown_events[r],self))
        pv.addWidget(label('显示所有已收到的事件；未触发的事件不会被当作已验证。','Muted'));tabs.addTab(p,'设备事件')
        p=QWidget();pv=QVBoxLayout(p);pv.setContentsMargins(0,16,0,0);row=QHBoxLayout()
        self.filter=QLineEdit();self.filter.setPlaceholderText('筛选 ID / 报文名 / 十六进制数据');self.filter.textChanged.connect(self.refresh_frames);row.addWidget(self.filter,1)
        self.direction=QComboBox();self.direction.addItems(['全部方向','RX','TX']);self.direction.currentIndexChanged.connect(self.refresh_frames);row.addWidget(self.direction)
        self.pause=button('暂停显示',self.toggle_pause);row.addWidget(self.pause);pv.addLayout(row)
        self.frames=table(['方向','ID','报文','长度','原始数据 / HEX']);self.frames.horizontalHeader().setSectionResizeMode(4,QHeaderView.ResizeMode.Stretch)
        for i,w in enumerate((60,85,130,60)):self.frames.horizontalHeader().setSectionResizeMode(i,QHeaderView.ResizeMode.Fixed);self.frames.setColumnWidth(i,w)
        self.frames.cellDoubleClicked.connect(lambda r,c:show_json('CAN 帧',self.shown_frames[r],self));pv.addWidget(self.frames)
        pv.addWidget(label('最近 80 帧 · 双击查看完整字段 · 暂停显示不影响采集与日志。','Muted'));tabs.addTab(p,'原始报文')
        self.operations=QPlainTextEdit();self.operations.setReadOnly(True);self.operations.setMaximumBlockCount(500);tabs.addTab(self.operations,'操作记录')

    def log(self,level,text):
        self.operations.appendPlainText(f'{datetime.now():%H:%M:%S}  [{level.upper()}]  {text}')

    def toggle_pause(self):
        self.paused=not self.paused;self.pause.setText('继续显示' if self.paused else '暂停显示')
        if not self.paused:self.refresh_frames()

    def open_logs(self):
        path=self.snapshot.get('log_dir')
        if path:QDesktopServices.openUrl(QUrl.fromLocalFile(path))

    def export_snapshot(self):
        path,_=QFileDialog.getSaveFileName(self,'导出完整快照','gripper_snapshot.json','JSON (*.json)')
        if path:
            try:Path(path).write_text(json.dumps(self.snapshot,ensure_ascii=False,indent=2,default=str),encoding='utf-8');self.log('info','快照已导出：'+path)
            except OSError as exc:self.log('error',str(exc))

    def refresh_frames(self,*args):
        if self.paused:return
        query=self.filter.text().strip().lower();direction=self.direction.currentText()
        self.shown_frames=[f for f in reversed(self.snapshot.get('recent_frames',[]))
            if (direction=='全部方向' or f['direction']==direction) and
            (not query or query in f'{f["id"]:03x} {f.get("name","")} {f["raw"]}'.lower())]
        self.frames.setRowCount(len(self.shown_frames))
        for r,f in enumerate(self.shown_frames):
            for c,x in enumerate((f['direction'],f'0x{f["id"]:03X}',f.get('name',''),f['length'],f['raw'].upper())):
                item=QTableWidgetItem(str(x));item.setToolTip(str(x));self.frames.setItem(r,c,item)

    def apply_snapshot(self,s):
        self.snapshot=s;self.path.setText(s.get('log_dir') or '连接后自动记录会话日志')
        if not self.isVisible():return
        events=list(reversed(s.get('recent_events',[])))
        if events!=self.shown_events:
            self.shown_events=events;self.event_table.setRowCount(len(events))
            for r,e in enumerate(events):
                for c,x in enumerate((e.get('time_us','—'),f'0x{e.get("event_code",0):04X}',e.get('source'),e.get('severity'),e.get('counter'),f'0x{e.get("detail0",0):08X}')):
                    self.event_table.setItem(r,c,QTableWidgetItem(str(x)))
        self.refresh_frames()


class ProtocolPage(QWidget):
    def __init__(self,parent=None):
        super().__init__(parent);self.node=None
        v=QVBoxLayout(self);v.setContentsMargins(24,22,24,22);v.setSpacing(16)
        heading(v,'协议总表','22 类 CAN ID · 12 个可写参数 · 184 个读取项 · 6 个维护动作')
        self.info=label('标准 11-bit ID = BASE + 节点号；广播 STOP 使用 0x000。','Muted');v.addWidget(self.info)
        self.grid=table(['BASE','当前 CAN ID','报文','方向','字节','功能'],len(CAN_MESSAGES));v.addWidget(self.grid)
        widths=(75,105,150,95,55)
        for i,w in enumerate(widths):self.grid.horizontalHeader().setSectionResizeMode(i,QHeaderView.ResizeMode.Fixed);self.grid.setColumnWidth(i,w)
        self.apply_snapshot({'node':1})

    def apply_snapshot(self,s):
        node=s.get('node',1)
        if node==self.node:return
        self.node=node
        for r,d in enumerate(CAN_MESSAGES):
            for c,x in enumerate((f'0x{d["base"]:03X}',f'0x{d["base"]+node:03X}',d['name'],d['direction'],d['length'],d['purpose'])):
                item=QTableWidgetItem(str(x));item.setToolTip(str(x));self.grid.setItem(r,c,item)

