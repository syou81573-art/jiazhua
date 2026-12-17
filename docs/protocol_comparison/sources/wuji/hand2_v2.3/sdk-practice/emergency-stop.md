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

# 执行急停

## 用途

发送整手急停请求。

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
> python examples/python/wuji_hand_2/10_emergency_stop.py --sn DEVICE_SN
> ```
>
> [完整 Python 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/python/wuji_hand_2/10_emergency_stop.py)

> [tab] C
>
> 先按共用准备页配置构建目录，再构建并运行：
>
> ```bash theme={null}
> cmake --build build/wuji_hand_2 --target 10_emergency_stop
> ./build/wuji_hand_2/10_emergency_stop --sn DEVICE_SN
> ```
>
> [完整 C 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/c/wuji_hand_2/10_emergency_stop.c)

## 预期输出

程序输出已发送急停指令的确认，然后断开连接。

按 Ctrl-C 提前结束。示例主动返回的退出码：0 表示正常结束或中断且清理成功，1 表示执行或清理失败，2 表示参数错误。结合本页产物和结果判断任务是否完成。

## 代码说明

连接并检查设备类型，调用急停，再断开连接。终端确认不是制动时间或停止距离的测量结果。

## 常见问题

**故障仍存在：** 检查诊断并排除原因，不反复清除尚未解决的故障。

下一示例：[清除故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/clear-fault.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.