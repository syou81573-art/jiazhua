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

# 使能状态与故障恢复

在 WUJI Hand 2 中，连接设备、使能电机和清除故障分别处理不同状态。网络连接成功不表示设备已经使能，上位机断连也不表示关节已经失能。

状态灯的适用硬件与固件条件、灯效定义见[手背状态灯](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md#手背状态灯)。

## 连接与使能

SDK 连接用于访问设备、读取状态和发送指令。`enable()` 使能设备，`disable()` 失能设备。使能后状态灯为白色常亮，正常上电就绪但未使能时为白色呼吸。

网线断开，或控制程序未完成失能清理便退出时，设备不会仅因与上位机断开连接而自动失能，关节可能继续按最后收到的指令出力。断开网线或退出控制程序不能替代关节失能操作。上位机断连与内部总线超时的区别见[通信中断行为](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#通信中断行为)。

上下电顺序见[上电与下电](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/power.md)，连接恢复操作见[恢复设备连接](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#恢复通信)。

## 故障等级

故障等级描述异常对运动的影响，清除策略描述原因排除后的恢复方式。先根据当前错误码判断停机行为，再选择恢复方式，两者不能互相替代。完整等级与停机行为见[故障等级参考](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/fault-levels.md#故障等级)。

## 清除策略

清除故障不等于重新使能。只有故障原因已排除且清除策略允许恢复时，才进入重新使能流程。清除策略、未知错误码和断电恢复的处理见[清除策略参考](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/fault-levels.md#清除策略)。

## 停机后的风险

`Warning` 不触发停机。其他等级触发停机后，关节进入自由态，持握物体可能跌落。恢复操作前，应先确认工作区与负载处于安全状态。

`emergency_stop()` 是整手软件急停，不接受关节掩码。当前版本没有硬件急停接口。与机械臂联合运行时的责任边界和危险区域见[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/user-notice.md#机械操作安全)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.