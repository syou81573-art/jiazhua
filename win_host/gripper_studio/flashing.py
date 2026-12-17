"""HPM6264 ROM-to-ILM firmware installation through the bundled OpenOCD.

No Qt or hardware Python package is needed. Detection does not halt/reset the
CPU or load a flash algorithm. Programming deliberately halts the CPU, retains
backups, and never resets after a failed step. BOOT readings are live pin levels,
not a claim that ROM or the newly written application has booted successfully.
"""
from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import uuid


FLASH_BASE = 0x80000000
FLASH_SIZE = 0x400000
NV_ADDRESS = 0x803FE000
NV_SIZE = 8192
ILM_SIZE = 128 * 1024
PAYLOAD_OFFSET = 0x3000
SECTOR_SIZE = 4096
SDK_FALLBACK = Path("D:/project/robot_feet/sdk_env_v1.12.1")


class FlashError(RuntimeError):
    """Operation failed; the operation directory contains the exact evidence."""


@dataclass(frozen=True)
class FirmwareImage:
    path: Path
    format: str
    payload: bytes
    flash_image: bytes
    sha256: str  # SHA256 of flash_image, not the original ELF/debug file.


@dataclass(frozen=True)
class Toolchain:
    openocd: Path
    scripts: Path
    boards: Path


def _require(condition, message):
    if not condition:
        raise ValueError(message)


def _pack_payload(payload):
    _require(isinstance(payload, bytes) and 0 < len(payload) <= ILM_SIZE,
             "ILM 载荷必须为 1..131072 字节")
    image = bytearray(b"\xff" * (PAYLOAD_OFFSET + len(payload)))
    struct.pack_into("<III", image, 0x400, 0xFCF90002, 1, 0x1000)
    struct.pack_into("<BBHIHBBHH", image, 0x1000, 0xBF, 0x10, 144, 0, 0, 0, 1, 0, 0)
    image[0x1010:0x1090] = bytes(128)
    struct.pack_into("<8I", image, 0x1010, 0x2000, len(payload), 0, 0, 0, 0, 0, 0)
    image[PAYLOAD_OFFSET:] = payload
    return bytes(image)


def _looks_like_container(data):
    option = struct.unpack_from("<I", data, 0x400)[0] if len(data) >= 0x404 else 0
    return (option & 0xFFFF0000 == 0xFCF90000 or
            data[0x1000:0x1004] == b"\xbf\x10\x90\x00" or
            len(data) >= PAYLOAD_OFFSET and data[:0x400] == b"\xff" * 0x400)


def _container_payload(data):
    _require(len(data) >= PAYLOAD_OFFSET + 1, "启动容器被截断或没有载荷")
    size = struct.unpack_from("<I", data, 0x1014)[0]
    _require(0 < size <= ILM_SIZE, "启动容器载荷长度越界")
    _require(len(data) == PAYLOAD_OFFSET + size, "启动容器实际长度与声明不符")
    payload = data[PAYLOAD_OFFSET:]
    _require(_pack_payload(payload) == data,
             "启动容器损坏或布局不受支持；需要本项目 HPM6264 ROM→ILM、入口 0 的容器")
    return payload


def _elf_payload(data):
    _require(len(data) >= 52 and data[:7] == b"\x7fELF\x01\x01\x01",
             "需要 ELF32、小端、版本 1 的 ELF 文件")
    (kind, machine, version, entry, phoff, shoff, _flags, ehsize, phsize, phnum,
     shsize, shnum, shstr) = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
    _require(kind == 2 and machine == 243 and version == 1 and entry == 0,
             "需要 RISC-V EXEC 固件且入口地址为 0；不支持 XIP/动态 ELF")
    _require(ehsize == 52 and phsize == 32 and 0 < phnum <= 128,
             "ELF 头或程序头格式无效")
    _require(phoff >= 52 and phoff + phnum * phsize <= len(data), "ELF 程序头越界")
    if shnum:
        _require(shsize == 40 and shoff >= 52 and shoff + shnum*shsize <= len(data)
                 and shstr < shnum, "ELF 节表越界或损坏")
    else:
        _require(shoff == 0 and shstr == 0, "不支持扩展 ELF 节表编号")
    segments = []
    entry_present = False
    for index in range(phnum):
        typ, offset, vaddr, paddr, filesz, memsz, flags, align = struct.unpack_from(
            "<8I", data, phoff + index*32)
        _require(typ not in (2, 3), "不支持动态链接器或解释器 ELF")
        if typ != 1:
            continue
        _require(filesz <= memsz and offset <= len(data) and offset+filesz <= len(data),
                 "ELF PT_LOAD 文件范围损坏")
        _require(vaddr + memsz <= 0x100000000, "ELF 运行地址溢出")
        _require(align in (0, 1) or align & (align-1) == 0, "ELF 对齐不是 2 的幂")
        if align > 1:
            _require((vaddr-offset) % align == 0, "ELF PT_LOAD 对齐不一致")
        if not filesz:
            # DLM/AXI .bss has no ROM bytes; application startup initializes it.
            continue
        _require(paddr < ILM_SIZE and paddr + filesz <= ILM_SIZE,
                 "ELF PT_LOAD 物理载荷必须全部落在 128 KiB ILM 内")
        for start, end, _ in segments:
            _require(paddr+filesz <= start or paddr >= end, "ELF PT_LOAD 物理载荷重叠")
        segments.append((paddr, paddr+filesz, data[offset:offset+filesz]))
        if paddr == 0 and vaddr == 0 and flags & 1:
            entry_present = True
    _require(entry_present and segments, "ELF 在入口 0 缺少可执行 PT_LOAD 载荷")
    payload = bytearray(max(end for _, end, _ in segments))
    for start, end, block in segments:
        payload[start:end] = block
    return bytes(payload)


def inspect_firmware(path) -> FirmwareImage:
    """Inspect locally; no probe access. Raw BIN cannot authenticate board type."""
    path = Path(path).expanduser().resolve(strict=True)
    _require(path.is_file(), "请选择固件文件")
    suffix = path.suffix.lower()
    _require(suffix in (".bin", ".elf"), "仅支持 .bin 和 .elf 固件")
    limit = 64 * 1024 * 1024 if suffix == ".elf" else ILM_SIZE + PAYLOAD_OFFSET
    _require(0 < path.stat().st_size <= limit, "固件为空或超过支持的文件大小")
    data = path.read_bytes()
    if suffix == ".elf":
        payload, fmt = _elf_payload(data), "elf32-riscv"
    elif _looks_like_container(data):
        payload, fmt = _container_payload(data), "boot-bin"
    else:
        _require(not data.startswith(b"\x7fELF"), "ELF 文件请使用 .elf 扩展名")
        _require(0 < len(data) <= ILM_SIZE, "原始 BIN 必须落在 128 KiB ILM 内")
        _require(data[:2] not in (b"\xff\xff", b"\x00\x00"),
                 "原始 ILM 入口为空白或无效；若是启动容器，请检查完整性")
        payload, fmt = data, "raw-bin"
    image = _pack_payload(payload)
    return FirmwareImage(path, fmt, payload, image, hashlib.sha256(image).hexdigest())


def _valid_tools(tools):
    return (tools.openocd.is_file() and (tools.scripts / "interface/jlink.cfg").is_file()
            and (tools.boards / "soc/hpm6280-single-core.cfg").is_file())


def resolve_toolchain() -> Toolchain:
    candidates = []
    roots = [Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parents[1])),
             Path(__file__).resolve().parents[1]]
    for root in roots:
        assets = root / "assets/flashing"
        candidates.append(Toolchain(assets / "openocd/openocd.exe", assets / "openocd/tcl",
                                    assets / "hpm_boards"))
    if all(os.environ.get(key) for key in ("GRIPPER_OPENOCD", "GRIPPER_OPENOCD_SCRIPTS", "GRIPPER_HPM_BOARDS")):
        candidates.append(Toolchain(*(Path(os.environ[key]) for key in
                                      ("GRIPPER_OPENOCD", "GRIPPER_OPENOCD_SCRIPTS", "GRIPPER_HPM_BOARDS"))))
    sdk_roots = []
    for key in ("GRIPPER_SDK_ROOT", "HPM_SDK_ENV", "HPM_SDK_BASE"):
        if os.environ.get(key):
            root = Path(os.environ[key])
            sdk_roots.append(root.parent if root.name.lower() == "hpm_sdk" else root)
    sdk_roots.append(SDK_FALLBACK)
    candidates.extend(Toolchain(root / "tools/openocd/openocd.exe", root / "tools/openocd/tcl",
                                root / "hpm_sdk/boards/openocd") for root in sdk_roots)
    for tools in candidates:
        if _valid_tools(tools):
            return Toolchain(*(path.resolve() for path in (tools.openocd, tools.scripts, tools.boards)))
    raise FlashError("未找到 HPM OpenOCD：请保留 assets/flashing 资源，或设置 GRIPPER_SDK_ROOT。")


def _hidden_process(argv, *, cwd=None, timeout=120):
    """No shell, no window; always kill/reap a timed-out OpenOCD process."""
    options = dict(cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                   shell=False)
    if os.name == "nt":
        options["creationflags"] = subprocess.CREATE_NO_WINDOW
    process = subprocess.Popen([str(arg) for arg in argv], **options)
    try:
        output, _ = process.communicate(timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        process.kill()
        output, _ = process.communicate()
        exc.output = output
        raise
    try:
        text = output.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = output.decode("mbcs" if os.name == "nt" else "utf-8", errors="replace")
    return process.returncode, text


def enumerate_jlinks():
    """Read Windows PnP inventory, counting USB parents rather than interfaces."""
    if os.name != "nt":
        raise FlashError("自动枚举 J-Link 需要 Windows；可显式指定探针序列号。")
    script = r"""$ErrorActionPreference='Stop'
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding
$devices = @(Get-PnpDevice -PresentOnly | Where-Object {
  $_.InstanceId -match '^USB\\VID_1366&PID_[0-9A-F]{4}\\'
} | Select-Object InstanceId,FriendlyName)
ConvertTo-Json -InputObject $devices -Compress
"""
    executable = Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32/WindowsPowerShell/v1.0/powershell.exe"
    code, output = _hidden_process([executable, "-NoProfile", "-NonInteractive", "-Command", script], timeout=20)
    if code:
        raise FlashError("无法读取 Windows J-Link 清单：" + output[-1000:])
    try:
        devices = json.loads(output.strip() or "[]")
    except json.JSONDecodeError as exc:
        raise FlashError("Windows 探针清单不是有效 JSON") from exc
    if isinstance(devices, dict):
        devices = [devices]
    result = []
    seen = set()
    for item in devices:
        instance = str(item.get("InstanceId", ""))
        if instance.upper() in seen:
            continue
        seen.add(instance.upper())
        tail = instance.rsplit("\\", 1)[-1]
        serial = str(int(tail)) if tail.isascii() and tail.isdigit() and int(tail) else None
        result.append(dict(instance_id=instance, serial=serial, name=item.get("FriendlyName") or "SEGGER USB"))
    return result


def _digest(data):
    return dict(size=len(data), sha256=hashlib.sha256(data).hexdigest())


class FlashEngine:
    def __init__(self, toolchain, output_dir, on_progress=None, on_log=None, *, serial=None):
        self.tools = toolchain
        self.output_dir = Path(output_dir).expanduser().resolve()
        self.on_progress = on_progress or (lambda percent, message: None)
        self.on_log = on_log or (lambda text: None)
        text = str(serial).strip() if serial is not None else ""
        if text:
            _require(text.isascii() and text.isdigit() and 0 < int(text) <= 0xFFFFFFFF,
                     "J-Link 序列号必须为有效的十进制数字")
        self.serial = str(int(text)) if text else None
        self._selected_serial = self.serial
        self._expected_uid = None
        self._folder = None

    def _begin(self, operation):
        if not _valid_tools(self.tools):
            raise FlashError("OpenOCD 或 HPM 配置资源不完整")
        self.output_dir.mkdir(parents=True, exist_ok=True)
        self._folder = self.output_dir / (operation + "_" + datetime.now().strftime("%Y%m%d_%H%M%S_%f"))
        self._folder.mkdir()
        # All Tcl filenames are fixed ASCII, relative to a Unicode-safe Windows
        # process cwd. User filenames/paths never become Tcl source text.
        shutil.copytree(self.tools.scripts, self._folder / "tcl")
        shutil.copytree(self.tools.boards, self._folder / "hpm_boards")
        self._selected_serial = self.serial
        self._expected_uid = None
        try:
            probes = enumerate_jlinks()
        except Exception:
            if not self.serial:
                raise
            probes = []
            self.on_log("自动枚举不可用；使用明确指定的 J-Link 序列号 " + self.serial)
        if not self.serial:
            if not probes:
                raise FlashError("未找到在线 J-Link，请检查 USB 连接和驱动")
            if len(probes) != 1:
                choices = ", ".join(probe.get("serial") or probe["instance_id"] for probe in probes)
                raise FlashError("检测到多个 J-Link，请选择序列号：" + choices)
            self._selected_serial = probes[0].get("serial")
        (self._folder / "probes.json").write_text(json.dumps(probes, ensure_ascii=False, indent=2), encoding="utf-8")
        return self._folder

    def _configuration(self, commands, *, flash=False, expected_uid=None, marker):
        serial = f"jlink serial {self._selected_serial}\n" if self._selected_serial else ""
        bank = "flash bank xpi0 hpm_xpi 0x80000000 0x400000 1 1 hpm6264.cpu0 0xF3040000 0x1 0x1000\n" if flash else ""
        uid_guard = ""
        if expected_uid is not None:
            expected = " ".join(str(int(value)) for value in expected_uid)
            uid_guard = f"""gs_step same_target {{
 set actual [read_memory 0xF40C8020 32 4]
 set expected {{{expected}}}
 if {{[llength $actual] != 4}} {{error "UID read incomplete"}}
 for {{set i 0}} {{$i < 4}} {{incr i}} {{
  if {{[lindex $actual $i] != [lindex $expected $i]}} {{error "Target UID changed; operation aborted"}}
 }}
}}
"""
        flash_setup = """gs_step halt {halt 5000}
gs_step irq_disable {reg mstatus 0; reg mie 0}
gs_step watchdog_disable {mww 0xF0090018 0x5AA5; mww 0xF0090010 0}
gs_step flash_probe {flash probe 0}
""" if flash else ""
        return f"""# Generated internally. User-controlled paths are never embedded here.
proc gs_step {{name body}} {{
 echo "GS_STEP=$name"
 if {{[catch {{uplevel 1 $body}} detail]}} {{error "${{name}}: $detail"}}
}}
proc gs_read {{tag address count}} {{
 set values [read_memory $address 32 $count]
 if {{[llength $values] != $count}} {{error "incomplete memory read"}}
 echo "GS_VALUE_$tag=$values"
}}
if {{[catch {{
 gs_step configuration {{
  source [find interface/jlink.cfg]
  {serial}transport select jtag
  bindto 127.0.0.1
  adapter speed 1000
  reset_config none
  set CHIPNAME hpm6264
  source [find soc/hpm6280-single-core.cfg]
  gdb port disabled
  tcl port disabled
  telnet port disabled
  proc jtag_init {{}} {{jtag arp_init-reset}}
  {bank}
 }}
 gs_step initialize {{init}}
 gs_step memory_access {{riscv set_mem_access sysbus; riscv virt2phys_mode off}}
 {uid_guard}{flash_setup}{commands}
}} failure]}} {{
 echo "GS_FAILURE=$failure"
 shutdown error
}} else {{
 echo "{marker}"
 shutdown
}}
"""

    def _run_stage(self, name, commands, *, flash=False, expected_uid=None, timeout=180):
        marker = "GS_DONE_" + uuid.uuid4().hex
        script = self._configuration(commands, flash=flash, expected_uid=expected_uid, marker=marker)
        path = self._folder / (name + ".cfg")
        path.write_text(script, encoding="utf-8")
        self.on_log("OpenOCD: " + name)
        try:
            code, log = _hidden_process([self.tools.openocd, "-s", "tcl", "-s", "hpm_boards",
                                         "-f", path.name], cwd=self._folder, timeout=timeout)
        except subprocess.TimeoutExpired as exc:
            log = (exc.output or b"").decode("utf-8", errors="replace")
            (self._folder / (name + ".log")).write_text(log, encoding="utf-8")
            raise FlashError(f"OpenOCD {name} 超时，进程已终止；未继续后续步骤。") from exc
        (self._folder / (name + ".log")).write_text(log, encoding="utf-8")
        self.on_log(log.rstrip())
        if code or marker not in log or "GS_FAILURE=" in log or re.search(r"(?mi)^\s*(?:Error|Fatal)\s*:", log):
            raise FlashError(f"OpenOCD {name} 失败，未继续后续步骤。\n" + log[-3000:])
        return log

    @staticmethod
    def _values(log, tag, count):
        match = re.search(r"(?m)^GS_VALUE_" + re.escape(tag) + r"=(.+)$", log)
        if not match:
            raise FlashError("OpenOCD 未返回 " + tag)
        try:
            values = [int(word, 0) for word in match[1].strip().split()]
        except ValueError as exc:
            raise FlashError("OpenOCD 返回无效数值 " + tag) from exc
        if len(values) != count or any(not 0 <= value <= 0xFFFFFFFF for value in values):
            raise FlashError("OpenOCD 返回数值范围/数量错误 " + tag)
        return values

    def _probe(self, name="probe", expected_uid=None):
        commands = """gs_step boot_inputs {gs_read BOOT_GPIO 0xF0000000 1}
gs_step boot_output_enable {gs_read BOOT_OE 0xF0000200 1}
gs_step boot_pin_mux {gs_read BOOT_IOC 0xF40400A0 4}
gs_step chip_uid {gs_read UID 0xF40C8020 4}
"""
        log = self._run_stage(name, commands, expected_uid=expected_uid, timeout=45)
        gpio = self._values(log, "BOOT_GPIO", 1)[0]
        oe = self._values(log, "BOOT_OE", 1)[0]
        ioc = self._values(log, "BOOT_IOC", 4)
        uid = self._values(log, "UID", 4)
        mode = (gpio >> 20) & 3
        pins_valid = not (oe & (3 << 20)) and (ioc[0] & 0x1F) == 0 and (ioc[2] & 0x1F) == 0
        names = {0: "Flash 启动引脚组合", 1: "非 Flash 启动引脚组合", 2: "非 Flash 启动引脚组合", 3: "未判定的启动引脚组合"}
        hint = (f"当前 BOOT1:0 引脚为 {mode:02b}；这是当前电平，不是 ROM 锁存值。" +
                ("建议确认 BOOT=00 后复位，再连接 CAN 验证心跳。" if mode else "请重连 CAN 验证心跳与应用运行。"))
        if not pins_valid:
            hint = "BOOT 引脚存在复用或输出使能，当前电平不能可靠代表启动拨码；请核对硬件后复位并验证 CAN 心跳。"
        return dict(target="HPM6264", probe_serial=self._selected_serial or "自动唯一探针",
                    boot_mode=mode, boot_mode_name=names[mode], boot_pins_valid=pins_valid,
                    boot_hint=hint, gpio_a_input=gpio, gpio_a_output_enable=oe, boot_ioc=ioc,
                    uid=uid, uid_hex="".join(f"{value:08X}" for value in uid),
                    read_only=True, log_dir=str(self._folder))

    def probe(self):
        self._begin("probe")
        self.on_progress(10, "只读检测 J-Link 与 HPM6264")
        result = self._probe()
        (self._folder / "summary.json").write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")
        self.on_progress(100, "检测完成；未停核、未复位、未写 Flash")
        return result

    def program(self, image: FirmwareImage, reset=True):
        _require(isinstance(image, FirmwareImage), "请先检查固件文件")
        _require(_pack_payload(image.payload) == image.flash_image and
                 hashlib.sha256(image.flash_image).hexdigest() == image.sha256,
                 "固件对象内容或摘要不一致")
        prefix_size = (len(image.flash_image) + SECTOR_SIZE-1) & ~(SECTOR_SIZE-1)
        _require(FLASH_BASE + prefix_size <= NV_ADDRESS, "固件范围触及 NV 配置区，拒绝烧录")
        self._begin("program")
        folder = self._folder
        summary = dict(success=False, write_started=False, programmed=False, verified=False, nv_unchanged=False,
                       reset_requested=bool(reset), reset_sent=False, startup_verified=False,
                       application_started=None, image_sha256=image.sha256,
                       source=str(image.path), source_format=image.format, log_dir=str(folder),
                       backup_prefix=str(folder / "before_prefix.bin"), backup_nv=str(folder / "before_nv.bin"),
                       readback=str(folder / "readback.bin"), target_may_be_halted=False)
        def save():
            (folder / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
        save()
        try:
            self.on_progress(5, "读取目标 UID 与 BOOT 引脚")
            before = self._probe("preflight")
            summary.update(before)
            summary["read_only"] = False
            self._expected_uid = before["uid"]
            (folder / "boot.bin").write_bytes(image.flash_image)
            self.on_progress(15, "备份受影响 Flash 扇区与全部 NV")
            summary["target_may_be_halted"] = True
            save()
            self._run_stage("backup", f"gs_step backup_prefix {{dump_image before_prefix.bin 0x80000000 {prefix_size}}}\n"
                            "gs_step backup_nv {dump_image before_nv.bin 0x803fe000 8192}\n",
                            flash=True, expected_uid=self._expected_uid)
            prefix, nv = (folder / "before_prefix.bin").read_bytes(), (folder / "before_nv.bin").read_bytes()
            if len(prefix) != prefix_size or len(nv) != NV_SIZE:
                raise FlashError("备份长度不完整，未写入固件；目标可能已停核")
            summary.update(prefix_before=_digest(prefix), nv_before=_digest(nv))
            save()
            self.on_progress(40, "写入固件并由 OpenOCD 校验")
            summary["write_started"] = True
            save()
            self._run_stage("program", "gs_step write {flash write_image erase boot.bin 0x80000000 bin}\n"
                            "gs_step verify {verify_image boot.bin 0x80000000 bin}\n"
                            f"gs_step readback {{dump_image readback.bin 0x80000000 {len(image.flash_image)}}}\n"
                            "gs_step nv_after {dump_image after_nv.bin 0x803fe000 8192}\n",
                            flash=True, expected_uid=self._expected_uid)
            summary["programmed"] = True
            self.on_progress(80, "逐字节比对固件回读与 NV")
            readback, after_nv = (folder / "readback.bin").read_bytes(), (folder / "after_nv.bin").read_bytes()
            summary.update(readback_digest=_digest(readback), nv_after=_digest(after_nv))
            if readback != image.flash_image:
                raise FlashError("固件回读不一致；未复位，目标保持停核，请查看备份")
            summary["verified"] = True
            if after_nv != nv:
                raise FlashError("NV 回读与备份不同；未复位，目标保持停核，请查看备份")
            summary["nv_unchanged"] = True
            save()
            if reset:
                self.on_progress(90, "校验通过，发送独立 PPOR 复位")
                # No flash bank/helper, halt, register restore, or cached context.
                self._run_stage("reset", "gs_step software_reset {mww 0xF40C001C 24000}\n"
                                "gs_step reset_delay {sleep 500}\n",
                                expected_uid=self._expected_uid, timeout=45)
                summary["reset_sent"] = True
                summary["target_may_be_halted"] = False
                save()
            self.on_progress(95, "只读复核 BOOT 引脚；应用启动需由 CAN 验证")
            after = self._probe("postflight", expected_uid=self._expected_uid)
            summary.update({key: value for key, value in after.items() if key != "read_only"})
            summary["success"] = True
            save()
            self.on_progress(100, "写入与回读校验完成；NV 保持不变")
            self.on_log(summary["boot_hint"])
            return summary
        except Exception as exc:
            summary["error"] = str(exc)
            save()
            suffix = f"\n记录与备份：{folder}"
            if summary["verified"] and summary["nv_unchanged"]:
                suffix = "\n固件和 NV 校验已通过，后续复位/状态读取未完成；应用运行未验证。" + suffix
            else:
                suffix = "\n未执行后续复位；目标可能已停核，请保留备份。" + suffix
            raise FlashError(str(exc) + suffix) from exc
