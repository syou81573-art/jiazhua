from __future__ import annotations
import time
from PySide6.QtCore import Qt
from PySide6.QtWidgets import (QWidget,QVBoxLayout,QHBoxLayout,QGridLayout,QFrame,
    QLabel,QTabWidget,QComboBox,QTableWidgetItem)
from .widgets import card,heading,label,button,table,MetricCard,Plot,Heatmap,number,stream_valid,show_json

STREAM_KEYS={'IMU':1,'FT':2,'TACT1':3,'TACT2':4,'MOTOR_STATE':7}

def heartbeat(s):
    d=s.get('latest',{}).get('HEARTBEAT',{})
    age=s.get('now_us',time.monotonic_ns()//1000)-d.get('received_us',0)
    return d if s.get('connected') and d and age<1000000 else {}

def fresh(name,s,d):
    cfg=s.get('config',{}).get(STREAM_KEYS.get(name),{})
    rate=cfg.get('value0',83300 if name.startswith('TACT') else 200000)
    age=s.get('now_us',time.monotonic_ns()//1000)-d.get('received_us',0)
    return bool(s.get('connected') and d and age<max(1000000,3e9/max(1,rate)))

def live_valid(name,s):
    d=s.get('latest',{}).get(name,{})
    return fresh(name,s,d) and stream_valid(d)

class OverviewPage(QWidget):
    def __init__(self,parent=None):
        super().__init__(parent); self.snapshot={}
        v=QVBoxLayout(self);v.setContentsMargins(24,22,24,22);v.setSpacing(18)
        heading(v,'运行总览','一个视图，掌握通信、采集与执行状态。')
        hero=QFrame();hero.setObjectName('Hero');hl=QHBoxLayout(hero);hl.setContentsMargins(24,20,24,20)
        titles=QVBoxLayout();titles.addWidget(label('GRIPPER  /  CAN FD WORKBENCH'))
        title=label('二指夹爪 · 实时工作台');title.setStyleSheet('font-size:26px;font-weight:700;');titles.addWidget(title)
        titles.addWidget(label('协议 0x2B    ·    仲裁 1 Mbit/s    ·    数据 5 Mbit/s'))
        hl.addLayout(titles);hl.addStretch();self.hero_state=label('等待连接');self.hero_state.setStyleSheet('font-size:19px;');hl.addWidget(self.hero_state);v.addWidget(hero)
        row=QHBoxLayout();row.setSpacing(14);self.metrics={}
        for name,text,unit in [('IMU','IMU 数据','Hz'),('FT','六维力数据','Hz'),('TACT1','第一指触觉','组/s'),('TACT2','第二指触觉','组/s')]:
            w=MetricCard(text,unit);self.metrics[name]=w;row.addWidget(w)
        v.addLayout(row)
        state,sv=card('设备就绪状态');r=QHBoxLayout();self.ready=[]
        for text in ('IMU','六维力','触觉1阵列','触觉1合力','触觉2阵列','触觉2合力','电机','CAN0'):
            l=label(text);l.setAlignment(Qt.AlignmentFlag.AlignCenter);r.addWidget(l);self.ready.append(l)
        sv.addLayout(r);self.health=label('等待心跳 · —','Muted');sv.addWidget(self.health);v.addWidget(state)
        row=QHBoxLayout();row.setSpacing(16)
        c,cv=card('六维力 · 实时力');self.force_plot=Plot(('Fx','Fy','Fz'),'N');cv.addWidget(self.force_plot);row.addWidget(c,3)
        c,cv=card('电机反馈');self.motor_pos=label('—','Metric');cv.addWidget(self.motor_pos)
        self.motor_detail=label('位置 rad / 速度 rad/s','Muted');cv.addWidget(self.motor_detail)
        self.motor_state=label('等待驱动反馈');cv.addWidget(self.motor_state);cv.addStretch()
        cv.addWidget(button('查看完整反馈',lambda:show_json('电机反馈',self.snapshot.get('latest',{}).get('MOTOR_STATE',{}),self)))
        row.addWidget(c,2);v.addLayout(row)
        self.stats=label('RX —   ·   TX —   ·   解析错误 —   ·   触觉缺组 —','Muted');v.addWidget(self.stats);v.addStretch()

    def apply_snapshot(self,s):
        self.snapshot=s;latest=s.get('latest',{});hb=heartbeat(s);connected=s.get('connected',False)
        for name,w in self.metrics.items():
            d=latest.get(name,{});valid=live_valid(name,s);rate=s.get('rates',{}).get(name)
            if isinstance(rate,dict):rate=rate.get('generation_hz',rate.get('received_hz'))
            w.update_value(number(rate,1),('有效数据' if valid else '源数据无效 / 超时' if d else '等待数据'),valid if d else None)
        ready=hb.get('ready_mask',0);fault=hb.get('fault_mask',0)
        for i,l in enumerate(self.ready):
            bg,fg=('#e0f3eb','#187d62') if ready&(1<<i) else ('#fff0d9','#aa7526') if hb else ('#edf1f5','#8c9ca9')
            l.setStyleSheet(f'background:{bg};color:{fg};border-radius:5px;padding:8px 3px;font-size:11px;')
        self.hero_state.setText('全部就绪' if ready==255 and not fault else '部分源未就绪' if hb else '心跳超时 / 等待设备' if connected else '等待连接')
        self.health.setText(f'运行 {hb.get("uptime_ms",0)/1000:.1f} s    ·    READY 0x{ready:02X}    ·    FAULT 0x{fault:03X}    ·    配置版本 {s.get("revision",0)}' if hb else '等待心跳 · —')
        ft=latest.get('FT',{});self.force_plot.add(ft.get('force') if live_valid('FT',s) and ft.get('valid_mask',0)&7==7 else None)
        m=latest.get('MOTOR_STATE',{});valid=live_valid('MOTOR_STATE',s)
        self.motor_pos.setText(number(m.get('position'))+' rad' if valid and m.get('valid_mask',0)&1 else '—')
        self.motor_detail.setText('速度 '+number(m.get('velocity') if m.get('valid_mask',0)&2 else None)+' rad/s    ·    力矩 '+number(m.get('estimated_torque') if m.get('valid_mask',0)&4 else None)+' N·m' if valid else '位置 / 速度 / 力矩等待有效反馈')
        self.motor_state.setText(('STOP 已确认' if hb.get('stop_confirmed') else 'STOP 未确认')+'    ·    '+('允许控制' if hb.get('control_allowed') else '控制未允许') if hb else '等待驱动反馈')
        c=s.get('counts',{});self.stats.setText(f'RX {c.get("rx",c.get("frames",0)):,}    ·    TX {c.get("tx",c.get("transmitted",0)):,}    ·    解析错误 {c.get("parse_errors",0)}    ·    触觉缺组 {s.get("tactile_drops",0)}')

class SensorsPage(QWidget):
    def __init__(self,parent=None):
        super().__init__(parent);self.snapshot={};self.maps=[];self.source_labels=[]
        v=QVBoxLayout(self);v.setContentsMargins(24,22,24,22);v.setSpacing(16)
        heading(v,'传感器','实时数值、趋势与触觉点阵；无效源明确标记。')
        self.tabs=QTabWidget();v.addWidget(self.tabs)
        self.sensor_widgets={}
        for name,title,axes,units in [('IMU','IMU',('Ax','Ay','Az','Gx','Gy','Gz','温度'),('m/s²',)*3+('rad/s',)*3+('°C',)),('FT','六维力',('Fx','Fy','Fz','Mx','My','Mz'),('N',)*3+('N·m',)*3)]:
            page=QWidget();pv=QVBoxLayout(page);pv.setContentsMargins(0,18,0,0);pv.setSpacing(16)
            c,cv=card();hr=QHBoxLayout();status=label('等待数据','StatusText');hr.addWidget(status);hr.addStretch();hr.addWidget(button('完整字段',lambda checked=False,n=name:show_json(n,self.snapshot.get('latest',{}).get(n,{}),self)));cv.addLayout(hr)
            grid=QGridLayout();grid.setHorizontalSpacing(22);vals=[]
            for i,(axis,unit) in enumerate(zip(axes,units)):
                block=QVBoxLayout();block.addWidget(label(axis+'  /  '+unit,'Muted'));x=label('—','Metric');x.setStyleSheet('font-size:25px;');block.addWidget(x);grid.addLayout(block,i//4,i%4);vals.append(x)
            cv.addLayout(grid);pv.addWidget(c)
            c,cv=card('加速度' if name=='IMU' else '三轴力');p1=Plot(axes[:3],units[0]);cv.addWidget(p1);pv.addWidget(c)
            c,cv=card('角速度' if name=='IMU' else '三轴力矩');p2=Plot(axes[3:6],units[3]);cv.addWidget(p2);pv.addWidget(c)
            self.sensor_widgets[name]=(status,vals,p1,p2);self.tabs.addTab(page,title)
        page=QWidget();pv=QVBoxLayout(page);pv.setContentsMargins(0,18,0,0);pv.setSpacing(14)
        hr=QHBoxLayout();hr.addWidget(label('触觉点阵 · 77点 + 52点 / 指','SectionTitle'));hr.addStretch();hr.addWidget(label('显示分量','Muted'))
        self.axis=QComboBox();self.axis.addItems(['Fx','Fy','Fz']);self.axis.setCurrentIndex(2);self.axis.currentIndexChanged.connect(lambda:self.apply_snapshot(self.snapshot));hr.addWidget(self.axis);pv.addLayout(hr)
        row=QHBoxLayout();row.setSpacing(14)
        for name,title in [('TACT1','第一指'),('TACT2','第二指')]:
            c,cv=card(title);head=QHBoxLayout();head.addWidget(label('原始点值 · counts','Muted'));head.addStretch();head.addWidget(button('完整数据',lambda checked=False,n=name:show_json(n,self.snapshot.get('latest',{}).get(n,{}),self)));cv.addLayout(head)
            columns=QHBoxLayout()
            for module,count,cols,flag_index in [('3025',77,7,0),('2015',52,4,1)]:
                stack=QVBoxLayout();stack.addWidget(label(module+' · '+str(count)+' 点','SectionTitle'));hm=Heatmap(count,cols);stack.addWidget(hm);sl=label('等待源数据','Muted');sl.setWordWrap(True);stack.addWidget(sl);columns.addLayout(stack)
                self.maps.append((name,module,flag_index,hm,sl))
            cv.addLayout(columns);row.addWidget(c)
        pv.addLayout(row);pv.addWidget(label('颜色表示分量大小；点位按索引排列，不代表模组实际几何位置。','Muted'));pv.addStretch();self.tabs.addTab(page,'双指触觉')

    def apply_snapshot(self,s):
        self.snapshot=s;latest=s.get('latest',{})
        for name,(status,vals,p1,p2) in self.sensor_widgets.items():
            d=latest.get(name,{});good=live_valid(name,s);values=d.get('values',[]);mask=d.get('valid_mask',0)
            status.setText(('有效' if good else '源数据无效 / 超时' if d else '等待数据')+f'    ·    seq {d.get("seq","—")}    ·    新样本 {d.get("new_sample_count","—")}    ·    flags 0x{d.get("flags",0):02X}')
            status.setStyleSheet('color:'+('#0f7e70' if good else '#b67927'))
            for i,l in enumerate(vals):l.setText(number(values[i]) if good and i<len(values) and mask&(1<<i) else '—')
            p1.add(values[:3] if good and mask&7==7 else None);p2.add(values[3:6] if good and mask&56==56 else None)
        for name,module,index,hm,sl in self.maps:
            d=latest.get(name,{});flags=d.get('source_flags',[0]*4);f=flags[index] if len(flags)>index else 0
            recent=fresh(name,s,d)
            good=bool(f&1 and not f&(2|8) and recent)
            hm.set_data(d.get('points_'+module,[]),good,self.axis.currentIndex())
            force=d.get('force_'+module);force_flag=flags[index+2] if len(flags)>index+2 else 0
            text=' / '.join(str(x) for x in force) if force and force_flag&1 and not force_flag&(2|8) and recent else '—'
            sl.setText(('阵列有效' if good else '阵列无有效数据')+f' · flags 0x{f:02X}\n合力 Fx/Fy/Fz：{text}')
            sl.setStyleSheet('color:'+('#0f7e70' if good else '#b67927'))
