"""Validate UI protocol metadata against the existing on-wire codec."""
from __future__ import annotations

import importlib.util
import math
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "win_host"))
from gripper_studio import catalog


def load_codec(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


codec = load_codec(ROOT / "firmware_0x2b" / "tools" / "host_2b.py", "catalog_reference_codec")


class CatalogTests(unittest.TestCase):
    def test_packaged_codec_matches_reference(self):
        vendor_path = ROOT / "win_host" / "gripper_studio" / "_wire.py"
        if not vendor_path.exists():
            self.skipTest("Packaged codec is not installed yet")
        vendor = load_codec(vendor_path, "catalog_packaged_codec")
        for name in ("VERSION", "NAMES", "LENGTHS", "KEY_TYPES", "WRITABLE_KEYS", "STATUS"):
            self.assertEqual(getattr(vendor, name), getattr(codec, name), name)
        self.assertEqual(vendor.diagnostic_keys(), codec.diagnostic_keys())
        for key in codec.diagnostic_keys():
            with self.subTest(key=hex(key)):
                self.assertEqual(vendor.config_request(key).slcan(), codec.config_request(key).slcan())
        for value_type in (1, 2):
            with self.subTest(value_type=value_type):
                for implementation in (vendor, codec):
                    with self.assertRaises(ValueError):
                        implementation.config_request(0x20, operation=1, value_type=value_type,
                                                      value0=float("nan"))

    def test_all_readable_keys_exactly_once(self):
        writable = [row["key"] for row in catalog.CONFIG_FIELDS]
        readonly = [row["key"] for row in catalog.DIAGNOSTICS]
        self.assertEqual(len(writable), 12)
        self.assertEqual(len(readonly), 172)
        self.assertEqual(set(writable), set(codec.WRITABLE_KEYS))
        self.assertFalse(set(writable) & set(readonly))
        self.assertEqual(len(set(writable + readonly)), 184)
        self.assertEqual(sorted(writable + readonly), codec.diagnostic_keys())
        self.assertTrue(all(row["writable"] for row in catalog.CONFIG_FIELDS))
        self.assertTrue(all(not row["writable"] for row in catalog.DIAGNOSTICS))

    def test_value_types_match_wire_codec(self):
        for row in catalog.CONFIG_FIELDS + catalog.DIAGNOSTICS:
            with self.subTest(key=hex(row["key"])):
                self.assertEqual(row["value_type"], codec.KEY_TYPES.get(row["key"], 0))
                for name in ("name", "unit", "group", "help"):
                    self.assertIsInstance(row[name], str)
                    self.assertTrue(row[name])

    def test_config_static_ranges_and_defaults(self):
        for row in catalog.CONFIG_FIELDS:
            for index in (0, 1):
                with self.subTest(key=hex(row["key"]), value=index):
                    lower, upper, default = (row[f"{part}{index}"] for part in ("min", "max", "default"))
                    if lower is not None and upper is not None:
                        self.assertLessEqual(lower, upper)
                    if default is not None:
                        self.assertTrue(math.isfinite(default))
                        if lower is not None:
                            self.assertGreaterEqual(default, lower)
                        if upper is not None:
                            self.assertLessEqual(default, upper)
                        if row["value_type"] in (0, 3):
                            self.assertIsInstance(default, int)
                    if row["value_type"] in (0, 1) and index == 1:
                        self.assertEqual((lower, upper, default), (0, 0, 0))

    def test_protocol_limits_and_dynamic_constraints(self):
        by_key = catalog.CONFIG_BY_KEY
        self.assertEqual([(by_key[k]["min0"], by_key[k]["max0"]) for k in (1, 2)], [(1, 800000)] * 2)
        self.assertEqual([(by_key[k]["min0"], by_key[k]["max0"]) for k in (3, 4)], [(1, 83300)] * 2)
        self.assertEqual((by_key[0x10]["min0"], by_key[0x10]["max0"]), (1, 31))
        for key in (1, 2, 3, 4, 6, 7, 8):
            self.assertEqual(by_key[key]["unit"], "mHz")
        self.assertIn("0x0041", by_key[6]["help"])
        self.assertIn("0x0046", by_key[7]["help"])
        self.assertIn("0x0042", by_key[0x20]["help"])
        self.assertIn("0x0043", by_key[0x22]["help"])
        self.assertIsNone(by_key[0x20]["default0"])
        self.assertIsNone(by_key[0x20]["default1"])
        self.assertIsNone(by_key[0x22]["default0"])

    def test_all_can_messages_and_lengths(self):
        bases = [row["base"] for row in catalog.CAN_MESSAGES]
        self.assertEqual(len(bases), 22)
        self.assertEqual(len(set(bases)), 22)
        self.assertEqual(set(bases), set(codec.NAMES))
        for row in catalog.CAN_MESSAGES:
            self.assertEqual(row["length"], codec.LENGTHS[row["base"]])
            self.assertEqual(row["base"] & 0x1F, 0)
            self.assertIn(row["direction"], ("主机→夹爪", "夹爪→主机"))
            self.assertTrue(row["purpose"])

    def test_actions_status_and_flag_helpers(self):
        self.assertEqual(set(catalog.ACTIONS), set(range(1, 7)))
        self.assertEqual(len(catalog.STATUS_NAMES), len(codec.STATUS))
        self.assertIn("未知", catalog.status_name(99))
        self.assertIn("未知", catalog.status_name(-1))
        self.assertIn("数据有效", catalog.flags_text(0x41))
        self.assertIn("重复源样本", catalog.flags_text(0x41))
        self.assertEqual(catalog.flags_text(0), "无标志")
        self.assertIn("保留位", catalog.flags_text(0x80))
        self.assertEqual(catalog.startup_text(0x01010205), "就绪；重试 2；错误 0x0101")


if __name__ == "__main__":
    unittest.main()
