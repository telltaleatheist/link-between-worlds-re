"""What an enemy notes of the ground and walls it is told of (0x004F4A68, src/game/enemies/enemy_hit.cpp), what every placed actor does (0x001507A8,
0x0014D9D8), and what counts as ground (0x005895C4), against the original in Unicorn: told of made-up faces, one after another. After each face what is
answered and all that is noted, and after each line of them every byte of the enemy."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import szs_reader  # noqa: E402
from check import test  # noqa: E402
from test_collision import words  # noqa: E402
from test_collision_tree import ALL, NORMAL, SPECIAL  # noqa: E402
from test_enemy_move import FAR, FIELDS, Ground, ME as MOVES, SINKS, STANDS, STILL, cased, here, in_room, near, put, walks  # noqa: E402

ME = ['tests/differential/test_enemy_ground.py'] + MOVES
LISTENER = [(0x004F4A68, 0x464), (0x004F4F00, 0xFC)]
NOTES, IS_GROUND, BELT = [(0x0014D9D8, 0x21C), (0x001507A8, 0x30)], [(0x005895C4, 0x18), (0x005895FC, 0xA8)], [(0x005445F8, 0x44)]
DEAD = {(0x004F4B84, 'held'): 'a face of the type 6 was just noted, so it is among those met',
        (0x004F4CCC, 'held'): 'asked just before', (0x004F4D54, 'held'): 'asked just before',
        (0x004F4CF0, 'held'): 'another thread making the class', (0x004F4D78, 'held'): 'another thread making the class',
        **{(at, 'failed'): 'type 6 with the surface 0xF or 0x18 counted already' for at in (0x004F4E8C, 0x004F4E90, 0x004F4E94, 0x004F4F04)},
        **{(at, 'held'): 'type 6 with the surface 0xF or 0x18 counted already' for at in (0x004F4F0C, 0x004F4F10)}}
FIELDS.update({'ledge': (0x848, 1), 'sand': (0x849, 1), 'heard': (0x8B4, 1), 'indoors': (0x8B6, 1), 'under': (0x3CE, 1), 'stands': (0x5A4, 1)})
# What each line of faces sets out from: a wide enemy that heard of ground before, with nothing that tells one face from another
PLAIN = dict(STILL, mask=ALL, radius=0.6, was=(0.0, 0.0, 0.0), ledge=0, sand=0, heard=0, indoors=0, under=0, stands=0, mode=0, keeps=0)
ENEMY, ACTOR, GROUND, LEANING = range(4)
SURFACES = (0, 6, 0xB, 0xC, 0xF, 0x10, 0x12, 0x13, 0x18)
UP = 0x3F800000
EDGES = [v for at in (-0.995, -0.95, -0.017453292, -0.01744999922811985, 0.0, 0.0010000000474974513, 0.01744999922811985, 0.017453292, 0.1, 0.6, 0.707, 0.8, 0.9, 0.99, 0.995, 1.0) for v in (near(at) if at else (0, 1, 0x80000000, 0x80000001))]
PLACE = lambda i: i << 22 | 0x15


def one(type_, surface=0, up=UP, bits=0x3000, seen=0, over=0, color=0, side=(0x3E99999A, 0xBE4CCCCD), along=UP, number=0):
    """A face of a type and a surface; and what was noted before it."""
    return (bits, seen, over, type_ | surface << 5 | color << 12, side[0], up, side[1], along, number)


def faces(which, some, most=250):
    some = list(some)
    return ['em face %x ' % which + ' '.join('%x' % (v & ALL) for face in some[i:i + most] for v in face) for i in range(0, len(some), most)]


def every(up):
    return [one(t, s, up) for t in range(32) for s in range(64)]


def compared(types=range(12)):
    """Each compare of how far a face looks up, a step of a float to each side and with what does not compare."""
    return [one(t, s, up) for up in EDGES + SPECIAL for t in types for s in SURFACES]


def kinds():
    ops = []
    for up in (UP, 0x3F000000, 0, 0xBF800000):
        ops += [put(**PLAIN)] + faces(ENEMY, every(up))
    return ops


def slopes():
    ops = [put(**PLAIN)] + faces(ENEMY, compared())
    for more in (dict(heard=1), dict(heard=1, stands=0x400000), dict(keeps=1), dict(indoors=1, mode=2)):
        ops += [put(**dict(PLAIN, **more))] + faces(ENEMY, compared((3, 4, 6, 7)))
    for bits in (0x1000000, 0x1800000, 0x40000, 0x40500, 0):   # moved out of what is over it; the slope noted already; on sand
        ops += [put(**PLAIN)] + faces(ENEMY, [(bits,) + face[1:] for face in compared((1, 3, 6, 7))])
    return ops


def flags():
    """What the enemy is, both ways of each, on each kind of face."""
    some = [one(t, s, up, seen=seen) for t in (0, 1, 3, 4, 6, 7, 10, 11, 31) for s in SURFACES for up in (UP, 0x3F000000, 0xBF7FF000) for seen in (0, 8)]
    ops = []
    for n in range(256):
        bit = lambda i: n >> i & 1
        ops += [put(**dict(PLAIN, heard=bit(0), ledge=bit(1), stands=0x400000 * bit(2), radius=(0.6, 0.3)[bit(3)], was=(0.0, (0.0, 5.0)[bit(4)], 0.0), mode=(0, 2)[bit(5)], indoors=bit(6), keeps=bit(7)))]
        ops += faces(ENEMY, some[n % 3::3])
    for mask in [1 << t for t in range(32)] + [0, 0x41F]:
        ops += [put(**dict(PLAIN, mask=mask))] + faces(ENEMY, [one(t, s) for t in range(32) for s in (0, 6)])
    low = dict(PLAIN, heard=1, stands=0x400000)
    for radius in near(0.5) + SPECIAL:
        ops += [put(**dict(low, radius=radius))] + faces(ENEMY, [one(1), one(3), one(1, up=0x3F000000)])
    for y in near(1.85) + near(1.8500001430511475) + SPECIAL:   # each face is told of 2 up
        ops += [put(**dict(low, was=(0.0, y, 0.0)))] + faces(ENEMY, [one(1), one(3), one(7, 0xC)])
    return ops


def edges(r):
    """The first edge is kept and which way it looks: noted before or not, and ways that do not compare or have no length."""
    ops = [put(**PLAIN)]
    drawn = lambda: r.choice(SPECIAL) if r.random() < 0.3 else r.choice((0, 0x3F000000, 0xBF000000, r.getrandbits(32)))
    some = []
    for _ in range(1500):
        some.append(one(r.choice((3, 4, 5, 6, 0)), r.choice((0, 0, 0xF, 0x18, 0x12)), drawn(), seen=r.choice((0, 0, 1, 7, 8, 0x10, 0x20, 0x40, 0x80, ALL)), over=r.getrandbits(32), side=(drawn(), drawn()), color=r.randrange(16)))
    return ops + faces(ENEMY, some)


def others():
    """Who it stands on: a belt, the sand, a floor that breaks, one that is gone or is none of them."""
    ops = []
    on = [one(t, s, up, bits=bits, number=PLACE(i)) for i in (2, 3, 4) for t in (0, 1, 3, 4, 5, 6, 7, 10) for s in (0, 6, 0xF) for up in (UP, 0x3F000000) for bits in (0, 0x100, 0x400, 0x500)]
    on += [one(1, number=v) for v in (0, 0x15, 2 << 22, 5 << 22 | 0x15)]
    speeds = lambda *v: ' '.join('%x' % k for k in v)
    sets = [('plain', 0, 3, 0, ''), ('sand', 1, 0x19, 0, speeds(UP, 0x40000000, 0xC0400000)), ('sand', 1, 5, 0, speeds(1, 2, 3)), ('floor', 2, 7, 0, ''), ('floor', 2, 0x19, 0, ''),
            ('gone sand', 1, 0x19, 1, speeds(4, 5, 6)), ('gone floor', 2, 7, 1, ''), ('belt', 3, 0xA, 0, speeds(UP, 0x3F000000, 0x3DCCCCCD, 0, 1)), ('back', 3, 0xA, 0, speeds(UP, 0xBF000000, 0x3DCCCCCD, 1, 1)),
            ('still', 3, 0xA, 0, speeds(UP, UP, UP, 1, 0)), ('gone belt', 3, 0xA, 1, speeds(UP, UP, UP, 0, 1)), ('two', 3, 0xA, 0, speeds(0, 0x80000000, UP, 2, 0xFF))]
    for k in range(0, len(sets), 3):
        ops += ['em other %x %x %x %x %s' % (2 + i, *row[1:]) for i, row in enumerate(sets[k:k + 3])]
        for sand in (0, 1):
            for mode in (0, 5):
                ops += [put(**dict(PLAIN, sand=sand, mode=mode))] + faces(ENEMY, on)
    ops.append(put(**PLAIN))
    for a in SPECIAL + [UP, 0xBF000000]:
        for b in SPECIAL + [0x3E000000]:
            for back in (0, 1):
                ops += ['em other 2 3 a 0 ' + speeds(a, UP, b, back, 1), 'em other 3 3 a 0 ' + speeds(UP, a, b, back, 1)] + faces(ENEMY, [one(1, number=PLACE(2)), one(1, number=PLACE(3))])
    return ops


def noted(r):
    """0x001507A8: every type with every surface; the ground's compares; and how far a face pushes it against the two numbers."""
    ops = []
    for under in (0, 1):
        ops += [put(**dict(PLAIN, under=under))]
        for up in (UP, 0x3F666666, 0):
            ops += faces(ACTOR, every(up))
        ops += faces(ACTOR, compared((0, 1, 2, 3, 6, 7)))
    ops += faces(ACTOR, [one(t, 5, color=color) for t in (0, 1, 3) for color in range(16)])
    for least in SPECIAL + near(1.0) + [0]:
        ops += ['em least %x 0' % least] + faces(ACTOR, [one(t, 9, up, along=v) for t in (0, 1, 3) for up in (UP, 0) for v in SPECIAL + near(1.0)])
        ops += ['em least 0 %x' % least] + faces(ACTOR, [one(t, 9, up, along=v) for t in (0, 1, 3) for up in (UP, 0) for v in SPECIAL + near(1.0)])
    drawn = [one(r.randrange(32), r.randrange(64), r.choice(EDGES + SPECIAL), seen=r.getrandbits(32), over=r.getrandbits(32), color=r.randrange(16), along=r.choice(SPECIAL + near(1.0))) for _ in range(1500)]
    return ops + ['em least ff7fffff ff7fffff'] + faces(ACTOR, drawn)


def mixed(r, n):
    """Drawn enemies told of drawn faces."""
    ops = ['em other 2 1 19 0 1 2 3', 'em other 3 2 7 0', 'em other 4 3 a 0 3f800000 3f000000 3dcccccd 0 1']
    for _ in range(n):
        ops += [put(**dict(PLAIN, ledge=r.random() < 0.3, sand=r.random() < 0.5, heard=r.random() < 0.7, indoors=r.random() < 0.5, under=r.random() < 0.5, stands=r.choice((0, 0x400000)), mode=r.choice((0, 1, 2, 5)),
                           keeps=r.random() < 0.2, radius=r.choice((0.3, 0.6)), mask=r.choice((ALL, 0x41F, r.getrandbits(32))), was=(0.0, r.choice((0.0, 1.9, 3.0)), 0.0)))]
        ops += faces(ENEMY, [one(r.choice((r.randrange(32), r.randrange(8))), r.choice(SURFACES + (r.randrange(64),)), r.choice(EDGES + [UP] * 20 + SPECIAL), bits=r.choice((0, 0x3000, 0x3000, r.getrandbits(32))),
                                 seen=r.choice((0, r.getrandbits(32))), over=r.getrandbits(32), color=r.randrange(16), along=r.choice((0, UP, 0x7FC00000)), number=r.choice((0, 0, PLACE(2), PLACE(3), PLACE(4), 3 << 22))) for _ in range(20)])
    return ops


# Rooms of the player's by the archive and the collision file's hash in it, with the faces an enemy comes to there: a type and a surface each
ROOMS = {'river': ('FieldLight33', 0xE186C08A, ((1, 0xC), (7, 0xC), (6, 0xF), (6, 0x12), (5, 0x12), (4, 0x13), (3, 1), (4, 3), (1, 4))),
         'lava': ('CaveLight25', 0xBF992446, ((7, 0xB), (10, 0), (6, 0x12), (4, 0x12), (3, 2), (4, 2), (1, 2))),
         'swamp': ('FieldDark31', 0xD78F4879, ((7, 6), (7, 6)))}


def in_place(c, name):
    archive, number, kinds = ROOMS[name]
    files = szs_reader.Sarc(szs_reader.yaz0_decompress(szs_reader.open_dump(os.environ['ALBW_DUMP']).read('Archive/%s.szs' % archive)))
    data = bytes(files.read(next(e for e in files.entries if e.hash == number)))
    faces, r = Ground(data).faces(), random.Random(name)
    start, cases = in_room(data), []
    for kind in kinds:
        ops = ['em own']
        some = [f for f in faces if kind == f[2:]]
        for _ in range(6):
            face = r.choice(some)
            up = face[1][1]
            what = 'wall' if abs(up) <= 0.2 else 'slope' if 0.2 < up <= 0.95 else 'floor' if up > 0.95 else None
            if not what:
                continue
            if face[2] == 10:
                what = 'water'
            place, way = walks(r, [face], what)
            radius = r.choice((0.4, 0.3, 0.7))
            ops += [put(**dict(STILL, at=place, was=place, way=way, radius=radius, wanted=radius, middle=(0.0, radius, 0.0), mask=r.choice((ALL, 0x41F)), how=STANDS | r.choice((0, FAR)) | r.choice((0, SINKS)),
                               keeps=r.random() < 0.3, mode=r.choice((0, 0, 2)), indoors=r.random() < 0.5, heard=0, ledge=0))]
            ops += ['em frame 1'] * 15
        cases.append((NORMAL, start + ops, None))
    startup_run.run(c, 'enemy_ground_' + name, cases, functions=[], start=start)


def run(c, name, ops, functions, size=400, more=()):
    start = here()
    startup_run.run(c, name, [(NORMAL, start + some, None) for some in cased(ops, size)] + list(more), functions=functions, start=start)


@test('enemy_ground_faces', sources=startup_run.SOURCES + ME)
def enemy_ground_faces(c):
    """An enemy told of every kind of face; each compare of how it leans, to each side and with what does not compare; and which way the first edge looks."""
    run(c, 'enemy_ground_faces', kinds() + ['em gone effects'] + kinds()[:3], [])
    run(c, 'enemy_ground_faces', slopes(), [])
    run(c, 'enemy_ground_faces', edges(random.Random(524)), [])


@test('enemy_ground_flags', sources=startup_run.SOURCES + ME)
def enemy_ground_flags(c):
    """All an enemy's flags that say whether a face counts, both ways of each; who it stands on; and drawn enemies on drawn faces."""
    start = here()
    lost = start + ['em other 2 0 ffff 0', put(**PLAIN)] + faces(ENEMY, [one(1, number=PLACE(2))])
    ops = [flags(), others(), kinds()[:4] + slopes() + mixed(random.Random(5240), 150)]
    cases = [(NORMAL, start + some, None) for some in ops] + [(NORMAL, lost, 'fault@588be8')]
    startup_run.run(c, 'enemy_ground_flags', cases, dead=DEAD, functions=LISTENER + BELT, start=start)


@test('enemy_ground_noted', sources=startup_run.SOURCES + ME)
def enemy_ground_noted(c):
    """What every placed actor notes of a face, and which faces are ground to stand on."""
    ground = [op for which in (GROUND, LEANING) for op in [f for up in (UP, 0, 0x3F000000) for f in faces(which, every(up))] + faces(which, compared())]
    start = here()
    startup_run.run(c, 'enemy_ground_noted', [(NORMAL, start + noted(random.Random(5241)), None), (NORMAL, start + ground, None)], functions=NOTES + IS_GROUND, start=start)


for _name in ROOMS:
    def _run(c, name=_name):
        in_place(c, name)
    _run.__doc__ = "Enemies walked over and against the %s's floors, edges, walls and pools, step by step." % _name
    test('enemy_ground_' + _name, sources=startup_run.SOURCES + ME)(_run)
