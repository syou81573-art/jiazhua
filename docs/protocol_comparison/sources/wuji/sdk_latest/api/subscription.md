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

# 订阅、发布与路径访问接口

本页列出按资源路径访问设备的通用接口：资源路径的写法、列出资源、读写参数、执行动作、订阅与发布数据流、订阅对象与发布对象，以及不属于单台设备的全局资源 `tf` 与 `tf_static`。各设备的资源与专用接口见 [WUJI Hand 2 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md)与 [WUJI Glove 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-glove.md)，Python 资源对象与回调订阅的通用规则见 [Python 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/python.md#resources)。

本页对应 WUJI SDK `2026.12.7`。

## 资源路径

资源路径用 `/` 分隔节点层级，例如 `imu_raw/palm`。按 `params()` 返回的 `Param.path` 与 `topics()` 返回的 `Topic.path` 原样传入即可：参数路径用 `.` 分隔，数据流路径用 `/` 分隔。

* 读写设备上的参数时，`.` 与 `/` 等价，`a.b` 与 `a/b` 指同一个资源。订阅、发布与执行动作的路径用 `/`。
* 设备句柄的方法与 C 函数里，路径开头不加 `/`，加了会报路径格式错误。`SdkManager` 的按路径方法忽略路径开头的 `/`。
* `SdkManager.get()` 与 `SdkManager.set()` 的路径以连接名称开头，后接 `.` 与参数路径，例如 `right_hand.firmware_version`。参数位于子节点时写成 `<名称>/<节点>.<参数>`。只用 `/`、不含 `.` 的写法（例如 `right_hand/firmware_version`）报路径格式错误。
* `SdkManager.execute()`、`subscribe()`、`publish()` 的路径写成 `<名称>/<资源路径>`，例如 `right_hand/joint_states`。`SdkManager.subscribe()` 的路径不以已连接设备的名称开头时，按全局资源订阅，例如 `tf`。
* 不公开的资源按不存在处理，返回路径不存在的错误。
* WUJI CLI 的 `wuji get`、`wuji set`、`wuji sub` 也写资源路径。

下表列出语义访问器名称与资源路径不同的资源。按路径访问时写右列的路径。

| 设备 | Python 访问器 | C 函数 | 资源路径 |
| - | - | - | - |
| WUJI Glove | `sn()` | `wuji_glove_get_sn` | `serial_number` |
| WUJI Glove | `firmware_version()` | `wuji_glove_get_firmware_version` | `firmware_version` |
| WUJI Glove | `handedness()` | `wuji_glove_get_handedness` | `hand_side` |
| WUJI Glove | `ip()` | `wuji_glove_get_ip`、`wuji_glove_set_ip` | `ip_address` |
| WUJI Glove | `port()` | `wuji_glove_get_port`、`wuji_glove_set_port` | `data_port` |
| WUJI Glove | `imu_palm()`、`imu_thumb()`、`imu_index()`、`imu_middle()`、`imu_ring()`、`imu_pinky()` | `wuji_glove_subscribe_imu_palm` 等 6 个 | `imu_raw/palm`、`imu_raw/thumb`、`imu_raw/index`、`imu_raw/middle`、`imu_raw/ring`、`imu_raw/pinky` |
| WUJI Glove | `hand_model_path()` | `wuji_glove_get_hand_model_path`、`wuji_glove_set_hand_model_path` | `calibration.hand_model_path` |
| WUJI Glove | — | `wuji_glove_get_tactile_binary_sensitivity`、`wuji_glove_set_tactile_binary_sensitivity` | `algorithms.tactile_binary.sensitivity` |
| WUJI Hand 2 | `ip()` | `wuji_hand_2_get_ip`、`wuji_hand_2_set_ip` | `ip_address` |
| WUJI Hand 2 | `port()` | `wuji_hand_2_get_port`、`wuji_hand_2_set_port` | `data_port` |

## 列出资源

### `WujiDevice.resources()`

列出设备的全部公开资源，以及每个资源支持的操作。

列表包括设备上报的资源与 SDK 计算的资源。每项 `Resource` 的 `can_get`、`can_set`、`can_sub`、`can_pub`、`can_exec` 分别表示能否读取、写入、订阅、发布与执行。C 没有对应接口，分别用 `wuji_dev_list_params()` 与 `wuji_dev_list_topics()` 列出。

```python Python theme={null}
class WujiDevice:
    def resources(self) -> List[Resource]: ...
```

**同名同义的方法**：`WujiHand2.resources()`、`WujiGlove.resources()`

**返回**：返回 `Resource` 列表。

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

device = SdkManager.instance().auto_connect("my_device")
for r in device.resources():
    print(r.path, r.can_get, r.can_set, r.can_sub)
```

### `WujiDevice.params()` · `wuji_dev_list_params()`

列出设备上可以读取或写入的参数。

Python 返回 `Param` 列表，路径用 `.` 分隔，只包含设备上报的参数。C 返回 `WujiParam` 数组，`readable` 与 `writable` 表示能否读取与写入，数组还包含 SDK 在主机上提供的公开参数，例如 WUJI Glove 的 `calibration.hand_model_path`。

```python Python theme={null}
class WujiDevice:
    def params(self) -> List[Param]: ...
```

```c C theme={null}
WujiStatus wuji_dev_list_params(struct WujiDevice * dev, struct WujiParam ** out, size_t * out_n);
```

**同名同义的方法**：`WujiHand2.params()`、`WujiGlove.params()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `struct WujiParam **` | — | — | — | 成功时写入参数数组，用 `wuji_param_array_free(*out, *out_n)` 释放。 |
| `out_n`（C） | `size_t *` | — | — | — | 成功时写入数组长度。 |

**返回**：Python 返回 `Param` 列表。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：`dev`、`out` 或 `out_n` 为 `NULL` 时 C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：全部设备

### `WujiDevice.topics()` · `wuji_dev_list_topics()`

列出这台设备可以订阅或发布的数据流，不含全局资源。

路径用 `/` 分隔，可以直接传给 `subscribe()` 或 `publish()`。全局资源用 [`global_topics()`](#global-topics) 列出。

```python Python theme={null}
class WujiDevice:
    def topics(self) -> List[Topic]: ...
```

```c C theme={null}
WujiStatus wuji_dev_list_topics(struct WujiDevice * dev, struct WujiTopic ** out, size_t * out_n);
```

**同名同义的方法**：`WujiHand2.topics()`、`WujiGlove.topics()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out`（C） | `struct WujiTopic **` | — | — | — | 成功时写入数据流数组，用 `wuji_topic_array_free(*out, *out_n)` 释放。 |
| `out_n`（C） | `size_t *` | — | — | — | 成功时写入数组长度。 |

**返回**：Python 返回 `Topic` 列表。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：`dev`、`out` 或 `out_n` 为 `NULL` 时 C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：全部设备

### `WujiHand2.nodes()`

列出设备上报的节点路径。

```python Python theme={null}
class WujiHand2:
    def nodes(self) -> List[NodeInfo]: ...
```

**同名同义的方法**：`WujiGlove.nodes()`

**返回**：返回 `NodeInfo` 列表。C 没有对应接口。

**适用设备**：WUJI Hand 2、WUJI Glove

### `SdkManager.get_all_topics()`

列出全部已连接设备的数据流，每项带连接名称，不含全局资源。

```python Python theme={null}
class SdkManager:
    def get_all_topics(self) -> List[Tuple[str, Topic]]: ...
```

**返回**：返回 `(名称, Topic)` 元组的列表。

**适用设备**：全部设备

### `SdkManager.global_topics()` · `wuji_list_global_topics()`

列出当前可以订阅的全局资源，例如 `tf` 与 `tf_static`。

全局资源由已连接的设备提供，同一路径只列一次。没有连接提供全局资源的设备（例如 WUJI Glove）时，列表为空。

```python Python theme={null}
class SdkManager:
    def global_topics(self) -> List[Topic]: ...
```

```c C theme={null}
WujiStatus wuji_list_global_topics(struct WujiTopic ** out, size_t * out_n);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `out`（C） | `struct WujiTopic **` | — | — | — | 成功时写入数据流数组，用 `wuji_topic_array_free(*out, *out_n)` 释放。 |
| `out_n`（C） | `size_t *` | — | — | — | 成功时写入数组长度。 |

**返回**：Python 返回 `Topic` 列表。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：`out` 或 `out_n` 为 `NULL` 时 C 返回 `WUJI_STATUS_ERR_INVALID_ARG`。

**适用设备**：全部设备

## 读写参数与执行动作

有语义访问器或专用函数的资源，优先用语义访问器或专用函数，它们返回带类型的数据。按路径访问适合没有专用接口的资源，以及按名称批量处理资源。

### `WujiDevice.get()` · `SdkManager.get()` · `wuji_dev_get()`

按路径读取一个参数的当前值。

Python 按资源的数据类型返回对应的 Python 对象。路径在设备上不存在、且不含 `/` 时，读取 SDK 在主机上为这台设备保存的参数，这类参数由 `set()` 写入，用 `save_params()` 保存到文件。C 返回设备协议的原始字节，只读取设备上的参数。

```python Python theme={null}
class WujiDevice:
    def get(self, path: str) -> Any: ...

class SdkManager:
    def get(self, path: str) -> Any: ...
```

```c C theme={null}
WujiStatus wuji_dev_get(struct WujiDevice * dev, const char * path, uint8_t ** out_buf, size_t * out_len);
```

**同名同义的方法**：`WujiHand2.get()`、`WujiGlove.get()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | 必填 | — | 参数路径，写法见[资源路径](#paths)。`SdkManager.get()` 的路径以连接名称开头。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out_buf`（C） | `uint8_t **` | — | — | — | 成功时写入 SDK 分配的字节缓冲区，用 `wuji_buffer_free(*out_buf, *out_len)` 释放。 |
| `out_len`（C） | `size_t *` | — | — | — | 成功时写入字节数。 |

**返回**：Python 返回参数值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 抛出 `WujiException`：路径含 `/` 且设备上不存在时，消息以 `Resource not found on device` 开头。其他不存在的路径，消息以 `Path not found` 开头。路径是 SDK 定义的参数、但还没有写入过值时，消息以 `Parameter not set` 开头。资源不支持读取时，消息以 `Access denied` 开头。设备已断开时，消息为 `Device disconnected`。`SdkManager.get()` 的路径写法不对或名称没有连接时，同样抛出 `WujiException`。C 在参数为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，路径不存在时返回 `WUJI_STATUS_ERR_NOT_FOUND`，资源不支持读取时返回 `WUJI_STATUS_ERR_UNSUPPORTED`。

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

manager = SdkManager.instance()
device = manager.auto_connect("my_device")
print(device.get("firmware_version"))
print(manager.get("my_device.firmware_version"))
```

```c C theme={null}
uint8_t *buf = NULL;
size_t len = 0;
if (wuji_dev_get(dev, "firmware_version", &buf, &len) == WUJI_STATUS_OK) {
    /* buf holds len bytes of raw protocol data */
    wuji_buffer_free(buf, len);
}
```

### `WujiDevice.set()` · `SdkManager.set()` · `wuji_dev_set()`

按路径写入一个参数。

Python 把 `value` 按资源的数据类型转换后写入，写设备上的参数时等设备确认后返回。路径在设备上不存在、且不含 `/` 时，值写入 SDK 在主机上为这台设备保存的参数，调用 `save_params()` 后才写入文件。C 写入设备协议的原始字节，只写设备上的参数。

```python Python theme={null}
class WujiDevice:
    def set(self, path: str, value: Any) -> None: ...

class SdkManager:
    def set(self, path: str, value: Any) -> None: ...
```

```c C theme={null}
WujiStatus wuji_dev_set(struct WujiDevice * dev, const char * path, const uint8_t * buf, size_t len);
```

**同名同义的方法**：`WujiHand2.set()`、`WujiGlove.set()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | 必填 | — | 参数路径，写法见[资源路径](#paths)。`SdkManager.set()` 的路径以连接名称开头。 |
| `value`（Python） | `Any` | — | 必填 | — | 要写入的值，类型与资源的数据类型一致。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `buf`（C） | `const uint8_t *` | — | — | — | 设备协议的原始字节。只有 `len` 为 0 时可以为 `NULL`。 |
| `len`（C） | `size_t` | B | — | — | `buf` 的字节数。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在路径含 `/` 且设备上不存在、资源不支持写入、值的类型不对、设备已断开或写入失败时抛出 `WujiException`。C 在 `dev` 或 `path` 为 `NULL`、`buf` 为 `NULL` 而 `len` 不为 0 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，路径不存在时返回 `WUJI_STATUS_ERR_NOT_FOUND`，资源不支持写入时返回 `WUJI_STATUS_ERR_UNSUPPORTED`。

**适用设备**：全部设备

### `WujiDevice.execute()` · `SdkManager.execute()` · `wuji_dev_execute()`

按路径执行一个动作资源，例如 `reboot`。

动作没有参数，也没有返回数据。有专用函数的动作（例如 WUJI Hand 2 的 `reboot()`、`enable()`）优先用专用函数。

对 WUJI Hand 2，`motor_enable`、`motor_disable`、`clear_fault` 与 `emergency_stop` 登记为可执行动作，不再出现在 `device.params()` / `wuji_dev_list_params()` 参数列表中。在 Python 中通过 `hand.set()` / `device.set()` 写入这些路径会在本地抛出 `WujiException`（消息含 `Access denied`）。通用入口支持 `hand.execute("motor_enable")`、`WujiDevice.execute()` 与 C 侧 `wuji_dev_execute()`，仅作用于整手（不接受关节掩码）。按 20 关节掩码操作请使用 `hand.enable(joints=mask)` 等专用方法。

```python Python theme={null}
class WujiDevice:
    def execute(self, path: str) -> None: ...

class SdkManager:
    def execute(self, path: str) -> None: ...
```

```c C theme={null}
WujiStatus wuji_dev_execute(struct WujiDevice * dev, const char * path);
```

**同名同义的方法**：`WujiHand2.execute()`、`WujiGlove.execute()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | 必填 | — | 动作路径，写法见[资源路径](#paths)。`SdkManager.execute()` 的路径写成 `<名称>/<动作路径>`。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在路径不存在、资源不支持执行或执行失败时抛出 `WujiException`。C 在参数为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，路径不存在时返回 `WUJI_STATUS_ERR_NOT_FOUND`，资源不支持执行时返回 `WUJI_STATUS_ERR_UNSUPPORTED`。

**适用设备**：全部设备

## 订阅

Python 的订阅对象 `Subscription` 用 `recv()` 或 `recv_async()` 取数据，资源对象的 `subscribe_with_callback()` 返回回调订阅 `CallbackSubscription`。C 的订阅在 SDK 的后台线程上调用回调，回调规则见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。同一个数据流的多个订阅共用设备上的一条流，每个订阅各自缓存未读数据。

### `WujiDevice.subscribe()` · `SdkManager.subscribe()` · `wuji_sub_open()`

按路径订阅一个数据流。

Python 返回 `Subscription`，帧数据的类型由资源决定。设备句柄的 `subscribe()` 不能订阅全局资源，全局资源用 `SdkManager.subscribe()` 或 `SdkManager.tf()`、`SdkManager.tf_static()` 订阅。

C 的 `wuji_sub_open()` 先在 `dev` 的数据流中查找 `path`，找不到时按全局资源查找，订阅全局资源时 `dev` 可以为 `NULL`。回调收到的是设备协议的原始字节。有专用订阅函数的数据流（例如 `wuji_hand_2_subscribe_joint_states()`）优先用专用函数，回调直接收到结构体。

```python Python theme={null}
class WujiDevice:
    def subscribe(self, path: str) -> Subscription[Any]: ...

class SdkManager:
    def subscribe(self, path: str) -> Subscription: ...
```

```c C theme={null}
WujiStatus wuji_sub_open(struct WujiDevice * dev, const char * path, WujiSubCallback cb, void * user_data, struct WujiSub ** out_sub);
```

**同名同义的方法**：`WujiHand2.subscribe()`、`WujiGlove.subscribe()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | 必填 | — | 数据流路径，写法见[资源路径](#paths)。`SdkManager.subscribe()` 的路径写成 `<名称>/<数据流路径>`，或直接写全局资源的路径。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄。只订阅全局资源时可以为 `NULL`。 |
| `cb`（C） | `WujiSubCallback` | — | — | — | 回调函数，不能为 `NULL`。每收到一帧调用一次，`kind` 为 `WUJI_FRAME_KIND_OK`。读取跟不上导致丢帧时调用一次，`kind` 为 `WUJI_FRAME_KIND_LAG`，`lag_count` 为丢弃的帧数。订阅结束时最后调用一次，`kind` 为 `WUJI_FRAME_KIND_END` 或 `WUJI_FRAME_KIND_ERROR`。本函数传给回调的 `timestamp_us` 固定为 0。线程规则见 [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#callbacks)。 |
| `user_data`（C） | `void *` | — | — | — | 调用方的任意指针，SDK 原样传给回调，可以为 `NULL`。 |
| `out_sub`（C） | `struct WujiSub **` | — | — | — | 成功时写入订阅句柄，用 `wuji_sub_close()` 关闭。 |

**返回**：Python 返回 `Subscription`。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在路径不存在、资源不支持订阅、设备已断开或订阅失败时抛出 `WujiException`。C 在 `cb`、`path` 或 `out_sub` 为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，路径在设备数据流与全局资源中都不存在时返回 `WUJI_STATUS_ERR_NOT_FOUND`。

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

manager = SdkManager.instance()
manager.auto_connect("right_hand")
sub = manager.subscribe("right_hand/joint_states")
frame = sub.recv()  # None until the first frame arrives
sub.close()
```

```c C theme={null}
static void on_frame(WujiFrameKind kind, const uint8_t *data, size_t len,
                     uint64_t timestamp_us, uint64_t lag_count, void *user_data) {
    if (kind == WUJI_FRAME_KIND_OK) {
        /* data holds len bytes of one raw frame */
    }
}

struct WujiSub *sub = NULL;
if (wuji_sub_open(NULL, "tf_static", on_frame, NULL, &sub) == WUJI_STATUS_OK) {
    /* ... */
    wuji_sub_close(sub);
}
```

### `Subscription`

订阅对象，接收一个数据流的帧。由 `subscribe()` 返回。

每个订阅最多缓存 1024 帧未读数据。读取跟不上时，最早的帧被丢弃，SDK 写一条警告日志，之后从缓存中最早的帧继续返回。设备断开或订阅关闭后，`recv()` 与 `recv_async()` 抛出 `WujiException`，缓存中剩余的帧不再返回。C 的订阅句柄是 `struct WujiSub *`。

```python Python theme={null}
class Subscription(Generic[T]): ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dtype` | `str` | — | — | — | 帧数据类型的名称。 |
| `stream_id` | `int` | — | — | — | 设备分配的流编号。订阅 SDK 计算的数据流与全局资源时为 0。 |

**适用设备**：全部设备

### `Subscription.recv()`

不等待地取出一帧：有未读的帧时返回最早的一帧，没有时返回 `None`。

```python Python theme={null}
class Subscription:
    def recv(self) -> Optional[T]: ...
```

**返回**：返回帧数据，类型由订阅的资源决定。没有未读的帧时返回 `None`。

**错误**：设备已断开时抛出 `WujiException`，消息为 `Device disconnected`。订阅已关闭时消息为 `Stream closed`。同一个订阅的 `recv_async()` 正在等待时，消息为 `Subscription is busy (concurrent access)`。

**适用设备**：全部设备

**示例**

```python Python theme={null}
import time
from wuji_sdk import SdkManager

manager = SdkManager.instance()
manager.auto_connect("right_hand")
sub = manager.subscribe("right_hand/joint_states")
while (frame := sub.recv()) is None:
    time.sleep(0.001)
print(frame)
sub.close()
```

### `Subscription.recv_async()`

异步等待下一帧，返回可以 `await` 的对象。

在 asyncio 协程里调用并 `await`，等待期间不阻塞事件循环。同一个订阅同时只能有一个 `recv_async()` 在等待。丢帧规则与 `recv()` 相同。

```python Python theme={null}
class Subscription:
    async def recv_async(self) -> T: ...
```

**返回**：返回帧数据，类型由订阅的资源决定。

**错误**：设备已断开时抛出 `WujiException`，消息为 `Device disconnected`。订阅已关闭时消息为 `Stream closed`。

**适用设备**：全部设备

**示例**

```python Python theme={null}
import asyncio
from wuji_sdk import SdkManager

async def main():
    manager = SdkManager.instance()
    manager.auto_connect("right_hand")
    sub = manager.subscribe("right_hand/joint_states")
    frame = await sub.recv_async()
    print(frame)
    sub.close()

asyncio.run(main())
```

### `Subscription.set_rate()` · `wuji_sub_set_rate()`

设置设备推送这个数据流的频率，返回设备实际采用的频率。

设备把请求换算成原生频率的整数分之一：分频系数 k 取原生频率除以请求频率后四舍五入的值，实际频率为原生频率除以 k 后四舍五入到整数 Hz。请求为 0 或不小于原生频率时，使用原生频率。

频率属于数据流：同一个数据流的全部订阅共用一个频率，后设置的生效。最后一个订阅关闭或设备重新连接后，恢复设备默认频率。只有设备直接产生的数据流可以调节，由其他数据流计算出的数据流跟随源数据流的频率，全局资源不能调节，固件不支持调节时也会报错。

```python Python theme={null}
class Subscription:
    def set_rate(self, frequency_hz: int) -> int: ...
```

```c C theme={null}
WujiStatus wuji_sub_set_rate(struct WujiSub * sub, uint16_t frequency_hz, uint16_t * out_actual_hz);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `frequency_hz` | Python：`int` C：`uint16_t` | Hz | 必填 | 0–65535 | 请求的频率。`0` 恢复设备默认频率。 |
| `sub`（C） | `struct WujiSub *` | — | — | — | 由 `wuji_sub_open()` 或专用订阅函数返回的订阅句柄，不能为 `NULL`。 |
| `out_actual_hz`（C） | `uint16_t *` | Hz | — | — | 成功时写入设备实际采用的频率，可以为 `NULL`。 |

**返回**：Python 返回设备实际采用的频率，单位为 Hz。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在数据流不能调节（由其他数据流计算、全局资源、固件不支持）时抛出 `WujiException`，`frequency_hz` 超出 0–65535 时抛出 `OverflowError`。C 在 `sub` 为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，数据流不能调节时返回 `WUJI_STATUS_ERR_UNSUPPORTED`，设备或通信出错时返回对应的状态码。

**适用设备**：全部设备

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

manager = SdkManager.instance()
manager.auto_connect("right_hand")
sub = manager.subscribe("right_hand/joint_states")
actual = sub.set_rate(100)
print(f"device applies {actual} Hz")
```

```c C theme={null}
uint16_t actual = 0;
if (wuji_sub_set_rate(sub, 100, &actual) == WUJI_STATUS_OK) {
    printf("device applies %u Hz\n", actual);
}
```

### `Subscription.close()` · `wuji_sub_close()`

关闭订阅。

Python 关闭后，再调用 `recv()` 或 `recv_async()` 抛出 `WujiException`。不调用时，对象被回收时自动关闭。一个数据流的最后一个订阅关闭后，SDK 停止从设备接收这条流。

C 的 `wuji_sub_close()` 通知后台线程退出并等它结束。回调最后收到一次 `WUJI_FRAME_KIND_END`，之前已收到 `WUJI_FRAME_KIND_END` 或 `WUJI_FRAME_KIND_ERROR` 时不再调用。函数返回后，回调不会再被调用。不能在这个订阅自己的回调里调用 `wuji_sub_close()`，否则线程互相等待，导致死锁。

```python Python theme={null}
class Subscription:
    def close(self) -> None: ...
```

```c C theme={null}
void wuji_sub_close(struct WujiSub * sub);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `sub`（C） | `struct WujiSub *` | — | — | — | 要关闭的订阅句柄，可以为 `NULL`，为 `NULL` 时不做任何事。 |

**错误**：Python 在同一个订阅的 `recv_async()` 正在等待时抛出 `WujiException`，消息为 `Subscription is busy (concurrent access)`。

**适用设备**：全部设备

### `CallbackSubscription`

回调订阅对象，由资源对象的 `subscribe_with_callback()` 返回，在后台线程接收数据并调用回调。

回调的线程与异常规则见 [Python 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/python.md#resources)。

```python Python theme={null}
class CallbackSubscription: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dtype` | `str` | — | — | — | 帧数据类型的名称。 |
| `is_active` | `bool` | — | — | — | 后台线程是否还在运行。调用 `close()`、设备断开或订阅结束后为 `False`。 |
| `received_count` | `int` | — | — | — | 已收到的帧数。 |
| `error_count` | `int` | — | — | — | 接收出错的次数，不含回调抛出的异常。 |

**适用设备**：全部设备

### `CallbackSubscription.close()` · `CallbackSubscription.__enter__()` · `CallbackSubscription.__exit__()`

停止回调订阅：停止后台线程，等当前回调执行完，再关闭订阅。也可以用 `with` 语句自动关闭。

`__enter__()` 返回对象本身，离开 `with` 代码块时 `__exit__()` 调用 `close()`。重复调用 `close()` 没有副作用。不调用时，对象被回收时后台线程收到停止信号后退出，但不等待当前回调结束。Python 解释器退出时，SDK 停止全部回调订阅。

```python Python theme={null}
class CallbackSubscription:
    def close(self) -> None: ...

class CallbackSubscription:
    def __enter__(self) -> 'CallbackSubscription': ...

class CallbackSubscription:
    def __exit__(self, *args: Any) -> None: ...
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `*args`（Python） | `Any` | — | 必填 | — | `with` 语句传入的异常信息，不使用。 |

**返回**：`close()` 与 `__exit__()` 无返回值。`__enter__()` 返回对象本身。

**适用设备**：全部设备

**示例**

```python Python theme={null}
import time
from wuji_sdk import SdkManager

manager = SdkManager.instance()
manager.auto_connect("left_glove")
with manager.tf_static().subscribe_with_callback(print) as sub:
    time.sleep(3)
print(sub.received_count)
```

## 发布

### `WujiDevice.publish()` · `SdkManager.publish()` · `wuji_pub_open()`

按路径打开一个发布流，用来向设备持续发送数据。

Python 返回 `Publisher`，发送的数据类型由资源决定。C 发送设备协议的原始字节。有专用发布接口的数据流（例如 WUJI Hand 2 的 `joint_command`）优先用专用接口。

```python Python theme={null}
class WujiDevice:
    def publish(self, path: str) -> Publisher: ...

class SdkManager:
    def publish(self, path: str) -> Publisher: ...
```

```c C theme={null}
WujiStatus wuji_pub_open(struct WujiDevice * dev, const char * path, struct WujiPub ** out_pub);
```

**同名同义的方法**：`WujiHand2.publish()`、`WujiGlove.publish()`

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `path` | Python：`str` C：`const char *` | — | 必填 | — | 数据流路径，写法见[资源路径](#paths)。`SdkManager.publish()` 的路径写成 `<名称>/<数据流路径>`。 |
| `dev`（C） | `struct WujiDevice *` | — | — | — | 设备句柄，不能为 `NULL`。 |
| `out_pub`（C） | `struct WujiPub **` | — | — | — | 成功时写入发布句柄，用 `wuji_pub_close()` 关闭。 |

**返回**：Python 返回 `Publisher`。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在路径不存在、资源不支持发布或打开失败时抛出 `WujiException`。C 在参数为 `NULL` 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，路径不存在时返回 `WUJI_STATUS_ERR_NOT_FOUND`，资源不支持发布时返回 `WUJI_STATUS_ERR_UNSUPPORTED`。

**适用设备**：全部设备

### `Publisher`

发布对象，向设备的一个数据流发送数据。由 `publish()` 返回。

C 的发布句柄是 `struct WujiPub *`。

```python Python theme={null}
class Publisher: ...
```

**字段**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `dtype` | `str` | — | — | — | 发送数据类型的名称。 |

**适用设备**：全部设备

### `Publisher.send()` · `wuji_pub_send()`

发送一帧数据，数据交给传输层即返回，不等设备应答。

```python Python theme={null}
class Publisher:
    def send(self, data: Any) -> None: ...
```

```c C theme={null}
WujiStatus wuji_pub_send(struct WujiPub * pubh, const uint8_t * buf, size_t len);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `data`（Python） | `Any` | — | 必填 | — | 要发送的数据，类型与数据流的数据类型一致。 |
| `pubh`（C） | `struct WujiPub *` | — | — | — | 由 `wuji_pub_open()` 返回的发布句柄，不能为 `NULL`。 |
| `buf`（C） | `const uint8_t *` | — | — | — | 一帧数据的设备协议原始字节。只有 `len` 为 0 时可以为 `NULL`。 |
| `len`（C） | `size_t` | B | — | — | `buf` 的字节数。 |

**返回**：Python 无返回值。C 成功时返回 `WUJI_STATUS_OK`。

**错误**：Python 在数据类型不对或发送失败时抛出 `WujiException`，同一个发布对象的 `send_async()` 还没完成时，消息为 `Publisher is busy (concurrent access)`。C 在 `pubh` 为 `NULL`、`buf` 为 `NULL` 而 `len` 不为 0 时返回 `WUJI_STATUS_ERR_INVALID_ARG`，设备已断开时返回 `WUJI_STATUS_ERR_DISCONNECTED`。

**适用设备**：全部设备

### `Publisher.send_async()`

异步发送一帧数据，返回可以 `await` 的对象。

在 asyncio 协程里调用并 `await`。数据较大时自动分片发送。

```python Python theme={null}
class Publisher:
    async def send_async(self, data: Any) -> None: ...
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `data`（Python） | `Any` | — | 必填 | — | 要发送的数据，类型与数据流的数据类型一致。 |

**返回**：无返回值。

**错误**：数据类型不对或发送失败时抛出 `WujiException`。

**适用设备**：全部设备

### `Publisher.close()` · `wuji_pub_close()`

关闭发布流，释放设备上为它占用的资源。

Python 关闭后，再调用 `send()` 会失败。不调用时，对象被回收时自动关闭。C 关闭并释放句柄。

```python Python theme={null}
class Publisher:
    def close(self) -> None: ...
```

```c C theme={null}
void wuji_pub_close(struct WujiPub * pubh);
```

**参数**

| 名称 | 类型 | 单位 | 默认值 | 取值范围 | 说明 |
| - | - | - | - | - | - |
| `pubh`（C） | `struct WujiPub *` | — | — | — | 要关闭的发布句柄，可以为 `NULL`，为 `NULL` 时不做任何事。 |

**错误**：Python 在关闭失败时抛出 `WujiException`，同一个发布对象的 `send_async()` 还没完成时，消息为 `Publisher is busy (concurrent access)`。

**适用设备**：全部设备

## 全局资源

全局资源不属于单台设备，由 SDK 合并已连接设备的数据，`tf` 与 `tf_static` 由 WUJI Glove 产生。订阅时合并当时已连接的全部 WUJI Glove，之后连接或重新连接的手套不会加入已有的订阅，要包含它们就关闭订阅后重新订阅。没有连接 WUJI Glove 时订阅失败，报路径不存在。全局资源不能调节频率。

### `tf_static`

WUJI Glove 的静态坐标变换，每只手套每秒发布一帧。

每帧 `FrameTransforms` 含两个变换，父坐标系都是手腕 `l_wrist`（右手为 `r_wrist`）：到手背 EMF 发射线圈 `l_hand_emf_tx`（`r_hand_emf_tx`）的变换，以及到手掌 IMU `l_palm_imu_link`（`r_palm_imu_link`）的变换。变换值来自手套当前使用的手部模型，标定更新手部模型后随之更新。时间戳是 SDK 发布这一帧时主机的 UTC 时间。

| 项目 | 内容 |
| - | - |
| 资源路径 | `tf_static` |
| 操作 | 订阅 |
| 数据类型 | [`FrameTransforms`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-glove-types#frame-transforms) |
| 单位 | 平移：m 旋转：单位四元数 |
| 取值范围 | — |
| 频率 | 每只 WUJI Glove 1 Hz |
| Python | `SdkManager.tf_static()` |
| C | `wuji_subscribe_tf_static` |
| CLI | `wuji sub tf_static` |

**适用设备**：全部设备（由 WUJI Glove 产生）

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

manager = SdkManager.instance()
manager.auto_connect("left_glove")
sub = manager.tf_static().subscribe()
print(sub.recv())  # None until the first frame arrives
```

### `tf`

WUJI Glove 的动态坐标变换，给出腰部坐标系到手腕的位姿，每收到一帧手掌 IMU 姿态数据发布一帧。

每帧 `FrameTransforms` 含一个变换，父坐标系为 `waist`，子坐标系为 `l_wrist` 或 `r_wrist`。旋转由手掌 IMU 的姿态与用户设置的偏移合成，平移等于用户设置的位置偏移。时间戳取自对应的手掌 IMU 帧。

偏移用 WUJI Glove 的参数 `visualization.waist_to_wrist_offset.position`（`[x, y, z]`，单位 m）与 `visualization.waist_to_wrist_offset.rpy`（`[roll, pitch, yaw]`，单位 °）设置，例如 `glove.set("visualization.waist_to_wrist_offset.position", [0.1, 0.15, 0.05])`。SDK 每帧重新读取，修改后立即生效。没有设置时，左手位置为 `[0.1, 0.15, 0.05]`、旋转为 `[0, 0, -90]`，右手位置为 `[0.1, -0.15, 0.05]`、旋转为 `[0, 0, 90]`。

| 项目 | 内容 |
| - | - |
| 资源路径 | `tf` |
| 操作 | 订阅 |
| 数据类型 | [`FrameTransforms`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-glove-types#frame-transforms) |
| 单位 | 平移：m 旋转：单位四元数 |
| 取值范围 | — |
| 频率 | 与 WUJI Glove 的 `imu_data/palm` 相同 |
| Python | `SdkManager.tf()` |
| C | `wuji_subscribe_tf` |
| CLI | `wuji sub tf` |

**适用设备**：全部设备（由 WUJI Glove 产生）

**示例**

```python Python theme={null}
from wuji_sdk import SdkManager

def on_tf(transforms):
    print(transforms)

manager = SdkManager.instance()
manager.auto_connect("left_glove")
sub = manager.tf().subscribe_with_callback(on_tf)
```

```c C theme={null}
static void on_tf(const WujiFrameTransforms *tf, void *user_data) {
    /* tf is valid only during this call */
}

struct WujiSub *sub = NULL;
if (wuji_subscribe_tf(on_tf, NULL, &sub) == WUJI_STATUS_OK) {
    /* ... */
    wuji_sub_close(sub);
}
```


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.