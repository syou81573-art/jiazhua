---
agent:
  instructions: Use this search API to find relevant content across this site with keywords or natural-language queries, instead of crawling individual pages. Results are returned in Markdown.
  endpoint: https://docs.wuji.tech/.well-known/search?q={query}
  method: GET
  documentation: https://developers.cloudflare.com/ai-search/how-to/search-for-agents/
---

> ## Documentation Index
> Fetch the complete documentation index at: https://docs.wuji.tech/llms.txt
> Use this file to discover all available pages before exploring further.

# 配置设备网络

修改设备网络参数与配置电脑网卡是两个操作。本页修改 WUJI Hand 2 的 `ip_address` 和 `data_port`，电脑网卡仍需与设备处于同一网段。

## 开始前

1. 安装 [WUJI CLI](https://docs.wuji.tech/docs/zh/wuji-cli/latest/first-device.md)，运行 `wuji device list` 记录目标设备序列号
2. 记录当前设备 IP、数据端口和电脑网卡配置，选择同网段且未被占用的新地址
3. 停止设备运动，释放占用设备的直连程序。只读访问不能写入参数

出厂默认 IP、网关和子网掩码见[网络配置](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/interfaces.md#网络配置)。以下 `<SN>` 均使用同一目标设备的序列号。

## 读取当前参数

```bash theme={null}
wuji resources --sn <SN>
wuji get ip_address --sn <SN>
wuji get data_port --sn <SN>
```

资源路径按 `wuji resources` 输出使用。先确认目标设备提供相应参数的写入能力，再修改配置。

## 写入新配置

使用[修改设备地址命令](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device.md#device-set-ip)修改配置。只修改 IP、保留当前数据端口：

```bash theme={null}
wuji device set-ip 192.168.1.201 --sn <SN>
```

同时修改 IP 和数据端口：

```bash theme={null}
wuji device set-ip 192.168.1.201:50002 --sn <SN>
```

命令写入并读回核对，确认后重启设备，最多等待 60 秒重新上线。重启期间关节失去力矩。交互提示中核对目标序列号与新旧地址，再确认执行。在脚本中运行时加 `--yes`。

数据端口写入需要固件 v2.10.0 及以上。固件 v2.13.0 及以上接受 7400–65535，不含 `50000`。更早固件的范围见[数据端口](https://docs.wuji.tech/docs/zh/wuji-sdk/latest/api/wuji-hand-2.md#data-port)。

> [!WARNING]
>
> 新配置重启后才用于网络连接。命令返回 0 也可能表示用户取消，或仅保存配置。核对命令输出中的结果，再确认设备地址。跨网段修改前先按[命令参考](https://docs.wuji.tech/docs/zh/wuji-cli/latest/cmd/device.md#device-set-ip)配置主机网络，不直接强制写入。

只保存配置、暂不重启时使用 `--no-reboot`，随后按[正常下电和上电步骤](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/power.md)重启设备：

```bash theme={null}
wuji device set-ip 192.168.1.201 --sn <SN> --no-reboot
```

## 重启并重新连接

1. 确认电脑网卡与新地址处于同一网段，且电脑与设备地址不同
2. 运行以下命令，按序列号重新发现目标设备并核对新的网络配置
3. 确认设备在新地址上线，且读回的 IP 与数据端口符合预期后，再恢复控制程序

```bash theme={null}
wuji device list --sn <SN>
wuji get ip_address --sn <SN>
wuji get data_port --sn <SN>
```

若修改失败或结果未知，先重新发现设备，不连续重复写入。无法连接时，核对电源、链路、主机网段、防火墙和地址冲突，见[排查故障](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/recover.md)。保留修改前后的参数和命令输出供技术支持定位。

在程序中读写网络配置，见[修改网络配置](https://docs.wuji.tech/docs/zh/wuji-hand2/v2.3/sdk-practice/network-config.md)。


This documentation is built and hosted on [Mintlify](https://mintlify.com), a developer documentation platform.