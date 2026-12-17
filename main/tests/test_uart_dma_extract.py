"""Run the production UART-DMA cursor/ownership logic with fake SDK registers.

No device is accessed. Only the target-specific fence instruction is replaced.
Actual DMA/linker configuration additionally requires the HPM SDK cross-build.
"""
from pathlib import Path
import argparse
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--lcc-root', default='D:/software/Matlab/sys/lcc64/lcc64')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build = root / 'build' / 'uart_dma_check' / 'mock'
    build.mkdir(parents=True, exist_ok=True)
    source = (root / 'bsp/gw_uart_dma.c').read_text(encoding='utf-8')
    fence = '__asm volatile("fence iorw,iorw" ::: "memory");'
    assert source.count(fence) == 1
    (build / 'gw_uart_dma_tested.c').write_text(source.replace(fence, '/* host: no RISC-V fence */'), encoding='utf-8')
    shutil.copyfile(root / 'bsp/gw_uart_dma.h', build / 'gw_uart_dma.h')
    shutil.copyfile(root / 'tests/uart_dma_fake/mock.h', build / 'mock.h')
    shutil.copyfile(root / 'tests/test_uart_dma.c', build / 'test.c')
    for header in ('gw_port.h', 'hpm_soc.h', 'hpm_clock_drv.h', 'hpm_dma_drv.h', 'hpm_dmamux_drv.h', 'hpm_uart_drv.h'):
        (build / header).write_text('#include "mock.h"\n', encoding='utf-8')
    lcc = Path(args.lcc_root)
    subprocess.run([str(lcc / 'bin/lcc64.exe'), '-noregistrylookup', '-I' + str(lcc / 'include64'),
                    '-I' + str(build), '-o', str(build / 'test.obj'), str(build / 'test.c')], check=True)
    subprocess.run([str(lcc / 'bin/lcclnk64.exe'), '-L' + str(lcc / 'lib64'), '-o', str(build / 'test.exe'),
                    str(build / 'test.obj')], check=True)
    subprocess.run([str(build / 'test.exe')], check=True)


if __name__ == '__main__':
    main()
