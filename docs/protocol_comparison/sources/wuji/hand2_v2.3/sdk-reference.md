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

# SDK 接口索引

本页按功能列出 WUJI Hand 2 能用的 WUJI SDK Python 接口、C 接口与 WUJI CLI 命令，每一行链接到写明参数、单位、返回值和错误的条目。全部设备的接口见[接口与命令索引](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/index.md)。

WUJI Hand 2.3 URDF 暂未公开发布（进度见[加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/load-model.md)），IMU 坐标系查询方法见 [IMU 数据参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#imu)。

本页对应 WUJI SDK `2026.12.7` 与 WUJI CLI `2026.12.7`。

## [C 接口约定](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [释放设备句柄，不断开设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#dev-release) | — | `wuji_dev_release` | — | 全部设备 |
| [释放 `wuji_dev_get()` 返回的字节缓冲区。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#buffer-free) | — | `wuji_buffer_free` | — | 全部设备 |
| [释放 `wuji_dev_list_params()` 返回的参数数组，连同每一项的 `path` 字符串。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#param-array-free) | — | `wuji_param_array_free` | — | 全部设备 |
| [释放 `wuji_dev_list_topics()` 或 `wuji_list_global_topics()` 返回的话题数组，连同每一项的 `path` 字符串。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#topic-array-free) | — | `wuji_topic_array_free` | — | 全部设备 |
| [释放 `wuji_scan_devices()` 返回的设备数组。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#discovered-device-free) | — | `wuji_discovered_device_free` | — | 全部设备 |
| [释放 `wuji_scan()` 返回的设备数组。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#discovered-free) | — | `wuji_discovered_free` | — | 全部设备 |
| [释放 `wuji_hand_2_get_hw_version()` 或 `wuji_glove_get_hw_version()` 写入的 `WujiHwVersion`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#hw-version-free) | — | `wuji_hw_version_free` | — | WUJI Hand 2、WUJI Glove |
| [释放 `WujiUserInfo` 里由 SDK 分配的字符串，并把对应指针置为 `NULL`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#user-info-free) | — | `wuji_user_info_free` | — | 全部设备 |
| [释放 `wuji_list_users()` 返回的用户数组，连同每一项里的字符串。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#user-info-array-free) | — | `wuji_user_info_array_free` | — | 全部设备 |
| [释放录制器，不影响已经开始的录制会话。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#topic-recorder-free) | — | `wuji_topic_recorder_free` | — | 全部设备 |
| [释放录制会话句柄，会话仍在录制时先停止录制。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md#recording-handle-free) | — | `wuji_recording_handle_free` | — | 全部设备 |
| [释放 `wuji_recording_handle_stop()` 写入的摘要里的通道数组，并把摘要清零。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c#recording-summary-free) | — | `wuji_recording_summary_free` | — | 全部设备 |

## [设备发现与连接接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [SDK 管理器，负责发现设备、建立与断开连接，并按路径访问已连接设备的资源。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#sdk-manager) | `SdkManager` | — | — | 全部设备 |
| [取得 SDK 实例并完成初始化。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#sdk-instance) | `SdkManager.instance` | `wuji_init` | — | 全部设备 |
| [把排队中的 SDK 日志与故障码历史写入文件后返回，C 程序退出前调用。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#sdk-shutdown) | — | `wuji_shutdown` | — | 全部设备 |
| [返回 WUJI SDK 的版本号，格式为 `YYYY.M.D`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#version) | `__version__` | `wuji_version` | — | 全部设备 |
| [设置 SDK 日志的输出级别。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#log-level) | `set_log_level` | — | — | 全部设备 |
| [扫描通过网络可以连接的设备，返回每台设备的序列号、地址、连接方式、设备类型、手性与固件版本。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#scan) | `SdkManager.scan` | `wuji_scan_devices` | — | 全部设备 |
| [扫描设备，返回的 `WujiDiscovered` 结构不含手性与固件版本。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#scan-legacy) | — | `wuji_scan` | — | 全部设备 |
| [按序列号、地址或手性连接一台设备，返回设备句柄。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#connect) | `SdkManager.connect` | `wuji_connect` | — | 全部设备 |
| [`WujiConnectTarget.kind` 的取值，选择 `wuji_connect()` 按序列号、地址还是手性连接。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#connect-target-kind) | — | `WUJI_CONNECT_TARGET_KIND_SN` `WUJI_CONNECT_TARGET_KIND_ADDR` `WUJI_CONNECT_TARGET_KIND_HANDEDNESS` | — | 全部设备 |
| [扫描设备，只发现一台时连接它，并用 `device_name` 命名这条连接。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#auto-connect) | `SdkManager.auto_connect` | `wuji_auto_connect` | — | 全部设备 |
| [按连接时指定的名称取得设备句柄。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#get-device) | `SdkManager.get_device` | — | — | 全部设备 |
| [列出全部已连接的设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#connected-devices) | `SdkManager.get_connected_devices` | — | — | 全部设备 |
| [断开设备连接。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#disconnect) | `WujiDevice.disconnect` `SdkManager.disconnect` | `wuji_dev_disconnect` | — | 全部设备 |
| [断开全部已连接的设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#disconnect-all) | `SdkManager.disconnect_all` | — | — | 全部设备 |
| [返回默认的连接选项。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#connect-options-default) | — | `wuji_connect_options_default` | — | 全部设备 |
| [一台已连接设备的通用句柄，提供按路径读写资源、订阅与发布。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#wuji-device) | `WujiDevice` | — | — | 全部设备 |
| [用通用设备句柄构造 `WujiHand2` 或 `WujiGlove`，取得设备专属接口。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#device-class-init) | `WujiHand2.__init__` | — | — | WUJI Hand 2、WUJI Glove |
| [把设备的序列号、连接名称或型号编号复制到调用方的缓冲区。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#dev-strings) | — | `wuji_dev_serial_number` `wuji_dev_device_name` `wuji_dev_model` | — | 全部设备 |
| [读取设备类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#dev-device-type) | — | `wuji_dev_device_type` | — | 全部设备 |
| [读取已连接设备的手性。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#dev-handedness) | — | `wuji_dev_handedness` | — | 全部设备 |
| [返回设备的连接方式。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#dev-transport) | — | `wuji_dev_transport` | — | 全部设备 |
| [返回连接当前是否有效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#dev-is-connected) | — | `wuji_dev_is_connected` | — | 全部设备 |
| [把 SDK 为这台设备保存在主机上的参数写入当前 SDK 用户的参数文件。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#save-params) | `WujiHand2.save_params` | — | — | WUJI Hand 2、WUJI Glove |
| [立即与设备执行一次时间同步，并返回同步结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#sync-time) | `WujiDevice.sync_time` `WujiHand2.sync_time` | `wuji_dev_sync_time` | — | 全部设备、WUJI Hand 2 |
| [判断在线关节位图 `mask` 的第 `i` 位是否为 1。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#joint-online) | — | `WUJI_JOINT_ONLINE` | — | WUJI Hand 2 |
| [头文件用来标记已弃用函数的宏。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md#deprecated-macro) | — | `WUJI_DEPRECATED` | — | 全部设备 |

## [错误与故障码](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [WUJI SDK 的 Python 接口全部错误的基类，继承 `Exception`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors#wuji-exception) | `WujiException` | — | — | 全部设备 |
| [目标节点不在设备内部总线上，请求没有发出。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#node-offline-error) | `NodeOfflineError` | — | — | 全部设备 |
| [C 函数的返回状态，取值与含义见本节的表格。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#wuji-status) | — | `WujiStatus` | — | 全部设备 |
| [返回当前线程上最近一次出错的信息。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#last-error) | — | `wuji_last_error` | — | 全部设备 |
| [按完整故障码查询故障的名称、等级、清除方式、说明、原因与处理办法，适用于全部设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#describe-error) | `describe_error` | `wuji_describe_error` | — | 全部设备 |
| [按 16 位故障码查询 WUJI Hand 2 故障的名称、等级、清除方式、说明、原因与处理办法。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors.md#hand-2-describe-error) | `WujiHand2.describe_error` | `wuji_hand_2_describe_error` | — | WUJI Hand 2 |
| [一个故障码的说明，由 `describe_error()` 与 `WujiHand2.describe_error()` 返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors#error-info) | `ErrorInfo` | `WujiErrorInfo` | — | 全部设备 |
| [读取 WUJI Hand 2 一个关节当前的故障码，`0` 表示没有活动的故障。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/errors#joint-error-code) | `JointHandle.error_code` `JointErrorCodeResource` `JointErrorCodeResource.get` | `wuji_hand_2_get_joint_error_code` | — | WUJI Hand 2 |

## [录制接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [创建录制器，设置 MCAP 文件的压缩方式和分块大小。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#topic-recorder) | `TopicRecorder` `TopicRecorder.__init__` | `wuji_topic_recorder_create` | — | 全部设备 |
| [登记一个要录制的话题。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#topic-recorder-record) | `TopicRecorder.record` | `wuji_topic_recorder_record` | — | 全部设备 |
| [按已登记的通道开始一个录制会话，写入指定的 MCAP 文件。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#topic-recorder-start) | `TopicRecorder.start` | `wuji_topic_recorder_start` | — | 全部设备 |
| [录制会话的控制句柄，由 `TopicRecorder.start()` 返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording#recording-handle) | `RecordingHandle` | — | — | 全部设备 |
| [暂停录制，返回时暂停已经生效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-pause) | `RecordingHandle.pause` | `wuji_recording_handle_pause` | — | 全部设备 |
| [恢复已暂停的录制，返回时恢复已经生效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-resume) | `RecordingHandle.resume` | `wuji_recording_handle_resume` | — | 全部设备 |
| [停止录制，写完并关闭 MCAP 文件，返回录制摘要。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-stop) | `RecordingHandle.stop` | `wuji_recording_handle_stop` | — | 全部设备 |
| [监控录制状态：正在录制或已暂停、已写入的消息数和录制时长。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-status) | `RecordingHandle.subscribe_status` `StatusStream` `StatusStream.__aiter__` `StatusStream.__anext__` | `wuji_recording_handle_watch_status` | — | 全部设备 |
| [监控录制质量指标：丢帧率、帧间隔抖动、通道间同步偏差和每个通道的状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-metrics) | `RecordingHandle.subscribe_metrics` `MetricsStream` `MetricsStream.__aiter__` `MetricsStream.__anext__` | `wuji_recording_handle_watch_metrics` | — | 全部设备 |
| [监控录制质量告警：某项质量指标持续超过阈值时收到一条告警。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-alerts) | `RecordingHandle.subscribe_alerts` `AlertStream` `AlertStream.__aiter__` `AlertStream.__anext__` | `wuji_recording_handle_watch_alerts` | — | 全部设备 |
| [关闭一个录制监控，等回调执行完后释放监控句柄。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/recording.md#recording-monitor-close) | — | `wuji_recording_subscription_close` | — | 全部设备 |

## [动作重定向接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [重定向会话对象。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#retarget-session) | `RetargetSession` | `WujiRetargetSession` | — | WUJI Hand 2 |
| [按目标手型和左右手创建会话，使用 SDK 内置的该手型重定向配置与模型文件。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#retarget-create) | `RetargetSession.for_hand` | `wuji_retarget_session_create` | — | WUJI Hand 2 |
| [计算一帧：输入 21 个关键点，输出 20 个关节角，顺序与 WUJI Hand 2 的关节编号一致。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#retarget-step) | `RetargetSession.step` | `wuji_retarget_session_step` | — | WUJI Hand 2 |
| [清除会话保留的上一帧解和滤波状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#retarget-reset) | `RetargetSession.reset` | `wuji_retarget_session_reset` | — | WUJI Hand 2 |
| [释放 C 会话句柄。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#retarget-free) | — | `wuji_retarget_session_free` | — | WUJI Hand 2 |
| [重定向的目标手型，决定使用哪套内置配置。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md#hand-model) | `HandModel` | `WujiHandModel` | — | WUJI Hand 2 |

## [订阅、发布与路径访问接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [列出设备的全部公开资源，以及每个资源支持的操作。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#resources) | `WujiDevice.resources` | — | — | 全部设备 |
| [列出设备上可以读取或写入的参数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#params) | `WujiDevice.params` | `wuji_dev_list_params` | — | 全部设备 |
| [列出这台设备可以订阅或发布的数据流，不含全局资源。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#topics) | `WujiDevice.topics` | `wuji_dev_list_topics` | — | 全部设备 |
| [列出设备上报的节点路径。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#nodes) | `WujiHand2.nodes` | — | — | WUJI Hand 2、WUJI Glove |
| [列出全部已连接设备的数据流，每项带连接名称，不含全局资源。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#all-topics) | `SdkManager.get_all_topics` | — | — | 全部设备 |
| [列出当前可以订阅的全局资源，例如 `tf` 与 `tf_static`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#global-topics) | `SdkManager.global_topics` | `wuji_list_global_topics` | — | 全部设备 |
| [按路径读取一个参数的当前值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#get) | `WujiDevice.get` `SdkManager.get` | `wuji_dev_get` | — | 全部设备 |
| [按路径写入一个参数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#set) | `WujiDevice.set` `SdkManager.set` | `wuji_dev_set` | — | 全部设备 |
| [按路径执行一个动作资源，例如 `reboot`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#execute) | `WujiDevice.execute` `SdkManager.execute` | `wuji_dev_execute` | — | 全部设备 |
| [按路径订阅一个数据流。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#subscribe) | `WujiDevice.subscribe` `SdkManager.subscribe` | `wuji_sub_open` | — | 全部设备 |
| [订阅对象，接收一个数据流的帧。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#subscription) | `Subscription` | — | — | 全部设备 |
| [不等待地取出一帧：有未读的帧时返回最早的一帧，没有时返回 `None`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#recv) | `Subscription.recv` | — | — | 全部设备 |
| [异步等待下一帧，返回可以 `await` 的对象。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#recv-async) | `Subscription.recv_async` | — | — | 全部设备 |
| [设置设备推送这个数据流的频率，返回设备实际采用的频率。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#set-rate) | `Subscription.set_rate` | `wuji_sub_set_rate` | — | 全部设备 |
| [关闭订阅。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#sub-close) | `Subscription.close` | `wuji_sub_close` | — | 全部设备 |
| [回调订阅对象，由资源对象的 `subscribe_with_callback()` 返回，在后台线程接收数据并调用回调。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#callback-subscription) | `CallbackSubscription` | — | — | 全部设备 |
| [停止回调订阅：停止后台线程，等当前回调执行完，再关闭订阅。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#callback-close) | `CallbackSubscription.close` `CallbackSubscription.__enter__` `CallbackSubscription.__exit__` | — | — | 全部设备 |
| [按路径打开一个发布流，用来向设备持续发送数据。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#publish) | `WujiDevice.publish` `SdkManager.publish` | `wuji_pub_open` | — | 全部设备 |
| [发布对象，向设备的一个数据流发送数据。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#publisher) | `Publisher` | — | — | 全部设备 |
| [发送一帧数据，数据交给传输层即返回，不等设备应答。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#send) | `Publisher.send` | `wuji_pub_send` | — | 全部设备 |
| [异步发送一帧数据，返回可以 `await` 的对象。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription#send-async) | `Publisher.send_async` | — | — | 全部设备 |
| [关闭发布流，释放设备上为它占用的资源。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#pub-close) | `Publisher.close` | `wuji_pub_close` | — | 全部设备 |
| [WUJI Glove 的静态坐标变换，每只手套每秒发布一帧。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#tf-static) | `SdkManager.tf_static()` | `wuji_subscribe_tf_static` | [`wuji sub tf_static`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | 全部设备（由 WUJI Glove 产生） |
| [WUJI Glove 的动态坐标变换，给出腰部坐标系到手腕的位姿，每收到一帧手掌 IMU 姿态数据发布一帧。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#tf) | `SdkManager.tf()` | `wuji_subscribe_tf` | [`wuji sub tf`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | 全部设备（由 WUJI Glove 产生） |

## [通用数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [带时间戳数据的公共帧头，记录帧序号、时间戳与坐标系名称。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#frame-header) | `FrameHeader` `FrameHeader.__init__` | `WujiFrameHeader` | — | WUJI Hand 2、WUJI Glove |
| [三维向量，三个分量都是 64 位浮点数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#vector3-f64) | `Vector3F64` `Vector3F64.__init__` | `WujiVector3F64` | — | WUJI Hand 2、WUJI Glove |
| [表示三维姿态的四元数，分量顺序为 x、y、z、w，w 为实部。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#quaternion) | `Quaternion` `Quaternion.__init__` | `WujiQuaternionF64` | — | WUJI Hand 2、WUJI Glove |
| [一帧 IMU 数据：姿态、角速度、线加速度及各自的协方差，字段与 ROS 的 `sensor_msgs/Imu` 相同。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#imu-data) | `ImuData` `ImuData.raw` | `WujiImuData` | — | WUJI Hand 2、WUJI Glove |
| [带类型的 IMU 订阅回调，`wuji_hand_2_subscribe_imu()`、`wuji_glove_subscribe_imu_*()` 与 `wuji_glove_subscribe_imu_data_*()` 每收到一帧调用一次。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#imu-data-callback) | — | `WujiImuDataSubCallback` | — | WUJI Hand 2、WUJI Glove |
| [硬件版本号，格式为主版本.次版本.修订号。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#hw-version) | `HwVersion` `HwVersion.__init__` | `WujiHwVersion` | — | WUJI Hand 2、WUJI Glove |
| [设备类型，扫描时即可得到。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#device-type) | `DeviceType` | `WujiDeviceType` | — | 全部设备 |
| [设备的左右手。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#handedness) | `Handedness` | `WujiHandedness` | — | 全部设备 |
| [发现设备时使用的传输方式。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#transport-type) | `TransportType` | `WujiTransportType` | — | 全部设备 |
| [扫描得到的一台设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#discovered-device) | `DiscoveredDevice` | `WujiDiscoveredDevice` | — | 全部设备 |
| [旧版扫描函数 `wuji_scan()` 返回的设备信息，没有左右手与固件版本字段。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#discovered-legacy) | — | `WujiDiscovered` | — | 全部设备 |
| [已连接设备的基本信息，由设备对象的 `info` 属性返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#device-info) | `DeviceInfo` | — | — | 全部设备 |
| [连接设备时的超时、重试、多实例共享与时间同步设置。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#connect-options) | `ConnectOptions` `ConnectOptions.__init__` | `WujiConnectOptions` | — | 全部设备 |
| [C 的连接目标：按序列号、地址或左右手选择要连接的设备，传给 `wuji_connect()`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#connect-target) | — | `WujiConnectTarget` | — | 全部设备 |
| [`wuji_init()` 的初始化选项。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#init-options) | — | `WujiInitOptions` | — | 全部设备 |
| [一个设备资源的路径与支持的操作，由设备对象的 `resources()` 返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#resource) | `Resource` | — | — | 全部设备 |
| [一个可读写参数的路径与访问权限。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#param) | `Param` | `WujiParam` | — | 全部设备 |
| [一个话题（数据流）的路径。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#topic) | `Topic` | `WujiTopic` | — | 全部设备 |
| [C 话题的范围。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#resource-scope) | — | `WujiResourceScope` | — | 全部设备 |
| [设备上一个节点的路径，由设备对象的 `nodes()` 返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#node-info) | `NodeInfo` | — | — | 全部设备 |
| [C 设备句柄，由 `wuji_connect()` 等连接函数返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#device-handle) | — | `WujiDevice` | — | 全部设备 |
| [C 订阅句柄，由 `wuji_sub_open()` 与各设备的 `*_subscribe_*()` 函数返回，用 `wuji_sub_close()` 关闭。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#sub-handle) | — | `WujiSub` | — | 全部设备 |
| [C 发布句柄，由 `wuji_pub_open()` 返回，用 `wuji_pub_close()` 关闭。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#pub-handle) | — | `WujiPub` | — | 全部设备 |
| [C 订阅回调与录制回调收到的帧类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#frame-kind) | — | `WujiFrameKind` | — | 全部设备 |
| [通用订阅回调，`wuji_sub_open()` 每收到一帧调用一次，收到 `WUJI_FRAME_KIND_LAG` 时也调用。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#sub-callback) | — | `WujiSubCallback` | — | 全部设备 |
| [C 录制会话句柄，由 `wuji_topic_recorder_start()` 返回。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-handle) | — | `WujiRecordingHandle` | — | 全部设备 |
| [C 录制配置句柄，由 `wuji_topic_recorder_create()` 创建，用 `wuji_topic_recorder_record()` 登记要录制的话题，用 `wuji_topic_recorder_free()` 释放。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#topic-recorder) | — | `WujiTopicRecorder` | — | 全部设备 |
| [C 录制监视句柄，由 `wuji_recording_handle_watch_status()`、`wuji_recording_handle_watch_metrics()` 与 `wuji_recording_handle_watch_alerts()` 返回，用 `wuji_recording_subscription_close()` 关闭。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-subscription) | — | `WujiRecordingSubscription` | — | 全部设备 |
| [C 录制选项，传给 `wuji_topic_recorder_create()`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-options) | — | `WujiRecordingOptions` | — | 全部设备 |
| [录制文件的压缩方式。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#recording-compression) | — | `WujiRecordingCompression` | — | 全部设备 |
| [录制会话的状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#recording-state) | — | `WujiRecordingState` | — | 全部设备 |
| [录制会话的实时状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#recording-status) | `RecordingStatus` | `WujiRecordingStatus` | — | 全部设备 |
| [C 录制状态回调，由 `wuji_recording_handle_watch_status()` 注册。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-status-callback) | — | `WujiRecordingStatusCallback` | — | 全部设备 |
| [录制中一个通道的健康状况，是质量指标 `channels` 的元素。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#channel-health) | `ChannelHealth` | `WujiRecordingChannelHealth` | — | 全部设备 |
| [通道是否在线。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#channel-status) | `ChannelStatus` | — | — | 全部设备 |
| [录制过程中的实时质量指标。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#quality-metrics) | `QualityMetrics` | `WujiRecordingMetrics` | — | 全部设备 |
| [C 录制质量指标回调，由 `wuji_recording_handle_watch_metrics()` 注册。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-metrics-callback) | — | `WujiRecordingMetricsCallback` | — | 全部设备 |
| [录制质量告警，某项质量指标超过阈值时产生。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#recording-alert) | `RecordingAlert` | `WujiRecordingAlert` | — | 全部设备 |
| [C 录制质量告警回调，由 `wuji_recording_handle_watch_alerts()` 注册。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#recording-alert-callback) | — | `WujiRecordingAlertCallback` | — | 全部设备 |
| [一次录制的质量汇总，是录制汇总 `quality` 字段的值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#quality-summary) | `QualitySummary` | `WujiRecordingQualitySummary` | — | 全部设备 |
| [一个 MCAP 通道实际写入的消息数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#channel-summary) | `ChannelRecordingSummary` | `WujiRecordingChannelSummary` | — | 全部设备 |
| [停止录制时得到的会话汇总。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#recording-summary) | `RecordingSummary` | `WujiRecordingSummary` | — | 全部设备 |
| [一个 SDK 用户的信息。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#user-info) | `SdkUserInfo` | `WujiUserInfo` | — | 全部设备 |
| [`wuji_update_user()` 要修改的字段。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#user-update) | — | `WujiUserUpdate` | — | 全部设备 |
| [用户数据导出、导入或预览报告里的一个组件。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md#user-data-component) | `UserDataComponent` | — | — | 全部设备 |
| [`SdkManager.export_user_data()` 的结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#user-data-export-report) | `UserDataExportReport` | — | — | 全部设备 |
| [`SdkManager.import_user_data()` 的结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#user-data-import-report) | `UserDataImportReport` | — | — | 全部设备 |
| [`SdkManager.preview_user_data()` 的结果，只检查数据包，不导入。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#user-data-preview) | `UserDataPreview` | — | — | 全部设备 |
| [一次时间同步的结果，`sync_time()` 与 `wuji_dev_sync_time()`、`wuji_glove_sync_time()` 的返回类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#time-sync-result) | `TimeSyncResult` | `WujiTimeSyncResult` | — | 全部设备 |

## [用户与数据管理接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [创建一个 SDK 用户，不切换当前用户。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#create-user) | `SdkManager.create_user` | `wuji_create_user` | [`wuji user create <NAME>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-create) | 全部设备 |
| [列出本机全部 SDK 用户，包括默认用户。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#list-users) | `SdkManager.list_users` | `wuji_list_users` | [`wuji user list`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-list) | 全部设备 |
| [读取当前 SDK 用户的信息。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#current-user) | `SdkManager.current_user` | `wuji_current_user` | [`wuji user show`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-show) | 全部设备 |
| [切换当前 SDK 用户，已连接的设备立即改用这个用户保存的 SDK 参数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#switch-user) | `SdkManager.switch_user` | `wuji_switch_user` | [`wuji user switch <NAME>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-switch) | 全部设备 |
| [切换到默认用户，已连接的设备立即改用默认用户的 SDK 参数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#switch-to-default-user) | `SdkManager.switch_to_default_user` | `wuji_switch_to_default_user` | — | 全部设备 |
| [修改 SDK 用户的用户名、备注或外部编号，没有指定的项保持不变。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#update-user) | `SdkManager.update_user` | `wuji_update_user` | [`wuji user rename <PREVIOUS_NAME> <NEW_NAME>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-rename) | 全部设备 |
| [删除一个 SDK 用户，连同这个用户在本机保存的全部数据。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#delete-user) | `SdkManager.delete_user` | `wuji_delete_user` | [`wuji user delete <NAME>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-delete) | 全部设备 |
| [把一个 SDK 用户的数据导出为 zip 导出包。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#export-user-data) | `SdkManager.export_user_data` | `wuji_user_data_export` | [`wuji user export <PATH>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-export) | 全部设备 |
| [校验导出包能否导入，不写入任何数据。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#preview-user-data) | `SdkManager.preview_user_data` | `wuji_user_data_preview` | [`wuji user import <PATH> --preview`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-import) | 全部设备 |
| [导入导出包，把数据恢复到导出包所属的 SDK 用户。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/users.md#import-user-data) | `SdkManager.import_user_data` | `wuji_user_data_import` | [`wuji user import <PATH>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-import) | 全部设备 |

## [WUJI Hand 2 数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [WUJI Hand 2 的整手控制模式。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#control-mode) | `ControlMode` | `WujiControlMode` | — | WUJI Hand 2 |
| [`set_constant()` 选择的前馈组合。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#feed-forward-mode) | `FeedForwardMode` | `WujiFeedForwardMode` | — | WUJI Hand 2 |
| [一个关节的 PD 增益 `kp`、`kd`，用于 `mit_params()` 的读写。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#mit-param) | `MitParam` `MitParam.__init__` | — | — | WUJI Hand 2 |
| [一个关节的指令：目标位置、目标速度与前馈力矩。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-command) | `JointCommand` `JointCommand.__init__` | `WujiJointCommand` | — | WUJI Hand 2 |
| [`joint_command` 指令流的发布者，用于发送整手关节指令。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-command-publisher) | `JointCommandPublisher` | `WujiJointCommandPublisher` | — | WUJI Hand 2 |
| [`WujiHand2.handedness()` 返回的对象，`get()` 返回 `"left"` 或 `"right"`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#handedness-resource) | `HandednessResource` | — | — | WUJI Hand 2 |
| [一个关节的状态：位置、速度与力矩。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-state-entry) | `JointStateEntry` | `WujiJointStateEntry` | — | WUJI Hand 2 |
| [`joint_states` 的一帧：本帧在线关节的状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-state-frame) | `JointStateFrame` `JointStateFrame.__len__` | `WujiJointStateFrame` | — | WUJI Hand 2 |
| [`wuji_hand_2_subscribe_joint_states()` 的回调类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-state-callback) | — | `WujiJointStateFrameSubCallback` | — | WUJI Hand 2 |
| [解码后的关节状态字：简化状态与三个限幅标志。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#status-word) | `StatusWord` | `WujiJointStatus` | — | WUJI Hand 2 |
| [一个关节的诊断数据：状态字、电流、母线电压、温度、故障码与总线通信质量。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-diagnostics-entry) | `JointDiagnosticsEntry` | `WujiJointDiagnosticsEntry` | — | WUJI Hand 2 |
| [`joint_diagnostics` 帧附带的通信质量摘要：主机与设备之间的数据流统计、请求统计与通信统计快照的状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#hand2-comm-summary) | `Hand2CommSummary` | `WujiHand2CommSummary` | — | WUJI Hand 2 |
| [`joint_diagnostics` 的一帧：本帧在线关节的诊断数据与通信质量摘要。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-diagnostics-frame) | `JointDiagnosticsFrame` `JointDiagnosticsFrame.__len__` | `WujiJointDiagnosticsFrame` | — | WUJI Hand 2 |
| [`wuji_hand_2_subscribe_joint_diagnostics()` 的回调类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-diagnostics-callback) | — | `WujiJointDiagnosticsFrameSubCallback` | — | WUJI Hand 2 |
| [整机诊断帧中的一个故障码。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#diagnostics-code) | `DiagnosticsCode` | `WujiDiagnosticsCode` | — | WUJI Hand 2、WUJI Glove |
| [整机诊断帧中部件的一个测量值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#diagnostics-value) | `DiagnosticsValue` | `WujiDiagnosticsValue` | — | WUJI Hand 2、WUJI Glove |
| [整机诊断帧中的一个部件：编号、名称、状态、等级、故障码与测量值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#diagnostics-entry) | `DiagnosticsEntry` | `WujiDiagnosticsEntry` | — | WUJI Hand 2、WUJI Glove |
| [`diagnostics` 帧记录可见部件的状态、等级、故障码与测量值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#diagnostics-frame) | `DiagnosticsFrame` | `WujiDiagnosticsFrame` | — | WUJI Hand 2、WUJI Glove |
| [`wuji_hand_2_subscribe_diagnostics()` 与 `wuji_glove_subscribe_diagnostics()` 的回调类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#diagnostics-callback) | — | `WujiDiagnosticsFrameSubCallback` | — | WUJI Hand 2、WUJI Glove |
| [`wuji_hand_2_export_flash_logs()` 的结果：导出文件的路径与日志条数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#flash-log-export) | — | `WujiFlashLogExport` | — | WUJI Hand 2 |
| [`mit_params` 资源的整手数据：20 个关节的 `MitParam`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#mit-params) | `MitParams` `MitParams.__len__` | — | — | WUJI Hand 2 |
| [`effort_limit` 资源的整手数据：20 个关节的力矩上限或电流上限。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#effort-limit-vec) | `EffortLimitVec` `EffortLimitVec.__len__` | — | — | WUJI Hand 2 |
| [`joint_command` 资源的一帧：序号与 20 个关节的指令。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-command-frame) | `JointCommandFrame` | — | — | WUJI Hand 2 |
| [按关节排列的控制模式，保留用于兼容。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#control-mode-vec) | `ControlModeVec` `ControlModeVec.__len__` | — | — | WUJI Hand 2 |
| [整手关节状态帧，当前没有接口返回这个类型。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-state) | `JointState` `JointState.__len__` | — | — | WUJI Hand 2 |
| [`JointState` 中一个关节的状态。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types#joint-entry) | `JointEntry` | — | — | WUJI Hand 2 |
| [一个关节按严重等级分开的当前故障码。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#error-status) | `ErrorStatus` `ErrorStatus.__init__` | — | — | WUJI Hand 2 |
| [一条故障历史记录。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#error-log-entry) | `ErrorLogEntry` `ErrorLogEntry.__init__` | — | — | WUJI Hand 2 |
| [一个关节的故障历史。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#error-log) | `ErrorLog` `ErrorLog.__len__` | — | — | WUJI Hand 2 |
| [一个关节电机端编码器的标定结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#enc1-calib-result) | `Enc1CalibResult` | — | — | WUJI Hand 2 |
| [一个关节输出端编码器的标定结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#enc2-calib-result) | `Enc2CalibResult` | — | — | WUJI Hand 2 |
| [20 个关节的电机端编码器标定结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#enc1-calib-result-vec) | `Enc1CalibResultVec` `Enc1CalibResultVec.__len__` | — | — | WUJI Hand 2 |
| [20 个关节的输出端编码器标定结果。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#enc2-calib-result-vec) | `Enc2CalibResultVec` `Enc2CalibResultVec.__len__` | — | — | WUJI Hand 2 |

## [WUJI Hand 2 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md)

| 功能 | Python | C | CLI | 适用设备 |
| - | - | - | - | - |
| [WUJI Hand 2 的 Python 设备对象，提供本页的全部方法。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#wuji-hand-2) | `WujiHand2` | — | — | WUJI Hand 2 |
| [读取设备是左手还是右手。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#handedness) | `WujiHand2.handedness` | `wuji_hand_2_get_handedness` | — | WUJI Hand 2 |
| [读取设备固件版本字符串。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#firmware-version) | `WujiHand2.firmware_version()` | `wuji_hand_2_get_firmware_version` | [`wuji get firmware_version`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) | WUJI Hand 2 |
| [读取设备主控板的出厂硬件版本 `major.minor.patch`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#hw-version) | `WujiHand2.hw_version()` | `wuji_hand_2_get_hw_version` | [`wuji get hw_version`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) | WUJI Hand 2 |
| [读取或保存设备的静态 IPv4 地址，保存的地址在设备重启后生效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#ip-address) | `WujiHand2.ip()` | `wuji_hand_2_get_ip` `wuji_hand_2_set_ip` | [`wuji get ip_address`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) [`wuji set ip_address <value>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) [`wuji device set-ip`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-set-ip) | WUJI Hand 2 |
| [读取或保存设备与 WUJI SDK 通信使用的 UDP 数据端口，保存的端口在设备重启后生效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#data-port) | `WujiHand2.port()` | `wuji_hand_2_get_port` `wuji_hand_2_set_port` | [`wuji get data_port`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) [`wuji set data_port <value>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) [`wuji device set-ip`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-set-ip) | WUJI Hand 2 |
| [重启设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#reboot) | `WujiHand2.reboot()` | `wuji_hand_2_reboot` | [`wuji device reboot`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-reboot) | WUJI Hand 2 |
| [WUJI Hand 2 的关节数 20，C 整手数组的长度。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-count) | — | `WUJI_HAND_2_JOINT_COUNT` | — | WUJI Hand 2 |
| [取得关节句柄与手指句柄，用于对单个关节读写。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-navigation) | `WujiHand2.joints` `WujiHand2.fingers` `WujiHand2.joint` | — | — | WUJI Hand 2 |
| [单个关节的句柄，提供这个关节的使能、故障清除、零点、力矩限制、前馈与状态字接口。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-handle) | `JointHandle` | — | — | WUJI Hand 2 |
| [一根手指的句柄，用于取得这根手指 4 个关节的 `JointHandle`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#finger-handle) | `FingerHandle` `FingerHandle.j0` `FingerHandle.j1` `FingerHandle.j2` `FingerHandle.j3` `FingerHandle.joints` | — | — | WUJI Hand 2 |
| [取得关节名或手指名，不访问设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-label) | — | `wuji_hand_2_joint_label` `wuji_hand_2_finger_name` | — | WUJI Hand 2 |
| [在关节状态帧与诊断帧使用的 `nid` 和关节下标之间换算，不访问设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#nid-conversion) | `WujiHand2.nid_to_joint_index` `WujiHand2.joint_index_to_nid` | `wuji_hand_2_nid_to_joint_index` `wuji_hand_2_joint_index_to_nid` | — | WUJI Hand 2 |
| [读取或设置整手控制模式，20 个关节使用同一个模式。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode) | `WujiHand2.control_mode` `ControlModeResource` `ControlModeResource.set` `ControlModeResource.get` | `wuji_hand_2_set_control_mode` `wuji_hand_2_get_control_mode` | — | WUJI Hand 2 |
| [发布整手关节指令流，每帧给出 20 个关节的位置、速度与前馈力矩。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-command) | `WujiHand2.joint_command()` `JointCommandPublisher.send()` `JointCommandPublisher.close()` | `wuji_hand_2_joint_command_publish` `wuji_joint_command_publisher_send` `wuji_joint_command_publisher_close` | — | WUJI Hand 2 |
| [读写 20 个关节在当前控制模式下的 PD 增益 `kp`、`kd`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#mit-params) | `WujiHand2.mit_params()` | `wuji_hand_2_set_all_mit_params` `wuji_hand_2_set_all_mit_params_async` `wuji_hand_2_get_all_mit_params` | [`wuji get mit_params`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) [`wuji set mit_params <value>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) | WUJI Hand 2 |
| [读写 20 个关节在当前控制模式下的力矩上限或电流上限。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#effort-limit) | `WujiHand2.effort_limit()` | `wuji_hand_2_set_all_effort_limit` `wuji_hand_2_set_all_effort_limit_per_joint` `wuji_hand_2_get_all_effort_limit` | [`wuji get effort_limit`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) [`wuji set effort_limit <value>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) | WUJI Hand 2 |
| [读写单个关节在当前控制模式下的力矩上限或电流上限。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-effort-limit) | `JointHandle.effort_limit` `JointEffortLimitResource` `JointEffortLimitResource.set` `JointEffortLimitResource.get` | — | — | WUJI Hand 2 |
| [读写或清除施加在全部 20 个关节 `effort_limit` 上的持久化缩放比例。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#current-scale) | `WujiHand2.current_scale()` | `wuji_hand_2_set_current_scale` `wuji_hand_2_get_current_scale` `wuji_hand_2_clear_current_scale` | [`wuji get current_scale`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) [`wuji set current_scale <value>`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) | WUJI Hand 2 |
| [读取或设置整手位置指令低通滤波的截止频率，只在 `Position` 模式下生效。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#position-low-pass) | `WujiHand2.position_command_low_pass_cutoff_frequency` `PositionCommandLowPassCutoffFrequencyResource` `PositionCommandLowPassCutoffFrequencyResource.set` `PositionCommandLowPassCutoffFrequencyResource.get` | `wuji_hand_2_set_position_command_low_pass_cutoff_frequency` `wuji_hand_2_get_position_command_low_pass_cutoff_frequency` | — | WUJI Hand 2 |
| [使能或失能关节电机，作用于整手、掩码选中的关节或单个关节。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#enable-disable) | `WujiHand2.enable` `WujiHand2.disable` `JointHandle.enable` `JointHandle.disable` | `wuji_hand_2_enable` `wuji_hand_2_disable` | — | WUJI Hand 2 |
| [急停：立即关断全部关节的电机驱动输出。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#emergency-stop) | `WujiHand2.emergency_stop` | `wuji_hand_2_emergency_stop` | — | WUJI Hand 2 |
| [清除关节的故障，作用于整手、掩码选中的关节或单个关节。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#clear-fault) | `WujiHand2.clear_fault` `JointHandle.clear_fault` | `wuji_hand_2_clear_fault` | — | WUJI Hand 2 |
| [已弃用（固件 `v3.2.0` 及以上不可用，计划于 2027 年 2 月移除）。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#origin) | `WujiHand2.set_origin` `WujiHand2.clear_origin` `JointHandle.set_origin` `JointHandle.clear_origin` | `wuji_hand_2_set_origin` `wuji_hand_2_clear_origin` | — | WUJI Hand 2 |
| [选择关节启用常值前馈、速度查表前馈、两者或都不启用。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#set-constant) | `WujiHand2.set_constant` `JointHandle.constant` `JointConstantResource` `JointConstantResource.set` | `wuji_hand_2_set_constant` | — | WUJI Hand 2 |
| [启用或关闭关节的位置查表前馈。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#set-position-table) | `WujiHand2.set_position_table` `JointHandle.position_table` `JointPositionTableResource` `JointPositionTableResource.set` | `wuji_hand_2_set_position_table` | — | WUJI Hand 2 |
| [订阅整手关节状态：每个在线关节的位置、速度与力矩。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-states) | `WujiHand2.joint_states()` | `wuji_hand_2_subscribe_joint_states` | [`wuji sub joint_states`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | WUJI Hand 2 |
| [订阅设备内置 IMU 的加速度与角速度。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#imu) | `WujiHand2.imu()` | `wuji_hand_2_subscribe_imu` | [`wuji sub imu`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | WUJI Hand 2 |
| [订阅整机诊断，每秒一帧，含可见部件的状态、等级、故障码与测量值。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#diagnostics-stream) | `WujiHand2.diagnostics()` | `wuji_hand_2_subscribe_diagnostics` | [`wuji sub diagnostics`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | WUJI Hand 2 |
| [订阅整手关节诊断：每个在线关节的状态字、电流、母线电压、温度、故障码与总线通信质量。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-diagnostics) | `WujiHand2.joint_diagnostics()` | `wuji_hand_2_subscribe_joint_diagnostics` | [`wuji sub joint_diagnostics`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | WUJI Hand 2 |
| [读取当前在线的关节数。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#online-joints-count) | `WujiHand2.online_joints_count` `OnlineJointsCountResource` `OnlineJointsCountResource.get` | `wuji_hand_2_online_joints_count` | — | WUJI Hand 2 |
| [读取单个关节当前的状态字，返回解码后的 `StatusWord`。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#joint-status-word) | `JointHandle.status_word` `JointStatusWordResource` `JointStatusWordResource.get` | — | — | WUJI Hand 2 |
| [把 `joint_diagnostics` 帧里的原始状态字解码为 `WujiJointStatus`，不访问设备。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2#decode-joint-status) | — | `wuji_hand_2_decode_joint_status` | — | WUJI Hand 2 |
| [把设备保存的日志历史导出为本地 JSONL 文件。](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#export-flash-logs) | `WujiHand2.export_flash_logs` | `wuji_hand_2_export_flash_logs` `wuji_hand_2_flash_log_export_free` | — | WUJI Hand 2 |

## WUJI CLI 命令

下表列出 WUJI CLI 的全部命令。全局选项与输出模式见[命令与全局选项](https://docs.wuji.tech/docs/zh/wuji-cli/latest/commands.md)，退出码见[退出码](https://docs.wuji.tech/docs/zh/wuji-cli/latest/exit-codes.md)。

| 命令 | 作用 |
| - | - |
| [`wuji completions`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/completions#completions) | 把指定 shell 的补全脚本写到标准输出。 |
| [`wuji device`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device) | 发现设备，修改设备的网络地址，重启设备。 |
| [`wuji device list`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-list) | 列出网络上的设备，显示链路状态与固件版本。 |
| [`wuji device set-ip`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-set-ip) | 修改设备的 IP 地址与数据端口，并重启设备使新地址生效。 |
| [`wuji device reboot`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device#device-reboot) | 重启一台设备，并等待它重新上线。 |
| [`wuji system`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/doctor#system) | 运行本机环境诊断命令。 |
| [`wuji system check`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/doctor#system-check) | 仅执行本机环境只读体检，不扫描也不连接设备。 |
| [`wuji device check`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/doctor#device-check) | 执行本机环境、设备发现与设备状态的只读体检（`wuji doctor` 为永久别名）。 |
| [`wuji device selftest`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/doctor#device-selftest) | 以独占直连会话对单台 WUJI Hand 2 运行硬件自检。 |
| [`wuji doctor`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/doctor#doctor) | 检查本机环境、设备发现与设备状态，输出检查结果树（`wuji device check` 的永久别名）。 |
| [`wuji get`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/get#get) | 读取设备的一个参数。 |
| [`wuji logs`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/logs#logs) | 查看与导出日志、诊断数据和设备日志。 |
| [`wuji logs path`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/logs#logs-path) | 显示当前使用的日志目录。 |
| [`wuji logs list`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/logs#logs-list) | 列出日志目录里的日志文件。 |
| [`wuji logs export`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/logs#logs-export) | 把日志、本机信息、设备诊断与标定录制打包成一个支持包。 |
| [`wuji logs dump`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/logs#logs-dump) | 从设备导出 Flash 历史记录与诊断快照。 |
| [`wuji resources`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/resources#resources) | 列出设备可访问的参数与可订阅的话题。 |
| [`wuji set`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/set#set) | 写入设备的一个参数。 |
| [`wuji sub`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/sub#sub) | 订阅设备的一个话题，每收到一帧输出一次。 |
| [`wuji update`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/update#update) | 把 CLI 更新到最新发布版本，并同步已安装的 CLI Skills。 |
| [`wuji firmware`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#firmware) | 检查、列出、在线升级或回滚设备固件。 |
| [`wuji firmware check`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#firmware-check) | 检查设备的可用固件更新，不刷写。 |
| [`wuji firmware list`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#firmware-list) | 列出设备可安装的固件版本，不刷写。 |
| [`wuji firmware update`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#firmware-update) | 在线升级或降级设备固件。 |
| [`wuji firmware rollback`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#firmware-rollback) | 将 WUJI Hand 2 整机回滚至备份固件。 |
| [`wuji upgrade`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#upgrade) | `wuji firmware` 的兼容别名：检查可用的固件更新，列出可安装版本，或在线升级设备固件。 |
| [`wuji upgrade rollback`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/upgrade#upgrade-rollback) | 把 WUJI Hand 2 整机回滚至备份固件。 |
| [`wuji user`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user) | 管理 SDK 用户与标定数据包。 |
| [`wuji user list`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-list) | 列出本机的用户与各自的手部模型标定状态。 |
| [`wuji user create`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-create) | 创建一个命名用户，可以同时切换为当前用户。 |
| [`wuji user switch`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-switch) | 把指定用户设为当前用户。 |
| [`wuji user delete`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-delete) | 删除一个命名用户及其全部标定数据。 |
| [`wuji user rename`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-rename) | 修改用户名称，标定数据保持不变。 |
| [`wuji user show`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-show) | 显示一个用户的手部模型与触觉标定结果。 |
| [`wuji user export`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-export) | 把当前用户的标定数据导出为一个 zip 数据包。 |
| [`wuji user import`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/user#user-import) | 把标定数据包导入为一个新用户，不切换当前用户。 |
| [`wuji viz`](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/viz#viz) | 在 Rerun Web Viewer 里实时显示设备数据。 |


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.