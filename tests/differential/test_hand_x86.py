"""Hand ports of the 32 upstream functions whose compiled-as-is code differs on x86-64 (docs/arm-arithmetic.md, "x86-64"): a NaN's bits, a
float cut to an integer outside its range (or a NaN), an integer divide by zero, and two loops whose stores reach their own counter or whose
result depends on a host's undefined behavior. Each runs as the original code in Unicorn and as ours (tests/assets/leaf_cli.cpp) on the same
registers and bytes, compared bit for bit (a float result that is a NaN must be 0x7FC00000 in ours: checked apart, because the runner
accepts any NaN there), with every instruction and both outcomes of every condition reached (tests/leaf/leaf_run.py)."""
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
from check import SPECIAL_F32, float_inputs, is_nan_bits, test

ARITH = ['src/crt/arm_arith.h', 'src/crt/arm_float.h', 'src/game/common/field_access.h']
VEC = ['src/game/engine/vec_leaves.h', 'src/game/engine/vec_leaves.cpp'] + ARITH
FLT = ['src/game/common/float_leaves.h', 'src/game/common/float_leaves.cpp', 'src/game/crt/float_to_s64.h', 'src/game/crt/float_to_s64.cpp'] + ARITH
REC = ['src/game/common/record_leaves.h', 'src/game/common/record_leaves.cpp'] + ARITH
S64 = ['src/game/crt/float_to_s64.h', 'src/game/crt/float_to_s64.cpp', 'src/crt/arm_arith.h']
SEQ = ['src/platform/audio/seq_math.h', 'src/platform/audio/seq_math.cpp']
ME = ['tests/differential/test_hand_x86.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'src/crt/arm_float.h']

ORDINARY = [0x3F800000, 0xBF800000, 0x40000000, 0x3F000000, 0xC0A00000, 0x41200000, 0x42C80000, 0x3DCCCCCD]


def fb(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def word(w):
    return struct.pack('<I', w & 0xFFFFFFFF)


class Gen:
    """Float bit patterns drawn on purpose: ordinary numbers most of the time, the specials (zeros, denormals, limits, infinities, NaNs with
    payloads) often, anything now and then."""

    def __init__(self, seed):
        self.rng = random.Random(seed)
        self.special = float_inputs(60, seed + 1)

    def f(self, kind=None):
        r = self.rng
        k = kind or r.choice(['ord', 'ord', 'small', 'special', 'special', 'any'])
        if k == 'ord':
            return fb(r.uniform(-8, 8))
        if k == 'small':
            return fb(float(r.randrange(-6, 7)) / r.choice([1, 2, 4]))
        if k == 'special':
            return r.choice(self.special)
        return r.getrandbits(32)

    def words(self, n, kind=None):
        return [self.f(kind) for _ in range(n)]

    def buf(self, size, kind=None):
        """size bytes of float patterns."""
        return b''.join(word(w) for w in self.words(size // 4, kind))


def put(buf, offset, *words):
    b = bytearray(buf)
    for k, w in enumerate(words):
        b[offset + 4 * k:offset + 4 * k + 4] = word(w)
    return bytes(b)


def check_nans(c, name, cases):
    """A NaN in the result register must be the default NaN, as the 3DS gives (the runner takes any NaN)."""
    bad = [(cs, g[4]) for cs, g in zip(cases, leaf_run.ours(None, name, cases)) if is_nan_bits(int(g[4], 16)) and int(g[4], 16) != 0x7FC00000]
    c.check(not bad, '%s: a NaN result that is not 0x7FC00000: %s' % (name, bad[:3]))


def run(c, addr, name, srcs, cases, size, **kw):
    kw.setdefault('regs', ())     # a function that returns nothing leaves r0 as it was
    leaf_run.run(c, addr, name, srcs, cases, size=size, **kw)


def one_vec(g, n=12):
    return g.buf(n)


@test('hand_copy_position_raised', sources=VEC + ME)
def t_copy_position(c):
    g = Gen(1281)
    for addr in (0x524898, 0x52B2BC, 0x551D70):
        cases = []
        for _ in range(160):
            cs = {'ints': [0, 0], 'bufs': [g.buf(0x3DC), g.buf(12)], 'ptr_regs': [0, 1]}
            cases.append(cs)
        cases += [{'ints': [0, 0], 'bufs': [g.buf(0x3DC)], 'ptr_regs': [0]} for _ in range(3)]          # out is null
        cases += [{'ints': [0, 0], 'bufs': [g.buf(0x3DC)], 'ptr_regs': [0, 1], 'alias': {1: (0, 0x3D0)}} for _ in range(20)]   # out is the source
        cases += [{'ints': [0, 0], 'bufs': [g.buf(0x3DC)], 'ptr_regs': [0, 1], 'alias': {1: (0, 0x3CC)}} for _ in range(10)]   # overlapping by a word
        run(c, addr, 'copy_position_raised', VEC, cases, 56)


@test('hand_normalize_or_copy_3e1980', sources=VEC + ME)
def t_normalize_or_copy(c):
    g = Gen(1282)
    cases = []
    for _ in range(260):
        v = g.buf(12, g.rng.choice([None, 'ord', 'small']))
        if g.rng.random() < 0.15:
            v = b'\0' * 12 if g.rng.random() < 0.5 else put(v, 0, 0x80000000, 0, 0x80000000)   # a zero (and negative zeros) length
        cases.append({'ints': [0, 0, 0], 'bufs': [g.buf(12), v, g.buf(12)], 'ptr_regs': [0, 1, 2]})
    cases += [{'ints': [0, 0, 0], 'bufs': [g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {2: 0}} for _ in range(10)]
    cases += [{'ints': [0, 0, 0], 'bufs': [g.buf(12), g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {0: 1}} for _ in range(10)]
    run(c, 0x3E1980, 'normalize_or_copy', VEC, cases, 104)


@test('hand_set_vector_length_68a3ec', sources=VEC + ME)
def t_set_vector_length(c):
    g = Gen(1283)
    cases = []
    for _ in range(300):
        v = g.buf(12, g.rng.choice([None, 'ord', 'small']))
        if g.rng.random() < 0.15:
            v = b'\0' * 12
        cases.append({'ints': [0], 'floats': [g.f()], 'bufs': [v], 'ptr_regs': [0]})
    cases += [{'ints': [0], 'floats': [w], 'bufs': [b'\0' * 12], 'ptr_regs': [0]} for w in (0, 0x80000000, 0x3F800000, 0x7FC00000)]
    run(c, 0x68A3EC, 'set_vector_length', VEC, cases, 108, regs=('r0',))


@test('hand_normalize_vector_into_68a458', sources=VEC + ME)
def t_normalize_into(c):
    g = Gen(1284)
    cases = []
    for _ in range(300):
        v = g.buf(12, g.rng.choice([None, 'ord', 'small']))
        if g.rng.random() < 0.15:
            v = b'\0' * 12
        cases.append({'ints': [0, 0], 'bufs': [g.buf(12), v], 'ptr_regs': [0, 1]})
    cases += [{'ints': [0, 0], 'bufs': [g.buf(12)], 'ptr_regs': [0, 1], 'alias': {1: 0}} for _ in range(20)]
    run(c, 0x68A458, 'normalize_vector_into', VEC, cases, 92, regs=('s0',))
    check_nans(c, 'normalize_vector_into', cases)


@test('hand_lerp_vector_68a560', sources=VEC + ME)
def t_lerp(c):
    g = Gen(1285)
    cases = [{'ints': [0, 0, 0], 'floats': [g.f()], 'bufs': [g.buf(12), g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2]} for _ in range(300)]
    cases += [{'ints': [0, 0, 0], 'floats': [g.f()], 'bufs': [g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {2: 0}} for _ in range(15)]
    cases += [{'ints': [0, 0, 0], 'floats': [g.f()], 'bufs': [g.buf(12), g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {0: 1}} for _ in range(15)]
    run(c, 0x68A560, 'lerp_vector', VEC, cases, 64)


@test('hand_add_velocity_3ee36c', sources=VEC + ME)
def t_add_velocity(c):
    g = Gen(1286)
    cases = [{'ints': [0], 'bufs': [g.buf(0x5C)], 'ptr_regs': [0]} for _ in range(300)]
    run(c, 0x3EE36C, 'add_velocity', VEC, cases, 52)


@test('hand_spring_step_14d994', sources=VEC + ME)
def t_spring(c):
    g = Gen(1287)
    cases = [{'ints': [0], 'floats': [g.f(), g.f(), g.f()], 'bufs': [g.buf(8)], 'ptr_regs': [0]} for _ in range(400)]
    run(c, 0x14D994, 'spring_step', VEC, cases, 32)


@test('hand_copy_segment_and_measure_1215c0', sources=VEC + ME)
def t_segment(c):
    g = Gen(1288)
    cases = [{'ints': [0], 'bufs': [g.buf(0x1E0)], 'ptr_regs': [0]} for _ in range(300)]
    run(c, 0x1215C0, 'copy_segment_and_measure', VEC, cases, 116)


@test('hand_sample_curve_689f5c', sources=VEC + ME)
def t_curve(c):
    g = Gen(1289)
    cases = []
    for _ in range(500):
        n = g.rng.choice([0, 1, 2, 3, 4, 5, 8])
        kind = g.rng.choice(['neg', 'unit', 'unit', 'upto', 'special'])
        if kind == 'neg':
            x = fb(-g.rng.uniform(0, 5)) if g.rng.random() < 0.7 else g.rng.choice([0x80000000, 0xFF800000, 0xFF7FFFFF, 0x80000001])
        elif kind == 'unit' or n == 0:
            x = fb(g.rng.uniform(0, 1)) if n > 0 else fb(g.rng.uniform(0, 0.9))
        elif kind == 'upto':
            x = fb(g.rng.uniform(0, n) / max(n - 1, 1) if g.rng.random() < 0.5 else float(g.rng.randrange(0, 2)))
        else:
            x = g.rng.choice([0x00000001, 0x007FFFFF, 0x00800000, 0x3F800000, 0x3F7FFFFF, 0x7FC00000, 0xFFC00000, 0x7F800001])
        cases.append({'ints': [0, 0], 'floats': [x], 'bufs': [bytes([0, 0, 0, n]), g.buf(0x80, 'ord')], 'ptr_regs': [0, 1]})
    # a NaN, an infinity and big numbers: the index is where the VFP's cut puts it (0 for a NaN; a huge one is held at the limit and is not run here)
    for w in (0x7FC00000, 0xFFC00000, 0x7F800001, 0x80000000, 0x00000001, 0x3F800000, 0xBF800000, 0xFF800000):
        cases.append({'ints': [0, 0], 'floats': [w], 'bufs': [bytes([0, 0, 0, 4]), g.buf(0x80, 'ord')], 'ptr_regs': [0, 1]})
    run(c, 0x689F5C, 'sample_curve', VEC, cases, 112, regs=('s0',))
    check_nans(c, 'sample_curve', cases)


@test('hand_lower_value_2d3b08_2d3c54', sources=FLT + ME)
def t_lower(c):
    g = Gen(1290)
    for addr, name in ((0x2D3B08, 'lower_value_by_300'), (0x2D3B54, 'lower_value_by_150'), (0x2D3B74, 'lower_value_by_150'), (0x2D3B94, 'lower_value_by_300'),
                       (0x2D3BB4, 'lower_value_by_150'), (0x2D3BD4, 'lower_value_by_150'), (0x2D3BF4, 'lower_value_by_150'), (0x2D3C14, 'lower_value_by_75'),
                       (0x2D3C34, 'lower_value_by_75'), (0x2D3C54, 'lower_value_by_75')):
        cases = [{'ints': [0], 'bufs': [g.buf(0x20)], 'ptr_regs': [0]} for _ in range(200)]
        run(c, addr, name, FLT, cases, 32)


@test('hand_scale_pair_37c320', sources=FLT + ME)
def t_scale_pair(c):
    g = Gen(1291)
    cases = []
    for _ in range(300):
        b = bytearray(g.buf(0x4C))
        b[0x48] = g.rng.choice([0, 1, 2, 0xFF]); b[0x49] = g.rng.getrandbits(8)
        cases.append({'ints': [0], 'floats': [g.f()], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x37C320, 'scale_pair_when_active', FLT, cases, 56)


@test('hand_set_clamped_value_413f7c', sources=FLT + SEQ + ME)
def t_clamped(c):
    g = Gen(1292)
    cases = []
    for _ in range(400):
        a = g.f()
        b = bytearray(g.buf(0x48))
        r = g.rng.random()
        if r < 0.3:   # the value already there: a + 1 as the original computes it, or its clamp
            v = struct.unpack('<f', word(a))[0]
            b[0x44:0x48] = word(fb(v + 1.0) if v == v and abs(v) < 1e30 else a) if r < 0.2 else word(0)
        b[0x20:0x22] = bytes([g.rng.getrandbits(8), g.rng.getrandbits(8)])
        cases.append({'ints': [0], 'floats': [a], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    cases += [{'ints': [0], 'floats': [a], 'bufs': [put(bytes(0x48), 0x44, w)], 'ptr_regs': [0]} for a, w in
              ((0xBF800000, 0), (0xBF800000, 0x80000000), (0xC0000000, 0), (0x7FC00000, 0x7FC00000), (0x7FC00000, 0xFFC00000), (0x3F800000, 0x40000000))]
    run(c, 0x413F7C, 'set_clamped_value_44', FLT + SEQ, cases, 68)


@test('hand_append_vertex_41f5e4', sources=FLT + ME)
def t_vertex(c):
    g = Gen(1293)
    cases = []
    size = 0x88 + 16 * 260
    for _ in range(400):
        b = bytearray(g.buf(size, g.rng.choice([None, 'ord'])))
        n = g.rng.choice([0, 1, 5, 40, 86, 86, 87, 88, 90, 200, 255, g.rng.randrange(0, 90)])
        b[0x30] = n
        for k in range(4):
            b[0x5F8 + k] = g.rng.choice([0, 0, 1, 2, 3, 0x7F, 0xFF, g.rng.getrandbits(8)])
        if g.rng.random() < 0.5:
            b[0x608:0x60C] = word(g.rng.choice([0x3F800000, 0x3F800001, 0x3F7FFFFF, 0x40000000, 0x80000000, 0xBF800000, 0x7FC00000, 0x7F800000, 0xFFC00000, fb(g.rng.uniform(0.5, 3))]))
        cases.append({'ints': [0], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x41F5E4, 'append_vertex', FLT, cases, 232)


@test('hand_set_squared_radius_4f86fc', sources=FLT + ME)
def t_squared(c):
    g = Gen(1294)
    cases = [{'ints': [0, g.rng.getrandbits(8) | (g.rng.getrandbits(24) << 8)], 'floats': [g.f()], 'bufs': [g.buf(0x854)], 'ptr_regs': [0]} for _ in range(300)]
    run(c, 0x4F86FC, 'set_squared_radius', FLT, cases, 32)


@test('hand_set_scale_from_distance_280948', sources=FLT + ME)
def t_scale_from_distance(c):
    g = Gen(1295)
    cases = []
    for _ in range(400):
        b = bytearray(g.buf(0x470, g.rng.choice([None, 'ord'])))
        r = g.rng.random()
        if r < 0.5:   # a distance in 0..6 and around the ends of the ramp
            b[0x468:0x46C] = word(fb(g.rng.choice([0.0, 5.0, 2.5, g.rng.uniform(-1, 7), 1e-3])))
            b[0x3D4:0x3D8] = word(fb(g.rng.choice([0.0, 5.0, g.rng.uniform(-1, 7)])))
        cases.append({'ints': [0], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x280948, 'set_scale_from_distance', FLT, cases, 124)


@test('hand_ease_scale_2b8afc', sources=FLT + ME)
def t_ease(c):
    g = Gen(1296)
    cases = [{'ints': [0], 'bufs': [g.buf(0x4F0)], 'ptr_regs': [0]} for _ in range(300)]
    run(c, 0x2B8AFC, 'ease_scale_toward_one', FLT, cases, 56)


@test('hand_settle_value_31a110', sources=FLT + ME)
def t_settle(c):
    g = Gen(1297)
    cases = []
    for _ in range(300):
        b = bytearray(g.buf(0x7C8))
        b[0x420:0x424] = word(g.rng.choice([0, 1, 19, 20, 21, 22, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, g.rng.getrandbits(32), g.rng.randrange(0, 40)]))
        cases.append({'ints': [0], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x31A110, 'settle_value_478', FLT, cases, 84)


@test('hand_counter_score_224fb8', sources=FLT + ME)
def t_score(c):
    g = Gen(1298)
    cases = []
    for _ in range(600):
        a = g.rng.choice([g.rng.getrandbits(32), g.rng.randrange(0, 200), 0x7FFFFFFF, 0x80000000, 0xFFFFFFF0])
        k = g.rng.choice([g.rng.getrandbits(32), g.rng.randrange(0, 150), 0x7FFFFFF0, 0xFFFFFFF1])
        if g.rng.random() < 0.6:
            k = (a - 15 - g.rng.choice([-5, 0, 1, 49, 50, 51, 55, 59, 60, 61, 100])) & 0xFFFFFFFF
        cases.append({'ints': [0, k], 'floats': [g.f()], 'bufs': [put(bytes(0x470), 0x468, a)], 'ptr_regs': [0]})
    run(c, 0x224FB8, 'counter_score', FLT, cases, 92, regs=('r0',))


@test('hand_round_times_60_429f94', sources=FLT + ME)
def t_round60(c):
    g = Gen(1299)
    cases = [{'floats': [g.f()]} for _ in range(500)]
    cases += [{'floats': [w]} for w in SPECIAL_F32]
    cases += [{'floats': [fb(v / 120.0)]} for v in range(-300, 300)]
    run(c, 0x429F94, 'round_times_60', FLT, cases, 56, regs=('r0',))


@test('hand_set_nonnegative_40d914', sources=FLT + ME)
def t_nonneg(c):
    g = Gen(1300)
    cases = [{'ints': [0], 'floats': [g.f()], 'bufs': [g.buf(0xC8)], 'ptr_regs': [0]} for _ in range(300)]
    cases += [{'ints': [0], 'floats': [w], 'bufs': [g.buf(0xC8)], 'ptr_regs': [0]} for w in SPECIAL_F32]
    run(c, 0x40D914, 'set_nonnegative_c4', FLT, cases, 28)


@test('hand_step_index_2ab1cc', sources=FLT + ME)
def t_step_index(c):
    g = Gen(1301)
    cases = []
    for a in list(range(0, 40)) + [255]:
        for _ in range(12):
            b = g.rng.choice([0, 1, 2, 3, 5, -1, -2, -5, 0x7FFFFFFF, 0x80000000, g.rng.getrandbits(32), g.rng.randrange(-10, 10)])
            cc = g.rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x80000000, g.rng.getrandbits(32), g.rng.randrange(0, 5)])
            cases.append({'ints': [a, b & 0xFFFFFFFF, cc & 0xFFFFFFFF]})
    run(c, 0x2AB1CC, 'step_index', FLT, cases, 124, regs=('r0',))


@test('hand_start_turn_2f14ec', sources=FLT + ME)
def t_turn(c):
    g = Gen(1302)
    cases = []
    for _ in range(500):
        dur = g.rng.choice([0, 1, 2, 3, 60, 255, g.rng.getrandbits(32), g.rng.randrange(0, 600), 0xFFFFFFFF])
        deg = g.rng.choice([g.f(), fb(g.rng.uniform(-720, 720)), fb(g.rng.uniform(-400, 400))])
        cases.append({'ints': [0, dur], 'floats': [g.f(), deg], 'bufs': [g.buf(0xC80)], 'ptr_regs': [0]})
    # the cut to 64 bits: where it stops fitting, in both signs, an infinity and a NaN
    for w in (0x5F000000, 0xDF000000, 0x5EFFFFFF, 0xDF000001, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000, 0x7F7FFFFF, 0xFF7FFFFF, 0x4EFFFFFF):
        cases.append({'ints': [0, 60], 'floats': [fb(1.0), fb(struct.unpack('<f', word(w))[0] / 11930465.0) if w & 0x7F800000 != 0x7F800000 else w], 'bufs': [g.buf(0xC80)], 'ptr_regs': [0]})
    run(c, 0x2F14EC, 'start_turn', FLT, cases, 112)


@test('hand_advance_phase_41d698', sources=FLT + SEQ + ME)
def t_phase(c):
    g = Gen(1303)
    cases = []
    for _ in range(600):
        b = bytearray(g.buf(0x20, g.rng.choice([None, 'ord'])))
        limit = g.rng.choice([0, 5, 100, 0xFFFFFFFF, g.rng.getrandbits(32), g.rng.randrange(0, 300)])
        cur = g.rng.choice([0, limit, g.rng.randrange(0, 300), g.rng.getrandbits(32), max(limit - g.rng.randrange(0, 10), 0)])
        b[0x8:0xC] = word(limit); b[0x10:0x14] = word(cur & 0xFFFFFFFF)
        b[0x4:0x8] = word(g.rng.choice([fb(1.0), fb(5.0), fb(0.0), fb(-2.0), g.f(), fb(g.rng.uniform(0, 100)), 0x80000000, 0x7FC00000]))
        b[0xE] = g.rng.choice([0, 1, 100, 127, 255]); b[0x1C] = g.rng.choice([0, 0, 1]); b[0x1D] = g.rng.choice([0, 1])   # the two flags are booleans, as the game stores them
        if g.rng.random() < 0.5:
            b[0x14:0x18] = word(g.rng.choice([fb(g.rng.uniform(0, 3)), 0x3F7FFFFF, 0x3F800000, 0x7FC00000, 0x80000000, fb(-0.5)]))
        d = g.rng.choice([0, 1, 5, 16, 1000, 100000, -1, -1000, 0x7FFFFFFF, 0x80000000, g.rng.getrandbits(32), g.rng.randrange(0, 5000)])
        cases.append({'ints': [0, d & 0xFFFFFFFF], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    for rate, d in ((0x7F800000, 0), (0x7F800000, 1), (0x7F7FFFFF, 0x7FFFFFFF)):    # inf * 0: a NaN made by the multiply (x86's sign is the other one)
        b = bytearray(g.buf(0x20, 'ord'))
        b[0x8:0xC] = word(0); b[0x10:0x14] = word(0); b[0x4:0x8] = word(rate); b[0x1C] = 1
        cases.append({'ints': [0, d], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x41D698, 'advance_phase', FLT + SEQ, cases, 188)


@test('hand_chase_integer_51d2cc', sources=FLT + ME)
def t_chase(c):
    g = Gen(1304)
    cases = []
    for _ in range(500):
        val = g.rng.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, g.rng.getrandbits(32), g.rng.randrange(0, 1000)])
        tgt = g.rng.choice([0, 1000, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, g.rng.getrandbits(32), g.rng.randrange(0, 1000)])
        cases.append({'ints': [0, tgt], 'floats': [g.f()], 'bufs': [word(val)], 'ptr_regs': [0]})
    run(c, 0x51D2CC, 'chase_integer', FLT, cases, 40)


@test('hand_round_angle_51d134', sources=FLT + ME)
def t_round_angle(c):
    g = Gen(1312)
    cases = []
    ns = [8, 1, 2, 3, 4, 7, 16, 36, 360, 1000, 0, -1, -8, 0x7FFFFFFF, -0x80000000, 0x10000000]
    for n in ns:
        for val in (0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x0FFFFFFF, 0x10000000, 0xF0000000):
            cases.append({'ints': [0, n & 0xFFFFFFFF], 'bufs': [word(val)], 'ptr_regs': [0]})
    for _ in range(300):
        n = g.rng.choice(ns + [g.rng.randrange(1, 100000), g.rng.getrandbits(32)])
        cases.append({'ints': [0, n & 0xFFFFFFFF], 'bufs': [word(g.rng.getrandbits(32))], 'ptr_regs': [0]})
    run(c, 0x51D134, 'round_angle', FLT, cases, 84)


@test('hand_chase_angle_5142f8', sources=FLT + ME)
def t_chase_angle(c):
    g = Gen(1311)
    val = [0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 5, 0xFFFFFFFB, 1000, 0xFFFFFC18]
    cases = [{'ints': [0], 'bufs': [put(g.buf(0x3F0), 0x3E8, g.rng.choice(val + [g.rng.getrandbits(32)]))], 'ptr_regs': [0]} for _ in range(200)]
    run(c, 0x5142F8, 'chase_angle_toward_zero', FLT, cases, 20)


@test('hand_start_ramp_489a8c', sources=FLT + ME)
def t_ramp(c):
    g = Gen(1305)
    cases = []
    for _ in range(500):
        b = bytearray(g.buf(0x14, g.rng.choice([None, 'ord'])))
        a, bb = g.f(), g.f()
        if g.rng.random() < 0.2:
            b[0x4:0x8] = word(a)                  # already there
        elif g.rng.random() < 0.5:
            bb = fb(g.rng.uniform(-3, 3)); a = fb(g.rng.uniform(-50, 50))
        cases.append({'ints': [0], 'floats': [a, bb], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    cases += [{'ints': [0], 'floats': [w, fb(1.0)], 'bufs': [put(bytes(0x14), 4, v)], 'ptr_regs': [0]} for w, v in
              ((0, 0x80000000), (0x80000000, 0), (0x7FC00000, 0x7FC00000), (fb(2.0), 0x7F800000), (0, fb(1e30)))]
    run(c, 0x489A8C, 'start_ramp', FLT, cases, 76)


@test('hand_init_motion_vectors_1e5b90', sources=FLT + ME)
def t_motion(c):
    g = Gen(1306)
    cases = [{'ints': [0, g.rng.getrandbits(8) | (g.rng.getrandbits(24) << 8)], 'floats': [g.f() for _ in range(5)], 'bufs': [g.buf(0x4B0)], 'ptr_regs': [0]} for _ in range(300)]
    run(c, 0x1E5B90, 'init_motion_vectors', FLT, cases, 84)


@test('hand_read_entry_words_56b678', sources=REC + ME)
def t_entry(c):
    g = Gen(1307)
    cases = []
    for _ in range(300):
        off = g.rng.choice([0x10, 0x14, 0x20, 0x40, 0x60, 0x08, 0x0C, 0x30])
        b = bytearray(g.rng.getrandbits(8) for _ in range(0x100))
        b[4:8] = word(off)
        b[off:off + 4] = word(g.rng.choice([0, 1, 2, 3, 4, 5, 0xFFFFFFFF, g.rng.getrandbits(32)]))
        cases.append({'ints': [0, 0], 'bufs': [bytes(b), bytes(g.rng.getrandbits(8) for _ in range(16))], 'ptr_regs': [0, 1]})
    # out inside the table: the entry is read again after each store
    for k in range(40):
        b = bytearray(g.rng.getrandbits(8) for _ in range(0x100))
        b[4:8] = word(0x20)
        b[0x20:0x24] = word(g.rng.choice([1, 2, 3, 4, 5]))
        cases.append({'ints': [0, 0], 'bufs': [bytes(b)], 'ptr_regs': [0, 1], 'alias': {1: (0, g.rng.choice([0x1C, 0x20, 0x24, 0x28, 0x10]))}})
    run(c, 0x56B678, 'read_entry_words', REC, cases, 96)


@test('hand_clear_entry_arrays_40d0f0', sources=REC + ME)
def t_clear(c):
    g = Gen(1308)
    cases = []
    for _ in range(300):
        b = bytearray(g.rng.getrandbits(8) for _ in range(0x130))
        b[0x10E] = g.rng.choice([0, 1, 0xFF, g.rng.getrandbits(8)])
        b[0x10D] = g.rng.choice([0, 1, 2, 5, 20, 21, 22, 23, 24, 40, 67, 100, 255, g.rng.randrange(0, 30)])
        cases.append({'ints': [0], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    run(c, 0x40D0F0, 'clear_entry_arrays', REC, cases, 84)


@test('hand_string_hash_mod_11f198', sources=REC + ME)
def t_hash(c):
    g = Gen(1309)
    cases = []
    for _ in range(400):
        n = g.rng.choice([0, 1, 2, 5, 12, 40])
        body = bytes(g.rng.choice([g.rng.randrange(1, 128), g.rng.randrange(128, 256), g.rng.randrange(97, 123)]) for _ in range(n))
        mod = g.rng.choice([0, 0, 1, 2, 7, 97, 255, 1000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, g.rng.getrandbits(32), g.rng.randrange(1, 100)])
        cases.append({'ints': [0, mod], 'bufs': [body + b'\0' + bytes(g.rng.getrandbits(8) for _ in range(4))], 'ptr_regs': [0]})
    run(c, 0x11F198, 'string_hash_mod', REC, cases, 64, regs=('r0',))


@test('hand_float_bits_to_s64_114608', sources=S64 + ME)
def t_s64(c):
    g = Gen(1310)
    cases = []
    for w in list(SPECIAL_F32) + g.words(600, 'any') + g.words(300, 'ord'):
        cases.append({'ints': [w, g.rng.choice([0, 1, 0x80000000, 0xFFFFFFFF, g.rng.getrandbits(32)])]})
    for e in range(0x60, 0xC0):                      # every exponent around the 64-bit range, both signs
        for sign in (0, 0x80000000):
            cases.append({'ints': [sign | (e << 23) | g.rng.getrandbits(23), g.rng.getrandbits(32)]})
    cases += [{'ints': [0xDF000000 + d, 0]} for d in (-1, 0, 1)] + [{'ints': [0x5F000000 + d, 0]} for d in (-1, 0, 1)]
    run(c, 0x114608, 'float_bits_to_s64', S64, cases, 100, regs=('r0', 'r1'))


@test('hand_cross_product_3e2298', sources=VEC + ME)
def t_cross(c):
    g = Gen(1312)
    cases = [{'ints': [0, 0, 0], 'bufs': [g.buf(12), g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2]} for _ in range(400)]
    cases += [{'ints': [0, 0, 0], 'bufs': [g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {2: 0}} for _ in range(15)]
    cases += [{'ints': [0, 0, 0], 'bufs': [g.buf(12), g.buf(12), g.buf(12)], 'ptr_regs': [0, 1, 2], 'alias': {0: 1}} for _ in range(15)]
    run(c, 0x3E2298, 'cross_product', VEC, cases, 52)


@test('hand_normalize_vector_to_3fbe8c', sources=VEC + ME)
def t_normalize_to(c):
    g = Gen(1313)
    cases = []
    for _ in range(300):
        v = g.buf(12, g.rng.choice([None, 'ord', 'small']))
        if g.rng.random() < 0.15:
            v = b'\0' * 12
        cases.append({'ints': [0, 0], 'bufs': [g.buf(12), v], 'ptr_regs': [0, 1]})
    cases += [{'ints': [0, 0], 'bufs': [g.buf(12), g.buf(12)], 'ptr_regs': [0, 1], 'alias': {0: 1}} for _ in range(10)]
    run(c, 0x3FBE8C, 'normalize_vector_to', VEC, cases, 92, regs=('r0',))


@test('hand_set_nonnegative_3c_407f88', sources=FLT + ME)
def t_nonneg3c(c):
    g = Gen(1314)
    cases = [{'ints': [0], 'floats': [g.f()], 'bufs': [g.buf(0x40)], 'ptr_regs': [0]} for _ in range(300)]
    cases += [{'ints': [0], 'floats': [w], 'bufs': [g.buf(0x40)], 'ptr_regs': [0]} for w in SPECIAL_F32]
    run(c, 0x407F88, 'set_nonnegative_3c', FLT, cases, 28)


@test('hand_move_to_position_408794', sources=VEC + ME)
def t_move(c):
    g = Gen(1315)
    cases = []
    for _ in range(400):
        b = bytearray(g.buf(0x88))
        b[0x80] = g.rng.choice([0, 0, 1, 0xFF])
        cases.append({'ints': [0, 0], 'bufs': [bytes(b), g.buf(12)], 'ptr_regs': [0, 1]})
    cases += [{'ints': [0, 0], 'bufs': [g.buf(0x88)], 'ptr_regs': [0, 1], 'alias': {1: (0, 0x60)}} for _ in range(20)]
    run(c, 0x408794, 'move_to_position', VEC, cases, 84)


@test('hand_multiply_mtx34_mtx33_4916ec', sources=VEC + ME)
def t_mtx(c):
    g = Gen(1316)
    cases = [{'ints': [0, 0, 0], 'bufs': [g.buf(36), g.buf(48), g.buf(36)], 'ptr_regs': [0, 1, 2]} for _ in range(300)]
    cases += [{'ints': [0, 0, 0], 'bufs': [g.buf(36), g.buf(48), g.buf(36)], 'ptr_regs': [0, 1, 2], 'alias': {0: 2}} for _ in range(20)]
    cases += [{'ints': [0, 0, 0], 'bufs': [b'', g.buf(48), g.buf(36)], 'ptr_regs': [0, 1, 2], 'alias': {0: 1}} for _ in range(20)]
    run(c, 0x4916EC, 'multiply_mtx34_mtx33', VEC, cases, 212)


@test('hand_scale_twelve_floats_491afc', sources=VEC + ME)
def t_twelve(c):
    g = Gen(1317)
    cases = [{'ints': [0], 'floats': [g.f()], 'bufs': [g.buf(48)], 'ptr_regs': [0]} for _ in range(400)]
    run(c, 0x491AFC, 'scale_twelve_floats', VEC, cases, 64)


@test('hand_grow_bounds_68b200', sources=VEC + ME)
def t_bounds(c):
    g = Gen(1318)
    cases = [{'ints': [0, 0], 'bufs': [g.buf(24), g.buf(12)], 'ptr_regs': [0, 1]} for _ in range(500)]
    run(c, 0x68B200, 'grow_bounds', VEC, cases, 148)


@test('hand_hermite_segment_68c7e0', sources=FLT + ME)
def t_hermite(c):
    g = Gen(1319)
    cases = [{'floats': [g.f() for _ in range(7)]} for _ in range(500)]
    cases += [{'floats': [fb(g.rng.uniform(0, 1)), 0, fb(g.rng.uniform(0, 255)), 0, fb(1.0), fb(g.rng.uniform(0, 255)), fb(1.0)]} for _ in range(100)]
    run(c, 0x68C7E0, 'hermite_segment', FLT, cases, 68, regs=('s0',))
    check_nans(c, 'hermite_segment', cases)


@test('hand_blend_bytes_51d3ec', sources=FLT + ME)
def t_blend(c):
    g = Gen(1320)
    cases = []
    for _ in range(400):
        t = g.rng.choice([g.f(), fb(g.rng.uniform(0, 1)), fb(g.rng.uniform(-0.5, 1.5)), fb(1.0), fb(0.0)])
        cases.append({'ints': [0, 0, 0], 'floats': [t], 'bufs': [g.buf(4), bytes(g.rng.getrandbits(8) for _ in range(4)), bytes(g.rng.getrandbits(8) for _ in range(4))], 'ptr_regs': [0, 1, 2]})
    cases += [{'ints': [0, 0, 0], 'floats': [fb(g.rng.uniform(0, 1))], 'bufs': [bytes(g.rng.getrandbits(8) for _ in range(8)), b'', bytes(g.rng.getrandbits(8) for _ in range(4))],
               'ptr_regs': [0, 1, 2], 'alias': {1: (0, g.rng.choice([0, 1, 2, 3]))}} for _ in range(20)]
    run(c, 0x51D3EC, 'blend_bytes', FLT, cases, 288)
