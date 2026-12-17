"""Shared J-Link/OpenOCD RAM loading and non-halting RTT transport for the gripper."""
import argparse
import os
from pathlib import Path
import re
import socket
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
_sdk_root = os.environ.get("HPM_SDK_ROOT", "").strip()
if _sdk_root:
    DEFAULT_SDK = Path(_sdk_root)
elif (ROOT / "sdk_env").is_dir():
    DEFAULT_SDK = ROOT / "sdk_env"
else:
    DEFAULT_SDK = Path(r"D:\project\robot_feet\sdk_env_v1.12.1")


def jtag_khz(value):
    try:
        speed = int(value)
    except ValueError:
        raise argparse.ArgumentTypeError("JTAG speed must be an integer in kHz") from None
    if not 1 <= speed <= 25000:
        raise argparse.ArgumentTypeError("JTAG speed must be between 1 and 25000 kHz")
    return speed


def configure_jtag_speed(config, speed):
    """Replace exactly one active numeric adapter-speed setting, before init."""
    pattern = r"(?m)^([ \t]*)adapter[ \t]+speed[ \t]+[0-9]+[ \t]*(#[^\r\n]*)?\r?$"
    config, count = re.subn(pattern,
                            lambda m: f"{m[1]}adapter speed {speed}" + (f" {m[2]}" if m[2] else ""),
                            config)
    if count != 1:
        raise ValueError(f"Expected exactly one numeric adapter speed setting in J-Link config; found {count}")
    return config


def validate_image(elf, binary):
    """Only accept load bytes wholly contained in this RAM image at address zero."""
    data = elf.read_bytes()
    if data[:7] != b"\x7fELF\x01\x01\x01":
        raise ValueError("Expected a little-endian ELF32 image")
    entry, phoff = struct.unpack_from("<II", data, 24)
    phsize, phnum = struct.unpack_from("<HH", data, 42)
    if entry != 0 or phsize != 32 or not 0 < len(binary) <= 128 * 1024:
        raise ValueError("Expected the custom-board ILM RAM image with entry 0")
    covered = 0
    for i in range(phnum):
        kind, offset, _, physical, size, _, _, _ = struct.unpack_from("<8I", data, phoff + i * phsize)
        if kind != 1 or not size:
            continue
        if physical + size > len(binary) or binary[physical:physical + size] != data[offset:offset + size]:
            raise ValueError("ELF and binary load bytes disagree; rebuild both images")
        covered += size
    if not covered:
        raise ValueError("ELF contains no loadable code")


def free_port(port):
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", port))


def stop_server(proc, port):
    if proc is None or proc.poll() is not None:
        return
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
            client.sendall(b"shutdown\x1a")
        proc.wait(timeout=5)
    except (OSError, subprocess.TimeoutExpired):
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()


class RttReader:
    """Consume standard SEGGER RTT channel 0 through OpenOCD physical SBA RPC.

    This SDK's RISC-V target lacks `rtt setup`. All polling here uses sysbus,
    never progbuf or halt/resume. The CPU owns WrOff; this reader owns RdOff.
    """
    def __init__(self, client, address):
        self.client = client
        self.address = address
        self.pending = b""
        client.settimeout(10)
        header = self.read_words(address, 6)
        signature = b"".join(word.to_bytes(4, "little") for word in header[:4])
        if signature.rstrip(b"\0") != b"SEGGER RTT" or header[4:] != [1, 1]:
            raise ValueError("No matching initialized RTT block; download firmware first")

    def command(self, command):
        self.client.sendall(command.encode("ascii") + b"\x1a")
        while b"\x1a" not in self.pending:
            part = self.client.recv(65536)
            if not part:
                raise ConnectionError("OpenOCD Tcl connection closed")
            self.pending += part
            if len(self.pending) > 65536:
                raise ValueError("Unexpectedly large OpenOCD reply")
        response, self.pending = self.pending.split(b"\x1a", 1)
        return response.decode("ascii").strip()

    def read_words(self, address, count):
        reply = self.command(f"read_memory 0x{address:x} 32 {count}")
        fields = reply.split()
        if len(fields) != count or any(not re.fullmatch(r"0x[0-9a-fA-F]+|\d+", f) for f in fields):
            raise RuntimeError(f"Memory read failed: {reply}")
        return [int(word, 0) for word in fields]

    def read_bytes(self, address, size):
        aligned = address & ~3
        words = self.read_words(aligned, (address - aligned + size + 3) // 4)
        data = b"".join(word.to_bytes(4, "little") for word in words)
        return data[address - aligned:address - aligned + size]

    def descriptor(self):
        _, buffer, size, write, read, flags = self.read_words(self.address + 24, 6)
        if (size != 4096 or not 0x01080000 <= buffer < buffer + size <= 0x010A0000 or
                read >= size or write >= size or flags != 0):
            raise ValueError("Invalid RTT channel descriptor")
        return buffer, size, write, read

    def discard_pending(self):
        _, _, write, _ = self.descriptor()
        reply = self.command(f"write_memory 0x{self.address + 40:x} 32 {{{write}}}")
        if reply:
            raise RuntimeError(f"RTT consumer offset write failed: {reply}")

    def read(self):
        buffer, size, write, read = self.descriptor()
        count = min((write - read) % size, 512)
        if not count:
            return b""
        first = min(count, size - read)
        result = self.read_bytes(buffer + read, first)
        if first < count:
            result += self.read_bytes(buffer, count - first)
        reply = self.command(f"write_memory 0x{self.address + 40:x} 32 {{{(read + count) % size}}}")
        if reply:
            raise RuntimeError(f"RTT consumer offset write failed: {reply}")
        return result


