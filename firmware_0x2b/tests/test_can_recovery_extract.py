"""Compile the real BSP recovery state machine against fake MCAN registers.

Run explicitly; importing this module during unittest discovery does no work.
This checks state transitions, requests and deadlines with simulated time. It
does not exercise real MCAN registers, FIFO/IRQ concurrency, recessive-bit bus
recovery, physical motor stop/re-arm, transceiver faults, or watchdog timing.
"""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile


PREFIX = r"""
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define MCAN_PSR_BO_MASK 1u
#define MCAN_CCCR_INIT_MASK 1u
#define GW_BUS_FAULT 11u
typedef struct { uint32_t PSR, CCCR, TXBRP; } MCAN_Type;
"""

FAKES = r"""
static MCAN_Type hardware[2], *can[2] = {&hardware[0], &hardware[1]};
static bool can_initialized[2];
static can_recovery_t can_recovery[2];
static bool cancel_works, init_works;
static unsigned stops, exits[2], flushes[2], cancellations;
static uint64_t test_now, last_exit[2];
static unsigned bus_index(MCAN_Type *hw) {
    assert(hw == can[0] || hw == can[1]);
    return hw == can[0] ? 0u : 1u;
}
static void gw_motor_stop(unsigned reason, uint64_t now) {
    assert(reason == GW_BUS_FAULT && now == test_now);
    ++stops;
}
static void mcan_enter_init_mode(MCAN_Type *hw) {
    if (init_works) hw->CCCR |= MCAN_CCCR_INIT_MASK;
}
static void mcan_cancel_tx_buf_send_request(MCAN_Type *hw, unsigned slot) {
    assert(slot == 0);
    ++cancellations;
    if (cancel_works) hw->TXBRP = 0;
}
static void mcan_enter_normal_mode(MCAN_Type *hw) {
    unsigned bus = bus_index(hw);
    assert(hw->TXBRP == 0 && (hw->CCCR & MCAN_CCCR_INIT_MASK));
    if (exits[bus]) assert(test_now - last_exit[bus] >= 100000u);
    last_exit[bus] = test_now;
    ++exits[bus];
    hw->CCCR &= ~MCAN_CCCR_INIT_MASK;
}
static void mcan_clear_interrupt_flags(MCAN_Type *hw, uint32_t mask) {
    (void)bus_index(hw);
    assert(mask == UINT32_MAX);
}
static void recovery_flush_rx(unsigned bus) {
    assert(bus < 2 && can[bus]->TXBRP == 0);
    ++flushes[bus];
}
"""

CASES = r"""
static void reset_case(unsigned bus, bool cancelled) {
    memset(hardware, 0, sizeof(hardware));
    memset(can_recovery, 0, sizeof(can_recovery));
    memset(exits, 0, sizeof(exits));
    memset(flushes, 0, sizeof(flushes));
    memset(last_exit, 0, sizeof(last_exit));
    can_initialized[0] = can_initialized[1] = true;
    hardware[bus].PSR = MCAN_PSR_BO_MASK;
    hardware[bus].CCCR = MCAN_CCCR_INIT_MASK;
    hardware[bus].TXBRP = 1;
    cancel_works = cancelled;
    init_works = true;
    stops = cancellations = 0;
    test_now = 0;
}
static void step(unsigned bus, uint64_t now) {
    test_now = now;
    can_recovery_service(bus, now);
}
static void test_success_and_new_episode(unsigned bus) {
    reset_case(bus, true);
    step(bus, 1000);
    assert(stops == 1 && exits[bus] == 0 && can_recovery[bus].active);
    assert(cancellations == 1 && hardware[bus].TXBRP == 0);
    step(bus, 100999); assert(exits[bus] == 0);
    step(bus, 101000); assert(exits[bus] == 1 && flushes[bus] == 1);
    hardware[bus].PSR = 0;
    step(bus, 102000);
    assert(!can_recovery[bus].active && flushes[bus] == 2 && stops == 1);
    assert(!can_recovery[1 - bus].active && exits[1 - bus] == 0);
    step(bus, 200000); assert(stops == 1 && exits[bus] == 1);
    hardware[bus].PSR = MCAN_PSR_BO_MASK;
    step(bus, 300000);
    assert(stops == 2 && can_recovery[bus].active);
    assert(can_recovery[bus].attempts == 0 && !can_recovery[bus].failed);
}
static void test_cancel_timeout(void) {
    reset_case(0, false);
    step(0, 1000); step(0, 300999);
    assert(!can_recovery[0].failed && exits[0] == 0);
    step(0, 301000);
    assert(can_recovery[0].failed && can_recovery[0].active && exits[0] == 0);
    assert(hardware[0].TXBRP == 1 && flushes[0] == 0);
}
static void test_init_timeout(void) {
    reset_case(0, true);
    init_works = false; hardware[0].CCCR = 0;
    step(0, 1000); step(0, 300999);
    assert(!can_recovery[0].failed && exits[0] == 0);
    step(0, 301000);
    assert(can_recovery[0].failed && can_recovery[0].active && exits[0] == 0);
}
static void test_retry_exhaustion(void) {
    reset_case(0, true);
    step(0, 1000); step(0, 101000);
    step(0, 201000); step(0, 201001);
    step(0, 301001); step(0, 301002);
    assert(exits[0] == 3 && !can_recovery[0].failed);
    step(0, 401002);
    assert(can_recovery[0].failed && can_recovery[0].active);
    assert(exits[0] == 3 && stops == 1);
    hardware[0].PSR = 0; hardware[0].CCCR = 0;
    step(0, 501002);
    assert(can_recovery[0].failed && can_recovery[0].active && exits[0] == 3);
}
static void test_unexpected_pending_tx_on_join(void) {
    reset_case(0, true); step(0, 1000); step(0, 101000);
    hardware[0].PSR = 0; hardware[0].TXBRP = 1;
    step(0, 102000);
    assert(can_recovery[0].failed && can_recovery[0].active);
    assert(hardware[0].CCCR & MCAN_CCCR_INIT_MASK);
    assert(flushes[0] == 1 && exits[0] == 1);
}
static void test_uninitialized_bus_ignored(void) {
    reset_case(0, true); can_initialized[0] = false;
    step(0, 1000);
    assert(!can_recovery[0].active && stops == 0 && cancellations == 0);
}
int main(void) {
    test_success_and_new_episode(0);
    test_success_and_new_episode(1);
    test_cancel_timeout();
    test_init_timeout();
    test_retry_exhaustion();
    test_unexpected_pending_tx_on_join();
    test_uninitialized_bus_ignored();
    puts("CAN recovery extracted-source fault injection: 7 cases passed");
    return 0;
}
"""


def extract_source(project_root: Path) -> tuple[str, str]:
    """Fail on layout drift instead of silently testing a copied implementation."""
    source_path = project_root / "bsp" / "gw_port_hpm.c"
    source = source_path.read_text(encoding="utf-8")
    start_marker = "static void can_recovery_service("
    end_marker = "\nvoid gw_port_drain_diagnostics("
    if source.count(start_marker) != 1 or source.count(end_marker) != 1:
        raise ValueError(f"Recovery function extraction markers changed: {source_path}")
    start = source.index(start_marker)
    end = source.index(end_marker, start)
    declarations = re.findall(
        r"typedef\s+struct\s*\{[^{}]*\}\s*can_recovery_t\s*;", source
    )
    if len(declarations) != 1:
        raise ValueError(f"Recovery state declaration changed: {source_path}")
    extracted = declarations[0] + "\n" + source[start:end]
    digest = hashlib.sha256(extracted.encode("utf-8")).hexdigest()
    generated = PREFIX + declarations[0] + FAKES + source[start:end] + CASES
    return generated, digest


def run_test(project_root: Path, lcc_root: Path, build_dir: Path) -> None:
    compiler = lcc_root / "bin" / "lcc64.exe"
    linker = lcc_root / "bin" / "lcclnk64.exe"
    for executable in (compiler, linker):
        if not executable.is_file():
            raise FileNotFoundError(executable)
    generated, digest = extract_source(project_root)
    build_dir.mkdir(parents=True, exist_ok=True)
    c_path = build_dir / "can_recovery_extracted.c"
    obj_path = build_dir / "can_recovery_extracted.obj"
    exe_path = build_dir / "can_recovery_extracted.exe"
    c_path.write_text(generated, encoding="utf-8")
    print(f"Extracted BSP recovery SHA-256: {digest}", flush=True)
    subprocess.run(
        [str(compiler), "-noregistrylookup", "-I" + str(lcc_root / "include64"),
         "-o", str(obj_path), str(c_path)], check=True
    )
    subprocess.run(
        [str(linker), "-L" + str(lcc_root / "lib64"), "-o", str(exe_path), str(obj_path)],
        check=True,
    )
    subprocess.run([str(exe_path)], check=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lcc-root", type=Path,
                        default=Path(r"D:\software\Matlab\sys\lcc64\lcc64"))
    parser.add_argument("--project-root", type=Path,
                        default=Path(__file__).resolve().parents[1])
    parser.add_argument("--build-dir", type=Path,
                        help="Keep generated C/object/executable here; default uses a temporary directory.")
    args = parser.parse_args()
    if args.build_dir is not None:
        run_test(args.project_root.resolve(), args.lcc_root.resolve(), args.build_dir.resolve())
    else:
        with tempfile.TemporaryDirectory(prefix="gw_can_recovery_test_") as directory:
            run_test(args.project_root.resolve(), args.lcc_root.resolve(), Path(directory))


if __name__ == "__main__":
    main()
