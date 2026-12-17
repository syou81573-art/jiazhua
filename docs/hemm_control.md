# HEMM XQ2 命令行控制

程序为 [`tools/hemm_control.py`](../tools/hemm_control.py)，运行时不依赖其他本地 Python 文件，仅需 Python 3.11 及以上和 `pyserial`。本机已经安装依赖，可以直接使用 `.venv\Scripts\python.exe`。

三种运动模式均按 **200 Hz（5 ms）** 重复下发命令，同时接收该命令的状态应答；终端和可选 CSV 以约 **10 Hz** 显示最新反馈。收发在独立线程执行，终端打印和 CSV 保存不会决定命令频率。使用高精度时钟按绝对时间调度，错过的周期跳过，不集中补发。`TX(Hz)` 是最近约两秒的实际请求频率，`SKIP` 是错过的周期数；Windows/USB 存在调度抖动，不能保证每个间隔严格为 5 ms。

## 连接和单位

- 默认自动寻找已验证的 SLCAN 2.5，USB `16D0:117E`，序列号 `207A305B53305008`；当前是 `COM6`。
- 默认电机 ID 为 `1`，启动时读取并显示该 ID 对应电机的 UID 和固件版本。更换同协议电机、ID 仍为 1 时，原命令可直接使用；其他 ID 使用 `--id` 指定。总线上的电机 ID 应唯一。
- `--uid` 为可选的身份限定：指定后要求读回 UID 完全匹配，否则拒绝操作。省略时自动识别当前 ID 对应的电机，同时仍检查应用状态、故障和设备限值。
- CAN FD，29 位扩展帧，仲裁段/数据段均为 **1 Mbps**，BRS 关闭；两段采样点均为 **80%**。80% 是已验证的主机设置，电机 PDF 未规定采样点。
- 位置、速度均指**输出轴**；命令位置用度，速度用 RPM，力矩用 Nm。加减速度仍用 `rad/s²`，MIT 的 Kp 用 `Nm/rad`，Kd 用 `Nm·s/rad`。
- 力矩是协议返回的**模型估计力矩**；位置为现有用户零点下的累计位置，不对 360° 取模。

## 经HPM板转发

电脑/SLCAN 2.5连接板上XT30的CAN0，HEM电机连接另一侧CN1/CAN1；两组CAN总线由HPM转发。下载 `gateway` RAM应用后，电脑端仍使用本文原有命令和协议。

```powershell
# 终端1：下载转发固件，并查看两路CAN计数和485六维力
.\scripts\run.ps1 -App gateway

# 终端2：先通过板子只读查询
.\.venv\Scripts\python.exe tools\hemm_control.py monitor --poll-hz 200 --duration 5

# 10 RPM有限测试，结束后退出使能并确认停机
.\.venv\Scripts\python.exe tools\hemm_control.py velocity --rpm 10 --duration 10
```

两路均为ISO CAN FD、仲裁/数据段1 Mbps、80%采样点，支持0到64字节数据帧并保留标准/扩展ID、DLC、FD/BRS标志和数据。远程帧不转发；ESI由各侧控制器状态决定。软件队列每方向32帧、硬件发送FIFO每侧8帧；软件排队过期20 ms丢弃，硬件待发送超过该期限请求取消，避免故障恢复后补发旧命令。HPM不会自动生成电机运动命令或自动重启Bus-Off控制器。

RTT的 `# GW port=0/1` 给出各侧接收、已确认发送、积压、丢弃及错误计数。电脑请求的CAN0接收数应与CAN1确认发送数对应，反馈方向则相反。`gateway` 同时保留RS485每秒查询和打印；未接485传感器时显示TIMEOUT，不妨碍CAN转发。该应用不包含原 `sensors` 的触觉和CAN0回显服务。下载仅作用于RAM，断电后需重新下载。

2026-12-01 实施记录：`gateway` 与重构后的独立 `force485` 均编译通过；30项Python测试和本机C测试通过。两路MCAN分别做了32帧内部回环，覆盖所有FD DLC（0至64字节）、标准/扩展ID及BRS开关；数据和确认发送均匹配，错误为零，记录在 `captures/gateway_loopback_20261201/summary.json`。该测试时外部收发器保持待机，完成后已恢复正常转发固件。

初始故障为SLCAN到XT30的信号线接反。定位时SLCAN自身回环正常、外部发送无ACK；板子CAN1直接查询已能收到电机 `0x2E001` 身份回复。用户在SLCAN端调整H/L后，20:37完整链路验证通过：电脑→SLCAN→CAN0→HPM→CAN1→电机，反馈原路返回。所有临时探针固件均已恢复为正常网关。

最终实测电机ID为1，UID `200011000C4B353438383630`，固件 `0x0102013E`。先以200 Hz只读查询5秒，再以200 Hz发送10 RPM速度命令10秒，共2000个使能的速度请求，全部收到回复；另有2个退出使能请求，最终独立状态查询确认待机、0 RPM、无故障。两路网关累计各接收3015帧、各确认发送3015帧，无丢帧、排队过期、发送超时、错误事件或Bus-Off；电机REC/TEC均为0，主机调度SKIP=0。

去掉前2秒启动段后，1600个原始反馈的速度均值为9.936 RPM，范围4.679～13.846 RPM，标准差1.991 RPM；同一窗口按位置增量计算为9.983 RPM。转发及启停功能验证通过，但瞬时低速反馈存在明显波动，本次不代表速度精度调试完成，也未修改电机控制参数。详细证据：[测试汇总](../captures/gateway_hemm_10rpm_20261201_summary.json)、[10 Hz显示数据](../captures/gateway_hemm_10rpm_20261201.csv)、[200 Hz原始通信](../captures/gateway_hemm_10rpm_20261201.log)、[网关最终状态](../captures/gateway_post_motor_20261201/summary.json)。网关RAM固件继续运行，电机已停机。

## 命令

以下命令在项目根目录的 PowerShell 中执行，每次选择一条。命令选项放在模式名称之后。运动模式启动前会核对身份、待机状态、故障和设备速度/加速度/电流限值。

```powershell
# 查看适配器，不发送 CAN 报文
.\.venv\Scripts\python.exe tools\hemm_control.py ports

# 只读反馈，Ctrl+C 退出
.\.venv\Scripts\python.exe tools\hemm_control.py monitor

# 速度模式：30 RPM 持续运行，负数代表反向
.\.venv\Scripts\python.exe tools\hemm_control.py velocity --rpm 30

# 位置模式：从启动时的位置前进 10°，速度上限 10 RPM
.\.venv\Scripts\python.exe tools\hemm_control.py position --deg 10 --relative --speed-rpm 10

# 位置模式：绝对目标 90°，以电机现有用户零点为基准
.\.venv\Scripts\python.exe tools\hemm_control.py position --deg 90 --speed-rpm 10

# MIT：纯阻尼示例，Kp=0，Kd=0.2，速度参考=0，前馈力矩=0
.\.venv\Scripts\python.exe tools\hemm_control.py mit --kp 0 --kd 0.2 --rpm 0 --torque-nm 0

# 另一个终端停止本工具正在控制的电机
.\.venv\Scripts\python.exe tools\hemm_control.py stop
```

位置模式默认到达后继续保持，直到 Ctrl+C、`stop` 或持续时间结束。相对目标只在启动时计算一次，不会随 200 Hz 重复发送不断累加。绝对目标可能与当前累计位置相距较远，执行前用 `monitor` 查看坐标。

MIT 的控制关系为 `τ = Kp × (目标位置 − 实际位置) + Kd × (目标速度 − 实际速度) + 前馈力矩`，内部位置/速度单位是 rad 和 rad/s。范围为 `Kp=0..50`、`Kd=0..5`、前馈力矩 `-3..3 Nm`，速度还受设备读回限值约束。`--deg` 指定绝对位置，也可加 `--relative`；省略 `--deg` 时，Kp>0 使用启动位置，Kp=0 使用被位置项忽略的 0。

**MIT 目标位置必须在 ±1000 rad（约 ±57295.780°）以内。** 本次验证电机累计位置为约 `76006.404°`，因此省略目标的 Kp>0 保持命令会被拒绝。程序不会自动修改用户零点。上述纯阻尼示例 Kp=0，目标位置为 0，不会产生位置恢复项。MIT 不修改设备现有的回位增强配置。

```powershell
# 运行 5 秒后停机，并保存 10 Hz 反馈（文件必须尚不存在）
.\.venv\Scripts\python.exe tools\hemm_control.py velocity --rpm 30 --duration 5 --csv captures\motor_run.csv

# 配置加减速度，单位 rad/s²
.\.venv\Scripts\python.exe tools\hemm_control.py velocity --rpm -10 --accel 2 --decel 3

# 指定当前端口；默认自动检测同一序列号的端口
.\.venv\Scripts\python.exe tools\hemm_control.py monitor --port COM6

# 可选：仅允许操作这台新电机（省略 --uid 也能使用原命令）
.\.venv\Scripts\python.exe tools\hemm_control.py velocity --rpm 30 --uid 1F003F000C4B353438383630

# 只读验证 200 Hz 查询，屏幕依旧约 10 Hz；不会启动电机
.\.venv\Scripts\python.exe tools\hemm_control.py monitor --poll-hz 200 --duration 5 --scroll

# 查看 MIT 的全部参数
.\.venv\Scripts\python.exe tools\hemm_control.py mit --help
```

终端列包括 `RPM`、`TORQUE*(Nm)`、`POSITION(deg)`、`Iq(A)`、`TEMP(C)`、`FAULT`、`REC/TEC`、`TX(Hz)` 和 `SKIP`，固定宽度对齐。交互终端默认原地刷新，`--scroll` 改为逐行打印；重定向输出时自动逐行打印。`--wire-log 路径` 可另存原始收发报文，文件必须尚不存在，持续运行时日志会持续增长。

## 停机和退出

运动模式下 Ctrl+C、达到 `--duration`、收到 `stop`、通信超时或电机故障均会发送 `enable=0`，并通过独立状态查询确认待机和速度 ≤0.02 rad/s。停机是退出使能，并非继续保持位置。确认失败会打印 `STOP UNCONFIRMED` 并返回非零退出码。`monitor` 退出只关闭串口，不发送运动/停机命令。

`stop` 优先通知持有串口的本工具进程执行停机；没有活动控制进程时，直接连接电机停机。两个终端须使用同一脚本默认的 `tools/.hemm_control` 目录，或指定相同的 `--state-dir`，以及相同的适配器序列号和 ID。会话记录的是实际读回的电机 UID；`stop` 默认按 ID 停止该会话，若另加 `--uid` 则还要求匹配。其他串口程序或只读 `monitor` 占用串口时，应先关闭它。

程序不写入 Flash、不改电机 ID、不修改零点或电流包络、不自动清除故障。设备自身 1000 ms 运动租约作为通信中断时的后备保护；本工具正常退出会主动停机并检查反馈。

## 本次验证

- 离线测试覆盖三种报文的单位/字段/FD 填充、负数反馈、错误身份、参数限值、200 Hz 调度、相对目标不累加、慢显示不拖慢命令、丢失应答、故障、Ctrl+C、跨终端停机和停机确认失败。
- 对真实电机运行了本程序的 `monitor --poll-hz 200 --duration 5`，保持待机、0 RPM、无故障、REC/TEC=0，实际查询频率约 200 Hz、`SKIP=0`。证据为 [`hemm_control_200hz_readonly.csv`](../captures/hemm_control_200hz_readonly.csv) 和原始同名 `.log`。
- 速度模式已通过HPM双CAN网关完成10 RPM、10秒实机运动及停机确认，详见上方转发记录；此前的独立速度工具也验证过30 RPM。位置与MIT的实机运动尚未验证。
- 换机兼容检查：已读取新电机 UID `1F003F000C4B353438383630`、ID 1、固件 `0x0102013E`；省略 `--uid` 的只读监视可用，30 RPM 速度命令、相对 10° 位置命令及默认 MIT 的启动检查通过。新电机读回速度上限为 9 rad/s；检查中未发送运动命令，记录见 [`hemm_replacement_readonly.json`](../captures/hemm_replacement_readonly.json)。

```powershell
.\.venv\Scripts\python.exe -B -m unittest discover -s tests -p test_hemm_control.py -v
```
