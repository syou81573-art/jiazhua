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

# 错误与故障码

本页列出 WUJI SDK 报告错误的方式与设备故障码：Python 异常，C 状态码与 `wuji_last_error()`，两种语言共用的 SDK 错误类型对照，WUJI Hand 2 与 WUJI Glove 的故障码表，以及查询故障码含义的接口。

本页对应 WUJI SDK `2026.12.7`。

## Python 异常

WUJI SDK 的 Python 接口出错时抛出 `WujiException` 或它的子类 `NodeOfflineError`，没有其他 SDK 异常类，异常对象也不带错误码属性。区分错误类型按异常消息的开头，对照 [SDK 错误类型对照](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#error-kinds)。传入参数的类型不符或整数超出范围时，Python 在调用前抛出内置异常，例如 `TypeError`、`OverflowError`。异步迭代结束时照常抛出 `StopAsyncIteration`。

### `WujiException`

WUJI SDK 的 Python 接口全部错误的基类，继承 `Exception`。

捕获 `WujiException` 即可处理全部 SDK 错误。消息的开头标明错误类型，例如 `Device not found`、`Path not found: <路径>`。WUJI Hand 2 设备方法自己的参数与状态错误也抛出 `WujiException`，消息见各接口的错误说明。

```python Python theme={null}
class WujiException(Exception): ...
```

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import Handedness, SdkManager, WujiException

try:
    hand = SdkManager.instance().connect(
        handedness=Handedness.Right, device_name="right")
except WujiException as e:
    if str(e).startswith("Device not found"):
        print("no right-hand device found")
    else:
        raise
```

### `NodeOfflineError`

目标节点不在设备内部总线上，请求没有发出。继承 `WujiException`。

设备收到请求时立即判定节点离线，不等待超时，重试不会改变结果。检查对应的模块是否接好并通电。C 对应的状态码是 `WUJI_STATUS_ERR_NODE_OFFLINE`。

```python Python theme={null}
class NodeOfflineError(WujiException): ...
```

**适用设备**：全部设备

## C 状态码

WUJI SDK 的 C 函数大多返回 `WujiStatus`。`WUJI_STATUS_OK`（0）表示成功，负值表示出错，出错信息用同一线程上的 `wuji_last_error()` 读取。

| 状态码 | 值 | 含义 |
| - | - | - |
| `WUJI_STATUS_OK` | `0` | 成功。 |
| `WUJI_STATUS_ERR_INVALID_ARG` | `-1` | 参数无效：必填的指针为 `NULL`，取值超出范围，或格式不对。 |
| `WUJI_STATUS_ERR_NOT_INITIALIZED` | `-2` | 保留的状态码，当前版本的函数不返回。 |
| `WUJI_STATUS_ERR_NOT_FOUND` | `-3` | 目标不存在：没有找到设备，资源路径不存在，SDK 参数还没有值，或故障码不在码表里。 |
| `WUJI_STATUS_ERR_TIMEOUT` | `-4` | 等待设备应答超时，包括连接超时与连接后的操作超时。 |
| `WUJI_STATUS_ERR_PROTOCOL` | `-5` | 与设备之间的数据编码或解码失败，或设备的应答不符合预期，例如 WUJI Hand 2 写入控制模式后回读不一致、关节不在线。 |
| `WUJI_STATUS_ERR_DISCONNECTED` | `-6` | 设备没有连接或已经断开，或数据流已经关闭。 |
| `WUJI_STATUS_ERR_BUFFER_TOO_SMALL` | `-7` | 调用方提供的缓冲区太小。带 `needed` 参数的函数会写入所需的字节数（含结尾的 NUL）。 |
| `WUJI_STATUS_ERR_UNSUPPORTED` | `-8` | 当前版本、平台、设备或固件不支持请求的操作，或资源不支持这种访问，例如对只读资源写入。 |
| `WUJI_STATUS_ERR_CANCELLED` | `-9` | 操作被取消，例如标定被调用方取消。 |
| `WUJI_STATUS_ERR_INVALID_DATA` | `-10` | 数据存在但没有通过校验，例如用户数据包损坏、清单无法解析、SHA-256 校验和不符、包内路径不安全或超过大小上限，或设备拒绝了写入的值。 |
| `WUJI_STATUS_ERR_ALGORITHM` | `-11` | 算法报告错误，例如动作重定向的输入关键点无效。详细信息用 `wuji_last_error()` 读取。 |
| `WUJI_STATUS_ERR_NODE_OFFLINE` | `-12` | 目标节点不在设备内部总线上，请求没有发出。重试不会改变结果，检查对应的模块是否接好并通电。 |
| `WUJI_STATUS_ERR_IO` | `-13` | 录制文件的创建、写入、刷新或关闭失败。 |
| `WUJI_STATUS_ERR_SESSION_EXISTS` | `-14` | 设备上已经有一个活动的会话。等那个会话断开，或等设备的心跳超时释放它，再重新连接。 |
| `WUJI_STATUS_ERR_AMBIGUOUS_TARGET` | `-15` | 连接目标匹配到多台设备，`wuji_last_error()` 列出候选序列号。缩小目标范围（例如限定设备类型），或按序列号连接。 |
| `WUJI_STATUS_ERR_BUSY` | `-16` | 请求的资源正被其他操作占用。 |
| `WUJI_STATUS_ERR_STORAGE` | `-17` | 设备存储的读取、写入或保存失败。 |
| `WUJI_STATUS_ERR_INTERNAL` | `-99` | SDK 内部错误，以及没有专门状态码的 SDK 错误类型（见 [SDK 错误类型对照](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#error-kinds)），按 `wuji_last_error()` 的消息区分。 |

### `WujiStatus`

C 函数的返回状态，取值与含义见本节的表格。

```c C theme={null}
enum WujiStatus;
```

**适用设备**：全部设备

### `wuji_last_error()`

返回当前线程上最近一次出错的信息。

出错信息按线程保存，在函数返回非 `WUJI_STATUS_OK` 之后、同一线程调用下一个 `wuji_*` 函数之前读取。返回的指针在同一线程下一次调用 `wuji_*` 函数之前有效，不要释放。订阅回调收到 `WUJI_FRAME_KIND_ERROR` 或 `WUJI_FRAME_KIND_END` 时，在回调里调用 `wuji_last_error()` 读到的是回调线程上的信息。

```c C theme={null}
const char * wuji_last_error(void);
```

**返回**：以 NUL 结尾的 UTF-8 字符串。没有记录错误时返回 `NULL`。

**适用设备**：全部设备

**示例**

```c C theme={null}
struct WujiDevice *dev = NULL;
WujiStatus st = wuji_auto_connect("hand", &dev);
if (st != WUJI_STATUS_OK) {
    const char *msg = wuji_last_error();
    fprintf(stderr, "connect failed (%d): %s\n", st, msg ? msg : "");
}
```

## SDK 错误类型对照

表中每一行是 WUJI SDK 的一种错误类型。Python 抛出的异常消息以「异常消息（开头）」列的文字开头，`{}` 处是具体的值。C 返回「C 状态码」列的状态码，`wuji_last_error()` 读到同样的消息。DeviceMismatch、AmbiguousPath、InvalidPathFormat、SchemaMismatch、ProfileRequired、DependencyNotMet、NoData、InvalidDeviceName、ClockJump、InvalidConfig、UpgradeAlreadyInProgress、TactileCalibrationAlreadyInProgress 这 12 种在 C 里没有专门的状态码，返回 `WUJI_STATUS_ERR_INTERNAL`，只能按消息区分。WUJI Hand 2 设备方法、录制等接口自己的错误不在表中，见各接口的错误说明。

| 异常消息（开头） | Python 异常 | C 状态码 | 什么情况下出现 |
| - | - | - | - |
| `Device not found` | `WujiException` | `WUJI_STATUS_ERR_NOT_FOUND` | 没有找到设备：扫描不到匹配的设备，按序列号或左右手连接时没有匹配项，或按路径访问时没有已连接的设备。 |
| `Found {count} devices, please specify SN to connect. Available: {sns}` | `WujiException` | `WUJI_STATUS_ERR_AMBIGUOUS_TARGET` | 自动连接时发现多台设备。改为按序列号连接。 |
| `Device mismatch: expected {} device, missing resource '{}'` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 当前版本不产生这种错误。C 没有专门的状态码。 |
| `Ambiguous path '{}': multiple devices connected [{}]. Use '/device_name/...' format or operate via WujiDevice handle.` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 通过 `SdkManager` 按路径访问时，路径开头的设备名与已连接的设备都不匹配。路径以设备名开头，写成 `设备名.参数` 或 `设备名/节点.参数`，或改用设备对象访问。C 没有专门的状态码。 |
| `Invalid path format '{}': {}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 资源路径格式不对，例如通过设备对象访问参数时路径为空或以 `/` 开头，或通过 `SdkManager` 按路径访问时路径没有以设备名开头。C 没有专门的状态码。 |
| `Path not found: {}` | `WujiException` | `WUJI_STATUS_ERR_NOT_FOUND` | 资源路径不存在，或当前接口不支持访问。 |
| `Parameter not set: {}` | `WujiException` | `WUJI_STATUS_ERR_NOT_FOUND` | 路径是这台设备合法的 SDK 参数，但参数还没有存储值。 |
| `Schema mismatch at '{}': expected {:#06x}, got {:#06x}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 读写或订阅时期望的数据类型与资源实际的数据类型不一致。C 没有专门的状态码。 |
| `Profile required for '{}': {}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 当前版本不产生这种错误。C 没有专门的状态码。 |
| `Dependency not met for virtual resource '{}': missing '{}'` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | SDK 计算的数据流所依赖的设备数据流或标定数据不存在。C 没有专门的状态码。 |
| `Algorithm error: {}` | `WujiException` | `WUJI_STATUS_ERR_ALGORITHM` | 算法报告错误，例如动作重定向的输入关键点全为 0 或含 NaN、Inf。 |
| `Device disconnected` | `WujiException` | `WUJI_STATUS_ERR_DISCONNECTED` | 设备没有连接或已经断开。 |
| `Connection timeout - please check: 1) Device IP is reachable (same subnet) 2) Device static IP configuration 3) Firewall settings` | `WujiException` | `WUJI_STATUS_ERR_TIMEOUT` | 连接设备时握手超时。检查设备 IP 是否可达（与主机在同一网段）、设备的静态 IP 配置与防火墙设置。 |
| `Operation timeout - device not responding` | `WujiException` | `WUJI_STATUS_ERR_TIMEOUT` | 连接后等待设备应答超时。 |
| `Serialization error` | `WujiException` | `WUJI_STATUS_ERR_PROTOCOL` | 发送前编码数据失败。 |
| `Deserialization error: {}` | `WujiException` | `WUJI_STATUS_ERR_PROTOCOL` | 解析设备的应答或数据帧失败，或设备返回的数据不符合预期的格式。 |
| `No data available` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 非阻塞接收时暂时没有新数据。Python 的 `Subscription.recv()` 在这种情况下返回 `None`，不抛出异常。C 没有专门的状态码。 |
| `Stream closed` | `WujiException` | `WUJI_STATUS_ERR_DISCONNECTED` | 数据流已经关闭，例如订阅关闭后继续接收，或调节输出频率时这条数据流已经没有活动的订阅。 |
| `Unsupported operation: {}` | `WujiException` | `WUJI_STATUS_ERR_UNSUPPORTED` | 当前设备、固件、连接方式或状态不支持请求的操作，消息里写明原因。 |
| `Invalid device name '{}': {}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 连接时给出的设备名为空，或含有 `/`、`.`。C 没有专门的状态码，`wuji_auto_connect()` 返回 `WUJI_STATUS_ERR_INVALID_ARG`。 |
| `Access denied for '{}': resource does not support {} operation` | `WujiException` | `WUJI_STATUS_ERR_UNSUPPORTED` | 资源不支持请求的操作，例如对只读资源写入、订阅不能订阅的资源。 |
| `Client wall clock jumped during sync: utc_delta={utc_delta_us}us, mono_delta={mono_delta_us}us` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 时间同步期间主机的系统时间发生跳变，这次同步无效。C 没有专门的状态码。 |
| `Invalid configuration: {msg}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 配置无效，例如 `ConnectOptions.auto_time_sync_interval_ms` 小于 100，或手部模型文件无法读取。C 没有专门的状态码。 |
| `Invalid data: {msg}` | `WujiException` | `WUJI_STATUS_ERR_INVALID_DATA` | 数据存在但没有通过校验：用户数据包损坏或格式不对，IP 地址或用户编号的格式不对，或设备拒绝了写入的值。 |
| `Internal error: {}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | SDK 内部错误，或设备返回了 SDK 无法归类的错误。 |
| `Upgrade already in progress for device '{}'. Please wait for the current upgrade to complete.` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 同一台设备上已经有固件升级在进行。等当前升级完成。C 没有专门的状态码。 |
| `Tactile calibration already in progress for device '{}'. Please wait for the current calibration to complete.` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 同一台 WUJI Glove 上已经有触觉标定在进行。等当前标定完成。C 没有专门的状态码。 |
| `Execute error [{}] (0x{:04X}): {}` | `WujiException` | `WUJI_STATUS_ERR_INTERNAL` | 执行类操作（例如标定）失败，消息里带操作名与错误码。C 返回 `WUJI_STATUS_ERR_INTERNAL`，标定被取消时返回 `WUJI_STATUS_ERR_CANCELLED`。 |
| `Multiple {} devices found via scan: [{}]. Connect by SN explicitly to disambiguate.` | `WujiException` | `WUJI_STATUS_ERR_AMBIGUOUS_TARGET` | 按左右手连接时匹配到多台设备。限定设备类型，或按序列号连接。 |
| `Session already exists on device (another session is active; disconnect and retry after the heartbeat timeout)` | `WujiException` | `WUJI_STATUS_ERR_SESSION_EXISTS` | 设备上已经有一个活动的会话。断开后等心跳超时再重试。 |
| `Node offline: the target node is not on the bus, so the request was never sent (check that the node is connected and powered; retrying will not help): {msg}` | `NodeOfflineError` | `WUJI_STATUS_ERR_NODE_OFFLINE` | 目标节点不在设备内部总线上，请求没有发出。Python 抛出 `NodeOfflineError`。 |
| `Resource busy: {msg}` | `WujiException` | `WUJI_STATUS_ERR_BUSY` | 请求的资源正被其他操作占用。 |
| `Storage error: {msg}` | `WujiException` | `WUJI_STATUS_ERR_STORAGE` | 设备存储的读取、写入或保存失败。 |
| `Operation timeout: {context}` | `WujiException` | `WUJI_STATUS_ERR_TIMEOUT` | 操作超时，消息里附带需要处理的状态或恢复提示。 |

## 设备故障码

设备故障码是设备上报的 16 位标识，`0` 表示没有活动的故障。每种设备各有一张码表，同一个数值在不同设备上表示不同的故障。记录、显示和反馈故障时把故障码当作不透明的标识，等级与清除方式从查询结果的 `severity` 与 `clear_policy` 读取，不要自行拆解数值的各位。

SDK 日志打印的完整故障码形如 `E-01-06-2102`：第一段区分产品（`01` 为 WUJI Hand 2，`11` 为 WUJI Glove），第二段是上报故障的部件编号，第三段是码表里的故障码。`describe_error()` 接受完整故障码，适用于全部设备。WUJI Hand 2 的关节读数与诊断数据只给出 16 位故障码，用 `WujiHand2.describe_error()` 查询。查不到时说明 SDK 的码表比设备固件旧，向用户显示原始故障码，并提示升级 WUJI SDK。

WUJI Hand 2 的等级（`severity`）：

* `Info`：提示级状态码，关节继续运行，手背状态灯保持当前运行灯效（不触发黄色慢闪）。
* `Warning`：关节继续运行。
* `DeferredStop`：关节停止出力。当前固件的处理与 `ImmediateStop` 相同。
* `ImmediateStop`：关节立即停止出力。
* `Fatal`：关节锁定并停止出力，断电再上电后才能恢复。

停机类故障清除后，关节回到就绪状态，重新使能后才会出力。WUJI Glove 的等级为 `Warning` 与 `Error`，每个码的处理办法见码表。

清除方式（`clear_policy`）：

* `AutoClear`：触发条件消失后自动清除。
* `ManualClear`：触发条件消失后仍然保留，直到调用清除接口或重启设备。WUJI Hand 2 用 `clear_fault()` 清除。WUJI Glove 没有对外的清除接口，重启后清除。
* `NonClearable`：只能重启设备清除，WUJI Hand 2 需要断电再上电。

### `describe_error()` · `wuji_describe_error()`

按完整故障码查询故障的名称、等级、清除方式、说明、原因与处理办法，适用于全部设备。

接受 SDK 日志与终端打印的写法，例如 `E-01-06-2102`、`01-06-2102`，以及 `E-01-06/11-2102` 这种列出多个部件的写法。只查本地码表，不需要连接设备。说明文字默认为英文，Python 结果里的 `desc_zh`、`cause_zh`、`resolution_zh` 是中文。

```python Python theme={null}
def describe_error(full_code: str) -> Optional[ErrorInfo]: ...
```

```c C theme={null}
WujiStatus wuji_describe_error(const char * full_code, struct WujiErrorInfo * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `full_code` | Python：`str` C：`const char *` | — | 必填 | — | 完整故障码，按 SDK 日志打印的写法。 |
| `out`（C） | `struct WujiErrorInfo *` | — | — | — | 调用方提供的 `WujiErrorInfo`，不能为 `NULL`。函数先把它清零再写入。 |

**返回**：Python 返回 [`ErrorInfo`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors#error-info) 字典，故障码不在码表里或格式不对时返回 `None`。C 成功时返回 `WUJI_STATUS_OK`，结果写入 `out`。

**错误**：C 在 `full_code` 或 `out` 为 `NULL`、`full_code` 格式不对时返回 `WUJI_STATUS_ERR_INVALID_ARG`，故障码不在码表里（包括第三段为 `0000`）时返回 `WUJI_STATUS_ERR_NOT_FOUND`。

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import describe_error

info = describe_error("E-01-06-2102")
if info is None:
    print("unknown fault code, update Wuji SDK")
else:
    print(info["name"], info["severity"], info["clear_policy"])
    print(info["resolution"])
```

```c C theme={null}
struct WujiErrorInfo info;
WujiStatus st = wuji_describe_error("E-01-06-2102", &info);
if (st == WUJI_STATUS_OK) {
    printf("%s %s %s\n", info.name, info.severity, info.clear_policy);
} else if (st == WUJI_STATUS_ERR_NOT_FOUND) {
    printf("unknown fault code, update Wuji SDK\n");
}
```

### `WujiHand2.describe_error()` · `wuji_hand_2_describe_error()`

按 16 位故障码查询 WUJI Hand 2 故障的名称、等级、清除方式、说明、原因与处理办法。

Python 为静态方法，两种语言都不需要连接设备。接受 `JointErrorCodeResource.get()` 与 `wuji_hand_2_get_joint_error_code()` 返回的故障码，以及关节诊断数据里的 `error_code_current`。`0` 表示没有活动的故障，不在码表里。

```python Python theme={null}
class WujiHand2:
    @staticmethod
    def describe_error(code: int) -> Optional[ErrorInfo]: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_describe_error(uint16_t code, struct WujiErrorInfo * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `code` | Python：`int` C：`uint16_t` | — | 必填 | 0–65535 | 16 位故障码。 |
| `out`（C） | `struct WujiErrorInfo *` | — | — | — | 调用方提供的 `WujiErrorInfo`，不能为 `NULL`。函数先把它清零再写入。 |

**返回**：Python 返回 [`ErrorInfo`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors#error-info) 字典，故障码为 `0` 或不在码表里时返回 `None`。C 成功时返回 `WUJI_STATUS_OK`，结果写入 `out`。

**错误**：C 在 `out` 为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，故障码为 `0` 或不在码表里时返回 `WUJI_STATUS_ERR_NOT_FOUND`。Python 传入 0–65535 以外的整数时抛出 `OverflowError`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
from wuji_sdk import WujiHand2

info = WujiHand2.describe_error(0x2102)
if info is not None:
    print(info["name"], info["severity"], info["clear_policy"])
```

```c C theme={null}
struct WujiErrorInfo info;
if (wuji_hand_2_describe_error(0x2102, &info) == WUJI_STATUS_OK) {
    printf("%s %s %s\n", info.name, info.severity, info.clear_policy);
}
```

### `ErrorInfo` · `WujiErrorInfo`

一个故障码的说明，由 `describe_error()` 与 `WujiHand2.describe_error()` 返回。

Python 返回普通 `dict`，按键读取，例如 `info["severity"]`。`ErrorInfo` 只用于类型标注，运行时不能从 `wuji_sdk` 导入。C 的字符串字段都是定长、以 NUL 结尾的 UTF-8 字符串。

```python Python theme={null}
class ErrorInfo(TypedDict): ...
```

```c C theme={null}
struct WujiErrorInfo;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `code` | Python：`int` C：`uint16_t` | — | — | 0–65535 | 16 位故障码，与码表一致。 |
| `name` | Python：`str` C：`char[64]` | — | — | — | 故障名称，例如 `Overcurrent`。C 最多 63 字节。 |
| `severity` | Python：`str` C：`char[24]` | — | — | — | 等级。WUJI Hand 2 为 `Info`、`Warning`、`DeferredStop`、`ImmediateStop`、`Fatal` 之一，WUJI Glove 为 `Warning` 或 `Error`。含义见本节开头的说明。 |
| `clear_policy` | Python：`str` C：`char[24]` | — | — | — | 清除方式：`AutoClear`、`ManualClear` 或 `NonClearable`。 |
| `is_test` | Python：`bool` C：`_Bool` | — | — | — | 为真时表示这个码只用于测试注入。 |
| `desc` | Python：`str` C：`char[160]` | — | — | — | 简短说明，英文。 |
| `cause` | Python：`str` C：`char[320]` | — | — | — | 可能的原因，英文。 |
| `resolution` | Python：`str` C：`char[256]` | — | — | — | 处理办法，英文。 |
| `desc_zh`（Python） | `str` | — | — | — | 中文的简短说明。码表没有中文时为空字符串。 |
| `cause_zh`（Python） | `str` | — | — | — | 中文的可能原因。码表没有中文时为空字符串。 |
| `resolution_zh`（Python） | `str` | — | — | — | 中文的处理办法。码表没有中文时为空字符串。 |

**适用设备**：全部设备

### `JointHandle.error_code()` · `JointErrorCodeResource.get()` · `wuji_hand_2_get_joint_error_code()`

读取 WUJI Hand 2 一个关节当前的故障码，`0` 表示没有活动的故障。

每次调用向关节读取一次，阻塞到关节应答。关节同时有多个活动的故障时，按 `Fatal`、`ImmediateStop`、`DeferredStop`、`Warning`、`Info` 的顺序返回等级最高的一个，同关节并发其他 `Warning` 时优先上报实际告警。查询含义用 `WujiHand2.describe_error()`。

```python Python theme={null}
class JointHandle:
    def error_code(self) -> JointErrorCodeResource: ...

class JointErrorCodeResource: ...

class JointErrorCodeResource:
    def get(self) -> int: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_get_joint_error_code(struct WujiDevice * dev, uint8_t joint_index, uint16_t * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `joint_index`（C） | `uint8_t` | — | — | 0–19 | 关节编号，与指令数组的下标相同。 |
| `out`（C） | `uint16_t *` | — | — | — | 成功时写入故障码，出错时不改动。 |

**返回**：Python 的 `JointHandle.error_code()` 返回 `JointErrorCodeResource`，它的 `get()` 返回 `int`。C 成功时返回 `WUJI_STATUS_OK`，故障码写入 `out`。

**错误**：C 在 `dev` 或 `out` 为 `NULL`、`joint_index` 不在 0–19 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，关节没有应答时返回其他错误状态，信息用 `wuji_last_error()` 读取。Python 出错时抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
from wuji_sdk import WujiHand2

code = hand.joint(0).error_code().get()  # hand: a connected WujiHand2
if code != 0:
    info = WujiHand2.describe_error(code)
    print(hex(code), info["name"] if info else "unknown")
```

```c C theme={null}
uint16_t code = 0;
if (wuji_hand_2_get_joint_error_code(dev, 0, &code) == WUJI_STATUS_OK && code != 0) {
    struct WujiErrorInfo info;
    if (wuji_hand_2_describe_error(code, &info) == WUJI_STATUS_OK) {
        printf("joint 0: 0x%04X %s\n", code, info.name);
    }
}
```

## WUJI Hand 2 故障码表

表中的故障码是完整故障码的第三段，也是关节读数与诊断数据里的 16 位故障码。只用于测试注入的码不列出。

| 故障码 | 名称 | 等级 | 清除方式 | 说明 | 原因 | 处理办法 |
| - | - | - | - | - | - | - |
| `0x0002` | `TemperatureApproaching` | `Warning` | `AutoClear` | 温度接近阈值 | 芯片温度 > 90% 上限 | 降低负载，等待冷却 |
| `0x0003` | `Enc1BitRate` | `Warning` | `AutoClear` | 编码器1 bit 标志率偏高 | 编码器芯片报告数据质量可疑帧比例高 | 建议升级固件至最新，确认关节附近无磁性物体。同一关节反复出现或伴随抖动，联系技术支持并报码 |
| `0x0004` | `Enc2BitRate` | `Warning` | `AutoClear` | 编码器2 bit 标志率偏高 | 编码器芯片报告数据质量可疑帧比例高 | 建议升级固件至最新，确认关节附近无磁性物体。同一关节反复出现或伴随抖动，联系技术支持并报码 |
| `0x0005` | `CommCrcRateHigh` | `Warning` | `AutoClear` | 通信 CRC 错误率偏高 | 总线通信帧校验异常比例偏高 | 检查 XT30 供电连接，避免多台设备共用适配器，持续不消或伴随掉线，联系技术支持并报码 |
| `0x0006` | `BusFrameLossHigh` | `Warning` | `AutoClear` | 总线丢帧率偏高 | 总线通信帧格式异常比例偏高 | 检查 XT30 供电连接，避免多台设备共用适配器，持续不消或伴随掉线，联系技术支持并报码 |
| `0x0007` | `Stall` | `Info` | `AutoClear` | 堵转检测 | 电机低速高电流持续 | 抓握或接触物体时可能出现，移除或减小负载后自动清除，空载仍报，联系技术支持并报码 |
| `0x0008` | `Enc1NotCalibrated` | `Warning` | `AutoClear` | 编码器1未校准 | 编码器1方向/零点校准未完成 | 执行编码器校准后自动消除 |
| `0x0009` | `BootConfigUsingDefaults` | `Warning` | `AutoClear` | 启动时使用了出厂默认配置 | 启动时配置校验未通过，已回退默认参数运行 | 重试，如仍报错，请联系技术支持并报码 |
| `0x0010` | `Enc1CalibFailed` | `Warning` | `AutoClear` | 编码器1校准失败 | 编码器1校准过程异常终止 (超时 / 外部故障打断 / 残差超阈值) | 重新执行编码器1校准后自动消除 |
| `0x0011` | `Enc2CalibFailed` | `Warning` | `AutoClear` | 编码器2校准失败 | 编码器2校准过程异常终止 (机械行程不足 / 拟合质量不达标 / 外部故障打断) | 重新执行编码器2校准后自动消除 |
| `0x0012` | `Enc2NotCalibrated` | `Warning` | `AutoClear` | 编码器2未校准 | 编码器2零点/方向校准未完成，关节位置反馈将退回使用编码器1，可能与理论零位存在装配残差 | 执行编码器2校准后自动消除 |
| `0x0013` | `Enc1CrcRate` | `Warning` | `AutoClear` | 编码器1 CRC 错误率偏高 | 编码器 1 通信数据校验异常 | 建议升级固件至最新，确认关节附近无磁性物体。同一关节反复出现或伴随抖动，联系技术支持并报码 |
| `0x0014` | `Enc2CrcRate` | `Warning` | `AutoClear` | 编码器2 CRC 错误率偏高 | 编码器 2 通信数据校验异常 | 建议升级固件至最新，确认关节附近无磁性物体。同一关节反复出现或伴随抖动，联系技术支持并报码 |
| `0x0015` | `MotorParamNotMigrated` | `Warning` | `AutoClear` | 电机参数未更新到本机整定值 | 电机参数尚未更新到本机整定值，当前沿用默认参数运行 | 请联系技术支持并报码 |
| `0x0016` | `Enc1AutocalFailed` | `Warning` | `AutoClear` | 编码器1片内自校准失败 | 片内自校准过程异常终止（转速未达标 / 校准中失速 / 编码器芯片无响应或完成标志超时） | 排除转动受阻因素后重新执行片内自校准，成功后自动消除 |
| `0x0017` | `SoftLimitHit` | `Warning` | `AutoClear` | 关节实际越过软限位 | 软限位开启且关节使能时，关节实际位置越过用户设定的软限位范围 0.01 rad 以上并持续 100 ms，常见于前馈力矩、外力推动或运动冲过头 | 关节回到软限位范围内后自动清除，检查前馈力矩与外部负载，范围设得过窄时重新设置软限位 |
| `0x0081` | `ImuImpactDetected` | `Warning` | `AutoClear` | 检测到疑似碰撞 | 手腕 IMU 检测到三轴合加速度超过 12 g 的瞬时冲击（受 ±16 g 量程限制，数据仅供参考） | 黄灯提示将在 5 秒后自动清除且不影响继续运行，如频繁触发或外观受损请联系技术支持 |
| `0x0082` | `ImuFreefallDetected` | `Warning` | `AutoClear` | 检测到自由落体跌落 | 手腕 IMU 检测到持续失重后的落地事件（受 ±16 g 量程限制，数据仅供参考） | 黄灯提示将在 10 秒后自动清除且不影响继续运行，建议检查整手外观与关节运动，异常请联系技术支持 |
| `0x0091` | `HostLinkLossHigh` | `Warning` | `AutoClear` | 主机连接链路丢包率偏高 | 主机收到的数据流帧序号有较高比例的缺口 | 检查网线与交换机，避免与大流量设备共用网络 |
| `0x0092` | `HostRequestTimeoutHigh` | `Warning` | `AutoClear` | 主机连接请求超时率偏高 | 主机向设备发出的请求有较高比例超时 | 检查网线与交换机，避免与大流量设备共用网络 |
| `0x0093` | `HostFrameDropped` | `Warning` | `AutoClear` | 程序处理不及时，SDK 丢弃了数据帧 | 订阅方回调或读取太慢，SDK 的接收队列已满 | 回调里不做耗时操作，或降低数据流频率 |
| `0x0094` | `DiagnosticsUnsupported` | `Warning` | `AutoClear` | 固件不支持 diagnostics | 设备固件没有提供诊断帧，部件状态与数值不可用 | 执行 wuji firmware update 升级固件 |
| `0x0102` | `IwdgResetDetected` | `Warning` | `ManualClear` | 设备上次异常复位 | 设备上一次运行发生异常并触发保护性复位 | 设备异常，建议重启重试并升级固件，仍无法使用请联系技术支持并报码 |
| `0x1002` | `CommTimeout` | `DeferredStop` | `AutoClear` | 通信超时 | 使能状态下持续 1 秒未收到主控心跳 | 检查总线连接，通信恢复稳定 1 秒后自动清除，需重新使能 |
| `0x1003` | `OverTemperature` | `DeferredStop` | `AutoClear` | 温度超限 | 芯片温度超过安全上限 | 立即停机，等待冷却至安全范围后故障自动清除，需调用 enable() 重新使能 |
| `0x1081` | `JointOffline` | `DeferredStop` | `AutoClear` | 关节离线 | 上电确认期结束后关节没有应答，或运行中关节掉线 | 检查供电，导出日志后联系技术支持 |
| `0x1091` | `HostLinkDown` | `DeferredStop` | `AutoClear` | 主机连接中断 | 心跳超时或会话被设备拒绝 | 检查网线、网络与设备供电，再重新连接 |
| `0x1102` | `PreChargeTimeout` | `DeferredStop` | `ManualClear` | 预充电超时 | DC 母线预充电超过时间限制 | 检查电源/母线电容，清错后重试 |
| `0x1103` | `BusRecoveryFailed` | `DeferredStop` | `ManualClear` | 总线通信恢复失败 | 内部总线通信多次重试后仍未恢复 | 重启设备并升级固件，仍复现请联系技术支持并报码 |
| `0x1104` | `IwdgProtectiveMode` | `DeferredStop` | `ManualClear` | 设备已进入保护模式 | 设备连续异常复位，已进入保护模式并暂停电机输出 | 设备进入保护模式，请升级固件，无法升级请联系技术支持 |
| `0x2002` | `Undervoltage` | `ImmediateStop` | `AutoClear` | 欠压 | DC 母线电压低于下限 | 将供电电压恢复至有效范围后故障自动清除，需调用 enable() 重新使能 |
| `0x2003` | `Overvoltage` | `ImmediateStop` | `AutoClear` | 过压 | DC 母线电压超过上限 | 将母线电压恢复至有效范围后故障自动清除，需调用 enable() 重新使能 |
| `0x2102` | `Overcurrent` | `ImmediateStop` | `ManualClear` | 过流 | 相电流超过保护阈值 | 带载、快速运动或目标跳变时触发属过流保护，请先调整控制参数，清错后重试，未使能即报或一使能即复现，停止使用并联系技术支持报码 |
| `0x2103` | `GateDriverFault` | `ImmediateStop` | `ManualClear` | 栅极驱动故障 | 驱动芯片 nFAULT 引脚触发 | 清错后重试一次，请勿反复重试使能，若复现请联系技术支持并报码 |
| `0x2104` | `AdcSensorFailure` | `ImmediateStop` | `ManualClear` | ADC 传感器故障 | 电流/电压/温度读数 NaN 或 Inf | 清错后重试一次，请勿反复重试使能，若复现请联系技术支持并报码 |
| `0x2105` | `EnableRejectedNoCalib` | `ImmediateStop` | `ManualClear` | 使能被拒（校准未完成） | 请求使能时编码器校准未通过 | 完成编码器校准，或手动清错后重试 |
| `0x2106` | `Enc1CommStuck` | `ImmediateStop` | `ManualClear` | 编码器1通信卡死 | 编码器1通信超时，数据不可靠 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2107` | `Enc2CommStuck` | `ImmediateStop` | `ManualClear` | 编码器2通信卡死 | 编码器2通信超时，数据不可靠 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2108` | `Enc1CrcPersistent` | `ImmediateStop` | `ManualClear` | 编码器1 CRC 持续异常 | 编码器1 CRC 校验持续失败 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2109` | `Enc1BitPersistent` | `ImmediateStop` | `ManualClear` | 编码器1 bit 持续异常 | 编码器1错误位持续置位 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2110` | `Enc2CrcPersistent` | `ImmediateStop` | `ManualClear` | 编码器2 CRC 持续异常 | 编码器2 CRC 校验持续失败 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2111` | `Enc2BitPersistent` | `ImmediateStop` | `ManualClear` | 编码器2 bit 持续异常 | 编码器2错误位持续置位 | 升级固件至最新，清错后重试一次，若复现请联系技术支持并报码 |
| `0x2112` | `FlashEccDoubleError` | `ImmediateStop` | `ManualClear` | Flash ECC 双 bit 错误（持久化数据损坏） | 设备内部存储数据校验异常 | 保留现状并联系技术支持，由技术支持指导重写（过程保持供电稳定），重写后仍复现则返厂 |
| `0x2113` | `UnknownFaultTransition` | `ImmediateStop` | `ManualClear` | 进入故障/严重故障状态，但无具体活跃错误码（保护性默认故障） | 电机进入故障/严重故障状态，但未记录到具体的活跃错误码，通常由保护性默认逻辑在异常状态转换时触发 | 清除错误后可继续运行，若反复出现，请联系技术支持 |
| `0x2114` | `MotorPhaseOpen` | `ImmediateStop` | `ManualClear` | 电机相线开路（PWM 已通电但电流回路无反馈） | 电机通电后未检测到有效相电流反馈 | 断电重启后仅使能该关节复测，一使能即复现则停用，联系技术支持返厂，勿拆手指 |
| `0x2115` | `PhaseCurrentImbalance` | `ImmediateStop` | `ManualClear` | 三相电流不平衡 | 三相电流之和持续偏离零，电流回路异常 | 断电重启后复测，仍复现请联系技术支持并报码，勿拆手指 |
| `0x2116` | `InitAbortClock` | `ImmediateStop` | `ManualClear` | 上次启动在系统时钟阶段中止 | 上一次启动时系统时钟初始化遇到无法恢复的错误，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2117` | `InitAbortPeriph` | `ImmediateStop` | `ManualClear` | 上次启动在外设阶段中止 | 上一次启动时外设初始化遇到无法恢复的错误，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2118` | `InitAbortBus` | `ImmediateStop` | `ManualClear` | 上次启动在总线从站阶段中止 | 上一次启动时总线从站初始化遇到无法恢复的错误，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2119` | `InitAbortSpawn` | `ImmediateStop` | `ManualClear` | 上次启动在任务启动阶段中止 | 上一次启动时任务启动初始化遇到无法恢复的错误，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2120` | `InitAbortUnknown` | `ImmediateStop` | `ManualClear` | 上次启动在未单列错误码的阶段中止 | 上一次启动时初始化遇到无法恢复的错误，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2121` | `InitAbortMotorAdc` | `ImmediateStop` | `ManualClear` | 上次启动在电机 ADC 初始化时中止 | 上一次启动时采样初始化超时，固件中止并复位 | 检查供电后清错观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2122` | `InitAbortMotorEncoderSpi` | `ImmediateStop` | `ManualClear` | 上次启动在编码器初始化时中止 | 上一次启动时编码器通信初始化失败，固件中止并复位 | 清错后观察是否复现，反复出现时导出日志并联系技术支持 |
| `0x2123` | `MitV2EffortModelInvalid` | `ImmediateStop` | `ManualClear` | MIT\_V2 力矩模型无效 | MIT\_V2 力矩模型未就绪或参数无效 | 联系技术支持并报码 |
| `0x2124` | `MitV2GainsUninitialized` | `ImmediateStop` | `ManualClear` | MIT\_V2 增益未显式初始化 | 上电后未写入有效会话增益对，或会话复位尚未完成 | 显式设置两个 MIT\_V2 增益，手动清错后重新使能，明确写入双零允许纯前馈控制 |
| `0x2125` | `MitV2FeedbackInvalid` | `ImmediateStop` | `ManualClear` | MIT\_V2 二编反馈不可用 | 未选择双编码器反馈，二编未激活或未标定，或最新采样无效、超时 | 检查二编及其标定，选择双编码器反馈，手动清错后重新使能 |
| `0x3202` | `MultipleOvercurrent` | `Fatal` | `NonClearable` | 多次过流 | 过流累计 ≥3 次 | 断电重启一次，请勿反复复位，已多次过流保护，重启后请先调整控制参数再重试，未使能即报或一使能即复现，停止使用并联系技术支持报码 |
| `0x3203` | `HardwareDamage` | `Fatal` | `NonClearable` | 硬件严重损坏 | 检测到不可恢复的硬件故障 | 若伴随烧蚀、漏电或焦味，请立即断电，切勿复位或再次上电，保留原件并联系技术支持返厂，无上述现象可断电重启一次，仍复现则返厂 |
| `0x3204` | `InitFailed` | `Fatal` | `NonClearable` | 初始化失败 | 电流校准失败或初始化超时 | 硬件复位，检查编码器/电源 |
| `0x3205` | `SelfCheckFail` | `Fatal` | `NonClearable` | 自检失败 | 自检阶段超时（电压/ADC 异常或活跃错误未清除） | 硬件复位，检查电源/ADC |
| `0x3206` | `CalibPhaseSeqMismatch` | `Fatal` | `NonClearable` | 校准相序与当前相序不一致 | 编码器校准时记录的相序与当前配置的相序不一致（通常是升级或更换配置后未重新校准），该校准数据在新相序下不可用，已在启动时丢弃 | 请联系技术支持，由技术支持远程指导重做整手配置与双编码器校准后再断电复位，反复失败或伴随硬件错误码时返厂 |
| `0x3207` | `InitGateDriverFault` | `Fatal` | `NonClearable` | 驱动芯片故障 | 初始化阶段电机驱动芯片报告硬件错误, 三相输出无法激活 | 硬件复位 |
| `0x3208` | `InitCurrentCalibFailed` | `Fatal` | `NonClearable` | 电流采样自校准失败 | 初始化阶段电流采样偏置自校准失败 (偏置值超出合理范围) | 停止使用，切勿复位或带载复测，请联系技术支持返厂 |
| `0x3209` | `InitCurrentSampleTimeout` | `Fatal` | `NonClearable` | 电流采样链路无响应 | 初始化阶段电流采样定时触发超时, 采样链路无信号返回 | 硬件复位 |
| `0x3210` | `PhaseSeqModelMismatch` | `Fatal` | `NonClearable` | 电机相序配置异常 | 电机相序配置与设备型号不匹配, 出于安全已禁止运行 | 请联系技术支持并报码 |
| `0x3211` | `TransmissionSlip` | `Fatal` | `NonClearable` | 传动打滑（电机侧与关节侧位置不一致） | 电机侧编码器折算到关节侧的位置与关节侧编码器位置的偏离超过 15° 并持续 50 ms：传动环节打滑或失效，电机转动未传递到关节，也可能是任一编码器读数异常 | 断电后检查该关节传动机构，同时出现编码器类告警时先排查编码器。运行时不可清除，重启后重新检测 |

## WUJI Glove 故障码表

表中的故障码是完整故障码的第三段。只用于测试注入的码与尚未启用的预留码不列出。

| 故障码 | 名称 | 等级 | 清除方式 | 说明 | 原因 | 处理办法 |
| - | - | - | - | - | - | - |
| `0x0003` | `EmfConfidenceLow` | `Warning` | `AutoClear` | EMF 信号置信度低 | 该手指的 EMF 信号不符合预期的磁场特征，指尖位姿可能不准。 | 检查附近是否有金属物体或磁场源，然后重试。持续出现时联系技术支持。 |
| `0x0005` | `HandActionSpaceInvalid` | `Warning` | `AutoClear` | 手指位姿超出手部活动空间 | 该手指当前的位置和姿态无法同时满足手部模型的活动范围，跟踪数据可能不准。 | 远离磁场干扰源。位姿回到活动范围内后，告警会自动清除。如果仍未恢复，请重启设备。若重启后告警持续，请检查接收器佩戴位置并重新标定手部模型。 |
| `0x0091` | `HostLinkLossHigh` | `Warning` | `AutoClear` | 主机连接链路丢包率偏高 | 主机收到的数据流帧序号有较高比例的缺口 | 检查网线与交换机，避免与大流量设备共用网络 |
| `0x0094` | `DiagnosticsUnsupported` | `Warning` | `AutoClear` | 固件不支持 diagnostics | 设备固件没有提供诊断帧，部件状态与数值不可用 | 执行 wuji firmware update 升级固件 |
| `0x0102` | `ImuDegraded` | `Warning` | `ManualClear` | IMU 数据降级 | 该 IMU 反复出现读取错误或无效帧，数据可能延迟或缺失。该状态会保持到重启。 | 检查该 IMU 所在部位的线缆连接，然后重启手套。持续出现时联系技术支持。 |
| `0x0202` | `EmfSpatialCalibInvalid` | `Warning` | `NonClearable` | EMF 空间标定无效 | EMF 空间标定无效，指尖位姿退回较低精度。 | 联系技术支持重新标定手套。 |
| `0x2002` | `ImuOffline` | `Error` | `AutoClear` | IMU 离线 | IMU 运行期间持续未返回有效数据。 | 关闭手套电源后，重新插接受影响的 IMU 排线。若问题再次出现，请联系技术支持。 |
| `0x2091` | `HostLinkDown` | `Error` | `AutoClear` | 主机连接中断 | 心跳超时或会话被设备拒绝 | 检查网线、网络与设备供电，再重新连接 |
| `0x2202` | `ImuInitFailed` | `Error` | `NonClearable` | IMU 初始化失败 | 该 IMU 启动时初始化失败，数据不可用。 | 重启手套。仍复现时联系技术支持。 |
| `0x2203` | `EmfCalibMissing` | `Error` | `NonClearable` | EMF 标定数据缺失 | EMF 标定数据缺失，指尖位姿不可用。 | 联系技术支持标定手套。 |
| `0x2204` | `EmfCalibCorrupt` | `Error` | `NonClearable` | EMF 标定数据损坏 | EMF 标定数据完整性校验失败，指尖位姿不可信。 | 联系技术支持重新标定手套。 |
| `0x2205` | `EmfTxCoilOpen` | `Error` | `NonClearable` | EMF 发射线圈开路 | 该 EMF 发射轴的反馈电流持续过低，说明发射线圈开路或连线脱落，该轴已被关断。指尖位姿不可信。 | 重启手套。仍复现时联系技术支持。 |
| `0x2207` | `EmfDacFailed` | `Error` | `NonClearable` | EMF 发射 DAC 故障 | 无法与 EMF 发射 DAC 通讯，三轴发射全部停止，指尖位姿不可用。 | 重启手套。仍复现时联系技术支持。 |
| `0x2208` | `EmfAdcFailed` | `Error` | `NonClearable` | EMF 接收 ADC 故障 | 无法与该手指的 EMF 接收 ADC 通讯，该手指的指尖位姿不可用。 | 重启手套。仍复现时联系技术支持。 |
| `0x2209` | `SpiFlashFailed` | `Error` | `NonClearable` | SPI Flash 故障 | 与板上 SPI Flash 通讯失败，存放在其中的数据不可用。 | 重启手套。仍复现时联系技术支持。 |
| `0x2210` | `HardwareFault` | `Error` | `NonClearable` | 内部硬件故障 | 设备检测到未分类的硬件异常，部分数据可能不可用。 | 重启手套。无法恢复时联系技术支持。 |


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.