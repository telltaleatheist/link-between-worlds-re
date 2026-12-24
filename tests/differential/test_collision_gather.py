"""The faces gathered around someone once (src/game/collision/gathered.cpp; docs/collision.md, "The faces gathered"), against the original in
Unicorn: in every collision file the player has and in made-up ones, still, moved, turned and stretched, for one ball and for several; the
box that leaves a shape out, to the last bit; the squares about a place; the whole walk through a room of one of the player's stages; and
the lines and balls asked with what was gathered and without it."""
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
from test_collision import ICE, ONE, WATER, turned, words  # noqa: E402
from test_collision_ball import Balls, asked, push  # noqa: E402
from test_collision_line import BOOT, asked as line_asked, given, line, moved  # noqa: E402
from test_collision_shapes import BALL, BOX, ROOM, START, WIDE, Plain, crowd, groups, put, stage  # noqa: E402
from test_collision_tree import ALL, DIRECTIONS, HEIGHT, NAN, NORMAL, PARTS, SPECIAL, Made, face_of, flat, in_files  # noqa: E402

ME = ['tests/differential/test_collision_gather.py', 'tests/differential/test_collision_ball.py', 'tests/differential/test_collision_line.py',
      'tests/differential/test_collision_shapes.py', 'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py',
      'tests/objects/kcl_file.py', 'tools/szs_reader.py']
# The functions without the words that stand between their instructions.
FUNCTIONS = [(0x0042E7F4, 0xD0), (0x004ED9F4, 0xBC), (0x004A8334, 0x228), (0x004A8564, 0xAC), (0x004A8930, 0x2C4)]
PUSH, TOLD, GATHERED, STEEP, NO_START, NO_END = 1, 2, 4, 8, 0x20, 0x40
# The same for the walk: the guard's question is answered no only while another thread makes the same thing; a layer is less than 6; the squares
# about a place are one at least (0x004A8930 puts its own in first), and each that is asked for is one of those there are.
WALK_WAIVE = [(0x4A8364, 'held'), (0x4A84A4, 'held'), (0x4A84B8, 'held'), (0x4A84CC, 'held')] + [(at, 'failed') for at in (0x4A83E8, 0x4A83EC, 0x4A83F0, 0x4A83F8,
                                                                                                                         0x4A84B4, 0x4A84BC, 0x4A84C4, 0x4A84C8)]
# What the functions' own code and its callee's rule out: a square's number from 0x00581A18 is one of the 676, so each that is put in is too.
SQUARES_WAIVE = [(at, 'failed') for at in (0x4A8960, 0x4A8968, 0x4A89A4, 0x4A89AC, 0x4A89E4, 0x4A89EC, 0x4A8A20, 0x4A8A28, 0x4A8A50, 0x4A8A58, 0x4A8A90, 0x4A8A98, 0x4A8AD4,
                                           0x4A8AD8, 0x4A8B14, 0x4A8B18, 0x4A8B54, 0x4A8B58, 0x4A8B8C, 0x4A8B94, 0x4A8BD4, 0x4A8BD8)]


def gather(i, how, group, count=None):
    return 'col gather %x %x %x ' % (i, how, len(group) if count is None else count & 0xFFFFFFFF) + ' '.join(w for g in group for w in g)


def fit(i, how, at, half, group):
    return 'col fit %x %x ' % (i, how) + words(*at, half) + ' %x ' % len(group) + ' '.join(w for g in group for w in g)


def around(how, layers, number, group):
    return 'col around %x %x %x ' % (how, layers, number) + ' '.join(group)


def drawn_balls(faces, r, n, out, special=0.0):
    """n balls at the faces of a file, in the world; `out` brings a place of the file there."""
    spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
    group = []
    for start, end, radius in (faces.ball(r) for _ in range(n)):
        offset = [0.0, radius, 0.0] if r.random() < 0.5 else [0.0] * 3
        start, end = ([v - o for v, o in zip(out(p), offset)] for p in (start, end))
        reach = radius * r.choice((1.0, 1.0, 2.0, 8.0))
        numbers = spoil([*start, *end, r.choice((0.0, r.random())), reach, *offset])
        group.append(asked(numbers[:3], numbers[3:6], numbers[7], numbers[6], numbers[8:], r.choice((ALL, ALL, ALL, 1, 0x22, r.getrandbits(32)))))
    return group


def small():
    """A file of one face a unit long, small enough that its shape is put in a square."""
    height, *ways = face_of((0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0))
    return kcl_file.build([(0.0, 0.0, 0.0)], ways, [(height, 0, 0, 1, 2, 3, 0)], cells=kcl_file.cells([0], [[1]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))


def around_file(r, data, rounds, special=0.0):
    """Faces gathered in a file that stands still and in it turned and stretched, for one ball and for several; then balls and lines at the same
    places, asked with what was gathered and without it."""
    faces, ops = Balls(data), []
    for i in (0, 1):
        for _ in range(rounds):
            place = [r.uniform(-40, 40) for _ in range(3)] if r.random() < 0.7 else [0.0] * 3
            turn = turned(r) if i and r.random() < 0.8 else ONE
            stretch = [1.0] * 3 if not i or r.random() < 0.5 else r.choice(([r.uniform(0.3, 3) for _ in range(3)], [2.0] * 3, [1.0, -1.0, 1.0]))
            if i:
                ops += ['col turn 1 ' + words(*turn), 'col stretch 1 ' + words(*stretch)]
            ops += ['col %s %x ' % ('at' if i else 'place', i) + words(*place), 'col was %x ' % i + words(*place), 'col forget %x' % i]
            out = lambda v: moved(place, turn, stretch, v)
            for count in (1, 1, r.choice((2, 3, 6))):
                group = drawn_balls(faces, r, count, out, special)
                ops.append(gather(i, r.choice((0, STEEP)), group))
                near = group[r.randrange(len(group))]
                other = drawn_balls(faces, r, 1, out, special)[0]
                for how in (PUSH | TOLD | STEEP | GATHERED, PUSH | TOLD | STEEP, PUSH | GATHERED):
                    ops.append(push(i, how, [near, other]))
                ends = [line_asked(*(out(p) for p in faces.line(r))) for _ in range(2)]
                ops += [line(i, PUSH | TOLD | GATHERED, ends), line(i, PUSH | TOLD, ends)]
    return ops


# A shape whose box is from 0, 0, 0 to 8, 0, 8.
def at_box(at, half, length, how=0):
    return fit(0, how, at, half, [asked([1.0, 1.0, 1.0], [1.0, -1.0, 1.0], 2.0, length)])


def boxes():
    """The box of the ball against the shape's: just reaching each side and a step short of it, and numbers that do not compare."""
    ops = ['col forget 0']
    near = lambda v: struct.unpack('<f', struct.pack('<I', v))[0]
    low, high, step = (0.0, 0.0, 0.0), (8.0, 0.0, 8.0), near(0x35800000)
    for k in range(3):
        for side, sign in ((low, -1.0), (high, 1.0)):
            for more in (0.0, step, -step):
                at = [1.0, 0.0, 1.0]
                at[k] = side[k] + sign * (1.0 + more)
                ops += [at_box(at, 0.75, 0.25), at_box(at, 1.0, 0.0), at_box(at, 0.0, 1.0), 'col forget 0']
    for v in SPECIAL:
        for k in range(3):
            at = [1.0, 0.0, 1.0]
            at[k] = v
            ops += [at_box(at, 1.0, 0.0), 'col forget 0']
        ops += [at_box([1.0, 0.0, 1.0], v, 0.0), 'col forget 0', at_box([1.0, 0.0, 1.0], 1.0, v), 'col forget 0']
        # one number of the shape's box alone, which is what tells the sense of each compare
        for k in range(6):
            edges = list(low + high)
            edges[k] = v
            ops += ['col bounds 0 ' + words(*edges), at_box([1.0, 0.0, 1.0], 1.0, 0.0), 'col forget 0']
    return ops + ['col bounds 0 ' + words(*low, *high)]


def cells():
    """Places two apart, about and past a room whose middle is near the world's: one in each of its squares."""
    return [words(-79.0 + 2 * x, 0.0, -79.0 + 2 * z) for z in range(80) for x in range(80)]


@test('collision_gather', sources=startup_run.SOURCES + ME)
def collision_gather(c):
    """Made-up files; one ball, several, none; more faces than there is room for; each compare of the box; the squares about every square of a
    room; and where it stops."""
    r = random.Random(468)
    cases = []
    for special in (0.0, 0.0, 0.03):
        ops = []
        for k in range(4):
            made = Made(r, r.randint(4, 30), special, r.randint(2, 5), r.choice(((1, 0, 1), (0, 0, 0), (1, 1, 1))), r.randint(0, 2), 10)
            ops += given(made.data) + ['col fissures %x' % (k & 1)]
            try:
                ops += around_file(r, made.data, 1, special)
            except (ValueError, OverflowError, ZeroDivisionError):   # a ball at a face with a number that isn't one
                continue
        cases.append((NORMAL, BOOT + ops, None))
    # as many faces as there is room for, and more; and a count of balls that is no number of them
    long = given(flat(kcl_file.cells([0], [list(range(1, 601))]), 600))
    one, other = asked([1.0, 0.5, 2.0], [1.0, -0.5, 2.0], 2.0), asked([3.0, 0.5, 2.0], [3.0, -0.5, 2.0], 2.0)
    ops = long + ['col forget 0', gather(0, 0, [one]), gather(0, 0, [one, other]), gather(0, 0, [], 0), gather(0, 0, [], -1), gather(0, 0, [other, one, other])]
    ops += given(flat()) + ['col forget 0', gather(0, 0, [one]), gather(0, 0, [asked([50.0, 0.5, 2.0], [50.0, -0.5, 2.0], 2.0)]), gather(0, 0, [], 0)]
    cases.append((NORMAL, BOOT + ops + ['col box 0'] + boxes() + ['col bare', fit(2, 0, [1.0, 0.0, 1.0], 1.0, [one])], None))
    cases.append((NORMAL, BOOT + given(flat()) + ['col forget 0', gather(0, NO_END, [one])], 'fault@115c54'))
    startup_run.run(c, 'collision_gather', cases, functions=FUNCTIONS[:2], start=BOOT)
    squares = ['col link 0'] + ['col about 0 0 ' + at for at in cells()]
    squares += ['col about %x %x ' % (layer, count) + at for layer in (1, 5, 6, 0xFFFFFFFF) for count in (0, 4, 8, 9)
                for at in (words(-999.0, 0.0, -999.0), words(0.0, 0.0, 0.0), words(999.0, 0.0, -999.0), words(-999.0, 0.0, 999.0), words(999.0, 0.0, 999.0), words(1e9, 0.0, -1e9),
                           words(float("nan"), 0.0, float("nan")))]
    stops = [(NORMAL, ROOM + ['col gone ' + gone, 'col about 0 0 ' + words(0.0, 0.0, 0.0)], 'fault@' + at) for gone, at in (('map', '4a894c'), ('stage', '4a8950'))]
    startup_run.run(c, 'collision_gather_squares', [(NORMAL, ROOM + squares, None)] + stops, waive=SQUARES_WAIVE, functions=FUNCTIONS[4:], start=ROOM)


@test('collision_gather_world', sources=startup_run.SOURCES + ME)
def collision_gather_world(c):
    """0x004A8564 in a room of two of the player's stages, with their own collision files still and turned, plain shapes among them, some off or the
    asker's own: every shape's faces after it, and lines and balls asked with them and without."""
    import szs_reader
    r = random.Random(4680)
    dump = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    cases = []
    for name, archive, paths in (('DungeonWater1', 'DungeonWater1.szs', WATER), ('DungeonIce1', 'DungeonIce1.szs', ICE)):
        files = szs_reader.Sarc(szs_reader.yaz0_decompress(dump.read('Archive/' + archive)))
        for _ in range(2):
            ops, places = ['col link 0'], []
            for i, path in enumerate(paths):
                place, turn = [r.uniform(-6, 6), r.uniform(-1, 1), r.uniform(-6, 6)], turned(r) if i & 1 else ONE
                places.append((Balls(bytes(files.read(files.find('World/' + path)))), place, turn))
                ops += ['col %s %s' % ('moved' if i & 1 else 'still', path)] + ['col turn %x ' % i + words(*turn)] * (i & 1)
                ops += ['col %s %x ' % ('at' if i & 1 else 'place', i) + words(*place), 'col update %x' % i,
                        'col as %x %x %x %x 0' % (i, i + 1, r.random() < 0.85, i)] + put(r, i, r.choice((0, 0, 0xFFFF)), r.choice((0, 0, 1, 1, 2, 5)))
            shapes, more = crowd(r, len(paths), 6)
            ops += more + ['col rooms']
            # one from a file in a square, and balls about where it and the plain ones are
            tiny = len(paths) + 6
            ops.append('col read ' + small().hex())   # one file for both: the harness keeps the bytes of the last read alone
            for i in (tiny, tiny + 1):
                ops += ['col still ' + paths[0], 'col file %x r' % i, 'col place %x ' % i + words(0.0, 0.0, 0.0), 'col box %x' % i,
                        'col as %x 20 1 0 0' % i, 'col room %x 0' % i, 'col cell %x 1' % i]
            for _ in range(6):
                at = [r.uniform(-1, 2), r.uniform(-0.5, 0.5), r.uniform(-1, 2)]
                ops += ['col forget %x' % i for i in [*range(len(paths)), tiny, tiny + 1]]
                ops.append(around(0, r.choice((0xFF, 2, 0x22, 0x3D)), r.choice((0, 0x20)), asked([at[0], at[1] + 0.4, at[2]], at, 0.75)))
                ops += ['col whole %x' % i for i in [*range(len(paths)), tiny, tiny + 1]]
            for _ in range(8):
                faces, place, turn = r.choice(places)
                out = lambda v: [p + sum(turn[3 * a + k] * v[k] for k in range(3)) for a, p in enumerate(place)]
                group = drawn_balls(faces, r, 1, out)[0]
                ops += ['col forget %x' % i for i in range(len(paths))]
                ops.append(around(0, r.choice((0xFF, 0xFF, 3, 0x22, 1, 0, 0xFFFFFFFF)), r.choice((0, 1, 2, 9)), group))
                ops += ['col whole %x' % i for i in range(len(paths))]
                ends = groups([line_asked(*(out(p) for p in faces.line(r))) for _ in range(3)])
                ops += ['col world %x 3f 0 ' % (PUSH | TOLD | GATHERED) + ends, 'col world %x 3f 0 ' % (PUSH | TOLD) + ends]
                for i in range(len(paths)):
                    ops += [push(i, PUSH | TOLD | STEEP | GATHERED, [group]), push(i, PUSH | TOLD | STEEP, [group])]
            cases.append((NORMAL, START + ['brec 2 ' + archive, 'col on'] + stage(name) + ops, None))
    ball = asked([1.0, 0.5, 1.0], [1.0, -0.5, 1.0], 1.0)
    for gone, at in (('mgr', '4a83c0'), ('map', '4a894c'), ('stage', '4a8950')):
        cases.append((NORMAL, ROOM + ['col gone ' + gone, around(0, 1, 0, ball)], 'fault@' + at))
    cases.append((NORMAL, ROOM + [around(NO_END, 1, 0, ball)], 'fault@115c58'))
    cases.append((NORMAL, ROOM + [around(NO_START, 1, 0, ball)], 'fault@115c58'))
    # no list asked: nothing is read through the object that isn't there
    cases.append((NORMAL, ROOM + ['col gone mgr', around(0, 0, 0, ball)], None))
    startup_run.run(c, 'collision_gather_world', cases, waive=WALK_WAIVE, functions=FUNCTIONS[2:4], start=ROOM)


def gather_in_file(r, data):
    return around_file(r, data, 1) if Balls(data).count > 0 else []


def _register(part):
    @test('collision_gather_files_%d' % part, sources=startup_run.SOURCES + ME)
    def files(c):
        in_files(c, part, 'collision_gather_files', lambda r, data: ['col file 1 r'] + gather_in_file(r, data), BOOT)


# Every collision file in the player's archives, the archives in as many parts.
for _part in range(PARTS):
    _register(_part)
