"""A model instance and its joints placed (src/game/graphics/model_pose.cpp, src/game/sdk/h3d_pose.cpp; docs/poses.md): on
instances 0x002C2D00 made of the game's own models, some with their kind changed, each joint's flags and place, the instance's
matrices and its flags after 0x004CEAF0, or after 0x00676BF4 and 0x00676F18 called alone, and the lean 0x0051E5F8 and 0x0051E8AC
answer; a write anywhere else fails (tests/objects/startup_pose.py), against the original in Unicorn after main and the run."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import NORMAL, full  # noqa: E402
from test_model_instance import BASE, HOLDER, ME as INSTANCE  # noqa: E402

ME = ['tests/differential/test_model_pose.py'] + INSTANCE
FUNCTIONS = [(0x004CEAF0, 1116), (0x0051E5F8, 180), (0x0051E8AC, 108), (0x00676BF4, 804), (0x00676F18, 980), (0x006772EC, 1036),
             (0x006776F8, 1176), (0x00677B90, 1116), (0x00677FEC, 1292)]
# 0x004CECD8 looks again at bit 30 of the flags, which 0x004CEC00 has just cleared, or 0x004CEB58 found clear; nothing in between writes
# them.
DEAD = [(0x004CECE0, 'failed')] + [(a, 'run') for a in range(0x004CECE4, 0x004CED90, 4)]

SHADOW_LINK = ('World/Actor/ShadowLink.bch', 'CrossBattle1.szs', 0x1FD, 31)   # and where its kind is, and its joints
LINK = ('World/Actor/LinkDemo.bch', 'Demo1.szs', 0, 31)
ZORA = ('World/Actor/ZoraQueenBig.bch', 'CaveLight7.szs', 0x37D, 17)          # each joint scaled
STEP = ('World/Actor/SagesPlaceStep.bch', 'CaveDark10.szs', 0x42D, 35)        # kind 0, 13 of its joints scaled
BOX = ('World/Actor/WaterFlowB1Ea.bch', 'DungeonWater2.szs', 0, 0)            # no joints
INF, NAN = float('inf'), float('nan')
MOVED, PLACED, ASKED, OWN_SIZE, NO_SCALE, NO_MOVE, SO_FAR = 2, 4, 0x10, 0x400000, 0x2800000, 0xC000000, 0x28000000
SCALED, KEEP_FIRST, MADE = 0x40000000, 0x1000000, 0x3E   # the instance's bits 30 and 24, and as it is made


def made(model, kind=None):
    path, archive, at, _ = model
    return BASE + HOLDER + ['brec 2 ' + archive] + full(path, *([] if kind is None else [(at, kind)]), dev='a2') + ['minst 1 0 1 0 0 0']


def bits(*values):
    return ' '.join('%x' % (v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]) for v in values)


own = random.Random(388)


def turned(reach=30.0):
    """A turn about a drawn axis, somewhere."""
    a = [own.gauss(0, 1) for _ in range(3)]
    n = math.sqrt(sum(v * v for v in a)) or 1.0
    x, y, z = (v / n for v in a)
    t = own.uniform(-math.pi, math.pi)
    c, s, d = math.cos(t), math.sin(t), 1 - math.cos(t)
    r = [c + x * x * d, x * y * d - z * s, x * z * d + y * s, y * x * d + z * s, c + y * y * d, y * z * d - x * s,
         z * x * d - y * s, z * y * d + x * s, c + z * z * d]
    return [v for i in range(3) for v in r[3 * i:3 * i + 3] + [own.uniform(-reach, reach)]]


def scale():
    k = own.randrange(4)
    return [1.0] * 3 if k == 0 else [own.uniform(0.2, 3.0)] * 3 if k == 1 else [own.uniform(-2.0, 3.0) for _ in range(3)]


ODD = [0.0, -0.0, NAN, INF, -INF, 1e-40, 1e-38, 1e38, -1.0, 1.0, 2.0 ** 127, 1.1754944e-38]
JOINT_BITS = (MOVED, MOVED, PLACED, ASKED, OWN_SIZE, OWN_SIZE, 0x800000, 0x2000000, NO_SCALE, NO_SCALE, 0x4000000, 0x8000000, NO_MOVE,
              0x20000000, SO_FAR, SO_FAR, 0x10000000, 0x40000000, 0x80000000, 0x1000000, 1)


def flags(v):
    return 'ji 164 %x' % (v | MADE)


def answers(joints):
    some = [(i, own.choice((1, 2, 0xFFFFFFFF, 0x100, 0))) for i in range(joints) if own.random() < 0.4]
    return 'jcall 1 ' + ' '.join('%x %x' % a for a in some)


def lives(model, runs, odd=False, call=False):
    """An instance's life: placed as it is made, again as it stands, then some of its joints given drawn matrices, scales and
    flags each time, from a drawn place, by 0x004CEAF0 or by the two under it from a place or none."""
    n = model[3]
    ops = ['jpose', 'jpose', flags(SCALED), 'jpose', flags(KEEP_FIRST), 'jpose']
    for k in range(runs):
        ops += ['ji 80 ' + bits(*turned()), 'ji 74 ' + bits(*scale()), flags(own.choice((0, SCALED)) | own.choice((0, 0, KEEP_FIRST)))]
        for i in range(n):
            if own.random() < 0.35:
                ops.append('jown %x ' % i + bits(*turned(3.0)))
            if own.random() < 0.35:
                ops.append('jscale %x ' % i + bits(*(own.choice(ODD) for _ in range(3)) if odd else scale()))
            if own.random() < 0.6:
                v = 0
                for b in own.sample(JOINT_BITS, own.randrange(6)):
                    v |= b
                ops.append('jflag %x %x %x %x' % (i, i + 1, own.choice((0, 0xFFFFFFFF, 0xFFFFFFFD)), v))
        if odd and own.random() < 0.5:
            m = turned(3.0)
            m[own.randrange(12)] = own.choice(ODD)
            ops.append('jown %x ' % own.randrange(n) + bits(*m))
        if call:
            ops += [answers(n), 'jflag 0 %x ffffffff 10' % n] if k % 3 else [answers(n)]
        elif call is None:
            ops.append('jcall 0')
        ops.append('jpose' if k % 3 else 'jplace %x %x' % (k % 2, bool(call)))
    return ops


def each_bit(model, call):
    """Two joints, one the other's parent: each bit both read, with the parent moved, placed before or neither; scales of 1 and not;
    then the first joint from no place at all."""
    n, ops = model[3], []
    ops += ['jcall %d' % call] + ['jplace 1 0'] + ['jparent 1 0', 'jparent 2 1']
    for parent in (0, MOVED):
        for p in (0, 0x800000, 0x2000000, NO_SCALE, 0x8000000, 0x20000000, SO_FAR, 0xE8000000):
            for j in (0, MOVED, OWN_SIZE, OWN_SIZE | MOVED, NO_SCALE | MOVED, OWN_SIZE | SO_FAR | MOVED, 0x4000000 | MOVED):
                ops += ['jflag 0 %x %x 0' % (n, 0xFFFFFFFF & ~MOVED), 'jflag 0 1 0 %x' % (parent | p), 'jflag 1 2 0 %x' % j, 'jflag 2 3 0 %x' % (own.choice((0, MOVED)) | OWN_SIZE)]
                ops += ['jscale %d ' % i + bits(*[own.uniform(0.5, 2.0) for _ in range(3)]) for i in range(2)]
                ops += ['jplace 1 %d' % call]
    for f in (0, 0x4000000, 0x8000000, NO_MOVE):
        for s in (0, 0x800000, 0x2000000, NO_SCALE):
            for root in (0, 1):
                ops += ['jflag 0 1 0 %x' % (f | s | MOVED), 'ji 104 ' + bits(*turned()), 'jplace %d %d' % (root, call)]
    # a joint after its child, one that is its own parent, one whose parent is past them all
    ops += ['jparent 1 5', 'jparent 3 3', 'jparent 4 %x' % n, 'jparent 6 %x' % (n - 1)]
    for f in (MOVED, MOVED | OWN_SIZE, OWN_SIZE):
        ops += ['jflag 0 %x ffbffffd %x' % (n, f), 'jplace 1 %d' % call, 'jplace 1 %d' % call]
    # another kind, no joints, fewer than none
    return ops + ['jflag 0 %x ffffffff 2' % n, 'jkind 3', 'jplace 1 %d' % call, 'jkind ff', 'jplace 1 %d' % call, 'jkind 0', 'jcount 0', 'jplace 1 %d' % call,
                  'jcount ffffffff', 'jplace 1 %d' % call]


def of_kind(k, call):
    """The same ends for the two other kinds: no joints, and fewer than none. A model of kind 2 keeps each joint's scale so far,
    which only a placing writes: set here, as no joint is placed."""
    return (['jall 0' + ' 0' * (3 * ZORA[3])] if k == 2 else []) + ['jkind %d' % k, 'jcount 0', 'jplace 1 %d' % call, 'jcount ffffffff', 'jplace 1 %d' % call]


def lean(l, axis, up, turn):
    return 'jlean %x ' % (l & 0xFFFFFFFF) + bits(*axis, *up, *turn)


LEAN = -0x15555560   # the most the camera asks for: 30 degrees
UPRIGHT = (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)


def leans():
    """The lean by itself: none, whole (a share of exactly 1), part of it, rounded down below 0 and above; odd shares and directions."""
    ops = []
    for l in (0, LEAN, -1, -3, 1, 3, 0x271C71C0, 0x7FFFFFFF, -0x80000000):
        t = own.uniform(0, 6.0)
        ops.append(lean(l, (math.cos(t), 0.0, math.sin(t)), (-math.sin(t), 0.0, math.cos(t)), turned()[:9]))
        for facing in ((0.0, 0.0, 1.0), (0.0, 0.0, -1.0), (0.3, -0.8, 0.5), (NAN, 0.0, 0.0), (-0.0, -0.0, -0.0), (INF, 0.0, 0.0)):
            for a, b in ((1.0, 0.5), (1.0, 1.0), (0.5, 2.0), (0.3, 0.7), (-0.4, 0.5), (NAN, 0.5), (1e-40, 1.0), (3.0, NAN), (1e10, 1.0), (-1e10, 1.0),
                         (own.random(), own.random())):
                ops += [k + bits(*facing, a, b) for k in ('jshare ', 'jturn ')]
    return ops


def leaning():
    """An instance that leans: how far, the camera's lean, its scale made again or not."""
    ops = []
    for share in (0.0, -0.0, -1.0, NAN, 1e-40, 1.0, 0.6, 2.0):
        for l in (0, LEAN, -0x01234567):
            for f in (0, SCALED):
                t = own.uniform(0, 6.0)
                ops += [lean(l, (math.cos(t), 0.0, math.sin(t)), (-math.sin(t), 0.0, math.cos(t)), turned()[:9] if l else UPRIGHT),
                        'ji 134 ' + bits(share, own.choice((0.5, 1.0, 0.0))), 'ji 80 ' + bits(*turned()), 'ji 74 ' + bits(*scale()), flags(f), 'jpose']
    for v in ODD:
        ops += ['ji 74 ' + bits(v, 1.0, own.choice(ODD)), 'ji 134 ' + bits(own.choice((0.0, 0.7))), flags(SCALED), 'jpose']
    return ops


TOLD = ['jflag 0 1f ffffffff 10', 'jcall 1 0 1 5 1']
CASES = [(made(m, k) + lives(m, runs, odd, call), None) for m, k, runs, odd, call in (
    (SHADOW_LINK, None, 12, False, False), (SHADOW_LINK, None, 12, False, True), (LINK, None, 6, False, False), (LINK, None, 6, True, True),
    (ZORA, None, 12, False, True), (ZORA, None, 12, True, False), (ZORA, None, 12, True, True), (ZORA, 0, 9, True, True),
    (STEP, None, 9, False, False), (STEP, None, 9, False, True), (STEP, None, 9, True, None), (STEP, 1, 9, True, True),
    (ZORA, 2, 12, False, False), (ZORA, 2, 12, False, True), (ZORA, 2, 9, True, False), (ZORA, 2, 9, True, True), (SHADOW_LINK, 2, 6, False, True))]
CASES += [(made(ZORA, k) + each_bit(ZORA, call), None) for k in (0, 1, 2) for call in (0, 1)]
CASES += [(made(ZORA, k) + ['jcall %d' % call] + of_kind(k, call), None) for k in (1, 2) for call in (0, 1)]
CASES += [
    (made(BOX) + leans() + leaning(), None),
    (made(SHADOW_LINK) + leaning() + ['jcall 1 3 1', 'jflag 0 1f ffffffff 10'] + leaning() + ['jskin 0'] + leaning(), None),
    # with something at +0x16C and its first joint left alone, leaning and not
    (made(SHADOW_LINK) + ['ji 134 ' + bits(0.7)] + TOLD + [flags(KEEP_FIRST), 'jpose', 'jcall 0', flags(KEEP_FIRST), 'jpose', 'ji 134 0', flags(KEEP_FIRST), 'jpose',
                                                         'jcall 1', flags(KEEP_FIRST), 'jpose'], None),
    # no render singleton, no skeleton, a skeleton without joints
    (made(BOX) + ['ji 134 0', 'jnone 2', 'jpose', 'ji 134 ' + bits(1.0), 'jpose'], 'fault@51e608'),
]
CASES += [(made(SHADOW_LINK) + ['ji 134 ' + bits(share), flags(f), 'jcall %d' % call, 'jnone %d' % gone, 'jpose'], stop)
          for share, f, call, gone, stop in (
              (0.0, 0, 0, 0, 'fault@4ceef4'), (1.0, 0, 0, 0, 'fault@4cedd8'), (0.0, KEEP_FIRST, 0, 0, 'fault@676c00'), (0.0, KEEP_FIRST, 1, 0, 'fault@676f24'),
              (0.0, 0, 0, 1, 'fault@4ceef8'), (1.0, 0, 0, 1, 'fault@4ceddc'), (0.0, 0, 0, 3, 'ours@4ceef8'), (1.0, 0, 0, 3, 'ours@4ceddc'),
              (0.0, KEEP_FIRST, 0, 3, None))]

# Each model is loaded once: its cases one after another, from there.
STARTS = [made(m, k) for m, k in ((SHADOW_LINK, None), (LINK, None), (ZORA, None), (STEP, None), (BOX, None), (ZORA, 0), (ZORA, 1), (ZORA, 2), (STEP, 1), (SHADOW_LINK, 2))]


def loaded(ops):
    return next(i for i, s in enumerate(STARTS) if ops[:len(s)] == s)


CASES.sort(key=lambda case: loaded(case[0]))


@test('startup_model_pose', sources=startup_run.SOURCES + ME)
def model_pose(c):
    startup_run.run(c, 'startup_model_pose', [(NORMAL, o, s) for o, s in CASES], functions=FUNCTIONS, dead=DEAD, start=STARTS)
