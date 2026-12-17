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

# 通用数据类型

本页列出多种设备共用的数据类型与取值：帧头、三维向量、四元数、IMU 数据与硬件版本，发现与连接用到的设备类型、左右手、传输方式与连接选项，资源描述，C 的设备、订阅与发布句柄和订阅回调，录制用到的句柄、回调与统计，以及 SDK 用户与用户数据报告。每个条目给出 Python 与 C 的定义和字段说明。只属于一种设备的类型见 [WUJI Hand 2 数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md)与 [WUJI Glove 数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-glove-types.md)，C 状态码与故障码说明见[错误与故障码](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md)。

本页对应 WUJI SDK `2026.12.7`。

## 帧与几何量

设备数据流的每一帧都以帧头 `FrameHeader` 开头。三维向量与四元数用于 IMU 数据和位姿，单位由包含它们的字段决定。

### `FrameHeader` · `WujiFrameHeader`

带时间戳数据的公共帧头，记录帧序号、时间戳与坐标系名称。Python 可以用 `FrameHeader(seq, timestamp_us, frame_id="")` 构造。

设备产生的帧，时间戳取设备时钟。连接设备时，SDK 把设备时钟与主机的系统时间（UTC）同步，连接期间按 `ConnectOptions.auto_time_sync_interval_ms` 周期校准，所以 `timestamp_us` 是自 Unix 纪元起的微秒数，可以直接与主机时间比较。SDK 由设备数据计算出的数据流（例如 WUJI Glove 的手部关节角）沿用源数据帧的时间戳。WUJI Hand 2 整机诊断 `diagnostics` 的帧头例外，`timestamp_us` 是主机生成这一帧的时间，`frame_id` 为空。

```python Python theme={null}
class FrameHeader: ...

class FrameHeader:
    def __init__(self, seq: int, timestamp_us: int, frame_id: str='') -> None: ...
```

```c C theme={null}
struct WujiFrameHeader;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `seq` | Python：`int` C：`uint32_t` | — | — | — | 帧序号。同一条数据流里按帧的产生顺序递增，不同数据流的序号相互独立。 |
| `timestamp_us` | Python：`int` C：`uint64_t` | µs | — | — | 帧的时间戳，取与主机同步后的设备时钟，为自 Unix 纪元（UTC）起的微秒数。 |
| `frame_id` | Python：`str` C：`char[32]` | — | — | — | 数据所在坐标系的名称，例如 `l_wrist`、`r_wrist`，可以为空。C 为以 NUL 结尾的 UTF-8 字符串，最多 31 字节，超出部分截断。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `Vector3F64` · `WujiVector3F64`

三维向量，三个分量都是 64 位浮点数。单位由包含它的字段决定，例如 `ImuData.angular_velocity` 为 rad/s。Python 可以用 `Vector3F64(x, y, z)` 构造。

```python Python theme={null}
class Vector3F64: ...

class Vector3F64:
    def __init__(self, x: float, y: float, z: float) -> None: ...
```

```c C theme={null}
struct WujiVector3F64;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `x` | Python：`float` C：`double` | — | — | — | X 分量。 |
| `y` | Python：`float` C：`double` | — | — | — | Y 分量。 |
| `z` | Python：`float` C：`double` | — | — | — | Z 分量。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `Quaternion` · `WujiQuaternionF64`

表示三维姿态的四元数，分量顺序为 x、y、z、w，w 为实部。(0, 0, 0, 1) 表示没有旋转。Python 可以用 `Quaternion(x, y, z, w)` 构造。

分量顺序与 ROS 的 `geometry_msgs/Quaternion` 相同。Python 的 `Quaternion` 一律使用 64 位浮点数，设备上报 32 位浮点数时 SDK 自动转换。C 按精度分为两个结构体，`WujiQuaternionF64` 用于 `WujiImuData`，[`WujiQuaternionF32`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#quaternion-f32) 用于 WUJI Glove 的位姿。

```python Python theme={null}
class Quaternion: ...

class Quaternion:
    def __init__(self, x: float, y: float, z: float, w: float) -> None: ...
```

```c C theme={null}
struct WujiQuaternionF64;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `x` | Python：`float` C：`double` | — | — | — | 虚部的 x 分量。 |
| `y` | Python：`float` C：`double` | — | — | — | 虚部的 y 分量。 |
| `z` | Python：`float` C：`double` | — | — | — | 虚部的 z 分量。 |
| `w` | Python：`float` C：`double` | — | — | — | 实部。 |

**适用设备**：WUJI Hand 2、WUJI Glove

**示例**

```python Python theme={null}
from wuji_sdk import Quaternion

identity = Quaternion(0.0, 0.0, 0.0, 1.0)  # x, y, z, w
```

### `WujiQuaternionF32`

32 位浮点精度的四元数，分量顺序与含义同 [`WujiQuaternionF64`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#quaternion)，用于 WUJI Glove 的位姿 `WujiPose` 与坐标变换 `WujiFrameTransform`。Python 统一使用 `Quaternion`。

```c C theme={null}
struct WujiQuaternionF32;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `x` | `float` | — | — | — | 虚部的 x 分量。 |
| `y` | `float` | — | — | — | 虚部的 y 分量。 |
| `z` | `float` | — | — | — | 虚部的 z 分量。 |
| `w` | `float` | — | — | — | 实部。 |

**适用设备**：WUJI Glove

### `ImuData` · `WujiImuData`

一帧 IMU 数据：姿态、角速度、线加速度及各自的协方差，字段与 ROS 的 `sensor_msgs/Imu` 相同。

只含原始测量的数据流（WUJI Hand 2 的 `imu`、WUJI Glove 的 `imu_raw/*`）不提供姿态，`orientation` 为 (0, 0, 0, 1)，`orientation_covariance` 的第一个元素为 -1。WUJI Glove 的 `imu_data/*` 由 SDK 融合角速度与线加速度算出姿态，`orientation_covariance` 的第一个元素为 0。Python 的 `ImuData.raw(header, angular_velocity, linear_acceleration)` 按原始测量的写法构造一帧：姿态为 (0, 0, 0, 1)，`orientation_covariance` 的第一个元素为 -1，其余协方差为 0。

```python Python theme={null}
class ImuData: ...

class ImuData:
    @staticmethod
    def raw(header: FrameHeader, angular_velocity: Vector3F64, linear_acceleration: Vector3F64) -> 'ImuData': ...
```

```c C theme={null}
struct WujiImuData;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `header` | Python：`FrameHeader` C：`struct WujiFrameHeader` | — | — | — | 帧头。 |
| `orientation` | Python：`Quaternion` C：`struct WujiQuaternionF64` | — | — | — | 姿态四元数。不提供姿态时为 (0, 0, 0, 1)。 |
| `orientation_covariance` | Python：`list[float]` C：`double[9]` | — | — | — | 姿态协方差，3 × 3 矩阵按行展开的 9 个元素。第一个元素为 -1 表示没有姿态数据。 |
| `angular_velocity` | Python：`Vector3F64` C：`struct WujiVector3F64` | rad/s | — | — | 三轴角速度。 |
| `angular_velocity_covariance` | Python：`list[float]` C：`double[9]` | — | — | — | 角速度协方差，3 × 3 矩阵按行展开的 9 个元素。当前设备不提供，9 个元素都为 0。 |
| `linear_acceleration` | Python：`Vector3F64` C：`struct WujiVector3F64` | m/s² | — | — | 三轴线加速度，包含重力加速度。 |
| `linear_acceleration_covariance` | Python：`list[float]` C：`double[9]` | — | — | — | 线加速度协方差，3 × 3 矩阵按行展开的 9 个元素。当前设备不提供，9 个元素都为 0。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `WujiImuDataSubCallback()`

带类型的 IMU 订阅回调，`wuji_hand_2_subscribe_imu()`、`wuji_glove_subscribe_imu_*()` 与 `wuji_glove_subscribe_imu_data_*()` 每收到一帧调用一次。

只有 `kind` 为 `WUJI_FRAME_KIND_OK` 时 `frame` 非空。`frame` 指向的数据只在回调执行期间有效，需要保留的字段在回调里复制。线程约束与 [`WujiSubCallback`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#sub-callback) 相同。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiImuData *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 帧类型，取值见 [`WujiFrameKind`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#frame-kind)。 |
| `frame`（C） | `const struct WujiImuData *` | — | — | — | 本帧的 IMU 数据。只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时非空。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：WUJI Hand 2、WUJI Glove

### `HwVersion` · `WujiHwVersion`

硬件版本号，格式为主版本.次版本.修订号。三个字段全为 0 表示出厂时没有写入硬件版本。

```python Python theme={null}
class HwVersion: ...

class HwVersion:
    def __init__(self, major: int, minor: int, patch: int) -> None: ...
```

```c C theme={null}
struct WujiHwVersion;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `major` | Python：`int` C：`uint8_t` | — | — | 0–255 | 主版本号。 |
| `minor` | Python：`int` C：`uint8_t` | — | — | 0–255 | 次版本号。 |
| `patch` | Python：`int` C：`uint8_t` | — | — | 0–255 | 修订号。 |

**适用设备**：WUJI Hand 2、WUJI Glove

## 发现与连接

扫描结果、已连接设备的信息与连接参数用到的类型和取值。扫描与连接接口见[设备发现与连接接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)。

### `DeviceType` · `WujiDeviceType`

设备类型，扫描时即可得到。

扫描时没有上报类型的设备，以及这一版 SDK 不认识的设备类型，取值为未知。

```python Python theme={null}
class DeviceType: ...
```

```c C theme={null}
enum WujiDeviceType;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| `Unknown` | `WUJI_DEVICE_TYPE_UNKNOWN` | `0` | 未知，或这一版 SDK 不认识的设备类型。 |
| `WujiGlove` | `WUJI_DEVICE_TYPE_WUJI_GLOVE` | `1` | WUJI Glove。 |
| `WujiHand2` | `WUJI_DEVICE_TYPE_WUJI_HAND_2` | `2` | WUJI Hand 2。 |

**适用设备**：全部设备

### `Handedness` · `WujiHandedness`

设备的左右手。

Python 的 `Handedness` 只有 `Left`、`Right` 两个成员，无法判断左右手时 `DiscoveredDevice.handedness` 与 `DeviceInfo.handedness` 为 `None`。C 的 `WujiHandedness` 多一个 `WUJI_HANDEDNESS_UNKNOWN`，只出现在 `wuji_dev_handedness()` 与 `WujiDiscoveredDevice.handedness` 的结果里，传给需要左右手参数的函数时返回 `WUJI_STATUS_ERR_INVALID_ARG`。WUJI Hand 2 与 WUJI Glove 的 `handedness().get()` 均返回字符串 `"left"` 或 `"right"`。`str(Handedness.Left)` 为 `"left"`，`str(Handedness.Right)` 为 `"right"`，可以与这两个字符串直接比较。WUJI Hand 2 固件里的左右手编码为 `1` 左手、`2` 右手、`0` 不区分左右手，`handedness().get()` 读到 `1`、`2` 以外的值时，Python 抛出 `WujiException`，C 的 `wuji_hand_2_get_handedness()` 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

```python Python theme={null}
class Handedness: ...
```

```c C theme={null}
enum WujiHandedness;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| `Left` | `WUJI_HANDEDNESS_LEFT` | `0` | 左手。 |
| `Right` | `WUJI_HANDEDNESS_RIGHT` | `1` | 右手。 |
| — | `WUJI_HANDEDNESS_UNKNOWN` | `2` | 无法判断左右手。只出现在查询结果里，不能作为参数传入。 |

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

for dev in SdkManager.instance().scan():
    side = str(dev.handedness) if dev.handedness is not None else "unknown"
    print(dev.sn, side)
```

### `TransportType` · `WujiTransportType`

发现设备时使用的传输方式。

```python Python theme={null}
class TransportType: ...
```

```c C theme={null}
enum WujiTransportType;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| `Udp` | `WUJI_TRANSPORT_TYPE_UDP` | `0` | 经以太网（UDP）连接。 |
| `Usb` | `WUJI_TRANSPORT_TYPE_USB` | `1` | 经 USB 连接。 |
| — | `WUJI_TRANSPORT_TYPE_ZENOH` | `2` | 经 Zenoh 协议访问的设备。 |

**适用设备**：全部设备

### `DiscoveredDevice` · `WujiDiscoveredDevice`

扫描得到的一台设备。Python 由 `SdkManager.scan()` 返回，C 由 `wuji_scan_devices()` 返回，数组用 `wuji_discovered_device_free()` 释放。

```python Python theme={null}
class DiscoveredDevice: ...
```

```c C theme={null}
struct WujiDiscoveredDevice;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `sn`（Python） | `str` | — | — | — | 序列号。 |
| `port`（Python） | `Optional[str]` | — | — | — | USB 端口。没有经 USB 发现时为 `None`。 |
| `ip`（Python） | `Optional[str]` | — | — | — | IP 地址。没有经 UDP 发现时为 `None`。 |
| `firmware_version` | Python：`str` C：`char[32]` | — | — | — | 扫描应答里上报的固件版本，格式为 `major.minor.patch`。设备没有上报时为空字符串。C 最多 31 字节。 |
| `address` | Python：`str` C：`char[64]` | — | — | — | 设备的完整地址，按地址连接时使用这个值。C 最多 63 字节。 |
| `transport_type`（Python） | `TransportType` | — | — | — | 传输方式。 |
| `device_type`（Python） | `DeviceType` | — | — | — | 设备类型。扫描时没有上报类型时为 `DeviceType.Unknown`。 |
| `handedness` | Python：`Optional[Handedness]` C：`uint8_t` | — | — | — | 左右手。无法判断时 Python 为 `None`，C 为 `WUJI_HANDEDNESS_UNKNOWN`。C 的取值是 `WUJI_HANDEDNESS_*` 常量之一。 |
| `serial_number`（C） | `char[64]` | — | — | — | 序列号，最多 63 字节。 |
| `model`（C） | `char[32]` | — | — | — | 设备类型名称：`"WujiGlove"`、`"WujiHand2"` 或 `"Unknown"`，最多 31 字节。 |
| `device_id`（C） | `WujiDeviceType` | — | — | — | 设备类型，与 `WUJI_DEVICE_TYPE_*` 常量比较。扫描时没有上报类型时为 `WUJI_DEVICE_TYPE_UNKNOWN`。 |
| `transport`（C） | `WujiTransportType` | — | — | — | 传输方式。 |

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import DeviceType, SdkManager

for dev in SdkManager.instance().scan(device_type=DeviceType.WujiHand2):
    print(dev.sn, dev.address, dev.transport_type, dev.firmware_version)
```

### `WujiDiscovered`

旧版扫描函数 `wuji_scan()` 返回的设备信息，没有左右手与固件版本字段。

```c C theme={null}
struct WujiDiscovered;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `serial_number` | `char[64]` | — | — | — | 序列号，最多 63 字节。 |
| `model` | `char[32]` | — | — | — | 设备类型名称：`"WujiGlove"`、`"WujiHand2"` 或 `"Unknown"`，最多 31 字节。 |
| `device_id` | `WujiDeviceType` | — | — | — | 设备类型，与 `WUJI_DEVICE_TYPE_*` 常量比较。 |
| `transport` | `WujiTransportType` | — | — | — | 传输方式。 |
| `address` | `char[64]` | — | — | — | 设备的完整地址，最多 63 字节。 |

**适用设备**：全部设备

> [!WARNING]
>
> **已弃用**：改用 `WujiDiscoveredDevice` 与 `wuji_scan_devices()`。`WujiDiscovered` 与 `wuji_scan()` 将在 2027.1 版本移除。

### `DeviceInfo`

已连接设备的基本信息，由设备对象的 `info` 属性返回。

```python Python theme={null}
class DeviceInfo: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `serial_number` | `str` | — | — | — | 序列号。 |
| `firmware_version` | `str` | — | — | — | 固件版本。 |
| `handedness` | `Optional[Handedness]` | — | — | — | 左右手。无法判断时为 `None`。 |

**适用设备**：全部设备

### `ConnectOptions` · `WujiConnectOptions`

连接设备时的超时、重试、多实例共享与时间同步设置。Python 用 `ConnectOptions(...)` 构造，C 先用 `wuji_connect_options_default()` 取默认值再修改字段。

连接阶段的总等待时间为 `timeout_ms × (retry_count + 1)`。`auto_time_sync_interval_ms` 只控制连接之后的周期校准，连接时的第一次时间同步不受这个字段影响。

```python Python theme={null}
class ConnectOptions: ...

class ConnectOptions:
    def __init__(self, timeout_ms: int=1000, retry_count: int=3, enable_bridge: bool=True, auto_time_sync_interval_ms: Optional[int]=30000) -> None: ...
```

```c C theme={null}
struct WujiConnectOptions;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `timeout_ms` | Python：`int` C：`uint32_t` | ms | `1000` | 0–65535 | 每次发送后等待应答的时间。C 传入大于 65535 的值时按 65535 处理。 |
| `retry_count` | Python：`int` C：`uint32_t` | — | `3` | 0–65535 | 连接时没有收到应答的重发次数。C 传入大于 65535 的值时按 65535 处理。 |
| `enable_bridge` | Python：`bool` C：`_Bool` | — | Python 为 `True`，C 为 `true` | — | 是否允许多个 SDK 实例同时连接同一台设备。设为 `False`（C 为 `false`）时，本实例不把设备共享给其他实例，直连失败后也不尝试经其他实例连接。 |
| `auto_time_sync_interval_ms` | Python：`Optional[int]` C：`uint64_t` | ms | `30000` | ≥ 100 | 连接期间自动校准设备时钟的周期。Python 传 `None` 关闭周期校准。小于 100 时连接报错。 |
| `auto_time_sync_interval_enabled`（C） | `_Bool` | — | `true` | — | 为 `false` 时关闭周期校准，相当于 Python 的 `auto_time_sync_interval_ms=None`。 |

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import ConnectOptions, Handedness, SdkManager

options = ConnectOptions(timeout_ms=2000, retry_count=1)
hand = SdkManager.instance().connect(
    handedness=Handedness.Right, device_name="right", options=options)
```

```c C theme={null}
struct WujiConnectTarget target = {0};
target.kind = WUJI_CONNECT_TARGET_KIND_HANDEDNESS;
target.handedness = WUJI_HANDEDNESS_RIGHT;

struct WujiConnectOptions opts = wuji_connect_options_default();
opts.timeout_ms = 2000;
opts.retry_count = 1;

struct WujiDevice *dev = NULL;
WujiStatus st = wuji_connect(&target, "right", &opts, &dev);
```

### `WujiConnectTarget`

C 的连接目标：按序列号、地址或左右手选择要连接的设备，传给 `wuji_connect()`。

按左右手连接时，SDK 扫描一次并连接唯一匹配的设备。匹配到多台时返回 `WUJI_STATUS_ERR_AMBIGUOUS_TARGET`，`wuji_last_error()` 列出候选序列号。

```c C theme={null}
struct WujiConnectTarget;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind` | `uint8_t` | — | — | 0–2 | 连接方式：`WUJI_CONNECT_TARGET_KIND_SN`（`0`，按序列号）、`WUJI_CONNECT_TARGET_KIND_ADDR`（`1`，按地址）或 `WUJI_CONNECT_TARGET_KIND_HANDEDNESS`（`2`，按左右手）。其他值使 `wuji_connect()` 返回 `WUJI_STATUS_ERR_INVALID_ARG`。 |
| `value` | `const char *` | — | — | — | 按序列号或地址连接时，为以 NUL 结尾的序列号或地址。按左右手连接时必须为 `NULL`。 |
| `handedness` | `uint8_t` | — | — | — | `WUJI_HANDEDNESS_LEFT` 或 `WUJI_HANDEDNESS_RIGHT`，只在按左右手连接时读取。 |
| `device_type` | `const uint8_t *` | — | — | — | 指向一个 `WUJI_DEVICE_TYPE_*` 值，只连接这一类型的设备。`NULL` 表示不限类型。只在按左右手连接时读取。 |

**适用设备**：全部设备

### `WujiInitOptions`

`wuji_init()` 的初始化选项。

```c C theme={null}
struct WujiInitOptions;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `log_level` | `int32_t` | — | — | 0–5 | SDK 日志级别：`0` 关闭，`1` Error，`2` Warn，`3` Info，`4` Debug，`5` 及其他值为 Trace。向 `wuji_init()` 传 `NULL` 时为 Info。只有进程里第一次调用 `wuji_init()` 时传入的选项生效。 |

**适用设备**：全部设备

## 资源描述

列举设备资源、参数与话题时返回的描述。按路径读写与订阅见[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)。

### `Resource`

一个设备资源的路径与支持的操作，由设备对象的 `resources()` 返回。

```python Python theme={null}
class Resource: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | `str` | — | — | — | 资源路径。 |
| `can_get` | `bool` | — | — | — | 支持读取（get）。 |
| `can_set` | `bool` | — | — | — | 支持写入（set）。 |
| `can_sub` | `bool` | — | — | — | 支持订阅（subscribe）。 |
| `can_pub` | `bool` | — | — | — | 支持发布（publish）。 |
| `can_exec` | `bool` | — | — | — | 支持执行（execute）。 |

**适用设备**：全部设备

### `Param` · `WujiParam`

一个可读写参数的路径与访问权限。Python 由设备对象的 `params()` 返回，C 由 `wuji_dev_list_params()` 返回，数组用 `wuji_param_array_free()` 释放。

```python Python theme={null}
class Param: ...
```

```c C theme={null}
struct WujiParam;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | — | — | 参数路径，层级之间用 `.` 分隔，可以直接传给 `get()`、`set()`。 |
| `can_get`（Python） | `bool` | — | — | — | 可以读取。 |
| `can_set`（Python） | `bool` | — | — | — | 可以写入。 |
| `readable`（C） | `uint8_t` | — | — | — | 非 0 表示可以读取。 |
| `writable`（C） | `uint8_t` | — | — | — | 非 0 表示可以写入。 |

**适用设备**：全部设备

### `Topic` · `WujiTopic`

一个话题（数据流）的路径。Python 由设备对象的 `topics()` 返回，C 由 `wuji_dev_list_topics()` 与 `wuji_list_global_topics()` 返回，数组用 `wuji_topic_array_free()` 释放。

```python Python theme={null}
class Topic: ...
```

```c C theme={null}
struct WujiTopic;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | — | — | 话题路径，层级之间用 `/` 分隔，可以直接传给 `subscribe()`、`publish()`。 |
| `can_sub`（Python） | `bool` | — | — | — | 可以订阅。 |
| `can_pub`（Python） | `bool` | — | — | — | 可以发布。 |
| `scope`（C） | `WujiResourceScope` | — | — | — | 话题范围，取值见 [`WujiResourceScope`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#resource-scope)。 |

**适用设备**：全部设备

### `WujiResourceScope`

C 话题的范围。

```c C theme={null}
enum WujiResourceScope;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| — | `WUJI_RESOURCE_SCOPE_DEVICE` | `0` | 属于一台设备的话题，由 `wuji_dev_list_topics()` 列出。 |
| — | `WUJI_RESOURCE_SCOPE_GLOBAL` | `1` | 跨设备的全局话题，例如 `tf`、`tf_static`，由 `wuji_list_global_topics()` 列出。 |

**适用设备**：全部设备

### `NodeInfo`

设备上一个节点的路径，由设备对象的 `nodes()` 返回。节点是设备协议里资源的分组层级。

```python Python theme={null}
class NodeInfo: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | `str` | — | — | — | 节点路径。 |

**适用设备**：全部设备

## C 句柄与订阅回调

WUJI SDK 的 C 接口用不透明句柄表示已连接的设备、订阅与发布。句柄的释放规则见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#memory)，回调的线程约束见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。

### `WujiDevice`

C 设备句柄，由 `wuji_connect()` 等连接函数返回。`wuji_dev_disconnect()` 只断开连接，`wuji_dev_release()` 只释放句柄，两步都要调用。Python 的设备对象见[设备发现与连接接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)。

```c C theme={null}
typedef struct WujiDevice WujiDevice;
```

**适用设备**：全部设备

### `WujiSub`

C 订阅句柄，由 `wuji_sub_open()` 与各设备的 `*_subscribe_*()` 函数返回，用 `wuji_sub_close()` 关闭。Python 的订阅对象见[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)。

```c C theme={null}
typedef struct WujiSub WujiSub;
```

**适用设备**：全部设备

### `WujiPub`

C 发布句柄，由 `wuji_pub_open()` 返回，用 `wuji_pub_close()` 关闭。Python 的发布对象见[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)。

```c C theme={null}
typedef struct WujiPub WujiPub;
```

**适用设备**：全部设备

### `WujiFrameKind`

C 订阅回调与录制回调收到的帧类型。

```c C theme={null}
enum WujiFrameKind;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| — | `WUJI_FRAME_KIND_OK` | `0` | 正常数据帧，数据指针非空。 |
| — | `WUJI_FRAME_KIND_LAG` | `1` | 回调处理过慢，SDK 跳过了一部分帧。`lag_count` 为跳过的帧数，数据流继续。 |
| — | `WUJI_FRAME_KIND_END` | `2` | 数据流结束，例如订阅被关闭或设备断开。之后不再调用回调。 |
| — | `WUJI_FRAME_KIND_ERROR` | `3` | 数据流出错结束，之后不再调用回调。出错信息在回调里调用 `wuji_last_error()` 读取，录制回调从 `error_message` 参数读取。 |

**适用设备**：全部设备

### `WujiSubCallback()`

通用订阅回调，`wuji_sub_open()` 每收到一帧调用一次，收到 `WUJI_FRAME_KIND_LAG` 时也调用。

回调在每个订阅专属的 SDK 线程上执行。同一订阅的回调按顺序逐次调用，不同订阅的回调可能并发，共享的状态要自行加锁。回调阻塞会让这条数据流积压，并以 `WUJI_FRAME_KIND_LAG` 通知。回调里可以调用其他 `wuji_*` 函数，但不能对同一订阅调用 `wuji_sub_close()`，否则会死锁。数据流以 `WUJI_FRAME_KIND_END` 或 `WUJI_FRAME_KIND_ERROR` 结束，之后不再调用回调。

```c C theme={null}
typedef void (*)(WujiFrameKind, const uint8_t *, size_t, uint64_t, uint64_t, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 帧类型，取值见 [`WujiFrameKind`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#frame-kind)。 |
| `data`（C） | `const uint8_t *` | — | — | — | 本帧的原始字节，只在回调执行期间有效。`kind` 为 `WUJI_FRAME_KIND_OK` 以外的值时为 `NULL`。 |
| `len`（C） | `size_t` | B | — | — | `data` 的字节数。 |
| `timestamp_us`（C） | `uint64_t` | µs | — | — | 当前版本恒为 0。帧的时间戳在数据里的帧头 `FrameHeader.timestamp_us`，带类型的订阅回调收到的结构体里直接可读。 |
| `lag_count`（C） | `uint64_t` | — | — | — | `kind` 为 `WUJI_FRAME_KIND_LAG` 时为跳过的帧数，其他情况为 0。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：全部设备

## 录制

MCAP 录制用到的 C 句柄、选项与回调，以及录制状态和质量统计。录制接口见[录制接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md)。

### `WujiRecordingHandle`

C 录制会话句柄，由 `wuji_topic_recorder_start()` 返回。用 `wuji_recording_handle_stop()` 停止并取得汇总，用 `wuji_recording_handle_free()` 释放，释放时会话仍在录制则先停止。

```c C theme={null}
typedef struct WujiRecordingHandle WujiRecordingHandle;
```

**适用设备**：全部设备

### `WujiTopicRecorder`

C 录制配置句柄，由 `wuji_topic_recorder_create()` 创建，用 `wuji_topic_recorder_record()` 登记要录制的话题，用 `wuji_topic_recorder_free()` 释放。释放配置不影响已经开始的录制。

```c C theme={null}
typedef struct WujiTopicRecorder WujiTopicRecorder;
```

**适用设备**：全部设备

### `WujiRecordingSubscription`

C 录制监视句柄，由 `wuji_recording_handle_watch_status()`、`wuji_recording_handle_watch_metrics()` 与 `wuji_recording_handle_watch_alerts()` 返回，用 `wuji_recording_subscription_close()` 关闭。会话停止或释放后仍要关闭。

```c C theme={null}
typedef struct WujiRecordingSubscription WujiRecordingSubscription;
```

**适用设备**：全部设备

### `WujiRecordingOptions`

C 录制选项，传给 `wuji_topic_recorder_create()`。传 `NULL` 时为 LZ4 压缩、4 MiB 分块。

```c C theme={null}
struct WujiRecordingOptions;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `compression` | `int32_t` | — | — | — | 压缩方式，取值见 [`WujiRecordingCompression`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-compression)。 |
| `chunk_size` | `size_t` | B | — | — | 分块的目标大小（压缩前）。为 0 时取 4 MiB。 |

**适用设备**：全部设备

### `WujiRecordingCompression`

录制文件的压缩方式。

```c C theme={null}
enum WujiRecordingCompression;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| — | `WUJI_RECORDING_COMPRESSION_LZ4` | `0` | LZ4 压缩。 |
| — | `WUJI_RECORDING_COMPRESSION_ZSTD` | `1` | Zstandard 压缩。 |
| — | `WUJI_RECORDING_COMPRESSION_NONE` | `2` | 不压缩。 |

**适用设备**：全部设备

### `WujiRecordingState`

录制会话的状态。

```c C theme={null}
enum WujiRecordingState;
```

**取值**

| Python | C | 值 | 说明 |
| - | - | - | - |
| — | `WUJI_RECORDING_STATE_RECORDING` | `0` | 正在录制。 |
| — | `WUJI_RECORDING_STATE_PAUSED` | `1` | 已暂停。 |

**适用设备**：全部设备

### `RecordingStatus` · `WujiRecordingStatus`

录制会话的实时状态。

```python Python theme={null}
class RecordingStatus: ...
```

```c C theme={null}
struct WujiRecordingStatus;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `state` | Python：`str` C：`enum WujiRecordingState` | — | — | — | 当前状态。Python 为 `"recording"` 或 `"paused"`，C 取值见 [`WujiRecordingState`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-state)。 |
| `frame_count` | Python：`int` C：`uint64_t` | — | — | — | 目前已写入的消息数。 |
| `duration_s` | Python：`float` C：`double` | s | — | — | 已录制的时长，包含暂停的时间。 |

**适用设备**：全部设备

### `WujiRecordingStatusCallback()`

C 录制状态回调，由 `wuji_recording_handle_watch_status()` 注册。

回调在 SDK 专用线程上执行，`payload` 与 `error_message` 只在回调执行期间有效。`WUJI_FRAME_KIND_OK` 带 `payload`，`WUJI_FRAME_KIND_ERROR` 带 `error_message`，`WUJI_FRAME_KIND_END` 两者都没有。会话正常停止时收到 `END`，停止失败时收到 `ERROR`，`ERROR` 与 `END` 之后不再调用回调。回调里可以暂停或继续其他录制会话，不能暂停或继续本会话，也不能停止、释放任何录制会话或关闭任何录制监视句柄，需要时通知应用线程去做。某个订阅的回调可能停止或释放本会话时，不能在录制回调里关闭那个订阅。回调执行慢会推迟停止、释放与关闭的完成。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiRecordingStatus *, uint64_t, const char *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 帧类型，取值见 [`WujiFrameKind`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#frame-kind)。 |
| `payload`（C） | `const struct WujiRecordingStatus *` | — | — | — | 录制状态。只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时非空。 |
| `lag_count`（C） | `uint64_t` | — | — | — | 状态回调不使用这个参数。 |
| `error_message`（C） | `const char *` | — | — | — | `kind` 为 `WUJI_FRAME_KIND_ERROR` 时的出错信息，其他情况为 `NULL`。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：全部设备

### `ChannelHealth` · `WujiRecordingChannelHealth`

录制中一个通道的健康状况，是质量指标 `channels` 的元素。

```python Python theme={null}
class ChannelHealth: ...
```

```c C theme={null}
struct WujiRecordingChannelHealth;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `channel_name` | Python：`str` C：`const char *` | — | — | — | 通道名，即 MCAP 话题名。C 的字符串只在回调执行期间有效。 |
| `channel_id` | Python：`int` C：`uint16_t` | — | — | — | MCAP 通道编号。 |
| `actual_hz` | Python：`float` C：`double` | Hz | — | — | 实测的消息频率。 |
| `drop_rate` | Python：`float` C：`double` | — | — | — | 估计缺失的消息数与收到的消息数之比。 |
| `last_frame_age_ms` | Python：`Optional[int]` C：`uint64_t` | ms | — | — | 距上一条消息的时间。Python 还没有收到消息时为 `None`，C 以 `has_last_frame_age_ms` 标明是否有效。 |
| `jitter_us` | Python：`float` C：`double` | µs | — | — | 消息间隔的标准差。 |
| `is_online` | Python：`bool` C：`_Bool` | — | — | — | 通道在设定的超时时间内收到过数据时为 `true`。 |
| `last_downtime_ms` | Python：`Optional[int]` C：`uint64_t` | ms | — | — | 最近一次已结束的中断时长。Python 从未中断时为 `None`，C 以 `has_last_downtime_ms` 标明是否有效。 |
| `has_last_frame_age_ms`（C） | `_Bool` | — | — | — | 为 `true` 时 `last_frame_age_ms` 有效。 |
| `has_last_downtime_ms`（C） | `_Bool` | — | — | — | 为 `true` 时 `last_downtime_ms` 有效。 |

**适用设备**：全部设备

### `ChannelStatus`

通道是否在线。当前版本没有接口返回这个类型，通道是否在线读 [`ChannelHealth.is_online`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#channel-health)。

```python Python theme={null}
class ChannelStatus: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `is_online` | `bool` | — | — | — | 通道在线时为 `True`。 |

**适用设备**：全部设备

### `QualityMetrics` · `WujiRecordingMetrics`

录制过程中的实时质量指标。C 由 `wuji_recording_handle_watch_metrics()` 注册的回调收到。

```python Python theme={null}
class QualityMetrics: ...
```

```c C theme={null}
struct WujiRecordingMetrics;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `frame_drop_rate` | Python：`float` C：`double` | — | — | — | 各通道丢帧率的平均值。 |
| `frame_jitter_us` | Python：`float` C：`double` | µs | — | — | 各通道消息间隔抖动的最大值。 |
| `sync_offset_ms` | Python：`float` C：`double` | ms | — | — | 跨通道的同步偏差。 |
| `sync_rate` | Python：`float` C：`double` | — | — | 0–1 | 包含全部期望通道的同步组所占的比例。 |
| `timestamp_ns` | Python：`int` C：`uint64_t` | ns | — | — | 测量时间，自 Unix 纪元起的纳秒数。 |
| `channels` | Python：`list[ChannelHealth]` C：`const struct WujiRecordingChannelHealth *` | — | — | — | 各通道的健康状况。C 为借用的数组，只在回调执行期间有效。 |
| `channels_len`（C） | `size_t` | — | — | — | `channels` 的元素个数。 |

**适用设备**：全部设备

### `WujiRecordingMetricsCallback()`

C 录制质量指标回调，由 `wuji_recording_handle_watch_metrics()` 注册。线程与生命周期约束同 [`WujiRecordingStatusCallback`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-status-callback)。

多次更新可能合并为一次回调，回调收到的是最新的指标。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiRecordingMetrics *, uint64_t, const char *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 帧类型，取值见 [`WujiFrameKind`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#frame-kind)。 |
| `payload`（C） | `const struct WujiRecordingMetrics *` | — | — | — | 质量指标。只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时非空，只在回调执行期间有效。 |
| `lag_count`（C） | `uint64_t` | — | — | — | 质量指标回调不使用这个参数。 |
| `error_message`（C） | `const char *` | — | — | — | `kind` 为 `WUJI_FRAME_KIND_ERROR` 时的出错信息，其他情况为 `NULL`。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：全部设备

### `RecordingAlert` · `WujiRecordingAlert`

录制质量告警，某项质量指标超过阈值时产生。

```python Python theme={null}
class RecordingAlert: ...
```

```c C theme={null}
struct WujiRecordingAlert;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `metric` | Python：`str` C：`const char *` | — | — | — | 触发告警的指标名称。C 的字符串只在回调执行期间有效。 |
| `current_value` | Python：`float` C：`double` | — | — | — | 指标的当前值，单位同指标。 |
| `threshold` | Python：`float` C：`double` | — | — | — | 告警阈值，单位同指标。 |
| `message` | Python：`str` C：`const char *` | — | — | — | 告警说明。C 的字符串只在回调执行期间有效。 |

**适用设备**：全部设备

### `WujiRecordingAlertCallback()`

C 录制质量告警回调，由 `wuji_recording_handle_watch_alerts()` 注册。线程与生命周期约束同 [`WujiRecordingStatusCallback`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-status-callback)。

只收到注册之后产生的告警。停止失败以 `WUJI_FRAME_KIND_ERROR` 通知，不作为质量告警。

```c C theme={null}
typedef void (*)(WujiFrameKind, const struct WujiRecordingAlert *, uint64_t, const char *, void *);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `kind`（C） | `WujiFrameKind` | — | — | — | 帧类型，取值见 [`WujiFrameKind`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#frame-kind)。 |
| `payload`（C） | `const struct WujiRecordingAlert *` | — | — | — | 告警内容。只在 `kind` 为 `WUJI_FRAME_KIND_OK` 时非空，只在回调执行期间有效。 |
| `lag_count`（C） | `uint64_t` | — | — | — | `kind` 为 `WUJI_FRAME_KIND_LAG` 时为丢失的告警数，其他情况为 0。 |
| `error_message`（C） | `const char *` | — | — | — | `kind` 为 `WUJI_FRAME_KIND_ERROR` 时的出错信息，其他情况为 `NULL`。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |

**适用设备**：全部设备

### `QualitySummary` · `WujiRecordingQualitySummary`

一次录制的质量汇总，是录制汇总 `quality` 字段的值。

```python Python theme={null}
class QualitySummary: ...
```

```c C theme={null}
struct WujiRecordingQualitySummary;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `total_frames` | Python：`int` C：`uint64_t` | — | — | — | 计入质量统计的消息数。 |
| `dropped_frames` | Python：`int` C：`uint64_t` | — | — | — | 按期望的消息间隔估计的缺失消息数。 |
| `frame_drop_rate` | Python：`float` C：`double` | — | — | — | 各通道缺失消息数与收到消息数之比的平均值。 |
| `avg_sync_offset_ms` | Python：`float` C：`double` | ms | — | — | 跨通道同步偏差的平均值。 |
| `max_sync_offset_ms` | Python：`float` C：`double` | ms | — | — | 跨通道同步偏差的最大值。 |
| `sync_rate` | Python：`float` C：`double` | — | — | 0–1 | 包含全部期望通道的同步组所占的比例。 |
| `spc_alert_count` | Python：`int` C：`uint32_t` | — | — | — | 录制期间产生的质量告警次数。 |
| `duration_s` | Python：`float` C：`double` | s | — | — | 录制时长，包含暂停的时间。 |

**适用设备**：全部设备

### `ChannelRecordingSummary` · `WujiRecordingChannelSummary`

一个 MCAP 通道实际写入的消息数。没有写入任何消息的通道也列出。

```python Python theme={null}
class ChannelRecordingSummary: ...
```

```c C theme={null}
struct WujiRecordingChannelSummary;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `channel_id` | Python：`int` C：`uint16_t` | — | — | — | MCAP 通道编号。 |
| `channel_name` | Python：`str` C：`char *` | — | — | — | MCAP 话题名。C 的字符串归所在的录制汇总所有，随 `wuji_recording_summary_free()` 一起释放。 |
| `frame_count` | Python：`int` C：`uint64_t` | — | — | — | 写入的消息数，可以为 0。 |

**适用设备**：全部设备

### `RecordingSummary` · `WujiRecordingSummary`

停止录制时得到的会话汇总。Python 由 `RecordingHandle.stop()` 返回。C 由 `wuji_recording_handle_stop()` 写入，传入前清零，用完调用 `wuji_recording_summary_free()` 释放内部数组。

```python Python theme={null}
class RecordingSummary: ...
```

```c C theme={null}
struct WujiRecordingSummary;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `total_frames` | Python：`int` C：`uint64_t` | — | — | — | 写入 MCAP 文件的消息总数。 |
| `file_size` | Python：`int` C：`uint64_t` | B | — | — | 最终的文件大小。 |
| `duration_s` | Python：`float` C：`double` | s | — | — | 录制时长，包含暂停的时间，不含文件关闭与写盘的时间。 |
| `channels` | Python：`List[ChannelRecordingSummary]` C：`struct WujiRecordingChannelSummary *` | — | — | — | 各通道实际写入的消息数，按通道编号排序。C 为 SDK 所有的数组，`channels_len` 为 0 时为 `NULL`。 |
| `quality` | Python：`QualitySummary` C：`struct WujiRecordingQualitySummary` | — | — | — | 本次录制的质量汇总。 |
| `channels_len`（C） | `size_t` | — | — | — | `channels` 的元素个数。 |

**适用设备**：全部设备

## SDK 用户与用户数据

SDK 用户管理与用户数据导入导出用到的类型。接口见 [用户与数据管理接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md)。Python 的用户信息与用户数据报告是普通 `dict`，本节的 `TypedDict` 只用于类型标注，运行时不能从 `wuji_sdk` 导入。

### `SdkUserInfo` · `WujiUserInfo`

一个 SDK 用户的信息。C 用 `wuji_user_info_free()` 释放字符串字段，`wuji_list_users()` 返回的数组用 `wuji_user_info_array_free()` 释放。

```python Python theme={null}
class SdkUserInfo(TypedDict): ...
```

```c C theme={null}
struct WujiUserInfo;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `user_id` | Python：`str` C：`char *` | — | — | — | 用户编号。 |
| `display_name` | Python：`str` C：`char *` | — | — | — | 显示名。 |
| `description` | Python：`Optional[str]` C：`char *` | — | — | — | 描述。没有时 Python 为 `None`，C 为 `NULL`。 |
| `external_id` | Python：`Optional[str]` C：`char *` | — | — | — | 外部系统里的编号。没有时 Python 为 `None`，C 为 `NULL`。 |
| `is_default` | Python：`bool` C：`_Bool` | — | — | — | 是否为默认用户。 |
| `created_at` | Python：`str` C：`char *` | — | — | — | 创建时间，RFC 3339 格式的 UTC 时间。 |
| `updated_at` | Python：`str` C：`char *` | — | — | — | 最后修改时间，格式同 `created_at`。 |

**适用设备**：全部设备

### `WujiUserUpdate`

`wuji_update_user()` 要修改的字段。

```c C theme={null}
struct WujiUserUpdate;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `display_name` | `const char *` | — | — | — | 新的显示名。`NULL` 表示不修改。 |
| `description` | `const char *` | — | — | — | 新的描述。`NULL` 表示不修改。 |
| `external_id` | `const char *` | — | — | — | 新的外部编号。`NULL` 表示不修改。 |
| `clear_description` | `_Bool` | — | — | — | 为 `true` 时清空描述。与非空的 `description` 同时给出时，`wuji_update_user()` 返回 `WUJI_STATUS_ERR_INVALID_ARG`。 |
| `clear_external_id` | `_Bool` | — | — | — | 为 `true` 时清空外部编号。与非空的 `external_id` 同时给出时，`wuji_update_user()` 返回 `WUJI_STATUS_ERR_INVALID_ARG`。 |

**适用设备**：全部设备

### `UserDataComponent`

用户数据导出、导入或预览报告里的一个组件。

```python Python theme={null}
class UserDataComponent(TypedDict): ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `device_sn` | `Optional[str]` | — | — | — | 组件所属设备的序列号。不属于某一台设备时为 `None`。 |
| `name` | `str` | — | — | — | 组件名称，例如 `tactile.model`。 |
| `state` | `str` | — | — | — | 组件状态：`"present"` 存在，`"missing"` 缺失，`"skipped"` 跳过。 |
| `reason` | `Optional[str]` | — | — | — | 缺失或跳过的原因代码，例如 `"file_missing"`。没有原因时为 `None`。 |
| `path` | `Optional[str]` | — | — | — | 组件文件的路径。没有时为 `None`。 |

**适用设备**：全部设备

### `UserDataExportReport`

`SdkManager.export_user_data()` 的结果。

```python Python theme={null}
class UserDataExportReport(TypedDict): ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `out_path` | `str` | — | — | — | 导出文件的路径。 |
| `owner_user_id` | `str` | — | — | — | 数据所属用户的编号。 |
| `owner_display_name` | `str` | — | — | — | 数据所属用户的显示名。 |
| `device_sns` | `List[str]` | — | — | — | 数据涉及的设备序列号。 |
| `components` | `List[UserDataComponent]` | — | — | — | 各组件的导出结果。 |

**适用设备**：全部设备

### `UserDataImportReport`

`SdkManager.import_user_data()` 的结果。

```python Python theme={null}
class UserDataImportReport(TypedDict): ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `owner_user_id` | `str` | — | — | — | 数据所属用户的编号。 |
| `owner_display_name` | `str` | — | — | — | 数据所属用户的显示名。 |
| `device_sns` | `List[str]` | — | — | — | 数据涉及的设备序列号。 |
| `imported_at` | `str` | — | — | — | 导入时间。 |
| `components` | `List[UserDataComponent]` | — | — | — | 各组件的导入结果。 |

**适用设备**：全部设备

### `UserDataPreview`

`SdkManager.preview_user_data()` 的结果，只检查数据包，不导入。

```python Python theme={null}
class UserDataPreview(TypedDict): ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `owner_user_id` | `str` | — | — | — | 数据所属用户的编号。 |
| `owner_display_name` | `str` | — | — | — | 数据所属用户的显示名。 |
| `device_sns` | `List[str]` | — | — | — | 数据涉及的设备序列号。 |
| `created_at` | `str` | — | — | — | 数据包的创建时间。 |
| `components` | `List[UserDataComponent]` | — | — | — | 数据包里的各组件。 |

**适用设备**：全部设备

## 时间同步

### `TimeSyncResult` · `WujiTimeSyncResult`

一次时间同步的结果，`sync_time()` 与 `wuji_dev_sync_time()`、`wuji_glove_sync_time()` 的返回类型。

接口见 [`sync_time()`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#sync-time)。Python 中三个字段都是只读属性。C 结构体没有 SDK 分配的字段，不需要释放。时间戳与同步的关系见[时间戳字段与同步精度](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/timestamps.md)。

```python Python theme={null}
class TimeSyncResult: ...
```

```c C theme={null}
struct WujiTimeSyncResult;
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `offset_us` | Python：`int` C：`int64_t` | µs | — | — | 设备当前使用的时钟偏移，同步完成后设备时间为 UTC 微秒时间戳。 |
| `round_trip_us` | Python：`int` C：`int64_t` | µs | — | — | 本次同步请求的往返时延，用主机单调时钟测量，越小同步越准确。 |
| `synced_at_us` | Python：`int` C：`uint64_t` | µs | — | — | 主机收到设备应答时的 UTC 时间。 |

**适用设备**：全部设备


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.