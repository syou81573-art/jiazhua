"""Protocol, scheduling and stop-path tests. No serial port is opened."""
import argparse
import contextlib
import importlib.util
import io
import json
import math
from pathlib import Path
import struct
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location("hemm_control", Path(__file__).parents[1] / "tools" / "hemm_control.py")
h = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(h)
OLD_UID = "200011000C4B353438383630"
NEW_UID = "1F003F000C4B353438383630"


def arguments(*argv):
    args = h.build_parser().parse_args(argv)
    h.validate_args(args)
    return args


def status_packet(n=31, mode=0, alarm=0):
    data = bytearray(n + 1)
    data[0] = n
    struct.pack_into("<BHihhhBB", data, 1, mode, alarm, -123456, -314, -1234, 425, 2, 3)
    if n >= 31:
        struct.pack_into("<ff", data, 24, -1.25, 0.5)
    return bytes(data)


def status(mode=0, alarm=0):
    result = h.decode_status(status_packet(mode=mode, alarm=alarm))
    result.update(rpm=0, velocity_rad_s=0, can_rec=0, can_tec=0)
    return result


class MemorySession:
    def __init__(self, stop=False):
        self.data = {}
        self.last_write = time.perf_counter()
        self.stop = stop

    def requested(self):
        return self.stop

    def update(self, **values):
        self.data.update(values)
        self.last_write = time.perf_counter()


class NullDisplay:
    def __init__(self):
        self.samples = []

    def show(self, sample, elapsed):
        self.samples.append((sample.copy(), elapsed))

    def finish_line(self):
        pass


class FakeMotor:
    def __init__(self, fail_enable=False, fault=0):
        self.calls = []
        self.times = []
        self.enabled = False
        self.fail_enable = fail_enable
        self.fault = fault
        self.status_reads = 0

    def motion(self, function, payload):
        self.calls.append((function, payload))
        self.times.append(time.perf_counter())
        self.enabled = bool(payload[0])
        if self.enabled and self.fail_enable:
            raise TimeoutError("Enable was sent but reply was lost")
        mode = {0x110: 3, 0x111: 2, 0x115: 5}[function] if self.enabled else 0
        return status(mode, self.fault if self.enabled else 0)

    def status(self):
        self.status_reads += 1
        return status(2 if self.enabled else 0)

    def parameter(self, number):
        return {0x0003: 14, 0x0104: 14, 0x0105: 100}.get(number, 2)


class ProtocolTests(unittest.TestCase):
    def test_velocity_golden_frame_and_fd_padding(self):
        func, payload = h.make_motion(arguments("velocity", "--rpm", "30"), 0)
        self.assertEqual(h.encode_frame(func, 1, payload), "D00011101A0D01DB0F494000000040000000400000")
        self.assertEqual(h.encode_frame(0x120, 1), "D0001200180000000000000000")
        _, reverse = h.make_motion(arguments("velocity", "--rpm", "-30"), 0)
        self.assertAlmostEqual(struct.unpack_from("<f", reverse, 1)[0], -math.pi, places=6)

    def test_position_payload_reserved_field_and_units(self):
        func, payload = h.make_motion(arguments("position", "--deg", "90", "--speed-rpm", "30",
                                                "--accel", "1", "--decel", "3"), 200)
        self.assertEqual(func, 0x110)
        values = struct.unpack("<Bfffff", payload)
        self.assertEqual(values[0], 1)
        self.assertAlmostEqual(values[1], math.pi / 2, places=6)
        self.assertEqual(values[2], 0)
        self.assertAlmostEqual(values[3], math.pi, places=6)
        self.assertEqual(values[4:], (1, 3))
        self.assertEqual(len(h.decode_frame(h.encode_frame(func, 1, payload))[1]), 24)

    def test_mit_payload_and_default_target(self):
        args = arguments("mit", "--deg", "180", "--rpm", "-30", "--kp", "2", "--kd", "0.5", "--torque-nm", "-1")
        func, payload = h.make_motion(args, 99)
        self.assertEqual(func, 0x115)
        values = struct.unpack("<Bfffff", payload)
        self.assertAlmostEqual(values[1], math.pi, places=6)
        self.assertAlmostEqual(values[2], -math.pi, places=6)
        self.assertEqual(values[3:], (2, .5, -1))
        _, hold = h.make_motion(arguments("mit", "--kp", "1"), 12)
        self.assertEqual(struct.unpack_from("<f", hold, 1)[0], 12)
        _, damping = h.make_motion(arguments("mit"), 1326.562)
        self.assertEqual(struct.unpack_from("<f", damping, 1)[0], 0)
        with self.assertRaisesRegex(ValueError, "1000 rad"):
            h.make_motion(arguments("mit", "--kp", "1"), 1326.562)

    def test_bad_user_values_rejected_without_opening_port(self):
        cases = [("velocity", "--rpm", "30", "--accel", "0"),
                 ("position", "--deg", "10", "--speed-rpm", "-2"),
                 ("mit", "--kp", "51"), ("mit", "--kd", "-1"),
                 ("mit", "--torque-nm", "3.01"), ("mit", "--relative"),
                 ("monitor", "--id", "255"), ("monitor", "--duration", "-1")]
        for case in cases:
            with self.subTest(case=case), self.assertRaises(ValueError):
                arguments(*case)
        for value in ("nan", "inf", "-inf"):
            with self.assertRaises(argparse.ArgumentTypeError):
                h.finite(value)
        with self.assertRaises(ValueError):
            h.make_motion(arguments("position", "--deg", "1e100"), 0)

    def test_signed_status_all_lengths_and_units(self):
        for n in (15, 31, 63):
            decoded = h.decode_status(status_packet(n))
            self.assertAlmostEqual(decoded["position_deg"], math.degrees(-123.456))
            self.assertAlmostEqual(decoded["rpm"], -3.14 * 60 / (2 * math.pi))
            self.assertEqual(decoded["model_torque_Nm"], -1.234)
            self.assertEqual(decoded["board_temperature_C"], 42.5)
            self.assertEqual(decoded["measured_iq_A"], None if n == 15 else -1.25)
        for invalid in (b"", b"\x20" + bytes(32), status_packet()[:-1]):
            with self.assertRaises(RuntimeError):
                h.decode_status(invalid)

    def test_motion_reply_result_and_status(self):
        reply = b"\x20\x00" + status_packet()[1:]
        self.assertEqual(h.decode_motion(reply)["position_rad"], -123.456)
        for code in (2, 9):
            with self.assertRaisesRegex(RuntimeError, "rejected"):
                h.decode_motion(bytes([32, code]) + reply[2:])

    def test_corrupt_frames_and_echo_do_not_count_as_motor_reply(self):
        for line in ("#", "D00022001F00", "D000220018FF00000000000000", "DFFFFFFFF80000000000000000",
                     "D0002200180000000000000000trailer", "D00022001Z0000000000000000"):
            self.assertIsNone(h.decode_frame(line))
        connection = h.Connection.__new__(h.Connection)
        command = h.encode_frame(0x120, 1)
        connection.send = lambda _: None
        connection.poll = lambda: ["#", command]  # Local echo must not pass.
        with self.assertRaises(TimeoutError):
            connection.exchange(command, 0x22001, timeout=0.005)
        reply = "D00022001D" + status_packet().hex()
        connection.poll = lambda: ["#", command, reply]
        self.assertEqual(connection.exchange(command, 0x22001), status_packet())

    def test_identity_rejects_wrong_node_explicit_uid_and_bootloader(self):
        data = bytearray(32)
        data[0], data[14], data[27] = 27, 1, 1
        data[15:27] = bytes.fromhex(OLD_UID)
        connection = FakeMotor()
        connection.request = lambda *_: data
        args = arguments("monitor", "--uid", OLD_UID)
        self.assertEqual(h.check_identity(connection, args)["uid"], OLD_UID)
        data[15] ^= 1
        with self.assertRaisesRegex(RuntimeError, "UID mismatch"):
            h.check_identity(connection, args)
        data[15] ^= 1
        data[13] = 1
        with self.assertRaisesRegex(RuntimeError, "application"):
            h.check_identity(connection, args)
        data[13], data[27] = 0, 2
        with self.assertRaisesRegex(RuntimeError, "identity response"):
            h.check_identity(connection, args)

    def test_replacement_motor_works_without_uid_override_for_every_mode(self):
        data = bytearray(32)
        data[0], data[14], data[27] = 27, 1, 1
        data[15:27] = bytes.fromhex(NEW_UID)
        connection = FakeMotor()
        connection.request = lambda *_: data
        for command in (("monitor",), ("position", "--deg", "10", "--relative"),
                        ("velocity", "--rpm", "30"), ("mit",), ("stop",)):
            with self.subTest(mode=command[0]):
                args = arguments(*command)
                self.assertIsNone(args.uid)
                self.assertEqual(h.check_identity(connection, args)["uid"], NEW_UID)
        explicit = arguments("monitor", "--uid", NEW_UID.lower())
        self.assertEqual(h.check_identity(connection, explicit)["uid"], NEW_UID)

    def test_limits_are_read_and_never_written(self):
        motor = FakeMotor()
        h.check_motion_limits(motor, arguments("velocity", "--rpm", "30"), status())
        with self.assertRaisesRegex(ValueError, "speed exceeds"):
            h.check_motion_limits(motor, arguments("velocity", "--rpm", "200"), status())
        with self.assertRaisesRegex(ValueError, "Acceleration"):
            h.check_motion_limits(motor, arguments("position", "--deg", "10", "--accel", "101"), status())
        with self.assertRaisesRegex(RuntimeError, "standby"):
            h.check_motion_limits(motor, arguments("mit"), status(2))
        with self.assertRaisesRegex(RuntimeError, "fault"):
            h.check_motion_limits(motor, arguments("mit"), status(0, 4))
        self.assertEqual(motor.calls, [])

    def test_fixed_column_width_for_negative_and_large_position(self):
        first = status()
        second = dict(first, rpm=-30.123, position_deg=123041749.321, model_torque_Nm=-3)
        self.assertEqual(len(h.Telemetry.row(first, 1, 0)), len(h.Telemetry.HEADER))
        self.assertEqual(len(h.Telemetry.row(first, 1, 0)), len(h.Telemetry.row(second, 254, 1234)))


class LifecycleTests(unittest.TestCase):
    def test_each_mode_repeats_at_200hz_and_stops_on_duration(self):
        for command in (("position", "--deg", "10", "--relative"), ("velocity", "--rpm", "30"), ("mit", "--kp", "1")):
            with self.subTest(mode=command[0]):
                args = arguments(*command, "--duration", "0.16")
                motor, session, display = FakeMotor(), MemorySession(), NullDisplay()
                h.run_loop(motor, args, status(), session, display, lambda: False)
                active = [(f, p) for f, p in motor.calls if p[0]]
                self.assertGreaterEqual(len(active), 24)
                self.assertLessEqual(len(active), 34)
                self.assertEqual(len(set(active)), 1)  # Relative target never accumulates.
                self.assertEqual(motor.calls[-1][1][0], 0)
                self.assertTrue(session.data["stop_confirmed"])
                self.assertEqual(session.data["phase"], "stopped")
                self.assertGreaterEqual(motor.status_reads, 1)
                if command[0] == "position":
                    self.assertAlmostEqual(struct.unpack_from("<f", active[0][1], 1)[0],
                                           -123.456 + math.radians(10), places=5)

    def test_slow_display_does_not_set_control_frequency(self):
        class SlowDisplay(NullDisplay):
            def show(self, sample, elapsed):
                time.sleep(0.15)

        motor, session = FakeMotor(), MemorySession()
        h.run_loop(motor, arguments("velocity", "--rpm", "1", "--duration", ".3"),
                   status(), session, SlowDisplay(), lambda: False)
        self.assertGreater(sum(bool(p[0]) for _, p in motor.calls), 45)
        self.assertTrue(session.data["stop_confirmed"])

    def test_lost_enable_reply_always_sends_disable(self):
        motor, session = FakeMotor(fail_enable=True), MemorySession()
        with self.assertRaisesRegex(TimeoutError, "reply was lost"):
            h.run_loop(motor, arguments("velocity", "--rpm", "30"), status(), session, NullDisplay(), lambda: False)
        self.assertEqual([p[0] for _, p in motor.calls], [1, 0])
        self.assertTrue(session.data["stop_confirmed"])

    def test_motor_fault_stops_without_clearing_fault(self):
        motor, session = FakeMotor(fault=4), MemorySession()
        with self.assertRaisesRegex(RuntimeError, "Motor fault"):
            h.run_loop(motor, arguments("mit"), status(), session, NullDisplay(), lambda: False)
        self.assertEqual([p[0] for _, p in motor.calls], [1, 0])
        self.assertTrue(session.data["stop_confirmed"])

    def test_ctrl_c_flag_and_external_stop_request_disable(self):
        for via_signal in (True, False):
            motor, session = FakeMotor(), MemorySession()
            cancelled = threading.Event()
            timer = threading.Timer(0.04, cancelled.set if via_signal else lambda: setattr(session, "stop", True))
            timer.start()
            try:
                h.run_loop(motor, arguments("velocity", "--rpm", "1"), status(), session, NullDisplay(), cancelled.is_set)
            finally:
                timer.join()
            self.assertEqual(motor.calls[-1][1][0], 0)
            self.assertTrue(session.data["stop_confirmed"])

    def test_ui_failure_stops_worker(self):
        class BrokenDisplay(NullDisplay):
            def show(self, *_):
                time.sleep(.02)
                raise OSError("CSV disk is full")

        motor, session = FakeMotor(), MemorySession()
        with self.assertRaisesRegex(OSError, "disk is full"):
            h.run_loop(motor, arguments("velocity", "--rpm", "1"), status(), session, BrokenDisplay(), lambda: False)
        self.assertFalse(motor.enabled)
        self.assertTrue(session.data["stop_confirmed"])

    def test_stop_already_requested_prevents_any_enable(self):
        motor, session = FakeMotor(), MemorySession(stop=True)
        h.run_loop(motor, arguments("velocity", "--rpm", "30"), status(), session, NullDisplay(), lambda: False)
        self.assertTrue(all(p[0] == 0 for _, p in motor.calls))
        self.assertTrue(session.data["stop_confirmed"])

    def test_unconfirmed_stop_reaches_main_as_nonzero_exit(self):
        motor = FakeMotor()
        motor.port = "FAKE"
        motor.initialize = lambda: None
        motor.close = lambda: None
        with tempfile.TemporaryDirectory() as directory, \
                patch.object(h, "Connection", return_value=motor), \
                patch.object(h, "check_identity", return_value={"uid": NEW_UID, "app_version": "test"}), \
                patch.object(h, "stop_motor", side_effect=RuntimeError("STOP UNCONFIRMED")), \
                contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            result = h.main(["velocity", "--rpm", "1", "--duration", ".02", "--state-dir", directory])
            self.assertEqual(result, 1)
            saved = json.loads(next(Path(directory).glob("*.json")).read_text(encoding="utf-8"))
            self.assertEqual(saved["phase"], "stop_unconfirmed")
            self.assertFalse(saved["stop_confirmed"])
            self.assertEqual(saved["uid"], NEW_UID)
            self.assertIsNone(saved["expected_uid"])

    def test_readonly_monitor_never_sends_motion_or_disable(self):
        motor, session = FakeMotor(), MemorySession()
        h.run_loop(motor, arguments("monitor", "--duration", ".12"), status(), session, NullDisplay(), lambda: False)
        self.assertEqual(motor.calls, [])
        self.assertGreaterEqual(motor.status_reads, 1)
        self.assertEqual(session.data["phase"], "closed")

    def test_lost_disable_reply_still_checks_status(self):
        motor = FakeMotor()
        def lost_reply(*_):
            raise TimeoutError("disable reply lost")
        motor.motion = lost_reply
        self.assertEqual(h.stop_motor(motor)["mode"], 0)
        self.assertEqual(motor.status_reads, 1)

    def test_unconfirmed_stop_is_an_error(self):
        motor = FakeMotor()
        motor.motion = lambda *_: status(2)
        motor.status = lambda: status(2)
        with patch.object(h.time, "perf_counter", side_effect=[0, 0, 6]), patch.object(h.time, "sleep"):
            with self.assertRaisesRegex(RuntimeError, "STOP UNCONFIRMED"):
                h.stop_motor(motor)

    def test_second_terminal_stop_mailbox_and_stale_session(self):
        with tempfile.TemporaryDirectory() as directory:
            args = arguments("velocity", "--rpm", "1", "--state-dir", directory)
            session = h.Session(args, "COM6")
            session.update(phase="running", uid=NEW_UID, feedback=status(2))
            finished = threading.Event()
            def owner():
                while not finished.wait(.01):
                    if session.requested():
                        session.update(phase="stopped", stop_confirmed=True, feedback=status())
                        return
            worker = threading.Thread(target=owner)
            worker.start()
            try:
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertTrue(h.stop_running_session(args))
            finally:
                finished.set()
                worker.join()
            session.cleanup_request()
            self.assertFalse(session.requested())
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertFalse(h.stop_running_session(args))
            session.data.update(phase="running", updated=time.time() - 10)
            session.path.write_text(json.dumps(session.data), encoding="utf-8")
            self.assertFalse(h.stop_running_session(args))

    def test_explicit_wrong_uid_stop_does_not_signal_replacement_motor(self):
        with tempfile.TemporaryDirectory() as directory:
            args = arguments("velocity", "--rpm", "1", "--state-dir", directory)
            session = h.Session(args, "COM6")
            session.update(phase="running", uid=NEW_UID, feedback=status(2))
            stop_args = arguments("stop", "--state-dir", directory, "--uid", OLD_UID)
            with self.assertRaisesRegex(RuntimeError, "identity differs"):
                h.stop_running_session(stop_args)
            self.assertFalse(session.requested())


if __name__ == "__main__":
    unittest.main()
