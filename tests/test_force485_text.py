import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from force485_monitor import parse_sample


class ForceTextTests(unittest.TestCase):
    def test_signed_six_axes(self):
        row, stamp, values, status = parse_sample('FT485 12 13 +2.1000 -2.5000 +0.0000 +0.0100 -0.0200 +1.0000 OK')
        self.assertEqual((row, stamp, status), (12, 13, 'OK'))
        self.assertEqual(values, [2.1, -2.5, 0.0, 0.01, -0.02, 1.0])

    def test_missing_is_not_zero(self):
        self.assertEqual(parse_sample('FT485 0 1 -- -- -- -- -- -- TIMEOUT')[2], [None] * 6)

    def test_reject_stale_and_nonfinite(self):
        for line in ('FT485 0 1 1 2 3 4 5 6 TIMEOUT', 'FT485 0 1 nan 2 3 4 5 6 OK',
                     'FT485 0 1 1 2 3 4 5 6 UNKNOWN', 'FT485 0 1 1 2 3 OK'):
            with self.assertRaises(ValueError):
                parse_sample(line)
