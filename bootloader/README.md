# 夹爪Bootloader初步框架

状态：**详细设计＋可离线验证的核心；不是可烧录的Boot固件。**

- [完整设计：地址、功能、CAN报文、App接口、验收](../docs/bootloader_design_0x2b.md)
- [分区常量](include/bl_layout.h)、[核心接口](include/bl_core.h)、[启动流程骨架](src/boot_main.c)
- [CAN升级协议草案](include/bl_update_protocol.h)、[HPM适配清单](ports/hpm6264/port_todo.md)
- [链接布局示例](linker/boot_axi.ld.example)、[最终跳转示例](ports/hpm6264/jump.S.example)

已实现：CRC32、镜像头解析及整包校验、双状态记录读写/选择、A/B启动决策、试运行确认、备用槽范围检查、离线升级包制作。

待实现：HPM BSP、完整链接/ROM打包、CAN升级收发、App确认与进入Boot、上位机页面、J-Link首次安装工具。

当前`firmware_0x2b/`、`win_host/`未接入本框架；默认CMake仅构建核心库及主机测试。

在项目根目录执行：

```powershell
# 本机已有的LCC编译器；也可通过CMake使用其他C99主机编译器。
.\bootloader\scripts\test_core.ps1
.\.venv\Scripts\python.exe -m unittest discover -s bootloader\tests -p 'test_*.py' -v

# 离线打包示例；当前App尚无Boot确认接口，此文件仅用于验证格式。
.\.venv\Scripts\python.exe bootloader\tools\image_tool.py pack `
  --input firmware_0x2b\releases\20261215_ds1_soft_limits\demo.bin `
  --version 0x00010001 --out bootloader\build\format_test.jzu
.\.venv\Scripts\python.exe bootloader\tools\image_tool.py inspect bootloader\build\format_test.jzu
```

`*.jzu = 64字节自定义镜像头 + 原始App`。它不是ROM启动镜像，不能用旧烧录工具写到`0x80000000`。

`image_tool.py slot`可生成“4 KiB槽头区＋App”离线布局文件；不包含Boot和启动状态，不可单独作为首次安装包。
