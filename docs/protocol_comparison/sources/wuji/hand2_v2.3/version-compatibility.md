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

# 识别设备版本

> [!NOTE]
>
> 本页三版通用，WUJI Hand 2.3 (Beta)、WUJI Hand 2.2 (Beta) 与 WUJI Hand 2.1 (Beta) 各有一份。查看历史版本文档：[WUJI Hand 2.2](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.2/about.md) · [WUJI Hand 2.1](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.1/about.md)。

## 判断设备版本

推荐先查看腕部标签上的序列号（SN）第 5–7 位，再结合接口与外观复核：

| 序列号第 5–7 位 | 对应设备版本 | 外观与接口特征 |
| - | - | - |
| `E16` | **WUJI Hand 2.3 (Beta)** | 腕部为**电源/以太网复合连接器（2 路供电 + 5 路信号）**，配**电源/以太网转接线（RJ45 + XT30）**，掌心内置主动散热风扇 |
| `A01` | **WUJI Hand 2.2 (Beta)** | 腕部为 **XT30 + RJ45** 独立双线，无掌心风扇 |
| `A00` | **WUJI Hand 2.1 (Beta)** | 腕部为 **XT30 + RJ45** 独立双线，仅支持 12 V 固定输入，无掌心风扇 |

![WUJI Hand 2.3 序列号标签位置](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/serial-number-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=33c428e61097f7627adda246fa694a81)

## 硬件与软件兼容矩阵

| 组件 | 2.3 (Beta) | 2.2 (Beta) | 2.1 (Beta) |
| - | - | - | - |
| 供电与接口 | 11–13 V DC（标称 12 V），**复合连接器** + 静态转接线（RJ45 + XT30），100BASE-TX，详见[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/user-notice.md#电源使用安全) | 11–13 V DC（标称 12 V），XT30 + RJ45 两线，详见[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.2/user-notice.md#电源使用安全) | 仅 12 V DC，其他电压不兼容。XT30 + RJ45 两线，详见[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.1/user-notice.md#电源使用安全) |
| 散热结构 | 掌心主动散热风扇，高温区在手指关节电机区 | 被动散热，高温区在掌部 | 被动散热 |
| 固件 | <ul><li>**v3.2.0 及以上**</li><li>`MIT_V2`（默认）、`Pos Mode`、`MIT`（v1）</li></ul> | <ul><li>**v2.0.0 及以上**</li><li>v3.1.1+：`MIT_V2`、`Pos Mode`、`MIT`（v1）</li><li>v3.0.0+：`Pos Mode`、`MIT`（v1）</li></ul> | <ul><li>**v1.2.4**（不再更新）</li><li>仅 `MIT`（v1）</li></ul> |
| WUJI SDK | 需 **v2026.12.7 及以上**，与 2.2 API 兼容 | 可升级至最新版 | 可升级至最新版，部分能力受固件限制（见 [2.1 版本说明](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.1/version-compatibility.md)） |
| WUJI CLI | 需 **v2026.12.7 及以上**，按硬件型号自动推送匹配固件 | 可用，按硬件型号推送匹配的固件包 | 与 2.2 (Beta) 相同 |
| 默认数据端口 | `50001`（v2.7.0+） | `50001`（v2.7.0+） | `50001`（不可写入修改） |
| 仿真模型 | 暂未公开发布（进度见[加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/load-model.md)） | <ul><li>目录：`hand2/hand2_2/body/`</li><li>ROS 2：`wuji_hand2_2_description`</li><li>USD：`wujihand2_2.usd`</li></ul>加载步骤见 [2.2 加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.2/load-model.md)。 | <ul><li>目录：`hand2/hand2_1/body/`</li><li>ROS 2：`wuji_hand2_1_description`</li></ul>加载步骤见 [2.1 加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.1/load-model.md)。 |
| 手背状态灯 | 支持，L0–L3 等级制（[状态灯说明](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md#手背状态灯)） | 支持，L0–L3 等级制（v2.2.0+） | 支持，优先级序号制（视硬件批次） |

> [!NOTE]
>
> 固件与 WUJI SDK 需按各自发布记录配套升级。通用平台与版本要求见[系统要求与版本兼容](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/compatibility.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.