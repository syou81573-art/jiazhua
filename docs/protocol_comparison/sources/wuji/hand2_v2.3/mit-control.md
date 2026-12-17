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

# MIT 力位混合控制

WUJI Hand 2 的 MIT 力位混合控制将关节侧目标位置、目标速度与前馈力矩组合为关节输出，并通过 `kp`、`kd` 调节刚度与阻尼，适用于需要力位柔顺交互的任务。新程序使用 MIT\_V2 模式，指令、增益、限幅与反馈均使用物理单位。MIT 模式（已弃用）为兼容现有程序保留原有行为。

## 控制律

```text theme={null}
τ = Kp · (q_d − q) + Kd · (dq_d − dq) + τ_ff
```

MIT\_V2 下，位置单位为 rad，速度为 rad/s，`Kp` 为 N·m/rad，`Kd` 为 N·m·s/rad，`τ_ff` 为 N·m。正力矩沿关节位置的正方向。输出受 `effort_limit` 限制。

## 指令与反馈

控制程序发布 `JointCommand`，通过 `joint_states` 读取实际关节状态。下表的反馈字段指数据流中每个关节的状态条目：

| 量 | 含义 | MIT\_V2 单位 | 取值范围 |
| - | - | - | - |
| `JointCommand.position` | 目标关节角 | rad | 有限数，可为负。关节运动范围见[关节编号、单位与控制频率](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md) |
| `JointCommand.velocity` | 目标关节速度 | rad/s | 有限数，可为负 |
| `JointCommand.effort` | 前馈力矩 τ\_ff | N·m | 有限数，可为负。与刚度项、阻尼项相加后的输出受 `effort_limit` 限制 |
| `joint_states.position` | 关节角反馈 | rad | 可为负 |
| `joint_states.velocity` | 关节速度反馈 | rad/s | 可为负 |
| `joint_states.effort` | 关节输出端净力矩估计值 | N·m | 可为负。部分工况下与实际输出力矩的偏差约 20% |

指令中任一值为 NaN 或无穷时，SDK 拒绝整帧指令。关节角从 `joint_states` 获取，`joint_diagnostics` 用于诊断，不包含关节角。字段定义和无效值处理见[关节状态字段](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-state-entry)。

## 刚度、阻尼与限幅

| 参数 | MIT\_V2 单位 | 取值范围 | 作用 |
| - | - | - | - |
| `kp` | N·m/rad | 有限数，不小于 0 | 调节位置误差对应的响应，影响关节表现出的刚度 |
| `kd` | N·m·s/rad | 有限数，不小于 0 | 调节速度误差对应的响应，影响阻尼 |
| `effort_limit` | N·m，与位置控制模式共用 | 有限数，不小于 0。上电默认值用 `effort_limit().get()` 读取，写入值超过关节电流上限对应的力矩时截取到该力矩 | 限制每个关节的输出力矩，读回值为实际生效值 |

* SDK 拒绝 NaN、无穷和负值，整次请求不写入设备。
* `kp`、`kd` 每次上电为 0，使能前须显式写入并读回。读到 `kp = kd = 0` 不代表已完成配置。只使用前馈力矩时，显式将两者写为 0。
* SDK 例程的起始增益为 `kp` 0.5–2.0 N·m/rad、`kd` 0.01–0.05 N·m·s/rad。这是起始建议值，使用时按关节和负载重新整定。

参数读写、数组长度和截断规则见 [MIT 参数](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#mit-params)与[输出限幅](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#effort-limit)。限幅限制输出，不代替工作空间隔离和故障监测。

> [!WARNING]
>
> 高 `kp` 且无限速时直接下发大幅目标位置，会导致关节全速运动，有夹伤与撞击风险。修改控制参数前，确保设备周围无人且工作区已清空。大幅位置变化拆分为小步下发，避免单次阶跃。

## MIT 与 MIT\_V2 对比

| 量 | MIT（已弃用） | MIT\_V2 |
| - | - | - |
| 位置／速度 | rad／rad/s | rad／rad/s |
| `kp`／`kd` | 固件内部单位 | N·m/rad／N·m·s/rad |
| 指令 `effort` | 固件内部单位 | 关节前馈力矩，N·m |
| 反馈 `effort` | q 轴电流，A | 关节输出端净力矩估计值，N·m |
| `effort_limit` | 电流上限，A。超过关节上限时设备拒绝写入 | 力矩上限，N·m，与位控模式共用。超过上限时截取 |
| 增益保存 | 原有 MIT 配置 | 独立的运行期增益，重启后为 0，不写入 MIT 配置 |
| 支持版本 | 全部固件版本 | WUJI Hand 2.3 默认支持（需 WUJI SDK `v2026.12.7` 及以上），各硬件代次最低版本见[版本与兼容性](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility.md)与 [SDK 版本兼容性](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/compatibility.md) |

MIT 的增益与前馈指令使用固件内部单位，不能换算为 MIT\_V2 的数值。迁移时按物理单位重新整定，不直接沿用原有数值。固件升级不会把设备切换到 MIT\_V2，程序需显式选择。Python 程序首次设置 MIT 时，SDK 发出一次 `DeprecationWarning`。

## 迁移到 MIT\_V2

WUJI Hand 2.3 默认支持 MIT\_V2，并需配合 WUJI SDK `v2026.12.7` 及以上使用（全部硬件代次的配套要求见[版本与兼容性](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility.md)与 [SDK 版本兼容性](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/compatibility.md)）。从旧版 MIT 迁移时，程序需要改动以下内容：

* Python 把 `ControlMode.Mit` 或 `"mit"` 改为 `ControlMode.MitV2` 或 `"mit_v2"`。C 把 `WUJI_CONTROL_MODE_MIT` 改为 `WUJI_CONTROL_MODE_MIT_V2`。
* `effort_limit` 按 N·m 逐关节设置，`kp`、`kd` 按物理单位设置，`JointCommand.effort` 按 N·m 填写前馈力矩。
* Python 和 C 不再公开 `Velocity` 和 `Current` 控制模式。引用这些枚举成员的程序需修改，设备读回这些模式时接口返回不支持。

```python Python theme={null}
from wuji_sdk import ControlMode, JointCommand

hand.disable()
hand.control_mode().set(ControlMode.MitV2)   # 原为 ControlMode.Mit
hand.effort_limit().set(limits_nm)           # 20 个关节的力矩上限，N·m
hand.mit_params().set((1.0, 0.02))           # kp 为 N·m/rad，kd 为 N·m·s/rad，按关节和负载整定

publisher = hand.joint_command().publish()
publisher.send([JointCommand(q, 0.0, tau) for q, tau in zip(targets_rad, feedforward_nm)])  # tau 为前馈力矩，N·m
```

```c C theme={null}
wuji_hand_2_set_control_mode(dev, WUJI_CONTROL_MODE_MIT_V2);  /* 原为 WUJI_CONTROL_MODE_MIT */
wuji_hand_2_set_all_effort_limit_per_joint(dev, limits_nm);     /* 20 个关节的力矩上限，N·m */
wuji_hand_2_set_all_mit_params(dev, kp, kd);                    /* kp 为 N·m/rad，kd 为 N·m·s/rad */
/* WujiJointCommand.effort 填写前馈力矩，单位 N·m */
```

1. 失能整手。运行整手程序前确认 20 个关节全部在线。
2. 选择 MIT\_V2，检查模式写入结果并读回核对。切换失败时停止配置，不发送运动指令。
3. 显式设置逐关节力矩上限（N·m）与 `kp`、`kd`（物理单位）。
4. 读回全部 20 组限幅与增益，任一项缺失或与设置值不符时停止。
5. 使能并等待全部 20 个关节进入 `Enabled`，从实测姿态开始发送指令。`JointCommand.effort` 填写前馈力矩（N·m），不需要前馈时填 0。
6. 停止发送，失能并断开连接。重启后增益为 0，使能前重新配置。

完整的 Python 和 C 程序见[运行 MIT 余弦扫动](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/mit-sweep.md)。

## MIT\_V2 使能故障

| 错误码 | 原因 | 处理 |
| - | - | - |
| `0x2123` | 力矩模型无效 | 联系技术支持并报码。 |
| `0x2124` | 增益未初始化 | 显式设置 `kp` 和 `kd`。 |
| `0x2125` | 反馈无效 | 检查编码器状态及标定。 |

排除原因后清除故障，再显式使能关节。清除方式见[使能状态与故障恢复](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/enable-and-faults.md#清除策略)。原因未排除时，清除故障不能恢复运行。

## 与位置控制模式的区别

位控模式（Beta）侧重跟踪目标角度，减小外载或摩擦造成的位置偏差。关节受到外力时，它不会像 MIT 力位混合控制那样按设定的刚度和阻尼顺从外力。

| 项目 | MIT\_V2 | 位控模式（Beta） |
| - | - | - |
| 生效的指令字段 | `position`、`velocity`、`effort` | `position` |
| 主要参数 | `kp`、`kd`、力矩上限 | 位置指令低通截止频率、力矩上限 |
| `effort_limit()` 单位 | N·m | N·m |
| `joint_states.effort` 含义 | 关节输出端净力矩估计值 | 关节输出端净力矩估计值 |

MIT\_V2 与位控模式共用一组 N·m 力矩上限，在任一模式下修改都会影响另一模式。已弃用的 MIT 保留独立的 A 电流上限。在 MIT 与另外两种模式之间切换时，SDK 不会把力矩上限在 A 与 N·m 之间换算。切换后按当前模式的单位重新设置力矩上限，并读回核对。

SDK 切换模式不修改设备保存的控制模式。重启后用 `control_mode().get()` 读取当前模式，需要时重新设置。切换和读回流程见[控制模式与输出限幅](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode)。

## 控制循环与故障监测

控制循环持续发送指令、读取状态并检查错误码。异常时停止指令下发并执行失能，紧急情况使用整手软件急停。接口定义见[设备操作](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#enable-disable)。

使能、停机与清故障是不同操作，详见[使能状态与故障恢复](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/enable-and-faults.md)。关节索引和运动范围见[关节编号、单位与控制频率](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md)，参数读写范围见[力矩与 MIT 参数](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#mit-params)。实际切换与调试步骤见[控制模式接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.