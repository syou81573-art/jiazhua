# 当前源码架构 · 0x2B

文件名保留兼容旧链接；本页描述当前 `CMakeLists.txt` 的实际实现。

```mermaid
flowchart TD
  MAIN[app/main.c] --> PORT[bsp/gw_port_hpm.c：硬件适配]
  MAIN --> OS[bsp/gw_os_freertos.c：静态任务]
  OS --> SENSOR[SENSOR → gw_port_service]
  SENSOR --> MOD[modules/tactile、imu、force]
  MOD --> DRV[drivers：原生解析与单位转换]
  DRV --> LATEST[BSP最新样本]
  OS --> COMM[COMM → app/app_runtime.c]
  LATEST --> STORE[services/sensor_store.c]
  STORE --> REPORT[services/sensor_report.c]
  REPORT --> MAIL[services/sensor_mailbox.c]
  MAIL --> ENCODE[protocol/gw_protocol.c]
  ENCODE --> TX[CAN0 TX]
  RX[CAN0 RX] --> COMM
  COMM --> CFG[app/app_config.c ↔ config/nv_store.c]
  COMM --> MOTOR[modules/motor/motor.c]
  MOTOR <--> HEMM[drivers/motor/hemm_codec.c ↔ CAN1]
  COMM --> STORE
  COMM --> REPORT
  COMM --> ENCODE
```

| 所有者 | 数据 | 交接 |
|---|---|---|
| SENSOR | 采集、设备初始化状态 | 短临界区发布最新完整样本 |
| COMM | 配置、协议、motor、报告、TX | 单任务所有；异步动作逐轮推进 |
| ISR | CAN RX/TX完成、UART字节 | 静态队列/环形区＋任务通知 |
| HEALTH | CPU、栈余量 | 每秒快照；CONFIG只读 |

```mermaid
flowchart LR
  S[多份真实输入] --> L[每源最新一份]
  L -->|上报时刻| R[每输出一份待发报告]
  R -->|发送空闲| A[不可变发送快照]
  A -->|触觉分片0～7| C[CAN0]
  N[新报告] -->|覆盖待发并计数| R
```

- 输入10路：IMU、FT、每指3025阵列/合力、2015阵列/合力。
- 输出4路：IMU、FT、触觉1、触觉2；另有心跳、电机状态和管理应答。
- 触觉417 B一次冻结，八片同序号、同快照时间。
- CAN0优先级：EVENT → 管理应答 → 心跳 → 电机状态 → 四路轮转。
- 电机保留最新目标，按控制频率执行；反馈按独立频率上报。

| 更换对象 | 主要修改 | 公共边界 |
|---|---|---|
| 触觉 | modules/tactile、对应驱动 | 规范化点阵/合力样本 |
| IMU | modules/imu、对应驱动 | 加速度、角速度、温度、有效位 |
| 六维力 | modules/force、gw_force_profile.h | 六轴N/N·m值、时间戳 |
| 电机 | modules/motor、原生编解码 | include/gw_motor.h |
| MCU或引脚 | bsp、boards | include/gw_port.h |

更换后先做单模块验证，再执行[两项整体验收](validation.md)。
