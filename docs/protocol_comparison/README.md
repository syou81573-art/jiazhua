# Sharpa、舞肌灵巧手与本项目二指夹爪：通信协议功能对比

核查与下载日期：2026-12-11。比较基准为本项目 `main/` 的 **CAN0 v0x21**，不是通用商用二指夹爪，也不是根目录旧透明转发固件。下文分别标明厂家文档、公开 SDK、源码实现和实板验证的边界。

补充专题：[配置命令与循环控制命令的区别](config_vs_cyclic.md)，包括参数放置位置、配置确认、周期发送、独立状态流与SDO/PDO。

**结论：三者都具备位置控制、MIT 类阻抗控制、状态反馈与设备管理能力，但报文不兼容。** 本项目是“单电机 + 多传感器”的 CAN FD 接口；Sharpa W01 是 22 关节以太网 SDK；当前舞肌 WUJI Hand 2.3 Beta 是 20 关节以太网 SDK。舞肌旧 USB 手另有公开底层实现，不能套用到 Hand 2。

本次只下载、阅读、对照资料，未连接设备、运行厂家示例、修改固件或进行实机控制。

## 1. 已下载什么，哪些内容仍未公开确认

| 对象 | 本地资料 | 版本与用途 | 公开程度 |
|---|---|---|---|
| Sharpa Wave W01 / W01-SE | [官方中文手册文本](sources/sharpa/official_W01_manual_zh.txt)、[英文手册文本](sources/sharpa/official_W01_manual_en.txt)、[SDK 原始包](sources/sharpa/SharpaWaveSDK_5.2.0_arm.zip)、[API 头文件](sources/sharpa/sdk_arm_5.2.0/include/SharpaWaveSDK.h) | SDK 5.2.0；原始包为 ARM 版，主要用于检查公开头文件和示例；不是 Windows 安装包。手册网页原始 JS/JSON 也已保存 | 有完整 SDK 功能说明、数据结构与示例；本次未找到可独立实现整套控制链路的完整 TCP/UDP 帧格式规范及核心网络编解码源代码 |
| WUJI Hand 2.3 Beta | [硬件/接口资料](sources/wuji/hand2_v2.3/)、[SDK API](sources/wuji/sdk_latest/)、[Windows C SDK](sources/wuji/wuji-sdk-c-2026.12.7-x86_64-windows-gnullvm.zip)、[官方示例源码包](sources/wuji/wuji-sdk-examples-2026.12.7.zip) | SDK v2026.12.7；Hand 2.3 对应固件 v3.2.0+ | 有 UDP 端口、资源路径、Python/C API、数据类型；本次未找到完整 UDP 线协议规范/完整网络解析实现。C 结构体是 API 数据结构，不自动等于线上字节布局 |
| 舞肌旧 USB Hand | [旧版文档](sources/wuji/hand1_archived/)、[完整源码包](sources/wuji/wujihandpy-468e169a82b97800dd3fad3ebbc02162138a4ff7.zip)、[解压源码](sources/wuji/hand1_source/) | 已归档 wujihandpy，固定 commit `468e169a82b97800dd3fad3ebbc02162138a4ff7` | 电机 USB Bulk 报文构造/解析、对象定义、传输实现公开；属于官方实现源码，不是单独的协议 PDF |
| 本项目夹爪 | [当前 README 快照](sources/gripper/main_README.md)、[协议源码](sources/gripper/gw_protocol.c)、[消息定义](sources/gripper/gw_types.h)、[主机说明](sources/gripper/host_tools.md)、[验证边界](sources/gripper/validation.md) | CAN0 v0x21 / V0.4 实现 | 字节布局和实现可直接检查；硬件验收状态见第 6 节 |

没有把网页导出文本命名为“官方 PDF”。Sharpa 手册文本由官网页面内嵌 JSON 提取；舞肌 `.md` 是官方文档站提供的 Markdown。各厂家 `manifest.json` 保留来源 URL、版本和下载时间；汇总清单与 `SHA256SUMS.txt` 用于核对本地文件。

官方入口：[Sharpa 下载页](https://www.sharpa.com/pages/downloads)、[Sharpa W01 手册](https://sharpa-robotics.github.io/sharpa-docs/?lang=en)、[Sharpa SDK releases](https://github.com/sharpa-robotics/sharpa-wave-sdk/releases)、[WUJI 版本兼容矩阵](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility)、[WUJI SDK 仓库](https://github.com/wuji-technology/wuji-sdk)、[旧 wujihandpy 仓库](https://github.com/wuji-technology/wujihandpy)。

## 2. 当前版本的功能对照

表中“未确认”表示本次公开证据不足，不表示硬件一定没有该能力。速率分别注明控制/状态/传感器，不能把网络比特率、SDK 调用率、设备内部环路频率互相等同。

| 功能 | 本项目二指夹爪 CAN0 v0x21 | Sharpa Wave W01，SDK 5.2.0 | 舞肌 WUJI Hand 2.3 Beta，SDK 2026.12.7 |
|---|---|---|---|
| 对外链路 | CAN FD，标准 11 位 ID，1M/5M，BRS=1 | 1000BASE-T Ethernet，SDK 使用 TCP/UDP | 100BASE-TX Ethernet，静态 IP；UDP 发现 50000、数据默认 50001 |
| 控制对象 | 一台 HEMM 电机的一组目标；不是两指各自独立关节 | 22 个关节，整手向量 | 20 个关节，每指 4 个；固定关节顺序 |
| 位置控制 | 电机输出轴位置、速度上限、加/减速度 | 关节角数组，可选 SDK 插值 | Position 模式（Beta），只使用命令的 position 字段；有位置指令低通参数 |
| MIT / 力位混合 | position、velocity、Kp、Kd、前馈力矩随每条目标发送 | position、velocity、前馈力矩数组；5.2.0 支持每次命令附带 kp/kd 数组 | MIT_V2 发布 position、velocity、effort；kp/kd 通过独立参数接口设置 |
| 其他明确模式 | 没有独立速度、零力或导纳命令 | 零力、位置、MIT、导纳 | Off（只读状态）、Position、MIT_V2；保留已弃用 MIT。最新 Python/C 不公开独立 Velocity/Current 模式 |
| 控制/状态周期 | 目标 200 Hz；execute/deadline 明确指定；完整实板验收未完成 | 官方关节控制/反馈标称 500 Hz | 官方控制/关节状态 1 kHz；普通 GET 查询建议不超过 100 Hz |
| 位置/速度/力矩单位 | rad、rad/s、N·m；反馈力矩为模型估计 | rad、rad/s、N·m；另有角度制便捷函数 | MIT_V2 为 rad、rad/s、N·m；旧 MIT 的 effort 单位不同，见第 4 节 |
| 运动反馈 | 结果码、位置、速度、估计力矩、Iq、温度、告警、CAN 计数等原生状态；关联 session 和命令序号 | 角度、速度、力矩数组，状态序号、时间和错误信息 | 关节 position/velocity/effort；诊断流另含电流、电压、温度、状态字、错误和通信质量 |
| 指尖触觉 | 两只 77 点三轴原码阵列，每只另有合力；各 83.3 Hz；阵列每次分 5 个 CAN FD 帧 | W01 五指视触觉：RAW、变形、F6；分布力等字段取决于配置/型号。标准板端处理 30 Hz；高帧率路径有额外软件/算力条件；W01-SE 不提供 RAW | C SDK 头文件有五指触觉扩展订阅、在线检测及校准；数据按模块自描述 format 解析。是否安装、字段和速率需查询实际模块，不能认定为每台 Hand 2.3 的标配 |
| IMU | 加速度、角速度、温度；采集 6400 Hz，输出 200 Hz | 共享 SDK 有 IMU 类型/接口，但官方明确能力表不代表 W01/SE 配有对应硬件；W01 可用性未确认 | 内置 IMU，100 Hz，加速度含重力、角速度；不提供姿态融合结果 |
| 六维力 | 独立六维力传感器 Fx/Fy/Fz/Mx/My/Mz；CAN0 目标 200 Hz，源 1000 Hz 格式尚待核准 | F6 是指尖视触觉推算的接触合力/合矩，不等于腕部独立六维力传感器 | 当前公开 Hand 2 API 未找到独立六维力传感器数据流；关节 effort 不等于六维力 |
| 对时/数据质量 | TIME_REQ/RSP；源时间、seq、VALID/STALE/REPEATED/DROPPED 等标志 | 有帧序号、接收/采集时间、有效性和精度等级；时钟同步按设备能力查询 | 有流序号、设备时间、后台时间同步与流积压/结束/错误状态；不同诊断时间戳语义不同 |
| 使能/停止 | ARM 会话；STOP 可广播且不依赖会话匹配；清目标、取消待发、失能后确认停机 | enable、模式切换、错误/保护接口；不能把 SDK 断开函数推断为硬件急停 | 整手/指定关节使能与失能；整手软件急停；故障清除与重新使能分开 |
| 上位机断链/缺命令 | 实现会因缺周期目标、期限/响应超时等进入停止流程；KEEPALIVE 不延长目标期限 | 未找到足够公开证据确认掉线或目标超期后自动停机条件 | 官方明确：上位机断连不会自动失能，可能继续按最后指令出力；内部总线超时另有保护 |
| 参数管理 | CAN0 可写 4 项上报频率，只存 RAM；读统计/身份/配置版本 | 设备/关节参数、校准、版本、升级等 SDK 功能 | 增益、逐关节限幅、前馈、零点、网络参数、错误恢复、Flash 日志；持久化规则因参数而异 |
| 校零/升级 | 当前 CAN0 白名单未开放校零、标定、清故障、OTA | 有零点/触觉校准和升级接口；需按型号和固件匹配 | 有零点/清故障 API；固件升级由配套 WUJI CLI 支持，不能把 CLI 能力误列为所有 SDK 的通用函数 |
| 高层“夹多宽/夹多大力” | 尚无 width_mm / grip_force_N / 抓取完成等命令 | 此次确认的核心接口是关节级控制；演示手势不等于通用自主抓取协议 | 此次确认的核心接口是关节级控制；示例动作不等于自主抓取协议 |

夹爪证据：[编码和接收白名单](sources/gripper/gw_protocol.c)、[HEMM 参数校验](sources/gripper/hemm_codec.c)、[控制状态机](sources/gripper/motor_bridge.c)、[管理实现](sources/gripper/app_runtime.c)、[诊断参数表](sources/gripper/diagnostics.md)。

Sharpa 证据：[官方手册](https://sharpa-robotics.github.io/sharpa-docs/?lang=en)及下载的 [SDK API 头文件](sources/sharpa/sdk_arm_5.2.0/include/SharpaWaveSDK.h)、[数据类型](sources/sharpa/sdk_arm_5.2.0/include/def.h)、[SDK README](sources/sharpa/sdk_arm_5.2.0/README.md)。W01 为 22 轴；同一 SDK 支持的 W02 为 21 轴，W02 E-skin 示例不能当成 W01 功能。

舞肌证据：[规格](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs)、[关节顺序与频率](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table)、[MIT 控制](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/mit-control)、[SDK 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2)、[状态数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types)、[使能与故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/enable-and-faults)。指尖触觉扩展以发布包内的 [wuji_sdk.h](sources/wuji/sdk_c_windows/wuji-sdk-c-2026.12.7-x86_64-windows-gnullvm/include/wuji_sdk.h) 为证据，官网 API 正文未完整列出；数据是 `header + info_digest + byte data`，需先获取模块的 `format`（JSON）和 `rate_hz`，不能预设为固定三轴力或六维力。

## 3. 从报文层看：为什么不能直接复用解析器

### 本项目 CAN0：完整字节合同可见

CAN ID 按“消息基址 + 节点”区分类型，节点 1–31。公共头为：`version:u8 + flags:u8 + seq:u16LE + time_us_low:u32LE`，共 8 字节。位置和 MIT 请求 48 B，运动结果 64 B；触觉点阵 5×64 B，合力 16 B，IMU/六维力各 48 B。

| 类型 | ID 基址 | 主要语义 |
|---|---:|---|
| STOP / EVENT | 0x000 / 0x020 | 停止及事件；STOP 的 ID 0 为广播 |
| TIME_REQ / TIME_RSP | 0x040 / 0x060 | 对时 |
| ACK / KEEPALIVE / ARM | 0x080 / 0x0A0 / 0x0C0 | 管理反馈、保活、会话使能 |
| POSITION / MIT / MOTOR_RESULT | 0x100 / 0x120 / 0x180 | 带执行时刻和期限的运动事务 |
| FORCE / IMU | 0x200 / 0x240 | 传感器流 |
| TACT1_SUM / TACT2_SUM | 0x280 / 0x2A0 | 两指合力 |
| TACT1_ARRAY / TACT2_ARRAY | 0x300 / 0x320 | 两指点阵 |
| CONFIG_REQ / CONFIG_RSP / HEARTBEAT | 0x600 / 0x620 / 0x700 | 配置、诊断、心跳 |

CAN0 依赖 CAN FD 链路校验并做长度/版本/字段/会话/时序检查，当前数据区没有另加通用应用层 CRC。内部 CAN1 的 HEMM 扩展 ID 协议和内部 RS485 的 Modbus CRC 是别的层次。不能看到项目有 Modbus 就说“夹爪对外协议是 Modbus”。[消息定义](sources/gripper/gw_types.h)、[编码实现](sources/gripper/gw_protocol.c)。

### Sharpa：API 合同明确，完整线协议未找到

可确认的入口包括 `set_joint_position`、`set_mit_control`、`get_states`、`set_enable_state`、`set_control_mode`、触觉获取、参数和升级接口。公开配置里出现 TCP/UDP 地址、端口及 SDK 本地服务端口，但这不足以重建设备端所有报文。个别头文件写出某个子命令或数据块布局，也不等于整套控制协议已公开。

因此，PC 集成可使用官方 SDK；若要让 HPM MCU 不经 PC 直接控制 Sharpa，需要厂家补充适用型号/固件的完整线协议，不能按 C++ 对象内存布局直接发网络包。[官方 SDK releases](https://github.com/sharpa-robotics/sharpa-wave-sdk/releases)。

### 舞肌 Hand 2：资源/API 与 UDP 传输分层

Hand 2 的公开接口以 `joint_command` 发布、`joint_states` / `imu` 订阅、参数 GET/SET 为核心。数据端口默认 UDP 50001，发现端口 UDP 50000；Hand 2.3 的默认左右手地址分别为 `192.168.1.110`、`192.168.1.111`。这些网络信息已公开，但不能据此推断封包头、类型 ID、校验和所有重试/确认细节。[网络配置](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/ip-port)、[SDK 通信](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/transport)。

### 舞肌旧 USB Hand：可阅读源码重建的协议

旧版电机通道使用 **libusb Bulk**：接口 `0x01`，OUT `0x01`，IN `0x81`。不要称为电机 USB CDC 串口协议；CDC 是下述选配触觉模块使用的另一通道。

旧电机帧源码定义：16 位头常量 `0x55AA`，在其小端实现线上为 `AA 55`；source=`0x00`、destination=`0xA0`；description 按大端组合长度/窗口信息；type 区分 SDO=`0x21`、PDO=`0x11`；prefix=`0x00`；帧长度按 16 字节对齐。数据采用对象/子索引读写与 PDO 映射思想。

**校验边界：**源码定义了 2 B 的 `CrcCheck`，但核查的电机 FrameBuilder 只将补齐区域填零，未发现该路径计算/验证电机帧 CRC。因此不能因字段名称就声称“此电机协议有已实现 CRC16”。也不能因名称出现 SDO/PDO 就认定它与标准 CANopen 帧兼容。

旧版选配触觉手套是单独 USB CDC 数据流：每帧 3088 B、24×32 个 float32 压力值，明确使用 CRC16-CCITT（poly 0x1021，init 0xFFFF），最高 120 Hz。它既不是旧电机 Bulk 帧，也不应与 Hand 2 C SDK 的指尖扩展接口混为一谈。

旧手的公开控制以位置为主，PDO 命令包含 20 个目标位置和时间戳；反馈可读位置、电流语义的 effort 及错误。旧产品标称 1 kHz，而冻结的旧 C++ 源码实时循环为 500 Hz；本次未确认旧手支持 MIT。不能用 Hand 2.3 的 MIT_V2 功能补到旧 USB 手上。

源码定位均在下载的 `hand1_source/wujihandpy-468e169a82b97800dd3fad3ebbc02162138a4ff7/` 下：`wujihandcpp/src/protocol/protocol.hpp`、`frame_builder.hpp`、USB 传输实现、`wujihandcpp/include/wujihandcpp/data/tactile.hpp`。在线版本固定到 [该 commit](https://github.com/wuji-technology/wujihandpy/tree/468e169a82b97800dd3fad3ebbc02162138a4ff7)。

## 4. 相同功能不等于相同参数语义

三者的 MIT 类控制都可用下式理解：

```text
tau = Kp × (q_target - q) + Kd × (v_target - v) + tau_feedforward
```

但有四个不能省略的转换：

1. **控制轴与排列。**夹爪目前一轴，W01 为 22 轴，Hand 2 为 20 轴；必须绑定关节名称、索引、方向、零点和范围，不能只把一个目标复制成数组。
2. **增益发送位置。**夹爪每帧含 Kp/Kd；Sharpa 5.2.0 可随 MIT 调用传数组；WUJI MIT_V2 用单独参数接口。周期变化不能当作增益更新已生效的确认。
3. **舞肌版本单位。**MIT_V2 的 effort 是 N·m，反馈为净力矩估计；旧 MIT 指令 effort 是内部单位，反馈 effort 是 A，增益也是内部单位。不能把旧 MIT 参数原数值搬给 MIT_V2。[官方迁移说明](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/mit-control)。
4. **“力”的来源。**电机力矩 N·m、夹持力 N、腕部六维力、指尖触觉合力/力矩是不同物理量。夹爪若提供 grip_force_N，还需要传动/几何换算、标定及闭环定义；现有 MIT 目标力矩不自动等于恒夹持力功能。

动作应答也不能混同：夹爪的 MOTOR_RESULT 表示关联电机事务的实际响应，不表示已经抓稳物体；SDK 调用成功通常也不能直接当作目标到达或抓取完成事件。

## 5. 对本项目协议建设的直接启示

以下是基于功能对比的工程建议，不是厂家原文，也不是本次已经实现的改动。

| 优先事项 | 建议 | 原因 |
|---|---|---|
| 完成当前接口验收 | 核准六维力 profile、验证 5M CAN0/200 Hz 事务、传感器并发和停止流程 | 现阶段最主要缺口是实板闭环证据，不能只增加功能码掩盖它 |
| 增加夹爪语义 | 定义开口宽度、夹持力目标/上限、到位/接触/抓稳/滑脱状态，并明确坐标和单位 | 用户通常需要控制夹爪行为；目前公开接口仍要求直接控制电机 |
| 能力与版本发现 | 统一报告支持的控制模式、轴数、传感器、量程、实际速率和协议修订；区分“支持”“已配置”“当前有效” | Sharpa/WUJI 跨代硬件与固件差异显示，固定假设容易产生误用 |
| 维护接口 | 在停机状态逐步开放校零、限幅、故障清除、校准、配置持久化、日志/升级 | 当前 CAN0 只开放少量配置与诊断，驱动内部能力尚未成为整机功能 |
| 保持时效约束 | 保留 session/seq/execute/deadline、缺目标停止和数据新鲜度标志；记录明确停止结果 | 这已经是本协议重要设计。舞肌上位机断链保持最后命令的行为不能直接照搬为本项目默认值 |

如果以后要在同一个上位机接入三者，适合抽象共同的 `enable / disable / position / impedance / state / diagnostics` 接口，分别实现 CAN0、Sharpa SDK、WUJI SDK 适配；触觉与六维力保留各自的数据类型和坐标系。无需为实现相同业务功能强行统一底层报文。

## 6. 本项目与版本证据的限制

- `main/` 已有协议实现、离线测试及交叉编译记录，**尚未完成实板烧录验收**。本次没有重新运行这些测试；只阅读既有验证记录。[验证记录](sources/gripper/validation.md)。
- 六维力 1000 Hz 主动浮点帧未核准，默认 `GW_FORCE_PROFILE_CONFIRMED=0`。它会阻止 ARM；已有低频 Modbus 实测和另一种整数帧不能证明这一高速格式已可用。[profile](sources/gripper/gw_force_profile.h)、[README](sources/gripper/main_README.md)。
- 根目录旧 HEMM 工具已有独立速度模式和 200 Hz 速度实测；这不代表 `main/` CAN0 已支持独立速度模式。旧 gateway 透传 1M/1M 与新 CAN0 1M/5M 也不是同一接口。
- `main/docs/design_v04.md` 是设计草案，其中三路独立 SPI 等描述已被当前 README/代码修正。本报告以实际接收白名单和当前实现为准，未把草案中的计划功能算成已实现。
- Sharpa SDK 5.2.0 同时包含 W01/W01-SE/W02 功能，型号支持以设备能力和固件为准；W02 电子皮肤与共享 IMU 类型不自动归属于 W01。
- WUJI Hand 2.1 仅旧 MIT、2.2 随固件增加新模式、2.3 默认 MIT_V2。选购或对接具体设备时按序列号与固件确认，不能只看“舞肌灵巧手”这个品牌名。[版本矩阵](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility)。

文件完整性与来源请查同目录的 `download_inventory.json`、`SHA256SUMS.txt`，及 `sources/sharpa/manifest.json`、`sources/wuji/manifest.json`。
