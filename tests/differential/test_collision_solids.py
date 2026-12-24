"""Two plain shapes that touch and neither is a ball (src/game/collision/shape_pair.cpp; docs/collision.md, "Two plain shapes, neither a ball"),
against the original in Unicorn, either first, with an answer and without; what comes out bit for bit. And the boxes of a point, a plane and a capsule."""
import itertools
import math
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
from test_collision import ONE, turned, words  # noqa: E402
from test_collision_shapes import BOOT, BOX, CAPSULE, PLANE, POINT, TURNED as CYLINDER, cross, unit  # noqa: E402
from test_collision_tree import NORMAL, SPECIAL  # noqa: E402

ME = ['tests/differential/test_collision_solids.py', 'tests/differential/test_collision_shapes.py', 'tests/differential/test_collision_line.py',
      'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/objects/kcl_file.py']
TWO = BOOT + ['col bare']
QUARTER = [0.0, 0.0, 1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 0.0]   # a quarter turn about y
TILTED = [1.0, 0.0, 0.0, 0.0, 0.8, -0.6, 0.0, 0.6, 0.8]


def step(v, n=1):
    """v some steps of a float up or down in size."""
    b = kcl_file.bits(float(v))
    return b if b & 0x7FFFFFFF == 0 else b + n


class Solid:
    """A shape about `at`; a capsule's own numbers are its two ends and its radius."""

    def __init__(self, kind, at, numbers, before=None):
        self.kind, self.at, self.numbers, self.before = kind, list(at), list(numbers), list(before if before is not None else at)

    def moved(self, by):
        n = list(self.numbers)
        if self.kind == CAPSULE:
            n = [a + b for a, b in zip(n, list(by) * 2)] + n[6:]
        elif self.kind == PLANE:
            n[3] += sum(a * b for a, b in zip(n, by))
        return Solid(self.kind, [a + b for a, b in zip(self.at, by)], n, [a + b for a, b in zip(self.before, by)])

    def came(self, way):
        return Solid(self.kind, self.at, self.numbers, [a - b for a, b in zip(self.at, way)])

    def op(self, i):
        return 'col plain %x %x 3f 0 0 ' % (i, self.kind) + words(*[0.0] * 6, *self.at, *self.numbers)

    def place(self):
        return words(*self.at, *self.before)

    def spoiled(self):
        """One for each of its numbers, places and places before, for each number that is none or without end, or loses itself."""
        for which in ('at', 'before', 'numbers'):
            for k in range(len(getattr(self, which))):
                for v in SPECIAL:
                    s = Solid(self.kind, self.at, self.numbers, self.before)
                    getattr(s, which)[k] = v
                    yield s


def asked(one, other, sides=(0, 1), bare=True):
    """The two made and asked, either first."""
    ops = [one.op(0), other.op(1)]
    for i in sides:
        first, second = (one, other) if i == 0 else (other, one)
        ops += ['col touch %x %x %x %s %s' % (i, 1 - i, a, first.place(), second.place()) for a in ((1, 0) if bare else (1,))]
    return ops


def drawn_one(r, kind):
    """A drawn shape about 0 and a place on, in or a little off it."""
    length = lambda: r.choice((r.uniform(0.2, 3.0), r.uniform(0.2, 3.0), 1.0, 2.0, 0.0 if r.random() < 0.2 else 1.5, -1.0 if r.random() < 0.05 else 0.5))
    grow = r.choice((1.0, 1.0, 1.0, 0.999, 1.001, r.random(), 0.0))
    part = lambda: grow * r.choice((-1.0, 1.0, r.uniform(-1, 1), 0.0))
    if kind == POINT:
        return Solid(kind, [0.0] * 3, []), [0.0] * 3
    if kind == PLANE:
        n = r.choice((unit(r), unit(r), [0.0, 1.0, 0.0], [0.0, -1.0, 0.0], [1.0, 0.0, 0.0], [0.6, 0.0, 0.8]))
        side = cross(n, unit(r))
        return Solid(kind, [0.0] * 3, n + [0.0]), [2 * x for x in side]
    if kind == CYLINDER:
        size, angle = [length() for _ in range(3)], r.uniform(-math.pi, math.pi)
        out = r.choice((1.0, r.random())) * grow * size[0] / 2
        return Solid(kind, [0.0] * 3, size), [out * math.cos(angle), part() * size[1] / 2, out * math.sin(angle)]
    if kind == BOX:
        size, turn = [length() for _ in range(3)], r.choice((ONE, turned(r), turned(r), QUARTER))
        v = [part() * s / 2 for s in size]
        return Solid(kind, [0.0] * 3, size + list(turn)), [sum(turn[3 * i + k] * v[k] for k in range(3)) for i in range(3)]
    way = r.choice((unit(r), unit(r), [0.0, 1.0, 0.0], [1.0, 0.0, 0.0]))
    long, radius = length(), abs(length()) / 2
    start = [r.uniform(-1, 1) for _ in range(3)] if r.random() < 0.3 else [-long * x / 2 for x in way]
    along = r.choice((0.0, 1.0, r.random()))
    ends = start + [a + long * w for a, w in zip(start, way)]
    return Solid(kind, [0.0] * 3, ends + [radius]), [a + along * long * w + grow * radius * x for a, w, x in zip(start, way, unit(r))]


def drawn(r, one, other, n, special=0.0):
    """Pairs of the kinds: each about a place where both have their edge, or are inside one another, or one in the other's middle; then moved apart."""
    ops = []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for _ in range(n):
        (a, on_a), (b, on_b) = drawn_one(r, one), drawn_one(r, other)
        at = [r.uniform(-5, 5) for _ in range(3)] if r.random() < 0.7 else [0.0] * 3
        a = a.moved(at)
        apart = [0.0] * 3 if r.random() < 0.15 else [x - y for x, y in zip(on_a, on_b)]
        b = b.moved([x + y + r.choice((0.0, 0.0, 0.01, 0.1, 0.5)) * z for x, y, z in zip(at, apart, unit(r))])
        for s in (a, b):
            far = r.choice((0.0, 0.1, 1.0, 1.0, 4.0))
            way = r.choice((unit(r), unit(r), [0.0, 1.0, 0.0], [0.0, -1.0, 0.0]))
            s.before = [x - far * y for x, y in zip(s.at, way)]
        if special:
            for s in (a, b):
                s.at, s.before, s.numbers = spoil(s.at), spoil(s.before), spoil(s.numbers)
        ops += asked(a, b, bare=r.random() < 0.3)
    return ops


def spots(values, others=(0.0,)):
    """Places with one number of `values`, a step of a float to each side, and the other two of `others`."""
    for v in sorted({s * v for v in values for s in (1.0, -1.0)}):
        for k in range(3):
            for two in itertools.product(others, repeat=2):
                for n in (-1, 0, 1):
                    p = list(two)
                    p.insert(k, step(v, n))
                    yield p


def at_spots(one, other, places, was=()):
    """`other` put at each place, with `one` about 0; for those whose own place is where they are."""
    ops = [one.op(0), other.op(1)]
    here = words(*one.at, *one.before)
    for before in was or (None,):
        there = [words(*p, *(before or p)) for p in places]
        ops += ['col touch 0 1 1 ' + ' '.join(here + ' ' + t for t in there[i::4]) for i in range(4)]
        ops += ['col touch 1 0 1 ' + ' '.join(t + ' ' + here for t in there[i::4]) for i in range(4)]
    return ops


def spoiled(one, other):
    ops = []
    for s in one.spoiled():
        ops += asked(s, other, bare=False)
    for s in other.spoiled():
        ops += asked(one, s, bare=False)
    return ops


def cylinder(w=2.0, h=2.0, at=(0.0, 0.0, 0.0)):
    return Solid(CYLINDER, at, [w, h, 0.0])


def box(x=2.0, y=2.0, z=2.0, turn=ONE, at=(0.0, 0.0, 0.0)):
    return Solid(BOX, at, [x, y, z] + list(turn))


def plane(n=(0.0, 1.0, 0.0), distance=0.0):
    return Solid(PLANE, [0.0] * 3, list(n) + [distance])


def capsule(a, b, radius=0.5, at=(0.0, 0.0, 0.0)):
    return Solid(CAPSULE, at, list(a) + list(b) + [radius])


POINT_0 = Solid(POINT, [0.0] * 3, [])
LEANS = [n for n in itertools.product((1.0, 0.0, -1.0), repeat=3) if any(n)] + [[2.0 ** -23, 1.0, step(2.0 ** -23)], [step(-2.0 ** -23), -2.0 ** -23, 1.0], [1e-30, 1.0, 0.0]]


def planes_at(solid, reach):
    """Planes that lean every way, at about where the solid begins and through its middle."""
    ops = []
    for n in LEANS:
        for far in (0.0, reach, -reach, sum(abs(x) for x in n if isinstance(x, float)) * reach):
            for k in (-1, 0, 1):
                ops += asked(solid, plane(n, step(far, k)), bare=k == 0)
    return ops


# What each kind's functions span, without the words that stand between their instructions.
UPRIGHT = [(0x0042D784, 0x16C), (0x0042B834, 0x188), (0x0042D064, 0x1A8), (0x0042B128, 0x36C), (0x0042B49C, 0x130)]
BOXES = [(0x0042CBE4, 0x314), (0x0042E2E8, 0x1D4), (0x0042E170, 0x168)]
CAPSULES = [(0x0042ADDC, 0x1E4), (0x0042C7B8, 0x420), (0x0042A9F0, 0x31C), (0x0042BB2C, 0x228)]
OWN = [(0x00432374, 0x24), (0x0043244C, 0x4C), (0x00433020, 0x178), (0x004323A0, 0x98), (0x00433018, 8)]


def upright():
    """Cylinders at a step of a float about each compare."""
    here = [1.0, 0.5, 0.0]
    ops = at_spots(cylinder(), POINT_0, list(spots((0.0, 0.5, 1.0, 2.0 ** -23, 3.0), (0.0, 0.5, -0.75))))
    ops += at_spots(cylinder(), cylinder(), list(spots((0.0, 0.5, 1.0, 2.0, 1e-30), (0.0, 0.5, -1.0))))
    ops += at_spots(cylinder(), cylinder(1.0, 0.5), list(spots((0.75, 1.25, 1.5, 0.25), (0.0, 0.5))))
    was = ([0.0, 3.0, 0.0], [0.0, -3.0, 0.0], [3.0, 0.25, 0.0], here)
    for b in (box(), box(4.0, 1.0, 2.0), box(2.0, 2.0, 4.0, QUARTER), box(3.0, 2.0, 3.0, TILTED), box(0.0, 2.0, 2.0), box(2.0, 2.0, 0.0), box(0.0, 0.0, 0.0)):
        ops += at_spots(b, cylinder(), list(spots((0.0, 0.5, 1.0, 2.0, 1.5), (0.0, 0.5, -1.0))), was)
    ops += planes_at(cylinder(2.0, 3.0), 1.5) + planes_at(cylinder(0.0, 0.0), 1.0)
    lone = cylinder().moved([0.5, 0.25, 0.25]).came([0.0, 1.0, 0.0])
    aside = cylinder().moved([1.5, 1.5, 0.25])
    for other in (POINT_0, plane((0.6, 0.0, 0.8)), cylinder(1.0, 4.0), box(3.0, 2.0, 4.0)):
        ops += spoiled(lone, other)
    return ops + spoiled(aside, box(turn=TILTED))


def boxes():
    """Boxes: a place just as near two or three sides, a step of a float to each side; planes along a side; a box in a box."""
    ops = []
    for b in (box(), box(2.0, 2.0, 2.0, QUARTER), box(4.0, 2.0, 2.0), box(2.0, 4.0, 2.0), box(2.0, 2.0, 4.0), box(0.0, 0.0, 0.0), box(1.0, 2.0, 3.0, TILTED)):
        ops += at_spots(b, POINT_0, list(spots((0.0, 0.25, 0.5, 1.0, 1.5, 0.75, 2.0), (0.0, 0.5, -0.5, 0.25))))
    ops += planes_at(box(), 1.0) + planes_at(box(1.0, 2.0, 3.0, TILTED), 1.0) + planes_at(box(0.0, 0.0, 0.0), 1.0)
    for one, other in ((box(), box()), (box(4.0, 0.5, 0.5), box()), (box(1.0, 2.0, 3.0, TILTED), box(4.0, 4.0, 4.0)), (box(0.0, 0.0, 0.0), box())):
        ops += at_spots(one, other, list(spots((0.0, 0.5, 1.0, 1.5, 2.0), (0.0, 0.75))), ([0.0, 3.0, 0.0], [2.0, 0.0, 0.0]))
    lone = box(2.0, 3.0, 2.5, TILTED).moved([0.5, 0.25, 0.25]).came([0.0, 1.0, 0.0])
    for other in (POINT_0, plane((0.6, 0.0, 0.8)), box(3.0, 2.0, 4.0)):
        ops += spoiled(lone, other)
    return ops


def capsules():
    """Capsules: of no length, at each other's middle, upright on and under a cylinder, over its rim, with one end or both in a box."""
    ways = ([0.0, 1.0, 0.0], [0.0, -1.0, 0.0], [1.0, 0.0, 0.0], [0.6, 0.8, 0.0], [0.0, 0.0, 0.0], [0.0, 0.0, 3.0], [0.25, 0.0, 0.125])
    steps = lambda v: [step(v, n) for n in (-1, 0, 1)]
    ops = []
    for way in ways:
        for start in ([0.0, 0.0, 0.0], [0.0, 1.5, 0.0], [0.0, -1.5, 0.0], [0.5, 0.25, 0.0], [1.5, 0.0, 0.0], [0.0, 0.75, 0.75], [0.0, -2.5, 0.0], [1.0, 1.25, 0.0], [-1.0, 1.25, 0.0], [1.0, -1.25, 0.0]):
            c = capsule(start, [a + b for a, b in zip(start, way)])
            for other in (capsule([0.0, 0.0, 0.0], [0.0, 1.0, 0.0]), capsule([0.0, 0.0, 0.0], [2.0, 0.0, 0.0], 0.25), capsule([0.0] * 3, [0.0] * 3), cylinder(), cylinder(4.0, 0.5), cylinder(1.0, 4.0),
                          cylinder(3.0, 2.0), plane(), plane((0.0, -1.0, 0.0)), plane((1.0, 0.0, 0.0)), box(), box(4.0, 3.0, 5.0), box(1.0, 2.0, 1.0, TILTED)):
                ops += asked(c, other)
    # each number of an end a step at a time about where it touches
    for x in steps(1.5) + steps(2.0) + steps(-1.5) + steps(1.0):
        for k in range(3):
            end = [0.25, 0.125, 0.0]
            end[k] = x
            for other in (capsule([0.0] * 3, [0.0, 0.0, 0.5], 1.0), cylinder(), box(), plane([1.0 if i == k else 0.0 for i in range(3)])):
                ops += asked(capsule(end, [y if isinstance(y, float) else 3 * math.copysign(1.0, 1.0 if x < 0x80000000 else -1.0) for y in end]), other, bare=False)
                ops += asked(capsule(end, end), other, bare=False)
    # a low cylinder and one that lies across it, over its edge at both sides and at one, a step at a time in height; upright ones above and below its ends
    for y in [0.25, 0.5, 0.6, 0.75, 1.0, 1.2] + steps(0.5) + steps(1.0):
        for sign in (1.0, -1.0):
            z = sign * y if isinstance(y, float) else y | (0 if sign > 0 else 0x80000000)
            for a, b in ((-3.0, 3.0), (0.0, 3.0), (-3.0, 0.5), (1.0, 3.0), (-0.5, 0.5)):
                for radius in (0.25, 0.5):
                    ops += asked(capsule([a, z, 0.0], [b, z, 0.0], radius), cylinder(4.0, 1.0)) + asked(capsule([a, z, 0.125], [b, z, 1.0], radius), cylinder(4.0, 1.0), bare=False)
            for x in (0.0, 1.0, 1.5):
                for far in (0.0, 1.0, -1.0, 0.25):
                    ops += asked(capsule([x, z, 0.0], [x, far, 0.0], 0.25), cylinder(4.0, 1.0)) + asked(capsule([x, sign * 1.5, 0.0], [x, z, 0.0], 1.25), cylinder(4.0, 1.0))
    # Within the round ends and not in the shorter one, the edge is reached on both sides only by a cylinder of less than nothing, or by the rounding
    for y in [1.1, 1.2, 1.4] + steps(1.25):
        for z in (0.0, 0.25):
            for w in (-1.0, -0.5):
                ops += asked(capsule([-3.0, y, z], [3.0, y, z], 1.0), cylinder(w, -2.0)) + asked(capsule([-3.0, step(y, 0) | 0x80000000, z], [3.0, step(y, 0) | 0x80000000, z], 1.0), cylinder(w, -2.0))
    for x, z in ((3.0, 3.0), (3.0, -1.0), (0.0, 5.0)):
        for y in (4.5, -4.5, 4.99, 5.01):
            ops += asked(capsule([-x, y, -z], [x, y, z], 1.0), cylinder(-6.0, -8.0)) + asked(capsule([-x, y, -z], [0.0, y, 0.0], 1.0), cylinder(-6.0, -8.0))
    # both ends in a box, still, moved on every way, out from where it was, or by the box's own way; and with its place outside
    small = capsule([-0.25, 0.0, 0.0], [0.25, 0.125, 0.0], 0.125)
    for at in ([0.0, 0.0, 0.0], [0.25, 0.5, 0.125], [0.0, -0.5, 0.0]):
        for way in ([0.0, 0.0, 0.0], [0.0, 3.0, 0.0], [2.0, -1.0, 0.5], [0.0, 2.0 ** -23, 0.0], [0.0, 0.0, step(2.0 ** -23)], [0.125, 0.0, 0.0], [1e-30, 0.0, 0.0]):
            for b in (box(), box(3.0, 2.0, 2.0, TILTED)):
                c = small.moved(at)
                if isinstance(way[2], float):
                    ops += asked(c.came(way), b) + asked(c, b.came([-x for x in way])) + asked(c.came(way), b.came(way))
                else:
                    c.at, c.before = [0.0] * 3, way
                    ops += asked(c, b)
    outside = Solid(CAPSULE, [5.0, 0.0, 0.0], small.numbers)
    ops += asked(outside, box()) + asked(Solid(CAPSULE, [5.0, 0.0, 0.0], small.numbers, [4.0, 0.0, 0.0]), box())
    lone = capsule([0.0, 0.0, 0.0], [0.5, 0.75, 0.25], at=[0.25, 0.25, 0.125]).came([0.0, 1.0, 0.0])
    lying = capsule([-2.0, 1.25, 0.0], [2.0, 1.25, 0.25], 1.0)
    for other in (plane((0.6, 0.0, 0.8)), cylinder(1.0, 4.0), box(3.0, 2.0, 4.0), capsule([0.25, 0.0, 0.0], [1.0, 0.0, 1.0])):
        ops += spoiled(lone, other)
    return ops + spoiled(lying, cylinder(2.0, 0.5)) + spoiled(lying, box()) + spoiled(small, box())


def split(ops, n=2500):
    """Cases of no more than so many ops, each beginning with a pair that is made anew."""
    out, now = [], []
    for op in ops:
        if len(now) >= n and op.startswith('col plain 0 '):
            out.append(now)
            now = []
        now.append(op)
    return out + [now]


def solids(name, pairs, edges, functions, seed, n, waive=()):
    @test(name, sources=startup_run.SOURCES + ME)
    def run(c):
        r = random.Random(seed)
        ops = edges()
        for one, other in pairs:
            ops += drawn(r, one, other, n) + drawn(r, one, other, n // 3, 0.05)
        startup_run.run(c, name, [(NORMAL, TWO + part, None) for part in split(ops)], waive=waive, functions=functions, start=TWO)
    run.__doc__ = '0x0042DD38 with %s: %s Then drawn ones.' % (name.rsplit('_', 1)[1], edges.__doc__)
    return run


collision_solids_upright = solids('collision_solids_upright', ((CYLINDER, POINT), (CYLINDER, PLANE), (CYLINDER, CYLINDER), (CYLINDER, BOX)), upright, UPRIGHT, 4891, 400)
collision_solids_boxes = solids('collision_solids_boxes', ((BOX, POINT), (BOX, PLANE), (BOX, BOX)), boxes, BOXES, 4892, 500)
collision_solids_capsules = solids('collision_solids_capsules', ((CAPSULE, PLANE), (CAPSULE, CYLINDER), (CAPSULE, BOX), (CAPSULE, CAPSULE)), capsules, CAPSULES, 4893, 500)


@test('collision_solids_own', sources=startup_run.SOURCES + ME)
def collision_solids_own(c):
    """The boxes a point, a plane and a capsule make of themselves, 0x0043244C, 0x00432374 and 0x00433020; a plane of four numbers, 0x004323A0; and the listener
    to whom everything counts, 0x00433018."""
    r = random.Random(4894)
    value = lambda: r.choice(SPECIAL) if r.random() < 0.2 else r.uniform(-9, 9)
    ops = ['col counts'] + [Solid(CAPSULE, [0.0] * 3, list(ends) + [0.5]).op(0) for v in (0x7F800000, 0xFF800000) for ends in ([v] * 6, [v] * 3 + [1.0] * 3, [1.0] * 3 + [v] * 3)]
    for i in range(200):
        kind = (POINT, PLANE, CAPSULE)[i % 3]
        ops.append(Solid(kind, [value() for _ in range(3)], [value() for _ in range({POINT: 0, PLANE: 4, CAPSULE: 7}[kind])]).op(0))
        ops.append('col flat ' + words(*(value() for _ in range(4))))
    startup_run.run(c, 'collision_solids_own', [(NORMAL, TWO + ops, None)], functions=OWN, start=TWO)
