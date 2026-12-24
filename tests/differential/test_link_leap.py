"""How far down Link leaps from a ledge (src/game/player/link_leap.cpp; docs/link.md, "Off a ledge"), and the sound as he lands, against the
original in Unicorn: what counts of all a leap's ball can meet, by itself; the ball sent from place to place in rooms of the player's own files;
and his landing on each kind of ground."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision_rooms import file_of  # noqa: E402
from test_link_asks import NAN, INF, ask, at, house  # noqa: E402
from test_link_step import NORMAL  # noqa: E402
from test_link_walks import ME as WALKS, PLACES, begin, world  # noqa: E402

ME = ['tests/differential/test_link_leap.py'] + WALKS
JUMP, UP = 0x13, (0.0, 1.0, 0.0)
# A tenth and 0.99, the least and the most a face may look up, each with the number just under and just over it
EDGES = [n + k for n in (0x3DCCCCCD, 0x3F7D70A4) for k in (-1, 0, 1)]


def meets(kind, normal, edges=1, walls=1, facing=0, way=0):
    return ask('meets', kind, *normal, edges, walls, facing, way)


@test('link_leap_counts', sources=startup_run.SOURCES + ME)
def link_leap_counts(c):
    ops = [meets(ground << 5 | what, normal, edges, walls) for ground in (0, 0x12, JUMP, 0x33) for what in range(0x20)
           for normal, edges, walls in (((0.0, 0.5, 0.5), 1, 1), ((0.0, 0.5, 0.5), 0, 0))]
    ops += [meets(kind, (0.3, up, -0.4), edges, walls) for kind in (3, 6, JUMP << 5 | 2, JUMP << 5 | 4) for up in EDGES + [0, 0x80000000, 0xBF000000, NAN, INF, 1] for edges, walls in ((1, 1), (0, 0), (0, 1))]
    ops += [meets(JUMP << 5 | 2, normal, facing=1, way=way) for way in (0, 0x40000000, 0x7FFFFFFF, 0xC0000000, 0x12345678) for normal in ((0.0, 0.5, 1.0), (1.0, 0.5, 0.0), (-0.6, 0.5, -0.6), (0.0, 1.0, 0.0), (NAN, 0.5, 0.0))]
    ops += [meets(JUMP << 5 | 0x802, (0.0, 0.5, 1.0), 0x80, 0, 0x80)]
    start = house()
    startup_run.run(c, 'link_leap_counts', [(NORMAL, start + ops, None)], functions=(), start=start)


# As kind 0 asks (0x00347FE8): how far ahead and how far down
ASKED = ((1.5, 3.0), (3.5, 6.0), (1.25, 3.0), (1.75, 6.0), (3.0, 9.0), (0.5, 3.0), (2.5, 6.0))
EIGHTH = 0x20000000


def leaps(name, seed, top, by):
    """From places drawn on the floors: each eighth of a turn with what is asked for it, and balls of all sizes on ways of all lengths."""
    faces, r = file_of(PLACES[name][0], PLACES[name][1]), random.Random(seed)
    ops = begin((0.0, 0.0, 0.0))
    for _ in range(by):
        x, y, z = faces.floor(r, top)
        ops += [at(x, y, z)] + [ask('leap', EIGHTH * r.randrange(8), *how) for how in r.sample(ASKED, 3)]
        ops += [ask('ball', x, y + 0.4, z, x + r.uniform(-4, 4), y + r.uniform(-4, 4), z + r.uniform(-4, 4), r.choice((0.05, 0.2, 0.4, 1.0)), r.randrange(2), r.randrange(2))]
    x, y, z = faces.floor(r, top)
    return ops + [at(x, y, z)] + [ask('leap', r.getrandbits(32), far, down) for far, down in ((0.0, 0.0), (0.0, 6.0), (NAN, 1.0), (1.0, NAN), (0.8, 0.8), (-2.0, 3.0), (2.0, -3.0))]


def _register(name, seed, top):
    @test('link_leap_' + name, sources=startup_run.SOURCES + ME)
    def by_chance(c):
        start = world(name)
        startup_run.run(c, 'link_leap_' + name, [(NORMAL, start + leaps(name, seed + i, top, 24), None) for i in range(3)], functions=(), start=start)
    by_chance.__doc__ = 'Leaps from places drawn ' + WHERE[name]


WHERE = {'field': 'before his house, where there are ledges to leap from', 'pool': "in the water dungeon's first room"}
for _name, _seed, _top in (('field', 11, 4.0), ('pool', 21, 3.0)):
    _register(_name, _seed, _top)


@test('link_leap_lands', sources=startup_run.SOURCES + ME)
def link_leap_lands(c):
    """On each kind of ground, and with no Link for the sound system."""
    start = house()
    startup_run.run(c, 'link_leap_lands', [(NORMAL, start + ['la frames 1'] + [op for kind in range(25) for op in (ask('lands', kind), 'la frames 1')] + [ask('lands', 0, 0)], None)], functions=(), start=start)
