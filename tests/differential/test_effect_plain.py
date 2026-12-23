"""Differential tests of the plain particles (docs/effects.md, "The plain particles"; src/game/effect/effect_plain.cpp, and
updateSimpleEmitter in effect_frame.cpp). The original's code in Unicorn and ours run on the same scenes of test_effect_frame.py's
harness; every modeled member of the particles, the emitter, its sets and its handler, every command, the draw's state at 0x00716238
and the answer are compared.

  effect_plain_draw     the first and third handlers' draws (0x003F43DC, 0x003F4D34) on made-up emitters, held and not, written and
                        not, with particles whose life is over
  effect_simple_step    the third handler's step (0x003F4A48), up to six frames running
  effect_plain_player   frames of step and draw together, with the game's own shapes, on every emitter of the player's effect file
                        that either handler draws, set up by the original's own code
"""
import random
import struct

from check import test
import test_effect_frame as tf
import test_effect_particles as tp
from test_effect_frame import bits, run_cases, SYS, SETS, OWNS, EMIS, DATS, RATES, PARS, ALPHAS, SCALES
from test_effect_emit import floats, random_tables
from test_effect_particles import body, particle, pattern, colors, drawing, draw_state, CMDS, RAWS

SRC = tp.SRC + ['tests/differential/test_effect_plain.py', 'src/game/effect/effect_plain.h', 'src/game/effect/effect_plain.cpp',
                'src/game/effect/effect_parts.h', 'src/game/effect/effect_parts.cpp', 'src/game/effect/effect_children.h',
                'src/game/effect/effect_children.cpp', 'src/game/effect/effect_full.h', 'src/game/effect/effect_full.cpp',
                'src/game/effect/effect_trails.h', 'src/game/effect/effect_trails.cpp']
PLAIN_DRAW, SIMPLE_DRAW, SIMPLE_STEP = 0x003F43DC, 0x003F4D34, 0x003F4A48
PLAIN, SIMPLE = 0, 2   # effect_frame_cli's n=, with 1 for held
PARTS = [PLAIN_DRAW, SIMPLE_DRAW, 0x003F41F8, 0x003F6B40, 0x003ED794, 0x003EF924, 0x003F13CC, 0x003EDB8C, 0x003F06D8, 0x003F167C]
tf.SIZES.update({PLAIN_DRAW: 272, SIMPLE_DRAW: 252, SIMPLE_STEP: 748, 0x003F41F8: 172, 0x003F6B40: 708, 0x003ED794: 1016,
                 0x003EF924: 1884, 0x003F13CC: 620, 0x003EDB8C: 688, 0x003F06D8: 892, 0x003F167C: 368})   # docs/port-inventory.tsv


def drawn(scene, e, h, kind, held, at=CMDS + 0x10):
    scene.entry, scene.answers, scene.arg = (SIMPLE_DRAW if kind else PLAIN_DRAW, [h, at, e, held]), True, h
    scene.words = ['n=%x' % (kind | held), 'cmds=%x' % at]
    return scene, 'draw', e, 1


def framed(scene, e, h, kind, times, at=CMDS + 0x10):
    drawn(scene, e, h, kind, 0, at)
    scene.then, scene.entry = scene.entry, (SIMPLE_STEP if kind else tf.UPDATE, [h, e] if kind else [SYS, e])
    return scene, 'frame', e, times


def timings(scene, p, i):
    """The numbers of particle i's alpha and size, their two ages near its own."""
    rng = scene.rng
    age = scene.get(p, 0, 'i')
    for at, kind, off, n in ((ALPHAS[i], 'pa', 0x60, 2), (SCALES[i], 'ps', 0x6C, 4)):
        scene.add(kind, at)
        scene.put(at, 0, '2i', *[rng.choice([age - 1, age, age + 1, 0, rng.randint(-5, 200)]) for _ in range(2)])
        floats(scene, at, 8, n, -0.3, 0.3)
        scene.put(p, off, 'I', at)


def plain_scene(rng):
    scene, e, d, p = body(rng)
    h = drawing(scene, e, d, p)
    draw_state(scene, e, d)
    if rng.random() < 0.6:   # more emitters whose particles are written than draw_state makes
        scene.put(e, 0x292, 'B', 0)
        scene.put(OWNS[0], 0x283, 'B', 0)
        scene.put(d, 0x180, 'B', 1)
        scene.put(e, 0x90, 'f', 1.0)
    scene.objs[CMDS] = ['cmd', bytearray(b'\xCD' * 0x800)]
    scene.put(h, 0xC, '3I', *[rng.getrandbits(16) for _ in range(3)])
    items = [p] + PARS[2:2 + rng.choice([0, 0, 1, 2, 3])]
    for i, q in enumerate(items):
        if i:
            scene.add('par', q)
            particle(scene, q, e, d, scene.get(e, 0xC8))
        if rng.random() < 0.6:   # alive
            scene.put(q, 0, 'i', rng.randint(0, max(0, scene.get(q, 4, 'i') - 1)))
        floats(scene, q, 0x14, 3, -3, 3)
        floats(scene, q, 0x7C, 13, -2, 2)
        if rng.random() < 0.3:   # standing still, or nearly, or in one direction only
            scene.put(q, 0x20, '3I', *[rng.choice([0, 0, bits(1e-5), 0x38D1B717, 0x38D1B718, 0xB8D1B717, 0x7FC00000]) for _ in range(3)])
        for off in (0x7C, 0x80, 0x98, 0x9C):
            if rng.random() < 0.2:
                scene.put(q, off, 'f', rng.choice([-1, 1]) * rng.uniform(999, 1001))
        timings(scene, q, i)
        pattern(scene, d, q)
    if rng.random() < 0.05:
        items = []
    tf.link(scene, items, (e, 0xDC), 0x13C, 0x140)
    scene.put(e, 0xDC, 'I', items[0] if items else 0)
    scene.put(e, 0xE4, 'I', items[-1] if items else 0)
    scene.put(e, 0xC, 'i', len(items))
    if rng.random() < 0.3:   # one of them has started a set
        s, g = scene.add('set', SETS[0]), rng.randrange(4)
        scene.put(s, 0x5810, 'i', g)
        scene.put(s, 0x5814, 'I', d)
        tf.link(scene, [s], (SYS, 0x340 + 4 * g), 0x5870, 0x5874)
        if items:
            scene.put(rng.choice(items), 0x148, 'I', s)
    scene.put(e, 0x2A8, '6B', rng.randrange(8), rng.randrange(7), rng.randrange(4), *[rng.choice([0, 1]) for _ in range(3)])
    scene.put(e, 0x234, 'I', rng.getrandbits(32))
    scene.put(d, 0x188, 'I', rng.getrandbits(32))
    scene.put(e, 0x29C, 'I', rng.getrandbits(8))
    scene.put(d, 0x17B, 'B', rng.choice([0, 1]))
    floats(scene, d, 0x300, 4, -1, 1)
    floats(scene, d, 0x374, 2, -1, 1)
    floats(scene, d, 0x38C, 7, -0.2, 0.2)
    floats(scene, d, 0x3EC, 2, -1, 1)
    floats(scene, d, 0x404, 2, -1, 1)
    floats(scene, d, 0x41C, 1, -1, 1)
    scene.put(d, 0x504, 'I', rng.choice([0, 0x80000000, scene.f(0, 2), scene.f(-2, 2), 0x7FC00000]))
    floats(scene, d, 0x538, 1, 0, 1.2)
    second = bytes(scene.objs[d][1][0x338:0x338 + 0x30])
    pattern(scene, d, p)
    scene.objs[d][1][0x3B0:0x3B0 + 0x30] = second
    if not (scene.get(d, 0x342, 'h') and scene.get(d, 0x3BA, 'h')):   # no length: the place is the age, for every one of them
        for q in items:
            scene.put(q, 0, 'i', rng.randrange(36))
        for at in (0x338, 0x3B0):
            scene.put(d, at + 1, 'B', 0)
            scene.put(d, at + 8, 'h', rng.choice([0, 2]))
    colors(scene, d)
    return scene, e, d, h


DRAW_WAIVE = []


@test('effect_plain_draw', sources=SRC)
def draw(c):
    rng = random.Random(0x3F43DC)
    cases = []
    for i in range(6000):
        scene, e, d, h = plain_scene(rng)
        cases.append(drawn(scene, e, h, (PLAIN, SIMPLE)[i & 1], int(rng.random() < 0.3)))
    run_cases(c, 'draw', cases, PARTS, DRAW_WAIVE)


STEP_WAIVE = []


@test('effect_simple_step', sources=SRC)
def simple_step(c):
    rng = random.Random(0x3F4A48)
    cases = []
    for _ in range(2500):
        scene, e = tf.update_scene(rng)
        scene.entry = (SIMPLE_STEP, [scene.get(e, 0xD4), e])
        cases.append((scene, 'simplestep', e, rng.choice([1, 1, 2, 3, 6])))
    run_cases(c, 'step', cases, [SIMPLE_STEP], STEP_WAIVE)


# --- the player's own effects ---

SET_UP, STARTS = 0x001130F4, 0x00113A34   # the original's own: an emitter made anew from its data


def made(o, scene, e, d, own):
    """Emitter e as the original's set-up leaves it for data d."""
    at_e, at_d, at_own = tf.TABLES + 0x4000, tf.TABLES + 0x5000, tf.TABLES + 0x6000
    o.write(at_own, bytes(scene.objs[own][1]))
    o.write(at_d, bytes(scene.objs[d][1]))
    o.write(at_e, bytes(0x2B0))
    o.write(at_e + 0x18, struct.pack('<I', at_own))
    o.write(at_e + 0x88, struct.pack('<I', scene.rng.getrandbits(32)))
    o.call(SET_UP, [at_e, at_d])
    o.call(STARTS, [at_e])
    scene.objs[e][1][:] = o.read(at_e, 0x2B0)


def player_scene(o, rng, data, record, kind):
    """An emitter of the player's file, its data's bytes `data` and its record's `record` (picked), as the original sets it up, in a
    set somewhere; its handler answers `kind`; with a pool of 16 particles and room for commands."""
    scene, e, d, p = body(rng, data)
    own = OWNS[0]
    for off in (0x19C, 0x1CC):   # the set somewhere, turned, of its own size
        for k in range(12):
            scene.put(own, off + 4 * k, 'f', rng.uniform(-1, 1) if k % 4 != 3 else rng.uniform(-60, 60))
    for off, n in ((0x214, 6), (0x22C, 6)):
        scene.put(own, off, '%df' % n, *[1.0] * n)
    made(o, scene, e, d, own)
    for off, v in ((0x18, own), (0x1C, RATES[0]), (0xD8, d)):
        scene.put(e, off, 'I', v)
    scene.put(RATES[0], 0, '4I', bits(1.0), bits(1.0), bits(1.0), 0x3F)
    g = rng.randrange(4)
    scene.put(e, 0x14, 'i', g)
    tf.link(scene, [e], (SYS, 0x20 + 4 * g), 0xCC, 0xD0)
    h = drawing(scene, e, d, p)
    scene.put(e, 0xD4, 'I', h)
    scene.put(h, 0, '2I', tf.HND_VT, kind)
    for q in (p, PARS[1]):
        scene.objs.pop(q, None)
    scene.put(e, 0xE0, 'I', 0)
    for i, q in enumerate(PARS[:16]):   # the system's ring, all free, each with its own numbers as the pool gives them
        scene.add('par', q)
        scene.put(q, 0x60, 'I', scene.add('pa', ALPHAS[i]))
        scene.put(q, 0x6C, 'I', scene.add('ps', SCALES[i]))
    scene.put(SYS, 0x32C, 'I', PARS[0])
    scene.put(SYS, 0x44C, 'i', 16)
    scene.put(SYS, 0x458, 'I', 15)
    scene.objs[e][1][0x23C + 0x18:0x23C + 0x60] = record[0x18:0x60]
    for i in range(2):   # the texture commands themselves are the test's: only how many there are is the file's
        n = struct.unpack_from('<I', record, 0x20 + 4 * i)[0]
        at_ = RAWS + 0x1000 + 0x400 * i
        scene.objs[at_] = ['raw', bytearray(struct.pack('<%dI' % n, *[rng.getrandbits(32) for _ in range(n)]) or bytes(4))]
        scene.put(e, 0x254 + 4 * i, 'I', at_)
    scene.put(e, 0x244, '2I', 0, 0)
    scene.put(SYS, 0x4B8, '2i', -1, -1)
    scene.put(SYS, 0x4C0, 'I', 1)
    scene.objs[CMDS] = ['cmd', bytearray(b'\xCD' * 0x1000)]
    scene.erand = [rng.getrandbits(32) for _ in range(4)]
    return scene, e, h


@test('effect_plain_player', sources=SRC)
def player(c):
    import arm_original
    rng = random.Random(0x604563)
    emitters, d8 = tp.effect_file()
    o = arm_original.original()
    cases, kinds = [], [0, 0]
    for at in emitters:
        data = bytearray(d8[at:at + 0x900].ljust(0x900, b'\0'))
        word = lambda off: struct.unpack_from('<I', data, off)[0]
        simple = word(4) >> 22 & 1
        if word(0) and not simple:
            continue
        kinds[simple] += 1
        struct.pack_into('<I', data, 0x138, 0)   # its curves: a place in the file
        numbers, record = tp.picked(o, bytes(data), word(0x190), False)
        scene, e, h = player_scene(o, rng, bytes(data), record, 3 if simple else 0)
        cases.append(framed(scene, e, h, SIMPLE if simple else PLAIN, rng.choice([2, 8, 25])))
    c.check(kinds[0] > 1500 and kinds[1] > 200, 'the file has %d emitters of the first kind and %d of the third' % tuple(kinds))
    theirs = run_cases(c, 'player', cases, [], [], tables=random_tables(rng), stand_ins=False)
    drew = sum(calls.count('A') - calls.count('A%x' % (CMDS + 0x10)) > 0 for calls, *_ in theirs)
    c.check(drew > 1500, 'only %d of the emitters drew a particle' % drew)
