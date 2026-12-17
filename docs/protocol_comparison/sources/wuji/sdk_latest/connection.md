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

# 设备连接与共享

WUJI SDK 把设备发现、连接目标和连接后的本地别名分开处理。发现结果用于定位设备，连接由 SDK 管理，设备对象用于访问这条连接上的资源。发现、连接和断开的接口定义见 [Python 接口参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#connect)。

## 设备发现与连接目标

`SdkManager.scan()` 返回当前发现的设备，包括序列号、地址、传输方式和设备类型。扫描结果不是已建立的连接，连接前仍需选定目标。

| 连接方式 | 目标如何确定 | 选择条件 |
| - | - | - |
| `auto_connect()` | 当前发现的唯一设备 | 发现多台设备时改用显式目标 |
| `connect(sn=...)` | 设备序列号 | 需要明确选择某台设备时使用 |
| `connect(address=...)` | 指定设备地址 | 网络连接使用包含端口的地址 |
| `connect(handedness=...)` | 扫描结果中符合手性的唯一设备 | 同手性存在多台设备时改用序列号 |

`sn`、`address` 和 `handedness` 互斥，调用 `connect()` 时只能指定其中一个。返回的设备对象类型取决于实际连接的设备型号。

设备类型在扫描阶段即可读取。`DeviceType.Unknown` 表示扫描时未获取到类型，或当前 SDK 不识别该类型，不表示设备已经连接成功。

## 连接目标与本地别名

`device_name` 是当前连接的本地别名，用于后续按名称获取设备、区分多台设备和组织资源路径。它不参与设备选择，也不决定返回的设备对象类型。

例如，把别名设为 `wuji_hand_2` 不会把一台手套变成 WUJI Hand 2。应先通过序列号、地址或手性确定目标，再为连接指定别名。

别名必须非空，不能包含 `/` 或 `.`。同一进程连接多台设备时，为各连接使用不同别名。

Python 通过 `get_device()` 或 `get_connected_devices()` 获取已建立的连接。C 接口由调用方保存设备句柄，不提供相同的按别名查询接口。

## 共享与独占

`ConnectOptions.enable_bridge` 控制是否允许其他 SDK 实例通过当前进程访问已连接的设备。

| 设置 | 行为 |
| - | - |
| `True`，默认值 | 当前进程共享已连接的设备，其他 SDK 实例可通过共享连接访问 |
| `False` | 当前连接使用独占方式，其他实例不能通过本进程访问该设备 |

共享让可视化、监控和采集程序复用设备连接。持有物理连接的 SDK 实例是写入方，其他实例通过共享连接读取参数或订阅数据。共享连接拒绝参数写入与动作请求，不能作为多个控制程序同时写入设备的入口。

其他进程照常调用 `connect(sn=...)`，直接连接失败后会自动经共享连接接入。接入的进程调用 `disconnect()` 时只断开自己。持有连接的进程退出后，接入方的订阅随之结束。

共享选项与本地别名是不同的设置。更换别名不会解除设备占用，也不会替代断开连接。

同一进程重复连接已经活跃的同一设备会失败，前一次连接保持有效。需要继续访问时，复用已有对象或句柄。

## 连接、句柄与订阅的生命周期

连接由 SDK 持有，设备对象或句柄只是访问入口。Python 连接持续至显式断开或进程退出。

| 操作 | 对连接的影响 |
| - | - |
| 删除或替换 Python 设备变量 | 不会主动断开连接 |
| Python `device.disconnect()` | 断开对应设备连接 |
| Python `manager.disconnect_all()` | 断开当前管理器的全部设备连接 |
| C `wuji_dev_release()` | 释放设备句柄，不主动断开连接 |
| C `wuji_dev_disconnect()` | 断开设备连接，随后仍需释放句柄 |

长时间运行的程序应显式管理连接。Python 在清理路径中断开设备，C 在退出前先断开连接，再释放句柄。独占连接未关闭时，其他客户端可能无法接入该设备。

设备断开时，其订阅随之关闭。重新连接后，需要重新建立订阅，不能继续使用前一次连接的订阅句柄。订阅生命周期见[数据订阅与输出率](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/subscription.md#订阅生命周期)。

## 连接选项

具体字段、类型和默认值见[设备通信方式的连接选项](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/transport.md#连接选项)。首次同步与后台周期同步的区别见[时间同步与时间戳](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/time-sync.md)。

## 操作与参考

* 扫描、选择目标、连接与断开接口：见 [Python 接口参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#connect)
* 连接失败与设备占用：见[排查故障](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/troubleshooting.md)
* C 句柄与错误处理：见[C 接口参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md)


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.