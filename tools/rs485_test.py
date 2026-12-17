"""Verify COM -> board UART2 -> COM with CRC32, nonces and J-Link counters.

Requires the sensors RAM firmware and tools/monitor.py on Tcl port 6666.
The board's transformed H485 reply cannot be satisfied by a USB adapter echo.
"""
import argparse
import datetime as dt
import json
from pathlib import Path
import re
import secrets
import socket
import statistics
import struct
import subprocess
import sys
import time
import zlib

# Support the SDK isolated Python interpreter.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import DEFAULT_SDK, ROOT, RttReader


def frame(magic, seq, nonce):
    body = struct.pack('<4sII', magic, seq, nonce)
    return body + struct.pack('<I', zlib.crc32(body))


class Board:
    def __init__(self, port):
        nm = DEFAULT_SDK / 'toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe'
        elf = ROOT / 'build/sensors/output/demo.elf'
        symbols = subprocess.check_output([str(nm), '-n', str(elf)], text=True)
        def address(name):
            found = re.search(r'^([0-9a-fA-F]+)\s+[BbDd]\s+' + name + '$', symbols, re.M)
            if not found:
                raise ValueError('Firmware missing ' + name + '; rebuild the sensors application')
            return int(found[1], 16)
        self.address = address('rs485_test_diag')
        header = (ROOT / 'src/sensors/rs485_test.h').read_text(encoding='utf-8')
        body = re.sub(r'/\*.*?\*/', '', header.split('typedef struct {', 1)[1].split('}', 1)[0], flags=re.S)
        self.fields = []
        for declaration in body.split(';'):
            for name in declaration.replace('uint32_t', '').strip().split(','):
                name = name.strip()
                if name:
                    if not re.fullmatch(r'\w+', name):
                        raise ValueError('Unexpected diagnostic declaration: ' + name)
                    self.fields.append(name)
        self.sock = socket.create_connection(('127.0.0.1', port), timeout=10)
        self.reader = RttReader(self.sock, address('_SEGGER_RTT'))
        if self.reader.command('hpm6264.cpu0 curstate') != 'running':
            raise RuntimeError('CPU is not running')
        data = self.snapshot()
        if (data['magic'] != 0x52343835 or data['version'] != 1
                or data['size_bytes'] != len(self.fields)*4 or data['init_result'] != 0):
            raise ValueError('RS485 diagnostic layout/init mismatch: ' + repr(data))

    def snapshot(self):
        # Called only before traffic or after the final response + 50ms silence.
        # The firmware heartbeat changes every service call, so full-structure
        # seqlock reads can starve. Require two identical reads of every stable
        # configuration/counter/DE field; timing/heartbeat fields are non-atomic.
        volatile = {'snapshot_seq', 'service_calls', 'now_lo', 'now_hi', 'last_lsr', 'rx_pin_level'}
        deadline = time.monotonic() + 5
        prior = None
        while time.monotonic() < deadline:
            data = dict(zip(self.fields, self.reader.read_words(self.address, len(self.fields))))
            stable = {key: value for key, value in data.items() if key not in volatile}
            if stable == prior:
                return data
            prior = stable
            time.sleep(0.002)
        raise TimeoutError('RS485 counters did not stabilize without host traffic')

    def close(self):
        self.sock.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True)
    parser.add_argument('--baud', type=int, default=115200)
    parser.add_argument('--count', type=int, default=500)
    parser.add_argument('--timeout', type=float, default=0.3)
    parser.add_argument('--tcl-port', type=int, default=6666)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    try:
        import serial
        from serial.tools import list_ports
    except ImportError as exc:
        parser.error(f"Missing PC dependency: {exc}. Install tools/requirements.txt with a full Python interpreter.")
    if not 1 <= args.count <= 100000 or not 0.02 <= args.timeout <= 5:
        parser.error('Invalid count/timeout')
    args.out.mkdir(parents=True, exist_ok=False)
    result = {'port': args.port, 'baud': args.baud, 'format': '8N1, no flow control',
              'started': dt.datetime.now().astimezone().isoformat(), 'requested': args.count,
              'adapter': [vars(p) for p in list_ports.comports() if p.device.upper() == args.port.upper()],
              'scope': 'PC USB-RS485 -> board UART2 -> PC; excludes local echo',
              'snapshot_method': 'two identical quiescent reads of all stable fields; heartbeat/time/status not atomic',
              'matched': 0, 'timeouts': 0, 'invalid_replies': 0, 'local_echoes': 0,
              'stray_bytes': 0, 'attempted': 0, 'passed': False}
    board = None
    try:
        board = Board(args.tcl_port)
        before = board.snapshot()
        result['board_before'] = before
        if before['baud'] != args.baud:
            raise ValueError('Host and firmware baud mismatch')
        with serial.Serial(args.port, args.baud, timeout=0.005, write_timeout=1,
                           rtscts=False, dsrdtr=False) as connection, \
             (args.out / 'transactions.jsonl').open('w', encoding='utf-8') as records:
            connection.reset_input_buffer()
            seq0 = secrets.randbits(32)
            latencies = []
            begin = time.perf_counter()
            consecutive_failures = 0
            for index in range(args.count):
                # Anything still queued before the next request is unsolicited.
                leftover = connection.read(connection.in_waiting)
                result['stray_bytes'] += len(leftover)
                seq, nonce = (seq0 + index) & 0xffffffff, secrets.randbits(32)
                request = frame(b'R485', seq, nonce)
                expected = frame(b'H485', seq, nonce ^ 0xA5C39E71)
                started = time.perf_counter()
                connection.write(request)
                connection.flush()
                result['attempted'] += 1
                data = bytearray()
                matched = False
                while time.perf_counter() - started < args.timeout:
                    data.extend(connection.read(connection.in_waiting or 1))
                    while len(data) >= 16:
                        candidate = bytes(data[:16])
                        if candidate == request:
                            result['local_echoes'] += 1
                            del data[:16]
                        elif candidate[:4] == b'H485':
                            del data[:16]
                            if candidate == expected:
                                matched = True
                                break
                            result['invalid_replies'] += 1
                        else:
                            del data[0]
                            result['stray_bytes'] += 1
                    if matched:
                        break
                latency = (time.perf_counter() - started)*1000
                # Do not silently discard a short suffix or bytes following a
                # valid reply in the same USB read.
                result['stray_bytes'] += len(data)
                record = {'index': index, 'sequence': seq, 'nonce': nonce,
                          'matched': matched, 'roundtrip_ms': latency}
                if index < 3 or not matched or data or leftover:
                    record.update(request_hex=request.hex(), expected_hex=expected.hex(),
                                  remaining_hex=data.hex(), before_request_hex=leftover.hex())
                records.write(json.dumps(record) + '\n')
                if matched:
                    result['matched'] += 1
                    latencies.append(latency)
                    consecutive_failures = 0
                else:
                    result['timeouts'] += 1
                    consecutive_failures += 1
                    connection.reset_input_buffer()
                if consecutive_failures >= 5:
                    result['early_stop'] = 'five consecutive requests without a valid reply'
                    break
            elapsed = time.perf_counter() - begin
            result['elapsed_s'] = elapsed
            result['roundtrips_per_s'] = result['matched']/elapsed
            if latencies:
                ordered = sorted(latencies)
                result['roundtrip_ms'] = {'min': min(ordered), 'median': statistics.median(ordered),
                                          'p99': ordered[min(len(ordered)-1, int(len(ordered)*0.99))],
                                          'max': max(ordered)}
            quiet_until = time.monotonic() + 0.05
            while time.monotonic() < quiet_until:
                result['stray_bytes'] += len(connection.read(connection.in_waiting or 1))
            result['stray_bytes'] += len(connection.read(connection.in_waiting))
            after = board.snapshot()
            result['board_after'] = after
            result['board_delta'] = {key: (after[key]-value) & 0xffffffff for key, value in before.items()
                                     if key in after}
            delta = result['board_delta']
            error_fields = ['crc_errors', 'partial_timeouts', 'overrun', 'parity', 'framing',
                            'breaks', 'tx_timeouts', 'rx_discarded', 'rx_error_bytes', 'fifo_error_events']
            result['passed'] = (result['matched'] == args.count and not result['timeouts']
                                and not result['invalid_replies'] and not result['stray_bytes']
                                and delta['rx_valid'] == args.count and delta['tx_frames'] == args.count
                                and delta['rx_bytes'] == 16*args.count and delta['tx_bytes'] == 16*args.count
                                and all(delta[key] == 0 for key in error_fields)
                                and after['de_level'] == after['de_output'] == after['partial_length'] == 0)
    except Exception as exc:
        result['error'] = str(exc)
    finally:
        if board:
            board.close()
        (args.out / 'summary.json').write_text(json.dumps(result, ensure_ascii=False, indent=2, default=str), encoding='utf-8')
    print(json.dumps(result, ensure_ascii=False, indent=2, default=str), flush=True)
    return 0 if result['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
