from __future__ import annotations
import json
import math
from collections import deque
from PySide6.QtCore import Qt, QRectF, QPointF
from PySide6.QtGui import QColor, QPainter, QPainterPath, QPen, QFont
from PySide6.QtWidgets import (QWidget, QFrame, QLabel, QVBoxLayout, QHBoxLayout,
    QPushButton, QDialog, QPlainTextEdit, QTableWidget, QHeaderView, QAbstractItemView)

TEAL = '#0f9b89'
COLORS = ('#0e9c89', '#4c82d7', '#e2a040', '#b278c5', '#db6577', '#759d55')

def label(text, name=None):
    w = QLabel(text)
    if name: w.setObjectName(name)
    return w

def button(text, callback=None, kind=None):
    b = QPushButton(text)
    if kind: b.setProperty('kind', kind)
    if callback: b.clicked.connect(callback)
    return b

def card(title=None):
    w = QFrame(); w.setObjectName('Card')
    layout = QVBoxLayout(w); layout.setContentsMargins(20, 18, 20, 18); layout.setSpacing(12)
    if title: layout.addWidget(label(title, 'SectionTitle'))
    return w, layout

def heading(layout, title, subtitle):
    layout.addWidget(label(title, 'PageTitle'))
    l = label(subtitle, 'Muted'); l.setWordWrap(True); layout.addWidget(l)

def table(headers, rows=0):
    t = QTableWidget(rows, len(headers)); t.setHorizontalHeaderLabels(headers)
    t.verticalHeader().setVisible(False); t.verticalHeader().setDefaultSectionSize(38)
    t.setAlternatingRowColors(True); t.setShowGrid(False)
    t.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
    t.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
    t.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeMode.Stretch)
    return t

def show_json(title, data, parent=None):
    d = QDialog(parent); d.setWindowTitle(title); d.resize(850, 620)
    v = QVBoxLayout(d); v.setContentsMargins(22, 22, 22, 22)
    heading(v, title, '完整解码字段 · 可选中复制')
    text = QPlainTextEdit(); text.setReadOnly(True)
    text.setPlainText(json.dumps(data, ensure_ascii=False, indent=2, default=str))
    text.setFont(QFont('Consolas', 11)); v.addWidget(text)
    v.addWidget(button('关闭', d.accept)); d.exec()

def number(v, digits=3):
    return f'{v:.{digits}f}' if isinstance(v, (int, float)) and math.isfinite(v) else '—'

def stream_valid(d):
    return bool(d and d.get('flags', 0) & 1 and not d.get('flags', 0) & (2 | 8))

class MetricCard(QFrame):
    def __init__(self, title, unit='', parent=None):
        super().__init__(parent); self.setObjectName('Card')
        v = QVBoxLayout(self); v.setContentsMargins(18, 16, 18, 16); v.setSpacing(8)
        v.addWidget(label(title, 'Muted'))
        row = QHBoxLayout(); self.value = label('—', 'Metric'); row.addWidget(self.value)
        row.addStretch(); row.addWidget(label(unit, 'Muted'), 0, Qt.AlignmentFlag.AlignBottom)
        v.addLayout(row); self.detail = label('等待数据', 'Muted'); v.addWidget(self.detail)
        self.setMinimumHeight(125)

    def update_value(self, value, detail='', valid=None):
        self.value.setText(str(value)); self.detail.setText(detail)
        color = '#0f7e70' if valid else '#b67927' if valid is False else '#728497'
        self.detail.setStyleSheet('color:'+color)

class Plot(QWidget):
    """Small bounded live plot. Painting is decoupled from the CAN receive rate."""
    def __init__(self, names=('X', 'Y', 'Z'), unit='', parent=None):
        super().__init__(parent); self.names = names; self.unit = unit
        self.samples = deque(maxlen=240); self.setMinimumHeight(150)

    def add(self, values):
        if values is None: self.samples.append(None)
        elif all(isinstance(v, (int,float)) and math.isfinite(v) for v in values):
            self.samples.append(tuple(values))
        self.update()

    def clear(self): self.samples.clear(); self.update()

    def paintEvent(self, event):
        p = QPainter(self); p.setRenderHint(QPainter.RenderHint.Antialiasing)
        w, h = self.width(), self.height(); rect = QRectF(52, 28, max(20, w-70), max(20, h-50))
        p.setFont(QFont('Segoe UI', 9)); p.setPen(QColor('#7f92a4'))
        p.drawText(0, 16, self.unit)
        for i, name in enumerate(self.names):
            p.setPen(QPen(QColor(COLORS[i % len(COLORS)]), 3)); x=75+i*95
            p.drawLine(x, 11, x+15, 11); p.setPen(QColor('#587084')); p.drawText(x+22, 16, name)
        values = [v for row in self.samples if row is not None for v in row]
        low, high = (min(values), max(values)) if values else (-1, 1)
        padding = max((high-low)*.15, abs(high)*.03, .05); low-=padding; high+=padding
        for i in range(5):
            y=rect.top()+rect.height()*i/4
            p.setPen(QPen(QColor('#e9eef3'), 1)); p.drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y))
            p.setPen(QColor('#8191a0')); p.drawText(QRectF(0,y-9,44,18), Qt.AlignmentFlag.AlignRight|Qt.AlignmentFlag.AlignVCenter, f'{high-(high-low)*i/4:.2f}')
        if not values:
            p.setPen(QColor('#99a8b6')); p.drawText(rect, Qt.AlignmentFlag.AlignCenter, '等待有效数据'); return
        for j in range(len(self.names)):
            path = QPainterPath(); active = False
            for i, row in enumerate(self.samples):
                if row is None or j >= len(row): active=False; continue
                x=rect.left()+rect.width()*i/239; y=rect.bottom()-(row[j]-low)/(high-low)*rect.height()
                if active: path.lineTo(x,y)
                else: path.moveTo(x,y); active=True
            p.setPen(QPen(QColor(COLORS[j % len(COLORS)]), 1.8)); p.drawPath(path)

class Heatmap(QWidget):
    def __init__(self, count, columns, parent=None):
        super().__init__(parent); self.count=count; self.columns=columns
        self.points=[]; self.valid=False; self.axis=2; self.cells=[]
        self.setMinimumSize(170, 285); self.setMouseTracking(True)

    def set_data(self, points, valid, axis=2):
        self.points=points or []; self.valid=valid; self.axis=axis; self.update()

    def paintEvent(self, event):
        p=QPainter(self); p.setRenderHint(QPainter.RenderHint.Antialiasing)
        rows=math.ceil(self.count/self.columns); size=min((self.width()-24)/self.columns,(self.height()-32)/rows)
        left=(self.width()-size*self.columns)/2; top=8; self.cells=[]
        for i in range(self.count):
            value=self.points[i][self.axis] if i<len(self.points) and self.valid else None
            r=QRectF(left+(i%self.columns)*size+2,top+(i//self.columns)*size+2,size-4,size-4)
            if value is None: color=QColor('#e9eef3')
            else:
                intensity=min(abs(value)/(255 if self.axis==2 else 128),1)
                base=QColor('#17a28d') if self.axis==2 or value>=0 else QColor('#5886d0')
                color=QColor(round(232+(base.red()-232)*intensity),round(244+(base.green()-244)*intensity),round(240+(base.blue()-240)*intensity))
            p.setBrush(color); p.setPen(Qt.PenStyle.NoPen); p.drawRoundedRect(r,3,3); self.cells.append(r)
            if size>23:
                p.setFont(QFont('Segoe UI',7)); p.setPen(QColor('#50776f') if value is not None else QColor('#a1afba'))
                p.drawText(r,Qt.AlignmentFlag.AlignCenter,str(i+1))
        p.setPen(QColor('#8a9ba9')); p.setFont(QFont('Microsoft YaHei UI',9))
        p.drawText(QRectF(0,self.height()-22,self.width(),20),Qt.AlignmentFlag.AlignCenter,'按点序排布 · 悬停查看三轴值')

    def mouseMoveEvent(self,event):
        for i,r in enumerate(self.cells):
            if r.contains(event.position()):
                value=self.points[i] if i<len(self.points) else None
                self.setToolTip(f'点 {i+1}  Fx / Fy / Fz = {value}\n'+('有效' if self.valid else '无有效源数据'));return
        self.setToolTip('')
