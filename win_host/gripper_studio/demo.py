"""Display-only sample data. This module never opens a transport or acknowledges commands."""
import math,time
from .catalog import CONFIG_FIELDS

def snapshot(t=0):
    now=time.monotonic_ns()//1000
    common=dict(received_us=now,flags=1,seq=int(t*200)%65536,new_sample_count=1)
    imu=[.03*math.sin(t),.02*math.cos(t),9.81,.01*math.sin(t),.01*math.cos(t),0,29.4]
    force=[.4*math.sin(t),.2*math.cos(t*.8),2.8+.4*math.sin(t*.6),.01,.02,.003]
    latest={
        'HEARTBEAT':dict(boot_id=0xD3A00001,uptime_ms=int(t*1000),ready_mask=255,fault_mask=0,stop_confirmed=True,control_allowed=False,received_us=now),
        'IMU':dict(common,values=imu,acceleration=imu[:3],angular_velocity=imu[3:6],temperature=imu[6],valid_mask=127),
        'FT':dict(common,values=force,force=force[:3],torque=force[3:],valid_mask=63),
        'MOTOR_STATE':dict(common,position=0,velocity=0,estimated_torque=0,bus_current=.08,bus_voltage=24.1,motor_temperature=30.5,driver_temperature=29.8,tracking_error=0,valid_mask=255,control_mode=0,cmd_seq=0,axis_fault_mask=0,cmd_submit_us=0),
    }
    for j,name in enumerate(('TACT1','TACT2')):
        points=[]
        for i in range(129):
            z=int(130*math.exp(-((i%7-3)**2+(i//7-5-j)**2)/10)*(0.8+.2*math.sin(t)))
            points.append([int(z*.1*math.sin(t)),int(z*.05),z])
        latest[name]=dict(common,source_flags=[1]*4,points_3025=points[:77],points_2015=points[77:],force_3025=[1,2,38],force_2015=[1,1,21])
    config={f['key']:dict(key=f['key'],value0=f['default0'],value1=f['default1'],value_type=f['value_type'],status=0,operation=0,seq=1,received_us=now,cfg_revision=1) for f in CONFIG_FIELDS}
    config[0x20].update(value0=-1.745329,value1=2.443461);config[0x22].update(value0=1.0)
    caps=dict(control_capabilities=7,max_control_mHz=500000,position_min=-1.745329,position_max=2.443461,velocity_max=5.0,acceleration_max=10.0,torque_max=2.0,kp_max=500.0,kd_max=5.0,max_feedback_mHz=500000,feedback_fresh_us=20000,physical_quantity_mask=255,status=0,cfg_revision=1)
    identity=dict(identity_valid_mask=31,product_id=0x6264,app_version=0x00010000,uid=[1,2,3,4],serial_number='JZ26121500000001',boot_id=0xD3A00001,cfg_revision=1,last_action_id=0)
    return dict(connected=True,node=1,boot_id=identity['boot_id'],revision=1,last_action_id=0,latest=latest,
        rates=dict(IMU=200.0,FT=200.0,TACT1=83.3,TACT2=83.3,MOTOR_STATE=200.0,HEARTBEAT=10.0),
        counts=dict(frames=int(t*1950),transmitted=0,parse_errors=0),config=config,identity=identity,caps=caps,
        sn=dict(serial_number=identity['serial_number']),streaming=False,log_dir='',tactile_drops=0,queued=0,pending='',
        metadata_ready=True,now_us=now,recent_frames=[],recent_events=[],demo=True)

