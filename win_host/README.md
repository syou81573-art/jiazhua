# 夹爪上位机 · Gripper Studio

Windows 桌面上位机，适配 `0x2B` CAN FD 协议。8 个页面：**运行总览、传感器、电机控制、参数配置、设备维护、诊断查询、事件与报文、协议总表**。

| 覆盖 | 内容 |
|---|---|
| 22 类 CAN ID | 身份、能力、对时、停止、位置 / 阻抗控制、反馈、事件及全部传感器 |
| 配置与诊断 | 12 个可写键、184 个可读索引；RAM 写入、写入并保存 |
| 维护 | 电机设零、六维力清零、清故障、保存、默认、重启；SN 读写 |
| 传感器 | IMU、六维力、两指触觉点阵 / 合力及有效状态 |

完整映射见 [协议覆盖表](docs/protocol_coverage.md)，早期验证记录见 [验收结果](docs/acceptance.md)。**107 项上位机自动化测试通过。** 当前固件将触觉 SCLK 输出驱动设为 DS1，两指 3025 / 2015 均有效；最新默认流验收通过：心跳约 10 Hz，电机反馈 / IMU / 六维力约 200 Hz，两指触觉约 83.3 Hz，解析错误为 0。见 [最新固件验收记录](../firmware_0x2b/captures/soft_limits_default_streams_20261215_01/acceptance.json)。

## 启动

双击 **`启动上位机.cmd`**，或运行 **`dist/GripperStudio/GripperStudio.exe`**。发布时复制整个 `GripperStudio` 文件夹，不能只复制 exe。

选择适配器串口和节点号后连接。当前后端为 CANUSB SLCAN FD，CAN0：标准 CAN FD＋BRS，仲裁 1 Mbit/s、数据 5 Mbit/s。启动、连接均**不自动发送运动目标**。

**演示模式仅使用模拟数据，不连接真实硬件，也不能作为验收结果。** 真实运动需在“电机控制”页主动发送；界面显示设备实际就绪、故障和控制许可。

日志目录：`%LOCALAPPDATA%\GripperStudio\logs`。

“设备维护”中的固件烧录支持 J-Link：选择 HPM6264 固件，检测目标后执行烧录。软件会先结束 CAN 控制会话，备份原 Flash / NV，再写入并校验；烧录期间不能同时连接或控制电机。完成后按界面提示确认启动模式并重新连接 CAN。选择多个 J-Link 中的目标时应填写其序列号。

电机停止后，通过“清故障 / 恢复控制”执行协议动作，再主动发送目标。配置页频率单位为 Hz；诊断表保留协议原单位 mHz。触觉阵列按点序显示，悬停可查看三轴值。

预览：`GripperStudio.exe --demo`。日志包含原始帧、解码结果与操作记录；界面可导出 JSON 快照及诊断 CSV。`--log-dir 路径` 可指定日志位置。

本次适配现有 SLCAN FD 串口适配器；更换 PCAN、厂商 USB-CAN 等适配器时需替换 `backend.py` 的传输适配层。依赖与许可证见 [THIRD_PARTY.md](THIRD_PARTY.md)。

## 开发与打包

在项目根目录执行：

```powershell
.\.venv\Scripts\python.exe -m pip install -r win_host\requirements.txt
.\.venv\Scripts\python.exe win_host\run.py

.\.venv\Scripts\python.exe -m pip install -r win_host\requirements-build.txt
.\win_host\scripts\build.ps1
# SDK 位于其他目录时：
.\win_host\scripts\build.ps1 -SdkRoot 'D:\path\to\sdk_env_v1.12.1'
```

PyInstaller 使用 `onedir`；输出 `win_host/dist/GripperStudio/GripperStudio.exe`。存在 `assets/app.ico` 时自动使用该图标。

打包会先执行 `prepare_flash_assets.ps1`，复制 OpenOCD、HPM 配置及许可并生成 SHA-256 清单；缺少 SDK 资源时终止构建。默认 SDK 路径为 `D:\project\robot_feet\sdk_env_v1.12.1`。发布包已包含烧录工具，使用者无需另装 SDK。

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s win_host\tests -v
```
