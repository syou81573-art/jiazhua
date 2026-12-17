"""Run the TP1 RS-485 six-axis sensor reader and display aligned 1-Hz RTT rows."""
import argparse
import csv
import datetime as dt
import json
import math
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlink_common import (ROOT, DEFAULT_SDK, RttReader, validate_image, free_port,
                          stop_server, jtag_khz, configure_jtag_speed)

HEADER = f"{'#':<5} {'Row':>6} {'Time(s)':>10} {'Fx(N)':>12} {'Fy(N)':>12} {'Fz(N)':>12} {'Mx(N.m)':>12} {'My(N.m)':>12} {'Mz(N.m)':>12} {'Status':>10}"
STATES = {'OK', 'WAIT', 'TIMEOUT', 'CRC', 'UART', 'INVALID', 'EXCEPTION', 'TX_ERROR'}


def parse_sample(line):
    fields = line.split()
    if len(fields) != 10 or fields[0] != 'FT485' or fields[-1] not in STATES:
        raise ValueError('Malformed force sample')
    row, seconds = int(fields[1]), int(fields[2])
    if row < 0 or seconds < 0:
        raise ValueError('Negative row or time')
    if fields[-1] == 'OK':
        values = [float(v) for v in fields[3:9]]
        if not all(math.isfinite(v) for v in values):
            raise ValueError('Nonfinite force value')
    else:
        if fields[3:9] != ['--'] * 6:
            raise ValueError('Failed query must not show stale values')
        values = [None] * 6
    return row, seconds, values, fields[-1]


def symbol(nm, name):
    match = re.search(r'^([0-9a-fA-F]+)\s+\w\s+' + re.escape(name) + r'$', nm, re.M)
    if not match:
        raise ValueError(f'Missing firmware symbol: {name}')
    return int(match[1], 16)


def diagnostic(reader, address):
    words = reader.read_words(address, 38)
    names = ('magic version phase cpu_hz baud station init_result queries valid timeouts '
             'crc_errors uart_errors exceptions tx_errors invalid_values rx_bytes last_length '
             'last_exception dropped_lines de_output last_lsr trap_cause trap_pc trap_value').split()
    result = dict(zip(names, words[:24]))
    raw = struct.pack('<38I', *words)
    result['last_values'] = list(struct.unpack_from('<6f', raw, 96))
    result['last_reply_hex'] = raw[120:120 + min(result['last_length'], 32)].hex(' ')
    return result


def gateway_diagnostic(reader, address):
    words = reader.read_words(address, 74)
    names = ('init_result source_hz nbtp dbtp cccr rx rx_bytes rx_bad rx_lost rx_read_errors '
             'tx_queued tx_acked tx_bytes tx_failed tx_submit_errors tx_timeout queue_full expired '
             'queue_pending queue_max tx_pending error_events bus_off_events cel_peak tec_max rec_max '
             'psr ecr last_error_ir last_error_psr last_rx_id last_rx_flags last_rx_dlc').split()
    result = dict(zip('magic version size phase cpu_hz max_age_us service_calls dropped_lines'.split(), words[:8]))
    result['ports'] = [dict(zip(names, words[8 + p * 33:8 + (p + 1) * 33])) for p in range(2)]
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk-root', type=Path, default=DEFAULT_SDK)
    parser.add_argument('--seconds', type=float, default=0, help='0: run until Ctrl+C or stop file')
    parser.add_argument('--out', type=Path)
    parser.add_argument('--stop-file', type=Path)
    parser.add_argument('--tcl-port', type=int, default=6666)
    parser.add_argument('--jtag-khz', type=jtag_khz, default=14000)
    parser.add_argument('--attach', action='store_true')
    parser.add_argument('--app', choices=('force485', 'gateway'), default='force485')
    args = parser.parse_args(argv)
    if not math.isfinite(args.seconds) or args.seconds < 0:
        parser.error('seconds must be finite and nonnegative')
    if not 1 <= args.tcl_port <= 65535:
        parser.error('invalid Tcl port')
    sdk = args.sdk_root.resolve()
    firmware = ROOT / 'build' / args.app / 'output/demo.bin'
    elf = firmware.with_suffix('.elf')
    validate_image(elf, firmware.read_bytes())
    free_port(args.tcl_port)
    nm_exe = sdk / 'toolchains/rv32imac_zicsr_zifencei_multilib_b_ext-win/bin/riscv32-unknown-elf-nm.exe'
    nm = subprocess.check_output([str(nm_exe), '-n', str(elf)], text=True)
    address, diag_address = symbol(nm, '_SEGGER_RTT'), symbol(nm, 'force485_diag')
    gateway_address = symbol(nm, 'gateway_diag') if args.app == 'gateway' else None
    if not 0x01080000 <= address < 0x010A0000:
        raise ValueError('RTT control block must be in noncacheable AXI SRAM')
    folder = (args.out or ROOT / 'captures' / dt.datetime.now().strftime('force485_%Y%m%d_%H%M%S')).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    base = configure_jtag_speed((ROOT / 'config/jlink.cfg').read_text(encoding='utf-8'), args.jtag_khz)
    base = base.replace('gdb port 3333', 'gdb port disabled').replace('tcl port disabled', f'tcl port {args.tcl_port}')
    base += '\nif {![hpm6264.cpu0 was_examined]} { error "CPU examination failed" }\n'
    if not args.attach:
        base += f'''halt 5000
load_image {{{firmware.as_posix()}}} 0 bin
verify_image {{{firmware.as_posix()}}} 0 bin
echo FORCE485_IMAGE_VERIFIED
resume 0
sleep 300
'''
    base += 'riscv set_mem_access sysbus\nriscv virt2phys_mode off\necho FORCE485_RTT_READY\n'
    cfg = folder / 'jlink-rtt.cfg'
    cfg.write_text(base, encoding='utf-8')
    log_path = folder / 'openocd.log'
    proc = None
    summary = {'pid': os.getpid(), 'started_at': dt.datetime.now().astimezone().isoformat(),
               'transport': 'HPM UART2 RS-485 / J-Link RTT', 'configured_query_hz': 1,
               'configured_print_hz': 1, 'requested_jtag_khz': args.jtag_khz,
               'attach_only': args.attach, 'flash_written': False, 'rows': 0,
               'valid_rows': 0, 'failed_rows': 0, 'malformed_rows': 0,
               'missing_rows': 0, 'bad_time_intervals': 0, 'status_rows': [], 'error': None}
    summary['app'] = args.app
    if gateway_address:
        summary['transport'] = 'CAN0 XT30 <-> CAN1 CN1 / RS485 / J-Link RTT'
        summary['gateway_status_rows'] = []
    previous = None

    def checkpoint():
        (folder / 'summary.json').write_text(json.dumps(summary, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

    print(f'{args.app.upper()}: {"attach" if args.attach else "RAM download + verify"}; logs: {folder}', flush=True)
    checkpoint()
    try:
        with log_path.open('w', encoding='utf-8') as debug_log:
            proc = subprocess.Popen([str(sdk / 'tools/openocd/openocd.exe'),
                '-s', str(sdk / 'hpm_sdk/boards/openocd'), '-s', str(sdk / 'tools/openocd/tcl'),
                '-f', str(cfg)], cwd=ROOT, stdout=debug_log, stderr=subprocess.STDOUT,
                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            started = time.monotonic()
            while 'FORCE485_RTT_READY' not in log_path.read_text(encoding='utf-8', errors='replace'):
                if proc.poll() is not None:
                    raise RuntimeError('OpenOCD exited; inspect openocd.log')
                if time.monotonic() - started > 90:
                    raise TimeoutError('OpenOCD startup timed out')
                time.sleep(0.1)
            startup = log_path.read_text(encoding='utf-8', errors='replace')
            if 'Error:' in startup:
                raise RuntimeError('OpenOCD reported a connection or download error; inspect log')
            summary['ram_image_verified'] = 'FORCE485_IMAGE_VERIFIED' in startup
            with socket.create_connection(('127.0.0.1', args.tcl_port), timeout=3) as client, \
                    (folder / 'force485.txt').open('w', encoding='utf-8') as raw, \
                    (folder / 'force485.csv').open('w', encoding='utf-8', newline='') as csv_file:
                reader = RttReader(client, address)
                initial = diagnostic(reader, diag_address)
                if (initial['magic'], initial['version'], initial['phase'], initial['init_result']) != (0x46343835, 1, 2, 0):
                    raise RuntimeError(f'Unexpected force firmware or UART initialization failure: {initial}')
                summary['initial_diagnostic'] = initial
                if gateway_address:
                    gw = gateway_diagnostic(reader, gateway_address)
                    summary['initial_gateway'] = gw
                    if (gw['magic'], gw['version'], gw['size'], gw['phase']) != (0x47575459, 1, 296, 2) or any(p['init_result'] for p in gw['ports']):
                        raise RuntimeError(f'Gateway initialization failed: {gw}')
                summary['baud'], summary['station'] = initial['baud'], initial['station']
                lcr = reader.read_words(0xF004802C, 1)[0]
                parity = ('E' if lcr & 0x10 else 'O') if lcr & 8 else 'N'
                summary['serial_format'] = f'8{parity}{2 if lcr & 4 else 1}'
                if reader.command('hpm6264.cpu0 curstate') != 'running':
                    raise RuntimeError('CPU is not running')
                if args.attach:
                    reader.discard_pending()
                print(f"RS-485 {initial['baud']} {summary['serial_format']}, station {initial['station']} | query / print 1 Hz | Ctrl+C to stop", flush=True)
                print(HEADER, flush=True)
                raw.write(HEADER + '\n')
                writer = csv.writer(csv_file)
                writer.writerow(['received_at', 'row', 'time_s', 'Fx_N', 'Fy_N', 'Fz_N', 'Mx_Nm', 'My_Nm', 'Mz_Nm', 'status'])
                stream_start = last_data = time.monotonic()
                pending = b''
                try:
                    while not args.seconds or time.monotonic() - stream_start < args.seconds:
                        if args.stop_file and args.stop_file.exists():
                            summary['stopped_by_marker'] = True
                            break
                        chunk = reader.read()
                        if not chunk:
                            if time.monotonic() - last_data > 10:
                                raise TimeoutError('No RTT output for 10 seconds')
                            time.sleep(0.05)
                            continue
                        last_data = time.monotonic()
                        pending += chunk
                        if len(pending) > 16384:
                            raise ValueError('RTT line exceeded limit')
                        while b'\n' in pending:
                            line_bytes, pending = pending.split(b'\n', 1)
                            line = line_bytes.rstrip(b'\r').decode('ascii')
                            print(line, flush=True)
                            raw.write(line + '\n')
                            raw.flush()
                            if line.startswith('FT485 '):
                                try:
                                    row, seconds, values, state = parse_sample(line)
                                except ValueError:
                                    summary['malformed_rows'] += 1
                                    checkpoint()
                                    continue
                                stamp = dt.datetime.now().astimezone().isoformat()
                                writer.writerow([stamp, row, seconds, *values, state])
                                csv_file.flush()
                                summary['rows'] += 1
                                summary['valid_rows' if state == 'OK' else 'failed_rows'] += 1
                                if previous:
                                    summary['missing_rows'] += max(0, row - previous[0] - 1)
                                    if seconds - previous[1] != row - previous[0] or row <= previous[0]:
                                        summary['bad_time_intervals'] += 1
                                else:
                                    summary['first_sample'] = {'row': row, 'time_s': seconds}
                                previous = (row, seconds)
                                summary['last_sample'] = {'row': row, 'time_s': seconds, 'values': values, 'status': state, 'received_at': stamp}
                                checkpoint()
                            elif line.startswith('# STATUS '):
                                summary['status_rows'].append({key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', line)})
                                summary['status_rows'] = summary['status_rows'][-100:]
                                checkpoint()
                            elif line.startswith('# GW '):
                                summary['gateway_status_rows'].append({key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', line)})
                                summary['gateway_status_rows'] = summary['gateway_status_rows'][-200:]
                                checkpoint()
                finally:
                    summary['final_diagnostic'] = diagnostic(reader, diag_address)
                    if gateway_address:
                        summary['final_gateway'] = gateway_diagnostic(reader, gateway_address)
                    summary['final_cpu_state'] = reader.command('hpm6264.cpu0 curstate')
    except KeyboardInterrupt:
        summary['stopped_by_keyboard'] = True
        print('\nViewer stopped; RAM firmware continues sampling.', flush=True)
    except Exception as exc:
        summary['error'] = str(exc)
        print(f'ERROR: {exc}', file=sys.stderr, flush=True)
    finally:
        stop_server(proc, args.tcl_port)
        summary['finished_at'] = dt.datetime.now().astimezone().isoformat()
        summary['force485_ok'] = bool(summary['valid_rows'] and not summary['failed_rows'] and not summary['malformed_rows'])
        if gateway_address:
            gw = summary.get('final_gateway', {})
            error_fields = ('rx_bad', 'rx_lost', 'rx_read_errors', 'tx_failed', 'tx_submit_errors',
                            'tx_timeout', 'queue_full', 'expired', 'error_events', 'bus_off_events')
            summary['gateway_error_free'] = bool(gw.get('phase') == 2 and
                not any(p[k] for p in gw.get('ports', []) for k in error_fields))
            summary['gateway_observed_bidirectional'] = bool(len(gw.get('ports', [])) == 2 and
                all(p['rx'] > 0 and p['tx_acked'] > 0 for p in gw['ports']))
        checkpoint()
        print(f"Saved {summary['valid_rows']}/{summary['rows']} valid rows: {folder}", flush=True)
    if gateway_address:
        return int(bool(summary['error'] or not summary.get('gateway_error_free')))
    return int(bool(summary['error'] or summary['malformed_rows'] or summary['failed_rows'] or not summary['valid_rows']))


if __name__ == '__main__':
    raise SystemExit(main())
