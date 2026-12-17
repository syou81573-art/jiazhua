"""Explicit real-board validation; no flash, SN mutation, save, set-zero, or reboot."""
import json,sys,time,traceback
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from gripper_studio.app import prepare_app
from gripper_studio.window import MainWindow
from gripper_studio.catalog import CONFIG_FIELDS,READABLE_BY_KEY

root=Path(__file__).resolve().parents[1]/'validation'/'hardware'
root.mkdir(parents=True,exist_ok=True)
app=prepare_app();w=MainWindow(log_root=root/'sessions');w.show()
responses=[];w.backend.response.connect(lambda d:responses.append(dict(d)))
report={'checks':[]};original={}

class QTest:
    @staticmethod
    def qWait(ms):
        # QtTest.qWait keeps the Python GIL on this binding; release it so the
        # Python transport thread runs like it does under QApplication.exec().
        deadline=time.monotonic()+ms/1000
        while time.monotonic()<deadline:
            app.processEvents();time.sleep(.005)

def wait(predicate,timeout=8):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        QTest.qWait(25)
        if predicate():return
    raise AssertionError('timeout waiting for device condition')

def idle():return not w.snapshot.get('pending') and not w.snapshot.get('queued')

def check(name,predicate=True):
    assert predicate,name
    report['checks'].append(name);print('PASS',name,flush=True)

def request(cmd,**kwargs):
    start=len(responses);w.dispatch(cmd,kwargs)
    wait(lambda:any(d.get('request_command')==cmd for d in responses[start:]))
    d=next(d for d in responses[start:] if d.get('request_command')==cmd)
    if d.get('status',0):raise AssertionError(f'{cmd}: {d}')
    QTest.qWait(200);wait(idle);return d

try:
    w.connect_port('COM6',1)
    wait(lambda:w.snapshot.get('metadata_ready') and len(w.snapshot.get('config',{}))>=16,15)
    wait(idle);check('connect, identity, CAPS, SN and automatic configuration reads')
    original={k:dict(v) for k,v in w.snapshot['config'].items() if k in {f['key'] for f in CONFIG_FIELDS}}
    start=len(responses);w.pages[5].command.emit('read_all',{'keys':list(READABLE_BY_KEY)})
    wait(lambda:len(w.snapshot.get('config',{}))==184 and idle(),25)
    check('184 readable configuration/diagnostic keys',all(d.get('status',0)==0 for d in responses[start:]))
    report['default_before']=dict(rates=w.snapshot['rates'],heartbeat=w.snapshot['latest'].get('HEARTBEAT'),config=w.snapshot['config'])
    request('query_time');check('TIME query response and RTT/offset calculation','round_trip_us'in w.snapshot['latest']['TIME'])
    w.select_page(3);page=w.pages[3]
    for f in CONFIG_FIELDS:
        key=f['key'];start=len(responses)
        page._read(key);wait(lambda:len(responses)>start);wait(idle);QTest.qWait(150)
        page._write(key,False)
        wait(lambda:any(d.get('request_command')=='write_config' and d.get('key')==key for d in responses[start:]))
        response=next(d for d in responses[start:] if d.get('request_command')=='write_config' and d.get('key')==key)
        check(f'GUI RAM write/readback config 0x{key:04X}',response['status']==0)
        QTest.qWait(200);wait(idle)
    # Exercise rate and output routing with restoration in finally.
    request('write_config',key=1,value0=100000)
    QTest.qWait(2500);report['imu_100Hz']=w.snapshot['rates'].get('IMU');check('IMU changed to 100 Hz',90<report['imu_100Hz']<110)
    request('write_config',key=5,value0=int(original[5]['value0'])&~1)
    QTest.qWait(1300);check('IMU output disabled while other sources continue',w.snapshot['rates'].get('IMU',0)==0 and w.snapshot['rates'].get('FT',0)>100)
    request('write_config',key=5,value0=original[5]['value0'])
    request('write_config',key=1,value0=original[1]['value0'])
    # Zero feedforward and zero gains produce no commanded motor torque.
    request('action',action=3);w.select_page(2);motor=w.pages[2];motor.tabs.setCurrentIndex(1)
    motor.send(True);wait(lambda:w.snapshot.get('streaming'));QTest.qWait(700)
    check('GUI zero-torque MIT continuous stream',w.snapshot.get('stream_kind')=='mit')
    w.stop_button.click();wait(lambda:not w.snapshot.get('streaming') and w.snapshot['latest'].get('HEARTBEAT',{}).get('stop_confirmed'))
    check('global STOP cancels stream and device confirms stop')
    w.dispatch('stop',{'broadcast':True});QTest.qWait(350);check('broadcast STOP dispatched')
    # Keep image encoding out of the live acquisition window: some Qt image
    # operations hold the Python GIL long enough to delay serial draining.
    w.select_page(0);QTest.qWait(5000)
    report['final']=w.snapshot;report['passed']=True
except Exception:
    report['passed']=False;report['exception']=traceback.format_exc();report['failure_snapshot']=w.snapshot;print(report['exception'],flush=True)
finally:
    # RAM only; always restore the two modified settings and stop streaming.
    if w.snapshot.get('connected'):
        w.dispatch('stop',{});QTest.qWait(300)
        for key in (1,5):
            if key in original:
                try:request('write_config',key=key,value0=original[key]['value0'],value1=original[key]['value1'])
                except Exception:report.setdefault('restore_errors',[]).append(traceback.format_exc())
        QTest.qWait(300);report['restored']=w.snapshot
    (root/'report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2,default=str),encoding='utf-8')
    w.close();wait(lambda:not w.backend.isRunning(),5)
raise SystemExit(0 if report.get('passed') and not report.get('restore_errors') else 1)
