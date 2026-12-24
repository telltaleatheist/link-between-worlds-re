"""Link swims (src/game/player/action_swim.cpp; docs/link.md, "Swimming"), against the original in Unicorn: in the pool of the water dungeon's
first room, his whole frame, one after the other as the world runs an actor's, from the floor into the water, about in it and out of it; and each
of the five states' own frames with every number they look at put just so. After each every byte of him, of his parts and of the action, and every
sound asked for, in order."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_asks import frames, press, stick  # noqa: E402
from test_link_step import NORMAL, b  # noqa: E402
from test_link_walks import ME as WALKS, begin, walk, world  # noqa: E402

ME = ['tests/differential/test_link_swim.py'] + WALKS
DIVE, STROKE = 1, 2   # their buttons
WAIT, ACCEL, LAND, UNDER, FLOWING = STATES = range(0x3F, 0x44)
NAN = float('nan')
FUNCTIONS = [(0x002DD468, 44), (0x002DD494, 28), (0x002DCAE4, 344), (0x002DCC3C, 2092), (0x00377288, 116)]


def words(verb, fields):
    return verb + ''.join(' %s %x' % (n, b(v) if isinstance(v, float) else v & 0xFFFFFFFF) for n, v in fields.items())


def put(**fields):
    return words('lf put', fields)


def set_(**fields):
    return words('la set', fields)


def pushed(far):
    """How far the stick is, for a state's frame alone, which does not read it."""
    return 'la ask stick %x 0 12345678 0' % b(far)


# The room: a floor in the middle (x -3.5 to 3.5, z -6 to -1.5), water half a unit lower round it, and other floors from x -6.5 and 6.5 on. Where
# the water meets a floor the wall between them, half a unit high, is marked as a way out.
IN = (-5.0, -0.5, -3.0)
WET, DRY = dict(groundis=0x80, groundkind=0xC), dict(groundis=0, groundkind=0)
GROUNDS = [WET, dict(groundis=0x80, groundkind=0xB), dict(groundis=0x7F, groundkind=0xC), DRY]
STANDS = [dict(ground=0, stood=0), dict(ground=1, stood=0), dict(ground=8, stood=0), dict(ground=6, stood=0), dict(ground=0, stood=1)]
MOVING = dict(speedx=0.03, speedy=-0.01, speedz=-0.02)


def ask(state, *after):
    return ['lf put request %x' % state] + frames(1) + list(after)


def alone(state, *fields, press_=0, at=IN):
    """A state's frame alone, once for each of `fields`, from the same numbers: him, and the action's, his machine's and what he stands on."""
    ops = begin(at, state=0) + ask(state) + ['la pad 0 %x' % press_]
    for him, own in fields:
        ops += [put(**{**MOVING, **WET, 'ground': 0, 'stood': 0, 'state': state, 'way': 0x20000000, 'atx': at[0], 'aty': at[1], 'atz': at[2], 'request': -2, **him}),
                set_(**{'age': 20, 'edge': -1, 'stroke': 0, 'dashed': 0, **own}), pushed(him.get('far', 0.5)), 'la ask act 0']
    return ops + ['la pad 0 0']


def pool_scenes():
    """Into the water from the floor, about in it, strokes and dives, a stroke cut off by a dive, and to its edge."""
    into = walk((0, 0, -4), [(40, 180, 1)])
    return [
        into + [stick(0, 0)] + frames(20) + [stick(1, 0)] + frames(20) + [stick(-0.4, 0.6)] + frames(20),
        into + press(STROKE, after=45) + [stick(0, 1)] + press(STROKE, after=20) + press(STROKE, after=8) + press(DIVE, after=30),
        into + [stick(0, 0)] + press(DIVE, after=260) + [stick(-1, 0)] + press(DIVE, n=5, after=90),
        into + [stick(1, 0)] + frames(80),   # out again, over the edge he came in by
        into + [stick(-1, 0)] + frames(80),   # and on the other side
        into + [stick(0.7, 0)] + frames(40),   # not pushed hard enough
        into + [stick(1, 0)] + frames(3) + press(STROKE, after=40),
        into + [stick(0, 1)] + frames(120),
        into + ask(FLOWING, *frames(12)) + ask(LAND, *frames(40))]


def alone_scenes():
    some = [({}, {}), ({'far': 0.0}, {}), ({'far': 1.0}, {}), ({'far': 0.8}, {}), ({'far': NAN}, {}), ({'far': -0.5}, {}), ({'way': 0xF0000000}, {})]
    ground = [({**g, **s, 'far': far}, {'age': age}) for g in GROUNDS for s in STANDS for far, age in ((0.5, 20), (0.0, 20), (NAN, 40))]
    ages = lambda *of: [({**g, 'ground': s, 'far': 0.5}, {'age': n}) for n in of for g in (WET, DRY) for s in (0, 1)]
    speeds = [({'speedx': x, 'speedy': 5.0, 'speedz': z}, {}) for x, z in ((0.0, 0.0), (1.0, -2.0), (NAN, 0.0), (0.0, NAN), (1e30, 1e30))]
    scenes = [alone(WAIT, *some, *ground, *speeds, *ages(0, 14, 15, 0x80000000))]
    scenes += [alone(state, *some[:3], ({}, {'edge': 9}), press_=n) for state in STATES for n in (DIVE, STROKE, DIVE | STROKE)]
    pushes = [({'way': way}, {'stroke': n, 'dashed': d, 'age': age}) for way in (0x20000000, 0xB1234567) for n in (0, 1, 2, 15, -1) for d in (0, 1) for age in (4, 5, 28, 29)]
    scenes += [alone(ACCEL, *some, *ground), alone(ACCEL, *pushes)]
    scenes += [alone(LAND, *some, *ground, *ages(0, 10, 11, 20, 21, 0x80000000))]
    scenes += [alone(UNDER, *some, *ground, *ages(0, 199, 200, 0x80000000)) + ask(UNDER, *frames(260))]
    flows = [({**g, 'far': far}, {'afloat': n, 'flows': f, 'flowx': 0.02, 'flowy': 0.0, 'flowz': z})
             for g in GROUNDS for far in (0.5, 0.0) for n in (0, 5, 6, 0x80000000) for f, z in ((0, 0.0), (1, 0.01), (1, NAN))]
    scenes += [alone(FLOWING, *some, *ground, *flows)]
    return scenes


def edge_scenes(places, y):
    """Against an edge: how long he must push, and what against, before he leaves the water; and a stroke into one."""
    ops = []
    for x, z, way in places:
        at = (x, y, z)
        ops += [alone(WAIT, *[({'way': way, 'far': far}, {'edge': n}) for far in (0.5, 0.8, 0.81, 1.0, NAN) for n in (-2, -1, 0, 8, 9, 0x7FFFFFFF)], at=at),
                alone(ACCEL, *[({'way': way}, {'age': n, 'stroke': m}) for n in (0, 4, 5) for m in (0, 3)], at=at)]
    return ops


# Places in the water with a way: to the middle's floor, to the one beside it, aslant, along it, away from it, past its corner, and to the room's walls
EDGES = [(-4.0, -3.0, 0x40000000), (-6.0, -3.0, 0xC0000000), (-4.0, -3.0, 0x60000000), (-4.0, -3.0, 0), (-4.0, -3.0, 0xC0000000), (-4.0, -1.2, 0x40000000),
         (-2.5, -1.0, 0x80000000), (-5.0, -8.3, 0x80000000), (-5.0, -0.6, 0)]
LEDGE = [(1.3, 0.0, 0x40000000)]   # in the field, at a ledge marked as the edges are and of another type; 3.2 up


def starts_scenes():
    """Each state begun from each other and from another kind's; and one that is no state of this kind."""
    ops = begin(IN, state=0) + ask(WAIT)
    for state in (*STATES, 0x3E, 0x44):
        for was, kind in ((WAIT, 8), (0x45, 9), (0x45, 8), (2, 0)):
            ops += [put(speedx=0.1, speedy=0.2, speedz=0.3, held=0x77), set_(edge=5, stroke=3, dashed=1, afloat=4), 'la ask enters %x %x %x' % (state, was, kind)]
    return [ops, begin(IN, state=0) + ask(WAIT) + [put(state=0x44), 'la ask act 0', put(state=0x3E), 'la ask act 0', put(state=WAIT, request=0)] + frames(2)]


# What runs in none of it: the tables of the two switches on the state, and the names of the sounds.
DEAD = [(at, 'run') for first, end in ((0x002DCB10, 0x002DCB24), (0x002DCC1C, 0x002DCC3C), (0x002DCC90, 0x002DCCA4), (0x002DCF30, 0x002DCF70),
                                      (0x002DD450, 0x002DD468)) for at in range(first, end, 4)]


def ran(c, name, scenes, field, **how):
    pool, over = world('pool'), world('field')
    startup_run.run(c, name, [(NORMAL, pool + ops, None) for ops in scenes] + [(NORMAL, over + ops, None) for ops in field], start=[pool, over], **how)


@test('link_swim', sources=startup_run.SOURCES + ME)
def link_swim(c):
    ran(c, 'link_swim', pool_scenes() + alone_scenes() + edge_scenes(EDGES, -0.5) + starts_scenes(), edge_scenes(LEDGE, 3.2),
        functions=FUNCTIONS, dead=DEAD)


@test('link_swim_left', sources=startup_run.SOURCES + ME)
def link_swim_left(c):
    """What is left of swimming once another kind of action has him, asked for in the middle of each state; and his face as something carries him."""
    left = [begin(IN, state=0) + ask(state, *frames(2), 'lst put m166 0', put(request=to), *frames(2)) for state in STATES for to in (0, 2)]
    ran(c, 'link_swim_left', left + [begin(IN, state=0) + ask(state) + ['lh look'] + frames(3) + ['lh look'] for state in (WAIT, FLOWING)], [], functions=())
