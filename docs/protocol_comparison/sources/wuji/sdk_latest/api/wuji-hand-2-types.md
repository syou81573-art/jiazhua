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

# WUJI Hand 2 数据类型

本页列出 WUJI Hand 2 专属的类、结构体、枚举与回调类型，给出每个字段的类型、单位与含义。Python 与 C 表示同一数据时写在同一个条目，只有一种语言有的字段会标出语言。使用这些类型的接口见 [WUJI Hand 2 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md)，多种设备共用的类型见[通用数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md)。

本页对应 WUJI SDK `2026.12.7`。

## 控制模式与关节指令

### `ControlMode` · `WujiControlMode`

WUJI Hand 2 的整手控制模式。

Python 成员与对应的整数相等，例如 `ControlMode.MitV2 == 5`。凡是接受 `ControlMode` 的地方也接受小写名称 `"mit"`、`"position"`、`"mit_v2"`。设置只接受 `MitV2`、`Position`、`Mit`，`Off` 只出现在读回中。C 的读写函数用 `uint8_t` 传递这些值。各模式下指令、增益与力矩上限的单位见[控制模式与关节指令](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control)。

```python Python theme={null}
class ControlMode: ...
```

```c C theme={null}
enum WujiControlMode;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| `Off` | `WUJI_CONTROL_MODE_OFF` | `0` | 关节未驱动。只在读回中出现，不能设置，失能关节用 `disable()`。 |
| `Mit` | `WUJI_CONTROL_MODE_MIT` | `1` | 旧的 MIT 模式，已弃用，行为保持不变。前馈与增益为固件内部单位，新代码改用 `MIT_V2`。 |
| `Position` | `WUJI_CONTROL_MODE_POSITION` | `2` | 位置模式。只使用指令中的目标位置，由固件规划并低通滤波。 |
| `MitV2` | `WUJI_CONTROL_MODE_MIT_V2` | `5` | MIT\_V2 阻抗模式。位置、速度、前馈力矩与增益都按物理单位：rad、rad/s、N·m、N·m/rad、N·m·s/rad。 |

**适用设备**：WUJI Hand 2。`Position` 需要固件 v3.0.0 及以上，`MIT_V2` 需要固件 v3.1.1 及以上。

### `FeedForwardMode` · `WujiFeedForwardMode`

`set_constant()` 选择的前馈组合。

Python 成员与对应的整数相等，接受 `FeedForwardMode` 的地方也接受整数 0 到 3。

```python Python theme={null}
class FeedForwardMode: ...
```

```c C theme={null}
enum WujiFeedForwardMode;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| `Off` | `WUJI_FEED_FORWARD_MODE_OFF` | `0` | 关闭常值前馈与速度查表前馈。 |
| `Constant` | `WUJI_FEED_FORWARD_MODE_CONSTANT` | `1` | 只启用常值前馈。 |
| `VelocityTable` | `WUJI_FEED_FORWARD_MODE_VELOCITY_TABLE` | `2` | 只启用速度查表前馈。 |
| `ConstantAndVelocityTable` | `WUJI_FEED_FORWARD_MODE_CONSTANT_AND_VELOCITY_TABLE` | `3` | 同时启用常值前馈与速度查表前馈。 |

**适用设备**：WUJI Hand 2

### `MitParam` · `MitParam.__init__()`

一个关节的 PD 增益 `kp`、`kd`，用于 `mit_params()` 的读写。

用 `MitParam(kp, kd)` 构造。`MIT_V2` 下为物理单位，`MIT` 下为固件内部单位。

```python Python theme={null}
class MitParam: ...

class MitParam:
    def __init__(self, kp: float, kd: float) -> None: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kp` | `float` | `MIT_V2`：N·m/rad `MIT`：固件内部单位 | — | 有限数，不小于 0 | 比例增益。 |
| `kd` | `float` | `MIT_V2`：N·m·s/rad `MIT`：固件内部单位 | — | 有限数，不小于 0 | 阻尼增益。 |

**适用设备**：WUJI Hand 2

### `JointCommand` · `JointCommand.__init__()` · `WujiJointCommand`

一个关节的指令：目标位置、目标速度与前馈力矩。

Python 用 `JointCommand(position, velocity, effort)` 构造。发送时每帧 20 个，按关节下标排列，每个值都必须是有限数。各控制模式下哪些字段生效见[控制模式与关节指令](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control)。

```python Python theme={null}
class JointCommand: ...

class JointCommand:
    def __init__(self, position: float, velocity: float, effort: float) -> None: ...
```

```c C theme={null}
struct WujiJointCommand;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `position` | `float` | rad | — | — | 目标位置。 |
| `velocity` | `float` | rad/s | — | — | 目标速度。`Position` 模式下不生效。 |
| `effort` | `float` | `MIT_V2`：N·m `MIT`：固件内部单位 | — | — | 前馈力矩。`Position` 模式下不生效。 |

**适用设备**：WUJI Hand 2

### `JointCommandPublisher` · `WujiJointCommandPublisher`

`joint_command` 指令流的发布者，用于发送整手关节指令。

Python 用 `hand.joint_command().publish()` 取得，C 用 `wuji_hand_2_joint_command_publish()` 取得句柄。发送与关闭的规则见 [`joint_command`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#joint-command)。

```python Python theme={null}
class JointCommandPublisher: ...
```

```c C theme={null}
typedef struct WujiJointCommandPublisher WujiJointCommandPublisher;
```

**适用设备**：WUJI Hand 2

## 设备信息

### `HandednessResource`

`WujiHand2.handedness()` 返回的对象，`get()` 返回 `"left"` 或 `"right"`。

读取规则与出错条件见 [`handedness()`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#handedness)。

```python Python theme={null}
class HandednessResource: ...
```

**适用设备**：WUJI Hand 2

## 关节状态

### `JointStateEntry` · `WujiJointStateEntry`

一个关节的状态：位置、速度与力矩。

```python Python theme={null}
class JointStateEntry: ...
```

```c C theme={null}
struct WujiJointStateEntry;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `nid` | Python：`int` C：`uint8_t` | — | — | 1–4、6–9、11–14、16–19、21–24 | 关节的 `nid`，用 `nid_to_joint_index()` 换算为关节下标。 |
| `position` | `float` | rad | — | — | 关节位置。 |
| `velocity` | `float` | rad/s | — | — | 关节速度。 |
| `effort` | `float` | `Position`、`MIT_V2`：N·m `MIT`：A | — | — | `Position` 与 `MIT_V2` 模式下为关节净力矩，`MIT` 模式下为 q 轴电流。 |

**适用设备**：WUJI Hand 2

### `JointStateFrame` · `JointStateFrame.__len__()` · `WujiJointStateFrame`

`joint_states` 的一帧：本帧在线关节的状态。

只含在线关节，按 `nid` 识别。Python 的 `len(frame)` 返回 `joints` 的元素个数。

```python Python theme={null}
class JointStateFrame: ...

class JointStateFrame:
    def __len__(self) -> int: ...
```

```c C theme={null}
struct WujiJointStateFrame;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `header` | Python：`FrameHeader` C：`struct WujiFrameHeader` | — | — | — | 帧头。`frame_id` 为 `l_wrist` 或 `r_wrist`，设备没有记录左右手时为 `wrist`。`timestamp_us` 为设备时钟，单位 µs。 |
| `num_joints` | Python：`int` C：`uint8_t` | — | — | 0–20 | 本帧的关节数，与 `joints` 的元素个数相等。 |
| `joints` | Python：`list[JointStateEntry]` C：`struct WujiJointStateEntry *` | — | — | — | 每个在线关节的状态。C 中为数组指针，元素个数为 `joints_len`，只在回调期间有效。 |
| `joints_len`（C） | `size_t` | — | — | — | `joints` 的元素个数。 |

**适用设备**：WUJI Hand 2

### `WujiJointStateFrameSubCallback()`

`wuji_hand_2_subscribe_joint_states()` 的回调类型。

只有 `kind` 为 `WUJI_FRAME_KIND_OK` 时 `frame` 不为 `NULL`，它指向的结构体只在本次调用期间有效。回调线程与生命周期约束见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiJointStateFrame *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 本次回调的类型：数据、积压、结束或出错。 |
| `frame`（C） | `const struct WujiJointStateFrame *` | — | — | — | 一帧关节状态，只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时有效。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：WUJI Hand 2

## 诊断

### `StatusWord` · `WujiJointStatus`

解码后的关节状态字：简化状态与三个限幅标志。

Python 的 `joint_diagnostics` 帧与 `JointHandle.status_word().get()` 直接给出 `StatusWord`。C 用 `wuji_hand_2_decode_joint_status()` 从原始状态字解码得到 `WujiJointStatus`。

```python Python theme={null}
class StatusWord: ...
```

```c C theme={null}
struct WujiJointStatus;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `ext_state` | Python：`int` C：`uint8_t` | — | — | 0–3 | 简化状态：0 初始化，1 就绪，2 已使能，3 已停机。 |
| `position_limit_active` | Python：`bool` C：`_Bool` | — | — | — | 位置指令正被限位截断。 |
| `velocity_limit_active` | Python：`bool` C：`_Bool` | — | — | — | 速度指令正被限速截断。 |
| `current_limit_active` | Python：`bool` C：`_Bool` | — | — | — | 电流已达到电流上限。 |
| `ext_state_name`（Python） | `str` | — | — | — | `ext_state` 的名称：`Init`、`Ready`、`Enabled` 或 `Stopped`，其他值为 `Unknown`。 |
| `enabled`（C） | `_Bool` | — | — | — | `ext_state` 等于 2，即关节已使能。 |

**适用设备**：WUJI Hand 2

### `JointDiagnosticsEntry` · `WujiJointDiagnosticsEntry`

一个关节的诊断数据：状态字、电流、母线电压、温度、故障码与总线通信质量。

```python Python theme={null}
class JointDiagnosticsEntry: ...
```

```c C theme={null}
struct WujiJointDiagnosticsEntry;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `nid` | Python：`int` C：`uint8_t` | — | — | 1–4、6–9、11–14、16–19、21–24 | 关节的 `nid`，用 `nid_to_joint_index()` 换算为关节下标。 |
| `status_word` | Python：`StatusWord` C：`uint32_t` | — | — | — | 关节状态字。Python 为解码后的 `StatusWord`。C 为原始值，用 `wuji_hand_2_decode_joint_status()` 解码。 |
| `current` | `float` | A | — | — | `Position` 与 `MIT_V2` 模式下为扣除已施加前馈后的 q 轴电流，`MIT` 模式下为 q 轴电流，所以同一负载在不同模式下读数可能不同。 |
| `vbus_v_fb` | `float` | V | — | — | 关节的母线电压。 |
| `mcu_temp_c_fb` | `float` | °C | — | — | 关节控制芯片的温度。 |
| `error_code_current` | Python：`int` C：`uint16_t` | — | — | — | 关节当前的故障码，0 表示没有故障。用 `describe_error()` 查询含义。 |
| `comm_response_rate_pct` | Python：`int` C：`uint8_t` | % | — | 0–100 | 这个关节最近 1 秒的总线应答率。取自每秒一次的通信统计，统计不可用时为 0。 |
| `comm_timeout_total` | Python：`int` C：`uint32_t` | — | — | — | 这个关节累计的总线应答超时次数。取自每秒一次的通信统计，统计不可用时为 0。 |

**适用设备**：WUJI Hand 2

### `Hand2CommSummary` · `WujiHand2CommSummary`

`joint_diagnostics` 帧附带的通信质量摘要：主机与设备之间的数据流统计、请求统计与通信统计快照的状态。

累计计数到达类型上限后停在上限，不回绕：16 位字段停在 65535，32 位字段停在 4294967295。长时间运行时按两次读数的差值判断。

```python Python theme={null}
class Hand2CommSummary: ...
```

```c C theme={null}
struct WujiHand2CommSummary;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `age_ms` | Python：`int` C：`uint16_t` | ms | — | — | 设备通信统计快照距今的时间。`65535` 表示快照不可用。 |
| `e2e_received` | Python：`int` C：`uint32_t` | — | — | — | 本连接上主机从设备收到的订阅数据帧累计数，全部订阅流合计。 |
| `e2e_lost` | Python：`int` C：`uint32_t` | — | — | — | 按帧序号判断丢失的帧累计数，全部订阅流合计。 |
| `e2e_reordered` | Python：`int` C：`uint16_t` | — | — | — | 乱序到达的帧累计数。 |
| `e2e_duplicates` | Python：`int` C：`uint16_t` | — | — | — | 重复到达的帧累计数。 |
| `e2e_window_loss_x100` | Python：`int` C：`uint16_t` | — | — | 0–10000 | 最近 1 秒的丢帧率，单位为 0.01%，`10000` 表示 100%。 |
| `rpc_total` | Python：`int` C：`uint32_t` | — | — | — | 主机发往设备的读写请求累计数。连接方式不提供请求统计时，`rpc_total`、`rpc_retries`、`rpc_timeouts` 都为 0，可用 `rpc_total` 为 0 判断。 |
| `rpc_retries` | Python：`int` C：`uint16_t` | — | — | — | 请求重传累计次数。 |
| `rpc_timeouts` | Python：`int` C：`uint16_t` | — | — | — | 请求最终超时的累计次数。 |
| `comm_get_failures` | Python：`int` C：`uint16_t` | — | — | — | WUJI SDK 每秒读取设备通信统计失败的累计次数。 |
| `sdk_dropped` | Python：`int` C：`uint32_t` | — | — | — | 程序处理不及时、在 WUJI SDK 内被丢弃的帧累计数。与 `e2e_lost` 分开统计，`e2e_lost` 为 0 而本字段增长时，丢帧发生在本机程序内。 |

**适用设备**：WUJI Hand 2

### `JointDiagnosticsFrame` · `JointDiagnosticsFrame.__len__()` · `WujiJointDiagnosticsFrame`

`joint_diagnostics` 的一帧：本帧在线关节的诊断数据与通信质量摘要。

只含在线关节，按 `nid` 识别。Python 的 `len(frame)` 返回 `joints` 的元素个数。

```python Python theme={null}
class JointDiagnosticsFrame: ...

class JointDiagnosticsFrame:
    def __len__(self) -> int: ...
```

```c C theme={null}
struct WujiJointDiagnosticsFrame;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `header` | Python：`FrameHeader` C：`struct WujiFrameHeader` | — | — | — | 帧头，与同一时刻的 `joint_states` 帧相同。 |
| `num_joints` | Python：`int` C：`uint8_t` | — | — | 0–20 | 本帧的关节数，与 `joints` 的元素个数相等。 |
| `joints` | Python：`list[JointDiagnosticsEntry]` C：`struct WujiJointDiagnosticsEntry *` | — | — | — | 每个在线关节的诊断数据。C 中为数组指针，元素个数为 `joints_len`，只在回调期间有效。 |
| `comm` | Python：`Hand2CommSummary` C：`struct WujiHand2CommSummary` | — | — | — | 通信质量摘要。 |
| `joints_len`（C） | `size_t` | — | — | — | `joints` 的元素个数。 |

**适用设备**：WUJI Hand 2

### `WujiJointDiagnosticsFrameSubCallback()`

`wuji_hand_2_subscribe_joint_diagnostics()` 的回调类型。

只有 `kind` 为 `WUJI_FRAME_KIND_OK` 时 `frame` 不为 `NULL`，它指向的结构体只在本次调用期间有效。回调线程与生命周期约束见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiJointDiagnosticsFrame *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 本次回调的类型：数据、积压、结束或出错。 |
| `frame`（C） | `const struct WujiJointDiagnosticsFrame *` | — | — | — | 一帧关节诊断，只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时有效。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：WUJI Hand 2

### `DiagnosticsCode` · `WujiDiagnosticsCode`

整机诊断帧中的一个故障码。

```python Python theme={null}
class DiagnosticsCode: ...
```

```c C theme={null}
struct WujiDiagnosticsCode;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `code` | Python：`int` C：`uint16_t` | — | — | — | 设备原生故障码。用 `describe_error()` 查询含义。 |
| `full_code` | Python：`str` C：`char[16]` | — | — | — | 日志文件中使用的完整故障码，由产品线、部件与原生故障码组成，例如 `01-11-1081`。 |
| `name` | Python：`str` C：`char[48]` | — | — | — | 故障码表中的名称，本版本 WUJI SDK 不认识的故障码为 `Unknown`。 |
| `active` | Python：`bool` C：`_Bool` | — | — | — | 部件上的故障码在这一秒结束时仍然有效为 `true`，这一秒内出现过但已消失为 `false`。在 `before_power_off` 中始终为 `false`。 |
| `display_level` | Python：`str` C：`char[8]` | — | — | — | 显示颜色：`red`、`yellow` 或 `green`。本版本 WUJI SDK 不认识的故障码为 `red`。 |
| `reserved`（C） | `uint64_t` | — | — | — | 保留字段，始终为 0。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `DiagnosticsValue` · `WujiDiagnosticsValue`

整机诊断帧中部件的一个测量值。

```python Python theme={null}
class DiagnosticsValue: ...
```

```c C theme={null}
struct WujiDiagnosticsValue;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `name` | Python：`str` C：`char[32]` | — | — | — | 测量值的名称，例如 `mcu_temperature`。 |
| `unit` | Python：`str` C：`char[8]` | — | — | — | 测量值的单位，例如 `degC`、`V`、`A`、`%`、`s`、`ms`、`count`。 |
| `statistic` | Python：`str` C：`char[16]` | — | — | — | 取值方式：`now`、`last`、`last_1s`、`last_1s_max`、`last_1s_min`、`last_1s_rms` 或 `last_power_on`。 |
| `valid` | Python：`bool` C：`_Bool` | — | — | — | 有数据时为 `true`。为 `false` 时 `value` 是 NaN，不能使用。 |
| `value` | Python：`float` C：`double` | — | — | — | 测量值，单位见 `unit`。`valid` 为 `false` 时为 NaN。 |
| `reserved`（C） | `uint64_t` | — | — | — | 保留字段，始终为 0。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `DiagnosticsEntry` · `WujiDiagnosticsEntry`

整机诊断帧中的一个部件：编号、名称、状态、等级、故障码与测量值。

```python Python theme={null}
class DiagnosticsEntry: ...
```

```c C theme={null}
struct WujiDiagnosticsEntry;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `id` | Python：`int` C：`uint8_t` | — | — | — | 0 为整机。关节编号等于手指序号乘 5 加指内序号（1 到 4），对应 1–4、6–9、11–14、16–19、21–24。31 到 35 依次为拇指到小指的手指总线，99 为主机连接。 |
| `name` | Python：`str` C：`char[32]` | — | — | — | 部件名称，例如 `thumb_cmc_flex`、`thumb_finger_bus`、`host_link`。关节的名称见[关节编号与关节句柄](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joints)。 |
| `kind` | Python：`str` C：`char[16]` | — | — | — | 部件类别，包括 `device`、`joint`、`finger_bus`、`imu` 和 `host_link`。 |
| `state` | Python：`str` C：`char[16]` | — | — | — | 部件是否应答，取值为 `online`、`confirming`、`offline`、`not_installed`、`unknown`。`confirming` 表示上电确认期内还没有应答。`not_installed` 表示可选部件在确认期内一直没有应答。`unknown` 表示固件不报告部件状态。 |
| `level` | Python：`str` C：`char[8]` | — | — | — | 部件等级，取值为 `ok`、`warn`、`stale`、`error`。`warn` 表示有黄色故障码。`stale` 表示这一秒没有当前数据，例如设备帧没有到达、部件仍在确认期或主机连接中断。`error` 表示有红色故障码或部件离线。 |
| `message` | Python：`str` C：`char[128]` | — | — | — | 问题说明，没有问题时为空。 |
| `action` | Python：`str` C：`char[256]` | — | — | — | 处理建议，没有问题时为空。 |
| `codes` | Python：`list[DiagnosticsCode]` C：`struct WujiDiagnosticsCode *` | — | — | — | 这一秒内这个部件的全部故障码，码值大的在前。C 中列表为空时为 `NULL`，长度为 0。 |
| `values` | Python：`list[DiagnosticsValue]` C：`struct WujiDiagnosticsValue *` | — | — | — | 这个部件的测量值。C 中列表为空时为 `NULL`，长度为 0。 |
| `sample_valid` | Python：`bool` C：`_Bool` | — | — | — | 测量值带有采样时间时为 `true`。 |
| `sample_timestamp_us` | Python：`int` C：`uint64_t` | µs | — | — | 测量值的采样时间，设备时钟。`sample_valid` 为 `false` 时为 0。 |
| `codes_len`（C） | `size_t` | — | — | — | `codes` 的元素个数。 |
| `values_len`（C） | `size_t` | — | — | — | `values` 的元素个数。 |
| `reserved`（C） | `uint64_t` | — | — | — | 保留字段，始终为 0。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `DiagnosticsFrame` · `WujiDiagnosticsFrame`

`diagnostics` 帧记录可见部件的状态、等级、故障码与测量值。

```python Python theme={null}
class DiagnosticsFrame: ...
```

```c C theme={null}
struct WujiDiagnosticsFrame;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `header` | Python：`FrameHeader` C：`struct WujiFrameHeader` | — | — | — | 帧头。`seq` 在一次连接内逐帧加 1，`timestamp_us` 为主机生成这一帧时的系统时间，`frame_id` 为空。 |
| `serial_number` | Python：`str` C：`char[32]` | — | — | — | 设备序列号。 |
| `level` | Python：`str` C：`char[8]` | — | — | — | 帧内所有部件中最高的等级：`ok`、`warn`、`stale` 或 `error`。 |
| `components` | Python：`list[DiagnosticsEntry]` C：`struct WujiDiagnosticsEntry *` | — | — | — | 帧内每个可见部件对应一个条目。C 中列表为空时为 `NULL`，长度为 0。 |
| `before_power_off` | Python：`list[DiagnosticsCode]` C：`struct WujiDiagnosticsCode *` | — | — | — | 上一次上电结束时仍然有效的故障码。列表中的故障码描述上一次上电结束时的状态，每项的 `active` 都为 `false`。C 中列表为空时为 `NULL`，长度为 0。 |
| `components_len`（C） | `size_t` | — | — | — | `components` 的元素个数。 |
| `before_power_off_len`（C） | `size_t` | — | — | — | `before_power_off` 的元素个数。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `WujiDiagnosticsFrameSubCallback()`

`wuji_hand_2_subscribe_diagnostics()` 与 `wuji_glove_subscribe_diagnostics()` 的回调类型。

只有 `kind` 为 `WUJI_FRAME_KIND_OK` 时 `frame` 不为 `NULL`，它指向的结构体只在本次调用期间有效。链路中断时回调收到 `WUJI_FRAME_KIND_END`，订阅结束。回调线程与生命周期约束见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiDiagnosticsFrame *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 本次回调的类型：数据、积压、结束或出错。 |
| `frame`（C） | `const struct WujiDiagnosticsFrame *` | — | — | — | 一帧整机诊断，只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时有效。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `WujiFlashLogExport`

`wuji_hand_2_export_flash_logs()` 的结果：导出文件的路径与日志条数。

`path` 由 WUJI SDK 分配，用 `wuji_hand_2_flash_log_export_free()` 释放整个结构体。

```c C theme={null}
struct WujiFlashLogExport;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | `char *` | — | — | — | 写入的 `.jsonl` 文件的绝对路径，以 NUL 结尾的 UTF-8 字符串。 |
| `frame_count` | `uint32_t` | — | — | — | 解码出的日志条数，0 表示设备上没有日志。 |

**适用设备**：WUJI Hand 2

## 资源数据类型与兼容保留的类型

下列类型由 WUJI SDK 的 Python 模块导出。`MitParams`、`EffortLimitVec`、`JointCommandFrame` 是整手资源在设备上传输的数据类型，日常使用 `mit_params()`、`effort_limit()`、`joint_command()` 即可，不需要直接处理这些类型。其余类型当前没有 Python 或 C 接口返回。

### `MitParams` · `MitParams.__len__()`

`mit_params` 资源的整手数据：20 个关节的 `MitParam`。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class MitParams: ...

class MitParams:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints` | `list[MitParam]` | — | — | — | 按关节下标排列的增益。 |

**适用设备**：WUJI Hand 2

### `EffortLimitVec` · `EffortLimitVec.__len__()`

`effort_limit` 资源的整手数据：20 个关节的力矩上限或电流上限。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class EffortLimitVec: ...

class EffortLimitVec:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints` | `list[float]` | `MIT`：A `Position`、`MIT_V2`：N·m | — | — | 按关节下标排列的上限。 |

**适用设备**：WUJI Hand 2

### `JointCommandFrame`

`joint_command` 资源的一帧：序号与 20 个关节的指令。

`JointCommandPublisher` 发送时由 WUJI SDK 生成，序号自动递增。

```python Python theme={null}
class JointCommandFrame: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `seq` | `int` | — | — | — | 帧序号。 |
| `joints` | `list[JointCommand]` | — | — | — | 按关节下标排列的 20 个 `JointCommand`。 |

**适用设备**：WUJI Hand 2

### `ControlModeVec` · `ControlModeVec.__len__()`

按关节排列的控制模式，保留用于兼容。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class ControlModeVec: ...

class ControlModeVec:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints` | `list[int]` | — | — | — | 按关节下标排列的模式值：0 未驱动，1 `MIT`，2 `Position`，5 `MIT_V2`。 |

**适用设备**：WUJI Hand 2

> [!WARNING]
>
> **已弃用**：改用 `control_mode()` 读写整手控制模式。

### `JointState` · `JointState.__len__()`

整手关节状态帧，当前没有接口返回这个类型。关节状态订阅 `joint_states` 的帧类型为 `JointStateFrame`。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class JointState: ...

class JointState:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `cycle_id` | `int` | — | — | — | 帧序号。 |
| `num_joints` | `int` | — | — | 0–20 | 本帧的关节数，与 `joints` 的元素个数相等。 |
| `joints` | `list[JointEntry]` | — | — | — | 每个关节的状态。 |

**适用设备**：WUJI Hand 2

### `JointEntry`

`JointState` 中一个关节的状态。

```python Python theme={null}
class JointEntry: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `nid` | `int` | — | — | — | 关节的 `nid`。 |
| `status` | `int` | — | — | — | 关节状态。 |
| `target_pos` | `float` | — | — | — | 目标位置。 |
| `actual_pos` | `float` | — | — | — | 实际位置。 |
| `target_vel` | `float` | — | — | — | 目标速度。 |
| `actual_vel` | `float` | — | — | — | 实际速度。 |
| `torque` | `float` | — | — | — | 力矩。 |
| `bcast_seq` | `int` | — | — | — | 广播序号。 |

**适用设备**：WUJI Hand 2

### `ErrorStatus` · `ErrorStatus.__init__()`

一个关节按严重等级分开的当前故障码。

每个字段是该等级当前的故障码，0 表示该等级没有故障。非 0 值可以传给 `describe_error()` 查询。

```python Python theme={null}
class ErrorStatus: ...

class ErrorStatus:
    def __init__(self, warning: int, deferred_stop: int, immediate_stop: int, fatal: int) -> None: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `warning` | `int` | — | — | — | 告警级故障码。 |
| `deferred_stop` | `int` | — | — | — | 延迟停机级故障码。 |
| `immediate_stop` | `int` | — | — | — | 立即停机级故障码。 |
| `fatal` | `int` | — | — | — | 致命级故障码。 |

**适用设备**：WUJI Hand 2

### `ErrorLogEntry` · `ErrorLogEntry.__init__()`

一条故障历史记录。

```python Python theme={null}
class ErrorLogEntry: ...

class ErrorLogEntry:
    def __init__(self, error_code: int, flags: int, timestamp_us: int, uptime_us: int) -> None: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `error_code` | `int` | — | — | — | 设备故障码，可以传给 `describe_error()` 查询。 |
| `flags` | `int` | — | — | — | 标志位：bit 0 表示是否为首次故障，bit 1 表示时间戳单位来源，0 为上电后时间，1 为实际时间。 |
| `timestamp_us` | `int` | µs | — | — | 记录时间，基准由 `flags` 的 bit 1 决定。 |
| `uptime_us` | `int` | µs | — | — | 记录时设备的上电时长。 |

**适用设备**：WUJI Hand 2

### `ErrorLog` · `ErrorLog.__len__()`

一个关节的故障历史。

`len()` 返回 `entries` 的元素个数。

```python Python theme={null}
class ErrorLog: ...

class ErrorLog:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `entries` | `list[ErrorLogEntry]` | — | — | — | 故障历史记录。 |

**适用设备**：WUJI Hand 2

### `Enc1CalibResult`

一个关节电机端编码器的标定结果。

`enc1_error_code` 与 `system_error_code` 互不相关。`enc1_error_code` 说明这一步标定为何失败，是标定专用的取值，不能传给 `describe_error()`。`system_error_code` 是关节的设备故障码，可以传给 `describe_error()`。

```python Python theme={null}
class Enc1CalibResult: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `success` | `int` | — | — | — | 标定结果。 |
| `enc1_error_code` | `int` | — | — | — | 标定失败原因，标定专用取值。 |
| `verify_dc_deg` | `float` | ° | — | — | 标定校验误差的直流残差，按机械角度计。 |
| `verify_ac_deg` | `float` | ° | — | — | 标定校验误差的交流残差，按机械角度计。 |
| `electrical_zero_offset` | `int` | — | — | — | 电角度零点偏移，单位为编码器计数。 |
| `system_error_code` | `int` | — | — | — | 关节的设备故障码。 |

**适用设备**：WUJI Hand 2

### `Enc2CalibResult`

一个关节输出端编码器的标定结果。

`enc2_error_code` 与 `system_error_code` 互不相关。`enc2_error_code` 是标定专用的取值，不能传给 `describe_error()`。`system_error_code` 是关节的设备故障码，可以传给 `describe_error()`。

```python Python theme={null}
class Enc2CalibResult: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `enc2_status` | `int` | — | — | — | 标定状态。 |
| `enc2_error_code` | `int` | — | — | — | 标定失败原因，标定专用取值。 |
| `enc2_range_deg` | `float` | ° | — | — | 标定得到的行程范围。 |
| `system_error_code` | `int` | — | — | — | 关节的设备故障码。 |

**适用设备**：WUJI Hand 2

### `Enc1CalibResultVec` · `Enc1CalibResultVec.__len__()`

20 个关节的电机端编码器标定结果。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class Enc1CalibResultVec: ...

class Enc1CalibResultVec:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints` | `list[Enc1CalibResult]` | — | — | — | 按关节下标排列的标定结果。 |

**适用设备**：WUJI Hand 2

### `Enc2CalibResultVec` · `Enc2CalibResultVec.__len__()`

20 个关节的输出端编码器标定结果。

`len()` 返回 `joints` 的元素个数。

```python Python theme={null}
class Enc2CalibResultVec: ...

class Enc2CalibResultVec:
    def __len__(self) -> int: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints` | `list[Enc2CalibResult]` | — | — | — | 按关节下标排列的标定结果。 |

**适用设备**：WUJI Hand 2


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.