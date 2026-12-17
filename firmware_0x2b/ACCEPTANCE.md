# 实现与实板验收 · 2026-12-15

**修复版本次人工上电后，六维力约3.047秒开始有效，随后补采35秒稳定。整体验收仍未完成：U9/2015未持续有效，B项仍有未实现或未实测分支。**

| 项目 | 当前结果 | 证据 |
|---|---|---|
| A：启动、心跳、默认全部传感器 | **未通过**；修复后六维力有效，ready=0xCF、fault=0x30，第二指2015仍未持续有效 | [本次补采](captures/power_cycle_post_20261215_02/evidence.json) |
| B：协议配置、控制、维护 | 部分功能已实测；覆盖边界见下表，不能认定全部通过 | [B项实测](captures/acceptance_verified/acceptance.json) |
| 原配置、节点1、空SN | 本次人工上电后保持不变 | [当前检查](captures/power_cycle_post_20261215_02/current_state.json) |
| 当前电机 | 已停机、禁用；STOP确认，control_allowed=false | [当前末状态](captures/power_cycle_post_20261215_02/current_state.json) |
| 构建、离线回归 | 六维力启动修复后通过 | [构建](build/build.log)、[测试](build/tests_cold_start_20261215.log) |
| Flash安装 | 修复版122216 B（119.35 KiB），写入/读回一致，NV保持 | [本次安装](captures/flash_cold_start_20261215/summary.json) |

## 本次人工断电与软件重启对比

| 检查 | 结果 | 证据 |
|---|---|---|
| 修复前人工断电再上电 | Flash固件自主运行，boot_id=2999764693；六维力6001/6001帧STALE，输入计数0 | [30秒收包](captures/power_cycle_20261215_01/summary.json) |
| 六维力启动诊断 | 两次尝试后ACK_TIMEOUT；无有效输入，CRC/格式/溢出计数均0 | [现场诊断](captures/power_cycle_checks_20261215_01/current_state.json) |
| 保持传感器供电，协议REBOOT | boot_id=1728877182；约5秒时已有2440个六维力样本，输入498.185 Hz、有效标志正常 | [同机对比](captures/power_cycle_warm_comparison_20261215_01/comparison.json) |
| 最小修复 | 首次主动启动前监听3秒；无任何接收字节时重试间隔1秒，最多2次；已有有效流立即接入 | 离线测试、构建通过，已烧录 |
| 修复版安装后软件复位 | boot_id=3836104523；六维力READY，输入诊断505.581 Hz，收包1020/1020有效；ready=0xCF、fault=0x30 | [安装后检查](captures/flash_cold_start_check_20261215/current_state.json) |
| 修复版再次人工上电 | 新boot_id=837600735；六维力首个有效报文时间3.046810秒，之前36帧STALE，之后4979/4979有效 | [启动证据](captures/power_cycle_watch_20261215_02/startup_evidence.json) |
| 启动观测范围 | 日志从启动后2.8秒开始，未捕获断电沿；约25秒后主机文件共享冲突中断，同boot另补采35秒 | [工具报告](captures/power_cycle_watch_20261215_02/report.json)、[补采证据](captures/power_cycle_post_20261215_02/evidence.json) |

用户确认此次断电上电；新boot及六维力由STALE转有效构成本次启动证据，**不声称完整捕获上电全过程**。3秒为本实现参数，厂家资料未规定上电准备时长；等待非阻塞，未增加传感器清零或NVM写入。

12月14日已增加**非阻塞3秒触觉启动静默**，触觉1首个有效组时间3022605 μs；U9/2015仍无输入。[既有启动证据](captures/quiet_startup_check/startup_evidence.json)

## 修复版人工上电后默认流

同boot补采约35.2秒：解析错误0、触觉缺片0，报告序号无缺失。[本次统计](captures/power_cycle_post_20261215_02/evidence.json) · [原始汇总](captures/power_cycle_post_20261215_02/summary.json)

| 输出 | 实测频率 | 有效 / 收到 |
|---|---:|---:|
| 心跳 | 10.000 Hz | 352帧；ready=0xCF、fault=0x30 |
| 电机 | 200.017 Hz | 7011 / 7011 |
| IMU | 199.987 Hz | 7011 / 7011 |
| 六维力 | 199.985 Hz | 7011 / 7011 |
| 触觉1 | 83.300组/s | 2920 / 2920 |
| 触觉2 | 83.300组/s | 0 / 2921；3025有效2921组，2015有效0组 |

六维力诊断READY/error=0、输入497.027 Hz。U9/2015启动以来阵列/合力计数1/0，仍未持续有效。[最新诊断](captures/power_cycle_post_20261215_02/current_state.json)

表中IMU/六维力使用样本时间，电机使用主机时间，触觉使用组时间。保留[12月14日收包](captures/default_quiet_startup/summary.json)及[既有只读扫描快照](captures/runtime_verified/snapshot.json)，未修改传感器地址存储。

## B项实测范围

以下为acceptance_verified的既有实板结果。本轮未全量重跑B。**总表22类CAN ID均有通信记录，不等于全部功能及触发条件通过。**

| 功能 | 已验证 | 未完成或范围限制 |
|---|---|---|
| 查询 | IDENTITY、CAPS、TIME、全部诊断索引 | 未测对时精度 |
| 配置 | 12个可写键读回、版本、部分非法值拒绝、原子控制/反馈率、节点待生效 | 非法值和边界未逐项测全 |
| 上报 | 四路指定频点改频、输出掩码0/15、电机反馈50/100 Hz | 未逐路单独屏蔽；第二指2015数据仍无效 |
| 限位/限速 | 配置写入与读回 | 未测非零运动中的实际限位、限速效果 |
| 控制 | 零位置、MIT零、SET_MOTOR_ZERO、STOP后CLEAR_FAULT恢复、重复指令 | 未测非零行程、非零零点偏置、精确控制Hz |
| STOP | 单播、ACTIVE零控制状态广播STOP、旧清故障重放不能解除后续STOP | — |
| 清零 | 六维力清零实际效果 | — |
| 持久化 | WRITE_AND_SAVE、SAVE_CONFIG、SN/node待生效、重启读回、默认恢复、动作去重 | WRITE_AND_SAVE实板仅一个配置键连同SN/node保存，非全部键组合 |
| EVENT | 收到并解析部分事件 | 事件码0x101任务进度故障未实现触发；0x102轴故障变化已实现但未实板触发 |

EVENT的0x101/0x102为报文内事件码，不是CAN ID。控制周期有离线调度测试；实板记录执行序号/提交时间，未注入真实驱动故障。

## 已处理问题与边界

| 观测 | 当前处理/复查 |
|---|---|
| 触觉偶发CRC失败 | 最多重读一次；仍失败如实报错，累计原始CRC计数 |
| IMU坏FIFO帧曾导致约1秒中断 | 拒绝坏批次、异步清FIFO；新版纯CAN复查全部有效，最初坏包原因未确认 |
| 旧调试复位一次任务指针异常 | 烧录复位改为纯SBA；新版安装、协议重启、配置恢复后运行正常，旧异常根因未完全确认 |
| 调试内存读取期间六维力1帧无效 | 原始记录保留于[default_verified](captures/default_verified/summary.json)；本次补采7011/7011有效，尚不能判定历史现象因果 |
| 本次主机日志文件共享冲突 | 保留已收到数据；同boot补采正常，工具重试修复已通过模拟测试 |

12月15日修复版启动镜像SHA256：`2a6ede1a6e7550a914c30ab1f9d2241426b44e0cd5438806e34fb85b64155b24`；已烧录并读回校验，本次人工上电后自主运行。

**剩余：定位U9/2015缺失；补齐B项未实现/未验证范围；恢复全部有效输入后重跑A/B。启动最初2.8秒未记录的边界保留。**
