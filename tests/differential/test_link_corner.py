"""Round a corner, his head and the ground told to the sound (docs/link.md, "Round a corner", "His head"; docs/sound.md, "The
ground under his feet"), against the original in Unicorn: the corner on a Link made whole from the player's files, with the lines'
answers made up (every byte of his move part, his speed and every word of each line asked); the ways of his head on drawn and made-up
ways all round, at the edges of each compare and with no number; the C library's arc cosine and square root; and what is told to the
sound."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_made import DRAWN, FILES, ME as MADE, NORMAL, WORLD, start  # noqa: E402

ME = ['tests/differential/test_link_corner.py'] + MADE
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5'] + WORLD + ['lk make', 'ls on']


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


NAN, NEG_NAN, SNAN, INF, NINF = 0x7FC00000, 0xFFC00000, 0x7F800001, 0x7F800000, 0xFF800000
ONE, HALF, MINUS = 0x3F800000, 0x3F000000, 0xBF800000
ODD = [0, 0x80000000, 1, 0x80000001, ONE, MINUS, INF, NINF, NAN, NEG_NAN, SNAN, 0x7F7FFFFF, 0xFF7FFFFF]


def number(r, low=-30.0, high=30.0, odd=0.15):
    return r.choice(ODD) if r.random() < odd else bits(r.uniform(low, high))


def words(values):
    return ' '.join('%x' % v for v in values)


def unit(r):
    v = [r.gauss(0, 1) for _ in range(3)]
    size = math.sqrt(sum(a * a for a in v)) or 1.0
    return [a / size for a in v]


# --- round a corner ---

def corner_ops(r, lines=None, pair=None, walls=None, count=None, ground=None, speed=None, normals=None, angle=None):
    """One corner: he goes along `pair`, with a wall against him."""
    if pair is None:
        way = unit(r)
        way[1] *= 0.3
        pair = [bits(a * r.choice([1.0, 0.05, 4.0])) for a in way]
        if r.random() < 0.15:
            pair = [r.choice([0, 0x80000000, number(r)]) for _ in range(3)]
    way = [struct.unpack('<f', struct.pack('<I', a))[0] for a in pair]
    size = math.sqrt(sum(a * a for a in way)) if all(math.isfinite(a) for a in way) else 0.0
    if count is None:
        count = r.choice([1, 1, 2, 3, 10])
    if normals is None:
        normals = []
        for i in range(max(0, min(count, 10))):
            if size and r.random() < 0.6:
                n = [-a / size + r.gauss(0, 0.12) for a in way]
                s = math.sqrt(sum(a * a for a in n)) or 1.0
                normals.append([bits(a / s) for a in n])
            else:
                normals.append([number(r, -1, 1) for _ in range(3)])
    if walls is None:
        walls = [r.choice([0, 1, 1, 1]) for _ in normals]
    if ground is None:
        ground = (r.choice([0, 0, 0, 0, 1, 8, 9]), r.choice([0, 2, 0x80, 0x82, 0xFFFFFFFF]), r.choice([0, 9, 0xC, 7]))
    fields = [(0x3CC, count & 0xFFFFFFFF), (0x324, ground[0]), (0x328, ground[1]), (0x33C, ground[2]), (0x16C, r.choice([0, 1])),
              (0x16D, r.choice([0, 1, 7]))]
    for i, n in enumerate(normals):
        fields += [(0x3C0 + i, walls[i])] + [(0x348 + 12 * i + 4 * k, n[k]) for k in range(3)]
    if speed is None:
        speed = [number(r, -0.2, 0.2) for _ in range(3)]
    if angle is None:
        angle = r.getrandbits(32)
    if lines is None:
        lines = [(r.choice([0, 1, 1]), r.choice([0, 1]), [bits(a) for a in unit(r)]) for _ in range(2)]
    place = [number(r, -100, 100, 0.05) for _ in range(3)]
    return ['ls put ' + ' '.join('%x %x' % f for f in fields),
            'ls him place ' + words(place), 'ls him speed ' + words(speed), 'ls him pair ' + words(pair),
            'ls him angle %x' % angle, 'ls him number %x' % r.getrandbits(32),
            'ls lines ' + ' '.join('%x %x %s' % (hit, asks, words(n)) for hit, asks, n in lines), 'ls corner']


AHEAD = [ONE, 0, 0]
FLAT = [0, 0, 0]


def corner_cases(r):
    cases = []

    def case(*corners):
        cases.append((NORMAL, [op for ops in corners for op in ops], None))

    face = [[MINUS, 0, 0]]
    at = dict(pair=AHEAD, count=1, walls=[1], normals=face, ground=(0, 0, 0))
    # each of the two lines met or not, with what the listener is told facing back along it or not
    case(*[corner_ops(r, lines=[(a, 1, [MINUS, 0, 0]), (b, 1, [ONE, 0, 0])], **at) for a in (0, 1) for b in (0, 1)])
    # nothing to do: no wall counted, a count under none, no way, the ground's flag, no wall among them, none that faces him
    case(corner_ops(r, count=0, pair=AHEAD), corner_ops(r, count=-1, pair=AHEAD), corner_ops(r, pair=FLAT, count=1),
         corner_ops(r, pair=[0x80000000, 0, 0x80000000], count=1), corner_ops(r, **dict(at, ground=(1, 0, 0))),
         corner_ops(r, **dict(at, walls=[0])), corner_ops(r, **dict(at, normals=[[ONE, 0, 0]])))
    # a way with one part only, and with no number
    case(*[corner_ops(r, pair=p, count=1, walls=[1], normals=[[number(r, -1, 1) for _ in range(3)]])
           for p in ([0, ONE, 0], [0, 0, ONE], [NAN, 0, 0], [0, NEG_NAN, 0], [0, 0, SNAN], [INF, 0, 0])])
    # about -0.95, and no number
    case(*[corner_ops(r, **dict(at, normals=[[n, 0, 0]], lines=[(0, 0, FLAT)])) for n in
           (0xBF733332, 0xBF733333, 0xBF733334, MINUS, 0xBF800001, NAN, NEG_NAN, INF, NINF)])
    # the second wall is the one
    case(corner_ops(r, **dict(at, count=2, walls=[1, 1], normals=[[ONE, 0, 0], [MINUS, 0, 0]])),
         corner_ops(r, **dict(at, count=10, walls=[0] * 9 + [1], normals=face * 10)))
    # how far a step moves him: deep water and ice, and speeds at each limit
    for ground in ((0, 0x80, 0xC), (0, 0x80, 9), (0, 2, 9), (0, 2, 0xC), (0, 0x82, 0xC), (8, 0x82, 9), (0, 0, 9)):
        case(*[corner_ops(r, lines=[(hit, 0, FLAT), (0, 0, FLAT)], speed=s, angle=a, **dict(at, ground=ground))
               for hit in (0, 1) for a in (0, 0x40000000, 0x80000000, 0x23456789)
               for s in ([0, 0, 0], [bits(0.05), 0, bits(0.05)], [bits(-0.05), 0, bits(-0.05)], [bits(1.0), 0, bits(-1.0)])])
    case(*[corner_ops(r, lines=[(hit, 0, FLAT), (0, 0, FLAT)], speed=s, **at)
           for hit in (0, 1) for s in ([NAN, 0, 0], [0, 0, NEG_NAN], [INF, 0, 0], [0, 0, NINF], [1, 0, 0x80000001])])
    for _ in range(24):
        case(*[corner_ops(r) for _ in range(12)])
    # the line alone
    for _ in range(6):
        ops = []
        for _ in range(16):
            ops += ['ls put 16c %x 16d %x' % (r.choice([0, 1]), r.choice([0, 1])), 'ls him number %x' % r.getrandbits(32),
                    'ls lines %x %x %s' % (r.choice([0, 1]), r.choice([0, 1]), words([bits(a) for a in unit(r)])),
                    'ls line %s %s %x' % (words(number(r) for _ in range(3)), words(number(r) for _ in range(3)),
                                          r.choice([0, 1, 2, 0x101]))]
        cases.append((NORMAL, ops, None))
    # only what faces back along the line, within 18 degrees or so
    case(*[['ls lines 1 1 %x 0 0' % n, 'ls line 0 0 0 %x 0 0 1' % ONE] for n in (0xBF733332, 0xBF733333, 0xBF733334, NAN)])
    return cases


@test('link_corner', sources=startup_run.SOURCES + ME)
def link_corner(c):
    cases = corner_cases(random.Random(4801))
    startup_run.run(c, 'link_corner', [(a, READY + ops, s) for a, ops, s in cases],
                    functions=[(0x00341458, 888), (0x003405D8, 224)], start=READY)


# --- his head ---

def way(r):
    pick = r.random()
    if pick < 0.08:
        return [r.choice(ODD) for _ in range(3)]
    if pick < 0.12:
        return [0, 0, 0]
    return [bits(a * r.choice([1.0, 1.0, 0.001, 7.0, 120.0])) for a in unit(r)]


def near(r, a, turn):
    """A way `turn` radians from `a` (or so)."""
    v = [struct.unpack('<f', struct.pack('<I', w))[0] for w in a]
    if not all(math.isfinite(x) and abs(x) < 1e18 for x in v):
        return way(r)
    size = math.sqrt(sum(x * x for x in v))
    if not size:
        return way(r)
    u = [x / size for x in v]
    side = unit(r)
    d = sum(x * y for x, y in zip(side, u))
    side = [s - d * x for s, x in zip(side, u)]
    n = math.sqrt(sum(x * x for x in side)) or 1.0
    k = r.choice([1.0, 0.5, 3.0])
    return [bits(k * size * (math.cos(turn) * x + math.sin(turn) * s / n)) for x, s in zip(u, side)]


def pair_of(r):
    a = way(r)
    pick = r.random()
    if pick < 0.12:
        return a, list(a)
    if pick < 0.24:
        return a, [w ^ 0x80000000 for w in a]
    if pick < 0.5:
        return a, near(r, a, r.choice([0.0, 0.0003, 0.001, 0.0015, 0.002, math.pi - 0.0015, math.pi - 0.0005, math.pi]))
    return a, way(r)


T = [0, 0x80000000, MINUS, 1, ONE, 0x3F7FFFFF, 0x3F800001, INF, NINF, NAN, NEG_NAN, HALF, 0x3EFFFFFF, 0x3F000001, bits(0.25), bits(0.75)]


def head_cases(r):
    cases = []

    def case(ops):
        cases.append((NORMAL, ['ls on'] + ops, None))

    x, y, z = [ONE, 0, 0], [0, ONE, 0], [0, 0, ONE]
    back = [MINUS, 0, 0]
    odd = [[NAN, 0, 0], [0, NEG_NAN, 0], [0, 0, SNAN], [INF, 0, 0], [NINF, ONE, 0], [0, 0, 0], [1, 0, 0], [0x7F7FFFFF, 0, 0]]
    case(['ls between %s %s' % (words(a), words(b)) for a in odd + [x, back] for b in odd + [x, back, y]])
    for axis in (None, y, x, [0, 0, 0], [NAN, 0, 0], [0, INF, 0], [ONE, ONE, 0]):
        has = '%x %s' % (axis is not None, words(axis or [0, 0, 0]))
        case(['ls turned %s %s %x %s' % (words(x), words(to), t, has) for to in (back, x, y, [bits(-1), bits(0.001), 0]) for t in T])
    case(['ls turned %s %s %x 0 0 0 0' % (words(a), words(b), t) for a, b in
          [(o, x) for o in odd] + [(x, o) for o in odd] for t in (HALF, NAN, NEG_NAN)])
    for _ in range(12):
        ops = []
        for _ in range(60):
            a, b = pair_of(r)
            axis = way(r)
            t = r.choice(T) if r.random() < 0.3 else bits(r.uniform(0, 1))
            ops.append('ls turned %s %s %x %x %s' % (words(a), words(b), t, r.random() < 0.6, words(axis)))
            ops.append('ls between %s %s' % (words(a), words(b)))
        case(ops)
    # held: the ways all round him, as Player::look asks
    ops = []
    for i in range(72):
        angle = i * math.pi / 36
        for up in (0.0, 0.8, -2.0):
            to = [bits(math.sin(angle)), bits(up), bits(math.cos(angle))]
            ops.append('ls held %s %s %x %x 0 0 0 0' % (words(z), words(to), ONE, bits(0.87266463)))
            ops.append('ls hook %s %s %x %x' % (words(z), words(to), ONE, bits(0.87266463)))
    case(ops)
    case(['ls held %s %s %x %x %x %s' % (words(x), words(to), t, m, axis is not None, words(axis or [0, 0, 0]))
          for to in (x, back, y, [0, 0, 0], [NAN, 0, 0]) for t in (0, ONE, HALF, MINUS, NAN, INF) for m in (0, ONE, MINUS, NAN, INF)
          for axis in (None, y)])
    for _ in range(8):
        ops = []
        for _ in range(60):
            a, b = pair_of(r)
            ops.append('ls held %s %s %x %x %x %s' % (words(a), words(b), r.choice([ONE, HALF, number(r, -2, 2)]),
                                                     r.choice([bits(0.87266463), bits(3.2), number(r, 0, 3.2)]),
                                                     r.random() < 0.3, words(way(r))))
        case(ops)
    edges = [0, 1, 0x32FFFFFF, 0x33000000, 0x33000001, 0x3EFFFFFF, HALF, 0x3F000001, 0x3F7FFFFF, ONE, 0x3F800001, INF, NAN, SNAN]
    case(['ls acos %x' % (v | s) for v in edges for s in (0, 0x80000000)])
    for _ in range(3):
        case(['ls acos %x' % bits(r.uniform(-1, 1)) for _ in range(300)])
    case(['ls sqrt %x' % v for v in ODD + [bits(2.0), bits(-2.0), bits(1e-20)]])
    return cases


@test('link_head', sources=startup_run.SOURCES + ME)
def link_head(c):
    startup_run.run(c, 'link_head', head_cases(random.Random(4802)),
                    functions=[(0x004D891C, 156), (0x004D89B8, 208), (0x004D8650, 716), (0x00590570, 300), (0x00601AA0, 80),
                               (0x00100974, 8)])


# --- the ground told to the sound ---

@test('link_ground_sound', sources=startup_run.SOURCES + ME)
def link_ground_sound(c):
    r = random.Random(4803)
    kinds = [0, 1, 2, 5, 0x3F, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x10001, 0x80000000, 0xFFFFFFFF] + [r.getrandbits(32) for _ in range(20)]
    cases = [(NORMAL, ['ls on'] + ['ls ground %x' % k for k in kinds], None),
             (NORMAL, ['ls on'] + ['ls side %x' % k for k in kinds], None)]
    startup_run.run(c, 'link_ground_sound', cases, functions=[(0x004EAA74, 24), (0x004EAA8C, 12)])
