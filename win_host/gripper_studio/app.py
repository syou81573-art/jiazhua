from __future__ import annotations
import argparse,json,sys,time
from pathlib import Path
from PySide6.QtCore import Qt,QTimer,QRectF
from PySide6.QtGui import QFont,QFontDatabase,QIcon,QPixmap,QPainter,QColor,QPen
from PySide6.QtWidgets import QApplication
from .theme import STYLE
from .window import MainWindow,PAGE_NAMES

def app_icon():
    pix=QPixmap(128,128);pix.fill(Qt.GlobalColor.transparent)
    p=QPainter(pix);p.setRenderHint(QPainter.RenderHint.Antialiasing)
    p.setBrush(QColor('#17394b'));p.setPen(Qt.PenStyle.NoPen);p.drawRoundedRect(QRectF(0,0,128,128),25,25)
    p.setPen(QPen(QColor('#68dbc6'),12,Qt.PenStyle.SolidLine,Qt.PenCapStyle.RoundCap,Qt.PenJoinStyle.RoundJoin))
    p.drawLine(38,31,38,83);p.drawLine(38,83,53,98);p.drawLine(90,31,90,83);p.drawLine(90,83,75,98)
    p.setPen(QPen(QColor('#ffffff'),8,Qt.PenStyle.SolidLine,Qt.PenCapStyle.RoundCap));p.drawLine(51,32,77,32);p.end()
    return QIcon(pix)

def prepare_app(argv=None):
    app=QApplication.instance() or QApplication(argv or sys.argv)
    app.setApplicationName('Gripper Studio');app.setOrganizationName('GripperStudio');app.setStyle('Fusion')
    for path in ('C:/Windows/Fonts/msyh.ttc','C:/Windows/Fonts/segoeui.ttf'):
        if Path(path).exists():QFontDatabase.addApplicationFont(path)
    app.setFont(QFont('Microsoft YaHei UI',10));app.setStyleSheet(STYLE);app.setWindowIcon(app_icon())
    return app

def main():
    parser=argparse.ArgumentParser(description='Gripper Studio · CAN FD 0x2B Windows host')
    parser.add_argument('--demo',action='store_true',help='Display-only synthetic data; no hardware connection')
    parser.add_argument('--connect',metavar='COM6');parser.add_argument('--node',type=int,default=1)
    parser.add_argument('--page',type=int,default=0,choices=range(8));parser.add_argument('--screenshot',type=Path)
    parser.add_argument('--capture-all',type=Path);parser.add_argument('--quit-after',type=float,default=0)
    parser.add_argument('--snapshot',type=Path,help='Save final decoded state on timed exit')
    parser.add_argument('--log-dir',type=Path,help='Override session log root')
    args=parser.parse_args();app=prepare_app();window=MainWindow(demo=args.demo,log_root=args.log_dir);window.setWindowIcon(app.windowIcon());window.select_page(args.page);window.show()
    if args.demo:
        from .demo import snapshot
        start=time.monotonic();timer=QTimer(window);timer.setInterval(100)
        timer.timeout.connect(lambda:window.on_snapshot(snapshot(time.monotonic()-start+24)))
        # Seed a visible trend for the display-only preview.
        for i in range(240):window.on_snapshot(snapshot(i/10))
        timer.start()
    elif args.connect:QTimer.singleShot(200,lambda:window.connect_port(args.connect,args.node))
    def save_final():
        if args.snapshot:
            args.snapshot.parent.mkdir(parents=True,exist_ok=True)
            args.snapshot.write_text(json.dumps(window.snapshot,ensure_ascii=False,indent=2,default=str),encoding='utf-8')
        window.close()
    if args.screenshot:
        def capture():
            args.screenshot.parent.mkdir(parents=True,exist_ok=True);window.grab().save(str(args.screenshot));save_final()
        QTimer.singleShot(1800,capture)
    elif args.capture_all:
        args.capture_all.mkdir(parents=True,exist_ok=True);pending=list(range(8))
        def next_page():
            if not pending:save_final();return
            i=pending.pop(0);window.select_page(i)
            QTimer.singleShot(250,lambda:(window.grab().save(str(args.capture_all/f'{i:02d}.png')),next_page()))
        QTimer.singleShot(1000,next_page)
    if args.quit_after:QTimer.singleShot(int(args.quit_after*1000),save_final)
    return app.exec()

if __name__=='__main__':raise SystemExit(main())
