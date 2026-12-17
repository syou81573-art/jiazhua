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

# 调节关节状态输出率

## 用途

为 `joint_states` 请求 100 Hz，核对收到的数据帧，再恢复设备默认频率。

## 相关 CLI 命令

运行前可通过[设备管理](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device.md)检查设备并取得序列号：

```bash theme={null}
wuji device list
```

## 运行条件

按[准备 SDK 示例](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/example-setup.md)准备匹配的 SDK 与源码。以下命令从包含 `examples/` 的目录运行。

完成硬件教程的接线、上电与网络配置。用 `DEVICE_SN` 替换实际设备序列号。未传 `--sn` 时，自动连接要求只发现 1 台设备。

本指南使用 Linux 或 macOS SDK。C 需 CMake 3.16 或以上及 C11 编译器。

## 运行

> [tab] Python
>
> ```bash theme={null}
> python examples/python/wuji_hand_2/4_set_stream_rate.py --sn DEVICE_SN
> ```
>
> [完整 Python 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/python/wuji_hand_2/4_set_stream_rate.py)

> [tab] C
>
> 先按共用准备页配置构建目录，再构建并运行：
>
> ```bash theme={null}
> cmake --build build/wuji_hand_2 --target 4_set_stream_rate
> ./build/wuji_hand_2/4_set_stream_rate --sn DEVICE_SN
> ```
>
> [完整 C 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/c/wuji_hand_2/4_set_stream_rate.c)

## 预期输出

程序请求 100 Hz，输出实际应用的频率，在 5 秒内接收 5 帧，然后恢复默认频率。设备可能对请求值量化，以返回的实际频率为准。

按 Ctrl-C 提前结束。示例主动返回的退出码：0 表示正常结束或中断且清理成功，1 表示执行或清理失败，2 表示参数错误。结合本页产物和结果判断任务是否完成。

## 代码说明

示例先订阅数据，再调用 `set_rate`，清理时通过频率值 0 恢复默认值。应用的频率会影响该流的所有订阅者。示例没有 `--rate` 参数，尝试其他频率需修改源码中的请求值。

## 常见问题

**等待 5 帧超时：** 检查网络与流错误。恢复频率失败时，查看终端错误，并在再次运行前恢复该流的默认频率。

下一示例：[导出 Flash 日志](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/export-flash-logs.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.