# HPM 夹爪网关：项目代码框架与初步实现方案

版本：V0.4 项目实现草案  
日期：2026-12-03  
适用范围：HPM、两只帕西尼 3025 触觉、ICM-45686 IMU、RS485 六维力、HEMM 电机、统一 CAN0 上位机接口。

> 本稿采用本轮最后确认的要求：**传感器以最高已知有效更新率采集进入 HPM；CAN0 默认输出触觉各 83.3 Hz，IMU、六维力、电机均为 200 Hz。** 采集频率与上报频率分开配置。本文是可据此开工的框架与接口草案，尚不是已经在目标硬件上验证的固件。

本次修订：参考本地 `roboto_origin` 工程的“异步接收更新状态、上层定时读取、状态发布只保留最新待发值、发送由独立执行单元负责”的做法，明确**latest采集缓存＋每流单条READY邮箱＋不可变ACTIVE发送记录**。电机命令与回执保留有界事务FIFO，补充所有权、入队结果、过期和拥塞处理。IMU、六维力各每5 ms生成一次上报记录，触觉各按83.3 Hz定时读取缓存；不增加软件滤波。CAN0协议仍为0x21，帧长度、默认频率与第1节带宽预算不变；本次更新的是实现方案，未修改参考仓库或生成目标固件。

## 1. 结论、频率与带宽

### 1.1 默认配置

| 设备/链路 | 进入 HPM 的频率/配置 | CAN0 默认输出/控制 | 说明 |
|---|---|---|---|
| 触觉 1：CP-M3025-Core | 独立 SPI，标称 83.3 Hz | 83.3 Hz定时读取最新阵列及合力；每次含全部77点 | 逐点原码231 B，合力原码3 B；两者独立采集、独立缓存 |
| 触觉 2：CP-M3025-Core | 另一独立 SPI，标称 83.3 Hz | 同上 | 两只不共用同一个 SPI 控制器 |
| IMU：ICM-45686 | 独立 SPI，陀螺仪＋加速度计 LN 模式 6400 Hz，FIFO 不抽取 | 每5 ms读取最新完整样本，200 Hz | 逐包解析并更新latest，发布周期由HPM时钟决定 |
| 六维力：RS485 版本 | 独立 UART/RS485，1000 Hz 浮点主动上传 | 每5 ms读取最新完整样本，200 Hz | 收到有效帧即更新latest，采集与发布相互独立 |
| HEMM 电机 | CAN1：CAN FD，1M/1M，BRS=0 | 主机控制目标 200 Hz，正常每条对应一次结果上报 | 位置或 MIT 模式；200 Hz 为项目验收目标 |
| 对外 CAN0 | CAN FD，仲裁段 1 Mbit/s，数据段 5 Mbit/s，BRS=1 | 汇总全部设备；主机命令由此输入 | CAN0 与 CAN1 是独立控制器、收发器和总线 |

“最高频率采集”不等于保存或发送每一个历史样本。两次发布之间，latest可以被更新多次；未被选中的历史值被正常覆盖，不计为采集丢包。采集异常丢失、定时发布错过周期、发送丢包分别统计。

### 1.2 CAN0 带宽预算放在实现之前

本稿为电机增加会话、序号和期限信息：**CAN0 控制请求 48 B，运动结果 64 B**；CAN1 仍是 HEMM 原生请求 24 B、响应 48 B。因此本表不同于此前直接以 24＋48 B 计算电机对外流量的结果。

CAN0 全部使用 11 位标准 ID；HEMM 的扩展 ID 只用于 CAN1。表内长度均是 CAN FD **数据区字节数**，已包括本稿协议头与填充，不是 DLC 编码。

| CAN0 流量 | 帧率 | 数据区长度 | 数据区流量 | 1M/5M 保守占用 |
|---|---:|---:|---:|---:|
| 两只触觉的全部触点 | 2×83.3×5＝833 帧/s | 64 B | 53,312 B/s | 14.06% |
| 两只触觉的合力 | 2×83.3＝166.6 帧/s | 16 B | 2,665.6 B/s | 1.20% |
| IMU | 200 帧/s | 48 B | 9,600 B/s | 2.74% |
| 六维力 | 200 帧/s | 48 B | 9,600 B/s | 2.74% |
| 电机命令，主机→HPM | 200 帧/s | 48 B | 9,600 B/s | 2.74% |
| 电机结果，HPM→主机 | 200 帧/s | 64 B | 12,800 B/s | 3.38% |
| 管理流预算 | 40 帧/s | 按 32 B/帧预算 | 1,280 B/s | 0.42% |
| **合计** | **约 1839.6 帧/s** | — | **98,857.6 B/s** | **约 27.26%** |

管理预算包括正常心跳、对时、控制保活、低频配置应答；异常事件可短时突破预算。正常运动命令只返回一条 `MOTOR_RESULT`，不再每条额外发送“已收到”ACK。读完整状态、批量参数、日志导出、升级不计入正常周期预算，需要单独限流/切换运行状态。

采用 ISO CAN FD 标准帧估算，`L` 为数据区长度，`Rn=1e6`、`Rd=5e6`：

```text
C = 33，L ≤ 16；C = 38，L ≥ 20
无动态位填充估算：t_lo = 29/Rn + (8L + C)/Rd
保守位填充估算：  t_hi = 33/Rn + (10L + C + 1)/Rd
总占用 U = Σ(帧率 × 单帧时间)

L=16 B：t_hi=71.8 μs
L=32 B：t_hi=104.8 μs
L=48 B：t_hi=136.8 μs
L=64 B：t_hi=168.8 μs
```

计算包含仲裁、CRC 固定填充、正常链路 ACK、EOF、帧间隔和保守动态填充；不包含持续错误重传、bus-off 恢复或额外设备。它是容量预算，不是截止时间证明。按 [S5] 的帧字段计算；BRS 切换采样点差异会有小量时序修正，工程结论使用约数。

CAN1 仅承载一个电机：`200×(24+48)=14,400 B/s`、400 帧/s；按 29 位扩展 CAN FD、全程 1M 估算，约占 **15%～18%**。总线容量允许进一步验证 200 Hz，但手册没有承诺驱动固件每 5 ms 都能完成一条请求。

## 2. 硬件与数据通路

```mermaid
flowchart LR
    T1[触觉1：83.3 Hz] -->|独立 SPI_TACT1| H[HPM：采集、最新值缓存、定时发布、路由]
    T2[触觉2：83.3 Hz] -->|独立 SPI_TACT2| H
    I[IMU：6400 Hz] -->|独立 SPI_IMU + FIFO/DRDY| H
    F[六维力：1000 Hz主动上传] -->|独立 UART_FT + RS485| H
    M[HEMM电机：200 Hz] <-->|CAN1：1M/1M，FD，BRS=0| H
    H <-->|CAN0：1M/5M，FD，BRS=1| U[上位机]
```

资源需求：至少 3 路独立 SPI、1 路 UART＋RS485 收发方向控制、2 路 CAN FD、对应 DMA 请求、微秒计时器、足够 RAM。最终 HPM 料号、引脚复用、SPI 时钟、DMA 可访问 RAM、CAN 消息 RAM 和 5M 收发器必须结合原理图锁定；本稿不虚构具体引脚或 SDK 外设实例。

两路 CAN 各自布置收发器与正确终端。软件接收并重新发送实现速率转换，不能在电气上将两路 CAN_H/CAN_L 并接成一条不同速率的总线。

## 3. 软件分层与目录

推荐 **HPM SDK＋FreeRTOS＋静态分配内存**。第一版把业务任务放在同一个核心上；若最终使用双核，之后再增加跨核队列、缓存同步和所有权管理。框架不依赖具体 HPM CAN IP：BSP 可适配 `hpm_can_drv` 或 `hpm_mcan_drv`，两者 API 不混用。

```text
gripper_gateway/
├── CMakeLists.txt
├── app/
│   ├── main.c                    # 板级入口，创建静态任务，启动调度器
│   ├── app_startup.c/.h           # 独立启动检测状态机：本项目要求的单独 C 文件
│   ├── app_runtime.c/.h           # BOOT/READY/ARMED/RUN/DEGRADED/FAULT 状态
│   ├── app_config.c/.h            # 默认频率、节点号、队列上限、版本
│   └── app_health.c/.h            # 超时、溢出、bus-off、看门狗进度检查
├── bsp/
│   ├── board_port.h              # 下述 hal_* 接口，隔离具体 SDK
│   ├── board_clock.c             # 外设时钟和微秒计时器
│   ├── board_pinmux.c            # 引脚复用、传感器上电模式脚
│   ├── board_spi_dma.c            # 3 个独立 SPI 实例与 DMA
│   ├── board_uart_dma.c           # UART 环形 DMA、DE/RE、错误处理
│   ├── board_can0.c               # 标准 ID、1M/5M、收发过滤与中断
│   ├── board_can1.c               # 扩展 ID、1M/1M、HEMM 专用
│   └── board_memory.c             # DMA 区段、对齐、cache 维护
├── drivers/
│   ├── tactile/paxini3025.c/.h    # SPI 读写、状态、厂商 CRC8、地址解释
│   ├── imu/icm45686.c/.h          # 身份、配置、FIFO、时间戳、普通/高分辨率解析
│   ├── force/ft_modbus.c/.h       # Modbus 读写配置与 CRC16
│   ├── force/ft_stream.c/.h       # 连续主动上传字节流解帧、重同步
│   ├── force/ft_stream_profile.h  # 已核准的1000Hz回包格式描述，禁止猜测
│   └── motor/hemm_codec.c/.h      # CAN1 ID、位置/MIT报文、状态/响应解析
├── services/
│   ├── sensor_store.c/.h          # 各源latest缓存、完整复制、时间/序号/接收计数
│   ├── sensor_report.c/.h         # 按绝对周期读取latest，判定重复/陈旧，生成输出记录
│   ├── sensor_mailbox.c/.h        # 每流1条READY；整份替换/取走，返回是否替换旧记录
│   ├── timebase.c/.h              # HPM单调64位时间、对时、回绕处理
│   ├── motor_bridge.c/.h          # 200Hz事务FIFO、状态latest、在途/期限、STOP
│   ├── can0_router.c/.h           # CAN0校验、命令/配置/对时分发
│   ├── can0_scheduler.c/.h        # 选择READY/电机回执，持有ACTIVE、优先级和期限
│   ├── stream_publish.c/.h        # 从ACTIVE封装CAN0；触觉5片共用一个快照
│   └── diagnostics.c/.h           # 初始化结果、计数器、版本、错误记录
├── protocol/
│   ├── gateway_protocol.h        # 本稿0x21版CAN0 ID与字段常量
│   ├── gateway_encode.c/.h       # 显式小端编码，不直接发结构体
│   ├── gateway_decode.c/.h       # 长度、枚举、范围、会话、期限检查
│   └── gateway_messages.h        # 内部消息类型；不等于线上内存布局
├── tasks/
│   ├── task_imu.c                # FIFO水位→DMA→逐包解析→更新IMU latest
│   ├── task_force.c              # UART字节流→完整六轴样本→更新六维力latest
│   ├── task_tactile.c            # 两个独立设备上下文及绝对读取周期
│   ├── task_sensor_report.c      # 5ms/83.3Hz定时→复制latest→更新READY邮箱
│   ├── task_motor.c              # CAN1独占者，5ms控制节拍
│   ├── task_can0_rx.c            # 主机命令校验与入队
│   └── task_can0_tx.c            # 调度输出，等待TX完成事件
├── middleware/
│   ├── spsc_ring.h               # 原始RX/事务FIFO；仅用于确为单生产者单消费者的链路
│   └── fixed_pool.c/.h           # 通信固定块池；latest/READY/ACTIVE用静态对象
├── tests/
│   ├── test_codecs.c             # 真实协议向量、长度边界和错误注入
│   ├── test_stream_parser.c      # 拆包/粘包/CRC错误/重新同步
│   └── test_motor_state.c        # 超时、迟到回复、STOP、旧会话
└── tools/
    ├── can0_host.py              # 后续实现：主机解码、对时、测试命令
    ├── replay_sources.py         # 后续实现：回放已捕获SPI/UART/CAN记录
    └── bandwidth_budget.py       # 后续实现：频率/帧长改变时重新预算
```

上述为建议工程目录，并非声称这些固件文件已经生成或通过编译。下面的 C 片段是接口与算法骨架；`hal_*`、`ring_*` 等为项目拟实现的适配接口。

### 3.1 参考工程与本项目的对应关系

参考范围为本地 `roboto_origin/modules/roboparty_deploy` 的电机、IMU驱动与状态发布链路，源码入口见[S8]。其模型推理历史窗口不属于本项目传感器输出路径。

| 参考工程的实际做法 | HPM中采用的方法 |
|---|---|
| CAN/串口接收线程解析后更新驱动状态，上层另行读取 | ISR/DMA只搬运和通知，采集任务解析完整帧后更新latest |
| `RobotInterface`复制驱动状态，发布循环按时间运行 | `sensor_report`按独立绝对周期复制各源latest，保留源采样时间 |
| ROS状态消息使用`KeepLast(1)` | 借鉴只保留最新待发状态的思想，显式实现每个CAN0传感器流1条READY邮箱；并非移植ROS/DDS |
| 同一种CAN接口实现中，同接口共用发送队列与发送线程 | CAN0由`Can0TxTask`统一调度，CAN1由`MotorTask`统一管理；业务模块不直接操作控制器发送 |
| CAN/CAN FD各有4096帧FIFO，队列满丢新帧，发送接口仅记日志 | 本项目采用短事务FIFO和传感器READY邮箱；返回明确结果，按业务处理满/替换/超期 |
| 电机状态按字段原子访问，部分IMU字段由不同getter分别取出 | 每设备整条记录同锁复制，避免六轴、时间、序号来自不同更新 |

参考工程面向Linux线程、SocketCAN与ROS；HPM实现使用静态任务、短互斥区、任务通知和控制器完成事件。不引入Boost或4096帧软件发送FIFO，也不将主机发布时刻替代采样时间。

## 4. 缓存设计：latest＋READY邮箱＋ACTIVE快照

### 4.1 推荐数据路径

```text
外设 → DMA接收缓冲 → 解析/完整性校验 → 每设备latest缓存（新值覆盖旧值）
                                             ↓ 独立定时器到期
                                  加锁复制完整快照并立即释放锁
                                             ↓
                                  每流READY邮箱（最多1条，新替旧）
                                             ↓ 调度器整份取走
                                  ACTIVE快照 → CAN0发送 → TX完成/取消完成
```

采集任务逐包校验、计数并更新latest；定时发布任务只复制当时已经解析完成的最新完整值，不等待下一帧到来。READY保存最新一次定时生成但尚未开始发送的记录，允许用较新的完整记录整体替换；ACTIVE一旦被调度器取走，其数值、时间、序号和flags即冻结，直到发送或取消完成。不能直接发送DMA正在修改的数组或持续变化的latest指针。

第一版有6个传感器输出流：IMU、六维力、触觉1阵列、触觉1合力、触觉2阵列、触觉2合力。每流各有一个READY槽和一个由TX任务独占的ACTIVE槽；阵列ACTIVE保存完整231 B及元数据，并跨越5个分片发送过程。阵列与合力分别有效、分别调度，不组成一份宣称物理同步的样本。正常路径不保存全部输入历史；DMA/字节流解析缓冲仍然保留。需要录制全部原始数据时另开诊断通道，不阻塞本路径。

### 4.2 初始缓存规模

| 缓存 | 建议初值 | 用途与边界 |
|---|---|---|
| IMU DMA | 2×512 B | 批读FIFO；忙的一半不可被处理任务/DMA重复占用 |
| IMU latest | 1份完整样本＋元数据 | 每个有效六轴样本覆盖更新；含采样时间、源序号、累计有效接收数和健康状态 |
| IMU 输出 | READY 1条＋ACTIVE 1条 | 每5 ms生成快照；新记录替换未开始发送的READY，ACTIVE不变 |
| 六维力 UART DMA | 2048 B循环区 | 连续接收字节；按已确认主动包格式解析 |
| 六维力 latest | 1份完整样本＋元数据 | 每个已核准且CRC正确的六轴包覆盖更新；六轴和元数据一起提交 |
| 六维力输出 | READY 1条＋ACTIVE 1条 | 每5 ms生成快照，独立于1000 Hz输入；不积攒历史输出 |
| 触觉 DMA | 每只2×256 B | 阵列事务238 B、合力事务10 B分别处理；以厂商实际时序实现 |
| 触觉 latest | 每只1份阵列缓存＋1份合力缓存 | 分别保存231 B、3 B及各自时间/序号/状态；两次事务分别更新 |
| 触觉阵列输出 | 每只READY 1组＋ACTIVE 1组 | 每组完整231 B＋元数据；5片共用ACTIVE，不允许被采集/发布任务改写 |
| 触觉合力输出 | 每只READY 1条＋ACTIVE 1条 | 与阵列独立，保存3 B及其时间/序号/状态 |
| CAN0 原始RX队列 | 16帧＋STOP独立标志 | RX中断快速移出硬件FIFO，业务解析在任务中 |
| CAN1 原始RX队列 | 8帧 | motor_bridge唯一消费者 |
| 电机连续命令队列 | 4条，默认严格周期策略 | 有界、带序号与期限，禁止长期积压旧目标 |
| 电机在途事务 | 1条 | 请求发出后直到响应/超时，不混发新的运动请求 |
| 电机反馈队列 | 8条 | 原始响应、关联命令seq、接收时间、结果 |
| 电机回执ACTIVE | 1条 | TX任务从反馈FIFO取出的独立记录，提交忙时保留；完成/故障处置后回收 |
| 电机状态latest | 1份完整状态＋元数据 | 供健康检查/诊断读取；不能替代反馈队列，不新增CAN0周期帧 |
| 电机离散命令队列 | 4条 | 参数/零点等停机后串行操作；与连续控制隔离 |
| STOP | 独立锁存位＋预留TX资源 | 不依赖普通队列是否有空位 |

表中的容量是初值，不能解释为允许数据滞留同样长的时间。容量按 `sizeof(item)`、对齐和实际可用RAM计算；另计任务栈上的构造临时对象、硬件消息RAM和解析上下文。若SPSC使用“空一格”算法，数组N格的有效容量只有N−1。READY与ACTIVE为两个独立静态存储对象，调度器在邮箱锁内复制READY到空闲ACTIVE并清除ready标志，然后释放锁；不是两个可被任意交换且没有所有权保护的裸指针。

### 4.3 并发、所有权和溢出

1. DMA缓冲的生命周期为 `FREE → DMA_OWNED → READY → PROCESSING → FREE`。CAN控制器/DMA未完成读内存前，不回收其缓冲；若SDK发送时已经复制到消息RAM，则以该API的实际复制完成语义管理。
2. SPSC生产者写完整条目后用 release 发布 head；消费者 acquire 读取head，复制/处理完整条目后才释放tail。`volatile`不能代替原子操作、内存屏障或DMA cache维护。
3. DMA区放在硬件可访问、适当对齐的非缓存RAM，或严格执行TX前clean、RX完成后invalidate。不能假设DMA可以访问任意TCM，也不能只加CPU原子操作就认为DMA一致。
4. latest写入和`latest_copy()`都用同一设备锁，整份数据、时间、序号、计数和状态一起提交/复制。第一版同核任务用短互斥区；中断只通知任务，不在中断中等待互斥锁。复制后立即释放锁，再编码、排队和发送。禁止返回持续变化的内部指针；也不能仅靠无所有权保护的裸双缓冲保证安全。
5. 无效包不覆盖最后一份有效latest，错误计数和设备健康状态单独更新。FIFO/DMA溢出、CRC/格式错按诊断记录；确有输入丢失时置DROPPED，未知数量单独标记。发布定时器照常运行，并按第5.4节标注重复值/陈旧值；不再等待重新积满若干样本。
6. CAN0传感器输出拥塞：发布任务在同一邮箱锁内整体替换READY；每次替换计`ready_replaced`及输出丢弃，保留新记录本身的report_seq、源时间和新增样本数，并将DROPPED置于替代记录。该邮箱不是SPSC环，不能套用“生产者修改消费者tail”的实现。ACTIVE由TX任务独占；已发一部分的触觉组继续使用原快照。需要超时取消时先确认硬件不再引用该ACTIVE，再回收；接收端超时丢弃不完整组。
7. 电机运动命令不使用传感器队列的丢旧策略；默认严格模式下，满队列、超期或周期缺命令触发命令错误和停止流程。
8. 本方案主动只保留每源最新值，不承担全部历史数据保存。CAN0断线时采集继续更新latest，恢复后取当时最新值，不回放断线期间的传感器历史。

### 4.4 所有权、唤醒与结果反馈

| 对象 | 更新方/生产者 | 读取方/消费者 | 同步与满载策略 |
|---|---|---|---|
| 各源latest | 对应采集任务 | SensorReportTask、诊断 | 每设备同一把短互斥锁；新有效样本整体覆盖 |
| 各流READY | SensorReportTask | Can0TxTask | 每流邮箱锁；整份新替旧，返回`REPLACED` |
| 各流ACTIVE | Can0TxTask | 编码器/控制器 | TX任务独占生命周期；完成前不覆盖，硬件引用未结束前不回收 |
| CAN0/CAN1原始RX | 各自ISR或BSP接收任务 | Can0RxTask/MotorTask | 有界队列；中断不阻塞，溢出计数并通知健康处理 |
| 电机连续/离散命令FIFO | Can0RxTask | MotorTask | 唯一生产者/消费者，入队返回明确状态；其他命令来源统一先路由 |
| 电机反馈FIFO | MotorTask | Can0TxTask | 满时不覆盖旧结果；停止正常运动，走预留故障通知路径 |
| 电机状态latest | MotorTask | 健康/诊断任务 | 独立整条记录锁；保留接收时间及对应会话/序号 |

通知只表达“有工作”，不承载样本计数或队列长度。无工作时TX任务等待任务通知/完成事件；醒来后检查所有READY、反馈队列和错误状态，通知合并不会丢掉已有记录。发送忙时等待完成事件或最近期限，禁止忙等；发布任务不等待CAN0发送。状态检查与进入等待使用RTOS可保持待处理通知的原语，避免通知先到、任务后睡导致漏唤醒。

READY发布返回`ACCEPTED / REPLACED / REJECTED_DISABLED`等明确结果；电机入队返回`OK / FULL / EXPIRED / BAD_STATE`等状态，由调用方按第6节处理并映射第7节状态码，不能只打印日志。FIFO所称SPSC是实际并发约束；若以后增加第二个生产者，须统一路由或改用受锁保护的多生产者队列。

各传感器流上一次记录的替换/丢弃通过序号缺口、DROPPED和累计计数表达；latest正常覆盖不增加这些异常计数。已经开始发送的ACTIVE不因更新READY而改变。软件入队成功、控制器接受、CAN链路TX完成、电机协议响应分别是不同阶段；TX完成不代表上位机应用已经处理，也不代表电机已经执行。

## 5. 各设备的初步实现

### 5.1 触觉：两只独立 SPI

- 每只配置独立SPI实例、DMA和上下文，Mode 3、MSB first；SPI时钟上限待厂商/实机确认，不能把示例1 MHz当官方最高值。
- `CS3/CS2/CS1`是地址译码/模式脚，不能简化成普通单根CS。上电时按手册用`111`选择SPI，BSP必须在传感器电源/复位释放前保证电平。3025默认选择码按配套资料绑定，不能依赖枚举顺序。
- 使用绝对周期/相位累加器按83.3 Hz读取；不是“读完后再延时12 ms”。两只读取起点可以错开约6 ms以减少突发，但不能因此宣称同步采样。
- SPI事务完成且校验通过后，分别更新阵列latest和合力latest。对外83.3 Hz定时器按时间复制它们；发布相位尽量安排在该只设备预计读完之后，裕量由实测事务时间决定。读取延迟时按重复/陈旧规则处理，不让发布任务阻塞等待SPI。
- 阵列地址`1038(0x040E)`连续读231 B；合力地址`1008(0x03F0)`读3 B。
- 阵列事务头：`FB 0E 04 E7 00`；合力事务头：`FB F0 03 03 00`。之后按厂商时序读取状态、数据、CRC8。
- 保留每点`Fx:int8、Fy:int8、Fz:uint8`，每点3 B。合力同样三字节，按手册例子0.1 N/LSB解释；逐点比例另由型号标定资料确定。
- 采用厂家CRC8实现及黄金报文验证，不仅凭“CRC8”名称自行选择多项式。片选前后及读阶段的8/25 μs等待按手册/示例驱动实现。
- 原手册未确认整组锁存、DRDY或源采样计数器。分别记录阵列、合力读取起止时刻并置`TIME_APPROX`；不得把值相同当成重复样本，也不得承诺两个事务严格同一物理时刻。

### 5.2 IMU：最高频率采集，定时读取最新值

1. 读取并核验ICM-45686身份；复位后按数据手册等待有效状态。
2. 加速度计、陀螺仪均配置LN模式、ODR=6400 Hz。第一版使用普通16 B六轴FIFO包；FIFO抽取因子=1、关闭压缩和不使用的外部传感器包格式。
3. 用FIFO水位/DRDY中断触发任务与DMA。建议初始水位8个样本，即约1.25 ms一次服务；一次批读仍逐包解析6400 Hz样本和时间，每包推进有效接收计数并更新latest。
4. 必须检查FIFO包头、有效性、时间戳和溢出。普通16 B包与20 B高分辨率包的格式、温度和标度不同，不能只按固定长度盲切。
5. FIFO_COUNT在该版资料的概述与寄存器说明中存在计数单位表述差异。通过官方驱动/实验确认后，在HAL统一提供`imu_fifo_available_packets()`或`...bytes()`，业务层不能猜测乘16/20。
6. 每个有效样本完成完整性检查后覆盖IMU latest。独立发布任务每5 ms复制当时最新完整样本；FIFO批读与发布无须凑齐固定样本数。不要在芯片FIFO里直接降成200 Hz，否则不满足最高频率进入HPM的要求。
7. 量程、温度转换、字节序依据实际寄存器配置；FIFO时间戳分辨率及其HPM时钟映射必须读回/验证。HPM中使用64位微秒时间，不能给一整批样本填同一个DMA完成时刻。

### 5.3 六维力：RS485 主动上传

RS485是物理接口，配置/常规读取使用Modbus RTU。第一版目标采用1 Mbit/s串口，并在设备支持的串口格式下联调；手册默认115200不足以承载1000 Hz六轴浮点数据。串口波特率设置寄存器和切换流程尚未在现有节选中完整给出，不能自行编造地址。

手册已确认的1000 Hz启动命令（站号1）：

```text
01 10 01 9A 00 01 02 00 03 EB 6B
│  │  └地址019A  │  │  └值0003 └CRC低字节在前
│  └功能10      │  └2字节数据
└站号1         └写1个寄存器
```

该帧共11字节，CRC16/MODBUS为`0x6BEB`，线上发送`EB 6B`。如果更改站号必须重算CRC。普通配置ACK与连续测量流分别解析。

**1000 Hz浮点主动回包格式是当前必须解决的接口缺口。** 手册给出了普通轮询的29 B浮点响应、`20 4E`开头的整数主动包示例，但没有完整展开1000 Hz浮点主动包的所有字段。初版驱动定义：

```c
typedef struct {
    uint16_t frame_bytes;
    uint16_t axis_offset[6];
    uint8_t  scalar_format;       /* 经核准的 float32 / int16 等 */
    uint8_t  byte_order;
    uint16_t crc_start;
    uint16_t crc_length;
    bool     verified;            /* 抓包、CRC和已知载荷对照通过后置true */
} ft_stream_profile_t;
```

帧头判据、长度字段、CRC存放位置等还应纳入实际profile。`verified=false`时保持设备`UNVERIFIED_FORMAT`，不能发布“有效六维力”，也不能以错误长度进入READY。

实现方法：UART循环DMA持续接收→按profile寻找帧头/长度→校验完整帧CRC→按六轴顺序和单位解码→整组覆盖六维力latest。独立发布任务每5 ms复制最新完整六轴样本。DMA半满/满/IDLE只是“有数据”的通知，**IDLE或Modbus的帧间静默不能作为连续主动上传流的唯一分帧依据**。

启动与热重启分别处理：

- 冷启动：接收DMA先就绪，确认身份/串口参数，再发送启动命令，确认连续有效数据及实际输出率。
- HPM热重启而传感器仍在上传：先监听识别已存在的流；格式和速率吻合时可恢复接收。需要重新配置时，使用厂家确认的停止窗口或可控复位/电源流程。
- 手册停止上传为连续50个`FF`，属于厂家操作；半双工上传期间不能无条件拉DE强行插入。停止时序、是否有足够发送窗口、停止确认方式必须联调。
- 配置期间才执行Modbus读写；正常流模式不持续穿插普通轮询。禁止每次启动自动清零或标定。

### 5.4 按时间取最新值与200 Hz输出

| 数据流 | 输入→输出 | 定时发布方法 |
|---|---|---|
| IMU | 6400→200 Hz | 每5 ms复制最新完整六轴样本及其有效温度、采样时间 |
| 六维力 | 1000→200 Hz | 每5 ms复制最新完整六轴样本及其采样时间 |
| 两只触觉 | 各83.3→83.3 Hz | 每只按约12.0048 ms周期复制最新阵列与合力，各保留自己的时间戳 |

`sensor_report.c`只按HPM单调时钟调度，不数够多少输入再发布。不做均值、加权、平滑或插值。以IMU为例，5、10、15 ms到期时分别复制当时latest；一次间隔内更新了多少次，不影响下次发布deadline。源时钟的漂移只影响选中哪条输入，不改变HPM设定的发布周期。

每个数据流使用独立的绝对deadline，不能用“发送结束后再延时5 ms”。83.3 Hz用分数周期累加器实现，避免长期按整数毫秒舍入。若任务迟到，读取**实际执行快照复制时刻**已完成解析的最新值；记录调度延迟，跳过错过的周期，不突发补发历史快照。DMA/FIFO正在接收但尚未解析完成的数据不属于latest。

输出时间戳仍是**被选中样本的原始采样时间**，不能改成定时器时间或CAN发送时间。输入`sample_seq`由HPM在收到有效完整样本时递增；每次生成上报记录独立递增`report_seq`。源序号变化表示新输入；上报序号变化只表示产生了新上报记录。软件源序号不能证明传感器端没有漏发。

定时到期但没有新输入时，按以下规则生成状态记录，使上位机能区分“重复上报”和“新测量”：

| 缓存情况 | 定时发布行为 |
|---|---|
| 有新的有效样本且未超龄 | 复制最新值及原采样时间；REPEATED=0、STALE=0；设备就绪且配置有效时VALID=1 |
| 有样本，但内部有效接收累计计数和配置与上次定时快照相同 | 可以再次发送同一值；保留原采样时间/源序号，REPEATED=1，new_sample_count=0；是否有效仍按年龄和设备状态判断 |
| 有历史样本，但已超过新鲜度阈值 | 保留历史值及原时间作诊断，STALE=1、VALID=0；不伪造新采样时间 |
| 从未获得样本，或配置切换已使旧样本失效 | 测量值、valid_mask、时间、源序号及新增计数置0，配置版本填当前版本；STALE=1、VALID=0，真实设备故障另置SOURCE_FAULT |

新鲜度阈值初始建议IMU/六维力10 ms、触觉阵列/合力各36 ms，均是可配置的项目参数，按`实际快照时刻−样本采样时刻`判断。首次有样本的发布不置REPEATED。配置切换、设备重启时清空latest有效状态与该流比较基准，禁止沿用旧量程/旧配置的数据。解析错误不改变最后有效样本的时间；采集异常、错误次数和设备健康通过状态/诊断一起反映。帧内状态描述快照生成时的情况，上位机还须根据源时间检查使用时的数据年龄，包含后续总线排队延迟。

触觉每次仍发送完整77点和合力，5个阵列分片必须来自同一份已复制的快照。阵列与合力独立判断重复和陈旧；不得在发送第2～5片时重新读取latest。此机制保留每次上报的全部触点，不保存每一帧历史触觉数据。

## 6. 电机 CAN0↔CAN1：需要缓存，但不能只用一个变量

### 6.1 推荐转发路径

```text
CAN0 RX → 校验命令/会话/时间 → 连续命令FIFO(4条)
                                     ↓ 5 ms绝对节拍
                               在途事务(最多1条)
                                     ↓
                              CAN1发送HEMM原生帧
                                     ↓
CAN1 RX队列 → 匹配原生响应 → 反馈队列(8条) → CAN0 MOTOR_RESULT
                         └→ 电机状态latest → 健康检查/诊断查询

STOP → 独立锁存 → 取消待发运动命令 → CAN1停止请求
```

传感器缓存用于解耦采集与发送；电机缓存还承担**命令顺序、超时和反馈关联**。CAN0与CAN1速率、报文格式和调度不同，因此应分别设RX队列、命令队列、在途记录和反馈队列。

“按时间取最新值”用于传感器周期上报。电机运动命令和`MOTOR_RESULT`仍按事务逐条关联；不能用latest覆盖尚未执行的命令或尚未转发的结果。参考工程的电机状态缓存思路，在匹配到有效当前响应后，MotorTask同时完整更新电机状态latest，供健康检查/诊断查询；记录状态、接收时间、有效性及对应会话/序号。独立状态查询使用自身解码器并标记来源，不伪造运动命令关联；迟到旧运动响应只作诊断。此缓存不增加另一条200 Hz周期状态流。

第一版选择严格的200 Hz周期控制：上位机提前1～2个周期提供目标，HPM按本地5 ms节拍执行。队列只缓冲短时通信抖动，不用于积累几百毫秒的旧动作。每条命令包含会话号、序号、执行时刻和期限；队列满、周期缺目标、目标超期或响应超时均退出正常运动状态并进入停止流程。

CAN1不再叠加一层参考工程式的4096帧通用发送队列：MotorTask取本节拍命令后提交控制器，并持有唯一在途事务；控制器忙/提交失败/期限到均有明确返回和处理。电机反馈FIFO取出的结果进入TX任务持有的不可变记录，硬件忙时保留到重试或故障处理结束，不因一次提交忙而静默丢弃。CAN1原始RX溢出也可能使事务结果未知，须通知MotorTask停止正常请求；CAN0原始RX溢出在运动会话中触发接收故障和停止，STOP锁存仍独立可用。

如果后续只要求“始终追踪最新目标”，可以另定义`LATEST_TARGET`策略，以邮箱覆盖尚未发送的目标；必须说明被替换的序号不会执行。它与本稿严格周期策略是不同的控制合同，不能在实现中静默切换。

### 6.2 HEMM 原生协议映射

| 项目 | CAN1 原生定义 | CAN0 网关处理 |
|---|---|---|
| 帧类型 | 29位扩展ID，CAN FD，1M/1M，BRS=0 | 11位标准ID，1M/5M，BRS=1 |
| 位置控制 | function=`0x00110`，N=21，数据区24 B | `MOTOR_POSITION_CMD`，数据区48 B |
| MIT控制 | function=`0x00115`，N=21，数据区24 B | `MOTOR_MIT_CMD`，数据区48 B |
| 原生运动响应 | N=32，数据区48 B | 包装成64 B `MOTOR_RESULT` |
| 请求ID | `(function << 8) \| motor_node` | motor_node来自已核准配置 |
| 响应ID | `((function + 0x100) << 8) \| motor_node` | 校验功能与节点后关联在途命令 |

原生Byte0为有效载荷长度N，后续是载荷和填充。N=21不代表帧只有21 B：`1+21=22`，使用合法CAN FD长度24 B。响应`1+32=33`，使用48 B。

正常运动响应已有结果码和基础状态，200 Hz循环直接利用这份反馈，**不再每周期额外发送一次状态查询**。原生完整状态等较长管理响应若加入网关头后超过64 B，另走管理分片，不套用本节运动结果布局。

### 6.3 在途事务和异常

- CAN1原生运动协议没有本稿的会话/序号字段。第一版最多允许一条在途运动请求；匹配“响应功能、节点、有效长度”，再由HPM补上对应CAN0命令序号。
- 分别记录软件入队、硬件发送完成和响应接收时刻。响应计时从实际发送完成起算，同时受该命令绝对期限约束；硬件TX一直排队也必须超时退出。
- 响应截止时刻为`min(tx_complete_us + ack_timeout_us, command_deadline_us)`。RX路径按实际接收时间判断是否超期，使用独立期限定时事件唤醒，不只等待下一个5 ms节拍。任务处理晚不等于响应晚；检查超时前先处理已接收且时间戳在期限内的响应。
- 初始联调目标是每条请求在下一个5 ms周期前完成，给原生响应预留约4 ms验收窗口。**4 ms和200 Hz是本项目要求，不是HEMM手册保证值**；必须测量固件实际响应时间、抖动与故障行为。
- 超时后，该命令结果为`RESULT_UNKNOWN`，因为电机可能已经执行、只是反馈丢失。停止继续发送运动请求、使控制会话失效；迟到回复只记诊断，不能错误关联下一条命令。恢复时清理硬件与软件队列，核实静止/状态，建立新会话后再运行。
- STOP优先于正常FIFO。取消未发出的旧使能命令，并确认控制器待发消息已经撤销；已在线路上发送的帧不能撤回。BSP必须支持待发取消/过期处理，不能让无限自动重传的旧命令在恢复后突然发出。
- 第一版停止请求采用当前模式的完整原生运动命令，将`enable=0`，其余参数按手册合法编码。短N=1停止写法不能在未确认适用功能号前直接套用。正常运动与停止请求均须验证驱动实际处理行为。
- 原生`result=0`只表示该命令被接受/处理成功，不等于机械已经到位。位置、速度、转矩和告警仍需解析；离散清零、参数写入等操作只在停机状态串行进行。
- 严格周期模式中，合法原生响应若`result!=0`、有影响运动的告警或运行模式不符合当前合同，先上报这条真实MOTOR_RESULT，再停止正常命令序列；不能忽略拒绝结果继续下一周期。
- 手册默认控制租约约1000 ms，推荐100～200 ms重复发送。该建议不证明最高控制速率，也不能代替HPM的5 ms调度、期限和失联检测。

CAN0断线、CAN1 bus-off、反馈队列满或主机停止提供目标时，进入停止/失联状态，不自动重放缓存动作。上位机重连不会自动恢复使能。

停止分支采用`STOPPING → VERIFY_STOP → DISARMED/FAULT`：退休原运动事务、撤销待发目标，发送完整`enable=0`命令；随后用独立功能`0x00120`状态查询确认mode=0且速度低于已配置的停机阈值，连续有效确认后进入DISARMED。停止命令与旧运动请求的原生响应可能同功能、无法仅凭ID区分，因此迟到运动ACK或停止ACK均不能作为停机完成证据。查询响应按其独立功能和状态解析；停止期限到仍未确认则保持FAULT。CAN1故障期间不能宣称停止报文已送达或电机已停，恢复后仍须状态确认与显式重新ARM。

## 7. CAN0 对外协议建议：各数据流独立发帧

### 7.1 为什么不把所有设备塞进固定“总帧”

触觉约12 ms更新一次，其他输出每5 ms更新一次，采样时间并不相同。建议按设备类型使用独立ID和序号，只有触觉阵列做分片：

- IMU和六维力各自按5 ms定时读取latest，每次分别用一帧表达最新完整数据及其是否重复/陈旧。
- 每只触觉每组阵列发5帧、合力发1帧，两只使用不同ID。
- 电机命令和结果独立，不等待触觉组凑齐。
- 主机按时间戳对齐数据；需要统一时间轴时在主机重采样，不能把“同一批收到”解释成同时采样。

这样调低IMU输出率不会改变触觉帧布局，设备故障也不会阻塞其他数据。CAN0接收命令、采集、定时快照发布和CAN0发送都是独立状态机。

以下定义为**网关协议版本0x21草案**。V0.3已相较V0.2的0x20增加重复标记，并将固定抽取计数字段改成新增样本计数；V0.4只细化缓存/调度实现，沿用0x21的ID、字段、长度和单位。实施前将本节字段固化为头文件和主机解码器。

### 7.2 ID 分配与共同头

节点号`N=1～31`。下表ID均为`BASE+N`，CAN1的电机节点号是另一个独立配置。ID=0仅用于广播STOP；其他流不接受N=0。数值越小，CAN仲裁优先级越高。

| BASE | 名称 | 方向 | 数据区长度/频率 |
|---:|---|---|---|
| 0x000 | STOP | 主机→HPM | 16 B，按事件；0x000可广播 |
| 0x020 | EVENT | HPM→主机 | 32 B，按事件、合并限流 |
| 0x040 / 0x060 | TIME_REQ / TIME_RSP | 请求/应答 | 16 / 32 B，低频 |
| 0x080 | ACK | HPM→主机 | 32 B，拒绝命令/管理结果 |
| 0x0A0 | KEEPALIVE | 主机→HPM | 16 B，建议10 Hz |
| 0x0C0 | ARM_CONTROL | 主机→HPM | 32 B，显式建立控制会话 |
| 0x100 / 0x120 | MOTOR_POSITION_CMD / MOTOR_MIT_CMD | 主机→HPM | 48 B，二选一，200 Hz |
| 0x180 | MOTOR_RESULT | HPM→主机 | 64 B，正常200 Hz |
| 0x200 | FT_DATA | HPM→主机 | 48 B，200 Hz |
| 0x240 | IMU_DATA | HPM→主机 | 48 B，200 Hz |
| 0x280 / 0x2A0 | TACT1_SUM / TACT2_SUM | HPM→主机 | 16 B，各83.3 Hz |
| 0x300 / 0x320 | TACT1_ARRAY / TACT2_ARRAY | HPM→主机 | 64 B，每组5帧，各83.3组/s |
| 0x600 / 0x620 | CONFIG_REQ / CONFIG_RSP | 请求/应答 | 32 B，低频单参数操作 |
| 0x700 | HEARTBEAT | HPM→主机 | 32 B，建议10 Hz |

共同头占据CAN FD数据区的Byte0～Byte7；**CAN标识符、DLC、链路CRC和ACK不占这8 B，也不占64 B数据区**。

| 字节 | 类型 | 定义 |
|---|---|---|
| 0 | uint8 | 协议版本，固定0x21 |
| 1 | uint8 | 数据flags，或管理/命令帧中的0 |
| 2～3 | uint16 | 该数据流report_seq；请求用cmd_seq，响应原样关联 |
| 4～7 | uint32 | HPM微秒时间低32位；传感器为采样时间，电机命令为执行时刻；其他主机管理请求填0 |

数据flags：bit0=`VALID`，bit1=`STALE`，bit2=`SATURATED`，bit3=`SOURCE_FAULT`，bit4=`DROPPED`，bit5=`TIME_APPROX`，bit6=`REPEATED`，bit7保留为0。`DROPPED`提示自该流上一条输出记录生成以来的异常丢失；生成记录时读取诊断状态，READY若替换旧待发记录则在替代记录上也置该位，ACTIVE后续丢弃由下一条生成记录或EVENT/诊断报告。准确数量查累计计数；正常latest覆盖不置该位。该位不承诺故障通知必达，主机还须检查序号缺口。REPEATED只用于传感器数据，表示重复选中了同一源样本；不能通过数值相等判断。STALE或设备未就绪时清VALID，上位机使用测量值前同时检查VALID和各轴valid_mask。

多字节字段统一小端，原生HEMM载荷保留手册规定的字节布局。逐字节编码/解码，禁止把有填充的C结构体直接发送。长度只能使用CAN FD合法长度；本稿16/32/48/64 B对应DLC编码10/13/14/15。未用字节填0。

本稿CAN0的Byte0是协议版本，不是HEMM的有效长度N；嵌入的HEMM原生N位于电机命令/结果的Byte16。TIME_REQ、ARM、STOP等主机管理请求共同头时间填0，接收端不依赖此字段校验；TIME_REQ的主机时间另放Byte8～15，首次对时也能工作。

HPM内部保留64位单调时钟；低32位微秒约71.58分钟回绕。接收端以模运算展开，相邻比较间隔必须小于半个回绕周期；长时间断线后通过对时重新建立基准。启动ID与控制会话变化时清空旧序号状态。16位序号也按模运算比较，不能用普通大小比较判断新旧。

### 7.3 IMU 与六维力：各48 B

**IMU_DATA：**

| 字节 | 字段 |
|---|---|
| 0～7 | 共同头 |
| 8～19 | ax/ay/az，3×int32，单位10⁻⁶ m/s² |
| 20～31 | gx/gy/gz，3×int32，单位10⁻⁶ rad/s |
| 32～33 | 温度int16，单位0.01 ℃ |
| 34～35 | valid_mask:uint16 |
| 36～39 | cfg_revision:uint32 |
| 40～43 | source_sample_seq:uint32 |
| 44～45 | new_sample_count:uint16，自上次定时快照以来新增的有效输入数量 |
| 46～47 | 保留0 |

**FT_DATA：**

| 字节 | 字段 |
|---|---|
| 0～7 | 共同头 |
| 8～19 | Fx/Fy/Fz，3×float32，单位N |
| 20～31 | Mx/My/Mz，3×float32，单位N·m |
| 32～35 | source_sample_seq:uint32 |
| 36～39 | cfg_revision:uint32 |
| 40～41 | new_sample_count:uint16，自上次定时快照以来新增的有效输入数量 |
| 42～43 | 保留0 |
| 44～45 | valid_mask:uint16 |
| 46～47 | 保留0 |

`source_sample_seq`是本次选中样本的HPM有效接收序号，未收到新样本就不变；它不代表器件原生有计数器。`new_sample_count`由内部64位累计有效接收数之差得到，比较基准是**上一次生成定时输出记录时复制的计数，不是上次TX成功时刻**。首次有样本的快照或基准复位后填0并建立基准，首次不置REPEATED；后续没有新输入时填0并置REPEATED。计数大于65535时填65535表示“至少65535”，真实数量保留在诊断中。

稳定输入下，IMU每5 ms通常新增约32个样本、六维力约5个，但FIFO批读、异步相位和时钟误差都会使实际数量变化；这些数只反映接收情况，不控制发布。载荷始终是快照时最新的一条完整样本。valid_mask bit0～5按表中六轴顺序标记，IMU bit6表示温度有效。无效字段置0并清相应有效位；STALE时即使保留历史字段作诊断，也不得当作当前有效测量。

HPM仅对选中样本执行约定的单位和格式转换；六维力原生若输出N·mm必须先除1000，实际单位/符号/轴定义由已核准profile确定。IMU和六维力分别使用各自传感器坐标系，安装变换由配置描述明确，不能默认轴向相同。转换溢出置SATURATED，浮点NaN/Inf不作为有效测量发布。两种帧仍为48 B，保留字段填0，因此本次修改不改变第1节带宽预算。

### 7.4 触觉阵列：每只5×64 B，全部77点

```text
一帧64字节数据区：
Byte 0................7  8...............15  16.........................63
      共同头8 B           分片信息8 B          触点数据48 B（最多16点）
```

| 字节 | 定义 |
|---|---|
| 0～7 | 共同头；同一阵列组的5片使用相同seq和采样时间 |
| 8 | fragment_index：0～4 |
| 9 | fragment_count：固定5 |
| 10～11 | first_point:uint16，依次0、16、32、48、64 |
| 12 | point_count：依次16、16、16、16、13 |
| 13 | point_format：0表示Fx:int8、Fy:int8、Fz:uint8，依次排列 |
| 14～15 | cfg_tag:uint16，为cfg_revision低16位 |
| 16～63 | 点数据；第5片仅用39 B，最后9 B填0 |

5片总共携带`(16×4+13)×3=231 B`触点数据。上位机以“设备ID＋seq＋timestamp＋cfg_tag”重组，并验证各片范围不重叠；完整后才提交一组。初始重组超时建议30 ms；缺片则丢整组并记数，不沿用上组某一片拼成新数据。

### 7.5 触觉合力：每只16 B

| 字节 | 定义 |
|---|---|
| 0～7 | 共同头；本合力流独立seq和采样时间 |
| 8 / 9 / 10 | Fx:int8、Fy:int8、Fz:uint8，保留厂商原码 |
| 11 | 原始设备状态；没有对应状态时填0，由共同头有效位判断可用性 |
| 12～13 | cfg_tag:uint16 |
| 14～15 | 保留0 |

合力与阵列是两次SPI事务，因此默认不承诺属于同一内部采样瞬间。上位机按时间邻近关联，若厂家后来提供锁存/同步机制，再升级关联规则。

触觉的REPEATED依据HPM“成功完整读取”的内部计数判断：同一份缓存被再次发布才置位。不同读取返回相同数值不能据此判重；该计数也不能证明设备内部进行了新采样。阵列5片的flags、report_seq和采样时间必须一致，合力独立判断。

### 7.6 电机命令48 B、结果64 B

**MOTOR_POSITION_CMD / MOTOR_MIT_CMD：**

| 字节 | 定义 |
|---|---|
| 0～3 | version、flags=0、cmd_seq |
| 4～7 | execute_at_us：期望在HPM哪个5 ms节拍执行，HPM时钟低32位 |
| 8～11 | session_id:uint32，本次ARM返回的控制会话 |
| 12～15 | deadline_us:uint32，绝对失效时间，HPM时钟低32位 |
| 16～39 | HEMM原生24 B请求，包括原生N=21及填充；CAN0 ID决定功能号 |
| 40～47 | 保留0 |

主机先对时、ARM取得第一执行时刻和周期，再排入1～2个周期的目标；接收窗最大不超过队列容量覆盖的20 ms。初始建议期限为执行时刻＋4 ms；过期、乱序、重复seq、模式不符、非法浮点/参数范围、未ARM均拒绝。通过ARM返回的周期计算目标时刻，不以主机本地钟直接填字段。后续调整窗口和期限必须带配置版本并重新验收。

**MOTOR_RESULT：**

| 字节 | 定义 |
|---|---|
| 0～7 | 共同头，seq回显命令seq，时间为CAN1接收完成时刻 |
| 8～11 | session_id:uint32 |
| 12～13 | native_function:uint16，原始请求功能号0x110或0x115 |
| 14 | motor_node:uint8 |
| 15 | native_length:uint8，正常为48 |
| 16～63 | 原生48 B运动响应，包含原生Byte0=N=32及填充 |

网关先验证CAN1响应再包装；VALID表示收到有效原生响应，驱动结果成功与否继续看原生结果码。拒绝/响应超时没有有效原生响应时发ACK/EVENT报告错误，不能伪造成功的MOTOR_RESULT。原生运动响应的状态从结果码之后开始，其偏移不同于独立状态查询响应，必须用不同解码函数。

### 7.7 管理与启动状态的最小合同

管理帧也使用8 B共同头。第一版先实现以下固定字段；扩展统计可用CONFIG单参数读取，批量传输另行定义，不能占用周期流的长度。

| 帧 | Byte8之后的字段 |
|---|---|
| STOP，16 B | reason:uint16、reserved:uint16、session_id:uint32；停止不以当前会话匹配作为前提 |
| KEEPALIVE，16 B | session_id:uint32、host_counter:uint32；只维持管理连接，不能代替每周期目标 |
| ARM_CONTROL，32 B | 8～11 boot_id；12～15 host_nonce；16 mode:uint8；17 policy:uint8（0=严格）；18～19 period_us:uint16（5000）；20～23 cfg_revision；24～31保留 |
| ACK，32 B | 8～11 session_id；12～13 request_base；14～15 status；16～19 detail；20～23 value0；24～27 value1；28～31保留；seq回显请求 |
| HEARTBEAT，32 B | 8～11 boot_id；12～15 uptime_ms；16～19 ready_mask；20～23 fault_mask；24～27 cfg_revision；28 runtime_state；29 motor_state；30～31保留 |
| EVENT，32 B | 8～9 event_code；10 source；11 severity；12～15 counter；16～19 detail0；20～23 detail1；24～27 session_id；28～31保留 |
| CONFIG_REQ/RSP，32 B | 8～9 key；10 operation；11 value_type；12～15 cfg_revision；16～23 value（最多8 B）；24～25 status；26～31保留 |

ARM成功以ACK返回新session_id，value0为首个execute_at_us、value1为period_us。boot_id每次启动改变且尽量避免重复，session_id每次重新ARM改变；它们用于排除旧报文，不作为安全认证。只有初始化通过、停止已确认、模式合法且所需传感器就绪时允许ARM。第一版把两触觉、IMU、六维力都列为运动所需设备；允许降级运动必须另有明确配置。

TIME_REQ：Byte8～15为主机t1:uint64；TIME_RSP的Byte8～15回显t1，Byte16～23为HPM收到请求的t2:uint64，Byte24～31为HPM提交回复的t3:uint64。主机记录收到回复的t4估算时钟偏移和往返延迟。t3若只能在软件入硬件队列前记录，须测量并计入排队误差；此机制不宣称达到硬件同步精度。

status建议固定：0=OK，1=BAD_LENGTH，2=BAD_VERSION，3=BAD_STATE，4=BAD_SESSION，5=BAD_SEQUENCE，6=EXPIRED，7=QUEUE_FULL，8=BAD_PARAMETER，9=SOURCE_NOT_READY，10=RESULT_UNKNOWN，11=BUS_FAULT。周期命令正常不发ACK；只在拒绝/未知结果时使用。

## 8. 任务调度与输出节奏

### 8.1 任务分工

| 执行单元 | 触发 | 主要工作 |
|---|---|---|
| SPI/UART/CAN ISR | 硬件事件 | 移出易溢出的硬件数据/状态、记时间、通知任务；不打印、不等待，业务解析与快照更新交给任务 |
| MotorTask | 5 ms绝对节拍＋CAN1 RX＋STOP | 独占CAN1控制发送、管理在途事务和期限；STOP立即唤醒 |
| ImuTask | FIFO水位/DRDY/DMA完成 | 及时批读，逐样本校验并更新latest；禁止阻塞等CAN0 |
| ForceTask | DMA进度/接收事件 | 逐字节流解帧，完整有效六轴组覆盖latest |
| TactileTask | 每设备独立约12 ms截止时刻 | 发起DMA事务、完整性检查，分别更新阵列/合力latest |
| SensorReportTask | IMU/六维力各5 ms；触觉各83.3 Hz | 复制对应latest，计算重复/陈旧/新增计数，整体发布或替换READY |
| Can0RxTask | CAN0 RX | 严格校验后路由命令/管理；STOP不经过普通拥塞路径 |
| Can0TxTask | READY/电机回执就绪、TX完成、期限/错误事件 | 根据优先级和期限取完整记录到ACTIVE，编码、提交和回收 |
| Startup/HealthTask | 1～10 ms状态推进 | 启动步骤、超时、健康监控、低频诊断；不占用采集任务等待 |

STOP和电机控制具有最高业务优先级；DMA/FIFO服务也必须在溢出前得到运行机会。具体RTOS优先级和每次处理批量根据最坏执行时间确定，不能仅靠“所有采集任务最高优先级”。低频日志最低优先级，输出限流；看门狗检查每个关键任务的进度，不因某个循环仍运行就一直喂狗。

### 8.2 CAN0发送策略

1. IMU和六维力各自的5 ms deadline到期就复制latest并发布READY，不等待新输入或另一设备；无新值、无有效值时按第5.4节发布相应状态。每流READY最多1条，发布新记录时整体替换旧待发记录并计数。电机结果到达即进入高优先级反馈FIFO，保持与命令关联，不采用READY替换策略。
2. 两只触觉读取相位约错开6 ms；各自83.3 Hz发布任务在合适相位复制完整快照，分别更新阵列和合力READY。调度器取阵列READY到ACTIVE后再发5片，分片允许被高优先级帧插入，但期间不能切换成更新的latest或READY。旧ACTIVE完成/确认取消后，才取该流最新READY。
3. 总线ID提供的是“已参与仲裁的帧”之间的优先级。硬件TX若是FIFO，把许多触觉帧提前塞满仍会阻塞高优先级请求；BSP应使用按ID仲裁的待发缓冲，或保留专用TX资源并限制低优先级预提交数量。
4. 传感器记录从生成到完成的驻留预算初值：IMU/六维力15 ms、触觉24 ms，记录`created_us`和绝对`tx_deadline_us`，二者仅为内部调度字段，不替换线上源采样时间。取READY前及每次提交硬件前检查期限；过期READY整条丢弃。ACTIVE超期则停止提交后续片，已提交部分先等待完成或确认取消后再回收，统计帧/组丢弃；控制器无法及时取消时按总线故障处理，不能宣称硬截止必达。电机使用第6节事务期限。
5. 管理帧正常流量以40帧/s等效预算限流；EVENT同类合并，严重故障立即发送。日志/升级不与正常控制无限争用。
6. 周期任务使用硬件计时或绝对deadline推进；超过周期时统计missed_period，不连续补发多条过期命令来“追赶”。
7. TX任务空闲时等待通知；控制器忙返回`BUSY`后保留ACTIVE，不反复出队/回队，不自旋。初版限制全CAN0最多预提交1个低优先级传感器帧，保留高优先级资源；多邮箱方案须记录硬件槽位与ACTIVE的关联。每次传感器帧完成后重新仲裁软件优先级，不一次性预提交5个触觉片。
8. CAN0断线/恢复由TX任务处理所有ACTIVE与硬件待发帧；恢复前确认旧帧完成或撤销，清空各流旧READY并通知发布任务在下一到期时生成新快照。恢复过程不扫描回放历史，电机仍按第6节停止并重新建立会话。

这里的200 Hz是HPM定时生成上报记录的名义频率，不保证每条都是新测量，也不保证CAN帧在精确时刻上总线。记录里保留源采样时间和重复/陈旧状态；上位机做控制融合时检查这些信息与各流时间差。总线排队延迟和发布任务调度抖动单独测量。

## 9. 独立 app_startup.c：检测后才允许控制

### 9.1 启动状态机

```text
系统：BOOT → DIAGNOSTIC_READY → SENSOR_READY → CONTROL_READY
                                                ↓ 显式ARM
                                              ARMED → RUN
任意阶段：单设备失败 → DEGRADED（仍允许诊断和已正常传感器上报）
运动中关键设备失效/通信异常 → STOPPING → FAULT，禁止自动恢复运动
```

CAN0尽早初始化，以便上位机看到启动进度。`SENSOR_READY`、`CONTROL_READY`与`ARMED`是不同状态；传感器有数据不等于允许电机使能。启动过程不自动清零、标定、运动或改写未知的永久参数。

每个设备独立推进`POWER_WAIT → BUS_INIT → PROBE → CONFIGURE → VERIFY_STREAM → READY`。任何步骤都有截止时间和有限重试；一个设备失败不会让系统卡在无限while循环。对外ready_mask逐设备报告，不以一个全局“init成功”掩盖局部故障。

| 设备 | 检测内容 | READY条件 |
|---|---|---|
| 触觉1/2 | 模式脚、SPI状态、型号/长度、厂商CRC、阵列和合力 | 连续完整有效读回；格式为77点；实际更新/读取节奏符合配置 |
| IMU | 身份、复位、ODR/量程/FIFO配置读回 | 连续有效FIFO包、时间递增、观察到接近6400 Hz；设备就绪且定时快照未超龄才置VALID |
| 六维力 | 已存在上传流或串口配置、主动启动命令、profile/CRC/单位 | 已核准格式，连续有效六轴包，观察到1000 Hz；不能仅凭收到任意字节就就绪 |
| HEMM | CAN1速率、节点响应、固件/状态、告警、当前使能状态 | 身份与响应匹配，状态可读取，停止状态已确认；200 Hz能力单独验收 |
| CAN0 | 收发器/控制器配置、错误状态、主机连接/对时 | 诊断可工作；运动还需建立会话与目标队列 |

没有源序号的触觉，“读回节奏符合配置”不能证明每次恰好是不同内部采样；将此限制保留在诊断中。HPM热重启而外设未掉电时，先检测现态，再决定是否重新配置。

### 9.2 C 文件骨架

```c
typedef enum {
    DEV_POWER_WAIT, DEV_BUS_INIT, DEV_PROBE, DEV_CONFIGURE,
    DEV_VERIFY_STREAM, DEV_READY, DEV_FAILED
} dev_boot_state_t;

typedef struct {
    dev_boot_state_t state;
    uint64_t deadline_us;
    uint32_t valid_samples;
    uint16_t last_error;
    uint8_t retries;
} device_boot_t;

/* 每次只推进有限工作；异步I/O完成由驱动通知，不能在这里忙等。 */
void app_startup_step(uint64_t now_us)
{
    tactile_startup_step(0, now_us);
    tactile_startup_step(1, now_us);
    imu_startup_step(now_us);
    force_startup_step(now_us);
    motor_startup_step(now_us);

    app_health_update_ready_masks();
    app_runtime_update_readiness(); /* 此函数不得隐式使能电机 */
}
```

驱动返回`PENDING / STEP_OK / ERROR`，Startup负责重试和总体状态，驱动负责具体寄存器/协议时序。VERIFY_STREAM建议连续观察约100 ms～1 s并报告实测率；各设备上电等待值必须使用其数据手册值，不能统一硬编码一个延时。

## 10. 关键接口与实现顺序

### 10.1 数据对象与模块接口

```c
/* RAM内部结构；线上布局必须由gateway_encode显式编码。 */
typedef struct {
    uint64_t sample_time_us;
    uint64_t valid_rx_count;      /* 累计有效接收数，与数据一起复制；不直接上CAN */
    uint32_t sample_seq;
    uint32_t cfg_revision;
    uint16_t valid_mask;
    uint8_t flags;
} sample_meta_t;

typedef struct { sample_meta_t meta; int16_t a[3], g[3], temp; } imu_raw_t;
typedef struct { sample_meta_t meta; float axis[6]; } force_raw_t;

/* update由采集任务调用；store内递增序号/有效计数并完整提交。 */
void imu_latest_update(const imu_raw_t *sample);
void force_latest_update(const force_raw_t *sample);
/* copy将完整快照复制到调用方内存；从未有样本时返回false。 */
bool imu_latest_copy(imu_raw_t *out);
bool force_latest_copy(force_raw_t *out);
void sensor_report_run_due(uint64_t now_us);     /* 按绝对时间，非按输入计数 */
void can0_publish_ready_records(uint64_t now_us);
/* stream_id_t/sensor_report_t为内部类型，含流ID、快照、report_seq及调度期限。 */
typedef enum { REPORT_ACCEPTED, REPORT_REPLACED, REPORT_REJECTED_DISABLED }
    report_publish_result_t;
report_publish_result_t sensor_mailbox_publish_copy(
    stream_id_t stream, const sensor_report_t *record);
/* 仅TX任务调用；调用前确认本流ACTIVE空闲，out指向其私有ACTIVE存储。 */
bool sensor_mailbox_take_copy(stream_id_t stream, sensor_report_t *out);
typedef enum { MOTOR_ENQUEUE_OK, MOTOR_ENQUEUE_FULL,
               MOTOR_ENQUEUE_EXPIRED, MOTOR_ENQUEUE_BAD_STATE }
    motor_enqueue_result_t;
motor_enqueue_result_t motor_bridge_enqueue(const motor_command_t *command);
bool motor_state_latest_copy(motor_state_t *out); /* 状态及元数据一次完整复制 */
void motor_bridge_on_can1_rx(const can_frame_t *frame, uint64_t rx_us);
void motor_bridge_on_tx_complete(uint64_t tx_us);
void motor_bridge_tick(uint64_t now_us);
void motor_bridge_request_stop(uint16_t reason);
```

采集回调处理“数据到了”这一件事：完整校验通过后调用`*_latest_update()`，不触发周期上报。`sensor_report_run_due()`处理“发布时间到了”这一件事：读取各自latest，复制后再进行单位/格式转换、有效性判定和发布READY。IMU选中样本只做约定单位转换、范围检查与四舍五入；原始缓存没有数值平滑历史窗口。示例中的内部消息类型由`gateway_messages.h`定义，接口片段不是可独立编译的固件。

```text
采集任务收到完整有效样本：
  获取本设备latest锁
  递增内部有效接收计数/源序号，保存整组值、真实采样时间和配置版本
  释放锁；继续解析后续输入

定时发布任务：
  对每个到期的数据流：
    分配本次report_seq
    在同一锁下复制完整latest和相关状态，立即释放锁
    首次无样本 → 生成VALID=0、STALE=1的记录
    有样本 → 保留源时间/序号，计算new_sample_count、REPEATED、年龄和VALID
    将快照编码所需字段整理为本次输出记录，设置生成时间及TX期限
    更新本流快照比较基准；调用sensor_mailbox_publish_copy()
    ACCEPTED/REPLACED → 唤醒TX；REPLACED的计数与DROPPED由邮箱层记录，不重复计数
    REJECTED_DISABLED → 记录本次输出丢弃，不阻塞采集或等待CAN恢复
    按既定相位把deadline推进到当前时间之后，统计跳过周期；不补发旧周期

sensor_mailbox_publish_copy()：
  获取本流邮箱锁
  发布被禁用 → 释放锁，返回REJECTED_DISABLED
  记住ready标志；将新记录完整复制进READY
  若原有READY → 计ready_replaced/输出丢弃，给替代记录置DROPPED
  ready=true，释放锁，返回ACCEPTED或REPLACED

CAN0 TX任务：
  优先处理STOP相关事件、电机回执和故障；处理TX完成/错误，回收已无硬件引用的对象
  按优先级选传感器流；本流无ACTIVE时：
    获取邮箱锁，若ready则复制READY到ACTIVE并清ready，立即释放锁
  检查ACTIVE期限；有效则编码下一帧，提交硬件并保存关联
  BUSY → 保持ACTIVE，等待完成/期限事件；成功提交 → 等待真实TX完成
  单帧完成 → 回收ACTIVE；触觉一片完成 → 推进分片索引，之后重新仲裁优先级
  触觉5片均完成 → 回收该组ACTIVE；超期/故障取消 → 确认无硬件引用后回收并统计
  没有可运行工作 → 等待任务通知/最近期限；不忙等
```

计数基准随“记录生成”推进，即使该条后来在READY被替换或被TX任务丢弃也不回退；主机通过report_seq缺口和诊断识别输出丢失。READY替换不将旧记录的`new_sample_count`相加进新记录；该字段仍表示相邻两次定时快照间的有效输入数。快照值、采样时间、配置和计数必须同锁复制，禁止分别读取形成跨样本组合。配置切换后清空有效状态和比较基准，并让TX任务丢弃旧配置READY、取消旧ACTIVE；确认旧引用结束后再发布新配置，下一份新样本到来即可在下次定时读取，不要求积满若干样本。

电机周期逻辑应表达为状态机，而不是在CAN0中断里直接转发：

```text
收到CAN0命令：
  校验ID/帧长/版本/会话/模式/参数/时间窗
  校验序号与期望执行节拍，拷贝为独立队列条目
  若拒绝则反馈错误；不发送CAN1运动命令
  当前会话队列满/有效周期命令超期 → 停止；旧会话等普通拒绝不触发新动作

5 ms控制节拍、期限事件或STOP唤醒（节拍到来才取新运动目标）：
  STOP已锁存 → 撤销旧待发、执行停止状态机，返回
  先处理已有RX事件，并以其接收时间判断是否按时
  在途事务已超时 → 结果未知、失效会话、停止，返回
  非控制节拍事件 → 处理期限/状态后返回，不取未来目标
  尚有在途事务 → 本节拍无法正常执行时进入调度故障，不能再叠加请求
  取恰好对应本节拍的命令；缺失/超期 → 停止
  提交CAN1发送；跟踪发送完成和响应期限

收到CAN1响应：
  校验FD/扩展ID/节点/功能/N/实际帧长
  按正常运动、停止确认、离散管理分别路由；旧运动ACK只记诊断
  正常运动分支匹配当前事务，并按rx_us检查响应截止时刻
  超期 → 结果未知、停止；不伪造按时成功反馈
  按时 → 包装真实原生响应与序号，完整更新电机状态latest
  提交反馈FIFO成功 → 释放事务；FULL → 锁存反馈溢出，停止正常运动并发预留故障通知
  原生result非0/影响运动的告警/模式不符 → 停止；否则更新正常状态
  停止确认分支只使用独立状态查询证据，不用旧运动ACK确认停机
```

CAN0异常断线时继续解析原始传感器数据并更新latest，丢弃过期输出；恢复后从最新快照重新发布并报告丢失计数，不回放旧传感器记录或历史运动命令。

### 10.2 分阶段落地

1. **BSP与时钟**：确定HPM型号和引脚/DMA分配，分别验证3路SPI、UART DMA、CAN0 1M/5M与CAN1 1M/1M；实现64位微秒时间和中断时间标记。
2. **独立设备驱动与启动检测**：每次只接一种外设，完成真实报文向量、CRC、配置读回；抓取并核准六维力1000 Hz浮点主动包；此时电机保持停机。
3. **latest缓存与定时发布**：先验证IMU6400 Hz、六维力1000 Hz输入被逐包解析和计数，再启用独立5 ms发布；触觉按83.3 Hz复制完整77点和合力。实现6个流的READY/ACTIVE及明确返回值，验证发送变慢时READY只保留最新记录、ACTIVE分片内容不变。
4. **CAN0编解码与上位机**：先用固定测试向量验证48/64 B字段和触觉5片重组，再接真实数据；完成时间展开、启动状态、丢包/有效性显示。
5. **电机桥接**：先核对停机状态的原生请求/应答和结果偏移，随后在允许运动的台架上验证位置/MIT 200 Hz，测量最坏响应、STOP、失联与迟到回复行为。
6. **联合压力与故障测试**：全部输入最高档，CAN0按默认83.3/200 Hz输出；验证队列有界、时限、重启和恢复策略，再冻结协议与参数。

### 10.3 第一版验收条件

| 项目 | 验收要求 |
|---|---|
| 连续运行 | 默认配置至少连续30分钟；记录CPU负载、各队列高水位、CAN错误计数、采集与发送丢失 |
| 输入与输出率 | IMU输入约6400、六维力输入约1000；上报记录各由HPM 5 ms时基产生。触觉每只约83.3 Hz；分别统计新测量率、上报率与实际TX率，重复值必须标明 |
| 触觉完整性 | 每组77点全部重组、无跨组混片，合力独立有效；缺片超时可检测 |
| 按时间取最新值 | 用带采样时间/到达时间的输入记录验证：每次实际执行定时快照时选取已解析完成的最新样本；改变输入相位/速率不改变发布周期，不要求源序号固定步长 |
| 重复和陈旧 | 暂停输入后上报仍按周期产生；源时间/源序号不变，REPEATED=1，新增计数为0；超过阈值STALE=1且VALID=0；无首帧时不发布有效全零 |
| 快照一致性 | 并发更新时六轴、时间、序号和计数属于同一样本；触觉第2～5片发送期间更新latest也不改变当前组 |
| READY替换 | 暂停CAN0消费，连续生成A/B/C三条记录；每流READY只保留C，替换计数增加2；无ACTIVE时恢复发送取C，不依次补发A/B |
| ACTIVE所有权 | A组已发1片时生成B/C：A剩余片仍来自A，READY保留C；A完成或确认取消后才取C，无重复回收或DMA引用被覆盖 |
| 通知与提交忙 | 通知合并/先到、控制器BUSY、TX完成延迟时不丢唤醒、不忙等；所有业务模块仅经对应CAN任务提交 |
| 命令/回执有界 | FIFO满返回明确状态并按第6节停止，不能当成已执行成功；状态latest更新不能覆盖或代替命令回执 |
| 电机200 Hz | 两种模式分别验证5 ms节拍、在途不重叠、回应时间达到设定期限；超时不得误关联下一命令 |
| CAN0容量 | 分析仪实测占用与约27%预算相符；测量突发排队和最坏反馈年龄，而非只看平均带宽 |
| 解析边界 | UART拆包/粘包、CRC错、插入/缺失字节、DMA环回绕均能恢复；SPI/CAN长度错误不越界 |
| 故障行为 | STOP时普通队列满、CAN0断线、CAN1 bus-off、传感器拔除、HPM热重启均不重放旧运动命令 |
| 回绕与会话 | 模拟微秒32位回绕、序号回绕、旧会话/重复包；对时和重组仍正确 |
| 启动可诊断 | 单设备失败能由CAN0定位阶段/错误；未通过就绪条件不能ARM |

计数器至少包括：各设备完整有效输入数、CRC/格式错、FIFO/DMA溢出、未知数量丢失、定时快照数、重复快照数、陈旧快照数、发布错过周期、ready_replaced、输出拒绝/过期/丢弃、触觉组丢弃、ACTIVE最大驻留时间、各FIFO高水位、TX提交忙/失败/完成数、CAN错误/bus-off、控制缺周期、拒绝命令、响应超时和迟到回复。计数累计与瞬时flags分开，正常latest覆盖不计为异常丢失；一次READY替换只计一次输出丢弃。

## 11. 实施前需要核准的具体项目

以下问题不改变已确定的拓扑与默认输出率，但影响驱动配置和验收：

1. HPM具体料号、板卡引脚、3路独立SPI和DMA资源、CAN FD收发器5M能力。
2. 六维力确切型号/固件、串口波特率设置方法、1000 Hz浮点主动上传的完整字节布局、校验和单位；停止上传的可用发送窗口。
3. 3025的SPI时钟上限、逐点标度、是否支持整组锁存/更新指示；不能用提高SPI轮询次数冒充更多新样本。
4. HEMM固件在位置和MIT模式下的200 Hz持续控制能力、最大应答时间、停止写法与停止确认、异常/租约行为。
5. IMU/六维力安装坐标系与转换标度、选中样本时间戳精度；源时钟到HPM时钟的映射误差。

启动检测与配置描述应显式体现上述状态：已核准、未核准、测试失败。对未核准设备保持诊断可用，但不伪造有效数据或“全部初始化成功”。

## 12. 资料依据

本稿中的目录、缓冲容量、CAN0 ID与字段、队列策略、调度窗口和验收时限均是**本项目设计建议**；原生协议参数来自以下资料。资料中的操作说明仅作为技术依据，不构成自动执行清零、写参数或使能电机的指令。

- **[S1] 帕西尼 PX-6AX GEN3 用户手册 V1.0.5**：[本地PDF](<D:/project/供应商资料/帕西尼/GEN3标准多维触觉传感器产品资料包_20260114/GEN3标准多维触觉传感器产品资料包_20260114/【01】User Mannual 用户手册/帕西尼 PX-6AX GEN3 系列多维触觉传感器用户手册_V1.0.5.pdf>)。3025规格、77点、83.3 Hz；SPI通信与1038/1008寄存器数据格式。
- **[S2] TDK ICM-45686 DS-000577 Rev1.0**：[本地PDF](<D:/BaiduNetdiskDownload/ICM45686/ICM45686/ICM45686/DS-000577_ICM-45686.pdf>)。FIFO格式及ACCEL_CONFIG0/GYRO_CONFIG0、FIFO抽取设置；6400 Hz为本稿所选最高六轴ODR配置。
- **[S3] 六维力传感器说明**：[本地PDF](<C:/Users/jiangwl/Documents/xwechat_files/wxid_gzgcmi0ugqgw22_5ab1/msg/file/2026-11/六维力传感器说明.pdf>)。印刷页8～9的RS485/Modbus说明、主动上传速率与启动命令；本项目使用RS485资料，CAN协议节不用于本版驱动。
- **[S4] HEMM XQ2 CAN FD Communication Protocol**：[英文原稿](<D:/project/jiazhua/HEMM_XQ2_CANFD_Communication_Protocol_EN.pdf>)；[已译中文PDF](<C:/Users/jiangwl/Documents/ChatGPT/夹爪/output/pdf/HEMM_XQ2_CANFD_通信协议与上位机用户手册_中文.pdf>)。CAN FD链路、租约、扩展ID、位置/MIT运动与响应布局。
- **[S5] Linux CAN长度定义与帧字段**：[include/linux/can/length.h](https://github.com/torvalds/linux/blob/master/include/linux/can/length.h)。作为CAN FD合法数据长度、帧字段和带宽估算的公开实现参考；本文占用值为按字段推导的工程估算。
- **[S6] HPM SDK**：[官方仓库](https://github.com/hpmicro/hpm_sdk)、[CAN驱动接口](https://github.com/hpmicro/hpm_sdk/blob/main/drivers/inc/hpm_can_drv.h)、[MCAN配置接口](https://hpm-sdk.readthedocs.io/en/v1.13.0/api_doc/structmcan__config__struct.html)。实际工程固定SDK版本，并根据目标芯片选择CAN或MCAN适配。
- **[S7] Bosch CAN FD**：[官方协议介绍](https://www.bosch-semiconductors.com/products/ip-modules/can-protocols/can-fd/)。仲裁段与数据段速率、FD帧机制参考。
- **[S8] 本地 roboto_origin 工程，2026-12-03检查版本**：参考其通信与状态缓存组织，未复制Linux线程/ROS实现到HPM。关键入口：[CAN队列及容量](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/motors/src/protocol/can/socket_can.hpp:40)、[按接口共享及入队/发送实现](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/motors/src/protocol/can/socket_can.cpp:30)、[电机状态变量](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/motors/include/motor_driver.hpp:308)、[IMU接收更新与加锁读取](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/imu/src/drivers/hipnuc/hipnuc_imu_driver.cpp:55)、[机器人层状态复制](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/inference/src/robot_interface.cpp:130)、[定时发布循环](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/inference/src/inference_node.cpp:315)、[KeepLast(1)配置](C:/Users/jiangwl/Documents/ChatGPT/AI_PI/third_party/roboparty/roboto_origin/modules/roboparty_deploy/src/inference/src/inference_node.hpp:141)。本稿的READY/ACTIVE、整条快照、源时间保留和电机事务期限为HPM适配设计，不声称参考工程原样实现这些机制。
