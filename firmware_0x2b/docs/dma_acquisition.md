# 当前采集后端

本文件名与gw_spi_dma/gw_uart_dma API名称为兼容保留；当前不启用HDMA。

```mermaid
flowchart LR
  T[触觉 SPI0] -->|同步PIO| S[SENSOR]
  I[IMU SPI3 FIFO] -->|同步PIO| S
  U[六维力 UART2] -->|FIFO中断| R[2048 B静态字节环形区]
  R -->|逐字节解析| S
  S --> L[完整样本＋计数＋时间＋有效位]
  L -->|短临界区| C[COMM最新值缓存]
```

| 路径 | 文件 | 处理 |
|---|---|---|
| SPI | bsp/gw_spi_dma.c | SDK PIO；SENSOR可被COMM抢占；错误计数及外设复位 |
| UART RX | bsp/gw_uart_dma.c | FIFO ISR收字节、记录观察时间；溢出递增loss_epoch |
| UART TX | bsp/gw_port_hpm.c | 启动命令PIO/GPTMR；发送完成后释放DE |
| 触觉 | drivers/paxini3025.c | 12 ms读取；CRC成功才发布；阵列/合力独立时间 |
| IMU | drivers/icm45686.c | 每次最多32个FIFO包；逐包计数，保存最新值 |
| 六维力 | drivers/ft_stream.c | 重组、CRC、换算；丢字节清半帧 |

正常覆盖最新样本不算采集丢失；FIFO/环形区溢出单独计数。采集频率和上报频率独立，无软件滤波或历史回放。

FIFO映射时间、UART观察时间和触觉读取时间带TIME_APPROX。并发有效性由[默认流验收](validation.md)检查。
