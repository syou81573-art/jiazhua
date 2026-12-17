"""Load/inspect the HPM6264 RAM image; retain logs and measured diagnostics."""
import argparse
import datetime as dt
import hashlib
import json
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time

PROJECT = Path(__file__).resolve().parents[1]
ROOT = PROJECT.parent
sys.path.insert(0, str(ROOT / "tools"))
from jlink_common import DEFAULT_SDK, RttReader, configure_jtag_speed, stop_server, validate_image


def symbols(elf, sdk=DEFAULT_SDK):
    nm = sdk / "toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe"
    listing = subprocess.check_output([str(nm), "-S", "-n", str(elf)], text=True)
    result = {}
    for line in listing.splitlines():
        match = re.fullmatch(r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+(\w)\s+(.+)", line)
        if match:
            result[match[4]] = (int(match[1], 16), int(match[2], 16))
    return result


class Device:
    def __init__(self, folder, elf=None, sdk=DEFAULT_SDK, load=False, khz=1000, port=6668):
        self.folder, self.sdk, self.port = Path(folder), Path(sdk), port
        self.elf = Path(elf or PROJECT / "build/firmware/output/demo.elf")
        self.folder.mkdir(parents=True, exist_ok=False)
        self.symbols = symbols(self.elf, self.sdk)
        binary = self.elf.with_suffix(".bin")
        validate_image(self.elf, binary.read_bytes())
        self.summary = {"elf": str(self.elf), "binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
                        "ram_download": load, "flash_written": False, "started": dt.datetime.now().isoformat()}
        cfg = configure_jtag_speed((ROOT / "config/jlink.cfg").read_text(encoding="utf-8"), khz)
        cfg = cfg.replace("gdb port 3333", "gdb port disabled").replace("tcl port disabled", f"tcl port {port}")
        if load:
            cfg += f"\nreset halt\nhalt 5000\nreg mstatus 0\nreg mie 0\nmww 0xF0090018 0x5AA5\nmww 0xF0090010 0\necho [load_image {{{binary.as_posix()}}} 0 bin]\necho [verify_image {{{binary.as_posix()}}} 0 bin]\nresume 0\nsleep 100\n"
        cfg += "\nriscv set_mem_access sysbus\nriscv virt2phys_mode off\necho DEVICE_READY\n"
        path = self.folder / "openocd.cfg"
        path.write_text(cfg, encoding="utf-8")
        self.log = (self.folder / "openocd.log").open("w", encoding="utf-8")
        self.process = subprocess.Popen([str(self.sdk / "tools/openocd/openocd.exe"), "-s",
                                        str(self.sdk / "hpm_sdk/boards/openocd"), "-f", str(path)],
                                       stdout=self.log, stderr=subprocess.STDOUT)
        self.client = None
        try:
            deadline = time.monotonic() + 45
            while time.monotonic() < deadline:
                if self.process.poll() is not None:
                    raise RuntimeError("OpenOCD failed: " + (self.folder / "openocd.log").read_text())
                if "DEVICE_READY" in (self.folder / "openocd.log").read_text():
                    self.client = socket.create_connection(("127.0.0.1", port), timeout=5)
                    break
                time.sleep(0.1)
            if self.client is None:
                raise TimeoutError("Device initialization timeout")
            self.reader = RttReader(self.client, self.symbols["_SEGGER_RTT"][0])
        except BaseException:
            self.close()
            raise

    def snapshot(self):
        result = {}
        for name in ("gw_trap_diag", "gw_nv_diag", "gw_task_diag", "gw_app_profile", "gw_board_diag", "gw_stats", "gw_config"):
            if name in self.symbols:
                address, size = self.symbols[name]
                result[name] = {"address": address, "size": size,
                                "words": self.reader.read_words(address, (size+3)//4)}
        self.summary["snapshot"] = result
        (self.folder / "snapshot.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
        return result

    def monitor(self, seconds):
        deadline = time.monotonic() + seconds
        with (self.folder / "rtt.log").open("wb") as out:
            while time.monotonic() < deadline:
                chunk = self.reader.read()
                if chunk:
                    out.write(chunk)
                    out.flush()
                    print(chunk.decode("utf-8", "replace"), end="", flush=True)
                time.sleep(0.02)
        return self.snapshot()

    def close(self):
        if self.client:
            self.client.close()
        stop_server(self.process, self.port)
        self.log.close()
        (self.folder / "summary.json").write_text(json.dumps(self.summary, indent=2), encoding="utf-8")


def boot_image(binary):
    """ROM container: package FLASH -> ILM copy, then entry 0. No XIP execution."""
    data = Path(binary).read_bytes()
    if not 0 < len(data) <= 128*1024:
        raise ValueError("RAM image must fit the 128 KiB ILM load area")
    image = bytearray(b"\xff" * (0x3000+len(data)))
    struct.pack_into("<III", image, 0x400, 0xfcf90002, 0x1, 0x1000)
    struct.pack_into("<BBHIHBBHH", image, 0x1000, 0xbf, 0x10, 144, 0, 0, 0, 1, 0, 0)
    image[0x1010:0x1090] = bytes(128)
    struct.pack_into("<8I", image, 0x1010, 0x2000, len(data), 0, 0, 0, 0, 0, 0)
    image[0x3000:] = data
    return image


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--load", action="store_true")
    p.add_argument("--seconds", type=float, default=3)
    p.add_argument("--elf", type=Path, default=PROJECT / "build/firmware/output/demo.elf")
    p.add_argument("--out", type=Path)
    p.add_argument("--jtag-khz", type=int, default=1000)
    p.add_argument("--pack-boot", type=Path, help="Create boot image only, no hardware access")
    args = p.parse_args()
    if args.pack_boot:
        args.pack_boot.write_bytes(boot_image(args.elf.with_suffix(".bin")))
        print(args.pack_boot)
        return
    folder = args.out or PROJECT / "captures" / dt.datetime.now().strftime("device_%Y%m%d_%H%M%S")
    device = Device(folder, args.elf, load=args.load, khz=args.jtag_khz)
    try:
        snapshot = device.monitor(args.seconds)
        print(json.dumps({k: v for k, v in snapshot.items() if k in ("gw_trap_diag", "gw_nv_diag")}, indent=2))
    finally:
        device.close()
    print(folder)


if __name__ == "__main__":
    main()
