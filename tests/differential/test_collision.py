"""The collision's start and end and its files (src/game/collision; docs/collision.md), against the original in Unicorn: its loader and
what goes flat along walls needs, made and ended, with no room at each allocation; the player's own collision files, read whole by both
sides; files made up, their floats and places drawn on purpose, and cut short before each thing that is read of them; shapes made of those
files, still and moved, turned and stretched by drawn numbers; and what is put into the lists of the player's stages."""
import itertools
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

ME = ['tests/differential/test_collision.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
BOOT = ['run', 'rtask 500000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef']
RUN = ['run', 'col on']
SPECIAL = [0x00000000, 0x80000000, 0x7FC00000, 0xFFC00001, 0x7F800000, 0xFF800000, 0x00000001, 0x80000001, 0x007FFFFF, 0x00800000,
           0x7F7FFFFF, 0xFF7FFFFF, 0x3F800000, 0xBF800000, 0x34000000, 0x7F800001]


def heap(size):
    return 'jheap %x' % size


START_FUNCTIONS = [(0x004A90B8, 0x44), (0x004AB3EC, 0xAC), (0x004A99AC, 0x48), (0x0043283C, 0x18), (0x001E8E70, 0x1A4), (0x00435920, 0x200),
                   (0x00434E18, 0x150), (0x004355D4, 0x34), (0x00436444, 0x64), (0x00436438, 0xC)]
FILE_FUNCTIONS = [(0x004331F4, 0x3E0), (0x004335D4, 0xB0), (0x00433684, 0x10), (0x004331CC, 0x28), (0x00689510, 0x20)]
LOAD_FUNCTIONS = [(0x004A8EB4, 0x80), (0x004A8D80, 0x11C)]

# A static of a function's own is made under its guard (0x00100174), which answers no only to one who finds it made, or being made by
# another thread; each asks when the guard's bit is clear, and one thread runs here.
START_DEAD = [(0x00435A84, 'held'),
              # a pointer 0x34 or 0xC past an object is not null: the object's own null went another way (0x001E8E80), or is none
              (0x001E8EDC, 'failed'), (0x0043648C, 'failed')]
LOAD_DEAD = [(0x004A8E50, 'held')]


@test('collision_start', sources=startup_run.SOURCES + ME)
def collision_start(c):
    """The object at 0x00709D28 with its loader (0x004AB3EC) and end (0x004A99AC), and each of what it makes ready alone."""
    r = random.Random(446)
    cases = [(NORMAL, RUN + [heap(0x40000), 'col mgr', 'col drop'], None),
             (NORMAL, RUN + [heap(0x60000), 'col mgr', 'col drop', heap(0x60000), 'col mgr', 'col mgr'], None),
             (NORMAL, RUN + [heap(0x40000), 'col gone resources', 'col mgr'], 'fault@10f1dc'),
             (NORMAL, RUN + [heap(0x40000), 'col mgr', 'col drop o'], None),
             (NORMAL, RUN + [heap(0x1000), 'col mgr'], None)]
    # room for the object and not for the memory: and for none of what is in it, or for the first of its two arrays' own block
    cases += [(NORMAL, RUN + [heap(n), 'col mgr'], stop) for n, stop in ((0xC100, None), (0x14600, 'fault@1e8f60'), (0x20900, None), (0x28E00, None))]
    cases += [(NORMAL, RUN + [heap(n), 'col mem'], stop) for n, stop in
              ((0x4000, None), (0x8500, 'fault@1e8f60'), (0x14900, None), (0x1CE00, None), (0x25200, None))]
    # the shapes' triangles as deep as the least deep file, made once each
    cases.append((NORMAL, RUN + ['col shapes', 'col small 3f000000 3e800000', 'col shapes', 'col shapes 1', 'col small 3f000000 3dcccccd']
                  + ['col shapes %x' % i for i in range(13)] + ['col shapes ' + ' '.join('%x' % i for i in range(13))], None))
    cases.append((NORMAL, RUN + ['col corners %x' % v for v in (0, 0xFF, 0x5A)], None))
    draws = []
    for i in range(600):
        kind = i % 3
        f = lambda: r.choice(SPECIAL) if kind == 0 or kind == 1 and r.random() < 0.15 else kcl_file.bits(r.uniform(-1, 1) * 10 ** r.randint(-3, 3))
        draws.append('col tri ' + ' '.join('%x' % f() for _ in range(12)))
    cases.append((NORMAL, RUN + ['col small 40000000 3fc00000'] + draws[:300] + ['col small 0 ffc00000'] + draws[300:], None))
    startup_run.run(c, 'collision_start', cases, functions=START_FUNCTIONS, dead=START_DEAD)


ROOM = heap(0x100000)
CORNER, UP, EAST, NORTH = (1.0, 2.0, 3.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)


def drawn(r, faces, special):
    """A file of `faces` faces whose floats are drawn, some of them (the share `special`) from the ends of what a float can be."""
    f = lambda: r.choice(SPECIAL) if r.random() < special else kcl_file.bits(r.uniform(-1, 1) * 10 ** r.randint(-2, 3))
    corners, normals = [[f() for _ in range(3)] for _ in range(12)], [[f() for _ in range(3)] for _ in range(20)]
    rows = [(f(), r.randrange(12)) + tuple(r.randrange(20) for _ in range(4)) + (r.randrange(0x10000),) for _ in range(faces)]
    return kcl_file.build(corners, normals, rows, radius=f(), depth=f())


def read(*files):
    return ['col read ' + (f.hex() or '-') for f in files]


@test('collision_files', sources=startup_run.SOURCES + ME)
def collision_files(c):
    """The player's collision files, every one of five stages' archives with the smallest and the largest there are among them, and made-up
    ones, each read by the factory's object (0x004331F4), then told to let go (0x004331CC) and ended."""
    r = random.Random(4461)
    cases = []
    for name in ('DungeonWater1.szs', 'DungeonIce1.szs', 'FieldLight18.szs', 'CaveLight7.szs', 'FieldDark1.szs'):
        files = kcl_file.in_archive(name)
        c.check(len(files) > 0, name + ': its collision files are found')
        cases.append((NORMAL, RUN + [heap(0x200000)] + [o for f in files for o in read(f) + ['col letgo', 'col end']], None))
    made = [drawn(r, 1 + i % 5, (0.0, 0.05, 0.3, 0.9)[i % 4]) for i in range(400)]
    cases.append((NORMAL, RUN + [heap(0x200000)] + [o for f in made for o in read(f) + ['col letgo', 'col end']], None))
    # what is drawn once in a while, on purpose: a side that leads away from the one across, or along it; and each of the least
    one = lambda **k: kcl_file.build([CORNER, (4.0, 5.0, 6.0)], [UP, EAST, NORTH, (-1.0, 0.0, 0.0), (0.0, 0.0, -1.0)], **k)
    ways = [one(faces=[(h, 0, 0, a, b, l, 0)]) for h in (2.0, -2.0) for a in range(5) for b in range(5) for l in range(5)]
    least = [one(faces=[], radius=a, depth=b) for a, b in ((3.0, 3.0), (2.0, 4.0), (4.0, 2.0), (2.0, 2.0), (0x7FC00000, 1.0), (1.0, 0x7FC00000), (-1.0, -1.0))]
    cases.append((NORMAL, RUN + [ROOM] + read(*ways, *least), None))
    # none, fewer than none, and one face too many for the heap
    f = [(1.0, 0, 0, 1, 2, 3, 0)] * 40
    none = [kcl_file.build([CORNER], [UP], [], places=(0x3C, 0x48, 0x60, at)) for at in (0x60, 0x50, 0x6F, 0x70, 0)]
    cases.append((NORMAL, RUN + [ROOM] + read(*none), None))
    cases.append((NORMAL, RUN + [heap(0x240)] + read(one(faces=f[:5])) + ['col end'], None))
    cases.append((NORMAL, RUN + [heap(0x240)] + read(one(faces=f)) + ['col end'], None))
    cases.append((NORMAL, RUN + [heap(0x140)] + read(one(faces=f[:1])), None))
    # Cut short: before each thing that is read
    whole = one(faces=f[:1], order='cnf', cells=b'')
    cases += [(NORMAL, RUN + [ROOM] + read(whole[:n]), 'fault@%x' % at) for n, at in ((0, 0x43320C), (4, 0x433214), (8, 0x43321C), (12, 0x433224))]
    cases += [(NORMAL, RUN + [ROOM] + read(whole[:len(whole) - n]), 'fault@%x' % at) for n, at in ((12, 0x4332E8), (8, 0x4332EC), (4, 0x4332F0))]
    cases += [(NORMAL, RUN + [ROOM] + read(kcl_file.build([], [], [], places=(0, 0, 0, 0))[:0x38]), 'fault@43357c')]
    cases += [(NORMAL, RUN + [ROOM] + read(whole, whole[:len(whole) - 16]), 'fault@4332e8')]
    # the corner or a normal a face names is not in it, or not all of it
    normals_last = lambda n, face: one(faces=[face], order='cfn', cells=b'')[:-60 + 12 * 3 + n]   # three normals and n bytes
    for i, at in ((1, 0x433308), (2, 0x433314), (4, 0x433328), (3, 0x4333A0)):
        for n in (0, 4, 8):
            face = [1.0, 0, 0, 0, 0, 0, 0]
            face[1 + i] = 3
            cases.append((NORMAL, RUN + [ROOM] + read(normals_last(n, tuple(face))), 'fault@%x' % (0x43331C if i == 2 and n else at)))
    cases += [(NORMAL, RUN + [ROOM] + read(one(faces=[(1.0, 1, 0, 1, 2, 3, 0)], order='nfc', cells=b'')[:-12 + n]), 'fault@%x' % (0x433338 + n))
              for n in (0, 4, 8)]
    startup_run.run(c, 'collision_files', cases, functions=FILE_FUNCTIONS)


@test('collision_load', sources=startup_run.SOURCES + ME)
def collision_load(c):
    """A collision file read by its name (0x004A8EB4) through the collision's loader, from an archive of the player's."""
    first = BOOT + ['brec 2 DungeonWater1.szs', 'brec 4 DungeonIce1.szs', 'col on', heap(0x60000)]
    both = ['col load Actor/BoardHook.kcl', 'col load Actor/BlockIce.kcl', 'col load Actor/BoardHook.kcl']
    cases = [(NORMAL, first + ['col mgr'] + both + ['col letgo', 'col load Actor/NotThere.kcl', 'col load Actor/BlockIce.kcl'], None),
             # with no loader it is a file like any other, and so it stays
             (NORMAL, first + ['col load Actor/BoardHook.kcl', 'col mgr', 'col load Actor/BoardHook.kcl', 'col load Actor/BlockIce.kcl'], None),
             (NORMAL, first + ['col mgr', 'col gone root', 'col load Actor/BoardHook.kcl'], 'fault@1e1f8c')]
    startup_run.run(c, 'collision_load', cases, functions=LOAD_FUNCTIONS, dead=LOAD_DEAD)


# --- shapes of those files, and what is put into the world ---

SHAPE_FUNCTIONS = [(0x004EDB28, 0x124), (0x004EDC5C, 0x3C), (0x0043227C, 0xE4), (0x00431F28, 0x1C), (0x004302B8, 0x84), (0x0043422C, 0xA0), (0x00435C2C, 0x290),
                   (0x00435ED0, 0x22C), (0x0043610C, 0x144), (0x0043625C, 0x20), (0x004EDAB0, 0x20), (0x004EDB1C, 0xC)]
LIST_FUNCTIONS = [(0x004A872C, 0x6C), (0x004A9510, 0x128)]
WATER = ['MapActor/dgn_Water1F%s.kcl' % n for n in ('00', '03', '_BossShutter', '_MoveFloor_In')]
ICE = ['MapActor/dgn_Ice%s.kcl' % n for n in ('10', '_Girder5mSpin')]
ARCHIVES = BOOT + ['brec 2 DungeonWater1.szs', 'brec 4 DungeonIce1.szs', 'col on', heap(0xC0000), 'col mgr']
NAN, INF, SMALL, CLOSE, PAST = 0x7FC00000, 0x7F800000, 0x00000001, 0x34000000, 0x34000001
ONE = (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)


STAGES = ('CaveLight3', 'DungeonCastle1', 'DungeonDark1', 'DungeonHera1', 'DungeonIce1', 'DungeonSand2', 'DungeonWater1', 'DungeonWater2', 'FieldLight3', 'IndoorLight16')


def words(*v):
    return ' '.join('%x' % kcl_file.bits(x) for x in v)


def turned(r):
    """A 3x3 of a drawn turn about each axis."""
    m = ONE
    for a, b in ((1, 2), (0, 2), (0, 1)):
        angle = r.uniform(-math.pi, math.pi)
        t = list(ONE)
        t[3 * a + a], t[3 * b + b], t[3 * a + b], t[3 * b + a] = math.cos(angle), math.cos(angle), -math.sin(angle), math.sin(angle)
        m = [sum(m[3 * i + k] * t[3 * k + j] for k in range(3)) for i in range(3) for j in range(3)]
    return m


def moved_by_drawn(r, i, special=0.0, rounds=12):
    """The collider i stretched, turned and put elsewhere, some of it at a time, and its box asked for between."""
    f = lambda low, high: r.choice(SPECIAL) if r.random() < special else r.uniform(low, high)
    ops = []
    for _ in range(rounds):
        for op in r.sample(('stretch', 'turn', 'place', 'at', 'box', 'update'), r.randint(1, 6)):
            if op == 'stretch':
                ops.append('col stretch %x ' % i + (words(1.0, 1.0, 1.0) if r.random() < 0.2 else words(*(f(-3, 3) for _ in range(3)))))
            elif op == 'turn':
                m = ONE if r.random() < 0.2 else turned(r)
                ops.append('col turn %x ' % i + words(*(r.choice(SPECIAL) if r.random() < special else v for v in m)))
            elif op in ('place', 'at'):
                ops.append('col %s %x ' % (op, i) + words(*(f(-100, 100) for _ in range(3))))
            else:
                ops.append('col %s %x' % (op, i))
        ops.append('col update %x' % i)
    return ops


@test('collision_shape', sources=startup_run.SOURCES + ME)
def collision_shape(c):
    """A still and a moved shape (0x004EDC5C, 0x004EDB28) of the player's files, two of one file, none; put in their places, turned and
    stretched by drawn numbers, flat ones, ones that do not compare and ones on the edge of what counts as a change; every byte after
    each, and the file each leads to."""
    r = random.Random(455)
    cases = []
    for name in WATER + ICE:
        cases.append((NORMAL, ARCHIVES + ['col moved ' + name, 'col still ' + name, 'col box 0', 'col box 1', 'col update 1', 'col place 1 ' + words(5.0, -2.5, 80.0),
                                          'col part 1 %x' % r.randrange(0x10000), 'col update 1', 'col update 1'] + moved_by_drawn(r, 0), None))
    # one that is not there; then given a file, and it taken away
    gone = ARCHIVES + ['col still Actor/NotThere.kcl', 'col moved Actor/NotThere.kcl']
    cases += [(NORMAL, gone + ['col box 0'], 'fault@4302bc'), (NORMAL, gone + ['col box 1'], 'fault@43423c')]
    cases.append((NORMAL, gone + ['col load ' + WATER[0]] + ['col file %d r' % i for i in (0, 1)] + ['col box 0', 'col box 1', 'col file 0 0', 'col file 1 0'], None))
    # two of the same file are given the one there is; it stays when one lets go of it
    cases.append((NORMAL, ARCHIVES + ['col still ' + WATER[3], 'col moved ' + WATER[3], 'col still ' + WATER[3], 'col file 0 0', 'col box 1', 'col box 2'], None))
    # made up: no face, so its box is the largest there is, turned about; and boxes of drawn numbers
    empty, some = kcl_file.build([CORNER], [UP], []), [drawn(r, 4, s) for s in (0.0, 0.3, 0.9)]
    begin = RUN + [heap(0x80000)]
    for data in [empty] + some:
        ops = BOOT + ['col on', heap(0x80000), 'col mgr', 'col still Actor/NotThere.kcl', 'col moved Actor/NotThere.kcl'] + read(data) + ['col file 0 r', 'col file 1 r', 'col box 0', 'col box 1']
        for special in (0.0, 0.3):
            ops += moved_by_drawn(r, 1, special)
        cases.append((NORMAL, ops, None))
    one = BOOT + ['col on', heap(0x80000), 'col mgr', 'col moved Actor/NotThere.kcl'] + read(some[0]) + ['col file 0 r']
    BOX = words(-1.0, -2.0, -3.0, 4.0, 5.0, 6.0)
    box = 'col turnbox 0 ' + BOX
    back = ['col stretch 0 ' + words(1.0, 1.0, 1.0), 'col turn 0 ' + words(*ONE)]
    # the edge of what counts as a change, each number by itself, up and down; from ones, from none, from numbers that do not compare
    ops = list(one)
    for base in (1.0, 0.0, 0.5):
        for k in range(9):
            for apart in (CLOSE, PAST, CLOSE | 1 << 31, PAST | 1 << 31, 0x33FFFFFF, NAN):
                v = [0.0] * 9
                v[k] = apart
                start = [base] * 9
                turn = [sum_of(a, b) for a, b in zip(start, v)]
                ops += ['col turn 0 ' + words(*start), 'col turn 0 ' + words(*turn)]
                if k < 3:
                    ops += ['col stretch 0 ' + words(*start[:3]), 'col stretch 0 ' + words(*turn[:3])]
        ops += ['col stretch 0 ' + words(NAN, 1.0, 1.0)] * 2 + [box] + back
    cases.append((NORMAL, ops, None))
    # close to no stretch, from one that is far: each of the three a step or two of a float off 1
    ops = list(one)
    for k in range(3):
        for v in (0x3F800000, 0x3F800001, 0x3F800002, 0x3F7FFFFF, 0x3F7FFFFE, 0x3F7FFFFD, NAN):
            near = [1.0] * 3
            near[k] = v
            ops += ['col stretch 0 ' + words(2.0, 2.0, 2.0), 'col stretch 0 ' + words(*near), box]
    cases.append((NORMAL, ops, None))
    # close to no turn at all: each of the nine a zero of the other sign, too small to count, or not quite
    ops = list(one)
    for k in range(9):
        for v in (0x80000000, SMALL, 0x80000001, 0x007FFFFF, 0x00800000, 0x3F800001, 0x3F7FFFFF, 0xBF800000, NAN, INF):
            m = list(ONE)
            m[k] = v
            ops += ['col turn 0 ' + words(*([2.0] * 9)), 'col turn 0 ' + words(*m), box]
    cases.append((NORMAL, ops, None))
    # the least of three: every order, alike, below 0, 0 and ones that do not compare; turned as well, and not
    ops = list(one)
    for turn in (ONE, turned(r)):
        ops.append('col turn 0 ' + words(*turn))
        for v in itertools.product((2.0, 3.0, -1.5, 0.0, 0x80000000, SMALL, NAN, INF), repeat=3):
            ops += ['col stretch 0 ' + words(*v), box]
        ops += back
    cases.append((NORMAL, ops, None))
    # flat, twisted so far that it has no inverse, or nearly; and after it one that has
    ops = list(one)
    flat = [(1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0), [0.0] * 9, [1.0] * 9, (1.0, 2.0, 3.0, 2.0, 4.0, 6.0, 0.0, 1.0, 0.0), (1e-13, 0.0, 0.0, 0.0, 1e-13, 0.0, 0.0, 0.0, 1e-13),
            (1e-10, 0.0, 0.0, 0.0, 1e-10, 0.0, 0.0, 0.0, 1e-10), (1e20, 0.0, 0.0, 0.0, 1e20, 0.0, 0.0, 0.0, 1e20)]
    for m in flat:
        for s in ((1.0, 1.0, 1.0), (0.0, 1.0, 1.0), (1.0, 0.0, 2.0), (-1.0, 1e-30, 1.0), (1e30, 1e30, 1e30)):
            ops += ['col turn 0 ' + words(*m), 'col stretch 0 ' + words(*s), box, 'col box 0', 'col turn 0 ' + words(*turned(r)), box] + back + [box]
    cases.append((NORMAL, ops, None))
    # every byte the flags can be
    ops = list(one) + ['col stretch 0 ' + words(2.0, 3.0, 4.0), 'col turn 0 ' + words(*turned(r)), 'col box 0']
    for f in range(0x100):
        ops += ['col flags 0 %x' % f, box if f & 1 else 'col box 0']
    for f in range(0, 0x100, 0x11):
        ops += ['col flags 0 %x' % f] + ['col stretch 0 ' + words(1.0, 1.0, 1.0 + (f & 1)), 'col turn 0 ' + words(*([1.0 + (f & 2)] + list(ONE[1:])))]
    cases.append((NORMAL, ops, None))
    # boxes: corners that are not in order, and that do not compare
    ops = list(one) + ['col turn 0 ' + words(*turned(r))]
    for _ in range(300):
        ops.append('col turnbox 0 ' + words(*(r.choice(SPECIAL) if r.random() < 0.3 else r.uniform(-50, 50) for _ in range(6))))
    cases.append((NORMAL, ops, None))
    # no shape from a file; and no room for one
    for op, at in (('place 0 0 0 0', '4edab8'), ('part 0 1', '4edb20')):
        cases.append((NORMAL, begin + ['col bare', 'col ' + op], 'fault@' + at))
    for path, at in (('Actor/NotThere.kcl', '431f38'), (WATER[3], '431f2c')):
        for how in ('still', 'moved'):
            cases.append((NORMAL, BOOT + ['brec 2 DungeonWater1.szs', 'col on', heap(0x40000), 'col mgr', heap(0x300), 'col %s %s' % (how, path)], 'fault@' + at))
    startup_run.run(c, 'collision_shape', cases, functions=SHAPE_FUNCTIONS)


def sum_of(a, b):
    """The bits of the float nearest to a and the float with the bits b."""
    if b == NAN:
        return NAN
    return kcl_file.bits(kcl_file.bits(a) and a + struct.unpack('<f', struct.pack('<I', kcl_file.bits(b)))[0] or struct.unpack('<f', struct.pack('<I', kcl_file.bits(b)))[0])


@test('collision_lists', sources=startup_run.SOURCES + ME)
def collision_lists(c):
    """The rooms that are asked as each of the player's stages is made (0x004A872C), Link in each of its rooms; and the shapes of the
    player's files put first in a room's lists (0x004A9510), last, and in the squares, taken out and put in again."""
    r = random.Random(4551)
    cases = []
    stage = lambda name, mgr=True: ['tfile World/Byaml/%s_stage.byaml' % name, heap(0x100000), 'tstage 2', 'tsystem 0 0 0'] + ['col mgr'] * mgr
    for name in STAGES:
        for first in (0xFFFF, 0x8000, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0x3F):
            others = r.sample(range(10), 3)
            cases.append((NORMAL, RUN + stage(name) + [o for q in [first] + others + [first] for o in ('col link %x' % q, 'col rooms')], None))
        # rooms there before what every room shares
        cases.append((NORMAL, RUN + stage(name) + ['col link 1', 'col near', 'col rooms', 'col link 0', 'col near', 'col rooms'], None))
    ready = BOOT + ['brec 2 DungeonWater1.szs', 'col on'] + stage('DungeonWater1')
    made = ready + ['col still ' + WATER[0], 'col moved ' + WATER[2], 'col still ' + WATER[3], 'col bare', 'col bare', 'col moved ' + WATER[3]]
    made += ['col ball 3 ' + words(1.0, 2.0, 3.0), 'col ball 5 ' + words(-4.0, 0.5, 9.0)]
    for i in (0, 1, 2, 5):
        made += ['col place %d ' % i + words(*(r.uniform(-30, 30) for _ in range(3))), 'col update %d' % i]
    for n in range(3):
        # a new one's room is 255 until its actor gives it one, past the stage's 64
        ops = made + ['col room %x %x' % (i, r.choice((0xFFFF, 0, 1))) for i in range(6)]
        for _ in range(60):
            i = r.randrange(6)
            how = r.choice(('first', 'first', 'last', 'cell', 'out') if i not in (3, 4) else ('first', 'first', 'last', 'out'))
            ops += ['col room %x %x' % (i, r.choice((0xFFFF, 0, 1, 2, 7, 0x3F, 0x8000)))] * (r.random() < 0.6)
            ops += ['col place %x ' % i + words(*(r.uniform(-30, 30) for _ in range(3)))] * (i not in (3, 4) and r.random() < 0.5)
            ops.append('col %s %x' % (how, i) + (' %x' % r.choice((0, 1, 2, 3, 4, 5, 5, 6, 7, 0xFFFFFFFF)) if how != 'out' else ''))
        cases.append((NORMAL, ops, None))
    # where it stops
    for room, gone, at in ((0, 'map', '4a95d8'), (0, 'stage', '49f6dc'), (0xFFFF, 'mgr', '49f6dc')):
        cases.append((NORMAL, made + ['col room 0 %x' % room, 'col gone ' + gone, 'col first 0 1'], 'fault@' + at))
    cases.append((NORMAL, made + ['col room 0 40', 'col first 0 1'], 'ours@49f6dc'))
    cases.append((NORMAL, ready + ['col gone mgr', 'col rooms'], 'fault@4a8748'))
    startup_run.run(c, 'collision_lists', cases, functions=LIST_FUNCTIONS)
