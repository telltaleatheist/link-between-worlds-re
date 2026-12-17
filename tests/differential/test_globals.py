"""The start-up initializers of the game globals ported code uses (src/game/globals; docs/upstream-linked.md, "Globals"), each
decompiled by hand from the machine code. Each runs as the original code in Unicorn and as ours (tests/assets/leaf_cli.cpp): the
original's memory from the first global it writes to past the last is seeded with drawn bytes on both sides (at the 3DS addresses
on the original's, in our globals on ours), and compared byte for byte after the call, with every instruction reached
(tests/leaf/leaf_run.py)."""
import importlib.util
import os
import random


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import test

GLOBALS = ['src/game/globals/globals.h', 'src/game/globals/globals.cpp', 'src/crt/arm_float.h']
ME = ['tests/differential/test_globals.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h']


def region_test(c, addr, name, start, size, code_size, seed):
    """Seed `size` bytes of the original's memory from `start` (buffer 0, whose address goes in r0, which the initializers do
    not read), run the initializer, and give the memory back in buffer 0."""
    rng = random.Random(seed)
    saved = []

    def pre(o, cs):
        if not saved:
            saved.append(o.read(start, size))
        o.write(start, cs['bufs'][0])

    def post(o, cs, out):
        o.write(out['in'][0], o.read(start, size))    # into the case's buffer, which is what is compared
        o.write(start, saved[0])

    cases = [{'ints': [0], 'bufs': [bytes(rng.getrandbits(8) for _ in range(size))], 'ptr_regs': [0]} for _ in range(20)]
    cases.append({'ints': [0], 'bufs': [bytes(size)], 'ptr_regs': [0]})
    leaf_run.run(c, addr, name, GLOBALS, cases, regs=(), size=code_size, pre=pre, post=post)


@test('decomp_globals_005F3414', sources=GLOBALS + ME)
def init_005F3414(c):
    """0x005F3414: 0x00709A38, 0x00709A40 and 0x00709A48."""
    region_test(c, 0x5F3414, 'init_globals_005F3414', 0x709A38, 0x18, 60, 1023)


@test('decomp_globals_005EE298', sources=GLOBALS + ME)
def init_005EE298(c):
    """0x005EE298: the floats of 0x00708920, then 0x00708938 and 0x00708940."""
    region_test(c, 0x5EE298, 'init_globals_005EE298', 0x708920, 0x28, 80, 1030)


@test('decomp_globals_005E32F8', sources=GLOBALS + ME)
def init_005E32F8(c):
    """0x005E32F8: three words of 0x00710DA8 from the runtime's float to 64-bit integer conversion, then 0x00710DD0 and
    0x00710DD8."""
    region_test(c, 0x5E32F8, 'init_globals_005E32F8', 0x710DA8, 0x38, 88, 1031)
