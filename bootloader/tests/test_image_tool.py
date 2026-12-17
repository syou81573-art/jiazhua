import importlib.util
from pathlib import Path
import struct
import unittest
import zlib

spec = importlib.util.spec_from_file_location("image_tool", Path(__file__).resolve().parents[1] / "tools" / "image_tool.py")
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

class ImageToolTests(unittest.TestCase):
    def setUp(self):
        self.payload = bytes(range(256)) * 3
        self.package = tool.pack(self.payload, 0x10002)

    def test_roundtrip_and_offsets(self):
        info = tool.inspect(self.package)
        self.assertEqual(info["payload_bytes"], len(self.payload))
        self.assertEqual(self.package[64:], self.payload)
        self.assertEqual(struct.unpack_from("<I", self.package, 56)[0], zlib.crc32(self.package[:56]))

    def test_header_byte_corruption(self):
        for i in range(64):
            broken = bytearray(self.package)
            broken[i] ^= 1
            with self.assertRaises(ValueError):
                tool.inspect(broken)

    def test_payload_corruption(self):
        broken = bytearray(self.package)
        broken[-1] ^= 1
        with self.assertRaises(ValueError):
            tool.inspect(broken)

    def test_truncated_or_appended(self):
        for broken in [self.package[:63], self.package[:-1], self.package + b"\0"]:
            with self.assertRaises(ValueError):
                tool.inspect(broken)

    def test_length_limit(self):
        for size in [0, 3, 131073]:
            with self.assertRaises(ValueError):
                tool.pack(bytes(size), 1)
        self.assertEqual(tool.inspect(tool.pack(bytes(131072), 1))["payload_bytes"], 131072)

    def test_resigned_incompatible_header(self):
        for off, value in [(8, 0), (24, 4), (28, 4), (32, 0), (36, 2), (40, 1)]:
            broken = bytearray(self.package)
            struct.pack_into("<I", broken, off, value)
            struct.pack_into("<I", broken, 56, zlib.crc32(broken[:56]))
            with self.assertRaises(ValueError):
                tool.inspect(broken)

if __name__ == "__main__":
    unittest.main()
