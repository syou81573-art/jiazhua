# 二指夹爪 V1.0

本项目对应 [二指夹爪V1.0.pdf](二指夹爪V1.0.pdf)，主控 **HPM6264IEP3**。保留自制夹爪板的触觉、板载 IMU、CAN 和 RS-485 代码；引脚见 [硬件映射](docs/hardware.md)。

## 应用

| 构建参数 | 功能 | 默认配置 |
|---|---|---|
| `sensors` | U7/U9双触觉、CAN1六维力、CAN0收发测试、RS-485应答测试 | 触觉SPI0 1MHz，每秒100对读取；J-Link每秒打印 |
| `imu` | 板载ICM45686独立诊断 | SPI3 1MHz，ODR 800Hz，J-Link每秒打印物理值 |
| `force485` | TP1 RS-485 六维力 Modbus RTU 读取 | 115200 / 8N1 / 站号1，每秒查询并对齐打印 Fx/Fy/Fz、Mx/My/Mz |
| `gateway` | CAN0/XT30 与 CAN1/CN1 双向转发，同时运行 RS485 六维力读取 | 两侧CAN FD 1M/1M、80%采样点；保留报文ID、DLC、FD/BRS和数据 |

各应用分别生成 RAM 固件，下载其中一个会替换当前运行程序。`force485` 独立运行六维力采集；`gateway` 让电脑端HEM控制程序经板子访问电机，并保留485采集；`sensors` 暂未合入 IMU。电机闭环由电机驱动器执行，HPM转发应用不主动生成运动命令。各应用均不写入 Flash。

触觉按模组2、每只116触点配置。此前已读过完整触点数据，但实际触点数与逐点受力响应尚未完成验证；1MHz是当前诊断基线，最高可靠速度仍待确认。详见 [验证说明](docs/validation.md)。

## 目录

```text
boards/gripper6264/     自制板SDK定义
config/jlink.cfg        CPU0 / J-Link配置
include/               公共驱动接口、格式化和RTT内存屏障
src/sensors/           双触觉、CAN和RS-485主程序
src/imu_monitor/       板载IMU独立主程序
src/force485/          RS-485六维力读取和1Hz对齐输出
src/can_gateway/       CAN0/CAN1双向转发，与RS485采集共用主循环
src/drivers/           GEN3 SPI和ICM45686平台适配
src/common/            IMU格式化、六维力Modbus解码和CAN转发队列
vendor/icm45686/       保留版权声明的TDK驱动
scripts/               统一编译、运行、测试入口
tools/                 J-Link查看器及通信测试工具
tests/                 SPI协议和文本解析测试
docs/                  接线、协议、验证及清理记录
captures/              自制板实测证据和新采集输出
build/<App>/          编译生成的ELF/BIN
```

## 编译和运行

SDK默认位置为 `D:\project\robot_feet\sdk_env_v1.12.1`，可用 `-SdkRoot` 修改。SDK中的 HPM6280 名称属于 HPM6200 家族实现，实际器件仍是 HPM6264IEP3。

在项目根目录运行：

```powershell
# 编译主采集程序
.\scripts\build.ps1

# 编译、下载到RAM并持续打印，Ctrl+C退出查看器
.\scripts\run.ps1

# 板载IMU独立诊断
.\scripts\run.ps1 -App imu

# TP1上的六维力传感器，1Hz查询并对齐打印；不执行清零
.\scripts\run.ps1 -App force485 -Baud 115200 -Station 1

# 电脑SLCAN接XT30/CAN0，电机接CN1/CAN1；启动双向转发和485采集
.\scripts\run.ps1 -App gateway

# 已经下载force485后只附加查看，不重新下载
.\scripts\run.ps1 -App force485 -Attach

# 只查看已运行、且与本地ELF匹配的主采集程序
.\scripts\run.ps1 -Attach

# 有限时间采集并保存
.\scripts\run.ps1 -Seconds 20 -OutDir captures\check_new
```

产物为 `build/<App>/output/demo.elf`、`demo.bin`。新输出目录必须不存在。J-Link默认请求14MHz时钟，可用 `-JtagKHz` 调整；同一J-Link同时只运行一个查看器。`force485` 保存 `force485.txt`、`force485.csv` 和 `summary.json`；力为 N、力矩为 N·m，超时或校验错误显示 `--` 和状态，避免重印旧值。`-Baud`、`-Station`、`-Parity None|Odd|Even`、`-StopBits 1|2` 在编译下载时生效，`-Attach` 使用板上当前参数。

重新编译或切换应用后先正常下载，再使用 `-Attach`。附加模式不会下载，不能用新ELF解释旧镜像的内存地址。退出查看器会关闭调试服务，CPU继续运行；RAM程序断电后不保留。

## PC 通信测试

RTT查看器只需SDK自带Python。CAN/RS-485工具需要完整Python环境及 [requirements.txt](tools/requirements.txt)：

```powershell
.\.venv\Scripts\python.exe -m ensurepip
.\.venv\Scripts\python.exe -m pip install -r tools\requirements.txt
```

保持主采集程序的J-Link查看器运行，在另一终端执行：

```powershell
# USB转485双向验证；COM号按实际连接修改
.\.venv\Scripts\python.exe tools\rs485_test.py --port COM17 --count 500 --out captures\rs485_new

# candleLight与CAN0：经典CAN 1Mbps
.\.venv\Scripts\python.exe tools\can0_candle_test.py --rates 100,1000 --seconds 5 --out captures\can0_new

# 双触觉有限读取验证，分频80对应SPI 1MHz
.\.venv\Scripts\python.exe tools\dual_tactile_bench.py --divisors 80 --modes 1 --duration-ms 5000 --out captures\tactile_new
```

`sensors` 的485测试使用专用二进制请求/应答协议；六维力传感器改用独立的 `force485` 应用，详见 [485协议与实测](docs/gripper_rs485.md)。CAN0只回应ID `0x6A0`，回复ID为 `0x6A1`。两种测试均检查外部应答，并结合板端计数排除本地回显。

双触觉工具会改变读取配置，有限测试结束后恢复1MHz、每秒100对读取。测点数可分别用 `--u7-points` / `--u9-points` 指定，应与真实型号对应。完整点数据保存在暂停后的快照中；常规屏幕/CSV输出为合力。

## 软件检查

HEMM XQ2 电机另有独立的 PC 命令行工具 [hemm_control.py](tools/hemm_control.py)，集成位置、速度和 MIT 模式，控制命令 200 Hz，反馈按列对齐显示。连接参数、命令示例和停止方式见 [电机控制说明](docs/hemm_control.md)。

```powershell
.\scripts\test.ps1
```

脚本运行Python解析测试和本机LCC64编译的SPI/IMU格式测试。LCC64默认使用本机MATLAB所带版本，可通过 `-LccRoot` 修改；RISC-V交叉编译器不能替代本机测试编译器。产物位于 `build/tests`。

整理后两套固件编译、C测试和3项Python测试通过；本次整理没有重新下载固件。驱动来源见 [vendor/README.md](vendor/README.md)。

## 清理记录

旧EVK工程、COM26高速通信板工程、旧串口/IIC控制程序、过期文档和构建缓存已移除。自制板原理图、器件/协议PDF和自制板实测记录保留。清理前备份位于项目外，见 [备份记录](docs/cleanup_backup.json) 和 [清理清单](docs/cleanup_removed_paths.json)。
