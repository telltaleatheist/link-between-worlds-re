"""How far ahead of Link the camera looks (src/game/common/follow_lead.cpp; docs/stages.md, "How far ahead the camera looks"):
0x0036FA58 with 0x0036F590 under it, frame by frame, on made-up places, ways and speeds of Link; the hidden actors that move
what it looks at (camera_tags.cpp), the room a place is in (stage_lookups.cpp), a change of the camera's distance
(0x0029FA1C) and the sides of the picture a place is past (0x00588F28). Each against the original in Unicorn after main, every
number compared; then the player's own stages, where those actors stand. tests/objects/lead_read.py has the operations."""
import collections
import itertools
import math
import os
import random
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)
_TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools')
if _TOOLS not in sys.path:
    sys.path.insert(0, _TOOLS)

import arm_original  # noqa: E402
import byaml  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_camera_area import HOLD_ORIGIN, INF, held  # noqa: E402
from test_stage_file import NORMAL, room, stage_paths  # noqa: E402

ME = ['tests/differential/test_lead.py', 'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py',
      'tests/objects/byaml_file.py', 'tools/byaml.py']
QUIET_NAN, NEGATIVE_NAN, SMALL = 0x7FC00000, 0xFFC00001, 0x00000001
EDGES = (0.0, -0.0, 1.0, -1.0, 1e-39, 1e-30, 1e30, INF, -INF, QUIET_NAN, NEGATIVE_NAN)
UPRIGHT, FLAT = 1.0, 0.8
START = held([room(0, 10), room(1, 11), room(2, 12)]) + ['cnow 0 1', 'ldnew']
FACE = 0xC0000000


def bits(v):
    return v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]


def number(v):
    return struct.unpack('<f', struct.pack('<I', v))[0]


def around(v):
    """`v` and the numbers right beside it."""
    b = bits(float(v))
    return number(b - 1), float(v), number(b + 1)


def w(*values):
    return ' '.join('%x' % bits(v) for v in values)


def puts(op, fields):
    out = [op]
    for name, v in fields.items():
        if isinstance(v, (tuple, list)):
            out += ['%s%d %x' % (name, i, bits(e)) for i, e in enumerate(v)]
        else:
            out.append('%s %x' % (name, bits(v)))
    return ' '.join(out)


# a lead that has done with the tag, on its way
FRESH = dict(now=(0.0, 0.0, 0.0), ratio=0x3D274140, m10=0, m11=0, m12=0, m13=0, m14=0, m15=0, m16=0, m17=0xFF, room=0xFFFF, m1a=45,
             tag=(0.0, 0.0, 0.0), area=(0.0, 0.0, 0.0), lim=(0.0, 0.0, 0.0), kind=0, speed=0.0, way=0, still=0, up=UPRIGHT, aim=0,
             look=0, alone=0, push=(0.0, 0.0, 0.0), at=(1.0, 2.0, 3.0), **{'from': (1.5, 2.25, 2.0), 'in': (0.0, 0.0, 0.0)})


def step(**fields):
    return puts('ldstep', dict(FRESH, **fields))


def then(**fields):
    """A step of the lead as it stands."""
    return puts('ldstep', fields)


def actor(i, cls='tag', kind=0x99, number=0, gone=0, ready=1, arg3=0, offset=(1.0, 0.0, -2.0), place=(0.0, 0.0, 0.0),
          box=(-1.0, -1.0, -1.0, 1.0, 1.0, 1.0), none=False):
    return 'ldactor %x %s %x %x %x %x %x %s%s' % (i, cls, kind, number, gone, ready, arg3, w(*offset, *place, *box), ' none' if none else '')


def collector():
    out = []

    def case(ops, stop=None, start=START):
        out.append((NORMAL, start + list(ops), stop))

    return out, case


# Dead by the functions' own code, each for the reason given:
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread has the place made meanwhile; one thread runs here'
EIGHT = 'the loop runs from 0 to 7, so the count is always below the eight it is compared with'
AIMED = 'an aim counts (+0x12) only for one who is upright: 0x0036FB68 to 0x0036FB74 clear it for any other'
FARTHER = 'the two it is one of (0x0036FE84) are 2 and 2.5, and what it is compared with 1.25'


# --- the parts ---

PART_FUNCTIONS = [(0x0029FA1C, 132), (0x0036F590, 312), (0x004D80A4, 72), (0x004D8490, 84), (0x0053B588, 284), (0x0053F400, 24),
                  (0x0054729C, 44), (0x005472CC, 224), (0x00547D48, 184), (0x00581D48, 20), (0x00588F20, 176), (0x00589050, 268),
                  (0x0068C690, 256)]
PART_DEAD = ([(a, 'held') for a in (0x005472F0, 0x0054733C, 0x00547380, 0x005890D0)] +   # GUARD
             [(a, 'failed') for a in (0x00589080, 0x0058909C)])                          # EIGHT


def box_room(i, low, high, middle=None):
    return 'ldroom %x ' % i + w(*low, *high, *(middle or [(a + b) / 2 for a, b in zip(low, high)]))


def part_cases():
    out, case = collector()
    draw = random.Random(404)

    # a change of distance: before it starts, on its way to the end, done; numbers at the edges
    ops = ['ldzoom z04 %x z08 %x z0c %x z10 %x z14 14 z18 3' % tuple(map(bits, (12.0, 20.0, 25.0, 40.0)))] + ['ldzoom'] * 26
    for left, wait in itertools.product((0, 1, 2, 3, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF), (0, 1, 0xFFFFFFFF, 0x80000000)):
        ops += ['ldzoom z04 %x z08 %x z0c %x z10 %x z14 %x z18 %x' % (*map(bits, (1.0, 7.0, 3.0, 0.1)), left, wait)]
    for a, b in itertools.product(EDGES, repeat=2):
        ops += ['ldzoom z04 %x z08 %x z0c %x z10 %x z14 3 z18 0' % tuple(map(bits, (a, b, b, a)))]
    case(ops)

    # past the limit or not, by the offsets of the room and the area; which room it is
    ops = []
    for a, b in itertools.product((0.0, -0.0, 1.0, -1.0, QUIET_NAN, INF), repeat=2):
        for x, z in ((1.5, -0.5), (-1.5, 0.75), (0.5, -1.5), *itertools.product(around(0.875), around(-1.125)), (QUIET_NAN, 1.0)):
            ops += [puts('ldsettle', dict(now=(x, 0.5, z), lim=(a, 3.0, b), area=(0.125, 0.25, 0.125), room=0xFFFF, **{'in': (0.0, 1.0, 0.0)}))]
    for number_ in (0xFFFF, 0, 1, 10, 11, 0x8000):
        ops += [puts('ldsettle', dict(now=(1.0, 2.0, 3.0), lim=(1.0, 1.0, 1.0), room=number_, **{'in': (0.5, 0.5, 0.5)}))]
    case(ops)

    # ways, their angles, and one cut short
    ops = ['ldway %x %s' % (a, w(v)) for a in (0, 0x20000000, 0x3FFFFFFF, 0x80000001, 0xFFFFFFFF) for v in EDGES]
    ops += ['ldway %x %s' % (draw.getrandbits(32), w(draw.uniform(-9, 9))) for _ in range(100)]
    ops += ['ldangle ' + w(a, 7.0, b) for a in EDGES for b in EDGES]
    ops += ['ldangle ' + w(draw.uniform(-9, 9), 0.0, draw.uniform(-9, 9)) for _ in range(200)]
    for a, b in itertools.product(EDGES, repeat=2):
        ops += ['ldshort ' + w(a, 0.0, b, 1.0), 'ldshort ' + w(3.0, a, 4.0, b)]
    ops += ['ldshort ' + w(3.0, 0.0, -4.0, v) for v in around(5.0)]
    ops += ['ldshort ' + w(*[draw.uniform(-3, 3) for _ in range(4)]) for _ in range(100)]
    ops += ['ldput aim 12345678', 'ldaim', 'ldno part48', 'ldaim']
    case(ops)

    # the room a place is in: on every side of a box, at its corners, in several, in none
    ops = ['ldrooms 1', box_room(0, (-4.0, -1.0, -3.0), (4.0, 1.0, 3.0))]
    ops += ['ldat ' + w(x, y, z) for x in (*around(4.0), 0.0, *around(-4.0), QUIET_NAN, INF, -INF) for y in (*around(1.0), 0.0, *around(-1.0), QUIET_NAN)
            for z in (*around(3.0), 0.0, *around(-3.0), QUIET_NAN)]
    ops += ['ldrooms 3', box_room(1, (-4.0, -1.0, -3.0), (4.0, 1.0, 3.0)), box_room(2, (2.0, -1.0, 0.0), (8.0, 1.0, 9.0))]
    ops += ['ldat ' + w(draw.uniform(-5, 9), 0.0, draw.uniform(-4, 10)) for _ in range(200)]
    for i, axis in itertools.product((0, 1, 2), range(3)):
        for v in (QUIET_NAN, INF, -INF, 1e30):
            low, high, middle = [-4.0, -1.0, -3.0], [4.0, 1.0, 3.0], [0.0, 0.0, 0.0]
            (low, high, middle)[i][axis] = v
            ops += [box_room(0, low, high, middle), 'ldrooms 1', 'ldat ' + w(1.0, 0.0, 1.0), 'ldrooms 2', 'ldat ' + w(1.0, 0.0, 1.0)]
    ops += ['ldrooms 0', 'ldat ' + w(1.0, 0.0, 1.0), 'ldrooms ffffffff', 'ldat ' + w(1.0, 0.0, 1.0)]
    ops += [box_room(i, (i, 0.0, 0.0), (i + 1.5, 1.0, 1.0)) for i in range(64)] + ['ldrooms 40']
    ops += ['ldat ' + w(i + 0.25, 0.5, 0.5) for i in range(66)]
    # the room of one that moves the camera: its own, or -1 for all
    for arg3, x in itertools.product((0, 1, 0x8000), (3.0, 60.0, 90.0)):
        ops += [actor(0, arg3=arg3, place=(x, 0.5, 0.5)), 'ldtag 0']
    ops += ['ldis 0 ' + what for what in ('tag', 'area', 'between', 'base')]
    case(ops + ['cstage', 'ldat ' + w(3.0, 0.5, 0.5), 'ldtag 0'])
    case(['ldrooms 41', 'ldat ' + w(3.0, 0.5, 0.5)], 'ours@53b5d0')
    case(['cplace nomap', 'ldat ' + w(3.0, 0.5, 0.5)], 'fault@581d48')

    # the areas: in the box, on its sides and past them; which of eight counts; numbers that name none, or another
    ops = [actor(0, 'area', 0x9A, 0x00000007), 'ldput n0 7']
    sides = (*around(1.0), 0.0, *around(-1.0), QUIET_NAN)
    ops += ['ldarea ' + w(x, y, z) for x in sides for y in sides for z in sides]
    ops += [actor(1, 'area', 0x9A, 0x00400008, offset=(3.0, 4.0, 5.0), box=(0.5, -2.0, -2.0, 3.0, 2.0, 2.0)),
            actor(2, 'area', 0x9A, 0x00800009, gone=1), actor(3, 'other', 0x9A, 0x00C0000A), actor(4, 'tag', 0x99, 0x0100000B)]
    numbers = (7, 0x00400008, 0x00800009, 0x00C0000A, 0x0100000B, 8, 0x01400007)
    for eight in [(7, 0x00400008), (0x00400008, 7), (0, 7), numbers, numbers[::-1], (0x00800009,) * 8, (8,) * 7 + (7,)] + [(n,) for n in numbers]:
        ops += [puts('ldput', dict(n=tuple(eight) + (0,) * (8 - len(eight))))] + ['ldarea ' + w(x, 0.0, 0.0) for x in (0.0, 0.75, 2.0, 9.0)]
    case(ops)
    for i in range(3):
        for j in (0, 1):
            box = [-1.0, -1.0, -1.0, 1.0, 1.0, 1.0]
            box[3 * j + i] = QUIET_NAN
            case([actor(0, 'area', 0x9A, 7, box=box), 'ldput n0 7', 'ldarea ' + w(0.0, 0.0, 0.0)])
    case([actor(0, 'area', 0x9A, 7, none=True), 'ldput n0 7', 'ldarea ' + w(0.0, 0.0, 0.0)], 'fault@547d58')
    case([actor(0, 'area', 0x9A, 7), 'ldput n0 7', 'ldno actors', 'ldarea ' + w(0.0, 0.0, 0.0)], 'fault@52fba8')

    # the sides of the picture: a view that shifts and one that turns, by each of the cameras and projections
    plain = (1.0, 0.0, 0.0, 0.5, 0.0, 1.0, 0.0, -0.25, 0.0, 0.0, 1.0, -8.0)
    turned = (0.8, 0.0, 0.6, 1.0, 0.36, 0.8, -0.48, -2.0, -0.48, 0.6, 0.64, -12.0)
    deep = (1.5, 0.0, 0.0, 0.0, 0.0, 2.5, 0.0, 0.0, 0.0, 0.0, -1.25, -2.0, 0.0, 0.0, -1.0, 0.0)
    ops = []
    for flags, view in itertools.product(range(4), (plain, turned)):
        ops += ['ldview %x ' % flags + w(*view, *deep)]
        for x, y in itertools.product((-9.0, -4.0, -1.0, 0.0, 2.0, 4.5, 9.0, QUIET_NAN, INF), repeat=2):
            ops += ['ldsides ' + w(x, y, 1.0, 0.667), 'ldsides ' + w(x, y, 1.0, 0.5, 0.75)]
    ops += ['ldview 0 ' + w(1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, *[float(i % 5 == 0) for i in range(16)])]
    for v in (0.5, -0.5):
        ops += ['ldsides ' + w(x, y, 1.0, 0.5) for x in around(v) for y in around(v)]
    ops += ['ldsides ' + w(0.0, 0.0, 1.0, QUIET_NAN)]
    case(ops)
    case(['ldview none', 'ldsides ' + w(0.0, 0.0, 1.0, 0.5)], 'fault@51e5c0')
    case(['ldview bare', 'ldsides ' + w(0.0, 0.0, 1.0, 0.5)], 'fault@51e5c4')
    return out


@test('lead_parts', sources=startup_run.SOURCES + ME)
def lead_parts(c):
    """What the lead's step and the camera's frame ask, each called by itself: a change of distance, the limit, ways across the
    ground, the room a place is in, the actors that move what is looked at, and the sides of the picture."""
    startup_run.run(c, 'lead_parts', part_cases(), functions=PART_FUNCTIONS, dead=PART_DEAD, start=START)


# --- the step ---

STEP_FUNCTIONS = [(0x0036F590, 312), (0x0036FA58, 0x3704B8 - 0x36FA58)]
STEP_DEAD = [(0x0036FABC, 'held'),   # GUARD
             (0x0036FEA4, 'held'),   # FARTHER
             (0x0036FEB8, 'held')]   # AIMED


def step_cases():
    out, case = collector()
    draw = random.Random(4040)

    # what he does now and what he did before; charged and alone; started over; aimed before
    for up in (UPRIGHT, FLAT):
        ops = []
        for kind, was in itertools.product((0, 1, 4, 5, 6, 8, 2), (0, 1, 4, 5, 6, 8, 9)):
            for m11, m16, alone in itertools.product((0, 1), repeat=3):
                ops.append(step(up=up, kind=kind, m10=was, m11=m11, m16=m16, alone=alone, now=(0.5, 0.25, -0.5), aim=0x31000000,
                                look=0x4F000000, speed=1.0, way=0x23456789))
            for m12, m13, m15 in itertools.product((0, 1), repeat=3):
                ops.append(step(up=up, kind=kind, m10=was, m12=m12, m13=m13, m15=m15, now=(1.5, 0.25, -1.5), aim=0xD1000000, look=FACE))
        case(ops)
    # aiming, all round; the nearest of eight ways exactly between two; then let go of, and walking on from there
    ops = [step(kind=kind, aim=a, look=a) for kind in (4, 5, 6) for a in [i << 28 for i in range(16)] + [(i << 28) - 1 & 0xFFFFFFFF for i in range(16)]]
    for kind, up, way in itertools.product((4, 5), (UPRIGHT, FLAT), (0, 0x55555555, FACE)):
        ops += [step(kind=kind, up=up, aim=way, look=way, area=(0.0, 0.0, 0.0), m17=0xFF)] + [then()] * 2
        ops += [then(kind=0)] * 3 + [then(speed=1.0, way=way)] * 4 + [then(way=way + 0x90000000 & 0xFFFFFFFF)] * 60
    case(ops)

    # from a standstill at full speed until it settles, every way; turned about; stopped
    for up in (UPRIGHT, FLAT):
        for way in range(0, 1 << 32, 1 << 29):
            case([step(up=up, speed=1.0, way=way + 0x01234567 & 0xFFFFFFFF), 'ldrun 60', then(way=way + 0x80000000 & 0xFFFFFFFF), 'ldrun 60',
                  then(way=way + 0x30000000 & 0xFFFFFFFF, speed=0.4), 'ldrun 60', then(speed=0.0), 'ldrun 5'])
    # walks as a player's: the way and the speed change now and then, he is pushed, aims, charges, goes flat
    for n in range(6):
        ops = [step()]
        for _ in range(60):
            change = {'way': draw.getrandbits(32), 'speed': draw.choice((0.0, 0.4, 1.0, 1.0, 1.3, draw.random())), 'aim': draw.getrandbits(32),
                      'look': draw.getrandbits(32), 'kind': draw.choice((0, 0, 0, 0, 1, 4, 5, 6, 8)), 'alone': draw.getrandbits(1),
                      'still': draw.choice((0, 0, 1)), 'up': draw.choice((UPRIGHT, UPRIGHT, UPRIGHT, FLAT)),
                      'from': [draw.uniform(-2, 4) for _ in range(3)]}
            if draw.random() < 0.3:
                change['push'] = [draw.choice((0.0, draw.uniform(-0.05, 0.05))) for _ in range(3)]
            ops += [then(**change), 'ldrun %x' % draw.randrange(1, 12)]
        case(ops)

    # speeds at the edges, and just to both sides of the full one
    speeds = EDGES + around(1.0) + (0.5, 1.5, number(0x80000001))
    ops = []
    for up, m12, speed in itertools.product((UPRIGHT, FLAT), (0, 1), speeds):
        ops += [step(up=up, m12=m12, speed=speed, way=way, now=now) for way in (0, 0x20000001, 0xAAAAAAAA)
                for now in ((0.0, 0.0, 0.0), (0.7, 0.1, -0.9))]
    # pushed, standing and going: the goal cut to the reach
    for up, m12, still, speed in itertools.product((UPRIGHT, FLAT), (0, 1), (0, 1, 2), (0.0, 0.5, 1.0)):
        for push in ((0.0, 0.0, 0.0), (0.05, 0.0, 0.0), (0.0, 0.05, 0.0), (0.0, 0.0, -0.05), (-0.0, -0.0, -0.0), (0.5, 0.5, 0.5),
                     (QUIET_NAN, 0.0, 0.0), (0.0, QUIET_NAN, 0.0), (0.0, 0.0, INF)):
            ops += [step(up=up, m12=m12, speed=speed, still=still, push=push, way=0x40000000, now=(0.25, 0.0, 0.5))]
    for x in around(1.25 / 35):   # as far as it may, by the push alone
        ops += [step(up=FLAT, push=(x, 0.0, 0.0)), step(push=(0.0, 0.0, x * 7 / 5 * 2))]
    case(ops)

    # standing where an aim left it: at the reach, at the farthest, and just beside each
    ops = []
    for up, m13 in itertools.product((UPRIGHT, FLAT), (0, 1)):
        for v in (*around(1.25), 1.7, *around(2.0), 2.2, *around(2.5), 3.0, 0.0, INF, QUIET_NAN):
            for now in ((v, 0.0, 0.0), (0.0, 0.0, v), (0.0, 0.0, -v if not isinstance(v, int) else v), (v, 9.0, v)):
                ops += [step(up=up, m12=1, m13=m13, now=now), then(speed=0.5)]
    for x, z in itertools.product((QUIET_NAN, NEGATIVE_NAN, INF, 0.0, -0.0, 1.0), repeat=2):
        ops += [step(up=up, m12=1, m13=m13, now=(x, 0.0, z), speed=s) for up in (UPRIGHT, FLAT) for m13 in (0, 1) for s in (0.0, 1.0)]
    case(ops)

    # started over from where the target was: how high, how far, with what is held taken off
    ops = []
    for up in (UPRIGHT, FLAT):
        for y in (*around(0.5), 0.0, *around(-0.5), 7.0, -7.0, INF, -INF, QUIET_NAN):
            ops += [step(up=up, m11=1, at=(0.0, 0.0, 0.0), **{'from': (0.25, y, 0.5)})]
        for x, z in itertools.product((0.0, 0.5, *around(1.25), 2.0, 9.0, -9.0, INF, QUIET_NAN), repeat=2):
            ops += [step(up=up, m10=1, at=(0.0, 0.0, 0.0), area=(0.25, 0.0, 0.0), **{'from': (x, 0.0, z), 'in': (0.0, 0.0, 0.5)})]
    case(ops)

    # flat on a wall: it turns about, and what goes aside of the way
    ops = []
    for _ in range(500):
        a = draw.uniform(0, 2 * math.pi)
        ops += [step(up=FLAT, now=(math.sin(a) * 1.2, draw.choice((0.0, 0.3)), math.cos(a) * 1.2), speed=draw.choice((0.3, 1.0)),
                     way=draw.getrandbits(32), ratio=draw.choice((0.01, 0.05, 0.4, 1.0)), m12=draw.getrandbits(1)), then()]
    for x, z, way in itertools.product((0.0, 1.25, -1.25, 1e-20, QUIET_NAN, INF), (0.0, 0.5, -1.25, QUIET_NAN), range(0, 1 << 32, 1 << 30)):
        ops += [step(up=FLAT, now=(x, y, z), speed=1.0, way=way, ratio=r) for y, r in ((0.0, 0.1), (0.5, 1.0))]
    case(ops)
    # any numbers at all
    ops = []
    any_ = lambda: draw.choice(EDGES + (draw.uniform(-3, 3),) * 30)
    three = lambda: (any_(), any_(), any_())
    for _ in range(700):
        ops += [step(up=draw.choice((UPRIGHT, UPRIGHT, FLAT, QUIET_NAN, -1.0)), now=three(), ratio=any_(), m10=draw.choice((0, 0, 0, 1, 8)), m12=draw.getrandbits(1),
                     m13=draw.getrandbits(1), tag=three(), area=three(), lim=three(), speed=any_(), way=draw.getrandbits(32),
                     push=three() if draw.random() < 0.3 else (0.0, 0.0, 0.0), at=three(), m1a=draw.choice((0, 3, 44, 45)),
                     **{'from': three(), 'in': three()})]
    case(ops)

    # the tag of a room: looked for twice; not ready; ready, for a room or for all; gone; of another class; then its 45 frames
    look = lambda **k: step(m17=0, m1a=0, **k)
    case([look(), then(), then(), actor(0), then(), 'ldrun 2', then(m17=1), 'ldrun 3'])
    case([actor(0, ready=0), look(), then(), then(), actor(0), then(), then()])
    for arg3, number_ in ((0, 0), (1, 0), (1, 1)):
        ops = ['ldrooms 2', box_room(0, (-1.0, -1.0, -1.0), (1.0, 1.0, 1.0)), box_room(1, (9.0, -1.0, -1.0), (12.0, 1.0, 1.0))]
        ops += [actor(0, 'other', 0x20), actor(2, gone=1), actor(3, arg3=arg3, place=(10.0 * number_, 0.0, 0.0), offset=(1.0, 3.0, -2.0)), actor(4)]
        case(ops + [look(speed=1.0), 'ldrun 30', then(speed=0.0), 'ldrun 12', then(kind=4), 'ldrun 3', then(kind=0), 'ldrun 3'])
    case([actor(0, 'other'), look(), then(), then()])
    case([actor(0, 'area', number=7), look(), then(), then()])
    ops = [step(m1a=n & 0xFFFF, tag=(1.0, -2.0, 0.5)) for n in (0, 1, 21, 22, 23, 43, 44, 45, 46, 0x7FFF, -1, -46, -0x8000)]
    ops += [step(m1a=9, tag=(a, b, 0.0)) for a in EDGES for b in EDGES]
    ops += [step(m17=n) for n in (0, 1, 2, 0x7F, 0x80, 0xFE)]
    case(ops)

    # an area: gone into and out of; how far it goes in a frame; what of it there is keeps a limit off
    ops = [actor(0, 'area', 0x9A, 7, offset=(0.0, 0.0, -2.0)), 'ldput n0 7', step(speed=1.0), 'ldrun 5', then(lx=5.0), 'ldrun 8', then(lx=0.0), 'ldrun 40',
           then(kind=4, aim=0x80000000), then(kind=0, speed=0.0), 'ldrun 3', then(lx=5.0), 'ldrun 40']
    case(ops)
    ops = [actor(0, 'area', 0x9A, 7, offset=(0.0, 0.0, 0.0)), 'ldput n0 7']
    step_ = number(0x3DA3D70A)
    for v in (*around(step_), 0.0, -step_, 1.0, INF, QUIET_NAN):
        ops += [step(area=a) for a in ((v, 0.0, 0.0), (0.0, v, 0.0), (0.0, 0.0, v), (v, v, v))]
    for x, y, z in itertools.product((0.0, -0.0, 1.0, QUIET_NAN), repeat=3):   # nothing held at all: the limit goes
        ops += [step(lx=9.0, kind=1, m10=1, area=(x, y, z), lim=(1.0, 2.0, 3.0), now=(1.0, 0.0, 2.0))]
    case(ops)

    # what it reads through null
    for part, at in (('link', '36fb88'), ('camera', '589084')):
        case(['ldno ' + part, step()], 'fault@' + at)
    case(['ldno look', step(kind=4), step(kind=5)], 'fault@36fc44')
    case(['ldno part48', step(kind=4, aim=0x12345678), step(kind=6)])
    case(['ldno part14', step(), step(kind=4)], 'fault@53f408')
    case(['ldno actors', step(), step(m17=1)], 'fault@36fa94')
    case(['ldno table', step(), step(m17=0)], 'fault@36fa9c')
    case(['ldno place', step(), actor(0, 'area', 0x9A, 7), 'ldput n0 7', step()], 'fault@547d4c')
    return out


@test('lead_step', sources=startup_run.SOURCES + ME)
def lead_step(c):
    """0x0036FA58: every number of the lead after each frame, on made-up walks of Link, at each of its bounds and just beside
    them, on numbers that are none, with the actors that move it, and at each stop."""
    startup_run.run(c, 'lead_step', step_cases(), functions=STEP_FUNCTIONS, dead=STEP_DEAD, start=START)


# --- the player's own stages ---

def entry_ids():
    """The "ID"s of the two actors in a stage file, by the tables 0x003C79C0 and 0x003C5604 read."""
    code = arm_original.code_bin_path().read_bytes()
    word = lambda at: struct.unpack_from('<I', code, at - 0x100000)[0]
    kinds = [word(word(0x003C65B0 + 4 * i)) for i in range(330)] + [word(word(0x003C760C + 4 * i)) for i in range(7)]
    kinds += [None] + [word(word(0x003C7628 + 4 * i)) for i in range(83)] + [None] + [word(word(0x003C7774 + 4 * i)) for i in range(147)]
    return {kind: struct.unpack_from('<H', code, 0x0069E248 - 0x100000 + 2 * kinds.index(kind))[0] for kind in (0x99, 0x9A)}


def real_stages():
    """{path: [(kind, its "ARG", its scale, its place)]} for the stages of the player's with either."""
    ids = {v: k for k, v in entry_ids().items()}
    files, found = startup_romfs.romfs(), collections.OrderedDict()
    for path in stage_paths():
        entry = files.find('/' + path)
        for e in byaml.parse(bytes(files.read(entry, 0, entry[2]))).get('Objs') or []:
            if isinstance(e, dict) and e.get('ID') in ids:
                found.setdefault(path, []).append((ids[e['ID']], e['ARG'], e['SRT'][:3], e['SRT'][6:9]))
    return found


def real_cases():
    out = []
    for path, those in real_stages().items():
        ops = ['jheap 60000', 'tfile ' + path, 'tstage 2', 'tsystem ' + HOLD_ORIGIN, 'cplace 8 1 -', 'cnow 0 1', 'ldnew']
        numbers = []
        for i, (kind, arg, scale, at) in enumerate(those):
            offset = (number(bits(arg[0] * number(0x3C23D70A))), 0.0, number(bits(arg[1] * number(0x3C23D70A))))
            half = [abs(v) / 2 for v in scale]
            box = [a - h for a, h in zip(at, half)] + [a + h for a, h in zip(at, half)]
            ops += [actor(i, 'tag' if kind == 0x99 else 'area', kind, i << 22 | 5, arg3=arg[3] & 0xFFFF, offset=offset, place=at, box=box)]
            if kind == 0x9A:
                numbers.append(i << 22 | 5)
        ops += [puts('ldput', dict(n=(numbers + [0] * 8)[:8]))]
        for i, (kind, arg, scale, at) in enumerate(those):
            if kind == 0x99:
                ops += ['ldtag %x' % i]
        for kind, arg, scale, at in those:   # he walks up through each, at full speed, and off; on the ground where that is in it
            at = [at[0], 0.0 if abs(at[1]) <= scale[1] / 2 else at[1], at[2]]
            ops += ['ldhere ' + w(*at), step(m17=0, m1a=0, speed=1.0, way=0x80000000, lx=at[0], ly=at[1], lz=at[2] + scale[2] / 2 + 1)]
            for k in range(24):
                z = at[2] + (scale[2] / 2 + 1) * (1 - k / 10)
                ops += ['ldhere ' + w(at[0], at[1], z), then(lx=at[0], ly=at[1], lz=z, at=(at[0], at[1], z)), 'ldrun 3']
            ops += [then(speed=0.0), 'ldrun 6']
        out.append((NORMAL, ops, None))
    return out


@test('lead_stages', sources=startup_run.SOURCES + ME)
def lead_stages(c):
    """The lead in each of the player's stages with a TagCameraOffset or an AreaCameraOffset, on the stage's own rooms and the
    entries' own numbers, read when it runs: Link walks north through each. The boxes are the entries' sizes; the actors'
    makers are not run."""
    startup_run.run(c, 'lead_stages', real_cases(), functions=())
