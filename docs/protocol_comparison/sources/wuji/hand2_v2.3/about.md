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

# 关于 WUJI Hand 2

> [!NOTE]
>
> 本手册对应 WUJI Hand 2.3 (Beta) 非触觉版样机，相关参数与表现不代表最终产品状态。设备为 2.2 时，请查看 [WUJI Hand 2.2 文档](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.2/about.md)。设备为 2.1 时，请查看 [WUJI Hand 2.1 文档](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.1/about.md)。硬件版本（2.3、2.2 或 2.1）的识别方法及对应的固件与 SDK 版本要求，参见[识别设备版本](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/version-compatibility.md)。

## 概述

WUJI Hand 2.3 是舞肌科技（WUJI TECH）研发的具有 20 个主动自由度的仿生灵巧手，面向科研实验、机器人集成与人机交互等多种应用场景。

相比 2.2，2.3 的主要升级包括：

* **结构与减重**：整手约 830 g（含软体、转接座与转接法兰，不含外接转接线），较 2.2 同口径约轻 30 g，手指结构强度提升，指尖与指甲外观优化
* **主动散热**：内置掌心主动散热风扇，提升持续运行散热能力
* **接口与扩展**：腕部升级为电源/以太网复合连接器，随附转接线，并新增腕部相机安装孔
* **低速运动性能**：新增编码器自校准与出厂标定补偿，改善低速运动平稳性

完整尺寸、质量、接口与内容物清单见[规格参数](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md)。

![WUJI Hand 2.3 产品外观](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/hand-overview-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=3fa2b1626cf8786bc8d60b978c1edfbd)

### 核心特性与三层结构

* 20 DoF 仿生五指，各主动关节可独立驱动、全轴可反驱，拇指支持全对指动作
* 指甲可更换
* 腕部转接座与转接法兰出厂预装
* 默认启用 `MIT_V2` 力位混合控制，同时兼容位置控制模式（`Pos Mode`）与 `MIT`（v1）
* 支持基于 WUJI Glove 的[遥操作](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/teleop.md)与数据采集

WUJI Hand 2 由三层结构组成，分别承担承力、接触柔顺与表面防护三种角色：

| 层级 | 名称 | 作用 |
| - | - | - |
| 内层 | 骨骼 | 灵巧手核心机械结构，承载关节、传动、电机与掌心散热风扇，决定整手运动学与负载能力 |
| 中层 | 软体 | 包覆于骨架外的仿生软组织，模拟人手软组织的硬度、压缩行程，承担拟人接触与缓冲 |
| 外层 | 皮肤 | 包覆软体外的被动防护层，提供表面摩擦、耐磨与外观防护，无传感能力 |

**典型应用场景：**

* 灵巧操作与强化学习 / 模仿学习真机部署
* 机器人机械臂末端集成与人机交互研究
* 基于 WUJI Glove 的双臂 / 灵巧手遥操作与数据采集
* MuJoCo、Isaac Sim 与 ROS 2 仿真验证

## 软件

通过 WUJI SDK 和 WUJI CLI 控制与管理 WUJI Hand 2.3（配套固件 `≥ v3.2.0`、SDK/CLI `≥ v2026.12.7`）：

| 项目 | [**WUJI SDK**](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/index.md) | [**WUJI CLI**](https://docs.wuji.tech/docs/zh/wuji-cli/latest/index.md) |
| - | - | - |
| 类型 | Python 与 C SDK | 命令行工具 |
| 核心能力 | 1000 Hz × 20 轴关节状态读取与控制下发（`MIT_V2` / `MIT` / `Pos Mode`）、IMU 数据读取、多客户端桥接与故障管理 | 设备发现与连通性检查（`wuji device list` / `wuji doctor`）、固件升级、网络配置与 Flash 日志导出 |
| 系统要求 | Linux、macOS 和 Windows，适用架构与版本见 [SDK 系统要求](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/compatibility.md#系统要求) | Linux、macOS 和 Windows，适用架构与版本见 [快速体验](https://docs.wuji.tech/docs/zh/wuji-cli/latest/first-device.md) |

WUJI Hand 2.3 支持的全部接口、数据流与命令见 [SDK 接口索引](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-reference.md)。仿真模型发布状态与环境要求见[加载模型](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/load-model.md)。

产品参数、结构与内容物清单见[规格参数](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/specs.md)，核心术语定义见[术语表](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/glossary.md)。使用前请阅读[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/user-notice.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.