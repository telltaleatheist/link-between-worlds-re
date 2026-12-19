"""Differential tests of the game's memory clear (0x110490), copy (0x110D44) and the C library's memcpy (0x10E3C4 with
0x10E524, 0x10E5D0 and 0x10E66C), src/game/common/mem_copy.cpp: each is run as the original's machine code in Unicorn and as
ours on the same bytes, for every length up to 140 and random longer ones, with source and destination overlapping both ways, every instruction and both outcomes of every
condition reached (tests/leaf/leaf_run.py)."""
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

SRC = ['tests/differential/test_mem_copy.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
       'src/game/common/mem_copy.h', 'src/game/common/mem_copy.cpp']


@test('mem_copy_clear', sources=SRC)
def mem_routines(c):
    rng = random.Random(0x3E3)
    # 0x110490 clears n bytes (word aligned start); the bytes after them stay
    cases = []
    for n in list(range(0, 140)) + [rng.randrange(140, 400) for _ in range(60)]:
        cases.append({'ints': [0, n, 0, 0], 'bufs': [bytes(rng.getrandbits(8) for _ in range(n + 8))], 'ptr_regs': [0]})
    leaf_run.run(c, 0x110490, 'mem_clear', [], cases, regs=(), fbuf=False, size=84)
    # 0x110D44 copies n bytes from src to dst, both word aligned; ranges may overlap (the copy is forward, in blocks read whole before they are written)
    cases = []
    for n in list(range(0, 140)) + [rng.randrange(140, 400) for _ in range(60)]:
        d = bytes(rng.getrandbits(8) for _ in range(n + 8))
        s = bytes(rng.getrandbits(8) for _ in range(n + 8))
        cases.append({'ints': [0, 0, n, 0], 'bufs': [d, s], 'ptr_regs': [0, 1]})
    for n in range(1, 120, 3):
        for off in (4, 8, 12, 16, 20, 32, 36, 64):
            big = bytes(rng.getrandbits(8) for _ in range(n + off + 8))
            cases.append({'ints': [0, 0, n, 0], 'bufs': [big, b''], 'ptr_regs': [0, 1], 'alias': {1: (0, off)}})     # src after dst
            cases.append({'ints': [0, 0, n, 0], 'bufs': [big, b''], 'ptr_regs': [1, 0], 'alias': {1: (0, off)}})     # dst after src
    # the two pld instructions (prefetch hints, encoded in the condition field's never space) have no condition to fail
    leaf_run.run(c, 0x110D44, 'mem_copy', [], cases, regs=(), fbuf=False, size=116, waive=[(0x110D54, 'held'), (0x110D6C, 'held')])



@test('mem_cpy', sources=SRC)
def mem_cpy(c):
    """0x10E3C4: every length to 80 at every pair of offsets within a word (dst and src), random longer ones, and
    overlapping ranges both ways at every distance to 40 bytes; the whole buffers compared, the bytes before dst too."""
    rng = random.Random(0x10E3C4)
    cases = []
    lengths = list(range(0, 81)) + [rng.randrange(81, 400) for _ in range(40)]
    for n in lengths:
        for do in range(4):
            for so in range(4):
                d = bytes(rng.getrandbits(8) for _ in range(n + 12))
                s = bytes(rng.getrandbits(8) for _ in range(n + 12))
                # the buffers are placed through slots past the four registers (not passed); r0 and r1 point into them
                cases.append({'ints': [0, 0, n, 0], 'bufs': [d, s], 'ptr_regs': [4, 5, 0, 1],
                              'alias': {2: (0, do), 3: (1, so)}})
    for n in list(range(1, 100, 3)) + [rng.randrange(100, 300) for _ in range(10)]:
        for gap in list(range(1, 41)):
            for base in range(4):
                big = bytes(rng.getrandbits(8) for _ in range(n + gap + 12))
                # src after dst, then dst after src, in one buffer
                cases.append({'ints': [0, 0, n, 0], 'bufs': [big], 'ptr_regs': [4, 0, 1],
                              'alias': {1: (0, base), 2: (0, base + gap)}})
                cases.append({'ints': [0, 0, n, 0], 'bufs': [big], 'ptr_regs': [4, 0, 1],
                              'alias': {1: (0, base + gap), 2: (0, base)}})
    # The pld (a prefetch hint, encoded in the condition field's never space) has no condition to hold. The three
    # shifting loops' bodies (0x10E54C, 0x10E5E8, 0x10E684 to their subsge) are conditional on "ge" but run only when
    # the subtraction before them or their own last one left "ge" set: those conditions cannot fail.
    waive = [(0x10E4D0, 'held')] + [(a + 4 * i, 'failed') for a in (0x10E54C, 0x10E5E8, 0x10E684) for i in range(19)]
    leaf_run.run(c, 0x10E3C4, 'mem_cpy', [], cases, regs=(), fbuf=False, size=904, waive=waive)
