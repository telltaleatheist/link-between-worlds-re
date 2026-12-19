"""Differential tests of a new particle taken and started (src/game/effect/effect_emit.cpp; docs/effects.md, "A
particle's start"): 0x003F856C, 0x003E8698, 0x003E728C, 0x003E8730 and 0x00112388 run as the original's code in Unicorn
and as ours on the same drawn scenes, through test_effect_frame.py's scene harness, every modeled member compared."""
import math
import random
import struct

from check import test
import test_effect_frame as tf
from test_effect_frame import Scene, bits, matrix, run_cases, SYS, SETS, EMIS, DATS, RATES, PARS, ALPHAS, SCALES, ANIMS

SRC = tf.SRC + ['tests/differential/test_effect_emit.py', 'src/game/effect/effect_emit.h',
                'src/game/effect/effect_emit.cpp', 'src/game/effect/effect_shapes.h', 'src/game/effect/effect_shapes.cpp', 'src/game/sead/random.h', 'src/game/sead/random.cpp',
                'src/game/engine/camera_math.h', 'src/game/engine/camera_math.cpp']


def odd_int(rng, *usual):
    return rng.choice(list(usual) + [0, -1, 1, 0x7FFFFFFF, -0x80000000, rng.randint(-1000, 1000)])


def ring(scene, n):
    """A system whose ring of particles is PARS[:n] (n a power of two), each free or in use."""
    rng = scene.rng
    scene.add('sys', SYS)
    scene.last = SYS
    scene.add('dat', DATS[1])
    scene.put(SYS, 0x32C, 'I', PARS[0])
    scene.put(SYS, 0x330, 'I', rng.choice([rng.randrange(n), rng.getrandbits(32), n - 1, 0]))
    scene.put(SYS, 0x44C, 'i', rng.choice([0, 1, 2, n - 1, n, n + 3, 3 * n, -1, rng.randint(0, 2 * n)]))
    scene.put(SYS, 0x458, 'I', n - 1)
    scene.put(SYS, 0x478, 'i', odd_int(rng, 0, 5, 100))
    busy = rng.choice([0.0, 0.3, 0.7, 0.95, 1.0])
    for p in PARS[:n]:
        scene.add('par', p)
        scene.put(p, 0x14C, 'i', rng.choice([0, 2, 3]))
        if rng.random() < busy:
            scene.put(p, 0x138, 'I', DATS[1])


@test('effect_particle_take', sources=SRC)
def take(c):
    rng = random.Random(0x3F856C)
    cases = []
    for _ in range(1500):
        scene = Scene(rng)
        ring(scene, rng.choice([1, 2, 4, 8, 16]))
        scene.arg = odd_int(rng, 0, 1, 2, 3)
        cases.append((scene, 'take', SYS, 1))
    run_cases(c, 'take', cases, [tf.TAKE], [])


def emitter_list(scene, e, d, first, n):
    """The emitter's first list: PARS[first:first + n] linked, the tail and the count; the next particle returned."""
    rng = scene.rng
    items = PARS[first:first + n]
    for p in items:
        scene.add('par', p)
        scene.put(p, 0x144, 'I', e)
        scene.put(p, 0x138, 'I', d)
    tf.link(scene, items, (e, 0xDC), 0x13C, 0x140)
    scene.put(e, 0xE4, 'I', items[-1] if items else 0)
    if items and rng.random() < 0.05:   # a head with no tail and a tail with no head: lists the original can be given
        scene.put(e, rng.choice([0xDC, 0xE4]), 'I', 0)
    scene.put(e, 0xC, 'i', n if rng.random() > 0.1 else odd_int(rng, 3))
    return PARS[first + n]


@test('effect_particle_link', sources=SRC)
def link(c):
    rng = random.Random(0x3E8698)
    cases = []
    for _ in range(800):
        scene = Scene(rng)
        e, d = EMIS[0], DATS[0]
        scene.add('emi', e)
        scene.add('dat', d)
        scene.put(e, 0xD8, 'I', d)
        scene.put(d, 4, 'I', rng.getrandbits(32) & ~0x400 | rng.choice([0, 0x400]))
        p = emitter_list(scene, e, d, 0, rng.choice([0, 1, 2, 3]))
        scene.add('par', p)
        scene.arg = p
        cases.append((scene, 'link', e, 1))
    run_cases(c, 'link', cases, [tf.LINK], [])


def floats(scene, at, off, n, lo=-5.0, hi=5.0, odd=0.04):
    for k in range(n):
        scene.put(at, off + 4 * k, 'I', scene.f(lo, hi, odd))


def singular(scene, at, off):
    """A matrix that cannot be inverted: zeros, or a row the sum of the others."""
    rng = scene.rng
    if rng.random() < 0.5:
        scene.put(at, off, '12I', *([0] * 12))
        return
    matrix(scene, at, off)
    rows = [list(struct.unpack_from('<4f', scene.objs[at][1], off + 16 * r)) for r in range(3)]
    k = rng.randrange(3)
    others = [r for r in range(3) if r != k]
    for col in range(3):
        v = rows[others[0]][col] + rows[others[1]][col]
        scene.put(at, off + 16 * k + 4 * col, 'f', v)


def animation(scene):
    """An animation block: its count and its curves, some driving target 17 (the scale)."""
    rng = scene.rng
    n = rng.choice([0, 1, 2, 3, 4])
    body = bytearray(struct.pack('<2I', rng.getrandbits(32), n))
    for i in range(n):
        stride = rng.choice([0x14, 0x1C, 0x24])
        target = rng.choice([17, 17, 2, 16, 18, 0, rng.randrange(25)])
        curve = bytearray(struct.pack('<5I', 0, 0, target, 0, stride))
        curve += bytes(stride - 0x14)
        body += curve
    scene.objs[ANIMS] = ['anim', body]
    return ANIMS


def set_ring(scene, e):
    """The system's ring of sets (SETS[:2], the emitter's own first), each free or in use, the cursor, the most tried
    and the mask; the emitter's group and the list it heads."""
    rng = scene.rng
    n = rng.choice([1, 2, 2])
    for s in SETS[:n]:
        if s not in scene.objs:
            scene.add('set', s)
            scene.put(s, 0, 'I', SYS)
        if rng.random() < 0.4:
            if DATS[4] not in scene.objs:
                scene.add('dat', DATS[4])
            scene.put(s, 0x5814, 'I', DATS[4])
        else:
            scene.put(s, 0x5814, 'I', 0)
        for off in (4, 8, 0x580C, 0x5818):
            scene.put(s, off, 'I', rng.choice([0, 1, rng.getrandbits(32)]))
        floats(scene, s, 0x4C, 3)
    scene.put(SYS, 0x33C, 'I', SETS[0])
    scene.put(SYS, 0x444, 'I', rng.choice([0, 1, n - 1, rng.getrandbits(32)]))
    scene.put(SYS, 0x450, 'i', rng.choice([0, 1, 2, 3, -1, n]))
    scene.put(SYS, 0x45C, 'I', n - 1 if rng.random() < 0.9 else 0)
    g = rng.randrange(4)
    scene.put(e, 0x14, 'i', g)
    heads = [s for s in SETS[:n] if rng.random() < 0.4]
    tf.link(scene, heads, (SYS, 0x340 + 4 * g), 0x5870, 0x5874)
    scene.guard3 = rng.choice([1, 1, 1, 0, 2])


def start_scene(rng, simple):
    scene = Scene(rng)
    tf.system(scene)
    s = SETS[0]
    scene.add('set', s)
    scene.put(s, 0, 'I', SYS)
    matrix(scene, s, 0x1CC)
    floats(scene, s, 0x210, 2, 0, 3)
    floats(scene, s, 0x240, 2, 0, 3)
    floats(scene, s, 0x248, 3)
    floats(scene, s, 0x254, 3, -1, 1)
    floats(scene, s, 0x264, 3, -4, 4)
    scene.put(s, 0x281, 'B', rng.choice([0, 0, 1]))

    e, d, rate = EMIS[0], DATS[0], RATES[0]
    scene.add('emi', e)
    scene.add('dat', d)
    scene.add('rate', rate)
    scene.put(e, 0x18, 'I', s)
    scene.put(e, 0x1C, 'I', rate)
    scene.put(e, 0xD8, 'I', d)
    scene.put(e, 0x88, 'I', rng.getrandbits(32))
    scene.put(e, 0x84, '2H', rng.choice([rng.getrandbits(16), 0xFFFF, 0x1FF]),
              rng.choice([rng.getrandbits(16), 0xFFFF, 0x1FF]))
    scene.put(e, 0xC8, 'I', rng.choice([0, 0, 1, 0x100]))
    matrix(scene, e, 0x24)
    if rng.random() < 0.1:
        singular(scene, e, 0x54)
    else:
        matrix(scene, e, 0x54)
    floats(scene, e, 0x94, 3, -100, 100)
    floats(scene, e, 0x168, 25, -3, 3)
    if rng.random() < 0.6:
        scene.put(e, 0xFC, 'I', animation(scene))
    floats(scene, rate, 4, 2, 0, 2)

    scene.put(d, 4, 'I', rng.getrandbits(32) & ~0x400 | rng.choice([0, 0x400]))
    for k in range(3):
        scene.put(d, 0x184 + k, 'B', rng.choice([0, 1]))
    floats(scene, d, 0x2DC, 2, 0, 3)
    direction = rng.random()
    if direction < 0.1:      # straight down: the cone's rotation is the half turn
        scene.put(d, 0x2E4, '3f', 0.0, -1.0, 0.0)
    elif direction < 0.15:
        scene.put(d, 0x2E4, '3f', 0.0, 1.0, 0.0)
    else:
        floats(scene, d, 0x2E4, 3, -1, 1)
    scene.put(d, 0x2F0, 'I', rng.choice([0, 0, scene.f(0, 180, 0.1), bits(rng.uniform(0, 30)), bits(180.0)]))
    floats(scene, d, 0x2F4, 3, -2, 2)
    scene.put(d, 0x314, 'I', rng.choice([0, scene.f(-3, 3, 0.1)]))
    scene.put(d, 0x318, 'I', rng.choice([0, scene.f(-2, 2, 0.1)]))
    life = rng.random()
    if life < 0.15:          # a life of 1: the alpha and scale do not change over it
        scene.put(e, 0x16C, 'f', 1.0)
        scene.put(d, 0x320, 'i', 0)
        scene.put(rate, 8, 'f', 1.0)
    scene.put(d, 0x31C, 'i', rng.choice([0, 5, 0x7FFFFFFF]))
    if life >= 0.15:
        scene.put(d, 0x320, 'i', rng.choice([0, 3, 100, -5, rng.randint(-50, 50), -0x80000000, 0x7FFFFFFF]))
    child = rng.choice([0, 1, 4, 5, 5, 6, -1])   # 5 starts a set of the particle's own (0x003F80EC)
    scene.put(d, 0x328, 'i', child)
    if child == 5:
        set_ring(scene, e)
    scene.put(d, 0x33B, 'B', rng.choice([0, 1, 2, 4, 255]))
    scene.put(d, 0x33D, 'B', rng.choice([0, 1, 2, 7, 16, 255]))
    floats(scene, d, 0x368, 2, 0, 1)
    scene.put(d, 0x374, '2I', rng.getrandbits(32), rng.getrandbits(32))
    floats(scene, d, 0x37C, 12)
    scene.put(d, 0x3B3, 'B', rng.choice([0, 1, 3, 8]))
    scene.put(d, 0x3B5, 'B', rng.choice([0, 1, 2, 9]))
    floats(scene, d, 0x3E0, 2, 0, 1)
    floats(scene, d, 0x3F4, 12)
    for c in range(2):
        scene.put(d, 0x428 + 4 * c, 'i', rng.choice([0, 1, 1, 2]))
        scene.put(d, 0x430 + 0x30 * c, '12I', *[rng.getrandbits(32) for _ in range(12)])
    floats(scene, d, 0x4BC, 3, 0, 1)
    for off in (0x4C8, 0x4CC, 0x4D8, 0x4DC):
        scene.put(d, off, 'i', rng.choice([0, 100, rng.randint(0, 100), rng.randint(0, 100), -20, 150,
                                           0x7FFFFFFF]))
    floats(scene, d, 0x4E0, 1, 0, 1)
    floats(scene, d, 0x4E4, 8, 0, 3)
    floats(scene, d, 0x508, 12, -4, 4)

    p = emitter_list(scene, e, d, 0, rng.choice([0, 0, 1, 2]))
    scene.add('par', p)
    i = PARS.index(p)
    for off, objs, kind in ((0x60, ALPHAS, 'pa'), (0x6C, SCALES, 'ps')):
        scene.add(kind, objs[i])
        scene.put(objs[i], 0, '4I', *[rng.getrandbits(32) for _ in range(4)])
        scene.put(p, off, 'I', objs[i])
    floats(scene, p, 8, 3, -50, 50)
    floats(scene, p, 0x20, 3, -2, 2)
    scene.put(p, 0x138, 'I', d)
    scene.arg = p
    scene.guard = rng.choice([1, 1, 1, 0, 2])
    if simple:
        scene.erand = [rng.getrandbits(32) for _ in range(4)]
    return scene, e


START_WAIVE = [('the static zeros\' second guard check: the first left the guard nonzero, so the acquire (0x00100174) '
               'answers 0 and the zeros are not set again',
               [(0x3E7B74, 'failed')] + [(a, 'run') for a in range(0x3E7B78, 0x3E7B90, 4)] +
               [(0x3E9024, 'failed')] + [(a, 'run') for a in range(0x3E9028, 0x3E903C, 4)]),
              ('the curve search steps to the next curve only for an index past 0: its first pass enters below the step',
               [(0x3E7BCC, 'failed'), (0x3E7BD0, 'failed'), (0x3E7C48, 'failed'), (0x3E7C4C, 'failed')])]


def random_tables(rng):
    """The two tables of random vectors, drawn here (the game fills them from fixed seeds), some entries odd."""
    out = []
    for _ in range(2):
        b = bytearray()
        for _ in range(0x200 * 3):
            b += struct.pack('<I', bits(rng.uniform(-1, 1)) if rng.random() > 0.02 else rng.choice(tf.ODD))
        out.append(bytes(b))
    return out


@test('effect_particle_start', sources=SRC)
def start(c):
    rng = random.Random(0x3E728C)
    tables = random_tables(rng)
    cases = []
    for _ in range(3000):
        simple = rng.random() < 0.4
        scene, e = start_scene(rng, simple)
        cases.append((scene, 'simple' if simple else 'start', e, 1))
    run_cases(c, 'start', cases, [tf.START, tf.START_SIMPLE, tf.EFFECT_RANDOM_FN], START_WAIVE, tables=tables)


SHAPE_ODD = [0x7FC00000, 0xFFC00001, 0x80000000, 0x00000000, 0x00000001, 0x807FFFFF, 0x00800000]


def shape_scene(rng, shape):
    """A particle start's scene (start_scene) with the system's ring of particles PARS[:n] (each with its alpha and
    scale blocks, free or in use) and the shape's members drawn: the emissions owed, the sizes, angles and push."""
    scene, e = start_scene(rng, True)
    d, s, rate = DATS[0], SETS[0], RATES[0]
    n = rng.choice([4, 8, 8, 16])
    for i, p in enumerate(PARS[:n]):
        if p not in scene.objs:
            scene.add('par', p)
            for off, objs, kind in ((0x60, ALPHAS, 'pa'), (0x6C, SCALES, 'ps')):
                scene.add(kind, objs[i])
                scene.put(objs[i], 0, '4I', *[rng.getrandbits(32) for _ in range(4)])
                scene.put(p, off, 'I', objs[i])
            floats(scene, p, 8, 3, -50, 50)
            if rng.random() < 0.3:
                scene.put(p, 0x138, 'I', d)
    scene.put(SYS, 0x32C, 'I', PARS[0])
    scene.put(SYS, 0x330, 'I', rng.choice([rng.randrange(n), rng.getrandbits(32), n - 1]))
    scene.put(SYS, 0x44C, 'i', rng.choice([n, n, n - 1, 3, 1, 0, 2 * n]))
    scene.put(SYS, 0x458, 'I', n - 1)
    scene.put(SYS, 0x478, 'i', odd_int(rng, 0, 5))
    h = scene.add('hnd', tf.HNDS[0])
    scene.put(h, 0, '2I', tf.HND_VT, rng.choice([0, 1, 2, 3, rng.getrandbits(32)]))
    scene.put(e, 0xD4, 'I', h)

    # The emissions owed: a few, none, or fewer than none.
    scene.put(e, 0, 'i', rng.choice([0, 0, 1, 7, -1]))
    scene.put(e, 0x22C, 'I', rng.choice([bits(rng.uniform(-0.5, 2.5)), bits(rng.uniform(0, 1)), bits(-3.5),
                                         rng.choice(SHAPE_ODD)]))
    scene.put(e, 0x168, 'I', rng.choice([bits(rng.uniform(0, 2)), bits(1.0), 0, rng.choice(SHAPE_ODD)]))
    scene.put(rate, 0, 'I', rng.choice([bits(rng.uniform(0, 1.5)), bits(1.0), 0, rng.choice(SHAPE_ODD)]))
    scene.put(d, 0x181, 'B', rng.choice([0, 0, 0, 1]))
    scene.put(d, 4, 'I', scene.get(d, 4) & ~0x400000 | rng.choice([0, 0x400000]))

    if rng.random() < 0.1:   # no size: on the axis, so the push draws its direction
        scene.put(d, 0x254, '3I', *[rng.choice([0, 0x80000000]) for _ in range(3)])
    else:
        floats(scene, d, 0x254, 3, -4, 4)
    scene.put(d, 0x260, 'i', rng.choice([0, rng.getrandbits(32) - 0x80000000, 0x40000000, -0x80000000]))
    scene.put(d, 0x264, 'I', rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), 0x80000000]))
    scene.put(d, 0x17F, 'B', rng.choice([0, 1]))
    scene.put(d, 0x182, 'B', rng.choice([0, 1]))
    scene.put(d, 0x26C, 'I', rng.choice([0, bits(1.0), bits(0.5), bits(rng.uniform(0, 1)), bits(1e-9),
                                         bits(rng.uniform(-0.5, 1.5)), rng.choice(SHAPE_ODD)]))
    scene.put(d, 0x270, 'I', rng.choice([0, bits(rng.uniform(0, 3.2)), bits(3.1415927), rng.choice(SHAPE_ODD)]))
    axis = rng.random()
    if axis < 0.25:
        scene.put(d, 0x274, '3f', 0.0, 1.0, 0.0)
    elif axis < 0.35:
        scene.put(d, 0x274, '3f', 0.0, -1.0, 0.0)
    elif axis < 0.4:
        scene.put(d, 0x274, '3I', 0x80000000, bits(1.0), 0)
    else:
        floats(scene, d, 0x274, 3, -1, 1)
    floats(scene, d, 0x280, 1, -1, 2)
    scene.put(d, 0x268, 'I', rng.choice([0, 0, bits(rng.uniform(-40, 40)), bits(360.0), rng.choice(SHAPE_ODD)]))
    if shape in (5, 6):
        # A list of the table at 0x00716338 (shape 6's from its 10th), or past its 71 the two random vector tables.
        lists = 71 if shape == 5 else 61
        scene.put(d, 0x17E, 'B', rng.randrange(lists) if rng.random() < 0.9 else rng.choice([lists, lists + 1]))
        # A cap's angle on its limit (0x40490E38, a little under pi, and above it none is kept out), or of cosine 1 or
        # about 0, where points lie exactly on its edge.
        if rng.random() < 0.3:
            scene.put(d, 0x270, 'I', rng.choice([0x40490E38, 0x40490E39, 0, bits(math.pi / 2), bits(math.pi / 4)]))
    scene.put(d, 0x310, 'I', rng.choice([0, 0, bits(rng.uniform(-2, 2)), rng.choice(SHAPE_ODD)]))
    floats(scene, s, 0x220, 3, -2, 3)
    floats(scene, s, 0x23C, 1, -2, 3)
    if shape in (10, 11, 14):
        # Its x somewhere: a box or rectangle at its very middle reads what registers held (docs/fixes.md), drawn
        # only below.
        scene.put(d, 0x254, 'f', rng.choice([-1, 1]) * rng.uniform(0.5, 4))
        scene.put(s, 0x220, 'f', rng.uniform(0.2, 3))
        scene.put(e, 0x1C0, 'f', rng.choice([-1, 1]) * rng.uniform(0.2, 3))
    if shape == 14 and rng.random() < 0.1:
        # A rectangle of no size: one particle, no speed, the two registers the original reads there (the set's z
        # scale times the data's z size, and the emitter's +0x1C0) positive or +0.
        scene.put(e, 0, 'i', 1)
        scene.put(e, 0x22C, 'I', 0)
        scene.put(e, 0x168, 'f', 1.0)
        scene.put(rate, 0, 'f', 1.0)
        scene.put(d, 0x254, '3I', 0, 0, 0)
        scene.put(e, 0x1A4, 'I', 0)
        scene.put(s, 0x23C, 'f', rng.uniform(0, 3))
        scene.put(s, 0x228, 'f', rng.uniform(0.1, 3))
        scene.put(e, 0x1C0, 'f', rng.uniform(0.1, 3))
    if shape == 11 and rng.random() < 0.1:
        # A box of no size: every particle at the middle. One particle, no speed, the registers the original reads
        # there (docs/fixes.md) left by the set-up as positive numbers.
        scene.put(e, 0, 'i', 1)
        scene.put(e, 0x22C, 'I', 0)
        scene.put(e, 0x168, 'f', 1.0)
        scene.put(rate, 0, 'f', 1.0)
        scene.put(d, 0x254, '3I', 0, 0, 0)
        scene.put(e, 0x1A4, 'I', 0)
        scene.put(s, 0x23C, 'f', abs(rng.uniform(0, 3)))
        for k in range(3):
            scene.put(e, 0x1C0 + 4 * k, 'f', rng.uniform(0.1, 3))
            scene.put(s, 0x220 + 4 * k, 'f', rng.uniform(0.1, 3))
    if shape == 10 and rng.random() < 0.1:
        # A box of no size: every particle at the middle. One particle, no speed, the registers the original reads
        # there (docs/fixes.md: the emitter's +0x1C8 and the set's y and z scales times the data's sizes) positive or +0.
        scene.put(e, 0, 'i', 1)
        scene.put(e, 0x22C, 'I', 0)
        scene.put(e, 0x168, 'f', 1.0)
        scene.put(rate, 0, 'f', 1.0)
        scene.put(d, 0x254, '3I', 0, 0, 0)
        scene.put(e, 0x1A4, 'I', 0)
        scene.put(s, 0x23C, 'f', rng.uniform(0, 3))
        for k in range(3):
            scene.put(e, 0x1C0 + 4 * k, 'f', rng.uniform(0.1, 3))
            scene.put(s, 0x220 + 4 * k, 'f', rng.uniform(0.1, 3))
    if shape == 10 and rng.random() < 0.15:
        # The first particle's face on a line between thirds (its first draw) or between sides (its second).
        if rng.random() < 0.6:
            scene.put(e, 0x88, 'I', rng.choice([0x55555554, 0x55555555, 0xAAAAAAA9, 0xAAAAAAAA]))
        else:
            scene.put(e, 0x88, 'I', seed_before(rng.choice([0x7FFFFFFF, 0x7FFFFFFE]), 1))
    if shape in (3, 7, 9) and rng.random() < 0.05:
        # A draw of exactly 0 (an old seed of 0) where the shape takes a square root: the radius of a disc or tube
        # filled to its middle (its second draw), or how far out in a ball (its third).
        scene.put(d, 0x17F, 'B', 0)
        scene.put(d, 0x182, 'B', 0)
        if shape != 7:
            scene.put(d, 0x26C, 'f', 1.0)
        scene.put(e, 0x88, 'I', seed_before(0, 1 if shape != 7 else 2))
    if shape == 14 and rng.random() < 0.15:
        # The first particle's edge on the line between the halves: an old seed of 0x7FFFFFFF or one below, for the
        # first draw (which edges) or the second (which of the two).
        scene.put(e, 0x88, 'I', seed_before(rng.choice([0x7FFFFFFF, 0x7FFFFFFE]), rng.choice([0, 1])))
    scene.put(d, 0x250, 'i', shape)
    scene.arg = shape
    return scene, e


def seed_before(seed, steps):
    """The emitter seed that many steps before `seed` (the step is seed * 0x41C64E6D + 0x3039)."""
    inverse = pow(0x41C64E6D, -1, 1 << 32)
    for _ in range(steps):
        seed = (seed - 0x3039) * inverse & 0xFFFFFFFF
    return seed


SHAPE_WAIVE = [
    ('the push\'s direction is (0, 0, 0) only when drawn and both its draws give exactly a half: the seeds s with '
     'float(s) = 2^31 are 2^31 - 64 to 2^31 + 128, and none of the 193 is followed by one of them',
     [(a, 'held') for a in (0x3E85CC, 0x3E85D0, 0x3E85D4, 0x3E939C, 0x3E93A0, 0x3E93A4, 0x3E9A74, 0x3E9A78,
                            0x3E9A7C, 0x3EA0C0, 0x3EA0C4, 0x3EA0C8, 0x3EEE6C, 0x3EA450, 0x3EA454, 0x3EA458,
                            0x3EA94C, 0x3EA950, 0x3EA954, 0x3EAD80, 0x3EAD84, 0x3EAD88, 0x3EB4B8, 0x3EB4BC,
                            0x3EB4C0, 0x3EBA8C, 0x3EBA90, 0x3EBA94, 0x3EC5B8, 0x3EC5BC, 0x3ECAE8, 0x3ECAEC,
                            0x3ECAF0, 0x3ED1D8, 0x3ED1DC, 0x3ED1E0)]
     + [(0x3EC038, 'failed'), (0x3EEB9C, 'failed')]
     + [(a, 'run') for a in (0x3EC03C, 0x3EC040, 0x3EC044, 0x3EC048, 0x3EEBA0, 0x3EEBA4, 0x3EEBA8, 0x3EEBAC)]),
    ('shape 0 puts its particles at the static zeros, so the push always draws its direction',
     [(0x3E8564, 'held')])]


@test('effect_shapes', sources=SRC)
def shapes(c):
    rng = random.Random(0x3E83AC)
    tables = random_tables(rng)
    cases = []
    for _ in range(5000):
        shape = rng.choice(sorted(tf.SHAPE_FNS))
        scene, e = shape_scene(rng, shape)
        cases.append((scene, 'shape', e, 1))
    run_cases(c, 'shapes', cases, sorted(tf.SHAPE_FNS.values()) + [tf.START_SET], SHAPE_WAIVE, tables=tables,
              stand_ins=False)


def update_shape_scene(rng):
    """A shape's scene (shape_scene) with the emitter's frame members drawn as effect_frame_update draws them: its
    group's list, its state, wait and frame counts, the rate's second float, the data's emission window, wait, step and
    jitter, the emitter's two other matrices."""
    scene, e = shape_scene(rng, rng.choice(sorted(tf.SHAPE_FNS)))
    d, rate = DATS[0], RATES[0]
    g = rng.randrange(4)
    scene.put(e, 0x14, 'i', g)
    tf.link(scene, [e], (SYS, 0x20 + 4 * g), 0xCC, 0xD0)
    scene.put(e, 0x20, 'i', rng.choice([0, 0, 1, 7]))
    scene.put(e, 0x4, 'i', rng.choice([0, 0, 1, 3, 10, -1]))
    scene.put(e, 0x8, 'I', rng.getrandbits(5))
    scene.put(e, 0x8C, 'i', rng.choice([0, 1, 2, 5, 20, -3]))
    scene.put(e, 0x90, 'I', rng.choice([bits(rng.uniform(0, 1)), bits(1.0), 0, bits(rng.uniform(0.9, 1.2))]))
    scene.put(e, 0xA0, 'I', rng.choice([0, bits(rng.uniform(0, 3)), bits(rng.uniform(-3, 0))]))
    for off in (0x1CC, 0x1FC):
        matrix(scene, e, off)
    scene.put(rate, 4, 'I', rng.choice([bits(rng.uniform(0, 2)), bits(1.0), 0, bits(rng.uniform(-1, 3))]))
    scene.put(d, 0x17D, 'B', rng.choice([0, 0, 1]))
    scene.put(d, 0x183, 'B', rng.choice([0, 1]))
    for k in range(3):
        scene.put(d, 0x208 + 4 * k, 'f', rng.uniform(0.1, 3))
        scene.put(d, 0x214 + 4 * k, 'f', rng.uniform(-7, 7))
        scene.put(d, 0x220 + 4 * k, 'f', rng.uniform(-20, 20))
    for k in range(6):
        scene.put(d, 0x22C + 4 * k, 'f', rng.uniform(0, 2))
    scene.put(d, 0x2B4, 'f', rng.uniform(0.2, 3))
    lo = rng.uniform(0, 2)
    scene.put(d, 0x2BC, 'f', lo)
    scene.put(d, 0x2B8, 'f', lo + rng.uniform(0, 10))
    scene.put(d, 0x2C0, 'f', rng.uniform(0, 1.5))
    start = rng.choice([0, 0, 1, 3, -1])
    scene.put(d, 0x2C8, 'i', start)
    scene.put(d, 0x2CC, 'i', start + rng.choice([1, 4, 30, 1000, 0, -1]))
    scene.put(d, 0x2D0, 'i', rng.choice([0, 0, 1, 2, 5, -1]))
    scene.put(d, 0x2D4, 'i', rng.choice([0, 0, 1, 3, 10, -4]))
    scene.put(d, 0x53C, 'I', rng.choice([bits(rng.uniform(0, 0.5)), bits(rng.uniform(-0.5, 0)), 0, 0x80000000]))
    return scene, e


@test('effect_update_shapes', sources=SRC)
def update_shapes(c):
    """The emitter's frame (0x003F77B4) and the emission by distance (0x003F44EC) over the game's own shapes on both
    sides, where effect_frame_update has them stand in. Its branches are covered there and the shapes' here in
    effect_shapes, so this one checks only that the pieces agree run together."""
    rng = random.Random(0x3F77B5)
    tables = random_tables(rng)
    cases = []
    for _ in range(1500):
        scene, e = update_shape_scene(rng)
        if rng.random() < 0.2:
            cases.append((scene, 'distance', e, 1))
        else:
            cases.append((scene, 'update', e, rng.choice([1, 1, 2, 3])))
    run_cases(c, 'update_shapes', cases, [], [], tables=tables, stand_ins=False)
