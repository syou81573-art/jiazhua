# 驱动来源

`icm45686/` 的 8 个 `inv_imu*` 文件来自用户提供的：

`D:\BaiduNetdiskDownload\ICM45686\ICM45686\ICM45686\ICM45686_STM32F103_SPI\HARDWARE\ICM45686`

文件按原样复制，保留 InvenSense/TDK 的版权及许可声明。HPM 平台适配独立位于 `src/imu.c` 和 `src/platform.c`，未复制 STM32 HAL 接口。

`src/drivers/paxini.c` 中的 256 字节 CRC 表和通信时序改编自用户提供的 GEN3 资料包 `【02】Code Example 通信例程/SPI Example.c`。供应商例程中的重标定写操作未在启动路径使用；本项目触觉驱动仅做读取。
