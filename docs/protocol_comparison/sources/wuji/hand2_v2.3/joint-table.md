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

# 关节编号、单位与控制频率

## 单位与符号

| 量 | 单位 | 来源与说明 |
| - | - | - |
| `position` | rad（关节侧） | `joint_states` 流，获取关节角的唯一推荐路径 |
| `velocity` | rad/s（关节侧） | `joint_states` 流 |
| `effort` / `effort_limit` | <ul><li>`MIT_V2`（默认）与位置控制模式（`Pos Mode`）：关节输出端力矩 `N·m`（上电默认值用 `hand.effort_limit().get()` 读取）</li><li>`MIT`（v1）模式：`A`</li></ul> | 反馈与限幅含义随控制模式与固件切换，可通过 `hand.effort_limit().get()` 或 `wuji get effort_limit` 读取各关节实际数值，见[关节状态字段](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2-types.md#joint-state-entry) |

`joint_diagnostics` 流不含关节角，关节角只从 `joint_states` 读取。关节 MCU 温度超过 `85 °C` 时自动触发过温限流。

## 关节表

编号规则：thumb 0–3、index 4–7、middle 8–11、ring 12–15、pinky 16–19，SDK 标签格式 `{finger}_S{1..4}`。

<table>
  <thead>
    <tr>
      <th>索引</th>
      <th>SDK 标签</th>
      <th>关节（按 S1 → S4）</th>
      <th>运动范围</th>
      <th>模型关节名</th>
      <th>模型执行器名</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td rowSpan="4">0–3</td>
      <td rowSpan="4">`thumb_S1..S4`</td>
      <td>`S1`：掌根屈伸（`cmc_flex`）</td>
      <td>-68°～74°</td>
      <td rowSpan="4">`{l,r}_thumb_*`</td>
      <td rowSpan="4">`{l,r}_THJ{0-3}`</td>
    </tr>

    <tr>
      <td>`S2`：掌根展收（`cmc_abd`）</td>
      <td>-85°～40°</td>
    </tr>

    <tr>
      <td>`S3`：MCP 屈伸（`mcp`）</td>
      <td>-60°～90°</td>
    </tr>

    <tr>
      <td>`S4`：IP 屈伸（`ip`）</td>
      <td>-60°～90°</td>
    </tr>

    <tr>
      <td rowSpan="4">4–7</td>
      <td rowSpan="4">`index_S1..S4`</td>
      <td>`S1`：MCP 屈伸（`mcp_flex`）</td>
      <td>-60°～90°</td>
      <td rowSpan="4">`{l,r}_index_finger_*`</td>
      <td rowSpan="4">`{l,r}_FFJ{0-3}`</td>
    </tr>

    <tr>
      <td>`S2`：MCP 侧摆（`mcp_abd`）</td>
      <td>-40°～40°</td>
    </tr>

    <tr>
      <td>`S3`：PIP 屈伸（`pip`）</td>
      <td>-60°～120°</td>
    </tr>

    <tr>
      <td>`S4`：DIP 屈伸（`dip`）</td>
      <td>-60°～90°</td>
    </tr>

    <tr>
      <td>8–11</td>
      <td>`middle_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>`{l,r}_middle_finger_*`</td>
      <td>`{l,r}_MFJ{0-3}`</td>
    </tr>

    <tr>
      <td>12–15</td>
      <td>`ring_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>`{l,r}_ring_finger_*`</td>
      <td>`{l,r}_RFJ{0-3}`</td>
    </tr>

    <tr>
      <td>16–19</td>
      <td>`pinky_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>同 `index_S1..S4`</td>
      <td>`{l,r}_pinky_*`</td>
      <td>`{l,r}_LFJ{0-3}`</td>
    </tr>
  </tbody>
</table>

运动范围与设计机械行程一致，左右手对称，2.3 沿用 2.2 关节运动范围口径。整手装配软体与皮肤后，部分关节在屈曲端会受软体压缩的弹性阻力限制，实际可达角度小于表中值（例如近指间关节 `pip` 屈曲端约少 5°），大角度屈曲时电流升高或报堵转属正常现象。模型关节与连杆按 `{l,r}_` 前缀加手指名命名，根连杆为臂法兰安装座 `{l,r}_mount`。WUJI Hand 2.3 仿真模型暂未公开发布（不建议将 2.2 模型直接用于 2.3 的运动学或动力学仿真），发布状态见[加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/load-model.md)。

> [!NOTE]
>
> SDK 标签 `S1–S4` 依次对应模型执行器 `J0–J3`，SDK 索引 `0–19` 与模型执行器顺序 `THJ0–LFJ3` 相同。

## 零位与运动方向

各关节的运动范围与正负方向以出厂零位为基准，具体角度范围见上方[关节表](#关节表)，拇指与小指各自由度的运动方向图示见[规格参数：各关节运动方向与范围](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md#各关节运动方向与范围)。左右手运动方向对称。

固件 v3.2.0 起不再受理设备侧 `set_origin` / `clear_origin`。如需在应用层施加临时零位偏移，可在程序侧基于出厂零位进行偏置计算，见[设置关节零位](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/set-origin.md)。

## 控制频率与命令频率

* 设备控制频率 1000 Hz × 20 轴。1 kHz 为上下行报文频率，一条报文含 20 轴的控制与信息
* `joint_states` 原生输出率 1000 Hz，可通过订阅句柄调低推送频率，见 [关节状态与控制](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#joint-states)
* GET 查询建议不超过 100 Hz，PUB 命令最高支持 1 kHz

## 关节编号

SDK 数组按 0–19 编号，标签采用 `{finger}_S{1..4}`。手指对应的索引范围与模型命名统一见[关节表](#关节表)。

`JointStateEntry` 和 `JointDiagnosticsEntry` 中的 `nid` 是固件流编号，与逐关节数组和 `joint_label` 使用的 0–19 关节索引不同。两个函数负责互相换算，无需设备连接。

> [tab] Python
>
> ```python theme={null}
> from wuji_sdk import WujiHand2
>
> index = WujiHand2.nid_to_joint_index(nid)
> nid = WujiHand2.joint_index_to_nid(index)
> ```

> [tab] C
>
> ```c theme={null}
> WujiStatus wuji_hand_2_nid_to_joint_index(uint8_t nid, uint8_t *out);
> WujiStatus wuji_hand_2_joint_index_to_nid(uint8_t joint_index, uint8_t *out);
> ```


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.