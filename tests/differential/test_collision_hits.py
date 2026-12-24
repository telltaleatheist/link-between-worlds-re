"""Who is hit (src/game/collision/target.cpp, collision_mgr.cpp; docs/collision.md, "Who is hit"), against the original in Unicorn: a target asked
whether a shape touches it, all of them asked by each of the three ways there are, and a target put in its room's list and taken out. Compared: who is told
and in what order, all each is told with what its pointers lead to, the place moved, and every list from both ends (tests/objects/collision_hits.py)."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import kcl_file  # noqa: E402
import startup_run  # noqa: E402
import test_actor_life  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import ARCHIVES  # noqa: E402
from test_collision import BOOT as START, words  # noqa: E402
from test_collision_pairs import KINDS, beside  # noqa: E402
from test_collision_shapes import BALL, BOX, BOOT, PLANE, POINT, ROOM, TURNED, WIDE, Plain, number, unit  # noqa: E402
from test_collision_tree import NAN, NORMAL, SPECIAL  # noqa: E402

ME = ['tests/differential/test_collision_hits.py', 'tests/differential/test_collision_pairs.py', 'tests/differential/test_collision_shapes.py',
      'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/differential/test_actor_life.py',
      'tests/differential/test_stage_file.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
PLACE, LAST, FIRST, PART, DIRTY = 1, 2, 4, 8, 0x10
ALL, EACH = 0x7FFF, 0xFFFFFFFF
NOWHERE, ITS_ACTORS = 0xFFFF, 0xFF
WEAPONS = 0x12
# The functions without the words that stand between their instructions.
TARGET = [(0x004EDD4C, 0x14C), (0x004EDEDC, 0x20), (0x00589DFC, 0xF8), (0x004EDEFC, 0x588)]
# The guard's question is answered no only while another thread makes the same thing.
TARGET_WAIVE = [(0x00589EA0, 'held')]
# A room's address is never null.
WORLD_WAIVE = [(0x004A96EC, 'held'), (0x004A9C8C, 'failed')]
WORLD = [(0x004A8BFC, 0x174), (0x004A9120, 0x58), (0x004A9640, 0x1A8), (0x004A9BDC, 0x348), (0x004A9F3C, 0x5C)]


def react(k, group, taken):
    return 'col react %x %x ' % (k, group & 0xFFFF) + ' '.join('%x' % (v & 0xFFFF) for v in taken)


def aim(i, c, n=1, on=1, told=1, weapon=0x1F, kind=0xFF, groups=0xFFFF, damage=0, part=0.5, much=1.0, room=ITS_ACTORS, way=(0.0, 0.0, 0.0)):
    return 'col aim %x %s %x %x %x %x %x %x %x ' % (i, '-' if c is None else '%x' % c, n, on, told, weapon, kind, groups, damage) + words(part, much) + ' %x ' % room + words(*way)


def hit(way, mask, how, c, n=1, reaction=None, replies=EACH, ends=0):
    return 'col hit %s %x %x %x %s %s %x %x' % (way, mask, how, n, '-' if c is None else '%x' % c, '-' if reaction is None else '%x' % reaction, replies, ends)


def own_boxed(r, i, shape, wide=False):
    """The shape made; one whose box is not its own gets one about it."""
    near = [number(x) - 2.0 for x in shape.at] + [number(x) + 2.0 for x in shape.at]
    kept, shape.numbers = shape.numbers, [number(x) if shape.kind != PLANE else x for x in shape.numbers]
    op = shape.op(i, None if shape.ours else WIDE if wide or shape.kind == PLANE else near, flags=r.getrandbits(16), mark=r.getrandbits(32))
    shape.numbers = kept
    return op


def drawn_aim(r, i, c):
    return aim(i, c, r.choice((1, 0x400002, 9)), r.random() < 0.9, r.random() < 0.6, r.choice((0x1F, r.randrange(WEAPONS), r.randrange(WEAPONS), 0x12, 0x13, 0xFF)), r.getrandbits(8),
               r.choice((0xFFFF, 0xFFFF, r.getrandbits(16))), r.getrandbits(16), r.uniform(-2, 2), r.choice((1.0, 0.5, r.uniform(-1, 2))), way=[r.uniform(-1, 1) for _ in range(3)])


def reactions(r):
    """Every hit taken; none; drawn; and groups that are not a bit of the mask."""
    ops = [react(0, 0, [1] * WEAPONS), react(1, 0, [0] * WEAPONS), react(2, 3, [0x100] * WEAPONS)]
    ops += [react(k, r.randrange(16), [r.choice((0, 1, 2, 0x100, 0x7FFF, -1)) for _ in range(WEAPONS)]) for k in range(3, 9)]
    return ops + [react(9 + i, g, [1] * WEAPONS) for i, g in enumerate((16, 31, 32, 255, 256, -1, -256))]


PEOPLE = test_actor_life.world() + ['lvunits 3', test_actor_life.record(), 'lvspawn 2', test_actor_life.record(room=1), 'lvspawn 2', test_actor_life.record(room=0xFFFF), 'lvspawn 2']
THERE = START + ['col on'] + PEOPLE + ['lvset 2 54 2 ffff', 'col link 0']   # the actors 1, 400002 and 800003 in the rooms 0, 1 and none


def every_pair(r, n, special=0.0):
    ops = ['col bare', 'col bare', 'col target'] + reactions(r)
    for one in KINDS:
        for other in KINDS:
            for _ in range(n):
                shape = Plain(r, one, [r.uniform(-3, 3) for _ in range(3)], 3.0, special)
                at = beside(r, shape, r.choice((0.5, 0.2, 1.0)))
                ops += [own_boxed(r, 0, shape, r.random() < 0.2), own_boxed(r, 1, Plain(r, other, at, 1.5, special), r.random() < 0.2), drawn_aim(r, 0, 0)]
                for k in range(3):
                    ops.append(hit('one', 0, r.randrange(32) | DIRTY * (k == 0), 1, r.choice((1, 0x800003, 9)), r.choice((None, 0, 0, 0, 2, r.randrange(16))), r.choice((EACH, EACH, 0, 1, 2, 3, 5, 6))))
    return ops


BALLS = ['col bare', 'col bare', 'col target', 'col plain 0 6 3f 7 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 1.0), 'col plain 1 6 224 9 0 ' + words(*WIDE, 1.25, 0.0, 0.0, 0.5)]


def whom(r):
    """Every weapon against every reaction, every group against each bit of the mask; then who asks without a reaction: whose the shape is."""
    ops = BALLS + reactions(r)
    for weapon in [*range(0x15), 0x1F, 0x7F, 0x80, 0xFF]:
        ops.append(aim(0, 0, weapon=weapon))
        ops += [hit('one', 0, 3, 1, reaction=k) for k in range(9)]
    for bit in range(16):
        ops.append(aim(0, 0, weapon=0, groups=1 << bit))
        for g in (bit, bit ^ 1, bit + 16, bit + 0x100, bit - 0x100, 0x20):
            ops += [react(3, g, [1] * WEAPONS), hit('one', 0, 3, 1, reaction=3)]
    ops += [aim(0, 0, weapon=4), hit('one', 0, 3, 1, 1), react(3, 0, [0] * 4 + [1] + [0] * 13), 'col actor 1 3', 'col actor 400002 1']
    ops += [hit('one', 0, 3, 1, n) for n in (1, 0x400002, 0x800003, 9, 0)]
    # an actor of a plainer class has none to take
    ops += ['col actor 1 -', 'col actor 400002 -', 'lvmake a', 'lvmake s']
    return ops + ['col instead 1 0', hit('one', 0, 3, 1, 1), 'col instead 1 1', 'col actor 1 1', hit('one', 0, 3, 1, 1)]


def told(r):
    """Every way of who listens and what each says."""
    ops = BALLS + [aim(0, None), 'col meets 0 1', aim(0, 0), 'col meets 0 1', react(0, 0, [1] * WEAPONS)]
    for own in (0, 1):
        for much in (1.0, 0.5, -2.0, 0x7FC00000):
            ops.append(aim(0, 0, told=own, much=much, part=0x7F812345, way=(0.0, 1.0, 0x80000000)))
            ops += [hit('one', 0, how, 1, reaction=0, replies=replies) for how in range(32) for replies in ((0, 1, 2, 3, 5, 6, 7) if much == 1.0 or how & 8 else (0, 7))]
    return ops


def boxes():
    """Boxes that touch, a step of a float at a time, and those that do not compare: planes are met whatever their box."""
    ops = ['col bare', 'col bare', 'col target', react(0, 0, [1] * WEAPONS), aim(0, None), 'col plain 0 5 3f 0 1 ' + words(-1.0, -1.0, -1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0), aim(0, 0)]
    for i in range(6):
        for v in [kcl_file.bits(-1.0 if i > 2 else 1.0) + d for d in (-1, 0, 1)] + SPECIAL + [NAN]:
            box = [-0.5] * 3 + [0.5] * 3
            box[i] = v
            ops += ['col plain 1 6 3f 0 1 ' + words(*box, 0.0, 0.25, 0.0, 0.5), hit('one', 0, 3, 1, reaction=0)]
            ops += ['col plain 0 5 3f 0 1 ' + words(*box, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0), 'col plain 1 6 3f 0 1 ' + words(-1.0, -1.0, -1.0, 1.0, 1.0, 1.0, 0.0, 0.25, 0.0, 0.5), hit('one', 0, 3, 1, reaction=0),
                    'col plain 0 5 3f 0 1 ' + words(-1.0, -1.0, -1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0)]
    return ops


def of_the_player():
    """The reactions of the player's own actors, all four of each read, and one of every eighth actor's against every kind of hit, for every group and for one."""
    ops = BALLS + ['lvprofs']
    for actor in range(640):
        ops += ['col reactof 1 %x %x' % (actor, j) for j in sorted(range(4), key=lambda j: j == actor // 8 % 4)]   # the last is tried
        if actor % 8 == 0:
            for weapon in (*range(WEAPONS), 0x1F):
                ops += [aim(0, 0, weapon=weapon, groups=0xFFFF)] + [hit('one', 0, 3, 1, reaction=1)] + [aim(0, 0, weapon=weapon, groups=1 << (actor // 8 + weapon) % 16), hit('one', 0, 3, 1, reaction=1)]
    return ops


@test('collision_hits', sources=startup_run.SOURCES + ME)
def collision_hits(c):
    """0x004EDD4C with what it calls: a target of every kind of shape against every kind, drawn; what hits whom; who is told in which order."""
    r = random.Random(494)
    cases = [(NORMAL, THERE + every_pair(r, 4), None), (NORMAL, THERE + every_pair(r, 3, 0.06), None), (NORMAL, THERE + whom(r), None), (NORMAL, THERE + told(r), None), (NORMAL, THERE + boxes(), None)]
    for ops, at in (([aim(0, None), hit('one', 0, 3, 1)], '4edd68'), ([aim(0, 0), hit('one', 0, 3, None)], '4edd6c')):
        cases.append((NORMAL, BOOT + BALLS + ops, 'fault@' + at))
    startup_run.run(c, 'collision_hits', cases, waive=TARGET_WAIVE, functions=TARGET, start=THERE)


@test('collision_hits_player', sources=startup_run.SOURCES + ME)
def collision_hits_player(c):
    """The reactions of the player's own files."""
    ops = ARCHIVES + test_actor_life.world(0xC00000) + ['lvheaps c', 'col on', 'col link 0'] + of_the_player()
    startup_run.run(c, 'collision_hits_player', [(NORMAL, ops, None)], functions=())


def scene(r, n, askers):
    """n targets of drawn shapes close together, some in rooms' lists, some in every room's, some in two; and the shapes that ask."""
    ops, shapes = reactions(r), []
    for i in range(n):
        shape = Plain(r, r.choice((PLANE, BALL, BALL, BALL, BOX, TURNED, POINT)), [r.uniform(-2, 2) for _ in range(3)], 2.0)
        shapes.append(shape)
        ops += ['col bare', own_boxed(r, i, shape, True), 'col target', drawn_aim(r, i, i)]
    for i in range(n):
        ops += place(r, i)
    for i in range(n, n + askers):
        shape = Plain(r, r.choice((BALL, BALL, TURNED, BOX)), beside(r, r.choice(shapes), 0.3), 1.0)
        far = r.choice((0.0, 0.5, 2.0, 2.9, 3.1) if shape.kind != BOX else (0.0, 3.1))   # a point's way never ends
        shape.numbers = [max(x, 0.1) for x in shape.numbers] if shape.kind != BOX else shape.numbers
        ops += ['col bare', own_boxed(r, i, shape), 'col came %x ' % i + words(*(a + far * b for a, b in zip(shape.at, unit(r))))]
    return ops


def place(r, i):
    k, l = r.random(), r.choice((0, 0, 1, 2, 9, 14, 15, 0x100))
    return ['col every %x %x' % (i, l)] if k < 0.3 else ['col into %x %x' % (i, l)] + (['col beside %x %x' % (i, r.randrange(3))] if k > 0.85 else [])


def asks(r, n, askers, count):
    ops = []
    for _ in range(count):
        c = r.randrange(n, n + askers)
        way = r.choice(('here', 'rooms', 'rooms', 'along', 'along'))
        ops.append(hit(way, r.choice((ALL, ALL, 7, 1, 0, 0xFFFF8000, r.getrandbits(16))), r.randrange(32) | r.choice((0, 1)), c, r.choice((1, 0x400002, 0x800003, 9)), r.choice((None, None, 0, 0, 0, r.randrange(16))),
                       r.choice((EACH, EACH, EACH, 0, r.getrandbits(32))), r.choice((0, 0, 0, 1, 2, 3, 5))))
    return ops


def rooms_near(r):
    """Which rooms are asked: the stage's lists of them, with neighbors and without."""
    return r.choice((['col rooms'], ['col rooms'], ['col rooms', 'col near']))


@test('collision_hits_world', sources=startup_run.SOURCES + ME)
def collision_hits_world(c):
    """0x004A8F40, 0x004A9640 and 0x004A9BDC over lists with many targets, some of them of every room, for actors in rooms and in none; asked to end at each of
    those who are told; and what puts a target in a list and takes it out."""
    r = random.Random(4941)
    cases = []
    for link in (0, 1, 0xFFFF):
        ops = THERE + scene(r, 14, 10) + rooms_near(r) + ['col link %x' % link] + asks(r, 14, 10, 90)
        ops += ['col actor 1 3', 'col actor 400002 0', 'col actor 800003 2'] + asks(r, 14, 10, 40)
        for _ in range(12):
            i = r.randrange(14)
            ops += ['col leave %x' % i] + (place(r, i) if r.random() < 0.7 else ['col leave %x' % i]) + asks(r, 14, 10, 2)
        cases.append((NORMAL, ops, None))
    cases.append((NORMAL, THERE + homes(), None))
    cases.append((NORMAL, THERE + ways_along(), None))
    # what no longer has a home when the map is gone, but with none of its lists asked
    for way in ('rooms', 'along'):
        cases.append((NORMAL, THERE + BALLS + ['col link 0', 'col gone mgr', hit(way, 0, 3, 1, 1, 0)] , None))
    startup_run.run(c, 'collision_hits_world', cases, waive=WORLD_WAIVE, functions=WORLD, start=THERE)


def homes():
    """Whose room a target goes to: its own, its actor's, Link's, or every room's."""
    ops = BALLS + ['col came 0 ' + words(4.0, 5.0, 6.0)]
    for link in (0, 2, 0xFFFF, 0x8000):
        ops.append('col link %x' % link)
        for n in (1, 0x400002, 0x800003, 9, 0):
            for room in (0, 1, 3, ITS_ACTORS, NOWHERE, 0x8000):
                ops += [aim(0, 0 if n else None, n, room=room)] + ['col into 0 %x' % l for l in (0, 14, 15, 0xFFFFFFFF)]
        ops += ['col leave 0', 'col leave 0']
    return ops


def ways_along():
    """A ball on its way: how far is too far, how long a step, what is met at the start and at the end, and an end asked for that does not end it."""
    ops = ['col bare', 'col bare', 'col target', 'col target', react(0, 0, [1] * WEAPONS), 'col plain 0 6 3f 7 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.25), aim(0, 0, 9), aim(1, 0, 9, told=0), 'col into 0 0', 'col every 1 2']
    steps = lambda v: [kcl_file.bits(v) + d for d in (-1, 0, 1)]
    for x in [0.0, 0.2, 0.25, 0.5, 1.0, 2.0] + steps(3.0) + [5.0, 0x7F800000, 0x7FC00000, 0xFFC00000, 0x7F800001]:
        for half in (0.5, 0.3, 1.0):
            for size, kind in (([half], 6), ([half, 1.0, half], 7)):
                for end in (0.0, -1.0, 0.6):
                    ops += ['col plain 1 %x 224 9 0 ' % kind + words(*WIDE, end, 0.0, 0.0, *size), 'col came 1 ' + words(x, 0.0, 0.0)]
                    ops += [hit('along', mask, how, 1, 1, 0, replies, stop) for mask, how, replies, stop in ((5, 7, EACH, 0), (5, 3, 0, 1), (4, 15, EACH, 1), (0, 3, EACH, 0))]
    # as far as the steps are long, but not where they lead: it ends where the shape is
    ops += ['col plain 1 6 224 9 0 ' + words(*WIDE, -0.2641625702381134, 0.0, 0.0, 0.25), 'col came 1 ' + words(-0.7641626000404358, 0.0, 0.0), hit('along', 5, 3, 1, 1, 0)]
    # one that is no ball and no cylinder is a point: it asks once when it does not move
    for x in (0.0, 5.0):
        ops += ['col plain 1 8 224 9 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0), 'col came 1 ' + words(x, 0.0, 0.0), hit('along', 5, 3, 1, 1, 0)]
    return ops


@test('collision_hits_stops', sources=startup_run.SOURCES + ME)
def collision_hits_stops(c):
    """Where they read what is not there, and a way that never ends."""
    ready = BALLS + [react(0, 0, [1] * WEAPONS), aim(0, 0), 'col link 0']
    cases = []
    for way, gone, n, at in (('rooms', 'map', 9, '4a96a8'), ('rooms', 'stage', 9, '4a96b4'), ('rooms', 'map', 1, '4a96d4'), ('rooms', 'mgr', 1, '4a974c'),
                             ('along', 'map', 9, '4a9c54'), ('along', 'stage', 9, '4a9c60'), ('along', 'map', 1, '4a9c74'), ('along', 'mgr', 1, '4a9a24')):
        cases.append((NORMAL, THERE + ready + ['col gone ' + gone, hit(way, 1, 3, 1, n, 0)], 'fault@' + at))
    for way in ('rooms', 'along'):
        cases.append((NORMAL, THERE + ready + ['col link ffff', 'col gone mgr', hit(way, 1, 3, 1, 9, 0)], 'fault@4a9af8'))
    cases.append((NORMAL, THERE + ready + [hit('along', 1, 3, None, 1, 0)], 'fault@4a9cec'))
    for n, room, gone, at in ((9, ITS_ACTORS, 'map', '4a8c90'), (9, ITS_ACTORS, 'stage', '4a8c9c'), (1, 0, 'map', '4a8cd0'), (1, 0, 'stage', '4a8cd4'), (1, NOWHERE, 'mgr', '10f1dc')):
        cases.append((NORMAL, THERE + ready + [aim(0, 0, n, room=room), 'col gone ' + gone, 'col into 0 0'], 'fault@' + at))
    for n in (1, 0x800003):   # a point, and a ball of no size, in a room and in none
        for shape in ('8 224 9 0 ' + words(*WIDE, 9.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0), '6 224 9 0 ' + words(*WIDE, 9.0, 0.0, 0.0, 0.0)):
            cases.append((NORMAL, THERE + ready + ['col link ffff', 'col plain 1 ' + shape, 'col came 1 ' + words(8.0, 0.0, 0.0), hit('along', 1, 3, 1, n, 0)], 'ours@' + ('4a9f94' if n == 1 else '4a9eb4')))
    startup_run.run(c, 'collision_hits_stops', cases, functions=(), start=THERE)


@test('collision_hits_tube', sources=startup_run.SOURCES + ME)
def collision_hits_tube(c):
    """0x004336CC: a cylinder as it is made, over memory full of something else."""
    startup_run.run(c, 'collision_hits_tube', [(NORMAL, BOOT + ['col tube'], None)], functions=[(0x004336CC, 0x98)], start=BOOT)


@test('collision_hits_door', sources=startup_run.SOURCES + ME)
def collision_hits_door(c):
    """0x003249B4: a door's target taken out of the collision, once."""
    ops = [BALLS[0], BALLS[1], 'col door', 'col target', *BALLS[3:], aim(0, 0, 1, room=1), aim(1, 1, 1, room=1), 'col into 1 0', 'col into 0 0']
    for v in (0, 1, 0, 0x80):
        ops += ['col unasks 0 %x' % v, 'col into 0 2']
    startup_run.run(c, 'collision_hits_door', [(NORMAL, THERE + ops, None)], functions=[(0x003249B4, 40)], start=THERE)
