import json
from pathlib import Path
import struct
import subprocess
import sys
import unittest

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
from can0_host import (Frame, header, decode_frame, make_command, unwrap_time, TactileReassembler,
                      VALID, REPEATED, STALE, estimate_clock)
from bandwidth_budget import budget
from replay_sources import synthetic_samples, replay, encode_snapshot


def tactile(seq=1, stamp=1234, node=1, now=10000):
    row = {"timestamp_us": stamp, "cfg_revision": 0x12345678,
           "points": [[-p, p, 255-p] for p in range(77)]}
    return encode_snapshot(2, row, 1, seq, 0, VALID, now, node)


class HostTests(unittest.TestCase):
    def test_budget(self):
        result = budget()
        self.assertAlmostEqual(result["payload_bytes_per_second"], 98857.6)
        self.assertAlmostEqual(result["frames_per_second"], 1839.6)
        self.assertEqual(round(result["occupancy_percent"], 2), 27.26)

    def test_time_rollover(self):
        self.assertEqual(unwrap_time(20, 0xFFFFFFF0), 0x100000014)
        self.assertEqual(unwrap_time(0xFFFFFFF0, 0x100000014), 0xFFFFFFF0)
        for low, now in ((0x80000000, 0), (0xFFFFFFFF, 0), (0, (1 << 64)-1)):
            with self.assertRaises(ValueError):
                unwrap_time(low, now)

    def test_clock_estimate(self):
        result = estimate_clock(1000, 2050, 2070, 1120)
        self.assertEqual(result["hpm_minus_host_us"], 1000)
        self.assertEqual(result["round_trip_us"], 100)
        with self.assertRaises(ValueError):
            estimate_clock(1000, 2000, 3000, 1100)

    def test_commands_roundtrip(self):
        variants = [("stop", dict(reason=1, session=0)), ("time", dict(t1_us=1234567890123)),
                    ("arm", dict(boot_id=45, nonce=23, mode="position", cfg_revision=1)),
                    ("keepalive", dict(session=34, counter=4)),
                    ("config", dict(key=1, operation="write", cfg_revision=1, value=200000)),
                    ("position", dict(session=34, execute_us=0x100000100, deadline_us=0x1000010A0,
                                      position=1.0, vmax=2.0, accel=1.0, decel=1.0)),
                    ("mit", dict(session=34, execute_us=10000, deadline_us=14000,
                                 position=0.5, velocity=-0.5, kp=5, kd=1, torque=-0.1))]
        for kind, args in variants:
            with self.subTest(kind=kind):
                frame = make_command(kind, 31, 65535, **args)
                self.assertEqual(Frame.from_dict(frame.to_dict()), frame)
                parsed = decode_frame(frame)
                self.assertEqual(parsed["seq"], 65535)
                self.assertEqual(parsed["node"], 31)
        self.assertEqual(decode_frame(make_command("stop", 0))["node"], 0)

    def test_commands_reject_wrong_values(self):
        with self.assertRaises(ValueError):
            make_command("arm", 1, boot_id=1, nonce=1, mode="bad", cfg_revision=1)
        for key, value in (("position", float("nan")), ("vmax", 10), ("accel", 0), ("session", 0), ("deadline_us", 10000)):
            args = dict(session=1, execute_us=10000, deadline_us=14000, position=1, vmax=1, accel=1, decel=1)
            args[key] = value
            with self.assertRaises(ValueError):
                make_command("position", 1, **args)

    def test_envelope_validation(self):
        good = make_command("time", 1, t1_us=0)
        cases = [Frame(good.id, good.data, extended=True), Frame(good.id, good.data, brs=False),
                 Frame(good.id, good.data, fd=False), Frame(0x40, good.data), Frame(0x7E1, good.data),
                 Frame(good.id, good.data[:-1]), Frame(good.id, b"\x20"+good.data[1:]),
                 Frame(good.id, good.data[:1]+b"\x01"+good.data[2:])]
        for frame in cases:
            with self.assertRaises(ValueError):
                decode_frame(frame)

    def test_reassembly_out_of_order_and_signed_points(self):
        frames = tactile()
        assembler = TactileReassembler()
        for index in (4, 1, 3, 0):
            self.assertIsNone(assembler.push(frames[index]))
        result = assembler.push(frames[2])
        self.assertEqual(len(result["points"]), 77)
        self.assertEqual(result["points"][76], [-76, 76, 179])
        self.assertEqual(result["cfg_tag"], 0x5678)
        self.assertIsNone(assembler.push(frames[2]))
        self.assertEqual(assembler.duplicates, 1)

    def test_reassembly_duplicates_and_conflicts(self):
        frames = tactile()
        assembler = TactileReassembler()
        assembler.push(frames[0]); assembler.push(frames[0])
        self.assertEqual(assembler.duplicates, 1)
        data = bytearray(frames[0].data); data[16] ^= 1
        with self.assertRaises(ValueError):
            assembler.push(Frame(frames[0].id, bytes(data), time_us=10000))
        self.assertEqual(assembler.dropped, 1)
        for frame in frames[1:]:
            self.assertIsNone(assembler.push(frame))
        self.assertFalse(assembler.pending)

    def test_reassembly_missing_expired_and_cross_sequence(self):
        assembler = TactileReassembler()
        old = tactile(seq=65535)
        new = tactile(seq=0, stamp=2000)
        for frame in old[:3]:
            assembler.push(frame)
        assembler.push(new[4])
        self.assertEqual(assembler.dropped, 1)
        with self.assertRaises(ValueError):
            assembler.push(old[3])
        for frame in new[:3]:
            self.assertIsNone(assembler.push(frame))
        complete = assembler.push(new[3])
        self.assertEqual(complete["seq"], 0)
        assembler.push(tactile(seq=1, now=20000)[0])
        assembler.expire(50000)
        self.assertEqual(assembler.dropped, 2)
        self.assertFalse(assembler.pending)
        for frame in tactile(seq=1, now=50000):
            self.assertIsNone(assembler.push(frame))
        self.assertFalse(assembler.pending)

    def test_motor_result_offsets_differ_from_query(self):
        p = header(0x180, 1, 34, 20000, VALID)
        struct.pack_into("<IHBB", p, 8, 17, 0x110, 1, 48)
        p[16:18] = bytes([32, 0])
        struct.pack_into("<BHihhhBB4f", p, 18, 3, 0x1234, -1500, 250, -100, 300, 1, 2,
                         12.5, -1.25, 0.2, 0.3)
        result = decode_frame(Frame(0x181, bytes(p)))
        self.assertEqual(result["native_state"]["mode"], 3)
        self.assertEqual(result["native_state"]["alarms"], 0x1234)
        self.assertEqual(result["native_state"]["position_rad"], -1.5)
        self.assertEqual(result["native_state"]["velocity_rad_s"], 2.5)
        self.assertEqual(result["native_state"]["torque_nm"], -0.1)
        self.assertEqual(result["native_state"]["motor_encoder"], 12.5)

    def test_reassembly_same_sequence_metadata_mismatch(self):
        assembler = TactileReassembler()
        assembler.push(tactile(stamp=100)[0])
        with self.assertRaises(ValueError):
            assembler.push(tactile(stamp=101)[1])
        self.assertFalse(assembler.pending)

    def test_reassembly_layout_padding_and_boot_reset(self):
        f = tactile()[4]
        for offset in (8, 9, 10, 12, 13, 55):
            data = bytearray(f.data); data[offset] ^= 1
            with self.assertRaises(ValueError):
                decode_frame(Frame(f.id, bytes(data)))
        assembler = TactileReassembler()
        hb = header(0x700, 1, 0)
        struct.pack_into("<I", hb, 8, 1)
        assembler.push(Frame(0x701, bytes(hb), time_us=10000))
        for frame in tactile(seq=100):
            assembler.push(frame)
        struct.pack_into("<I", hb, 8, 2)
        assembler.push(Frame(0x701, bytes(hb), time_us=10000))
        for frame in tactile(seq=1):
            result = assembler.push(frame)
        self.assertEqual(result["seq"], 1)

    def test_latest_time_selection_not_average(self):
        frames = replay(synthetic_samples(100000), 100000)
        imu = [decode_frame(frame) for frame in frames if frame.id == 0x241]
        force = [decode_frame(frame) for frame in frames if frame.id == 0x201]
        self.assertEqual(len(imu), 20)
        self.assertEqual(len(force), 20)
        self.assertEqual(imu[0]["new_sample_count"], 0)
        self.assertEqual(imu[1]["new_sample_count"], 32)
        self.assertEqual(force[1]["new_sample_count"], 5)
        self.assertEqual(imu[0]["accel_m_s2"][0], 32/1e6)  # Latest at 5000 us, not average.
        self.assertEqual(imu[0]["timestamp_us_low"], 5000)

    def test_repeated_and_stale_keep_source_timestamp(self):
        samples = [{"stream": "imu", "timestamp_us": 1000, "a": [1, 2, 3], "g": [4, 5, 6], "temp": 2500}]
        frames = [decode_frame(f) for f in replay(samples, 20000) if f.id == 0x241]
        self.assertFalse(frames[0]["flags"] & REPEATED)
        self.assertTrue(frames[1]["flags"] & REPEATED)
        self.assertTrue(frames[2]["flags"] & STALE)
        self.assertFalse(frames[2]["flags"] & VALID)
        self.assertEqual({frame["timestamp_us_low"] for frame in frames}, {1000})

    def test_cli_constructs_json_without_live_dependencies(self):
        result = subprocess.run([sys.executable, str(TOOLS / "can0_host.py"), "command", "time", "--t1-us", "123"],
                                check=True, capture_output=True, text=True)
        self.assertEqual(decode_frame(Frame.from_dict(json.loads(result.stdout)))["host_t1_us"], 123)


if __name__ == "__main__":
    unittest.main()
