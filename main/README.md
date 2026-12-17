# HPM6264 二指夹爪通信工程

目标板：`二指夹爪V1.0.pdf` 中的 **HPM6264IEP3**。依据 [V0.4 设计基线](docs/design_v04.md) 实现，电机采用 **HEMM XQ2 原生 CAN FD 协议**。本目录为独立工程，不依赖父目录诊断程序的源文件。

默认构建仍使用 `0x21` 接口，下面未特别标注的控制、配置和传感器上报说明均属于该配置。新增 `-Heartbeat` 独立构建配置，仅在 CAN0 上发布新版 `0x27` 心跳；它不代表完整 `0x27` 控制协议或夹爪整机身份查询已经实现。

## 20 B 心跳联调配置

`-Heartbeat`（CMake：`GW_HEARTBEAT_ONLY=ON`）在 CAN0 初始化、COMM 开始服务后主动发送心跳，不等待传感器或电机就绪，也不依赖主机请求。默认节点 1、标准 ID `0x701`、CAN FD 1M/5M、BRS=1、10 Hz、20 B（DLC=11）。Byte0..7 为公共头，Byte8..11 为 `boot_id`，Byte12..15 为 `uptime_ms`，Byte16 为 `ready_mask`，Byte17 低四位为 `runtime_state`、高四位为 `motor_state`，Byte18..19 为小端 `fault_mask`；无 `cfg_revision` 或 `state_flags`。

该配置保留传感器采集和 CAN1 身份/停机检查以生成真实状态，CAN0 只发布心跳；接收端仅处理格式正确的 `0x27` STOP，不返回 STOP EVENT 或 ACK。ARM、运动、配置、对时及整机身份查询均未在此配置开放。`ready_mask` 和 `fault_mask` 按实际输入与故障上报，外设未就绪时不会伪造 READY。RTT 中的 `HB` 行表示已构造帧，`tx_ok` 是独立的 CAN TX 完成计数；外部接收需看 CAN 采集记录。

2026-12-12 最终实板记录：RTT 连续 204 条（seq 0..203）均通过字段校验，约 9.99998 Hz、无丢序，最大周期偏差 40 µs；末帧记录 CAN TX 完成 203 次、错误 0 次。COM6 独立接收 290 条 `0x701 / 20 B` 心跳（seq 0..289），无丢序、无 ESI、无适配器错误，最大周期偏差 40 µs。当时 `ready=0x80`、`fault=0x007F`，表示 CAN0 可用，六条传感器流和电机均未就绪。详见 [RTT 记录](../captures/heartbeat_final_20261212/summary.json)与[外部 CAN 记录](../captures/heartbeat_can_final_20261212/summary.json)。这些结果只覆盖本次心跳联调。

## 数据通路与默认速率

| 设备 | 输入 HPM | CAN0 输出 | 实现 |
|---|---|---|---|
| ICM-45686 | SPI3，六轴 LN 6400 Hz，16 B FIFO 逐包解析 | 200 Hz / 48 B | 全量计数、单位换算、按时间复制最新值 |
| 六维力 | UART2 / RS485，目标为主动上传 1000 Hz | 200 Hz / 48 B | DMA 字节流分帧、CRC、float32/int16 六轴解码；实际 1000 Hz 帧配置待核准 |
| 两只帕西尼 3025 | 共用 SPI0，各自 3 根选择线，约 83.3 Hz | 各 83.3 Hz | 每只 77 点：5×64 B；合力：16 B |
| HEMM 电机 | CAN1，扩展 ID，CAN FD 1M/1M，BRS=0 | 200 Hz 控制事务 | 原生 24 B 请求 / 48 B 响应，在 CAN0 封装为 48 B / 64 B |
| 上位机 | CAN0，标准 ID，CAN FD 1M/5M，BRS=1 | 双向统一接口 | 协议版本 0x21，默认节点 1 |

默认流量估算为 **98,857.6 B/s、1,839.6 帧/s、CAN0 占用约 27.26%**。包含正常管理流 40 帧/s 预算；不包含其他节点、错误重发和异常事件峰值。脚本 `tools/bandwidth_budget.py` 可复算。容量估算不等于实时期限或硬件实测结果。

没有软件低通、滑动平均或重采样插值。IMU、六维力每 5 ms 读取最新完整记录；源采样时间和源序号不改为发送时间。无新输入标记 REPEATED，超过新鲜度阈值标记 STALE 并清除 VALID。IMU FIFO 时钟与 HPM 时钟映射、单位换算不对测量值作滤波。

## 已实现的组织方式

```text
app/
  main.c              板级入口，启动静态 FreeRTOS 任务
  app_startup.c       独立启动、连续输入率和新鲜度检查
  app_health.c        COMM/SENSOR 进度门控、看门狗喂狗资格
  app_config.c        节点、频率、阈值、统计
  app_runtime.c       CAN0 路由、管理协议、输出调度与 CAN1 适配
services/
  sensor_store.c      完整 latest 快照
  sensor_report.c     绝对时间周期；跳过错过的周期，不追发旧记录
  sensor_mailbox.c    每流一条 READY，可整体替换
  motor_bridge.c     命令 FIFO4、结果 FIFO8、唯一在途事务、停止状态机
protocol/
  gw_protocol.c      0x21 编解码、长度/字段/时间/参数校验
drivers/
  icm45686.c          6400 Hz FIFO 采集与解析
  paxini3025.c        两只 3025 的点阵/合力读取与 CRC
  ft_stream.c        可配置主动上传解析器、Modbus 启动命令构包
  motor/hemm_codec.c HEMM 原生请求/响应编解码
  motor/hemm_identity.c HEMM 身份、版本、UID 读取解析
bsp/
  gw_port_hpm.c      HPM SDK 引脚、SPI、UART、CAN、时间及真实 TX 完成事件
  gw_spi_dma.c       SPI0/SPI3 DMA 搬运、完成等待、有界取消和故障隔离
  gw_uart_dma.c      UART2 RX 循环 DMA、观察时间、覆盖检测和丢失边界
  gw_os_freertos.c   静态 COMM/SENSOR/HEALTH 任务与通知
  gw_board_config.h  接线对应参数、触觉地址、串口波特率
  gw_force_profile.h 六维力已核准帧布局配置入口
boards/ vendor/      自定义板定义、TDK 原始驱动（保留版权头）
tests/ tools/ scripts/ docs/
```

六条传感器流各自保留一条 READY 和一条 ACTIVE。READY 可以被最新快照替换并累计丢弃数；ACTIVE 在发送完成或硬件确认取消前保持不变。点阵五片共用同一 ACTIVE 的时间、序号和内容，可被高优先级消息插入。CAN0 最多预提交一个硬件帧。

CAN1 不做无条件透明转发。CAN0 运动帧先核验会话、序号、模式、参数、执行时刻和期限，再进入电机事务队列。控制器 BUSY 不丢弃待发对象；提交成功与真正 TX 完成分开处理。正常运动命令只返回真实 MOTOR_RESULT，不额外发送“已接收”ACK。

启动先只读 `0x01E0` 身份，确认节点、应用区域与应用有效标志，再用独立 `0x0120` 状态查询，两次确认 mode=0 且速度绝对值不超过 0.02 rad/s。位置 `0x0110`、MIT `0x0115`；ARM mode=3/5。STOP 使会话失效、清掉未执行目标，确认取消硬件待发后发送 enable=0，随后再次查询停机状态。缺命令、响应超期、总线错误、关键传感器失效均退出正常运动。KEEPALIVE 不能延长缺失目标的期限。

HEMM 原生回包不含事务序号。当前实现采用唯一在途事务、退役会话、取消屏障和 20 ms 静默窗口处理正常迟到回包；不能从原生字节识别任意延迟的同功能重复响应。电机固件实际 200 Hz 应答时延仍须台架验证。

## 与初稿的板级适配

原理图第 3、4、8 页确认两只触觉共用 SPI0，IMU 使用 SPI3，因此不实现不存在的第三路独立 SPI。第 5 页原标“六维力 CAN”的 CAN1 接口按本次需求用于电机；六维力改接第 6 页 RS485。

运行采用单核 FreeRTOS 静态 COMM、SENSOR、HEALTH 三个任务；COMM 独占协议和电机状态，SENSOR 负责采集，HEALTH 检查两者进度。无工作时等待通知或250µs超时，通知先于等待到达也会保留。CAN ISR 使用有界接收队列，CAN0 STOP 有独立槽；UART 接收由 DMA 搬运，ISR 仅处理完成或线路错误。跨任务快照用短临界区完整复制。IMU 初始化和恢复跨任务轮次推进，不阻塞陀螺稳定时间。只有两项业务都在50ms期限内取得新进度才喂约253.906ms硬件看门狗。细节见 [RTOS与健康监控](docs/rtos_health.md)。

采集后端已接入 HDMA：SPI0 RX/TX 使用通道0/1，SPI3 RX/TX 使用2/3，UART2 RX 使用4。数据缓冲位于非缓存 AXI SRAM；SPI 等待完成时通过静态二值信号量阻塞 SENSOR，COMM 仍可抢占运行。UART 使用2048字节循环区，检测覆盖或未知数量丢失后清除解析半帧，避免跨缺口拼接。UART TX 与 RS485 DE 仍由有界 PIO/GPTMR 路径控制。详见 [DMA采集实现](docs/dma_acquisition.md)和[板级说明](docs/board_notes.md)。DMA 搬运不改变逐包计数、无滤波和定时读取最新值的语义；全速并发能力仍须实板测量。

## 配置与未就绪项

`bsp/gw_board_config.h` 集中配置触觉选择地址、串口速率等。节点和上报参数位于 `app/app_config.c`。配置不会写入 Flash/NVM，复位恢复默认值。

1. **触觉地址**：CP-M3025-Core 手册5.3.1给出的出厂选择码为001，两个地址默认均为1，各自使用独立片选组；77点完整读取。配置声明默认启用，但实际 CRC、长度和读回频率通过后才 READY。模块若改过地址需覆盖默认值，且上电时三根模式脚必须已为111。
2. **六维力 1000 Hz 回包**：手册印刷第9页给出 `01 10 01 9A 00 01 02 00 03 EB 6B` 启动命令，但未展开1000Hz浮点包的长度、帧头及六轴偏移。默认 `GW_FORCE_PROFILE_CONFIRMED=0`；需在 `gw_force_profile.h` 填入核准布局、单位和实际串口速率。确认 profile 后默认先被动监听已有上传流；冷启动还需显式配置 `allow_cold_start` 与准确命令，经过100ms监听、5ms空闲及TX完成/ACK验证。未知活动不抢占RS485，不隐式发送50个FF或清零。460800 baud 是候选值，不声称是设备当前设置。
3. **就绪条件**：每个流先有完整新鲜样本，再经过250ms实测速率窗口，CAN0/CAN1正常，电机身份及停机状态确认，才允许 ARM。六维力未知 profile 会保持 UNVERIFIED 并阻止运动，CAN0 诊断和已正常传感器仍独立上报。

六维力已有两类明确依据：旧工程在115200 baud、1Hz查询下20/20次成功的29字节 Modbus 回复，以及本次加入的手册16字节 `20 4E + 六个int16LE + CRC` 解码器与向量。两者均不能直接确定手册另称“1000Hz浮点模式”的布局，因此不自动改为轮询或启用未经核准的主动 profile。见[旧工程解析与资料边界](docs/force_previous_parser.md)。

## CAN0 接口补充约定

完整字节表见 [设计第 7 节](docs/design_v04.md)。下面冻结设计中未枚举的值及实现中的扩展：

完整 CONFIG 只读键表、启动阶段、实测速率、看门狗、队列高水位、TX统计与 HEMM 身份字段见 [diagnostics.md](docs/diagnostics.md)。

| 项目 | 约定 |
|---|---|
| ARM mode / policy / period | 3=POSITION，5=MIT；policy=0；period=5000 us |
| CONFIG operation / value_type | 0=READ，1=WRITE；速率和统计仅支持 type=0（uint32） |
| CONFIG key 1 / 2 | IMU / 六维力上报频率，单位 mHz，1..200000 |
| CONFIG key 3 / 4 | 触觉 1 / 2 的点阵及合力一起设定，单位 mHz，1..83300 |
| CONFIG 写入条件 | 电机 DISARMED、无输出 ACTIVE/硬件在途、请求 cfg_revision 等于当前版本；成功后 revision+1，清旧快照，建立新发布基线 |
| CONFIG 只读统计 | 0x100+s 输入有效数；0x110+s 输入错误数；0x120+s READY 替换数；0x130+s 丢弃数；0x140+s 错过发布周期；0x150+s 创建报告数 |
| 流索引 s / 就绪位 0..5 | IMU、六维力、触觉1点阵、触觉1合力、触觉2点阵、触觉2合力 |
| 就绪/故障位 6 / 7 | 电机 / CAN0；故障位8为任务进度故障 |
| EVENT code | 0x0100=STOP请求；0x0101=任务进度故障；0..11 沿用协议结果码；source=0 通信/管理，1 电机；detail 保存相关序号或原因，session 对应原事务 |
| 管理限流 | 普通 TIME/CONFIG 应答最多20帧/s，心跳10Hz；ARM ACK/拒绝ACK和故障EVENT独立优先处理。主机正常对时/保活等请求合计建议≤10帧/s，合成约40帧/s预算 |

修改上报频率只影响 HPM→CAN0 的快照周期，不改变 IMU/触觉/六维力采集配置。触觉周期使用有理数绝对时基，83.3 Hz 不近似为固定 12 ms。输入触觉轮询约 12 ms；输入和输出互不强行同步。

上位机先读 HEARTBEAT 中 boot_id/cfg_revision，完成对时后 ARM；收到 ACK 才使用返回的 session 和 first_execute。每个后续目标 execute=first_execute+n×5000，seq 逐一递增，允许 uint16 回绕；deadline 建议 execute+4000。最多提前四周期入队。断线或停止后重新 ARM，不重放旧会话目标。

## 构建、测试及工具

Windows PowerShell，在本目录 `main` 中执行默认构建及测试：

```powershell
.\scripts\build.ps1
# SDK 不在默认位置时：
.\scripts\build.ps1 -SdkRoot D:\project\robot_feet\sdk_env_v1.12.1
.\scripts\test.ps1
```

SDK 为本地 HPM SDK 1.12.1；输出 `build/firmware/output/demo.elf`、`demo.bin`，当前为 RAM 镜像。构建脚本不下载、不烧录、不发送电机控制。建议使用不含中文的工程路径；当前 SDK 的 CMake/Ninja 在部分中文路径会重复生成。

心跳联调在仓库根目录 `D:\project\jiazhua` 执行，产物单独存放于 `main/build/heartbeat/output`：

```powershell
.\main\scripts\build.ps1 -Heartbeat
# 另一终端先开启 CAN 接收端，正常模式提供 ACK，不发送应用报文
.\.venv\Scripts\python.exe -u .\main\tools\heartbeat_can_capture.py --port COM6 --seconds 30
# J-Link 下载、逐字节校验 RAM 镜像，并打印 20 秒心跳
& D:\project\robot_feet\sdk_env_v1.12.1\tools\python3\python.exe -u .\main\tools\heartbeat_monitor.py --seconds 20
```

两个查看器默认各自新建 `captures/heartbeat_*`、`captures/heartbeat_can_*`，保存原始日志和 `summary.json`。CAN 查看器使用已核对的 SLCAN 2.5 适配器，退出发送 `C` 关闭总线；RTT 查看器退出不停止 CPU，`--attach` 可核对当前 RAM 镜像后附加，`--seconds 0` 可持续查看。下载替换当前 RAM 程序，不写 Flash，断电不保留。上面使用的 `.venv` 需安装 `pyserial`；RTT 使用 SDK 自带 Python。

本机测试脚本使用当前电脑上的 LCC64 与 Python；可用 `-LccRoot`、`-Python` 覆盖路径。C 测试覆盖协议、缓存/分片、按时取最新值、电机队列/身份/期限/STOP、启动速率窗口、任务进度门控，以及真实 TDK 代码配合模拟 SPI 的 IMU 异步初始化。六维力包括旧29字节真实报文向量、手册16字节解码及人工 profile 的冷/热启动测试，不代表已核准实际1000Hz格式。`scripts/test.ps1` 同时执行 `test_spi_dma_extract.py` 与 `test_uart_dma_extract.py`，验证真实 DMA 源码在模拟寄存器/RTOS 下的缓冲所有权、完成、覆盖与故障边界。Python有15项离线协议/重组/回放测试；详细结果见 [validation.md](docs/validation.md)。

主机工具可离线构造、解码、重组及回放，详细用法见 [host_tools.md](docs/host_tools.md)。`send` 仅在显式调用时发送一次，不提供实时 200 Hz 上位机闭环控制器。

## 联调检查入口

- `gw_board_diag`：硬件初始化结果、RX/TX/溢出、UART线路/DMA错误、未知丢失事件、DMA队列高水位、有效输入数量、采集服务最长耗时；SPI详细状态可用 `gw_spi_dma_status()` 读取。
- `gw_stats`：每流有效数、报告数、替换/丢弃/错过周期；可用上述 CONFIG 统计键读取流统计。
- 用真实设备核对输入计数：IMU 约6400/s、触觉每流约83.3/s、六维力目标1000/s，再检查输出计数与重组完整性。
- 观察 CAN1 实际 TX完成到响应时间、5 ms执行节拍抖动、CAN0受阻后旧帧过期与STOP流程。平均带宽富余不替代这些时间测量。
- 实板已通过上述 RAM 心跳、低负载 CAN0 1M/5M 接收及停止喂狗后的复位验证；完整控制、电机响应期限、全速并发30分钟，以及分别挂起 COMM/SENSOR 的健康门控仍需台架验收。bus-off仅在旧TX确认取消后进行有界控制器恢复，绝不恢复旧运动会话；恢复耗尽或停止确认超时锁定后需复位。重复 STOP 不延长截止时刻。

原理图的 TJA1042 系列在 NXP 规格中支持 CAN FD 5 Mbit/s 快速阶段；仍需结合实装器件和布线验收。[NXP TJA1042 数据手册](https://www.nxp.com/docs/en/data-sheet/TJA1042.pdf)
