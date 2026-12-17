# 上位机与验收入口

当前工具：tools/host_2b.py（通信/解析）、tools/acceptance.py（A/B验收）。CAN0为1M/5M、标准ID、BRS=1、默认节点1。COM口单客户端独占。

```powershell
# 仅收包
python tools/host_2b.py capture --port COM6 --seconds 10 --out captures/new_capture
# A与B分阶段执行
python tools/acceptance.py --phase capture --port COM6 --out captures/new_A
python tools/acceptance.py --phase config --port COM6 --out captures/new_config
python tools/acceptance.py --phase control --port COM6 --out captures/new_control
python tools/acceptance.py --phase persistence --port COM6 --out captures/new_persistence
# 原始NV恢复后核对基线
python tools/acceptance.py --phase restore --port COM6 --baseline captures/new_persistence/baseline.json --out captures/new_restore
# 人工断电监测：看到 ARMED 后再断电并重新上电
python -u tools/power_cycle_watch.py --port COM6 --wait 300 --post 35 --out captures/new_power_cycle
```

人工断电监测先保存配置并确认STOP；观察到新boot_id后，分别统计5秒启动期和30秒稳定期，再核对配置保持和全部输入源。每秒更新status.json，report.json记录首个有效样本、心跳空窗、各源有效性和启动诊断。工具不主动重启、烧录或运动；boot_id变化只证明重启，断电由操作者确认。输出目录必须新建。

| 阶段 | 范围 |
|---|---|
| capture | 心跳就绪/故障、默认频率、全部有效位、触觉八片、解析错误 |
| config | IDENTITY/CAPS/TIME、全部诊断与配置、改频/屏蔽效果、非法值拒绝、ZERO_FT |
| control | 新鲜停机反馈、设零、清故障、位置0/MIT零、去重、单播/广播STOP |
| persistence | SN/node待生效、WRITE_AND_SAVE、SAVE_CONFIG、RESTORE_DEFAULTS、重启读回 |
| restore | 对照baseline核对配置、SN、节点、机械范围 |
| all | 顺序执行功能阶段；恢复另行核对 |

control先检查新鲜、禁用、静止且接近0的位置反馈。保存/重启测试需已安装可启动Flash镜像。

[tools/flash.py](../tools/flash.py)已实现镜像安装与NV备份恢复；烧录、NV恢复由主流程独占JTAG执行。

```text
备份受影响扇区和NV → 写入 → OpenOCD校验 + 逐字节读回核对 → 可选纯SBA触发PPOR复位
```

复位阶段不执行flash probe、不运行Flash辅助程序、不改CPU寄存器。备份、读回、SHA-256与各阶段日志保存在指定目录。旧调试复位流程曾出现一次启动异常；改用纯SBA复位后的实板启动正常（captures/flash_install_verified），旧异常根因尚未确认。

初始SN为空时，可用明确测试SN验证接口。合法SN写接口不接受空字符串；RESTORE_DEFAULTS保留SN与用户零点。测试后恢复原NV备份并运行restore；未恢复标记BLOCKED，不计整机完成。

| 文件 | 证据 |
|---|---|
| wire.log / frames.jsonl | 原始适配器/CAN报文、收发时间 |
| decoded.jsonl / summary.json | 解析值、有效性、速率、重组 |
| baseline.json | 操作前配置、身份、CAPS |
| acceptance.json | 每项PASS/FAIL/BLOCKED及真实响应/效果 |
| restore_plan.json | 原始基线恢复说明 |

同一动作重试保持原请求字节。Client维护序号、boot_id、cfg_revision、action_id。诊断成功返回0计数仍是正常查询结果；是否有完整真实输入由A项检查。
