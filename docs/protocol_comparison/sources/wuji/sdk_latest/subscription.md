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

# 数据订阅与输出率

订阅把设备持续输出的数据交给应用。资源决定数据含义，订阅句柄决定应用怎样接收以及何时停止接收。回调接收示例见 [WUJI Hand 2](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/subscribe-callback.md)与 [WUJI Glove](https://docs.wuji.tech/docs/zh/wuji-glove/v1.3/sdk-practice/subscribe-callback.md)。

## 数据源与订阅句柄

设备资源来自单个设备，例如关节状态、触觉或 IMU。全局资源由 SDK 聚合已连接设备的数据，例如 `tf` 和 `tf_static`。

| 维度 | 设备资源 | 全局资源 |
| - | - | - |
| Python 入口 | 设备对象上的资源方法 | `SdkManager` 上的全局资源方法 |
| C 入口 | 带设备句柄的订阅函数 | 不带设备句柄的全局订阅函数 |
| 数据来源 | 单台设备 | 多台已连接设备的聚合 |
| 查询入口 | `device.topics()` | `manager.global_topics()` |

资源描述中的 `can_sub` 表示是否支持订阅。订阅返回的帧类型由对应资源决定，应用应按该数据流的字段定义解释数据。

## 接收方式

| 方式 | Python 行为 | C 行为 |
| - | - | - |
| 同步非阻塞 | `recv()` 立即返回，暂无数据时返回 `None` | 通过回调接收 |
| 异步等待 | `await recv_async()` 等待下一帧 | 通过回调接收 |
| 后台回调 | `subscribe_with_callback()` 在后台接收并调用回调 | 订阅函数启动回调接收 |

`None` 表示当前没有数据，不等于设备已经断开。连接或流接收失败通过错误路径报告，不能把错误当作空帧处理。

C 回调通过 `WujiFrameKind` 区分可读帧、消费落后、流结束和错误。帧指针只在回调期间有效，需要保留的数据必须在回调返回前复制。

## 订阅生命周期

应用不再接收数据时，显式关闭订阅。

* Python `Subscription.close()` 关闭订阅并释放资源，关闭后继续接收会失败。
* Python `CallbackSubscription.close()` 停止后台接收、等待当前回调结束，并关闭底层订阅，也支持上下文管理器。
* C `wuji_sub_close()` 关闭订阅并等待后台线程结束，应在订阅自身的回调之外调用。

设备断开时，其订阅自动关闭。收到流结束或错误后，仍需清理持有的订阅句柄。设备重新连接后，重新建立订阅。

## 输出率的含义

输出率表示数据流向消费端输出完整数据单元的频率，不等同于硬件底层的采样率。传感器标量、姿态和周期广播通常使用 Hz，压力矩阵等帧数据使用 FPS。

设备将请求量化到支持的档位（原生输出率的整数分频），并返回实际生效值。应用应记录返回值，不假定请求值精确生效。参数、单位和取值范围见[输出率参数](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#set-rate)。

## 哪些流支持调节

只有设备直接输出的流支持调节输出率。

| 数据流类型 | 调节行为 |
| - | - |
| 设备直接输出的流 | 支持该功能的固件按可用档位应用请求 |
| 由其他流计算的派生流 | 跟随源流，不能独立通过此接口调节 |
| `tf_static` 等全局资源 | 由 SDK 聚合，不通过设备流接口调节 |

对不支持的流或固件调用时，Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_UNSUPPORTED`（`-8`）。各设备可调流见下表。

| 设备 | 可调流 | 跟随的派生流 |
| - | - | - |
| WUJI Glove | `emf_poses`、`tactile`、`tactile_zones`、`imu_raw/palm` | `hand_joint_angles`、`hand_skeleton`、`tip_poses`、`tactile_point_cloud`、`tactile_residual`、`tactile_binary`、`imu_data/palm` |
| WUJI Hand 2 | `joint_states`、`joint_diagnostics`、`imu` | — |

WUJI Hand 2 调节输出率要求固件 v2.3.0 及以上。2.1 Beta 的固件基线 v1.2.4 支持订阅 IMU 数据，但不支持调节输出率。

## 多个订阅共享输出率

输出率属于数据流，不属于单个订阅句柄。同一流的多个订阅共享设置，后一次写入生效。某个应用调整输出率时，其他订阅者也会收到该设置下的数据。

该设置不持久化。在最后一个订阅关闭或设备重连后，输出率恢复设备默认值。需要重新应用的设置应由应用在新订阅建立后配置。

WUJI Hand 2 的 `joint_states` 和 `joint_diagnostics` 来自同一条设备流，调节其中一个会影响两者。应用应把它们作为同一输出率设置管理。

## 操作与参考

* 建立订阅、接收和关闭接口：见 [Python 接口参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#subscribe)
* 时间戳含义与同步结果：见[时间同步与时间戳](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/time-sync.md)
* 帧字段与数据类型：见[通用数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md)

## 性能优化

### 减少不必要的订阅

只订阅实际需要的数据流，避免浪费带宽和 CPU：

```python theme={null}
# ✓ 只订阅需要的数据
sub_tactile = glove.tactile().subscribe()

# ✗ 不要订阅用不到的数据
# sub_imu = glove.imu_palm().subscribe()
```

### 及时关闭订阅

不再需要的订阅应及时关闭：

```python theme={null}
sub = glove.tactile().subscribe_with_callback(callback=on_data)
# ... 完成数据采集
sub.close()  # 释放资源
```


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.