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

# 运行位置模式余弦扫动

## 用途

在位置模式下调低输出限值，使全部关节执行余弦扫动。

## 相关 CLI 命令

运行前可通过[设备管理](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device.md)检查设备并取得序列号：

```bash theme={null}
wuji device list
```

## 运行条件

按[准备 SDK 示例](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/example-setup.md)准备匹配的 SDK 与源码。以下命令从包含 `examples/` 的目录运行。

完成硬件教程的接线、上电与网络配置。用 `DEVICE_SN` 替换实际设备序列号。未传 `--sn` 时，自动连接要求只发现 1 台设备。

本指南使用 Linux 或 macOS SDK。C 需 CMake 3.16 或以上及 C11 编译器。

位置模式需要固件 `v3.0.0` 及以上（WUJI Hand 2.3 需固件 `v3.2.0` 及以上，WUJI Hand 2.1 不支持位置模式，详见[版本与兼容性](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility.md)），且全部 20 个关节在线。

> [!WARNING]
>
> 本示例使能并驱动灵巧手。确认全部 20 个关节在线，固定设备，清空运动范围中的人员、线缆和物体，全程监督并准备停止设备。

## 运行

> [tab] Python
>
> ```bash theme={null}
> python examples/python/wuji_hand_2/8_position_mode.py --sn DEVICE_SN
> ```
>
> [完整 Python 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/python/wuji_hand_2/8_position_mode.py)

> [tab] C
>
> 先按共用准备页配置构建目录，再构建并运行：
>
> ```bash theme={null}
> cmake --build build/wuji_hand_2 --target 8_position_mode
> ./build/wuji_hand_2/8_position_mode --sn DEVICE_SN
> ```
>
> [完整 C 源码](https://github.com/wuji-technology/wuji-sdk/blob/main/examples/c/wuji_hand_2/8_position_mode.c)

## 预期输出

程序先失能并选择位置模式，读取各关节输出限值，写入原值的 80% 并读回核对。设置 40 Hz 指令截止频率，以 1 kHz 在 1 秒内回零，再以 120 Hz 在 0 与 0.35 rad 之间执行 2 个各为 4 秒的周期。退出时先失能，再恢复原限值。

按 Ctrl-C 提前结束。示例主动返回的退出码：0 表示正常结束或中断且清理成功，1 表示执行或清理失败，2 表示参数错误。结合本页产物和结果判断任务是否完成。

## 代码说明

切换到位置模式后保存原限值。清理时只有失能成功才恢复限值。失能或恢复失败时，再次运行前检查并恢复限值，或重新上电：输出限值断电不保留，上电后回到出厂默认值，运行例程前设置过其他限值的，上电后重新设置。示例不恢复此前的控制模式和滤波设置。

> [!NOTE]
>
> **`effort_limit` 单位与过温降额**：在位置控制模式（`Pos Mode`，固件 `≥ v3.0.0`，WUJI Hand 2.3 配套固件 `≥ v3.2.0`）与 `MIT_V2` 模式下，`effort_limit` 的单位为关节输出端力矩 `N·m`，上电默认值可通过 `hand.effort_limit().get()` 或 `wuji get effort_limit` 读取。关节 MCU 温度超过 `85 °C` 时会触发过温限流。

## 常见问题

**恢复限值失败：** 根据错误输出检查限值后再运行，不对未知的当前值反复乘以 80%。

**拇指外展 stall warning：** 该动作可能产生 stall warning，检查诊断信息。

下一示例：[录制数据](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/data-recording.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.