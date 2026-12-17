"""Transport behavior with a fake adapter and deterministic clock; no COM port."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gripper_studio.backend import TransportEngine
from gripper_studio.protocol import wire


class Clock:
    def __init__(self):
        self.now = 100.0

    def __call__(self):
        return self.now

    def advance(self, seconds):
        self.now += seconds


class FakeAdapter:
    def __init__(self, port, wire_log, callback):
        self.port, self.wire_log, self.callback = port, wire_log, callback
        self.sent = []
        self.incoming = []
        self.closed = False
        self.fail = False

    def configure(self):
        pass

    def send_frame(self, frame):
        if self.fail:
            raise OSError("removed")
        self.sent.append(frame)
        self.wire_log.write("TX " + frame.slcan() + "\n")

    def poll(self):
        if self.fail:
            raise OSError("removed")
        lines, self.incoming = self.incoming, []
        for line in lines:
            self.wire_log.write("RX " + line + "\n")
            self.callback(line)
        return lines

    def close(self):
        self.closed = True


def packet(base, seq=1, node=1, stamp=0):
    data = wire.header(base, node, seq)
    struct.pack_into("<I", data, 4, stamp)
    return data


def identity(seq, node=1, boot=1234, revision=4, aid=7):
    data = packet(0x420, seq, node)
    data[8], data[9] = node, 31
    struct.pack_into("<II", data, 12, 1, 1)
    struct.pack_into("<III", data, 52, boot, revision, aid)
    return wire.Frame(0x420+node, bytes(data))


def heartbeat(node=1, boot=1234, stopped=True):
    data = packet(0x160, node=node)
    struct.pack_into("<IIBBH", data, 8, boot, 100, 255, 8 if stopped else 4, 0)
    return wire.Frame(0x160+node, bytes(data))


def config_response(seq, key, operation=0, revision=4, value0=0, value1=0, status=0):
    data = packet(0x620, seq)
    typ = wire.KEY_TYPES.get(key, 0)
    struct.pack_into("<HBBI", data, 8, key, operation, typ, revision)
    struct.pack_into("<"+("ff" if typ in (1, 2) else "II"), data, 16, value0, value1)
    struct.pack_into("<H", data, 24, status)
    return wire.Frame(0x621, bytes(data))


def action_response(seq, action, aid, status=0, boot=1234, revision=4, result0=0, result1=0):
    data = packet(0x6A0, seq)
    struct.pack_into("<HHIIIII", data, 8, action, status, boot, aid, revision, result0, result1)
    return wire.Frame(0x6A1, bytes(data))


class BackendTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.clock = Clock()
        self.events = []
        self.engine = TransportEngine(lambda *args: self.events.append(args), FakeAdapter, self.clock)

    def tearDown(self):
        self.engine._close_transport("test end")
        self.folder.cleanup()

    def feed(self, frame):
        self.engine.adapter.incoming.append(frame.slcan())
        self.engine.step()

    def ready(self):
        self.engine.submit("connect", port="FAKE", node=1, log_dir=self.folder.name)
        self.engine.step()
        self.assertEqual(self.engine.pending.command, "query_identity")
        self.feed(identity(self.engine.pending.seq))
        self.assertEqual(self.engine.pending.command, "query_caps")
        data = packet(0x460, self.engine.pending.seq)
        struct.pack_into("<I", data, 12, 4)
        self.feed(wire.Frame(0x461, bytes(data)))
        self.assertEqual(self.engine.pending.command, "read_sn")
        data = packet(0x660, self.engine.pending.seq)
        struct.pack_into("<I", data, 12, 4)
        self.feed(wire.Frame(0x661, bytes(data)))
        self.assertIsNone(self.engine.pending)
        self.assertTrue(self.engine._metadata_ready)

    def finish_refresh(self, values=None):
        """Reply only to queued readbacks; never acknowledge a user mutation."""
        values = values or {}
        observed = []
        for _ in range(40):
            p = self.engine.pending
            if p is None or p.command not in ("query_caps", "read_config"):
                break
            if p.command == "query_caps":
                observed.append("caps")
                data = packet(0x460, p.seq)
                struct.pack_into("<I", data, 12, self.engine.revision)
                self.feed(wire.Frame(0x461, bytes(data)))
            else:
                key = p.arguments["key"]
                observed.append(key)
                v0, v1 = values.get(key, (0, 0))
                self.feed(config_response(p.seq, key, revision=self.engine.revision,
                                          value0=v0, value1=v1))
        else:
            self.fail("refresh did not terminate")
        return observed

    def test_connect_is_read_only_and_metadata_synced(self):
        self.ready()
        self.assertEqual([f.id for f in self.engine.adapter.sent], [0x401, 0x441, 0x641])
        self.assertEqual((self.engine.boot_id, self.engine.revision, self.engine.last_action_id), (1234, 4, 7))

    def test_firmware_handoff_stops_stream_and_waits_for_transport_close(self):
        self.ready()
        adapter = self.engine.adapter
        self.engine.stream = {"next": self.clock(), "kind": "position", "arguments": {}}
        self.engine.submit("connect", port="STALE", node=1, log_dir=self.folder.name)
        self.engine.submit("position", position=1)
        self.engine.submit("prepare_firmware", token="flash-1")
        self.engine.step()
        self.assertIsNone(self.engine.stream)
        self.assertEqual(adapter.sent[-1].id, 0x001)
        self.assertFalse(adapter.closed)
        self.assertNotIn(("firmware_ready", "flash-1"), self.events)
        self.assertFalse(self.engine.submit("connect", port="RACE", node=1, log_dir=self.folder.name))
        self.clock.advance(1.3)
        self.engine.step()
        self.assertTrue(adapter.closed)
        self.assertFalse(self.engine.connected)
        self.assertEqual(self.events.count(("firmware_ready", "flash-1")), 1)
        self.engine.submit("prepare_firmware", token="flash-1")
        self.engine.step()
        self.assertEqual(self.events.count(("firmware_ready", "flash-1")), 1)

    def test_firmware_handoff_offline_drops_stale_connect_and_requires_matching_release(self):
        self.engine.submit("connect", port="STALE", node=1, log_dir=self.folder.name)
        self.engine.submit("prepare_firmware", token="flash-2")
        self.engine.step()
        self.assertIsNone(self.engine.adapter)
        self.assertIn(("firmware_ready", "flash-2"), self.events)
        self.engine.submit("release_firmware", token="wrong")
        self.engine.step()
        self.assertFalse(self.engine.submit("read_sn"))
        self.engine.submit("release_firmware", token="flash-2")
        self.engine.step()
        self.assertTrue(self.engine.submit("connect", port="FAKE", node=1, log_dir=self.folder.name))
        self.engine.step()
        self.assertTrue(self.engine.connected)

    def test_firmware_handoff_never_acknowledges_failed_port_close(self):
        self.ready()
        def failed_close():
            raise OSError("cannot close")
        self.engine.adapter.close = failed_close
        self.engine.submit("prepare_firmware", token="close-failed")
        self.engine.step()
        self.clock.advance(1.3)
        self.engine.step()
        self.assertNotIn(("firmware_ready", "close-failed"), self.events)
        self.assertTrue(self.engine._firmware_close_failed)

    def test_shutdown_remains_available_during_firmware_handoff(self):
        self.engine.submit("prepare_firmware", token="shutdown")
        self.engine.step()
        self.assertTrue(self.engine.submit("shutdown"))
        self.engine.step()
        self.assertTrue(self.engine.shutdown_requested)

    def test_serialized_writes_use_latest_revision(self):
        self.ready()
        self.engine.submit("write_config", key=1, value0=100000)
        self.engine.submit("write_config", key=2, value0=50000)
        self.engine.step()
        self.assertEqual(struct.unpack_from("<I", self.engine.pending.frame.data, 12)[0], 4)
        self.feed(config_response(self.engine.pending.seq, 1, 1, 5, 100000))
        self.assertEqual(self.finish_refresh(), [0x30])
        self.assertEqual(struct.unpack_from("<I", self.engine.pending.frame.data, 12)[0], 5)
        self.feed(config_response(self.engine.pending.seq, 2, 1, 6, 50000))
        self.assertEqual(self.finish_refresh(), [0x30])
        self.assertEqual(self.engine.revision, 6)

    def test_wrong_key_response_does_not_complete_request(self):
        self.ready()
        self.engine.submit("read_config", key=1)
        self.engine.step()
        seq = self.engine.pending.seq
        self.feed(config_response(seq, 2, value0=5))
        self.assertIsNotNone(self.engine.pending)
        self.feed(config_response(seq, 1, value0=100000))
        self.assertIsNone(self.engine.pending)
        self.assertEqual(self.engine.config[1]["value0"], 100000)

    def test_action_progress_retry_exact_bytes_and_highwater(self):
        self.ready()
        self.engine.submit("action", action=4)
        self.engine.step()
        p = self.engine.pending
        self.assertEqual(p.action_id, 8)
        original = p.frame
        self.feed(action_response(p.seq, 4, 8, status=12))
        self.assertIsNotNone(self.engine.pending)
        self.clock.advance(5.1)
        self.engine.step()
        self.assertEqual(self.engine.adapter.sent[-1], original)
        self.feed(action_response(p.seq, 4, 8, status=0, revision=4))
        self.assertEqual(self.finish_refresh(), [0x30, 0x31])
        self.engine.submit("write_config", key=1, value0=200000, save=True)
        self.engine.step()
        self.assertEqual(self.engine.pending.action_id, 9)
        self.assertEqual(struct.unpack_from("<II", self.engine.pending.frame.data, 24), (1234, 9))

    def test_clear_fault_revision_is_zero(self):
        self.ready()
        self.engine.submit("action", action=3)
        self.engine.step()
        self.assertEqual(struct.unpack_from("<I", self.engine.pending.frame.data, 20)[0], 0)

    def test_receive_remains_live_during_pending_request(self):
        self.ready()
        self.engine.submit("read_config", key=0x100)
        self.engine.step()
        data = packet(0x240)
        data[1] = 1
        struct.pack_into("<H", data, 34, 127)
        self.feed(wire.Frame(0x241, bytes(data)))
        self.assertIsNotNone(self.engine.pending)
        self.assertEqual(self.engine.counts["IMU"], 1)
        self.assertIn("IMU", self.engine.latest)

    def test_stop_has_priority_and_clears_queued_control(self):
        self.ready()
        adapter = self.engine.adapter
        self.engine.submit("mit", continuous=True, rate_hz=100, torque=0)
        self.engine.step()
        self.assertTrue(self.engine.stream)
        before = len(adapter.sent)
        self.engine.submit("position", position=0, velocity=0.1, acceleration=0.1, deceleration=0.1)
        self.engine.submit("stop", broadcast=True)
        self.engine.step()
        self.assertFalse(self.engine.stream)
        self.assertEqual(len(adapter.sent), before+1)
        self.assertEqual(adapter.sent[-1].id, 0)
        self.feed(heartbeat())
        self.assertTrue(any(event[0] == "response" and event[1].get("confirmed") for event in self.events))

    def test_stream_timing_skips_overdue_slots_and_sequence_wraps(self):
        self.ready()
        self.engine.seq = 65534
        self.engine.submit("mit", continuous=True, rate_hz=100)
        self.engine.step()
        self.assertEqual(struct.unpack_from("<H", self.engine.adapter.sent[-1].data, 2)[0], 65535)
        count = len(self.engine.adapter.sent)
        self.clock.advance(0.1)
        self.engine.step()
        self.assertEqual(len(self.engine.adapter.sent), count+1)
        self.assertEqual(struct.unpack_from("<H", self.engine.adapter.sent[-1].data, 2)[0], 0)

    def test_heartbeat_loss_cancels_stream_without_replay(self):
        self.ready()
        self.engine.submit("mit", continuous=True, rate_hz=100)
        self.engine.step()
        self.clock.advance(1.1)
        self.engine.step()
        self.assertIsNone(self.engine.stream)
        self.assertEqual(self.engine.adapter.sent[-1].id, 1)
        count = len(self.engine.adapter.sent)
        self.feed(heartbeat())
        self.clock.advance(0.1)
        self.engine.step()
        self.assertEqual(len(self.engine.adapter.sent), count)

    def test_disconnect_stops_then_closes_on_heartbeat(self):
        self.ready()
        adapter = self.engine.adapter
        self.engine.submit("mit", continuous=True)
        self.engine.step()
        self.engine.submit("disconnect")
        self.engine.step()
        self.assertEqual(adapter.sent[-1].id, 1)
        self.assertFalse(adapter.closed)
        self.feed(heartbeat())
        self.assertTrue(adapter.closed)
        self.assertFalse(self.engine.connected)
        self.assertEqual(self.engine.latest, {})

    def test_serial_failure_discards_stream_and_reconnect_does_not_replay(self):
        self.ready()
        self.engine.submit("mit", continuous=True)
        self.engine.step()
        self.engine.adapter.fail = True
        self.engine.step()
        self.assertFalse(self.engine.connected)
        self.assertFalse(self.engine.stream)
        self.engine.submit("connect", port="FAKE", node=1, log_dir=self.folder.name)
        self.engine.step()
        self.assertEqual([f.id for f in self.engine.adapter.sent], [0x401])

    def test_reboot_follows_new_node_and_boot_discards_old_requests(self):
        self.ready()
        self.engine.submit("action", action=6)
        self.engine.step()
        p = self.engine.pending
        self.feed(action_response(p.seq, 6, p.action_id, result0=2, result1=100))
        self.assertEqual(self.engine.node, 2)
        self.assertFalse(self.engine._metadata_ready)
        self.clock.advance(0.16)
        self.engine.step()
        self.assertEqual(self.engine.pending.frame.id, 0x402)
        self.feed(identity(self.engine.pending.seq, node=2, boot=5678, revision=9, aid=0))
        self.assertEqual(self.engine.boot_id, 5678)
        self.assertEqual(self.engine.last_action_id, 0)
        self.assertEqual(self.engine.revision, 9)
        self.assertFalse(self.engine._rebooting)
        self.assertEqual(self.engine.pending.command, "query_caps")

    def test_unexpected_boot_cancels_pending_write_and_continuous_target(self):
        self.ready()
        self.engine.submit("mit", continuous=True)
        self.engine.submit("write_config", key=1, value0=100000)
        self.engine.step()
        self.feed(heartbeat(boot=5678))
        self.assertIsNone(self.engine.stream)
        self.assertEqual(self.engine.pending.command, "query_identity")
        self.assertFalse(self.engine._metadata_ready)

    def test_timeout_write_does_not_blindly_retry(self):
        self.ready()
        self.engine.submit("write_config", key=1, value0=100000)
        self.engine.step()
        frame = self.engine.pending.frame
        self.clock.advance(2.1)
        self.engine.step()
        self.assertEqual(self.engine.adapter.sent.count(frame), 1)
        self.assertEqual(self.engine.pending.command, "query_identity")
        self.assertTrue(any(event[0] == "response" and event[1].get("status_name") == "TIMEOUT"
                            for event in self.events))

    def test_time_estimate_and_t1_correlation(self):
        self.ready()
        self.engine.submit("query_time")
        self.engine.step()
        p = self.engine.pending
        t1 = struct.unpack_from("<Q", p.frame.data, 8)[0]
        data = packet(0x4A0, p.seq)
        struct.pack_into("<QQQ", data, 8, t1, t1+1000, t1+1100)
        self.clock.advance(0.002)
        self.feed(wire.Frame(0x4A1, bytes(data)))
        result = self.engine.latest["TIME"]
        self.assertAlmostEqual(result["round_trip_us"], 1900, delta=1)
        self.assertAlmostEqual(result["offset_us"], 50, delta=1)

    def test_invalid_input_and_log_failure_are_visible(self):
        self.ready()
        self.engine.submit("mit", continuous=True, rate_hz=1000)
        self.engine.step()
        self.assertFalse(self.engine.stream)
        self.assertTrue(any(event[0] == "notice" and event[1] == "error" for event in self.events))
        self.engine._logs["decoded"].close()
        self.feed(heartbeat())
        self.assertIn("日志写入失败", self.engine.log_error)
        self.assertTrue(self.engine.connected)

    def test_recent_frames_are_bounded(self):
        self.ready()
        for _ in range(100):
            self.feed(heartbeat())
        self.assertEqual(len(self.engine.snapshot_data()["recent_frames"]), 80)

    def test_atomic_frequency_write_refreshes_both_scalar_keys_once(self):
        self.ready()
        self.engine.config.update({6: {"value0": 200000}, 7: {"value0": 200000}})
        self.engine.submit("write_config", key=8, value0=100000, value1=50000)
        self.engine.submit("read_config", key=6)  # Merged with automatic readback.
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 8, 1, 5, 100000, 50000))
        self.assertNotIn(6, self.engine.config)
        self.assertNotIn(7, self.engine.config)
        self.assertEqual(self.finish_refresh({6: (100000, 0), 7: (50000, 0)}), [6, 7, 0x30])
        self.assertEqual(self.engine.config[6]["value0"], 100000)
        self.assertEqual(self.engine.config[7]["value0"], 50000)
        writes = [frame for frame in self.engine.adapter.sent
                  if frame.id == 0x601 and frame.data[10] != 0]
        self.assertEqual(len(writes), 1)
        self.assertIsNone(self.engine.pending)
        self.assertFalse(self.engine.waiting)

    def test_scalar_frequency_writes_refresh_atomic_key(self):
        self.ready()
        for key in (6, 7):
            self.engine.config[8] = {"value0": 200000, "value1": 200000}
            self.engine.submit("write_config", key=key, value0=100000)
            self.engine.step()
            self.feed(config_response(self.engine.pending.seq, key, 1,
                                      self.engine.revision+1, 100000))
            self.assertNotIn(8, self.engine.config)
            self.assertEqual(self.finish_refresh({8: (100000, 100000)}), [8, 0x30])
            self.assertEqual(self.engine.config[8]["value1"], 100000)

    def test_set_zero_refreshes_caps_and_shifted_soft_limits(self):
        self.ready()
        self.engine.config[0x20] = {"value0": -1, "value1": 1}
        self.engine.submit("action", action=1)
        self.engine.step()
        p = self.engine.pending
        self.feed(action_response(p.seq, 1, p.action_id, revision=5))
        self.assertFalse(self.engine.caps)
        self.assertNotIn(0x20, self.engine.config)
        self.assertEqual(self.finish_refresh({0x20: (-1.2, 0.8)}), ["caps", 0x20, 0x30, 0x31])
        self.assertAlmostEqual(self.engine.config[0x20]["value0"], -1.2)
        self.assertEqual(self.engine.caps["cfg_revision"], 5)

    def test_restore_defaults_refreshes_all_twelve_config_keys_and_caps(self):
        self.ready()
        self.engine.config.update({key: {"value0": 999} for key in wire.WRITABLE_KEYS})
        self.engine.submit("action", action=5)
        self.engine.submit("read_all", keys=list(wire.WRITABLE_KEYS))
        self.engine.step()
        p = self.engine.pending
        self.feed(action_response(p.seq, 5, p.action_id, revision=5))
        self.assertFalse(self.engine.caps)
        self.assertFalse(set(wire.WRITABLE_KEYS) & self.engine.config.keys())
        self.assertEqual(self.finish_refresh(), ["caps", *wire.WRITABLE_KEYS, 0x30, 0x31])
        self.assertTrue(set(wire.WRITABLE_KEYS).issubset(self.engine.config))
        self.assertFalse(self.engine.waiting)
        self.assertIsNone(self.engine.pending)

    def test_write_and_save_refreshes_dirty_status_and_action_highwater(self):
        self.ready()
        self.engine.submit("write_config", key=1, value0=100000, save=True)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 1, 2, 5, 100000))
        self.assertEqual(self.finish_refresh({0x30: (0, 0), 0x31: (8, 0)}), [0x30, 0x31])
        self.assertEqual(self.engine.config[0x30]["value0"], 0)
        self.assertEqual(self.engine.last_action_id, 8)

    def test_rejected_mutation_does_not_schedule_refresh_or_write_again(self):
        self.ready()
        self.engine.submit("write_config", key=8, value0=100000, value1=50000)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 8, 1, 4, status=8))
        self.assertIsNone(self.engine.pending)
        self.assertFalse(self.engine.waiting)

    def test_failed_read_is_visible_without_erasing_last_effective_config(self):
        self.ready()
        self.engine.submit("read_config", key=1)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 1, value0=200000))
        self.assertEqual(self.engine.config_results[1]["status"], 0)
        self.engine.submit("read_config", key=1)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 1, status=8))
        snapshot = self.engine.snapshot_data()
        self.assertEqual(snapshot["config"][1]["value0"], 200000)
        self.assertEqual(snapshot["config_results"][1]["status"], 8)
        self.assertEqual(snapshot["config_results"][1]["status_name"], "BAD_PARAMETER")
        self.assertEqual(snapshot["config_results"][1]["request_command"], "read_config")

    def test_read_timeout_and_local_invalid_are_recorded(self):
        self.ready()
        self.engine.config[1] = {"value0": 200000}
        self.engine.submit("read_config", key=1)
        self.engine.step()
        self.clock.advance(2.1)
        self.engine.step()  # Idempotent read retry.
        self.clock.advance(5.1)
        self.engine.step()
        result = self.engine.config_results[1]
        self.assertEqual(result["status"], -1)
        self.assertEqual(result["status_name"], "TIMEOUT")
        self.assertEqual(result["operation"], 0)
        self.assertIn("seq", result)
        self.assertIn("received_us", result)
        self.assertEqual(self.engine.config[1]["value0"], 200000)
        self.engine.submit("read_config", key=65536)
        self.engine.step()
        self.assertEqual(self.engine.config_results[65536]["status_name"], "INVALID")
        self.assertEqual(self.engine.config_results[65536]["status"], -1)

    def test_write_does_not_replace_last_read_result_and_boot_clears_results(self):
        self.ready()
        self.engine.submit("read_config", key=1)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 1, value0=200000))
        before = dict(self.engine.config_results[1])
        self.engine.submit("write_config", key=1, value0=100000)
        self.engine.step()
        self.feed(config_response(self.engine.pending.seq, 1, 1, 5, 100000))
        self.finish_refresh()
        self.assertEqual(self.engine.config_results[1], before)
        self.assertEqual(self.engine.config[1]["value0"], 100000)
        self.feed(heartbeat(boot=4321))
        self.assertEqual(self.engine.config_results, {})

    def test_low_frequency_rate_window_and_expiry_follow_configured_period(self):
        self.ready()
        self.engine.config[1] = {"value0": 200}  # 200 mHz = one report / 5 seconds.
        data = packet(0x240)
        data[1] = 1
        struct.pack_into("<H", data, 34, 127)
        frame = wire.Frame(0x241, bytes(data))
        self.feed(frame)
        self.clock.advance(5)
        self.feed(frame)
        self.assertAlmostEqual(self.engine.snapshot_data()["rates"]["IMU"], 0.2)
        self.clock.advance(4)
        self.engine.step()
        self.assertAlmostEqual(self.engine.snapshot_data()["rates"]["IMU"], 0.2)
        self.clock.advance(11.1)
        self.engine.step()
        self.assertEqual(self.engine.snapshot_data()["rates"]["IMU"], 0)


if __name__ == "__main__":
    unittest.main()
