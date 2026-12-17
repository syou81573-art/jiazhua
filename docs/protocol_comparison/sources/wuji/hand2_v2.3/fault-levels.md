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

# 故障等级与停机行为

## 故障等级

订阅 `diagnostics` 获取活跃错误码，再用 `WujiHand2.describe_error(code)` 查询原因、处理建议、等级（`severity`）和清除策略（`clear_policy`）。

| 等级 | 停机行为 | 典型触发 |
| - | - | - |
| `Info` | 不触发停机，手背状态灯保持当前运行灯效（不触发黄色慢闪） | 正常抓握或接触物体时的堵转检测（`Stall`，`0x0007`） |
| `Warning` | 不触发停机 | 温度接近上限、编码器误码率升高、手腕 IMU 碰撞或跌落等预警类异常 |
| `DeferredStop` | 停止电机输出 | 通信超时、过温等异常 |
| `ImmediateStop` | 立即停机 | 欠压过压、过流、驱动故障、编码器失效等 |
| `Fatal` | 停机且不可清除 | 反复过流、硬件损伤、上电自检失败等 |

故障等级描述停机行为，清除策略决定原因排除后的恢复方式。两者不能互相替代。设备错误码的具体含义见[诊断与日志](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#diagnostics)。

## 清除策略

| 清除策略 | 含义 |
| - | - |
| `AutoClear` | 排除原因后自动消除 |
| `ManualClear` | 排除原因后调用 `clear_fault()` 清除 |
| `NonClearable` | 需要断电重启，复现时停止使用并联系技术支持 |

清故障和重新使能不是同一个操作。错误码为 `0` 表示当前没有活跃故障。若非 `0` 错误码的 `WujiHand2.describe_error` 结果为 `None`，保留原始码并联系技术支持，不继续执行未知错误的清故障步骤。

`NonClearable` 不进入“清除后重新使能”的分支。需要断电时，按[上下电时序](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/power.md)处理。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.