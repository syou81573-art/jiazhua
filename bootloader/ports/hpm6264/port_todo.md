# HPM6264适配清单（未接硬件）

当前 `bl_port.h` 只有接口；`boot_main.c` 不进入默认构建。完成下列项目前不生成烧录镜像。

| 接口 | 接入方法 | 必须验证 |
|---|---|---|
| `bl_port_init` | 最小CPU时钟、MCHTMR、CAN0、XPI配置；不初始化传感器或RTOS | ROM载入AXI后可执行、RAM布局无覆盖 |
| `bl_hpm_flash.read` | `rom_xpi_nor_read`，使用Flash偏移 | 返回值、边界、读写一致 |
| `erase_sector/program` | 参考现有 `config/nv_store.c` 的ROM API及busy轮询 | 4 KiB扇区、实际页大小、超时、跨页拆分；返回前NOR空闲 |
| CAN0 | 复用现有引脚和1 Mbit/s仲裁、5 Mbit/s数据参数 | 标准FD+BRS、64字节帧、TX完成、重发幂等 |
| `bl_port_reset` | `ppor_sw_reset(HPM_PPOR,1000)` | 回到ROM并重新装载Boot |
| `bl_port_new_session` | HPM RNG生成非0会话号；Boot内保存已使用值 | HELLO不轮换；ABORT轮换且重发幂等；生成失败不得受理写请求 |
| `bl_port_load_and_jump` | 通过系统别名`0x01040000`写ILM；写handoff；关中断/停外设；`fence.i`后跳`_start` | App栈/全局指针/中断控制器重新初始化 |
| `bl_update_service` | 按设计文档的停止等待协议实现 | 只能写备用槽；整包校验后才提交镜像头及READY |

CAN0实用参数（来自现有BSP）：

| 项目 | 值 |
|---|---|
| TX / RX / STB | PB12 / PB21 / PA16；STB先置1，初始化成功后置0 |
| CAN时钟 | PLL0_CLK0 / 5；必须实读确认80 MHz |
| 仲裁位时序 | prescaler=4，seg1=15，seg2=4，SJW=4；1 Mbit/s，采样点80% |
| 数据位时序 | prescaler=1，seg1=11，seg2=4，SJW=4；5 Mbit/s，采样点75% |
| 模式 | ISO FD，BRS，TDC offset=12 / window=0 |
| TX完成 | `TXBRP[0]=0`且`TXBTO[0]=1`；提交成功不等于发送成功 |
| TX取消 | 等待TXBRP清零后才复用buffer或跳App |
| 时间基准 | MCHTMR 24 MHz，高低高读取，换算微秒 |

Boot可直接轮询硬件FIFO/TX状态，不沿用原ISR到FreeRTOS通知的调用链。升级解析器单独处理新增ID，不能直接套用只认识原ID集合的`gw_decode_host()`。

- Boot及Flash操作涉及的常量、中断处理函数、栈均在RAM/ROM；不在NOR忙时执行XIP代码。
- 不整文件链接 `gw_port_hpm.c`，它带有RTOS、传感器、DMA等业务依赖。
- Flash页写入先复制到uint32对齐的RAM缓冲，按实际页边界拆分。末尾若ROM API要求字对齐，可用0xFF补齐，但镜像长度/CRC仍只计算真实载荷。busy判断复用原驱动的空闲位采样，不猜`busy_polarity`含义。
- Boot RAM建议`0x010A0000–0x010AFFFF`，代码/常量/初始化数据的Flash载荷≤52 KiB；BSS/栈也必须装入64 KiB RAM窗口。此窗口尚未实板确认。
- `bl_port_load_and_jump`进入前确认Flash空闲；复制后可读回CRC，再清理CAN、中断和DMA；不允许从复制完成到跳转之间运行任何会写ILM的代码。
- App保留mailbox需要同步调整App链接脚本；当前App尚未修改，不能把当前版本直接当作已支持启动确认的候选镜像。
