# 配置命令与循环控制命令：二指夹爪、Sharpa、舞肌

核查日期：2026-12-11。基准仍为本项目 `main/` CAN0 v0x21、Sharpa W01/SDK 5.2.0、舞肌 Hand 2.3/SDK v2026.12.7。依据已下载的官方文档、头文件与本项目当前源码；本次没有执行设备命令。

**核心结论：三个系统都能分出配置与循环控制，但配置覆盖范围、参数放在哪一类报文里、周期是否强制、反馈是否逐条对应目标，差异很大。** 本项目并不缺循环控制接口；主要区别是对外配置项少，且循环运动采用带期限的事务应答。

## 1. 先区分四种语义

| 类别 | 用途 | 典型内容 |
|---|---|---|
| 非周期配置 | 读取或修改控制规则与设备参数 | 增益、限幅、滤波、上报频率、网络参数；是否持久化逐项定义 |
| 非周期管理动作 | 改变运行状态或启动任务 | 使能、失能、急停、校准、复位、升级；不宜全部称为参数写入 |
| 周期目标 | 由控制程序持续产生目标 | q、dq、前馈力矩；某些协议还把 Kp/Kd 或轨迹约束放入每帧 |
| 周期状态 | 设备持续输出实际状态 | 位置、速度、力矩、传感器和质量标志；可能是独立流，也可能随每个控制事务返回 |

“配置”不等于“写 Flash”，“周期”也不必然表示应用必须以规格表里的最高频率调用。下面逐项区分。

## 2. 三方对比

| 比较项 | 本项目二指夹爪 CAN0 | Sharpa W01 / SDK 5.2.0 | 舞肌 Hand 2 / SDK 2026.12.7 |
|---|---|---|---|
| 配置入口 | CONFIG_REQ/RSP，key/op/type/value/revision | get_parameter/set_parameter；另有模式、控制源、限幅系数等专用接口 | 参数 GET/SET；动作 execute；数据 PUB/SUB，资源明确标记支持哪些操作 |
| 已开放配置范围 | 4 个可写项：IMU、六维力、触觉1、触觉2的 CAN0 上报频率；另有只读统计和身份 | 默认 MIT 参数、导纳参数、电流/速度缩放、保护、设备参数等 | MIT 增益、力矩限幅、位置指令低通、前馈、网络、零点、流输出率等 |
| 模式/使能 | ARM 选择 POSITION/MIT，STOP 结束会话；切模式须停止后重新 ARM | set_control_mode、set_enable_state、set_control_source 分开；部分操作会改变使能状态 | control_mode().set 与 enable/disable/clear_fault/emergency_stop 分开 |
| 位置循环目标 | q、vmax、accel、decel；这些约束每帧都带 | 22 维 q，可选插值 | 20 维 JointCommand 中只有 position 在 Position 模式生效；低通和限幅另行配置 |
| MIT 循环目标 | 单轴 q、dq、Kp、Kd、tau_ff，每帧都带 | 22 维 q、dq、tau_ff，可选每帧 kp/kd | 20 维 q、dq、effort；kp/kd 不在 JointCommand 内，另行 SET |
| 增益的两种用法 | 当前没有独立的 CAN0 默认增益配置；直接随每帧更新 | 既有默认配置 mit_kp/mit_kd，也有运行期每帧 PD；省略运行期 PD 时固件采用默认组 | MIT_V2 增益独立配置；上电为0，需明确设置并读回后再使能 |
| 循环发送频率 | **协议强制 5 ms 节拍**，execute 每次 +5000 μs、seq +1；不是发一次后无限期保持 | 状态/控制标称500 Hz；公开资料未确认 set 调用与网络发送的具体调度。官方位置示例约100 Hz调用并使用插值，不能要求应用必定500 Hz | send 每调用一次发送一帧，调用方决定频率，最高1000 Hz；官方有200 Hz发布和50 Hz扫动示例，不要求所有程序固定1 kHz |
| 配置成功如何确认 | 正常返回32 B CONFIG_RSP，包含当前value/revision/status；不另发普通ACK | API 返回 Error/查询值；有请求响应语义，但逐个函数的线协议映射与生效规则并未全部公开 | 参数 set 等待设备确认；错误通过异常/状态返回；关键参数可 GET 读回 |
| 循环目标成功如何确认 | 正常目标最终对应64 B MOTOR_RESULT，带该目标seq/session和真实电机响应；拒绝返回ACK，超时走错误/停止流程 | 没有公开每条目标和状态一一对应的确认合同；API成功不能解释为机械到位 | PUB send 交给传输层即返回，不等设备应答；成功不能证明设备收到或已到位 |
| 实际状态来源 | 电机结果随控制事务返回，没有另一套独立200 Hz电机状态广播；传感器是独立定时流 | get_states 读取最近状态包；状态含序号/时间，不应当作每条目标完成ACK | joint_states 是独立订阅流，原生1000 Hz；与每次send不是一问一答 |
| 运动中修改配置 | CONFIG READ允许；4项WRITE须DISARMED、无ACTIVE/在途TX、revision匹配；Kp/Kd等仍可在每周期目标中变化 | 电流/速度系数明确可运行期调整；其他硬件设置可能涉及失能再使能，不可一概称无缝修改 | 按参数要求处理；模式切换等先失能，不能把所有SET都视为可任意插入控制环 |
| 掉电保存 | CONFIG全部只存RAM，复位默认；不改变源采样率或电机5 ms周期 | 运行期MIT PD明确不持久；通用JSON参数不能一概断言都写Flash | 模式、MIT_V2增益、一般限幅/位置低通等运行期设置不持久；IP/端口等持久化；current_scale是有单独规则的持久项 |
| 循环中断 | 缺周期目标/超期/响应超时触发停止；KEEPALIVE不能替代目标 | 未公开确认上位机断链或缺目标后的具体动作 | 上位机断连不自动失能，可能持续按最后目标出力；内部总线超时是另外的保护 |

本项目来源：[配置处理](sources/gripper/app_runtime.c)、[逐帧目标与主机编解码](sources/gripper/can0_host.py)、[节拍与会话检查](sources/gripper/motor_bridge.c)、[配置表](sources/gripper/diagnostics.md)。

Sharpa 来源：[5.2.0 发行包](https://github.com/sharpa-robotics/sharpa-wave-sdk/releases/tag/v5.2.0)中的 [头文件](sources/sharpa/sdk_arm_5.2.0/include/SharpaWaveSDK.h)，[参数说明](https://sharpa-robotics.github.io/sharpa-docs/?lang=en#2-3-7-generic-parameter-access)、[MIT控制](https://sharpa-robotics.github.io/sharpa-docs/?lang=en#2-4-6-mit-control)、[状态读取](https://sharpa-robotics.github.io/sharpa-docs/?lang=en#2-4-7-reading-joint-state)。

舞肌来源：[GET/SET/执行/PUB/SUB](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)、[Hand 2接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md)、[MIT模式参数](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/mit-control.md)、[使能与断连](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/enable-and-faults.md)。本地备份见 [subscription.md](sources/wuji/sdk_latest/api/subscription.md)、[wuji-hand-2.md](sources/wuji/sdk_latest/api/wuji-hand-2.md)。

## 3. 本项目字节与事务层面的区别

以默认节点1举例，下面ID均为CAN0标准ID：

| 报文 | ID / 长度 | 核心内容 | 反馈/调度 |
|---|---|---|---|
| CONFIG_REQ | 0x601 / 32 B | key、read/write、type、cfg_revision、value | CONFIG_RSP=0x621，32 B；回显seq/key/op/type，返回revision/value/status |
| ARM | 0x0C1 / 32 B | boot_id、模式、5000 μs周期、cfg_revision | ACK返回新session及首个执行时刻；不是持久写模式 |
| POSITION | 0x101 / 48 B | seq、session、execute、deadline；q/vmax/accel/decel | MOTOR_RESULT=0x181，64 B |
| MIT | 0x121 / 48 B | seq、session、execute、deadline；q/dq/Kp/Kd/tau_ff | 同上，每条结果关联目标 |
| 传感器 | 不同流独立ID | 源采样时间、源/报告序号、有效性/陈旧/重复等 | 按各流频率主动发布，与MOTOR_RESULT分开 |

CONFIG写成功时配置版本加1并重建传感器发布基准。它不设置电机内部PID、零点、电流包络或固件参数；HEMM内部有相应功能，不表示CAN0网关已经开放。

控制队列最多4个目标、最多提前20 ms，deadline−execute不超过4 ms。同一会话只接受ARM选择的模式。运动目标的参数可逐帧变化，但仍受范围与时间检查。

TIME/CONFIG普通管理应答合计限20帧/s，运动目标/结果按200 Hz设计。软件发送优先级是 EVENT → ACK → MOTOR_RESULT → 到限流时刻的管理应答 → 传感器 → HEARTBEAT；不能笼统说配置永远排在所有周期数据之后。CAN线上仲裁还受ID大小影响。

以上是代码定义的合同，完整实板验收仍未完成；默认六维力profile未核准时不能ARM。[验证边界](sources/gripper/validation.md)。

## 4. 两个灵巧手接口容易误读的地方

**Sharpa 的 Kp/Kd 同时有配置与运行期两条路径。**不能只看旧手册中的set_parameter就认为每帧MIT只含q/dq/tau；5.2.0头文件明确允许每次提交运行期kp/kd。该运行期PD不持久化，未提供时由固件选择默认参数组。

Sharpa头文件表明控制输入涉及UDP，通信错误和响应也涉及TCP；可以确认存在这类分工，但没有完整依据把每一个配置函数逐项标注为TCP。公开的config.yaml还包含SDK/UI进程间端口，不能混为设备线协议。

Sharpa手册与5.2.0头文件对控制源接口存在不一致：手册笼统说模式/控制源修改会使能；5.2.0头文件明确set_control_mode返回前使能，而set_control_source不改使能。对接应按固定版本核对，不能统一当作纯参数写入。

**舞肌的发布与接收不是“设置目标后每次GET状态”。**joint_command发布一帧后即可继续，joint_states通过订阅接收；订阅端缓存未读帧，最多1024帧，溢出丢最老。recv取最早未读帧，空时返回None。若控制程序只需要最新状态，应按官方示例排空未读队列或使用适当回调，避免处理积压的旧反馈。此处不同于本项目传感器发送端每流只留一个READY最新快照。

舞肌还提供异步MIT参数更新，后台只保留最新待写参数；它仍然是独立配置事务，不表示Kp/Kd与某一帧q/dq/effort原子绑定。控制模式也逐关节写入和读回，部分关节修改失败时，已完成的修改不会自动回滚；上位机应核对整手状态。

舞肌ConnectOptions文档中的默认1000 ms/3次重试描述连接过程，不能未经证据直接当成每个SET或周期PUB的超时策略。PUB成功不等待设备回应，也没有公开保证该发布器后台持续重发最后目标。

## 5. 旧舞肌USB的SDO/PDO对应关系

旧USB手公开源码最直观地体现两类通道：

- **SDO（type 0x21）**：带index/subindex的对象读写及成功/失败应答，用于使能、控制模式、限流、PDO映射/使能/周期等。
- **PDO（type 0x11）**：按预先配置的布局交换整手目标/状态，旧目标含20个位置和时间戳；不是每周期重新列出对象索引。
- SDK的实时控制器在后台以500 Hz循环，应用侧更新目标缓存；这与新版Hand 2的每次PUB send发送一帧不同。产品标称1 kHz不能代替具体SDK实现频率。

这属于旧USB自定义实现，不代表标准CANopen线格式，也不能套用到Hand 2的UDP接口。依据为固定commit的 [protocol.hpp](https://github.com/wuji-technology/wujihandpy/blob/468e169a82b97800dd3fad3ebbc02162138a4ff7/wujihandcpp/src/protocol/protocol.hpp)及下载的 [旧源码](sources/wuji/hand1_source/)。

## 6. 对当前夹爪的判断

从这次比较看，本项目已有明确的配置与循环消息分类。与两款灵巧手相比，主要差距是：**对外配置能力覆盖较少、缺少设备能力/参数资源发现；循环控制本身已经包含较完整的目标参数、会话和时间约束。**

如果后续统一接口，应该分别定义“运行期默认参数”“每周期覆盖参数”“需要停机的维护参数”，再为每项写清单位、作用域、生效时刻、回读方式、是否持久化与重复写入语义。没有必要仅因参数名叫Kp/Kd就把它强制移到配置帧，也不宜把所有配置调用塞进实时循环。
