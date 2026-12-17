# RTOS调度与统计

HPM6264 CPU0；静态内存；250 µs tick。时间戳来自OSC24M驱动的MCHTMR。代码位于ILM，CPU数据/栈位于DLM；RTT缓冲位于AXI。当前关闭I/D cache。

| 任务 | 优先级 | 栈 | 内容 |
|---|---:|---:|---|
| COMM | 4 | 2048×4 B | CAN收发、协议、配置、motor、上报 |
| SENSOR | 3 | 2048×4 B | 传感器初始化、采集、解析 |
| HEALTH | 1 | 384×4 B | 每秒CPU占比、栈余量 |
| IDLE | 0 | SDK静态栈 | WFI |

```mermaid
sequenceDiagram
  participant IRQ as CAN/UART ISR
  participant C as COMM P4
  participant S as SENSOR P3
  participant H as HEALTH P1
  IRQ->>C: RX/TX完成通知
  C->>C: TX补充、RX、motor、协议
  C->>C: 到期生成报告
  C-->>S: 等通知/1 tick；每4轮主动让出1 tick
  S->>S: SPI采集 / UART解析
  S->>C: 发布样本＋通知
  S-->>H: 等通知/1 tick
  H->>H: 每秒统计
```

| COMM工作 | 周期 |
|---|---:|
| CAN收发、motor、异步管理 | 每轮 |
| BSP计数归并 | 1 ms |
| 最新样本移入服务缓存 | 500 µs |
| 启动/新鲜度元数据检查 | 4 ms；心跳前再检查 |
| IMU / FT / motor默认上报 | 5 ms |
| 两指触觉默认上报 | 各1000/83.3 ms；错相 |
| 心跳 | 100 ms |

传感器状态影响对应有效位和心跳。看门狗关闭；HEALTH不喂狗，不设置任务进度门禁。诊断0x0300/0x0301返回0。

| 调试量 | 含义 |
|---|---|
| gw_task_diag[0..3] | COMM轮数、最大/累计耗时、主动让出次数 |
| gw_app_profile[0] | 每64轮抽样一次的样本数 |
| [1..8] | 诊断、TX、RX、输入、motor、管理/启动、生成报告、末尾TX累计µs |
| [9..11] | 启动检查、输入移入、诊断归并次数 |
| CONFIG 0x0350..0x0372 | 栈余量、CPU占比及统计有效性 |

负载观测包含被中断任务承担的ISR时间。实际收包结果见captures。
