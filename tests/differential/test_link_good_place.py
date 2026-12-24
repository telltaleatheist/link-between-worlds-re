"""Where Link last stood well (src/game/player/player_good_place.cpp; docs/link.md, "Where he last stood well"), against the original in
Unicorn, on the Link the player's files make: each ball and line in order with what it is given, where he is then, what his listeners say,
and every byte of him and of his parts after it. First with the balls and the lines answered; then in a room with floors, edges, a bridge, a
post, a step and a wall, the lines through the world's collision."""
import itertools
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
from test_collision_shapes import WIDE  # noqa: E402
from test_link_frame import INF, NAN, NEG_INF, ONE, b, number  # noqa: E402
from test_link_made import DRAWN, FILES, ME as MADE, NORMAL, WORLD, start  # noqa: E402
from test_link_models import ITEMS  # noqa: E402

ME = ['tests/differential/test_link_good_place.py', 'tests/differential/test_link_frame.py', 'tests/differential/test_startup.py',
      'tests/differential/test_collision.py', 'tests/differential/test_collision_shapes.py'] + MADE
NEG, NEG_NAN, SNAN = 0x80000000, 0xFFC00000, 0x7F800001
FIELD, HERE = 0x15B, 0x400001   # MapField, and the number of the one he stands on: the table's place 1
MADE_UP, ON = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5'], ['lt on', 'lf on', 'lgp on', 'lt actor 1 %x 0 %x 0' % (HERE, FIELD)]
READY = MADE_UP + WORLD + ['lk make'] + ON
# With his things made too, which the action of the sword asks for
ARMED = MADE_UP + ['lm scene'] + ['lm level %x 1' % i for i in ITEMS] + ['lm items'] + WORLD + ['lk make', 'lh on'] + ON


def bits(v):
    return v if isinstance(v, int) and v > 0xFF else b(v)


def f3(at, v):
    return {'m%x' % (at + 4 * i): bits(a) for i, a in enumerate(v)}


# He walks over firm ground, and all is as it must be for the place to be kept; from it each group changes what it is about
PLAIN = dict(state=1, request=0xFFFE, frames=2, mcd=1, keeps=1, ground=5, groundis=0x20, groundkind=5, m325=1, m338=HERE, m340=b(2), m344=0, m300=5, m301=2, m304=0x8020, m314=9,
             m318=6, m31c=b(1.75), m320=1, m168=0, m16c=1, m16e=1, m1e0=0, m1f4=1, m200=HERE, m1e4=7, m1d4=b(9), m1d8=b(9), m1dc=b(9), m64=0x1234,
             speedx=b(0.1), speedy=b(-0.025), speedz=b(0.05), pairx=b(0.1), pairy=0, pairz=b(0.05), atx=b(10), aty=b(2), atz=b(-7), lastx=b(9.9), lasty=b(2.125), lastz=b(-7.05),
             **f3(0x32C, (0, 1, 0)), **f3(0x308, (0.1, 0.9, 0)), **f3(0x4D8, (0, 0, 0)))
for _i, _at in enumerate((0x68, 0x90, 0xB8, 0xE0, 0x108)):   # five places far apart, each with a room of its own
    PLAIN.update(f3(_at, (20 + 5 * _i, 1 + _i, -30 - 5 * _i)))
    PLAIN.update(f3(_at + 0xC, (21 + 5 * _i, 2 + _i, -31 - 5 * _i)))
    PLAIN.update({'m%x' % (_at + 0x18): _i + 1, 'm%x' % (_at + 0x1C): _i + 10, 'm%x' % (_at + 0x20): _i + 20, 'm%x' % (_at + 0x22): _i & 1, 'm%x' % (_at + 0x24): _i & 1})


def put(**fields):
    return 'lgp put ' + ' '.join('%s %x' % (n, v & 0xFFFFFFFF) for n, v in fields.items())


def tell(way=(0, 1, 0), place=(10, 2, -7), high=2.0, what=0xA0, flags=0, whose=0):
    return ' '.join('%x' % bits(v) for v in (*way, *place, high)) + ' %x %x %x' % (what, flags, whose)


def floor(y=2.0, *more, met=1, **how):
    """A line that finds a floor that high."""
    return ' '.join(['lgp line %x' % met, tell(place=(1, y, 3), **how), *more])


OPEN, WALL = 'lgp line 0', 'lgp line 1 ' + tell((1, 0, 0), what=0xA3)


def edge(lines=(), balls=(), moved=(), **fields):
    return ['lgp quiet', put(**{**PLAIN, **fields})] + ['lgp balls ' + s for s in balls] + list(lines) + list(moved) + ['lgp edge']


ALL = [floor()] * 8
INSIDE = ['tfile World/Byaml/DungeonWater1_stage.byaml', 'tstage 2', 'tsystem 0 0 0', 'col on', 'col link 0']   # in a room of a stage
ROOM = 'lf room %x %x'


def put_back(r):
    """Nothing asked of him on firm ground: he is put back where he was."""
    ops, still = [], dict(pairx=0, pairz=0)
    for now, before in itertools.product((0, 1, 2, 3, 4, 5, 7, 8, 0xD), repeat=2):
        ops += edge(ALL, ground=now, m300=before, **still)
    for v in (0, NEG, 1, 0x80000001, b(0.1), b(-0.1), NAN, NEG_NAN, INF, NEG_INF):
        ops += edge(ALL, speedy=v, **still)
        for name in ('pairx', 'pairy', 'pairz'):
            ops += edge(ALL, **{**still, name: v})
        for i in range(3):   # what carries him: the balls again when it does
            ops += edge(ALL, balls=['', 'atx %x ground 9 m300 81' % b(3)], **still, **f3(0x4D8, [v if i == k else 0 for k in range(3)]))
    for _ in range(40):
        ops += edge(ALL, balls=['m300 %x m301 %x m304 %x m314 %x m318 %x m320 %x' % tuple(r.getrandbits(k) | (n == 0) for n, k in enumerate((1, 8, 32, 32, 8, 8)))], **still, **f3(0x4D8, [number(r) for _ in range(3)]),
                    **f3(0x308, [number(r) for _ in range(3)]), lastx=number(r), lasty=number(r), lastz=number(r), m31c=number(r))
    return ops


def acting(states):
    """Whether what his action counts in a state keeps him where he is: the sword's action, or the hammer's."""
    return [op for state in states for v in (0, 1, 0x100, 0x80000000)
            for op in ['lgp was %x' % state, put(**{('a160' if state < 0x37 else 'a144'): v}), 'lgp stays'] + edge(ALL, state=state, pairx=0, pairz=0)]


def states(r):
    """What his machine says in each state."""
    ops = []
    for state in range(0xB2):
        ops += [put(**{**PLAIN, 'state': state})] + ['lgp none'] if state != 0x62 else []
        ops += [put(**{**PLAIN, 'state': state, 'groundis': 0x80, 'groundkind': 0xC}), 'lgp none', 'lgp stays']
    ops += acting((0x37, 0x39))
    ways = [dict(mcd=v) for v in (0, 1, 0x80)] + [dict(request=v) for v in (0xFFFE, 0xFFFF, 0, 0x7FFE)] + [dict(frames=v) for v in (0, 1, 2, 3, 0x80000000, 0xFFFFFFFF)]
    ways += [dict(groundis=a, groundkind=k) for a in (0x80, 0x7F, 0xFFFFFFFF) for k in (0xC, 0xB, 0x4C)]
    for how in ways:
        ops += [put(**{**PLAIN, **how}), 'lgp none'] + edge(ALL, **how)
    for v in (0, 1, 0x80):
        ops += edge(ALL, keeps=v)
    return ops


def whether(r):
    """Whether it is a place to keep, but for what he touches."""
    ops = []
    for flags, slides in itertools.product(range(16), (0, 1, 0xFF)):
        ops += edge(ALL, ground=flags, m168=slides)
    ops += edge(ALL, m1f4=0)   # he touches nothing
    for y in (0xC1A00000, 0xC1A00001, 0xC19FFFFF, NEG_INF, NEG, NAN, NEG_NAN, INF, b(-19.5), b(-300)):
        ops += edge(ALL, aty=y)
    for pushed, met in itertools.product((0, 1, 0x80), (0, 1, 0x80)):   # what the balls said
        ops += edge(ALL, balls=['m16e %x m1e0 %x' % (pushed, met)])
    for v in (0, NEG, 1, NAN, b(0.3)):
        for name in ('speedx', 'speedz', 'm4d8', 'm4dc', 'm4e0'):
            ops += edge(ALL, **{**dict(speedx=0, speedz=NEG), name: v})
    for x, y, z in itertools.product((0, NEG, NAN, 0.1), (0, NEG, NAN, 0.1, -0.1, 1e-45), (0, NEG, NAN, 0.1)):   # carried straight up he has no edge
        ops += edge([OPEN] + ALL, **f3(0x4D8, (x, y, z)))
    return ops


def actors(r):
    """Every kind of actor there is under him, in the room whose floors may float and in others; and more of them than one."""
    ops = INSIDE + ['col link ffff', ROOM % (10, 2)] + edge(ALL) + ['col link 0', 'lgp number 0']   # in none of the stage's rooms first
    for kind in range(0x180):
        ops += ['lt actor 1 %x 0 %x 0' % (HERE, kind)] + edge(ALL)
    ops += [ROOM % (10, 1)]
    for kind in (0, 3, 4, 6, 7, 0xFF, 0x15B, 0x15C, 0x162, 0x163, 0x164, 0x165, 0x166, 0x15A, 0x167):
        ops += ['lt actor 1 %x 0 %x 0' % (HERE, kind)] + edge(ALL)
    ops += ['lt actor 1 %x 0 0 0' % HERE]
    for kind, n, at in itertools.product((10, 9, 0xFF), (2, 3), (0, 1, 0xFFFFFFFF)):
        ops += [ROOM % (kind, n), 'lgp number %x' % at] + edge(ALL)
    a, c, d = 0x800002, 0xC00003, 0x1000004
    ops += ['lt actor 1 %x 0 %x 0' % (HERE, FIELD), 'lt actor 2 %x 1 %x 0' % (a, FIELD), 'lt actor 3 %x 0 %x 0' % (c, 0x163), 'lt actor 4 %x 0 %x 0' % (d, 0x11)]
    for n, some in ((0, (HERE,)), (0xFFFFFFFF, (HERE,)), (1, (0,)), (3, (0, 0, HERE)), (3, (HERE, c, 0)), (3, (HERE, c, d)), (2, (HERE, c, d)), (2, (d, HERE)), (1, (a,)), (2, (HERE, a)), (1, (c + 1,)), (1, (0x1400005,)),
                    (0x40, (HERE,) * 0x40), (0x40, (c,) * 0x3F + (d,))):
        ops += edge(ALL, m1f4=n, **{'m%x' % (0x200 + 4 * i): v for i, v in enumerate(some)})
    return ops


def around(r):
    """The eight lines: which find no floor, and how high the floor each finds is."""
    ops = INSIDE[:]
    for open_ways in range(256):
        eight = [OPEN if open_ways >> i & 1 else floor() for i in range(8)]
        ops += edge(eight + [floor(2.1), OPEN])
    quarter = b(0.25)
    for d in (quarter, quarter - 1, quarter + 1, 0, 1, b(1)):
        for sign in (0, NEG):
            at = d | sign
            for where in range(9):   # each in turn, from his height 0
                lines = [floor(0)] * 8
                if where < 8:
                    lines[where] = floor(at)
                    ops += edge(lines + [floor(0)] * 2, aty=0) if where in (0, 3, 7) else []
                else:
                    ops += edge([OPEN] + lines[1:] + [floor(at), OPEN], aty=0)
    for y in (NAN, NEG_NAN, SNAN, INF, NEG_INF, 0x7F7FFFFF, 0xFF7FFFFF, b(1e30), b(-19)):
        ops += edge([OPEN] + ALL[1:] + [floor(), OPEN], aty=y) + edge([floor(y)] + ALL[1:] + [floor(y), OPEN]) + edge([floor(y)] * 8)
    # A line that meets something his listener does not count, or that says it met nothing, and the highest of several
    for line in (floor(met=0), 'lgp line 1', floor(what=0xA3), floor(2.0, tell(place=(1, 2.2, 3))), floor(2.0, tell(place=(1, 2.4, 3))), floor(3.0, tell()), floor(whose=HERE), floor(what=0x187)):
        ops += edge([line] + ALL[1:] + [floor(), OPEN]) + edge([OPEN, line] + ALL[2:] + [line, OPEN])
    # Something between him and the place: what counts is of kind 3, 4 or 5
    for line in (WALL, OPEN, 'lgp line 1', *('lgp line %x ' % (k in (3, 4, 5)) + tell((1, 0, 0), what=0xA0 | k) for k in range(8))):
        ops += edge([OPEN] + ALL[1:] + [floor(), line])
    for kind, n in ((10, 0), (9, 0), (10, 1)):   # and all the lists asked where the floors may float
        ops += [ROOM % (kind, 2), 'lgp number %x' % n] + edge([OPEN] + ALL[1:] + [floor(), OPEN]) + ['lt actor 1 %x 0 0 0' % HERE] + edge([OPEN, OPEN] + ALL[2:] + [floor(), OPEN]) + ['lt actor 1 %x 0 %x 0' % (HERE, FIELD)]
    for _ in range(80):
        way = r.randrange(8)
        n = r.randrange(1, 7)
        eight = [OPEN if (i - way) % 8 < n else floor(r.uniform(1.8, 2.2)) for i in range(8)]
        ops += edge(eight + [floor(r.uniform(1.8, 2.2)), r.choice((OPEN, OPEN, WALL))], atx=b(r.uniform(-50, 50)), atz=b(r.uniform(-50, 50)))
    return ops


def kept(r):
    """The places kept: how far apart, all of them at once, in deep water, and not where a ball meets something."""
    ops = []
    far = b(1.5)
    keep = lambda x, y, z, every=0, any_=0, **fields: [put(**{**PLAIN, **fields}), 'lgp keep %x %x %x %x %x' % (bits(x), bits(y), bits(z), every, any_)]
    near, one = f3(0x90, (0, 5, 0)), f3(0xB8, (0, -5, 0))
    for d in (0, 1, far - 1, far, far + 1, b(-1.5), b(-1.5) + 1, INF, NAN, NEG_NAN, b(1e30)):
        for x, z in ((d, 0), (0, d), (d, NAN)):
            ops += keep(x, 1, z, **near) + keep(x, 1, z, **one) + keep(x, 1, z, **near, **one)
    for x, z in ((1.06, 1.06), (1.07, 1.07), (0.9, 1.2), (0.9, 1.21), (-0.9, -1.21)):
        ops += keep(x, 1, z, **near, **one)
    for every, any_, met in itertools.product((0, 1, 0x100), (0, 1, 0x100), (0, 1)):
        ops += ['lgp quiet', 'lgp ball %x %s' % (met, tell())] + keep(3, 4, 5, every, any_) + ['lgp quiet', 'lgp ball %x' % met, 'lgp by %x %x %x %x %x' % (b(1), b(2), b(3), every, any_)]
    for flags, kind in itertools.product((0, 0x80, 0x7F, 0xFFFFFFFF), (0xC, 0xB, 0x4C, 0)):
        ops += keep(3, 4, 5, 0, 1, groundis=flags, groundkind=kind) + keep(3, 4, 5, 1, 1, groundis=flags, groundkind=kind)
    for x, y, z in ((NAN, SNAN, NEG_NAN), (INF, NEG, 1), (NEG, NEG_INF, SNAN)):
        ops += keep(x, y, z, 0, 1) + keep(x, y, z, 1, 1)
    # Walked along, each after the other: which of the five stay
    ops += [put(**PLAIN)]
    for i in range(40):
        ops += [ROOM % (i % 7, i), 'lgp keep %x %x %x 0 1' % (b(0.4 * i), b(i * 0.1), b(3 * math.sin(i)))]
    # And the ball let down there
    ops += ['lgp quiet', ROOM % (0x14, 1)] + INSIDE + ['col link ffff', 'lgp fits 0 0 0 0', 'col link 0']
    for kind, n in itertools.product((0, 9, 0x14, 0x15, 0xFF, 0x89), (0xD, 0xC, 0)):
        for whole in (kind, kind | 0x100):
            ops += [ROOM % (whole, 1), 'lgp number %x' % n] + [x for met in (0, 1) for x in ('lgp ball %x %s %s' % (met, tell(), tell((1, 0, 0), what=3)), 'lgp fits %x %x %x %x' % (b(1.3), b(2.6), b(-0.7), met))]
    for y in (NAN, INF, NEG, b(1e9), 1, 0xFF7FFFFF):
        ops += ['lgp fits %x %x %x 1' % (y, y, y)]
    return ops


def drawn(r):
    """Everything at once."""
    ops = []
    for _ in range(300):
        near = lambda c: b(c + r.uniform(-0.5, 0.5))
        eight = [r.choice((OPEN, floor(), floor(r.uniform(1.6, 2.4)), WALL)) if r.random() < 0.3 else floor() for _ in range(8)]
        at = {n: number(r) for n in ('atx', 'aty', 'atz', 'speedx', 'speedy', 'speedz', 'm4d8', 'm4dc', 'm4e0', 'm68', 'm90', 'm98', 'mb8') if r.random() < 0.05}
        at.update({n: r.choice((0, NEG)) for n in ('pairx', 'pairz') if r.random() < 0.5})
        if r.random() < 0.4:
            at.update(m90=near(10), m98=near(-7))
        at.update(ground=r.choice((5, 5, 5, 1, 9, 3, 7)), m300=r.choice((5, 0, 3)), groundkind=r.choice((5, 0xC)), groundis=r.choice((0x20, 0x20, 0x80)))
        ops += edge(eight + [r.choice((floor(), floor(), OPEN)), r.choice((OPEN, OPEN, WALL))], ['m16e %x' % (r.random() < 0.1), 'atx %x' % near(10)],
                    ['lgp ball %x' % (r.random() < 0.2)], **at)
    return ops


# Floors, an edge all round them and nothing below: one of 10 by 20 that a wall stands on, a step down of a fifth and one of a half at its ends, a
# bridge 0.6 wide, a wall across it near its end, a post, and a floor only the other lists have
SLABS = [((-5, 1, 0), (10, 2, 20), 0xA0, 0), ((-9.5, 2.5, 0), (1, 3, 20), 0xA3, 1), ((-5, 0.9, 11), (10, 1.8, 2), 0xA0, 0), ((-5, 0.75, -11), (10, 1.5, 2), 0xA0, 0), ((3, 1, 0), (6, 2, 0.6), 0xA0, 0),
         ((3, 1, 8), (0.3, 2, 0.3), 0xA0, 0), ((3, 1, -8), (4, 2, 4), 0xA0, 2), ((5.5, 2.5, 0), (0.1, 3, 2), 0xA3, 1)]


def real(r):
    """That room, walked over."""
    ops = INSIDE + ['col gone mgr', 'col mgr', 'col rooms']
    for i, (at, size, kind, place) in enumerate(SLABS):
        ops += ['col bare', 'col plain %x 8 %x 0 0 ' % (i, kind) + words(*map(float, (*WIDE, *at, *size, *TURN))), 'col room %x ffff' % i, 'col as %x %x 1 0 0' % (i, 0x40 + i), 'col last %x %x' % (i, place)]
    spots = [(x, z) for x in (-9.7, -8.7, -5, -0.5, -0.3, -0.1, 0.1) for z in (0, 9.8, 9.9, 10.1, 11.8, -9.9, -10.2, -11.7, 5)] + [(x, z) for x in (0.3, 3, 5.7, 5.9) for z in (0, 0.1, -0.2, 0.25)]
    spots += [(3, 8), (3.1, 8.1), (3, -8), (4.8, -8), (4.9, -9.9), (20, 20)] + [(r.uniform(-10, 6), r.uniform(-12, 12)) for _ in range(60)]
    walk = []
    for x, z in spots:
        y = 1.8 if z > 10 else 1.5 if z < -10 else 2.0
        walk += ['lgp quiet', 'lgp real', put(**{**PLAIN, 'atx': b(x), 'aty': b(y + r.choice((0, 0, 0.1))), 'atz': b(z)}), 'lgp edge']
    ops += [ROOM % (0, 0)] + walk
    return ops + ['lt actor 1 %x 0 0 0' % HERE, ROOM % (10, 2), 'lgp number 0'] + walk[-4 * 66:]


def faults():
    gone = lambda what, at, op='lgp edge', **fields: (NORMAL, READY + edge(ALL, **fields)[:-1] + ['lgp gone ' + what, op], 'fault@%x' % at)
    still = dict(pairx=0, pairz=0)
    keep = 'lgp keep 0 0 0 0 1'
    return [gone('speed', 0x3409EC), gone('pair', 0x340A00), gone('him', 0x340A2C, **still), gone('machine', 0x53FF60, **still), gone('last', 0x340A44, **still), gone('place', 0x340A48, **still),
            gone('place', 0x340B50, m300=0), gone('him', 0x340B74, m300=0), gone('machine', 0x53FC7C, m300=0), gone('speed', 0x340BAC, m300=0), gone('world', 0x340C00), gone('world', 0x341A84, keep),
            gone('world', 0x341964, 'lgp fits 0 0 0 0'), (NORMAL, READY + [ROOM % (10, 2)] + edge(ALL), 'fault@581d60'), gone('action', 0x53FC8C, m300=0), gone('moves', 0x53FCB0, 'lgp none')]


GROUPS = {'put_back': put_back, 'states': states, 'whether': whether, 'actors': actors, 'around': around, 'kept': kept, 'drawn': drawn, 'real': real}
# The functions without the words that stand between their instructions; what is asked of whom he touches and the places kept apart
SEEN = [(0x0034097C, 0x340BF4 - 0x34097C), (0x00340DBC, 0x3411B8 - 0x340DBC), (0x003411D4, 0x341200 - 0x3411D4), (0x0053FC7C, 0x53FCFC - 0x53FC7C), (0x0053FF58, 0x540008 - 0x53FF58), (0x00556F8C, 24)]
KEPT = [(0x00340BF4, 0x340D44 - 0x340BF4), (0x00340D88, 0x340DBC - 0x340D88), (0x00341A34, 0x341C2C - 0x341A34), (0x003418E0, 0x341A08 - 0x3418E0)]
# The eighth line leaves the loop before its end; what moves him from an edge is level
DEAD = [(0x00340F7C, 'failed')] + [(a, 'failed') for a in (0x003410F4, 0x003410F8, 0x003410FC)]
# The list is read at each of its places below its count only, so never at its first for want of that one
KEPT_DEAD = [(0x00340C48, 'failed'), (0x00340C50, 'held'), (0x00340C54, 'failed'), (0x00340C68, 'failed'), (0x00340C70, 'held'), (0x00340C74, 'failed')]


def group(name):
    return [(NORMAL, READY + GROUPS[name](random.Random(482)), None)]


def run(c, name, names, more=(), start=READY, **how):
    startup_run.run(c, name, [x for n in names for x in group(n)] + list(more), start=start, **{'functions': (), **how})


@test('link_good_place', sources=startup_run.SOURCES + ME)
def link_good_place(c):
    run(c, 'link_good_place', ('put_back', 'states', 'whether', 'around'), [(NORMAL, ARMED + acting((0x2A, 0x2B, 0x30)), None)], [READY, ARMED],
        functions=SEEN, dead=DEAD)


@test('link_good_place_kept', sources=startup_run.SOURCES + ME)
def link_good_place_kept(c):
    run(c, 'link_good_place_kept', ('actors', 'kept'), faults(), functions=KEPT, dead=KEPT_DEAD)


@test('link_good_place_room', sources=startup_run.SOURCES + ME)
def link_good_place_room(c):
    run(c, 'link_good_place_room', ('drawn', 'real'))
