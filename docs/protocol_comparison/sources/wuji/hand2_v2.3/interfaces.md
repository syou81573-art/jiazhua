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

# 机械、电气与网络接口

## 腕部安装接口

产品腕部标配法兰，随箱附转接座与转接法兰（见[规格参数](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md#内容物清单)）。基于随附件可直接完成桌面固定与常见法兰对接。

## 掌心安装接口

掌心底部提供标准安装接口，供加工臂侧转接板使用。左右手接口一致，2.3、2.2 与 2.1 接口保持一致：

| 项 | 规格 |
| - | - |
| 螺纹孔 1 | M3×0.5 细牙 6H，牙深大于 5.5 mm，⌀4 (0/+0.05) 沉孔深 2.35 ± 0.03 |
| 螺纹孔 2、3 | M4×0.5 细牙 6H，牙深大于 4 mm，⌀7 (0/+0.06) 沉孔深 1 mm |
| 定位基准 | 28.00 (0/−0.05) 与 5.15 (+0.15/−0.05) 基准尺寸定位 |

WUJI Hand 2.3 的机械集成 STEP 与图纸暂未公开发布（进度见[机械集成文件](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/resources.md#机械集成文件)）。掌心安装孔位与 2.2 / 2.1 一致，如需参考可先查看 [WUJI Hand 2.2 机械集成文件](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.2/resources.md#机械集成文件)。

### 腕部相机安装孔

WUJI Hand 2.3 (Beta) 在腕部新增相机安装孔位。2.3 机械图纸公开发布前，具体尺寸请联系 [support@wuji.tech](mailto:support@wuji.tech) 确认。安装示意与走线注意见[安装到机械臂](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/mount.md#腕部相机安装孔)。

## 供电与通信接口

WUJI Hand 2.3 在腕部采用**电源/以太网复合连接器（2 路供电 + 5 路信号）**，通过随附的\*\*电源/以太网转接线（RJ45 + XT30）\*\*接入上位机与直流电源：

![WUJI Hand 2.3 通信与电源接线示意图](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/wiring-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=8563402079f7a37b21b2352c34d0bcda)

| 项 | 数值或规范 |
| - | - |
| 输入电压 | 11–13 V DC（标称 12 V） |
| 电源要求 | 额定功率不低于 200 W（标配适配器 12 V 20 A） |
| 腕部主接口 | **复合连接器**（插头 `600-2800024-01` / 座子 `600-2800023-01`），仅限断电维护状态下插拔，不建议频繁插拔 |
| 随附转接线 | 静态转接线（RJ45 + XT30，须在腕部/手侧固定，严禁动态弯折），搭配 XT30 公对母延长线（14 AWG，2 m）与超五类屏蔽网线（2 m） |
| 通信规格 | 100BASE-TX 以太网，通信延迟 \< 1 ms |

> [!WARNING]
>
> 严禁反接或误接 24 V 电源。严禁运行中带电插拔复合连接器、电源线与通信线。产品具备过压、过流保护，但保护动作不作为常规停机方式。

自行定制电源或线束前，请联系 [support@wuji.tech](mailto:support@wuji.tech) 确认复合连接器完整引脚定义、屏蔽层接地规范、启动浪涌及保险选型。

## 网络配置

设备使用静态 IP，不支持 DHCP。出厂默认地址：

| 项 | 左手 | 右手 |
| - | - | - |
| IP | 192.168.1.110 | 192.168.1.111 |
| 网关 | 192.168.1.1 | 192.168.1.1 |
| 子网掩码 | 255.255.255.0 | 255.255.255.0 |
| 默认数据端口 | `UDP 50001` | `UDP 50001` |
| 默认发现端口 | `UDP 50000` | `UDP 50000` |

电脑网卡配置见[快速体验](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/first-run.md#步骤四：配置电脑网卡)。

设备 IP 与数据端口的修改步骤见[配置设备网络](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/ip-port.md)。

WUJI Hand 2.3 仿真模型的发布状态与环境要求见[加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/load-model.md)。

## 多设备与多客户端

* 同时连接双手时，将左右手接到同一台交换机，电脑用一个网口连交换机。出厂时左右手的 IP 不同，不用改。两只同侧的手，先按[配置设备网络](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/ip-port.md)改掉其中一只的 IP
* 同一网段部署多只手时，连接用序列号（`sn`）或左右手（`handedness`）区分。同手性多设备在网时必须用 `sn`，否则抛 `AmbiguousHandedness`
* 多客户端并存（如可视化工具、录制脚本与业务程序同时连接）为默认行为（`enable_bridge=True`），可切换为独占单客户端模式，见 [设备连接与共享](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/connection.md)


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.