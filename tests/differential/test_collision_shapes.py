"""A line against the plain shapes and against everything (src/game/collision/shape_line.cpp, Collider::line, CollisionMgr::line; docs/collision.md,
"A line"), against the original in Unicorn: each pair by itself with drawn places, sizes and turns, then a room with every kind of shape in it
and the player's collision files in the rooms of the player's stages; what is told, to whom and in which order, and where the line ends."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import kcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision import BOOT as START, ICE, ONE, WATER, heap, turned, words  # noqa: E402
from test_collision_line import Faces, asked  # noqa: E402
from test_collision_tree import ALL, NAN, NORMAL, SPECIAL, flat  # noqa: E402

ME = ['tests/differential/test_collision_shapes.py', 'tests/differential/test_collision_line.py', 'tests/differential/test_collision_tree.py',
      'tests/differential/test_collision.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
BOOT = ['run', 'col on', heap(0x100000), 'col mgr', 'col bare']
POINT, PLANE, BALL, TURNED, BOX, CAPSULE = 1, 5, 6, 7, 8, 9
PUSH, TOLD, GATHERED, ENOUGH, SAME, NO_START, NO_END, COUNT = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80
WIDE = [-1e6] * 3 + [1e6] * 3
UNSET = [0x7F7FFFFF] * 3 + [0xFF7FFFFF] * 3
CLOSE = 0x34000000   # 2^-23
FLAT = ['col read ' + flat().hex(), 'col file 1 r']
# The functions without the words that stand between their instructions.
SHAPES = [(0x0042AFC4, 0x160), (0x0042BD5C, 0x40C), (0x0042C18C, 0x150), (0x0042D218, 0x240), (0x0042D464, 0x14C), (0x0042D8F4, 0x19C), (0x0042DA98, 0x298),
          (0x004363B4, 0x74), (0x00589A8C, 0x320), (0x00589DC8, 0x34)]
WORLD = [(0x004A8030, 0x2C8), (0x004A97F8, 0x144)]
# What the functions' own code rules out: the guard's question is answered no only while another thread makes the same thing.
SHAPES_WAIVE = [(0x0042BDDC, 'held')]
# The lists are gone through from 0 to 5, so each is less than 6; the rows and the columns are 2 at least; a square is looked at again after it was found to be one.
WORLD_WAIVE = [(0x004A807C, 'held')] + [(at, 'failed') for at in (0x004A8118, 0x004A811C, 0x004A8120, 0x004A8128, 0x004A989C, 0x004A98A0, 0x004A98EC, 0x004A98F4)] + [
    (0x004A98A4, 'held'), (0x004A98C8, 'held')]


def groups(v):
    return ' '.join(w for g in v for w in g)


def cross(a, b):
    return [a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3] for i in range(3)]


def unit(r):
    while True:
        v = [r.uniform(-1, 1) for _ in range(3)]
        n = sum(x * x for x in v) ** 0.5
        if 0.1 < n < 1:
            return [x / n for x in v]


class Plain:
    """A drawn plain shape at `at`, no larger than `size` each way, and places on it."""

    def __init__(self, r, kind, at, size=3.0, special=0.0):
        self.r, self.kind, self.at = r, kind, at
        spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
        length = lambda: r.choice((r.uniform(0.1, 1.0), r.uniform(0.1, 1.0), 0.5, 0.0 if r.random() < 0.3 else 1.0)) * size
        self.numbers, self.box = [], WIDE
        if kind == PLANE:
            self.normal = r.choice((unit(r), [0.0, 1.0, 0.0], [-1.0, 0.0, 0.0]))
            self.numbers = self.normal + [r.choice((1.0, 1.0, -1.0)) * sum(a * b for a, b in zip(self.normal, at))]
        elif kind == BALL:
            self.numbers = [length() / 2]
        elif kind == TURNED:
            self.numbers = [length() for _ in range(3)]
        elif kind == BOX:
            self.size, self.turn = [length() for _ in range(3)], r.choice((ONE, turned(r), turned(r)))
            self.numbers = self.size + list(self.turn)
        elif kind == CAPSULE:
            way = [x * length() for x in unit(r)]
            self.numbers = list(at) + [a + b for a, b in zip(at, way)] + [length() / 4]
            self.way = way
        self.ours = kind in (BALL, TURNED, BOX)   # its box is made by the shape itself
        self.numbers = spoil(self.numbers)
        self.place = spoil(at)

    def near(self):
        """A place on its edge, in it, or a little off."""
        r = self.r
        grow = r.choice((1.0, 1.0, r.random(), 1.0001, 1.1, 0.0))
        if self.kind == PLANE:
            side = cross(self.normal, unit(r))
            return [a + 2 * s for a, s in zip(self.at, side)]
        if self.kind == BALL:
            return [a + grow * self.numbers[0] * x for a, x in zip(self.at, unit(r))]
        if self.kind == BOX:
            v = [r.choice((-1.0, 1.0, r.uniform(-1, 1), 0.0)) * grow * s / 2 for s in self.size]
            return [a + sum(self.turn[3 * i + k] * v[k] for k in range(3)) for i, a in enumerate(self.at)]
        if self.kind == CAPSULE:
            along = r.choice((0.0, 1.0, r.random()))
            return [a + along * w + grow * self.numbers[6] * x for a, w, x in zip(self.at, self.way, unit(r))]
        return list(self.at)

    def line(self):
        """Through it, along one of its sides, from inside it, just up to it, or of no length."""
        r, p = self.r, self.near()
        k = r.random()
        way = unit(r)
        if self.kind == BOX and k < 0.4:
            axis = r.randrange(3)
            way = [self.turn[3 * i + axis] for i in range(3)]
        elif self.kind == CAPSULE and k < 0.2:
            way = self.way
        elif self.kind == PLANE and k < 0.2:
            way = cross(self.normal, way)
        if k > 0.95:
            return p, p
        back, on = (r.choice((0.0, 0.5, 1.0, r.random(), 6.0)) for _ in range(2))
        ends = [a - back * w for a, w in zip(p, way)], [a + on * w for a, w in zip(p, way)]
        return ends if r.random() < 0.7 else ends[::-1]

    def op(self, i, box=None, flags=0x3F, mark=0):
        given_box = box or (None if self.ours else self.box)
        return 'col plain %x %x %x %x %x ' % (i, self.kind, flags, mark, given_box is not None) + words(*(given_box or WIDE), *self.place, *self.numbers)


def number(x):
    """A drawn or a special number as what can be reckoned with."""
    return x if isinstance(x, float) else 0.0


def pairs(r, n, special=0.0):
    """The shapes' own functions, each with ways of length 1 and with others, and for a box with a line that is thick."""
    ops = []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for kind in (BALL, CAPSULE, BOX):
        for _ in range(n):
            shape = Plain(r, kind, [r.uniform(-5, 5) for _ in range(3)], 3.0, special)
            shape.numbers = [number(x) for x in shape.numbers]
            lines = []
            for _ in range(8):
                a, b = shape.line()
                way = [y - x for x, y in zip(a, b)]
                length = sum(x * x for x in way) ** 0.5
                if length:
                    way = [x / length for x in way]
                lines.append(words(*spoil(list(a) + way + [length, r.choice((0.0, 0.0, 0.1, 0.5, 2.0, -0.1))])))
            ops += [shape.op(0), 'col pair 0 1 ' + ' '.join(lines), 'col pair 0 0 ' + ' '.join(lines[:3])]
    return ops


def helpers(r, n, special=0.0):
    """How far a place is from a line, and two lines from each other: crossing, side by side, in one, of no length."""
    out = {'apart': [], 'lines': []}
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    place = lambda: [r.choice((r.uniform(-4, 4), r.uniform(-4, 4), 0.0, 1.0)) for _ in range(3)]
    for _ in range(n):
        a, b, c, d = (place() for _ in range(4))
        k = r.random()
        if k < 0.2:
            t = r.choice((1.0, -1.0, 0.5, r.uniform(-2, 2)))
            d = [x + t * (q - p) + (r.random() < 0.3) * r.choice((1e-4, 1e-7)) for x, p, q in zip(c, a, b)]
        elif k < 0.3:
            b = a
        elif k < 0.4:
            d = c
        out['lines'].append(words(*spoil(a + b + c + d)))
        out['apart'].append(words(*spoil(r.choice((c, a, b, [(x + y) / 2 for x, y in zip(a, b)])) + a + b)))
    return ['col %s %x ' % (verb, i) + ' '.join(v[i::4]) for verb, v in out.items() for i in range(4)] + [
        'col round ' + words(*spoil(place() + place() + [r.uniform(-2, 2)])) for _ in range(n // 10)]


def alone(r, n, special=0.0):
    """A collider with one plain shape of each kind, asked by lines at it."""
    ops = []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for _ in range(n):
        for kind in (POINT, PLANE, BALL, TURNED, BOX, CAPSULE):
            shape = Plain(r, kind, [r.uniform(-5, 5) for _ in range(3)], 3.0, special)
            if special:
                shape.at = [number(x) for x in shape.at]
                shape.numbers, kept = [number(x) for x in shape.numbers], shape.numbers
            lines = [asked(spoil(a), spoil(b), r.choice((ALL, ALL, ALL, r.getrandbits(32))), r.choice((ALL, 0, r.getrandbits(32)))) for a, b in (shape.line() for _ in range(6))]
            if special:
                shape.numbers = kept
            ops += ['col as 0 %x 1 %x %x' % (r.choice((7, 8)), r.getrandbits(16), r.random() < 0.7), shape.op(0, flags=r.choice((0x3F, 0x224, r.getrandbits(16))), mark=r.getrandbits(32))]
            ops += ['col meet 0 %x ' % how + groups(lines) for how in (PUSH | TOLD, r.choice((TOLD, PUSH, 0)))]
    return ops


def edges():
    """A box from 0 to 2 each way and a ball and a plane at its middle, by lines that go in and out a step of a float at a time."""
    ops = []
    steps = lambda v: [v + d for d in (-2, -1, 0, 1, 2)]
    one, two, half = (kcl_file.bits(x) for x in (1.0, 2.0, 0.5))
    lines = []
    for k in range(3):
        put = lambda *v: [v[(i - k) % 3] for i in range(3)]
        for v in steps(two) + steps(CLOSE) + steps(CLOSE | 0x80000000) + [0, 0x80000000, 1, one]:
            lines += [(put(v, 1.0, -1.0), put(v, 1.0, 3.0)), (put(-1.0, 1.0, 1.0), put(v, 1.0, 1.0)), (put(v, 1.0, 1.0), put(3.0, 1.0, 1.0)), (put(1.0, 1.0, 0.0), put(v, 1.0, 1.0)),
                      (put(v, 1.0, 1.0), put(v, 1.0, 1.0)), (put(1.0, v, 1.0), put(1.0, 0.0, 1.0))]
        for v in SPECIAL:
            lines += [(put(v, 1.0, -1.0), put(1.0, 1.0, 3.0)), (put(1.0, 1.0, 1.0), put(v, 1.0, 1.0)), (put(v, v, v), put(v, v, v))]
    # so short that its length comes out as none, but not each of its parts
    tiny = [1e-20, -1e-20]
    lines += [([1.0, 1.0, 0.0], [1.0, 1.0, 1e-20])] + [([x, y, z], [0.0, 0.0, 0.0]) for x in tiny for y in tiny for z in tiny]
    asks = groups(asked(a, b) for a, b in lines)
    for numbers in ('8 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, *ONE), '6 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, 1.0), '5 3f 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0),
                    '9 3f 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 2.0, 1.0, 1.0), '8 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, 2.0, 0.0, 2.0, *ONE),
                    '8 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, -2.0, 2.0, 2.0, *ONE), '8 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, *[0.0] * 9),
                    '8 3f 0 0 ' + words(*WIDE, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, 2.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.5)):
        ops += ['col plain 0 ' + numbers, 'col meet 0 3 ' + asks]
    # its box not made, one number of it at a time, or one that does not compare
    far = groups([asked([1.0, 1.0, -9.0], [1.0, 1.0, 9.0]), asked([8.0, 8.0, 8.0], [9.0, 9.0, 9.0])])
    for k in range(3):
        for low, high in ((2.0, 1.0), (NAN, 1.0), (0.0, NAN), (1.0, 1.0), (5.0, 6.0)):
            box = [0.0] * 3 + [2.0] * 3
            box[k], box[3 + k] = low, high
            ops += ['col plain 0 8 3f 0 1 ' + words(*box, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, *ONE), 'col meet 0 3 ' + far]
    return ops


def both():
    """A collider with a shape from a file and a plain one: who is told, and what one that is refused takes back."""
    ops = FLAT + ['col place 1 0 0 0', 'col as 1 55 1 9 1']
    lines = [asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0], mask, replies) for mask in (ALL, 1, 0x80000000, 0) for replies in range(4)]
    lines += [asked([1.0, 9.0, 2.0], [1.0, 8.0, 2.0]), asked([30.0, 0.5, 2.0], [30.0, -0.5, 2.0])]
    for box in (None, [-9.0] * 3 + [9.0] * 3):
        for ball in (True, False):
            ops.append('col plain 1 6 3f 5 0 ' + words(*WIDE, 1.0, 0.0, 2.0, 0.25) if ball else 'col bare+ 1')
            ops += ['col whose 1 1f 99', 'col update 1' if box is None else 'col box 1', 'col forget 1']
            ops += ['col meet 1 %x ' % how + groups(lines) for how in (0, PUSH, TOLD, PUSH | TOLD, PUSH | TOLD | 0x100, PUSH | TOLD | GATHERED)]
            ops += ['col kept 1 ' + words(1.0, 0.0, 2.0, 1.0) + ' 0 1 0', 'col meet 1 7 ' + groups(lines), 'col forget 1']
    # the file's own box, on each side of the line's, and with numbers that do not compare
    for k in range(3):
        for d in (0.0, 1.0, -1.0):
            for v in (NAN, 40.0, -40.0):
                a, b = [1.0, d, 2.0], [1.0, -d, 2.0]
                a[k] = v
                ops.append('col meet 1 3 ' + groups([asked(a, b), asked(b, a), asked(a, a)]))
        for v in (NAN, 40.0, -40.0):
            place = [0.0] * 3
            place[k] = v
            ops += ['col place 1 ' + words(*place), 'col box 1', 'col meet 1 3 ' + groups(lines[:1])]
            ops += ['col place 1 0 0 0', 'col meet 1 3 ' + groups(lines[:1])]   # the box as it was, the faces where the line is
    return ops + ['col place 1 0 0 0', 'col box 1']


@test('collision_line_shapes', sources=startup_run.SOURCES + ME)
def collision_line_shapes(c):
    """Each plain shape by itself and through its collider: drawn, turned and flat ones; lines that start inside, just touch, run along a side, have no
    length or a number that does not compare; how far each compare goes; a collider with two shapes; and the distances they rest on."""
    r = random.Random(467)
    cases = [(NORMAL, BOOT + pairs(r, 12) + pairs(r, 8, 0.05) + helpers(r, 200) + helpers(r, 120, 0.08), None), (NORMAL, BOOT + alone(r, 12) + alone(r, 8, 0.05), None),
             (NORMAL, BOOT + edges(), None), (NORMAL, BOOT + ['col still Actor/NotThere.kcl'] + both(), None)]
    startup_run.run(c, 'collision_line_shapes', cases, waive=SHAPES_WAIVE, functions=SHAPES, start=BOOT)


@test('collision_line_shapes_drawn', sources=startup_run.SOURCES + ME)
def collision_line_shapes_drawn(c):
    """More of the same, and a line without one of its ends."""
    r = random.Random(4671)
    cases = []
    for special in (0.0, 0.0, 0.01, 0.1):
        cases.append((NORMAL, BOOT + pairs(r, 60, special) + helpers(r, 1500, special), None))
        cases.append((NORMAL, BOOT + alone(r, 60, special), None))
    line = asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0])
    ball = 'col plain 1 6 3f 5 %x ' % 0 + words(*WIDE, 1.0, 0.0, 2.0, 0.25)
    unset = 'col plain 1 6 3f 5 1 ' + words(*UNSET, 1.0, 0.0, 2.0, 0.25)
    file = FLAT
    for ops, how, at in ((file, NO_START, '68b204'), (file, NO_END, '68b204'), ([ball], NO_START, '589c04'), ([ball], NO_END, '589c18'), ([unset], NO_START, '589c7c'),
                         ([unset], NO_END, '589c94')):
        kind = ['col bare'] if ops is not file else ['col still Actor/NotThere.kcl']
        cases.append((NORMAL, BOOT + kind + ops + ['col meet 1 %x ' % how + groups([line])], 'fault@' + at))
    startup_run.run(c, 'collision_line_shapes_drawn', cases, functions=(), start=BOOT)


def stage(name):
    return ['tfile World/Byaml/%s_stage.byaml' % name, heap(0x200000), 'tstage 2', 'tsystem 0 0 0', 'col mgr']


ROOM = START + ['col on'] + stage('DungeonWater1')


def put(r, i, room, layer):
    """The collider i put in a square, or in its room's list, in front or at the back."""
    return ['col room %x %x' % (i, room), 'col %s %x %x' % (r.choice(('cell', 'cell', 'first', 'last')), i, layer)]


def crowd(r, first, n):
    """n colliders with every kind of shape, close together about 0, 0, 0; the shapes and what puts them there."""
    shapes, ops = [], []
    for i in range(first, first + n):
        kind = r.choice((PLANE, BALL, BALL, BOX, BOX, CAPSULE, TURNED, POINT))
        shape = Plain(r, kind, [r.uniform(-6, 6), r.uniform(-1, 1), r.uniform(-6, 6)], 1.9)
        shapes.append(shape)
        near = [x - 0.9 for x in shape.at] + [x + 0.9 for x in shape.at]
        ops += ['col bare', shape.op(i, None if shape.ours else r.choice((near, near, WIDE)), 0x3F, i), 'col as %x %x %x %x %x' % (i, r.randrange(4), r.random() < 0.9, i, r.random() < 0.5)]
        ops += put(r, i, r.choice((0, 0, 0, 1, 0xFFFF)), r.choice((0, 0, 1, 1, 2, 5)))
    return shapes, ops


WORLDS = (PUSH | TOLD, PUSH, TOLD, PUSH | TOLD | ENOUGH, 0, PUSH | TOLD | SAME, PUSH | TOLD | 0x100, PUSH | TOLD | 0x300)


@test('collision_line_world', sources=startup_run.SOURCES + ME)
def collision_line_world(c):
    """0x004A8030 in a room of one of the player's stages with every kind of plain shape in it, in the lists of rooms and in the squares, on the lists drawn;
    a listener that takes some, or wants no more; the squares about a line; and a list of them that is cut short meanwhile."""
    r = random.Random(4672)
    cases = []
    squares = lambda low, high, n: groups([words(*(r.uniform(low, high) for _ in range(6)))] for _ in range(n))
    ops = ['col link 0'] + ['col squares %x %x ' % (layer, count) + squares(-low, low, 12) for layer in (0, 3, 5, 6, 0xFFFFFFFF) for count, low in ((0, 5), (0, 30), (3, 12), (60, 30))]
    ops += ['col squares 0 0 ' + words(x, 0.0, z, x + a, 0.0, z + b) for x in (-26.0, 0.0, 25.9) for z in (-26.0, 0.0, 25.9) for a in (-4.0, 0.0, 4.0) for b in (-8.0, 0.0, 8.0)]
    cases.append((NORMAL, ROOM + ops, None))
    for _ in range(3):
        shapes, ops = crowd(r, 0, 14)
        ops = ['col link 0'] + ops + ['col rooms']
        for how in WORLDS:
            lines = [asked(*r.choice(shapes).line(), ALL if r.random() < 0.8 else r.getrandbits(32), r.choice((ALL, 0, r.getrandbits(32)))) for _ in range(4)]
            ops.append('col world %x %x %x ' % (how, r.choice((0x3F, 0x3F, 3, 2, 0x28, 0, 0xFFFFFFFF)), r.choice((0, 1, 9))) + groups(lines))
        cases.append((NORMAL, ROOM + ops, None))
    ball = ['col bare', 'col plain 0 6 3f 0 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.5), 'col link 0', 'col rooms', 'col room 0 0', 'col cell 0 0', 'col as 0 5 1 0 1']
    through = groups([asked([-1.0, 0.0, 0.0], [1.0, 0.0, 0.0])])
    # two in one square, the one or the other of them the asker's own
    two = ball + ['col bare', 'col plain 1 6 3f 0 0 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.4), 'col room 1 0', 'col cell 1 0', 'col as 1 6 1 0 1']
    cases.append((NORMAL, ROOM + two + ['col world %x 1 %x ' % (how, who) + through for how in (3, 0x103, 0x203) for who in (0, 5, 6)], None))
    cases.append((NORMAL, ROOM + ball + ['col world 3 1 0 ' + through, 'col world %x 1 0 ' % (PUSH | TOLD | COUNT | 0x100) + through], 'fault@4a8228'))
    # no squares are asked of a line without an end
    cases.append((NORMAL, ROOM + ball + ['col world %x 1 0 ' % NO_END + through, 'col world 103 1 0 ' + through, 'col world 103 1 0 ' + through], None))
    startup_run.run(c, 'collision_line_world', cases, waive=WORLD_WAIVE, functions=WORLD, start=ROOM)


def in_stage(c, name, archive, paths, seed, stops):
    """The player's collision files in a room of one of the player's stages, still and turned, with plain shapes among them, asked by lines through their
    faces."""
    r = random.Random(seed)
    import szs_reader
    cases, dump = [], szs_reader.open_dump(os.environ['ALBW_DUMP'])
    files = szs_reader.Sarc(szs_reader.yaz0_decompress(dump.read('Archive/' + archive)))
    for _ in range(2):
        ops, places = ['col link 0'], []
        for i, path in enumerate(paths):
            place, turn = [r.uniform(-8, 8) for _ in range(3)], turned(r) if i & 1 else ONE
            places.append((Faces(bytes(files.read(files.find('World/' + path)))), place, turn))
            ops += ['col %s %s' % ('moved' if i & 1 else 'still', path)] + ['col turn %x ' % i + words(*turn)] * (i & 1)
            ops += ['col %s %x ' % ('at' if i & 1 else 'place', i) + words(*place), 'col update %x' % i, 'col as %x %x 1 %x 1' % (i, i & 3, i)] + put(r, i, 0, r.choice((0, 1)))
        shapes, more = crowd(r, len(paths), 10)
        ops += more + ['col rooms']
        for how in WORLDS * 2:
            lines = []
            for _ in range(5):
                faces, place, turn = r.choice(places)
                a, b = faces.line(r)
                out = lambda v: [p + sum(turn[3 * i + k] * v[k] for k in range(3)) for i, p in enumerate(place)]
                lines.append(asked(out(a), out(b), ALL, r.choice((ALL, ALL, r.getrandbits(32)))))
            lines.append(asked(*r.choice(shapes).line()))
            ops.append('col world %x %x %x ' % (how, r.choice((3, 3, 2, 1, 0x3F)), r.choice((0, 9))) + groups(lines))
        cases.append((NORMAL, START + ['brec 2 ' + archive, 'col on'] + stage(name) + ops, None))
    startup_run.run(c, 'collision_line_' + archive[7:-5].lower(), cases + stops, functions=(), start=ROOM)


@test('collision_line_water', sources=startup_run.SOURCES + ME)
def collision_line_water(c):
    """In the Swamp Palace's; and where it stops."""
    through = groups([asked([-1.0, 0.0, 0.0], [1.0, 0.0, 0.0])])
    stops = [(NORMAL, ROOM + ['col gone ' + gone, 'col world 0 1 0 ' + through], 'fault@' + at) for gone, at in (('mgr', '4a80b4'), ('map', '4a9818'), ('stage', '4a981c'))]
    stops.append((NORMAL, ROOM + ['col link 0', 'col world %x 1 0 ' % NO_START + through], 'fault@581a24'))
    in_stage(c, 'DungeonWater1', 'DungeonWater1.szs', WATER, 4673, stops)


@test('collision_line_ice', sources=startup_run.SOURCES + ME)
def collision_line_ice(c):
    """In the Ice Ruins'."""
    in_stage(c, 'DungeonIce1', 'DungeonIce1.szs', ICE, 4674, [])
