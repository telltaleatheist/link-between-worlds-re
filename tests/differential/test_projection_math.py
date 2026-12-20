"""Differential test of the game's projection matrix builders (src/game/engine/projection_math.cpp): each runs as the original's machine code in Unicorn and as ours on
the same object bytes, compared bit for bit (a float that is not a number only has to be one on both sides), on edge floats and random ones, every instruction reached
and both outcomes of every condition (tests/leaf/leaf_run.py). The table's own program is tests/assets/projection_cli.cpp, so the shared leaf program is not touched."""
import importlib.util
import os
import random
import struct
import subprocess
import sys


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run_projection', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
import native
from check import SPECIAL_F32, test

SRC = ['tests/differential/test_projection_math.py', 'tests/leaf/leaf_run.py', 'tests/assets/projection_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h', 'src/crt/arm_mul_fz.h',
       'src/game/engine/projection_math.h', 'src/game/engine/projection_math.cpp']
_exe = []


def _build_cli(_extra):
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('projection_cli.exe' if sys.platform == 'win32' else 'projection_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-ffp-model=strict', '-Wall', '-I' + str(native.ROOT / 'src'),
               str(native.ROOT / 'tests/assets/projection_cli.cpp'), str(native.ROOT / 'src/game/engine/projection_math.cpp'), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('projection_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


leaf_run.build_cli = _build_cli


def fb(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def pack(words):
    return b''.join(struct.pack('<I', w & 0xFFFFFFFF) for w in words)


def fwords(rng, n, lo=-3.0, hi=3.0):
    edge = list(SPECIAL_F32) + [fb(v) for v in (0.0, -0.0, 1.0, -1.0, 0.5, 2.0, 0.2, 40.0, 5000.0)]
    out = []
    for _ in range(n):
        r = rng.random()
        out.append(rng.choice(edge) if r < 0.2 else fb(rng.uniform(lo, hi)) if r < 0.92 else rng.getrandbits(32))
    return out


def obj_bytes(rng, size=0xb8):
    """a projection object: random words, with the float fields in a range a camera has"""
    b = bytearray(pack(fwords(rng, size // 4)))
    return bytes(b)


def run(c, addr, name, size, cases, fbuf=True, waive=()):
    leaf_run.run(c, addr, name, SRC, cases, regs=(), fbuf=fbuf, size=size, waive=waive)


@test('projection_math', sources=SRC)
def projection(c):
    rng = random.Random(0x57F6C0)
    for addr, name, size in ((0x57F6C0, 'projection_perspective_matrix', 268), (0x57EFC0, 'projection_frustum_matrix', 232), (0x57EAFC, 'projection_ortho_matrix', 204)):
        cases = [{'bufs': [obj_bytes(rng), pack(fwords(rng, 16))], 'ptr_regs': [0, 1]} for _ in range(400)]
        run(c, addr, name, size, cases)
    # a camera's own numbers too: near 0.2, far 40, a tangent, the aspect 400 / 240 and no shift
    cases = []
    for k in range(60):
        o = bytearray(obj_bytes(rng))
        struct.pack_into('<f', o, 0x94, rng.uniform(0.05, 2.0)); struct.pack_into('<f', o, 0x98, rng.uniform(5, 5000)); struct.pack_into('<f', o, 0xa8, rng.uniform(0.1, 1.5))
        struct.pack_into('<f', o, 0xac, rng.uniform(0.5, 2.5)); struct.pack_into('<f', o, 0xb0, 0.0 if k % 2 else rng.uniform(-0.5, 0.5)); struct.pack_into('<f', o, 0xb4, 0.0 if k % 3 else rng.uniform(-0.5, 0.5))
        cases.append({'bufs': [bytes(o), pack(fwords(rng, 16))], 'ptr_regs': [0, 1]})
    run(c, 0x57F6C0, 'projection_perspective_matrix', 268, cases)
    # the rows swap
    cases = [{'bufs': [pack(fwords(rng, 16))], 'ptr_regs': [0]} for _ in range(100)]
    run(c, 0x49AFD0, 'mtx44_swap_first_rows', 20, cases)
    # the finish: every pivot value 0 to 7, the object's flip and extra terms random or the game's starting -1 and 0
    cases = []
    for k in range(700):
        o = bytearray(obj_bytes(rng))
        if k % 2:
            struct.pack_into('<f', o, 0x8c, -1.0); struct.pack_into('<f', o, 0x90, 0.0)
        cases.append({'ints': [0, 0, 0, k % 8], 'bufs': [bytes(o), pack(fwords(rng, 16)), pack(fwords(rng, 16))], 'ptr_regs': [0, 1, 2]})
    run(c, 0x57D3E0, 'projection_finish_matrix', 484, cases, waive=tuple((a, 'run') for a in range(0x57D424, 0x57D43C, 4)))   # the six words of the jump table at 0x57D424 are data the pivot switch loads, not instructions
