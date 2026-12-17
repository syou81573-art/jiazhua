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

# 设备通信方式

## 通信方式

| 设备 | 通信方式 |
| - | - |
| WUJI Hand 2 | 以太网，静态 IP |
| WUJI Glove | 以太网，静态 IP |

设备的默认地址、电脑网卡设置和接线要求分别见对应硬件文档。SDK 的连接目标使用序列号、地址或手性选择设备，`device_name` 只作为连接的本地别名。

## macOS 本地网络权限

在 macOS 上运行 SDK 时，若系统请求本地网络权限，允许终端或 IDE 访问设备所在的局域网。启用系统防火墙时，若提示是否允许应用接受传入连接，选择允许。

在 macOS 15 及以上版本中，若已拒绝本地网络权限，可在**系统设置 › 隐私与安全性 › 本地网络**中打开对应终端或 IDE 的权限。

## 选择连接方式

只有一台设备时，使用[`auto_connect()` / `wuji_auto_connect()`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#auto-connect)。有多台设备时，用序列号、地址或手性选择目标。见[`connect()` / `wuji_connect()`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection#connect)。

## 指定地址连接

使用设备的 IP 地址与配置的端口。IPv4 写成 `IP:端口`，IPv6 写成 `[地址]:端口`。

## 连接选项

设置请求超时、重试次数、设备共享与后台时间同步周期，见[`ConnectOptions`](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types#connect-options)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.