"""Differential test of the game's memory clear (0x110490) and copy (0x110D44), src/game/common/mem_copy.cpp: each is run as the original's machine code in Unicorn and as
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

