"""Image/ELF validation and fake OpenOCD installation. Never touches hardware."""
from dataclasses import replace
from pathlib import Path
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gripper_studio import flashing as f


def tiny_elf(*, paddr=16, entry=0, machine=243):
    ident = b"\x7fELF\x01\x01\x01" + bytes(9)
    data = bytearray(0x124)
    data[:52] = ident + struct.pack("<HHIIIIIHHHHHH", 2, machine, 1, entry, 52, 0, 0, 52, 32, 3, 0, 0, 0)
    struct.pack_into("<8I", data, 52, 1, 0x100, 0, 0, 8, 8, 5, 1)
    struct.pack_into("<8I", data, 84, 1, 0x120, 0x80000, paddr, 4, 0x400, 6, 1)
    struct.pack_into("<8I", data, 116, 1, 0, 0x1080000, 0x1080000, 0, 0x100, 6, 1)
    data[0x100:0x108] = b"\x13\x00\x00\x00" * 2
    data[0x120:0x124] = b"DATA"
    return bytes(data)


class FakeOpenOCD:
    def __init__(self, fail=None, corrupt=None, short_backup=False, error_with_marker=False):
        self.fail = fail
        self.corrupt = corrupt
        self.short_backup = short_backup
        self.error_with_marker = error_with_marker
        self.calls = []
        self.scripts = {}

    def __call__(self, argv, *, cwd=None, timeout=120):
        cwd = Path(cwd)
        name = Path(argv[-1]).stem
        text = (cwd / argv[-1]).read_text(encoding="utf-8")
        marker = re.search(r"GS_DONE_[a-f0-9]+", text)[0]
        self.calls.append(name)
        self.scripts[name] = text
        if name == self.fail:
            return ((0, "Error: failed\n"+marker) if self.error_with_marker
                    else (1, "GS_FAILURE=deliberate test failure"))
        if name in ("probe", "preflight", "postflight"):
            return 0, ("GS_VALUE_BOOT_GPIO=3860332544\nGS_VALUE_BOOT_OE=0\n"
                       "GS_VALUE_BOOT_IOC=0 131072 0 131072\n"
                       "GS_VALUE_UID=111 222 333 444\n" + marker)
        if name == "backup":
            size = int(re.search(r"dump_image before_prefix.bin 0x80000000 (\d+)", text)[1])
            (cwd / "before_prefix.bin").write_bytes(b"\xcc" * (size-1 if self.short_backup else size))
            (cwd / "before_nv.bin").write_bytes(b"\xa5" * f.NV_SIZE)
        if name == "program":
            data = (cwd / "boot.bin").read_bytes()
            nv = (cwd / "before_nv.bin").read_bytes()
            (cwd / "readback.bin").write_bytes(data[:-1]+b"\xff" if self.corrupt == "image" else data)
            (cwd / "after_nv.bin").write_bytes(nv[:-1]+b"\x00" if self.corrupt == "nv" else nv)
        return 0, marker


class FlashingTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.exe = self.root / "tools/openocd.exe"
        self.tcl = self.root / "tools/tcl"
        self.boards = self.root / "boards"
        (self.tcl / "interface").mkdir(parents=True)
        (self.boards / "soc").mkdir(parents=True)
        self.exe.write_bytes(b"fake")
        (self.tcl / "interface/jlink.cfg").write_text("# test")
        (self.boards / "soc/hpm6280-single-core.cfg").write_text("# test")
        self.tools = f.Toolchain(self.exe, self.tcl, self.boards)
        self.raw = self.root / "demo.bin"
        self.raw.write_bytes(b"\x13\x00\x00\x00" * 32)
        self.image = f.inspect_firmware(self.raw)
        self.probes = patch.object(f, "enumerate_jlinks", return_value=[
            {"instance_id": "USB\\VID_1366&PID_1020\\000600107328", "serial": "600107328"}])
        self.probes.start()

    def tearDown(self):
        self.probes.stop()
        self.tmp.cleanup()

    def run_engine(self, runner, *, reset=True, serial=None, output=None):
        engine = f.FlashEngine(self.tools, output or self.root / "output", serial=serial)
        with patch.object(f, "_hidden_process", side_effect=runner):
            return engine.program(self.image, reset=reset)

    def test_raw_bin_packaging_matches_rom_layout(self):
        image = self.image
        self.assertEqual(image.format, "raw-bin")
        self.assertEqual(len(image.flash_image), 0x3000+len(image.payload))
        self.assertEqual(struct.unpack_from("<III", image.flash_image, 0x400), (0xFCF90002, 1, 0x1000))
        self.assertEqual(struct.unpack_from("<8I", image.flash_image, 0x1010),
                         (0x2000, len(image.payload), 0, 0, 0, 0, 0, 0))
        self.assertEqual(image.flash_image[0x3000:], self.raw.read_bytes())

    def test_prepackaged_image_is_not_wrapped_again(self):
        path = self.root / "boot.bin"
        path.write_bytes(self.image.flash_image)
        image = f.inspect_firmware(path)
        self.assertEqual(image.format, "boot-bin")
        self.assertEqual(image.flash_image, self.image.flash_image)
        self.assertEqual(image.sha256, self.image.sha256)

    def test_damaged_or_truncated_container_is_rejected(self):
        for offset in (0x400, 0x1000, 0x1010, 0x1014, 0x1080):
            data = bytearray(self.image.flash_image)
            data[offset] ^= 1
            path = self.root / f"bad_{offset}.bin"
            path.write_bytes(data)
            with self.assertRaises(ValueError):
                f.inspect_firmware(path)
        for suffix in (self.image.flash_image[:-1], self.image.flash_image+b"\xff"):
            path = self.root / "length.bin"
            path.write_bytes(suffix)
            with self.assertRaises(ValueError):
                f.inspect_firmware(path)

    def test_elf_load_addresses_fill_gaps_and_skip_external_bss(self):
        path = self.root / "valid.elf"
        path.write_bytes(tiny_elf())
        image = f.inspect_firmware(path)
        self.assertEqual(image.format, "elf32-riscv")
        self.assertEqual(image.payload, b"\x13\x00\x00\x00"*2 + bytes(8) + b"DATA")

    def test_wrong_elf_architecture_entry_overlap_and_bounds_are_rejected(self):
        invalid = [tiny_elf(machine=40), tiny_elf(entry=4), tiny_elf(paddr=4), tiny_elf(paddr=f.ILM_SIZE-2),
                   tiny_elf()[:100], b"not ELF"]
        big_endian = bytearray(tiny_elf()); big_endian[5] = 2; invalid.append(bytes(big_endian))
        for index, data in enumerate(invalid):
            path = self.root / f"bad{index}.elf"
            path.write_bytes(data)
            with self.assertRaises(ValueError):
                f.inspect_firmware(path)

    def test_oversize_empty_and_blank_raw_images_are_rejected(self):
        for data in (b"", b"\xff"*100, b"\x00"*100, b"\x13"*(f.ILM_SIZE+1)):
            self.raw.write_bytes(data)
            with self.assertRaises(ValueError):
                f.inspect_firmware(self.raw)

    def test_single_bf_byte_in_raw_code_is_not_a_boot_container(self):
        data = bytearray(b"\x13\x00\x00\x00" * 2048)
        data[0x1000] = 0xBF
        self.raw.write_bytes(data)
        image = f.inspect_firmware(self.raw)
        self.assertEqual(image.format, "raw-bin")
        self.assertEqual(image.payload, bytes(data))

    def test_probe_is_read_only_and_does_not_claim_application_start(self):
        runner = FakeOpenOCD()
        engine = f.FlashEngine(self.tools, self.root / "output")
        with patch.object(f, "_hidden_process", side_effect=runner):
            result = engine.probe()
        text = runner.scripts["probe"]
        self.assertNotIn("flash bank", text)
        self.assertNotIn("flash probe", text)
        self.assertNotIn("gs_step halt", text)
        self.assertNotIn("mww ", text)
        self.assertTrue(result["read_only"])
        self.assertEqual(result["uid"], [111, 222, 333, 444])
        self.assertIn("不是 ROM 锁存", result["boot_hint"])

    def test_success_verifies_image_and_preserves_nv_before_reset(self):
        runner = FakeOpenOCD()
        result = self.run_engine(runner)
        self.assertEqual(runner.calls, ["preflight", "backup", "program", "reset", "postflight"])
        self.assertTrue(result["success"] and result["verified"] and result["nv_unchanged"])
        self.assertTrue(result["reset_sent"])
        self.assertFalse(result["startup_verified"])
        self.assertIsNone(result["application_started"])
        self.assertEqual(Path(result["backup_nv"]).read_bytes(), b"\xa5"*f.NV_SIZE)
        self.assertEqual(Path(result["readback"]).read_bytes(), self.image.flash_image)
        self.assertNotIn("flash probe", runner.scripts["reset"])
        self.assertNotIn("gs_step halt", runner.scripts["reset"])
        self.assertIn("mww 0xF40C001C 24000", runner.scripts["reset"])
        writes = [line for line in runner.scripts["program"].splitlines() if "flash write_image" in line]
        self.assertEqual(writes, ["gs_step write {flash write_image erase boot.bin 0x80000000 bin}"])

    def test_no_reset_requested_leaves_target_halted_and_does_not_claim_started(self):
        runner = FakeOpenOCD()
        result = self.run_engine(runner, reset=False)
        self.assertNotIn("reset", runner.calls)
        self.assertFalse(result["reset_sent"])
        self.assertTrue(result["target_may_be_halted"])

    def test_failure_at_each_stage_never_continues_or_resets(self):
        for stage in ("preflight", "backup", "program"):
            with self.subTest(stage=stage):
                runner = FakeOpenOCD(fail=stage)
                with self.assertRaises(f.FlashError):
                    self.run_engine(runner, output=self.root / stage)
                self.assertEqual(runner.calls[-1], stage)
                self.assertNotIn("reset", runner.calls)

    def test_error_log_even_with_success_marker_is_failure(self):
        runner = FakeOpenOCD(fail="program", error_with_marker=True)
        with self.assertRaises(f.FlashError):
            self.run_engine(runner)
        self.assertNotIn("reset", runner.calls)

    def test_postflight_failure_preserves_verified_written_state(self):
        runner = FakeOpenOCD(fail="postflight")
        with self.assertRaisesRegex(f.FlashError, "固件和 NV 校验已通过"):
            self.run_engine(runner)
        summary = json.loads(next((self.root / "output").rglob("summary.json")).read_text(encoding="utf-8"))
        self.assertFalse(summary["success"])
        self.assertTrue(summary["write_started"] and summary["verified"] and summary["nv_unchanged"])
        self.assertTrue(summary["reset_sent"])
        self.assertFalse(summary["startup_verified"])
        self.assertEqual(runner.calls.count("reset"), 1)

    def test_short_backup_prevents_flash_write(self):
        runner = FakeOpenOCD(short_backup=True)
        with self.assertRaises(f.FlashError):
            self.run_engine(runner)
        self.assertEqual(runner.calls, ["preflight", "backup"])

    def test_readback_or_nv_difference_prevents_reset(self):
        for corrupt in ("image", "nv"):
            with self.subTest(corrupt=corrupt):
                runner = FakeOpenOCD(corrupt=corrupt)
                with self.assertRaises(f.FlashError):
                    self.run_engine(runner, output=self.root / corrupt)
                self.assertNotIn("reset", runner.calls)
                summary = json.loads(next((self.root / corrupt).rglob("summary.json")).read_text(encoding="utf-8"))
                self.assertFalse(summary["success"])
                self.assertFalse(summary["reset_sent"])

    def test_malicious_and_unicode_paths_never_enter_tcl_source(self):
        path = self.root / "固件 [exec exit];$env(x).bin"
        path.write_bytes(self.raw.read_bytes())
        self.image = f.inspect_firmware(path)
        runner = FakeOpenOCD()
        result = self.run_engine(runner, output=self.root / "记录 [exec exit];$x")
        self.assertTrue(result["success"])
        for text in runner.scripts.values():
            self.assertNotIn("exec exit", text)
            self.assertNotIn("$env", text)
            self.assertNotIn("记录", text)
        self.assertTrue(Path(result["backup_nv"]).is_file())

    def test_multiple_probes_require_selection_before_openocd(self):
        runner = FakeOpenOCD()
        with patch.object(f, "enumerate_jlinks", return_value=[{"serial": "1"}, {"serial": "2"}]):
            with self.assertRaisesRegex(f.FlashError, "多个"):
                self.run_engine(runner)
            self.assertFalse(runner.calls)
            result = self.run_engine(runner, serial="0002", output=self.root / "selected")
        self.assertEqual(result["probe_serial"], "2")
        self.assertIn("jlink serial 2", runner.scripts["preflight"])

    def test_serial_cannot_inject_tcl(self):
        with self.assertRaises(ValueError):
            f.FlashEngine(self.tools, self.root / "out", serial="1; shutdown")

    def test_forged_firmware_object_rejected_before_hardware(self):
        forged = replace(self.image, flash_image=self.image.flash_image + b"\x00"*f.FLASH_SIZE)
        with patch.object(f, "_hidden_process") as run:
            with self.assertRaises(ValueError):
                f.FlashEngine(self.tools, self.root / "out").program(forged)
            run.assert_not_called()

    def test_hidden_process_has_no_shell_and_kills_timeout(self):
        child = Mock()
        child.communicate.side_effect = [subprocess.TimeoutExpired(["openocd"], 1), (b"partial log", None)]
        with patch.object(f.subprocess, "Popen", return_value=child) as popen:
            with self.assertRaises(subprocess.TimeoutExpired) as caught:
                f._hidden_process(["openocd", "-f", "safe.cfg"], timeout=1)
        self.assertIs(popen.call_args.kwargs["shell"], False)
        if os.name == "nt":
            self.assertEqual(popen.call_args.kwargs["creationflags"], subprocess.CREATE_NO_WINDOW)
        child.kill.assert_called_once()
        self.assertEqual(caught.exception.output, b"partial log")


if __name__ == "__main__":
    unittest.main()
