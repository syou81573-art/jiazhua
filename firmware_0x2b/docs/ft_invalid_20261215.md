# 六维力无效排查与修复 · 2026-12-15

**结论：已修复启动无应答后不再重试的问题，已写入 Flash；六维力仍无实际输入，整项尚未验收通过。**

```text
MCU 正确发送 → RS485/传感器无回传字节 → 无有效源样本 → CAN 每秒200帧 STALE → 上位机显示无效
```

| 检查 | 实测 |
|---|---|
| 原始故障 BOOT | `0x01BCF5E6` |
| 原启动状态 | FAILED / ACK_TIMEOUT；2次发送，0次ACK |
| 原UART计数 | 收到0字节，UART错误0、溢出0 |
| 原FT计数 | 有效帧0、CRC错误0、格式错误0；接收片段为空 |
| 启动命令 | `01 10 01 9A 00 01 02 00 02 2A AB`；UART已完成11字节发送 |
| 引脚 | PB26/PB27=UART2，PC12输出低，处于接收方向 |
| 串口 | LCR=3、IER=5、OSCR=8；固件配置115200/8N1、站号1 |
| 独立旧程序复测 | 10秒内10次只读查询全部TIMEOUT，新增接收0字节 |
| MCU物理发送回读 | PB26边沿解码为`01 04 00 00 00 0C F0 0F`，8N1有效，总时长693.76µs |
| 收发方向回读 | 发送PC12=1，发送结束PC12=0 |

MCU引脚回读不能证明收发器A/B侧、线缆或传感器已正常。当前证据不能单独判定供电、A/B接线、收发器或传感器串口参数中哪一项异常；没有收到原始传感器帧可供解析。

## 已实现的最小修复

- 初次两次握手均无任何回传字节时，每5秒安静窗口再尝试一次。
- ACK及有效测量到达后正常采集；已观察到未知字节、异常ACK或传输错误时不盲目重发。
- 尝试/重试计数饱和到255，不回绕；无新增RTOS任务、看门狗或配置项。
- 修改：`drivers/ft_stream.c`、`drivers/ft_stream.h`、`tests/test_sensor_0x2b.c`。

| 验证 | 结果 |
|---|---|
| 全量离线回归 | 协议、电机、传感器、NV、主机工具全部通过 |
| RAM实板 | 尝试次数增至7，慢重试生效；UART仍0字节 |
| Flash安装 | 已备份、写入并逐字节回读一致，软件重启成功 |
| 最终运行镜像 | 完整110168字节匹配修复版BIN |
| 用户NV | 8192字节与安装前备份完全一致 |
| Flash重启后实板 | 尝试次数增至9，仍为ACK_TIMEOUT / UART 0字节 |
| CAN及上位机 | 最终25秒观察FT仍全无效；此项未通过 |

修复版BIN SHA256：`5c484d190a6878a1bdba29846d30bee478f6caaadf57a9d4ed0630bfd96e7cbf`。

## 现场下一步

检查TP1：**1=GND、2=24V、3=A、4=B**。确认2对1脚供电、A/B连接及传感器115200/8N1/站号1设置。MCU与传感器都保持供电，恢复后的无应答重试会继续运行。

## 证据

- [原故障J-Link快照](../../tmp/ft_jlink_20261215/capture_120742/evidence.json)
- [引脚配置读回](../../tmp/ft_jlink_20261215/pins_120926/pins.json)
- [独立查询结果](../../tmp/ft_jlink_20261215/query04_10s/summary.json)
- [TX物理边沿与解码](../../tmp/ft_jlink_20261215/tx_trace_121607/trace.json)
- [全量测试日志](../../tmp/ft_jlink_20261215/tests.log)
- [RAM版本CAN统计](../../tmp/ft_jlink_20261215/ram_can_analysis.json)
- [Flash备份与校验](../captures/ft_recovery_flash_20261215_01/summary.json)
- [最终运行镜像、NV、UART快照](../../tmp/ft_jlink_20261215/capture_121721/evidence.json)
- [最终CAN与诊断查询](../captures/ft_recovery_final_20261215_01/verification.json)
