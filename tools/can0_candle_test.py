"""Bounded classic-CAN 1-Mbit/s request/reply test, excluding USB TX echoes.

Requires the gripper sensors RAM firmware. Uses IDs 0x6A0 -> 0x6A1,
eight bytes: little-endian uint32 sequence and its bitwise complement.
No device firmware update or persistent CAN settings are performed.
"""
import argparse
from collections import Counter
import datetime as dt
import json
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import threading
import time

# Support the SDK isolated Python interpreter. Hardware dependencies load after --help.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import ROOT, DEFAULT_SDK, RttReader

REQUEST, RESPONSE = 0x6A0, 0x6A1


def hpm_snapshot(tcl_port, elf):
    """Read RAM counters while CAN0 test traffic is idle; never halt the CPU."""
    nm = DEFAULT_SDK / 'toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe'
    symbols = subprocess.check_output([str(nm), '-n', str(elf)], text=True)
    def address(name):
        match = re.search(r'^([0-9a-fA-F]+)\s+[BbDd]\s+' + re.escape(name) + '$', symbols, re.M)
        if not match:
            raise RuntimeError(f'Missing firmware symbol: {name}')
        return int(match[1], 16)
    header = (ROOT / 'src/sensors/can0_test.h').read_text(encoding='utf-8')
    fields = []
    for declaration in header.split('typedef struct {', 1)[1].split('}', 1)[0].split(';'):
        for variable in re.sub(r'\b(?:u?int32_t)\b', '', declaration).strip().split(','):
            if not variable.strip():
                continue
            match = re.fullmatch(r'(\w+)(?:\[(\d+)\])?', variable.strip())
            if not match:
                raise RuntimeError('CAN0 diagnostic layout is not a uint32-only structure')
            fields.extend([f'{match[1]}[{i}]' for i in range(int(match[2]))] if match[2] else [match[1]])
    with socket.create_connection(('127.0.0.1', tcl_port), timeout=10) as sock:
        reader = RttReader(sock, address('_SEGGER_RTT'))
        values = dict(zip(fields, reader.read_words(address('can0_test_diag'), len(fields))))
        values['cpu_state'] = reader.command('hpm6264.cpu0 curstate')
    if values['magic'] != 0x43414E30 or values['version'] != 1 or values['size_bytes'] != len(fields)*4:
        raise RuntimeError('CAN0 diagnostic version/layout does not match')
    if values['init_result'] or values['cpu_state'] != 'running':
        raise RuntimeError('CAN0 is not initialized with a running CPU')
    values['snapshot_note'] = 'Read while running with no test traffic; time/service fields are not atomic.'
    return values


class Receiver:
    def __init__(self, device):
        self.device = device
        self.condition = threading.Condition()
        self.stop = threading.Event()
        self.sent = {}
        self.received = {}
        self.counts = Counter()
        self.error_examples = []
        self.fatal = None
        self.thread = threading.Thread(target=self.run, daemon=True)

    def run(self):
        while not self.stop.is_set():
            try:
                raw = self.device.gs_usb.read(0x81, 24, timeout=50)
            except usb.core.USBTimeoutError:
                continue
            except Exception as exc:
                with self.condition:
                    self.fatal = str(exc)
                    self.condition.notify_all()
                return
            now = time.perf_counter()
            frame = GsUsbFrame()
            try:
                GsUsbFrame.unpack_into(frame, raw, True)
            except Exception:
                with self.condition:
                    self.counts['malformed_usb_frames'] += 1
                continue
            with self.condition:
                if frame.flags & 1:
                    self.counts['adapter_overflow_flags'] += 1
                if frame.is_error_frame:
                    self.counts['can_error_frames'] += 1
                    if len(self.error_examples) < 16:
                        self.error_examples.append({'can_id': hex(frame.can_id), 'data': frame.data,
                                                    'timestamp_us': frame.timestamp_us})
                elif frame.echo_id != GS_USB_NONE_ECHO_ID:
                    # candleLight's USB echo alone does not prove delivery/ACK.
                    self.counts['usb_tx_echoes'] += 1
                elif (frame.can_id != RESPONSE or frame.can_dlc != 8 or
                      frame.is_extended_id or frame.is_remote_frame):
                    self.counts['unexpected_bus_frames'] += 1
                else:
                    seq, inverse = struct.unpack('<II', bytes(frame.data))
                    if inverse != (seq ^ 0xFFFFFFFF) or seq not in self.sent:
                        self.counts['bad_response_payload'] += 1
                    elif seq in self.received:
                        self.counts['duplicate_responses'] += 1
                    else:
                        self.received[seq] = (now, frame.timestamp_us)
                self.condition.notify_all()

    def stage(self, first_sequence, seconds, target_hz, window):
        start = time.perf_counter()
        next_send, sequence = start, first_sequence
        with self.condition:
            counters_before = self.counts.copy()
        while time.perf_counter() - start < seconds:
            with self.condition:
                if self.fatal:
                    raise RuntimeError(self.fatal)
                outstanding = len(self.sent) - len(self.received)
                if outstanding >= window:
                    self.condition.wait(0.01)
                    continue
            now = time.perf_counter()
            if target_hz and now < next_send:
                time.sleep(min(next_send - now, 0.01))
                continue
            frame = GsUsbFrame(REQUEST, list(struct.pack('<II', sequence, sequence ^ 0xFFFFFFFF)))
            frame.echo_id = sequence & 0x7FFFFFFF
            with self.condition:
                self.sent[sequence] = time.perf_counter()
            # Exactly one CAN frame per USB transfer; bounded USB timeout.
            self.device.gs_usb.write(0x02, frame.pack(True), timeout=500)
            sequence += 1
            if target_hz:
                next_send = max(next_send + 1.0 / target_hz, time.perf_counter() - 1.0 / target_hz)
        send_finished = time.perf_counter()
        with self.condition:
            deadline = send_finished + 2.0
            while any(seq not in self.received for seq in range(first_sequence, sequence)):
                remaining = deadline - time.perf_counter()
                if remaining <= 0 or self.fatal:
                    break
                self.condition.wait(min(remaining, 0.05))
            ids = list(range(first_sequence, sequence))
            matched = [seq for seq in ids if seq in self.received]
            missing = [seq for seq in ids if seq not in self.received]
            latencies = sorted((self.received[seq][0] - self.sent[seq]) * 1000 for seq in matched)
            counters = dict(self.counts - counters_before)
        elapsed = send_finished - start
        result = {
            'target_requests_hz': target_hz or 'maximum_with_bounded_window',
            'window': window, 'send_duration_s': elapsed,
            'sent': len(ids), 'matched_external_responses': len(matched),
            'missing': len(missing), 'missing_sequences': missing[:32],
            'requests_per_s': len(ids) / elapsed,
            'successful_roundtrips_per_s': len(matched) / elapsed,
            'both_directions_frames_per_s': 2 * len(matched) / elapsed,
            'latency_ms_median': latencies[len(latencies)//2] if latencies else None,
            'latency_ms_p99': latencies[min(len(latencies)-1, int(len(latencies)*0.99))] if latencies else None,
            'counters': counters,
            'passed': bool(ids) and not missing and not self.fatal and not any(
                count for name, count in counters.items() if name != 'usb_tx_echoes')}
        return result, sequence


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', default='0029001B4148570D20343133')
    parser.add_argument('--rates', default='100,1000,3000,0', help='request rates, 0 means unpaced')
    parser.add_argument('--seconds', type=float, default=8)
    parser.add_argument('--window', type=int, default=16)
    parser.add_argument('--tcl-port', type=int, default=6666, help='Existing J-Link RTT server; read-only RAM checks')
    parser.add_argument('--hpm-elf', type=Path, default=ROOT / 'build/sensors/output/demo.elf',
                        help='Exact ELF matching the currently running RAM firmware')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    global libusb_package, usb, GsUsb, GsUsbFrame, GS_USB_NONE_ECHO_ID, GS_CAN_MODE_HW_TIMESTAMP
    try:
        import libusb_package
        import usb.core
        import usb.util
        from gs_usb.gs_usb import GsUsb
        from gs_usb.gs_usb_frame import GsUsbFrame, GS_USB_NONE_ECHO_ID
        from gs_usb.constants import GS_CAN_MODE_HW_TIMESTAMP
    except ImportError as exc:
        parser.error(f"Missing PC dependency: {exc}. Install tools/requirements.txt with a full Python interpreter.")
    rates = [int(rate) for rate in args.rates.split(',')]
    if not 0 < args.seconds <= 60 or not 1 <= args.window <= 64 or any(rate < 0 for rate in rates):
        parser.error('seconds must be (0,60], window 1..64, rates non-negative')
    args.out.mkdir(parents=True, exist_ok=False)
    summary = {'started': dt.datetime.now().astimezone().isoformat(), 'bitrate': 1000000,
               'frame_format': 'classic CAN, standard ID, DLC 8',
               'request_id': hex(REQUEST), 'response_id': hex(RESPONSE),
               'tx_echo_is_not_a_response': True, 'stages': []}
    receiver = device = None
    exit_code = 1
    try:
        backend = libusb_package.get_libusb1_backend()
        found = list(usb.core.find(find_all=True, custom_match=GsUsb.is_gs_usb_device, backend=backend))
        selected = [dev for dev in found if dev.serial_number == args.serial]
        if len(selected) != 1:
            raise RuntimeError(f'Expected one adapter with serial {args.serial}; found {len(selected)}')
        device = GsUsb(selected[0])
        summary['adapter'] = {'serial': device.serial_number, 'product': device.gs_usb.product,
                              'capability': vars(device.device_capability), 'info': vars(device.device_info)}
        if device.device_capability.fclk_can != 48000000 or not device.device_capability.feature & 0x10:
            raise RuntimeError('This test requires verified 48-MHz timing and hardware timestamp support')
        device.stop()
        # 48MHz / 3 / (1+1+12+2) = 1Mbps; 14/16 = 87.5% sample point.
        device.set_timing(1, 12, 2, 2, 3)
        device.start(flags=GS_CAN_MODE_HW_TIMESTAMP)  # Normal mode; no local loopback.
        summary['adapter_sample_point_percent'] = 87.5
        receiver = Receiver(device)
        receiver.thread.start()
        sequence = 1
        for rate in rates:
            before = hpm_snapshot(args.tcl_port, args.hpm_elf)
            stage, sequence = receiver.stage(sequence, args.seconds, rate, args.window)
            after = hpm_snapshot(args.tcl_port, args.hpm_elf)
            stage['hpm_before'] = before
            stage['hpm_after'] = after
            keys = ('rx_valid', 'tx_queued', 'tx_acked', 'rx_bad', 'rx_read_errors', 'tx_failed',
                    'tx_submit_errors', 'tx_timeout_requests', 'sw_dropped', 'rx_lost_events',
                    'error_events', 'cel_total')
            delta = {key: (after[key] - before[key]) & 0xFFFFFFFF for key in keys}
            stage['hpm_delta'] = delta
            stage['passed'] = stage['passed'] and all(delta[key] == stage['sent'] for key in
                                                     ('rx_valid', 'tx_queued', 'tx_acked')) and not any(
                delta[key] for key in keys[3:]) and not (after['sw_pending'] or after['tx_pending_mask'])
            summary['stages'].append(stage)
            print(json.dumps({key: value for key, value in stage.items() if key not in ('hpm_before', 'hpm_after')}), flush=True)
            (args.out / 'summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
            if not stage['passed']:
                break
        exit_code = 0 if len(summary['stages']) == len(rates) and all(s['passed'] for s in summary['stages']) else 1
    except (Exception, KeyboardInterrupt) as exc:
        summary['error'] = str(exc) or type(exc).__name__
        print('ERROR:', summary['error'], flush=True)
    finally:
        if receiver:
            receiver.stop.set()
            receiver.thread.join(timeout=2)
            summary['adapter_counters'] = dict(receiver.counts)
            summary['can_error_examples'] = receiver.error_examples
            summary['receiver_error'] = receiver.fatal
            if receiver.thread.is_alive() or receiver.fatal:
                exit_code = 1
        if device:
            device.stop()
            usb.util.dispose_resources(device.gs_usb)
        summary['passed_host_test'] = exit_code == 0
        summary['finished'] = dt.datetime.now().astimezone().isoformat()
        (args.out / 'summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())
