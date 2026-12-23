"""Differential tests of the trails' drawing (docs/effects.md, "The trails"; src/game/effect/effect_trails.cpp), and of the particles
moved for a set that is run ahead ("A set run ahead"). The original's code in Unicorn and ours run on the same scenes of
test_effect_frame.py's harness; every modeled member of the particles, their trails, the emitter, its set and its handler, every command
(the corners are among them), the draw's state at 0x00716238 and the answers are compared.

  effect_trails          a trail for each particle (0x003F1AB8) and one through all of them (0x003F23C4) on made-up emitters: rings of every
                         length, at every turn, with no place, one or two; none to write; and what they call given nothing
  effect_trails_player   every emitter with trails in the player's effect file, set up by the original's own code: 200 frames of its step
                         and its draws, as the file has it and with its emission and its particles' lives ended early, shown and not; the commands compared after
                         every frame
  effect_moved_unseen    the handlers' slots +0x18 and +0x1C (0x003F4680, 0x003F4E30, 0x003F62DC, 0x003F6638) on made-up emitters
  effect_run_ahead       a set run ahead (0x003E6F60), its emitters from the player's file and with the game's own handlers and shapes
"""
import math
import random
import struct

from check import test
import test_effect_children as tc
import test_effect_frame as tf
import test_effect_particles as tp
import test_effect_plain as pl
from test_effect_frame import bits, run_cases, SYS, SETS, OWNS, EMIS, PARS, ROOM, ROOM_SPAN
from test_effect_emit import floats, random_tables
from test_effect_particles import body, particle, drawing, draw_state, CMDS, RAWS

SRC = tc.SRC + ['tests/differential/test_effect_trails.py']
TRAILS, RIBBON, CORNERS, TRAIL_STATE, RIBBON_STATE = 0x003F1AB8, 0x003F23C4, 0x003F2234, 0x003F2E98, 0x003F31AC
FULL_DRAW = 0x003F5498
MOVE_PLAIN, MOVE_SIMPLE, MOVE_FULL, MOVE_CHILDREN, AHEAD = 0x003F4680, 0x003F4E30, 0x003F62DC, 0x003F6638, 0x003E6F60
tf.SIZES.update({TRAILS: 1748, RIBBON: 2772, CORNERS: 400, TRAIL_STATE: 704, RIBBON_STATE: 796, MOVE_PLAIN: 208, MOVE_SIMPLE: 104,
                 MOVE_FULL: 860, MOVE_CHILDREN: 264, AHEAD: 240})   # docs/port-inventory.tsv
TRAIL = tc.TRAIL   # where a made-up emitter's trail is in its data
VTABLES = (0x006EFDE4, 0x006EFE34, 0x006EFE0C)   # the first handler's, the second's and the third's


def strip_lists(scene):
    """The renderer's three lists for the trails; what the last is told is compared too."""
    for i, n in enumerate((3, 5, 7)):
        at = RAWS + 0x1900 + 0x40 * i
        scene.objs[at] = ['cmd' if i == 2 else 'raw', bytearray(struct.pack('<%dI' % n, *[0xA1000000 | i << 8 | k for k in range(n)]))]
        scene.put(scene.renderer, 0x958 + 12 * i, '2I', at, n)


def roomy(scene, size):
    """More room for commands; answers where they go."""
    assert size <= ROOM_SPAN
    scene.objs.pop(CMDS, None)
    scene.objs[ROOM] = ['cmd', bytearray(b'\xCD' * size)]
    scene.draw[0] = ROOM + 0x40
    return ROOM + 0x10


def drawn_numbers(scene, d, length, most=256):
    """What the draw reads of a trail's numbers."""
    rng = scene.rng
    scene.put(d, TRAIL + 4, '3i', rng.choice([0, 1, 1, 2]), rng.choice([0, 0, 1, 2, 3]), rng.choice([0, 1, 1]))
    floats(scene, d, TRAIL + 0x14, 2, 0, 1.2)
    scene.put(d, TRAIL + 0x1C, 'i', min(most, rng.choice([length, length, length + 1, 0, 2, 3, 4, 10, 11, 18, 19, 26, -1])))
    floats(scene, d, 0x4B8, 1, 0, 2)


def places(scene, s, count):
    """Every place of a trail's ring that can be read, some of their numbers odd."""
    rng, words = scene.rng, []
    for _ in range(22 * count):
        words.append(rng.choice(tf.ODD) if rng.random() < 0.01 else bits(rng.uniform(-60, 60)))
    struct.pack_into('<%dI' % len(words), scene.objs[s][1], 0xC, *words)


def made_up(rng, others):
    """An emitter to be drawn, with `others` particles more on its list."""
    scene, e, d, p = body(rng)
    h = drawing(scene, e, d, p)
    draw_state(scene, e, d)
    strip_lists(scene)
    scene.objs.pop(PARS[1], None)
    scene.put(e, 0xE0, 'I', 0)
    scene.put(h, 8, '4I', *[rng.getrandbits(16) for _ in range(4)])
    scene.put(h, 0x18, 'B', rng.choice([0] * 9 + [1]))
    items = PARS[:1 + others]
    for q in items:
        if q != p:
            scene.add('par', q)
            particle(scene, q, e, d, scene.get(e, 0xC8))
        floats(scene, q, 0x7C, 13, -2, 2)
    tf.link(scene, items, (e, 0xDC), 0x13C, 0x140)
    scene.put(e, 0xE4, 'I', items[-1])
    scene.put(e, 0xC, 'i', len(items))
    scene.put(e, 0x2A4, 'I', rng.getrandbits(8))
    return scene, e, d, h, items


def trails_scene(rng):
    scene, e, d, h, items = made_up(rng, rng.choice([0, 0, 1, 2]))
    most = 0
    for i, (p, s) in enumerate(zip(items, SETS)):
        tc.trail(scene, d, p, s)
        length = scene.get(d, TRAIL + 0x10, 'i')
        if i:   # one length for all of them
            length = scene.objs[SETS[0]][2]
            scene.put(d, TRAIL + 0x10, 'i', length)
            scene.put(s, 4, '2i', 0, rng.randrange(length))
            scene.put(s, 0x580C, 'i', rng.choice([length, rng.randrange(length + 1)]))
        scene.objs[s].append(length)
        scene.put(s, 0x5818, 'i', rng.choice([0, 1, length, rng.randrange(1000)]))
        scene.put(s, 0x5878, '2I', rng.getrandbits(8), rng.getrandbits(8))
        places(scene, s, length)
        if rng.random() < 0.1:
            scene.put(p, 4, 'i', 0)   # no life: passed over
    for s in SETS:
        if s in scene.objs:
            del scene.objs[s][2:]
    drawn_numbers(scene, d, length, 100 if len(items) > 1 else 256)
    for p in items:
        most += max(0, min(scene.get(d, TRAIL + 0x1C, 'i'), length))
    if rng.random() < 0.06:   # one with no trail, which ends them
        scene.put(rng.choice(items), 0x148, 'I', 0)
    elif rng.random() < 0.03:
        scene.put(SETS[0], 0x5814, 'I', 0)
    elif rng.random() < 0.02:
        scene.put(e, 0xDC, 'I', 0)
    at = roomy(scene, 0x1000 + 420 * most)
    return scene, e, h, at


def ribbon_scene(rng):
    count = rng.choice([1, 2, 2, 3, 4, 7, 8, 9, 10, 16, 17, 18, 24])
    scene, e, d, h, items = made_up(rng, count - 1)
    scene.put(d, 0x55A, 'H', TRAIL)
    scene.put(d, TRAIL, 'i', rng.choice([0, 1, 1, 2, 2, 3, -1]))
    drawn_numbers(scene, d, 4)
    scene.put(d, TRAIL + 0x24, 'I', rng.choice([bits(1.0), 0x3F7FFFFF, scene.f(0, 1), scene.f(0, 1), scene.f(-1, 2)]))
    life = rng.choice([1, 10, 40, 0x7FFFFFFF])
    scene.put(d, 0x31C, 'i', life)
    scene.put(e, 0, 'i', rng.choice([0, life - 1, life, min(life, 0x7FFFFFFE) + 1, rng.randint(0, 200)]))
    start = rng.randint(0, 20)
    scene.put(d, 0x2C8, '3i', start, rng.choice([0x7FFFFFFF, start, start + 1, start + 5, start + life // 2]), rng.choice([0, 0, 1, 3, 10]))
    floats(scene, d, 0x2C4, 1, 0, 4)
    for off, n in ((0x374, 2), (0x37C, 2), (0x38C, 2), (0x394, 1), (0x3A4, 1), (0x3EC, 2), (0x3F4, 2), (0x404, 2), (0x40C, 2), (0x41C, 1)):
        floats(scene, d, off, n, -1, 1)
    if rng.random() < 0.15:   # all of them in one place, or no way up: no direction to make a unit long
        for q in items:
            scene.put(q, 0x2C, '3f', 1.0, 2.0, 3.0)
    odd = rng.random()
    if odd < 0.04:
        scene.put(e, 0xC, 'i', rng.choice([0, -1, -2, -5]))
    elif odd < 0.06:
        scene.put(e, 0xDC, 'I', 0)
    elif odd < 0.1 and count > 1:   # more in the count than on the list
        scene.put(e, 0xC, 'i', count + rng.randint(1, 3))
    return scene, e, h, roomy(scene, 0x4800)


def asked(scene, e, h, ribbon, at):   # the draw gives them its handler from its +0x4 on
    scene.entry, scene.answers, scene.arg = (RIBBON if ribbon else TRAILS, [h + 4, at, e]), True, h
    scene.words = ['n=%x' % ribbon, 'cmds=%x' % at]
    return scene, 'trails', e, 1


def nothing_given(rng):
    """The corners and the two states asked with something missing."""
    for case in range(6):
        scene, e, d, h, items = made_up(rng, 0)
        p, at = items[0], CMDS + 0x10
        s = tc.trail(scene, d, p)
        if case == 0:
            scene.entry, scene.arg, scene.words = (CORNERS, [0, at, 0, 0]), 0, []
            name = 'corners'
        else:
            ribbon, given = case >= 4, 0 if case in (1, 4) else p
            if case == 2:
                scene.put(p, 0x148, 'I', 0)
            elif case == 3:
                scene.put(s, 0x5814, 'I', 0)
            elif case == 5:
                scene.put(p, 0x144, 'I', 0)
            scene.entry = (RIBBON_STATE if ribbon else TRAIL_STATE, [0, at, given, OWNS[0] + 0x22C, 0, 1, 0])
            scene.arg, scene.words = given, ['n=%x' % ribbon]
            name = 'state'
        scene.answers = True
        scene.words = scene.words + ['cmds=%x' % at]
        yield scene, name, e, 1


def nowhere(rng, ribbon):
    """No place for the commands, and none to write: no shader, no function of the system's, no trail long enough, an empty list."""
    scene, e, h, at = (ribbon_scene if ribbon else trails_scene)(rng)
    d = scene.get(e, 0xD8)
    scene.put(e, 0xDC, 'I', PARS[0])
    scene.put(h, 0x18, 'B', 0)
    scene.put(tp.SHADERS, 8, 'I', 0)
    scene.put(SYS, 0x4C0, '8I', *[0] * 8)
    scene.put(d, TRAIL + 0x1C, 'i', 2)
    scene.put(e, 0xC, 'i', -5)   # the ribbon goes by the count
    scene.put(scene.renderer, 0x95C, 'I', 0)
    return asked(scene, e, h, ribbon, 0)


TRAILS_WAIVE = [
    ('the trail\'s data is asked for at 0x003F1C78 already, through the same pointers, and nothing is written there between',
     [(0x3F1CA4, 'held')]),
    ('fewer than three places have left at 0x003F1D1C', [
        (0x3F1D7C, 'held'), (0x3F1DDC, 'failed'), (0x3F1DEC, 'failed'), (0x3F1DF0, 'held')]),
    ('corners wait only after two pairs at least (three places, or two particles): four are counted', [(0x3F2070, 'held'), (0x3F2D30, 'held')]),
    ('the strip\'s start was set in the first turn, to where 0x003F291C then wrote: not null', [(0x3F2768, 'failed'), (0x3F276C, 'run')])]


@test('effect_trails', sources=SRC)
def trails(c):
    rng = random.Random(0x3F1AB8)
    cases = [*nothing_given(rng), *(nowhere(rng, ribbon) for ribbon in (0, 1) * 6)]
    for _ in range(1500):
        scene, e, h, at = trails_scene(rng)
        cases.append(asked(scene, e, h, 0, at))
        scene, e, h, at = ribbon_scene(rng)
        cases.append(asked(scene, e, h, 1, at))
    run_cases(c, 'trails', cases, [TRAILS, RIBBON, CORNERS, TRAIL_STATE, RIBBON_STATE], TRAILS_WAIVE)


# --- the player's own effects ---

def game_weights():
    return struct.pack('<128f', *[(1 + math.cos(i * math.pi / 64)) / 2 for i in range(128)])


def children_too(e, h):
    """The child particles' draw, where the particles' own ended (0x003F8250)."""
    def after(side, end):
        side.calls.append('A%x' % side.o.call(tc.CHILDREN, [h, end, e, 0])[0])
    return after


@test('effect_trails_player', sources=SRC)
def player(c):
    import arm_original
    rng = random.Random(0x374)
    emitters, d8 = tp.effect_file()
    o = arm_original.original()
    cases, whose = [], []
    for at in emitters:
        data = bytearray(d8[at:at + 0x900].ljust(0x900, b'\0'))
        word = lambda off: struct.unpack_from('<I', data, off)[0]
        if word(0) != 1 or word(4) >> 22 & 1 or word(0x328) not in (5, 6):
            continue
        children = word(0x548) & 1
        struct.pack_into('<I', data, 0x138, 0)   # its curves: a place in the file
        numbers, record = tp.picked(o, bytes(data), word(0x190), children)
        for early in (0, 1):
            if early:
                struct.pack_into('<i', data, 0x2CC, struct.unpack_from('<i', data, 0x2C8)[0] + 30)
                struct.pack_into('<i', data, 0x31C, min(word(0x31C), 40))   # some live for ever
            for hidden in (0, 1):
                scene, e, h = pl.player_scene(o, rng, bytes(data), record, 1)
                strip_lists(scene)
                for s in SETS:   # sets for the particles to start
                    scene.add('set', s)
                scene.put(SYS, 0x33C, 'I', SETS[0])
                scene.put(SYS, 0x450, 'i', 3)
                scene.put(SYS, 0x45C, 'I', 2)
                scene.put(OWNS[0], 0x283, 'B', hidden)
                start = roomy(scene, 0x14000)
                scene.entry, scene.then, scene.answers, scene.arg = (tf.UPDATE, [SYS, e]), (FULL_DRAW, [h, start, e, 0]), True, h
                scene.words, scene.summed = ['n=4', 'cmds=%x' % start], ROOM
                if children:
                    scene.after = children_too(e, h)
                cases.append((scene, 'frame', e, 200))
                whose.append((at, word(0x328), early, hidden))
    kinds = [w[1] for w in whose]
    c.check((kinds.count(5), kinds.count(6)) == (4 * 17, 4 * 18), 'the file has %d emitters with trails and %d with one through all'
            % (kinds.count(5) // 4, kinds.count(6) // 4))
    theirs = run_cases(c, 'player', cases, [], [], tables=(*random_tables(rng), game_weights()), stand_ins=False)
    nothing, drew, over = 'A%x' % (ROOM + 0x10), set(), set()
    for (calls, *_), (at, kind, early, hidden) in zip(theirs, whose):
        ends = [w for w in calls.split() if w[0] == 'A']
        full = [i for i, w in enumerate(ends) if w != nothing]
        if full:
            drew.add(at)
            if ends[-1] == nothing or calls.count(' C') < 200:   # nothing left to write, or the emitter ended
                over.add(at)
    c.check(len(drew) == 35, 'only %d of the 35 emitters drew a trail' % len(drew))
    c.check(len(over) == 35, 'only %d of the 35 ran out' % len(over))


# --- moved, not drawn ---

def moved(scene, e, h, fn, kind):
    scene.entry, scene.arg, scene.words = (fn, [h, e]), h, ['n=%x' % kind]
    return scene, 'move', e, 1


MOVED_WAIVE = []


@test('effect_moved_unseen', sources=SRC + ['tests/differential/test_effect_full.py'])
def unseen(c):
    import test_effect_full as fu
    rng = random.Random(0x3F4680)
    cases = []
    for i in range(6000):
        if i % 4 == 3:
            scene, e, d, h = tc.child_scene(rng)
            if rng.random() < 0.05:   # none of them: a kind that has none is not asked of its data
                scene.put(e, 0xE0, 'I', 0)
                scene.put(d, 0, 'i', rng.choice([0, 2]))
            cases.append(moved(scene, e, h, MOVE_CHILDREN, 5))
            continue
        scene, e, d, h = fu.full_scene(rng) if i % 4 == 2 else pl.plain_scene(rng)
        scene.put(d, 4, 'I', rng.choice([0, 0x400, rng.getrandbits(32)]))
        cases.append(moved(scene, e, h, (MOVE_PLAIN, MOVE_SIMPLE, MOVE_FULL)[i % 4], (0, 2, 4)[i % 4]))
    run_cases(c, 'moved', cases, [MOVE_PLAIN, MOVE_SIMPLE, MOVE_FULL, MOVE_CHILDREN], MOVED_WAIVE,
              tables=(*random_tables(rng), fu.weights(rng)))


@test('effect_run_ahead', sources=SRC)
def ahead(c):
    import arm_original
    rng = random.Random(0x3E6F60)
    emitters, d8 = tp.effect_file()
    o = arm_original.original()
    chosen = {0: [], 1: [], 2: []}
    for at in emitters:
        kind, flags, trail = (struct.unpack_from('<I', d8, at + off)[0] for off in (0, 4, 0x328))
        which = 2 if flags >> 22 & 1 else 1 if kind == 1 else 0
        with_more = which == 1 and (trail in (5, 6) or struct.unpack_from('<I', d8, at + 0x548)[0] & 1)
        chosen[which].append((not with_more, at))
    cases, own = [], OWNS[0]
    for which, some in chosen.items():
        some.sort()   # those with trails and child particles first
        for _, at in some[:70] + rng.sample(some[70:], 80):
            data = bytearray(d8[at:at + 0x900].ljust(0x900, b'\0'))
            word = lambda off: struct.unpack_from('<I', data, off)[0]
            struct.pack_into('<I', data, 0x138, 0)
            if rng.random() < 0.5:   # it ends within the frames asked for
                struct.pack_into('<i', data, 0x2CC, struct.unpack_from('<i', data, 0x2C8)[0] + 2)
                if which != 2:
                    struct.pack_into('<i', data, 0x31C, rng.choice([1, 3]))
            numbers, record = tp.picked(o, bytes(data), word(0x190), which == 1 and word(0x548) & 1)
            scene, e, h = pl.player_scene(o, rng, bytes(data), record, (0, 1, 3)[which])
            scene.put(h, 0, 'I', VTABLES[which])
            for s in SETS[:2]:
                scene.add('set', s)
            scene.put(SYS, 0x33C, 'I', SETS[0])
            scene.put(SYS, 0x450, 'i', 2)
            scene.put(SYS, 0x45C, 'I', 1)
            generation = scene.get(e, 0x20)
            # Two more in the set: one of another generation, one that has ended.
            others = [scene.add('emi', a) for a in EMIS[1:3]]
            scene.put(others[0], 0x20, 'I', generation + 1)
            scene.put(others[0], 0xD4, 'I', h)
            scene.put(others[1], 0x20, 'I', generation)
            order = [e, *others]
            rng.shuffle(order)
            scene.put(own, 4, '3i', rng.choice([1, 1, 1, 1, 2, 0]), rng.choice([3, 3, 3, 3, 3, 0]), generation)
            scene.put(own, 0x10, '3I', *order)
            group = rng.randrange(12)
            scene.put(own, 0x198, 'I', group)
            lined = [own, scene.add('own', OWNS[1])]
            rng.shuffle(lined)
            tf.link(scene, lined, (SYS, 0x120 + 4 * group), 0x27C, 0x278)
            scene.put(SYS, 0x220 + 4 * group, 'I', lined[-1])
            frames = rng.choice([1, 2, 8, 20, 20, 0, -1])
            scene.entry, scene.arg = (AHEAD, [own, frames]), frames
            cases.append((scene, 'ahead', own, 1))
    run_cases(c, 'ahead', cases, [AHEAD], [], tables=(*random_tables(rng), game_weights()), stand_ins=False)
