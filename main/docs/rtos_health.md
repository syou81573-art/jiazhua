# 静态 RTOS 任务、早期诊断和进度看门狗

本工程使用 SDK 内的 FreeRTOS RISC-V 移植层，单核 CPU0，静态分配所有任务栈和 TCB，关闭动态分配及软件定时器。`main()` 不再运行轮询业务循环；板级总线初始化后调用 `gw_os_start()`。

| 任务 | 优先级 | 栈（32 位 word） | 所有权和唤醒 |
|---|---:|---:|---|
| HEALTH | 5 | 384 | 每 10 ms 检查两个业务任务进度；只在检查通过时喂硬件 WDG0 |
| COMM | 4 | 2048 | 唯一拥有 app、startup、runtime、motor、CAN0 编码/路由；CAN IRQ、采集发布及健康故障通知，最长等待 1 tick |
| SENSOR | 3 | 2048 | 唯一拥有 SPI、传感器状态机、六维力字节流解析；UART IRQ 或最长 1 tick 唤醒 |
| IDLE | 0 | 256 | 静态栈；空闲钩子执行 WFI，不喂狗 |

MCHTMR0 明确配置为 OSC24M，tick 为 4000 Hz（250 µs）。超时只是有限调度唤醒，不把 tick 作为采样时间；采样和电机时限仍使用 HPM 64 位微秒时间。每轮处理结束后调用 `ulTaskNotifyTake(pdTRUE, 1)`，没有先清通知再休眠的窗口：通知若在处理结束与等待之间到达，会保留在内核中，使等待立即返回。CAN 与 UART ISR 仅存入队列/更新诊断并 `vTaskNotifyGiveFromISR()`，不调用业务逻辑。首个任务运行前，所有 task handle 已创建，全局中断由调度器开启。

COMM 具有高于 SENSOR 的任务优先级；SPI DMA 传输期间 SENSOR 在静态信号量上等待，COMM 可以继续服务。SPI 仅由 SENSOR 使用。删除了原来单循环中“电机预算不足就跳过采集”的条件，避免每个应答接近 4 ms 时触觉永久得不到采集机会。COMM 仍以短临界区发布绝对预算截止时刻，`gw_port_sensor_budget_us()` 复制该快照供诊断；SENSOR 不直接读取 motor 状态。DMA 通道、缓冲区所有权和故障处理见 [DMA采集说明](dma_acquisition.md)。

微秒时间同样直接读取 OSC24M 驱动的 MCHTMR，不使用可能随 WFI 停止的 CPU MCYCLE。RV32 以 high/low/high 校验读取 64 位计数，避免低 32 位回绕时撕裂；FreeRTOS 只更新比较寄存器，不复位公共计数器。

## 启动和共享状态

`gw_port_init()` 在任何 IMU 复位、陀螺仪稳定等待之前初始化 CAN0/CAN1。IMU 的 begin 只记录初始阶段，SENSOR 每轮推进一次异步 init step；真实数据速率验证由 COMM 的 `app_startup.c` 完成。传感器缺失/未核准不会阻塞 CAN0 诊断。CAN1 或传感器总线初始化失败可保留 CAN0 服务；CAN0 自身不可初始化时没有可用的外部诊断链路，保留板级诊断 RAM。

`-Heartbeat` 构建复用这些任务与健康检查。COMM 首轮在 CAN0 服务可用后生成 `0x27 / 20 B` 心跳，此后按 100 ms 绝对期限发布，错过周期时跳过旧时隙；不等待 SENSOR 或电机 READY。仅发布心跳、接收有效 STOP，不实现完整新版控制/身份协议，也不发送 STOP EVENT。默认 `0x21` 构建仍保留原接口。联调命令和实板记录见 [README](../README.md#20-b-心跳联调配置)。

`gw_board_sensor_publish()` 与 `gw_port_sensor_take()` 对完整约 280 B 样本使用短临界区复制，不在锁内进行 SPI/UART I/O。启动状态同样由 SENSOR 形成快照后短锁发布，COMM 只读取副本。BSP 计数器先复制，然后由 COMM 的 `gw_port_drain_diagnostics()` 调用 `gw_app_sensor_error()` / `gw_app_rx_overflow()`。SENSOR 不再调用这些业务函数。

CAN0 STOP 有独立接收槽，不占普通 RX 队列容量；COMM 仍验证完整协议和控制会话。所有 CAN TX 数据均由 COMM 所有。普通 RX 溢出保留独立计数，由业务层执行故障停止。临界区中没有传感器初始化等待、串口发完等待或 CAN 应答等待。

## RS485 发送结束与热启动判据

HPM6200 UART 没有本工程可用的 TX line-idle IRQ。BSP 使用 **GPTMR0 channel 0**，仅在主动发送期间每 10 µs 服务一次：TX FIFO 为空时最多填一个 FIFO，`TEMT` 表明 FIFO 和移位寄存器都空后才释放 DE，记录完成时间，关闭该定时通道，通知 SENSOR。处理有界，没有等待 TEMT 的忙循环。TX 总期限 20 ms，超时复位发送 FIFO、释放 DE，并报告失败。

`gw_board_uart_tx_poll(&completed_us)` 消费真实完成或失败事件。`gw_board_uart_idle_for()` 在短锁中检查 RX DMA 未读数据、硬件 DR、DMA 故障、当前 TX 和最后总线活动时间；`gw_board_uart_start_tx_idle()` 在切换 DE 前再次检查相同条件。TX 检查 THRE/TEMT 使用 DMA 模块统一读取的 LSR，防止提前清掉 RX 错误位。冷启动发送必须经过上层核准 profile 和静默窗口；热启动检测到既有上传流时不插入命令。这些判据不能替代厂家对半双工主动流可发送窗口的定义。

## CAN bus-off 恢复

恢复由 COMM 的诊断 drain 推进，ISR 不等待模式切换。SDK `mcan_recover_from_busoff()` 内有 `mcan_wait_init_mode_state()`，本工程将其 INIT、清除中断状态、退出 INIT 三个动作拆成跨调用状态机。

首次发现 PSR.BO 时先使控制会话失效并请求停止，将该总线保持为不健康；请求 INIT、取消硬件 TX，必须读回 TXBRP 已清才允许恢复。软件 RX、旧硬件 FIFO 和旧完成事件随后丢弃，避免恢复时重发旧运动帧。退出 INIT 的请求间隔至少 100 ms、最多 3 次；INIT/取消阶段也有期限。只有 PSR.BO 与 CCCR.INIT 都清零才恢复诊断/数据通信，机械停机确认和显式重新 ARM 仍由业务状态机执行。

三次请求后仍未恢复，或无法确认旧 TX 已取消，则保持离线直到板级复位，不无限重试。此策略不会将“请求退出 INIT”误报为已恢复，也不会把恢复通信等同于恢复运动。TX 成功和失败事件均记录本次中断观测时间，失败不会沿用上一帧时间戳。

## 进度看门狗

WDG0 在本次 HPM6264 实板上使用 **CLKSEL=0、EXTCLK=32768 Hz**，配置枚举为 `wdg_clksrc_extclk`；CLKSEL=1 是高速 PCLK，原配置会在首个 RTOS tick 前触发复位。2026-12-12 修正后，COMM/SENSOR/HEALTH 持续运行，RTT 与外部 CAN 均收到连续 10 Hz 心跳。

SDK 1.12.1 的 `soc/HPM6200/HPM6280/hpm_clock_drv.c` 存在两处不适用于本板的实现：`get_frequency_for_wdg()` 将 CLKSEL=0 返回 AHB、CLKSEL=1 返回 32 kHz，与实板选择相反；`clock_set_wdg_source()` 对 `clock_name` 使用时钟源编码宏，错误拒绝 `clock_watchdog0`。因此本工程不通过这两个 helper 选择或验证 WDG 时钟，改由 `wdg_init()` 在 WREN 保护下写入 CLKSEL，核对 CTRL 的 CLKSEL 字段为 0，并使用 `WDG_EXT_CLK_FREQ=32768` 计算期限。

初始化先禁用 WDG、写入禁用态配置，确认 CLKSEL 及 `wdg_get_total_reset_interval_in_us()` 返回值，再 restart 并使能；使能后再次检查。硬件离散档为 `(8192 + 128) / 32768`，配置复位期限约 **253.906 ms**，SDK 整数微秒接口应返回 `253906`。任一检查失败返回错误。初始 restart 仅建立完整首个窗口；之后只允许健康检查通过时喂狗。使能复位、不使能看门狗中断，没有中断或 IDLE 自动喂狗。

本板调试实测：CPU 被 J-Link halt 后等待 300 ms 未复位，WDG 随 debug halt 暂停；不能用暂停 CPU 的方式验证超时复位。将 CPU 恢复到 `gw_os_fatal()`、保持运行但不喂狗后，180 ms 时仍在 fatal，随后再观察 150 ms 已复位到 Flash，说明复位发生在约 180～330 ms 之间，与上述配置期限相符。RAM 查看器在 halt 后临时禁用旧 WDG 再下载，新固件启动时重新配置并使能；退出查看器不暂停 CPU。此测试验证停止喂狗后的硬件复位，分别挂起 COMM/SENSOR 的 50 ms 进度门控仍需单独验证。

`gw_health_progress()` 只在 COMM/SENSOR 的一轮完整服务返回后调用。传感器未就绪但任务仍完成有限状态机工作，属于有效的任务进度。HEALTH 每 10 ms 调用 `gw_health_feed_due()`，必须同时看到两个任务自上次喂狗以来的新进度才喂狗；任一任务超过 50 ms 没有进度会锁存故障，通知 COMM 进入停止流程，并永久停止喂狗直到复位。若 COMM 已阻塞，不能保证软件停止命令被执行，硬件复位也不代表电机已机械停止；电机驱动租约/硬件停机策略仍是独立保障。

栈溢出/assert/scheduler 返回会禁用中断并等待看门狗复位，不继续喂狗。首次运行需测量 task 栈高水位、最大中断延迟、SPI 最长调用时间和端到端电机时限；250 µs tick 不构成台架时限已通过的声明。

建议故障注入：分别挂起 COMM、SENSOR；确认未更新任务超过 50 ms 时锁存对应 fault、喂狗计数停止、约 254 ms 内发生 WDG 复位。普通传感器缺失应继续提供 CAN0 启动诊断，并保持喂狗，因为两个任务都仍在推进。

## CPU 负载与任务栈观测

HEALTH 启动时建立运行时间基线，此后每 1 s 使用 SDK FreeRTOS 的 `uxTaskGetSystemState()` 收集 COMM、SENSOR、HEALTH、IDLE 四个静态任务。固定 `TaskStatus_t[4]` 保存在静态区，按任务 handle 匹配，不按名称查找；不调用格式化统计函数、不输出 printf、不动态分配。`configUSE_TRACE_FACILITY` 与 `configGENERATE_RUN_TIME_STATS` 均启用，计时直接读取既有 `gw_port_now_us()`，不会复位公共 MCHTMR。

SDK 内部的运行时间计数使用 64 位微秒值，避免其先比较再相减的逻辑在 32 位微秒回绕时漏计一个调度片段；对外每秒区间使用 `uint32_t` 无符号差值处理低 32 位回绕。任务增量除以同一区间的总微秒增量，换算为 0～1000 的千分比，并限制结果范围。基线尚未建立、四个任务未完整匹配、快照失败或采样间隔无效时，发布 `valid=false`，不能把这一状态解释为空闲。

`gw_health_metrics_publish()` 发布 COMM/SENSOR/HEALTH 顺序的 `cpu_permille[3]`、`stack_free_words[3]`，以及 `idle_permille`、`sequence`、`valid`。三个栈值通过 `uxTaskGetStackHighWaterMark()` 读取，保留自启动以来最小剩余量，单位为本平台 32 位 word，即字节数为 `word × 4`。IDLE 的负载单独输出；上述三元素结构不包含 IDLE 栈余量。序号随每次采集推进，首个基线快照无有效负载。

这些值是调度归属下的观测估算：ISR 时间会计入被中断任务，IDLE 中的 WFI 时间计作空闲；当前仍在运行的 HEALTH 片段要到切出后才进入累计值，所以各项之和可能有舍入和采样边界误差。任务表采集会短暂挂起调度，栈高水位扫描也会产生开销，其最长时间需要台架测量。该功能用于负载和栈余量验收记录，不能证明 WCET、最坏中断延迟或端到端时限已经达标。
