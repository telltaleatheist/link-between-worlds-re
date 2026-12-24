"""Two plain shapes that touch (src/game/collision/shape_pair.cpp; docs/collision.md, "A ball against a plain shape"), against the original in
Unicorn: a ball and each other kind, either first, with drawn sizes, turns, places and places before; what comes out bit for bit."""
import itertools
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
from test_collision import ONE, words  # noqa: E402
from test_collision_shapes import BALL, BOOT, BOX, CAPSULE, CLOSE, PLANE, POINT, TURNED, Plain, number, unit  # noqa: E402
from test_collision_tree import NAN, NORMAL, SPECIAL  # noqa: E402

ME = ['tests/differential/test_collision_pairs.py', 'tests/differential/test_collision_shapes.py', 'tests/differential/test_collision_line.py',
      'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/objects/kcl_file.py']
KINDS = (POINT, PLANE, BALL, TURNED, BOX, CAPSULE)
TWO = BOOT + ['col bare']
# The functions without the words that stand between their instructions.
PAIRS = [(0x0042AD18, 0xC4), (0x0042B5DC, 0x250), (0x0042A260, 0x31C), (0x0042A590, 0x458), (0x0042B9C8, 0x15C), (0x0042C2DC, 0x420), (0x0042C708, 0xB0), (0x0042D668, 0x110)]
WAIVE = []


def sized(shape):
    """What a ball can be in, on or beside, half as big each way as the shape about its place."""
    n = [abs(number(x)) for x in shape.numbers]
    return {POINT: [0.0] * 3, PLANE: [2.0, 0.0, 2.0], BALL: [n[0]] * 3 if n else None, TURNED: [n[0] / 2, n[1] / 2, n[0] / 2] if len(n) > 1 else None}.get(shape.kind)


def beside(r, shape, half):
    """A place for a ball: near the shape's edge, just touching, in it, at its middle, straight above, below or beside it, or far."""
    at, k = [number(x) for x in shape.at], r.random()
    if k < 0.08:
        return list(at)
    if k < 0.12:
        return [x + r.uniform(-9, 9) for x in at]
    if k < 0.6 and shape.kind != TURNED:
        grow = r.choice((0.0, 0.3, 0.9, 1.0, 1.0, 1.0001, 1.2))
        return [x + grow * half * y for x, y in zip(shape.near(), unit(r))]
    ends = sized(shape) or [abs(number(x)) / 2 for x in shape.numbers[:3]]
    v = [r.choice((0.0, 1.0, -1.0, r.uniform(-1, 1), r.uniform(-1, 1))) * e for e in ends]
    axis = r.randrange(3)
    v[axis] += r.choice((-1.0, 1.0)) * half * r.choice((0.0, 0.3, 0.9, 1.0, 1.2))
    if shape.kind == BOX:
        v = [sum(shape.turn[3 * i + j] * v[j] for j in range(3)) for i in range(3)]
    return [a + x for a, x in zip(at, v)]


def drawn(r, kind, n, special=0.0, each=8):
    """n shapes of the kind and a ball against each, where each was before drawn too; the one first, then the other."""
    ops = []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for _ in range(n):
        shape = Plain(r, kind, [r.uniform(-5, 5) for _ in range(3)], 3.0, special)
        kept, shape.numbers = shape.numbers, [number(x) for x in shape.numbers]
        half = r.choice((0.5, 0.25, r.uniform(0.05, 2.0), r.uniform(0.05, 2.0), 0.0, -0.5))
        groups, back = [], []
        for _ in range(each):
            p = beside(r, shape, half)
            far = r.choice((0.0, 0.1, 1.0, 1.0, 4.0))
            was = [x + far * y for x, y in zip(p, unit(r))] if r.random() < 0.8 else [2 * a - x for a, x in zip(shape.at, p)]
            moved = [x + r.choice((0.0, 0.0, 0.3)) * y for x, y in zip(shape.at, unit(r))]
            one, other = spoil(p) + spoil(was), spoil(shape.at) + spoil(moved)
            groups.append(words(*one, *other))
            back.append(words(*other, *one))
        shape.numbers = kept
        ball = 'col plain 0 6 3f 0 0 ' + words(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, *spoil([half]))
        ops += [ball, shape.op(1), 'col touch 0 1 1 ' + ' '.join(groups), 'col touch 1 0 1 ' + ' '.join(back), 'col touch 0 1 0 ' + groups[0], 'col touch 1 0 0 ' + back[0]]
    return ops


def edges():
    """A ball of 1 against a ball, a box, a cylinder, a plane, a place and a capsule about 0, 0, 0, a step of a float at a time about where each compare turns."""
    ops = ['col plain 0 6 3f 0 0 ' + words(*[0.0] * 9, 1.0)]
    steps = lambda v: [v + d for d in (-1, 0, 1)]
    values = [b for v in (1.0, 2.0, 3.0) for b in steps(kcl_file.bits(v))] + [0, 1, 0x3F000000, kcl_file.bits(2 ** -11.5), kcl_file.bits(2 ** -11.5) + 1, CLOSE, 0x1E3CE508] + SPECIAL
    values += [v | 0x80000000 for v in values if isinstance(v, int) and v < 0x7F800000]
    places = []
    for k in range(3):
        for v in values:
            for other in (0.0, 0.5, 2.5):
                p = [other] * 3
                p[k] = v
                for was in ([0.0, 3.0, 0.0], [0.0, -3.0, 0.0], [3.0, 0.5, 0.25], [-3.0, 0.0, 0.0], p):
                    places.append(words(*p, *was, *[0.0] * 6))
    for v in SPECIAL:   # where it was before
        for k in range(3):
            for p in ([0.5, 0.0, 0.0], [-0.5, 0.25, 0.125], [0.0, 0.0, 0.0]):
                was = [-3.0, 0.0, 0.0]
                was[k] = v
                places.append(words(*p, *was, *[0.0] * 6))
    box = lambda *size: '8 3f 0 0 ' + words(*[0.0] * 9, *size, *ONE)
    round_ = lambda *size: '7 3f 0 0 ' + words(*[0.0] * 9, *size)
    for shape in ('1 3f 0 1 ' + words(*[0.0] * 9), '5 3f 0 1 ' + words(*[0.0] * 9, 0.0, 1.0, 0.0, 0.0), '6 3f 0 0 ' + words(*[0.0] * 9, 1.0), box(4.0, 4.0, 4.0), box(4.0, 0.0, 4.0), box(4.0, 2.0, -1.0),
                  round_(4.0, 4.0, 4.0), round_(4.0, 0.0, 1.0), round_(0.0, 4.0, 1.0), round_(-1.0, 4.0, 1.0), '9 3f 0 1 ' + words(*[0.0] * 9, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 1.0),
                  '9 3f 0 1 ' + words(*[0.0] * 9, *[0.0] * 6, 1.0)):
        ops.append('col plain 1 ' + shape)
        ops += ['col touch 0 1 1 ' + ' '.join(places[i::4]) for i in range(4)]
    # in a box, each side the nearest, where it was or a little off; and in a ball of less than nothing, whose edge the way out ends on
    inside = [[x * s for x, s in zip(v, sign)] for v in itertools.permutations((0.25, 0.5, 1.5)) for sign in itertools.product((1, -1), repeat=3)]
    ops += ['col plain 0 6 3f 0 0 ' + words(*[0.0] * 9, 0.25), 'col plain 1 ' + box(4.0, 4.0, 4.0)]
    ops += ['col touch 0 1 1 ' + ' '.join(words(*p, *[x + off for x in p], *[0.0] * 6) for p in inside) for off in (0.0, 0.0625)]
    ops += ['col plain 0 6 3f 0 0 ' + words(*[0.0] * 9, 4.0), 'col plain 1 6 3f 0 0 ' + words(*[0.0] * 9, -1.0), 'col touch 0 1 1 ' + words(1.0, 0.0, 0.0, -3.0, *[0.0] * 8)]
    return ops


@test('collision_pairs', sources=startup_run.SOURCES + ME)
def collision_pairs(c):
    """0x0042DD38 with a ball and each kind of plain shape: drawn, at each edge a step of a float at a time, with numbers that do not compare; pairs there is
    no function for; and where the other pairs stop."""
    r = random.Random(479)
    cases = [(NORMAL, TWO + [op for kind in KINDS for op in drawn(r, kind, 12) + drawn(r, kind, 8, 0.05)], None), (NORMAL, TWO + edges(), None)]
    here = words(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0)
    made = lambda i, kind: Plain(r, kind, [0.0, 0.0, 0.0]).op(i)
    none = []
    for one, other in ((POINT, POINT), (POINT, PLANE), (PLANE, POINT), (PLANE, PLANE), (POINT, CAPSULE), (CAPSULE, POINT)):
        none += [made(0, one), made(1, other), 'col touch 0 1 1 ' + here]
    cases.append((NORMAL, TWO + none, None))
    for one, other, at in ((TURNED, POINT, '42d784'), (TURNED, PLANE, '42b834'), (TURNED, TURNED, '42d064'), (TURNED, BOX, '42b128'), (TURNED, CAPSULE, '42c7b8'), (BOX, POINT, '42cbe4'),
                           (BOX, PLANE, '42e2e8'), (BOX, BOX, '42e170'), (BOX, CAPSULE, '42a9f0'), (CAPSULE, PLANE, '42addc'), (CAPSULE, CAPSULE, '42bb2c')):
        for a, b in {(one, other), (other, one)}:
            cases.append((NORMAL, TWO + [made(0, a), made(1, b), 'col touch 0 1 1 ' + here], 'notported@' + at))
    startup_run.run(c, 'collision_pairs', cases, waive=WAIVE, functions=PAIRS, start=TWO)


def more(name, kinds, seed):
    @test(name, sources=startup_run.SOURCES + ME)
    def run(c):
        r = random.Random(seed)
        cases = [(NORMAL, TWO + [op for kind in kinds for op in drawn(r, kind, 120, special, 12)], None) for special in (0.0, 0.0, 0.01, 0.1)]
        startup_run.run(c, name, cases, functions=(), start=TWO)
    run.__doc__ = 'More of the same, drawn.'
    return run


collision_pairs_drawn = more('collision_pairs_drawn', (POINT, PLANE, BALL, CAPSULE), 4791)
collision_pairs_boxes = more('collision_pairs_boxes', (BOX, TURNED), 4792)
