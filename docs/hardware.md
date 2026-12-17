# 二指夹爪 V1.0 硬件映射

依据项目根目录的 `二指夹爪V1.0.pdf`。主控为 **HPM6264IEP3**。SDK 1.12.1 将 HPM6200 家族实现命名为 HPM6280，因此板级 YAML 和 OpenOCD 配置中保留 HPM6280 名称。

| 功能 | 控制器/引脚 | 原理图 |
|---|---|---|
| U7/U9 共用触觉总线 | SPI0：PA29 MISO、PA30 SCLK、PA31 MOSI | 第3、8页 |
| U7 片选 | CS1 PB23、CS2 PB24、CS3 PB22 | 第3、8页 |
| U9 片选 | CS1 PB17、CS2 PB18、CS3 PB19 | 第3、8页 |
| 板载 ICM45686 U18 | SPI3：PC18 CS、PC19 MISO、PC20 SCLK、PC21 MOSI | 第4、8页 |
| CAN0 输入接口 | PB12 TX、PB21 RX、PA16 STB（低有效工作） | 第3、5页 |
| CN1 六维力 CAN1 | PA25 TX、PA26 RX、PA23 STB（低有效工作） | 第3、5页 |
| TP1 RS-485 | UART2：PB26 TX、PB27 RX；PC12方向（高发送、低接收） | 第3、4、6页 |
| TP9 JTAG | 1 GND、2 VTref、3 TCK、4 TMS、5 TDI、6 TDO、7 TRST | 第7页 |

触觉两组 CS 空闲均为 `111`；模组2通信时，被选中组 CS3/CS2/CS1 为 `011`，另一组保持 `111`。固件先将六根 CS 拉高并静默3秒，再交替读取 U7/U9。原理图 U7/U9 的 VDD 是 +5V，信号侧为3.3V；这不代表电源可以由 GPIO 开关。

TP1 针脚：1=GND、2=24V、3=A、4=B。PC12 同时连接 SP3485 的 DE 和 /RE。详情见 [RS-485](gripper_rs485.md)。

当前 J-Link 配置采用 `reset_config none` 和14MHz请求时钟，这是之前在本板验证过的连接方式；启动及通信记录仍保留在 `captures/`。
