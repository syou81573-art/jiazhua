from __future__ import annotations
import math
from PySide6.QtCore import Signal
from PySide6.QtWidgets import (QWidget,QVBoxLayout,QHBoxLayout,QFormLayout,QDoubleSpinBox,
    QSpinBox,QTabWidget,QCheckBox,QTableWidgetItem)
from .widgets import card,heading,label,button,table,number,show_json
from .telemetry import live_valid,heartbeat

class MotorPage(QWidget):
    command=Signal(str,dict)
    def __init__(self,parent=None):
        super().__init__(parent);self.snapshot={};self.inputs={}
        v=QVBoxLayout(self);v.setContentsMargins(24,22,24,22);v.setSpacing(16)
        heading(v,'电机控制','位置与阻抗控制 · 目标使用 rad、rad/s、N·m。')
        top=QHBoxLayout();self.status=label('等待设备状态','StatusText');top.addWidget(self.status);top.addStretch()
        top.addWidget(button('清故障 / 恢复控制',lambda:self.command.emit('action',{'action':3})))
        top.addWidget(button('电机设零',self.set_zero));v.addLayout(top)
        row=QHBoxLayout();row.setSpacing(16)
        c,cv=card('运动目标');self.tabs=QTabWidget();cv.addWidget(self.tabs)
        specs=[('position','位置模式',[('position','目标位置 / rad',0),('velocity','最大速度 / rad/s',.05),('acceleration','加速度 / rad/s²',.1),('deceleration','减速度 / rad/s²',.1)]),('mit','阻抗模式',[('position','目标位置 / rad',0),('velocity','目标速度 / rad/s',0),('kp','位置刚度 Kp',0),('kd','速度阻尼 Kd',0),('torque','前馈力矩 / N·m',0)])]
        for kind,title,fields in specs:
            p=QWidget();form=QFormLayout(p);form.setContentsMargins(4,18,4,18);form.setSpacing(14)
            self.inputs[kind]={}
            for key,text,default in fields:
                w=QDoubleSpinBox();w.setDecimals(5);w.setRange(-100000,100000);w.setSingleStep(.01);w.setValue(default);w.setMinimumWidth(150)
                if key in ('kp','kd','acceleration','deceleration') or kind=='position' and key=='velocity':w.setMinimum(0)
                form.addRow(text,w);self.inputs[kind][key]=w
            self.tabs.addTab(p,title)
        hr=QHBoxLayout();hr.addWidget(label('连续目标发送频率'));self.rate=QSpinBox();self.rate.setRange(10,200);self.rate.setValue(100);self.rate.setSuffix(' Hz');hr.addWidget(self.rate);hr.addStretch();cv.addLayout(hr)
        cv.addWidget(label('单次仅提交一个目标；持续控制使用连续发送。','Muted'))
        hr=QHBoxLayout();hr.addWidget(button('发送一次',lambda:self.send(False)));hr.addWidget(button('开始连续发送',lambda:self.send(True),'primary'));cv.addLayout(hr)
        hr=QHBoxLayout();hr.addWidget(button('停止连续 / STOP',lambda:self.command.emit('stop',{}),'danger'));hr.addWidget(button('广播 STOP',lambda:self.command.emit('stop',{'broadcast':True}),'danger'));cv.addLayout(hr)
        self.error=label('','StatusText');self.error.setWordWrap(True);cv.addWidget(self.error);cv.addStretch();row.addWidget(c,1)
        c,cv=card('实际反馈');self.feedback=table(['物理量','当前值','单位'],8)
        self.feedback_fields=[('position','位置','rad'),('velocity','速度','rad/s'),('estimated_torque','估计力矩','N·m'),('bus_current','母线电流','A'),('bus_voltage','母线电压','V'),('motor_temperature','电机温度','°C'),('driver_temperature','驱动温度','°C'),('tracking_error','跟踪误差','rad')]
        for i,(_,text,unit) in enumerate(self.feedback_fields):
            for j,value in enumerate((text,'—',unit)):self.feedback.setItem(i,j,QTableWidgetItem(value))
        cv.addWidget(self.feedback);self.meta=label('控制模式 —    ·    命令序号 —','Muted');self.meta.setWordWrap(True);cv.addWidget(self.meta)
        cv.addWidget(button('完整反馈字段',lambda:show_json('MOTOR_STATE',self.snapshot.get('latest',{}).get('MOTOR_STATE',{}),self)));row.addWidget(c,1);v.addLayout(row)
        self.caps_text=label('连接后读取设备能力与当前逻辑位置范围。','Muted');self.caps_text.setWordWrap(True);v.addWidget(self.caps_text);v.addStretch()

    def send(self,continuous):
        kind='position' if self.tabs.currentIndex()==0 else 'mit';data={k:w.value() for k,w in self.inputs[kind].items()}
        caps=self.snapshot.get('caps',{});config=self.snapshot.get('config',{})
        try:
            if not self.snapshot.get('connected'):raise ValueError('请先连接设备。')
            if not caps:raise ValueError('请先读取设备能力，再发送运动目标。')
            if not caps.get('control_capabilities',0)&(1 if kind=='position' else 2):raise ValueError('设备未声明支持此控制模式。')
            lo,hi=caps.get('position_min'),caps.get('position_max')
            if lo is not None and hi is not None and not lo<=data['position']<=hi:raise ValueError(f'位置应在 {lo:.5f}～{hi:.5f} rad 内。')
            if config.get(0x21,{}).get('value0'):
                limit=config.get(0x20,{})
                if limit and not limit['value0']<=data['position']<=limit['value1']:raise ValueError('目标位置超出当前软限位。')
            speed=min(caps.get('velocity_max',float('inf')),config.get(0x22,{}).get('value0',float('inf')))
            if abs(data['velocity'])>speed:raise ValueError(f'速度超出设备/配置上限 {speed:g} rad/s。')
            if kind=='position':
                if min(data[k] for k in ('velocity','acceleration','deceleration'))<=0:raise ValueError('位置模式速度、加速度、减速度必须大于0。')
                if max(data['acceleration'],data['deceleration'])>caps.get('acceleration_max',float('inf')):raise ValueError('加/减速度超出设备能力。')
            else:
                for k,limit in [('kp','kp_max'),('kd','kd_max'),('torque','torque_max')]:
                    if abs(data[k])>caps.get(limit,float('inf')):raise ValueError(k+' 超出设备能力。')
            self.error.setText('');data.update(continuous=continuous,rate_hz=self.rate.value());self.command.emit(kind,data)
        except ValueError as exc:self.error.setStyleSheet('color:#b33849');self.error.setText(str(exc))

    def set_zero(self):
        if not self.snapshot.get('caps',{}).get('control_capabilities',0)&4:
            self.error.setText('设备尚未声明支持用户设零，请先读取设备能力。');return
        self.command.emit('action',{'action':1})

    def apply_snapshot(self,s):
        self.snapshot=s;latest=s.get('latest',{});hb=heartbeat(s);m=latest.get('MOTOR_STATE',{});good=live_valid('MOTOR_STATE',s)
        text='连续发送中' if s.get('streaming') else '未连续发送'
        text+=('    ·    '+('允许控制' if hb.get('control_allowed') else '控制未允许')+'    ·    '+('STOP已确认' if hb.get('stop_confirmed') else 'STOP未确认')) if hb else '    ·    心跳超时 / 状态未知'
        self.status.setText(text);self.status.setStyleSheet('color:'+('#107f75' if hb.get('control_allowed') else '#a7772b'))
        for i,(key,_,_) in enumerate(self.feedback_fields):self.feedback.item(i,1).setText(number(m.get(key),5) if good and m.get('valid_mask',0)&(1<<i) else '—')
        self.meta.setText(f'模式 {m.get("control_mode","—")}    ·    命令 seq {m.get("cmd_seq","—")}    ·    轴故障 0x{m.get("axis_fault_mask",0):08X}\n提交时间 {m.get("cmd_submit_us","—")} μs    ·    有效位 0x{m.get("valid_mask",0):02X}')
        c=s.get('caps',{})
        if c:self.caps_text.setText(f'设备能力：位置 {number(c.get("position_min"),5)} ～ {number(c.get("position_max"),5)} rad    ·    最大速度 {number(c.get("velocity_max"))} rad/s    ·    最大力矩 {number(c.get("torque_max"))} N·m')
