"""The collision's start and end and its files (src/game/collision; docs/collision.md), against the original in Unicorn: its loader and
what goes flat along walls needs, made and ended, with no room at each allocation; the player's own collision files, read whole by both
sides; files made up, their floats and places drawn on purpose, and cut short before each thing that is read of them."""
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
