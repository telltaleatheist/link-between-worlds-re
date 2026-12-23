"""The C library's float sine, cosine, tangent, power (USA 0x0059163C, 0x005909A0, 0x00591804, 0x00590EC8 with its
tail at 0x00591550), exponential (0x00590B1C) and arc tangent (0x0059069C, with 0x0058FBFC), and their large-argument reduction (0x005919C4), run as the original code in Unicorn and as
src/crt/arm_mathf.h on the same inputs, compared bit for bit, NaNs included, with the errno each leaves
(0x007A9140, 0 before each call).

Inputs are drawn at the code's edges: zeros of both signs, denormals, the 2^-12, pi/4 and 12867.57 boundaries of the
reduction and the floats beside them, the floats nearest whole multiples of pi/2 up to the largest float (where the
reduced value is smallest and tan's -1/x is largest), every exponent, infinities and NaNs; for powf, each special case
against each, negative x with whole and fractional y, x beside 1, tiny and huge y, and results at the edges of
overflow and underflow; for atan2f, each special against each, pairs either side of every exponent boundary of its
paths (0x18 and 0xFD, 27 and 26 binades apart, the close-in-size test), both scalings and ratios near 1/2 and 1; then
random bit patterns from a fixed seed."""
import math
import os
import random
import struct
import subprocess
import sys

import arm_original
import native
from check import test

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))
import objects_run  # noqa: E402  (the condition test and the literal finder)

ROOT = native.ROOT
SIN, COS, TAN, POW, RRED, ATAN2, CLASSIFY, EXP = 0x0059163C, 0x005909A0, 0x00591804, 0x00590EC8, 0x005919C4, 0x0059069C, 0x0058FBFC, 0x00590B1C
ERRNO = 0x007A9140
FMOD, REM, CASES = 0x00590DEC, 0x00691F88, 0x00114D80
SIZES = {SIN: 456, COS: 380, TAN: 432, RRED: 324, POW: 1908, FMOD: 220, REM: 296,
         CASES: 160, ATAN2: 624, CLASSIFY: 44, EXP: 560}   # docs/port-inventory.tsv
SRC = ['src/crt/arm_mathf.h', 'src/crt/arm_mathf_tables.h', 'src/crt/arm_float.h', 'src/crt/arm_mul_fz.h', 'tests/assets/mathf_cli.cpp',
       'tests/native/quiet_faults.h', 'tests/differential/test_mathf.py']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / 'mathf_cli'
        cmd = [native.compiler(), native.std_flag(), '-O2', '-ffp-contract=off', '-fno-fast-math', '-Wall',
               '-I' + str(ROOT / 'src' / 'crt'), str(ROOT / 'tests/assets/mathf_cli.cpp'), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('mathf_cli did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def fl(b):
    return struct.unpack('<f', struct.pack('<I', b & 0xFFFFFFFF))[0]


def near(b, n=2):
    return [(b + d) & 0xFFFFFFFF for d in range(-n, n + 1)]


SPECIAL = [0x00000000, 0x80000000, 0x00000001, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00400000, 0x00800000, 0x80800000,
           0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000, 0x7F800001, 0xFF800001, 0x7FBFFFFF,
           0x7FC12345, 0x3F800000, 0xBF800000, 0x3F000000, 0x40000000, 0xC0000000]


def angles():
    v = list(SPECIAL)
    for b in (0x39800000, 0x3F490FDB, 0x46490E49):   # 2^-12, pi/4, the reduction's large path
        for s in (0, 0x80000000):
            v += [x | s for x in near(b, 3)]
    # floats nearest k * pi/2, at small and large k and at every power of two of k
    ks = list(range(1, 200)) + [2 ** e + d for e in range(8, 128) for d in (-1, 0, 1)]
    for k in ks:
        a = k * math.pi / 2
        if a < 3.4e38:
            b = bits(a)
            v += near(b, 2) + [x | 0x80000000 for x in near(b, 1)]
    # floats whose reduced value is known to be tiny (the hardest cases for float reduction)
    for b in (0x5922AA80, 0x6A1C8460, 0x4B9A8E5E, 0x58A02E70, 0x7EE8B29B, 0x71A3DA4B, 0x6E1F2D6E, 0x4F72D3F1):
        v += near(b, 2) + [x | 0x80000000 for x in near(b, 1)]
    for e in range(0, 255):
        v += [(e << 23) | m for m in (0, 1, 0x2AAAAA, 0x400000, 0x7FFFFF)]
    rng = random.Random(140)
    v += [rng.getrandbits(32) for _ in range(6000)]
    v += [bits(rng.uniform(-20000, 20000)) for _ in range(3000)]
    v += [bits(rng.uniform(-7, 7)) for _ in range(3000)]
    return v


def pow_pairs():
    ys = SPECIAL + [0x40400000, 0xC0400000, 0x40800000, 0xC0800000, 0x3E800000, 0xBF000000, 0x4B000000, 0x4B000001,
                    0x4B800000, 0xCB000001, 0x3F800001, 0x3F7FFFFF, 0x1F000000, 0x9F000000, 0x1E800000, 0x7F000000,
                    0xFF000000, 0x7F000001, 0x42FE0000, 0xC2FE0000, 0x43000000, 0xC3000000, 0x4F000000, 0xCF000000]
    xs = SPECIAL + [0xC0400000, 0x3E800000, 0xBE800000, 0x41200000, 0xC1200000, 0x3F7FF000, 0x3F801000, 0x3F7FEFFF,
                    0x3F801001, 0x3F7FFFFF, 0x3F800001, 0xBF800001, 0x00000003, 0x80000003, 0x7F000000, 0x00FFFFFF]
    p = [(x, y) for x in xs for y in ys]
    rng = random.Random(1400)
    for _ in range(4000):   # x near 1, the short path and its edges
        p.append((0x3F800000 + rng.randint(-0x1200, 0x1200), rng.getrandbits(32)))
    for _ in range(4000):   # ordinary values
        p.append((bits(rng.uniform(0, 100)), bits(rng.uniform(-30, 30))))
    for _ in range(3000):   # negative x, whole y odd and even
        p.append((bits(-rng.uniform(0, 10)), bits(float(rng.randint(-40, 40)))))
    for _ in range(3000):   # results at the edges of overflow and underflow: y * log2(x) near +-126, 128, 149, 192
        x = rng.uniform(0.01, 100)
        if abs(math.log2(x)) < 1e-3:
            continue
        t = rng.choice([126, 127, 128, 149, 150, 191, 192, 193, -125, -126, -127, -149, -150, -192, -193])
        y = (t + rng.uniform(-1.5, 1.5)) / math.log2(x)
        p.append((bits(x), bits(y)))
    for _ in range(3000):
        p.append((rng.getrandbits(32), rng.getrandbits(32)))
    for _ in range(1000):   # tiny and huge y
        p.append((bits(rng.uniform(0, 4)), (rng.getrandbits(1) << 31) | (rng.randint(0, 0x3D) << 23) | rng.getrandbits(23)))
        p.append((bits(rng.uniform(0, 4)), (rng.getrandbits(1) << 31) | (0xFE << 23) | rng.getrandbits(23)))
    return p


class Coverage:
    """Which instructions of the original's functions ran, and whether each condition held and failed."""

    def __init__(self, o, starts):
        from unicorn import UC_HOOK_CODE
        from unicorn import arm_const as A
        self.o, self.code = o, arm_original.code_bin_path().read_bytes()
        self.ranges = [(a, SIZES[a]) for a in starts]
        self.seen = {}
        code = self.code

        def on_code(uc, pc, sz, user):
            e = self.seen.setdefault(pc, [0, 0, 0])
            e[0] += 1
            cc = struct.unpack_from('<I', code, pc - 0x100000)[0] >> 28
            if cc < 14:
                f = uc.reg_read(A.UC_ARM_REG_CPSR) >> 28
                e[1 if objects_run._cond(cc, bool(f & 8), bool(f & 4), bool(f & 2), bool(f & 1)) else 2] += 1

        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in self.ranges]
        o.uc.ctl_flush_tb()   # code translated before the hooks were added would not call them

    def check(self, c, name, waive):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()
        waived = {(pc, k) for reason, items in waive for pc, k in items}
        missing = []
        for a, n in self.ranges:
            lits = objects_run._literal_words(self.code, a, a + n)
            for pc in range(a, a + n, 4):
                if pc in lits:
                    continue
                e = self.seen.get(pc)
                if not e:
                    if (pc, 'run') not in waived:
                        missing.append('%08X never ran' % pc)
                    continue
                if struct.unpack_from('<I', self.code, pc - 0x100000)[0] >> 28 < 14:
                    if not e[1] and (pc, 'held') not in waived:
                        missing.append('%08X condition never held' % pc)
                    if not e[2] and (pc, 'failed') not in waived:
                        missing.append('%08X condition never failed' % pc)
        c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing)))


POW_WAIVE = [
    ('words of the literal pool the finder does not count: padding (0x005914E4, 0x005914F4) and the second word of '
     'the double 1.0 loaded at 0x00591214', [(0x005914E4, 'run'), (0x005914F4, 'run'), (0x005914FC, 'run')]),
    ('a product under flush-to-zero is never a denormal, so the tail\'s result never classifies as one (0x0058FBFC '
     'answering 4)', [(0x005915C0, 'held')]),
]


def run_native(lines):
    r = subprocess.run([str(exe())], input=''.join(l + '\n' for l in lines), capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('mathf_cli stopped with %d: %s' % (r.returncode, r.stderr[-500:]))
    return [tuple(int(w, 16) if i == 0 else int(w) for i, w in enumerate(l.split())) for l in r.stdout.splitlines()]


def original(o, addr, floats):
    o.write(ERRNO, b'\0' * 4)
    r = o.call(addr, [], floats)
    return r[2], struct.unpack('<i', o.read(ERRNO, 4))[0]


def compare(c, name, inputs, ours, theirs, second='errno'):
    c.check(len(ours) == len(inputs), '%s: ours answered %d of %d' % (name, len(ours), len(inputs)))
    bad = [(i, t, u) for i, (t, u) in enumerate(zip(theirs, ours)) if t != u]
    for i, t, u in bad[:8]:
        c.check(False, '%s(%s): original %08x %s %d, ours %08x %s %d'
                % (name, ', '.join('%08x' % w for w in inputs[i]), t[0], second, t[1], u[0], second, u[1]))
    c.check(not bad, '%s: %d of %d differ' % (name, len(bad), len(inputs)))


def one_arg(c, name, addr, op, waive=()):
    o = arm_original.original()
    xs = angles()
    cover = Coverage(o, [addr])
    theirs = [original(o, addr, [x]) for x in xs]
    cover.check(c, name, waive)
    compare(c, name, [(x,) for x in xs], run_native(['%s %08x' % (op, x) for x in xs]), theirs)


@test('mathf_sinf', sources=SRC)
def sinf(c):
    one_arg(c, 'sinf', SIN, 'sin')


@test('mathf_cosf', sources=SRC)
def cosf(c):
    one_arg(c, 'cosf', COS, 'cos')


@test('mathf_tanf', sources=SRC)
def tanf(c):
    one_arg(c, 'tanf', TAN, 'tan')


@test('mathf_reduce', sources=SRC)
def reduce_large(c):
    """The reduction alone, for the arguments it is called with: |x| from 12867.57, infinities and NaNs."""
    o = arm_original.original()
    xs = [x for x in angles() if (x & 0x7FFFFFFF) >= 0x46490E49]
    q = arm_original.HEAP + 0x100
    cover = Coverage(o, [RRED])
    theirs = []
    for x in xs:
        o.write(q, b'\0' * 4)
        r = o.call(RRED, [q, x], [x])
        theirs.append((r[2], struct.unpack('<i', o.read(q, 4))[0]))
    cover.check(c, 'reduce', ())
    compare(c, 'reduce', [(x,) for x in xs], run_native(['rred %08x' % x for x in xs]), theirs, 'quadrant')


@test('mathf_powf', sources=SRC)
def powf(c):
    o = arm_original.original()
    ps = pow_pairs()
    cover = Coverage(o, [POW])
    theirs = [original(o, POW, [x, y]) for x, y in ps]
    cover.check(c, 'powf', POW_WAIVE)
    compare(c, 'powf', ps, run_native(['pow %08x %08x' % p for p in ps]), theirs)


def atan2_pairs():
    vals = SPECIAL + [0x0C000000, 0x0BFFFFFF, 0x0C000001, 0x7E800000, 0x7E7FFFFF, 0x7E800001, 0x3F000000, 0x3F000001,
                      0x3EFFFFFF, 0x4D000000, 0x32800000, 0x4D800000, 0x32000000, 0x40400000, 0xC0400000, 0x00FFFFFF,
                      0x01000000, 0x0C800000, 0x7F000000, 0xFF000000, 0x8C000000, 0xFE800000]
    p = [(y, x) for y in vals for x in vals]
    rng = random.Random(690)

    def f(e, sign=None):
        return ((rng.getrandbits(1) if sign is None else sign) << 31) | (e << 23) | rng.getrandbits(23)

    for _ in range(3000):   # binades apart: either side of 27 and -26
        ex = rng.randint(0x19, 0xE0)
        d = rng.choice([25, 26, 27, 28, 29, -24, -25, -26, -27, -28])
        if 0x18 <= ex + d < 0xFD:
            p.append((f(ex + d), f(ex)))
    for _ in range(4000):   # close in size: the half path, either sign, and just past it
        x = rng.getrandbits(32) & 0x8FFFFFFF | 0x30000000
        y = ((x & 0x7FFFFFFF) + rng.randint(-0x900000, 0x900000)) | (rng.getrandbits(1) << 31)
        p += [(y, x), (x, y)]
    for _ in range(3000):   # both small or both huge: the scalings; one small, one huge
        p.append((f(rng.randint(0, 0x17)), f(rng.randint(0, 0x7F))))
        p.append((f(rng.randint(0xFD, 0xFE)), f(rng.randint(0x80, 0xFE))))
        p.append((f(rng.randint(0, 0x17)), f(rng.randint(0x80, 0xFE))))
        p.append((f(rng.randint(0x80, 0xFE)), f(rng.randint(0, 0x17))))
    for _ in range(3000):   # ratios near 1/2 and 1
        x = rng.uniform(-100, 100)
        p.append((bits(x * rng.choice([0.5, -0.5, 1, -1, 2, -2]) * (1 + rng.uniform(-1e-3, 1e-3))), bits(x)))
    for _ in range(6000):
        p.append((rng.getrandbits(32), rng.getrandbits(32)))
    for _ in range(4000):
        p.append((bits(rng.uniform(-1000, 1000)), bits(rng.uniform(-1000, 1000))))
    return p


ATAN2_WAIVE = [
    ('a quotient under flush-to-zero is never a denormal, so 0x0058FBFC never answers 4 for it and 0x005919B4 is never '
     'called (the header\'s FIX (A))', [(0x005907B0, 'held')]),
    ('0x0058FBFC is only asked of the quotient of a y over an x 27 binades larger, which is never infinite or a NaN',
     [(0x0058FC18, 'held')]),
]


@test('mathf_atan2f', sources=SRC)
def atan2f(c):
    o = arm_original.original()
    ps = atan2_pairs()
    cover = Coverage(o, [ATAN2, CLASSIFY])
    theirs = [original(o, ATAN2, [y, x]) for y, x in ps]
    cover.check(c, 'atan2f', ATAN2_WAIVE)
    compare(c, 'atan2f', ps, run_native(['atan2 %08x %08x' % p for p in ps]), theirs)


# The float library's tables as the original has them, in arm_mathf_tables.h's order: (address, words).
TABLES = [(0x006C3A04, 8), (0x006C388C, 32), (0x006C390C, 16), (0x006C394C, 16), (0x006C398C, 16)]


@test('mathf_tables', sources=SRC)
def tables(c):
    """The tables our code computes from their formulas (src/crt/arm_mathf_tables.h: 2/pi's bits, 16 log2(1 + i/16) in
    two parts, 2^(i/16) and its two parts) against the player's code.bin, every word: the proof that none differs."""
    code = open(os.environ['ALBW_CODE_BIN'], 'rb').read()
    want = []
    for at, n in TABLES:
        want += list(struct.unpack_from('<%dI' % n, code, at - 0x00100000))
    r = subprocess.run([str(exe())], input='tables 0\n', capture_output=True, text=True, timeout=60)
    c.check(r.returncode == 0, 'mathf_cli stopped with %d: %s' % (r.returncode, r.stderr[-500:]))
    got = [int(w, 16) for w in r.stdout.split()]
    c.check(len(got) == len(want), 'tables: ours gave %d words of %d' % (len(got), len(want)))
    at = [a + 4 * i for a, n in TABLES for i in range(n)]
    bad = ['0x%08X: the original %08x, ours %08x' % (a, w, g) for a, w, g in zip(at, want, got) if w != g]
    c.check(not bad, 'tables: %d words differ: %s' % (len(bad), '; '.join(bad[:8])))


def exponents():
    """Every special, the edges of the code's paths (2^-24, 84 and 104) and of its results (the largest float, the smallest
    normal), beside each quarter of ln 2 and half way between two, and random values and patterns."""
    v = list(SPECIAL)
    for b in (0x33800000, 0x42A80000, 0x42D00000, 0x42B17218, 0x42AEAC50, 0x42CE8ED0):
        for s in (0, 0x80000000):
            v += [x | s for x in near(b, 4)]
    for n in range(-620, 621):
        for part in (0, 0.5):
            v += near(bits((n + part) * math.log(2) / 4), 1)
    rng = random.Random(452)
    v += [bits(rng.uniform(-110, 110)) for _ in range(8000)]
    v += [bits(rng.uniform(-2, 2)) for _ in range(4000)]
    v += [(rng.getrandbits(1) << 31) | (rng.randint(100, 134) << 23) | rng.getrandbits(23) for _ in range(4000)]
    v += [rng.getrandbits(32) for _ in range(4000)]
    return v


EXP_WAIVE = [
    ('a product under flush-to-zero is never a denormal, so 0x0058FBFC never answers 4 for the result and 0x005919B4 is '
     'never called for one', [(0x00590CCC, 'held')]),
]


@test('mathf_expf', sources=SRC)
def expf(c):
    """expf (0x00590B1C) with the errno it leaves, and that its three tables of four are every fourth word of powf's, which ours
    takes them from."""
    o = arm_original.original()
    xs = exponents()
    cover = Coverage(o, [EXP])
    theirs = [original(o, EXP, [x]) for x in xs]
    cover.check(c, 'expf', EXP_WAIVE)
    compare(c, 'expf', [(x,) for x in xs], run_native(['exp %08x' % x for x in xs]), theirs)
    code = arm_original.code_bin_path().read_bytes()
    word = lambda a: struct.unpack_from('<I', code, a - 0x00100000)[0]
    for own, powers in ((0x006C385C, 0x006C390C), (0x006C386C, 0x006C394C), (0x006C387C, 0x006C398C)):
        c.check([word(own + 4 * i) for i in range(4)] == [word(powers + 16 * i) for i in range(4)], 'the table at 0x%08X' % own)


def fmod_pairs():
    """Each special against each, x a whole or half multiple of y (the ties) and beside one, x and y far apart in size,
    y the smallest normals (remainders that would be denormal), denormals, and random patterns."""
    vals = SPECIAL + [0x40400000, 0xC0400000, 0x3E800000, 0x41200000, 0xC1200000, 0x00800001, 0x00FFFFFF, 0x01000000,
                      0x7F000000, 0x00000003, 0x4B000000, 0x4B800001]
    p = [(x, y) for x in vals for y in vals]
    rng = random.Random(590)
    for _ in range(4000):   # x = (n + 1/2) y and beside it: ties to even and their neighbors
        y = rng.uniform(0.01, 100) * rng.choice((1, -1))
        n = rng.randint(0, 2 ** rng.randint(1, 23))
        x = (n + rng.choice((0.5, 0, 1, 0.25))) * y * rng.choice((1, -1))
        p += [(b, bits(y)) for b in near(bits(x), 1)]
    for _ in range(3000):   # far apart: many quotient bits
        p.append(((rng.getrandbits(1) << 31) | (rng.randint(100, 0xFE) << 23) | rng.getrandbits(23),
                  (rng.getrandbits(1) << 31) | (rng.randint(1, 60) << 23) | rng.getrandbits(23)))
    for _ in range(3000):   # y among the smallest normals
        p.append((rng.getrandbits(32) & 0x87FFFFFF, (rng.getrandbits(1) << 31) | (rng.randint(1, 3) << 23) |
                  rng.getrandbits(23)))
    for _ in range(2000):   # x denormal or zero against ordinary y
        p.append(((rng.getrandbits(1) << 31) | rng.getrandbits(rng.choice((0, 1, 23))), bits(rng.uniform(-50, 50))))
    for _ in range(6000):
        p.append((rng.getrandbits(32), rng.getrandbits(32)))
    for _ in range(4000):
        p.append((bits(rng.uniform(-1000, 1000)), bits(rng.uniform(-30, 30))))
    return p


FMOD_WAIVE = [
    ('the C library\'s case table is shared: the word fmod\'s remainder gives it (0x3EFFFFED) has bit 31 clear and no '
     'action below 4 or of 4, so the paths for other words never run',
     [(0x00114D88, 'held'), (0x00114DDC, 'failed')] + [(a, 'run') for a in (0x00114DE0, 0x00114DE4, 0x00114DE8,
                                                                          0x00114DF4, 0x00114E0C)]),
    ('not instructions: the case table\'s word after the call (0x0069208C) and the jump table\'s first slot, a no-op '
     'the computed jump lands past (0x00114DF0)', [(0x0069208C, 'run'), (0x00114DF0, 'run')]),
]


@test('mathf_fmodf', sources=SRC)
def fmodf(c):
    """fmodf (0x00590DEC) with the errno it leaves, and the remainder under it (0x00691F88 with its special cases
    0x00692084 over 0x00114D80) called on its own, so an infinite x reaches it too."""
    o = arm_original.original()
    ps = fmod_pairs()
    cover = Coverage(o, [FMOD, REM, CASES])
    theirs = [original(o, FMOD, [x, y]) for x, y in ps]
    rems = [(o.call(REM, [x, y])[0], 0) for x, y in ps]
    cover.check(c, 'fmodf', FMOD_WAIVE)
    compare(c, 'fmodf', ps, run_native(['fmod %08x %08x' % p for p in ps]), theirs)
    compare(c, 'remainder', ps, run_native(['rem %08x %08x' % p for p in ps]), rems, 'zero')
