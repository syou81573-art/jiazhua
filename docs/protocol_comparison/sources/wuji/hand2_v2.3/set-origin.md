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

# 设置关节零位

## 关节零位标定

> [!WARNING]
>
> 自 WUJI Hand 2 固件 `v3.2.0` 起，设备不再接受公开的整手或单关节零位写入（`set_origin`、`clear_origin`），且 SDK 中的 `WujiHand2.set_origin()`、`WujiHand2.clear_origin()`、`JointHandle.set_origin()`、`JointHandle.clear_origin()` 与 C 接口 `wuji_hand_2_set_origin()`、`wuji_hand_2_clear_origin()` 已弃用（计划于 2027 年 2 月移除）。
>
> * **WUJI Hand 2 固件 `v3.2.0` 及以上**：调用上述已弃用接口时，SDK 在本地拒绝而不向设备发包（Python 抛出 `WujiException`，C 返回 `WUJI_STATUS_ERR_NOT_FOUND`）。需要临时坐标偏移时，请使用下方应用侧临时零点示例。
> * **WUJI Hand 2 固件 `v3.1.1` 及更早版本**：固件仍宣告 `set_origin` 与 `clear_origin` 可写时，上述已弃用接口仍可在设备侧执行原有设零或清零操作（见文末兼容说明）。

## 应用侧临时零点（推荐）

SDK 提供 Python 临时零点示例 `examples/python/wuji_hand_2/15_temporary_origin.py`。示例将所选关节的当前位置作为偏移量保存在当前主机进程内存中，读取反馈和软限位时减去偏移，发送目标前加回偏移，并在设备坐标系下检查目标是否越过设备软限位。整个过程不修改设备零位、软限位或已保存参数，进程退出后偏移即清空。

### 运行条件

* 按[准备 SDK 示例](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/example-setup.md)安装匹配的 `wuji-sdk` 并准备示例源码，从包含 `examples/` 的目录运行命令
* 连接 WUJI Hand 2，确认全部 20 个关节在线
* 使用 `--send` 发送运动目标前，清空灵巧手运动范围中的人员、线缆和物体，并确认设备处于位置控制模式（`ControlMode.Position`）、全部关节为就绪状态（Ready）且 20 个关节均已启用有限设备软限位

### 运行示例

默认模式只采集偏移并打印相对临时零点的关节位置与软限位，不使能也不驱动关节：

```bash theme={null}
python examples/python/wuji_hand_2/15_temporary_origin.py --joint 4
```

使用 `--send` 与 `--target` 在临时坐标系下平滑移动所选关节，退出时自动失能所选关节，未选中的关节保持当前位置（例如偏移为 `0.4 rad` 时，设备位置 `0.6 rad` 显示为 `0.2 rad`，发送临时目标 `0.1 rad` 会换算为设备目标 `0.5 rad`）：

```bash theme={null}
python examples/python/wuji_hand_2/15_temporary_origin.py --sn DEVICE_SN --joint 4 --send --target 0.1
```

通过 `--mask` 传入 20 个逗号分隔的 `0`/`1` 值，可同时选择多个关节（顺序为拇指、食指、中指、无名指、小指，每指 4 个关节）：

```bash theme={null}
python examples/python/wuji_hand_2/15_temporary_origin.py --sn DEVICE_SN --mask 0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 --send --target 0.1
```

使用 `--clear` 将程序内保存的临时偏移量重置为零：

```bash theme={null}
python examples/python/wuji_hand_2/15_temporary_origin.py --address HOST:PORT --clear
```

### 常用参数

| 参数 | 说明 |
| - | - |
| `--sn <SN>` / `--address <HOST:PORT>` | 指定设备序列号或地址（二选一，不传时自动连接唯一在线设备） |
| `--joint <INDEX>` | 选择单个关节（索引 `0`–`19`，与 `--mask` 互斥，默认选择全部 20 个关节） |
| `--mask <20 个 0/1>` | 用 20 个逗号分隔的 `0`/`1` 选择关节（与 `--joint` 互斥） |
| `--send` | 使能所选关节并平滑移动到 `--target`，完成后自动失能（必须同时传入 `--target`） |
| `--target <值>` | 临时坐标系下的目标位置（单位 rad），可传 1 个值应用于所选关节，或按 20 个关节顺序传入 20 个逗号分隔的值 |
| `--clear` | 将程序内保存的临时偏移量清零 |

## 兼容说明（仅固件 `v3.1.1` 及更早版本）

设备侧 `set_origin()` 与 `clear_origin()` 仅适用于固件 `v3.1.1` 及更早版本。标定前需先失能并保持手指静止，关节运动时更新会延迟到下次 IDLE 生效。固件 `v3.2.0` 及以上不再接受设备侧设零与清零。

零位与各关节运动方向的对应关系见[零位与运动方向](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md#零位与运动方向)。

当前样机零位精度的能力边界见[用户须知的关节零位标定](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/user-notice.md#关节零位标定)。

## 设备参数与持久化

设备参数的持久化与重启恢复规则见[设备参数与操作](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#parameter-persistence)，网络修改步骤见[配置设备网络](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/ip-port.md)。

## 核对结果

运行默认模式后，核对打印出的临时位置与临时软限位是否符合预期偏移。使用 `--send` 后，确认所选关节在设备软限位内平滑到位并在退出时失能。若结果不符合预期，先检查控制模式、软限位配置与设备诊断信息。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.