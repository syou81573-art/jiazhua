import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location("rtt_stats", Path(__file__).parents[1] / "tools" / "rtt_stats.py")
capture = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(capture)


class TextCaptureTests(unittest.TestCase):
    def test_scaled_line_and_exact_timestamp(self):
        seq, stamp, values = capture.parse_imu("IMU       42   123.456789 -1.0000 +0.0000 +1.0000  -500.000  +999.969    +0.000   26.00")
        self.assertEqual((seq, stamp), (42, 123456789))
        self.assertEqual(values, (-1, 0, 1, -500, 999.969, 0, 26))

    def test_reject_corrupt_or_unscaled_line(self):
        for line in ["IMU 1 0.001250 8192 0 0 0 0 0 25", "IMU 1 0.001250 nan 0 0 0 0 0 25", "IMU 1 0.001250 1 0"]:
            with self.assertRaises(ValueError):
                capture.parse_imu(line)

    def test_rate_gap_and_reset(self):
        stats = capture.SampleStats()
        for seq, stamp in [(0, 10000), (1, 11250), (3, 13750), (0, 100), (1, 1350)]:
            stats.add(seq, stamp)
        self.assertEqual(stats.samples, 5)
        self.assertEqual(stats.gaps, 1)
        self.assertEqual(stats.sessions, 2)
        self.assertEqual(stats.summary()["print_measured_hz"], 600)

if __name__ == "__main__":
    unittest.main()
