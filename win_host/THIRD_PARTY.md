# 第三方组件

本程序使用以下组件。版本与许可取自本机安装包 `dist-info/METADATA`；文本副本位于 [assets/licenses](assets/licenses)，随 `onedir` 发布包放在 `_internal/assets/licenses`。

| 组件 | 版本 | 用途与许可 |
|---|---|---|
| Python | 3.12.14 | 运行时；Python Software Foundation 许可及所附历史许可，见 `Python-LICENSE.txt` |
| PySide6 Essentials / Qt | 6.12.1 | Qt Core / GUI / Widgets；安装包声明 `LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only`，本程序使用 LGPL v3 选项 |
| shiboken6 | 6.12.1 | Qt Python 绑定运行时；同上 |
| pySerial | 3.5 | 串口通信；BSD-3-Clause，Copyright © 2001–2020 Chris Liechti |
| PyInstaller | 6.22.3 | 打包与引导程序；GPL v2 或更新版本，附 Bootloader Exception；运行时 hooks 使用 Apache 2.0 |
| PyInstaller Hooks Contrib | 2026.11 | 打包 hooks；一般文件 GPL v2 或更新版本，运行时 hooks 为 Apache 2.0 |

Qt / PySide6 / shiboken6 来自 Qt for Python 项目，Copyright © The Qt Company Ltd. 及各贡献者。使用未修改的共享库；发布文件夹中的 Qt/PySide 动态库可由兼容版本替换，不限制为调试这些库的修改而进行的逆向工程。完整条款以附带许可文本为准。

PySide6 / shiboken6 的已安装 wheel 只附商业许可说明文件；上表依据其 `License-Expression`，开源许可全文从相同版本上游补齐。pySerial wheel 未附完整许可文本，已从 `v3.5` 补齐。`sources.json` 记录文本来源和 SHA-256；`metadata.json`、`*-METADATA.txt` 与 `*.spdx.json` 保留安装包声明、版权及组件清单。

上游源码与许可：[Qt for Python 6.12.1](https://github.com/pyside/pyside-setup/tree/6.12.1)、[Qt 6.12.1](https://code.qt.io/cgit/qt/qtbase.git/?h=6.12.1)、[pySerial 3.5](https://github.com/pyserial/pyserial/tree/v3.5)、[Python](https://www.python.org/)、[PyInstaller](https://github.com/pyinstaller/pyinstaller)、[Community Hooks](https://github.com/pyinstaller/pyinstaller-hooks-contrib)。

## HPM 固件烧录资源

| 组件 | 版本与来源 | 用途与许可 |
|---|---|---|
| HPMicro OpenOCD | `0.12.0+dev-00003-g02cebd827`，构建日期 `2026-05-25`；[匹配提交的官方源码](https://github.com/hpmicro/riscv-openocd/tree/02cebd827) | 通过 J-Link 访问 HPM 芯片并烧录 Flash；GNU GPL v2 或更新版本，个别驱动保留各自许可 |
| HPM SDK OpenOCD 配置 | SDK 环境 `v1.12.1`；[官方 SDK](https://github.com/hpmicro/hpm_sdk)、[SDK 环境](https://github.com/hpmicro/sdk_env) | HPM 目标、板级配置；BSD-3-Clause，文件中的独立许可声明仍适用 |

未修改的 OpenOCD 可执行文件及 Tcl 配置位于 `assets/flashing/openocd`，HPM 配置位于 `assets/flashing/hpm_boards`。许可副本位于 `assets/flashing/licenses`；`manifest.json` 记录本地来源、版本、大小和每个文件的 SHA-256。打包后均位于 `_internal/assets/flashing`；运行时无需安装 HPM SDK。
