"""A line against the faces of a collision file (src/game/collision/line.cpp; docs/collision.md, "A line against a file"), against the original
in Unicorn: through every collision file the player has and made-up ones, standing still, moved, turned and stretched; along an edge, through
a corner, inside a face, of no length, and with numbers that do not compare; what a listener is told, and how far the line's end is moved back."""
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
from test_collision_tree import (  # noqa: E402
    ALL, BOOT as STILL, DIRECTIONS, HEIGHT, NAN, NORMAL, PARTS, SPECIAL, Made, dot, flat, in_files, third)

ME = ['tests/differential/test_collision_line.py', 'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/objects/kcl_file.py',
      'tools/szs_reader.py']
BOOT = STILL + ['col moved Actor/NotThere.kcl']   # the collider 0 stands still, 1 can be moved
# The functions without the words that stand between their instructions.
FUNCTIONS = [(0x00431F44, 0x314), (0x00434558, 0x354), (0x004348D0, 0x118), (0x0043033C, 0x3CC), (0x00430728, 0xF4), (0x00433ABC, 0x4C)]
BOX_FUNCTIONS = [(0x0049EE84, 0x50), (0x0049F090, 0x228), (0x0068B2DC, 0x4C)]
# What the function's own code rules out: past 0x00434674 it has the transform's address, an object's own and 0x4A4, which isn't null.
WAIVE = [(0x00434804, 'held'), (0x00434808, 'held'), (0x00434800, 'held')]
PUSH, TOLD, GATHERED, ENOUGH, KEEP, FLAGS = 1, 2, 4, 8, 0x10, 0x20
NONE, FAR = 0x80000000, 0x1000
NEAR = 0x3A83126F   # 0.001


def bits(v):
    return ['%x' % kcl_file.bits(x) for x in v]


def line(i, how, groups):
    return 'col line %x %x ' % (i, how) + ' '.join(w for g in groups for w in g)


def asked(start, end, mask=ALL, replies=ALL):
    return ['%x' % mask, '%x' % replies] + bits(start) + bits(end)


def given(data):
    return ['col read ' + data.hex(), 'col file 0 r', 'col file 1 r']


class Faces:
    """The faces of a file, for lines that meet them."""

    def __init__(self, data):
        self.data = data
        self.places = struct.unpack_from('<4I', data)
        self.count = (self.places[3] - self.places[2]) // 16 - 1
        self.radius, = struct.unpack_from('<f', data, 0x38)

    def triple(self, part, i):
        return struct.unpack_from('<3f', self.data, self.places[part] + 12 * i)

    def line(self, r):
        """Through a face or beside it: from one side or the other, through its corner, on a side, along it, of no length."""
        height, corner, *ways, _ = struct.unpack_from('<f6H', self.data, self.places[2] + 16 * r.randint(1, self.count))
        normal, first, second, last = (self.triple(1, w) for w in ways)
        at = self.triple(0, corner)
        k = r.random()
        if k < 0.08:
            inside = [0.0] * 3
        elif k < 0.2:   # on the first side, or the second: across the other one's direction
            side = r.choice((first, second))
            inside = [side[(i + 1) % 3] * normal[(i + 2) % 3] - side[(i + 2) % 3] * normal[(i + 1) % 3] for i in range(3)]
        else:
            u = r.random()
            inside = [-(u * a + (1 - u) * b) for a, b in zip(first, second)]
        along = dot(inside, last)
        if along < 0:
            inside, along = [-x for x in inside], -along
        part = height / along * r.choice((r.random(), r.random(), r.random(), 1.0, 1.0001, 1.2, -0.0001)) if along > 1e-6 else 0.0
        place = [a + part * x for a, x in zip(at, inside)]
        k = r.random()
        length = r.choice((0.25, 1.0, 1.0, 3.0, 20.0)) * (self.radius if self.radius < 100 else 1.0)
        slant = [n + r.uniform(-0.7, 0.7) * (k < 0.5) for n in normal]
        if k > 0.94:
            return place, place
        if k > 0.88:
            slant = [-x for x in inside]
        back, on = length * r.choice((0.0, 0.5, 1.0, r.random())), length * r.choice((0.0, 0.5, 1.0, r.random(), -0.1))
        ends = [p + back * s for p, s in zip(place, slant)], [p - on * s for p, s in zip(place, slant)]
        return ends if r.random() < 0.7 else ends[::-1]


def moved(place, turn, stretch, v):
    """A place of the file's space in the world."""
    v = [a * b for a, b in zip(v, stretch)]
    return [p + sum(turn[3 * i + k] * v[k] for k in range(3)) for i, p in enumerate(place)]


HOWS = (TOLD, PUSH, PUSH | TOLD, PUSH | TOLD | KEEP, 0, PUSH | TOLD | 0x100, TOLD | 0x200, PUSH | ENOUGH)


def lines(r, data, n, hows=HOWS, special=0.0):
    """n lines in each way through a file that stands still, then through it moved, turned and stretched."""
    faces, ops = Faces(data), []
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    asks = lambda out: [asked(spoil(out(a)), spoil(out(b)), r.choice((ALL, ALL, ALL, 1, 0x22, r.getrandbits(32))), r.choice((ALL, ALL, 0, r.getrandbits(32))))
                        for a, b in (faces.line(r) for _ in range(n))]
    for i in (0, 1):
        for how in hows:
            place = [r.uniform(-40, 40) for _ in range(3)] if r.random() < 0.7 else [0.0] * 3
            turn = turned(r) if i and r.random() < 0.7 else ONE
            stretch = [1.0] * 3 if not i or r.random() < 0.4 else r.choice(([r.uniform(0.3, 3) for _ in range(3)], [2.0] * 3, [1.0, r.choice((0.5, -1.0)), 1.0]))
            if i:
                ops += ['col turn 1 ' + words(*turn), 'col stretch 1 ' + words(*stretch)]
            ops += ['col %s %x ' % ('at' if i else 'place', i) + words(*place), 'col whose %x %x %x' % (i, r.choice((0x1F, 0x1F, 0x3F, 0x25, 3)), r.getrandbits(32)),
                    line(i, how, asks(lambda v: moved(place, turn, stretch, v)))]
    return ops


def made(r, files, n, special=0.0):
    ops = []
    for k in range(files):
        m = Made(r, r.randint(3, 25), special, r.randint(2, 5), r.choice(((1, 0, 1), (0, 0, 0), (1, 1, 1))), r.randint(0, 2), 10)
        ops += given(m.data) + ['col fissures %x' % (k & 1)]
        try:
            ops += lines(r, m.data, n, special=special)
        except (ValueError, OverflowError):   # a line through a face with a number that isn't one
            continue
    return ops + ['col fissures 0']


def edges():
    """How far each compare goes, a step of a float at a time, on the one face of test_collision_tree.py's flat() (x and z from 0 to 8):
    before and behind its plane, along it, and past each side."""
    out = []
    steps = lambda v: [v + d for d in range(-3, 4)] + [v ^ NONE]
    down = 1.0 if DIRECTIONS[0][1] > 0 else -1.0
    y = lambda v: v if down > 0 else v ^ NONE
    for v in steps(NEAR) + [0, NONE, 1, 0x00800000, kcl_file.bits(1.0)]:
        for w in (0, NONE, v, kcl_file.bits(-0.25), kcl_file.bits(0.25)):
            out += [([1.0, y(v), 2.0], [1.0, y(w), 2.0]), ([1.0, y(w), 2.0], [1.0, y(v), 2.0])]
    for v in steps(NEAR) + steps(NEAR | NONE) + [0, NONE]:
        out += [([v, 0.5, 2.0], [v, -0.5, 2.0]), ([2.0, 0.5, v], [2.0, -0.5, v])]
    # past the third side, about 0.001 from it
    for k in range(-12, 13):
        x = 4.0 + 0.0007071 + k * 2.4e-7
        out.append(([x, 0.5, x], [x, -0.5, x]))
    # each number of a line by itself; and the line in the face, on its sides, through its corners
    for v in SPECIAL:
        for k in range(6):
            q = [1.0, 0.5, 2.0, 1.0, -0.5, 2.0]
            q[k] = v
            out.append((q[:3], q[3:]))
    corners = ([0.0, 0.0, 0.0], [8.0, 0.0, 0.0], [0.0, 0.0, 8.0], [4.0, 0.0, 4.0], [4.0, 0.0, 0.0])
    out += [(a, b) for a in corners for b in corners]
    for a in corners:
        for up in (0.4, 3.0):
            out += [([a[0], up, a[2]], [a[0], -up, a[2]]), ([a[0], up, a[2]], a), (a, [a[0], up, a[2]])]
    return out


def spoiled():
    """A file with one list of faces, each with one of its numbers a special one."""
    corners, normals, rows = [(0.0, 0.0, 0.0)], list(DIRECTIONS), [(HEIGHT, 0, 0, 1, 2, 3, 0)] * 2
    for v in SPECIAL:
        rows.append((v, 0, 0, 1, 2, 3, 0))
        for k in range(3):
            corners.append(tuple(v if i == k else 0.0 for i in range(3)))
            rows.append((HEIGHT, len(corners) - 1, 0, 1, 2, 3, 0))
            for way in range(4):
                normals.append(tuple(v if i == k else x for i, x in enumerate(DIRECTIONS[way])))
                rows.append((HEIGHT, 0, *(len(normals) - 1 if i == way else i for i in range(4)), 0))
    return kcl_file.build(corners, normals, rows, cells=kcl_file.cells([0], [list(range(1, len(rows) + 1))]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))


TURN = 'col turn 1 ' + words(0.0, 0.0, 1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 0.0)   # a quarter about y: x of the world is z of the file


@test('collision_line', sources=startup_run.SOURCES + ME)
def collision_line(c):
    """Drawn lines through made-up files; on one face, how far each compare goes; faces of numbers that do not compare; the faces gathered; a
    listener that takes some, wants no more, or puts the shape straight meanwhile; every way a shape's matrices are made."""
    r = random.Random(464)
    cases = [(NORMAL, BOOT + made(r, 5, 3), None), (NORMAL, BOOT + made(r, 4, 3, 0.08), None)]
    both = lambda how, groups: [line(0, how, groups), line(1, how, groups)]
    straight = [asked(a, b) for a, b in edges()]
    cases.append((NORMAL, BOOT + given(flat()) + both(PUSH | TOLD, straight) + ['col face 0 1'], None))
    several = [asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0]), asked([1.0, 3.0, 2.0], [1.5, -2.0, 2.0]), asked([1.0, -3.0, 2.0], [1.5, 2.0, 2.0])]
    cases.append((NORMAL, BOOT + given(spoiled()) + [op for how in (TOLD, PUSH) for op in both(how, several)] + ['col face 0 %x' % i for i in range(1, 60)], None))
    # three alike, in one list: the listener takes some, and wants no more after one
    alike = flat(struct.pack('<I6H', 0x80000004, 0, 1, 2, 3, 0, 0), 3)
    turn = [TURN, 'col stretch 1 ' + words(2.0, 0.5, 1.0), 'col at 1 ' + words(3.0, 4.0, 5.0)]
    world = [moved((3.0, 4.0, 5.0), (0.0, 0.0, 1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 0.0), (2.0, 0.5, 1.0), v) for v in ([1.0, 0.5, 2.0], [1.0, -0.5, 2.0], [1.5, -3.0, 2.0])]
    ops = given(alike) + turn
    for replies in range(8):
        for how in (PUSH | TOLD, TOLD, PUSH | TOLD | ENOUGH, PUSH | TOLD | 0x100, TOLD | 0x200, PUSH | TOLD | 0x300):
            for group in range(2):
                ops += [line(0, how, [asked([1.0, 0.5, 2.0], [1.0, -0.5 - group, 2.0], replies=replies)]), line(1, how, [asked(world[0], world[1 + group], replies=replies)])]
    for at in (0x100, 0x200):   # neither turned nor stretched any more from the so manieth face on
        ops += [line(1, PUSH | TOLD | FLAGS | at, [asked(world[0], world[1])]), 'col flags 1 6']
    for v in ([0.0] * 9, [NAN] * 9, [2.0] * 9, [1e-30] * 9, [0x7F7FFFFF] * 9):   # what is told out of a matrix without a direction in it
        ops += ['col normals 1 ' + words(*v), line(1, PUSH | TOLD, [asked(world[0], world[1])])]
    cases.append((NORMAL, BOOT + ops, None))
    # the matrices: each way there is to be changed, the least of three in every order
    ops = given(flat())
    lone = [asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0]), asked([-2.0, 0.5, 1.0], [-2.0, -0.5, 1.0])]
    for t in (ONE, turned(r)):
        for s in ((1.0, 1.0, 1.0), (2.0, 3.0, 4.0), (3.0, 2.0, 4.0), (4.0, 3.0, 2.0), (3.0, 4.0, 2.0), (2.0, 4.0, 3.0), (2.0, 2.0, 2.0), (NAN, 2.0, 1.0), (2.0, NAN, 1.0), (2.0, 1.0, NAN),
                  (0.0, 1.0, 1.0), (1e30, 1e30, 1e30), (-1.0, 1.0, 1.0)):
            ops += ['col turn 1 ' + words(*t), 'col stretch 1 ' + words(*s), line(1, PUSH | TOLD, lone), line(1, PUSH | TOLD, lone)]
    cases.append((NORMAL, BOOT + ops, None))
    # those gathered: both ends in the ball, on its edge, one out of it; for several; faces that are not there
    kinds = kcl_file.build([(0.0, 0.0, 0.0)], DIRECTIONS, [(HEIGHT, 0, 0, 1, 2, 3, k) for k in (0, 0x8000, 0x9000, 0x1F, 0xB000)],
                           cells=kcl_file.cells([0], [[1]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))
    ops = given(kinds)
    down = [asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0], mask) for mask in (ALL, 1)]
    for i in (0, 1):
        ops += [TURN] * i
        for near in ((1.0, 0.0, 2.0, 0.5), (1.0, 0.0, 2.0, 0.49999997), (1.0, 0.25, 2.0, 0.6), (1.0, -0.25, 2.0, 0.6), (NAN, 0.0, 2.0, 1.0), (1.0, 0.0, 2.0, NAN), (0.0, 0.0, 0.0, -9.0)):
            for many in (0, 1, 0x80):
                for fissures in (0, 1):
                    ops += ['col fissures %x' % fissures, 'col kept %x ' % i + words(*near) + ' %x 1 2 3 4 5 1 0' % many]
                    ops += [line(i, how, down) for how in (PUSH | TOLD | GATHERED, GATHERED | TOLD | 0x100, PUSH | TOLD)]
        ops += ['col kept %x ' % i + words(1.0, 0.0, 2.0, 1.0) + ' 0 0', line(i, PUSH | GATHERED, down), 'col forget %x' % i]
    cases.append((NORMAL, BOOT + ops + ['col fissures 0'], None))
    startup_run.run(c, 'collision_line', cases, waive=WAIVE, functions=FUNCTIONS, start=BOOT)


@test('collision_line_drawn', sources=startup_run.SOURCES + ME)
def collision_line_drawn(c):
    """More of the same, and files whose words lead past their end; no file, no object that says whether more are wanted; no end to the gathered."""
    r = random.Random(4641)
    cases = [(NORMAL, BOOT + made(r, 12, 12, special), None) for special in (0.0, 0.0, 0.02, 0.1)]
    down = [asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0])]
    long = [asked([1.0, 1.5, 2.0], [1.0, -0.5, 2.0])]
    for i in (0, 1):
        turn = [TURN] * i
        q = [asked([2.0, 0.5, -1.0], [2.0, -0.5, -1.0])] if i else down
        for data, stop in ((third(FAR, 0, 1, 2, 3), '433ae0'), (third(0, FAR, 1, 2, 3), '4303dc'), (third(0, 0, FAR, 2, 3), '4304e0'), (third(0, 0, 1, FAR, 3), '43050c'),
                           (third(0, 0, 1, 2, FAR), '430528')):
            cases.append((NORMAL, BOOT + given(data) + turn + [line(i, PUSH, q)], 'fault@' + stop))
        kept = 'col kept %x ' % i + words(1.0, 0.0, 2.0, 9.0)
        cases.append((NORMAL, BOOT + turn + [line(i, PUSH, q)], 'fault@' + ('434940' if i else '4321c8')))
        cases.append((NORMAL, BOOT + turn + [kept + ' 1 1 0', line(i, PUSH | GATHERED, q)], 'fault@' + ('43486c' if i else '43211c')))
        cases.append((NORMAL, BOOT + given(flat()) + turn + [kept + ' 1 fff 0', line(i, PUSH | GATHERED, q)], 'fault@' + ('434878' if i else '432128')))
        cases.append((NORMAL, BOOT + given(flat() + bytes(0x110000)) + turn + [kept + ' 1' + ' 1' * 0x200, line(i, GATHERED, [asked(*([1.0, 0.5, 2.0], [1.0, -0.5, 2.0]), 2)])],
                      'ours@' + ('4348ec' if i else '432178')))
    for groups in (down, long):
        for replies, stop in ((1, '4307e4'), (0, '43080c')):
            groups = [[g[0], '%x' % replies] + g[2:] for g in groups]
            cases.append((NORMAL, BOOT + given(flat()) + ['col gone mgr', line(0, TOLD, groups)], 'fault@' + stop))
    startup_run.run(c, 'collision_line_drawn', cases, functions=(), start=BOOT)


@test('collision_line_box', sources=startup_run.SOURCES + ME)
def collision_line_box(c):
    """A line and a box (0x0049EE84, 0x0049F090), and the box between two corners (0x0068B2DC): drawn, along its sides, and each number by itself."""
    r = random.Random(4642)
    ops = ['col between ' + words(*(r.choice(SPECIAL) if r.random() < 0.3 else r.choice((0.0, 1.0, r.uniform(-9, 9))) for _ in range(6))) for _ in range(400)]
    small = (0x34000000, 0x34000001, 0x33FFFFFF, 0xB4000000, 0xB4000001, 0xB3FFFFFF)
    for special in (0.0, 0.0, 0.05, 0.3):
        groups = []
        for _ in range(500):
            start = [r.choice((r.uniform(-3, 3), 0.0, 1.0, -1.0)) for _ in range(3)]
            end = [r.choice((r.uniform(-3, 3), s, s, 1.0, 0.0, -s)) for s in start]
            low = [r.choice((-1.0, r.uniform(-2, 1))) for _ in range(3)]
            box = low + [x + r.choice((2.0, 0.0, r.uniform(0, 2))) for x in low]
            if r.random() < 0.2:   # a way so short that it counts as none, or just doesn't
                k = r.randrange(3)
                start[k], end[k] = 0.0, r.choice(small)
            groups.append(words(*(r.choice(SPECIAL) if r.random() < special else v for v in start + end + box)))
        ops += ['col through %x ' % o + ' '.join(groups[o::4]) for o in range(4)]
    # so short a way, and a side of the box in the middle of it: counted as none it depends on where it starts alone
    groups = []
    for k in range(3):
        for v in small:
            for tiny in (0x33800000, 0xB3800000):
                for side in range(2):
                    q = [0.0] * 3 + [0.0] * 3 + [-1.0] * 3 + [1.0] * 3
                    q[3 + k], q[6 + 3 * side + k] = v, tiny
                    groups.append(words(*q))
    ops.append('col through 3 ' + ' '.join(groups))
    startup_run.run(c, 'collision_line_box', [(NORMAL, STILL + ops, None)], functions=BOX_FUNCTIONS, start=STILL)


def lines_in_file(r, data):
    return lines(r, data, 4, (PUSH | TOLD, TOLD | 0x200, PUSH)) if Faces(data).count > 0 else []


def _register(part):
    @test('collision_line_files_%d' % part, sources=startup_run.SOURCES + ME)
    def files(c):
        in_files(c, part, 'collision_line_files', lambda r, data: ['col file 1 r'] + lines_in_file(r, data), BOOT)


# Every collision file in the player's archives, the archives in as many parts.
for _part in range(PARTS):
    _register(_part)
