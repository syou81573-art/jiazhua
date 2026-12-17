"""Gripper CAN0 0x2B host. Default CLI is passive capture; active work is explicit.

Python API: Frame, decode, Reassembler, Adapter, Client, config_request,
action_request, position_request, mit_request, stop_request, exercise_config.
One Client owns COM6; requests continue draining all sensor traffic.
"""
from __future__ import annotations
import argparse
from collections import Counter, deque
from dataclasses import dataclass
import datetime as dt
import json
import math
from pathlib import Path
import re
import struct
import time

VERSION = 0x2B
DLC_LENGTH = (0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64)
NAMES = {0:"STOP",0x20:"EVENT",0x100:"POSITION",0x120:"MIT",0x160:"HEARTBEAT",
    0x180:"MOTOR_STATE",0x200:"FT",0x240:"IMU",0x400:"IDENTITY_REQ",0x420:"IDENTITY",
    0x440:"CAPS_REQ",0x460:"CAPS",0x480:"TIME_REQ",0x4A0:"TIME",
    0x600:"CONFIG_REQ",0x620:"CONFIG",0x640:"SN_REQ",0x660:"SN",0x680:"ACTION_REQ",
    0x6A0:"ACTION",0x700:"TACT1",0x720:"TACT2"}
LENGTHS = {0:16,0x20:32,0x100:48,0x120:48,0x160:20,0x180:64,0x200:48,0x240:48,
    0x400:8,0x420:64,0x440:8,0x460:64,0x480:16,0x4A0:32,
    0x600:32,0x620:32,0x640:32,0x660:32,0x680:32,0x6A0:32,0x700:64,0x720:64}
KEY_TYPES = {**{k:0 for k in range(1,8)},8:3,0x10:0,0x20:2,0x21:0,0x22:1,
    0x30:0,0x31:0,0x40:0,0x41:0,0x42:2,0x43:2,0x44:1,0x45:2,0x46:0,0x47:0,0x48:0}
WRITABLE_KEYS = (1,2,3,4,5,6,7,8,0x10,0x20,0x21,0x22)
STATUS = ("OK","BAD_LENGTH","BAD_VERSION","BAD_STATE","BAD_BOOT","BAD_SEQUENCE",
    "COMMAND_TIMEOUT","QUEUE_FULL","BAD_PARAMETER","SOURCE_NOT_READY","RESULT_UNKNOWN",
    "BUS_FAULT","IN_PROGRESS","BUSY","STORE_FAILED","DEVICE_REJECTED","UNSUPPORTED")
CONFIG_COMMANDS = ("MF","MDES","Ma","s1,127,32,32","y1,23,8,8","ON")

def require(ok, message):
    if not ok: raise ValueError(message)

def unpack(fmt, data, offset=0):
    return struct.unpack_from("<"+fmt, data, offset)

def reserved(data, begin, end=None):
    require(not any(data[begin:end]), f"reserved bytes {begin}:{end} are not zero")

def finite(values):
    require(all(math.isfinite(v) for v in values), "non-finite physical value")

@dataclass(frozen=True)
class Frame:
    id: int
    data: bytes
    fd: bool = True
    brs: bool = True
    extended: bool = False
    received_us: int = 0
    error_passive: bool = False

    def slcan(self):
        require(self.fd and self.brs and not self.extended and 0 <= self.id <= 0x7FF,
                "CAN0 requires standard FD+BRS")
        require(len(self.data) in DLC_LENGTH, "invalid CAN FD length")
        return f"b{self.id:03X}{DLC_LENGTH.index(len(self.data)):X}"+self.data.hex().upper()

    @classmethod
    def parse_slcan(cls, line, received_us=None):
        if not line.startswith("b"): return None
        require(bool(re.fullmatch(r"b[0-9A-Fa-f]{4}[0-9A-Fa-f]*S?",line)), "malformed SLCAN frame")
        can_id, dlc = int(line[1:4],16), int(line[4],16)
        end=5+2*DLC_LENGTH[dlc]
        require(can_id<=0x7FF and len(line)>=end and line[end:] in ("","S"), "SLCAN DLC/length mismatch")
        return cls(can_id,bytes.fromhex(line[5:end]),received_us=received_us or time.monotonic_ns()//1000,
                   error_passive=line.endswith("S"))

def header(base,node,seq=0):
    require(base in LENGTHS and (1<=node<=31 or base==0 and node==0),"invalid node/BASE")
    require(0<=seq<=65535,"invalid sequence")
    p=bytearray(LENGTHS[base]); struct.pack_into("<BBHI",p,0,VERSION,0,seq,0)
    return p

def query_request(base,node=1,seq=0,t1=None):
    require(base in (0x400,0x440,0x480),"invalid query")
    p=header(base,node,seq)
    if base==0x400: p[0]=0
    if base==0x480: struct.pack_into("<Q",p,8,time.monotonic_ns()//1000 if t1 is None else t1)
    return Frame(base+node,bytes(p))

def config_request(key,node=1,seq=0,operation=0,revision=0,value0=0,value1=0,
                   boot_id=0,action_id=0,value_type=None):
    typ=KEY_TYPES.get(key,0) if value_type is None else value_type
    require(operation in (0,1,2) and typ in (0,1,2,3),"invalid config operation/type")
    p=header(0x600,node,seq); struct.pack_into("<HBBI",p,8,key,operation,typ,revision if operation else 0)
    if operation:
        if typ in (1,2): finite((value0,value1))
        struct.pack_into("<"+("ff" if typ in (1,2) else "II"),p,16,value0,value1)
        if typ in (0,1): require(value1==0,"scalar value1 must be zero")
    if operation==2: struct.pack_into("<II",p,24,boot_id,action_id)
    return Frame(0x600+node,bytes(p))

def action_request(action,boot_id,action_id,revision,node=1,seq=0):
    require(1<=action<=6 and action_id>0,"invalid action")
    p=header(0x680,node,seq)
    struct.pack_into("<HHIII",p,8,action,0,boot_id,action_id,0 if action==3 else revision)
    return Frame(0x680+node,bytes(p))

def sn_request(node=1,seq=0,serial_number=None,revision=0):
    p=header(0x640,node,seq)
    if serial_number is not None:
        raw=serial_number.encode("ascii")
        require(bool(re.fullmatch(r"JZ\d{14}",serial_number)),"SN must be JZYYMMDDNNNNNNNN")
        try: dt.date(2000+int(serial_number[2:4]),int(serial_number[4:6]),int(serial_number[6:8]))
        except ValueError as exc: raise ValueError("SN date is invalid") from exc
        require(int(serial_number[8:])>0,"SN daily sequence must be nonzero")
        p[8]=1; struct.pack_into("<I",p,12,revision); p[16:16+len(raw)]=raw
    return Frame(0x640+node,bytes(p))

def stop_request(node=1,seq=0,reason=0):
    p=header(0,node,seq); struct.pack_into("<H",p,8,reason)
    return Frame(node,bytes(p))

def position_request(position,velocity,acceleration,deceleration,node=1,seq=0):
    finite((position,velocity,acceleration,deceleration))
    require(min(velocity,acceleration,deceleration)>0,"position speed/accel/decel limits must be positive")
    p=header(0x100,node,seq); struct.pack_into("<ffff",p,16,position,velocity,acceleration,deceleration)
    return Frame(0x100+node,bytes(p))

def mit_request(position=0,velocity=0,kp=0,kd=0,torque=0,node=1,seq=0):
    finite((position,velocity,kp,kd,torque)); require(kp>=0 and kd>=0,"negative impedance gain")
    p=header(0x120,node,seq); struct.pack_into("<fffff",p,16,position,velocity,kp,kd,torque)
    return Frame(0x120+node,bytes(p))

def decode(frame):
    require(frame.fd and frame.brs and not frame.extended,"CAN0 requires standard FD+BRS")
    base,node=frame.id&~31,frame.id&31
    require(base in LENGTHS and (node or base==0),"unknown frame ID")
    p=frame.data; require(len(p)==LENGTHS[base],"protocol length mismatch")
    version,flags,seq,stamp=unpack("BBHI",p)
    require(version==(0 if base==0x400 else VERSION),"protocol version mismatch")
    require(not flags&128,"reserved flag bit 7")
    if base in (0x20,0x160,0x460,0x4A0,0x620,0x660,0x6A0): require(flags==0,"management flags must be zero")
    if base==0x420: require(flags in (0,1),"identity flags")
    d=dict(id=frame.id,base=base,node=node,name=NAMES[base],version=version,flags=flags,
           seq=seq,time_us=stamp,received_us=frame.received_us,raw=p.hex(),error_passive=frame.error_passive)
    if base==0x160:
        boot,uptime,ready,state,fault=unpack("IIBBH",p,8)
        require(flags==0 and (state&3)<3 and state>>4<4 and not fault&~511,"invalid heartbeat fields")
        d.update(boot_id=boot,uptime_ms=uptime,ready_mask=ready,state=state,fault_mask=fault,
                 runtime_state=state&3,motor_state=state>>4,stop_confirmed=bool(state&8),control_allowed=bool(state&4))
    elif base==0x240:
        axes=unpack("6i",p,8); temp,mask,rev,source,count=unpack("hHIIH",p,32)
        reserved(p,46); require(not mask&~127,"IMU valid_mask")
        values=[v*1e-6 for v in axes]+[temp*.01]
        require(all(mask&(1<<i) or value==0 for i,value in enumerate((*axes,temp))),"nonzero invalid IMU field")
        d.update(values=values,acceleration=values[:3],angular_velocity=values[3:6],temperature=values[6],
                 valid_mask=mask,cfg_revision=rev,source_sample_seq=source,new_sample_count=count)
    elif base==0x200:
        values=unpack("6f",p,8); finite(values)
        source,rev,count=unpack("IIH",p,32); mask=unpack("H",p,44)[0]
        reserved(p,42,44); reserved(p,46); require(not mask&~63,"FT valid_mask")
        require(all(mask&(1<<i) or value==0 for i,value in enumerate(values)),"nonzero invalid FT field")
        d.update(values=values,force=values[:3],torque=values[3:],valid_mask=mask,cfg_revision=rev,
                 source_sample_seq=source,new_sample_count=count)
    elif base==0x180:
        reserved(p,8,12); command,mode,state,cmdseq,mask,fault=unpack("HBBHHI",p,12)
        require(mode in (0,3,5) and state<4 and not mask&~255 and not fault&~65535,"invalid motor state")
        values=unpack("8f",p,24); finite(values)
        require(all(mask&(1<<i) or value==0 for i,value in enumerate(values)),"nonzero invalid motor field")
        names=("position","velocity","estimated_torque","bus_current","bus_voltage","motor_temperature","driver_temperature","tracking_error")
        d.update(zip(names,values)); submit,rev=unpack("II",p,56)
        d.update(command_base=command,control_mode=mode,motor_state=state,cmd_seq=cmdseq,valid_mask=mask,
                 axis_fault_mask=fault,cmd_submit_us=submit,cfg_revision=rev)
    elif base==0x420:
        reserved(p,10,12); require(p[8]==node and not p[9]&~31,"identity node/mask")
        product,app=unpack("II",p,12); boot,rev,action=unpack("III",p,52)
        d.update(identity_valid_mask=p[9],product_id=product,app_version=app,uid=unpack("4I",p,20),
                 serial_number=p[36:52].split(b"\0",1)[0].decode("ascii"),boot_id=boot,cfg_revision=rev,last_action_id=action)
    elif base==0x460:
        status=unpack("H",p,8)[0]; reserved(p,10,12)
        names=("control_capabilities","max_control_mHz","position_min","position_max","velocity_max","acceleration_max",
               "torque_max","kp_max","kd_max","max_feedback_mHz","feedback_fresh_us","physical_quantity_mask")
        values=unpack("II7fIII",p,16); finite(values)
        if status: reserved(p,16)
        d.update(zip(names,values)); d.update(status=status,cfg_revision=unpack("I",p,12)[0])
    elif base==0x4A0:
        d.update(zip(("t1","t2","t3"),unpack("3Q",p,8)))
    elif base==0x620:
        key,op,typ,rev=unpack("HBBI",p,8); require(typ in (0,1,2,3),"config value_type")
        values=unpack("ff" if typ in (1,2) else "II",p,16); finite(values)
        status=unpack("H",p,24)[0]; reserved(p,26)
        if status: reserved(p,16,24)
        d.update(key=key,operation=op,value_type=typ,cfg_revision=rev,value0=values[0],value1=values[1],status=status)
    elif base==0x660:
        reserved(p,9,10); status,rev=unpack("HI",p,10)
        d.update(operation=p[8],status=status,cfg_revision=rev,serial_number=p[16:32].split(b"\0",1)[0].decode("ascii"))
    elif base==0x6A0:
        action,status,boot,aid,rev,r0,r1=unpack("HHIIIII",p,8)
        d.update(action=action,status=status,boot_id=boot,action_id=aid,cfg_revision=rev,result0=r0,result1=r1)
    elif base==0x20:
        code,source,severity,count,detail=unpack("HBBII",p,8); reserved(p,20)
        require(source<2 and severity==2,"event source/severity")
        d.update(event_code=code,source=source,severity=severity,counter=count,detail0=detail)
    elif base in (0x700,0x720):
        require(p[8]<8 and p[9]==8,"tactile fragment index/count")
        if p[8]==7: reserved(p,49)
        d.update(fragment_index=p[8],fragment_count=p[9],payload=p[10:].hex())
    if "status" in d: d["status_name"]=STATUS[d["status"]] if d["status"]<len(STATUS) else "UNKNOWN"
    return d

class Reassembler:
    def __init__(self,timeout_s=.1):
        require(timeout_s>0,"reassembly timeout must be positive")
        self.timeout_us=int(timeout_s*1e6); self.pending={}; self.boot={}; self.dropped=0
        self.completed={}; self.rejected={}

    def feed(self,d):
        now=d["received_us"]
        for key,entry in list(self.pending.items()):
            if now-entry["start"]>self.timeout_us: del self.pending[key]; self.dropped+=1
        self.rejected={k:v for k,v in self.rejected.items() if v>=now}
        node=d["node"]
        if "boot_id" in d and d["base"] in (0x160,0x420):
            boot=d["boot_id"]
            if node in self.boot and self.boot[node]!=boot:
                self.pending={k:v for k,v in self.pending.items() if (k[0]&31)!=node}
                self.completed={k:v for k,v in self.completed.items() if (k&31)!=node}
                self.rejected={k:v for k,v in self.rejected.items() if (k[0]&31)!=node}
            self.boot[node]=boot
        if d["base"] not in (0x700,0x720): return d
        key=(d["id"],d["seq"]); signature=(d["time_us"],d["flags"])
        if key in self.rejected: return None
        if self.completed.get(d["id"])==(d["seq"],signature): return None
        if key not in self.pending and len(self.pending)>=64:
            oldest=min(self.pending,key=lambda k:self.pending[k]["start"])
            del self.pending[oldest]; self.dropped+=1
        entry=self.pending.setdefault(key,dict(start=now,signature=signature,parts={}))
        index=d["fragment_index"]; payload=bytes.fromhex(d["payload"])
        if entry["signature"]!=signature or index in entry["parts"] and entry["parts"][index]!=payload:
            del self.pending[key]; self.rejected[key]=now+self.timeout_us
            self.dropped+=1; raise ValueError("conflicting tactile fragment")
        entry["parts"][index]=payload
        if len(entry["parts"])<8: return None
        raw=b"".join(entry["parts"][i] for i in range(8)); del self.pending[key]
        self.completed[d["id"]]=(d["seq"],signature)
        out={k:v for k,v in d.items() if k not in ("fragment_index","fragment_count","payload","raw")}
        source_flags=tuple(raw[16:20]); require(all(not v&128 for v in source_flags),"tactile source flags")
        and_bits=source_flags[0]&source_flags[1]&source_flags[2]&source_flags[3]&0x41
        or_bits=(source_flags[0]|source_flags[1]|source_flags[2]|source_flags[3])&0x3E
        require(d["flags"]&~16==(and_bits|or_bits)&~16,"tactile common flags inconsistent")
        points=lambda start,n:[unpack("bbB",raw,start+i*3) for i in range(n)]
        out.update(source_times=unpack("4I",raw),source_flags=source_flags,cfg_tag=unpack("H",raw,20)[0],
                   status_3025=raw[22],status_2015=raw[23],points_3025=points(24,77),points_2015=points(255,52),
                   force_3025=unpack("bbB",raw,411),force_2015=unpack("bbB",raw,414),raw_payload=raw[:417].hex())
        return out

class Adapter:
    """Elmue SLCAN 2.5. Opening is explicit; OS serial exclusive access is retained."""
    def __init__(self,port="COM6",wire_log=None,callback=None):
        import serial
        self.serial=serial.Serial(port=None,baudrate=115200,timeout=.01,write_timeout=1)
        self.serial.port=port; self.serial.dtr=self.serial.rts=False
        self.serial.open(); self.pending=b""; self.wire_log=wire_log; self.callback=callback

    def record(self,direction,line):
        if self.wire_log: self.wire_log.write(f"{time.monotonic_ns()//1000} {direction} {line!r}\n")

    def send(self,line):
        self.serial.write((line+"\r").encode("ascii")); self.record("TX",line)

    def poll(self):
        self.pending+=self.serial.read(max(1,self.serial.in_waiting))
        require(len(self.pending)<131072,"unterminated adapter response")
        lines=[]
        while b"\r" in self.pending:
            raw,self.pending=self.pending.split(b"\r",1); line=raw.decode("ascii"); self.record("RX",line)
            lines.append(line)
            if self.callback: self.callback(line)
        return lines

    def command(self,line,timeout=1,ack=True):
        self.send(line); deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            for answer in self.poll():
                if answer=="#" and ack: return
                if "\x07" in answer or answer.startswith("#") and answer!="#":
                    raise RuntimeError("adapter rejected "+repr(line)+": "+repr(answer))
        if ack: raise TimeoutError("adapter command timeout: "+repr(line))

    def configure(self):
        self.command("\rC",.15,False)
        for command in CONFIG_COMMANDS: self.command(command)

    def send_frame(self,frame): self.send(frame.slcan())

    def close(self):
        try: self.send("C")
        finally: self.serial.close()

class Client:
    def __init__(self,port="COM6",node=1,folder=None,reassembly_timeout=.1):
        require(1<=node<=31,"node must be 1..31")
        self.node=node; self.seq=0; self.revision=0; self.boot_id=0; self.last_action_id=0
        self.folder=Path(folder) if folder else None; self.files=[]; self.adapter=None
        self.raw_log=self.decoded_log=self.wire_log=None
        if self.folder:
            self.folder.mkdir(parents=True,exist_ok=False)
            for name in ("wire.log","frames.jsonl","decoded.jsonl"):
                self.files.append((self.folder/name).open("w",encoding="utf-8"))
            self.wire_log,self.raw_log,self.decoded_log=self.files
        self.reassembler=Reassembler(reassembly_timeout); self.latest={}; self.history=deque(maxlen=8192)
        self.counts=Counter(); self.errors=deque(maxlen=100); self.rates={}; self.started=time.monotonic()
        try: self.adapter=Adapter(port,self.wire_log,self.on_line)
        except BaseException:
            for f in self.files: f.close()
            raise

    def next_seq(self):
        self.seq=(self.seq+1)&65535; return self.seq

    def on_line(self,line):
        if line.startswith("E") and line!="E00000000": self.counts["adapter_errors"]+=1; self.errors.append(line)
        if "\x07" in line or line.startswith("#") and line!="#": self.counts["adapter_rejections"]+=1; self.errors.append(line)
        try:
            frame=Frame.parse_slcan(line)
            if frame is None: return
            self.counts["frames"]+=1
            if self.raw_log: self.raw_log.write(json.dumps(dict(id=frame.id,data=frame.data.hex(),received_us=frame.received_us))+"\n")
            if frame.id&31!=self.node: return
            d=decode(frame); out=self.reassembler.feed(d)
            if out is None: return
            self.latest[out["name"]]=out; self.history.append(out); self.counts[out["name"]]+=1
            if out["base"] in (0x160,0x180,0x200,0x240,0x700,0x720):
                if out["flags"]&1: self.counts[out["name"]+"_valid"]+=1
                if out["flags"]&2: self.counts[out["name"]+"_stale"]+=1
                if out["flags"]&64: self.counts[out["name"]+"_repeated"]+=1
                prior=self.rates.get(out["name"])
                if prior and prior["boot"]==self.boot_id:
                    step=(out["seq"]-prior["seq"])&65535; delta=(out["time_us"]-prior["time"])&0xFFFFFFFF
                    prior["host_last"]=out["received_us"]; prior["host_intervals"]+=1
                    if 0<step<32768: prior["host_steps"]+=step
                    if 0<step<32768 and 0<delta<0x80000000:
                        prior["steps"]+=step; prior["elapsed"]+=delta; prior["received"]+=1
                    prior.update(seq=out["seq"],time=out["time_us"])
                else: self.rates[out["name"]]=dict(boot=self.boot_id,seq=out["seq"],time=out["time_us"],steps=0,elapsed=0,received=0,
                    host_first=out["received_us"],host_last=out["received_us"],host_intervals=0,host_steps=0)
            if out["base"] in (0x160,0x420) and out["boot_id"]!=self.boot_id:
                self.boot_id=out["boot_id"]; self.last_action_id=0
            # Unsolicited sensor/motor snapshots may predate a CONFIG response.
            if out["base"] in (0x420,0x460,0x620,0x660,0x6A0) and not out.get("status",0):
                self.revision=out["cfg_revision"]
            if out["base"]==0x420: self.last_action_id=out["last_action_id"]
            if out["base"]==0x6A0: self.last_action_id=max(self.last_action_id,out["action_id"])
            if self.decoded_log: self.decoded_log.write(json.dumps(out,ensure_ascii=False)+"\n")
        except (ValueError,UnicodeError,struct.error) as exc:
            self.counts["parse_errors"]+=1; self.errors.append(str(exc)+": "+line[:180])

    def open(self): self.adapter.configure(); return self
    def poll(self): return self.adapter.poll()
    def send(self,frame): self.adapter.send_frame(frame); self.counts["transmitted"]+=1

    def request(self,frame,response_base=None,timeout=2,retries=1):
        base=frame.id&~31; response_base=response_base or base+0x20
        seq=unpack("H",frame.data,2)[0]; start=time.monotonic_ns()//1000
        for attempt in range(retries+1):
            self.send(frame); deadline=time.monotonic()+timeout
            while time.monotonic()<deadline:
                self.poll()
                for d in reversed(self.history):
                    if d["received_us"]<start: break
                    if d["base"]==response_base and d["seq"]==seq and d.get("status")!=12: return d
        raise TimeoutError(f"0x{base:03X} seq={seq} no final response")

    def ok(self,d):
        if d.get("status",0): raise RuntimeError(json.dumps(d))
        return d

    def identity(self): return self.request(query_request(0x400,self.node,self.next_seq()))
    def caps(self): return self.ok(self.request(query_request(0x440,self.node,self.next_seq())))
    def synchronize(self): return self.request(query_request(0x480,self.node,self.next_seq()))
    def read_config(self,key): return self.ok(self.request(config_request(key,self.node,self.next_seq())))
    def write_config(self,key,value0,value1=0,save=False):
        aid=self.last_action_id+1 if save else 0
        d=self.ok(self.request(config_request(key,self.node,self.next_seq(),2 if save else 1,self.revision,
            value0,value1,self.boot_id,aid)))
        if save: self.last_action_id=max(self.last_action_id,aid)
        return d
    def action(self,action,timeout=3):
        if not self.boot_id: self.identity()
        return self.ok(self.request(action_request(action,self.boot_id,self.last_action_id+1,self.revision,
            self.node,self.next_seq()),timeout=timeout))
    def read_sn(self): return self.ok(self.request(sn_request(self.node,self.next_seq())))
    def write_sn(self,sn): return self.ok(self.request(sn_request(self.node,self.next_seq(),sn,self.revision)))
    def stop(self): self.send(stop_request(self.node,self.next_seq()))

    def stop_and_wait(self,timeout=3):
        sent=time.monotonic_ns()//1000; self.stop()
        return self.wait_for(lambda last:last.get("HEARTBEAT",{}).get("received_us",0)>=sent and
            last["HEARTBEAT"]["stop_confirmed"] and not last["HEARTBEAT"]["control_allowed"],timeout)

    def pump(self,seconds):
        until=time.monotonic()+seconds
        while time.monotonic()<until: self.poll()

    def wait_for(self,predicate,timeout=3):
        until=time.monotonic()+timeout
        while time.monotonic()<until:
            self.poll()
            if predicate(self.latest): return self.latest
        raise TimeoutError("condition not observed")

    def summary(self):
        # Source timestamps repeat when a report selects the same physical sample.
        # Report rate uses host receive time; source-time observations stay separate.
        rates={}
        for name,r in self.rates.items():
            wall=r["host_last"]-r["host_first"]
            rates[name]={"generation_hz":r["host_steps"]*1e6/wall if wall else None,
                         "received_hz":r["host_intervals"]*1e6/wall if wall else None,
                         "sample_timestamp_hz":r["received"]*1e6/r["elapsed"] if r["elapsed"] else None}
        return dict(counts=dict(self.counts),rates=rates,last=self.latest,errors=list(self.errors),
            tactile_groups_dropped=self.reassembler.dropped,elapsed_s=time.monotonic()-self.started,
            default_rates_hz={"IMU":200,"FT":200,"TACT1":83.3,"TACT2":83.3,"HEARTBEAT":10},
            note="Rates are measured observations; no extra percentage or fixed-duration acceptance threshold.")

    def checkpoint(self):
        if self.folder:
            (self.folder/"summary.json").write_text(json.dumps(self.summary(),ensure_ascii=False,indent=2),encoding="utf-8")
            for f in self.files: f.flush()

    def close(self):
        try:
            if self.adapter: self.adapter.close()
        finally:
            try: self.checkpoint()
            finally:
                for f in self.files: f.close()

def diagnostic_keys():
    keys=set(KEY_TYPES)
    for base in (0x100,0x110,0x1D0,0x1E0,0x1F0,0x200,0x210,0x220): keys.update(range(base,base+10))
    for base in (0x120,0x130,0x140,0x150,0x160,0x170,0x180,0x190,0x1A0,0x1B0,0x1C0): keys.update(range(base,base+4))
    keys.update(range(0x230,0x291,0x10)); keys.update((0x2A0,0x2A1,0x300,0x301))
    keys.update(range(0x310,0x31F)); keys.update((0x320,0x321)); keys.update(range(0x350,0x353)); keys.update(range(0x360,0x363)); keys.update(range(0x370,0x373))
    return sorted(keys)

def exercise_config(client,save=False):
    """Explicit write test; preserve original values. No motor targets are sent."""
    records=[]
    def record(name,result): records.append(dict(test=name,result=result)); return result
    record("identity",client.identity()); record("caps",client.caps()); record("time",client.synchronize())
    original={key:record(f"read_0x{key:04X}",client.read_config(key)) for key in diagnostic_keys()}
    for key in WRITABLE_KEYS:
        old=original[key]; record(f"write_same_0x{key:04X}",client.write_config(key,old["value0"],old["value1"]))
    # Change and restore the independent stream rates; snapshot sequences continue.
    for key,value in ((1,100000),(2,100000),(3,40000),(4,40000),(5,0),(8,(100000,100000))):
        old=original[key]
        try:
            pair=value if isinstance(value,tuple) else (value,0)
            record(f"change_0x{key:04X}",client.write_config(key,*pair)); client.pump(.1)
            check=client.read_config(key); require((check["value0"],check["value1"])==pair,"config readback differs")
        finally: record(f"restore_0x{key:04X}",client.write_config(key,old["value0"],old["value1"]))
    sn=record("read_sn",client.read_sn())
    if sn["serial_number"]: record("write_same_sn",client.write_sn(sn["serial_number"]))
    else: record("write_sn",{"skipped":"No existing valid SN; caller must choose final product SN explicitly."})
    record("zero_ft",client.action(2)); record("clear_fault",client.action(3))
    if save:
        record("write_and_save",client.write_config(1,original[1]["value0"],save=True))
        record("save_config",client.action(4,timeout=5))
    return records

def exercise_zero(client,seconds=.1):
    """Uses a freshly disabled actual position as user zero before target 0."""
    records=[]
    try:
        client.identity(); caps=client.caps(); client.stop_and_wait()
        state=client.read_config(0x320)["value0"]
        require(state&1 and not state&2 and state&8,"zero test requires disabled, stopped, fresh physical feedback")
        records.append(client.action(1)); records.append(client.action(3))
        client.wait_for(lambda last:last.get("HEARTBEAT",{}).get("control_allowed") is True)
        velocity=min(.05,client.read_config(0x22)["value0"])
        acceleration=min(.1,caps["acceleration_max"])
        for base in (0x100,0x120):
            deadline=time.monotonic()+seconds; next_send=0; sent_sequences=set(); seen=False
            while time.monotonic()<deadline:
                now=time.monotonic()
                if now>=next_send:
                    last_seq=client.next_seq(); sent_sequences.add(last_seq); next_send=now+.005
                    frame=position_request(0,velocity,acceleration,acceleration,client.node,last_seq) if base==0x100 else mit_request(node=client.node,seq=last_seq)
                    client.send(frame)
                client.poll()
                motor=client.latest.get("MOTOR_STATE",{})
                if motor.get("command_base")==base and motor.get("cmd_seq") in sent_sequences and motor.get("flags",0)&1 and not motor.get("flags",0)&2:
                    require(not motor.get("axis_fault_mask"),"axis fault during zero control test"); seen=True
            records.append(dict(test=f"zero_0x{base:03X}",submitted_state_observed=seen))
            require(seen,"no motor feedback for submitted zero target")
            client.stop_and_wait()
            if base==0x100:
                records.append(client.action(3)); client.wait_for(lambda last:last.get("HEARTBEAT",{}).get("control_allowed") is True)
    finally:
        client.stop_and_wait()
    return records

def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command",nargs="?",choices=("capture","exercise"),default="capture")
    parser.add_argument("--port",default="COM6"); parser.add_argument("--node",type=int,default=1)
    parser.add_argument("--seconds",type=float,default=10); parser.add_argument("--out",type=Path)
    parser.add_argument("--reassembly-timeout",type=float,default=.1)
    parser.add_argument("--exercise-zero",action="store_true")
    parser.add_argument("--save",action="store_true",help="exercise Flash save/WRITE_AND_SAVE explicitly")
    parser.add_argument("--maintenance",action="store_true",help="exercise RESTORE_DEFAULTS and REBOOT after other checks")
    args=parser.parse_args(argv); require(math.isfinite(args.seconds) and args.seconds>=0,"seconds must be nonnegative")
    folder=args.out or Path(__file__).resolve().parents[2]/"captures"/dt.datetime.now().strftime("acceptance_2b_%Y%m%d_%H%M%S")
    client=Client(args.port,args.node,folder,args.reassembly_timeout); results=[]; error=None
    try:
        client.open()
        if args.command=="exercise": results.extend(exercise_config(client,args.save))
        if args.exercise_zero: results.extend(exercise_zero(client))
        if args.maintenance:
            results.append(dict(test="restore_defaults",result=client.action(5)))
            old_boot=client.boot_id; results.append(dict(test="reboot",result=client.action(6)))
            client.wait_for(lambda _:client.boot_id!=old_boot,timeout=5)
            results.append(dict(test="reboot_observed",boot_id=client.boot_id))
        end=time.monotonic()+args.seconds if args.seconds else math.inf
        next_print=time.monotonic()
        while time.monotonic()<end:
            client.poll()
            if time.monotonic()>=next_print:
                next_print=time.monotonic()+1; client.checkpoint()
                print(json.dumps(dict(counts=dict(client.counts),boot_id=client.boot_id)),flush=True)
    except KeyboardInterrupt: pass
    except BaseException as exc:
        error=str(exc); raise
    finally:
        try: (folder/"operations.json").write_text(json.dumps(dict(results=results,error=error),ensure_ascii=False,indent=2),encoding="utf-8")
        finally: client.close()
    print(str(folder),flush=True)

if __name__=="__main__": main()
