---
agent:
  instructions: Use this search API to find relevant content across this site with keywords or natural-language queries, instead of crawling individual pages. Results are returned in Markdown.
  endpoint: https://docs.wuji.tech/.well-known/search?q={query}
  method: GET
  documentation: https://developers.cloudflare.com/ai-search/how-to/search-for-agents/
---

> ## Documentation Index
> Fetch the complete documentation index at: https://docs.wuji.tech/llms.txt
> Use this file to discover all available pages before exploring further.

# 排查故障

## 按症状排查

### 查看故障日志

连接设备后，在 SDK 终端查看自动记录的故障码、原因和处理建议。`~/.wuji/logs/error_codes.log` 保存按部件记录的故障变化和设备历史摘要，断电前记录与当前故障分别标记。判读方式见[故障日志](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/logs.md#识别状态与完整码)。下文的 `diagnostics` 用于查看整机与各部件的当前状态。

### 无法发现设备

1. 先运行 `wuji device check` 检查主机环境与设备连接状态
2. 检查手背状态灯是否点亮。无任何灯效时，先检查供电与腕部复合连接器及转接线（XT30 电源端）
3. 检查网线两端是否插紧
4. 确认电脑网卡已设置为同网段静态 IP（默认网段 `192.168.1.x`，见[快速体验](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/first-run.md#host-network)）
5. `ping` 设备 IP：左手 `192.168.1.110`，右手 `192.168.1.111`

电脑有多张网卡时，先把 WUJI SDK 升级到最新版本，再禁用其他网卡重试。仍未恢复时，导出日志并联系技术支持（见下文[联系技术支持](#导出日志并联系技术支持)）。

### 无法连接或 IP 冲突

同网段接入两台同手性设备时，默认 IP 相同会冲突：

1. 先只接入一台设备
2. 按 [设备参数与操作](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#ip-address)修改其中一台的 IP
3. 再将两台设备同时组网，连接时用序列号（`sn`）区分

多只同手性设备在网时，`connect(handedness=...)` 会抛 `AmbiguousHandedness`，改用 `sn` 指定设备。

IP 无冲突仍连不上时，检查本机 50001 端口是否被其他程序占用，并把 WUJI SDK 升级到最新版本。

### 状态灯显示告警或故障

状态灯等级含义见[状态灯说明](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md#手背状态灯)，按灯效分级处理：

* **黄色慢闪（告警）**：订阅 `diagnostics` 检查活跃错误码并用 `WujiHand2.describe_error(code)` 解码。告警类多为预警，排除原因（散热、接线、负载）后可继续使用
* **红色慢闪（故障）**：按[清故障与安全复位流程](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#清故障与安全复位流程)处理——解码错误码、排除原因、清除故障后重新使能。反复出现时联系技术支持
* **红色常亮（致命）**：断电重启。复现则停止使用并联系技术支持，按提示返修

### SoftLimitHit 软件限位告警

`SoftLimitHit`（`0x0017`）是 Warning 级别告警。软件限位开启且关节使能时，实际位置越过软件限位边界超过 0.01 rad 并持续约 100 ms 后触发。实际位置回到范围内并持续约 100 ms 后自动清除。关节失能或关闭软件限位时立即清除。此告警不触发停机，也不改变位置指令的限幅行为。排查时：

1. 确认告警关节及软件限位范围。前馈力矩、外部负载或运动超调都可能导致越界。
2. 软件限位范围过窄时，适当放宽上下限，但不要超过机械限位。不要用关闭软件限位代替排查原因。

通过 [SDK 故障日志](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#describe-error)查看错误码和处理建议。

### 手腕 IMU 碰撞与跌落告警

`ImuImpactDetected`（`0x0081`，完整码 `01-00-0081`）和 `ImuFreefallDetected`（`0x0082`，完整码 `01-00-0082`）是 `Warning` 级别告警，清除方式为 `AutoClear`。触发时手背状态灯黄色慢闪，不影响电机运行。

* **`ImuImpactDetected`（`01-00-0081`）**：手腕 IMU 检测到三轴合加速度超过 12 g 的瞬时冲击（受 ±16 g 量程限制，数据仅供参考），5 秒后自动清除。
* **`ImuFreefallDetected`（`01-00-0082`）**：手腕 IMU 检测到持续失重后的落地事件（受 ±16 g 量程限制，数据仅供参考），10 秒后自动清除。

排查步骤：

1. 发生跌落或剧烈碰撞后，检查整手外观、接口连接和各关节运动状态。
2. 正常运行期间反复触发 `ImuImpactDetected` 时，检查安装支架、机械臂轨迹和周边工作空间，排除意外碰触或硬限位冲击。
3. 通过 [SDK 故障日志](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#describe-error)查询完整码，或在 `diagnostics` 流中查看活跃状态与处理建议。
4. 若频繁触发、外观受损或关节运动异常，[导出日志并联系技术支持](#导出日志并联系技术支持)。

### 与上位机通信中断后

先停止其他控制程序，确认工作区和负载安全，再按[恢复设备连接](#恢复通信)检查链路、连接目标设备并执行失能。确认关节已失能后，再检查和处理故障。不要把通信中断当作设备已经停机的依据。

上位机断连与内部主控心跳超时的区别见[通信中断行为](#通信中断行为)。反复中断时，按下文[联系技术支持](#导出日志并联系技术支持)处理。

### 关节离线（在线关节数少于 20）

只有关节离线时，手背灯为黄色慢闪。上电后全部关节都没有应答时，为红色常亮。红色慢闪说明还有别的故障码，按诊断里等级最高的故障码处理。

1. `hand.online_joints_count().get()` 确认在线关节数
2. 订阅 `diagnostics`（整机诊断数据流），找到类型为关节且状态为 `offline` 的部件，部件名即离线关节，也可运行 `wuji device check` 查看
3. 下电后检查该手指排线与接插件是否松动
4. 重新插接后上电自检

单指故障不影响其余关节继续使用，设备会持续告警。重新插接后仍未恢复的多为硬件问题，这类故障按整指更换处理，可维护范围见[用户可维护边界](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/maintain.md#用户可维护边界)。备件与更换步骤请联系 [support@wuji.tech](mailto:support@wuji.tech) 获取。

### 使能失败

先运行 `wuji device check` 检查设备状态与活跃故障，再按[清故障与安全复位流程](#清故障与安全复位流程)检查活跃错误码、排除原因并恢复使能。

### 出现过温或过流故障

* **过温**：等待设备冷却后自动恢复。改善散热条件，降低负载或占空比
* **过流**：检查负载与接线，清除故障后重试。反复出现时检查电机与负载状态，仍复现则联系技术支持

### 编码器相关告警

1. 订阅 `joint_diagnostics` 确认告警来源关节与错误码
2. 下电检查该关节区域接线与信号质量，确认关节区域远离磁性物体
3. 清除故障后重新使能验证
4. 反复出现属硬件问题，联系技术支持

### 参数输入异常

| 错误类型或现象 | 异常消息或固定前缀 | 原因 | 处理 |
| - | - | - | - |
| `WujiException` | 依接口和参数而异 | WUJI Hand 2 写入 MIT 参数、限幅或 `joint_command` 时传入 NaN / Inf，或向要求非负的 `kp`、`kd`、限幅传入负值 | 写入前检查有限值与各字段范围。关节位置、速度和前馈电流可为负，不能统一过滤负值 |
| `WujiException` | 依接口和参数而异 | WUJI Hand 2 在 MIT 模式下写入 `hand.effort_limit()` 时超出设备上限 | MIT 模式下设备拒绝超限写入。位置模式超限时会截断而不报错。按[模式与单位](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#mit-params)设置，并读回确认生效值 |
| `WujiException` | 依接口和参数而异 | 向 WUJI Hand 2 的 `hand.joint(index)` 传入超出 `0..=19` 范围的索引 | 传入 0 到 19 的整数。SDK 会在创建关节句柄前抛出 `WujiException` |

MIT 参数与限幅规则见[力矩与 MIT 参数](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#mit-params)，指令字段见[关节状态与控制](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control)，索引对应关系见[关节编号、单位与控制频率](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md#关节编号)。

### 固件升级失败

保留逐设备报告，核对序列号、当前固件和设备实际状态。按[升级固件](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/upgrade-firmware.md)解释 `failed`、`skipped` 或超时结果。超时不代表刷写从未开始。设备不可达或状态不明时，保持供电稳定，联系技术支持后再决定是否重试或断电重启。

### 联系技术支持

运行 `wuji logs export` 一次性打包日志、诊断信息与设备 Flash 历史。导出前先失能设备并停止发送控制指令，等待命令结束并确认导出已完成后，再恢复控制。自固件 `v3.2.0` 起，导出期间固件会静默丢弃所有运动指令且不报错，详见[Flash 日志导出注意事项](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#export-flash-logs)。

联系 [support@wuji.tech](mailto:support@wuji.tech) 前需要准备的支持包与材料清单，见[发送给技术支持](https://docs.wuji.tech/docs/zh/wuji-cli/latest/export-logs.md#发送给技术支持)。

## 安全停止与异常恢复

故障等级决定停机方式，通信中断、急停与清故障复位各有固定流程，危险区域、与机械臂联合运行的责任边界也有明确划分。

### 故障等级与停机行为

订阅 `diagnostics` 获取活跃错误码，再用 `WujiHand2.describe_error(code)` 查询原因、处理建议、等级（`severity`）和清除策略（`clear_policy`）。

| 等级 | 停机行为 | 典型触发 |
| - | - | - |
| `Info` | 不触发停机，手背状态灯保持当前运行灯效（不触发黄色慢闪） | 正常抓握或接触物体时的堵转检测（`Stall`，`0x0007`） |
| `Warning` | 不触发停机 | 温度接近上限、编码器误码率升高、手腕 IMU 碰撞或跌落等预警类异常 |
| `DeferredStop` | 停止电机输出 | 通信超时、过温等异常 |
| `ImmediateStop` | 立即停机 | 欠压过压、过流、驱动故障、编码器失效等 |
| `Fatal` | 停机且不可清除 | 反复过流、硬件损伤、上电自检失败等 |

故障等级描述停机行为，清除策略决定原因排除后的恢复方式。两者不能互相替代。设备错误码的具体含义见[诊断与日志](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#diagnostics)。

### 清除策略

| 清除策略 | 含义 |
| - | - |
| `AutoClear` | 排除原因后自动消除 |
| `ManualClear` | 排除原因后调用 `clear_fault()` 清除 |
| `NonClearable` | 需要断电重启，复现时停止使用并联系技术支持 |

清故障和重新使能不是同一个操作。错误码为 `0` 表示当前没有活跃故障。若非 `0` 错误码的 `WujiHand2.describe_error` 结果为 `None`，保留原始码并联系技术支持，不继续执行未知错误的清故障步骤。

`NonClearable` 不进入“清除后重新使能”的分支。需要断电时，按[上下电时序](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/power.md#上电)处理。

### 温度保护

通过 `joint_diagnostics.mcu_temp_c_fb` 读取关节 MCU 温度，该值不代表电机温度。

| 关节 MCU 温度 | 行为 |
| - | - |
| `T ≤ 85 °C` | 不触发温度降额 |
| `85 °C < T < 95 °C` | 输出上限随温度线性下降 |
| `95 °C ≤ T ≤ 100 °C` | 达到 95 °C 及以上时关节几乎没有输出力，握持的物体会滑落 |
| `T > 100 °C` | 上报 `OverTemperature`（`0x1003`，`DeferredStop`），立即停止电机输出 |

`TemperatureApproaching`（`0x0002`，`Warning`）在 `T > 85 °C` 时上报，`T < 80 °C` 时清除。过温故障采用 `AutoClear` 清除策略，在 `T < 85 °C` 时自动清除。冷却后，按[清故障与安全复位流程](#清故障与安全复位流程)恢复运动。温度降额影响运动时，降低负载并改善散热。

### 通信中断行为

上位机连接中断不会使灵巧手自动失能。网线断开，或控制程序未使关节失能便退出时，关节继续按最后收到的指令出力。设备已使能且无活跃故障时，手背状态灯保持白色常亮。

**设备内部通信超时**：已使能关节连续 1 秒未收到灵巧手主控板的心跳时，停止输出并上报 `CommTimeout`（`0x1002`）。心跳恢复并稳定 1 秒后，故障自动清除，关节可回到就绪状态，但不会自动重新使能。

### 恢复设备连接

恢复前，支撑灵巧手持握的物体，防止失能后跌落。保持人员远离手指与关节，停止其他控制程序和控制指令下发。若原程序仍占用设备会话，先结束该程序。

1. 检查网线两端和网络设备，确认上位机到设备的链路恢复
2. 重新发现并连接目标设备，核对序列号。若连接时报 `Session already exists on device`，等待原会话心跳超时后重试。连接超时与重试选项见[设备连接与共享](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/connection.md)
3. 调用 `hand.disable()`，通过 `joint_diagnostics` 确认各关节已失能。无法确认时，不继续恢复控制，按[正常下电](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/power.md#正常下电)流程处理
4. 有活跃故障时，按[清故障与安全复位流程](#清故障与安全复位流程)排除原因并处理
5. 确认关节已失能、故障已消除且工作区安全后，按任务需要恢复控制。调用 `hand.enable()` 后，通过关节状态确认使能结果

仅需停止设备时，在确认失能后断开 SDK，再按正常下电流程处理。不要反复使能设备来代替故障处理。

### 急停

* **软件急停**：`hand.emergency_stop()`，整手立即停止，不接受掩码
* **硬件急停接口**：当前版本不提供

> [!WARNING]
>
> 与机械臂联合使用时，建议评估将灵巧手供电接入机械臂急停回路。具体接线方案请与技术支持确认。

### 故障后的力矩状态

`Info` 提示与 `Warning` 告警不触发停机，设备继续运行。`DeferredStop`、`ImmediateStop` 与 `Fatal` 故障触发停机后，关节进入自由态。各等级的含义见上文[故障等级与停机行为](#故障等级与停机行为)。持握物体的应用场景请评估跌落风险。

### 清故障与安全复位流程

1. 订阅 `diagnostics` 读取活跃错误码，并调用 `info = WujiHand2.describe_error(code)` 解码。若旧版固件不支持 `diagnostics`（返回 `DiagnosticsUnsupported`，`0x0094`），则改为订阅 `joint_diagnostics` 读取各关节的 `error_code_current`
2. 若 `code` 为 `0`，表示当前无活跃故障，结束本次清故障流程并继续监测
3. 若非 `0` 错误码的 `info` 为 `None`，保留原始错误码并联系技术支持，不继续执行后续清故障步骤
4. 从 `info["cause"]` 与 `info["resolution"]` 读取原因和处理建议，排除故障原因
5. 按 `info["clear_policy"]` 分支处理：
   * `AutoClear`：等待故障自动消除
   * `ManualClear`：执行 `clear_fault()`，可带 20 位掩码指定关节
   * `NonClearable`：按正常下电和上电步骤重启设备，再重新检查故障。复现时停止使用并联系技术支持，不进入清故障后直接使能的分支
6. 确认故障已消除且工作区安全后，再调用 `enable()`，核对状态灯转为白色常亮

### 危险区域

* **夹点**：指间与关节缝隙。运行时须始终佩戴软体与皮肤层，运动中严禁靠近
* **高温区**：手指关节电机区域，高负载后勿直接触摸
* **线缆区**：手指表面排线与腕部出线，避免刮擦、拉扯

### 与机械臂联合运行的安全责任边界

* 灵巧手不感知机械臂的运动规划。臂侧碰撞检测、速度限制与工作空间隔离由集成方负责
* 手侧提供自身的超力矩与超温保护，并记录冲击检测事件

> [!NOTE]
>
> 联合运行前，请与技术支持确认具体的安全责任边界。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.