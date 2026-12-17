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

# 系统要求与版本兼容

## 系统要求

| 平台 / 架构 | Python SDK | C SDK |
| - | - | - |
| Linux · `x86_64` / `arm64` | glibc ≥ 2.17 | glibc ≥ 2.31，如 Ubuntu 20.04 LTS 及以上版本 |
| macOS 11.0+ · `arm64` | 支持 | 支持 |
| Windows 10 21H2+ / Windows 11 / Windows Server 2019+ · `x86_64` | 支持 | 支持 |

macOS 要求搭载 Apple 芯片的 Mac。Python SDK 在上述平台提供 CPython 3.8–3.14 的 wheel。

## 版本兼容

运行环境要求见 [系统要求](#系统要求)。手部重定向随 SDK 提供，只在 Linux `x86_64` 与 `aarch64` 上提供，见 [RetargetSession 接口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/retargeting.md)。

以下表格汇总已发布的能力门槛，不代表未列出的能力没有版本条件。示例平台与所需接口还需核对对应指南，硬件适用范围见产品版本页。

| 产品 | 能力 | 最低固件版本 | 最低 SDK 版本 | 详见 |
| - | - | - | - | - |
| WUJI Hand 2 | Flash 历史日志导出 | 无附加要求 | `v2026.8.31` | [导出 Flash 日志](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/export-flash-logs.md) |
| WUJI Hand 2 | 检测同一设备的 Flash 日志导出冲突 | `v2.6.0` | `v2026.8.31` | [Flash 日志导出](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#export-flash-logs) |
| WUJI Hand 2.2（Beta） | 位置控制模式、N·m 限幅与位置指令滤波 | `v3.0.0` | `v2026.11.9` | [控制模式](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode)，Hand 2.1 不支持 |
| WUJI Hand 2.2（Beta） | `MIT_V2` 关节力矩控制模式 | `v3.1.1` | `v2026.11.23` | [控制模式](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#control-mode)，Hand 2.1 不支持 |
| WUJI Hand 2.3（Beta） | 硬件支持与默认 `MIT_V2` 关节力矩控制 | `v3.2.0` | `v2026.12.7` | [识别设备版本](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility.md) |
| WUJI Hand 2 | 电流比例缩放（`current_scale`） | `v3.2.0` | `v2026.12.7` | [发布记录](https://docs.wuji.tech/docs/zh/release-notes.md) |
| WUJI Hand 2 | 写入数据端口 | `v2.10.0` | `v2026.9.22` | [设备数据端口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#data-port) |
| WUJI Hand 2 | 设备数据流输出率调节 | `v2.3.0` | `v2026.8.17` | [可用数据流](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#set-rate) |
| WUJI Glove | 设备数据流输出率调节 | `v0.11.4` | `v2026.8.17` | [可用数据流](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/subscription.md#set-rate) |
| WUJI Glove 1.3 | 硬件版本上报（`hw_version`）与 6 路 `960 Hz` IMU 数据流 | `v1.1.4` | `v2026.12.7` | [识别设备版本](https://docs.wuji.tech/docs/zh/wuji-glove/v1.3/version-compatibility.md) |
| WUJI Hand 2、WUJI Glove | 周期性自动时间同步 | 需支持周期同步的固件 | `v2026.12.7` | [时间同步与时间戳](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/time-sync.md) |
| WUJI Hand 2、WUJI Glove | Windows Python／C SDK 发行支持 | 按所用能力分别核对 | `v2026.11.9` | [系统要求](#系统要求)与 [发布记录](https://docs.wuji.tech/docs/zh/release-notes.md) |

各版本的完整变更见 [发布记录](https://docs.wuji.tech/docs/zh/release-notes.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.