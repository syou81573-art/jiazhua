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

# 产品介绍

## 产品概述

WUJI Hand 是舞肌科技 (WUJI TECH) 研发的一款具有 20 主动自由度的仿生灵巧手，面向科研实验、机器人集成、人机交互等多种应用场景。

## 产品参数

WUJI Hand 核心技术参数表涵盖结构设计、驱动控制、负载性能、动态响应和电气特性，供产品选型、仿真建模和应用集成参考。

<table>
  <thead>
    <tr>
      <th>参数分类</th>
      <th>参数项</th>
      <th>典型数值或描述</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td rowSpan="5">结构与自由度</td>
      <td>主动自由度</td>
      <td rowSpan="2">20，每指 4 个</td>
    </tr>

    <tr>
      <td>关节数量</td>
    </tr>

    <tr>
      <td>抓指构型</td>
      <td>可全对指，支持侧摆</td>
    </tr>

    <tr>
      <td>运动学构型</td>
      <td>旋转关节串联直驱，无非线性运动学关系</td>
    </tr>

    <tr>
      <td>最大抓握直径</td>
      <td>100 mm</td>
    </tr>

    <tr>
      <td rowSpan="2">尺寸与重量</td>
      <td>自重（不含线缆）</td>
      <td>580 ± 10 g</td>
    </tr>

    <tr>
      <td>尺寸</td>
      <td>201 mm × 75 mm × 50 mm</td>
    </tr>

    <tr>
      <td rowSpan="2">驱动方式</td>
      <td>驱动方式</td>
      <td>自锁旋转直驱关节</td>
    </tr>

    <tr>
      <td>控制算法</td>
      <td>FOC 矢量控制驱动</td>
    </tr>

    <tr>
      <td rowSpan="5">控制与通信</td>
      <td>控制频率</td>
      <td>1000 Hz × 20 轴</td>
    </tr>

    <tr>
      <td>通信接口</td>
      <td>USB 2.0</td>
    </tr>

    <tr>
      <td>控制模式</td>
      <td>位控</td>
    </tr>

    <tr>
      <td>通信协议</td>
      <td>自研协议</td>
    </tr>

    <tr>
      <td>通信速率</td>
      <td>480 Mbps（理论值）</td>
    </tr>

    <tr>
      <td rowSpan="6">负载性能</td>
      <td>指尖力</td>
      <td>15 N</td>
    </tr>

    <tr>
      <td>单指最大载荷（钩握）</td>
      <td>3 kg</td>
    </tr>

    <tr>
      <td>整手抓握最大静载</td>
      <td>10 kg</td>
    </tr>

    <tr>
      <td>整手钩握最大静载</td>
      <td>10 kg</td>
    </tr>

    <tr>
      <td>整手竖抓最大静载</td>
      <td>5 kg</td>
    </tr>

    <tr>
      <td>挂握最大重量</td>
      <td>5 kg</td>
    </tr>

    <tr>
      <td rowSpan="4">动态性能</td>
      <td>最小开合时间</td>
      <td>≈ 0.3 s</td>
    </tr>

    <tr>
      <td>重复开合速度</td>
      <td>≥ 2 次/秒</td>
    </tr>

    <tr>
      <td>拇指弯曲/侧摆速度</td>
      <td>≥ 100 rpm</td>
    </tr>

    <tr>
      <td>四指弯曲速度</td>
      <td>≈ 0.25 s</td>
    </tr>

    <tr>
      <td rowSpan="3">精度与寿命</td>
      <td>重复定位精度</td>
      <td>± 1 mm</td>
    </tr>

    <tr>
      <td>空载抓握寿命</td>
      <td>≥ 300,000 次</td>
    </tr>

    <tr>
      <td>背隙</td>
      <td>≤ ± 7 mm</td>
    </tr>

    <tr>
      <td rowSpan="3">电气性能</td>
      <td>工作电压</td>
      <td>12V - 20V DC</td>
    </tr>

    <tr>
      <td>静态功耗</td>
      <td>12 W</td>
    </tr>

    <tr>
      <td>标配适配器规格</td>

      <td>
        额定输出：12V 20A\

        峰值功率：420 W（10 ms 瞬态）\

        线缆规格：14 AWG
      </td>
    </tr>

    <tr>
      <td rowSpan="2">材料与防护</td>
      <td>外壳材质</td>
      <td>铝合金</td>
    </tr>

    <tr>
      <td>防护等级</td>
      <td>IP40</td>
    </tr>
  </tbody>
</table>

## 产品结构特征

本节介绍 WUJI Hand 整体结构设计、通信与电源接口布局，以及各自由度的命名规则与运动参数，帮助用户了解产品的机械结构与使用规范。

### 结构示意图

WUJI Hand 采用五指仿生结构设计，每个手指包含多个关节实现灵活运动。下图展示整体结构及主要组成部分：

![结构示意图](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/structure-schematic-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=722a2a53d815d29dd81e384eaadd1731)

* 图中 A\~E 分别对应：
  * A：拇指 (Thumb)
  * B：食指 (Index)
  * C：中指 (Middle)
  * D：无名指 (Ring)
  * E：小指 (Little)
* 图中 1\~5 对应手部常用的解剖学区域标识：
  * 1：远节指骨 (Distal phalanges)
  * 2：中节指骨 (Intermediate phalanges)
  * 3：近节指骨 (Proximal phalanges)
  * 4：掌骨 (Metacarpals)
  * 5：腕骨 (Carpals)

### WUJI Hand 自由度配置

下图为 WUJI Hand 各关节的解剖学命名与对应位置关系，便于用户理解各自由度的功能定位。

![自由度命名规则](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/dof-configuration-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=b6d2bd35f2b3e9fe5889efe2269662ad)

图中 1\~6 分别对应：

* 1：CMC1
* 2：CMC2
* 3：MCP1
* 4：MCP2
* 5：PIP
* 6：DIP

### 各自由度运动方向及角度范围

四指结构一致，单指全长约 157 mm。拇指模块结构略有差异，单指全长约 130 mm。下图以拇指和小指为例，说明各自由度的运动方向及角度范围：

![各自由度运动方向及角度范围](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/dof-motion-direction-and-range-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=c4f0b167bfb697097ccfda75d4c3aefa)

* 拇指
  * 1：掌根展收，运动范围约 100°
  * 2：掌根侧摆，运动范围约 80°
  * 3：屈伸，运动范围约 130°
  * 4：屈伸，运动范围约 130°
* 小指
  * 1：屈伸，运动范围约 125°
  * 2：侧摆，运动范围约 60°
  * 3：屈伸，运动范围约 130°
  * 4：屈伸，运动范围约 130°

### 通信与电源接口示意图

WUJI Hand 通过 USB-C 接口实现与上位机的数据通信，同时支持外部电源供电。下图展示了 WUJI Hand 的通信和电源接口位置及连接方式：

![通信与电源接口](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/communication-and-power-interface-schematic-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=67c242d57fb37b345cbd3ad8f724ea72)

* 图中 1\~3 分别为：
  * 1：USB 数据线连接端（插入灵巧手设备）
  * 2：USB 数据线另一端（连接至上位机或机器人控制器）
  * 3：XT30 电源接口，用于外部供电接入

> [!NOTE]
>
> 注意：为保障通信稳定性与供电安全，建议使用原装配套线材

## 产品电气特征

### 引脚定义

![引脚定义](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/pin-definition-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=312dca1fdc838c045a93b84f1c8a4464)

### 指示灯对照表

WUJI Hand 手背中下方设有 RGB 多色状态指示灯，实时反馈供电和系统运行状态。

![指示灯位置](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/indicator-light-position-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=392bdfe8def6b3e8a1bc19bf9d14dcc3)

各状态对应含义如下表所示：

<table>
  <thead>
    <tr>
      <th colSpan="2">指示灯颜色</th>
      <th>状态符号</th>
      <th>系统阶段说明</th>
      <th>说明</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td>
        ![无灯](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/no-light-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=76de79265caf1c9dc6608d659c6c52cd)
      </td>

      <td>无灯</td>
      <td>OFF</td>
      <td>关机未上电状态</td>
      <td>供电未接通或主电源故障</td>
    </tr>

    <tr>
      <td>
        ![蓝色常亮](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/blue-solid-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=846e667d74445c5cf4ab20d827afad23)
      </td>

      <td>蓝色常亮</td>
      <td>Bootloader</td>
      <td>固件更新或引导程序</td>
      <td>设备处于引导程序中，若设备正在执行固件升级，此时**严禁断电或重插线缆**，以免导致系统损坏</td>
    </tr>

    <tr>
      <td>
        ![绿色闪烁](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/green-flashing-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=0dcaf7d96cfee80d6fc584fd81a64455)
      </td>

      <td>绿色闪烁</td>
      <td>Standby</td>
      <td>正常待机</td>
      <td>供电正常，系统正常，未连接上位机或 SDK</td>
    </tr>

    <tr>
      <td>
        ![绿色常亮](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/green-solid-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=86ba7daaf3c3f79069eaceef9b44a24d)
      </td>

      <td>绿色常亮</td>
      <td>Running</td>
      <td>正常运行</td>
      <td>供电正常，系统已启动，已正常连接上位机或 SDK</td>
    </tr>

    <tr>
      <td>
        ![黄色常亮](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/yellow-solid-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=2ca00e618fa4087ac405bc3e0168dc94)
      </td>

      <td>黄色常亮</td>
      <td>Warning</td>
      <td>设备警告</td>
      <td>系统检测到警告，如温度过高、供电波动等非致命故障，建议暂停调试，排查告警原因</td>
    </tr>

    <tr>
      <td>
        ![红色闪烁](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/red-flashing-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=04a36dc545b631028dde8fa4b688bba5)
      </td>

      <td>红色闪烁</td>
      <td>Pre-fault</td>
      <td>故障预警</td>
      <td>即将发生故障的预警，如温度高接近过温阈值</td>
    </tr>

    <tr>
      <td>
        ![红色常亮](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/red-solid-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=4332c1081e90afb5a1d10638efbffb5d)
      </td>

      <td>红色常亮</td>
      <td>Fault</td>
      <td>严重故障</td>
      <td>发生严重硬件/软件故障（如主控 MCU 异常、通信失步等），应立即失能并依靠上位机排除故障（观察指示灯、终端日志、复位/恢复出厂）</td>
    </tr>
  </tbody>
</table>

## 产品配件介绍

### 产品配件表

<table>
  <thead>
    <tr>
      <th>图示</th>
      <th>名称</th>
      <th>说明</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td>
        ![电源适配器](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/power-adapter.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=7908f7c996ecd4952ade3e6b1e031de6)
      </td>

      <td>电源适配器</td>
      <td rowSpan="2">供电</td>
    </tr>

    <tr>
      <td>
        ![电源适配器AC线材](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/power-adapter-ac-cable.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=3de46b9d590833f04c5619aa9f345584)
      </td>

      <td>电源适配器 AC 线材</td>
    </tr>

    <tr>
      <td>
        ![抗冲击转接座](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/anti-impact-adapter.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=3c92d9d7ea156bd9ad874da73b099c2c)
      </td>

      <td>抗冲击转接座</td>
      <td>[请见抗冲击转接座](#抗冲击转接座)</td>
    </tr>

    <tr>
      <td>
        ![直连转接座](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/direct-adapter.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=587766cf0bf501f7d07d83eda2afb0b3)
      </td>

      <td>直连转接座</td>
      <td>连接 WUJI Hand 与用户设备（如机械臂法兰）</td>
    </tr>

    <tr>
      <td>
        ![工具包](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/tool-kit.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=9d34e24044415d26764714c316881ad5)
      </td>

      <td>工具包</td>
      <td><ul><li>六角扳手</li><li>撬棒：分离扣合的抗冲击转接座</li></ul></td>
    </tr>

    <tr>
      <td>
        ![配件包](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/accessory-kit.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=39a3b776dbe779e63c93ebd7f9ae739c)
      </td>

      <td>配件包</td>
      <td><ul><li>内六角头螺钉：M4x6、M5x10、M6x10</li><li>XT30 母头</li></ul></td>
    </tr>

    <tr>
      <td>
        ![USB A to USB C 线束](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/usb-atoc-cable.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=2921d9773fb6a8f8a95abe82c83cf228)
      </td>

      <td>USB A to USB C 线束</td>
      <td>用于主机设备与 WUJI Hand 通信</td>
    </tr>

    <tr>
      <td>
        ![触觉感知手套](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/accessories/tactile-glove.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=e0d8ba2e84c5060eea611aedee2aae9b)
      </td>

      <td>触觉感知手套（选配件）</td>
      <td>[请见触觉感知手套](#触觉感知手套)\
      是否随箱发货、配发左手或右手手套，均以实际订单为准</td>
    </tr>
  </tbody>
</table>

### 触觉感知手套

触觉感知手套（Tactile Sensing Glove）是 WUJI Hand 的选配触觉感知配件，面向科研与工程场景，可用于感知、数据采集、人机交互等任务，为算法适配、仿真建模与多模态融合提供统一的硬件基础。

* **高感知密度**：全掌均布传感器阵列，数量超过 400 个，每个传感器独立捕获接触状态，通过超分辨率进一步提升感知能力
* **高柔顺性**：完全柔性的 Nerve skin（柔性传感皮肤）可承载弯曲与拉伸形变，构建紧贴对象的动态感知阵列

#### 系统要求

<table>
  <thead>
    <tr>
      <th>分类</th>
      <th>项</th>
      <th>要求</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td rowSpan="2">硬件准备</td>
      <td>USB-C 接口</td>
      <td>上位机至少 1 个空闲 USB-C 接口（USB 2.0 及以上）</td>
    </tr>

    <tr>
      <td>线缆</td>
      <td>配套 USB-C 数据线与短互联线（参考 [连接方式](#连接方式)）</td>
    </tr>

    <tr>
      <td rowSpan="3">建议电脑配置</td>
      <td>CPU</td>
      <td>x86\_64 或 ARM64 架构</td>
    </tr>

    <tr>
      <td>内存</td>
      <td>≥ 16 GB，满足并行处理多个数据流与可视化显示</td>
    </tr>

    <tr>
      <td>存储</td>
      <td>≥ 1 GB 可用空间用于 SDK 与依赖安装</td>
    </tr>

    <tr>
      <td rowSpan="3">操作系统</td>
      <td>SDK 平台</td>
      <td>当前仅支持 Linux</td>
    </tr>

    <tr>
      <td>推荐发行版</td>
      <td>Ubuntu 22.04 / 24.04</td>
    </tr>

    <tr>
      <td>Windows 支持</td>
      <td>暂未支持，请等待后续版本</td>
    </tr>

    <tr>
      <td rowSpan="3">WUJI Hand SDK (wujihandpy)</td>
      <td>Python 版本</td>
      <td>3.8 – 3.14</td>
    </tr>

    <tr>
      <td>依赖</td>
      <td>numpy</td>
    </tr>

    <tr>
      <td>安装</td>
      <td>`pip install wujihandpy`</td>
    </tr>

    <tr>
      <td rowSpan="2">WUJI Hand SDK (wujihandcpp)</td>
      <td>发布包</td>
      <td>Deb / RPM，可直接安装</td>
    </tr>

    <tr>
      <td>构建说明</td>
      <td>详见 [wujihandcpp](https://github.com/wuji-technology/wujihandpy/tree/main/wujihandcpp)</td>
    </tr>

    <tr>
      <td>USB 设备权限（Linux）</td>
      <td>udev 规则</td>

      <td>
        添加规则后无需 sudo 访问设备：

        <pre>
          `echo 'SUBSYSTEM=="usb", ATTR{idVendor}=="0483", MODE="0666"' | \
                      sudo tee /etc/udev/rules.d/95-wujihand.rules && \
                      sudo udevadm control --reload-rules && sudo udevadm trigger`
        </pre>
      </td>
    </tr>
  </tbody>
</table>

#### 手套参数规格

| 参数 | 技术指标 |
| - | - |
| 压力范围 | 0 - 400 kPa |
| 测量方式 | 压力-电阻 |
| 寿命 | > 100,000 次 |
| 误差范围 | ± 6% |
| 正常使用温度范围 | 0 \~ 40 °C |
| 存储温度范围 | -20 \~ 60 °C |
| 通信频率 | 120 FPS |
| 工作电压 | 3.3 V |
| 工作电流 | 300 mA |
| 通信方式 | USB |
| 重量 | 约 50 g |
| 传感器数量 | > 400 |
| 传感器分布 | 全掌，动态分布 |
| 传感器物理分辨率 | ≤ 40 mm² |

#### 连接方式

> [!WARNING]
>
> 拆装 WUJI Hand 触觉感知手套时，请先运行 WUJI Hand SDK [关节控制例程](https://github.com/wuji-technology/wujihandpy/tree/main/example/joint) 中的 `glove_donning.py`，将整手平滑切换至拇指对掌内收、其余四指基本伸直的拆装姿态，请勿强行拉扯，以免损坏手指关节。

![触觉感知手套连接示意图](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/tactile-glove-connection.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=bfe0bcf7df6657aca134700970dedd87)

1. 将标配短数据线标有**圆形标识**的一端连接至 Brain Watch 桥接端（**圆形标识**）。数据线另一端从 WUJI Hand 手腕内侧绕过后接入 WUJI Hand [通信接口](#通信与电源接口示意图)。
2. USB-C（USB 2.0 及以上）数据线与 PC 连接，任一 USB-C 端连接到 Brain Watch 输出端（三角标识），另一端连接至 PC。

#### 通信接口

产品当前提供单一对外通信接口，简化上位机适配与集成路径。

<table>
  <thead>
    <tr>
      <th>分类</th>
      <th>项</th>
      <th>说明</th>
    </tr>
  </thead>

  <tbody>
    <tr>
      <td>物理接口</td>
      <td>接口类型</td>
      <td>USB-C（USB 2.0 及以上）</td>
    </tr>

    <tr>
      <td rowSpan="3">传输协议</td>
      <td>模式</td>
      <td>USB CDC（虚拟串口），主机识别为标准串行设备</td>
    </tr>

    <tr>
      <td>Linux 节点</td>
      <td>`/dev/ttyACM*`</td>
    </tr>

    <tr>
      <td>USB 标识</td>
      <td>VID = `0x0483`\
      PID = `0x5700`</td>
    </tr>

    <tr>
      <td rowSpan="2">数据流</td>
      <td>推送速率</td>
      <td>最高 120 FPS，24 × 32 浮点压力帧</td>
    </tr>

    <tr>
      <td>帧结构</td>
      <td>含序号、时间戳与 CRC 校验，SDK 完成帧同步、丢帧统计与重连</td>
    </tr>

    <tr>
      <td rowSpan="2">数据读取方式</td>
      <td>推荐</td>
      <td>官方 SDK（C++ / Python），获取结构化帧数据</td>
    </tr>

    <tr>
      <td>调试</td>
      <td>通用串口工具读取原始字节流</td>
    </tr>
  </tbody>
</table>

#### 软件支持

官方 SDK 提供完整的数据访问与设备控制能力，覆盖从算法验证到生产部署的全流程。完整 API 参考见 [SDK 使用说明 — 触觉感知手套](https://docs.wuji.tech/docs/zh/wujihandpy/latest/api-reference.md#触觉感知手套)。

**SDK 接口**

提供 C++ 与 Python 两套接口，共享底层实现，行为一致：

| SDK | 源码 | 安装方式 | 适用场景 |
| - | - | - | - |
| WUJI Hand SDK (wujihandpy) | [wuji-technology/wujihandpy](https://github.com/wuji-technology/wujihandpy) | `pip install wujihandpy` | 算法验证、数据采集、快速集成 |
| WUJI Hand SDK (wujihandcpp) | [wujihandpy 仓内的 wujihandcpp 目录](https://github.com/wuji-technology/wujihandpy/tree/main/wujihandcpp) | Deb / RPM / 源码构建 | 生产部署、低延迟实时控制 |

**主要 API 功能**

* 连接管理：`connect()` / `disconnect()` / `is_connected()`，支持按 USB 序列号区分多设备
* 帧读取：阻塞式 `read_frame(timeout_ms)` 或回调式流式读取 `start_streaming(callback)` / `stop_streaming()`
* 设备信息：`get_device_info()`（序列号 / 硬件版本 / 固件版本）、`get_fw_build()`、`get_handedness()`
* 诊断统计：`get_diagnostics()`（上电时长 / 帧计数 / CRC 错误 / 丢帧 / USB 重置）、`reset_counters()`
* 运行配置：`get_sample_rate_hz()` / `set_sample_rate_hz()`（1–120 Hz）、`set_streaming(enable)`
* 时间同步：`get_device_time()`、`sync_host_epoch(host_unix_ns)`，便于多设备时间对齐
* 生命周期：`reset_device()` 软复位
* 异常处理：USB 断连自动触发 DisconnectCallback，C++ 抛出 `ConnectionLostError`，Python 抛出对应异常

**联合使用**

触觉手套与 WUJI Hand 使用独立的 USB 传输与线程，可在同一进程内并行操作（参见 `example/joint_with_tactile.py`），实现触觉反馈驱动运动控制等闭环场景。

### 抗冲击转接座

抗冲击转接座采用旋扣和卡槽的锁定结构，在正常状态下保持高刚性连接。当遭遇超过安全阈值的外力冲击（如机械臂失控或末端强烈碰撞）时， WUJI Hand 与机械臂端将触发主动分离，保护关键部件（关节、电机、减速器等）免于损坏。此设计确保在提升可靠性的同时，最大限度降低维护与维修风险。

* **正常状态：** 旋扣与紧定螺丝锁紧，保证结构稳定，不会因日常振动或小幅冲击而松脱。
* **异常状态：** 超过安全阈值时自动释放，WUJI Hand 通过安全链悬挂，避免二次冲击或跌落隐患。

> [!NOTE]
>
> 该触发机制经过工程优化，确保在日常小幅度震动或常规操作下不会误触发，只针对超过安全阈值的剧烈冲击有效。该机制主要覆盖大部分常见的冲击与易损场景，并不能完全避免所有极端情况下的潜在损伤。

![抗冲击转接座组件名称](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/anti-impact-adapter-components-2025-11.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=4209b635d474ce89de7cebc3e7e11dcb)

| 序号 | 组件名称 |
| :-: | :- |
| 1 | 四爪锁扣 |
| 2 | 沟槽法兰 |
| 3 | 旋扣 |
| 4 | 安全链 |
| 5 | 紧定螺丝 |

## 安装与拆卸

> [!WARNING]
>
> **安全警示**：
>
> * 拆装过程中必须在断电状态下进行，禁止带电操作
> * 安装完成后，确认旋扣完全旋紧并已锁定紧定螺丝，方可启动机械臂

### 安装步骤

**步骤 1：** 将抗冲击转接座从包装中取出（图左），将四爪锁扣与沟槽法兰拉开（图右），取下紧定螺丝并逆时针旋开旋扣，分离上下两个部件。

![抗冲击转接座](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/anti-impact-adapter-step1.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=046f5c008a44581c3dc6919bcd8a8a4b)

**步骤 2：** 使用螺钉将沟槽法兰连接到用户设备上（如机械臂），沟槽法兰上提供了两种孔位尺寸，配套的螺钉尺寸分别为 M5×10、M6×10。使用尺寸为 M4×6 的螺钉将 WUJI Hand 与四爪锁扣连接。

![沟槽法兰与四爪锁扣连接](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/anti-impact-adapter-step2-3.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=a75a4e74351d241a5c2e5c36b2950913)

**步骤 3：** 将旋扣插入四爪锁扣中，并顺时针旋紧（轻扯安全链，旋扣不会滑脱）。拧上紧定螺丝。将四爪锁扣对准沟槽法兰的定位槽，按下扣合即完成抗冲击转接座的安装。

![旋扣旋紧与安装完成](https://mintcdn.com/wuji-0bbde051/AKOYhODgPYmD1XQo/shared/assets/source/images/zh/wuji-hand/v1/overview/anti-impact-adapter-step3-4.png?fit=max\&auto=format\&n=AKOYhODgPYmD1XQo\&q=85\&s=ae77c748f2bb45b455680b9aacf1a2cc)

### 注意事项

#### 紧固检查

* 使用推荐规格螺钉，严禁使用长度不足或规格不符的螺钉
* 建议按对角线顺序逐一紧固，以保证法兰面贴合均匀
* 若有条件，可根据螺钉规格配置推荐力矩扳手，确保拧紧力矩符合标准

#### 维护与检修

* 每次安装或拆卸后，应检查 **安全链、旋扣** 是否灵活、无磨损、挂点是否松动
* 若在运行中触发抗冲击释放，应在重新安装前检查安装螺丝是否松动、旋扣锁定机构是否完好

## WUJI Hand 上手

通过 `wuji-sdk` 接入 WUJI Hand 的最小上手示例。SDK 在扫描时将其透出为 USB 设备。连接后使能电机、订阅 20 关节实时位置，最后用 `realtime_controller` + `LowPass` 让食指、中指、无名指、小指做一次平滑握拳再张开。更多用法见 [设备发现与连接](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/connection.md)、[关于数据订阅与输出率](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/subscription.md) 与 [通用数据类型](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/types.md)。

> [!WARNING]
>
> 运行前预留手指自由活动的空间，避免碰撞周围物体。

```python theme={null}
import asyncio
import math
import time
from wuji_sdk import SdkManager, TransportType, LowPass, JointCommand

async def main():
    manager = SdkManager.instance()
    usb_devices = [d for d in manager.scan() if d.transport_type == TransportType.Usb]
    if not usb_devices:
        print("未发现 Wuji Hand")
        return

    hand = manager.connect(sn=usb_devices[0].sn, device_name="wuji_hand")
    print(f"已连接: {hand.serial_number} ({hand.handedness_name()})")

    hand.enable()
    try:
        # 实时控制：先打开 controller，再在 with 块内 subscribe 与发布指令
        with hand.realtime_controller(LowPass(cutoff_hz=5.0)):
            # 订阅 5 帧实时关节状态
            sub = hand.joint_states().subscribe()
            for _ in range(5):
                state = await sub.recv_async()
                joints = ", ".join(f"{p:+.3f}" for p in state.position[:4])
                print(f"[seq={state.header.seq}] joint[0..3]={joints}")
            initial_positions = list(state.position)
            sub.close()

            # 100 Hz 推流 cosine 轨迹，4 指做一次握拳再张开
            publisher = hand.joint_command().publish()
            update_period = 1.0 / 100.0
            duration_s = 4.0
            start = time.monotonic()
            while True:
                t = time.monotonic() - start
                if t >= duration_s:
                    break
                # y 从 0 平滑到 1.6 再回到 0
                y = (1 - math.cos(2 * math.pi * t / duration_s)) * 0.8
                target = [JointCommand(p, 0.0, 0.0) for p in initial_positions]
                # 食指、中指、无名指、小指的 J1、J3、J4 跟随 y
                for finger in range(1, 5):
                    base = finger * 4
                    target[base + 0] = JointCommand(y, 0.0, 0.0)
                    target[base + 2] = JointCommand(y, 0.0, 0.0)
                    target[base + 3] = JointCommand(y, 0.0, 0.0)
                publisher.send(target)
                time.sleep(update_period)
            publisher.close()
    finally:
        hand.disable()
        manager.disconnect(device_name="wuji_hand")

asyncio.run(main())
```

运行效果

终端按顺序打印连接信息和 5 帧关节状态：

```
已连接: XXXXXX.YYMMDD.NNN (Left)
[seq=0] joint[0..3]=-0.097, -0.016, -0.012, -0.006
[seq=1] joint[0..3]=-0.095, -0.017, -0.012, -0.006
[seq=2] joint[0..3]=-0.093, -0.017, -0.012, -0.006
...
[seq=4] joint[0..3]=-0.091, -0.016, -0.012, -0.006
```

打印结束后，食指、中指、无名指、小指在 4 秒内平滑握拳再张开。示例结束时电机失能，关节按自然受力恢复。

## WUJI Hand C 接口

> [!NOTE]
>
> 一代 WUJI Hand 的设备连接与控制仅支持 Linux x86\_64 / aarch64（GNU）C SDK 包。Android 包保留接口符号，但不支持一代手设备连接与控制。

初始化、内存管理和编译方式见 [C 接口参考](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/c.md)。

### 连接与整手控制

`wuji_hand_connect_sn` 按 USB 序列号连接（等价于 `wuji_connect` 的 SN 方式）。控制动作作用于整手，不接受 20 关节掩码：

```c theme={null}
// 先扫描发现在线设备及其 USB 序列号
WujiDiscovered* devs = NULL;
size_t count = 0;
wuji_scan(&devs, &count);

// 按设备类型筛出目标 WUJI Hand（device_id == WUJI_DEVICE_TYPE_WUJI_HAND），连接后再释放列表
WujiDevice* dev = NULL;
for (size_t i = 0; i < count; i++) {
    if (devs[i].device_id == WUJI_DEVICE_TYPE_WUJI_HAND) {
        if (wuji_hand_connect_sn(devs[i].serial_number, "wuji_hand", &dev) != WUJI_STATUS_OK) {
            fprintf(stderr, "connect failed: %s\n", wuji_last_error());
            dev = NULL;
        }
        break;
    }
}
wuji_discovered_free(devs, count);

if (dev == NULL) {                            // 未发现一代 Hand，或连接失败
    return 1;
}

wuji_hand_enable(dev);                        // 使能全部 20 关节
wuji_hand_set_all_effort_limit(dev, 1.5f);    // 力矩上限（安培）

float pos[20];
wuji_hand_read_joint_state(dev, pos);         // 20 关节位置快照

wuji_hand_disable(dev);
wuji_dev_disconnect(dev);
wuji_dev_release(dev);
```

### 故障处理与设备信息

| 操作 | C 接口 |
| - | - |
| 清除整手故障 | `wuji_hand_clear_all_faults` |
| 读取关节诊断（母线电压、温度、错误码） | `wuji_hand_get_all_diagnostics` |
| 读取固件软限位上下界 | `wuji_hand_get_soft_limits` |
| 读取手性 | `wuji_hand_get_handedness` |
| 读取固件版本 | `wuji_hand_get_firmware_version` |
| 读取产品序列号 | `wuji_hand_get_product_sn` |
| 读取输入电压 | `wuji_hand_get_input_voltage` |
| 读取温度 | `wuji_hand_get_temperature` |
| 查询关节名称 | `wuji_hand_joint_label` |
| 查询手指名称 | `wuji_hand_finger_name` |

`wuji_hand_joint_label` 和 `wuji_hand_finger_name` 是静态函数，无需设备连接。

## WUJI SDK 数据类型

### HandJointStates

20 关节实时状态（`hand.joint_states().subscribe()` 订阅帧）。手指顺序为 finger-major：`{left,right}_finger{1..5}_joint{1..4}`。

| 字段 | 类型 | 说明 |
| - | - | - |
| `header` | `FrameHeader` | 帧头 |
| `position` | `list[float]` | 20 关节弧度位置，始终长度 20 |
| `velocity` | `list[float]` | 角速度，未提供时长度 0 |
| `effort` | `list[float]` | 关节力矩，未提供时长度 0 |

```json theme={null}
{
  "header": { "seq": 42, "timestamp_us": 1709876543210, "frame_id": "" },
  "position": [0.001, -0.012, 0.087, 0.045, ...],
  "velocity": [],
  "effort": []
}
```

### HandJointCommand

20 关节指令帧。`seq` 由客户端单调递增，便于接收方检测丢帧。

| 字段 | 类型 | 说明 |
| - | - | - |
| `seq` | `int` | 客户端自增序号 |
| `position` | `list[float]` | 目标位置，长度 20 |
| `velocity` | `list[float]` | 目标速度，可选 |
| `effort` | `list[float]` | 目标力矩，可选 |

### TactileGloveFrame

配对触觉手套的单帧压力数据，24×32 网格。

| 字段 | 类型 | 说明 |
| - | - | - |
| `handedness` | `int` | 手性（0 = 左、1 = 右，注意与 `WujiHand` SDO 端编码相反） |
| `sequence` | `int` | 帧序号 |
| `timestamp_ms` | `int` | 设备时间戳（毫秒） |
| `pressure` | `list[float]` | 768 个 f32 压力值，按 24×32 行主序 |

### 错误码位域

通过 Python 的 `hand.get_all_diagnostics()` 或 C 的 `wuji_hand_get_all_diagnostics()` 读取关节诊断。返回数据的 `error_code` 是 `u32` 位域，每一位对应一种故障，`0` 表示无故障。

该字段使用一代 WUJI Hand 的按位编码，应按位判读，不可传入 `WujiHand2.describe_error()` 或 `wuji_hand_2_describe_error()`。

## WUJI Hand SDK 订阅

### WUJI Hand 数据订阅

WUJI Hand 产品文档已归档，订阅接口说明随本页维护。设备 USB 直连，Python 由 `wuji_sdk.WujiHand` 暴露，C 由 `wuji_hand_*` 系列函数暴露。

| 操作 | Python | C |
| - | - | - |
| 订阅关节状态 | `hand.joint_states().subscribe()` | `wuji_hand_subscribe_joint_states()` |
| 读取关节位置快照 | 无对应接口，从订阅帧读取 | `wuji_hand_read_joint_state()` |
| 打开实时控制会话 | `hand.realtime_controller(LowPass(cutoff_hz=...))` | `wuji_hand_realtime_controller_open()`、`wuji_hand_realtime_controller_close()` |
| 发布 20 关节指令 | `hand.joint_command().publish()`、`publisher.send(joints)` | `wuji_hand_joint_command_publish()`、`wuji_hand_joint_command_publisher_send()` |
| 写入滤波目标位置 | 无对应接口，经 publisher 下发 | `wuji_hand_realtime_controller_set_target_position()` |
| 读回实际位置与力矩 | `ctrl.get_actual_position()`、`ctrl.get_actual_effort()` | `wuji_hand_realtime_controller_get_actual_position()`、`wuji_hand_realtime_controller_get_actual_effort()` |
| 读写力矩上限 | `hand.set_all_effort_limit(amps)`、`hand.get_all_effort_limit()` | `wuji_hand_set_all_effort_limit()`、`wuji_hand_get_all_effort_limit()` |
| 探测触觉手套在位 | `hand.is_tactile_attached()` | `wuji_hand_is_tactile_attached()` |
| 订阅触觉压力帧 | `hand.tactile.subscribe_pressure_frame()` | `wuji_hand_subscribe_tactile_pressure_frame()` |
| 订阅触觉状态 | `hand.tactile_status().subscribe()` | `wuji_hand_subscribe_tactile_status()` |
| 读取触觉手套信息、诊断与手性 | 无对应接口 | `wuji_hand_get_tactile_device_info()`、`wuji_hand_get_tactile_diagnostics()`、`wuji_hand_get_tactile_handedness()` |

#### 订阅关节状态

订阅 20 关节实时位置，可选含速度与力矩：

> [tab] Python
>
> ```python theme={null}
> sub = hand.joint_states().subscribe()
> for _ in range(100):
>     state = await sub.recv_async()
>     print(f"seq={state.header.seq}, joint0={state.position[0]:+.3f}")
> sub.close()
> ```

> [tab] C
>
> ```c theme={null}
> void on_state(WujiFrameKind kind, const WujiHandJointStates *frame, void *user) {
>     if (kind != WUJI_FRAME_KIND_OK) return;
>     printf("seq=%u, joint0=%+.3f\n", frame->header.seq, frame->position[0]);
> }
>
> WujiSub *sub = NULL;
> wuji_hand_subscribe_joint_states(hand, on_state, NULL, &sub);
> // ... 后台接收一段时间后
> wuji_sub_close(sub);
> ```

Python 的 `hand.joint_states().subscribe()` 返回 `Subscription[HandJointStates]`。C 侧同一数据由 `WujiHandJointStates` 承载，`position` / `velocity` / `effort` 三个数组各带一个长度字段。

#### 发布关节指令（实时控制）

实时控制会话用低通滤波抑制高频抖动。会话内取 PUB 句柄，每次推送恰好 20 个关节指令（每项 `position` / `velocity` / `effort`），指令结构与 WUJI Hand 2 相同，控制代码可在 WUJI Hand 2 与 WUJI Hand 之间直接迁移：

> [tab] Python
>
> ```python theme={null}
> from wuji_sdk import JointCommand, LowPass
>
> with hand.realtime_controller(LowPass(cutoff_hz=5.0)) as ctrl:
>     publisher = hand.joint_command().publish()
>     joints = [JointCommand(0.0, 0.0, 0.0)] * 20
>     joints[0] = JointCommand(0.3, 0.0, 0.0)
>     publisher.send(joints)
>     print(ctrl.get_actual_position()[0], ctrl.get_actual_effort()[0])
>     publisher.close()
> ```

> [tab] C
>
> ```c theme={null}
> WujiRealtimeController *ctrl = NULL;
> WujiLowPass filter = { .cutoff_hz = 5.0 };
> wuji_hand_realtime_controller_open(hand, filter, &ctrl);
>
> WujiHandJointCommandPublisher *pub = NULL;
> wuji_hand_joint_command_publish(hand, &pub);
>
> WujiJointCommand joints[20] = {0};
> joints[0].position = 0.3f;
> wuji_hand_joint_command_publisher_send(pub, joints);
>
> float actual_pos[20], actual_eff[20];
> wuji_hand_realtime_controller_get_actual_position(ctrl, actual_pos);
> wuji_hand_realtime_controller_get_actual_effort(ctrl, actual_eff);
> printf("%.3f %.3f\n", actual_pos[0], actual_eff[0]);
>
> wuji_hand_joint_command_publisher_close(pub);
> wuji_hand_realtime_controller_close(ctrl);
> ```

持续控制时按固定频率（典型 100 Hz）循环下发指令。会话句柄支持随时读回实际状态：实际位置为 20 关节弧度值，实际力矩为 20 关节安培值，两者都从非阻塞缓存读取，不影响控制频率。会话句柄可以跨线程共享，不需要加锁，例如一个线程按固定频率下发目标，另一个线程读回实际位置。

C 侧的 publisher 与控制器句柄都需显式释放：`wuji_hand_joint_command_publisher_close()` 与 `wuji_hand_realtime_controller_close()` 对空指针安全，但漏调会泄漏资源。

#### 电机力矩上限

把 20 个关节的力矩上限统一设为指定安培值，并读回长度 20 的数组：

> [tab] Python
>
> ```python theme={null}
> hand.set_all_effort_limit(1.5)
> limits = hand.get_all_effort_limit()
> ```

> [tab] C
>
> ```c theme={null}
> wuji_hand_set_all_effort_limit(hand, 1.5f);
>
> float limits[20];   // finger-major 排列
> wuji_hand_get_all_effort_limit(hand, limits);
> ```

* 默认值 1.5 A，适用于大多数场景
* 合法范围 0.0–3.5 A，超过 3.5 会被限制到 3.5

修改力矩上限会改变关节最大输出能力。固件还会根据关节温度自动降低实际生效的值。完整说明与风险提示见 [WUJI Hand SDK 使用说明 — joint\_effort\_limit](https://docs.wuji.tech/docs/zh/wujihandpy/latest/api-reference.md#joint_effort_limit)。

#### 触觉感知手套同步数据

手与触觉感知手套同 USB 总线接入且手性匹配时，SDK 在连接过程中自动配对。检测配对状态并订阅压力帧：

> [tab] Python
>
> ```python theme={null}
> if hand.is_tactile_attached():
>     tactile_sub = hand.tactile.subscribe_pressure_frame()
>     frame = await tactile_sub.recv_async()
>     print(f"max pressure: {max(frame.pressure):.2f}")
>     tactile_sub.close()
> ```

> [tab] C
>
> ```c theme={null}
> void on_pressure(WujiFrameKind kind, const WujiTactileGloveFrame *frame, void *user) {
>     if (kind != WUJI_FRAME_KIND_OK) return;
>     float max = 0.0f;
>     for (size_t i = 0; i < frame->pressure_len; i++) {
>         if (frame->pressure[i] > max) max = frame->pressure[i];
>     }
>     printf("max pressure: %.2f\n", max);
> }
>
> bool attached = false;
> wuji_hand_is_tactile_attached(hand, &attached);
> if (attached) {
>     WujiSub *tactile_sub = NULL;
>     wuji_hand_subscribe_tactile_pressure_frame(hand, on_pressure, NULL, &tactile_sub);
>     // ... 后台接收一段时间后
>     wuji_sub_close(tactile_sub);
> }
> ```

C 侧另有三个触觉信息读取接口：`wuji_hand_get_tactile_device_info`（写入 `WujiTactileGloveDeviceInfo`）、`wuji_hand_get_tactile_diagnostics`（写入 `WujiTactileGloveDiagnostics`）与 `wuji_hand_get_tactile_handedness`（写入 `uint8_t`）。前两个函数返回 `WUJI_STATUS_OK` 时 `out` 持有堆字段，用完分别调用 `wuji_tactile_glove_device_info_free` 与 `wuji_tactile_glove_diagnostics_free` 释放，非 OK 状态下不要释放。手套不在位或故障时，这些调用返回错误状态，具体原因通过 `wuji_last_error()` 获取。

> [!WARNING]
>
> `wuji_hand_get_handedness` 与 `wuji_hand_get_tactile_handedness` 都返回原始 `uint8_t`，但编码彼此相反，不能混用。`wuji_hand_get_handedness` 是 `0` = 右、`1` = 左，与 `WujiHandedness` 枚举相反，直接套用枚举会把左右颠倒。`wuji_hand_get_tactile_handedness` 是 `0` = 左、`1` = 右，与枚举一致。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.