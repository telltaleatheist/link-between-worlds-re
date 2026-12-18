"""Differential test of an effect emitter's animation curve (0x003F42A4, src/game/effect/effect_frame.cpp): the original's
machine code in Unicorn and ours on the same curve bytes and time, the value compared bit for bit (tests/leaf/leaf_run.py).
Curves of no keys to nine, straight and eased, looping and not; times before, on, between and after the keys, keys at
one time, the loop's fmodf with a last key at zero (its EDOM), negative, infinite and NaN times and keys."""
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

SRC = ['tests/differential/test_effect_curve.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp',
       'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h', 'src/crt/arm_mathf.h',
       'src/crt/arm_mathf_tables.h', 'src/crt/arm_mul_fz.h', 'src/game/effect/effect_frame.h',
       'src/game/effect/effect_frame.cpp']
CURVE, SIZE = 0x003F42A4, 312
ODD = [float('inf'), float('-inf'), float('nan'), -0.0, 0.0, 1e-39, -1e-39, 3.4e38]


def f(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def curve(rng):
    n = rng.choice([0, 1, 2, 2, 3, 4, 5, 9])
    t, keys = rng.uniform(-5, 5), []
    for _ in range(n):
        if rng.random() < 0.15:
            pass                                   # a key at the same time as the one before
        elif rng.random() < 0.05:
            t = rng.choice(ODD)
        else:
            t += rng.uniform(0, 20)
        v = rng.choice(ODD) if rng.random() < 0.05 else rng.uniform(-100, 100)
        keys.append((t, v))
    mode = rng.choice([0, 1, 1, 2])
    loop = rng.choice([0, 0, 1, 2])
    if loop and n and rng.random() < 0.1:
        keys[-1] = (rng.choice([0.0, -0.0]), keys[-1][1])   # the loop's fmodf by zero
    head = struct.pack('<5I', n, mode, rng.randrange(0, 8), loop, rng.getrandbits(32))
    body = b''.join(struct.pack('<2I', f(a), f(b)) for a, b in keys)
    return head + body + struct.pack('<2I', rng.getrandbits(32), rng.getrandbits(32)), keys


def time_for(rng, keys):
    r = rng.random()
    if keys and r < 0.3:
        return f(rng.choice(keys)[0])              # on a key
    if r < 0.4:
        return f(rng.choice(ODD))
    lo = min([k[0] for k in keys if k[0] == k[0]] + [0.0])
    hi = max([k[0] for k in keys if k[0] == k[0]] + [1.0])
    if lo in (float('inf'), float('-inf')) or hi in (float('inf'), float('-inf')):
        lo, hi = -10.0, 10.0
    return f(rng.uniform(lo - 30, hi + 30))


@test('effect_curve', sources=SRC)
def effect_curve(c):
    rng = random.Random(0x3F42A4)
    cases = []
    for _ in range(3000):
        body, keys = curve(rng)
        cases.append({'ints': [0, 0, 0, 0], 'floats': [time_for(rng, keys)], 'bufs': [body], 'ptr_regs': [0]})
    leaf_run.run(c, CURVE, 'effect_curve_value', SRC, cases, regs=('s0',), fbuf=False, size=SIZE)
