"""0x2B acceptance runner. Sole CAN owner; every PASS includes observed evidence.

Examples (the root agent alone runs hardware):
  python tools/acceptance.py --phase capture --seconds 5 --out captures/default
  python tools/acceptance.py --phase config --out captures/config
  python tools/acceptance.py --phase all --test-sn JZ26121499999999 --out captures/full
  python tools/acceptance.py --phase restore --baseline captures/full/baseline.json --out captures/restored

An initially empty SN requires restoring the original NV backup after the SN
persistence test. This tool records restore_needed; it never marks that case PASS.
"""
from __future__ import annotations
import argparse
from collections import Counter
import datetime as dt
import json
import math
from pathlib import Path
import statistics
import struct
import time
from host_2b import (Client, Frame, WRITABLE_KEYS, KEY_TYPES, diagnostic_keys,
    query_request, config_request, action_request, sn_request, stop_request,
    position_request, mit_request)

STREAMS={"HEARTBEAT":10,"IMU":200,"FT":200,"TACT1":83.3,"TACT2":83.3,"MOTOR_STATE":200}
CAP_KEYS={0x40:("control_capabilities",),0x41:("max_control_mHz",),0x42:("position_min","position_max"),
    0x43:("velocity_max","acceleration_max"),0x44:("torque_max",),0x45:("kp_max","kd_max"),
    0x46:("max_feedback_mHz",),0x47:("feedback_fresh_us",),0x48:("physical_quantity_mask",)}

class Blocked(RuntimeError): pass

def check(ok,message):
    if not ok: raise AssertionError(message)

def pair(d): return d["value0"],d["value1"]
def equivalent(a,b,typ=0):
    if typ in (1,2): return struct.pack("<ff",*a)==struct.pack("<ff",*b)
    return a==b

def rate_evidence(records,expected,time_key="time_us"):
    if len(records)<2: return dict(count=len(records),expected_hz=expected,passed=False)
    first,last=records[0],records[-1]
    delta=last[time_key]-first[time_key]
    elapsed=(delta if time_key=="received_us" else delta&0xffffffff)/1e6
    steps=sum((b["seq"]-a["seq"])&65535 for a,b in zip(records,records[1:]))
    # Two report periods cover endpoint quantization; this is frequency evidence,
    # not an added fixed-duration or arbitrary percentage acceptance criterion.
    cadence=elapsed>0 and abs((len(records)-1)-expected*elapsed)<=2
    return dict(count=len(records),expected_hz=expected,observed_hz=(len(records)-1)/elapsed if elapsed else None,
        report_seq_steps=steps,missing_reports=steps-(len(records)-1),clock=time_key,
        **{("elapsed_host_s" if time_key=="received_us" else "elapsed_source_s"):elapsed},
        passed=bool(cadence and steps==len(records)-1))

def control_observations(states,result_before,result_after,control_mhz,feedback_mhz):
    # Native motion replies and independent STATUS replies share 0x031E. Public
    # feedback can also skip submitted commands, so neither is a control-Hz meter.
    submissions=[]
    for state in states:
        stamp=state["cmd_submit_us"]
        if not submissions or stamp!=submissions[-1]:submissions.append(stamp)
    intervals=[(b-a)&0xffffffff for a,b in zip(submissions,submissions[1:])]
    return dict(status="OBSERVED_NOT_ISOLATED",configured_control_mHz=control_mhz,
        configured_feedback_mHz=feedback_mhz,visible_submissions=len(submissions),
        visible_cmd_sequences=len({d["cmd_seq"] for d in states}),
        first_submit_us=submissions[0] if submissions else None,
        last_submit_us=submissions[-1] if submissions else None,
        visible_submit_interval_us=dict(min=min(intervals),median=statistics.median(intervals),max=max(intervals)) if intervals else None,
        native_valid_result_delta=(result_after-result_before)&0xffffffff,
        limitation="0x031E includes motion and STATUS replies; MOTOR_STATE may omit submissions. Exact control-cycle frequency is not independently measured.")

def float32(value): return struct.unpack("<f",struct.pack("<f",value))[0]

DEFAULT_SOFT_RANGE=tuple(map(float32,(-1.745329252,2.443460953)))

def default_motor_config(caps,zero_offset=None):
    result={0x22:(min(1.0,caps["velocity_max"]),0)}
    # CAPS is the input number domain, not the soft-limit default or user zero.
    if zero_offset is not None:
        zero_offset=float32(zero_offset)
        result[0x20]=tuple(float32(v-zero_offset) for v in DEFAULT_SOFT_RANGE)
        check(all(math.isfinite(v) for v in result[0x20]) and result[0x20][0]<result[0x20][1],"default soft range is not representable at this user zero")
    return result

def changed_soft_range(current):
    lo,hi=current
    check(math.isfinite(lo) and math.isfinite(hi) and lo<hi,"current soft range invalid")
    # Weighted endpoints avoid subtracting the full span of a large interval.
    result=(float32(.9*lo+.1*hi),float32(.1*lo+.9*hi))
    check(result[0]<result[1],"current soft range has no representable test interval")
    return result

def default_soft_range_evidence(current):
    lo,hi=current
    check(math.isfinite(lo) and math.isfinite(hi) and lo<hi,"restored default soft range invalid")
    offsets=(DEFAULT_SOFT_RANGE[0]-lo,DEFAULT_SOFT_RANGE[1]-hi)
    # Allow float32 rounding of both endpoints after the same zero translation.
    tolerance=max(abs(lo),abs(hi),1.0)*2**-22
    check(abs(offsets[0]-offsets[1])<=tolerance,"RESTORE_DEFAULTS soft endpoints are not a common translation of the default range")
    return dict(actual=current,default_range=DEFAULT_SOFT_RANGE,
        implied_zero_offsets=offsets,float32_tolerance=tolerance,
        user_zero_independently_verified=False,
        limitation="The protocol does not expose user zero. This verifies the default span/common translation, not the absolute zero offset.")

class Acceptance:
    def __init__(self,client,folder,seconds=5,test_sn=None):
        self.c=client;self.folder=Path(folder);self.seconds=seconds;self.test_sn=test_sn
        self.results=[];self.baseline=None;self.observed=[];self.restore_needed=False
        old_callback=self.c.adapter.callback
        def observe(line):
            previous=self.c.history[-1] if self.c.history else None
            old_callback(line)
            if self.c.history and self.c.history[-1] is not previous:self.observed.append(self.c.history[-1])
        self.c.adapter.callback=observe

    def record(self,name,fn):
        started=time.monotonic()
        try: result=dict(test=name,status="PASS",evidence=fn())
        except Blocked as exc: result=dict(test=name,status="BLOCKED",error=str(exc))
        except Exception as exc: result=dict(test=name,status="FAIL",error=f"{type(exc).__name__}: {exc}")
        result["elapsed_s"]=round(time.monotonic()-started,4);self.results.append(result);self.save()
        print(json.dumps({k:result[k] for k in ("test","status")},ensure_ascii=False),flush=True)
        return result["status"]=="PASS"

    def save(self):
        summary=dict(results=self.results,restore_needed=self.restore_needed,
            passed=bool(self.results) and all(r["status"]=="PASS" for r in self.results) and not self.restore_needed)
        (self.folder/"acceptance.json").write_text(json.dumps(summary,ensure_ascii=False,indent=2),encoding="utf-8")
        self.c.checkpoint()

    def snapshot(self):
        ident=self.c.identity();caps=self.c.caps()
        values={str(k):self.c.read_config(k) for k in WRITABLE_KEYS}
        sn=self.c.read_sn();state=self.c.read_config(0x30)
        self.baseline=dict(identity=ident,caps=caps,config=values,sn=sn,config_state=state)
        (self.folder/"baseline.json").write_text(json.dumps(self.baseline,ensure_ascii=False,indent=2),encoding="utf-8")
        return self.baseline

    def window(self,seconds):
        start=len(self.observed);before=self.c.counts.copy();drops=self.c.reassembler.dropped
        self.c.pump(seconds)
        return self.observed[start:],self.c.counts-before,self.c.reassembler.dropped-drops

    def ready(self):
        after=time.monotonic_ns()//1000
        self.c.wait_for(lambda last:last.get("HEARTBEAT",{}).get("received_us",0)>=after and
            last["HEARTBEAT"]["ready_mask"]==255 and last["HEARTBEAT"]["fault_mask"]==0,timeout=10)
        return self.c.latest["HEARTBEAT"]

    def default_capture(self):
        ready=self.ready()
        defaults={1:200000,2:200000,3:83300,4:83300,5:15,6:200000,7:200000}
        cfg={k:self.c.read_config(k) for k in defaults}
        check(all(cfg[k]["value0"]==v for k,v in defaults.items()),"device is not running default output frequencies/enables")
        self.c.pump(.15);records,counts,drops=self.window(self.seconds)
        check(not counts["parse_errors"] and not counts["adapter_errors"] and not counts["adapter_rejections"],"parse/adapter errors during default capture")
        check(drops==0,"incomplete/conflicting tactile group during default capture")
        evidence={}
        for name,hz in STREAMS.items():
            selected=[d for d in records if d["name"]==name];r=rate_evidence(selected,hz);evidence[name]=r
            check(r["passed"],f"{name} rate/missing report failure: {r}")
            if name!="HEARTBEAT":
                check(all(d["flags"]&1 and not d["flags"]&(2|8) for d in selected),f"{name} includes invalid/stale/source-fault data")
                if name in ("TACT1","TACT2"):
                    check(all(len(d["points_3025"])==77 and len(d["points_2015"])==52 and all(f&1 and not f&(2|8) for f in d["source_flags"]) for d in selected),f"{name} source data invalid")
                if name in ("IMU","FT"):check(all(d["valid_mask"]==(127 if name=="IMU" else 63) for d in selected),f"{name} valid_mask incomplete")
            else:check(all(d["ready_mask"]==255 and d["fault_mask"]==0 for d in selected),"initialization/heartbeat degraded during capture")
        return dict(ready=ready,default_config=cfg,streams=evidence,parse_errors=counts["parse_errors"],tactile_drops=drops)

    def queries_and_diagnostics(self):
        identity=self.c.identity();caps=self.c.caps();sync=self.c.synchronize()
        check(identity["version"]==43 and identity["node"]==self.c.node and identity["identity_valid_mask"]&1,"identity invalid")
        check(sync["t3"]>=sync["t2"] and sync["t1"]>0,"TIME timestamps invalid")
        values={f"0x{k:04X}":self.c.read_config(k) for k in diagnostic_keys()}
        for key,names in CAP_KEYS.items():
            d=values[f"0x{key:04X}"];expected=tuple(caps[n] for n in names)+(0,)*(2-len(names))
            check(equivalent(pair(d),expected,KEY_TYPES[key]),f"CAPS differs from key0x{key:04X}")
        for d in values.values():check(d["status"]==0,"diagnostic read failed")
        # A checks every source's live validity. B checks the diagnostic interface:
        # a truthful zero counter is a valid response and remains explicit evidence.
        input_counts={f"0x{key:04X}":values[f"0x{key:04X}"]["value0"] for key in range(0x100,0x10a)}
        coverage=dict(input_counts=input_counts,zero_input_keys=[key for key,value in input_counts.items() if not value])
        return dict(identity=identity,caps=caps,time=sync,read_count=len(values),values=values,input_coverage=coverage)

    def write_checked(self,key,v0,v1=0):
        before=self.c.read_config(key);old_rev=before["cfg_revision"]
        reply=self.c.write_config(key,v0,v1);read=self.c.read_config(key)
        target=(v0,v1);changed=not equivalent(pair(before),target,KEY_TYPES[key])
        check(equivalent(pair(reply),target,KEY_TYPES[key]) and equivalent(pair(read),target,KEY_TYPES[key]),f"key0x{key:04X} readback differs")
        check(reply["cfg_revision"]==old_rev+int(changed),f"key0x{key:04X} cfg_revision delta incorrect")
        return dict(before=before,response=reply,readback=read)

    def changed_stream_rate(self,key,value):
        old=self.c.read_config(key);names={1:"IMU",2:"FT",3:"TACT1",4:"TACT2"}
        try:
            write=self.write_checked(key,value);self.c.pump(.08);records,counts,drops=self.window(.5)
            rate=rate_evidence([d for d in records if d["name"]==names[key]],value/1000)
            check(rate["passed"],f"changed {names[key]} cadence did not take effect: {rate}")
            return dict(write=write,rate=rate)
        finally:self.write_checked(key,*pair(old))

    def motor_feedback_rate(self,expected):
        self.c.pump(.15);records,counts,_=self.window(1.2)
        states=[d for d in records if d["name"]=="MOTOR_STATE"]
        # MOTOR_STATE time_us is the native sample time and can repeat. Measure
        # CAN report generation using its sequence and host reception interval.
        rate=rate_evidence(states,expected,"received_us")
        check(not counts["parse_errors"] and not counts["adapter_errors"] and not counts["adapter_rejections"],"motor frequency capture parse/adapter errors")
        check(rate["passed"],f"changed MOTOR_STATE cadence did not take effect: {rate}")
        return dict(rate=rate,first=states[0],last=states[-1],
            distinct_source_timestamps=len({d["time_us"] for d in states}),
            sample_flags_counts=dict(Counter(d["flags"] for d in states)))

    def configuration_writes(self):
        originals={k:self.c.read_config(k) for k in WRITABLE_KEYS};evidence={}
        try:
            for k,d in originals.items():evidence[f"same_0x{k:04X}"]=self.write_checked(k,*pair(d))
            for key,value in ((1,100000),(2,100000),(3,40000),(4,40000)):
                evidence[f"frequency_0x{key:04X}"]=self.changed_stream_rate(key,value)
            evidence["outputs_disable"]=self.write_checked(5,0);self.c.pump(.1)
            _,counts,_=self.window(.15)
            check(all(counts[n]==0 for n in ("IMU","FT","TACT1","TACT2")),"disabled sensor output continued")
            self.write_checked(5,15);self.c.pump(.15)
            _,counts,_=self.window(.15)
            check(all(counts[n]>0 for n in ("IMU","FT","TACT1","TACT2")),"reenabled sensor output missing")
            # Lower feedback first, then control; preserve feedback<=control.
            evidence["feedback"]=self.write_checked(7,50000)
            evidence["feedback_50Hz_effect"]=self.motor_feedback_rate(50)
            evidence["control"]=self.write_checked(6,100000)
            evidence["atomic_rates"]=self.write_checked(8,150000,100000)
            evidence["atomic_feedback_100Hz_effect"]=self.motor_feedback_rate(100)
            bad=config_request(8,self.c.node,self.c.next_seq(),1,self.c.revision,50000,100000)
            response=self.c.request(bad);check(response["status"]==8,"invalid atomic rates accepted")
            check(pair(self.c.read_config(8))==(150000,100000),"invalid atomic rates partially committed")
            evidence["atomic_reject"]=response
            caps=self.c.caps()
            evidence["soft_range"]=self.write_checked(0x20,*changed_soft_range(pair(originals[0x20])))
            evidence["soft_enable"]=self.write_checked(0x21,1)
            evidence["speed"]=self.write_checked(0x22,min(.5,caps["velocity_max"]*.5))
            pending=2 if self.c.node!=2 else 3;evidence["node_pending"]=self.write_checked(0x10,pending)
            check(self.c.identity()["node"]==self.c.node,"RAM node write changed active node")
            check(self.c.read_config(0x30)["value0"]&2,"NODE_PENDING not set")
            for key in (0x40,0x100):
                frame=config_request(key,self.c.node,self.c.next_seq(),1,self.c.revision,0)
                response=self.c.request(frame);check(response["status"]==8,"read-only key write accepted")
                evidence[f"readonly_0x{key:04X}"]=response
            bad=config_request(1,self.c.node,self.c.next_seq(),1,self.c.revision+100,200000)
            response=self.c.request(bad);check(response["status"]==8,"wrong configuration revision accepted");evidence["wrong_revision"]=response
            bad=action_request(4,self.c.boot_id^1,self.c.last_action_id+1,self.c.revision,self.c.node,self.c.next_seq())
            response=self.c.request(bad);check(response["status"]==4,"wrong boot accepted");evidence["wrong_boot"]=response
            self.c.identity()
            return evidence
        finally:self.restore_values(originals)

    def restore_values(self,values):
        # 0x0008 restores the pair atomically; scalar aliases do not need a second write.
        for key in (5,1,2,3,4,8,0x20,0x21,0x22,0x10):
            item=values.get(key,values.get(str(key)))
            if item:self.write_checked(key,*pair(item))

    def clear_control(self):
        result=self.c.action(3);after=result["received_us"]
        self.c.wait_for(lambda last:last.get("HEARTBEAT",{}).get("received_us",0)>after and last["HEARTBEAT"]["control_allowed"],timeout=3)
        return result

    def zero_force(self):
        self.c.pump(.1);before,_,_=self.window(.25);before=[d for d in before if d["name"]=="FT" and d["flags"]&1]
        check(len(before)>2,"no valid FT baseline")
        action=self.c.action(2);self.c.pump(.05);after,_,_=self.window(.25);after=[d for d in after if d["name"]=="FT" and d["flags"]&1]
        check(len(after)>2,"no valid FT after ZERO_FT")
        old_mean=[statistics.mean(d["values"][i] for d in before) for i in range(6)]
        new_mean=[statistics.mean(d["values"][i] for d in after) for i in range(6)]
        noise=[max(1e-5,max(abs(d["values"][i]-old_mean[i]) for d in before)) for i in range(6)]
        check(all(abs(new_mean[i])<=noise[i]*5 for i in range(6)),"ZERO_FT response succeeded but stationary-load zero effect not observed")
        return dict(response=action,before_mean=old_mean,after_mean=new_mean,baseline_noise=noise)

    def zero_control(self):
        evidence={};original_rates=self.c.read_config(8)
        try:
            self.c.stop_and_wait();state=self.c.read_config(0x320)["value0"]
            check(state&1 and state&8 and not state&2,"motor not disabled/stopped/fresh")
            self.c.pump(.05);motor=self.c.latest.get("MOTOR_STATE",{})
            check(motor.get("flags",0)&1 and motor.get("valid_mask",0)&1,"no fresh logical motor position")
            if abs(motor["position"])>.001:raise Blocked("zero-only test requires current logical position approximately 0; no nonzero target will be sent")
            evidence["zero_before"]=motor;evidence["set_motor_zero"]=self.c.action(1)
            self.c.pump(.05);check(abs(self.c.latest["MOTOR_STATE"]["position"])<.001,"SET_MOTOR_ZERO did not establish zero")
            evidence["clear_fault"]=self.clear_control();caps=self.c.caps()
            speed=min(.05,self.c.read_config(0x22)["value0"]);accel=min(.1,caps["acceleration_max"])
            for base in (0x100,0x120):
                control_mhz,feedback_mhz=(100000,50000) if base==0x100 else (200000,100000)
                rates=self.write_checked(8,control_mhz,feedback_mhz)
                result_before=self.c.read_config(0x31e)["value0"]
                start=len(self.observed);target_sequences=set();deadline=time.monotonic()+.5;next_send=0;last_frame=None
                while time.monotonic()<deadline:
                    if time.monotonic()>=next_send:
                        seq=self.c.next_seq();target_sequences.add(seq);next_send=time.monotonic()+.005
                        last_frame=position_request(0,speed,accel,accel,self.c.node,seq) if base==0x100 else mit_request(node=self.c.node,seq=seq)
                        self.c.send(last_frame)
                    self.c.poll()
                states=[d for d in self.observed[start:] if d["name"]=="MOTOR_STATE" and d["command_base"]==base and d["cmd_seq"] in target_sequences]
                check(states,"no submitted-command MOTOR_STATE observed")
                check(all(d["flags"]&1 and not d["flags"]&(2|8) and not d["axis_fault_mask"] for d in states),"zero command feedback invalid/faulted")
                check(any(d["motor_state"]==1 for d in states),"zero control never became ACTIVE")
                check(max(abs(d["position"]) for d in states)<.02,"zero command moved away from zero")
                result_after=self.c.read_config(0x31e)["value0"]
                observation=control_observations(states,result_before,result_after,control_mhz,feedback_mhz)
                check(observation["visible_submissions"]>1 and observation["visible_cmd_sequences"]>1 and observation["native_valid_result_delta"]>0,"no continuing submitted-command/result progress")
                accepted=self.c.read_config(0x318)["value0"];self.c.send(last_frame);self.c.pump(.03)
                check(self.c.read_config(0x318)["value0"]==accepted,"duplicate target incremented acceptance counter")
                evidence[f"zero_0x{base:03X}"]=dict(sent=len(target_sequences),states=len(states),first=states[0],last=states[-1],duplicate_accepted_delta=0,rates=rates,control_observation=observation)
                self.c.stop_and_wait();check(not self.c.latest["HEARTBEAT"]["control_allowed"],"STOP did not inhibit new targets")
                evidence[f"stop_0x{base:03X}"]=self.c.latest["HEARTBEAT"]
                if base==0x100:self.clear_control()
            # Replayed CLEAR_FAULT must replay the response without clearing a later STOP.
            frame=action_request(3,self.c.boot_id,self.c.last_action_id+1,self.c.revision,self.c.node,self.c.next_seq())
            first=self.c.ok(self.c.request(frame));self.c.stop_and_wait();replay=self.c.ok(self.c.request(frame));self.c.pump(.15)
            check(not self.c.latest["HEARTBEAT"]["control_allowed"],"replayed CLEAR_FAULT reenabled a later STOP")
            evidence["clear_replay"]=dict(first=first,replay=replay,heartbeat=self.c.latest["HEARTBEAT"])
            # Exercise the distinct broadcast frame while the actuator is ACTIVE.
            clear=self.clear_control();seq=self.c.next_seq()
            self.c.send(mit_request(node=self.c.node,seq=seq))
            self.c.wait_for(lambda last:last.get("MOTOR_STATE",{}).get("cmd_seq")==seq and
                last["MOTOR_STATE"]["command_base"]==0x120 and last["MOTOR_STATE"]["motor_state"]==1 and
                last["MOTOR_STATE"]["flags"]&1 and not last["MOTOR_STATE"]["flags"]&(2|8),timeout=3)
            active=self.c.latest["MOTOR_STATE"];start=len(self.observed)
            self.c.send(stop_request(0,self.c.next_seq()))
            self.c.wait_for(lambda last:any(d["name"]=="HEARTBEAT" and d["stop_confirmed"] and not d["control_allowed"] for d in self.observed[start:]),timeout=3)
            stopped=self.c.latest["HEARTBEAT"];disabled=self.c.read_config(0x320)
            check(disabled["value0"]&1 and disabled["value0"]&8 and not disabled["value0"]&2,"broadcast STOP did not disable the fresh native motor")
            evidence["broadcast_stop"]=dict(clear_fault=clear,active_before=active,heartbeat_after=stopped,motor_runtime_after=disabled)
            return evidence
        finally:
            self.c.stop_and_wait();self.write_checked(8,*pair(original_rates))

    def reboot(self):
        old_boot=self.c.boot_id;response=self.c.action(6,timeout=5);next_node=response["result0"]
        check(response["result1"]==100 and 1<=next_node<=31,"REBOOT result invalid")
        self.c.node=next_node;self.c.latest.clear()
        self.c.wait_for(lambda last:last.get("HEARTBEAT",{}).get("boot_id",old_boot)!=old_boot,timeout=12)
        hb=self.c.latest["HEARTBEAT"];identity=self.c.identity()
        check(identity["boot_id"]!=old_boot and identity["node"]==next_node and identity["last_action_id"]==0,"new boot identity/highwater incorrect")
        return dict(response=response,new_heartbeat=hb,new_identity=identity,response_to_first_heartbeat_ms=(hb["received_us"]-response["received_us"])/1000)

    def sn_ram(self):
        before=self.c.read_sn();old=before["serial_number"]
        if old:test=old[:8]+f"{(int(old[8:])+1)%99999999 or 1:08d}"
        else:test=self.test_sn or dt.datetime.now().strftime("JZ%y%m%d")+"99999999"
        response=self.c.write_sn(test);check(self.c.read_sn()["serial_number"]==test,"SN RAM readback mismatch")
        check(self.c.identity()["serial_number"]==(self.baseline["identity"]["serial_number"] if self.baseline else old),"SN became active without reboot")
        check(self.c.read_config(0x30)["value0"]&4,"SN_PENDING not set")
        if old:self.c.write_sn(old)
        else:self.restore_needed=True
        self.test_sn=test
        return dict(before=before,response=response,test_sn=test,restore_requires_nv_backup=not bool(old))

    def persistence(self):
        if self.baseline is None:self.snapshot()
        evidence={};baseline=self.baseline
        self.c.stop_and_wait()
        original_sn=baseline["sn"]["serial_number"]
        test_sn=self.test_sn or (original_sn[:8]+f"{(int(original_sn[8:])+1)%99999999 or 1:08d}" if original_sn else dt.datetime.now().strftime("JZ%y%m%d")+"99999999")
        self.test_sn=test_sn
        if not original_sn:
            self.restore_needed=True
            (self.folder/"restore_plan.json").write_text(json.dumps(dict(reason="Initial SN empty; legal SN_REQ cannot clear it. Restore original NV-sector backup/factory-blank configuration after these tests, reboot, then run phase restore.",baseline="baseline.json",original_node=baseline["identity"]["node"],test_sn=test_sn),ensure_ascii=False,indent=2),encoding="utf-8")
        temporary_node=2 if self.c.node!=2 else 3
        try:
            evidence["pending_sn"]=self.c.write_sn(test_sn);evidence["pending_node"]=self.write_checked(0x10,temporary_node)
            frame=config_request(1,self.c.node,self.c.next_seq(),2,self.c.revision,300000,0,self.c.boot_id,self.c.last_action_id+1)
            response=self.c.ok(self.c.request(frame,timeout=8));self.c.last_action_id=self.c.read_config(0x31)["value0"]
            check(response["value0"]==300000 and not self.c.read_config(0x30)["value0"]&1,"WRITE_AND_SAVE not committed/clean")
            replay=self.c.ok(self.c.request(frame,timeout=8));check((response["cfg_revision"],response["value0"],response["value1"],response["status"])==(replay["cfg_revision"],replay["value0"],replay["value1"],replay["status"]),"save duplicate terminal result changed")
            evidence["write_and_save"]=dict(response=response,replay=replay)
            evidence["reboot_saved"]=self.reboot()
            check(self.c.node==temporary_node and self.c.identity()["serial_number"]==test_sn and self.c.read_config(1)["value0"]==300000,"node/SN/rate did not survive reboot")
            caps=self.c.caps()
            evidence["before_defaults_soft_range"]=self.write_checked(0x20,*changed_soft_range(pair(self.c.read_config(0x20))))
            evidence["before_defaults_speed"]=self.write_checked(0x22,min(.5,caps["velocity_max"]*.5))
            evidence["restore_defaults"]=self.c.action(5)
            defaults={1:200000,2:200000,3:83300,4:83300,5:15,6:200000,7:200000,0x10:1,0x21:0}
            defaults_read={k:self.c.read_config(k) for k in defaults}
            check(all(defaults_read[k]["value0"]==v for k,v in defaults.items()),"RESTORE_DEFAULTS values incorrect")
            defaults_read[0x20]=self.c.read_config(0x20)
            evidence["default_soft_range"]=default_soft_range_evidence(pair(defaults_read[0x20]))
            for key,value in default_motor_config(self.c.caps()).items():
                defaults_read[key]=self.c.read_config(key)
                check(equivalent(pair(defaults_read[key]),value,KEY_TYPES[key]),f"RESTORE_DEFAULTS key0x{key:04X} differs from motor default")
            evidence["default_readback"]=defaults_read;evidence["save_config"]=self.c.action(4,timeout=8)
            check(not self.c.read_config(0x30)["value0"]&1,"SAVE_CONFIG did not clear DIRTY")
            evidence["reboot_defaults"]=self.reboot();check(self.c.node==1,"saved default node did not become active")
            if original_sn:
                self.restore_values(baseline["config"]);self.c.write_sn(original_sn);self.c.action(4,timeout=8)
                if self.c.node!=baseline["identity"]["node"] or self.c.identity()["serial_number"]!=baseline["identity"]["serial_number"]:evidence["reboot_original"]=self.reboot()
                self.restore_needed=False
            return dict(**evidence,restore_needed=self.restore_needed)
        finally:
            # Keep the actuator disabled even if flash/reboot verification fails.
            try:self.c.stop_and_wait()
            except Exception as exc:evidence["stop_cleanup_error"]=str(exc)

    def verify_restore(self,baseline):
        identity=self.c.identity();sn=self.c.read_sn();check(identity["node"]==baseline["identity"]["node"],"active node not restored")
        check(identity["serial_number"]==baseline["identity"]["serial_number"] and sn["serial_number"]==baseline["sn"]["serial_number"],"SN not restored")
        actual={}
        for key,item in baseline["config"].items():
            k=int(key);actual[key]=self.c.read_config(k);check(equivalent(pair(actual[key]),pair(item),KEY_TYPES[k]),f"configuration0x{k:04X} not restored")
        caps=self.c.caps();check(equivalent((caps["position_min"],caps["position_max"]),(baseline["caps"]["position_min"],baseline["caps"]["position_max"]),2),"position capability range not restored")
        self.restore_needed=False
        return dict(identity=identity,sn=sn,config=actual,caps=caps,user_zero_restore_verified=False,
            limitation="Fixed CAPS endpoints cannot independently verify restoration of user zero; the protocol has no zero-offset readback.")

    def run(self,phase,baseline_path=None):
        if phase=="restore":
            check(baseline_path,"--baseline is required for restore verification")
            baseline=json.loads(Path(baseline_path).read_text(encoding="utf-8"));self.record("baseline_restored",lambda:self.verify_restore(baseline));return
        self.record("baseline",self.snapshot)
        if phase in ("capture","all"):self.record("A_startup_default_all_streams",self.default_capture)
        if phase in ("config","all"):
            self.record("B_identity_caps_time_all_diagnostics",self.queries_and_diagnostics)
            self.record("B_all_config_writes_effect_and_rejections",self.configuration_writes)
            self.record("B_zero_ft_effect",self.zero_force)
        if phase in ("control","all"):self.record("B_zero_position_MIT_STOP_clear_zero_actions",self.zero_control)
        if phase in ("persistence","all"):
            self.record("B_SN_RAM_pending",self.sn_ram)
            self.record("B_save_replay_reboot_defaults_persistence",self.persistence)
        if self.restore_needed:self.results.append(dict(test="final_baseline_restore",status="BLOCKED",error="Original empty SN requires NV backup/factory-blank restoration; run restore phase afterwards."))
        self.save()

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--phase",choices=("capture","config","control","persistence","restore","all"),default="capture")
    p.add_argument("--port",default="COM6");p.add_argument("--node",type=int,default=1);p.add_argument("--seconds",type=float,default=5)
    p.add_argument("--out",type=Path,required=True);p.add_argument("--baseline",type=Path);p.add_argument("--test-sn")
    args=p.parse_args(argv);check(args.seconds>0,"seconds must be positive")
    client=Client(args.port,args.node,args.out);runner=Acceptance(client,args.out,args.seconds,args.test_sn)
    try:client.open();runner.run(args.phase,args.baseline)
    finally:
        runner.save();client.close()
    summary=json.loads((args.out/"acceptance.json").read_text(encoding="utf-8"))
    print(json.dumps(dict(passed=summary["passed"],restore_needed=summary["restore_needed"],report=str(args.out/"acceptance.json"))),flush=True)
    return 0 if summary["passed"] else 1

if __name__=="__main__":raise SystemExit(main())
