# 板级接口

HPM6264IEP3、CPU0；SDK公共SoC目录名为HPM6280。接线对应二指夹爪V1.0原理图。

| 功能 | 控制器 | 引脚 |
|---|---|---|
| 上位机 | CAN0 | TX PB12、RX PB21、STB PA16低有效 |
| 电机 | CAN1 | TX PA25、RX PA26、STB PA23低有效 |
| 触觉总线 | SPI0 | MISO PA29、SCLK PA30、MOSI PA31 |
| 触觉U7选择 | 三位码 | CS1 PB23、CS2 PB24、CS3 PB22 |
| 触觉U9选择 | 三位码 | CS1 PB17、CS2 PB18、CS3 PB19 |
| IMU | SPI3 | CS PC18、MISO PC19、SCLK PC20、MOSI PC21 |
| 六维力 | UART2/RS485 | TX PB26、RX PB27、DE及/RE PC12 |

| 接口 | 当前配置 |
|---|---|
| CAN0 | 标准ID、ISO FD、1M/5M、BRS=1 |
| CAN1 | HEMM扩展ID、FD、1M/1M、BRS=0 |
| SPI0 | mode3、1 MHz；3025地址1、2015默认地址3 |
| SPI3 | mode3、12 MHz；ICM45686 FIFO 6400 Hz |
| UART2 | 115200/8N1；500 Hz主动上传16 B帧 |

每指3025含77×3点值、2015含52×3点值；分别读取阵列和合力。U9/2015无有效数据时，只读扫描其他选择码并验证身份、CRC，不修改传感器地址存储。CS三位在传感器上电时需为111，运行中111表示取消选择。
触觉CS初始化为111后静默3秒再开始采集，与旧实板流程一致；以非阻塞期限实现，IMU、六维力和COMM照常运行。

六维力先监听3秒，已有有效流立即接入；总线静默才发送500 Hz启动命令。完全无回应时等待1秒重试，最多2次，保留ACK校验。2026-12-15修复版人工上电后3.046810秒收到有效数据，后续35秒7011/7011帧有效；启动最初2.8秒未记录，详见[验收记录](../ACCEPTANCE.md)。

CAN每路一个硬件TX槽，TC中断才表示发送完成；RX为24项硬件FIFO＋32项软件环形区，CAN0 STOP有独立槽。COMM推进总线取消/恢复，旧运动目标不自动恢复。

设置：bsp/gw_board_config.h、bsp/gw_force_profile.h、modules/motor/product_profile.h。链接脚本：boards/gripper6264/ram_dlm.ld。[采集方式](dma_acquisition.md) · [实测状态](validation.md)
