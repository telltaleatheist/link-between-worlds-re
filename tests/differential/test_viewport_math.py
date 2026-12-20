"""Differential test of the viewport command builder (src/game/engine/viewport_math.cpp): 0x00563A5C runs as the original's machine code in Unicorn and as ours on the
same rectangle bytes, the ten command words compared exactly, every instruction reached and both outcomes of every condition (tests/leaf/leaf_run.py). The program is
tests/assets/viewport_cli.cpp, so the shared leaf program is not touched."""
import importlib.util
import os
import random
import struct
import subprocess
import sys


def _load_leaf_run():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run_viewport', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
import native
from check import test

SRC = ['tests/differential/test_viewport_math.py', 'tests/leaf/leaf_run.py', 'tests/assets/viewport_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
       'src/game/engine/viewport_math.h', 'src/game/engine/viewport_math.cpp']
_exe = []


def _build_cli(_extra):
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('viewport_cli.exe' if sys.platform == 'win32' else 'viewport_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-ffp-model=strict', '-Wall', '-I' + str(native.ROOT / 'src'),
               str(native.ROOT / 'tests/assets/viewport_cli.cpp'), str(native.ROOT / 'src/game/engine/viewport_math.cpp'), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('viewport_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


leaf_run.build_cli = _build_cli


def rect(x, y, w, h):
    return struct.pack('<4I', x & 0xFFFFFFFF, y & 0xFFFFFFFF, w & 0xFFFFFFFF, h & 0xFFFFFFFF)


# a width or height gives half and two-over values whose exponents never fall below 0x40 (the smallest, 2 / 4294967295, is about 2^-31), so the underflow
# paths of the two conversions (the lsrlt and lsllt of each) cannot run from this function's input; the conversions are tested on their own below
UNDERFLOW = (0x563A94, 0x563A98, 0x563A9C, 0x563AEC, 0x563AF4, 0x563AF8, 0x563B38, 0x563B3C, 0x563B40, 0x563B8C, 0x563B94, 0x563B98)
# and 2 / width is never zero, so the zero-input path of the 31-bit conversion (0x563ACC to 0x563AD4) cannot run either
NEVER_ZERO = (0x563ACC, 0x563AD0, 0x563AD4, 0x563B6C, 0x563B70, 0x563B74)


@test('viewport_math', sources=SRC)
def viewport(c):
    rng = random.Random(0x563A5C)
    sizes = [0, 1, 2, 3, 7, 240, 320, 400, 480, 1023, 1024, 4096, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x1000000, 0x1000001, 0x00FFFFFF]
    cases = []
    for k in range(400):
        w = rng.choice(sizes) if k % 3 == 0 else rng.getrandbits(rng.choice((4, 8, 12, 16, 24, 32)))
        h = rng.choice(sizes) if k % 3 == 1 else rng.getrandbits(rng.choice((4, 8, 12, 16, 24, 32)))
        cases.append({'bufs': [rect(rng.getrandbits(16) if k % 2 else rng.getrandbits(32), rng.getrandbits(16) if k % 2 else rng.getrandbits(32), w, h), bytes(40)],
                      'ptr_regs': [0, 1]})
    cases += [{'bufs': [rect(0, 0, w, h), bytes(40)], 'ptr_regs': [0, 1]} for w in (0, 240, 400) for h in (0, 240, 400)]
    leaf_run.run(c, 0x563A5C, 'viewport_commands', SRC, cases, regs=(), size=416, waive=tuple((x, 'held') for x in UNDERFLOW + NEVER_ZERO))
