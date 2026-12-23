"""Differential tests of the child particles and the trails (docs/effects.md, "Child particles"; src/game/effect/effect_children.cpp).
The original's code in Unicorn and ours run on the same scenes of test_effect_frame.py's harness; every modeled member of the
particles, the emitter, its sets and its handler, every command, the draw's state at 0x00716238 and the answer are compared.

  effect_children_draw    the second handler's draw of child particles (0x003F5734) on made-up emitters, held and not, written and not,
                          with particles whose life is over anywhere in the list
  effect_children_leave   what a particle leaves behind it (0x003F4E98, 0x003F58E8) on made-up ones: a trail, child particles, both
  effect_children_player  frames of an emitter's step, its particles' move, what they leave and their child particles' draw, with the
                          game's own shapes, on every emitter of the player's effect file whose particles leave a trail or have children
"""
import random
import struct

from check import test
import test_effect_frame as tf
import test_effect_particles as tp
import test_effect_plain as pl
from test_effect_frame import bits, run_cases, SYS, SETS, OWNS, RATES, PARS, ALPHAS, SCALES
from test_effect_emit import floats, random_tables
from test_effect_particles import body, particle, colors, drawing, draw_state, CMDS, RAWS

SRC = pl.SRC + ['tests/differential/test_effect_children.py']
CHILDREN, LEAVE, START, MOVE, DRAW, DRAW_HELD = 0x003F5734, 0x003F4E98, 0x003F58E8, 0x003ED284, 0x003EF31C, 0x003F1234
MOVE_PARENT, RELEASE = 0x003ED794, 0x003EA528
tf.SIZES.update({CHILDREN: 436, LEAVE: 1532, START: 2548, MOVE: 1296, DRAW: 1544, DRAW_HELD: 408})   # docs/port-inventory.tsv
TRAIL, BLOCKS = 0x710, 0x740   # where a made-up emitter's trail and fields are in its data


def drawn(scene, e, h, held, at=CMDS + 0x10):
    scene.entry, scene.answers, scene.arg = (CHILDREN, [h, at, e, held]), True, h
    scene.words = ['n=%x' % held, 'cmds=%x' % at]
    return scene, 'children', e, 1


def left(scene, e, p):
    scene.entry, scene.arg = (LEAVE, [e, p]), p
    return scene, 'leave', e, 1


def flags(rng, *often):
    """Random bits, some of them put in as often as not."""
    v = rng.getrandbits(32)
    for b in often:
        v = v & ~b | rng.choice([0, b])
    return v


def child_data(scene, e, d, p):
    """What the data says of child particles, and their emitter's copy of it."""
    rng = scene.rng
    scene.put(d, 0, 'i', 1)
    scene.put(d, 0x548, 'I', flags(rng))
    motion = flags(rng)
    scene.put(d, 0x570, 'I', motion)
    scene.put(e, 0x238, 'I', motion)
    scene.put(d, 0x17B, 'B', rng.choice([0, 1]))
    age = scene.get(p, 0, 'i')
    scene.put(d, 0x6B8, '3i', *[rng.choice([age - 1, age, age + 1, 0, rng.randint(-5, 200)]) for _ in range(3)])
    floats(scene, d, 0x69C, 1, -1.2, 1.2)
    floats(scene, d, 0x6AC, 3, -1, 1)
    floats(scene, d, 0x6D0, 2, 0, 1)
    floats(scene, d, 0x708, 1, -1.2, 1.2)
    count = rng.choice([1, 2, 4, 8, 16, 32])
    scene.put(d, 0x6CC, 'H2B', rng.choice([0, 1, 2, 5, 32, 300]), rng.choice([1, 2, 4, 8, 0]), 0)
    scene.put(d, 0x6D8, '32B', *[rng.randrange(256) for _ in range(32)])
    scene.put(d, 0x6F8, '2hB', rng.choice([0, 1, 2, 5, -3]), count, rng.choice([0, 1]))
    # the fields: those of test_effect_particles.py, one after another as the file has them
    at = BLOCKS
    scene.put(d, 0x54C, 'H', rng.getrandbits(6))
    scene.put(d, 0x556, 'H', at)
    for n in range(6):
        if scene.get(d, 0x54C, 'H') >> n & 1:
            block = tp.made_field(scene, e, p, n)
            scene.objs[d][1][at:at + len(block)] = block
            at += len(block)


def child_scene(rng):
    scene, e, d, p = body(rng)
    h = drawing(scene, e, d, p)
    draw_state(scene, e, d)
    # Written more often than draw_state has it.
    if rng.random() < 0.6:
        scene.put(e, 0x292, 'B', 0)
        scene.put(OWNS[0], 0x283, 'B', 0)
        scene.put(d, 0x180, 'B', 1)
        scene.put(e, 0x90, 'f', 1.0)
    scene.objs[CMDS] = ['cmd', bytearray(b'\xCD' * 0x800)]
    scene.put(h, 8, '4I', *[rng.getrandbits(16) for _ in range(4)])
    child_data(scene, e, d, p)
    items = [p] + PARS[1:1 + rng.choice([0, 1, 2, 3])]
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
        for at, kind, off, n in ((ALPHAS[i], 'pa', 0x60, 2), (SCALES[i], 'ps', 0x6C, 4)):
            scene.add(kind, at)
            floats(scene, at, 8, n, -0.3, 0.3)
            scene.put(q, off, 'I', at)
    if rng.random() < 0.05:   # a pattern of no length: the place is the age, for every one of them
        scene.put(d, 0x6F8, '2h', rng.choice([0, 2]), 0)
        scene.put(d, 0x548, 'I', scene.get(d, 0x548) & ~0x4000)
        for q in items:
            scene.put(q, 0, 'i', rng.randrange(32))
    if rng.random() < 0.05:
        items = []
    tf.link(scene, items, (e, 0xE0), 0x13C, 0x140)
    scene.put(e, 0xDC, 'I', 0)
    scene.put(e, 0xE0, 'I', items[0] if items else 0)
    scene.put(e, 0xE8, 'I', items[-1] if items else 0)
    scene.put(e, 0xC, '2i', 0, len(items) or rng.choice([0, 1]))   # now and then a count with nothing on the list
    scene.put(e, 0x29C, '2I', rng.getrandbits(8), rng.getrandbits(8))
    return scene, e, d, h


DRAW_WAIVE = []


@test('effect_children_draw', sources=SRC)
def draw(c):
    rng = random.Random(0x3F5734)
    cases = []
    for _ in range(3000):
        scene, e, d, h = child_scene(rng)
        held = int(rng.random() < 0.25)
        if (held or not scene.get(e, 0xE0)) and rng.random() < 0.2:   # a kind that has no child particles: not asked of its data here
            scene.put(d, 0, 'i', rng.choice([0, 2]))
        cases.append(drawn(scene, e, h, held))
    run_cases(c, 'draw', cases, [CHILDREN, MOVE, DRAW, DRAW_HELD], DRAW_WAIVE, tables=random_tables(rng))


def trail(scene, e, d, p):
    """The particle's set, its trail some way round its ring."""
    rng = scene.rng
    s = scene.add('set', SETS[0])
    scene.put(p, 0x148, 'I', s)
    scene.put(s, 0, 'I', p)
    scene.put(s, 0x5814, 'I', d)
    length = rng.choice([1, 2, 3, 4, 4, 5, 10, 60, 256])
    next_ = rng.choice([0, 1, length - 1, rng.randrange(length)]) % length
    oldest = rng.choice([0, next_, (next_ + 1) % length, length - 1, rng.randrange(length)])
    scene.put(s, 4, '2i', oldest, next_)
    scene.put(s, 0x580C, 'i', rng.choice([0, length - 1, length, rng.randrange(length + 1)]))
    scene.put(s, 0x5818, 'i', rng.randrange(1000))
    for back in range(4):
        floats(scene, s, 0xC + 0x58 * ((next_ - back) % length), 22, -60, 60)
    floats(scene, s, 0x584C, 9, -60, 60)
    if rng.random() < 0.15:   # it has not moved: no direction to make a unit long
        still = struct.unpack_from('<3I', scene.objs[p][1], 0x2C)
        scene.put(s, 0xC + 0x58 * ((next_ - 1) % length), '3I', *still)
        if rng.random() < 0.5:
            scene.put(s, 0x584C, '3I', 0, 0, 0)
    scene.put(d, 0x328, 'i', rng.choice([5, 5, 5, 5, 5, 0, 6]))
    scene.put(d, 0x550, 'H', flags(rng, 1) & 0xFFFF)
    scene.put(d, 0x55A, 'H', TRAIL)
    scene.put(d, TRAIL, 'i', rng.choice([0, 1, 2, 2, 3]))
    scene.put(d, TRAIL + 0x10, 'i', length)
    scene.put(d, TRAIL + 0x20, 'I', rng.choice([bits(1.0), 0x3F7FFFFF, scene.f(0, 1), scene.f(0, 1), scene.f(-1, 2)]))
    scene.put(d, TRAIL + 0x24, 'I', scene.f(0, 1))
    return s


def leave_scene(rng):
    scene, e, d, p = body(rng)
    colors(scene, d)
    child_data(scene, e, d, p)
    scene.put(p, 0, 'i', rng.choice([1, 2, 3, 4, scene.get(p, 0, 'i'), scene.get(p, 4, 'i'), 0]))
    floats(scene, p, 0x14, 3, -3, 3)
    floats(scene, p, 0xA8, 2, 0, 2)
    floats(scene, OWNS[0], 0x218, 1, 0, 2)
    floats(scene, e, 0x168 + 4 * 17, 2, 0, 2)
    scene.put(e, 0x86, 'H', rng.choice([rng.getrandbits(16), 0xFFFF, 0x1FF]))
    scene.put(e, 0x88, 'I', rng.getrandbits(32))
    if rng.random() < 0.6:
        trail(scene, e, d, p)
    elif rng.random() < 0.2:   # it could have one, but no set was free
        scene.put(d, 0x328, 'i', 5)
    if rng.random() < 0.7:
        scene.put(d, 0x548, 'I', scene.get(d, 0x548) | 1)
    life = rng.choice([1, 10, 60, rng.randint(0, 400)])
    timing = lambda: rng.choice([0, life, life - 1, 1, rng.randint(-5, 400)])
    every = rng.choice([0, 0, 1, 3, 10])
    scene.put(d, 0x560, '4i', rng.choice([1, 1, 2, 3, 0, -1]), rng.choice([0, 0, 50, 99, 100, 130, -20, 0x7FFFFFFF]), life, every)
    scene.put(p, 0x154, 'I', rng.choice([0, bits(float(every)), bits(every + 1.0), bits(every - 1.0), bits(2147483648.0), scene.f(0, 10)]))
    if rng.random() < 0.05:   # the one life for which no interval means every frame, whatever the counter says
        scene.put(d, 0x568, '2i', 1, 0)
        scene.put(p, 0x154, 'I', rng.choice([bits(-1.0), 0x7FC00000]))
    floats(scene, d, 0x574, 5, -2, 2)
    floats(scene, d, 0x588, 1, -10, 10)
    floats(scene, d, 0x630, 7, 0, 1.3)
    floats(scene, d, 0x64C, 7, 0, 1.3)
    scene.put(d, 0x668, 'i', rng.choice([0, 1, 2, 3, 4, -1]))
    floats(scene, d, 0x66C, 12, -4, 4)
    scene.put(d, 0x6A0, '3B', *[rng.choice([0, 1, 1]) for _ in range(3)])
    scene.put(d, 0x6B8, '3i', timing(), timing(), timing())
    floats(scene, d, 0x6C4, 2, 0, 2)
    # The pool: one of the two after the last taken is free, or none is.
    room = rng.choice([1, 2, 8])
    for i, q in enumerate(PARS[1:1 + room]):
        scene.add('par', q)
        particle(scene, q, e, d, 0)
        scene.put(q, 0x138, 'I', 0 if rng.random() < 0.8 else d)
        scene.put(q, 0x60, 'I', scene.add('pa', ALPHAS[i]))
        scene.put(q, 0x6C, 'I', scene.add('ps', SCALES[i]))
    scene.put(SYS, 0x32C, 'I', PARS[1])
    scene.put(SYS, 0x44C, 'i', room)
    scene.put(SYS, 0x458, 'I', rng.randrange(room))
    if rng.random() < 0.5:   # child particles there already
        q = scene.add('par', PARS[12])
        particle(scene, q, e, d, 0)
        scene.put(e, 0xE0, 'I', q)
        scene.put(e, 0xE8, 'I', q)
        scene.put(e, 0x10, 'i', 1)
    scene.guard3, scene.guard4 = [rng.choice([1, 1, 1, 0, 2]) for _ in range(2)]
    scene.erand = [rng.getrandbits(32) for _ in range(4)]
    return scene, e, d, p


LEAVE_WAIVE = []


@test('effect_children_leave', sources=SRC)
def leave(c):
    rng = random.Random(0x3F4E98)
    cases = [left(scene, e, p) for scene, e, d, p in (leave_scene(rng) for _ in range(6000))]
    run_cases(c, 'leave', cases, [LEAVE, START], LEAVE_WAIVE, tables=random_tables(rng))


# --- the player's own effects ---

def moved(e):
    """Each particle of the first list let go at the end of its life, or else moved, by the plain particles' code, and given to LEAVE."""
    def between(side):
        p = side.u32(e + 0xDC)
        while p:
            age, life = struct.unpack('<2i', side.o.read(p, 8))
            if age >= life:
                p = side.o.call(RELEASE, [p])[0]
                continue
            side.o.call(MOVE_PARENT, [e, p])
            side.o.call(LEAVE, [e, p])
            p = side.u32(p + 0x140)
    return between


@test('effect_children_player', sources=SRC)
def player(c):
    import arm_original
    rng = random.Random(0x372)
    emitters, d8 = tp.effect_file()
    o = arm_original.original()
    cases, whose, parents, trails = [], [], 0, 0
    for at in emitters:
        data = bytearray(d8[at:at + 0x900].ljust(0x900, b'\0'))
        word = lambda off: struct.unpack_from('<I', data, off)[0]
        if word(0) != 1 or word(4) >> 22 & 1:
            continue
        children, trailing = word(0x548) & 1, word(0x328) == 5
        parents += children
        trails += trailing
        struct.pack_into('<I', data, 0x138, 0)   # its curves: a place in the file
        numbers, record = tp.picked(o, bytes(data), word(0x190), children)
        for times in (3, 30, 150) if children or trailing else (8,):
            scene, e, h = pl.player_scene(o, rng, bytes(data), record, 1)
            for i in range(2):   # sets for the particles to start
                scene.add('set', SETS[i])
            scene.put(SYS, 0x33C, 'I', SETS[0])
            scene.put(SYS, 0x450, 'i', 2)
            scene.put(SYS, 0x45C, 'I', 1)
            scene.entry, scene.then, scene.between = (tf.UPDATE, [SYS, e]), (CHILDREN, [h, CMDS + 0x10, e, 0]), moved(e)
            scene.answers, scene.arg, scene.words = True, h, ['n=0', 'cmds=%x' % (CMDS + 0x10)]
            cases.append((scene, 'childframe', e, times))
            whose.append(at)
    c.check(parents == 48 and trails == 17, 'the file has %d emitters with child particles and %d with trails' % (parents, trails))
    theirs = run_cases(c, 'player', cases, [], [], tables=random_tables(rng), stand_ins=False)
    drew, trailed = set(), set()
    for (calls, errno, pieces, stray), which in zip(theirs, whose):
        if calls.count('A') - calls.count('A%x' % (CMDS + 0x10)) > 0:
            drew.add(which)
        blocks = dict(b[1:].split(':')[:2] for b in pieces.split())
        if any(int(blocks['%x' % s][2 * 0x580C:2 * 0x5810], 16) for s in SETS[:2]):   # its count of places
            trailed.add(which)
    c.check(len(drew) >= 40, 'only %d of the emitters drew a child particle' % len(drew))
    c.check(len(trailed) >= 15, 'only %d of the emitters laid a trail' % len(trailed))
