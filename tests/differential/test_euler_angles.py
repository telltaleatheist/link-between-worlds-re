"""Differential test of the Euler-angle matrices (src/game/engine/euler_angles.cpp): each of the five runs as the original's machine code in Unicorn and as ours on the same
bytes, for edge angles (the table's row edges, zero, a full circle less one) and random ones, with the angle words and the translation overlapping the output matrix where
the code reads them after it has begun to write, every instruction reached (tests/leaf/leaf_run.py)."""
import importlib.util
import os
import random
import struct


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import test

SRC = ['tests/differential/test_euler_angles.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
       'src/game/engine/euler_angles.h', 'src/game/engine/euler_angles.cpp', 'src/game/engine/mtx_math.h', 'src/game/engine/mtx_math.cpp']

EDGES = [0, 1, 0x00FFFFFF, 0x01000000, 0x40000000, 0x7FFFFFFF, 0x80000000, 0xC0000000, 0xFF000000, 0xFFFFFFFF, 0x20000000, 0x60000000]


def angle(rng):
    return rng.choice(EDGES) if rng.random() < 0.4 else rng.getrandbits(32)


def words(rng, n):
    return b''.join(struct.pack('<I', rng.getrandbits(32)) for _ in range(n))


def by_args(c, addr, name, size, cells):
    rng = random.Random(addr)
    cases = []
    for _ in range(400):
        cases.append({'ints': [0, angle(rng), angle(rng), angle(rng)], 'bufs': [words(rng, cells)], 'ptr_regs': [0]})
    leaf_run.run(c, addr, name, SRC, cases, regs=(), fbuf=False, size=size)


def by_array(c, addr, name, size):
    rng = random.Random(addr)
    cases = []
    for k in range(600):
        out = words(rng, 12)
        ang = struct.pack('<III', angle(rng), angle(rng), angle(rng))
        tr = words(rng, 3)
        case = {'ints': [0, 0, 0, 0], 'bufs': [out, ang, tr], 'ptr_regs': [0, 1, 2]}
        if k % 3 == 1:       # the angle words lie inside the output matrix
            case = {'ints': [0, 0, 0, 0], 'bufs': [out + words(rng, 4), b'', tr], 'ptr_regs': [0, 1, 2], 'alias': {1: (0, 4 * rng.randrange(0, 13))}}
        elif k % 3 == 2:     # the translation lies inside it
            case = {'ints': [0, 0, 0, 0], 'bufs': [out + words(rng, 4), ang, b''], 'ptr_regs': [0, 1, 2], 'alias': {2: (0, 4 * rng.randrange(0, 13))}}
        cases.append(case)
    leaf_run.run(c, addr, name, SRC, cases, regs=(), fbuf=False, size=size)


@test('euler_angles', sources=SRC)
def euler(c):
    by_args(c, 0x491624, 'mtx33_from_euler_pitch_y', 200, 9)
    by_args(c, 0x491338, 'mtx33_from_euler_pitch_x', 204, 9)
    by_args(c, 0x491E80, 'mtx34_from_euler_pitch_y', 220, 12)
    by_array(c, 0x49216C, 'mtx34_from_euler_pitch_y_translation', 224)
    by_array(c, 0x491A18, 'mtx34_from_euler_pitch_x_translation', 228)
