"""The scalar-pointer functions of src/game/engine (the vector and matrix helpers): each runs as the original code in Unicorn and as
ours on the same bytes in emulated memory, compared bit for bit (a float that is not a number only has to be one on both sides). The
cases cover edge floats, random matrices, singular matrices (for the inverses' zero-determinant branch) and every output that is also an
input (aliasing). Coverage of the original's instructions and conditions is checked as in test_leaves.py."""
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
from check import SPECIAL_F32, test

ENG = ['src/game/engine/vec_math.h', 'src/game/engine/vec_math.cpp', 'src/game/engine/mtx_math.h', 'src/game/engine/mtx_math.cpp']
ME = ['tests/differential/test_leaf_ptr.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h']


def fb(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def pack(words):
    return b''.join(struct.pack('<I', w & 0xFFFFFFFF) for w in words)


def pool(rng, n):
    out = list(SPECIAL_F32) + [fb(v) for v in (0.0, -0.0, 1.0, -1.0, 2.0, 0.5, -0.5, 3.0)]
    for _ in range(n):
        out.append(fb(rng.uniform(-4, 4)) if rng.random() < 0.7 else fb(float(rng.randrange(-3, 4))))
    return out


def fwords(rng, n, mode):
    """n float bit patterns: ordinary numbers, whole numbers, or anything (the specials and every bit pattern)."""
    if mode == 'whole':
        return [fb(float(rng.randrange(-3, 4))) for _ in range(n)]
    if mode == 'ordinary':
        return [fb(rng.uniform(-4, 4)) for _ in range(n)]
    p = pool(rng, 20)
    return [rng.choice(p) if rng.random() < 0.7 else rng.getrandbits(32) for _ in range(n)]


def singular3(rng, words_per_row, rows=3):
    """A matrix whose first three columns are dependent, so the determinant is zero (or a signed zero)."""
    kind = rng.randrange(4)
    m = [[fb(float(rng.randrange(-3, 4))) for _ in range(words_per_row)] for _ in range(rows)]
    if kind == 0:
        m = [[0] * words_per_row for _ in range(rows)]
    elif kind == 1:
        m[1] = list(m[0])
    elif kind == 2:
        m[2] = [0x80000000] * words_per_row
    else:
        for j in range(words_per_row):
            m[2][j] = m[0][j]
    return [w for row in m for w in row]


def make_cases(rng, sizes, count, outs=1, special_gen=None, ints=None, floats=0):
    """sizes: the float count of each pointer argument (the first `outs` are outputs); the pointers go to r0, r1, ... in order."""
    cases = []
    for n in range(count):
        mode = ('whole', 'ordinary', 'any')[n % 3]
        bufs = [pack(fwords(rng, s, mode)) for s in sizes]
        if special_gen and n % 5 == 4:
            bufs = special_gen(rng, bufs)
        cs = {'bufs': bufs, 'ptr_regs': list(range(len(sizes)))}
        if ints is not None:
            cs['ints'] = [0] * len(sizes) + list(ints(rng))
            cs['ints'] = (cs['ints'] + [0] * 4)[:4]
        if floats:
            cs['floats'] = fwords(rng, floats, mode)
        cases.append(cs)
    # aliasing: each output that has an input of at least its size also sits on that input
    extra = []
    for cs in cases[: count // 2]:
        for o in range(outs):
            for i in range(outs, len(sizes)):
                if sizes[i] >= sizes[o]:
                    a = dict(cs)
                    a['alias'] = {o: i}
                    extra.append(a)
    return cases + extra


def check_ptr(c, addr, name, size, sizes, count=600, outs=1, seed=1, waive=(), regs=(), **kw):
    rng = random.Random(seed)
    cases = make_cases(rng, sizes, count, outs=outs, **kw)
    leaf_run.run(c, addr, name, ENG, cases, regs=regs, fbuf=True, waive=waive, size=size)


@test('leaf_ptr_fills', sources=ENG + ME)
def fills(c):
    for addr, name, size, n in ((0x115570, 'mtx33_zero', 28, 9), (0x11591C, 'mtx34_zero', 32, 12), (0x11593C, 'mtx34_identity', 36, 12),
                                (0x115B14, 'mtx44_zero', 40, 16), (0x115B3C, 'mtx44_identity', 44, 16)):
        check_ptr(c, addr, name, size, [n], count=8)


@test('leaf_ptr_matrix_moves', sources=ENG + ME)
def moves(c):
    check_ptr(c, 0x1151D8, 'mtx33_from_mtx34', 20, [9, 12], outs=1, seed=2)
    check_ptr(c, 0x1151F8, 'mtx34_from_mtx33_translation', 32, [12, 9, 3], outs=1, seed=3)
    check_ptr(c, 0x115234, 'mtx44_from_mtx34_row', 16, [16, 12, 4], outs=1, seed=4)
    check_ptr(c, 0x115244, 'mtx44_from_mtx33_translation_row', 36, [16, 9, 3, 4], outs=1, seed=5)
    check_ptr(c, 0x1158E0, 'mtx34_transpose_rotation', 60, [12, 12], outs=1, seed=6)
    check_ptr(c, 0x115A90, 'mtx44_transpose', 56, [16], outs=1, seed=7)


@test('leaf_ptr_shader_constants', sources=ENG + ME)
def shader_constants(c):
    rng = random.Random(8)
    for addr, name, size, no, ni in ((0x1150CC, 'mtx34_to_shader_constants', 60, 13, 12), (0x115108, 'mtx44_to_shader_constants', 76, 17, 16)):
        cases = []
        for n in range(300):
            cs = {'bufs': [pack(fwords(rng, no, 'any')), pack(fwords(rng, ni, 'any'))], 'ptr_regs': [0, 1], 'ints': [0, 0, rng.getrandbits(32), 0]}
            cases.append(cs)
        leaf_run.run(c, addr, name, ENG, cases, regs=(), fbuf=False, size=size)


@test('leaf_ptr_transform', sources=ENG + ME)
def transform(c):
    check_ptr(c, 0x115074, 'mtx34_transform_point', 60, [3, 12, 3], outs=1, seed=9)
    check_ptr(c, 0x115CA8, 'mtx34_transform_point_copy', 60, [3, 12, 3], outs=1, seed=10)
    check_ptr(c, 0x115D18, 'mtx34_transform_vector', 60, [3, 12, 3], outs=1, seed=11)
    check_ptr(c, 0x115CE4, 'mtx33_transform_vector', 52, [3, 9, 3], outs=1, seed=12)


@test('leaf_ptr_multiply', sources=ENG + ME)
def multiply(c):
    check_ptr(c, 0x115268, 'mtx22_multiply', 52, [4, 4, 4], outs=1, seed=13)
    check_ptr(c, 0x11549C, 'mtx33_multiply', 168, [9, 9, 9], outs=1, seed=14)
    check_ptr(c, 0x1157FC, 'mtx34_multiply', 228, [12, 12, 12], outs=1, seed=15)
    check_ptr(c, 0x114E74, 'mtx34_multiply', 228, [12, 12, 12], outs=1, seed=60)   # its copy, the same arithmetic
    check_ptr(c, 0x115960, 'mtx44_multiply', 304, [16, 16, 16], outs=1, seed=16)
    check_ptr(c, 0x491F5C, 'mtx33_mul_mtx34', 284, [12, 9, 12], outs=1, seed=57)
    check_ptr(c, 0x492078, 'mtx34_mul_mtx33', 244, [12, 12, 9], outs=1, seed=58)
    check_ptr(c, 0x492604, 'mtx44_mul_mtx34', 380, [16, 16, 12], outs=1, seed=59)


def singular_buf(rng, bufs, words, rows, per):
    return [pack(singular3(rng, per, rows))[: words * 4].ljust(words * 4, b'\x00')] + bufs[1:]


@test('leaf_ptr_inverse', sources=ENG + ME)
def inverse(c):
    def sing9(rng, bufs):
        return [bufs[0], pack(singular3(rng, 3))]

    def sing12(rng, bufs):
        w = singular3(rng, 4)
        return [bufs[0], pack(w + [rng.getrandbits(32)] * 0)]

    # The determinant's sum (t0 + t1) + t2 is -0.0 only when each t is -0.0, i.e. each product of three entries in it has the sign
    # the six products' parity forbids (every entry sits in exactly two of them), so the compare against 0x80000000 never finds one:
    # the condition after it (cmpne r2, #0) cannot fail. The waiver below is that proof.
    check_ptr(c, 0x11529C, 'mtx33_inverse', 260, [9, 9], outs=1, seed=17, count=1500, special_gen=sing9, waive=[(0x1152E4, 'failed')])
    check_ptr(c, 0x1153A0, 'mtx33_inverse_transpose', 252, [9, 9], outs=1, seed=18, count=1500, special_gen=sing9, waive=[(0x1153E8, 'failed')])
    check_ptr(c, 0x11558C, 'mtx34_inverse', 328, [12, 12], outs=1, seed=19, count=1500, special_gen=sing12, waive=[(0x1155E4, 'failed')])
    # 0x00114F58: the same, but a zero determinant leaves the output as it was and answers 0
    check_ptr(c, 0x114F58, 'mtx34_try_inverse', 284, [12, 12], outs=1, seed=61, count=1500, special_gen=sing12,
              waive=[(0x114FB0, 'failed')], regs=('r0',))
    check_ptr(c, 0x1156D4, 'mtx34_inverse_transpose_rotation', 296, [12, 12], outs=1, seed=20, count=1500, special_gen=sing12, waive=[(0x11572C, 'failed')])


@test('leaf_ptr_angle_table_pair', sources=ENG + ME)
def angle_pair(c):
    rng = random.Random(21)
    cases = []
    for n in range(800):
        ang = rng.getrandbits(32) if n % 2 else rng.choice([0, 0xFFFFFFFF, 0x00FFFFFF, 0x01000000, 0x80000000, 0x7FFFFFFF, 0xFF000000, 0xFE123456, 1, 0x40000000])
        cases.append({'bufs': [pack([rng.getrandbits(32)]), pack([rng.getrandbits(32)])], 'ptr_regs': [0, 1], 'ints': [0, 0, ang, 0]})
    leaf_run.run(c, 0x115154, 'angle_table_pair', ENG, cases, regs=(), fbuf=False, size=64)


@test('leaf_ptr_vectors', sources=ENG + ME)
def vectors(c):
    check_ptr(c, 0x115C14, 'vec2_normalize', 64, [2], outs=1, seed=22, regs=('s0',))
    check_ptr(c, 0x115DC8, 'vec3_normalize', 72, [3], outs=1, seed=23, regs=('s0',))   # the length too
    for k, (addr, name) in enumerate(((0x115C54, 'vec3_add'), (0x115C70, 'vec3_sub'), (0x115C8C, 'vec3_mul'), (0x115D54, 'vec3_div'), (0x115E10, 'vec3_cross'))):
        check_ptr(c, addr, name, {0x115C54: 28, 0x115C70: 28, 0x115C8C: 28, 0x115D54: 28, 0x115E10: 40}[addr], [3, 3, 3], outs=1, seed=24 + k)
    check_ptr(c, 0x115D70, 'vec3_scale', 24, [3, 3], outs=1, seed=30, floats=1)
    check_ptr(c, 0x115D88, 'vec3_scale_by_reciprocal', 36, [3, 3], outs=1, seed=31, floats=1)
    check_ptr(c, 0x115DAC, 'vec3_scale_add', 28, [3, 3, 3], outs=1, seed=32, floats=1)


CAM = ENG + ['src/game/engine/camera_math.h', 'src/game/engine/camera_math.cpp', 'src/crt/arm_mul_fz.h', 'src/game/common/lz_leaves.h', 'src/game/common/lz_leaves.cpp', 'src/crt/game_sine.h']


def check_cam(c, addr, name, size, sizes, count=600, outs=1, seed=1, waive=(), ints_fn=None, floats=0, special_gen=None, fl_mode=None):
    rng = random.Random(seed)
    cases = make_cases(rng, sizes, count, outs=outs, special_gen=special_gen, ints=ints_fn, floats=floats)
    leaf_run.run(c, addr, name, CAM, cases, regs=(), fbuf=True, waive=waive, size=size)


@test('leaf_ptr_look_at', sources=CAM + ME)
def look_at(c):
    # up == the view direction gives a zero-length x axis (a division by zero in the original); the ordinary cases do not
    check_cam(c, 0x3E1B2C, 'mtx34_look_at', 248, [12, 3, 3, 3], outs=1, seed=40, count=1500)


@test('leaf_ptr_frustum', sources=CAM + ME)
def frustum(c):
    check_cam(c, 0x3E1E9C, 'mtx44_frustum', 164, [16], seed=41, floats=6, count=800)
    check_cam(c, 0x3E18CC, 'mtx44_frustum_oriented', 180, [16], seed=42, floats=6, count=800, ints_fn=lambda rng: [rng.choice([0, 1, 2, 3, 4, 5, 6, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)]), 0, 0])


@test('leaf_ptr_quad8_orient', sources=CAM + ME)
def quad8(c):
    check_cam(c, 0x3E1A70, 'quad8_orient', 188, [8], seed=43, count=900, ints_fn=lambda rng: [rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)]), 0, 0])


def rotation_gen(rng, bufs):
    """A 3x4 whose diagonal makes each branch of the matrix-to-quaternion conversion: a rotation matrix about a random axis."""
    import math
    ax = [rng.uniform(-1, 1) for _ in range(3)]
    n = math.sqrt(sum(a * a for a in ax)) or 1.0
    x, y, z = [a / n for a in ax]
    th = rng.uniform(-3.2, 3.2)
    cs, sn, t = math.cos(th), math.sin(th), 1 - math.cos(th)
    m = [t * x * x + cs, t * x * y - sn * z, t * x * z + sn * y, rng.uniform(-3, 3), t * x * y + sn * z, t * y * y + cs, t * y * z - sn * x, rng.uniform(-3, 3),
         t * x * z - sn * y, t * y * z + sn * x, t * z * z + cs, rng.uniform(-3, 3)]
    return [bufs[0], pack([fb(v) for v in m])]


def to_quat_gen(rng, bufs, three=False):
    if rng.random() < 0.15:   # a diagonal that makes the square root exactly zero in each case
        d = rng.choice([[1, 0, 0, 0, 0, -1, 0, 0, 0, 0, -1, 0], [-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0], [-1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0],
                        [-1, 0, 0, 0, 0, -1, 0, 0, 0, 0, -1, 0], [0] * 12])
        if three:
            d = [d[0], d[1], d[2], d[4], d[5], d[6], d[8], d[9], d[10]]
        return [bufs[0], pack([fb(v) for v in d])]
    b = rotation_gen(rng, bufs)
    if three:
        w = [struct.unpack('<I', b[1][4 * k:4 * k + 4])[0] for k in range(12)]
        b = [b[0], pack([w[0], w[1], w[2], w[4], w[5], w[6], w[8], w[9], w[10]])]
    return b


# The three `vcmp s1, 0; beq` after the square roots skip the division when the root is exactly zero, which needs d + 1 == 0 for d the
# largest diagonal minus the other two. In each case that d = -1 contradicts the branch's own conditions (the x case, for one, needs
# e >= 1 and i >= 1, which makes the trace positive and takes the first branch); a search over rounding-prone values found no input
# either. The waivers are that.
@test('leaf_ptr_mtx34_to_quat', sources=CAM + ME)
def to_quat(c):
    check_cam(c, 0x3E1C24, 'mtx34_to_quat', 420, [4, 12], seed=44, count=4000, special_gen=lambda rng, bufs: to_quat_gen(rng, bufs),
              waive=[(0x3E1CD8, 'held'), (0x3E1D38, 'held'), (0x3E1D84, 'held')])
    check_cam(c, 0x491C08, 'mtx34_to_quat_copy', 368, [4, 12], seed=55, count=4000, special_gen=lambda rng, bufs: to_quat_gen(rng, bufs),
              waive=[(0x491CAC, 'held'), (0x491CFC, 'held'), (0x491D3C, 'held')])
    check_cam(c, 0x4914B4, 'mtx33_to_quat', 368, [4, 9], seed=56, count=4000, special_gen=lambda rng, bufs: to_quat_gen(rng, bufs, True),
              waive=[(0x491558, 'held'), (0x4915A8, 'held'), (0x4915E8, 'held')])


@test('leaf_ptr_quat_multiply', sources=CAM + ME)
def quat_mul(c):
    check_cam(c, 0x48B620, 'quat_multiply', 96, [4, 4, 4], seed=45, count=1200)


@test('leaf_ptr_mtx34_scale_columns', sources=CAM + ME)
def scale_columns(c):
    check_cam(c, 0x4918CC, 'mtx34_scale_columns', 108, [12], seed=46, floats=3, count=800)


@test('leaf_ptr_mtx34_copy', sources=CAM + ME)
def mtx_copy(c):
    check_cam(c, 0x1119F4, 'mtx34_copy', 32, [12, 12], seed=47, count=400)   # includes the output that is the input (nothing is done)


@test('leaf_ptr_fill_words', sources=CAM + ME)
def fill_words(c):
    rng = random.Random(49)
    cases = []
    for n in range(300):
        words = rng.choice([0, 1, 2, 3, 7, 16, 33])
        total = 40
        buf = pack([rng.getrandbits(32) for _ in range(total)])
        start = rng.randrange(0, 4) * 4
        cases.append({'bufs': [buf, b''], 'ptr_regs': [0, 1], 'alias': {1: (0, start + words * 4)}, 'ints': [0, 0, rng.getrandbits(32), 0]}
                     if start == 0 else {'bufs': [buf, b''], 'ptr_regs': [0, 1], 'alias': {1: (0, start + words * 4)}, 'ints': [0, 0, rng.getrandbits(32), 0]})
    leaf_run.run(c, 0x10F8B8, 'fill_words', CAM, cases, regs=(), fbuf=False, size=48)


def lz_stream(rng, out_len, max_run):
    """A packed block (16-byte header, then flag bytes and items) for an output of out_len bytes, and what it unpacks to."""
    out = bytearray()
    items = []
    while len(out) < out_len:
        left = out_len - len(out)
        if len(out) >= 1 and left >= 3 and rng.random() < 0.55:
            dist = rng.randrange(1, min(len(out), 4096) + 1)
            cnt = min(rng.choice([3, 3, 4, 5, 17, 18, 19, 40, 273, rng.randrange(3, 274)]), left, max_run)
            if cnt < 3:
                b = rng.getrandbits(8); out.append(b); items.append(('L', b)); continue
            for _ in range(cnt):
                out.append(out[-dist])
            items.append(('C', dist, cnt))
        else:
            b = rng.getrandbits(8); out.append(b); items.append(('L', b))
    data = bytearray()
    for g in range(0, len(items), 8):
        grp = items[g:g + 8]
        flag = 0
        enc = bytearray()
        for k, it in enumerate(grp):
            if it[0] == 'L':
                flag |= 0x80 >> k
                enc.append(it[1])
            else:
                d, n = it[1] - 1, it[2]
                if n <= 17:
                    enc += bytes([((n - 2) << 4) | (d >> 8), d & 0xFF])
                else:
                    enc += bytes([d >> 8, d & 0xFF, n - 0x12])
        data.append(flag)
        data += enc
    hdr = bytearray(16)
    hdr[0] = 0x10
    hdr[4:8] = out_len.to_bytes(4, 'big')
    return bytes(hdr + data), bytes(out)


@test('leaf_ptr_lz_decompress', sources=CAM + ME)
def lz(c):
    rng = random.Random(50)
    cases = []
    for n in range(500):
        out_len = rng.choice([1, 2, 3, 4, 7, 8, 9, 16, 17, 100, 300, 1000, 5000, rng.randrange(1, 3000)])
        src, want = lz_stream(rng, out_len, 273)
        cases.append({'bufs': [bytes([0xA5]) * (out_len + 8), src + bytes(8)], 'ptr_regs': [0, 1]})
    leaf_run.run(c, 0x115E38, 'lz_decompress', CAM, cases, regs=('r0',), fbuf=False, size=156)


@test('leaf_ptr_game_sin_cos', sources=CAM + ME)
def sin_cos(c):
    rng = random.Random(51)
    vals = [0.0, -0.0, 1.0, -1.0, 0.5, 64.0, 128.0, 255.0, 256.0, 257.0, -256.0, 1e-30, -1e-30, 65535.0, 65536.0, 65537.0, 131072.0, 1e6, -1e6, 1e7]
    vals += [rng.uniform(-300, 300) for _ in range(400)] + [rng.uniform(-70000, 70000) for _ in range(200)] + [float(k) for k in range(-300, 300, 7)]
    cases = [{'floats': [fb(v)], 'bufs': [pack([0]), pack([0])], 'ptr_regs': [0, 1]} for v in vals]
    leaf_run.run(c, 0x3E183C, 'game_sin_cos', CAM, cases, regs=(), fbuf=True, size=144)


@test('leaf_ptr_quat_to_mtx', sources=CAM + ME)
def quat_to_mtx(c):
    check_cam(c, 0x491404, 'quat_to_mtx33', 176, [9, 4], seed=52, count=1200)
    check_cam(c, 0x491B3C, 'quat_to_mtx34', 204, [12, 4], seed=53, count=1200)


@test('leaf_ptr_point_segment_distance2', sources=CAM + ME)
def segment_distance(c):
    rng = random.Random(54)
    cases = []
    for n in range(1500):
        ax, ay = rng.uniform(-3, 3), rng.uniform(-3, 3)
        kind = rng.randrange(6)
        bx, by = (ax + rng.uniform(-3, 3), ay + rng.uniform(-3, 3)) if kind < 4 else ((ax, ay) if kind == 4 else (ax + 1.0, ay))
        along = rng.choice([-0.5, 0.0, 0.25, 0.5, 1.0, 1.5, rng.uniform(-1, 2)])
        px = ax + (bx - ax) * along + rng.uniform(-1, 1) * (kind != 5)
        py = ay + (by - ay) * along + rng.uniform(-1, 1) * (kind != 5)
        if n % 9 == 0:
            px, py, ax, ay, bx, by = [rng.choice([float('nan'), float('inf'), 0.0, -0.0, 1.0]) for _ in range(6)]
        want_t = rng.random() < 0.7
        cs = {'bufs': [pack([fb(px), fb(py)]), pack([fb(ax), fb(ay), fb(bx), fb(by)])] + ([pack([rng.getrandbits(32)])] if want_t else []),
              'ptr_regs': [0, 1] + ([2] if want_t else [])}
        cases.append(cs)
    leaf_run.run(c, 0x49EEDC, 'point_segment_distance2', CAM, cases, regs=('s0',), fbuf=True, size=164)


AUD = ['src/platform/audio/seq_math.h', 'src/platform/audio/seq_math.cpp']


@test('leaf_ptr_audio_fields', sources=CAM + AUD + ME)
def audio_fields(c):
    rng = random.Random(60)
    # Lfo::restart (0x41D66C): the object's words at 0x10..0x1d are reset; everything else of it is left as it was
    cases = [{'bufs': [bytes(rng.getrandbits(8) for _ in range(0x28))], 'ptr_regs': [0]} for _ in range(40)]
    leaf_run.run(c, 0x41D66C, 'lfo_restart', CAM, cases, regs=(), fbuf=False, size=44)
    # Porta::advance (0x41CA24): elapsed (+0x164) up by n, held at total (+0x168)
    cases = []
    for n in range(800):
        elapsed = rng.choice([0, 1, 100, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(0, 5000)])
        total = rng.choice([0, 1, 100, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(0, 5000)])
        step = rng.choice([0, 1, 5, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(0, 50)])
        buf = bytearray(rng.getrandbits(8) for _ in range(0x170))
        buf[0x164:0x168] = struct.pack('<I', elapsed)
        buf[0x168:0x16C] = struct.pack('<I', total)
        cases.append({'bufs': [bytes(buf)], 'ptr_regs': [0], 'ints': [0, step, 0, 0]})
    leaf_run.run(c, 0x41CA24, 'porta_advance', CAM, cases, regs=(), fbuf=False, size=32)


@test('leaf_ptr_f2u64_values', sources=CAM + AUD + ME)
def f2u64(c):
    # 0x6920B0 on the values it converts (the error path, a call out of the runtime for a negative or too large value or a NaN, is not run:
    # the helper stays partial)
    rng = random.Random(61)
    vals = [1.0, 1.5, 2.0, 3.99, 255.5, 65535.9, 1e6, 8388607.5, 8388608.0, 16777216.0, 4294967296.0, 4294967295.0, 1e10, 1e15, 1.8446743e19, 1e-30, 0.5, 0.99999994, 0.0, -0.0]
    vals += [2.0 ** rng.uniform(0, 63.9) for _ in range(500)] + [float(1 << k) + d for k in range(0, 63) for d in (0, 0.5)]
    cases = [{'ints': [fb(v)]} for v in vals if v < 1.8446744073709552e19]
    leaf_run.run(c, 0x6920B0, 'game_f2u64', CAM, cases, regs=('r0', 'r1'), fbuf=False, size=72,
                 waive=[(a, k) for a in range(0x6920B0, 0x692120, 4) for k in ('run', 'held', 'failed') if a >= 0x6920F8] + [(0x6920E8, 'held'), (0x6920C4, 'held')])   # the two branches that go to the error path
