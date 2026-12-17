# 20261215 DS1 / 可配置软限位固件

- 移除原固定角度限制（-100°～140°）；该区间仅保留为可编辑软限位默认值。
- 保留 `0x0020` 软限位范围、`0x0021` 使能；启用时按配置约束目标。
- CAPS / `0x0042` 返回有限 float32 数值域（±FLT_MAX），不表示机械行程；输入及坐标转换结果仍须有限。
- MIT 保留电机原生目标 `±1000 rad` 合法范围；位置模式不新增此边界。
- SPI0 SCLK / PA30 的 `DS=1` 保留，其余 PAD 位保持原设置。

| 文件 | 大小（B） | SHA256 |
| --- | ---: | --- |
| `demo.bin` | 110408 | `0c562b495eea977138c927d505311eaf14fa02dbbcb38fc631be9fd0d7bc9910` |
| `demo.elf` | 1968548 | `bc0e5eda953288633381bb214cd1a33baa7db4fbda2bb75e7df6c11e16a47588` |
| `boot.bin` | 122696 | `75606a834187e8d7ef9df74af421ebc3870612cda1182f39f7570c33dddf3ae9` |

`demo.bin` / `demo.elf` 为当前构建的原样副本。`boot.bin` 由 `tools/device.py:boot_image()` 离线生成：Flash 容器，ROM 将负载复制到 ILM 后从地址 0 启动；负载偏移为 `0x3000`。

归档时已验证 ELF/BIN 加载内容一致、boot 负载一致及源码 DS1 设置。此归档步骤未连接硬件，烧录与硬件验收记录另存。完整元数据见 `manifest.json`。

本版本已烧录当前板并软件复位，Flash 回读 SHA256 与上述 `boot.bin` 一致。

| 验证 | 结果 / 记录 |
| --- | --- |
| Flash 备份、烧录、回读 | [PASS](../../captures/flash_soft_limits_only_20261215_01/summary.json) |
| 默认频率全部数据流，10秒 | [PASS](../../captures/soft_limits_default_streams_20261215_01/acceptance.json)：心跳10Hz，IMU/六维力/电机200Hz，两指触觉83.3Hz，解析错误0、缺帧0 |
| 实板软限位配置与目标校验 | [PASS](../../captures/soft_limits_only_hardware_20261215_02/report.json)：位置/MIT两模式，14组目标，STOP全程保持；未执行实际越界运动 |
| 上位机离线兼容 | [12项PASS](../../captures/soft_limits_ui_smoke_20261215_01/report.json) |

12项配置值在升级后保持一致；测试后恢复原软限位范围 `[-1.74532926, 2.44346094] rad`，开关 `0x0021=0`（关闭），电机停止、故障0。测试配置仅写RAM；本次未做断电重启或实际行程验收。上位机重新连接或读取设备能力后刷新位置范围。
