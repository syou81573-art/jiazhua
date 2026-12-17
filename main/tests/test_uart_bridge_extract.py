"""Exercise the actual BSP UART bridge across simulated DMA loss-epoch races.

Run explicitly; unittest discovery can import this module without side effects.
The test extracts production wrappers, uses production header types, and fakes
DMA pop/status, parser reset and IRQ locks. It does not simulate real DMA/IRQs,
validate the ring implementation, or prove hardware timing and synchronization.
"""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


FAKES = r"""
#include "gw_uart_dma.h"
#include "gw_board_io.h"
#include "gw_port.h"
#include "ft_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

volatile gw_board_diag_t gw_board_diag;
static uint32_t uart_loss_epoch, uart_tx_errors;
static gw_uart_dma_status_t fake_status;
static unsigned lock_depth, resets, pop_calls, status_calls;
static bool fake_available, gap_after_copy;
static uint8_t fake_byte;
static uint64_t fake_rx_us;

gw_irq_key_t gw_port_lock(void) {
    assert(lock_depth == 0);
    ++lock_depth;
    return 1;
}
void gw_port_unlock(gw_irq_key_t key) {
    assert(key == 1 && lock_depth == 1);
    --lock_depth;
}
void gw_ft_stream_transport_loss(void) {
    assert(lock_depth == 0);
    assert(uart_loss_epoch == fake_status.loss_epoch);
    ++resets;
}
bool gw_uart_dma_pop(uint8_t *byte, uint64_t *rx_us) {
    assert(lock_depth == 0);
    ++pop_calls;
    if (fake_available) {
        *byte = fake_byte;
        *rx_us = fake_rx_us;
    }
    /* Model an ISR after the lower layer copied a pre-gap byte, before the
     * wrapper reads status. A true lower-layer return cannot expose that byte. */
    if (gap_after_copy) {
        ++fake_status.loss_epoch;
        ++fake_status.unknown_loss_events;
        gap_after_copy = false;
    }
    return fake_available;
}
void gw_uart_dma_status(gw_uart_dma_status_t *out) {
    assert(lock_depth == 0);
    ++status_calls;
    *out = fake_status;
}
"""

CASES = r"""
static void reset_case(void) {
    memset(&fake_status, 0, sizeof(fake_status));
    memset((void *)&gw_board_diag, 0, sizeof(gw_board_diag));
    uart_loss_epoch = 17;
    fake_status.loss_epoch = 17;
    fake_status.bytes_observed = (uint64_t)UINT32_MAX + 10u;
    fake_status.overflow_events = 3;
    fake_status.uart_errors = 4;
    fake_status.unknown_loss_events = 5;
    fake_status.dma_errors = 6;
    fake_status.highwater = 123;
    uart_tx_errors = 7;
    lock_depth = resets = pop_calls = status_calls = 0;
    fake_available = true;
    gap_after_copy = false;
    fake_byte = 0x20;
    fake_rx_us = 1000;
}
static void assert_diagnostics(void) {
    assert(gw_board_diag.uart_rx == 9);
    assert(gw_board_diag.uart_overflow == 3);
    assert(gw_board_diag.uart_error == 11);
    assert(gw_board_diag.uart_loss_unknown == fake_status.unknown_loss_events);
    assert(gw_board_diag.uart_dma_error == 6);
    assert(gw_board_diag.uart_dma_highwater == 123);
    assert(lock_depth == 0 && pop_calls == status_calls);
}
static void test_normal(void) {
    uint8_t byte = 0; uint64_t at = 0;
    reset_case();
    assert(gw_board_uart_pop(&byte, &at));
    assert(byte == 0x20 && at == 1000 && resets == 0);
    assert_diagnostics();
    fake_available = false;
    assert(!gw_board_uart_pop(&byte, &at) && resets == 0);
    assert_diagnostics();
}
static void test_gap(bool after_copy, bool available) {
    uint8_t byte = 0; uint64_t at = 0;
    reset_case();
    fake_available = available;
    if (after_copy) gap_after_copy = true;
    else ++fake_status.loss_epoch;
    assert(!gw_board_uart_pop(&byte, &at));
    assert(resets == 1 && uart_loss_epoch == fake_status.loss_epoch);
    if (available) assert(byte == 0x20 && at == 1000); /* Copied, but rejected. */
    assert_diagnostics();
    fake_available = true; fake_byte = 0x4e; fake_rx_us = 2000;
    assert(gw_board_uart_pop(&byte, &at));
    assert(byte == 0x4e && at == 2000 && resets == 1);
    assert_diagnostics();
    fake_available = false;
    assert(!gw_board_uart_pop(&byte, &at) && resets == 1);
}
static void test_epoch_wrap(void) {
    uint8_t byte = 0; uint64_t at = 0;
    reset_case();
    uart_loss_epoch = fake_status.loss_epoch = UINT32_MAX;
    gap_after_copy = true;
    assert(!gw_board_uart_pop(&byte, &at));
    assert(resets == 1 && uart_loss_epoch == 0);
    assert(gw_board_uart_pop(&byte, &at) && resets == 1);
    assert_diagnostics();
}
int main(void) {
    test_normal();
    test_gap(false, true);
    test_gap(true, true);
    test_gap(false, false);
    test_gap(true, false);
    test_epoch_wrap();
    puts("UART BSP bridge extracted-source: 6 cases passed (gap race, reset once, post-gap bytes, diagnostics)");
    return 0;
}
"""


def extract_source(project_root: Path) -> tuple[str, str]:
    source_path = project_root / "bsp" / "gw_port_hpm.c"
    source = source_path.read_text(encoding="utf-8")
    markers = ("static bool uart_dma_sync(", "\nbool gw_board_uart_pop(",
               "\nstatic bool uart_idle_locked(")
    if any(source.count(marker) != 1 for marker in markers):
        raise ValueError(f"UART bridge extraction markers changed: {source_path}")
    start, middle, end = (source.index(marker) for marker in markers)
    if not start < middle < end:
        raise ValueError(f"UART bridge function order changed: {source_path}")
    extracted = source[start:end]
    return FAKES + extracted + CASES, hashlib.sha256(extracted.encode("utf-8")).hexdigest()


def run_test(project_root: Path, lcc_root: Path, build_dir: Path) -> None:
    compiler, linker = (lcc_root / "bin" / name for name in ("lcc64.exe", "lcclnk64.exe"))
    for executable in (compiler, linker):
        if not executable.is_file():
            raise FileNotFoundError(executable)
    generated, digest = extract_source(project_root)
    build_dir.mkdir(parents=True, exist_ok=True)
    c_path, obj_path, exe_path = (build_dir / ("uart_bridge_extracted" + suffix)
                                  for suffix in (".c", ".obj", ".exe"))
    c_path.write_text(generated, encoding="utf-8")
    print(f"Extracted BSP UART bridge SHA-256: {digest}", flush=True)
    includes = ["-I" + str(lcc_root / "include64")]
    includes += ["-I" + str(project_root / subdir) for subdir in ("bsp", "include", "drivers")]
    subprocess.run([str(compiler), "-noregistrylookup", *includes,
                    "-o", str(obj_path), str(c_path)], check=True)
    subprocess.run([str(linker), "-L" + str(lcc_root / "lib64"),
                    "-o", str(exe_path), str(obj_path)], check=True)
    subprocess.run([str(exe_path)], check=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lcc-root", type=Path,
                        default=Path(r"D:\software\Matlab\sys\lcc64\lcc64"))
    parser.add_argument("--project-root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--build-dir", type=Path,
                        help="Keep generated C/object/executable here; default uses a temporary directory.")
    args = parser.parse_args()
    if args.build_dir is not None:
        run_test(args.project_root.resolve(), args.lcc_root.resolve(), args.build_dir.resolve())
    else:
        with tempfile.TemporaryDirectory(prefix="gw_uart_bridge_test_") as directory:
            run_test(args.project_root.resolve(), args.lcc_root.resolve(), Path(directory))


if __name__ == "__main__":
    main()
