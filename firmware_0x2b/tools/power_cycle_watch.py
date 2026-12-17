"""Observe a user-operated power cycle over CAN; never reset/flash/move the board.

Wait for ARMED before removing power. A changed boot_id proves a restart only;
the power interruption itself must be confirmed by the operator separately.
"""
from __future__ import annotations

import argparse
from collections import Counter
import datetime as dt
import json
from pathlib import Path
import time

from acceptance import Acceptance, STREAMS, rate_evidence
from host_2b import Client


def save_json(path, value, retries=3, retry_delay=.01):
    temporary = path.with_suffix(path.suffix + ".tmp")
    payload = json.dumps(value, ensure_ascii=False, indent=2)
    for attempt in range(retries + 1):
        try:
            temporary.write_text(payload, encoding="utf-8")
            temporary.replace(path)
            return
        except PermissionError:
            # Windows readers can briefly prevent replacement of the destination.
            if attempt == retries:
                raise
            time.sleep(retry_delay)


def write_final_report(folder, report):
    path = folder / "report.json"
    try:
        save_json(path, report, retries=20, retry_delay=.05)
        return path
    except Exception as exc:
        report["report_save_error"] = f"{type(exc).__name__}: {exc}"
        report["passed"] = False
        fallback = folder / "report_fallback.json"
        report["report_fallback"] = str(fallback)
        print(f"REPORT_WRITE_FAILED: {report['report_save_error']}; trying {fallback}", flush=True)
        try:
            save_json(fallback, report, retries=20, retry_delay=.05)
            return fallback
        except Exception as fallback_exc:
            report["fallback_save_error"] = f"{type(fallback_exc).__name__}: {fallback_exc}"
            print(f"REPORT_FALLBACK_FAILED: {report['fallback_save_error']}", flush=True)
            return None


def good(record):
    return bool(record["flags"] & 1 and not record["flags"] & (2 | 8))


def first_valid(records, predicate):
    first = next((record for record in records if predicate(record)), None)
    return {key: first[key] for key in ("time_us", "received_us", "seq")} if first else None


class Window:
    def __init__(self, client, start_us):
        self.start_us = start_us
        self.before = client.counts.copy()
        self.drops_before = client.reassembler.dropped
        self.records = {name: [] for name in STREAMS}

    def add(self, record):
        if record["name"] in self.records:
            # Keep rate/validity evidence in memory; complete payloads remain in JSONL.
            keys = ("seq", "time_us", "received_us", "flags", "valid_mask",
                    "source_flags", "source_times", "ready_mask", "fault_mask", "uptime_ms")
            self.records[record["name"]].append({k: record[k] for k in keys if k in record})

    def summary(self, client, end_us, expected):
        streams = {}
        for name, records in self.records.items():
            valid = sum(good(d) for d in records) if name != "HEARTBEAT" else 0
            clock = "received_us" if name == "MOTOR_STATE" else "time_us"
            evidence = dict(rate=rate_evidence(records, expected[name], clock),
                            valid_frames=valid, total_frames=len(records))
            if name == "HEARTBEAT":
                valid_record = lambda d: d["ready_mask"] == 255 and d["fault_mask"] == 0
                evidence.update(ready_masks=dict(Counter(d["ready_mask"] for d in records)),
                                fault_masks=dict(Counter(d["fault_mask"] for d in records)),
                                all_ready=bool(records) and all(d["ready_mask"] == 255 and
                                    d["fault_mask"] == 0 for d in records))
            else:
                valid_record = good
                evidence["all_valid"] = bool(records) and valid == len(records)
                if name in ("IMU", "FT"):
                    mask = 127 if name == "IMU" else 63
                    valid_record = lambda d: good(d) and d["valid_mask"] == mask
                    evidence["complete_valid_masks"] = sum(d["valid_mask"] == mask for d in records)
                    evidence["all_valid"] &= evidence["complete_valid_masks"] == len(records)
                if name in ("TACT1", "TACT2"):
                    labels = ("3025_array", "2015_array", "3025_force", "2015_force")
                    evidence["sources"] = {
                        label: dict(valid=sum(bool(d["source_flags"][i] & 1 and
                            not d["source_flags"][i] & (2 | 8)) for d in records),
                            total=len(records), flags=dict(Counter(d["source_flags"][i] for d in records)),
                            first_valid=first_valid(records, lambda d: bool(d["source_flags"][i] & 1 and
                                not d["source_flags"][i] & (2 | 8))))
                        for i, label in enumerate(labels)}
                    valid_record = lambda d: good(d) and all(f & 1 and not f & (2 | 8) for f in d["source_flags"])
                    evidence["all_valid"] &= all(s["valid"] == len(records)
                        for s in evidence["sources"].values())
            evidence["first_valid"] = first_valid(records, valid_record)
            streams[name] = evidence
        counts = client.counts - self.before
        errors = {key: counts[key] for key in ("parse_errors", "adapter_errors", "adapter_rejections")}
        drops = client.reassembler.dropped - self.drops_before
        return dict(start_received_us=self.start_us, end_received_us=end_us,
                    elapsed_s=(end_us - self.start_us) / 1e6, streams=streams,
                    errors=errors, tactile_groups_dropped=drops,
                    all_streams_pass=not any(errors.values()) and drops == 0 and all(
                        item["rate"]["passed"] and item.get("all_valid", item.get("all_ready", False))
                        for item in streams.values()))


class Watch:
    def __init__(self, client, acceptance, args):
        self.c, self.a, self.args = client, acceptance, args
        self.phase = "BASELINE"
        self.baseline = None
        self.last_hb = None
        self.boot = None
        self.origin_us = None
        self.window = None
        self.report_path = None
        self.expected = dict(STREAMS)
        self.report = dict(started_utc=dt.datetime.now(dt.timezone.utc).isoformat(),
            scope="CAN observation of an operator-performed power cycle",
            power_interruption_confirmed_by_tool=False,
            note="A boot_id change proves restart, not its cause. Operator confirmation is separate.",
            boot_changes=[], heartbeat_gaps=[], superseded_runs=[], passed=False)
        callback = self.c.adapter.callback

        def observe(line):
            callback(line)
            if self.a.observed:
                record = self.a.observed[-1]
                self.a.observed.clear()
                self.on_record(record)
        self.c.adapter.callback = observe

    def on_record(self, record):
        now = record["received_us"]
        if record["name"] == "HEARTBEAT":
            previous = self.last_hb
            if previous:
                gap = (now - previous["received_us"]) / 1e6
                self.report["max_heartbeat_interval_s"] = max(gap, self.report.get("max_heartbeat_interval_s", 0))
                if gap > .5:
                    self.report["heartbeat_gaps"].append(dict(duration_s=gap,
                        before=previous, after=record, interpretation="heartbeat observation gap only"))
            self.last_hb = record
            if self.phase in ("WAITING", "STARTUP", "STABLE") and record["boot_id"] != self.boot:
                if self.window:
                    self.report["superseded_runs"].append(dict(boot_id=self.boot, phase=self.phase,
                        startup=self.report.pop("startup", None),
                        unfinished=self.window.summary(self.c, now, self.expected)))
                self.report["boot_changes"].append(dict(before=self.boot, after=record["boot_id"],
                    first_heartbeat=record, heartbeat_gap_s=(now - previous["received_us"]) / 1e6 if previous else None))
                self.boot = record["boot_id"]
                self.origin_us = now
                self.phase = "STARTUP"
                self.window = Window(self.c, now)
                print(f"RESTART boot_id={self.boot}; observing 5 s startup and {self.args.post - 5:g} s stable window", flush=True)
        self.advance(now)
        if self.phase in ("STARTUP", "STABLE"):
            self.window.add(record)

    def advance(self, now):
        if self.phase == "STARTUP" and now >= self.origin_us + 5_000_000:
            self.report["startup"] = self.window.summary(self.c, now, self.expected)
            self.window = Window(self.c, now)
            self.phase = "STABLE"

    def checkpoint(self):
        now = time.monotonic_ns() // 1000
        status = dict(phase=self.phase, boot_id=self.boot,
            updated_utc=dt.datetime.now(dt.timezone.utc).isoformat(),
            heartbeat_silent_s=(now - self.last_hb["received_us"]) / 1e6 if self.last_hb else None,
            observed_restarts=len(self.report["boot_changes"]),
            post_restart_elapsed_s=(now - self.origin_us) / 1e6 if self.origin_us else None)
        for name, operation in (("status", lambda: save_json(self.args.out / "status.json", status)),
                                ("client", self.c.checkpoint)):
            try:
                operation()
            except Exception as exc:
                errors = self.report.setdefault("checkpoint_errors", {})
                error = errors.setdefault(name, dict(count=0))
                error.update(count=error["count"] + 1, last_error=f"{type(exc).__name__}: {exc}",
                             last_utc=dt.datetime.now(dt.timezone.utc).isoformat())
                if error["count"] == 1:
                    print(f"CHECKPOINT_DEFERRED {name}: {error['last_error']}; CAN capture continues", flush=True)

    def run(self):
        self.c.open()
        self.baseline = self.a.snapshot()
        self.report["baseline"] = self.baseline
        self.report["initial_stop"] = self.c.stop_and_wait()["HEARTBEAT"]
        self.boot = self.baseline["identity"]["boot_id"]
        if self.last_hb["boot_id"] != self.boot:
            raise RuntimeError("Board restarted while taking baseline; rerun after it stabilizes")
        cfg = self.baseline["config"]
        for name, key in (("IMU", 1), ("FT", 2), ("TACT1", 3), ("TACT2", 4), ("MOTOR_STATE", 7)):
            self.expected[name] = cfg[str(key)]["value0"] / 1000
        self.phase = "WAITING"
        self.checkpoint()
        print(f"ARMED boot_id={self.boot}; waiting up to {self.args.wait:g} s for manual power cycle", flush=True)
        deadline = time.monotonic() + self.args.wait
        next_checkpoint = time.monotonic() + 1
        while True:
            self.c.poll()
            now = time.monotonic()
            stamp = time.monotonic_ns() // 1000
            self.advance(stamp)
            if now >= next_checkpoint:
                self.checkpoint()
                next_checkpoint = now + 1
            if self.origin_us is None and now >= deadline:
                self.report["outcome"] = "NO_RESTART_OBSERVED"
                return
            if self.phase == "STABLE" and stamp - self.window.start_us >= (self.args.post - 5) * 1e6:
                self.report["stable"] = self.window.summary(self.c, stamp, self.expected)
                break
        self.phase = "VERIFYING"
        self.report["configuration_retention"] = dict(status="FAIL")
        try:
            self.report["configuration_retention"] = dict(status="PASS", evidence=self.a.verify_restore(self.baseline))
        except Exception as exc:
            self.report["configuration_retention"]["error"] = f"{type(exc).__name__}: {exc}"
        self.report["diagnostics"] = {
            f"0x{key:04X}": self.c.read_config(key)
            for key in (*range(0x100, 0x10a), *range(0x110, 0x11a),
                        *range(0x1d0, 0x1da), *range(0x1e0, 0x1ea),
                        *range(0x200, 0x20a), *range(0x210, 0x21a),
                        0x30, 0x300, 0x301, 0x320, 0x321)}
        self.report["source_startup"] = {
            str(index): dict(stage=(value := self.report["diagnostics"][f"0x{0x200 + index:04X}"]["value0"]) & 255,
                retries=(value >> 8) & 255, error=value >> 16,
                observed_input_mHz=self.report["diagnostics"][f"0x{0x210 + index:04X}"]["value0"])
            for index in range(10)}
        self.report["final_identity"] = self.c.identity()
        self.report["final_heartbeat"] = self.last_hb
        self.report["outcome"] = "RESTART_CAPTURE_COMPLETE"
        self.report["passed"] = bool(self.report["stable"]["all_streams_pass"] and
            self.report["configuration_retention"]["status"] == "PASS" and
            self.report["final_identity"]["boot_id"] == self.boot)

    def finish(self):
        if self.window and "stable" not in self.report:
            self.report["partial_window"] = self.window.summary(self.c, time.monotonic_ns() // 1000, self.expected)
        try:
            self.report["final_stop"] = self.c.stop_and_wait()["HEARTBEAT"]
            if self.report["final_stop"]["boot_id"] != self.boot:
                self.report["passed"] = False
                self.report["final_restart_warning"] = "boot_id changed after the measured window"
        except Exception as exc:
            self.report["final_stop_error"] = f"{type(exc).__name__}: {exc}"
            self.report["passed"] = False
        self.report["errors"] = list(self.c.errors)
        self.phase = "FINISHED"
        try:
            self.checkpoint()
        finally:
            try:
                self.c.close()
            except Exception as exc:
                self.report["close_error"] = f"{type(exc).__name__}: {exc}"
                self.report["passed"] = False
            self.report["finished_utc"] = dt.datetime.now(dt.timezone.utc).isoformat()
            self.report_path = write_final_report(self.args.out, self.report)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM6")
    parser.add_argument("--node", type=int, default=1)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--wait", type=float, default=300, help="Seconds to wait for first changed boot_id")
    parser.add_argument("--post", type=float, default=35, help="At least 35 s; first 5 s are startup")
    args = parser.parse_args(argv)
    if args.wait <= 0 or args.post < 35:
        parser.error("--wait must be positive and --post must be at least 35")
    if args.out.exists():
        parser.error("--out must be a new directory")
    watch = None
    report = None
    report_path = None
    try:
        client = Client(args.port, args.node, args.out)
        watch = Watch(client, Acceptance(client, args.out), args)
        watch.run()
    except BaseException as exc:
        if watch:
            watch.report.update(outcome="CAPTURE_FAILED", passed=False, error=f"{type(exc).__name__}: {exc}")
        else:
            args.out.mkdir(parents=True, exist_ok=True)
            report = dict(passed=False, outcome="OPEN_FAILED", error=f"{type(exc).__name__}: {exc}")
            report_path = write_final_report(args.out, report)
        print(f"FAILED: {type(exc).__name__}: {exc}", flush=True)
    finally:
        if watch:
            watch.finish()
            report, report_path = watch.report, watch.report_path
    print(json.dumps(dict(outcome=report["outcome"], passed=report["passed"],
                         report=str(report_path) if report_path else None)), flush=True)
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
