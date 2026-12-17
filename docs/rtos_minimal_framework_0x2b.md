**HPM6264 · 最小 RTOS 软件框架**

基线：[协议 0x2B／2026-12-14](C:/Users/jiangwl/Documents/ChatGPT/夹爪/output/md/二指夹爪_CANFD通信协议_V0.1_测试版.md)。本文件保留设计基线；实际实现见 [firmware_0x2b](../firmware_0x2b/README.md)，实板进度见 [验收记录](../firmware_0x2b/docs/validation.md)。

**范围：四个设备模块；COMM＋SENSOR 负责业务；HEALTH 仅统计。不开看门狗，不加跨传感器运动联锁。**

**1. 芯片与运行配置**

| 项目 | 采用配置 |
|---|---|
| HPM6264IEP3 | 单核32位RISC-V；最高600 MHz；800 KB SRAM；4 MB Flash |
| 当前工程 | 保留已有400 MHz运行配置、SDK FreeRTOS port和编译ABI |
| 时间 | MCHTMR单调64位微秒时间；tick沿用4000 Hz／250 μs |
| 内存 | 静态任务、静态队列、静态DMA缓冲；复用现有布局 |
| 总线 | 双指共享SPI0；IMU用SPI3；六维力用UART2；电机用CAN1；上位机用CAN0 |

依据：[芯片手册](https://www.hpmicro.com/Public/Uploads/uploadfile/files/20250205/HPM6200DSV25.pdf#page=74)、[400 MHz捕获](../captures/tactile_2015_readdress_20261214_162408/after.json)、[RTOS配置](../main/include/FreeRTOSConfig.h)、[接线](hardware.md)。配置中的24 MHz为MCHTMR时钟，非CPU主频；tick不等于响应延迟保证。

**2. 目录：设备功能＋型号适配**

```text
main/
├── app/
│   ├── main.c                 # 初始化、启动RTOS
│   ├── app_state.c            # 心跳和状态汇总
│   └── device_binding.c       # 设备与硬件接口绑定
├── rtos/
│   ├── tasks.c                # 三个任务入口
│   └── channels.c             # 队列、通知、快照
├── modules/
│   ├── tactile/               # tactile接口＋paxini_chain适配
│   ├── imu/                   # imu接口＋icm45686适配
│   ├── force/                 # force接口＋rs485适配
│   └── motor/                 # motor接口＋hemm适配
├── protocol/
│   ├── protocol_2b.c          # 编解码
│   ├── protocol_service.c     # 身份、能力、对时、请求路由
│   └── telemetry.c            # 周期报告、触觉分片、发送
├── config/
│   ├── config.c               # 配置、SN、维护动作
│   ├── nv_store.c             # 两槽保存与加载
│   └── product_profile.h      # 能力、源配置、必要超时
├── bsp/                       # 复用CAN/SPI/UART/DMA/时钟/Flash
├── tests/                     # 单项验证、整机联调
└── tools/host_2b.py            # 主机收发、解码、记录
```

`任务／协议 → 设备公开接口 → 型号backend → BSP`。换零件主要改backend和绑定；不重写RTOS框架。

**3. RTOS 调度与信息传递**

```mermaid
flowchart TB
    HOST["CAN0：上位机"] --> RX["ISR：入队＋通知"]
    DRIVE["CAN1：电机"] --> RX
    RX --> COMM["COMM · P4<br/>协议／电机／配置／上报"]
    HOST -->|STOP| STOP["独立接收槽"]
    STOP --> COMM
    DMA["SPI／UART／DMA完成"] --> SENSOR["SENSOR · P3<br/>触觉／IMU／六维力"]
    SENSOR --> SNAP["完整最新快照"]
    SNAP --> COMM
    COMM --> REQ["设备操作请求"]
    REQ --> SENSOR
    SENSOR --> RESULT["操作结果"]
    RESULT --> COMM
    COMM -->|报告／应答| HOST
    COMM -->|控制／停止| DRIVE
    STAT["HEALTH · P1<br/>每秒CPU／栈统计"] --> COMM
```

| 任务 | 唤醒 | 初始栈 | 唯一修改的状态 |
|---|---|---:|---|
| COMM，P4 | CAN事件／最长1 tick | 8 KiB | 电机、协议、配置、发送 |
| SENSOR，P3 | DMA/设备请求／最长1 tick | 8 KiB | 触觉、IMU、六维力、SPI/UART |
| HEALTH，P1 | 每1 s | 1.5 KiB | CPU/栈统计 |
| IDLE，P0 | 系统自动调度 | 1 KiB | 系统空闲 |

**抢占时序示意，非实测时间：**

```mermaid
sequenceDiagram
    participant S as SENSOR P3
    participant I as CAN ISR
    participant C as COMM P4
    participant M as CAN1电机
    S->>S: 采集／解析
    I-->>C: 报文入队＋通知
    Note over S,C: COMM抢占SENSOR
    C->>C: 校验目标，更新最新槽
    Note over C: 控制期限到达
    C->>M: 提交目标
    C->>C: 等待通知／期限，进入阻塞
    Note over S,C: SENSOR继续执行
    S->>S: 发布完整样本
    M-->>I: 电机反馈
    I-->>C: 通知
    C->>C: 更新状态，安排上报
```

`COMM每轮：STOP → 限量RX → 到期电机控制 → 事务推进 → 限量发送 → 阻塞等待`

执行规则：ISR只搬运；短临界区复制完整快照；双指SPI0串行。限制每轮工作量，让COMM实际阻塞、SENSOR获得运行时间；taskYIELD不能替代阻塞。已有“DMA＋有界阻塞等待”可复用。

**4. 最少缓存与周期**

| 信息 | 保存方式 |
|---|---|
| CAN接收 | 每路32槽静态ring；STOP独立 |
| 传感器 | 最新完整样本；含源时间、序号、flags |
| 电机 | 最新目标1条＋已提交记录1条＋最新状态1条 |
| 修改事务 | 请求1条＋结果1条；已受理操作预留结果 |
| 传感器输出 | 四流各一个READY；发送时冻结ACTIVE |
| 应答／事件 | 小型静态FIFO，例如各8条 |

```mermaid
flowchart LR
    A["10路原始输入<br/>IMU、FT、每指四路"] --> B["最新样本"]
    B -->|上报期限到达| C["4路READY<br/>IMU、FT、指1、指2"]
    C --> D["冻结ACTIVE"]
    D --> E["CAN0"]
    D --> F["每指8片<br/>同组数据不变"]
    F --> E
```

| 周期工作 | 默认值 |
|---|---:|
| 电机控制／反馈 | 各200 Hz |
| IMU／六维力上报 | 各200 Hz |
| 每指触觉 | 83.3组/s；每组8×64 B |
| 心跳 | 10 Hz；20 B；0x160＋N |

每指：3025的77点＋2015的52点＋两份合力；四路源时间/flags分别保留。采集率与上报率分开，83.3 Hz用绝对期限与余数累加。

**5. 必须保留的协议操作**

| 功能 | 最小实现 |
|---|---|
| 身份／CAPS／对时／诊断 | 直接读统一快照、组帧 |
| 位置／阻抗／限位 | motor模块全部实现；频率和物理限值按实测能力声明 |
| STOP／恢复／超时 | motor_step处理；停止清旧目标，恢复后等新目标 |
| CONFIG／SN／六项ACTION | 一个修改事务、一个busy标志、最近终态缓存 |
| 六项ACTION范围 | 电机清零、力清零、清故障、保存配置、恢复默认、重启 |
| 控制／反馈频率 | 成对校验与提交；反馈≤控制；不超过实测能力 |
| WRITE_AND_SAVE | 候选值＋全部待保存配置；成功后提交RAM |
| REBOOT | 响应真实TX完成后延时100 ms |

```mermaid
flowchart LR
    A["校验／去重"] --> B["候选配置"]
    B --> C["另槽写入＋校验"]
    C -->|成功| D["提交RAM／版本<br/>DIRTY＝0"]
    C -->|失败| E["保留旧RAM／Flash<br/>版本／DIRTY"]
    D --> F["最终CONFIG_RSP"]
    E --> F
```

- WRITE_AND_SAVE不发IN_PROGRESS；相同完整请求不重复保存。
- ACTION和WRITE_AND_SAVE共用boot_id/action_id；重发先匹配原结果，再校验新请求版本。
- CLEAR_FAULT的cfg_revision固定0；恢复不重放旧目标。
- Flash分步处理，避免等待擦写卡住COMM；首版不加文件系统、磨损均衡。
- 不启用WD和任务卡死监测；相关未产生计数为0，CPU统计未就绪时valid=0。

**6. 单项验证 → 两条最终验收标准**

**最终只按下表两条验收；单项验证用于开发排查。** 逐项勾选见[最终验收清单](acceptance_0x2b.md)。

```mermaid
flowchart LR
    A["RTOS＋CAN0"] --> B["触觉"]
    A --> C["IMU"]
    A --> D["六维力"]
    A --> E["电机"]
    B --> F["配置／保存／重启"]
    C --> F
    D --> F
    E --> F
    F --> G["① 启动、心跳正常<br/>默认全量数据接收解析正常"]
    G --> H["② 协议全部功能<br/>逐项操作并核对实际效果"]
    H --> I["两条均通过 → 验收通过"]
```

| 单项 | 最低通过条件 |
|---|---|
| RTOS／CAN0 | 调度持续；无死锁/栈越界；帧例匹配；心跳及身份/能力/对时/诊断可查询 |
| 触觉 | 每指77＋52点、两份合力正确；四路时间/flags正确；8片不混组 |
| IMU | 单位/方向/源计数正确；重复、陈旧标记正确 |
| 六维力 | 六轴N/N·m正确；实际上传可解析；清零有实际结果 |
| 电机 | 200 Hz位置控制；阻抗控制实际可用；STOP/恢复正常 |
| 配置／动作 | 合法值读回；非法值不改配置；成对频率原子更新；动作不重复执行 |
| 保存／重启 | 保存后读回一致；失败保留旧值；节点/SN按协议生效 |

| 最终验收标准 | 通过条件 |
|---|---|
| ① 启动与默认全量上报 | 初始化、心跳正常；上位机按默认频率收到双指触觉、IMU、六维力及电机反馈，数据解析正确 |
| ② 协议全部功能 | 查询、配置读写/保存、控制、停止/恢复、全部维护动作、诊断与响应规则均正常；请求、响应和实际效果一致 |

不另加固定测试时长、频差比例、CPU/栈比例或看门狗门槛。当前为验收标准，尚未执行本轮实测。

**7. 实施顺序与待定项**

`复用BSP/RTOS → 0x2B通信 → 四模块单测 → 配置/保存 → 整机联调`

| 实施前固定 | 内容 |
|---|---|
| STOP | 当前协议缺Byte8..15完整布局 |
| 时间/序号 | 命令超时、停止确认、陈旧/重组期限、seq新旧及回绕 |
| 器件 | 接入已验证2015访问流程；核准六维力实际格式/清零方式 |
| 存储 | Flash分区、动作执行条件、恢复默认的范围 |

现有main为0x21／旧0x27心跳。新版节点1：心跳0x161，触觉0x701/0x721；主机工具同步修改。[现有工程](../main/README.md)
