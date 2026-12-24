"""Parts of the frame of the view that follows Link (src/game/common/follow_parts.cpp, angle_leaves.cpp; docs/stages.md, "The
view that follows Link: which way it looks and what it keeps in sight"), each called on made-up views against the original in
Unicorn after main: on an edge of the picture, just inside it, just outside and at a corner; with numbers that are none, endless
ones and minus zero; and with the rooms and towers of the player's own dump. tests/objects/follow_read.py has the operations."""
import itertools
import math
import os
import random
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_play_camera import INF, ME, NEGATIVE_NAN, NORMAL, QUIET_NAN, READY, SMALL, STANDS, place, w  # noqa: E402

NAN = QUIET_NAN
MINUS_ZERO = 0x80000000
ODD = (NAN, NEGATIVE_NAN, INF, -INF, MINUS_ZERO, SMALL)
TURN = 1 << 32

FUNCTIONS = [(0x002E11AC, 244), (0x002E12C0, 356), (0x002E1424, 356), (0x002E15CC, 824), (0x0034CE10, 2312), (0x0048C028, 112),
             (0x0051D0B0, 132), (0x0051D27C, 80), (0x0051D2F4, 136), (0x00541190, 104), (0x005549BC, 112), (0x00558370, 136),
             (0x00588BF0, 36), (0x00588CFC, 496), (0x0058E2B8, 24)]


def angle(degrees):
    return int(degrees / 360 * TURN) % TURN


def up(f, by=1):
    """The float `by` steps from f."""
    bits = struct.unpack('<I', struct.pack('<f', f))[0]
    return bits + by


def pf(op, *v):
    return 'pf%s ' % op + w(*v)


def me(at=(0.0, 0.0, 0.0), moved=(0.0, 0.0, 0.0), way=0, state=0):
    return pf('link', *at, *moved, way, state)


def wall(speed=1.0, a27=0x30000000, b2c=0, y=0.0, out=(0.0, 1.0), one=(1.0, 0.0), other=(-1.0, 0.0)):
    return pf('wall', speed, a27, b2c, y, *out, *one, *other)


def tower(row=0, banks=(0, 0), ids=(0, 0)):
    return pf('tower', row & 0xFFFF, *banks, *ids)


def put(**fields):
    return ['pvput %s %s' % (k, w(v)) for k, v in fields.items()]


def at3(name, *v):
    return '|'.join('pvput %s%d %s' % (name, i, w(e)) for i, e in enumerate(v))


SCREEN = pf('screen', 0.2, 40.0, math.radians(25.0), 400 / 240)   # as the play camera's view has it
START = STANDS + ['fsstart', me(), wall()]   # 'fsstart': the numbers the held views have from start-up


def angle_ops(rng):
    ops = []
    edges = [0, 1, 0x3FFFFFFF, 0x40000000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xC0000000, 0xFFFFFFFF]
    ops += [pf('size', a) for a in edges]
    mosts = [0, 1, 0x100, 0x40000000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFF00]
    for a, t in itertools.product((0, 0x10, 0xFFFFFFF0, 0x7FFFFFFF), (0, 0x11, 0x110, 0x111, 0x7FFFFFFF, 0x80000000, 0xFFFFFF00)):
        ops += [pf('step', a, t, m) for m in mosts]
        ops += [pf('ease', a, t, lo, hi, r) for lo, hi in ((0, 0x100), (0x20, 0x100), (0x200, 0x100), (1, 0x7FFFFFFF))
                for r in (0.0, 0.5, 1.0, -1.0, 2.0)]
    ops += [pf('ease', 0, 0x1000, 0x10, 0x100, r) for r in ODD] + [pf('ease', 0, 0x80000000, 1, 0x500, 1.0), pf('ease', 5, 0x80000000, 1, 0x80000000, 1.0), pf('ease', 0, 0x80000000, 1, 0x80000000, 1.0)]
    ops += [pf('between', a, b, s) for a in edges for b in edges for s in (0.5, 0.0)]
    ops += [pf('between', 0, 0x10000000, s) for s in ODD + (1.0, 2.0, -0.5)]
    ops += [pf('between', rng.getrandbits(32), rng.getrandbits(32), rng.random()) for _ in range(100)]
    return ops


def box_ops(rng):
    ops = []
    box = lambda i=0, lo=(-1.0, 0.0, -2.0), hi=(3.0, 1.0, 4.0), share=0.5, rank=1, most=3.0: pf('box', i, *lo, *hi, share, rank, most)
    # filled: the first place in it, then some within it, on its edges and past each
    for i in (0, 1):
        ops += [box(i, rank=0), pf('add', i, 5.0, 6.0, 7.0, 1.0, 1), pf('add', i, 5.0, 6.0, 7.0, 1.0, 1), pf('add', i, 4.0, 7.0, 6.5, 0.5, 9),
                pf('add', i, 6.0, 5.0, 8.0, 2.0, 0xFFFFFFFF), pf('add', i, 6.0, 5.0, 8.0, 2.0, 0x80000000), pf('add', i, 6.0, 5.0, 8.0, 2.0, 0)]
    for odd in ODD:
        ops += [box(), pf('add', 0, odd, odd, odd, odd, 2), pf('add', 0, 1.0, -9.0, 9.0, 1.0, 2), box(rank=0), pf('add', 0, odd, 1.0, odd, odd, 0)]
    ops += [box(lo=(0.0, 0.0, 0.0), hi=(MINUS_ZERO, MINUS_ZERO, 0.0)), pf('add', 0, MINUS_ZERO, 0.0, MINUS_ZERO, 3.0, 1)]
    # drawn over: `share` on its way first
    draw = lambda t=(0.0, 0.0, 0.0), distance=12.0, ease=1, forget=0, whole=0, i=0: pf('draw', i, *t, distance, ease, forget, whole)
    for rank, share in itertools.product((0, 1, 2, 19, 20, 21, 0xFFFFFFFF), (0.0, MINUS_ZERO, 0.001, 0.004, 0.5, 0.97, 0.999, 1.0, 1.5, -1.0) + ODD):
        ops += [box(rank=rank, share=share), draw()]
    for r, s in ((1, -3e38), (0, 3e38), (30, -3.4e38), (0, 1e9), (1, -1e9)):
        ops += [box(rank=r, share=s), draw()]
    # in the box, on its edges, past each of them, and far off; as it is, forgotten after, and all the way
    places = [(1.0, 0.5, 1.0), (-1.0, 0.0, -2.0), (3.0, 1.0, 4.0), (-1.5, 0.5, 1.0), (3.5, 0.5, 5.0), (30.0, 1.0, -40.0), (4.0, 1.0, 4.0),
              (-1.0, 5.0, 1.0), (1e20, 0.0, 0.0)] + [(o, 0.0, 0.0) for o in ODD] + [(0.0, o, o) for o in ODD]
    for t, share, (forget, whole) in itertools.product(places, (1.0, 0.5, 0.0), ((0, 0), (1, 0), (0, 1), (1, 1))):
        ops += [box(share=share), draw(t, ease=0, forget=forget, whole=whole)]
    # a box of one place, so that the way to it is that long: 0.5 (nothing), a little more, `most`, 1.5 and what 5 comes from
    for length in (0.0, 0.5, up(0.5), 0.75, 1.5, up(1.5), 2.0, 1.5 + 5.0 / 1.5, 4.9, 20.0):
        at = (length, 0.0, 0.0)
        for most in (0.25, 3.0, 100.0, 0.0, -1.0, NAN):
            for whole in (0, 1):
                ops += [box(1, at, at, 1.0, 1, most), draw(ease=0, whole=whole, i=1)]
                ops += [box(1, (0.0, 0.0, 0.0), (2 * length if isinstance(length, float) else 1.0, 0.0, 0.0), 1.0, 1, most), draw(ease=0, whole=whole, i=1)]
    for _ in range(80):
        v = [rng.uniform(-12, 12) for _ in range(6)]
        ops += [box(1, [min(a, b) for a, b in zip(v[:3], v[3:])], [max(a, b) for a, b in zip(v[:3], v[3:])], rng.random(), rng.randrange(30), rng.uniform(0, 9)),
                draw([rng.uniform(-15, 15) for _ in range(3)], rng.uniform(1, 40), rng.randrange(2), rng.randrange(2), rng.randrange(4) == 0, 1)]
    return ops


def look_cases():
    """The control pad held: each set of its four directions, with other buttons, and where it does not count."""
    out = []
    empty = pf('box', 1, *[0.0] * 6, 0.0, 0, 0.0)
    ops = [place(0), 'pfengine 0']
    for held in list(range(16)):
        ops += [empty, 'pfpad %x' % (held << 16 | 0xFFF), pf('look', 1, 1.5, 0.25, -2.0)]
    for odd in ODD:
        ops += [pf('look', 1, odd, odd, odd)]
    ops += ['pfpad 10000', pf('look', 0, 1.0, 2.0, 3.0)]
    for kind in (7, 0x25, 6, 0x24, -1):
        ops += [place(kind), empty, pf('look', 1, 1.0, 2.0, 3.0)]
    ops += [place(0), 'pfengine 1', pf('look', 1, 1.0, 2.0, 3.0), 'pfengine 0']
    out.append((ops, None))
    look = pf('look', 1, 1.0, 2.0, 3.0)
    out += [(['pfengine none', look], 'fault@2e1440'), (['pfengine 0', 'cplace none', look], 'fault@2e1454'),
            (['pfengine 0', 'pfpad none', look], 'fault@2e147c')]
    return out


def edge_points():
    """Points along a line right across the picture and past both of its edges."""
    return [i / 8 for i in range(-48, 49)]


def picture_cases(rng):
    out = []
    ops = []
    for v in ((0.0, 9.0, 9.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0), (1.0, 2.0, 3.0, 1.0, 2.0, 3.0, 0.0, 1.0, 0.0), (0.0, 9.0, 0.0, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0),
              (0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0), (NAN, INF, -INF, MINUS_ZERO, SMALL, 0.0, 3.0, 4.0, 0.0), (0.0, 0.0, 0.0, 0.0, 0.0, 1.0, NAN, 1.0, 0.0)):
        ops.append(pf('camera', *v))
    for kind in (0, 7, 0x25, -1):
        ops.append(place(kind))
        for kindly in (0, 3, 4, 5, 6, 7, 8, 9, 0xFF):
            ops += put(m54=kindly) + ['pflimits 0', 'pflimits 1']
    out.append((ops, None))
    eye, target = (0.0, 12.0, 12.0), (0.0, 0.0, 0.0)
    within = lambda at, across=0.93, upward=1.0, give=0.0, moved=None, e=eye, t=target: pf('within', *e, *t, *at, across, upward, give, *(moved or ()))
    ops = [SCREEN] + [within((x, 0.0, z)) for x in edge_points()[::3] for z in edge_points()[::4]]
    # what is just at an edge: the limit is stepped over the point's own place
    for at in ((1.0, 0.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, 0.0, -1.0)):
        ops += [within(at, i / 256, i / 256) for i in range(0, 128, 2)]
    ops += [within((2.0, 0.0, -2.0), a, u) for a in ODD + (0.0, -1.0, 0.5) for u in ODD + (0.0, -1.0, 0.5)]
    ops += [within(at) for o in ODD for at in ((o, 0.0, 0.0), (0.0, o, 0.0), (0.0, 0.0, o), (o, o, o))]
    ops += [within((0.0, 0.0, 0.0)), within((1.0, 0.0, 1.0), e=target), within(eye), within((0.0, 20.0, 20.0)), within((3.0, 0.0, 0.0), e=(0.0, 9.0, 0.0))]
    for z, at, give in itertools.product((-0.5, 0.5, 0.0, MINUS_ZERO, 0.01, -0.01, NAN, INF, -INF, 9.0),
                                         ((0.0, 0.0, 2.0), (0.0, 0.0, -2.0), (0.0, 0.0, 0.0), (0.0, NAN, 0.0)), (0.02, 0.0, MINUS_ZERO, NAN, 1.0, -1.0)):
        ops.append(within(at, give=give, moved=(5.0, 6.0, z)))
    for _ in range(80):
        e = [rng.uniform(-20, 20) for _ in range(3)]
        ops.append(within([rng.uniform(-8, 8) for _ in range(3)], rng.random(), rng.random(), rng.choice((0.0, 0.02)), [rng.uniform(-0.2, 0.2) for _ in range(3)], e))
    out.append((ops, None))
    # Link kept in it
    keep = lambda up_=1.5, t=target, e=eye: pf('keep', *t, *e, up_)
    ops = [SCREEN]
    for kind, m54 in ((0, 0), (7, 0), (0x25, 4), (0, 4)):
        ops += [place(kind)] + put(m54=m54)
        for at, moved in itertools.product(((0.0, 0.0, 0.0), (20.0, 0.0, 0.0), (0.0, 0.0, 14.0), (0.0, 0.0, -9.0), (-12.0, 1.0, 12.0), (NAN, 0.0, 0.0), (INF, 0.0, 0.0)),
                                           ((0.0, 0.0, 0.0), (0.1, 0.0, 0.1), (0.0, 0.0, -0.1))):
            ops += [me(at, moved), keep(), keep(0.8)]
    ops += ['pflink no moved', keep()]
    ops += [me((3.0, 0.0, -2.0))] + [keep(o) for o in ODD] + [keep(e=(o, 12.0, 12.0)) for o in ODD]
    out.append((ops, None))
    out += [(['cplace none', 'pflimits 1'], 'fault@558384'), (['pvlink no link', keep()], 'fault@2e12f4'), (['pflink no place', keep()], 'fault@2e12f8'),
            (['pvrender none', within((0.0, 0.0, 0.0))], 'fault@51e5e0'),
            (['pvrender bare', within((0.0, 0.0, 0.0))], 'fault@51e5e4')]
    return out


def tower_cases():
    out = []
    ops = [place(0), 'pfflags 0']
    for row in (0, 1, 2, 3, -1, 0x7FFF, -0x8000):
        ops += [tower(row), 'pfrow']
    # its flags: none, set, not set, in each set of flags
    for flags in ('0', '2', '4', '6', 'ffffffff'):
        ops += ['pfflags ' + flags]
        for ids in ((0, 0), (1, 0), (2, 0), (0, 1), (0, 2), (1, 2), (2, 1), (1, 1)):
            ops += [tower(1, (0, 0), ids), 'pfrow']
    ops += [tower(1, banks, (1, 0)) + '|pfrow' for banks in ((5, 0), (0xFF, 0))] + [tower(1, (0, b), (0, 1)) + '|pfrow' for b in (5, 0xFF)]
    out.append((ops, None))
    none = ['pfflags none']
    out.append((none + [o for t in (tower(0), tower(0, (5, 0), (1, 0)), tower(0, (0xFF, 7), (1, 1)), tower(0, (0, 5), (0, 1))) for o in (t, 'pfrow')], None))
    for bank, fault in ((0, '5822d4'), (1, '5822ec'), (2, '5822f4'), (3, '5822fc')):
        out.append((none + [tower(0, (bank, 0), (1, 0)), 'pfrow'], 'fault@' + fault))
    return out


def turn(*target):
    return pf('turn', *(target or (0.0, 0.0, 0.0)))


# A view that looks at a flat Link, with nothing on its way.
def flat_view(**fields):
    base = dict(flat=1, m34=0, m38=0, m3c=0, m40=0, m135=0, m136=0, m137=0, m148=0, m164=0, m228=-1 & 0xFFFF, m22a=0, m29c=0, m29d=0, m29e=0xFFFF, m2a1=0,
                m2b0=0, m2b4=0, m2b8=0)
    base.update(fields)
    return put(**base)


def goal_ops():
    ops = [wall(out=(0.5, 0.75))]
    for m29c, m228, m29d in itertools.product((0, 1, 2, 3, 4, 0xFF), (0xFFFF, 0, 5), (0, 1, 2, 3)):
        ops += put(m29c=m29c, m228=m228, m29d=m29d) + ['pfgoal']
    return ops


def flat_ops(rng):
    """Each way of looking at a flat Link, some frames of each."""
    ops = [at3('from', 1.0, 0.0, 2.0), at3('seen', 4.0, 0.0, -3.0), at3('heldfrom', -5.0, 1.0, 6.0)]
    for m137, m148, m164, m136 in itertools.product((0, 1), repeat=4):
        for m22a, m228, state in ((0, 0xFFFF, 0), (0, 3, 0x62), (0, 8, 0x62), (2, 9, 0x62), (2, 0xFFFF, 0), (1, 0x7FFF, 0x62), (0, 12, 0x62), (0, 0xFFFF, 0x62)):
            for way, out_ in ((0x20000000, (0.0, 1.0)), (0xD0000000, (1.0, 0.0)), (0x90000000, (-1.0, 0.2))):
                ops += [me((0.5, 0.0, 0.5), way=way, state=state), wall(out=out_, one=(0.3, 1.0), other=(1.0, 0.4)), *flat_view(m137=m137, m148=m148, m164=m164, m136=m136, m22a=m22a, m228=m228), *[turn(0.25, 0.0, -1.0)] * 2]
    return ops


def flat_more_ops(rng):
    ops = [at3('from', 1.0, 0.0, 2.0), at3('seen', 4.0, 0.0, -3.0), at3('heldfrom', -5.0, 1.0, 6.0)]
    # each goal, with each state of the count
    for m29c, m22a, (m228, state), m29d in itertools.product((0, 1, 2, 3, 4), (0, 1, 2), ((0xFFFF, 0), (2, 0x62), (9, 0x62), (0xFFFF, 0x62)), (0, 2)):
        ops += flat_view(m29c=m29c, m22a=m22a, m228=m228, m29d=m29d) + [me(way=0x10000000, state=state), wall(), turn()]
    # held from a place: +0x29E and +0x2A1, and what goes on with +0x2B8
    for m29e, m2a1, m2b8, m164, y in itertools.product((0xFFFF, 0, 1, 0x8000), (0, 1), (0, 1), (0, 1), (0.0, 1.0)):
        ops += flat_view(m29e=m29e, m2a1=m2a1, m2b8=m2b8, m164=m164, m2b0=0x1000000, m2b4=0x3000000, m34=0x70000000) + [me((1.0, 0.0, 2.0)), wall(y=y), turn(), turn()]
    # how far he looks from the way out of the wall, about 89 and 91 degrees; the pace kept between them; how fast he goes
    for gap in (0, 0x3F49F49E, 0x3F49F49F, 0x3FFFFFFF, 0x40000000, 0x40B60B60, 0x40B60B61, 0x80000000, 0xC0000000, 0xBF49F49F, 0xBF49F4A0, 0xBF49F4A1, 0xBF49F4A2):
        for m135, speed in itertools.product((0, 1), (1.0, 0.0, MINUS_ZERO, -1.0, 0.3)):
            ops += flat_view(m135=m135, m40=0x5000000) + [me(way=gap + 0x30000000 & 0xFFFFFFFF), wall(speed), turn()]
    for speed in ODD:
        ops += flat_view(m40=0x5000000) + [me(way=0x12000000), wall(speed), turn()]
    for v in ODD:
        ops += flat_view() + [wall(out=(v, 1.0), one=(v, v), other=(1.0, v)), turn(), wall(y=v), turn(v, v, v)]
        ops += flat_view(m137=1) + [wall(), turn(v, v, v)]
    for m38, m40, m3c, m34 in ((0x80000000, 1, 2, 0), (0x7FFFFFFF, 0x80000000, 0, 0x90000000), (0x12345678, 0x9ABCDEF0, 0x11111111, 0x40000000)):
        ops += flat_view(m38=m38, m40=m40, m3c=m3c, m34=m34) + [wall(), turn(), turn(), turn()]
    # not a flat view, or one of a Link flat for the first time
    ops += put(flat=0, m34=0x70000000, m38=0x10000000) + [me(state=0x62), turn(), turn(), me(), turn()]
    for _ in range(150):
        a = rng.getrandbits
        ops += flat_view(m34=a(32), m38=a(32), m3c=a(32), m40=a(32), m135=a(1), m136=a(1), m137=a(1), m148=a(1), m164=a(1), m228=rng.choice((0xFFFF, 0, 4, 9, 10, 30)),
                         m22a=rng.randrange(4), m29c=rng.randrange(5), m29d=rng.randrange(4), m29e=rng.choice((0xFFFF, 0, 1)), m2a1=a(1), m2b0=a(32), m2b4=a(32), m2b8=a(1))
        ops += [me([rng.uniform(-5, 5) for _ in range(3)], way=a(32), state=rng.choice((0, 0x62))),
                wall(rng.uniform(-0.2, 1), a(32), 0, 0.0, [rng.uniform(-1, 1) for _ in range(2)], [rng.uniform(-1, 1) for _ in range(2)], [rng.uniform(-1, 1) for _ in range(2)]),
                turn(*[rng.uniform(-5, 5) for _ in range(3)])]
    return ops


UPRIGHT = wall(y=1.0)


def upright_ops(rng):
    ops = [UPRIGHT] + put(m29e=0xFFFF, m264=0)
    for m34 in (0, 1, 0x10000000, 0x40000001, 0x90000000, 0xFFFFFFFF, 0x80000000):
        ops += put(m34=m34, m38=5, m228=4) + [turn(), turn()]
    # the numbers of the stage hold its yaw
    ops += ['pvrow now ' + w(45.0, 1.0, 2.0, 3.0, 4.0, 2.5, 12.0, 0.75, 20.0, 0x100)]
    for m34 in (0, 0x10000000, 0x40000001, 0x90000000):
        ops += put(m34=m34) + [turn(), turn()]
    # one bit off upright, and the byte that makes it not so
    ops += put(flat=0) + [wall(y=up(1.0)), turn(), wall(y=1.0, b2c=1), turn()]
    return ops


def round_ops(rng):
    """Round a tower: Link about it at each height, distance and pace, some frames of each."""
    ops = [place(0), 'pfflags 0', UPRIGHT, tower(0)] + put(m264=1, m29e=0xFFFF, m254=1.0)
    here = lambda **f: put(**dict(dict(m248=1, m250=1, m34=0, m25c=0.0), **f))
    # not with him: too high, at its foot, below, and not told from where
    for row, heights in ((0, (-101.0, -100.0, 0.0, NAN)), (1, (-0.6, -0.499, up(-0.499, 1), up(-0.499, -1), 1.0, NAN, INF, -INF))):
        for h, m248 in itertools.product(heights, (0, 1)):
            ops += [tower(row), me((0.0, h, 0.0))] + here(m250=0, m248=m248, m25c=0.5) + [turn(), turn()]
    for row in (0, 1):
        ops += [tower(row)] + here(m248=0, m25c=0.5) + [turn()]
        # how far round it has to go, both ways, about the angles it slows down at
        for deg in (0, 1, -1, 3, -3, 80, 99.9, 100, 100.1, -99.9, -100.1, 150, 179, 180, 181):
            for share in (0.0, 1.0, -1.0, 0.5, -0.5, 0.02, -0.02):
                m = math.radians(deg)
                ops += [at3('tower', 10 * math.sin(m), 0.0, 10 * math.cos(m)), me((0.0, 0.0, 0.0), (0.05, 3.0, 0.02))] + here(m25c=share) + [turn(), turn()]
        ops += [at3('tower', 5.0, 0.0, 5.0)]
        # how fast Link goes: not at all, less than the full pace, at it, more
        for x, m254 in itertools.product((0.0, MINUS_ZERO, 0.001, 0.01, 0.0199, 0.02, 0.0201, 0.03, 0.05, 1.0, NAN, INF), (1.0, 0.5, 0.0, NAN)):
            ops += [me(moved=(x, 9.0, 0.0))] + here(m25c=0.3) + put(m254=m254) + [turn(), turn()]
        ops += put(m254=1.0) + [me(moved=(0.05, 0.0, 0.05))]
        for share in ODD + (2.0, -2.0, 0.05, -0.05, 0.3, -0.3):
            ops += here(m25c=share) + [turn(), turn()]
        ops += here(m25c=NAN, m34=angle(45) + (row << 31) & 0xFFFFFFFF) + [turn(), turn()]
        # there already, and its share on the way back to nothing
        for share in (0.0, MINUS_ZERO, 0.5, -0.5, 0.01, -0.01, 1.0, -1.0, NAN):
            ops += [at3('tower', 0.0, 0.0, 5.0)] + here(m25c=share, m34=0x80000000 if row else 0) + [turn(), turn(), turn()]
    # rows of other numbers: a full pace of nothing or less, and the slowing down at the far side
    ops += [tower(1), at3('tower', 0.0, 0.0, 5.0)]
    for fastest, x in itertools.product((0.0, MINUS_ZERO, -1.0, NAN, INF), (0.0, 0.01, NAN)):
        ops += [pf('numbers', 1, fastest, 0), me(moved=(x, 0.0, 0.0))] + here(m25c=0.5) + [turn(), turn()]
    for m34 in (0, 0x1000000, 0xFF000000, angle(99), angle(120), angle(-99), 0x80000000):
        ops += [pf('numbers', 1, 0.02, angle(100)), me(moved=(0.1, 0.0, 0.0))] + here(m25c=0.5, m34=m34) + [turn(), turn()]
    ops += [pf('numbers', 1, 0.02, 0)]
    # not with him but told from where: the row's own yaw
    for m34, share in itertools.product((0, 0xA38E38E3, 0xA38E38E4, 0xA38E3000, 0xA0000000, 0xB0000000, 0x23000000, 0x24000000), (0.0, 0.7, -0.7)):
        ops += [tower(1), me((0.0, -5.0, 0.0))] + here(m250=0, m34=m34, m25c=share) + [turn(), turn()]
    for _ in range(100):
        ops += [tower(rng.randrange(2)), me([rng.uniform(-5, 5) for _ in range(3)], [rng.uniform(-0.05, 0.05) for _ in range(3)]),
                at3('tower', *[rng.uniform(-9, 9) for _ in range(3)])]
        ops += here(m250=rng.randrange(4) and 1, m34=rng.getrandbits(32), m25c=rng.uniform(-1, 1)) + put(m254=rng.random()) + [turn(*[rng.uniform(-9, 9) for _ in range(3)])] * 3
    return ops


def turn_stops():
    no_row = tower(5)
    round_ = [place(0), 'pfflags 0', UPRIGHT, no_row] + put(m264=1, m29e=0xFFFF, m248=1, m250=1)
    return [(['pfwall none', turn()], 'fault@34ce48'), (['pvlink no link', turn()], 'fault@556e7c'), (flat_view() + ['pflink no way', turn()], 'fault@34ced8'),
            (round_ + ['pvlink no link', turn()], 'fault@34d408'), (round_ + put(m250=0) + ['pflink no place', turn()], 'fault@34d45c'),
            (round_ + put(m250=0) + [turn()], 'fault@34d460'), (round_ + [turn()], 'fault@34d4a8'),
            (round_ + [tower(0), 'pflink no moved', turn()], 'fault@34d4c4'),
            (flat_view(m29e=0, m2a1=1) + ['pflink no place', turn()], 'fault@115c74'), (put(m29c=1) + ['pfwall none', 'pfgoal'], 'fault@5549d8'),
            (put(m29c=0) + ['pfwall none', 'pfgoal'], None)]


def real_cases():
    """The rooms and the towers of the player's own dump: a target at each corner and in the middle of some rooms' camera limits, Link
    at the others; and Link round each tower's middle."""
    import byaml
    fs = startup_romfs.romfs()
    if fs is None:
        return []
    read = lambda name: byaml.parse(fs.read(fs.find('/World/Byaml/%s.byaml' % name), 0, 1 << 30))
    ops = [SCREEN, place(0), 'pfengine 0', 'pfpad 90000'] + put(m54=0)
    limits = read('CameraLimitArea')
    for name in ('AttractionDark1', 'AttractionDark2', 'DungeonKame1'):
        for entry in limits.get(name, ())[:6]:
            box = entry['AABB']   # the most of x, y and z, then the least
            xs, zs = (box[3], box[0]), (box[5], box[2])
            y = 0.0
            corners = [(x, y, z) for x in xs for z in zs]
            middle = (sum(xs) / 2, y, sum(zs) / 2)
            for t in corners + [middle]:
                eye = (t[0], y + 20.0, t[2] + 12.0)
                ops += [pf('box', 1, *[0.0] * 6, 1.0, 0, 0.0), pf('look', 1, *t), pf('draw', 1, *t, 24.0, 0, 0, 1), pf('box', 0, *[0.0] * 6, 1.0, 0, 0.0)]
                for at in corners + [middle]:
                    ops += [me(at, (0.0, 0.0, -0.05)), pf('keep', *t, *eye, 1.5), pf('add', 0, *at, 3.0, 5), pf('draw', 0, *t, 24.0, 1, 0, 0)]
    towers = [e['SRT'][6:] for e in read('DungeonKame1_stage')['Objs'] if e['ID'] == 0x186]
    assert towers, 'the dump\'s DungeonKame1 has no tower'
    out = [(ops, None)]
    ops = [place(0), 'pfflags 0', UPRIGHT] + put(m264=1, m29e=0xFFFF, m254=1.0, m248=1, m250=1, m34=0, m25c=0.0)
    for (x, y, z), row in itertools.product(towers, (0, 1)):
        ops += [tower(row), at3('tower', x, y, z)]
        for i in range(12):
            a = i * 0.05
            ops += [me((x + 4 * math.sin(a), y, z + 4 * math.cos(a)), (0.02, 0.0, 0.01)), turn(x + 4 * math.sin(a), y, z + 4 * math.cos(a))]
    return out + [(ops, None)]


# Dead by the functions' own code, each for the reason given:
PAST = 'a limit over a place past it is below 1, so the two parts are never both 1 with Link out of the picture: 0x00588CFC answered'
STEPS = 'the step is 0.005 at least, or not a number, which the compare before takes: so it never leads the other way'
FLAT_YET = 'the branch at 0x0034CEC4 goes past all this without +0x20 set, and nothing on the way here writes it'
WAIVE = ([(a, 'held') for a in (0x002E1368, 0x002E136C, 0x002E1378)] +                             # PAST
         [(a, 'failed') for a in (0x002E16A0, 0x002E16D4)] + [(0x002E16D8, 'run')] +               # STEPS
         [(a, 'failed') for a in (0x0034CF5C, 0x0034CF60, 0x0034D0C8, 0x0034D0CC, 0x0034D154, 0x0034D158, 0x0034D268, 0x0034D26C)])   # FLAT_YET


def cases():
    rng = random.Random(405)
    out = [(angle_ops(rng), None), (box_ops(rng), None), (goal_ops(), None), (flat_ops(rng), None), (flat_more_ops(rng), None), (upright_ops(rng), None), (round_ops(rng), None)]
    out += look_cases() + picture_cases(rng) + tower_cases() + turn_stops() + real_cases()
    # a view made while the stage has no numbers
    out_ = [(NORMAL, READY + ['pvrow none', 'pvmake', me(), UPRIGHT] + put(m264=0) + [turn()], 'fault@34d42c')]
    return out_ + [(NORMAL, START + [one for op in ops for one in op.split('|')], stop) for ops, stop in out]


@test('follow_parts', startup_run.SOURCES + ME + ['tests/differential/test_follow_parts.py', 'tools/byaml.py'])
def follow_parts(c):
    startup_run.run(c, 'follow_parts', cases(), WAIVE, FUNCTIONS, start=START)
