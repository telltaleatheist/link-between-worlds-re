"""What may hit an enemy (0x004F8254), what it notes of a hit (0x004F7E8C) and what a part of it does (0x004F7784), how a record takes a hit (0x0034C8F0)
and what hitting does to an icicle, a hook and a ball of fire (0x0051228C, 0x0018E508, 0x0018B718), against the original in Unicorn: told of made-up
touches, one after another. After each what is answered, the record, and all of the others that it changes, and after each line every byte of the enemy."""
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
from test_enemy_ground import ROOMS  # noqa: E402
from test_enemy_move import FIELDS, Ground, KIND, KINDS, ME as MOVES, STILL, here, in_room, near, put  # noqa: E402

ME = ['tests/differential/test_enemy_hits.py'] + MOVES
MAY, NOTED, PART, TAKEN = (0x004F8254, 0x3D4), (0x004F7E8C, 0x2D8), (0x004F7784, 0x170), (0x0034C8F0, 0x130)
ICICLE, HOOK = (0x0051228C, 0x54), (0x0018E508, 0xC8)
FIRE = [(0x0018B718, 0x138), (0x0018BC14, 0xF0), (0x0018C364, 0x24)]
DEAD = {**{(at, 'held'): 'another thread making the class' for at in (0x004F7FB0, 0x004F8048, 0x004F80FC, 0x004F77F8, 0x004F789C)},
        (0x004F80AC, 'held'): 'asked just before', (0x004F80B8, 'held'): 'asked just before', (0x0051229C, 'held'): 'both that call it want it shown'}
TIMERS = (0x670, 0x67C, 0x688, 0x694, 0x6A0, 0x6AC, 0x6B8, 0x6C4, 0x6D0, 0x6DC, 0x6E8, 0x6F4, 0x700, 0x70C, 0x718, 0x724, 0x730, 0x73C)
FIELDS.update({'how2': (0x59C, 1), 'marks': (0x4B4, 1), 'found': (0x4B5, 1), 'own_kind': (0x852, 1), 'wave': (0x8A0, 1), 'whirl': (0x8A4, 1)})
FIELDS.update({'t%x' % at: (at, 3) for at in TIMERS})
MAY_HIT, NOTES, PART_HIT, PART_BARE, CLEARED = 0, 1, 2, 3, 0x10
NO_HIT = 0x100
# The sounds, of which the archive has one by its name
QUIET = ['popen 1 1 ffffffff 0 0 0 0 0', 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sid SE_Icicle_BREAK 5']
PLACE = lambda i: i << 22 | 0x15
IDLE = (5, 5, 1.0)
HOOKSHOT, BOOMERANG, TORNADO, WAVE, SWORD, MAGIC = 9, 0xA, 0xB, 0xC, 5, 3
PLAIN = dict(STILL, how=0, marks=0, found=0, own_kind=0, wave=0, whirl=0, **{'t%x' % at: IDLE for at in TIMERS})


def touches(which, some, most=120):
    some = list(some)
    return ['em touch %x ' % which + ' '.join('%x' % (v & ALL) for one in some[i:i + most] for v in one) for i in range(0, len(some), most)]


def record(which, m00=0, kind=0, **more):
    """A record as if hit by a weapon before."""
    return 'em record %x ' % which + ' '.join('%x' % (v & ALL) for v in [m00, 0x77] + [0x3F800000 + i for i in range(6)] + [2 | (kind & 0xFF) << 8 | 1 << 16] + [0x40000000 + i for i in range(3)] + [0x00550007, 0x40200000, 0, 1, 2, 3])


def every(numbers=(0,), blows=(0,), elements=(0, 1, 2, 3, 4, 0xFF)):
    kinds = list(range(0x20)) + [0x7F, 0x80, 0xFF, NO_HIT]
    return [(k, e, b << 28 | 3, n) for n in numbers for b in blows for e in elements for k in kinds]


def timed():
    """Each count that runs, against every weapon and element, and the sword's by each blow."""
    ops = [put(**PLAIN)] + touches(MAY_HIT | CLEARED, every())
    for at in TIMERS:
        for count in ((4, 5, 1.0), (5, 5, 1.0), (6, 5, 1.0), (0, 0x80000000, 0.0)):
            ops += [put(**dict(PLAIN, **{'t%x' % at: count}))] + touches(MAY_HIT | CLEARED, every() + [(SWORD, e, b << 28, 0) for b in range(16) for e in (0, 1)])
    for how in (0x800000, 0x2000000):
        for sand in ((4, 5, 1.0), IDLE):
            ops += [put(**dict(PLAIN, how2=how, t724=sand))] + touches(MAY_HIT | CLEARED, every())
    return ops


def owned():
    """Who it is that hits: one of its own kind, another, none; the same shock wave or whirlwind again."""
    ops = ['em other 2 0 %x 0' % KINDS[KIND][0], 'em other 3 0 7 0', 'em other 4 0 7 1']
    some = every((0, PLACE(2), PLACE(3), PLACE(4)), elements=(0, 1))
    for own in (0, 1):
        ops += [put(**dict(PLAIN, own_kind=own))] + touches(MAY_HIT | CLEARED, some)
    for number in (0, 1, PLACE(3)):
        ops += [put(**dict(PLAIN, wave=number, whirl=0))] + touches(MAY_HIT | CLEARED, every((0, 1, PLACE(3)), elements=(0,)))
        ops += [put(**dict(PLAIN, wave=0, whirl=number))] + touches(MAY_HIT | CLEARED, every((0, 1, PLACE(3)), elements=(0,)))
    return ops


def taken():
    """How the reaction takes each weapon: not at all, as 1, as another number, the high half of it; no reaction; each of the profile's four."""
    ops = [put(**PLAIN)]
    for r in (0, 1, 2, 3, 0xFF):
        ops += ['em asks %x' % r] + touches(MAY_HIT | CLEARED, every(elements=(0,))) + touches(PART_HIT, every(elements=(0,)))
    for v in (0, 1, 2, 0xFF, 0x100, 0x101, 0xFFFF):
        ops += ['em asks 1'] + ['em taken 1 %x %x' % (k, v) for k in range(0x13)] + touches(MAY_HIT | CLEARED, every(elements=(0,))) + touches(PART_HIT, every(elements=(0,)))
    return ops


def twice():
    """Two in a frame: the greater number is kept, by its sign."""
    ops = [put(**PLAIN)]
    for before in (0, 5, 0x12, 0x7F, 0x80, 0xFF):
        for which, at in ((MAY_HIT, 0), (MAY_HIT, 1)):
            for m00 in (0, 0x80000001):
                for k in (0, 4, 5, 6, 0x12, 0x1F, 0x7F, 0x80, 0xFF, NO_HIT):
                    ops += [record(at, m00, before)] + touches(which, [(k, 0, 0x30000003, 7)])
    return ops + touches(MAY_HIT, every(elements=(0, 1)))


def stopped():
    """What the original reads through null: an enemy with no record, told either way, and one that hits with no profile."""
    lost = [put(**PLAIN), 'em gone hit']
    case = lambda ops, stop: (NORMAL, here(*QUIET) + ops, stop)
    return [case(lost + touches(MAY_HIT, [(SWORD, 0, 3, 0)]), 'fault@4f855c'), case(lost + touches(NOTES, [(SWORD, 0, 3, 0)]), 'fault@4f7eac'),
            case(['em other 2 0 ffff 0', put(**dict(PLAIN, own_kind=1))] + touches(MAY_HIT, [(SWORD, 0, 3, PLACE(2))]), 'fault@4f84c4')]


def river():
    """The collision file of a room with water."""
    archive, number, _ = ROOMS['river']
    files = szs_reader.Sarc(szs_reader.yaz0_decompress(szs_reader.open_dump(os.environ['ALBW_DUMP']).read('Archive/%s.szs' % archive)))
    return bytes(files.read(next(e for e in files.entries if e.hash == number)))


def struck(r):
    """An icicle, a hook and a ball of fire told that they hit, by each of the three that tell them."""
    ops = []
    for how in (0, 0x2000000):
        ops += [put(**dict(PLAIN, how2=how, marks=1)), 'em asks 0']
        for gone in (0, 1):
            for which in (NOTES, PART_HIT, PART_BARE):
                for k in (0, 1, HOOKSHOT, NO_HIT):
                    ops += ['em other 2 4 8 %x' % gone] + touches(which, [(k, e, 3, PLACE(2)) for e in (0, 1)])
    hook = lambda i, state, count, caught, far, angle, has: 'em other %x 5 9 0 %x %x %x %x %x %x' % (i, state & 0xFF, count, caught, far, angle, has)
    for state in range(8):
        for count in (0, 1, 2, 0x7FFFFFFF, ALL):
            for caught in (0, 1):
                for far in (0, 1):
                    ops += [put(**PLAIN), hook(2, state, count, caught, far, r.getrandbits(32), r.randrange(4))] + touches(NOTES, [(HOOKSHOT, 0, 3, PLACE(2))] * 2)
    for which in (PART_HIT, PART_BARE, NOTES):
        for k in (HOOKSHOT, 0, 5, NO_HIT):
            for has in range(4):
                ops += [put(**PLAIN), 'em asks 0', hook(2, 0, 0, 0, 0, 0x4000, has)] + touches(which, [(k, 0, 3, PLACE(2)), (k, 0, 3, PLACE(2)), (k, 0, 3, PLACE(3)), (HOOKSHOT, 0, 3, 0)])
    for v in (0, 1):   # a part that doesn't take it, and one that does
        ops += ['em asks 1'] + ['em taken 1 %x %x' % (k, v) for k in range(0x13)] + [hook(2, 0, 0, 0, 0, 0, 1)] + touches(PART_HIT, every((PLACE(2),), elements=(0,)))
    return ops + ['em asks ff'] + touches(PART_HIT, every((PLACE(2),), elements=(0,)))


def firsts():
    """Each that asks what hit it, the first to ask: the original makes the class it asks for then."""
    others = {'icicle': 'em other 2 4 8 0', 'hook': 'em other 2 5 9 0 0 0 0 0 0 0', 'fire': 'em other 2 6 25 0 0 7 0 0 0 1 0 0 3f800000 0 0', 'plain': 'em other 2 0 7 0'}
    return [[put(**dict(PLAIN, how2=0x2000000)), 'em asks 0', other] + touches(which, [(HOOKSHOT, 0, 3, PLACE(2))]) for other in others.values() for which in (NOTES, PART_HIT)]


def burnt(data):
    """A ball of fire that hits, in a room with water: over it or not, near what it came from or far, and what is made in its place."""
    ops, r = ['em asks 0'], random.Random(5242)
    ball = lambda place, start, m4EC=0, none=0, m2E0=0, arg=2.5, linked=0: 'em other 2 6 25 0 %x 7 ' % m4EC + words(*start) + ' %x %x ' % (none, m2E0) + words(*place, arg) + ' %x' % linked
    told = touches(NOTES, [(1, 1, 3, PLACE(2))])
    middle = lambda face: [sum(p[k] for p in face[0]) / 3 for k in range(3)]
    level = [f for f in Ground(data).faces() if f[1][1] > 0.95]
    spots = [[a, b + 1.0, d] for some in ([f for f in level if f[3] == 0xC], [f for f in level if f[3] != 0xC]) for a, b, d in map(middle, r.sample(some, 4))]
    for made in (0, 1):
        ops += ['em pillar %x' % made]
        for how in (0, 0x2000000):
            ops += [put(**dict(PLAIN, how2=how))]
            for place in spots + [[500.0, 1.0, 500.0]]:
                for off in ((0.0, 0.0, 0.0), (1.9, 0.0, 0.5), (0.0, 9.0, 1.9), (3.0, 0.0, 4.0)):
                    for none in (0, 1):
                        ops += [ball(place, [p + d for p, d in zip(place, off)], made, none, r.choice((0, 2, 5)), linked=r.randrange(2))] + told
    ops += ['em pillar 0', put(**dict(PLAIN, how2=0x2000000))]
    for x in near(2.0) + SPECIAL:   # from how far: each compare, and what does not compare
        for z in (0, 0x3F800000, 0x7FC00000):
            ops += ['em other 2 6 25 0 0 7 %x 0 %x 0 0 0 3f800000 0 40200000' % (x, z)] + told
    return ops


def run(c, name, ops, functions, start=None, dead=None, more=(), size=400):
    start = start or here(*QUIET)
    startup_run.run(c, name, [(NORMAL, start + ops[i:i + size], None) for i in range(0, len(ops), size)] + list(more), functions=functions, dead=dead or {}, start=start)


@test('enemy_hits_may', sources=startup_run.SOURCES + ME)
def enemy_hits_may(c):
    """What may hit an enemy: every weapon and element against each of its counts, its own kind, the same wave again, and how its reaction takes each."""
    run(c, 'enemy_hits_may', timed() + owned() + taken() + twice(), [MAY, TAKEN], more=stopped())


@test('enemy_hits_noted', sources=startup_run.SOURCES + ME)
def enemy_hits_noted(c):
    """What an enemy and a part of it note of a hit, and what that does to what hit it: an icicle breaks, a hook catches."""
    run(c, 'enemy_hits_noted', struck(random.Random(524)), [NOTED, PART, ICICLE, HOOK], dead=DEAD, more=[(NORMAL, here(*QUIET) + ops, None) for ops in firsts()])


@test('enemy_hits_fire', sources=startup_run.SOURCES + ME)
def enemy_hits_fire(c):
    """A ball of fire that hits an enemy that stops it."""
    data = river()
    run(c, 'enemy_hits_fire', burnt(data), FIRE, in_room(data) + QUIET, size=len(burnt(data)))
