"""Back up affected flash sectors, install the ROM-to-ILM image, verify readback."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from device import ROOT, PROJECT, DEFAULT_SDK, boot_image, configure_jtag_speed


def run(folder, label, commands, khz, probe=True):
    cfg = configure_jtag_speed((ROOT / "config/jlink.cfg").read_text(), khz)
    cfg = cfg.replace("gdb port 3333", "gdb port disabled")
    if probe:
        cfg = cfg.replace("\ninit\n", "\nflash bank xpi0 hpm_xpi 0x80000000 0x400000 1 1 hpm6264.cpu0 0xF3040000 0x1 0x1000\ninit\n")
        cfg += "\nhalt 5000\nreg mstatus 0\nreg mie 0\nmww 0xF0090018 0x5AA5\nmww 0xF0090010 0\n"
    cfg += "\nriscv set_mem_access sysbus\nriscv virt2phys_mode off\n"
    if probe:
        cfg += "echo [flash probe 0]\n"
    cfg += commands + "\necho FLASH_STAGE_FINISHED\nshutdown\n"
    path = folder / (label + ".cfg")
    path.write_text(cfg, encoding="utf-8")
    result = subprocess.run([str(DEFAULT_SDK / "tools/openocd/openocd.exe"), "-s",
        str(DEFAULT_SDK / "hpm_sdk/boards/openocd"), "-f", str(path)],
        capture_output=True, text=True, timeout=180)
    log = result.stdout + result.stderr
    (folder / (label + ".log")).write_text(log, encoding="utf-8")
    if result.returncode or "FLASH_STAGE_FINISHED" not in log or "Error:" in log:
        raise RuntimeError(log[-4000:])
    print(label, "completed", flush=True)


def digest(path):
    data = path.read_bytes()
    return {"size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--program", action="store_true", help="Install current built firmware after backup")
    parser.add_argument("--restore-nv", type=Path, help="Restore an exact 8192-byte saved NV image")
    parser.add_argument("--reset", action="store_true", help="Software reset after verified installation")
    parser.add_argument("--jtag-khz", type=int, default=1000)
    args = parser.parse_args()
    if args.program and args.restore_nv:
        parser.error("Choose program OR restore-nv")
    folder = args.out.resolve()
    folder.mkdir(parents=True, exist_ok=False)
    image = boot_image(PROJECT / "build/firmware/output/demo.bin")
    prefix_size = (len(image) + 4095) & ~4095
    image_path, prefix, nv = folder / "boot.bin", folder / "before_prefix.bin", folder / "before_nv.bin"
    image_path.write_bytes(image)
    run(folder, "backup", f"echo [dump_image {{{prefix.as_posix()}}} 0x80000000 {prefix_size}]\n"
        f"echo [dump_image {{{nv.as_posix()}}} 0x803fe000 8192]\n", args.jtag_khz)
    if prefix.stat().st_size != prefix_size or nv.stat().st_size != 8192:
        raise RuntimeError("Incomplete backup; flash was not written")
    summary = {"programmed": False, "nv_restored": False, "prefix": digest(prefix), "nv": digest(nv),
               "boot_image": digest(image_path), "software_reset": False}
    manifest = folder / "summary.json"
    manifest.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    if args.program or args.restore_nv:
        target, payload = (0x80000000, image) if args.program else (0x803fe000, args.restore_nv.read_bytes())
        if args.restore_nv and len(payload) != 8192:
            raise ValueError("NV backup must contain exactly 8192 bytes")
        source = image_path if args.program else folder / "restore_nv.bin"
        source.write_bytes(payload)
        readback = folder / "readback.bin"
        run(folder, "program", f"echo [flash write_image erase {{{source.as_posix()}}} {target:#x} bin]\n"
            f"echo [verify_image {{{source.as_posix()}}} {target:#x} bin]\n"
            f"echo [dump_image {{{readback.as_posix()}}} {target:#x} {len(payload)}]\n", args.jtag_khz)
        if readback.read_bytes() != payload:
            raise RuntimeError("Flash readback differs; target remains halted")
        summary["programmed" if args.program else "nv_restored"] = True
        summary["readback"] = digest(readback)
        manifest.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    if args.reset:
        if not (args.program or args.restore_nv):
            raise ValueError("Reset requires a verified program or NV restore operation")
        # PPOR reset uses the package flash boot settings and restarts all peripherals.
        # A separate pure-SBA session avoids running a flash helper or restoring
        # cached CPU registers across reset while the application starts.
        run(folder, "reset", "mww 0xF40C001C 24000\nsleep 500\n", args.jtag_khz, probe=False)
        summary["software_reset"] = True
        manifest.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
