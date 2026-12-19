"""Differential tests of a new particle taken and started (src/game/effect/effect_emit.cpp; docs/effects.md, "A
particle's start"): 0x003F856C, 0x003E8698, 0x003E728C, 0x003E8730 and 0x00112388 run as the original's code in Unicorn
and as ours on the same drawn scenes, through test_effect_frame.py's scene harness, every modeled member compared."""
import random
import struct

from check import test
import test_effect_frame as tf
from test_effect_frame import Scene, bits, matrix, run_cases, SYS, SETS, EMIS, DATS, RATES, PARS, ALPHAS, SCALES, ANIMS

SRC = tf.SRC + ['tests/differential/test_effect_emit.py', 'src/game/effect/effect_emit.h',
                'src/game/effect/effect_emit.cpp', 'src/game/sead/random.h', 'src/game/sead/random.cpp',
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
    scene.put(d, 0x328, 'i', rng.choice([0, 1, 4, 6, -1]))   # 5 starts a set of the particle's own (not ported)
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


START_WAIVE = [('data +0x328 of 5 starts a set for the particle (0x003F80EC), not ported in this part: never drawn',
                [(0x3E8244, 'failed'), (0x3E8248, 'run'), (0x3E82C4, 'run'), (0x3E82C8, 'run'), (0x3E82CC, 'run'),
                 (0x3E82D0, 'run'), (0x3E82D4, 'run'), (0x3E82D8, 'run')]),
              ('the static zeros\' second guard check: the first left the guard nonzero, so the acquire (0x00100174) '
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
