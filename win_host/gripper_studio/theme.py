STYLE = """
QWidget { color: #243649; font-family: 'Microsoft YaHei UI', 'Segoe UI'; font-size: 13px; }
QMainWindow, QDialog { background: #f3f6f9; }
QFrame#Sidebar { background: #12283a; border: 0; }
QFrame#Sidebar QLabel { color: #9fb4c5; }
QLabel#Brand { color: #ffffff; font-size: 24px; font-weight: 700; }
QLabel#BrandSub { color: #62d4c1; font-size: 11px; letter-spacing: 2px; }
QPushButton#NavButton { background: transparent; border: 0; border-radius: 7px; color: #b4c5d3; text-align: left; padding: 12px 16px; font-size: 14px; }
QPushButton#NavButton:hover { background: #1c394e; color: white; }
QPushButton#NavButton:checked { background: #214959; color: #86e5d3; font-weight: 600; }
QFrame#Topbar { background: white; border-bottom: 1px solid #e2e8ef; }
QFrame#Card { background: white; border: 1px solid #e0e7ee; border-radius: 11px; }
QFrame#Hero { background: #17394b; border: 0; border-radius: 12px; }
QFrame#Hero QLabel { color: white; }
QLabel#PageTitle { font-size: 24px; font-weight: 700; color: #172d40; }
QLabel#SectionTitle { font-size: 15px; font-weight: 600; color: #172d40; }
QLabel#Muted { color: #728497; }
QLabel#Metric { font-family: 'Segoe UI'; font-size: 30px; font-weight: 600; color: #16374b; }
QLabel#Pill { color: #0f7e70; background: #e4f6f0; border-radius: 5px; padding: 5px 9px; }
QLabel#StatusText { color: #0f7e70; }
QPushButton { background: white; border: 1px solid #d6e0e8; border-radius: 6px; padding: 7px 12px; min-height: 20px; }
QPushButton:hover { background: #edf6f6; border-color: #7bbfb9; }
QPushButton:pressed { background: #daeeeb; }
QPushButton:disabled { color: #9ba9b6; background: #f1f4f7; border-color: #e2e7ec; }
QPushButton[kind="primary"] { background: #107f75; border-color: #107f75; color: white; font-weight: 600; }
QPushButton[kind="primary"]:hover { background: #0b6b63; }
QPushButton[kind="danger"] { background: #fff0f1; border-color: #e6bdc2; color: #b33849; }
QPushButton#EmergencyStop { background: #c93f50; color: white; border: 0; font-weight: 700; padding: 9px 22px; }
QPushButton#EmergencyStop:hover { background: #b42e41; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox { background: white; border: 1px solid #d7e1e9; border-radius: 6px; padding: 6px 8px; min-height: 22px; selection-background-color: #bde8e0; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus { border-color: #169b8d; }
QComboBox QAbstractItemView { background: white; selection-background-color: #dcefe9; }
QTableWidget, QTableView { background: white; border: 1px solid #e1e8ef; border-radius: 7px; gridline-color: #edf1f5; selection-background-color: #e2f3ef; selection-color: #17483f; alternate-background-color: #f8fafc; }
QHeaderView::section { background: #f0f4f8; border: 0; border-bottom: 1px solid #e1e8ef; padding: 9px; color: #52697d; font-weight: 600; }
QTableWidget::item { padding: 6px; }
QPlainTextEdit, QTextEdit { background: white; border: 1px solid #dce5ed; border-radius: 7px; padding: 8px; }
QTabWidget::pane { border: 0; background: transparent; }
QTabBar::tab { background: #e8eef3; color: #60768a; padding: 10px 22px; margin-right: 4px; border-top-left-radius: 6px; border-top-right-radius: 6px; }
QTabBar::tab:selected { background: white; color: #087e70; font-weight: 600; }
QScrollArea { border: 0; background: transparent; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: #cbd7e0; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QGroupBox { border: 1px solid #e0e7ee; border-radius: 8px; margin-top: 16px; padding-top: 18px; background: white; }
QGroupBox::title { subcontrol-origin: margin; left: 14px; padding: 0 6px; font-weight: 600; }
QToolTip { background: #17394b; color: white; padding: 8px; border: 0; }
QCheckBox { spacing: 7px; }
QSplitter::handle { background: #e3eaf0; }
"""
