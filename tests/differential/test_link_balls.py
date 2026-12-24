"""The balls that hold Link (src/game/player/player_balls.cpp; docs/link.md, "The balls that hold him"), against the original in Unicorn, on
the Link the player's files make: each ball in order with what it is given, where he is then, and every byte of him and of his parts after
it. The world's answer to a ball (0x004A7620) is given by hand: whether it met something, how far it pushes, and what his listener, which
runs itself, is told. And his step taken along by his state, with the balls in it and its line down through a room with a floor in it."""
import itertools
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
from test_link_step import INF, ME as STEP, NAN, NEG, NEG_INF, NORMAL, ODD, ONE, PLAIN, READY, b, f3, number, put, step  # noqa: E402

ME = ['tests/differential/test_link_balls.py'] + STEP
FLOOR, WALL, ROOF = (0, 1, 0), (1, 0, 0), (0, -1, 0)
# What is there before it, and none of it as it leaves it
HELD = dict(PLAIN, ground=0, state=0, aty=b(2), m164=0x55, m166=1, m167=0, m168=0, m169=0, m16c=1, m16e=0, m1e0=0x33, m344=0, m4b9=0, m4ba=0, m4bb=0x44, m4bc=0x44,
            m52d=0, m3cc=0, seen=ONE, m3f8=0, m3fc=0, m1f4=0, m16b=0, m4b8=0, m538=0x999, m17c=b(1.25), m180=b(1.5), **f3('m504', 9, 9, 9))
HEAD = 'lst head %x %x %x' % (b(10.1), b(3.2), b(-6.9))


def bits(v):
    return v if isinstance(v, int) and v > 0xFF else b(v)


def told(way, place=(10, 2, -7), high=0.0, kind=0, surface=5, flags=0, whose=0x77):
    return 'tell ' + ' '.join('%x' % bits(v) for v in (*way, *place, high)) + ' %x %x %x' % (kind | surface << 5, flags, whose)


def ball(met=0, push=None, *more):
    """What one ball does: whether it met something, how far it pushes, and what else."""
    return 'ball ret %x' % met + (' out %x %x %x' % tuple(map(bits, push)) if push else '') + ''.join(' ' + m for m in more)


NONE = ball()


def hold(tells=1, pushed=1, balls=(NONE,), head=HEAD, **fields):
    return ['lst quiet', head] + ['lst say ' + s for s in balls] + [put(**{**HELD, **fields}), 'lst hold %x %x' % (tells, pushed)]


BOTH = tuple(itertools.product((0, 1), (0, 1)))


def groups(r):
    """The lists of ops, each a case from READY, by what of the balls they are about."""
    out = {}
    # Every state, told or not and pushed or not: which balls there are and how large
    ops = []
    for state in list(range(0xB2)) + [0xFFFF]:
        ops += hold(state=state, m4b9=0, balls=(ball(1, (0.1, 0.2, 0.3)), ball(1), ball(0, (0.01, 0.02, 0.03))))
    for state, (tells, pushed), m52d, m166 in itertools.product((0, 8, 0x11, 0x2A, 0x34, 0x38, 0x3B, 0x3C, 0x3E, 0x3D, 0x41, 0x45, 0x46, 0x49, 0x4E, 0x80), BOTH, (0, 1), (0, 1)):
        ops += hold(tells, pushed, (ball(1, (0.1, 0.2, 0.3)), ball(tells ^ 1), ball(1, (-0.1, 0.04, 0.3))), state=state, m52d=m52d, m166=m166, m167=1, m16c=r.getrandbits(1), free=r.choice((ONE, 0)))
    for state, tells, first, second in itertools.product((0, 0x3B, 0x7D, 0x7E, 0x90), (0, 1), (0, 1), (0, 1)):   # which of the two at his head shows less of him
        ops += hold(tells, 1, (ball(first), ball(second), NONE), state=state)
    out['states'] = ops
    # Where his head is: over him, aside by just half a unit, under him, and at no number
    ops = []
    half = b(0.5)
    for state in (0, 0x2A, 0x3B, 0x41):
        for x, y, z in ((0, 3, 0), (0, 2, 0), (0, 1, 0), (half - 1, 3, 0), (half, 3, 0), (half + 1, 3, 0), (0, 3, half), (0, 3, half + 1), (0.4, 3, -0.4), (0.3, 3, 0.4), (NAN, 3, 0), (0, NAN, 0),
                        (0, 3, NAN), (INF, 3, 0), (0, NEG_INF, 0), (0, INF, 0), (NEG, NEG, NEG)):
            ops += hold(state=state, atx=0, atz=0, aty=b(2), head='lst head %x %x %x' % tuple(map(bits, (x, y, z))), balls=(ball(0), ball(0), ball(0)))
        for y in (NAN, INF, NEG_INF, NEG, b(3.2) - 1, b(3.2), b(3.2) + 1, b(3.6), b(3.6) + 1):
            ops += hold(state=state, aty=y)
        for ahead in (0, NEG, 1, 0x00800000, b(0.5), b(-0.7), NAN):
            for way in (0, 0x40000000, 0x12345678):
                ops += hold(state=state, m160=ahead, way=way)
    for _ in range(60):
        at = [r.uniform(-5, 5) for _ in range(3)]
        ops += hold(state=r.choice((0, 8, 0x2A, 0x3E, 0x41, 0x45)), **dict(zip(('atx', 'aty', 'atz'), map(b, at))), m160=r.choice((0, number(r))), way=r.getrandbits(32),
                    head='lst head %x %x %x' % tuple(b(v + d) for v, d in zip(at, (r.uniform(-0.6, 0.6), r.uniform(-1, 2), r.uniform(-0.6, 0.6)))))
    out['head'] = ops
    # From where he was, with what carries him; and the last ball's height and size
    ops = []
    for x, y, z in itertools.product((0, NEG, NAN, 0.01), repeat=3):
        ops += hold(m166=0, **f3('m4d8', x, y, z))
    for high, size, passes in itertools.product((0.5, NAN, NEG), (1, 0, NAN, 0.7, INF), (0, 1)):
        for tells, pushed in BOTH:
            ops += hold(tells, pushed, (ball(0), ball(1, (0.1, 0.7, -0.2))), m166=0, m167=passes, m17c=bits(high), m180=bits(size))
    for _ in range(40):
        ops += hold(r.getrandbits(1), 1, tuple(ball(r.getrandbits(1), [number(r, 1) for _ in range(3)]) for _ in range(5)), m167=r.getrandbits(1), lastx=number(r), lasty=number(r), lastz=number(r), atx=number(r), aty=number(r), atz=number(r),
                    **f3('m4d8', *(number(r) for _ in range(3))), m17c=number(r), m180=number(r))
    out['feet'] = ops
    # Pushed along the ground or not, by each ball
    ops = []
    for x, z in itertools.product((0, NEG, NAN, 1, 0.1), (0, NEG, NAN, 0.1)):
        for which in range(4):
            pushes = [ball(0, (0, 0, 0))] * 4
            pushes[which] = ball(0, (x, 0.3, z))
            ops += hold(balls=pushes, m167=1, m16e=1) + hold(balls=pushes, m167=1, m166=0, m16e=r.choice((0, 1, 2, 0xFF)))
    out['pushed'] = ops
    # Against a wall with no floor: again, up to three times; what each is told
    ops = []
    wall, floor = told(WALL), told(FLOOR, high=2.0)
    for state in (0, 2, 7, 0x41, 0x4E, 0x51, 0x68, 0x69, 0x89, 0x87, 0x88):
        for n in range(6):   # so many balls meet the wall, and the next the floor
            for tells, pushed in BOTH:
                ops += hold(tells, pushed, [NONE, NONE] * tells + [NONE] * (1 - tells) + [ball(1, (0.1, 0.02, 0), wall)] * n + [ball(1, (0, 0.05, 0), floor), NONE], state=state)
    for state in range(0xB2):
        ops += hold(m166=0, state=state, balls=(ball(1, (0.1, 0.02, 0), wall),))
    for walls, floors, kept in itertools.product((0, 1, 0x80, 0xFF), (0, 1, 0x80), (0, 1)):
        ops += hold(m166=0, balls=('ball ret 1 m4b9 %x m4ba %x m324 5 m33c 9 m344 %x' % (walls, floors, kept), 'ball ret 1 m4b9 %x' % walls, 'ball ret 1 m4ba %x' % floors, NONE))
        ops += hold(balls=('ball ret 1 m4b9 %x' % walls, NONE, 'ball ret 1 m4b9 %x m4ba %x' % (floors, kept), NONE))
    out['walls'] = ops
    # Too steep a slope left with nothing under him
    ops = []
    for steep, flags, slides in itertools.product((0, 1, 0xFF), range(16), (0, 1, 2)):
        ops += hold(m166=0, m169=steep, m168=slides, balls=('ball ret 1 m324 %x' % flags,))
    out['steep'] = ops
    # What his listener makes of floors, walls and a roof, told at his head and at his feet
    ops = []
    slope, half_wall = (0.3, 0.9, 0.31), (-0.7, 0.05, 0.71)
    for way, kind, surface in itertools.product((FLOOR, WALL, ROOF, slope, half_wall), (0, 1, 3, 4, 5, 7), (5, 0xC, 0xB, 6)):
        tell = told(way, kind=kind, surface=surface, high=r.uniform(-1, 3), whose=r.randrange(4))
        ops += hold(balls=(ball(1, (0, -0.1, 0), tell), ball(1), ball(1, (0.02, 0.1, 0), tell, wall), ball(1, None, floor)))
        ops += hold(r.getrandbits(1), r.getrandbits(1), (ball(1, None, tell, floor), ball(0), ball(1, (0, 0, 0.1), floor, tell)), state=r.choice((0, 7, 0x45, 0x4E, 0x63)), m169=r.getrandbits(1))
    out['told'] = ops
    # Everything at once
    ops = []
    for _ in range(200):
        tells = lambda: [told([r.uniform(-1, 1) for _ in range(3)] if r.random() < 0.5 else r.choice((FLOOR, WALL, ROOF)), high=r.uniform(-3, 3), kind=r.randrange(8), surface=r.choice((0, 5, 6, 9, 0xB, 0xC, 0x16, 0x18)),
                             flags=r.choice((0, 2, 0x4000, 0x2000000)), whose=r.randrange(5)) for _ in range(r.randrange(4))]
        at = {n: number(r) for n in ('atx', 'aty', 'atz', 'lastx', 'lasty', 'lastz', 'speedy', 'm160', 'm17c', 'm180', 'm4d8', 'm4dc', 'm4e0') if r.random() < 0.3}
        at.update(state=r.choice((0, 0, 7, 8, 0x11, 0x2A, 0x3C, 0x41, 0x45, 0x46, 0x4E, 0x58, 0x89)), m166=r.random() < 0.8, m167=r.random() < 0.3, m169=r.getrandbits(1), m168=r.random() < 0.2, m52d=r.random() < 0.2, m16c=r.getrandbits(1),
                  m324=r.getrandbits(4), m344=r.getrandbits(1), m16e=r.getrandbits(1), way=r.getrandbits(32))
        ops += hold(r.random() < 0.8, r.random() < 0.8, [ball(r.getrandbits(1), [number(r, 1) if r.random() < 0.2 else b(r.uniform(-0.2, 0.2)) for _ in range(3)], *tells()) for _ in range(7)], **at)
    out['all'] = ops
    return out


# The functions without the words that stand between their instructions
SEEN = [(0x00341D28, 0x342124 - 0x341D28), (0x00342150, 0x3425B0 - 0x342150), (0x0052EB7C, 28), (0x0053F6D8, 80), (0x0053FD00, 36)]
# At 0x00341E70 the ball is raised to his own place unless it is above it, so there it can't be under it any more; nor does it compare if his
# own is no number
DEAD = [(0x00341E88, 'held')]


# A room of one of the player's stages with a floor, a step up and water in the lists of every room
def room():
    box = lambda i, at, size, kind: ['col bare', 'col plain %x 8 %x 0 0 ' % (i, kind) + words(*map(float, (*WIDE, *at, *size, *TURN))), 'col room %x ffff' % i, 'col as %x %x 1 0 0' % (i, 0x40 + i), 'col last %x 0' % i]
    return ['tfile World/Byaml/DungeonWater1_stage.byaml', 'tstage 2', 'tsystem 0 0 0', 'col on', 'col gone mgr', 'col mgr', 'col link 0', 'col rooms'] + box(0, (0, -1, 0), (60, 2, 60), 0xA0) + box(1, (10, 0, -7), (2, 3.8, 2), 0xA0) + box(2, (-10, 0, 7), (2, 1, 2), 0xA7) + ['lst holds 3']


def along(r):
    """His step, taken along by his state, over that room."""
    ops = []
    for state in (0x58, 0x5A, 0x59, 0x62, 0x64, 7, 0):
        for x, y, z in ((10, 2, -7), (10, 1.6, -7), (10, 1.2, -7), (3, 0.3, 3), (3, 0, 3), (3, 5, 3), (3, 25, 3), (-10, 0.3, 7), (-10, 3, 7), (90, 2, 0), (10.9, 1.5, -7.9)):
            at = dict(atx=b(x), aty=b(y), atz=b(z), lastx=b(x - 0.1), lasty=b(y), lastz=b(z), speedy=b(-0.05), speedx=b(0.1), speedz=0, nowall=1, state=state, ground=5)
            ops += step(1, [ball(0, (0, 0.01, 0)), ball(1, (0.02, 0, 0), told(WALL)), ball(1, (0, 0.05, 0), told(FLOOR, high=y))], m166=1, **at)
    for _ in range(40):
        ops += step(1, [ball(r.getrandbits(1), [r.uniform(-0.1, 0.1) for _ in range(3)], told(r.choice((FLOOR, WALL)), high=r.uniform(0, 3))) for _ in range(5)], state=0x58, nowall=1, atx=b(r.uniform(8, 12)), aty=b(r.uniform(-1, 4)), atz=b(r.uniform(-9, -5)))
    return ops


def faults():
    gone = lambda what, at, **fields: (NORMAL, READY + hold(**fields)[:-1] + ['lst gone ' + what, 'lst hold 1 1'], 'fault@%x' % at)
    return [gone('him', 0x341D4C), gone('machine', 0x53F7B8), gone('model', 0x53ECB4), gone('place', 0x341DD0), gone('last', 0x342240, m166=0),
            gone('way', 0x341E10, m160=ONE), (NORMAL, READY + hold(balls=(ball(1),))[:-1] + ['lst gone hismodel', 'lst hold 1 1'], 'fault@342084'),
            (NORMAL, READY + hold(balls=(ball(0), ball(1)))[:-1] + ['lst gone hismodel', 'lst hold 1 1'], 'fault@3421b0')]


def run(c, name, names, more=(), **how):
    own = groups(random.Random(481))
    startup_run.run(c, name, [(NORMAL, READY + own[k], None) for k in names] + list(more), start=READY, **{'functions': (), **how})


@test('link_balls', sources=startup_run.SOURCES + ME)
def link_balls(c):
    run(c, 'link_balls', ('states', 'head', 'feet', 'walls', 'steep'), faults(), functions=SEEN, dead=DEAD)


@test('link_balls_told', sources=startup_run.SOURCES + ME)
def link_balls_told(c):
    run(c, 'link_balls_told', ('pushed', 'told', 'all'), [(NORMAL, READY + room() + along(random.Random(482)), None)])
