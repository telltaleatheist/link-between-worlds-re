"""The walls near someone flat (src/game/player/flat_walls.cpp; docs/collision.md, "Flat on a wall") and the plain shapes near a place (near_faces.cpp), against the
original in Unicorn: a triangle that stands for a plain shape, turned, stretched and put in its place; one face and one plain shape put among the walls, each choice
to the last bit; the whole search with what is out of the walls ahead, in a room and at the walls of two of the player's stages with their own collision files.
Compared: every wall in order with every byte said of it, the memory's free places, the lists, what the two ways along the walls (0x00649E18 and 0x0064B4A0,
which the tests answer for) are given, and the answer (tests/objects/collision_flat.py)."""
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
from test_collision_gather import small  # noqa: E402
from test_collision_line import BOOT, given, moved  # noqa: E402
from test_collision_rooms import STAGES, files_of  # noqa: E402
from test_collision_shapes import BALL, BOX, CAPSULE, PLANE, POINT, ROOM, START, TURNED, WIDE, Plain, put, stage  # noqa: E402
from test_collision_tree import ALL, NAN, NORMAL, SPECIAL, Made, cross, face_of, unit  # noqa: E402

ME = ['tests/differential/test_collision_flat.py', 'tests/differential/test_collision_gather.py', 'tests/differential/test_collision_ball.py',
      'tests/differential/test_collision_line.py', 'tests/differential/test_collision_rooms.py', 'tests/differential/test_collision_moved.py', 'tests/differential/test_collision_shapes.py',
      'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
# The functions without the words that stand between their instructions.
TRIANGLE = [(0x004352FC, 0x2D8), (0x0043627C, 0xFC), (0x00115B68, 0x8C)]
ONE_WALL = [(0x001E98DC, 0x45C), (0x001E9D64, 0xD4), (0x001E9E40, 0x43C), (0x001EA298, 0x490)]
SHAPES = [(0x004AAF44, 0x3FC)]
AHEAD = [(0x001E9098, 0x38C), (0x001E9448, 0x384), (0x001FE680, 0x40)]
NONE = 0xFFFF
FLT_MAX, WALL_TOP, WALL_LOW, LEVEL = 0x7F7FFFFF, 0x3F34FDF4, 0xBE99999A, 0x3F7FFFEF
SHORT = 0x100
AT, REACH, NUMBER, FACE, FOUND, NO_FOURS = 0x94, 0xA0, 0x3BA4, 0x3BA8, 0x3BAE, 0x3DC3
PLACE, ALONG, OUT = 0x30, 0x48, 0x60


def number(v):
    return struct.unpack('<f', struct.pack('<I', v))[0]


def steps(v):
    """The bits of a number and of the next to it on both sides."""
    v = v if isinstance(v, int) else kcl_file.bits(v)
    return [v - 1, v, v + 1]


def fwset(at, *v):
    return 'col fwset %x ' % at + words(*v)


def raw(at, *v):
    return 'col fwset %x ' % at + ' '.join('%x' % n for n in v)


def looks(at, reach):
    return [fwset(AT, *at), fwset(REACH, reach)]


def spoiler(r, special):
    return lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]


def stretches(r):
    return r.choice(([1.0] * 3, [2.0] * 3, [r.uniform(0.3, 3) for _ in range(3)], [r.uniform(0.3, 3) for _ in range(3)], [1.0, -1.0, 1.0]))


@test('collision_flat_triangle', sources=startup_run.SOURCES + ME)
def collision_flat_triangle(c):
    """0x004352FC, 0x0043627C: of a shape that is neither turned nor stretched, one turned, stretched and both, and none; which way it is stretched least. 0x00115B68."""
    r = random.Random(507)
    cases = []
    for special in (0.0, 0.0, 0.06):
        ops, spoil = [], spoiler(r, special)

        def triangle(who):
            corners = [[r.uniform(-5, 5) for _ in range(3)] for _ in range(3)]
            height, *ways = face_of(*corners)
            return 'col fwput %s ' % who + words(*spoil([*corners[0], *(x for w in ways for x in w), r.uniform(0, 3), height])) + ' %x ' % r.getrandbits(16) + words(*spoil([r.uniform(-60, 60) for _ in range(3)]))
        for _ in range(60):
            if r.random() < 0.7:
                ops.append('col turn 1 ' + words(*spoil(turned(r) if r.random() < 0.7 else ONE)))
            if r.random() < 0.7:
                ops.append('col stretch 1 ' + words(*spoil(stretches(r))))
            ops += [triangle('1')] * (r.random() < 0.3) + ['col fwfresh 1', triangle('1'), 'col fwfresh 1'] + [triangle('-')] * (r.random() < 0.3)
        cases.append((NORMAL, BOOT + ops, None))
    ops = []
    for way in [(a, b, d) for a in (0.5, 1.5, 2.5) for b in (0.5, 1.5, 2.5) for d in (0.5, 1.5, 2.5)] + [tuple(NAN if i == k else v for i, v in enumerate(three)) for three in ((2.0, 0.5, 3.0), (0.5, 3.0, 2.0)) for k in range(3)] + [
            (2.0, NAN, NAN), (NAN, NAN, 2.0)]:
        ops += ['col stretch 1 ' + words(1.0, 1.0, 1.0), 'col fwfresh 1', 'col stretch 1 ' + words(*way), 'col fwfresh 1']
    one = 'col fwput 1 ' + words(*[0.5 + i for i in range(17)]) + ' 1234 ' + words(1.0, 2.0, 3.0)
    ops.append('col stretch 1 ' + words(2.0, 3.0, 5.0))
    ops += [w for flags in range(16) for w in ('col flags 1 %x' % flags, one, 'col fwfresh 1')]
    cases.append((NORMAL, BOOT + ops, None))
    # the turn between two directions: drawn, the same, opposite and a step from it, and numbers that do not compare
    ops = []
    for _ in range(60):
        a, b = (unit([r.uniform(-1, 1) for _ in range(3)]) for _ in range(2))
        ops += ['col fwbetween ' + words(*a, *w) for w in (b, a, [-x for x in a], [-x + r.uniform(-1e-3, 1e-3) for x in a])]
    ops += ['col fwbetween ' + words(0.0, 1.0, 0.0, 0.0, v, 0.0) for v in [w for far in (-1.0, number(0xBF7FFFFE)) for w in steps(far)]]
    ops += ['col fwbetween ' + words(*(v if i == k else 0.5 for i in range(6))) for v in SPECIAL for k in range(6)]
    cases.append((NORMAL, BOOT + ops, None))
    # that it is turned or stretched is asked again for each direction, and was so at the start, so its copy of the direction as it is never runs
    dead = [(at, 'held') for at in (0x0043536C, 0x004353B0, 0x00435400, 0x00435450)] + [(at + n, 'run') for at in (0x00435388, 0x004353D8, 0x00435428, 0x00435478) for n in range(0, 0x18, 4)]
    startup_run.run(c, 'collision_flat_triangle', cases, functions=TRIANGLE, dead=dead, start=BOOT)


def facing(ways, kinds=(0,)):
    """A file with a face for each direction and kind, all with their corner at 0: the place looked about is on all of them."""
    normals, rows = [], []
    for way in ways:
        for kind in kinds:
            rows.append((4.0, 0, len(normals), len(normals) + 1, len(normals) + 2, len(normals) + 3, kind))
            normals += [way, (0.0, 0.0, -1.0), (-1.0, 0.0, 0.0), (0.7, 0.0, 0.7)]
    n = len(rows)
    return kcl_file.build([(0.0, 0.0, 0.0)], normals, rows, cells=kcl_file.cells([0], [list(range(1, min(n, 40) + 1))]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0))), n


def in_list(i, layer):
    return ['col room %x ffff' % i, 'col last %x %x' % (i, layer)]


def choices():
    """Which walls he can go along, by how much they lean, by their kind and their shape's, and by the list their collider is in."""
    leans = [v for b in (WALL_TOP, WALL_LOW, LEVEL, LEVEL | 0x80000000) for v in steps(b)] + SPECIAL + [0x3F000000, 0xBF000000, 0x3F800000, 0xBF800000]
    ops = []
    for ways, kinds in (([(0x3F000000, v, 0) for v in leans], (0, 3, 1)), ([(1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], (*range(0x20), 0x264, 0x244, 0x2E4, 0xF264, 0x263, 0x1E0))):
        data, n = facing(ways, kinds)
        ops += given(data)
        for layer in range(6):
            ops += in_list(0, layer)
            for fours in (0, 1) if layer == 1 else (0,):
                for start in range(1, n + 1, 60):   # the memory has room for so many
                    ops += ['col fwnew', raw(NO_FOURS, fours), *looks((0.0, 0.0, 0.0), 1.0)] + ['col fwface 0 %x' % k for k in range(start, min(start + 60, n + 1))]
    data, n = facing([(1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], (0, 3, 4, 0x264))
    ops += given(data)
    for kind in (0x1F, 0, 3, 4, 0x264, 7, 0x3F, 0xFF1F):
        ops += ['col whose 0 %x 0' % kind, 'col fwnew', *looks((0.0, 0.0, 0.0), 1.0)] + ['col fwface 0 %x' % k for k in range(1, n + 1)]
    # a level one's sum with the way up is not its height when another number of its is none
    data, n = facing([[v if i == k else w for i, w in enumerate(way)] for v in SPECIAL for k in range(3) for way in ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0))])
    ops += given(data) + ['col whose 0 1f 0', 'col fwnew', *looks((0.0, 0.0, 0.0), 1.0)] + ['col fwface 0 %x' % k for k in range(1, n + 1)]
    return ops


def edges():
    """How far each compare goes: the place just as far off as he looks, on each side of the triangle, in front of it and behind; and numbers that do not compare."""
    data = kcl_file.build([(0.0, 0.0, 0.0)], [(1.0, 0.0, 0.0), (0.0, 0.0, -1.0), (0.0, -1.0, 0.0), (0.0, 1.0, 0.0)], [(4.0, 0, 0, 1, 2, 3, 0)],
                          cells=kcl_file.cells([0], [[1]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))
    ops = given(data)
    place = [0.0, 2.0, 1.0]
    for k, far, sign in ((2, -1.0, -1), (1, -1.0, -1), (1, 5.0, 1), (0, 1.0, 1), (0, -1.0, -1)):
        for v in steps(far):
            at = [kcl_file.bits(x) for x in place]
            at[k] = v
            ops += ['col fwnew', raw(AT, *at), fwset(REACH, 1.0), 'col fwface 0 1']
        for reach in steps(1.0):
            at = list(place)
            at[k] = far
            ops += ['col fwnew', fwset(AT, *at), raw(REACH, reach), 'col fwface 0 1']
    for v in SPECIAL:
        for k in range(3):
            at = [kcl_file.bits(x) for x in place]
            at[k] = v
            ops += ['col fwnew'] + [w for reach in (1.0, FLT_MAX, 0x7F800000, NAN) for w in (raw(AT, *at), 'col fwset a0 %x' % (reach if isinstance(reach, int) else kcl_file.bits(reach)), 'col fwface 0 1')]
        ops += ['col fwnew', fwset(AT, *place), raw(REACH, v), 'col fwface 0 1']
    # the lowest number there is behind it
    ops += ['col fwnew', raw(AT, 0x7F7FFFFF, 0, 0), raw(REACH, 0x7F800000), 'col fwface 0 1', raw(AT, 0x7F7FFFFE, 0, 0), 'col fwface 0 1', raw(AT, 0xFF7FFFFF, 0, 0), 'col fwface 0 1']
    return ops


def on_it(ask, number, faces):
    """The one he is on: whose and which it must be, that there is none yet, and that it is a wall. `ask`: the ops for each of `faces`, the last no wall."""
    ops = []
    for who in (number, number + 1):
        for face in (*range(faces), faces, -1):
            ops += ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0), raw(NUMBER, who), raw(FACE, face & ALL), *ask, *ask]
    return ops


def crowded(ask, along, other, stop):
    """The memory full, one before that, and with no free place though it isn't full. `along`, `other`: ops that put one among those he can go along, and the others."""
    cases = []
    fresh = ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0)]
    cases.append((NORMAL, ask + fresh + ['col fwfill 1 ff', other, other, other, 'col fwwalls'] + fresh + ['col fwfill 0 ff', along, 'col fwwalls'], None))
    cases.append((NORMAL, ask + fresh + ['col fwfill 0 100', along], 'fault@' + stop))
    for s, op in ((0, along), (1, other)):
        cases.append((NORMAL, ask + fresh + ['col fwfill %x 2' % s, 'col fwdry %x' % s, op], 'fault@' + stop))
    return cases


@test('collision_flat_face', sources=startup_run.SOURCES + ME)
def collision_flat_face(c):
    """0x001E98DC: drawn faces, still, turned and stretched; each of its choices; the one he is on; whose are left out; and the memory with no room."""
    r = random.Random(5071)
    cases = []
    for special in (0.0, 0.0, 0.03):
        ops, spoil = [], spoiler(r, special)
        for _ in range(12):
            made = Made(r, r.randint(4, 30), special)
            count = len(made.corners)
            ops += given(made.data)
            for i in (0, 1, 1):
                place = [r.uniform(-40, 40) for _ in range(3)]
                turn, stretch = turned(r) if i and r.random() < 0.7 else ONE, stretches(r) if i else [1.0] * 3
                if i:
                    ops += ['col turn 1 ' + words(*turn), 'col stretch 1 ' + words(*stretch), 'col fwfresh 1']
                ops += ['col %s %x ' % ('at' if i else 'place', i) + words(*place), 'col whose %x %x %x' % (i, r.choice((0x1F, 0x1F, 0, 4, 0x264)), r.randrange(3)), *in_list(i, r.randrange(6)), 'col fwnew',
                        raw(NUMBER, r.randrange(3)), raw(FACE, r.randint(1, count))]
                for _ in range(12):
                    n = r.randint(1, count)
                    near = [x if isinstance(x, float) else 0.0 for x in made.corners[n - 1]]
                    ops += looks(spoil([x + r.uniform(-1, 1) for x in moved(place, turn, stretch, near)]), *spoil([r.choice((0.5, 1.0, 3.0, 9.0))])) + ['col fwface %x %x' % (i, n)]
        cases.append((NORMAL, BOOT + ops, None))
    cases += [(NORMAL, BOOT + choices(), None), (NORMAL, BOOT + edges(), None)]
    data, _ = facing([(1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0)])
    ask = BOOT + given(data) + ['col whose 0 1f 20']
    faces = ['col fwface 0 %x' % k for k in (1, 2, 3)]
    left_out = [w for some in ('-', '20', '21', '1 2 20', '20 1 2', '1 2 3 4') for w in ('col fwskip ' + some, 'col fwface 0 1')]
    cases.append((NORMAL, ask + on_it(faces, 0x20, 4) + ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0)] + left_out, None))
    cases += crowded(ask + in_list(0, 0), 'col fwface 0 1', 'col fwface 0 3', '1e9cf0')
    cases.append((NORMAL, ask + ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0), 'col fwface 0 1 -'], 'fault@1e9b7c'))
    # the guard's question is answered no only while another thread makes the same thing; a shape is never null here; an index
    # is less than the count in the loop; and whether there is room was asked before a place was taken
    waive = [(0x001E9960, 'held'), (0x001E9980, 'held'), (0x001E9914, 'failed'), (0x001E9918, 'held'), (0x001E991C, 'failed'), (0x001E9BF8, 'held'), (0x001E9CD0, 'held')]
    startup_run.run(c, 'collision_flat_face', cases, waive=waive, functions=ONE_WALL[:2], start=BOOT)


def plain(i, kind, numbers, at=(0.0, 0.0, 0.0), flags=0):
    return 'col plain %x %x %x 0 1 ' % (i, kind, flags) + words(*WIDE, *at, *numbers)


SQUARE = (2.0, 2.0, 2.0, *ONE)


@test('collision_flat_shape', sources=startup_run.SOURCES + ME)
def collision_flat_shape(c):
    """0x001E9E40: drawn plain shapes of every kind; each of its choices; the one he is on; whose are left out; and the memory with no room."""
    r = random.Random(5072)
    cases = []
    for special in (0.0, 0.0, 0.04):
        ops, spoil = ['col bare'], spoiler(r, special)
        for _ in range(110):
            kind = r.choice((PLANE, PLANE, TURNED, BOX, BOX, BOX, CAPSULE, CAPSULE, BALL, POINT))
            shape = Plain(r, kind, [r.uniform(-9, 9) for _ in range(3)], 3.0)
            near = shape.near()
            if kind == BOX and r.random() < 0.6:   # one that stands upright
                angle = r.uniform(0, 6.3)
                shape.numbers[3:] = [math.cos(angle), 0.0, math.sin(angle), 0.0, 1.0, 0.0, -math.sin(angle), 0.0, math.cos(angle)]
            shape.numbers, shape.place = spoil(shape.numbers), spoil(shape.at)
            ops += [shape.op(2, WIDE, r.choice((0, 0, 3, 4, 4, 4, 1, 0x264, 0x204, 0x1F))), 'col as 2 %x 1 0 0' % r.randrange(3), *in_list(2, r.randrange(6)), 'col fwnew', raw(NUMBER, r.randrange(3)), raw(FACE, r.randrange(12)),
                    raw(NO_FOURS, r.random() < 0.1)]
            for _ in range(2):
                ops += looks(spoil([x + r.uniform(-1, 1) for x in near]), *spoil([r.choice((0.5, 1.0, 3.0))])) + ['col fwplain 2']
        cases.append((NORMAL, BOOT + ops, None))
    # a box from -1 to 1 and a place just as far off as he looks on each side, and numbers that do not compare
    ops = ['col bare', plain(2, BOX, SQUARE)]
    for k in range(3):
        for far in (2.0, -2.0):
            for v, reach in [(v, one) for v in steps(far) for one in steps(1.0)]:
                at = [kcl_file.bits(0.25)] * 3
                at[k] = v
                ops += ['col fwnew', raw(AT, *at), raw(REACH, reach), 'col fwplain 2']
        for v in SPECIAL:
            at = [kcl_file.bits(0.25)] * 3
            at[k] = v
            ops += ['col fwnew'] + [w for reach in (kcl_file.bits(1.0), FLT_MAX, 0x7F800000, NAN) for w in (raw(AT, *at), raw(REACH, reach), 'col fwplain 2')]
    ops += [w for v in SPECIAL for w in ('col fwnew', fwset(AT, 0.25, 0.25, 0.25), raw(REACH, v), 'col fwplain 2')]
    for k in range(3):   # the lowest number there is behind one of its sides, which are as far from the middle as nothing
        for v in (0x7F7FFFFF, 0x7F7FFFFE, 0xFF7FFFFF, 0xFF7FFFFE):
            ops += [plain(2, BOX, (1e-6, 1e-6, 1e-6, *ONE)), 'col fwnew', raw(AT, *(v if i == k else 0 for i in range(3))), raw(REACH, 0x7F800000), 'col fwplain 2']
    ops += [plain(2, BOX, (0.0, 0.0, 0.0, *ONE)), 'col fwnew', raw(AT, 0, 0, 0), raw(REACH, NAN), 'col fwplain 2']
    cases.append((NORMAL, BOOT + ops, None))
    # each kind and each list, and a box that leans: its sides pass from walls into what is none
    ops = ['col bare', plain(2, BOX, SQUARE)]
    for layer in range(6):
        ops += in_list(2, layer)
        for kind in (*range(0x20), 0x264, 0x244, 0x2E4, 0xF264, 0x263, 0x1E0) if layer == 1 else (0, 1, 3, 4):
            for shape in ((BOX, SQUARE), (TURNED, (2.0, 2.0, 2.0)), (CAPSULE, (0.0, -1.0, 0.0, 0.0, 1.0, 0.0, 1.0)), (PLANE, (1.0, 0.0, 0.0, 0.5))):
                for fours in (0, 1) if kind == 4 else (0,):
                    ops += [plain(2, *shape, flags=kind), 'col fwnew', raw(NO_FOURS, fours), *looks((0.25, 0.25, 0.25), 2.0), 'col fwplain 2']
        for up in [number(v) for b in (WALL_TOP, WALL_LOW, LEVEL, LEVEL | 0x80000000) for v in steps(b)] + [0.0, -1.0, 1.0, 0.5, -0.5]:
            across = math.sqrt(max(0.0, 1.0 - up * up))
            ops += [plain(2, PLANE, (across, up, 0.0, 0.0)), 'col fwnew', *looks((0.0, 0.0, 0.0), 2.0), 'col fwplain 2']
            ops += [plain(2, BOX, (2.0, 2.0, 2.0, up, -across, 0.0, across, up, 0.0, 0.0, 0.0, 1.0)), 'col fwnew', *looks((0.25, 0.25, 0.25), 2.0), 'col fwplain 2']
    # a turn that is as good as given: a box's own, its numbers as they are, so its sides lean to the last bit
    for v in [v for b in (WALL_TOP, WALL_LOW, LEVEL, LEVEL | 0x80000000) for v in steps(b)] + SPECIAL:
        up = [*map(kcl_file.bits, ONE)]
        for at in (3, 4):
            m = list(up)
            m[at] = v
            ops += ['col plain 2 8 0 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 2.0, 2.0, 2.0) + ' ' + ' '.join('%x' % x for x in m), 'col fwnew', *looks((0.25, 0.25, 0.25), 2.0), 'col fwplain 2']
    cases.append((NORMAL, BOOT + ops, None))
    # capsules and planes: every way they can point, of no length, along the axes they are turned from
    ops = ['col bare']
    ways = [(0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, -1.0), (0.0, 0.0, 0.0), (1e-4, -1.0, 0.0), (3e-4, -1.0, 0.0), (5e-4, -1.0, 0.0), (1e-30, 0.0, 0.0), (NAN, 0.0, 0.0)] + [tuple(unit([r.uniform(-1, 1) for _ in range(3)])) for _ in range(30)]
    for way in ways:
        end = way if NAN in way else [x * 2.0 for x in way]
        ops += [plain(2, CAPSULE, (0.0, 0.0, 0.0, *end, 0.5), flags=4), 'col fwnew', *looks((0.1, 0.1, 0.1), 3.0), 'col fwplain 2']
        for distance in (0.0, 1.0, -1.0):
            ops += [plain(2, PLANE, (*way, distance)), 'col fwnew', *looks((0.1, 0.1, 0.1), 3.0), 'col fwplain 2']
    cases.append((NORMAL, BOOT + ops, None))
    ask = BOOT + ['col bare', plain(2, BOX, SQUARE), 'col as 2 20 1 0 0']
    one = plain(2, PLANE, (1.0, 0.0, 0.0, 0.0))
    left_out = [w for some in ('-', '20', '21', '1 2 20', '20 1 2', '1 2 3 4') for w in ('col fwskip ' + some, 'col fwplain 2')]
    cases.append((NORMAL, ask + on_it(['col fwplain 2'], 0x20, 12) + ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0)] + left_out, None))
    level = plain(2, PLANE, (0.0, 1.0, 0.0, 0.0))
    ask = ask + in_list(2, 0)
    fresh = ['col fwnew', *looks((0.0, 0.0, 0.0), 1.0)]
    for fill, op, stop in (('1 ff', level, None), ('1 100', level, None), ('0 fe', one, None), ('0 ff', one, '1ea514'), ('0 100', one, '1ea514')):
        cases.append((NORMAL, ask + [op] + fresh + ['col fwfill ' + fill, 'col fwplain 2'] + ['col fwwalls'] * (stop is None), stop and 'fault@' + stop))
    for s, op in ((0, one), (1, level)):
        cases.append((NORMAL, ask + [op] + fresh + ['col fwfill %x 2' % s, 'col fwdry %x' % s, 'col fwplain 2'], 'fault@1ea514'))
    cases.append((NORMAL, ask + [one] + fresh + ['col fwplain 2 -'], 'fault@1ea43c'))
    # the kinds without triangles were turned away at the start, those left have some, and an index is less than the count; whether there is room was asked before
    waive = [(0x001E9E7C, 'failed'), (0x001E9E80, 'held'), (0x001E9E84, 'failed'), (0x001E9FA8, 'held'), (0x001EA258, 'held'), (0x001EA298, 'held'), (0x001EA29C, 'held'), (0x001EA4E0, 'held'), (0x001EA6D8, 'held')]
    startup_run.run(c, 'collision_flat_shape', cases, waive=waive, functions=ONE_WALL[2:], start=BOOT)


def crowd(r, first, n, kinds=(0, 0, 3, 4, 4, 1, 0x264, 0x1F)):
    """n colliders with every kind of plain shape close together about 0, 0, 0, most of them upright."""
    shapes, ops = [], []
    for i in range(first, first + n):
        kind = r.choice((PLANE, BALL, BOX, BOX, BOX, CAPSULE, TURNED, POINT))
        shape = Plain(r, kind, [r.uniform(-6, 6), r.uniform(-1, 1), r.uniform(-6, 6)], 1.9)
        if kind == CAPSULE and max(map(abs, shape.way)) < 0.01:   # one of no length is turned as the stack has it
            shape.numbers[4] += 1.0
        if kind == BOX and r.random() < 0.7:
            shape.numbers[3:] = list(ONE)
        shapes.append(shape)
        half = r.choice((0.9, 0.9, 1.9))   # a collider wider than 2 goes in its room's list, not in a square
        box = [x - half for x in shape.at] + [x + half for x in shape.at]
        ops += ['col bare', shape.op(i, r.choice((box, box, box, WIDE)), r.choice(kinds)), 'col as %x %x %x 0 0' % (i, r.randrange(4), r.random() < 0.9)]
        ops += put(r, i, r.choice((0, 0, 0, 1, NONE)), r.choice((0, 0, 1, 1, 2, 5)))
    return shapes, ops


def near(at, reach, layers=0xF, mask=0x1F, how=0):
    return 'col fwshapes %x %x %x ' % (how, layers, mask) + words(*at, reach)


def box_edges(ball, where):
    """A ball in its room's list or in a square, its box against the one about the place: each side to a step, and numbers that do not compare; and one with no shape."""
    small_box = (-0.5, -0.5, -0.5, 0.5, 0.5, 0.5)
    box = [kcl_file.bits(v) for v in small_box]
    ops = ['col link 0'] + ball(0, 0.0, where=where, box=small_box)
    ops += ball(1, 0.0, where=where, box=small_box) + ['col rooms']
    asks = [near((0.0, 0.0, 0.0), 1.0), near((0.0, 0.0, 0.0), 1.0, mask=2)]
    for k in range(6):
        for v in steps(1.0 if k < 3 else -1.0) + SPECIAL:
            edge = list(box)
            edge[k] = v
            ops += ['col plain 0 6 0 0 1 ' + ' '.join('%x' % x for x in edge) + ' ' + words(0.0, 0.0, 0.0, 0.5), *asks]
    ops += ['col plain 0 6 0 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.5)] + [near([v if i == k else 0.0 for i in range(3)], 1.0) for v in SPECIAL for k in range(3)] + [near((0.0, 0.0, 0.0), v) for v in SPECIAL]
    ops += [near([number(v) if i == k else 0.0 for i in range(3)], 1.0) for far in (1.5, -1.5) for v in steps(far) for k in range(3)] + ['col as 0 20 0 0 0', *asks]
    return ops


@test('collision_flat_shapes', sources=startup_run.SOURCES + ME)
def collision_flat_shapes(c):
    """0x004AAF44 in a room: the lists' order, the kinds, the shapes' boxes to the last bit, a list that is cut short meanwhile, and where it stops."""
    r = random.Random(5073)
    cases = []
    for _ in range(3):
        shapes, ops = crowd(r, 0, 26)
        ops = ['col link 0'] + ops + ['col rooms']
        for _ in range(50):
            at = r.choice(shapes).near() if r.random() < 0.8 else [r.uniform(-9, 9) for _ in range(3)]
            ops.append(near(at, r.choice((0.3, 1.0, 1.0, 3.0, 12.0)), r.choice((0xF, 0xF, 0x3F, 1, 0x22, 0, 0xFFFFFFC0)), r.choice((0x1F, 0x1F, 8, ALL, 0))))
        cases.append((NORMAL, ROOM + ops, None))
    ball = lambda i, x, layer=1, room=0, where='cell', box=WIDE: ['col bare', 'col plain %x 6 0 0 1 ' % i + words(*box, x, 0.0, 0.0, 0.5), 'col as %x %x 1 0 0' % (i, 0x20 + i), 'col room %x %x' % (i, room), 'col %s %x %x' % (where, i, layer)]
    for where in ('last', 'cell'):
        cases.append((NORMAL, ROOM + box_edges(ball, where), None))
    two = ['col link 0', 'col bare', 'col plain 0 6 0 0 1 ' + words(0.4, -0.5, 0.4, 1.4, 0.5, 1.4, 0.9, 0.0, 0.9, 0.5), 'col as 0 20 1 0 0', 'col room 0 0', 'col cell 0 1', 'col rooms']
    cases.append((NORMAL, ROOM + two + [near((1.0, 0.0, 1.0), 1.0, how=SHORT)], 'fault@4ab088'))
    row = ['col link 0'] + [w for i in range(4) for w in ball(i, 0.1 * i, 4, 0, 'last')] + ['col rooms']
    cases.append((NORMAL, ROOM + row + [near((0.0, 0.0, 0.0), 1.0, 0x10, how=SHORT * n) for n in (1, 3)], None))   # past the squares nothing asks how many there are
    for gone, at in (('mgr', '4ab088'), ('map', '4a9818'), ('stage', '4a981c')):
        cases.append((NORMAL, ROOM + ['col gone ' + gone, near((0.0, 0.0, 0.0), 1.0, layers=1)], 'fault@' + at))
    # the guard's question is answered no only while another thread makes the same thing; a layer is less than 6; there is one square at least, and each that is asked for is there
    waive = [(0x004AAFA8, 'held'), (0x004AB05C, 'held')] + [(at, 'failed') for at in (0x004AB1D4, 0x004AB1D8, 0x004AB1DC, 0x004AB1E4)]
    startup_run.run(c, 'collision_flat_shapes', cases, waive=waive, functions=SHAPES, start=ROOM)


def upright(i, x, z, angle, layer=1, kind=0, room=0, where='cell', scale=1.0):
    """The collider i: an upright wall of a file with one face, turned about the way up."""
    s, k = math.sin(angle), math.cos(angle)
    return ['col moved Actor/NotThere.kcl', 'col file %x r' % i, 'col turn %x ' % i + words(k, -0.0, s, 0.0, 1.0, 0.0, -s, 0.0, k), 'col stretch %x ' % i + words(scale, scale, scale), 'col at %x ' % i + words(x, 0.0, z),
            'col update %x' % i, 'col bounds %x ' % i + words(*WIDE), 'col whose %x %x %x' % (i, kind, 0x20 + i), 'col as %x %x 1 0 0' % (i, 0x20 + i), 'col room %x %x' % (i, room), 'col %s %x %x' % (where, i, layer)]


def standing():
    """A file of two upright faces, both sides of one wall 2 long and 2 high, and a level one."""
    corners = [(0.0, 0.0, 0.0), (0.0, 2.0, 2.0)]
    normals, rows = [], []
    for i, three in enumerate(((corners[0], (0.0, 2.0, 0.0), (0.0, 0.0, 2.0)), (corners[1], (0.0, 0.0, 2.0), (0.0, 2.0, 0.0)), (corners[0], (0.0, 0.0, 2.0), (2.0, 0.0, 0.0)))):
        height, *ways = face_of(*three)
        rows.append((height, (0, 1, 0)[i], *range(len(normals), len(normals) + 4), 0))
        normals += ways
    return kcl_file.build(corners, normals, rows, cells=kcl_file.cells([0], [[1, 2, 3]]), cubes=kcl_file.cubes_of((-4.0, -4.0, -4.0), 4, (0, 0, 0)))


def on_wall(collider, who, face, place, along, out, found=1, on=True):
    """He is flat on the face of a collider: found once, as the search for a wall does."""
    return ['col fwnew', *looks(place, 1.0), raw(NUMBER, who), raw(FACE, face)] + ['col fwface %x %x' % (collider, face)] * on + [fwset(PLACE, *place), fwset(ALONG, *along), fwset(OUT, *out), raw(FOUND, found)]


def ahead(far, says=((1.0, 1.0, 0.0, 0.0),), corner=0):
    return 'col fwahead %x ' % corner + words(far, *(x for s in says for x in s))


def said(r, n):
    return [(r.uniform(0.0, 2.0), *unit([r.uniform(-1, 1), r.uniform(-0.2, 0.2), r.uniform(-1, 1)])) for _ in range(n)]


@test('collision_flat_ahead', sources=startup_run.SOURCES + ME)
def collision_flat_ahead(c):
    """0x001E9098 in a room: where he looks and what is there, both ways, the wall he is on found anew or gone, what comes of the stretches, and where it stops."""
    r = random.Random(5074)
    ops = ['col link 0', 'col read ' + standing().hex()]
    for i, (x, z, angle, layer, kind) in enumerate(((0.0, 0.0, 0.0, 1, 0x1F), (0.0, 2.0, 0.6, 1, 3), (0.0, -1.7, -0.6, 0, 0x1F), (1.0, 1.0, 1.5, 2, 4), (0.5, 0.0, 3.1, 3, 0x264), (0.3, 0.3, 0.2, 4, 0), (0.0, 1.0, 0.1, 1, 7))):
        ops += upright(i, x, z, angle, layer, kind)
    _, plains = crowd(r, 7, 10)
    there = ops + plains + ['col rooms']
    place, along, out = (0.0, 1.0, 1.0), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0)
    wall = on_wall(0, 0x20, 1, place, along, out)
    asks = []
    for far in (3.0, -3.0, 1.0, -0.25, 0.0, *SPECIAL):
        asks += wall + ['col fwahead 0 ' + words(far, *said(r, 1)[0]), 'col fwwalls']
    for _ in range(40):
        n = r.randint(0, 6)
        turn = r.uniform(0, 6.3)
        at = [r.uniform(-0.5, 0.5), r.uniform(0, 2), r.uniform(-1, 3)]
        i, face = r.randrange(7), r.choice((1, 2))
        asks += on_wall(i, 0x20 + i, face, at, (math.sin(turn), 0.0, math.cos(turn)), (math.cos(turn), 0.0, -math.sin(turn))) + [ahead(r.choice((3.0, -3.0)), said(r, n)), ahead(r.uniform(-2, 2), said(r, n))]
    # what comes of the stretches: none, more than there are kept, of no length, against each other, just long enough, and numbers that do not compare
    least = 0x3A83126F
    says = [[], said(r, 0x20), [(0.0, 1.0, 0.0, 0.0)], [(1.0, 1.0, 0.0, 0.0), (1.0, -1.0, 0.0, 0.0)], [(-1.0, 1.0, 0.0, 0.0)], [(2.0, 0.0, 0.0, 0.5), (1.0, 0.0, 0.0, -0.99)]]
    says += [[(1.0, v, 0.0, 0.0)] for v in steps(least) + SPECIAL] + [[(v, 1.0, 0.0, 0.0), (1.0, 0.0, 0.0, 1.0)] for v in SPECIAL]
    for s in says:
        asks += wall + ['col fwahead 0 ' + words(3.0) + ''.join(' %x' % (x if isinstance(x, int) else kcl_file.bits(x)) for one in s for x in one)]
    # past a corner; not found; on none; on one whose number or face is another's by then
    corners = [fwset(0x3B88, 1.0, 2.0, 3.0), fwset(0x3B94, 4.0, 5.0, 6.0)]
    for corner in (1, 0xFFFFFFFF, 0):
        for found in (0, 1, 2):
            for on in (True, False):
                asks += on_wall(0, 0x20, 1, place, along, out, found, on) + corners + ['col fwahead %x ' % corner + words(v) for v in ((3.0, -3.0, 0.0, 0x80000000, NAN) if corner else (3.0,))]
    asks += ['col fwnew', *looks(place, 1.0), 'col fwface 0 3', 'col fwon 1 0', fwset(PLACE, *place), fwset(ALONG, *along), fwset(OUT, *out), raw(FOUND, 1), ahead(3.0)]   # on one he can't go along
    gone = ['col whose 0 1f 99'], ['col whose 0 1f 21'], ['col as 0 20 0 0 0']
    for change in gone:
        asks += wall + change + [ahead(3.0), 'col whose 0 1f 20', 'col as 0 20 1 0 0']
    asks += wall + [fwset(PLACE, 30.0, 0.0, 0.0), ahead(3.0)]   # he is far from it by then
    asks += wall + ['col fwskip 20', ahead(3.0), 'col fwskip -'] + wall + ['col fwskip 21', ahead(3.0), 'col fwskip -']
    for v in SPECIAL:   # where he is, and which way he goes, in numbers that do not compare
        for at, k in [(a, k) for a in (PLACE, ALONG, OUT) for k in range(3)]:
            asks += wall + [raw(at + 4 * k, v), ahead(3.0)]
    cases = [(NORMAL, ROOM + there + asks, None)]
    cases.append((NORMAL, ROOM + there + wall + ['col fwgone', ahead(3.0)], 'fault@1e9154'))
    cases.append((NORMAL, ROOM + there + wall + ['col gone mgr', ahead(3.0)], 'fault@4aae5c'))
    # an index is less than the count that ends its loop, so what an index past it gives never comes; and there are never fewer stretches than none, for they
    # start at none and are only added to
    waive = [(at, 'failed') for at in (0x001E9448, 0x001E9450, 0x001E9464, 0x001E946C, 0x001E957C, 0x001E9588, 0x001E95B8, 0x001E95C0, 0x001E9630, 0x001E963C, 0x001E966C, 0x001E9674, 0x001E96E0, 0x001E9724, 0x001E9728,
                                       0x001E9734)]
    waive += [(at, 'held') for at in (0x001E944C, 0x001E9468, 0x001E9480, 0x001E9490, 0x001E9580, 0x001E95BC, 0x001E9634, 0x001E9670, 0x001E9730, 0x001E96CC, 0x001E9718)]
    startup_run.run(c, 'collision_flat_ahead', cases, waive=waive, functions=AHEAD, start=ROOM)


def in_rooms(c, name, part):
    """At the walls of a room of one of the player's stages with its own collision files, some turned and stretched, and plain shapes among them: on a wall, looking along it both ways."""
    r = random.Random('flat %s %d' % (name, part))
    files, top = files_of(name), 90.0 * (name == 'ice') + 6.0
    ops, places, first = ['col link 0'], [], files[0][1]
    for i, (path, faces) in enumerate(files):
        room = i == 0 or path.endswith('03.kcl')
        if room:
            place, turn, stretch = [0.0] * 3, ONE, [1.0] * 3
        else:
            angle = r.uniform(0, 6.3)
            place, stretch = [v + r.uniform(-1, 1) for v in first.floor(r, top)], stretches(r)
            turn = turned(r) if r.random() < 0.3 else [math.cos(angle), 0.0, math.sin(angle), 0.0, 1.0, 0.0, -math.sin(angle), 0.0, math.cos(angle)]
        places.append((i, faces, place, turn, stretch))
        ops += ['col %s %s' % ('still' if room else 'moved', path)] + ['col turn %x ' % i + words(*turn), 'col stretch %x ' % i + words(*stretch)] * (not room)
        ops += ['col %s %x ' % ('place' if room else 'at', i) + words(*place), 'col update %x' % i, 'col whose %x 1f %x' % (i, i + 1), 'col as %x %x 1 0 0' % (i, i + 1)]
        ops += ['col room %x 0' % i, 'col last %x 0' % i] if i == 0 else put(r, i, r.choice((0, NONE)), r.choice((0, 1, 2, 3)))
    ops += crowd(r, len(files), 6)[1] + ['col rooms']
    walls = []
    for i, faces, place, turn, stretch in places:
        for n in range(1, faces.count + 1):
            height, corner, *ways, kind = struct.unpack_from('<f6H', faces.data, faces.places[2] + 16 * n)
            normal, one, two, last = (faces.triple(1, w) for w in ways)
            if abs(normal[1]) < 0.3 and (kind & 0x1F) in (0, 3, 4) and (i or faces.triple(0, corner)[1] < top):
                sides = [cross(two, normal), cross(normal, one)]   # from its corner to the other two
                far = [sum(a * b for a, b in zip(side, last)) for side in sides]
                if min(map(abs, far)) > 1e-3:
                    walls.append((i, n, kind & 0x1F, faces.triple(0, corner), normal, [[height / f * x for x in side] for side, f in zip(sides, far)]))
    by_file = [[w for w in walls if w[0] == i and (w[2] == 4) == fours] for i in range(len(files)) for fours in (False, False, False, True)]
    by_file = [w for w in by_file if w]
    for _ in range(45):
        i, n, _, corner, normal, sides = r.choice(r.choice(by_file))
        _, _, place, turn, stretch = places[i]
        u, v = r.uniform(0.05, 0.9), r.uniform(0.05, 0.95)
        at = moved(place, turn, stretch, [x + u * (v * a + (1 - v) * b) for x, a, b in zip(corner, *sides)])
        out = unit(moved([0.0] * 3, turn, [1.0] * 3, normal))
        along = unit(cross([0.0, 1.0, 0.0], out))
        says = said(r, r.randint(0, 3))
        ops += on_wall(i, i + 1, n, at, along, out) + [ahead(r.choice((3.0, 3.0, 1.0)), says)]
        ops += on_wall(i, i + 1, n, at, along, out) + [raw(NO_FOURS, r.random() < 0.3), ahead(-3.0, says)]
    archive = STAGES[name][0]
    startup_run.run(c, 'collision_flat_%s_%d' % (name, part), [(NORMAL, START + ['brec 2 %s.szs' % archive, 'col on'] + stage(archive) + ops, None)], functions=(), start=ROOM)


for _name in STAGES:
    for _part in range(2):
        def _run(c, v=(_name, _part)):
            in_rooms(c, *v)
        _run.__doc__ = "At the walls of %s, drawn." % STAGES[_name][0]
        test('collision_flat_%s_%d' % (_name, _part), sources=startup_run.SOURCES + ME)(_run)
