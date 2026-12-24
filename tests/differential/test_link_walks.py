"""Link walks through real rooms (docs/link.md, "Run whole"): his own frame, one after the other as the world runs an actor's, with the stick held,
against the original in Unicorn. His last place is kept (0x0014DDEC), the stick read, his weight, his step with its balls and its edges, what he touched and
where he last stood well, on the player's own collision files; and after every frame every byte of him and of his parts. Three things are answered: his
machine's frame, which makes him go where the stick says; what is shown of him; and the search for a wall to go into, which finds none."""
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
from test_collision_rooms import file_of  # noqa: E402
from test_link_frame import QUIET, STILL  # noqa: E402
from test_link_rooms import DOWN, KEPT, ME as ROOMS, room  # noqa: E402
from test_link_step import NORMAL, PLAIN, READY, b, put  # noqa: E402

ME = ['tests/differential/test_link_walks.py', 'tests/differential/test_link_frame.py'] + ROOMS
AWAY = (100.0, 0.0, 100.0)
# The stage, the room's file and one more, with where it lies: before his house and in it nothing near; in the pool of the water dungeon its water, as high as its rail ends
PLACES = {'house': ('IndoorLight1', 'idr_Link', 'idr_Rental', AWAY), 'field': ('FieldLight27', 'fld_o_2C', 'fld_o_2C', AWAY),
          'pool': ('DungeonWater1', 'dgn_Water1F00', 'dgn_WaterSurfaceEnt', (0.5, -0.5, -3.0))}
FAST = 0.11   # how far a frame he is asked to go with the stick all the way


def world(name):
    stage, path, more, where = PLACES[name]
    return READY + ['lf whole'] + room(stage, 'MapActor/%s.kcl' % path, ('MapActor/%s.kcl' % more, where))


def begin(at, **fields):
    """He is put at a place, on nothing yet, with nothing asked of him."""
    x, y, z = map(b, at)
    own = dict(state=0, ground=0, m166=1, speedx=0, speedy=b(DOWN), speedz=0, atx=x, aty=y, atz=z, lastx=x, lasty=y, lastz=z)
    return ['lst quiet', put(**{**STILL, **PLAIN, **KEPT, **own, **fields})] + QUIET + ['lst say search c3bae 0', 'lf walks %x' % b(FAST)]


def walk(at, legs, **fields):
    """From `at`, for each leg so many frames with the stick held a way: a turn in degrees, 0 to the right and 90 up, and how far."""
    ops = begin(at, **fields)
    for frames, turn, far in legs:
        ops += ['lf stick %x %x' % (b(far * math.cos(math.radians(turn))), b(far * math.sin(math.radians(turn))))] + ['lf play 1'] * frames
    return ops


WALKS = {
    'house': [walk((0, 0, -5), [(6, 0, 0), (50, 0, 1), (30, 90, 1), (45, 180, 0.6)]),   # he stands, goes against what is one unit high there, along it to the wall, and along that
              walk((0, 0, -3.5), [(80, 250, 1)]),   # out through the door, where the room ends, and down for good
              walk((3.5, 2.5, -6), [(20, 0, 0), (40, 180, 1), (15, 45, 1)]),   # down onto it, and off it
              walk((5, 0, -6.7), [(18, 235, 1)])],   # under it, where he doesn't fit
    'field': [walk((1.5, 3, -5.8), [(6, 0, 0), (50, 90, 1), (12, 0, 0)]),   # off the hill of his house, and on
              walk((-2, 3, 3), [(24, 180, 1), (40, 270, 1), (20, 315, 0.5)]),
              walk((8, 0, -12), [(45, 0, 1), (40, 120, 1)])],   # along the bank
    'pool': [walk((-7.5, 0, -2), [(60, 0, 1), (30, 90, 1), (40, 180, 1)]), walk((0, 0, -3), [(50, 200, 1), (30, 20, 1)]), walk((-5, 2, -3), [(40, 0, 0.5)], state=0x3B),
             walk((1.1, 0, 1.1), [(9, 315, 1)]) + walk((-1.45, 0, 0.4), [(9, 35, 1)])]   # in the doorway: its wall is between him and where he would be off the edge
}


def drawn(r, faces, walks, top):
    """From places on the floors, with the stick turned or let go of every few frames, and now and then an event that runs."""
    ops = []
    for _ in range(walks):
        at = faces.floor(r, top)
        at[1] += r.choice((0.0, 0.0, 0.5))
        ops += begin(at, state=r.choice((0, 0, 0, 7, 0x45)))
        ops += ['lf yaw %x' % r.getrandbits(32)]
        for _ in range(4):
            turn, far = r.uniform(0, 360), r.choice((0.0, 0.4, 1.0, 1.0, 1.0))
            ops += ['lf stick %x %x' % (b(far * math.cos(math.radians(turn))), b(far * math.sin(math.radians(turn))))] + ['lf play 1'] * r.randrange(4, 14)
        if r.random() < 0.3:
            ops += ['lf event o', 'lf play 3', 'lf event n', 'lf play 2']
    return ops


def _register(name, seed, top):
    @test('link_walks_' + name, sources=startup_run.SOURCES + ME)
    def by_hand(c):
        start = world(name)
        startup_run.run(c, 'link_walks_' + name, [(NORMAL, start + ops, None) for ops in WALKS[name]], functions=(), start=start)

    @test('link_walks_%s_drawn' % name, sources=startup_run.SOURCES + ME)
    def by_chance(c):
        start = world(name)
        faces = file_of(PLACES[name][0], PLACES[name][1])
        startup_run.run(c, 'link_walks_%s_drawn' % name, [(NORMAL, start + drawn(random.Random(seed), faces, 8, top), None)], functions=(), start=start)
    by_hand.__doc__, by_chance.__doc__ = WHERE[name] + ', each walk with a way of its own.', WHERE[name] + ', on ways that are drawn.'


WHERE = {'house': 'In his house', 'field': 'Before his house', 'pool': "In the water dungeon's first room, with its pool full"}
for _name, _seed, _top in (('house', 1, 2.0), ('field', 2, 4.0), ('pool', 3, 3.0)):
    _register(_name, _seed, _top)
