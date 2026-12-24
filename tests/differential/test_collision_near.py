"""The faces near a place, told one by one (src/game/collision/near_faces.cpp; docs/collision.md, "Faces near a place"), and the faces gathered in one
room, against the original in Unicorn: a face brought out of its file, turned and stretched; one collider asked in each of its ways, each choice to the last
bit; the whole walk through a room with the lists it goes through; and the rooms of two of the player's stages with their own collision files. Compared: every
face told, in order, with the collider it is of and every byte that is said of it (tests/objects/collision_near.py)."""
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
import test_actor_life  # noqa: E402
from check import test  # noqa: E402
from test_collision import ONE, turned, words  # noqa: E402
from test_collision_ball import asked  # noqa: E402
from test_collision_gather import NO_END, NO_START, gather, small  # noqa: E402
from test_collision_line import BOOT, FAR, Faces, given, moved  # noqa: E402
from test_collision_rooms import STAGES, files_of  # noqa: E402
from test_collision_shapes import BALL, ROOM, START, WIDE, crowd, put, stage  # noqa: E402
from test_collision_tree import ALL, DIRECTIONS, HEIGHT, NAN, NORMAL, SPECIAL, Made, flat  # noqa: E402

ME = ['tests/differential/test_collision_near.py', 'tests/differential/test_collision_gather.py', 'tests/differential/test_collision_ball.py',
      'tests/differential/test_collision_line.py', 'tests/differential/test_collision_rooms.py', 'tests/differential/test_collision_moved.py', 'tests/differential/test_collision_shapes.py',
      'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py', 'tests/differential/test_actor_life.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
# The functions without the words that stand between their instructions.
FACE = [(0x00434F68, 0x394), (0x004342CC, 0x144), (0x00434418, 0x138), (0x004A9B88, 0x50), (0x005706B0, 0xC)]
OF = [(0x004A9178, 0x388), (0x0042E8C8, 0xBC)]
WALK = [(0x004AAD4C, 0x1EC)]
IN_ROOM = [(0x004AA9FC, 0x28C), (0x004AACA0, 0xAC)]
# What the functions' own code rules out. That the shape is turned or stretched is asked again for each direction, and was so at the start.
FACE_DEAD = [(at, 'held') for at in (0x00434FF4, 0x0043504C, 0x004350B0, 0x00435114)] + [
    (at + n, 'run') for at in (0x00435010, 0x00435074, 0x004350D8, 0x0043513C) for n in range(0, 0x18, 4)]   # so its copy of the direction as it is never runs
# The guard's question is answered no only while another thread makes the same thing; a layer is less than 6; the squares about a place are one at least, and each that is
# asked for is one of those there are.
WALK_WAIVE = [(0x004AADB8, 'held'), (0x004AAE30, 'held'), (0x004AAEBC, 'failed'), (0x004AAEC8, 'failed')]
# The same; and a room's address is not null; nothing that is asked while faces are gathered takes a square away.
ROOM_WAIVE = [(at, 'held') for at in (0x004AAA98, 0x004AAAF4, 0x004AABE4, 0x004AABF8, 0x004AAC0C)] + [
    (at, 'failed') for at in (0x004AAB3C, 0x004AAB44, 0x004AAB48, 0x004AAB54, 0x004AABF4, 0x004AABFC, 0x004AAC04, 0x004AAC08)]
SET, ENOUGH, NO_MORE, SHORT, TOOK, STOP, AT, CAMERA = 1, 2, 0x10, 0x20, 0x40, 0x80, 0x100, 0x10
NONE = 0xFFFF


def number(v):
    return struct.unpack('<f', struct.pack('<I', v))[0]


def steps(v):
    """A number and the next to it on both sides."""
    return [kcl_file.bits(v) + d for d in (-1, 0, 1)]


def near(place, reach, radius=None, layers=0x3F, mask=ALL, gathered=0, how=0):
    return 'col nearby %x %x %x %x ' % (how, layers, mask, gathered) + words(*place, reach, reach if radius is None else radius)


def of(i, place, reach, radius=None, mask=ALL, gathered=0, how=0):
    return 'col of %x %x %x %x ' % (i, how, mask, gathered) + words(*place, reach, reach if radius is None else radius)


def in_room(how, layers, who, room, group, at=(0.0, 0.0, 0.0), half=1.0, count=None):
    return 'col inroom %x %x %x %x %x ' % (how, layers, who, room, len(group) if count is None else count) + words(*at, half) + ' ' + ' '.join(w for g in group for w in g)


def drawn_stretch(r):
    return r.choice(([1.0] * 3, [2.0] * 3, [r.uniform(0.3, 3) for _ in range(3)], [r.uniform(0.3, 3) for _ in range(3)], [1.0, -1.0, 1.0]))


@test('collision_near_face', sources=startup_run.SOURCES + ME)
def collision_near_face(c):
    """A face as it is told, of a shape that stands still, one that can be moved but isn't, one turned, stretched and both, and with matrices that are not yet made
    anew; a place and a length in the file's space; and who asks for the face when there is none."""
    r = random.Random(500)
    cases = []
    for special in (0.0, 0.0, 0.05):
        ops = []
        for _ in range(8):
            made = Made(r, r.randint(3, 12), special)
            count = len(made.corners)
            spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
            faces = lambda i, ways: ['col take %x %x %x' % (i, r.randint(1, count), way) for way in ways]
            place = lambda: words(*spoil([r.uniform(-60, 60) for _ in range(3)]))
            ops += given(made.data) + ['col place 0 ' + place(), 'col most 0', 'col most 1'] + faces(0, (0, 0))
            for _ in range(5):
                k = r.random()
                ops.append('col at 1 ' + place())
                ops.append('col turn 1 ' + words(*(turned(r) if k < 0.7 else ONE)))
                ops += faces(1, (1,))   # before its matrices are made anew
                ops.append('col stretch 1 ' + words(*spoil(drawn_stretch(r))))
                ops += faces(1, (1,)) * (r.random() < 0.5) + [r.choice(('col infile 1 ' + place(), 'col long 1 ' + words(*spoil([r.uniform(0.0, 5.0)])))), 'col whole 1']
                ops += faces(1, (1, 1, 0)) + ['col infile 1 ' + place(), 'col long 1 ' + words(*spoil([r.uniform(0.0, 5.0)])), 'col whole 1']
                ops += ['col asks 1 %x' % r.randint(1, count), 'col asks 0 %x' % r.randint(1, count)]
        ops += ['col bare', 'col asks - 0', 'col asks 2 0', 'col asks 0 -', 'col asks 1 -']
        cases.append((NORMAL, BOOT + ops, None))
    # which way it is stretched least: each order of three numbers, equal ones, and one that does not compare
    ops = given(flat())
    for way in [(a, b, d) for a in (0.5, 1.5, 2.5) for b in (0.5, 1.5, 2.5) for d in (0.5, 1.5, 2.5)] + [tuple(NAN if i == k else v for i, v in enumerate((2.0, 0.5, 3.0))) for k in range(3)] + [(2.0, NAN, NAN), (NAN, NAN, 2.0)]:
        for ask in ('col long 1 40000000', 'col infile 1 ' + words(1.0, 2.0, 3.0)):
            ops += ['col stretch 1 ' + words(1.0, 1.0, 1.0), 'col long 1 0', 'col stretch 1 ' + words(*way), ask, 'col whole 1', 'col take 1 1 1']
        ops += ['col flags 1 4', 'col take 1 1 1']   # stretched numbers of one who is only turned: which of them the height goes by
        ops += ['col flags 1 0', 'col long 1 40000000', 'col infile 1 ' + words(1.0, 2.0, 3.0)]   # and of one who is neither: they aren't looked at
    cases.append((NORMAL, BOOT + ops, None))
    cases.append((NORMAL, BOOT + ['col most 0'], 'fault@5706b4'))
    startup_run.run(c, 'collision_near_face', cases, dead=FACE_DEAD, functions=FACE, start=BOOT)


def choices():
    """The box of the shape against the place's, and one cube against all in reach: each to a step of a float, and numbers that do not compare. The shapes' box is
    from 0, 0, 0 to 8, 0, 8."""
    ops = []
    for i in (0, 1):
        ops += ['col box %x' % i]
        for k in range(3):
            for side, sign in (((0.0, 0.0, 0.0), -1.0), ((8.0, 0.0, 8.0), 1.0)):
                at = [2.0, 0.0, 2.0]
                at[k] = side[k] + sign
                for radius in steps(1.0):
                    ops.append(of(i, at, 9.0, radius))
        for v in SPECIAL:
            for k in range(3):
                at = [2.0, 0.0, 2.0]
                at[k] = v
                ops += [of(i, at, 1.0, 2.0), of(i, at, 30.0, 2.0)]
            ops += [of(i, [2.0, 0.0, 2.0], v, 1.0), of(i, [2.0, 0.0, 2.0], 1.0, v), of(i, [2.0, 0.0, 2.0], 30.0, v)]
            # one number of the shape's box alone, which is what tells the sense of each compare
            for k in range(6):
                edges = [0.0, 0.0, 0.0, 8.0, 0.0, 8.0]
                edges[k] = v
                ops += ['col bounds %x ' % i + words(*edges), of(i, [2.0, 0.0, 2.0], 1.0)]
            ops += ['col box %x' % i]
    return ops


@test('collision_near_one', sources=startup_run.SOURCES + ME)
def collision_near_one(c):
    """0x004A9178 on one collider, and 0x0042E8C8: made-up files, still, moved, turned and stretched; a visitor that wants no more; what was gathered before."""
    r = random.Random(501)
    cases = []
    for special in (0.0, 0.0, 0.03):
        ops = []
        for _ in range(8):
            made = Made(r, r.randint(4, 30), special, r.randint(2, 5), r.choice(((1, 0, 1), (0, 0, 0), (1, 1, 1))), r.randint(0, 2), 10)
            spoil = lambda v: [r.choice(SPECIAL) if r.random() < special else x for x in v]
            ops += given(made.data) + ['col fissures %x' % r.randrange(2)]
            for i in (0, 1, 1):
                place = [r.uniform(-40, 40) for _ in range(3)]
                turn, stretch = turned(r) if i and r.random() < 0.7 else ONE, drawn_stretch(r) if i else [1.0] * 3
                if i:
                    ops += ['col turn 1 ' + words(*turn), 'col stretch 1 ' + words(*stretch)]
                ops += ['col %s %x ' % ('at' if i else 'place', i) + words(*place), 'col bounds %x ' % i + words(*WIDE), 'col forget %x' % i]
                for _ in range(8):
                    at = spoil(moved(place, turn, stretch, made.place()))
                    reach = r.choice((0.5, 1.0, 2.0, 2.5, 8.0, r.uniform(0.1, 20.0)))
                    mask = r.choice((ALL, ALL, 1, 0x22, r.getrandbits(32)))
                    how = r.choice((0, 0, SET, ENOUGH, AT * r.randint(1, 4) | r.choice((NO_MORE, TOOK, STOP))))
                    ops += [of(i, at, *spoil([reach, r.choice((reach, 1.0))]), mask, 0, how)]
                    if r.random() < 0.4:
                        some = sorted(r.randint(1, len(made.corners)) for _ in range(r.choice((0, 1, 5))))
                        ops += ['col kept %x 0 0 0 0 1 ' % i + ' '.join('%x' % n for n in some) + ' 0']
                        ops += [of(i, at, reach, reach, mask, 1, how), 'col took %x %x %x' % (i, how, mask), 'col forget %x' % i]
                ops.append('col whole %x' % i)
        cases.append((NORMAL, BOOT + ops, None))
    cases.append((NORMAL, BOOT + given(flat()) + choices(), None))
    # just as far as one cube is made for, and a step more; and with a shape stretched, whose own space that is
    ops = given(flat(faces=1)) + ['col bounds %x ' % i + words(*WIDE) for i in (0, 1)]
    for most in (1.0, 2.0):
        data = bytearray(flat())
        struct.pack_into('<f', data, 0x38, most)
        ops += given(bytes(data)) + ['col most 0'] + ['col stretch 1 3f800000 3f800000 3f800000']
        # out of the cube, but its box reaches in: the two ways differ
        ops += [of(i, [-1.0, 0.0, 2.0], v) for i in (0, 1) for v in [*steps(most), *SPECIAL]]
        ops += ['col stretch 1 40000000 40000000 40000000'] + [of(1, [-1.0, 0.0, 2.0], v) for v in [*steps(most), *steps(2 * most), *SPECIAL]]
    cases.append((NORMAL, BOOT + ops, None))
    # one that is off, one without a file's shape, and what a visitor does while the faces gathered are told
    ops = given(flat()) + ['col bounds 0 ' + words(*WIDE), 'col as 0 1 0 0 0', of(0, [2.0, 0.0, 2.0], 1.0), 'col as 0 1 1 0 0', of(0, [2.0, 0.0, 2.0], 1.0), 'col bare', of(2, [2.0, 0.0, 2.0], 1.0)]
    ops += ['col kept 0 0 0 0 0 1 1 1 1 0'] + [of(0, [2.0, 0.0, 2.0], 1.0, gathered=1, how=how) for how in (0, SET, ENOUGH, SET | ENOUGH, AT | NO_MORE, AT | TOOK, 2 * AT | TOOK | SET)]
    ops += ['col took 0 %x %x' % (how, mask) for how in (0, SET, AT | TOOK, 3 * AT | TOOK, 4 * AT | TOOK) for mask in (ALL, 1, 2, 0)]
    cases.append((NORMAL, BOOT + ops, None))
    startup_run.run(c, 'collision_near_one', cases, functions=OF, start=BOOT)


def tiny(i, x, z, layer, room=0, where='cell'):
    """The collider i with a file of one face a unit long, its shape's corner there."""
    return ['col still Actor/NotThere.kcl', 'col file %x r' % i, 'col place %x ' % i + words(x, 0.0, z), 'col box %x' % i, 'col as %x %x 1 0 0' % (i, 0x20 + i), 'col room %x %x' % (i, room), 'col %s %x %x' % (where, i, layer)]


@test('collision_near_world', sources=startup_run.SOURCES + ME)
def collision_near_world(c):
    """0x004AAD4C in a room: the lists' order, the layers, the squares about the place, who is asked twice, and nothing that ends the asking of others; a list that is cut
    short meanwhile; and where it stops."""
    ops = ['col link 0', 'col read ' + small().hex()]
    squares = [(x, z) for z in (-3.1, -1.1, 0.9, 2.9) for x in (-3.1, -1.1, 0.9, 2.9)]
    for i, (x, z) in enumerate(squares):
        ops += tiny(i, x, z, (1, 1, 0, 5)[i % 4])
    for i, (where, room, layer) in enumerate((('first', 0, 1), ('last', 0, 1), ('last', 1, 1), ('last', NONE, 1), ('last', 0, 4)), len(squares)):
        ops += tiny(i, 0.0, 0.0, layer, room, where)
    ops += tiny(len(squares) + 5, -1.1, 0.9, 1)   # two in one square
    many = ops + ['col rooms']
    asks = [near(at, reach, radius, layers, how=how) for at in ((0.2, 0.0, 0.2), (-2.9, 0.0, 1.0), (30.0, 0.0, 0.0)) for reach, radius in ((0.5, 0.5), (3.0, 3.0), (0.5, 9.0), (9.0, 0.5), (3.0, 70.0))
            for layers in (0x3F, 2, 0x31, 0, 0xFFFFFFC0) for how in (0, AT | STOP, AT | NO_MORE)]
    cases = [(NORMAL, ROOM + many + asks, None)]
    # the faces each has gathered
    ball = asked([0.5, 0.4, 0.5], [0.5, 0.0, 0.5], 1.0)
    held = [gather(i, 0, [ball]) for i in range(len(squares), len(squares) + 4)] + [near((0.2, 0.0, 0.2), 1.0, 1.0, layers, gathered=g) for layers in (0x3F, 2) for g in (1, 0)]
    cases.append((NORMAL, ROOM + many + held, None))
    # numbers that do not compare
    spoiled = [near([v if i == k else 0.2 for i in range(3)], 1.0) for v in SPECIAL for k in range(3)] + [near((0.2, 0.0, 0.2), *pair) for v in SPECIAL for pair in ((v, 1.0), (1.0, v))]
    cases.append((NORMAL, ROOM + many + spoiled, None))
    # with one square alone left, the next is read through null; in the last square, nothing is
    two = ['col link 0', 'col read ' + small().hex()] + tiny(0, 0.9, 0.9, 1) + ['col rooms']
    cases.append((NORMAL, ROOM + two + [near((1.0, 0.0, 1.0), 1.0, how=AT | SHORT)], 'fault@4aae5c'))
    cases.append((NORMAL, ROOM + many + [near((0.2, 0.0, 0.2), 1.0, how=AT * n | SHORT, layers=0x10) for n in (1, 2)], None))
    for gone, at in (('mgr', '4aae5c'), ('map', '4a9818'), ('stage', '4a981c')):
        cases.append((NORMAL, ROOM + ['col gone ' + gone, near((0.0, 0.0, 0.0), 1.0, layers=1)], 'fault@' + at))
    startup_run.run(c, 'collision_near_world', cases, waive=WALK_WAIVE, functions=WALK, start=ROOM)


@test('collision_near_gather', sources=startup_run.SOURCES + ME)
def collision_near_gather(c):
    """0x004AA9FC and 0x004AACA0: whose room it is, for rooms, actors and none; the room's list and then the squares; for one ball and for several; and where they
    stop. Every shape's bytes after it."""
    people = test_actor_life.world() + ['lvunits 3', test_actor_life.record(), 'lvspawn 2', test_actor_life.record(room=1), 'lvspawn 2', test_actor_life.record(room=0xFFFF), 'lvspawn 2']
    there = ['col read ' + small().hex()]
    places = (('last', 0, 1), ('last', 1, 1), ('last', 2, 1), ('last', NONE, 1), ('cell', 0, 1), ('first', 0, 5), ('last', 0, 0), ('cell', 0, 5), ('cell', 0, 1), ('last', 0, 1))
    for i, (where, room, layer) in enumerate(places):
        there += tiny(i, 0.1 * i, 0.0, layer, room, where)
    there += ['col as 8 5 1 0 0', 'col as 9 28 0 0 0', 'col bare', 'col plain a 6 3f 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.5), 'col as a 2a 1 0 0', 'col room a 0', 'col last a 1',
              'col bare', 'col plain b 6 3f 0 1 ' + words(*WIDE, 0.0, 0.0, 0.0, 0.5), 'col as b 2b 1 0 0', 'col room b 0', 'col cell b 1']
    files = range(len(places))
    fresh = ['col forget %x' % i for i in files]
    whole = ['col whole %x' % i for i in files]
    group = [asked([0.5, 0.4, 0.5], [0.6, 0.0, 0.5], 0.75, 0.3), asked([0.1, 0.4, 0.1], [0.1, 0.0, 0.1], 0.5, 0.9), asked([9.0, 0.4, 0.1], [9.0, 0.0, 0.1], 0.5)]
    here = START + ['col on'] + people + ['lvset 2 54 2 ffff', 'col link 0'] + there + ['col rooms']
    asks = []
    for who in (0, 1, 5, 0x20, 0x400002, 0x800003):
        for room in (0, 1, 2, 3, 0xFF, NONE, 0x8000):
            asks += fresh + [in_room(CAMERA, 0x3F, who, room, group[:1])] + whole
    for layers in (0x3F, 2, 0x20, 1, 0, 0xFFFFFFC0):
        for count in (1, 2, 3):
            for room in (0, NONE):
                asks += fresh + [in_room(0, layers, 0, room, group[:count], (0.5, 0.0, 0.5), 0.75)] + whole
    cases = [(NORMAL, here + asks, None), (NORMAL, here + ['col link 2'] + asks[:42 * (2 * len(files) + 1)], None)]
    nowhere = here + ['col link ffff'] + fresh
    cases.append((NORMAL, nowhere + [in_room(CAMERA, 0, 0, 0xFF, group[:1])], None))
    cases.append((NORMAL, nowhere + [in_room(CAMERA, 2, 0, 0xFF, group[:1])], 'ours@581a40'))
    for how, at in ((NO_START, '115c58'), (NO_END, '115c58')):
        cases.append((NORMAL, ROOM + [in_room(CAMERA | how, 1, 0, 0, group[:1])], 'fault@' + at))
    for gone, room, at in (('mgr', 0, '4aac10'), ('mgr', NONE, '4a83c0'), ('map', 0, '4aaa7c'), ('map', 0xFF, '4aaa5c'), ('stage', 0xFF, '4aaa68'), ('stage', 0, '4aab58')):
        cases.append((NORMAL, ROOM + ['col gone ' + gone, in_room(CAMERA, 1, 0, room, group[:1])], 'fault@' + at))
    startup_run.run(c, 'collision_near_gather', cases, waive=ROOM_WAIVE, functions=IN_ROOM, start=ROOM)


def in_rooms(c, name, part):
    """A room of one of the player's stages with its own collision files, some of them turned and stretched, plain shapes among them; places at their faces, on the floor and
    in the walls, as far around as those who ask do."""
    r = random.Random('near %s %d' % (name, part))
    files, top = files_of(name), 90.0 * (name == 'ice') + 6.0
    ops, places, first = ['col link 0'], [], files[0][1]
    for i, (path, faces) in enumerate(files):
        room = i == 0 or path.endswith('03.kcl')
        place, turn, stretch = ([0.0] * 3, ONE, [1.0] * 3) if room else ([v + r.uniform(-1, 1) for v in first.floor(r, top)], turned(r), drawn_stretch(r))
        places.append((faces, place, turn, stretch))
        ops += ['col %s %s' % ('still' if room else 'moved', path)] + ['col turn %x ' % i + words(*turn), 'col stretch %x ' % i + words(*stretch)] * (not room)
        ops += ['col %s %x ' % ('place' if room else 'at', i) + words(*place), 'col update %x' % i, 'col as %x %x 1 0 0' % (i, i + 1)]
        ops += ['col room %x 0' % i, 'col last %x 0' % i] if i == 0 else put(r, i, r.choice((0, NONE)), r.choice((0, 1, 2, 5)))
    ops += crowd(r, len(files), 6)[1] + ['col rooms']
    for _ in range(70):
        faces, place, turn, stretch = r.choice(places)
        at = first.floor(r, top) if r.random() < 0.4 else moved(place, turn, stretch, faces.ball(r)[1])
        reach = r.choice((0.3, 0.5, 0.75, 1.0, 1.5, r.uniform(0.2, 4.0)))
        layers, mask = r.choice((0xF, 0xF, 0x3F, 1)), r.choice((0x1F, 8, ALL, ALL))
        radius = reach if r.random() < 0.8 else r.uniform(0.2, 4.0)
        ops.append(near(at, reach, radius, layers, mask))
        if r.random() < 0.5:
            ops += ['col forget %x' % i for i in range(len(files))]
            ops.append(in_room(CAMERA, r.choice((0xFF, 0x3F, 0xF)), r.choice((0, 0x20)), r.choice((0, 0, NONE)), [asked([at[0], at[1] + 0.4, at[2]], at, 0.75)]))
            ops += [near(at, reach, radius, layers, mask, 1)] + ['col whole %x' % i for i in range(len(files))]
    archive = STAGES[name][0]
    startup_run.run(c, 'collision_near_%s_%d' % (name, part), [(NORMAL, START + ['brec 2 %s.szs' % archive, 'col on'] + stage(archive) + ops, None)], functions=(), start=ROOM)


for _name in STAGES:
    for _part in range(2):
        def _run(c, v=(_name, _part)):
            in_rooms(c, *v)
        _run.__doc__ = "In a room of %s, drawn." % STAGES[_name][0]
        test('collision_near_%s_%d' % (_name, _part), sources=startup_run.SOURCES + ME)(_run)
