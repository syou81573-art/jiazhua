# CAN0 主机工具

在项目根目录运行，离线功能只需要 Python 3。接口固定为 CAN FD、11 位标准 ID、1M/5M、BRS=1、协议版本 `0x21`。节点号默认 1。

## 离线回放与解码

```powershell
python tools/bandwidth_budget.py
python tools/replay_sources.py --duration 1 | python tools/can0_host.py decode --complete-only
python tools/can0_host.py decode capture.jsonl
```

带宽脚本默认复算结果为 **98,857.6 B/s、1839.6 帧/s、27.26%**。它包含设计中的电机双向和管理预算；回放脚本只生成传感器流，没有伪造电机实际响应。

`replay_sources.py` 默认生成明确标识为离线仿真的输入：IMU 6400 Hz、六维力 1000 Hz、触觉 83.3 Hz。输出 IMU/六维力 200 Hz，按发布时间选择最新完整输入，没有平均或滤波。也可用 `--input parsed_sources.jsonl` 读入已解析的源数据；格式见该脚本 `--help`。这里不模拟尚未核准的六维力原始字节协议。

CAN 帧 JSONL 的一行格式：

```json
{"id":"0x041","data":"21000000000000000000000000000000","fd":true,"brs":true,"extended":false,"time_us":12345}
```

`data` 是十六进制数据区，不含 ID/DLC/链路 CRC。`time_us` 是主机接收单调时钟，用于分片超时；帧内 Byte4～7 才是源采样/执行时间。解码器按五个分片重组 77 点，校验重复冲突、序号、配置标签、布局和 30 ms 超时。重启以 HEARTBEAT 的 boot_id 变化清空旧重组状态；手动使用 Python 类时也可调用 `reset()`。

## 构造命令

以下命令只向标准输出写一条 JSON，**不会打开 CAN 或发送运动指令**。示例中的启动 ID、会话、配置版本和时间只是演示值，必须替换为当前实机返回值。

```powershell
python tools/can0_host.py command time --node 1 --seq 1 --t1-us 1000000
python tools/can0_host.py command arm --node 1 --seq 2 --boot-id 123 --nonce 456 --mode position --cfg-revision 1
python tools/can0_host.py command position --node 1 --seq 3 --session 789 --execute-us 2000000 --deadline-us 2004000 --position 0.2 --vmax 1 --accel 2 --decel 2
python tools/can0_host.py command mit --node 1 --seq 4 --session 789 --execute-us 2005000 --deadline-us 2009000 --position 0.2 --velocity 0 --kp 5 --kd 0.5 --torque 0
python tools/can0_host.py command stop --node 1 --seq 5 --session 789 --reason 1
python tools/can0_host.py command keepalive --node 1 --seq 6 --session 789 --counter 1
python tools/can0_host.py command config --node 1 --seq 7 --cfg-revision 1 --key 1 --operation read
```

位置与速度单位为 rad、rad/s；加减速度为 rad/s²，力矩为 N·m。ARM 的 `position`、`mit` 分别编码为模式值 3、5，当前会话只能发送所选模式。STOP 的 `--node 0` 表示广播；STOP 不依赖会话匹配。

TIME_RSP 提供 t1/t2/t3，主机收到时记录自己的 t4。估算时钟偏移：

```powershell
python tools/can0_host.py clock --t1-us 1000 --t2-us 2050 --t3-us 2070 --t4-us 1120
```

结果为 `HPM时间 ≈ 主机单调时间 + hpm_minus_host_us`。软件排队和方向不对称会增加误差。运动执行时刻应从 **ARM 成功 ACK 的 value0（首个执行时刻）、value1（5000 µs 周期）**推导；时间低 32 位回绕后先用已建立的时钟基准展开。断线或重启重新对时与 ARM。

CONFIG key 1/2/3/4 对应 IMU、六维力、触觉1、触觉2的输出频率，数值单位为 millihertz；触觉每个 key 同时控制该只阵列和合力。写配置按固件停机条件和 cfg_revision 校验，成功后使用返回的新版本。

## 接收实机数据

安装可选依赖 `python-can`，确认适配器及驱动支持 CAN FD 1M/5M。下面仅监听，不发送：

```powershell
python tools/can0_host.py listen --interface socketcan --channel can0 --seconds 10 | python tools/can0_host.py decode --complete-only
```

`socketcan/can0` 是 Linux 示例；Windows 使用所安装适配器对应的 python-can backend 和通道。工具会传入 `fd=True, bitrate=1000000, data_bitrate=5000000`；部分 backend 要求先在系统驱动中配置这些参数。

提供显式 `send` 子命令，可将已构造的 JSONL 命令发送一次；其参数见 `python tools/can0_host.py send --help`。它不会自动 ARM，也不会循环重复发送。该工具**不是持续 200 Hz 闭环控制主机**：控制程序需要根据 ARM 节拍提前排入 1～2 周期目标、处理命令结果/超时，并持续限制在 4 条队列及 20 ms 接收窗内。普通操作系统上的 Python sleep 不构成实时调度保证，不能把大量未来命令文件一次发完作为 200 Hz 控制器。

## 测试

```powershell
python -m unittest discover -s tests -p test_host.py -v
```

覆盖字节布局、单位、分片重组、重复/缺片/过期、序号回绕、时间展开、命令校验、最新值选择和带宽复算。硬件 CAN 适配器收发与电机 5 ms 响应仍需实机验收。
