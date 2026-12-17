"""Differential test of the small geometry and color helpers (src/game/engine/geometry_leaves.cpp, src/game/graphics/color_pack.cpp): each runs as the original's machine code in
Unicorn and as ours on the same bytes, compared bit for bit (a float that is not a number only has to be one on both sides), on edge floats (zero, negative zero, one, a half,
infinities, not-a-numbers, the numbers either side of the clamps), random floats, zero-length directions (the code's zero-test branch) and an output that overlaps an input, with
every instruction and both outcomes of every condition reached (tests/leaf/leaf_run.py)."""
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
from check import SPECIAL_F32, test

SRC = ['tests/differential/test_geometry_leaves.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
       'src/game/engine/geometry_leaves.h', 'src/game/engine/geometry_leaves.cpp', 'src/game/graphics/color_pack.h', 'src/game/graphics/color_pack.cpp']


def fb(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def pack(words):
    return b''.join(struct.pack('<I', w & 0xFFFFFFFF) for w in words)


def pool(rng):
    edge = list(SPECIAL_F32) + [fb(v) for v in (0.0, -0.0, 1.0, -1.0, 0.5, 2.0, 255.0, 0.001953125, 0.998, 1.0000001, -0.0000001, 254.5 / 255, 0.5 / 255)]
    return edge


def fwords(rng, n):
    p = pool(rng)
    out = []
    for _ in range(n):
        r = rng.random()
        out.append(rng.choice(p) if r < 0.45 else fb(rng.uniform(-2, 2)) if r < 0.9 else rng.getrandbits(32))
    return out


def mixed(rng, n):
    """floats of an ordinary size, with zeros often, so a direction of length zero turns up"""
    return [fb(0.0) if rng.random() < 0.35 else fb(rng.uniform(-3, 3)) for _ in range(n)]


def run(c, addr, name, size, cases, regs=(), fbuf=True):
    leaf_run.run(c, addr, name, SRC, cases, regs=regs, fbuf=fbuf, size=size)


@test('geometry_leaves', sources=SRC)
def geometry(c):
    rng = random.Random(0x5500C0)
    cases = [{'bufs': [pack(fwords(rng, 6)), pack(fwords(rng, 6))], 'ptr_regs': [0, 1]} for _ in range(500)]
    run(c, 0x5500C0, 'segment_turn_xz', 60, cases, regs=('s0',), fbuf=False)

    rng = random.Random(0x68B294)
    cases = []
    for _ in range(500):
        cases.append({'bufs': [pack(fwords(rng, 6)), pack(fwords(rng, 3))], 'ptr_regs': [0, 1], 'floats': fwords(rng, 3)})
    for _ in range(100):   # the output is the center's own memory
        cases.append({'bufs': [pack(fwords(rng, 6)), b''], 'ptr_regs': [0, 1], 'alias': {1: 0}, 'floats': fwords(rng, 3)})
    run(c, 0x68B294, 'box_from_center_size', 72, cases)

    rng = random.Random(0x3FB540)
    cases = []
    for k in range(600):
        m = mixed(rng, 12) if k % 2 else fwords(rng, 12)
        if k % 5 == 0:
            m[1] = m[5] = fb(0.0)      # no x or y: the direction (0, 1)
        cases.append({'bufs': [pack(fwords(rng, 12)), pack(m)], 'ptr_regs': [0, 1]})
    for _ in range(80):     # the output is the input
        cases.append({'bufs': [pack(mixed(rng, 12)), b''], 'ptr_regs': [0, 1], 'alias': {1: 0}})
    run(c, 0x3FB540, 'mtx34_z_rotation_of_column1', 112, cases)

    rng = random.Random(0x3FBC88)
    cases = []
    for k in range(700):
        a = mixed(rng, 12) if k % 2 else fwords(rng, 12)
        b = mixed(rng, 12) if k % 3 else fwords(rng, 12)
        if k % 6 == 0:
            for i in (0, 1, 2, 4, 5, 6):
                a[i] = fb(0.0)         # both products zero: the direction (0, 1)
        cases.append({'bufs': [pack(fwords(rng, 12)), pack(a), pack(b)], 'ptr_regs': [0, 1, 2]})
    for _ in range(80):
        cases.append({'bufs': [pack(mixed(rng, 12)), b'', pack(mixed(rng, 12))], 'ptr_regs': [0, 1, 2], 'alias': {1: 0}})
        cases.append({'bufs': [pack(mixed(rng, 12)), pack(mixed(rng, 12)), b''], 'ptr_regs': [0, 1, 2], 'alias': {2: 0}})
    run(c, 0x3FBC88, 'mtx34_z_rotation_of_product_column1', 160, cases)


@test('color_pack', sources=SRC)
def color(c):
    rng = random.Random(0x420CB8)
    edge = pool(rng) + [fb(k / 255.0) for k in (0, 1, 127, 128, 254, 255)] + [fb((k + 0.5) / 255.0) for k in (0, 1, 127, 253, 254)]
    cases = []
    for _ in range(900):
        cols = [rng.choice(edge) if rng.random() < 0.6 else fb(rng.uniform(-0.2, 1.2)) for _ in range(4)]
        cases.append({'bufs': [pack(cols)], 'ptr_regs': [0], 'ints': [0, rng.getrandbits(32), 0, 0]})   # the second register is not read
    run(c, 0x420CB8, 'color_pack_rgba', 304, cases, regs=('r0',), fbuf=False)
    cases = []
    for _ in range(900):
        cols = [rng.choice(edge) if rng.random() < 0.6 else fb(rng.uniform(-0.2, 1.2)) for _ in range(3)]
        cases.append({'bufs': [pack(cols)], 'ptr_regs': [0], 'ints': [0, rng.getrandbits(32), rng.getrandbits(32), 0]})
    run(c, 0x420DE8, 'color_pack_rgb_alpha', 248, cases, regs=('r0',), fbuf=False)
