"""Assemble an offline Windows laptop kit; never connects to hardware."""
from __future__ import annotations
import argparse
import hashlib
import importlib.metadata as metadata
import json
import os
from pathlib import Path
import shutil
import sys
import zipfile
from packaging.requirements import Requirement

ROOT = Path(__file__).resolve().parents[1]
SKIP = {'.git', '__pycache__', '.pytest_cache'}


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def copy_tree(src, dst, skip=()):
    src, dst = Path(src), Path(dst)
    for folder, dirs, files in os.walk(src):
        dirs[:] = sorted(d for d in dirs if d not in SKIP and d not in skip)
        target = dst / Path(folder).relative_to(src)
        target.mkdir(parents=True, exist_ok=True)
        for name in sorted(files):
            if name.endswith(('.pyc', '.pyo')):
                continue
            shutil.copy2(Path(folder) / name, target / name)


def copy_file(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def write(path, content, encoding='utf-8'):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content.replace('\r\n', '\n'), encoding=encoding,
                    newline='\r\n' if path.suffix == '.cmd' else '\n')


def portable_python(dest):
    base = Path(sys.base_prefix)
    copy_tree(base, dest, skip=('site-packages', 'Scripts'))
    package_root = dest / 'Lib/site-packages'
    pending = ['PySide6-Essentials', 'pyserial', 'pyinstaller', 'PyYAML', 'pip']
    seen = {}
    while pending:
        dist = metadata.distribution(pending.pop())
        name = dist.metadata['Name']
        key = name.lower().replace('_', '-')
        if key in seen:
            continue
        seen[key] = {'name': name, 'version': dist.version}
        for raw in dist.requires or []:
            req = Requirement(raw)
            if req.marker is None or req.marker.evaluate({'extra': ''}):
                pending.append(req.name)
        for relative in dist.files or []:
            relative = Path(str(relative))
            if relative.is_absolute() or '..' in relative.parts or '__pycache__' in relative.parts:
                continue
            source = Path(dist.locate_file(relative))
            if source.is_file() and source.suffix != '.pyc':
                copy_file(source, package_root / relative)
    return list(seen.values())


def assemble(dest, sdk):
    dest.mkdir(parents=True, exist_ok=False)
    print('Copying portable Python and selected development dependencies', flush=True)
    python_packages = portable_python(dest / 'runtime/python')
    print('Copying offline HPM SDK and toolchain (excluding SDK docs and samples)', flush=True)
    copy_tree(sdk / 'hpm_sdk', dest / 'sdk_env/hpm_sdk', skip=('docs', 'samples'))
    toolchain = 'rv32imac_zicsr_zifencei_multilib_b_ext-win'
    copy_tree(sdk / 'toolchains' / toolchain, dest / 'sdk_env/toolchains' / toolchain)
    for tool in ('cmake', 'ninja', 'python3', 'openocd'):
        copy_tree(sdk / 'tools' / tool, dest / 'sdk_env/tools' / tool)
    for name in ('README.md', 'README_zh.md', 'CHANGELOG.md'):
        if (sdk / name).exists():
            copy_file(sdk / name, dest / 'sdk_env' / name)
    write(dest / 'runtime/python/packages.json', json.dumps(python_packages, indent=2))
    print('Copying current source, frozen host, released firmware and evidence', flush=True)
    copy_tree(ROOT / 'firmware_0x2b', dest / 'firmware_0x2b', skip=('build', 'captures', 'releases'))
    release = '20261215_ds1_soft_limits'
    copy_tree(ROOT / 'firmware_0x2b/releases' / release, dest / 'firmware_0x2b/releases' / release)
    # Keep the CLI flash.py default usable without rebuilding or carrying CMake caches.
    for name in ('demo.bin', 'demo.elf'):
        copy_file(ROOT / 'firmware_0x2b/releases' / release / name,
                  dest / 'firmware_0x2b/build/firmware/output' / name)
    for case in ('flash_soft_limits_only_20261215_01', 'soft_limits_default_streams_20261215_01',
                 'soft_limits_only_hardware_20261215_02', 'soft_limits_ui_smoke_20261215_01'):
        folder = ROOT / 'firmware_0x2b/captures' / case
        for name in ('summary.json', 'acceptance.json', 'report.json'):
            if (folder / name).exists():
                copy_file(folder / name, dest / 'firmware_0x2b/captures' / case / name)
    copy_tree(ROOT / 'win_host', dest / 'win_host', skip=('build', 'dist', 'validation'))
    copy_tree(ROOT / 'win_host/dist/GripperStudio', dest / 'win_host/dist/GripperStudio')
    copy_file(ROOT / 'tools/jlink_common.py', dest / 'tools/jlink_common.py')
    copy_file(ROOT / 'config/jlink.cfg', dest / 'config/jlink.cfg')
    for src in (ROOT / 'docs').glob('*.md'):
        copy_file(src, dest / 'docs' / src.name)
    for src in ROOT.glob('*.pdf'):
        copy_file(src, dest / 'docs/hardware' / src.name)
    protocol = Path('C:/Users/jiangwl/Documents/ChatGPT/夹爪/output/md/二指夹爪_CANFD通信协议_V0.1_测试版.md')
    if protocol.exists():
        copy_file(protocol, dest / 'docs/protocol' / protocol.name)
    for path in ('protocol_tests/protocol_tests.exe', 'motor_unit/motor_unit.exe',
                 'sensor_tests/sensor_tests.exe', 'sensor_tests/tactile_scan_tests.exe',
                 'sensor_tests/imu_startup_tests.exe', 'nv_unit/nv_unit.exe'):
        copy_file(ROOT / 'firmware_0x2b/build' / path, dest / 'validation/native_tests' / Path(path).name)
    launch = '@echo off\r\nsetlocal\r\nstart "" "%~dp0win_host\\dist\\GripperStudio\\GripperStudio.exe" %*\r\n'
    write(dest / 'start_host.cmd', launch)
    write(dest / '启动上位机.cmd', launch)
    write(dest / 'open_dev_shell.cmd', '''@echo off
set "KIT_ROOT=%~dp0"
set "HPM_SDK_ROOT=%~dp0sdk_env"
set "PYTHONHOME="
set "PYTHONPATH="
set "PYTHONNOUSERSITE=1"
set "PYTHONUTF8=1"
set "PATH=%~dp0runtime\\python;%PATH%"
cd /d "%~dp0"
echo Portable Python and HPM SDK are ready. No hardware has been accessed.
cmd /k
''')
    for command, body in {
        'build_firmware': '& "$root\\firmware_0x2b\\scripts\\build.ps1" -SdkRoot "$root\\sdk_env"',
        'rebuild_host': '& "$root\\win_host\\scripts\\build.ps1" -Python "$root\\runtime\\python\\python.exe" -SdkRoot "$root\\sdk_env"',
    }.items():
        write(dest / 'scripts' / (command + '.ps1'), '''$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$env:HPM_SDK_ROOT = Join-Path $root 'sdk_env'
$env:PYTHONHOME = ''
$env:PYTHONPATH = ''
$env:PYTHONNOUSERSITE = '1'
$env:PYTHONUTF8 = '1'
''' + body + '\n')
        write(dest / (command + '.cmd'), '@echo off\r\nsetlocal\r\npowershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\\' + command + '.ps1"\r\nset "RESULT=%ERRORLEVEL%"\r\npause\r\nexit /b %RESULT%\r\n')
    write(dest / 'scripts/run_offline_tests.ps1', '''$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$env:PYTHONHOME = ''
$env:PYTHONPATH = ''
$env:PYTHONNOUSERSITE = '1'
$env:PYTHONUTF8 = '1'
$env:QT_QPA_PLATFORM = 'offscreen'
$python = Join-Path $root 'runtime\\python\\python.exe'
foreach ($exe in (Get-ChildItem -LiteralPath "$root\\validation\\native_tests" -Filter '*.exe')) {
    & $exe.FullName
    if ($LASTEXITCODE) { throw "Prebuilt native regression failed: $($exe.Name)" }
}
foreach ($suite in @('test_host_2b.py', 'test_acceptance_0x2b.py')) {
    & $python -m unittest discover -s "$root\\firmware_0x2b\\tests" -p $suite -v
    if ($LASTEXITCODE) { throw "Python regression failed: $suite" }
}
& $python -m unittest discover -s "$root\\win_host\\tests" -v
if ($LASTEXITCODE) { throw 'Host tests failed' }
Write-Output 'Offline regression passed. Prebuilt C tests do not recompile modified C source.'
''')
    write(dest / 'run_offline_tests.cmd', '@echo off\r\nsetlocal\r\npowershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\\run_offline_tests.ps1"\r\nset "RESULT=%ERRORLEVEL%"\r\npause\r\nexit /b %RESULT%\r\n')
    write(dest / 'README_先看这里.md', '''# 夹爪笔记本迁移包 · 2026-12-15

适用：Windows 10/11 x64。完整解压到较短的英文目录，例如 `C:\\jiazhua`；不要在压缩包内运行。上位机、Python及HPM编译环境均已附带。

| 要做什么 | 入口 |
|---|---|
| 运行上位机 | 双击 `启动上位机.cmd` 或 `start_host.cmd` |
| 修改并编译HPM固件 | 编辑 `firmware_0x2b`，双击 `build_firmware.cmd` |
| 修改并重新打包上位机 | 编辑 `win_host/gripper_studio`，双击 `rebuild_host.cmd` |
| 离线回归 | 双击 `run_offline_tests.cmd`；不会访问硬件 |
| Python命令行工具 | 双击 `open_dev_shell.cmd` |

## 首次连接

1. 插入USB-CAN，选择笔记本实际出现的COM口；不一定仍是COM6。节点号默认1。
2. 连接后应看到心跳10Hz，IMU/六维力/电机200Hz，两指触觉各83.3Hz。
3. 上位机启动、连接均不自动发送运动目标；STOP之后需“清故障/恢复控制”再主动发目标。

## 烧录

在上位机“设备维护”中使用J-Link烧录，选择：

`firmware_0x2b/releases/20261215_ds1_soft_limits/boot.bin`

该文件与当前板Flash回读一致，122696字节。也支持同目录 `demo.bin`/`demo.elf`。编译新固件后选 `firmware_0x2b/build/firmware/output/demo.elf`；发布目录保留原始验证版本。

保持HPM供电和J-Link连接，先结束CAN控制会话；按烧录界面提示操作。正常Flash启动使用BOOT `00`，切换后重新上电。多个J-Link时填写目标序列号。笔记本若未识别USB-CAN/J-Link，请按 `drivers/README.md` 安装对应驱动；本包不自动修改系统驱动。

## 当前固件

- SCLK `DS=1`，保留双路触觉修复。
- 已移除固定 `−100°～140°` 目标限制。
- 软限位范围 `0x0020`、开关 `0x0021` 可配置并保存；默认开关关闭，旧角度仅作可编辑默认范围。
- MIT仍有原生编码范围；CAPS的极大有限数值不是机械行程。
- 电机内部 `0x0108=0 A` 是已连接电机的Flash参数，不包含在HPM固件中；换一台电机需单独设置。

## 源码与环境

`win_host/` 为上位机源码及完整EXE目录，`firmware_0x2b/` 为当前固件源码、镜像与验证摘要；`sdk_env/` 包含SDK、RISC-V工具链、CMake/Ninja/OpenOCD；`runtime/python/` 为独立Python及开发依赖。SDK示例与大体积文档未打包，不影响本项目编译。

运行固件命令行工具前打开 `open_dev_shell.cmd`，例如：

```powershell
python firmware_0x2b/tools/acceptance.py --phase capture --port COM7 --seconds 10 --out firmware_0x2b/captures/laptop_first
```

输出目录必须尚不存在。使用笔记本实际COM口；同一串口同时只能由一个程序占用。

离线回归包含6个已编译C测试程序及128项Python测试。C测试EXE验证本次发布版本；修改C源码后要重新编译原生单元测试，需自行提供LCC并传入 `firmware_0x2b/scripts/test.ps1 -LccRoot ... -Python ...`。HPM固件交叉编译不依赖LCC/Matlab。

历史文档与日志中的原电脑路径、UID、COM6仅为记录；运行入口使用包内相对路径。配置/NV保存在实际HPM板中；本包不迁移旧板NV或自动改写电机参数。

本包离线迁移验证见 `validation/package_validation.json`，原板验证摘要见固件发布说明。逐文件完整性见 `MANIFEST_SHA256.json`。不含Git、临时实验固件、原venv或大体积历史CAN原始日志。
''')
    print('Assembly complete: ' + str(dest), flush=True)


def archive(dest):
    entries = []
    files = sorted(p for p in dest.rglob('*') if p.is_file()
                   and p.name != 'MANIFEST_SHA256.json' and '__pycache__' not in p.parts
                   and p.suffix not in ('.pyc', '.pyo'))
    for p in files:
        entries.append({'path': p.relative_to(dest).as_posix(), 'size': p.stat().st_size,
                        'sha256': digest(p)})
    write(dest / 'MANIFEST_SHA256.json', json.dumps({'files': entries}, indent=2))
    target = dest.with_suffix('.zip')
    if target.exists():
        raise FileExistsError(target)
    print(f'Compressing {len(files) + 1} files', flush=True)
    with zipfile.ZipFile(target, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as z:
        for p in files + [dest / 'MANIFEST_SHA256.json']:
            z.write(p, dest.name + '/' + p.relative_to(dest).as_posix())
    with zipfile.ZipFile(target) as z:
        bad = z.testzip()
        if bad:
            raise RuntimeError('ZIP CRC failed: ' + bad)
    result = {'path': str(target), 'bytes': target.stat().st_size,
              'sha256': digest(target),
              'files': len(files) + 1, 'uncompressed_bytes': sum(x['size'] for x in entries), 'zip_crc': 'PASS'}
    write(target.with_suffix('.zip.sha256.txt'), result['sha256'] + '  ' + target.name + '\n')
    write(target.with_suffix('.package.json'), json.dumps(result, indent=2))
    print(json.dumps(result, indent=2), flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('phase', choices=('assemble', 'archive'))
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--sdk', type=Path, default=Path('D:/project/robot_feet/sdk_env_v1.12.1'))
    args = p.parse_args()
    if args.phase == 'assemble':
        assemble(args.out.resolve(), args.sdk.resolve())
    else:
        archive(args.out.resolve())
