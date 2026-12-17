"""Offline v1 update packages only. Does not connect to hardware or create a ROM Boot image."""
from __future__ import annotations
import argparse
import json
from pathlib import Path
import re
import struct
import zlib

LAYOUT = Path(__file__).resolve().parents[1] / "include" / "bl_layout.h"
CONSTANTS = {
    name: int(value, 0)
    for name, value in re.findall(r"#define\s+(BL_\w+)\s+UINT32_C\((0x[0-9a-fA-F]+|[0-9]+)\)", LAYOUT.read_text(encoding="utf-8"))
}

def pack(payload: bytes, version: int) -> bytes:
    if not 4 <= len(payload) <= CONSTANTS["BL_APP_MAX_SIZE"]:
        raise ValueError("App must contain 4..131072 bytes (current ILM load limit)")
    if not 0 <= version <= 0xffffffff:
        raise ValueError("version must fit uint32")
    words = [
        CONSTANTS["BL_IMAGE_MAGIC"], CONSTANTS["BL_FORMAT_VERSION"],
        CONSTANTS["BL_PRODUCT_ID"], version, len(payload), zlib.crc32(payload),
        CONSTANTS["BL_APP_LOAD_ADDR"], CONSTANTS["BL_APP_ENTRY_ADDR"],
        CONSTANTS["BL_CONFIG_FORMAT"], CONSTANTS["BL_VERSION"], 0, 0, 0, 0,
    ]
    prefix = struct.pack("<14I", *words)
    return prefix + struct.pack("<2I", zlib.crc32(prefix), CONSTANTS["BL_COMMIT"]) + payload

def inspect(package: bytes) -> dict:
    if len(package) < 68:
        raise ValueError("truncated package")
    w = struct.unpack("<16I", package[:64])
    if w[0] != CONSTANTS["BL_IMAGE_MAGIC"] or w[1] != CONSTANTS["BL_FORMAT_VERSION"]:
        raise ValueError("unsupported image format")
    if w[2] != CONSTANTS["BL_PRODUCT_ID"] or w[8] != CONSTANTS["BL_CONFIG_FORMAT"]:
        raise ValueError("wrong product/configuration format")
    if (w[6], w[7]) != (CONSTANTS["BL_APP_LOAD_ADDR"], CONSTANTS["BL_APP_ENTRY_ADDR"]):
        raise ValueError("unsupported RAM load/entry address")
    if w[9] > CONSTANTS["BL_VERSION"] or any(w[10:14]):
        raise ValueError("unsupported Boot version/flags")
    if w[15] != CONSTANTS["BL_COMMIT"] or w[14] != zlib.crc32(package[:56]):
        raise ValueError("invalid header CRC/commit")
    if not 4 <= w[4] <= CONSTANTS["BL_APP_MAX_SIZE"] or len(package) != 64 + w[4]:
        raise ValueError("invalid image length or trailing bytes")
    if w[5] != zlib.crc32(package[64:]):
        raise ValueError("payload CRC mismatch")
    return {"format": w[1], "product": f"0x{w[2]:08x}", "version": f"0x{w[3]:08x}",
            "payload_bytes": w[4], "payload_crc32": f"0x{w[5]:08x}",
            "image_id": f"0x{w[14]:08x}", "package_bytes": len(package)}

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("pack")
    p.add_argument("--input", type=Path, required=True)
    p.add_argument("--version", type=lambda v: int(v, 0), required=True)
    p.add_argument("--out", type=Path, required=True)
    p = sub.add_parser("inspect")
    p.add_argument("input", type=Path)
    p = sub.add_parser("slot")
    p.add_argument("--input", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        package = pack(args.input.read_bytes(), args.version) if args.command == "pack" else args.input.read_bytes()
        info = inspect(package)
        if args.command != "inspect":
            result = package
            if args.command == "slot":
                result = package[:64] + b"\xff" * (CONSTANTS["BL_SECTOR_SIZE"] - 64) + package[64:]
            args.out.parent.mkdir(parents=True, exist_ok=True)
            # Existing outputs must be deliberately removed/renamed by the caller.
            with args.out.open("xb") as out:
                out.write(result)
            info["output"] = str(args.out)
            info["output_bytes"] = len(result)
        print(json.dumps(info, ensure_ascii=False, indent=2))
    except (OSError, ValueError) as exc:
        parser.exit(1, f"error: {exc}\n")

if __name__ == "__main__":
    main()
