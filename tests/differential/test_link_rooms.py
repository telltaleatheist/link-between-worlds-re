"""Link held by the balls in rooms of the player's own (docs/link.md, "The balls that hold him"), with nothing of the collision answered by the test,
against the original in Unicorn. Dozens of his steps one after the other, each from where the last left him: standing, into a wall, along it, into a corner,
up and down a slope, off an edge, down onto the floor, and drawn. In each: the faces gathered round him, every ball in order with where he is then, and
every byte of him after it. Where he moves by himself (0x0034097C) the edges are looked for and the places he can be put back at kept, too."""
import math
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision import ONE as TURN, words  # noqa: E402
from test_collision_rooms import ME as COLLISION, files_of  # noqa: E402
from test_link_balls import ME as BALLS  # noqa: E402
from test_link_good_place import FIELD, HERE, PLAIN as KEEPS  # noqa: E402
from test_link_step import NORMAL, ONE, PLAIN, READY, b, put  # noqa: E402

ME = ['tests/differential/test_link_rooms.py', 'tests/differential/test_link_good_place.py'] + BALLS + COLLISION
# His machine lets his places be kept, and those he has: five far apart
KEPT = {n: v for n, v in KEEPS.items() if n in ('request', 'frames', 'mcd', 'keeps') or (n[0] == 'm' and n != 'mcd' and 0x64 <= int(n[1:], 16) < 0x130)}


def room(stage, path, more):
    """A room of a stage with its file where it lies, in the lists of every room, and one more, which can be moved, at a place. The room is the map's field's."""
    other, place = more
    return ['lt on', 'lt actor 1 %x 0 %x 0' % (HERE, FIELD), 'brec 4 %s.szs' % stage, 'tfile World/Byaml/%s_stage.byaml' % stage, 'tstage 2', 'tsystem 0 0 0', 'col on', 'col gone mgr', 'col mgr', 'col link 0', 'col rooms',
            'col still ' + path, 'col place 0 ' + words(0.0, 0.0, 0.0), 'col update 0', 'col as 0 %x 1 0 0' % HERE, 'col room 0 ffff', 'col last 0 0',
            'col moved ' + other, 'col turn 1 ' + words(*TURN), 'col at 1 ' + words(*place), 'col update 1', 'col as 1 42 1 0 0', 'col room 1 ffff', 'col last 1 1', 'lst holds f']


def walk(at, legs, how=0, **fields):
    """From `at`, for each leg so many steps, each from where the last left him, with the speed (x, y, z)."""
    x, y, z = map(b, at)
    ops = ['lst quiet', put(**{**PLAIN, **KEPT, 'state': 0, 'nowall': 1, 'ground': 0, 'm166': 1, 'atx': x, 'aty': y, 'atz': z, 'lastx': x, 'lasty': y, 'lastz': z, **fields})]
    for steps, speed in legs:
        for _ in range(steps):
            ops += ['lst from', put(speedx=b(speed[0]), speedy=b(speed[1]), speedz=b(speed[2])), 'lst step %x' % how]
    return ops


DOWN = -0.05
# The room 0 of the water dungeon: a pool, 2.5 deep, round a floor of 6.5 by 5, and past it on two sides, from x 6.5 on, a floor with a slope up to 2.5.
WATER = {
    'stands': [walk((-7.5, 0, -3), [(8, (0, DOWN, 0))]), walk((-7.5, 0.3, -3), [(8, (0, -0.1, 0))], m167=1, m17c=b(0.6), m180=b(1.5))],
    'wall': [walk((-7.5, 0, -3), [(16, (-0.15, DOWN, 0)), (24, (-0.1, DOWN, 0.12)), (8, (0.1, DOWN, 0))])],   # into it, along it into the corner, and out
    'slope': [walk((-7.5, 0, -3), [(40, (-0.05, DOWN, -0.2)), (16, (0, DOWN, 0.2))])],
    'edge': [walk((0, 0, -3), [(24, (0.2, -0.1, 0)), (16, (0.05, -0.2, 0.1))]), walk((-7.5, 0, -2), [(12, (0.3, DOWN, 0)), (14, (0, -0.3, 0))]),
             walk((-4.5, -1.5, -2), [(10, (0.05, -0.2, 0))], state=0x46)],   # the pool's floor is one he falls through
    'falls': [walk((-7.5, 4, -3), [(20, (0, -0.3, 0))]), walk((0, 3, -3), [(8, (0.02, -0.7, 0.03))]), walk((-8.7, 3, -0.5), [(24, (-0.1, -0.25, 0.1))])],
    'fast': [walk((-7.5, 0, -3), [(4, (-0.9, DOWN, 0)), (4, (-0.5, DOWN, 0.9)), (4, (1.1, DOWN, -0.8))]), walk((0, 0, -5), [(8, (0.7, -0.4, 0.6))])]}
STATES = (0, 0, 0, 7, 0x45, 0x46, 0x3C, 0x2A)


def drawn(r, faces, walks, base):
    """From places on the room's floors, on ways that turn every few steps."""
    ops = []
    for _ in range(walks):
        at = faces.floor(r, base + 6.0)
        at[1] += r.choice((0.0, 0.0, 0.5))
        legs = []
        for _ in range(4):
            angle, far = r.uniform(0, 2 * math.pi), r.choice((0.1, 0.15, 0.2, 0.5, 0.9))
            legs.append((7, (far * math.cos(angle), r.choice((DOWN, -0.1, -0.3, 0.1)), far * math.sin(angle))))
        ops += walk(at, legs, r.random() < 0.2, state=r.choice(STATES), m167=r.random() < 0.3, m17c=b(at[1] + 0.6), m180=b(r.choice((0.7, 1.0, 1.5))), m52d=r.random() < 0.2, free=ONE)
    for _ in range(24):   # held once, with nothing gathered before
        to = faces.floor(r, base + 6.0)
        was = [v + r.uniform(-0.6, 0.6) for v in to]
        at = {n + c: b(v) for n, place in (('at', to), ('last', was)) for c, v in zip('xyz', place)}
        ops += [put(**{**PLAIN, 'nowall': 1, 'm166': 1, 'm16c': 0, 'm16e': 0, 'm4b9': 0, 'm4ba': 0, 'state': r.choice(STATES), 'm167': r.random() < 0.5, 'm17c': b(to[1] + 0.6), 'm180': ONE, **at}),
                'lst hold %x %x' % (r.random() < 0.8, r.random() < 0.8)]
    return ops


def some(c, name, which):
    start = READY + room('DungeonWater1', 'MapActor/dgn_Water1F00.kcl', ('MapActor/dgn_Water1F_MoveFloor_In.kcl', (5.0, 0.2, -2.0)))
    startup_run.run(c, name, [(NORMAL, start + sum(WATER[n], []), None) for n in which], functions=(), start=start)


@test('link_rooms', sources=startup_run.SOURCES + ME)
def link_rooms(c):
    """Each thing he does by itself."""
    some(c, 'link_rooms', ('stands', 'wall', 'slope'))


@test('link_rooms_edge', sources=startup_run.SOURCES + ME)
def link_rooms_edge(c):
    """And over the edge."""
    some(c, 'link_rooms_edge', ('edge', 'falls', 'fast'))


def _register(name, stage, which, more, base):
    @test('link_rooms_' + name, sources=startup_run.SOURCES + ME)
    def drawn_in(c):
        start = READY + room(stage, 'MapActor/' + which, more)
        startup_run.run(c, 'link_rooms_' + name, [(NORMAL, start + drawn(random.Random(4870 + len(name)), files_of(name)[0][1], 14, base), None)], functions=(), start=start)
    drawn_in.__doc__ = "On drawn ways through a room of the %s dungeon." % name


_register('water', 'DungeonWater1', 'dgn_Water1F00.kcl', ('MapActor/dgn_Water1F_MoveFloor_In.kcl', (-5.0, 0.0, -2.0)), 0.0)
_register('ice', 'DungeonIce1', 'dgn_Ice00.kcl', ('MapActor/dgn_Ice_Girder5mSpin.kcl', (5.0, 91.0, 0.0)), 90.0)
