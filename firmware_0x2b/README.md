# 二指夹爪固件 · CAN FD 0x2B

HPM6264 CPU0 · HPM SDK 1.12.1 · FreeRTOS 静态任务。四个模块：触觉、IMU、六维力、电机；更换零件主要修改对应模块、驱动和板级适配。

```mermaid
flowchart LR
  HW[触觉 / IMU / 六维力] --> SENSOR[SENSOR：采集解析]
  SENSOR --> L[最新完整样本]
  L --> COMM[COMM：协议、配置、上报]
  HOST[上位机] <-->|CAN0 1M/5M| COMM
  COMM <-->|CAN1| MOTOR[电机模块 → HEMM]
  COMM <--> NV[Flash配置]
  HEALTH[HEALTH：CPU / 栈统计] --> COMM
```

```text
firmware_0x2b/
├─ modules/     tactile/、imu/、force/、motor/ 四个功能边界
├─ drivers/     Paxini、ICM45686、六维力帧、HEMM编解码
├─ bsp/         SPI / UART / CAN、引脚、FreeRTOS
├─ app/         初始化、COMM主循环、配置、统计
├─ services/    最新样本、定时快照、待发邮箱
├─ protocol/    CAN0 0x2B编解码
├─ config/      双槽Flash配置
├─ include/     公共类型与接口
├─ tools/       host_2b.py / acceptance.py / flash.py
├─ tests/       离线回归
└─ captures/    实际收发与验收记录
```

| 默认输出 | 节点1 CAN ID | 频率 | 长度 |
|---|---:|---:|---:|
| 心跳 | 0x161 | 10 Hz | 20 B |
| 电机状态 | 0x181 | 200 Hz | 64 B |
| 六维力 | 0x201 | 200 Hz | 48 B |
| IMU | 0x241 | 200 Hz | 48 B |
| 触觉1 / 2 | 0x701 / 0x721 | 各83.3组/s | 每组8×64 B |

CAN0：标准11位ID、ISO FD、BRS=1、小端。实现IDENTITY、CAPS、TIME、CONFIG、SN、六项ACTION、位置/MIT、STOP、EVENT和全部传感器帧。

```powershell
# 本目录执行；构建不下载
.\scripts\build.ps1
.\scripts\test.ps1

# 收包与A项验收；COM口同时只能由一个程序使用
python tools/host_2b.py capture --port COM6 --seconds 10 --out captures/new_capture
python tools/acceptance.py --phase capture --port COM6 --out captures/new_A
```

采用最新目标控制；关闭看门狗，不设置ARM会话或跨传感器就绪门禁。STOP后需CLEAR_FAULT再控制；协议参数、版本和动作去重检查保留。

[架构图](docs/design_v04.md) · [RTOS时序](docs/rtos_health.md) · [配置诊断](docs/diagnostics.md) · [接线](docs/board_notes.md) · [实板验收记录](ACCEPTANCE.md) · [上位机](docs/host_tools.md)

编译范围以 `CMakeLists.txt` 为准；完整离线回归统一运行 `scripts/test.ps1`。
