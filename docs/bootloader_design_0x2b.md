# HPM6264夹爪Bootloader详细设计 v0.1

日期：2026-12-16。范围：**64 KiB Boot＋A/B镜像＋CAN FD全量升级**。

**交付状态：设计与初步代码框架；未改现有App/上位机，未连接硬件、未烧录。**

## 1. 功能边界

| 模块 | 功能 |
|---|---|
| Boot，裸机循环 | 检查镜像、选择A/B、CAN接收升级、Flash写入、试运行/回退、加载App |
| App，现有FreeRTOS | 保持触觉/IMU/六维力/电机功能；新增进入Boot和启动确认 |
| 上位机 | 选择升级包、停机、进入Boot、下载/重试、显示进度、重启后验收 |
| 首次安装工具 | J-Link安装Boot＋初始A＋启动状态；保留原NV配置 |

首版不引入RTOS到Boot，不做差分/压缩，不更新Boot本身，不增加看门狗。CRC32用于检出传输/存储损坏，不提供签名认证。

```mermaid
flowchart TD
    P[上电 / PPOR复位] --> R[芯片ROM：Flash启动]
    R --> B[将Boot从Flash复制到AXI SRAM]
    B --> S[读取双启动状态 / 校验镜像]
    S --> U{进入升级或无可用App?}
    U -- 是 --> C[Boot裸机CAN升级循环]
    U -- 否 --> Q[确定已确认镜像 / 候选镜像]
    Q --> T[候选必须先持久化TRIAL]
    T --> L[复制原始App到ILM]
    L --> J[清理中断与外设 / 写handoff / 跳_start]
    J --> A[App启动FreeRTOS]
    A --> OK[初始化与心跳正常后确认]
    C --> V[整包校验 / 提交镜像头 / READY]
    V --> P
```

## 2. Flash地址和偏移

Flash总容量`0x400000 = 4 MiB`；擦除扇区`0x1000 = 4 KiB`。

**ROM Flash API传相对偏移；CPU映射地址＝`0x80000000＋偏移`。范围均包含末地址。**

| 区域 | Flash偏移 | CPU映射地址 | 大小 |
|---|---|---|---:|
| ROM头及保留区 | `0x000000–0x002FFF` | `0x80000000–0x80002FFF` | 12 KiB |
| Boot程序 | `0x003000–0x00FFFF` | `0x80003000–0x8000FFFF` | 52 KiB |
| App A槽 | `0x010000–0x04FFFF` | `0x80010000–0x8004FFFF` | 256 KiB |
| App B槽 | `0x050000–0x08FFFF` | `0x80050000–0x8008FFFF` | 256 KiB |
| 预留 | `0x090000–0x3FBFFF` | `0x80090000–0x803FBFFF` | 3504 KiB |
| 启动状态0 | `0x3FC000–0x3FCFFF` | `0x803FC000–0x803FCFFF` | 4 KiB |
| 启动状态1 | `0x3FD000–0x3FDFFF` | `0x803FD000–0x803FDFFF` | 4 KiB |
| 原NV配置0 | `0x3FE000–0x3FEFFF` | `0x803FE000–0x803FEFFF` | 4 KiB |
| 原NV配置1 | `0x3FF000–0x3FFFFF` | `0x803FF000–0x803FFFFF` | 4 KiB |

Boot总区64 KiB包含头；Boot有效载荷必须≤`0xD000`。是否容纳实际HPM驱动，需要完整链接后检查。

| 槽内内容 | A偏移 | B偏移 | 说明 |
|---|---|---|---|
| 64字节镜像描述 | `0x010000–0x01003F` | `0x050000–0x05003F` | 自定义头，不是ROM头 |
| 头区余量 | `0x010040–0x010FFF` | `0x050040–0x050FFF` | 保持擦除态`0xFF` |
| 原始App起点 | `0x011000` | `0x051000` | 同一种`demo.bin` |
| 当前最大App末地址 | `0x030FFF` | `0x070FFF` | 按128 KiB装载上限计算 |
| 剩余槽空间 | `0x031000–0x04FFFF` | `0x071000–0x08FFFF` | 为后续内存方案扩展预留 |

当前发布的原始App为110408字节；`boot.bin`为122696字节，后者是旧的“ROM头＋App”，不作为A/B原始载荷。

### ROM头配置

| 项目 | Flash偏移 | 本方案 |
|---|---:|---|
| XPI配置 | `0x400` | 沿用当前板Flash参数，实板复核 |
| 镜像容器头 | `0x1000` | 指向Boot镜像描述 |
| Boot镜像描述 | `0x1010` | 长度取Boot实际BIN；装载/入口改为Boot AXI地址 |
| Boot载荷 | `0x3000` | 编译后的Boot BIN |

当前`tools/device.py:boot_image()`把装载/入口写为0；不得原样用于AXI Boot。新打包器需按SDK容器结构设置字段，不能只改Flash烧录地址。

SDK的`fw_info_table_t`从整镜像`0x1010`开始，共128字节：

| 整镜像偏移 | 字段 | 首版值 |
|---:|---|---|
| `0x1010` | offset u32 | `0x2000`，相对容器头`0x1000` |
| `0x1014` | size u32 | Boot BIN实际长度，≤`0xD000` |
| `0x1018 / 0x101C` | flags / reserved0 u32 | 0 / 0 |
| `0x1020 / 0x1024` | load_addr / reserved1 u32 | `0x010A0000` / 0 |
| `0x1028 / 0x102C` | entry_point / reserved2 u32 | 链接后的`_start`地址 / 0；设计要求`_start=0x010A0000` |
| `0x1030–0x106F` | hash[64] | 非签名模式按当前容器规则置0 |
| `0x1070–0x108F` | iv[32] | 非加密模式按当前容器规则置0 |

对应SDK：`soc/HPM6200/HPM6280/boot/hpm_bootheader.h`。Boot打包时应解析ELF入口并检查布局，不能把任意BIN直接当作AXI入口程序。

## 3. RAM及交接

| 用途 | 地址 | 大小 | 状态 |
|---|---|---:|---|
| Boot代码/常量/data/bss/栈 | `0x010A0000–0x010AFFFF` | 64 KiB | 建议窗口，待ROM加载/SDK验证 |
| App ILM运行区 | `0x00000000–0x0001FFFF` | 128 KiB | 沿用当前链接 |
| 写入App的ILM系统别名 | `0x01040000–0x0105FFFF` | 同一块ILM | 用于复制，避免C空指针地址0写入 |
| App DLM | `0x00080000–0x0009FFFF` | 128 KiB | 沿用当前链接 |
| Boot→App mailbox | `0x010BFFC0–0x010BFFFF` | 64 B | 两边链接脚本必须显式保留 |

- Boot载荷≤52 KiB；其载荷＋BSS＋栈还必须≤64 KiB RAM窗口。示例先预留4 KiB栈，实际需测高水位。
- Boot所有运行段均不得落入ILM；使用ROM Flash函数，NOR忙时不访问XIP代码/常量。
- App启动后可以复用Boot原AXI区域；Boot不再返回。复制App期间不能覆盖Boot运行区域。
- 当前App仍受128 KiB ILM限制；256 KiB Flash槽不能放宽这个运行约束。
- 当前App的SHARE_RAM需从16 KiB缩为`16 KiB−64 B`，另建mailbox `NOLOAD`区；App早期取出mailbox，再清除其有效标记。SDK启动过程也需确认不会清除该区。
- 已核对当前SDK的`c_startup()`仅清三类BSS，不清整个SHARE_RAM；当前map无`.sh_mem`占用。ROM内部临时区是否与Boot AXI窗口重叠尚未实板验证。

```text
选槽并整包校验
    → 若试运行，先持久化TRIAL
    → 确认NOR空闲
    → 复制到ILM系统别名（建议读回CRC）
    → 停Boot CAN/DMA/定时器，关全局中断与mie，处理挂起源
    → 写mailbox（来源槽、image_id、trial、generation、node、Boot/App版本、CRC）
    → fence / fence.i
    → 汇编跳0地址_start
    → App重建sp/gp/tp、BSS、mtvec/PLIC，再启动RTOS
```

`bl_port_load_and_jump()`必须不可返回；不调用App的`main()`。首版关闭指令/数据Cache，沿用当前工程方式。

mailbox小端布局：`0x00 magic=0x31485A4A`、`0x04 format=1`、`0x08 slot`、`0x0C image_id`、`0x10 trial`、`0x14 generation`、`0x18 node`、`0x1C Boot版本`、`0x20 App版本`；`0x24–0x37`置0；`0x38`为前56字节CRC，`0x3C`为有效标记。它只传递本次运行身份，不能替代Flash状态。

## 4. 镜像头：64字节，小端

| 偏移 | 字段 | 值/含义 |
|---:|---|---|
| `0x00` | magic u32 | `0x31495A4A`，字节`JZI1` |
| `0x04` | format u32 | 1 |
| `0x08` | product u32 | `0x62642B01`，本项目定义，非HPM官方型号编码 |
| `0x0C` | firmware_version u32 | 上位机显示用版本号 |
| `0x10` | payload_size u32 | `4..0x20000`，不包含头 |
| `0x14` | payload_crc32 u32 | 原始App整包CRC |
| `0x18` | load_address u32 | 0，固定ILM本地地址 |
| `0x1C` | entry_address u32 | 0，固定启动入口 |
| `0x20` | config_format u32 | 首版固定`0x2B000001`，与现有NV兼容 |
| `0x24` | minimum_boot_version u32 | 当前Boot版本1 |
| `0x28–0x37` | flags/reserved | 全部0 |
| `0x38` | header_crc32 u32 | 覆盖`0x00–0x37`，同时作image_id |
| `0x3C` | commit u32 | 最后写`0xC04D17ED`才有效 |

CRC：反射多项式`0xEDB88320`，初值`0xFFFFFFFF`，结果取反；`123456789 → 0xCBF43926`。与Python `zlib.crc32`一致。

```text
升级文件 .jzu： [64 B头][原始App]
Flash镜像槽：  [64 B头][4032 B擦除态][原始App][余量]
```

## 5. 启动状态：两个4 KiB扇区，各用前64字节

| 偏移 | 字段 | 含义 |
|---:|---|---|
| `0x00 / 0x04` | magic / format | `0x31425A4A`（JZB1）/ 1 |
| `0x08` | generation | 每次成功提交递增，u32循环比较 |
| `0x0C / 0x10` | confirmed_slot / image_id | 已确认槽：0=A、1=B、`0xFFFFFFFF`=无 |
| `0x14 / 0x18` | candidate_slot / image_id | 候选槽及对应镜像头CRC |
| `0x1C` | phase | 0=STABLE、1=READY、2=TRIAL |
| `0x20` | flags | bit0=一次性进入升级；仅STABLE允许 |
| `0x24` | node | 1..31，Boot CAN节点号 |
| `0x28–0x37` | reserved | 全部0 |
| `0x38 / 0x3C` | CRC / commit | CRC覆盖前56字节；提交标记同镜像头 |

```text
当前state0有效
    → 擦除state1
    → 写state1前64字节，commit保持FFFFFFFF
    → 读回核对
    → 最后只写commit四字节
    → 读回核对
    → 后续以state1为当前；state0继续保留
```

- 任意一步失败：不得据此试运行候选；可以启动已经校验的旧App。
- Flash读写报错后不能继续用缓存中的“当前扇区”写入；重新读取两份状态再决定。
- 两份都无效：恢复模式，不按版本号猜选。读IO报错时先报错/重试，不当作空Flash擦写。
- 相同generation但内容不同、或代数相差`0x80000000`：视为歧义，进入恢复。
- 镜像存在但未被状态引用：不能自动当成READY。

| 当前状态 | 本次启动操作 | 后续 |
|---|---|---|
| STABLE | 校验并启动confirmed | 不写Flash |
| STABLE＋升级标志 | 先原子清标志，再留在Boot升级 | 下载中断后再次复位可回旧App |
| READY且候选有效 | 先提交TRIAL，再启动候选 | 等待App确认 |
| READY但候选无效 | 清候选，启动confirmed | 无confirmed则恢复 |
| TRIAL | 说明上次未确认；清候选并启动confirmed | 无confirmed则恢复 |
| App确认成功 | 将candidate变为confirmed，清候选 | 保留另一个镜像直到下一次升级 |

**无看门狗：完全卡死时需要人工复位/断电，才能执行回退。确认只证明启动条件通过，不等同全部协议功能验收。**

## 6. CAN FD升级扩展（草案，尚未接入原协议）

### 通道和ID

| 项目 | 定义 |
|---|---|
| 总线 | 上位机CAN0；原有CAN1电机业务不在Boot运行 |
| 物理参数 | 沿用现有1 Mbit/s仲裁、5 Mbit/s数据、BRS |
| 帧类型 | 标准11位ID，FD，固定64字节，未用字节填0 |
| 升级请求 | `0x6C0 + node`；默认node=1即`0x6C1` |
| 升级响应 | `0x6E0 + node`；默认node=1即`0x6E1` |
| 原App进入Boot | 在`0x680+node / 0x6A0+node`维护请求/响应新增action=7 |

以上新增ID在当前工程ID表未使用；它们属于本设计扩展，不是原协议已经实现的功能。仅支持节点1..31的单播，不接受广播升级。Boot节点号存启动状态，不解析业务NV结构；App节点号生效时需同步，初次安装默认1。状态丢失时恢复节点默认1。

### 64字节通用帧

| 字节 | 字段 | 规则 |
|---|---|---|
| 0 | version | `0x2B` |
| 1 | flags | 0 |
| 2–3 | sequence u16 | 请求序号；响应回显；允许回绕 |
| 4–7 | sender_us u32 | 发送方时间；不参与去重 |
| 8 | command u8 | 下表命令 |
| 9 | status u8 | 请求0；响应为结果码 |
| 10–11 | length u16 | 有效载荷字节数，≤44 |
| 12–15 | session u32 | HELLO返回的本轮会话号，非0 |
| 16–19 | offset u32 | DATA为原始App内偏移；其他请求必须为0；响应为下一个期望偏移 |
| 20–63 | payload | 最多44字节 |

### 命令与载荷

| 命令 | 值 | 请求载荷/语义 |
|---|---:|---|
| HELLO | 1 | session=0，length=0；获取当前Boot会话和状态 |
| BEGIN | 2 | 36字节：product、version、length、payload_crc、load、entry、config_format、minimum_boot、header_crc，各u32 |
| DATA | 3 | 1..44字节原始App；offset以App字节0为起点 |
| END | 4 | length=0；只在已收齐时整包校验并提交 |
| STATUS | 5 | length=0；返回状态及下一个期望偏移 |
| ABORT | 6 | 放弃当前下载；保持已确认槽；已READY时先原子清候选 |
| REBOOT | 7 | 无Flash操作在途时应答完成后PPOR复位 |

HELLO/STATUS响应载荷为10个u32：Boot版本、mode、升级phase、confirmed槽、candidate槽、target槽、next_offset、image_length、last_error、download_image_id；无槽为`0xFFFFFFFF`，无下载image_id为0。其他成功响应可无载荷；返回offset。

| 字段 | 线值 |
|---|---|
| mode | 0=RECOVERY，1=RUN，2=UPDATE |
| 升级phase | 0=IDLE，1=ERASING，2=RECEIVING，3=VERIFYING，4=READY，5=ERROR |

结果码：0=OK，1=BUSY，2=BAD_FORMAT，3=BAD_SESSION，4=BAD_OFFSET，5=BAD_IMAGE，6=FLASH_ERROR，7=NOT_ALLOWED，8=NOT_IMPLEMENTED。它们是升级子协议结果码，不混用原App配置状态码。

### 停止等待与重试

```text
主机 BEGIN ──→ Boot逐扇区擦备用槽 ──→ 完成后ACK
主机 DATA(offset=0) ──→ 写入并读回一致 ──→ ACK(next=44)
主机 DATA(offset=44) ──→ 写入并读回一致 ──→ ACK(next=88)
                       ……
主机 END ──→ 完整校验＋提交镜像＋READY ──→ ACK
主机 REBOOT ──→ TX完成 ──→ 复位
```

- 主机同一时刻仅一条在途请求。普通ACK超时初值200 ms，最多重试5次；BEGIN/END可先回BUSY，上位机用STATUS查询，操作总超时初值10 s；实板测量后调整。
- BEGIN/END的BUSY表示匹配当前请求且已受理，正在擦除/校验。STATUS显示RECEIVING表示BEGIN完成，READY表示END完成，ERROR/last_error表示失败；同时核对download_image_id。其他命令BUSY表示本次未受理、当前操作不变。
- 重发使用相同session/sequence/offset/数据；时间戳不参与重复判断。
- `offset == next_offset`才接收新数据；`offset < next_offset`且整个范围已提交、读回数据完全相同才幂等ACK；其他情况返回BAD_OFFSET与期望偏移。防止ACK丢失造成重复写/擦。
- 同一BEGIN重试不得再次擦除；返回当前进度。不同BEGIN在下载/READY阶段返回NOT_ALLOWED，先ABORT才能更换镜像。
- END重试必须返回已完成状态，不能重复写READY。REBOOT应答丢失后，主机重连查询当前固件，不盲目连续复位。
- 进入升级/恢复时通过`bl_port_new_session()`生成非0的32位随机session；拟接入HPM RNG，接口尚未实现。不能只使用固定UID或每次复位重来的计时器。随机会话用于降低旧帧误接收概率，不作为安全认证。
- HELLO重复查询保持session；成功ABORT后更换session且不得复用本次Boot已使用的值。缓存最后一次ABORT请求/响应：相同旧session和请求重试时重发结果及新session，不再次轮换；其他旧session请求返回BAD_SESSION。
- ABORT遇到ERASING/VERIFYING阶段返回BUSY且不受理，等当前Flash操作完成再重试。ABORT完成后上位机使用新session重新BEGIN；掉电后不承诺断点续传，重新HELLO/BEGIN从0开始。
- 写操作逐页/逐扇区推进，保证BUSY/STATUS可响应；不要在CAN ISR内擦写Flash。

## 7. 下载提交顺序及写入边界

```text
BEGIN参数/镜像头CRC验证
    → target = confirmed=A ? B : A
    → 确认目标槽边界
    → 先擦头扇区，使旧目标镜像失效
    → 擦除覆盖新载荷所需的扇区
    → DATA写target+0x1000+offset（跨NOR页时拆分）
    → END读回整包CRC
    → 写头，commit保持FFFFFFFF；读回核对
    → 写头commit；读回核对
    → 双状态记录提交READY(target, header_crc)
    → 才向上位机报告升级提交成功
```

| 操作 | 允许写入 |
|---|---|
| 升级数据/头 | 当前已确认槽以外的目标App槽 |
| 启动状态提交 | state0或state1，每次只动非当前扇区 |
| 普通升级 | 不写Boot、不写预留区、不写原NV |
| 恢复模式且状态确实无效 | 明确重装到A；confirmed=NONE，校验后READY(A)，仍需试运行确认 |

长度检查采用减法防整数溢出；不信任主机传入的Flash绝对地址。Flash操作失败不递增next_offset、不ACK成功。

## 8. App及上位机接入

### App进入Boot，新增维护action=7

```text
沿用boot_id/action_id/revision校验
    → gw_motor_stop
    → 等待停止命令发出及已有Flash作业结束
    → 在COMM Flash作业中保存当前node和REQUEST_UPDATE
    → 回成功响应，等待CAN TX完成
    → ppor_sw_reset
```

仅STABLE且当前App确实为confirmed时接受进入Boot；保存当前生效node，不是pending_node。发送停机命令不等于测得机械静止；正式联调复用现有停机结果确认。

### App启动确认

```text
启动时读mailbox并校验CRC、slot、image_id、generation
    → 正常初始化并启动RTOS
    → COMM/SENSOR均进入过循环，且心跳实际发送成功
    → 建议累计正常运行500 ms
    → COMM异步提交confirmed=candidate
```

- 不要求所有传感器接好才能确认App启动；完整传感器/配置功能仍按原验收测试。
- 当前骨架`bl_state_store()`是Boot阻塞接口；App中需拆成轮询作业，不能阻塞COMM等待整次擦写。
- App的Boot状态写入与原`gw_nv_save_poll()`共用一个Flash作业调度，禁止并发操作同一NOR。
- 未确认时暂停保存NV/恢复出厂持久化/配置格式迁移；首版仅接受原`0x2B000001`格式。
- 确认写入失败：维持未确认，下次复位回旧版，不报告已确认。旧版若不支持该接口，只能用作工厂confirmed初始镜像，不能作为需要自确认的新候选。
- 当前App节点配置变化时需同步Boot节点；发生部分提交时，上位机可用新旧节点读HELLO定位，状态全部损坏则用恢复节点1。
- 首版不增加上电等待窗口：已确认App若CRC正确但业务卡死且无法接收进入Boot命令，需要J-Link设置升级状态或重新安装；试运行未确认的版本仍按复位回退处理。

新增App只读诊断键，走原`0x600+node / 0x620+node`，op=READ、type=u32（0）：

| key | 值 |
|---:|---|
| `0x380` | 当前固件版本 |
| `0x381` | 当前运行槽：0=A、1=B、FFFFFFFF=未知 |
| `0x382` | 当前image_id |
| `0x383` | 当前镜像是否已持久化确认：0/1 |
| `0x384` | Boot版本 |
| `0x385` | confirmed_slot |
| `0x386` | candidate_slot |
| `0x387` | 持久化Boot phase：STABLE/READY/TRIAL |

这些key在当前实现未占用，仍属于待接入扩展；原IDENTITY固件版本字段也应改为真实构建版本。普通非Boot启动且无有效mailbox时返回未知/未确认，不伪造槽信息。

### 上位机升级入口

```text
选择.jzu并本地校验 → 显示版本/长度 → 停机/进入Boot
  → HELLO → BEGIN → DATA逐帧进度 → END → REBOOT
  → 等心跳 → 查询新版本/确认状态 → 传感器及协议验收
```

现有J-Link烧录入口固定向`0x80000000`写`boot.bin`，会覆盖新Boot。接入时必须区分“首次安装组合镜像”和“CAN应用升级包”；现有烧录流程不能直接复用为A/B升级。

首次安装应分别校验并写Boot、A槽、初始state0（confirmed=A、node=1或当前配置值）；state1擦除。先备份原NV，写入范围不得覆盖NV，最后读回核对。组合包的具体ROM镜像生成器本轮未实现。

正式初始A必须包含action7、mailbox读取及状态查询接口。现有旧App只能用于阶段1验证跳转：它没有action7，无法通过CAN再次进入Boot，需要J-Link配合；本轮生成的旧App格式测试包不能当作完整升级演示包。

## 9. 初步目录与实现状态

```text
bootloader/
├─ include/
│  ├─ bl_layout.h              地址、容量、格式常量
│  ├─ bl_core.h                镜像/状态/启动策略接口
│  ├─ bl_update_protocol.h     升级CAN接口草案
│  ├─ bl_handoff.h             Boot→App mailbox定义
│  └─ bl_port.h                HPM适配接口（待实现）
├─ src/
│  ├─ bl_core.c                已实现的可移植逻辑
│  └─ boot_main.c              启动编排骨架，未纳入固件构建
├─ ports/hpm6264/
│  ├─ port_todo.md             芯片适配清单
│  └─ jump.S.example           最终汇编跳转示例
├─ linker/boot_axi.ld.example  内存布局示例，非完整SDK链接脚本
├─ tools/image_tool.py         离线pack / inspect / slot
├─ tests/                     核心与升级包测试
└─ scripts/test_core.ps1       本机离线测试入口
```

| 项目 | 当前结果 |
|---|---|
| 可移植C核心 | 215项检查通过，含15个模拟断电位置 |
| Python升级包工具 | 6项测试通过 |
| 跨语言格式验证 | Python打包当前110408 B原始App，C核心从包头/载荷重建槽并校验通过 |
| 主机CAN下载状态机 | 协议/接口已定义，未实现 |
| HPM CAN/Flash/BSP、AXI启动、mailbox | 待接入和实板验证 |
| Boot实际体积、64 KiB是否足够 | 尚未生成完整Boot ELF，不能下结论 |
| 当前固件、上位机、设备Flash | 本次未修改 |

## 10. 实施顺序和验收

| 阶段 | 实现内容 | 通过条件 |
|---|---|---|
| 1 | AXI最小Boot＋静态选择A | Flash冷启动后正常进入现有App；Boot/App/mailbox无覆盖 |
| 2 | 镜像头、双状态、mailbox、App确认 | A和B可启动；READY先写TRIAL；确认后稳定启动新槽 |
| 3 | CAN下载＋上位机 | BEGIN/DATA/END可升级；丢ACK和重复帧不破坏进度 |
| 4 | 故障/断电验证 | 下载、头提交、READY/TRIAL/确认提交中断均不启动不完整镜像 |
| 5 | 整体验收 | 满足下表用户验收条件 |

| 验收项目 | 通过条件 |
|---|---|
| 默认运行 | 初始化、心跳正常；默认频率下全部传感器信息可接收并正确解析 |
| 原协议 | 原CAN ID对应的全部配置/控制功能保持可用，控制测试可用0指令 |
| 双向升级 | A→B、B→A各成功；版本、镜像CRC、确认状态一致 |
| 非法包 | 错型号/长度/配置格式/CRC、越界偏移全部拒绝；已确认槽和NV不变 |
| 传输异常 | 丢帧/重复/乱序/断线有明确状态；可重新下载 |
| 下载断电 | 正在接收的备用镜像不生效；重新上电启动原confirmed |
| 状态提交断电 | 至少保留一份有效状态；选择完整、可解释的版本 |
| 试运行失败 | 不确认，手动复位后回旧版；不会无限重试失败候选 |
| 配置保持 | 升级前后软限位、频率、SN、零点等NV读回一致 |
| 恢复 | 双状态确实无效时可在默认节点1重新下载；不擦Boot/NV |

离线测试只覆盖逻辑与部分故障模型；不能替代实板供电中断、Flash忙时取指、CAN重发及ROM加载测试。

## 11. 依据

- 本项目：[当前链接脚本](../firmware_0x2b/boards/gripper6264/ram_dlm.ld)、[ROM镜像打包](../firmware_0x2b/tools/device.py)、[NOR驱动](../firmware_0x2b/config/nv_store.c)、[CAN ID](../firmware_0x2b/include/gw_types.h)、[烧录入口](../win_host/gripper_studio/flashing.py)。
- 官方：[HPM OTA RAM布局限制、12 KiB头、可调整分区](https://hpm-apps.readthedocs.io/zh-cn/latest/middleware/hpm_ota/README_zh.html)。
- 官方：[HPM二级Boot单区/双区及下载模式](https://hpm-apps.readthedocs.io/zh-cn/latest/apps/ota/README_zh.html)。
- 上述地址、镜像头、CAN扩展和状态机是本项目设计，不是原协议已有字段，也不是已经实板通过的HPM默认配置。
