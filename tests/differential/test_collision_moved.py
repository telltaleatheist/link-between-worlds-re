"""A ball moved through the world (src/game/collision/moved_ball.cpp; docs/collision.md, "A ball"), against the original in Unicorn: one collider,
then a room with every kind of plain shape in it and the rooms of two of the player's stages with their collision files, short ways and long ones,
with and without a room of its own: where each ends, and who is told of what in which order. What a file's faces answer is the test's own."""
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
from test_collision import BOOT as START, ICE, ONE, WATER, turned, words  # noqa: E402
from test_collision_line import Faces  # noqa: E402
from test_collision_pairs import KINDS, beside  # noqa: E402
from test_collision_shapes import BOOT, FLAT, ROOM, WIDE, Plain, crowd, number, put, stage, unit  # noqa: E402
from test_collision_tree import ALL, NAN, NORMAL, SPECIAL  # noqa: E402

ME = ['tests/differential/test_collision_moved.py', 'tests/differential/test_collision_pairs.py', 'tests/differential/test_collision_shapes.py',
      'tests/differential/test_collision_line.py', 'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py',
      'tests/differential/test_actor_life.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
PUSH, TOLD, GATHERED, IN_ROOM, SAME, NO_START, NO_END, COUNT, END_GOES, FLATTER, LEFT = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x1000
NONE = 0xFFFF
# The functions without the words that stand between their instructions.
ONE_COLLIDER = [(0x005896AC, 0x39C), (0x00432F74, 0xA4)]
MOVED = [(0x004A7620, 0x324), (0x004A7960, 0x59C), (0x004A9F98, 0x334), (0x004AA300, 0x6F4)]
# What the functions' own code rules out. The guard of a list of squares answers no only while another thread makes the same; the layers go from 5 down, so
# each is less than 6; an end that is null was read through long before the squares are asked for in steps, where it is a place of the function's own; the
# squares are one at least, the ball's own; and a room's address is never null.
MOVED_WAIVE = [(at, 'held') for at in (0x004A77B4, 0x004A7C4C, 0x004AA278, 0x004AA6F0, 0x004A7A10, 0x004AA440, 0x004A7A34, 0x004AA464, 0x004AA064)] + [
    (at, 'failed') for at in (0x004A796C, 0x004A7970, 0x004A7974, 0x004A797C, 0x004A7CD4, 0x004A7CD8, 0x004A7CDC, 0x004A7CE4, 0x004AA3A0, 0x004AA3A8, 0x004AA3AC, 0x004AA3B8,
                              0x004AA508, 0x004AA510, 0x004AA514, 0x004AA520, 0x004AA748, 0x004AA750, 0x004AA758, 0x004AA760, 0x004AA8B4, 0x004AA8BC, 0x004AA8C4, 0x004AA8CC)]
HOWS = (PUSH | TOLD, PUSH, TOLD, 0, PUSH | TOLD | SAME, PUSH | TOLD | FLATTER)


def answers(r, n, met=0.5):
    """What the faces are to answer, one time after the other: whether they are met, and a push, which may come without."""
    return 'col faces ' + ' '.join('%x ' % (2 * (r.random() < 0.7) + (r.random() < met)) + words(*(r.uniform(-0.3, 0.3) for _ in range(3))) for _ in range(n))


def strike(mask, replies, at, was, radius, length, middle=(0.0, 0.0, 0.0)):
    return '%x %x ' % (mask, replies) + words(*at, *was, radius, length, *middle)


def roll(start, end, radius, middle=(0.0, 0.0, 0.0), mask=ALL, replies=ALL):
    return '%x %x ' % (mask, replies) + words(*start, *end, radius, *middle)


def world(how, layers, who, room, least, most, rolls):
    return 'col roll %x %x %x %x ' % (how, layers, who, room) + words(least, most) + ' ' + ' '.join(rolls)


def alone(r, n, special=0.0):
    """A collider with a plain shape, and every other time one from a file near it too, struck by balls about it."""
    ops = [answers(r, 7)]
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for k in range(n):
        for kind in KINDS:
            i = r.randrange(2)
            shape = Plain(r, kind, [r.uniform(-3, 3) for _ in range(3)], 3.0, special)
            kept, shape.numbers = shape.numbers, [number(x) for x in shape.numbers]
            near = [number(x) - 2.0 for x in shape.at] + [number(x) + 2.0 for x in shape.at]
            groups = []
            for _ in range(6):
                radius = r.choice((0.5, 0.25, r.uniform(0.05, 2.0), 0.0))
                at = beside(r, shape, radius)
                was = [x + r.choice((0.0, 0.1, 1.0)) * y for x, y in zip(at, unit(r))]
                middle = [r.choice((0.0, 0.0, r.uniform(-1, 1))) for _ in range(3)]
                groups.append(strike(r.choice((ALL, ALL, ALL, r.getrandbits(32))), r.choice((ALL, 0, r.getrandbits(32))),
                                     spoil(at), spoil(was), *spoil([radius, r.choice((0.0, 0.0, 0.3, 4.0))]), spoil(middle)))
            shape.numbers = kept
            ops += ['col as %x %x 1 %x %x' % (i, r.choice((7, 8)), r.getrandbits(16), r.random() < 0.7),
                    shape.op(i, None if shape.ours else r.choice((near, near, WIDE)), flags=r.choice((0x3F, 0x224, r.getrandbits(16))), mark=r.getrandbits(32))]
            ops += ['col strike %x %x ' % (i, how) + ' '.join(groups) for how in (PUSH | TOLD, r.choice(HOWS))]
    return ops


def edges():
    """A shape's box from 0 to 2 each way and a ball a step of a float at a time about where its reach begins; the file's own likewise; what each of the two
    shapes and the listener say, against what the other does; and the faces gathered."""
    ops = ['col faces 0 0 0 0']
    steps = lambda v: [kcl_file.bits(v) + d for d in (-1, 0, 1)]
    boxes = lambda v: [[v if i == k else 2.0 * (i > 2) for i in range(6)] for k in range(6)]
    asks = []
    for k in range(3):
        for v in [b for x in (3.0, 2.75) for b in steps(x)] + [b | 0x80000000 for b in steps(1.0) + steps(0.75)] + [NAN, 1.0]:
            at = [1.0] * 3
            at[k] = v
            asks += [strike(ALL, ALL, at, [1.0, 5.0, 1.0], 0.75, length) for length in (0.25, 0.0, NAN)]
    ops += ['col plain 0 6 3f 5 1 ' + words(0.0, 0.0, 0.0, 2.0, 2.0, 2.0, 1.0, 1.0, 1.0, 9.0), 'col as 0 9 1 4 1', 'col strike 0 3 ' + ' '.join(asks)]
    for v in (NAN, 9.0, -9.0):
        for box in boxes(v):
            ops += ['col plain 0 6 3f 5 1 ' + words(*box, 1.0, 1.0, 1.0, 9.0), 'col strike 0 3 ' + strike(ALL, ALL, [1.0] * 3, [1.0, 5.0, 1.0], 0.75, 0.25)]
    # the file's box, as wide as its cubes: found by going past each of its sides
    ops += ['col bare+ 1', 'col as 1 9 1 4 1', 'col faces 1 0 0 0']
    asks = []
    for k in range(3):
        for v in [x / 4 for x in range(-24, 84)] + [NAN]:
            at = [1.0, 0.0, 1.0]
            at[k] = v
            asks.append(strike(ALL, ALL, at, at, 0.5, 0.0))
    ops += ['col strike 1 3 ' + ' '.join(asks[i::3]) for i in range(3)]
    here, off, far = ([1.0, 0.25, 1.0], [1.0, 1.5, 1.0], [90.0, 0.25, 1.0])
    for watched in (0, 1):
        for faces in (0, 1, 2, 3):
            ops += ['col as 1 9 1 4 %x' % watched, 'col plain 1 6 3f 5 0 ' + words(*WIDE, 1.0, 0.0, 1.0, 0.25), 'col faces %x ' % faces + words(0.5, -0.25, 1.0)]
            for how in (0, PUSH, TOLD, PUSH | TOLD, PUSH | TOLD | GATHERED, PUSH | TOLD | FLATTER):
                ops.append('col strike 1 %x ' % how + ' '.join(strike(mask, replies, at, at, 0.5, 0.0, (0.0, 0.5, 0.0)) for at in (here, off, far) for mask in (ALL, 0) for replies in (0, 1)))
            ops += ['col kept 1 ' + words(1.0, 0.0, 1.0, 1.0) + ' 0 1 0', 'col strike 1 7 ' + strike(ALL, 1, here, here, 0.5, 0.0), 'col forget 1']
    # its place told to the faces is the ball's less its middle, where a number is lost on the way
    return ops + ['col strike 1 3 ' + strike(ALL, ALL, [1.0, 0.1, 1e-9], here, 0.5, 0.0, (0.0, 1e8, 1.0))]


@test('collision_moved', sources=startup_run.SOURCES + ME)
def collision_moved(c):
    """0x005896AC, a ball against one collider: a plain shape, one from a file, both; how near is near enough, a step of a float at a time; who is told."""
    r = random.Random(483)
    file = FLAT + ['col place 1 0 0 0', 'col box 1']
    start = BOOT + ['col still Actor/NotThere.kcl'] + file
    cases = [(NORMAL, start + alone(r, 10), None), (NORMAL, start + alone(r, 10, 0.05), None), (NORMAL, start + edges(), None)]
    startup_run.run(c, 'collision_moved', cases, functions=ONE_COLLIDER, start=BOOT)


def drawn(r, shape, long):
    """A way that ends in, at or beside the shape."""
    radius = r.choice((0.5, 0.4, r.uniform(0.05, 0.8)))
    end = beside(r, shape, radius)
    far = r.choice((0.0, 0.3, 1.0, r.uniform(1, 5), r.uniform(1, 5), r.uniform(5, long))) * radius
    start = [a - far * b for a, b in zip(end, unit(r))]
    middle = r.choice(([0.0] * 3, [0.0, radius, 0.0], [r.uniform(-1, 1) for _ in range(3)]))
    end, start = ([a - m for a, m in zip(v, middle)] for v in (end, start))
    if r.random() < 0.3:   # past it
        end = [b + (b - a) * r.random() for a, b in zip(start, end)]
    return roll(start, end, radius, middle, r.choice((ALL, ALL, ALL, r.getrandbits(32))), r.choice((ALL, ALL, 0, r.getrandbits(32))))


def ways(r, shapes, n, layers=(0x3F, 0x3F, 3, 6, 2, 0x28), who=(0, 1, 9), rooms=(0, 1, NONE, 0xFF)):
    """n askings of the world, each with a few ways, cut from and to so many radii."""
    ops = []
    for _ in range(n):
        how = r.choice(HOWS) | r.choice((0, IN_ROOM))
        cut = r.choice(((1.0, 4.0), (2.0, 4.0), (2.0, 4.0), (0.0, 8.0), (1.0, 100.0)))
        room = r.choice(rooms)   # with no actors there is none to have a room
        ops.append(world(how, r.choice(layers), 0 if room == 0xFF else r.choice(who), room, *cut, [drawn(r, r.choice(shapes), 9) for _ in range(3)]))
    return ops


BALL_THERE = ['col bare', 'col plain 0 6 3f 0 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.5), 'col link 0', 'col rooms', 'col room 0 0', 'col cell 0 0', 'col as 0 5 1 0 1', 'col faces 0 0 0 0']


def ends():
    """Where a way begins to be cut and where it no longer is, a step of a float at a time; how long a step is; what a push from one layer is to the next; and
    a start, an end or a radius that does not compare."""
    ops = ['col link 0', 'col rooms', 'col faces 0 0 0 0']
    ball = lambda i, x, y, z, half, layer: ['col bare', 'col plain %x 6 3f %x 0 ' % (i, i) + words(*WIDE, x, y, z, half), 'col room %x 0' % i, 'col cell %x %x' % (i, layer), 'col as %x 5 1 %x 1' % (i, i)]
    ops += ball(0, 0.0, 0.0, 0.0, 0.5, 1)
    steps = lambda v: [kcl_file.bits(v) + d for d in (-1, 0, 1)]
    ways = [roll([x, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5) for v in (0.5, 1.0, 2.0) for x in steps(v)]
    ways += [roll([v, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5) for v in SPECIAL] + [roll([1.5, 0.0, 0.0], [0.0, 0.0, v], 0.5) for v in SPECIAL] + [
        roll([1.5, 0.0, 0.0], [0.0, 0.0, 0.0], v) for v in (NAN, 0x7F800000, 0.0, -0.5)]
    ways += [roll([1.5, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5, (0.0, v, 0.0)) for v in SPECIAL]
    for depth in (9.0, 0.6000001, 0.6, 0.35, 1.1, 1.1000001, 0.15, NAN):
        ops += ['col small 3f000000 ' + words(depth)]
        ops += [world(how, 3, 0, 0, *cut, ways) for how in (PUSH | TOLD, PUSH | TOLD | IN_ROOM) for cut in ((1.0, 4.0), (2.0, 4.0), (NAN, 4.0), (1.0, NAN))]
    ops += ['col small 3f000000 ' + words(9.0)]
    # pushed on by one layer after the other, and by two in one
    for i, (x, z, layer) in enumerate(((0.6, 0.0, 5), (0.9, 0.3, 2), (0.0, 0.9, 2), (-0.4, 0.6, 1), (0.4, 1.2, 0), (0.2, -0.7, 0)), 1):
        ops += ball(i, x, 0.0, z, 0.5, layer)
    for i, x in ((7, 0.5), (8, -0.6)):   # of every room
        ops += ball(i, x, 0.0, -0.3, 0.4, 2) + ['col room %x ffff' % i, 'col out %x' % i, 'col last %x 2' % i]
    row = [roll([a, 0.1, b], [c, 0.0, d], 0.4, m) for a, b, c, d in ((3.0, 0.0, 0.3, 0.2), (0.3, 0.1, 0.3, 0.2), (1.5, 1.0, 0.0, 0.3), (0.1, -2.0, 0.1, 2.0)) for m in ([0.0] * 3, [0.0, 0.25, 0.5])]
    ops += [world(how | way, layers, 0, 0, *cut, row) for how in HOWS for way in (0, IN_ROOM) for layers in (0x3F, 6, 0x24, 1, 4) for cut in ((1.0, 4.0), (100.0, 100.0), (0.0, 100.0))]
    # a file's shape that pushes and is not met: the push stays, for the next step and for the next one asked
    ops += ['col still Actor/NotThere.kcl', 'col read ' + FLAT_FILE, 'col file 9 r', 'col place 9 0 0 0', 'col box 9', 'col as 9 5 1 9 1', 'col room 9 0', 'col last 9 2', 'col faces 2 %s 3 %s 0 0 0 0' % (
        words(0.1, 0.0, -0.1), words(-0.2, 0.1, 0.0))]
    return ops + [world(how | way, layers, 0, 0, 1.0, 8.0, row) for how in HOWS for way in (0, IN_ROOM) for layers in (0x3F, 4)]


FLAT_FILE = FLAT[0].split()[2]


@test('collision_moved_world', sources=startup_run.SOURCES + ME)
def collision_moved_world(c):
    """0x004A7620 and 0x004A9F98 in a room of one of the player's stages with every kind of plain shape in it: what is cut into steps and how long they are,
    the order of layers and lists, who moves the ball for whom, whose room it is, and a list that is cut short meanwhile."""
    r = random.Random(4831)
    cases = []
    for _ in range(2):
        shapes, ops = crowd(r, 0, 14)
        cases.append((NORMAL, ROOM + ['col link 0', answers(r, 7), 'col small 3f000000 ' + words(r.choice((9.0, 0.5)))] + ops + ['col rooms'] + ways(r, shapes, 20), None))
    cases.append((NORMAL, ROOM + ends(), None))
    # whose room it is: an actor's, or Link's; the actors 1 and 400002 are in the rooms 0 and 1
    actors = test_actor_life.world() + ['lvunits 3', test_actor_life.record(), 'lvspawn 2', test_actor_life.record(room=1), 'lvspawn 2', test_actor_life.record(room=0xFFFF), 'lvspawn 2']
    here = START + ['col on'] + actors + ['lvset 2 54 2 ffff'] + ['col link 0', 'col small 3f000000 41100000', 'col faces 0 0 0 0', 'col rooms']
    for i in range(4):
        here += ['col bare', 'col plain %x 6 3f %x 0 ' % (i, i) + words(*WIDE, 0.1 * i, 0.0, 0.0, 0.5), 'col as %x 5 1 %x 1' % (i, i), 'col room %x %x' % (i, (0, 1, 2, NONE)[i]), 'col last %x 1' % i]
    way = [roll([1.5, 0.0, 0.0], [0.5, 0.0, 0.0], 0.4), roll([0.9, 0.0, 0.1], [0.5, 0.0, 0.0], 0.4)]
    asks = [world(3 | IN_ROOM, 2, who, room, least, 4.0, way) for who in (0, 1, 5, 0x400002, 0x800003, 9) for room in (0, 1, 2, 0xFF, NONE, 0x8000, 3) for least in (1.0, 3.0)]
    cases.append((NORMAL, here + asks + ['col link 2'] + asks[:28], None))
    nowhere = here + ['col link ffff', world(3 | IN_ROOM, 0, 0, 0xFF, 1.0, 4.0, way)]
    cases += [(NORMAL, nowhere, None), (NORMAL, nowhere + [world(3 | IN_ROOM, 2, 0, 0xFF, 1.0, 4.0, way)], 'ours@581a40')]
    # a list that is cut short, and one that is not the one asked
    two = BALL_THERE + ['col bare', 'col plain 1 6 3f 0 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.4), 'col room 1 0', 'col cell 1 0', 'col as 1 6 1 0 1']
    short, slow = roll([0.3, 0.0, 0.0], [0.2, 0.0, 0.0], 0.5), roll([1.5, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5)
    for way, which, at in ((0, 0, '4a7a60'), (0, 1, '4a7dd0'), (IN_ROOM, 2, '4aa490'), (IN_ROOM, 3, '4aa834')):
        ask = lambda n: world(3 | way | COUNT | n << 10 | LEFT, 1, 0, 0, 1.0, 4.0, [short if which & 1 else slow])
        cases.append((NORMAL, ROOM + two + [ask(which ^ 1), ask(which)], 'fault@' + at))
    # one ball in each of nine squares, all of them met: the squares' order
    nine = ['col link 0', 'col rooms', 'col faces 0 0 0 0']
    for i in range(9):
        nine += ['col bare', 'col plain %x 6 3f %x 0 ' % (i, i) + words(*WIDE, 1.0 + 2 * (i % 3 - 1), 0.0, 1.0 + 2 * (i // 3 - 1), 0.9), 'col as %x 5 1 %x 0' % (i, i), 'col room %x 0' % i, 'col cell %x 1' % i]
    wide = [roll([1.0, y, 1.1], [1.1, 0.0, 1.0], 2.5) for y in (0.5, 6.0)]
    cases.append((NORMAL, ROOM + nine + [world(3 | way, 2, 0, 0, 1.0, 4.0, wide) for way in (0, IN_ROOM)], None))
    # an end that is taken away: the next layer has no squares
    ends_ = [world(TOLD | END_GOES | way | LEFT * n, 0x3F, 0, 0, 1.0, 4.0, [short, slow]) for way in (0, IN_ROOM) for n in (1, 2)]
    cases.append((NORMAL, ROOM + two + ['col out 0', 'col cell 0 3'] + ends_, None))
    # who no longer wants to be asked is asked all the same
    cases.append((NORMAL, ROOM + two + [world(3 | way | LEFT * n, 1, who, 0, 1.0, 4.0, [short, slow]) for way in (0, IN_ROOM) for n in (1, 2) for who in (0, 5, 6)], None))
    startup_run.run(c, 'collision_moved_world', cases, waive=MOVED_WAIVE, functions=MOVED, start=ROOM)


@test('collision_moved_stops', sources=startup_run.SOURCES + ME)
def collision_moved_stops(c):
    """Where they read what is not there, and the squares about a ball."""
    way = [roll([1.5, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5)]
    short = [roll([0.1, 0.0, 0.0], [0.0, 0.0, 0.0], 0.5)]
    ask = lambda how, room=0, who=0, ways=way, layers=1: world(how, layers, who, room, 1.0, 4.0, ways)
    cases = [(NORMAL, ROOM + BALL_THERE + [ask(how | side)], 'fault@' + at) for how in (3, 3 | IN_ROOM) for side, at in ((NO_START, '115c74'), (NO_END, '115c70'), (NO_START | NO_END, '115c70'))]
    for gone, how, room, ways, at in (('mgr', 3, 0, way, '4a7924'), ('mgr', 3, 0, short, '4a7ca8'), ('mgr', 11, 0, way, '4aa490'), ('mgr', 11, 0, short, '4aa834'), ('map', 11, 0, way, '4aa048'),
                                      ('map', 11, 0xFF, way, '4aa028'), ('stage', 11, 0xFF, way, '4aa034'), ('stage', 11, 0, way, '4aa3bc'), ('stage', 11, 0, short, '4aa764')):
        cases.append((NORMAL, ROOM + BALL_THERE[:7] + ['col out 0', 'col faces 0 0 0 0', 'col gone ' + gone, ask(how, room, ways=ways)], 'fault@' + at))
    # with no layer asked nothing of it is read
    cases += [(NORMAL, ROOM + ['col link 0', 'col gone ' + gone, ask(how, 0, ways=way + short, layers=0xFFC0)], None) for gone, how in (('mgr', 3), ('mgr', 11), ('stage', 11), ('map', 3))]
    cases.append((NORMAL, ROOM + BALL_THERE + [ask(11, 0xFF, 9)], 'fault@52fba8'))
    startup_run.run(c, 'collision_moved_stops', cases, functions=(), start=ROOM)


def in_stage(c, name, archive, paths, seed, part):
    """The player's collision files in a room of one of the player's stages, still and turned, with plain shapes among them, and balls on ways through their
    faces."""
    r = random.Random(seed + part)
    import szs_reader
    dump = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    files = szs_reader.Sarc(szs_reader.yaz0_decompress(dump.read('Archive/' + archive)))
    ops, places = ['col link 0', answers(r, 11, 0.3)], []
    for i, path in enumerate(paths):
        place, turn = [r.uniform(-8, 8) for _ in range(3)], turned(r) if i & 1 else ONE
        places.append((Faces(bytes(files.read(files.find('World/' + path)))), place, turn))
        ops += ['col %s %s' % ('moved' if i & 1 else 'still', path)] + ['col turn %x ' % i + words(*turn)] * (i & 1)
        ops += ['col %s %x ' % ('at' if i & 1 else 'place', i) + words(*place), 'col update %x' % i, 'col as %x %x 1 %x 1' % (i, i & 3, i)] + put(r, i, 0, r.choice((0, 1, 2)))
    shapes, more = crowd(r, len(paths), 12)
    ops += more + ['col rooms']
    for _ in range(24):
        ops += ways(r, shapes, 1)
        rolls = []
        for _ in range(3):
            faces, place, turn = r.choice(places)
            a, b = faces.line(r)
            out = lambda v: [p + sum(turn[3 * i + k] * v[k] for k in range(3)) for i, p in enumerate(place)]
            a, b = out(a), out(b)
            far = sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5
            rolls.append(roll(a, b, r.choice((0.4, 0.5, max(far / r.uniform(1, 9), 0.05))), (0.0, 0.4, 0.0)))
        room = r.choice((0, 0, NONE, 0xFF))
        ops.append(world(r.choice(HOWS) | r.choice((0, IN_ROOM)), r.choice((0x3F, 7, 3)), 0 if room == 0xFF else r.choice((0, 9)), room, 1.0, 9.0, rolls))
    startup_run.run(c, 'collision_moved_%s_%d' % (archive[7:-5].lower(), part), [(NORMAL, START + ['brec 2 ' + archive, 'col on'] + stage(name) + ops, None)], functions=(), start=ROOM)


for _name, _archive, _paths, _seed in (('DungeonWater1', 'DungeonWater1.szs', WATER, 4840), ('DungeonIce1', 'DungeonIce1.szs', ICE, 4850)):
    for _part in range(2):
        def _run(c, v=(_name, _archive, _paths, _seed, _part)):
            in_stage(c, *v)
        _run.__doc__ = "In a room of %s, drawn." % _name
        test('collision_moved_%s_%d' % (_archive[7:-5].lower(), _part), sources=startup_run.SOURCES + ME)(_run)
