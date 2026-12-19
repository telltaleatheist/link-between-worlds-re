"""The first hand-ported game functions that touch no struct (src/game, docs/leaf-functions.md): each runs as the original code in
Unicorn and as our function on the same registers and bytes, compared bit for bit (a float that is not a number only has to be one on
both sides), over edge values and random inputs from fixed seeds. Every test also checks, with a hook on the original, that its cases
reach every instruction of the function and both outcomes of every condition (tests/leaf/leaf_run.py); what the cases
cannot reach is waived by address with the reason beside it."""
import ctypes
import random
import struct

import importlib.util
import os


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import SPECIAL_F32, float_inputs, test

CRT = ['src/game/crt/runtime_leaves.h', 'src/game/crt/runtime_leaves.cpp']
COMMON = ['src/game/common/numeric_leaves.h', 'src/game/common/numeric_leaves.cpp']
ENGINE = ['src/game/engine/interpolation.h', 'src/game/engine/interpolation.cpp', 'src/game/engine/fast_math.h', 'src/game/engine/fast_math.cpp']
SOUND = ['src/game/sound/wave_sizes.h', 'src/game/sound/wave_sizes.cpp']
ME = ['tests/differential/test_leaves.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h']

INT_EDGES = [0, 1, 2, 3, 0x7F, 0x80, 0xFF, 0x100, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0xFFFFFFFE, 0x55555555, 0xAAAAAAAA]


def ints(rng, n, edges=INT_EDGES):
    return [rng.choice(edges) if rng.random() < 0.4 else rng.getrandbits(32) for _ in range(n)]


@test('leaf_busy_wait_countdown', sources=CRT + ME)
def busy_wait(c):
    rng = random.Random(1)
    cases = [{'ints': [v]} for v in [0, 1, 2, 3, 4, 5, 100, 101, 4095, 5000, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFD, 0x80000000, 0x80000001, 0x80000002, 0x80000003, 0x7FFFFFF0 & 0, 0xFFFF8000]]
    cases += [{'ints': [rng.randrange(0, 20000)]} for _ in range(200)] + [{'ints': [rng.getrandbits(32) | 0x80000000]} for _ in range(200)]
    # a count above 20000 would take the original that many loop steps in the emulator; the closed form is checked by the cases below it
    leaf_run.run(c, 0x106348, 'busy_wait_countdown', CRT, cases, regs=('r0',), size=16)


@test('leaf_shift_right_s64', sources=CRT + ME)
def shift_right(c):
    rng = random.Random(2)
    shifts = list(range(0, 70)) + [0x7F, 0x80, 0xFF, 0x100, 0x101, 0x120, 0x13F, 0x140, 0xFFFFFFFF, 0xFFFFFFE0, 0xFFFFFFE1, 0x80000000, 0x80000020]
    cases = []
    for sh in shifts:
        for _ in range(6):
            cases.append({'ints': [rng.choice(INT_EDGES + [rng.getrandbits(32)]), rng.choice(INT_EDGES + [rng.getrandbits(32)]), sh]})
    cases += [{'ints': ints(rng, 3)} for _ in range(300)]
    leaf_run.run(c, 0x116224, 'shift_right_s64', CRT, cases, regs=('r0', 'r1'), size=40)


@test('leaf_s32_divmod', sources=['src/crt/arm_int.h'] + ME)
def s32_divmod(c):
    """The runtime's signed divide (0x001104E4): quotient and remainder, a divisor of 0 (its handler 0x00110384 returns) and
    INT32_MIN / -1 among the edges, then every shift the routine's steps take."""
    rng = random.Random(0x1104E4)
    edges = INT_EDGES + [0xFFFFFFF9, 0x80000000, 0x40000000, 0x7FFFFFFE]
    cases = [{'ints': [a, b]} for a in edges for b in edges]
    for _ in range(1500):
        a = rng.getrandbits(32) >> rng.randrange(32)
        b = rng.getrandbits(32) >> rng.randrange(32)
        cases.append({'ints': [a if rng.random() < 0.5 else (-a) & 0xFFFFFFFF, b if rng.random() < 0.5 else (-b) & 0xFFFFFFFF]})
    # The signed path's divide by 0 (0x001106F8): it is taken when an operand is negative, and the divisor is 0, so the
    # dividend is the negative one and the sign word 0x001106FC tests (its sign) is always negative.
    leaf_run.run(c, 0x1104E4, 's32_divmod', [], cases, regs=('r0', 'r1'), size=556, waive=[(0x1106FC, 'failed')])


@test('leaf_normalize_mantissa', sources=CRT + ME)
def normalize(c):
    rng = random.Random(3)
    mants = [0, 1, 2, 3, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFF, 0x10000, 0xFF, 0x100, 0xFFFFFF, 0x1000000, 0xFFFFFFF, 0x10000000, 0x3FFFFFFF, 0x40000000]
    mants += [1 << k for k in range(32)] + [(1 << k) - 1 for k in range(1, 33) if k < 33]
    cases = [{'ints': [e, rng.getrandbits(32), m]} for m in mants for e in (0, 0x7F, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32))]
    cases += [{'ints': [rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32) >> rng.randrange(0, 32)]} for _ in range(300)]
    leaf_run.run(c, 0x114E20, 'normalize_mantissa', CRT, cases, regs=('r0', 'r1', 'r2'), size=84)


@test('leaf_float_bits_to_u32', sources=CRT + ME)
def float_to_u32(c):
    cases = [{'ints': [b]} for b in float_inputs(1500, 4)]
    leaf_run.run(c, 0x691F18, 'float_bits_to_u32', CRT, cases, regs=('r0',), size=16)


@test('leaf_s64_to_float_bits', sources=CRT + ME)
def s64_to_float(c):
    rng = random.Random(5)
    cases = []
    edges = [0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 0x80000001]
    for lo in edges:
        for hi in [0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 0xFFFFFFFE, 0x80000001]:
            cases.append({'ints': [lo, hi]})
    for k in range(24, 64):   # values near every power of two, where the rounding and the carry into the exponent happen
        for d in (-1, 0, 1):
            for tie in (0, 1, 3, 0x7F, 0x80, 0x81):
                v = ((1 << k) + (tie << max(0, k - 25)) + d) & 0xFFFFFFFFFFFFFFFF
                cases.append({'ints': [v & 0xFFFFFFFF, v >> 32]})
                nv = (-v) & 0xFFFFFFFFFFFFFFFF
                cases.append({'ints': [nv & 0xFFFFFFFF, nv >> 32]})
    cases += [{'ints': [rng.getrandbits(32), rng.getrandbits(rng.randrange(1, 33))]} for _ in range(500)]
    leaf_run.run(c, 0x691F30, 's64_to_float_bits', CRT, cases, regs=('r0',), size=88)


def fb(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def f32(x):
    return ctypes.c_float(x).value


def fvals(rng, n, lo, hi):
    return [fb(rng.uniform(lo, hi)) for _ in range(n)]


def pool(rng, n, lo=-10.0, hi=10.0):
    """Float bit patterns: the specials, then ordinary numbers and numbers one step off the ordinary round ones."""
    out = list(SPECIAL_F32)
    for _ in range(n):
        k = rng.random()
        v = rng.uniform(lo, hi) if k < 0.5 else float(rng.randrange(int(lo), int(hi) + 1))
        b = fb(v)
        if k > 0.8:
            b += rng.choice([-1, 1])
        out.append(b & 0xFFFFFFFF)
    return out


@test('leaf_divide_u64_by_10', sources=CRT + ME)
def div10(c):
    rng = random.Random(6)
    vals = list(range(0, 40)) + [(1 << k) + d for k in range(1, 64) for d in (-1, 0, 1)] + [0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFF9, 0xFFFFFFFFFFFFFFFA, 0x7FFFFFFFFFFFFFFF, 0x8000000000000000]
    vals += [rng.getrandbits(rng.randrange(1, 65)) for _ in range(1500)] + [10 * rng.getrandbits(rng.randrange(1, 60)) + d for d in (0, 9) for _ in range(150)]
    cases = [{'ints': [v & 0xFFFFFFFF, v >> 32]} for v in vals]
    leaf_run.run(c, 0x300180, 'divide_u64_by_10', CRT, cases, regs=('r0', 'r1'), size=152)


def rounding_floats(rng):
    out = pool(rng, 600, -40.0, 40.0)
    for k in range(-30, 30):                 # around every whole number and half in a range where the exponent changes the mask
        for v in (k, k + 0.5, k + 0.25, k + 1 / 1024.0, k - 1 / 1024.0, k * 4.0 + 0.125):
            out += [fb(v), fb(v) + 1, fb(v) - 1]
    out += [fb(2.0 ** k) + d for k in range(-30, 30) for d in (-1, 0, 1)] + [fb(-(2.0 ** k)) + d for k in range(-30, 30) for d in (-1, 0, 1)]
    out += [fb(8388607.5), fb(8388608.0), fb(8388609.0), fb(-8388607.5), fb(-8388608.0), fb(1e30), fb(-1e30), fb(1e-30), fb(-1e-30)]
    return [b & 0xFFFFFFFF for b in out]


@test('leaf_game_ceilf', sources=CRT + ME)
def ceil_test(c):
    cases = [{'floats': [b]} for b in rounding_floats(random.Random(7))]
    leaf_run.run(c, 0x59090C, 'game_ceilf', CRT, cases, regs=('s0',), size=148, waive=WAIVE_CEIL)


@test('leaf_game_floorf', sources=CRT + ME)
def floor_test(c):
    cases = [{'floats': [b]} for b in rounding_floats(random.Random(8))]
    leaf_run.run(c, 0x590D4C, 'game_floorf', CRT, cases, regs=('s0',), size=160, waive=WAIVE_FLOOR)


# a sum of 1e30 and a finite number under 2^23 in size is always above zero, so the compares after it never go the other way
WAIVE_CEIL = [(0x590940, 'held'), (0x590970, 'held')]
WAIVE_FLOOR = [(0x590D80, 'held'), (0x590DB8, 'held')]


@test('leaf_smoothed_lerp', sources=ENGINE + ME)
def smoothed_lerp(c):
    rng = random.Random(9)
    p = pool(rng, 400, -3.0, 3.0)
    cases = [{'floats': [rng.choice(p), rng.choice(p), rng.choice(p)]} for _ in range(1500)]
    cases += [{'floats': [fb(rng.uniform(-5, 5)), fb(rng.uniform(-5, 5)), fb(rng.uniform(-0.2, 1.2))]} for _ in range(1500)]
    for addr, size in ((0x245484, 136), (0x2CEFDC, 136)):
        leaf_run.run(c, addr, 'smoothed_lerp', ENGINE, cases, regs=('s0',), size=size)


@test('leaf_hermite_blend', sources=ENGINE + ME)
def hermite_blend(c):
    rng = random.Random(10)
    p = pool(rng, 400, -3.0, 3.0)
    cases = [{'floats': [rng.choice(p) for _ in range(5)]} for _ in range(1500)]
    cases += [{'floats': [fb(rng.uniform(-5, 5)) for _ in range(4)] + [fb(rng.uniform(-0.2, 1.2))]} for _ in range(1500)]
    leaf_run.run(c, 0x3E19E8, 'hermite_blend', ENGINE, cases, regs=('s0',), size=60)


@test('leaf_eased_progress', sources=ENGINE + ME)
def eased_progress(c):
    rng = random.Random(11)
    cases = []
    for _ in range(4000):
        start = rng.uniform(-2, 3)
        span = rng.choice([rng.uniform(0.1, 6.0), rng.randrange(1, 6) * 1.0])
        end = start + span
        ri = rng.choice([0.0, rng.uniform(0, span), span * rng.choice([0.25, 0.5]), rng.randrange(0, 4) * 0.5])
        ro = rng.choice([0.0, rng.uniform(0, span), span * rng.choice([0.25, 0.5]), rng.randrange(0, 4) * 0.5])
        t = rng.choice([start - 1, start, end, end + 1, start + ri, end - ro, start + rng.uniform(0, span), start + rng.uniform(0, span), start + ri * 0.5, end - ro * 0.5])
        cases.append({'floats': [fb(t), fb(start), fb(end), fb(ri), fb(ro)]})
    nan = 0x7FC00000
    cases += [{'floats': [nan, fb(0.0), fb(4.0), fb(ri), fb(0.0)]} for ri in (0.0, 1.0, 2.0)]   # only a NaN time reaches the slow-down with no ramp
    p = pool(random.Random(12), 200, -3.0, 3.0)
    cases += [{'floats': [rng.choice(p) for _ in range(5)]} for _ in range(1500)]
    leaf_run.run(c, 0x4BDFFC, 'eased_progress', ENGINE, cases, regs=('s0',), size=280)


@test('leaf_float_in_wrapped_span', sources=COMMON + ME)
def wrapped_span(c):
    rng = random.Random(13)
    vals = [fb(v) for v in (-1.0, 0.0, -0.0, 0.5, 1.0, 2.0, 3.0, 4.0, float('inf'), float('-inf'), float('nan'))]
    cases = [{'floats': [a, b, d, e]} for a in vals for b in vals for d in vals for e in vals]
    p = pool(rng, 300, -3.0, 6.0)
    cases += [{'floats': [rng.choice(p) for _ in range(4)]} for _ in range(1500)]
    leaf_run.run(c, 0x260C78, 'float_in_wrapped_span', COMMON, cases, regs=('r0',), size=152)


@test('leaf_float_to_fixed12', sources=COMMON + ME)
def fixed12(c):
    rng = random.Random(14)
    xs = [k / 64.0 for k in range(-300, 300)] + [-2.0, -2.0 + 2 ** -11, 0.0, 2.0, 2.0 - 2 ** -11, 4.0, 1e-9, -1e-9, 1e9, -1e9]
    vals = [fb(x) for x in xs] + [fb(x) + d for x in (-2.0, 0.0, 2.0, 1.0, -1.0) for d in (-3, -2, -1, 1, 2, 3)] + pool(rng, 800, -4.0, 4.0)
    cases = [{'floats': [b & 0xFFFFFFFF]} for b in vals]
    leaf_run.run(c, 0x3CC140, 'float_to_fixed12', COMMON, cases, regs=('r0',), size=164)


@test('leaf_grid_cell_index', sources=COMMON + ME)
def grid_cell(c):
    rng = random.Random(15)
    edges = [fb(v) for v in (-128.0, -127.99, -96.0, -97.0, 0.0, -0.0, 31.9, 32.0, 127.9, 128.0, 129.0, -129.0, -256.0, 300.0, -300.0, 1e9, -1e9, float('nan'), float('inf'), float('-inf'))]
    cases = [{'floats': [a, b]} for a in edges for b in edges]
    vals = pool(rng, 300, -300.0, 300.0)
    cases += [{'floats': [rng.choice(vals), rng.choice(vals)]} for _ in range(2000)]
    cases += [{'floats': [fb(32.0 * rng.randrange(-8, 8) - 128.0 + rng.choice([0, 0, 1e-3, -1e-3])), fb(32.0 * rng.randrange(-8, 8) - 128.0 + rng.choice([0, 0, 1e-3]))]} for _ in range(500)]
    leaf_run.run(c, 0x4AD7A0, 'grid_cell_index', COMMON, cases, regs=('r0',), size=124)


@test('leaf_date_to_day_number', sources=COMMON + ME)
def date_number(c):
    rng = random.Random(16)
    years = [1999, 2000, 2001, 2004, 2100, 2400, 1900, 1600, 1000, 4, 0, 1, 100, 400, -4, -100, -400, 1996, 2096, 1999 - 400, 0xFFFFFFFF, 0x7FFFFFFF & 0xFFFFF, 0x80000000, 2000 - 1000, 2000 - 800, 2000 - 200, 2000 - 96, 2000 - 4, 2000 - 1, 2000 - 100, 2000 - 300]
    cases = [{'ints': [y & 0xFFFFFFFF, m, d]} for y in years for m in (1, 2, 3, 4, 12) for d in (1, 28, 31)]
    cases += [{'ints': [rng.randrange(-6000, 9000) & 0xFFFFFFFF, rng.randrange(0, 15), rng.randrange(0, 40)]} for _ in range(3000)]
    cases += [{'ints': [rng.getrandbits(32) >> rng.randrange(0, 32), rng.getrandbits(4), rng.getrandbits(32) >> rng.randrange(0, 32)]} for _ in range(500)]
    leaf_run.run(c, 0x3D32CC, 'date_to_day_number', COMMON, cases, regs=('r0',), size=248)


@test('leaf_size_constant_140294', sources=COMMON + ME)
def size_const(c):
    leaf_run.run(c, 0x3239BC, 'size_constant_140294', COMMON, [{'ints': []}, {'ints': [1, 2, 3]}], regs=('r0',), size=24)


@test('leaf_wave_sizes', sources=SOUND + ME)
def wave_sizes(c):
    rng = random.Random(17)
    samples = list(range(0, 80)) + [0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFE, 13, 14, 15, 27, 28, 29, 0x3FFFFFFF] + [rng.getrandbits(rng.randrange(1, 33)) for _ in range(800)]
    fmts = [0, 1, 2, 3, 4, 5, 0xFFFFFFFF, 0x100, 0x80000003]
    cases = [{'ints': [s, f]} for s in samples for f in fmts[:4]] + [{'ints': [rng.getrandbits(32), f]} for f in fmts for _ in range(20)]
    leaf_run.run(c, 0x413B34, 'wave_bytes_for_samples', SOUND, cases, regs=('r0',), size=112)
    leaf_run.run(c, 0x413F10, 'wave_frame_bytes_for_samples', SOUND, cases, regs=('r0',), size=108)


def fast_exp_index(x):
    """The table index the original's exp forms, by float arithmetic (to leave out the arguments that put it beyond the table)."""
    s = f32(f32(1.4426950216293335) * x)
    if s != s:
        k = 0
    else:
        k = max(-2 ** 31, min(2 ** 31 - 1, int(s))) if abs(s) < 2 ** 31 else (2 ** 31 - 1 if s > 0 else -2 ** 31)
    k = ((k & 0xFFFF) ^ 0x8000) - 0x8000
    r = f32(x - f32(f32(k) * f32(0.6931471824645996)))
    r = f32(f32(0.6931471824645996) + r)
    t = f32(r * f32(23.083120346069336))
    if t != t or t < 0:
        return 0
    return int(t) & 0xFFFF if t < 2 ** 32 else 0xFFFF


@test('leaf_fast_exp', sources=ENGINE + ME)
def fast_exp(c):
    rng = random.Random(18)
    xs = [fb(v) for v in (0.0, -0.0, 1.0, -1.0, 0.5, 10.0, -10.0, 20.0, -20.0, 88.0, -88.0, 100.0, -100.0, 0.6931471824645996, 1e-30, 30000.0, -30000.0)]
    xs += [fb(rng.uniform(-30, 30)) for _ in range(2500)] + [fb(rng.uniform(-200, 200)) for _ in range(800)] + [fb(k * 0.6931471824645996 + d) for k in range(-40, 40) for d in (-1e-4, 0, 1e-4)]
    keep = [b for b in xs if fast_exp_index(struct.unpack('<f', struct.pack('<I', b & 0xFFFFFFFF))[0]) < 33]
    c.check(len(keep) > 3000, 'enough arguments keep the index inside the table (%d of %d)' % (len(keep), len(xs)))
    cases = [{'floats': [b & 0xFFFFFFFF]} for b in keep]
    leaf_run.run(c, 0x490628, 'fast_exp', ENGINE, cases, regs=('s0',), size=128)


@test('leaf_fast_log', sources=ENGINE + ME)
def fast_log(c):
    rng = random.Random(19)
    xs = [fb(v) for v in (0.0, -0.0, 1.0, 2.0, 0.5, 10.0, -1.0, float('inf'), float('nan'), 1e-30, 1e30, 1.9999999)]
    xs += [fb(2.0 ** rng.uniform(-60, 60)) for _ in range(2500)] + [rng.getrandbits(32) for _ in range(1500)] + [(e << 23) | rng.getrandbits(23) for e in range(0, 256) for _ in range(3)]
    xs += [(0x7F << 23) | (i << 15) | d for i in range(256) for d in (0, 0x7FFF)]
    cases = [{'floats': [b]} for b in xs]
    leaf_run.run(c, 0x4906A8, 'fast_log', ENGINE, cases, regs=('s0',), size=124)
