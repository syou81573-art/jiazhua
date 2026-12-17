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

# WUJI Hand 2 接口

本页列出 WUJI Hand 2 专属的 Python 与 C 接口：设备对象与设备信息、关节编号与关节句柄、控制模式与关节指令、使能与故障清除、前馈、关节状态与 IMU 订阅、诊断，以及全部 WUJI Hand 2 资源。每个条目给出签名、参数、单位、返回值与出错条件。连接设备与订阅的通用用法见[设备发现与连接接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)和[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)，数据类型的字段见 [WUJI Hand 2 数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md)。

本页对应 WUJI SDK `2026.12.7`。

## 设备对象与设备信息

Python 连接到 WUJI Hand 2 时返回 `WujiHand2` 对象，本页的 Python 方法都从这个对象调用。C 接口的函数以 `wuji_hand_2_` 开头，第一个参数 `dev` 是 `wuji_connect()` 返回的设备句柄。

### 参数持久化

| 参数 | 断电后保留 | 生效时机 |
| - | - | - |
| 静态 IP | 是 | 重启后 |
| [数据端口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#data-port) | 是 | 重启后 |
| [控制模式](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode) | 否 | 设置成功后 |
| 输出限幅 | 否 | 立即 |
| MIT 控制参数 | 否 | 立即 |
| 用户零点 | 是 | 下次 IDLE |

输出限幅与 MIT 控制参数在设备重启后恢复出厂默认值。

控制模式的运行时设置不改变上电配置，重启后按设备的上电配置恢复。WUJI Hand 2.1 的固件 v1.2.4 仅支持 MIT。

数据端口写入后保存在设备上，读取立即返回保存值，通信端口在重启后切换。写入需要固件 v2.10.0 及以上，WUJI Hand 2.1／v1.2.4 只能读取。取值范围与版本条件见[数据端口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#data-port)。

### 保存与恢复限幅

临时调整前，在目标模式下按关节索引保存当前限幅。恢复时先失能，确认仍处于该模式，再写回原数组并读回核对。不将离线关节的无效读数写回设备。运行时限幅在重启后恢复默认，退出示例或失能不会恢复修改前的设置。

### `WujiHand2`

WUJI Hand 2 的 Python 设备对象，提供本页的全部方法。

`SdkManager.connect()` 或 `auto_connect()` 连接到 WUJI Hand 2 时返回 `WujiHand2`。按路径读写资源、断开连接等与其他设备共用的方法见[设备发现与连接接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)和[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)。

```python Python theme={null}
class WujiHand2: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `serial_number` | `str` | — | — | — | 设备序列号。 |
| `device_name` | `str` | — | — | — | 连接时传入的 `device_name`，只用于在本程序内称呼这台设备，不决定连接哪台设备。 |
| `info` | `Optional[DeviceInfo]` | — | — | — | 设备信息 `DeviceInfo`，含序列号、固件版本与左右手。 |
| `is_connected` | `bool` | — | — | — | 连接是否仍然有效。 |
| `device` | `WujiDevice` | — | — | — | 底层的通用设备对象 `WujiDevice`。 |

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
from wuji_sdk import Handedness, SdkManager

hand = SdkManager.instance().connect(handedness=Handedness.Right, device_name="hand")
print(hand.serial_number, hand.firmware_version().get())
```

### `WujiHand2.handedness()` · `wuji_hand_2_get_handedness()`

读取设备是左手还是右手。

Python 返回 `HandednessResource`，调用它的 `get()` 得到字符串 `"left"` 或 `"right"`。

```python Python theme={null}
class WujiHand2:
    def handedness(self) -> HandednessResource: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_get_handedness(struct WujiDevice * dev, enum WujiHandedness * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `enum WujiHandedness *` | — | — | — | 成功时写入 `WUJI_HANDEDNESS_LEFT` 或 `WUJI_HANDEDNESS_RIGHT`，不能为 `NULL`。 |

**返回**：Python 的 `get()` 返回 `"left"` 或 `"right"`。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：设备没有记录左右手时，Python 的 `get()` 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
side = hand.handedness().get()  # "left" or "right"
```

```c C theme={null}
WujiHandedness side;
if (wuji_hand_2_get_handedness(dev, &side) == WUJI_STATUS_OK) {
    printf("%s\n", side == WUJI_HANDEDNESS_LEFT ? "left" : "right");
}
```

### `firmware_version`

读取设备固件版本字符串。

C 采用缓冲区写入约定：缓冲区不够大时返回 `WUJI_STATUS_ERR_BUFFER_TOO_SMALL`，并通过 `needed` 给出含结尾 NUL 的长度，规则见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#buffers)。

| 项目 | 内容 |
| - | - |
| 资源路径 | `firmware_version` |
| 操作 | 读取 |
| 数据类型 | `String` |
| 单位 | — |
| 取值范围 | — |
| 频率 | 按需读取 |
| Python | `WujiHand2.firmware_version()` |
| C | `wuji_hand_2_get_firmware_version` |
| CLI | `wuji get firmware_version` |

**适用设备**：WUJI Hand 2

### `hw_version`

读取设备主控板的出厂硬件版本 `major.minor.patch`。

`0.0.0` 表示出厂时没有写入硬件版本。C 成功返回后，用 `wuji_hw_version_free()` 释放 `out`。

| 项目 | 内容 |
| - | - |
| 资源路径 | `hw_version` |
| 操作 | 读取 |
| 数据类型 | [`HwVersion`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#hw-version) |
| 单位 | — |
| 取值范围 | — |
| 频率 | 按需读取 |
| Python | `WujiHand2.hw_version()` |
| C | `wuji_hand_2_get_hw_version` |
| CLI | `wuji get hw_version` |

**适用设备**：WUJI Hand 2

### `ip_address`

读取或保存设备的静态 IPv4 地址，保存的地址在设备重启后生效。

写入的地址保存在设备上，断电后保留。设备重启前，读取仍返回当前正在使用的地址。设备只接受 /24 网段内的单播主机地址，拒绝网段地址、广播地址、`0.0.0.0`、回环、链路本地、组播与保留地址，被拒绝时 Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_DATA`。出厂地址左手为 `192.168.1.110`，右手为 `192.168.1.111`。写入后用 `reboot` 或 `wuji device reboot` 重启设备。`wuji device set-ip` 一次完成写入、重启与核对。C 读取采用缓冲区写入约定，见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#buffers)。

| 项目 | 内容 |
| - | - |
| 资源路径 | `ip_address` |
| 操作 | 读取、写入 |
| 数据类型 | `String` |
| 单位 | — |
| 取值范围 | /24 网段内的 IPv4 单播主机地址 |
| 频率 | 按需读写 |
| Python | `WujiHand2.ip()` |
| C | `wuji_hand_2_get_ip` `wuji_hand_2_set_ip` |
| CLI | `wuji get ip_address` `wuji set ip_address <value>` `wuji device set-ip` |

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
print(hand.ip().get())          # address in use
hand.ip().set("192.168.1.120")  # saved, used after restart
hand.reboot()
```

### `data_port`

读取或保存设备与 WUJI SDK 通信使用的 UDP 数据端口，保存的端口在设备重启后生效。

写入的端口保存在设备上，断电后保留。写入成功后，读取立即返回新端口，即设备下次启动使用的端口。出厂端口为 `50001`。范围外的端口与发现端口 `50000` 被拒绝，Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_DATA`，端口保持原值。通过设备发现连接时，WUJI SDK 自动使用设备报告的端口。

| 项目 | 内容 |
| - | - |
| 资源路径 | `data_port` |
| 操作 | 读取、写入 |
| 数据类型 | `u16` |
| 单位 | — |
| 取值范围 | `7400`–`65535`，不含 `50000` |
| 频率 | 按需读写 |
| Python | `WujiHand2.port()` |
| C | `wuji_hand_2_get_port` `wuji_hand_2_set_port` |
| CLI | `wuji get data_port` `wuji set data_port <value>` `wuji device set-ip` |

**适用设备**：WUJI Hand 2。写入需要固件 v2.10.0 及以上，范围 `7400`–`65535` 需要固件 v2.13.0 及以上，v2.10.0 到 v2.12.x 的范围为 `10000`–`65535`。WUJI Hand 2.1 的固件停在 v1.2.4，只能读取。

### `reboot`

重启设备。

重启后连接断开，需要重新连接。新保存的 IP 地址与数据端口在重启后生效。固件 v3.1.1 起，设备先确认在线关节已接受复位再重启主控，确认失败时返回错误，主控保持在线。

| 项目 | 内容 |
| - | - |
| 资源路径 | `reboot` |
| 操作 | 执行 |
| 数据类型 | |
| 单位 | — |
| 取值范围 | — |
| 频率 | — |
| Python | `WujiHand2.reboot()` |
| C | `wuji_hand_2_reboot` |
| CLI | `wuji device reboot` |

**适用设备**：WUJI Hand 2

## 关节编号与关节句柄

WUJI Hand 2 有 5 根手指、每指 4 个关节，共 20 个关节。整手接口的数组、掩码与 `joint()` 都按关节下标 0 到 19 排列，先按手指（拇指、食指、中指、无名指、小指），再按指内关节 S1 到 S4。关节状态帧与诊断帧里的 `nid` 是另一套编号，用 `nid_to_joint_index()` 换算。

| 关节下标 | 手指 | `FingerHandle` 方法 | `JointHandle.label` | `nid` | 诊断部件名 |
| - | - | - | - | - | - |
| 0–3 | 拇指 `thumb` | `j0()`–`j3()` | `thumb_S1`–`thumb_S4` | 1–4 | `thumb_cmc_flex`、`thumb_cmc_abd`、`thumb_mcp`、`thumb_ip` |
| 4–7 | 食指 `index` | `j0()`–`j3()` | `index_S1`–`index_S4` | 6–9 | `index_mcp_flex`、`index_mcp_abd`、`index_pip`、`index_dip` |
| 8–11 | 中指 `middle` | `j0()`–`j3()` | `middle_S1`–`middle_S4` | 11–14 | `middle_mcp_flex`、`middle_mcp_abd`、`middle_pip`、`middle_dip` |
| 12–15 | 无名指 `ring` | `j0()`–`j3()` | `ring_S1`–`ring_S4` | 16–19 | `ring_mcp_flex`、`ring_mcp_abd`、`ring_pip`、`ring_dip` |
| 16–19 | 小指 `pinky` | `j0()`–`j3()` | `pinky_S1`–`pinky_S4` | 21–24 | `pinky_mcp_flex`、`pinky_mcp_abd`、`pinky_pip`、`pinky_dip` |

每行内按顺序一一对应，例如关节下标 5 是食指的 `j1()`、`index_S2`、`nid` 7、诊断部件名 `index_mcp_abd`。诊断部件名是 `diagnostics` 帧里 `DiagnosticsEntry.name` 的取值。各关节的运动范围与方向见 [WUJI Hand 2 关节表](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md)。

### `WUJI_HAND_2_JOINT_COUNT`

WUJI Hand 2 的关节数 20，C 整手数组的长度。

```c C theme={null}
#define WUJI_HAND_2_JOINT_COUNT 20
```

**适用设备**：WUJI Hand 2

### `WujiHand2.joints()` · `WujiHand2.fingers()` · `WujiHand2.joint()`

取得关节句柄与手指句柄，用于对单个关节读写。

`joints()` 按关节下标 0 到 19 返回 20 个 `JointHandle`。`fingers()` 按拇指、食指、中指、无名指、小指返回 5 个 `FingerHandle`。`joint()` 返回一个关节的句柄。取得句柄不访问设备。

```python Python theme={null}
class WujiHand2:
    def joints(self) -> List[JointHandle]: ...

class WujiHand2:
    def fingers(self) -> List[FingerHandle]: ...

class WujiHand2:
    def joint(self, joint_index: int) -> JointHandle: ...
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joint_index`（Python） | `int` | — | 必填 | 0–19 | 关节下标。 |

**返回**：`joints()` 返回 `list[JointHandle]`，`fingers()` 返回 `list[FingerHandle]`，`joint()` 返回 `JointHandle`。

**错误**：`joint_index` 不在 0 到 19 时，`joint()` 抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
thumb_s1 = hand.joint(0)
index = hand.fingers()[1]
print(thumb_s1.label, index.j1().index)  # thumb_S1 5
```

### `JointHandle`

单个关节的句柄，提供这个关节的使能、故障清除、零点、力矩限制、前馈与状态字接口。

用 `WujiHand2.joint()`、`joints()` 或 `FingerHandle` 的方法取得。句柄上的方法见本页的使能、零点、前馈、力矩限制与状态字条目。

```python Python theme={null}
class JointHandle: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `label` | `str` | — | — | — | 关节名，格式为手指名加 `_S` 加指内序号 1 到 4，例如 `thumb_S1`。 |
| `index` | `int` | — | — | 0–19 | 关节下标。 |

**适用设备**：WUJI Hand 2

### `FingerHandle` · `FingerHandle.j0()` · `FingerHandle.j1()` · `FingerHandle.j2()` · `FingerHandle.j3()` · `FingerHandle.joints()`

一根手指的句柄，用于取得这根手指 4 个关节的 `JointHandle`。

`j0()` 到 `j3()` 分别返回指内第 1 到第 4 个关节，对应关节名的 `S1` 到 `S4`。`joints()` 按这个顺序返回 4 个关节。

```python Python theme={null}
class FingerHandle: ...

class FingerHandle:
    def j0(self) -> JointHandle: ...

class FingerHandle:
    def j1(self) -> JointHandle: ...

class FingerHandle:
    def j2(self) -> JointHandle: ...

class FingerHandle:
    def j3(self) -> JointHandle: ...

class FingerHandle:
    def joints(self) -> List[JointHandle]: ...
```

**适用设备**：WUJI Hand 2

### `wuji_hand_2_joint_label()` · `wuji_hand_2_finger_name()`

取得关节名或手指名，不访问设备。

`wuji_hand_2_joint_label()` 写入与 Python `JointHandle.label` 相同的关节名，例如 `thumb_S1`。`wuji_hand_2_finger_name()` 写入 `thumb`、`index`、`middle`、`ring` 或 `pinky`。两个函数采用缓冲区写入约定，见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#buffers)。

```c C theme={null}
WujiStatus wuji_hand_2_joint_label(uint8_t joint_index, char * buf, size_t buf_len, size_t * needed);

WujiStatus wuji_hand_2_finger_name(uint8_t finger_index, char * buf, size_t buf_len, size_t * needed);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joint_index`（C） | `uint8_t` | — | — | 0–19 | 关节下标。 |
| `buf`（C） | `char *` | — | — | — | 接收以 NUL 结尾的名称的缓冲区，可以为 `NULL`，用于只查询所需长度。 |
| `buf_len`（C） | `size_t` | — | — | — | `buf` 的字节数。 |
| `needed`（C） | `size_t *` | — | — | — | 不为 `NULL` 时写入含结尾 NUL 的所需字节数。 |
| `finger_index`（C） | `uint8_t` | — | — | 0–4 | 手指下标，0 到 4 依次为拇指、食指、中指、无名指、小指。 |

**返回**：成功时返回 `WUJI_STATUS_OK`。

**错误**：下标超出范围时返回 `WUJI_STATUS_ERR_INVALID_ARG`。`buf` 为 `NULL` 或太小时返回 `WUJI_STATUS_ERR_BUFFER_TOO_SMALL`。

**适用设备**：WUJI Hand 2

**示例**

```c C theme={null}
char label[16];
for (uint8_t i = 0; i < WUJI_HAND_2_JOINT_COUNT; i++) {
    if (wuji_hand_2_joint_label(i, label, sizeof label, NULL) == WUJI_STATUS_OK) {
        printf("%u %s\n", i, label);
    }
}
```

### `WujiHand2.nid_to_joint_index()` · `WujiHand2.joint_index_to_nid()` · `wuji_hand_2_nid_to_joint_index()` · `wuji_hand_2_joint_index_to_nid()`

在关节状态帧与诊断帧使用的 `nid` 和关节下标之间换算，不访问设备。

`nid` 的计算方法为手指序号乘 5 加指内序号，手指序号 0 到 4 依次为拇指到小指，指内序号 1 到 4，所以关节的 `nid` 为 1–4、6–9、11–14、16–19、21–24。Python 的两个方法是静态方法，不需要设备对象。

```python Python theme={null}
class WujiHand2:
    @staticmethod
    def nid_to_joint_index(nid: int) -> int: ...

class WujiHand2:
    @staticmethod
    def joint_index_to_nid(joint_index: int) -> int: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_nid_to_joint_index(uint8_t nid, uint8_t * out);

WujiStatus wuji_hand_2_joint_index_to_nid(uint8_t joint_index, uint8_t * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `nid` | Python：`int` C：`uint8_t` | — | 必填 | 1–4、6–9、11–14、16–19、21–24 | 关节状态帧或诊断帧里的 `nid`。 |
| `joint_index` | Python：`int` C：`uint8_t` | — | 必填 | 0–19 | 关节下标。 |
| `out`（C） | `uint8_t *` | — | — | — | 成功时写入换算结果，不能为 `NULL`。 |

**返回**：Python 返回换算后的 `int`。C 成功时返回 `WUJI_STATUS_OK`，结果写入 `out`。

**错误**：`nid` 不是关节编号或 `joint_index` 超出 0 到 19 时，Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
from wuji_sdk import WujiHand2

frame = hand.joint_states().subscribe().recv()  # None until the first frame
for joint in frame.joints if frame else []:
    i = WujiHand2.nid_to_joint_index(joint.nid)
    print(hand.joint(i).label, joint.position)
```

```c C theme={null}
uint8_t index;
if (wuji_hand_2_nid_to_joint_index(7, &index) == WUJI_STATUS_OK) {
    printf("joint index %u\n", index);  /* 5 */
}
```

## 控制模式与关节指令

WUJI Hand 2 整手使用一种控制模式。`MIT_V2` 按物理单位接收位置、速度、前馈力矩与 PD 增益，`Position` 只接收目标位置，由固件规划与滤波，`MIT` 为旧模式，已弃用。控制步骤为：选择控制模式，按模式设置增益或力矩限制，使能关节，再用 `joint_command` 发送指令。`effort` 与 `effort_limit` 的单位随控制模式变化，订阅数据不带模式信息，读数时按当前控制模式解释。

| 量 | `MIT_V2` | `Position` | `MIT`（已弃用） |
| - | - | - | - |
| `JointCommand.position` | 目标位置，rad | 目标位置，rad，经固件规划与低通滤波 | 目标位置，rad |
| `JointCommand.velocity` | 目标速度，rad/s | 不生效 | 目标速度，rad/s |
| `JointCommand.effort` | 关节前馈力矩，N·m | 不生效 | 固件内部单位 |
| `mit_params` 的 `kp`、`kd` | N·m/rad、N·m·s/rad | 不使用 | 固件内部单位 |
| `effort_limit` | 关节输出力矩上限，N·m | 关节输出力矩上限，N·m | 电流上限，A |
| `JointStateEntry.effort` | 关节净力矩，N·m | 关节净力矩，N·m | q 轴电流，A |
| `JointDiagnosticsEntry.current` | 扣除前馈后的 q 轴电流，A | 扣除前馈后的 q 轴电流，A | q 轴电流，A |

`MIT_V2` 与 `Position` 共用一组 N·m 力矩上限，`MIT` 另有一组 A 电流上限。`MIT` 与 `MIT_V2` 各有一组 `kp`、`kd`。读写 `mit_params` 与 `effort_limit` 前先用 `control_mode()` 选好模式。

### `WujiHand2.control_mode()` · `ControlModeResource` · `ControlModeResource.set()` · `ControlModeResource.get()` · `wuji_hand_2_set_control_mode()` · `wuji_hand_2_get_control_mode()`

读取或设置整手控制模式，20 个关节使用同一个模式。

Python 的 `control_mode()` 返回 `ControlModeResource`。设置时 WUJI SDK 写入 20 个关节并逐个读回，全部接受且读回一致才算成功。返回错误时可能已有部分关节切换，WUJI SDK 不回滚，也不补写失败的关节。切换到 `Position` 前，WUJI SDK 先确认每个关节的固件支持位置模式，不支持时不写入。本连接上一次失能不足 15 ms 时，设置先等满 15 ms 再写入。`mit_params().set_async()` 或 `wuji_hand_2_set_all_mit_params_async()` 的写入还没完成时，设置被拒绝。Python 首次设置 `MIT` 时发出一次 `DeprecationWarning`。

读取时 20 个关节一致则返回该模式。有关节离线或各关节不一致时，返回本连接上一次读到一致或设置成功的整手模式，并在日志中列出每个关节的读数。`Off` 只会出现在读回中，表示关节未驱动，不能设置。

```python Python theme={null}
class WujiHand2:
    def control_mode(self) -> ControlModeResource: ...

class ControlModeResource: ...

class ControlModeResource:
    def set(self, value: Union['ControlMode', str]) -> None: ...

class ControlModeResource:
    def get(self) -> 'ControlMode': ...
```

```c C theme={null}
WujiStatus wuji_hand_2_set_control_mode(struct WujiDevice * dev, uint8_t mode);

WujiStatus wuji_hand_2_get_control_mode(struct WujiDevice * dev, uint8_t * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `value`（Python） | `Union['ControlMode', str]` | — | 必填 | `ControlMode.MitV2`、`ControlMode.Position`、`ControlMode.Mit`，不接受列表与 `ControlMode.Off` | 要设置的模式，`ControlMode` 成员或其名称 `"mit"`、`"position"`、`"mit_v2"`，不区分大小写。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mode`（C） | `uint8_t` | — | — | `WUJI_CONTROL_MODE_MIT_V2`、`WUJI_CONTROL_MODE_POSITION`、`WUJI_CONTROL_MODE_MIT` | 要设置的模式。 |
| `out`（C） | `uint8_t *` | — | — | — | 成功时写入整手模式 `WUJI_CONTROL_MODE_OFF`、`WUJI_CONTROL_MODE_MIT`、`WUJI_CONTROL_MODE_POSITION` 或 `WUJI_CONTROL_MODE_MIT_V2`，出错时不改动，不能为 `NULL`。 |

**返回**：Python 的 `get()` 返回 `ControlMode`，`set()` 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：模式不在取值范围内，或后台增益写入未完成：Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_ARG`，设备不变。固件不支持位置模式：C 返回 `WUJI_STATUS_ERR_UNSUPPORTED`，Python 抛出 `WujiException`。有关节写入失败或读回不一致：C 返回 `WUJI_STATUS_ERR_PROTOCOL`，`wuji_last_error()` 列出各关节结果。读取时设备报告公开模式以外的模式：C 返回 `WUJI_STATUS_ERR_UNSUPPORTED`。读取时各关节不一致且本连接还没有整手值：C 返回 `WUJI_STATUS_ERR_PROTOCOL`。以上情况 Python 都抛出 `WujiException`。

**适用设备**：WUJI Hand 2。`Position` 需要固件 v3.0.0 及以上，`MIT_V2` 需要固件 v3.1.1 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，只能使用 `MIT`。

**示例**

```python Python theme={null}
from wuji_sdk import ControlMode

hand.control_mode().set(ControlMode.MitV2)
print(hand.control_mode().get())  # ControlMode.MitV2
```

```c C theme={null}
if (wuji_hand_2_set_control_mode(dev, WUJI_CONTROL_MODE_MIT_V2) != WUJI_STATUS_OK) {
    fprintf(stderr, "set mode failed: %s\n", wuji_last_error());
}
```

### `joint_command`

发布整手关节指令流，每帧给出 20 个关节的位置、速度与前馈力矩。

Python 用 `hand.joint_command().publish()` 取得 `JointCommandPublisher`，C 用 `wuji_hand_2_joint_command_publish()` 取得发布句柄。每次 `send()` 或 `wuji_joint_command_publisher_send()` 发送 20 个 `JointCommand`，按关节下标 0 到 19 排列，序号自动递增。三个字段在各控制模式下的含义与单位见本节开头的表。每个关节都按收到的值执行，`JointCommand(0, 0, 0)` 同样是有效的目标，指令中没有跳过关节的写法，不想控制的关节先失能。帧总是整帧发出，`Position` 模式下有限的 `velocity`、`effort` 由固件忽略。发送成功只表示主机已经发出这一帧。Python 发布者在 `close()` 或对象回收时释放。C 用 `wuji_joint_command_publisher_close()` 释放句柄，传 `NULL` 不做任何事。

| 项目 | 内容 |
| - | - |
| 资源路径 | `joint_command` |
| 操作 | 发布 |
| 数据类型 | [`JointCommandFrame`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-command-frame) |
| 单位 | position：rad velocity：rad/s effort：随控制模式，见本节开头的表 |
| 取值范围 | 每帧恰好 20 个关节，每个值都必须是有限数 |
| 频率 | 由调用方决定，最高 1000 Hz |
| Python | `WujiHand2.joint_command()` `JointCommandPublisher.send()` `JointCommandPublisher.close()` |
| C | `wuji_hand_2_joint_command_publish` `wuji_joint_command_publisher_send` `wuji_joint_command_publisher_close` |
| CLI | — |

**适用设备**：WUJI Hand 2。`effort` 按 N·m 生效需要 `MIT_V2`，即固件 v3.1.1 及以上。

**示例**

```python Python theme={null}
from wuji_sdk import JointCommand

pub = hand.joint_command().publish()
pub.send([JointCommand(0.0, 0.0, 0.0) for _ in range(20)])
pub.close()
```

```c C theme={null}
struct WujiJointCommandPublisher *pub = NULL;
WujiJointCommand cmds[WUJI_HAND_2_JOINT_COUNT] = {0};
if (wuji_hand_2_joint_command_publish(dev, &pub) == WUJI_STATUS_OK) {
    if (wuji_joint_command_publisher_send(pub, cmds) != WUJI_STATUS_OK) {
        fprintf(stderr, "send failed: %s\n", wuji_last_error());
    }
    wuji_joint_command_publisher_close(pub);
}
```

### `mit_params`

读写 20 个关节在当前控制模式下的 PD 增益 `kp`、`kd`。

`MIT` 与 `MIT_V2` 各有一组增益，读写的是当前控制模式那一组，先用 `control_mode()` 选好模式。`MIT_V2` 的增益在设备重启后归零，使能前必须显式写入，`kp` 与 `kd` 都写 0 时只有前馈力矩生效。`MIT` 的增益为固件内部单位，从 `MIT` 迁移到 `MIT_V2` 时要重新整定。

Python 的 `set()` 接受一个 `(kp, kd)` 元组或 `MitParam`，作用于全部关节，也接受 20 个元组或 `MitParam` 组成的列表，按关节下标逐个设置。C 传两个各 20 个 `float` 的数组。`set()` 与 `wuji_hand_2_set_all_mit_params()` 等设备应答后返回，Python 等待期间释放 GIL。Python 的 `get()` 返回 20 项的列表，每项为 `MitParam`（离线关节为 `None`），通过 `.kp`、`.kd` 取值。C 读取时离线关节的 `kp`、`kd` 为 NaN 且 `online` 对应位为 0。

异步写入：Python 的 `set_async()` 参数与 `set()` 相同，在调用时检查参数并开始写入，返回一个可等待对象，等待它得到写入结果，不等待也会继续写入。调用时必须有正在运行的 asyncio 事件循环。C 的 `wuji_hand_2_set_all_mit_params_async()` 在调用线程上检查并复制参数，在后台写入后立即返回，写入失败只记录在 SDK 日志中。同一连接同一时刻只有一次异步写入在进行，在进行期间的新调用只保留最新的值，当前写入结束后再发出，所以设备最后得到最新的值。Python 中被替换的调用，其可等待对象得到替换它的那次写入的结果。异步写入完成前，`set()`、`wuji_hand_2_set_all_mit_params()` 与切换控制模式都会被拒绝，需要确认结果时先等待完成，或改用同步写入并读回。

| 项目 | 内容 |
| - | - |
| 资源路径 | `mit_params` |
| 操作 | 读取、写入 |
| 数据类型 | [`MitParams`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#mit-params) |
| 单位 | `MIT_V2`：`kp` N·m/rad，`kd` N·m·s/rad `MIT`：固件内部单位 |
| 取值范围 | 有限数，不小于 0，每次 20 个关节 |
| 频率 | 按需读写 |
| Python | `WujiHand2.mit_params()` |
| C | `wuji_hand_2_set_all_mit_params` `wuji_hand_2_set_all_mit_params_async` `wuji_hand_2_get_all_mit_params` |
| CLI | `wuji get mit_params` `wuji set mit_params <value>` |

**适用设备**：WUJI Hand 2。`MIT_V2` 增益需要固件 v3.1.1 及以上。

**示例**

```python Python theme={null}
from wuji_sdk import ControlMode

hand.control_mode().set(ControlMode.MitV2)
hand.mit_params().set((2.0, 0.05))  # kp N·m/rad, kd N·m·s/rad, all joints
p0 = hand.mit_params().get()[0]
if p0 is not None:
    print(p0.kp, p0.kd)
```

```c C theme={null}
float kp[WUJI_HAND_2_JOINT_COUNT], kd[WUJI_HAND_2_JOINT_COUNT];
for (int i = 0; i < WUJI_HAND_2_JOINT_COUNT; i++) { kp[i] = 2.0f; kd[i] = 0.05f; }
if (wuji_hand_2_set_all_mit_params(dev, kp, kd) != WUJI_STATUS_OK) {
    fprintf(stderr, "set gains failed: %s\n", wuji_last_error());
}
```

### `effort_limit`

读写 20 个关节在当前控制模式下的力矩上限或电流上限。

`MIT` 模式下是电流上限，单位 A。`Position` 与 `MIT_V2` 模式下是关节输出力矩上限，单位 N·m，两个模式共用。读写前先用 `control_mode()` 选好模式。上电默认值用 `effort_limit().get()` 读取，写入值超过关节电流上限对应的力矩时，按该力矩截取。`MIT` 模式下写入值超过关节的电流上限时，设备拒绝写入。

Python 的 `set()` 接受一个 `float`，作用于全部关节，也接受 20 个 `float` 的列表，按关节下标逐个设置。C 用 `wuji_hand_2_set_all_effort_limit()` 设置统一的值，用 `wuji_hand_2_set_all_effort_limit_per_joint()` 传 20 个值。读取时离线关节在 Python 中为 `None`，在 C 中为 0 且 `online` 对应位为 0。单个关节的读写见 `JointHandle.effort_limit()`。

**整手 `current_scale`**（Python：`hand.current_scale().set()` / `.get()` / `.clear()`，C：`wuji_hand_2_set_current_scale()` / `wuji_hand_2_get_current_scale()` / `wuji_hand_2_clear_current_scale()`）：用 `[0, 1]` 内的同一个比例统一设置、逐关节读取或清除全部 20 个关节的出力上限。各关节上限为该比例乘以其当前生效的 `effort_limit`，`1.0` 不额外限制（例如 `set(0.5)` 表示各关节上限为当前 `effort_limit` 的一半）。该接口需要 WUJI Hand 2 固件 v3.2.0 及以上（更早固件返回不支持错误，`effort_limit()` 不受影响），仅在 `MIT_V2` 和 `Position` 模式下生效，其他模式下调用 `set()` 会返回错误。温度降额与其他保护照常生效。

* **调用前提**：调用 `set()` 或 `clear()` 前必须先失能全部 20 个关节（`hand.disable()` / `wuji_hand_2_disable(dev, NULL)`），并在 `set()` 前选好 `MIT_V2` 或 `Position` 模式。任一关节使能时返回 `Busy`。
* **写入间隔与持久性**：同一关节两次持久化写入至少间隔 1 秒，间隔不足返回 `Busy`，SDK 不会自动等待。断电后只保留比例，实际上限随当前 `effort_limit` 变化。
* **读回与 `0.0` 恢复**：读回严格区分「未设置」（Python 为 `None`，C 掩码位为 0）与「已设为 `0.0`」。比例为 `0.0` 时已使能关节完全没有输出（包括前馈）。要从 `0.0` 恢复出力，先失能，设为正值，再重新使能并发送新的运动指令。
* **清除与全量读取**：`clear()` 清除全部 20 个关节的已保存比例，不改动 `effort_limit`，清除后各关节只受 `effort_limit` 限制。`get()` 只要任一关节读取失败即整次报错（Python 抛出 `WujiException`，C 返回错误码且不写输出数组）。
* **部分写入失败**：写入部分关节失败（如个别关节超时）时，已应答的关节可能保留新设置，未应答关节的状态未知且可能已经更新，不会自动回滚。先排除通信或设备异常，等待至少 1 秒后重新调用 `set()` / `clear()` 统一全部 20 个关节，并通过 `get()` 确认一致后再恢复运动。

| 项目 | 内容 |
| - | - |
| 资源路径 | `effort_limit` |
| 操作 | 读取、写入 |
| 数据类型 | [`EffortLimitVec`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#effort-limit-vec) |
| 单位 | `MIT`：A `Position`、`MIT_V2`：N·m |
| 取值范围 | 有限数，不小于 0，不超过关节的电流上限 |
| 频率 | 按需读写 |
| Python | `WujiHand2.effort_limit()` |
| C | `wuji_hand_2_set_all_effort_limit` `wuji_hand_2_set_all_effort_limit_per_joint` `wuji_hand_2_get_all_effort_limit` |
| CLI | `wuji get effort_limit` `wuji set effort_limit <value>` |

**适用设备**：WUJI Hand 2。N·m 上限在 `Position` 下需要固件 v3.0.0 及以上，在 `MIT_V2` 下需要固件 v3.1.1 及以上。更早的固件只有一组 A 电流上限。WUJI Hand 2.1 的固件停在 v1.2.4，只有 A 电流上限。

**示例**

```python Python theme={null}
from wuji_sdk import ControlMode

# Disable and select the target control mode first so effort_limit and current_scale share the same mode
hand.disable()
hand.control_mode().set(ControlMode.MitV2)   # or ControlMode.Position
hand.effort_limit().set(0.5)                 # unit follows the selected control mode (N·m here)
limits = hand.effort_limit().get()           # 20 values, None for offline joints

# Whole-hand current_scale (firmware v3.2.0+, scales each joint's active effort_limit)
hand.current_scale().set(0.5)                # 50% of each joint's active effort_limit
scales = hand.current_scale().get()          # 20 values, None means unset, 0.0 means zero output

# Call later when clearing the scale (disable first, at least 1 s after the previous persistent write):
# hand.disable()
# hand.current_scale().clear()
```

```c C theme={null}
/* Disable and select the target control mode first so effort_limit and current_scale share the same mode */
if (wuji_hand_2_disable(dev, NULL) != WUJI_STATUS_OK) {
    fprintf(stderr, "disable failed: %s\n", wuji_last_error());
    return -1;
}
if (wuji_hand_2_set_control_mode(dev, WUJI_CONTROL_MODE_MIT_V2) != WUJI_STATUS_OK) { /* or WUJI_CONTROL_MODE_POSITION */
    fprintf(stderr, "set control_mode failed: %s\n", wuji_last_error());
    return -1;
}

float limits[WUJI_HAND_2_JOINT_COUNT];
uint32_t online = 0;
if (wuji_hand_2_get_all_effort_limit(dev, limits, &online) == WUJI_STATUS_OK
    && WUJI_JOINT_ONLINE(online, 0)) {
    printf("joint 0 limit %f\n", limits[0]);
}

/* Whole-hand current_scale (firmware v3.2.0+, scales each joint's active effort_limit) */
if (wuji_hand_2_set_current_scale(dev, 0.5f) != WUJI_STATUS_OK) { /* 50% of each joint's active effort_limit */
    fprintf(stderr, "set current_scale failed: %s\n", wuji_last_error());
    return -1;
}

float scales[WUJI_HAND_2_JOINT_COUNT];
uint32_t present_mask = 0;
if (wuji_hand_2_get_current_scale(dev, scales, &present_mask) == WUJI_STATUS_OK
    && (present_mask & (1u << 0))) {
    printf("joint 0 current_scale %f\n", scales[0]);
}

/* Call later when clearing the scale (disable first, at least 1 s after the previous persistent write):
 * wuji_hand_2_disable(dev, NULL);
 * wuji_hand_2_clear_current_scale(dev);
 */
```

### `JointHandle.effort_limit()` · `JointEffortLimitResource` · `JointEffortLimitResource.set()` · `JointEffortLimitResource.get()`

读写单个关节在当前控制模式下的力矩上限或电流上限。

单位与规则同整手 `effort_limit`：`MIT` 模式下为 A，`Position` 与 `MIT_V2` 模式下为 N·m。C 没有单关节函数，用 `wuji_hand_2_set_all_effort_limit_per_joint()` 写 20 个值。

```python Python theme={null}
class JointHandle:
    def effort_limit(self) -> JointEffortLimitResource: ...

class JointEffortLimitResource: ...

class JointEffortLimitResource:
    def set(self, limit: float) -> None: ...

class JointEffortLimitResource:
    def get(self) -> float: ...
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `limit`（Python） | `float` | `MIT`：A `Position`、`MIT_V2`：N·m | 必填 | 有限数，不小于 0 | 这个关节的上限。 |

**返回**：`get()` 返回 `float`，`set()` 无返回值。

**错误**：值为 NaN、无穷或负数，或关节不应答时，抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
joint = hand.joint(4)  # index_S1
joint.effort_limit().set(0.3)
print(joint.effort_limit().get())
```

### `current_scale`

读写或清除施加在全部 20 个关节 `effort_limit` 上的持久化缩放比例。

设置范围为 `[0, 1]`，写入前需先失能全部关节并选择 `MIT_V2` 或 `Position` 模式。仅在 `MIT_V2` 和 `Position` 模式下生效，且需要固件 `v3.2.0` 及以上。实际生效上限为该比例乘以当前 `effort_limit`。比例会持久保存，但断电重启后 `effort_limit` 会恢复出厂默认值，最终输出上限随之变化。比例为 `0` 时关节无输出（含前馈），从 `0` 调为正值后需使能关节并发送新运动指令才能恢复输出。调用 `clear()` 或 `wuji_hand_2_clear_current_scale()` 清除保存的比例前也需先失能全部关节。

| 项目 | 内容 |
| - | - |
| 资源路径 | `current_scale` |
| 操作 | 读取、写入 |
| 数据类型 | `Float32` |
| 单位 | — |
| 取值范围 | `[0, 1]` 内的有限数 |
| 频率 | 按需读写 |
| Python | `WujiHand2.current_scale()` |
| C | `wuji_hand_2_set_current_scale` `wuji_hand_2_get_current_scale` `wuji_hand_2_clear_current_scale` |
| CLI | `wuji get current_scale` `wuji set current_scale <value>` |

**适用设备**：WUJI Hand 2。需要固件 `v3.2.0` 及以上。

**示例**

```python Python theme={null}
from wuji_sdk import ControlMode

hand.disable()
hand.control_mode().set(ControlMode.MitV2)  # or ControlMode.Position
hand.current_scale().set(0.6)
ratios = hand.current_scale().get()         # 20 items, None means unset

# Call later when clearing the scale (disable first, at least 1 s after the previous persistent write):
# hand.disable()
# hand.current_scale().clear()
```

```c C theme={null}
if (wuji_hand_2_disable(dev, NULL) != WUJI_STATUS_OK) {
    fprintf(stderr, "disable failed: %s\n", wuji_last_error());
    return -1;
}
if (wuji_hand_2_set_control_mode(dev, WUJI_CONTROL_MODE_MIT_V2) != WUJI_STATUS_OK) { /* or WUJI_CONTROL_MODE_POSITION */
    fprintf(stderr, "set control_mode failed: %s\n", wuji_last_error());
    return -1;
}
if (wuji_hand_2_set_current_scale(dev, 0.6f) != WUJI_STATUS_OK) {
    fprintf(stderr, "set current_scale failed: %s\n", wuji_last_error());
    return -1;
}
float ratios[WUJI_HAND_2_JOINT_COUNT];
uint32_t mask = 0;
if (wuji_hand_2_get_current_scale(dev, ratios, &mask) == WUJI_STATUS_OK
    && (mask & (1u << 0))) {
    printf("joint 0 current_scale %f\n", ratios[0]);
}

/* Call later when clearing the scale (disable first, at least 1 s after the previous persistent write):
 * wuji_hand_2_disable(dev, NULL);
 * wuji_hand_2_clear_current_scale(dev);
 */
```

### `WujiHand2.position_command_low_pass_cutoff_frequency()` · `PositionCommandLowPassCutoffFrequencyResource` · `PositionCommandLowPassCutoffFrequencyResource.set()` · `PositionCommandLowPassCutoffFrequencyResource.get()` · `wuji_hand_2_set_position_command_low_pass_cutoff_frequency()` · `wuji_hand_2_get_position_command_low_pass_cutoff_frequency()`

读取或设置整手位置指令低通滤波的截止频率，只在 `Position` 模式下生效。

`Position` 模式下，固件按控制频率对收到的目标位置插值并平滑。截止频率越低，平滑越强，延迟越大。`0 < hz < 1000` 时按 `hz` 滤波，`hz >= 1000` 时关闭滤波，`0` 使用固件默认值 40 Hz，读回为 0。设置作用于全部 20 个关节，只改内存中的值，要求 20 个关节都在线，写入前 WUJI SDK 确认每个关节的固件支持这项设置。有关节没有应答写入时返回错误，已经应答的关节保持新值。读取时各关节一致则返回该值，有关节离线或不一致时返回本连接上一次读到或写入的整手值并在日志中告警。不影响 `MIT` 与 `MIT_V2` 模式的指令。

```python Python theme={null}
class WujiHand2:
    def position_command_low_pass_cutoff_frequency(self) -> PositionCommandLowPassCutoffFrequencyResource: ...

class PositionCommandLowPassCutoffFrequencyResource: ...

class PositionCommandLowPassCutoffFrequencyResource:
    def set(self, hz: float) -> None: ...

class PositionCommandLowPassCutoffFrequencyResource:
    def get(self) -> float: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_set_position_command_low_pass_cutoff_frequency(struct WujiDevice * dev, float hz);

WujiStatus wuji_hand_2_get_position_command_low_pass_cutoff_frequency(struct WujiDevice * dev, float * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `hz` | `float` | Hz | 必填 | 有限数，不小于 0。`0` 为固件默认值，`>= 1000` 关闭滤波 | 截止频率。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `float *` | — | — | — | 成功时写入整手截止频率，出错时不改动，不能为 `NULL`。 |

**返回**：Python 的 `get()` 返回 `float`，单位 Hz，`set()` 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：`hz` 为负数、NaN 或无穷：Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_ARG`，不发送。固件不支持：C 返回 `WUJI_STATUS_ERR_UNSUPPORTED`。有关节离线：Python 抛出 `NodeOfflineError`，C 返回 `WUJI_STATUS_ERR_NODE_OFFLINE`。有关节没有应答写入，或读取时各关节不一致且本连接还没有整手值：C 返回 `WUJI_STATUS_ERR_PROTOCOL`。其余情况 Python 抛出 `WujiException`。

**适用设备**：WUJI Hand 2。需要固件 v3.0.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不支持。

**示例**

```python Python theme={null}
hand.position_command_low_pass_cutoff_frequency().set(20.0)
print(hand.position_command_low_pass_cutoff_frequency().get())  # 20.0
```

```c C theme={null}
if (wuji_hand_2_set_position_command_low_pass_cutoff_frequency(dev, 20.0f) != WUJI_STATUS_OK) {
    fprintf(stderr, "set cutoff failed: %s\n", wuji_last_error());
}
```

## 使能、急停、故障清除与零点

连接设备不会自动使能关节，发送指令前要先使能。整手接口不带掩码时作用于全部关节。带掩码时，Python 传长度 20 的 0/1 列表 `joints`，C 传指向 20 个字节的 `mask_or_null`，按关节下标排列，非 0 的关节执行操作，其余关节不变，长度不是 20 时 Python 抛出 `WujiException`。关节是否已使能看 `joint_diagnostics` 帧里各关节状态字的 `ext_state`，等于 2 为已使能。

### `WujiHand2.enable()` · `WujiHand2.disable()` · `JointHandle.enable()` · `JointHandle.disable()` · `wuji_hand_2_enable()` · `wuji_hand_2_disable()`

使能或失能关节电机，作用于整手、掩码选中的关节或单个关节。

不带掩码的整手调用由设备一次下发到全部关节，不返回逐个关节的结果。带掩码或单关节调用逐个关节发送，任一关节失败即返回错误。使用 `MIT_V2` 时，先写入增益再使能。故障使关节停机后，清除故障再重新使能。

```python Python theme={null}
class WujiHand2:
    def enable(self, joints: Optional[List[int]]=...) -> None: ...

class WujiHand2:
    def disable(self, joints: Optional[List[int]]=...) -> None: ...

class JointHandle:
    def enable(self) -> None: ...

class JointHandle:
    def disable(self) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_enable(struct WujiDevice * dev, const uint8_t * mask_or_null);

WujiStatus wuji_hand_2_disable(struct WujiDevice * dev, const uint8_t * mask_or_null);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints`（Python） | `Optional[List[int]]` | — | `None` | 长度 20 | 关节掩码，按关节下标排列的 20 个 0/1 值。不传时作用于全部关节。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mask_or_null`（C） | `const uint8_t *` | — | — | — | 选择关节。传 `NULL` 作用于整手，否则指向 20 个字节，下标 0 到 19 对应关节编号，非 0 的关节执行操作，其余关节不变。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 的掩码长度不是 20 时抛出 `WujiException`。设备或关节没有应答时，Python 抛出 `WujiException`，C 返回对应的错误状态码。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
hand.enable()                              # whole hand
hand.disable(joints=[1] * 4 + [0] * 16)    # thumb only
hand.joint(4).enable()                     # index_S1
```

```c C theme={null}
uint8_t mask[WUJI_HAND_2_JOINT_COUNT] = {0};
for (int i = 4; i < 8; i++) mask[i] = 1;   /* index finger */
wuji_hand_2_enable(dev, NULL);             /* whole hand */
wuji_hand_2_disable(dev, mask);
```

### `WujiHand2.emergency_stop()` · `wuji_hand_2_emergency_stop()`

急停：立即关断全部关节的电机驱动输出。

只作用于整手，不接受掩码。急停后关节停止出力，恢复控制要重新使能。

```python Python theme={null}
class WujiHand2:
    def emergency_stop(self) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_emergency_stop(struct WujiDevice * dev);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
hand.emergency_stop()
```

```c C theme={null}
wuji_hand_2_emergency_stop(dev);
```

### `WujiHand2.clear_fault()` · `JointHandle.clear_fault()` · `wuji_hand_2_clear_fault()`

清除关节的故障，作用于整手、掩码选中的关节或单个关节。

只清除触发条件已经消失、可以手动清除的故障码。各故障码的清除方式与处理办法见[错误与故障码](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md)。停机级故障清除后关节回到就绪状态，要重新使能。

```python Python theme={null}
class WujiHand2:
    def clear_fault(self, joints: Optional[List[int]]=...) -> None: ...

class JointHandle:
    def clear_fault(self) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_clear_fault(struct WujiDevice * dev, const uint8_t * mask_or_null);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints`（Python） | `Optional[List[int]]` | — | `None` | 长度 20 | 关节掩码，按关节下标排列的 20 个 0/1 值。不传时作用于全部关节。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mask_or_null`（C） | `const uint8_t *` | — | — | — | 选择关节。传 `NULL` 作用于整手，否则指向 20 个字节，下标 0 到 19 对应关节编号，非 0 的关节执行操作，其余关节不变。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 的掩码长度不是 20 时抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
hand.clear_fault()
hand.enable()
```

```c C theme={null}
wuji_hand_2_clear_fault(dev, NULL);
wuji_hand_2_enable(dev, NULL);
```

### `WujiHand2.set_origin()` · `WujiHand2.clear_origin()` · `JointHandle.set_origin()` · `JointHandle.clear_origin()` · `wuji_hand_2_set_origin()` · `wuji_hand_2_clear_origin()`

已弃用（固件 `v3.2.0` 及以上不可用，计划于 2027 年 2 月移除）。把关节当前位置设为用户零点或清除用户零点，仅适用于固件 `v3.1.1` 及更早版本。

自 WUJI Hand 2 固件 `v3.2.0` 起，固件不再接受公开零位写入，调用上述接口时 SDK 在本地直接拒绝（Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_NOT_FOUND`）；这些接口计划于 2027 年 2 月移除。仅在固件 `v3.1.1` 及更早版本上，设置后关节位置以新零点为 0、断电保留，清除后回到出厂零点。

```python Python theme={null}
class WujiHand2:
    def set_origin(self, joints: Optional[List[int]]=...) -> None: ...

class WujiHand2:
    def clear_origin(self, joints: Optional[List[int]]=...) -> None: ...

class JointHandle:
    def set_origin(self) -> None: ...

class JointHandle:
    def clear_origin(self) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_set_origin(struct WujiDevice * dev, const uint8_t * mask_or_null);

WujiStatus wuji_hand_2_clear_origin(struct WujiDevice * dev, const uint8_t * mask_or_null);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `joints`（Python） | `Optional[List[int]]` | — | `None` | 长度 20 | 关节掩码，按关节下标排列的 20 个 0/1 值。不传时作用于全部关节。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mask_or_null`（C） | `const uint8_t *` | — | — | — | 选择关节。传 `NULL` 作用于整手，否则指向 20 个字节，下标 0 到 19 对应关节编号，非 0 的关节执行操作，其余关节不变。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 的掩码长度不是 20 时抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
hand.set_origin()                            # whole hand
hand.clear_origin(joints=[1] * 4 + [0] * 16)  # thumb only
```

```c C theme={null}
wuji_hand_2_set_origin(dev, NULL);
```

## 前馈

关节控制器在指令之外叠加三类前馈：常值前馈、速度查表前馈与位置查表前馈。本节接口选择启用哪几类，只改关节内存中的设置，设备重启后恢复保存的设置。整手调用由 WUJI SDK 按关节下标逐个关节发送，遇到第一个失败的关节即停止并返回错误，在它之前的关节保持新设置。

### `WujiHand2.set_constant()` · `JointHandle.constant()` · `JointConstantResource` · `JointConstantResource.set()` · `wuji_hand_2_set_constant()`

选择关节启用常值前馈、速度查表前馈、两者或都不启用。

单个关节用 `hand.joint(k).constant().set(mode)`。取值含义见 [`FeedForwardMode`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#feed-forward-mode)。

```python Python theme={null}
class WujiHand2:
    def set_constant(self, mode: Union[FeedForwardMode, int], joints: Optional[List[int]]=...) -> None: ...

class JointHandle:
    def constant(self) -> JointConstantResource: ...

class JointConstantResource: ...

class JointConstantResource:
    def set(self, mode: Union[FeedForwardMode, int]) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_set_constant(struct WujiDevice * dev, uint32_t mode, const uint8_t * mask_or_null);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `mode` | Python：`Union[FeedForwardMode, int]` C：`uint32_t` | — | 必填 | 0–3 | 前馈模式。Python 接受 `FeedForwardMode` 成员或整数 0 到 3。C 使用 `WUJI_FEED_FORWARD_MODE_*` 常量。 |
| `joints`（Python） | `Optional[List[int]]` | — | `None` | 长度 20 | 关节掩码，按关节下标排列的 20 个 0/1 值。不传时作用于全部关节。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mask_or_null`（C） | `const uint8_t *` | — | — | — | 选择关节。传 `NULL` 作用于整手，否则指向 20 个字节，下标 0 到 19 对应关节编号，非 0 的关节执行操作，其余关节不变。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：`mode` 不在 0 到 3 时，Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：WUJI Hand 2。需要固件 v2.6.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不支持。

**示例**

```python Python theme={null}
from wuji_sdk import FeedForwardMode

hand.set_constant(FeedForwardMode.ConstantAndVelocityTable)
hand.joint(0).constant().set(FeedForwardMode.Off)
```

```c C theme={null}
wuji_hand_2_set_constant(dev, WUJI_FEED_FORWARD_MODE_CONSTANT, NULL);
```

### `WujiHand2.set_position_table()` · `JointHandle.position_table()` · `JointPositionTableResource` · `JointPositionTableResource.set()` · `wuji_hand_2_set_position_table()`

启用或关闭关节的位置查表前馈。

单个关节用 `hand.joint(k).position_table().set(on)`。

```python Python theme={null}
class WujiHand2:
    def set_position_table(self, on: bool, joints: Optional[List[int]]=...) -> None: ...

class JointHandle:
    def position_table(self) -> JointPositionTableResource: ...

class JointPositionTableResource: ...

class JointPositionTableResource:
    def set(self, on: bool) -> None: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_set_position_table(struct WujiDevice * dev, _Bool on, const uint8_t * mask_or_null);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `on` | Python：`bool` C：`_Bool` | — | 必填 | — | `True` 或 `true` 启用，`False` 或 `false` 关闭。 |
| `joints`（Python） | `Optional[List[int]]` | — | `None` | 长度 20 | 关节掩码，按关节下标排列的 20 个 0/1 值。不传时作用于全部关节。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `mask_or_null`（C） | `const uint8_t *` | — | — | — | 选择关节。传 `NULL` 作用于整手，否则指向 20 个字节，下标 0 到 19 对应关节编号，非 0 的关节执行操作，其余关节不变。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**适用设备**：WUJI Hand 2。需要固件 v2.6.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不支持。

**示例**

```python Python theme={null}
hand.set_position_table(True)
```

```c C theme={null}
wuji_hand_2_set_position_table(dev, true, NULL);
```

## 关节状态与 IMU

关节状态与关节诊断来自设备的同一条 1000 Hz 数据流，用 `set_rate()` 调低其中一个的输出率，另一个同步改变。调节输出率的通用规则见[订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)。

### `joint_states`

订阅整手关节状态：每个在线关节的位置、速度与力矩。

每帧只含在线关节，按 `nid` 识别关节，用 `nid_to_joint_index()` 换算为关节下标。`effort` 的单位随控制模式变化，见[控制模式与关节指令](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control)。`set_rate()` 把输出率量化为 1000 Hz 的整数分之一，与 `joint_diagnostics` 同步改变，传 0 恢复 1000 Hz。

| 项目 | 内容 |
| - | - |
| 资源路径 | `joint_states` |
| 操作 | 订阅 |
| 数据类型 | [`JointStateFrame`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-state-frame) |
| 单位 | position：rad velocity：rad/s effort：`Position`、`MIT_V2` 为 N·m，`MIT` 为 A |
| 取值范围 | — |
| 频率 | 原生 1000 Hz，可用 `set_rate()` 调低 |
| Python | `WujiHand2.joint_states()` |
| C | `wuji_hand_2_subscribe_joint_states` |
| CLI | `wuji sub joint_states` |

**适用设备**：WUJI Hand 2。`set_rate()` 需要固件 v2.3.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不能调节输出率。

**示例**

```python Python theme={null}
sub = hand.joint_states().subscribe()
frame = sub.recv()  # None when no frame has arrived yet
if frame:
    for joint in frame.joints:
        print(joint.nid, joint.position, joint.velocity, joint.effort)
```

```c C theme={null}
static void on_state(WujiFrameKind kind, const WujiJointStateFrame *f, void *ud) {
    if (kind == WUJI_FRAME_KIND_OK && f->joints_len > 0)
        printf("nid %u pos %f\n", f->joints[0].nid, f->joints[0].position);
}
/* ... */
struct WujiSub *sub = NULL;
wuji_hand_2_subscribe_joint_states(dev, on_state, NULL, &sub);
```

### `imu`

订阅设备内置 IMU 的加速度与角速度。

`linear_acceleration` 为三轴加速度，含重力，单位 m/s²。`angular_velocity` 为三轴角速度，单位 rad/s。设备不做姿态融合，`orientation` 没有数据，`orientation_covariance` 的第一个元素为 -1。三组协方差都没有提供。`header.frame_id` 为 `l_wrist_imu_frame` 或 `r_wrist_imu_frame`，设备没有记录左右手时为 `wrist_imu_frame`。`header.timestamp_us` 为设备上电后的时间，单位 µs。`set_rate()` 把输出率量化为 100 Hz 的整数分之一，传 0 恢复 100 Hz。

IMU 的安装位置与各轴朝向见对应版本的 URDF：[Hand 2.2](https://github.com/wuji-technology/wuji-description/tree/main/hand2/hand2_2/body/urdf)、[Hand 2.1](https://github.com/wuji-technology/wuji-description/tree/main/hand2/hand2_1/body/urdf)。在 `left.urdf` 或 `right.urdf` 中查找固定关节 `l_wrist_imu_frame_fixed`（左手）或 `r_wrist_imu_frame_fixed`（右手）。`origin.xyz` 定义 IMU 相对腕部的位置，`origin.rpy` 定义 IMU 坐标系相对腕部坐标系的旋转，由此确定各轴朝向。

| 项目 | 内容 |
| - | - |
| 资源路径 | `imu` |
| 操作 | 订阅 |
| 数据类型 | [`ImuData`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#imu-data) |
| 单位 | linear\_acceleration：m/s² angular\_velocity：rad/s |
| 取值范围 | — |
| 频率 | 原生 100 Hz，可用 `set_rate()` 调低 |
| Python | `WujiHand2.imu()` |
| C | `wuji_hand_2_subscribe_imu` |
| CLI | `wuji sub imu` |

**适用设备**：WUJI Hand 2。`set_rate()` 需要固件 v2.3.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不能调节输出率。

**示例**

```python Python theme={null}
sub = hand.imu().subscribe()
frame = sub.recv()  # None when no frame has arrived yet
if frame:
    a = frame.linear_acceleration
    print(a.x, a.y, a.z)  # m/s²
```

## 诊断

`diagnostics` 每秒给出可见部件的状态、等级、故障码与测量值，是判断设备是否正常的首选接口。`joint_diagnostics` 随关节状态以 1000 Hz 给出每个关节的状态字、电流、电压、温度与故障码。故障码的含义用 `describe_error()` 查询，见[错误与故障码](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md)。

### `diagnostics`

订阅整机诊断，每秒一帧，含可见部件的状态、等级、故障码与测量值。

诊断部件包括整机、20 个关节、5 条手指总线和主机连接。要读取掌部加速度和角速度，请订阅 [IMU 数据](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#imu)。新订阅者收不到之前的帧，要等下一帧，约 1 秒。链路中断时这个订阅随之结束：Python 的接收调用抛出异常，回调订阅停止，C 回调收到 `WUJI_FRAME_KIND_END`。重新连接后要重新订阅。输出率固定，`set_rate()` 不支持这个资源。

固件 v3.1.1 起，诊断帧包含当前设备模式可见的全部部件及其测量值。更早的固件只列出整机、主机连接与有故障码的可见部件，这些部件的状态为 `unknown`，没有测量值。固件也不提供故障码时，只含整机与主机连接。这两种情况下，整机条目带有故障码 `DiagnosticsUnsupported`。

| 项目 | 内容 |
| - | - |
| 资源路径 | `diagnostics` |
| 操作 | 订阅 |
| 数据类型 | [`DiagnosticsFrame`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#diagnostics-frame) |
| 单位 | — |
| 取值范围 | — |
| 频率 | 1 Hz |
| Python | `WujiHand2.diagnostics()` |
| C | `wuji_hand_2_subscribe_diagnostics` |
| CLI | `wuji sub diagnostics` |

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
sub = hand.diagnostics().subscribe()
frame = sub.recv()  # None until the first frame, about one second
if frame:
    for c in frame.components:
        if c.level != "ok":
            print(c.name, c.state, c.level, c.message, c.action)
```

```c C theme={null}
static void on_diag(WujiFrameKind kind, const WujiDiagnosticsFrame *f, void *ud) {
    if (kind == WUJI_FRAME_KIND_END) { puts("link down, subscribe again"); return; }
    if (kind == WUJI_FRAME_KIND_OK) printf("level %s\n", f->level);
}
/* ... */
struct WujiSub *sub = NULL;
wuji_hand_2_subscribe_diagnostics(dev, on_diag, NULL, &sub);
```

### `joint_diagnostics`

订阅整手关节诊断：每个在线关节的状态字、电流、母线电压、温度、故障码与总线通信质量。

每帧只含在线关节，按 `nid` 识别关节。Python 的 `status_word` 已解码为 `StatusWord`，C 的 `status_word` 为原始值，用 `wuji_hand_2_decode_joint_status()` 解码。`current` 的含义随控制模式变化，见[控制模式与关节指令](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control)。`set_rate()` 把输出率量化为 1000 Hz 的整数分之一，与 `joint_states` 同步改变，传 0 恢复 1000 Hz。

| 项目 | 内容 |
| - | - |
| 资源路径 | `joint_diagnostics` |
| 操作 | 订阅 |
| 数据类型 | [`JointDiagnosticsFrame`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-diagnostics-frame) |
| 单位 | current：A vbus\_v\_fb：V mcu\_temp\_c\_fb：°C |
| 取值范围 | — |
| 频率 | 原生 1000 Hz，可用 `set_rate()` 调低 |
| Python | `WujiHand2.joint_diagnostics()` |
| C | `wuji_hand_2_subscribe_joint_diagnostics` |
| CLI | `wuji sub joint_diagnostics` |

**适用设备**：WUJI Hand 2。`set_rate()` 需要固件 v2.3.0 及以上。WUJI Hand 2.1 的固件停在 v1.2.4，不能调节输出率。

**示例**

```python Python theme={null}
sub = hand.joint_diagnostics().subscribe()
frame = sub.recv()  # None when no frame has arrived yet
if frame:
    for j in frame.joints:
        print(j.nid, j.status_word.ext_state_name, j.mcu_temp_c_fb, hex(j.error_code_current))
```

### `WujiHand2.online_joints_count()` · `OnlineJointsCountResource` · `OnlineJointsCountResource.get()` · `wuji_hand_2_online_joints_count()`

读取当前在线的关节数。

取自最近一帧 `diagnostics` 中状态为 `online` 的关节数，与设备判定关节离线的规则一致。本连接还没有诊断帧、设备的诊断帧没有按时到达，或固件不提供整机诊断时，改为统计最近 300 ms 内应答过的关节数。

```python Python theme={null}
class WujiHand2:
    def online_joints_count(self) -> OnlineJointsCountResource: ...

class OnlineJointsCountResource: ...

class OnlineJointsCountResource:
    def get(self) -> int: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_online_joints_count(struct WujiDevice * dev, uint8_t * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `uint8_t *` | — | — | — | 成功时写入在线关节数，不能为 `NULL`。 |

**返回**：Python 的 `get()` 返回 0 到 20 的 `int`。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：设备已断开时，Python 抛出 `WujiException`，C 返回错误状态码。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
if hand.online_joints_count().get() < 20:
    print("some joints are offline")
```

```c C theme={null}
uint8_t online = 0;
wuji_hand_2_online_joints_count(dev, &online);
```

### `JointHandle.status_word()` · `JointStatusWordResource` · `JointStatusWordResource.get()`

读取单个关节当前的状态字，返回解码后的 `StatusWord`。

每次调用向关节发一次请求。持续观察多个关节时改用 `joint_diagnostics` 订阅。C 没有对应函数，从 `joint_diagnostics` 帧取状态字并用 `wuji_hand_2_decode_joint_status()` 解码。

```python Python theme={null}
class JointHandle:
    def status_word(self) -> JointStatusWordResource: ...

class JointStatusWordResource: ...

class JointStatusWordResource:
    def get(self) -> StatusWord: ...
```

**返回**：`get()` 返回 `StatusWord`。

**错误**：关节没有应答时抛出 `WujiException`。

**适用设备**：WUJI Hand 2

**示例**

```python Python theme={null}
sw = hand.joint(0).status_word().get()
print(sw.ext_state_name, sw.current_limit_active)
```

### `wuji_hand_2_decode_joint_status()`

把 `joint_diagnostics` 帧里的原始状态字解码为 `WujiJointStatus`，不访问设备。

```c C theme={null}
WujiStatus wuji_hand_2_decode_joint_status(uint32_t status_word, struct WujiJointStatus * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `status_word`（C） | `uint32_t` | — | — | — | `WujiJointDiagnosticsEntry.status_word` 的原始值。 |
| `out`（C） | `struct WujiJointStatus *` | — | — | — | 接收解码结果，不能为 `NULL`。 |

**返回**：成功时返回 `WUJI_STATUS_OK`。

**错误**：`out` 为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：WUJI Hand 2

**示例**

```c C theme={null}
static void on_diag(WujiFrameKind kind, const WujiJointDiagnosticsFrame *f, void *ud) {
    if (kind != WUJI_FRAME_KIND_OK) return;
    for (size_t i = 0; i < f->joints_len; i++) {
        WujiJointStatus st;
        wuji_hand_2_decode_joint_status(f->joints[i].status_word, &st);
        if (!st.enabled) printf("nid %u not enabled\n", f->joints[i].nid);
    }
}
```

### `WujiHand2.export_flash_logs()` · `wuji_hand_2_export_flash_logs()` · `wuji_hand_2_flash_log_export_free()`

把设备保存的日志历史导出为本地 JSONL 文件。

阻塞调用：读取设备上的全部日志记录并解码，每行写一个 JSON 对象，含 `timestamp_ms`、`level`、`target`、`message`。文件名为 `flash_<序列号>_<YYYY-MM-DD_HHMMSS>.jsonl`。每次调用都完整导出一次并写一个新文件。C 成功返回后用 `wuji_hand_2_flash_log_export_free()` 释放 `out`，释放函数可以传 `NULL`，重复调用无害。

```python Python theme={null}
class WujiHand2:
    def export_flash_logs(self, out_dir: Optional[str]=None) -> dict[str, Any]: ...
```

```c C theme={null}
WujiStatus wuji_hand_2_export_flash_logs(struct WujiDevice * dev, const char * out_dir, struct WujiFlashLogExport * out);

void wuji_hand_2_flash_log_export_free(struct WujiFlashLogExport * out);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `out_dir` | Python：`Optional[str]` C：`const char *` | — | `None` | — | 写入文件的目录。为 `None` 或 `NULL` 时写入 `~/.wuji/logs`，与 WUJI SDK 自己的日志在同一目录。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `struct WujiFlashLogExport *` | — | — | — | `wuji_hand_2_export_flash_logs()`：成功时写入文件路径与日志条数，出错时不改动，不能为 `NULL`。`wuji_hand_2_flash_log_export_free()`：要释放的结果，可以为 `NULL`。 |

**返回**：Python 返回 `{"path": str, "frames": int}`，`path` 为写入的文件路径，`frames` 为日志条数。C 成功时返回 `WUJI_STATUS_OK`，结果写入 `out`。

**错误**：固件不保存日志时，C 返回 `WUJI_STATUS_ERR_UNSUPPORTED`。导出期间日志被持续覆盖，或同一设备上已有另一次导出在进行时，C 返回 `WUJI_STATUS_ERR_TIMEOUT`，`wuji_last_error()` 说明是哪一种。Python 在这些情况下抛出 `WujiException`。

**适用设备**：WUJI Hand 2。同一台设备同一时刻只执行一次 Flash 日志导出。检测重复导出需要固件 `v2.6.0` 及以上，2.1 Beta 的固件 `v1.2.4` 无法检测重复导出，需要逐次导出。自固件 `v3.2.0` 起，导出期间固件会静默丢弃所有运动指令，不缓存也不报错，导致设备不会响应运动控制。使能、失能与急停指令仍正常响应，导出结束后（或导出异常中断 2 秒后）恢复接收运动指令。每次导出前先失能设备并停止发送控制指令。

**示例**

```python Python theme={null}
result = hand.export_flash_logs()
print(result["path"], result["frames"])
```

```c C theme={null}
WujiFlashLogExport out;
if (wuji_hand_2_export_flash_logs(dev, NULL, &out) == WUJI_STATUS_OK) {
    printf("%s (%u records)\n", out.path, out.frame_count);
    wuji_hand_2_flash_log_export_free(&out);
}
```


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.