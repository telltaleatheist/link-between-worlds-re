"""A ball against the faces of a collision file (src/game/collision/ball.cpp; docs/collision.md, "A ball against a file"), against the original
in Unicorn: through every collision file the player has and made-up ones, standing still, moved, turned and stretched; at rest and on its way;
over a face, beside it against an edge or a corner, exactly as far as it reaches, and with numbers that do not compare; what a listener is
told, and how far the ball is pushed out."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import kcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision import ONE, turned, words  # noqa: E402
from test_collision_line import BOOT, FAR, TURN, Faces, bits, given, moved, spoiled  # noqa: E402
from test_collision_tree import ALL, DIRECTIONS, HEIGHT, NAN, NORMAL, PARTS, SPECIAL, Made, dot, flat, in_files, third  # noqa: E402

ME = ['tests/differential/test_collision_ball.py', 'tests/differential/test_collision_line.py', 'tests/differential/test_collision_tree.py',
      'tests/differential/test_collision.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
# The functions without the words that stand between their instructions.
FUNCTIONS = [(0x0042E4CC, 0x30C), (0x00433D60, 0x3C0), (0x00434140, 0xE8), (0x00681D10, 0x360), (0x00682080, 0x450), (0x0068156C, 0x36C), (0x006818E8, 0x424)]
# What the functions' own code rules out: the transform's address is an object's own and 0x4A4, which isn't null (0x00434034 on); one of the
# three bits is always set (0x00681870, 0x00682008); the two places come from one that saw that the push is wanted (0x00681C88, 0x00682454);
# and with no listener nothing of ours or theirs runs that could put a turned shape straight before its push is turned (0x00681CD8, 0x006824A4).
WAIVE = [(0x00434034, 'held'), (0x00434038, 'held'), (0x0043403C, 'held'), (0x00681870, 'held'), (0x00682008, 'held'), (0x00681C88, 'held'), (0x00682454, 'held'),
         (0x00681CD8, 'held'), (0x006824A4, 'failed'), (0x006824A8, 'failed')]
PUSH, TOLD, GATHERED, STEEP, KEEP, FLAGS = 1, 2, 4, 8, 0x10, 0x20
HOWS = (PUSH, PUSH | STEEP, PUSH | TOLD, PUSH | TOLD | STEEP, TOLD | STEEP, 0, STEEP, PUSH | TOLD | KEEP, PUSH | STEEP | KEEP)


def push(i, how, groups):
    return 'col push %x %x ' % (i, how) + ' '.join(w for g in groups for w in g)


def asked(start, end, radius, length=None, offset=(0.0, 0.0, 0.0), mask=ALL, replies=ALL):
    """A ball's group of numbers; how far it goes is the way's own length unless it is given."""
    if length is None:
        length = math.dist(start, end) if all(isinstance(v, float) for v in [*start, *end]) else 1.0
    return ['%x' % mask, '%x' % replies] + bits(start) + bits(end) + bits([length, radius, *offset])


def across(a, b):
    return [a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3] for i in range(3)]


class Balls(Faces):
    """Balls at the faces of a file."""

    def ball(self, r):
        """Where one is that touches a face or nearly does, where it came from, and its radius."""
        height, corner, *ways, _ = struct.unpack_from('<f6H', self.data, self.places[2] + 16 * r.randint(1, self.count))
        normal, first, second, last = (self.triple(1, w) for w in ways)
        at = self.triple(0, corner)
        radius = r.choice((0.1, 0.4, 0.4, 0.4, 1.0, 1.0, 2.5)) * (1.0 if r.random() < 0.8 or self.radius > 100 else self.radius)
        sides = []   # from the corner to the other two
        for side in (first, second):
            edge = across(side, normal)
            along = dot(edge, last)
            sides.append([x * height / along for x in edge] if abs(along) > 1e-6 else [0.0] * 3)
        k = r.random()
        if k < 0.4:      # over it
            u = sorted((r.random(), r.random()))
            a, b = u[0], u[1] - u[0]
        elif k < 0.7:    # over an edge
            u = r.random()
            a, b = r.choice(((u, 0.0), (0.0, u), (u, 1 - u)))
        elif k < 0.9:    # over a corner
            a, b = r.choice(((0.0, 0.0), (1.0, 0.0), (0.0, 1.0)))
        else:
            a, b = r.uniform(-0.3, 1.3), r.uniform(-0.3, 1.3)
        place = [c + a * s + b * t for c, s, t in zip(at, *sides)]
        if k >= 0.4:     # and out to the side
            out = [r.uniform(-1, 1) * radius for _ in range(3)]
            up = dot(out, normal)
            place = [p + o - up * n for p, o, n in zip(place, out, normal)]
        up = radius * r.choice((r.random(), r.random(), r.random(), 1.0, 0.0, 1.05, -0.2, -1.0))
        end = [p + up * n for p, n in zip(place, normal)]
        k = r.random()
        if k < 0.25:
            return end, end, radius
        slant = r.choice((0.0, 0.3, 2.0))
        way = [radius * r.choice((0.2, 1.0, 3.0)) * (n * r.choice((1.0, 1.0, -0.2)) + r.uniform(-slant, slant)) for n in normal]
        return [e + w for e, w in zip(end, way)], end, radius


def balls(r, data, n, hows=HOWS, special=0.0):
    """n balls in each way at the faces of a file that stands still, then at it moved, turned and stretched."""
    faces, ops = Balls(data), []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    for i in (0, 1):
        for how in hows:
            place = [r.uniform(-40, 40) for _ in range(3)] if r.random() < 0.7 else [0.0] * 3
            turn = turned(r) if i and r.random() < 0.7 else ONE
            stretch = [1.0] * 3 if not i or r.random() < 0.4 else r.choice(([r.uniform(0.3, 3) for _ in range(3)], [2.0] * 3, [1.0, r.choice((0.5, -1.0)), 1.0]))
            if i:
                ops += ['col turn 1 ' + words(*turn), 'col stretch 1 ' + words(*stretch)]
            was = [p + r.uniform(-0.2, 0.2) for p in place] if r.random() < 0.3 else place
            groups = []
            for start, end, radius in (faces.ball(r) for _ in range(n)):
                offset = [0.0, radius, 0.0] if r.random() < 0.5 else [0.0] * 3
                start, end = ([v - o for v, o in zip(moved(place, turn, stretch, p), offset)] for p in (start, end))
                length = r.choice((None, None, None, 0.0, r.random()))
                length = math.dist(start, end) if length is None else length
                numbers = spoil([*start, *end, length, radius, *offset])
                groups.append(asked(numbers[:3], numbers[3:6], numbers[7], numbers[6], numbers[8:], r.choice((ALL, ALL, ALL, 1, 0x22, r.getrandbits(32))),
                                    r.choice((ALL, ALL, 0, r.getrandbits(32)))))
            ops += ['col %s %x ' % ('at' if i else 'place', i) + words(*place), 'col was %x ' % i + words(*was),
                    'col whose %x %x %x' % (i, r.choice((0x1F, 0x1F, 0x3F, 0x25, 3)), r.getrandbits(32)), 'col part %x %x' % (i, r.getrandbits(16)), push(i, how, groups)]
    return ops


def made(r, files, n, special=0.0):
    ops = []
    for k in range(files):
        m = Made(r, r.randint(3, 25), special, r.randint(2, 5), r.choice(((1, 0, 1), (0, 0, 0), (1, 1, 1))), r.randint(0, 2), 10)
        ops += given(m.data) + ['col fissures %x' % (k & 1)]
        try:
            ops += balls(r, m.data, n, special=special)
        except (ValueError, OverflowError, ZeroDivisionError):   # a ball at a face with a number that isn't one
            continue
    return ops + ['col fissures 0']


UP = 1.0 if DIRECTIONS[0][1] > 0 else -1.0


def near(v):
    """A float and those just beside it."""
    b = kcl_file.bits(v)
    return [b + d for d in range(-3, 4)] if v else [0, 0x80000000, 1, 0x80000001, 0x00800000, 0x80800000]


def edges():
    """How far each compare goes, a step of a float at a time, on the one face of flat() (its corner at 0, x and z from 0 to 8)."""
    up = lambda b: b if UP > 0 else b ^ 0x80000000
    out = []
    over = lambda y, x=2.0, z=2.0, radius=1.0, way=(0.0, 1.0, 0.0), length=1.0: out.append(
        asked([v + w * (UP if k == 1 else 1.0) if isinstance(v, float) else v for k, (v, w) in enumerate(zip((x, y, z), way))], [x, y, z], radius, length))
    for v in (0.0, 1.0, 0.5, -1.0, -2.0):   # over it: touching, in its plane, behind; and how deep is too deep
        for b in near(v):
            over(up(b))
            out.append(asked([2.0, up(b), 2.0], [2.0, up(kcl_file.bits(0.5)), 2.0], 1.0))
            out.append(asked([2.0, 2.0 * UP, 2.0], [2.0, up(b), 2.0], 1.0, 0.0))
            for length in (0.0, -1.0, -1.5, -2.0):
                over(up(b), length=length)
    for b in near(-1.0) + near(-1.5) + near(-1.75):
        out.append(asked([2.0, 0.75 * UP, 2.0], [2.0, 0.25 * UP, 2.0], 1.0, b))
    for side in range(2):   # out to a side: as far as it reaches, as far as it is high
        for y in (0.0, 0.25, 0.5, 0.75, 1.0, 0.6, 0.8):
            for v in (0.0, y, math.sqrt(1 - y * y), 1.0):
                for b in near(-v):
                    place = [2.0, up(kcl_file.bits(y)), 2.0]
                    place[2 * side] = b
                    out += [asked(place, place, 1.0), asked([2.0, 2.0 * UP, 2.0], place, 1.0)]
    for y in (0.25, 0.5, 0.75):   # past the corner between those sides, and past the other two
        for a in (0.1, 0.3, 0.5, 0.7):
            for b in (a, 0.2, math.sqrt(max(0.0, 1 - y * y - a * a)), math.sqrt(max(0.0, 2 * y * y - a * a))):
                for t in near(b)[1:6] if b else [0]:
                    out.append(asked([-a, 2.0 * UP, -b], [-a, y * UP, t ^ 0x80000000], 1.0))
                    out.append(asked([8.0 + a, 2.0 * UP, -b], [8.0 + a, y * UP, t ^ 0x80000000], 1.0))
                    out.append(asked([-b, 2.0 * UP, 8.0 + a], [t ^ 0x80000000, y * UP, 8.0 + a], 1.0))
    for k in range(-8, 9):   # past the third side, where its three compares are
        for y in (0.0, 0.5, 0.6, 0.8):
            for past in (0.0, y, math.sqrt(1 - y * y), 1.0):
                x = 4.0 + past * math.sqrt(0.5) + k * 2.4e-7
                out += [asked([x, y * UP, x], [x, y * UP, x], 1.0), asked([x - 1.0, 2.0 * UP, x], [x, y * UP, x], 1.0)]
    for b in near(-0.75):   # under it, and just as far out as it reaches there: 1.25 * 1.25 - 0.75 * 0.75 = 1
        out += [asked([b, UP, 2.0], [b, -UP, 2.0], 1.25), asked([2.0, UP, b], [2.0, -UP, b], 1.25)]
    for b in near(-0.5):   # just as far past a side as it is large, having come through the face within
        for y in (-0.25, -0.5, 0.25):
            out += [asked([2.0, UP, 2.0], [b, y * UP, 2.0], 0.5), asked([2.0, UP, 2.0], [2.0, y * UP, b], 0.5)]
    # beyond a side at its end, having come through the plane within, at the side or beyond it; beyond two at once
    for y in (0.5, 0.0, -0.25, -0.5):
        for way in ((3.0, 1.0, 0.0), (2.0, 1.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 3.0), (0.0, 1.0, 1.0), (3.0, 1.0, 3.0), (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (-3.0, 1.0, -3.0), (-1.0, 0.0, -1.0)):
            for end in ((-1.5, 2.0), (2.0, -1.5), (-1.5, -1.5), (6.0, 6.0), (4.8, 4.8), (9.5, 2.0), (-1.25, 9.0)):
                for radius in (1.0, 0.5):
                    out.append(asked([end[0] + way[0], (y + way[1]) * UP, end[1] + way[2]], [end[0], y * UP, end[1]], radius, 8.0))
    for v in SPECIAL:   # each number by itself, over the face, beside it and beyond
        for base in ([2.0, 1.5 * UP, 2.0, 2.0, 0.5 * UP, 2.0], [-0.3, 1.5 * UP, 2.0, -0.3, 0.5 * UP, 2.0], [0.0, 1.5 * UP, 2.0, -1.5, -0.2 * UP, 2.0], [2.0, 1.5 * UP, 0.0, 2.0, -0.2 * UP, -1.5],
                     [-0.3, 1.5 * UP, -0.3, -0.3, 0.6 * UP, -0.3], [5.0, 1.5 * UP, 5.0, 5.2, -0.2 * UP, 5.2]):
            for k in range(11):
                q = base + [1.0, 1.0, 0.0, 0.0, 0.0]
                q[k] = v
                out.append(asked(q[:3], q[3:6], q[7], q[6], q[8:]))
    return out


def alike():
    """Faces two of whose sides lie along each other, or nearly, and ones whose sides lean every way: the lengths of the original's are 1."""
    corners, normals, rows = [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0)], list(DIRECTIONS), [(HEIGHT, 0, 0, 1, 2, 3, 0)]
    for turn in (0.0, 1e-4, 2.4e-4, 3e-4, 3.5e-4, 4e-4, 1e-3, 0.5, 1.5, 3.0, math.pi):
        normals.append((math.cos(turn), 0.0, math.sin(turn)))
        for three in ((4, len(normals) - 1, 3), (len(normals) - 1, 4, 3), (3, 4, len(normals) - 1)):
            rows.append((0.0, 0, 0, *three, 0))
            rows.append((0.0, 1, 0, *three, 0))
    return kcl_file.build(corners, normals, rows, cells=kcl_file.cells([0], [list(range(1, len(rows) + 1))]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))


@test('collision_ball', sources=startup_run.SOURCES + ME)
def collision_ball(c):
    """Drawn balls at made-up files; on one face, how far each compare goes; faces of numbers that do not compare, and with sides along each
    other; the faces gathered; a listener that takes some, or puts the shape straight meanwhile; every way a shape's matrices are made."""
    r = random.Random(477)
    cases = [(NORMAL, BOOT + made(r, 6, 6), None), (NORMAL, BOOT + made(r, 5, 5, 0.06), None)]
    straight = edges()
    cases.append((NORMAL, BOOT + given(flat()) + [push(i, how, straight) for i in (0, 1) for how in ((PUSH, PUSH | STEEP | TOLD) if i == 0 else (PUSH | STEEP,))], None))
    several = [asked(a, b, radius) for radius in (1.0, 0.4) for a, b in (([2.0, 1.5 * UP, 2.0], [2.0, 0.3 * UP, 2.0]), ([-0.2, 1.5 * UP, 2.0], [-0.2, 0.3 * UP, 2.0]),
                                                                        ([2.0, 1.5 * UP, 2.0], [-1.5, -0.3 * UP, 2.0]), ([-0.2, 1.5 * UP, -0.2], [-0.2, 0.3 * UP, -0.2]), ([-0.8, 1.5 * UP, -0.8], [-0.8, 0.3 * UP, -0.8]))]
    cases.append((NORMAL, BOOT + given(spoiled()) + [push(i, how, several) for how in (PUSH, PUSH | STEEP, TOLD) for i in (0, 1)], None))
    ops = given(alike())
    for how in (PUSH, PUSH | STEEP, TOLD):
        groups = []
        for _ in range(120):
            end = [r.uniform(-0.6, 0.6), UP * r.uniform(0.0, 0.9), r.uniform(-0.6, 0.6)]
            end = [a + b for a, b in zip(end, r.choice(((0.0, 0.0, 0.0), (1.0, 2.0, 3.0))))]
            groups.append(asked([v + r.uniform(-0.2, 0.2) + (UP if k == 1 else 0.0) for k, v in enumerate(end)], end, r.choice((1.0, 0.5))))
        for at in ((0.0, 0.0, 0.0), (1.0, 2.0, 3.0)):   # as far past the one side as past the other
            for x in (0.25, 0.3, 0.5):
                end = [at[0] + x, at[1] + 0.25 * UP, at[2]]
                groups.append(asked([end[0], end[1] + UP, end[2]], end, 1.0))
        ops.append(push(0, how, groups))
    cases.append((NORMAL, BOOT + ops, None))
    # three alike, in one list, with a listener that takes some, and one that puts the shape straight after the so manieth
    alike3 = flat(struct.pack('<I6H', 0x80000004, 0, 1, 2, 3, 0, 0), 3)
    ops = given(alike3) + [TURN, 'col stretch 1 ' + words(2.0, 0.5, 1.0), 'col at 1 ' + words(3.0, 4.0, 5.0), 'col was 1 ' + words(3.0, 4.25, 5.0)]
    quarter = (0.0, 0.0, 1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 0.0)
    world = [moved((3.0, 4.0, 5.0), quarter, (2.0, 0.5, 1.0), v) for v in ([1.0, 1.5 * UP, 2.0], [1.0, 0.5 * UP, 2.0], [-0.3, 0.5 * UP, 2.0])]
    for replies in range(8):
        for how in (PUSH | TOLD, TOLD | STEEP, PUSH | TOLD | STEEP):
            for k in (1, 2):
                ops += [push(0, how, [asked([1.0, 1.5 * UP, 2.0], [1.0 if k == 1 else -0.3, 0.5 * UP, 2.0], 1.0, replies=replies)]),
                        push(1, how, [asked(world[0], world[k], 0.5, replies=replies)])]
    for at in (0x100, 0x200):
        for steep in (0, STEEP):
            ops += [push(1, PUSH | TOLD | FLAGS | steep | at, [asked(world[0], world[1], 0.5)]), 'col flags 1 6']
    for v in ([0.0] * 9, [NAN] * 9, [2.0] * 9, [1e-30] * 9, [0x7F7FFFFF] * 9):
        ops += ['col normals 1 ' + words(*v)] + [push(1, how, [asked(world[0], world[1], 0.5)]) for how in (PUSH | TOLD, PUSH | TOLD | STEEP, PUSH)]
    cases.append((NORMAL, BOOT + ops, None))
    # the same ball at the same face, which lies further and further from the file's own 0
    ops = []
    for y in (0.0, 1.0, 2.0, 8.0, -8.0):
        ops += given(kcl_file.build([(0.0, y, 0.0)], DIRECTIONS, [(HEIGHT, 0, 0, 1, 2, 3, 0)], cells=kcl_file.cells([0], [[1]]), cubes=kcl_file.cubes_of((-16.0, -16.0, -16.0), 5, (0, 0, 0))))
        ops += [push(0, how, [asked([1.0, y + 0.6 * UP, 2.0], [-0.55, y - 0.3 * UP, 2.0], 0.4)]) for how in (PUSH, PUSH | STEEP)]
    cases.append((NORMAL, BOOT + ops, None))
    # the matrices: each way there is to be changed, the least of three in every order
    ops = given(flat())
    lone = [asked([1.0, 1.5 * UP, 2.0], [1.0, 0.5 * UP, 2.0], 1.0), asked([-2.0, 1.5 * UP, 1.0], [-2.0, 0.5 * UP, 1.0], 1.0)]
    for t in (ONE, turned(r)):
        for s in ((1.0, 1.0, 1.0), (2.0, 3.0, 4.0), (3.0, 2.0, 4.0), (4.0, 3.0, 2.0), (3.0, 4.0, 2.0), (2.0, 4.0, 3.0), (2.0, 2.0, 2.0), (NAN, 2.0, 1.0), (2.0, NAN, 1.0), (2.0, 1.0, NAN),
                  (0.0, 1.0, 1.0), (1e30, 1e30, 1e30), (-1.0, 1.0, 1.0)):
            ops += ['col turn 1 ' + words(*t), 'col stretch 1 ' + words(*s), push(1, PUSH | TOLD, lone), push(1, PUSH, lone)]
    cases.append((NORMAL, BOOT + ops, None))
    # those gathered: the ball in theirs, on its edge, out of it, larger than it; for several; faces that are not there
    kinds = kcl_file.build([(0.0, 0.0, 0.0)], DIRECTIONS, [(HEIGHT, 0, 0, 1, 2, 3, k) for k in (0, 0x8000, 0x9000, 0x1F, 0xB000)],
                           cells=kcl_file.cells([0], [[1]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))
    ops = given(kinds)
    down = [asked([1.0, 1.5 * UP, 2.0], [1.0, 0.5 * UP - o, 2.0], 0.75, offset=(0.0, o, 0.0), mask=mask) for mask in (ALL, 1) for o in (0.0, 0.25)]
    for i in (0, 1):
        ops += [TURN] * i
        for ball in ((1.0, 0.5 * UP, 2.0, 0.75), (1.0, 0.0, 2.0, 1.25), (1.0, 0.0, 2.0, 1.2499999), (1.0, 0.0, 2.0, 0.1), (NAN, 0.0, 2.0, 1.0), (1.0, 0.0, 2.0, NAN), (0.0, 0.0, 0.0, -9.0)):
            for many in (0, 1, 0x80):
                for fissures in (0, 1):
                    ops += ['col fissures %x' % fissures, 'col kept %x ' % i + words(*ball) + ' %x 1 2 3 4 5 1 0' % many]
                    ops += [push(i, how, down) for how in (PUSH | TOLD | GATHERED, GATHERED | PUSH | STEEP, PUSH)]
        ops += ['col kept %x ' % i + words(1.0, 0.0, 2.0, 9.0) + ' 0 0', push(i, PUSH | GATHERED, down), 'col forget %x' % i]
    cases.append((NORMAL, BOOT + ops + ['col fissures 0'], None))
    startup_run.run(c, 'collision_ball', cases, waive=WAIVE, functions=FUNCTIONS, start=BOOT)


@test('collision_ball_drawn', sources=startup_run.SOURCES + ME)
def collision_ball_drawn(c):
    """More of the same, and files whose words lead past their end; no file; no end to the gathered."""
    r = random.Random(4771)
    cases = [(NORMAL, BOOT + made(r, 12, 12, special), None) for special in (0.0, 0.0, 0.02, 0.1)]
    over = asked([1.0, 1.5 * UP, 2.0], [1.0, 0.5 * UP, 2.0], 1.0)
    for i in (0, 1):
        turn = [TURN] * i
        in_file = lambda a, b, radius=1.0: [asked(*(([p[2], p[1], -p[0]] if i else p) for p in (a, b)), radius)]
        above, beyond = in_file([1.0, 1.5 * UP, 2.0], [1.0, 0.5 * UP, 2.0]), in_file([1.0, 0.5 * UP, 2.0], [-0.75, -0.25 * UP, 2.0], 0.5)
        for steep in (0, STEEP):
            at = ('681e00', '681e80', '681ea4', '681ec8', '681fe8', '68200c') if steep else ('68165c', '6816dc', '681700', '681724', '681850', '681874')
            for data, q, stop in ((third(FAR, 0, 1, 2, 3), above, '433ae0'), (third(0, FAR, 1, 2, 3), above, at[0]), (third(0, 0, FAR, 2, 3), above, at[1]),
                                  (third(0, 0, 1, FAR, 3), above, at[2]), (third(0, 0, 1, 2, FAR), above, at[3]), (third(0, 0, 1, FAR, 3), beyond, at[4]),
                                  (third(0, 0, 1, 2, FAR), beyond, at[5])):
                cases.append((NORMAL, BOOT + given(data) + turn + [push(i, PUSH | steep, q)], 'fault@' + stop))
        kept = 'col kept %x ' % i + words(1.0, 0.0, 2.0, 9.0)
        cases.append((NORMAL, BOOT + turn + [push(i, PUSH, [over])], 'fault@' + ('43417c' if i else '42e744')))
        cases.append((NORMAL, BOOT + turn + [kept + ' 1 1 0', push(i, PUSH | GATHERED, [over])], 'fault@' + ('4340e0' if i else '42e6c8')))
        cases.append((NORMAL, BOOT + given(flat()) + turn + [kept + ' 1 fff 0', push(i, PUSH | GATHERED, [over])], 'fault@' + ('4340ec' if i else '42e6d4')))
        cases.append((NORMAL, BOOT + given(flat() + bytes(0x110000)) + turn + [kept + ' 1' + ' 1' * 0x200, push(i, GATHERED, [asked([1.0, 1.5, 2.0], [1.0, 0.5, 2.0], 1.0, mask=2)])],
                      'ours@' + ('43415c' if i else '42e724')))
    startup_run.run(c, 'collision_ball_drawn', cases, functions=(), start=BOOT)


def balls_in_file(r, data):
    return balls(r, data, 6, (PUSH | TOLD | STEEP, PUSH, PUSH | STEEP, TOLD)) if Faces(data).count > 0 else []


def _register(part):
    @test('collision_ball_files_%d' % part, sources=startup_run.SOURCES + ME)
    def files(c):
        in_files(c, part, 'collision_ball_files', lambda r, data: ['col file 1 r'] + balls_in_file(r, data), BOOT)


# Every collision file in the player's archives, the archives in as many parts.
for _part in range(PARTS):
    _register(_part)
