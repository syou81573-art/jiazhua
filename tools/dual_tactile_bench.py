"""Benchmark U7/U9 shared SPI through the running version-6 RAM firmware.

Keeps vendor inter-transaction delays, does not alter the sensors, and only
writes the firmware's explicit runtime request/command fields. CAN services
continue. Each finite stage pauses tactile acquisition before reading results.
"""
import argparse
import json
from pathlib import Path
import re
import socket
import subprocess
import sys
import time

# Support the SDK isolated Python interpreter.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import DEFAULT_SDK, ROOT, RttReader

CS_MASK = (7 << 17) | (7 << 22)


class DualControl:
    def __init__(self, port):
        nm = DEFAULT_SDK / 'toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe'
        symbols = subprocess.check_output([str(nm), '-n', str(ROOT / 'build/sensors/output/demo.elf')], text=True)
        def address(name):
            match = re.search(r'^([0-9a-fA-F]+)\s+[BbDd]\s+' + name + '$', symbols, re.M)
            if not match:
                raise ValueError(f'No symbol {name}')
            return int(match[1], 16)
        header = (ROOT / 'src/sensors/dual_tactile.h').read_text(encoding='utf-8')
        body = re.sub(r'/\*.*?\*/', '', header.split('typedef struct {', 1)[1].split('}', 1)[0], flags=re.S)
        self.fields = []
        for declaration in body.split(';'):
            for variable in declaration.replace('uint32_t', '').strip().split(','):
                if not variable.strip():
                    continue
                match = re.fullmatch(r'(\w+)(?:\[(\d+)\])?', variable.strip())
                if not match:
                    raise ValueError(f'Unexpected diagnostic field: {variable}')
                self.fields.extend([f'{match[1]}[{i}]' for i in range(int(match[2]))] if match[2] else [match[1]])
        self.offset = {name: index*4 for index, name in enumerate(self.fields)}
        self.address = address('dual_tactile_diag')
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=10)
        self.reader = RttReader(self.socket, address('_SEGGER_RTT'))
        if self.reader.read_words(address('gripper_diag'), 2) != [0x47535049, 6]:
            raise ValueError('Expected running dual tactile firmware version 6')
        if self.reader.read_words(self.address, 3) != [0x44544143, 2, len(self.fields)*4]:
            raise ValueError('Dual tactile diagnostic layout mismatch')

    def get(self, name):
        return self.reader.read_words(self.address + self.offset[name], 1)[0]

    def write(self, name, value):
        if not name.startswith('request_') and name != 'command':
            raise ValueError('Only explicit runtime control fields may be written')
        answer = self.reader.command(f'write_memory 0x{self.address + self.offset[name]:x} 32 {{{int(value)}}}')
        if answer:
            raise RuntimeError(answer)

    def pause(self):
        self.write('command', 2)
        deadline = time.monotonic() + 5
        while self.get('command') or self.get('phase') == 3:
            if time.monotonic() > deadline:
                raise TimeoutError('Tactile pause not acknowledged')
            time.sleep(0.02)

    def start(self, divisor, mode, pair_hz, duration_ms, points):
        self.pause()
        generation = self.get('generation')
        for name, value in {'request_divisor': divisor, 'request_mode': mode,
                            'request_pair_hz': pair_hz, 'request_duration_ms': duration_ms,
                            'request_points[0]': points[0], 'request_points[1]': points[1]}.items():
            self.write(name, value)
        self.write('command', 1)
        deadline = time.monotonic() + 5
        while self.get('generation') == generation:
            if (self.get('phase') == 4 and self.get('command') == 0) or time.monotonic() > deadline:
                raise RuntimeError(f'Configuration failed: {self.get("config_result")}')
            time.sleep(0.02)

    def snapshot(self):
        if self.get('phase') not in (2, 4):
            raise RuntimeError('Snapshot requires paused tactile acquisition')
        words = self.reader.read_words(self.address, len(self.fields))
        data = dict(zip(self.fields, words))
        response = [[data.pop(f'last_response[{720*port+i}]') for i in range(720)] for port in range(2)]
        points = [[data.pop(f'latest_points[{717*port+i}]') for i in range(717)] for port in range(2)]
        first_crc = [[data.pop(f'first_crc_response[{720*port+i}]') for i in range(720)] for port in range(2)]
        data['raw_response_hex'] = [bytes(response[p][:data[f'response_length[{p}]']]).hex() for p in range(2)]
        data['points_hex'] = [bytes(points[p][:data[f'points[{p}]']*3]).hex() for p in range(2)]
        data['first_crc_response_hex'] = [bytes(first_crc[p][:data[f'first_crc_response_length[{p}]']]).hex() for p in range(2)]
        data['cpu_state'] = self.reader.command('hpm6264.cpu0 curstate')
        return data

    def close(self):
        self.socket.close()


def assess(data):
    elapsed = data['elapsed_us'] / 1e6
    result = {'spi_hz': data['spi_hz'], 'divisor': data['request_divisor'],
              'mode': 'resultant_and_all_points' if data['mode'] else 'resultant_only',
              'duration_s': elapsed, 'ports': {}, 'passed': data['phase'] == 2 and data['config_result'] == 0,
              'pass_scope': 'transport CRC/CS/IO only; not physical force response or correct sensor point count'}
    for port, name in enumerate(('U7', 'U9')):
        selected = CS_MASK & ~(1 << (22 if port == 0 else 19))
        ok_cs = ((data[f'selected_input[{port}]'] & CS_MASK) == selected and
                 (data[f'selected_output[{port}]'] & CS_MASK) == selected and
                 (data[f'idle_input[{port}]'] & CS_MASK) == CS_MASK and
                 (data[f'idle_output[{port}]'] & CS_MASK) == CS_MASK)
        values = {key: data[f'{key}[{port}]'] for key in ('attempts', 'valid', 'errors', 'crc_errors',
                   'io_errors', 'cs_errors', 'changes', 'transaction_us_min', 'transaction_us_max')}
        values['valid_reads_per_s'] = values['valid'] / elapsed if elapsed else 0
        values['chip_select_verified'] = ok_cs
        values['passed'] = values['attempts'] > 0 and values['valid'] == values['attempts'] and not values['errors'] and ok_cs
        if data.get(f'first_crc_response_length[{port}]', 0):
            values['first_crc_error'] = {
                'register': data[f'first_crc_reg[{port}]'],
                'requested_bytes': data[f'first_crc_length[{port}]'],
                'elapsed_us': data[f'first_crc_elapsed_us[{port}]'],
                'response_hex': data['first_crc_response_hex'][port],
            }
        if data['mode']:
            payload = bytes.fromhex(data['points_hex'][port])
            run = 1
            for index in range(len(payload)-1, 0, -1):
                if payload[index] != ((payload[index-1] + 1) & 255):
                    break
                run += 1
            values['all_point_bytes_zero'] = not any(payload)
            if run >= 32:
                values['data_warning'] = {'kind': 'incrementing_byte_tail_not_validated_as_measurements',
                                          'offset': len(payload)-run, 'length': run,
                                          'first_suspect_point_1based': (len(payload)-run)//3+1}
        result['ports'][name] = values
        result['passed'] = result['passed'] and values['passed']
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--divisors', default='80,40,20,16,14,12,10,8,6,4,2', help='80MHz/even divisor; ascending speed')
    parser.add_argument('--modes', default='0,1', help='0: 3-byte resultant; 1: resultant + all points')
    parser.add_argument('--duration-ms', type=int, default=5000, help='Finite stage length, 100..900000 ms')
    parser.add_argument('--pair-hz', type=int, default=0, help='0 removes application rate limiting')
    parser.add_argument('--points', type=int, default=116)
    parser.add_argument('--u7-points', type=int, help='Override U7 only; use verified sensor specification')
    parser.add_argument('--u9-points', type=int, help='Override U9 only; use verified sensor specification')
    parser.add_argument('--tcl-port', type=int, default=6666)
    parser.add_argument('--run', action='store_true', help='Apply the first requested setting continuously, without a finite test')
    parser.add_argument('--stop-on-error', action='store_true', help='Pause and preserve first-error evidence as soon as either port reports an error')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    divisors = [int(x) for x in args.divisors.split(',')]
    modes = [int(x) for x in args.modes.split(',')]
    points = [args.u7_points if args.u7_points is not None else args.points,
              args.u9_points if args.u9_points is not None else args.points]
    if any(d < 2 or d > 510 or d % 2 for d in divisors) or any(m not in (0, 1) for m in modes):
        parser.error('Even divisors 2..510 and modes 0/1 required')
    if not all(1 <= count <= 239 for count in points) or not 0 <= args.pair_hz <= 10000 or not 100 <= args.duration_ms <= 900000:
        parser.error('Invalid points/rate/duration')
    args.out.mkdir(parents=True, exist_ok=False)
    summary = {'stages': [], 'sampling_note': 'Successful register reads are not necessarily fresh sensor samples.',
               'vendor_timing_preserved_us': [8,25,25,8], 'point_counts': points, 'flash_written': False,
               'requested_duration_ms': args.duration_ms,
               'finite_stop_control': 'firmware' if args.duration_ms <= 60000 else 'host_pause_using_firmware_elapsed_us'}
    control = None
    try:
        control = DualControl(args.tcl_port)
        if args.run:
            control.start(divisors[0], modes[0], args.pair_hz, 0, points)
            summary['running'] = {'spi_hz': control.get('spi_hz'), 'mode': modes[0], 'pair_hz': args.pair_hz}
            print(json.dumps(summary['running']), flush=True)
            return 0
        for mode in modes:
            for divisor in divisors:
                # Version 6 firmware accepts at most 60000 ms. Longer tests use
                # its continuous mode and pause at the measured elapsed time;
                # the snapshot retains the actual interval, including RPC delay.
                firmware_duration = args.duration_ms if args.duration_ms <= 60000 else 0
                control.start(divisor, mode, args.pair_hz, firmware_duration, points)
                deadline = time.monotonic() + args.duration_ms/1000 + 10
                stopped_on_error = False
                while control.get('phase') == 3:
                    if args.stop_on_error and (control.get('errors[0]') or control.get('errors[1]')):
                        control.pause()
                        stopped_on_error = True
                        break
                    if not firmware_duration and control.get('elapsed_us') >= args.duration_ms * 1000:
                        control.pause()
                        break
                    if time.monotonic() > deadline:
                        raise TimeoutError('Finite stage did not finish')
                    time.sleep(0.1)
                data = control.snapshot()
                filename = f'mode{mode}_div{divisor}.json'
                (args.out / filename).write_text(json.dumps(data, indent=2), encoding='utf-8')
                result = assess(data)
                result['stopped_on_error'] = stopped_on_error
                result['snapshot'] = filename
                summary['stages'].append(result)
                print(json.dumps(result), flush=True)
                (args.out / 'summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
                if not result['passed']:
                    break  # Do not accelerate past a failed setting.
        return 0 if summary['stages'] and all(any(s['passed'] and s['mode'] == name for s in summary['stages'])
            for name in ('resultant_only' if m == 0 else 'resultant_and_all_points' for m in modes)) else 1
    except Exception as exc:
        summary['error'] = str(exc)
        print('ERROR:', exc, flush=True)
        return 1
    finally:
        if control:
            if not args.run:
                try:
                    control.start(80, 1, 100, 0, points)
                    summary['restored'] = '1MHz, full data, 100 read pairs/s'
                except Exception as exc:
                    summary['restore_error'] = str(exc)
            control.close()
        (args.out / 'summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')


if __name__ == '__main__':
    raise SystemExit(main())
