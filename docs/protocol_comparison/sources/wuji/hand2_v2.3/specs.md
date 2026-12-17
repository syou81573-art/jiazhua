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

# 规格参数

## 产品参数

WUJI Hand 2 核心技术参数表涵盖结构、尺寸与重量、驱动控制、散热和电气特性等参数，供产品选型、仿真建模和应用集成参考。

### 结构与自由度

| 参数项 | 典型数值或描述 |
| - | - |
| 主动自由度 | 20，每指 4 个 |
| 关节数量 | 20，每指 4 个 |
| 抓指构型 | 可全对指，支持侧摆 |
| 运动学构型 | 旋转关节串联直驱，无非线性运动学关系 |
| 最小抓握直径 | 0 mm |

### 外形与重量

| 参数项 | 典型数值或描述 |
| - | - |
| 整手外形尺寸 | 180 × 80 × 40 mm（长 × 宽 × 厚，不含转接座与转接法兰）；含转接座与转接法兰总长约 211 mm（参考值，随手姿态变化） |
| 整手重量 | 约 830 g（含软体、转接座与转接法兰，不含外接转接线；手掌与转接座减重，较 2.2 同口径约轻 30 g） |
| 随附线缆长度 | RJ45 网线 2 m，XT30 延长线 2 m（14 AWG） |
| 转接线长度 | 约 152 mm（引出 RJ45 母座与 XT30 公头） |

### 驱动与控制

| 参数项 | 典型数值或描述 |
| - | - |
| 驱动方式 | 可反驱旋转直驱关节 |
| 控制算法 | FOC 矢量控制 |
| 控制频率 | 1000 Hz × 20 轴 |
| 控制模式 | `MIT_V2`（出厂默认，每次上电 `kp`、`kd` 为 0，使能前须先设置增益）、位置控制模式（`Pos Mode`，Beta），兼容 `MIT`（v1） |
| 输出限幅 | 逐关节可配置，单位 N·m（`MIT_V2` 与位置控制共用）；出厂默认值因关节而异，以设备读回为准 |

### 惯性测量单元（IMU）

| 参数项 | 典型数值或描述 |
| - | - |
| 数量 / 输出 | 手掌内置 1 颗，加速度 + 角速度 |
| 输出率 | 100 Hz |
| 加速度量程 | ±16 g |
| 角速度量程 | ±2000 °/s |

### 运动与速度

| 参数项 | 典型数值或描述 |
| - | - |
| 关节最大速度 | 12 V 空载（带载时会降低） 四指：`mcp_flex` 15、`mcp_abd` 9.5、`pip` 38、`dip` 35 rad/s 拇指：`cmc_flex` 15、`cmc_abd` 17.5、`mcp` 28、`ip` 45 rad/s |
| 整手开合时间 | 支持 4 Hz 整手开合（一次开合 0.25 s，12 V 空载） |

### 电气与通信

| 参数项 | 典型数值或描述 |
| - | - |
| 工作电压 | 11–13 V DC（标称 12 V）；严禁反接或 24 V 误接 |
| 供电要求 | 额定功率 ≥ 200 W，标配适配器 12 V / 20 A |
| 手端接口 | 电源/以太网复合连接器（2 路供电 + 5 路信号：以太网 4 芯、电源 2 芯、地 1 芯，插头 `600-2800024-01` / 座子 `600-2800023-01`），配电源/以太网转接线（RJ45 + XT30） |
| 数据接口 | RJ45，100BASE-TX（经随附转接线） |
| 出厂网络地址 | 左手 `192.168.1.110`，右手 `192.168.1.111`（静态 IP，不支持 DHCP） |
| 默认端口 | 默认数据端口 `UDP 50001`，默认发现端口 `UDP 50000` |
| 通信延迟 | \< 1 ms |

### 散热与保护

| 参数项 | 典型数值或描述 |
| - | - |
| 散热方式 | 掌心主动散热风扇（离心风扇，上电常转，不可拆卸）；运行时勿遮挡掌心进风口与转接座侧出风口 |
| 额定持续输入功率 | 约 18 W<sup>[\[1\]](#散热能力说明)</sup>（25 °C 环境） |
| 温度告警 | 单关节 MCU 高于 85 °C 告警，低于 80 °C 清除 |
| 温度降额 | 高于 85 °C 起线性降低输出上限；达到 95 °C 及以上时关节几乎没有输出力，握持的物体会滑落 |
| 过温停机 | 高于 100 °C，该关节停止输出 |
| 过温恢复 | 低于 85 °C 自动清除故障，需重新使能 |
| 过压 / 欠压 / 过流 | 触发后立即停机，恢复后清除错误可重新使能 |
| 关节通信超时 | 连续 1 s 未收到主控板心跳，关节停止输出，恢复后清除错误可重新使能 |
| 上位机断连 | 无自动断链失能，关节将继续执行最后一条指令（见下方断连安全提示） |
| 急停 | 软件急停，当前版本不提供硬件急停接口 |

> [!NOTE]
>
> **\[1] 18 W 额定持续输入功率（整手散热能力）说明**
>
> * **测试方式**：整手 20 个关节同时以相同电流持续出力测得，含空载功耗约 8.5 W。
> * **测试条件**：环境温度 25 °C、静止空气、标准构型（软体 + 皮肤，掌内风扇工作），判据为稳态时最热关节 MCU 温度 ≤ 80 °C。
> * **温度降额**：环境温度每升高 1 °C，整手散热能力约降低 0.4 W。
> * **单关节限制**：该值仅表示整手总散热能力，不代表单个关节的持续出力能力。实际任务中出力常集中在少数关节，此时即使整手功率明显低于 18 W，个别关节仍可能达到降额温度。

> [!WARNING]
>
> **上位机断连安全提示**：上位机程序退出、异常终止或网线物理断开时，关节不会自动失能，会继续执行最后一条指令。
>
> * **正常退出**：在用户程序中先放下物体，再调用 `disable()` 失能整手。
> * **异常中断或断线**：上位机清理逻辑无法执行且当前无自动断链保护，须依赖独立于上位机链路的硬件断电或机械臂急停回路。

## 产品结构特性

### 外形尺寸

WUJI Hand 2 五指完全张开并拢时的整体外形尺寸如下图所示，可用于工作空间规划与安装结构设计。

![WUJI Hand 2 外形尺寸](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/dimensions-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=d5326d3a48bf4efed237f491712f8150)

图中尺寸单位为 mm。

### 结构示意图

![结构示意图](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/structure-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=04b425baf96e8919eef3f50d946e00d6)

图中 A\~E 分别对应：

| 编号 | 名称 | 英文 |
| - | - | - |
| A | 拇指 | Thumb |
| B | 食指 | Index |
| C | 中指 | Middle |
| D | 无名指 | Ring |
| E | 小指 | Little (pinky) |

图中 1\~5 对应手部常用的解剖学区域标识：

| 编号 | 名称 | 英文 |
| - | - | - |
| 1 | 远节指骨 | Distal phalanges |
| 2 | 中节指骨 | Intermediate phalanges |
| 3 | 近节指骨 | Proximal phalanges |
| 4 | 掌骨 | Metacarpals |
| 5 | 腕骨 | Carpals |

### 自由度配置

![WUJI Hand 2 自由度配置](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/dof-configuration-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=3288b0f4cb144c74ca858553e34b6d3b)

图中 1\~8 分别对应：

| 编号 | 关节 |
| - | - |
| 1 | thumb\_cmc\_flex |
| 2 | thumb\_cmc\_abd |
| 3 | thumb\_mcp |
| 4 | thumb\_ip |
| 5 | mcp\_flex |
| 6 | mcp\_abd |
| 7 | pip |
| 8 | dip |

### 各关节运动方向与范围

食指、中指和无名指结构一致，单指全长约 137 mm。小指略短，约 134 mm。拇指模块结构略有差异，单指全长约 140 mm。下图以拇指和小指为例，进一步说明各自由度的运动方向及角度范围：

![各关节运动方向与范围（以拇指、小指为例）](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/joint-motion-range-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=be8d1c5c73fe1964d0e0333056b60f78)

各关节的运动范围、SDK 编号与模型命名见[关节表](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/joint-table.md#关节表)。图中数字与字母对应各自由度，左右手对称。

通信与电源接口位置及连接方式见[机械、电气与网络接口](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/interfaces.md#供电与通信接口)。

### 手背状态灯

手背 Logo 灯（RGB）是唯一对外状态灯，由设备自身驱动，无需连接上位机即可生效。

<table>
  <thead>
    <tr>
      <th>等级</th>
      <th>图示</th>
      <th>颜色</th>
      <th>模式</th>
      <th>含义</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td>L0</td>

      <td>
        ![白色呼吸](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-white-breathing.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=deeec2fa9f9723e63e03101bc4de7f49)
      </td>

      <td>白</td>
      <td>呼吸（1Hz）</td>
      <td>就绪：全部在线关节就绪，且没有关节使能。是否连接上位机不单独决定该灯效</td>
    </tr>

    <tr>
      <td>L0</td>

      <td>
        ![蓝色呼吸](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-blue-breathing.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=5dcda571c835102125f959ba80a0f95c)
      </td>

      <td>蓝</td>
      <td>呼吸（1Hz）</td>
      <td>上电 / 自检 / 预充</td>
    </tr>

    <tr>
      <td>L0</td>

      <td>
        ![白色常亮](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-white-solid.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=33fb93d390ebee83c4c2b26720a26468)
      </td>

      <td>白</td>
      <td>常亮</td>
      <td>运行中：至少一个关节已使能</td>
    </tr>

    <tr>
      <td>L0</td>

      <td>
        ![蓝色慢闪](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-blue-slow-flash.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=27195c7ea1bade7e3dd0dfa3284f8ca3)
      </td>

      <td>蓝</td>
      <td>慢闪 1Hz</td>
      <td>固件升级中</td>
    </tr>

    <tr>
      <td>L1</td>

      <td>
        ![黄色慢闪](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-yellow-slow-flash.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=3d98282a678c55c8be27e4171ea8bf7d)
      </td>

      <td>黄</td>
      <td>慢闪 1Hz</td>
      <td>告警：过温预警、编码器标定、通信降级、节点掉线、手腕 IMU 碰撞或跌落告警等非关键异常</td>
    </tr>

    <tr>
      <td>L2</td>

      <td>
        ![红色慢闪](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-red-slow-flash.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=a87eb39f64e606e90512f57ae88716ce)
      </td>

      <td>红</td>
      <td>慢闪 1Hz</td>
      <td>故障：过流、过压欠压、驱动故障等可恢复故障</td>
    </tr>

    <tr>
      <td>L3</td>

      <td>
        ![红色常亮](https://mintcdn.com/wuji-0bbde051/3uhnC3cY-ox8e3b-/shared/assets/source/images/zh/wuji-hand/latest/overview/indicator-red-solid.svg?fit=max\&auto=format\&n=3uhnC3cY-ox8e3b-\&q=85\&s=cf8231306884443b48103bf8d3b8abbf)
      </td>

      <td>红</td>
      <td>常亮</td>
      <td>致命：多次过流、硬件损坏、初始化失败等不可恢复故障，故障等级为 Fatal，或上电后全部关节都没有应答</td>
    </tr>
  </tbody>
</table>

> [!NOTE]
>
> 状态等级与灯效优先级不是同一概念。灯效优先级从高到低为：致命、故障、固件升级、告警、已使能、上电自检、就绪。升级时若只有告警，仍显示蓝色慢闪。提示级状态码（`Info`，如正常抓握时的堵转检测 `0x0007`）不触发 L1 黄色慢闪，仅在没有更高级别告警或故障时，状态灯保持当前 L0 运行灯效。

状态灯进入告警（L1）、故障（L2）或致命（L3）时的处理动作：

| 灯效 | 等级 | 处理 |
| - | - | - |
| 黄色慢闪 | L1 告警 | 解码错误码，排除散热、接线或负载原因后可继续使用，见[排查故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#状态灯显示告警或故障) |
| 红色慢闪 | L2 故障 | 按错误码排除原因后清除故障并重新使能，见[排查故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#状态灯显示告警或故障) |
| 红色常亮 | L3 致命 | 断电重启（含上电后全部关节无应答），复现则停止使用并联系技术支持，见[排查故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md#状态灯显示告警或故障) |

## 内容物清单

灵巧手本体的结构、参数与接口信息见前述各章节。除本体外，包装内还随附以下内容物：

<table>
  <thead>
    <tr>
      <th>图片</th>
      <th>名称</th>
      <th>数量</th>
      <th>说明</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td>
        ![电源/以太网转接线（RJ45 + XT30）](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/adapter-cable-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=cf0f58267279e341590afa4ff7e1e021)
      </td>

      <td>电源/以太网转接线（RJ45 + XT30）</td><td>1</td><td>长约 152 mm，一端接灵巧手复合连接器，另一端分出 RJ45 母座与 XT30 公头。静态转接附件，禁止动态弯折，仅断电维护状态下插拔</td>
    </tr>

    <tr>
      <td>
        ![电源适配器](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/power-adapter-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=c986ced86d8b76224fb59c50a8d98e0a)
      </td>

      <td>电源适配器</td><td>1</td><td>额定 12 V 20 A</td>
    </tr>

    <tr>
      <td>
        ![电源适配器 AC 线材](https://mintcdn.com/wuji-0bbde051/vcSm28QuZguF2Uez/shared/assets/docs/wuji-hand-2-3/power-adapter-ac-cable-light.png?fit=max\&auto=format\&n=vcSm28QuZguF2Uez\&q=85\&s=ca9791ebc34a993a690703029baf65d2)
      </td>

      <td>电源适配器 AC 线材</td><td>1</td><td>国标三孔插头</td>
    </tr>

    <tr>
      <td>
        ![RJ45 网线](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/latest/overview/rj45-cable.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=ec4ce2604113cb731c39ce49de383f3d)
      </td>

      <td>RJ45 网线</td><td>1</td><td>超五类网线带屏蔽，2 m</td>
    </tr>

    <tr>
      <td>
        ![XT30 公对母延长线](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/latest/overview/xt30-extension-cable.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=fd59b6e899a0b18d9ef9fdb702823185)
      </td>

      <td>XT30 公对母延长线</td><td>1</td><td>14 AWG，2 m</td>
    </tr>

    <tr>
      <td>
        ![转接座](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/adapter-mount-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=dcd94e0abfac5a2baac0a7dc9790607c)
      </td>

      <td>转接座</td><td>1</td><td>腕部安装转接件，出厂预装</td>
    </tr>

    <tr>
      <td>
        ![转接法兰](https://mintcdn.com/wuji-0bbde051/rGwLqQdYY8LBKSS0/shared/assets/docs/wuji-hand-2-3/adapter-flange-light.png?fit=max\&auto=format\&n=rGwLqQdYY8LBKSS0\&q=85\&s=2f8dbada8d1632dd29fd2c9b79d9adb9)
      </td>

      <td>转接法兰</td><td>1</td><td>ISO 9409-1-50-4-M6 法兰转接件，出厂预装</td>
    </tr>
  </tbody>
</table>

产品概述见[关于 WUJI Hand 2](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/about.md)。使用前请阅读[用户须知](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/user-notice.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.