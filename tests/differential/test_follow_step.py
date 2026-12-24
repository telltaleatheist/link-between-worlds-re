"""The frame of the view that follows Link (0x0034F96C, src/game/common/follow_step.cpp; docs/stages.md, "The view that follows Link: its
frame") against the original in Unicorn, after main. First with every call answered: each call in order with what it is given and
every byte of the view and of the pose then, and all of the camera after it, on views that differ from a plain one by what each part of
the frame goes by, at the edges of every number, and on views and Links drawn at random. Then with nothing answered, in rooms of the
player's stages with a box, a ring and a path, along drawn walks. tests/objects/follow_step_read.py has the operations."""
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
from follow_step_read import FIELDS  # noqa: E402
from test_camera_area import held, rail, room, uses, wide  # noqa: E402
from test_play_camera import HERE, INF, ME as CAMERA, NEGATIVE_NAN, NORMAL, QUIET_NAN, ROWS, SCREEN, SMALL, STANDS, STEPS, link as camera_link, place, row, w  # noqa: E402

ME = ['tests/differential/test_follow_step.py'] + CAMERA
NAN, MINUS_ZERO = QUIET_NAN, 0x80000000
ODD = (NAN, NEGATIVE_NAN, INF, -INF, MINUS_ZERO, SMALL)


def bits(v):
    return v & 0xFFFFFFFF if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]


def number(v):
    return struct.unpack('<f', struct.pack('<I', v))[0]


def puts(fields, op='fsput'):
    return op + ' ' + ' '.join('%x=%x' % (o, bits(v)) for o, v in fields.items())


def three(at, *v):
    return {at + 4 * i: e for i, e in enumerate(v)}


def link(at=(1.0, 0.25, -2.0), was=(0.95, 0.25, -2.0), up=1.0, way=0x20000000, on=0):
    return 'fslink ' + w(*at, *was, up, way, on)


def told(kind=0, at=(1.0, 0.25, -2.0), speed=1.0, way=0x20000000, m1c=0, m24=0x30000000, floor=0.0, m2c=0, up=1.0, out=(0.0, 1.0)):
    return 'fstold ' + w(kind, *at, speed, way, m1c, m24, floor, m2c, up, *out)


def box(i, lo=(-1.0, -1.0, -1.0), hi=(1.0, 1.0, 1.0), rank=1, most=3.0, share=0.5):
    return 'fsbox ' + w(i, *lo, *hi, rank, most, share)


EMPTY = (3.0, 0.0, 0.0), (-3.0, 0.0, 0.0)
# An upright Link walks: nothing else asks for anything
PLAIN = {o: 0 for o in FIELDS}
PLAIN.update({0x24: 1.5, 0x44: 0.5, 0x48: 0.0, 0x4C: -0.25, 0x9C: 12.0, 0xA0: 12.0, 0xA4: 20.0, 0xA8: 20.0, 0x108: 1.0, 0x10C: 0.5, 0x120: 1.0, 0x132: 0, 0x133: 1,
              0x134: 1, 0x110: 7, 0x1C0: 9.0, 0x1C4: 0.75, 0x1C8: 30.0, 0x228: 0xFFFF, 0x22E: 0xFF, 0x254: 1.0, 0x29E: 0xFFFF, 0x2C: 0x20000000, 0x30: 0x1FFFFFFF,
              **three(0x10, 4.0, 5.0, 6.0), **three(0x14C, 2.0, 1.0, -1.0), **three(0x158, 3.0, 4.0, -2.0), **three(0x230, -1.0, -2.0, -3.0),
              **three(0x2A4, -5.0, 1.0, 6.0), **three(0x2BC, 3.0, 1.0, 5.0)})
CAMERA_PLAIN = {0x80: 0, 0x88: 0, 0x8C: 0, 0x94: 0, 0x95: 0, 0x98: 0}
BASE = [row('now'), row('flat'), 'pftower 0 0 0 0 0', 'fstower ' + w(6.0, 1.0, 7.0), link(), told(), 'fsevent 0']
START = STANDS + ['fsstart', place(0), 'pfflags 0'] + BASE


class Frames:
    """Cases' operations: each frame from the plain view with some fields changed, with a seed of its own."""

    def __init__(self, seed):
        self.rng, self.ops = random.Random(seed), []

    def seed(self):
        return self.rng.getrandbits(32) or 1

    def __call__(self, view=(), camera=(), *more, n=1, tower=False, lo=EMPTY, looks=EMPTY):
        first = [puts(PLAIN | dict(view)), 'pvput m264 %x' % tower, puts(CAMERA_PLAIN | dict(camera), 'fscam'), box(0, *lo), box(1, *looks), *BASE, *more]
        self.ops.append('fsdo ' + ' ; '.join(first))
        self.ops += ['fsstep %x' % self.seed() for _ in range(n)]


def drawn_ops(seed, n):
    """Views, cameras and Links with everything drawn, two frames of each."""
    f = Frames(seed)
    rng = f.rng
    a = rng.getrandbits
    few = lambda *v: rng.choice(v)
    num = lambda lo=-8.0, hi=8.0: rng.uniform(lo, hi) if rng.randrange(12) else rng.choice((0.0, 1.0, -1.0) + ODD)
    vec = lambda lo=-8.0, hi=8.0: [num(lo, hi) for _ in range(3)]
    for _ in range(n):
        flat = a(1)
        v = {0x20: flat, 0x21: few(0, 0, 0, 1), 0x22: few(0, 0, 1), 0x24: num(0, 2), 0x2C: a(32), 0x30: a(32), 0x38: a(32), 0xC: a(32), 0x1C: few(0.0, 0.0, 0.5, num()),
             0x9C: num(5, 20), 0xA0: num(5, 20), 0xA8: num(15, 40), 0x104: num(), 0x108: few(1.0, 0.5, num(0, 1)), 0x10C: num(0, 1), 0x110: few(-2, -1, 0, 3, 29, 30, 40),
             0x114: num(), 0x118: few(0, num()), 0x120: few(1.0, 30.0, num()), 0x124: few(0, 0x1000000, a(32)), 0x128: few(0, 0x2000000), 0x12C: a(32), 0x132: a(1), 0x133: few(0, 1, 1),
             0x134: few(0, 1, 1, 1), 0x137: few(0, 0, 1), 0x139: few(0, 0, 1), 0x13C: a(32), 0x148: few(0, 1), 0x164: few(0, 0, 0, 1), 0x174: few(0x1FFFFFFF, a(32)), 0x180: a(32),
             0x184: num(), 0x188: few(0.0, 5.0, num(0, 40)), 0x18C: a(32), 0x190: a(32), 0x194: few(0.0, 4.0, num(0, 40)), 0x1C4: num(0, 2), 0x1C8: num(15, 40),
             0x228: few(0xFFFF, 0, 5, 9, 10, 29, 30), 0x22A: few(0, 0, 1, 2), 0x22B: few(0, 4, 5, 0xFE, 0xFF), 0x22C: a(1), 0x22D: a(1), 0x22E: few(0, 4, 5, 0xFF),
             0x248: a(1), 0x249: a(1), 0x24A: a(1), 0x24C: few(0.0, 20.0, num(10, 30)), 0x250: a(1), 0x254: num(0, 1), 0x258: a(32), 0x29C: few(0, 1, 2, 3), 0x29D: few(0, 2, 3),
             0x29E: few(0xFFFF, 0xFFFF, 0, 1), 0x2A0: a(1), 0x2A1: a(1), 0x2B0: a(32), 0x2B4: a(32), 0x2B8: a(1), 0x2C8: num(), 0x2CC: few(0.0, num(0, 9)),
             0x30: few(a(32), 0x1FFFFFFF)}
        for at in (0x10, 0x44, 0x14C, 0x158, 0x230, 0x23C, 0x290, 0x2A4, 0x2BC, 0x1A4):
            v.update(three(at, *vec()))
        camera = {0x80: few(0.0, num()), 0x88: few(0, 0, 1), 0x8C: few(0, 0, 0x2000000, 0x1000000, a(32)), 0x94: few(0, 0, 1), 0x95: few(0, 0, 1), 0x98: few(0, 0, 0, 1)}
        here = vec()
        near = [e + rng.uniform(-0.05, 0.05) if isinstance(e, float) else e for e in here]
        f(v, camera, row('now', pitch=num(0, 80), distance=num(5, 20), steady=few(0, 1)), row('flat', pitch=num(0, 80)),
          'pftower %x 0 0 0 0' % a(1), 'fstower ' + w(*vec()), 'pvput v10c ' + w(few(0xFFFFFFFF, 0, 3)),
          link(here, few(here, near, vec()), few(1.0, 0.0, 0.5), a(32), few(0, 0x400007, 0x800009, 0xC0000B)),
          told(rng.randrange(9), few(here, vec()), num(0, 1), a(32), rng.randrange(8), a(32), num(), few(0, 0, 1), few(1.0, 0.5), [num(-1, 1), num(-1, 1)]),
          'fsevent ' + few('0', 'other', 'way', 'way'), *['fsactor %x %x 0' % (i << 22 | b, a(3)) for i, b in ((1, 7), (2, 9), (3, 11))],
          n=2, tower=few(0, 0, 1), lo=few(EMPTY, (vec(), vec()), ((-1.0,) * 3, (1.0,) * 3)), looks=few(EMPTY, (vec(), vec()), ((-1.0,) * 3, (1.0,) * 3)))
    return f.ops


def f32(v):
    return number(bits(float(v)))


def next_to(v, n=1):
    """The float `n` floats up from this one, or down."""
    return number(bits(float(v)) + n)


def squares_at(goal):
    """Two numbers whose squares add up, each sum rounded, to the float with these bits."""
    want, root = number(goal), math.sqrt(number(goal))
    for i in range(1, 4000):
        b = f32(root * i / 4001)
        a = f32(math.sqrt(want - b * b))
        for n in (-2, -1, 0, 1, 2):
            a2 = next_to(a, n)
            if f32(f32(a2 * a2) + f32(b * b)) == want:
                return a2, b
    raise ValueError('no such numbers')


def round_tower(row, *at):
    return ['pftower %x 0 0 0 0' % row, 'fstower ' + w(*(at or (6.0, 1.0, 7.0)))]


def numbers_of(row, fields):
    return puts(fields, 'fsnumbers %x' % row)


def give(call, *v):
    return 'fsgive %s ' % call + w(*map(bits, v))


FLAT = {0x20: 1}
UP45 = 0x20000000
HALF = {0x108: 0.5}


def start_ops():
    """0x0034F96C to 0x0034FEBC: what is laid on the height and the pitch, the way a flat Link is looked at, the first frame of him flat or
    not, the room's floor, and the other view's target."""
    f = Frames(1)
    # what is laid on them: the same as before or not, and how far on it is
    for step in (-2, -1, 0, 1, 29, 30, 31, 0x7FFFFFFF):
        for steps in (1.0, 30.0):
            f({0x110: step, 0x120: steps, 0x114: 3.0, 0x118: 2.0, 0x11C: 9.0, 0x124: 0x1000000, 0x128: 0x2000000}, {0x80: 2.0, 0x8C: 0x2000000}, n=2)
            f({0x110: step, 0x120: steps, 0x114: 3.0, 0x118: 2.0, 0x124: 0x1000000, 0x128: 0x3000000}, {0x80: 2.0, 0x8C: 0x2000000})
    for steps in (0.0, MINUS_ZERO, -1.0, NAN, INF, number(1)):
        f({0x110: 0, 0x120: steps, 0x114: 3.0, 0x118: 2.0, 0x124: 0x1000000, 0x128: 0x2000000}, {0x80: 2.0, 0x8C: 0x2000000})
    for was, now in itertools.product((0.0, 1.0) + ODD, repeat=2):
        f({0x110: 4, 0x120: 30.0, 0x118: was, 0x128: 0}, {0x80: now})
    for was, now in ((0, 0), (0, 5), (0x7FFFFFFF, 0x80000000), (0x1000001, 0x1000000), (0x1000001, 0x1000001), (-7, -7)):
        f({0x110: 4, 0x120: 30.0, 0x124: was, 0x128: was}, {0x8C: now})
    for too, free, steady, was in itertools.product((0, 1), (0, 1), (0, 1), (0, 1, 0xFF)):
        f({0x110: 4, 0x120: 30.0, 0x132: was, 0x133: too}, {0x95: free}, row('now', steady=steady))
    f({}, {}, row('now'))
    # a view held from a place, and the target as it was
    for m2a1, m29e, m2a0, flat in itertools.product((0, 1), (0xFFFF, 0, 1), (0, 1), (0, 1)):
        f({0x2A1: m2a1, 0x29E: m29e, 0x2A0: m2a0, 0x20: flat, 0x2B4: 0x1000000})
    for m22c, m22d in itertools.product((0, 1), repeat=2):
        f({0x22C: m22c, 0x22D: m22d, 0xC: 5, **three(0x230, 5.0 + m22d, 2.0, -9.0)}, {0x98: 1})
    for back, more in itertools.product((0, 1), (0.0, 3.0)):   # a change of distance is over
        f({0x98: 1, 0x9C: 14.0, 0xA0: 13.0, 0xA4: 25.0, 0xA8: 24.0, 0xAC: 5, 0xB0: 3}, {0x98: back, 0x80: more})
    # which way: what 0x00589170 says, first and second
    for how, count, before in itertools.product((0, 1, 2, 3, 0xFF, 0xFE), (0xFFFF, 0, 9, 10, 0x8000), (0, 1, 2, 3)):
        f({**FLAT, 0x22A: how, 0x228: count, 0x29C: before, 0x29D: 1, 0x22B: 0xFE}, (), told(out=(0.6, -0.8)), link(way=0x90000000), give('wall', (count + before & 3) << 8, (before + 1 & 3) << 8))
    for m22b in (0, 0xFE, 0xFF):
        f({**FLAT, 0x22A: 2, 0x22B: m22b, 0x29C: 3})
    for first, second in itertools.product(range(4), repeat=2):
        f({**FLAT, 0x22A: 1}, (), give('wall', first << 8, second << 8))
    # over the middle of a tower, with Link at each height
    for r, heights in ((0, (-100.0, next_to(-100.0, -1), next_to(-100.0), 0.0) + ODD), (1, (number(0xBEFF7CEE), number(0xBEFF7CED), number(0xBEFF7CEF), -3.0, 0.0, 1.0, 2.0, number(0x4000418A), 2.1) + ODD)):
        for h in heights:
            f({0x248: 1}, (), *round_tower(r), link((0.5, h, 1.0)), tower=True)
    # just come to a wall, or out of one
    for first, flat, m148, m164 in itertools.product((0, 1, 0x80), (0, 1), (0, 1), (0, 1)):
        f({0x21: first, 0x20: flat, 0x148: m148, 0x164: m164}, (), give('turned', 0x100))
        f({0x21: first, 0x20: flat, 0x148: m148, 0x164: m164, 0x108: 0.3}, (), give('turned', 0))
    # the floor
    for floor, m22 in itertools.product((0.0, 0.004, 0.01, next_to(0.01), 0.1, 0.12, 5.0, -0.004, -0.1, -0.12, -5.0, 3e38) + ODD, (0, 1)):
        f({0x104: 0.0, 0x22: m22}, (), told(floor=floor))
    f({0x104: -3e38}, (), told(floor=3e38))
    f({0x104: 3e38, 0x22: 1}, (), told(floor=-3e38))
    for v in ODD:
        f({0x104: v}, (), told(floor=1.0))
    # the other view's target
    for share in (0.0, 0.5, 1.0, -0.5) + ODD:
        f({0x1C: share})
        f({0x1C: share, **FLAT, 0x164: 1})
    return f.ops


# Boxes with nothing in them by one way each, by none, and by no number
BOXES = ([EMPTY] + [((0.0,) * 3, tuple(-1.0 if i == j else 1.0 for j in range(3))) for i in range(3)] + [((1.0,) * 3, (1.0,) * 3), ((0.0,) * 3, (1.0,) * 3)] +
         [(tuple(NAN if i == j else 0.0 for j in range(3)), (1.0,) * 3) for i in range(3)])


def pitch_ops():
    """0x0034FEBC to 0x00350340: how far down it looks, and how the lead steps."""
    f = Frames(2)
    base = {**FLAT, 0x2C: 0x20000000, 0x30: UP45, 0x174: UP45}
    for m228, how, m22b in itertools.product((0xFFFF, 0, 29, 30), (0, 1, 2, 3), (0, 3, 4, 5)):   # +0x22B is one more by then
        f({**base, 0x228: m228, 0x22A: how, 0x22B: m22b, 0x174: 0x10000000})
    for m137, m139, m164, m29e in itertools.product((0, 1), (0, 1), (0, 1), (0xFFFF, 0, 1, 0x8000)):
        f({**base, 0x137: m137, 0x139: m139, 0x164: m164, 0x29E: m29e, 0x13C: 0x12345678}, (), row('flat', pitch=33.0))
    for v in ((0.0, 0.0, 0.0), (1.0, 5.0, 0.0), (0.0, -5.0, 1.0), (NAN, 1.0, 1.0), (INF, 1.0, 1.0)):
        f({**base, 0x137: 1, **three(0x158, *v)})
    # upright, with more laid on it: to 85 degrees at most
    for pitch, more in itertools.product((0.0, 45.0, 84.9, -60.0, 85.0, -85.0, 86.0), (0, 1, -1, 0x1C71C71C, -0x1C71C71C, 0x7FFFFFFF, -0x80000000, 0x40000000, 0x100000)):
        for step in (0, 13, 30):
            f({0x110: step, 0x120: 30.0, 0x128: more}, {0x8C: more}, row('now', pitch=pitch))
    for m248, m22b, how in itertools.product((0, 1), (4, 5), (0, 2)):
        f({0x248: m248, 0x22B: m22b, 0x22A: how}, (), tower=True)
    for m228 in (0xFFFF, 0, 5, 0x8000):   # how fast
        for to in (0, 0x20000001, 0x40000000, 0x90000000, 0xA0000001):
            f({**FLAT, 0x228: m228, 0x139: 1, 0x13C: to})
            f({**FLAT, 0x228: m228, 0x139: 1, 0x13C: to, 0x22A: 2, 0x22B: 9})
    # eased: nothing new, on the way, there; and something new with what is left of the way before it
    for m188, m194 in itertools.product((0.0, MINUS_ZERO, -1.0, 5.0, 6.0, number(1), NAN, NEGATIVE_NAN, INF, -INF), (0.0, 4.0, next_to(4.0), next_to(4.0, -1), 5.0, NAN, INF, -9.0)):
        f({**base, 0x188: m188, 0x194: m194, 0x184: 2.0, 0x180: 77, 0x18C: 5, 0x190: 6})
        f({**base, 0x188: m188, 0x194: m194, 0x184: 2.0, 0x180: 77, 0x18C: 5, 0x190: 6, 0x174: 0x10000000})
    for gap in (1, -1, 0x1C71C71, 0x1C71C72, 0x1C71C71 * 5, 0x1C71C71 * 6 + 3, 0x1C71C71 * 30, 0x1C71C71 * 31, 0x7FFFFFFF, 0x80000000, 0x80000001):
        for m188, m194 in ((0.0, 0.0), (10.0, 8.0), (8.0, 10.0), (28.0, 0.0), (0.0, 20.0)):
            f({**base, 0x188: m188, 0x194: m194, 0x174: UP45 + gap & 0xFFFFFFFF})
    # the lead: each kind, with nothing else to keep in sight or with it
    for kind in range(9):
        f({}, (), told(kind))
        f({**FLAT, 0x164: 1}, (), told(kind + 1))   # one past the nine too, which only an upright one's way goes by
        f({0x22: 1, **three(0x290, 0.5, 0.25, -0.125)}, (), told(kind), lo=((0.0,) * 3, (1.0,) * 3))
    for lo in BOXES:
        f({}, (), told(8), lo=lo)
    return f.ops


def ratio_ops():
    """0x00350340 to 0x00350620: the height, and how much the target's way counts after another view."""
    f = Frames(3)
    for height, up, m2c in itertools.product((0.8, 1.5, 0.0, NAN, INF), (1.0, next_to(1.0, -1), next_to(1.0), 0.0, NAN), (0, 1)):
        f({**HALF, 0x24: height}, (), told(m2c=m2c, up=up))
    for m108 in (0.0, 1.0, next_to(1.0, -1), next_to(1.0), 0.95, -1.0) + ODD:
        f({0x108: m108})
        f({0x108: m108, 0x22C: 1})
    for kind, m22c, m22d in itertools.product((0, 3, 4, 5, 6), (0, 1), (0, 1)):
        f({**HALF, 0x22C: m22c, 0x22D: m22d}, (), told(kind))
    # how far he came: at the two edges, one float each way, and further
    ways = [(0.0, 0.0), (0.001, 0.0), (0.05, 0.0), (0.03, 0.03), (0.7, 0.0), (9.0, 0.0), (NAN, 0.0), (NEGATIVE_NAN, 0.0), (INF, 0.0), (0.0, 0.02)]
    for goal in (0x39D1B717, 0x3AC49BA6):
        for i in (-1, 0, 1):
            ways.append(squares_at(goal + i))
    for (x, z), e, (m22c, m22d) in itertools.product(ways, (0, 4, 5, 0xFF), ((0, 0), (0, 1), (1, 0))):
        f({**HALF, 0x22E: e, 0x22C: m22c, 0x22D: m22d}, (), link((x, 0.0, z), (0.0, 0.0, 0.0)), give('sides', 0))
    # what he stands on: each kind, none, one that is gone, and a number that is another's
    for on, kind, gone in [(0x400007, k, 0) for k in range(10)] + [(0x400008, 0, 0), (0x800007, 0, 0), (0x400007, 0, 1), (0, 0, 0)]:
        f({**HALF, 0x22E: 9}, (), link((0.001, 0.0, 0.0), (0.0, 0.0, 0.0), on=on), 'fsactor none', 'fsactor 400007 %x %x' % (kind, gone), give('sides', 0))
    f({**HALF, 0x22E: 9}, (), 'fsactor none', link((0.001, 0.0, 0.0), (0.0, 0.0, 0.0), on=0x400007), give('sides', 0))
    # at the picture's edge: which edge, and whether he goes in from it, to the unit
    for sides in range(16):
        for yaw in (0, 0x20000000, 0x60000000, 0xA0000000, 0xE0000000):
            f({**HALF, 0x22E: 9}, (), link((0.0, 0.0, 0.01), (0.0, 0.0, 0.0)), give('sides', sides << 8), give('turn', yaw))
    for sides, at, off in itertools.product((1, 2, 4, 8), (0, 0x40000000, 0x80000000, 0xC0000000), (-1, 0, 1)):
        f({**HALF, 0x22E: 9}, (), link((0.0, 0.0, 0.01), (0.0, 0.0, 0.0)), give('sides', sides << 8), give('turn', at + off & 0xFFFFFFFF))
    for step in ((0.0, 0.01, 0.0), (NAN, 0.0, 0.0), (0.001, 0.0, 0.0), (number(1), 0.0, 0.0)):
        f({**HALF, 0x22E: 9}, (), link(step, (0.0, 0.0, 0.0)), give('sides', 0xF00))
    return f.ops


def target_ops():
    """0x00350620 to 0x00350E24: where the target goes and how far the eye is from there."""
    f = Frames(4)
    full = ((-1.0,) * 3, (1.0,) * 3)
    for flat, m137, m134, lo, looks in itertools.product((0, 1), (0, 1), (0, 1), (EMPTY, full), (EMPTY, full)):
        for led in (0, 0x100):
            f({0x20: flat, 0x137: m137, 0x134: m134}, (), give('leadto', led), give('look', 0), lo=lo, looks=looks)
    for box_ in BOXES:
        f({}, (), give('look', 0), lo=box_, looks=box_)
        f({}, (), give('look', 0), give('hold', *[1.0] * 9, 0x100), looks=box_)
    # round a tower: how high and how far from its middle Link is
    for r, h in [(0, -100.0), (0, next_to(-100.0, -1)), (0, 0.0), (1, number(0xBEFF7CEE)), (1, number(0xBEFF7CED)), (1, number(0xBEFF7CEF)), (1, 1.0), (1, 5.0)] + [(1, v) for v in ODD]:
        for d in (0.0, 0.9, 1.0, next_to(1.0, -1), next_to(1.0), 2.0, 3.0, 3.1, 9.0, NAN):
            x = f32(6.0 + d) if d not in (next_to(1.0, -1), next_to(1.0)) else d
            at = 0.0 if x == d else 6.0
            f({0x248: 0, 0x249: 1, 0x24A: 1, 0x250: 0, 0x254: 0.125, 0x258: 0x12345678}, (), *round_tower(r, at, 1.0, 7.0), link((x, h, 7.0)), told(at=(x, h, 7.5)), tower=True)
    # how far: a room whose view is told from its floor, what may say otherwise, and on the way from one to the other
    steady = row('now', steady=1)
    for flat, too, free, m88, m94, v10c in itertools.product((0, 1), (0, 1), (0, 1), (0, 1), (0, 1), (0xFFFFFFFF, 0)):
        f({0x20: flat, 0x133: too, 0x110: -2, 0x132: 1}, {0x95: free, 0x88: m88, 0x94: m94}, steady, 'pvput v10c %x' % v10c)
    for step, steps in ((-1, 30.0), (0, 30.0), (1, 30.0), (13, 30.0), (28, 30.0), (29, 30.0), (30, 30.0), (0, 0.0), (3, NAN), (0, -1.0)):
        for d in (12.0, NAN, -3.0):
            f({0x110: step, 0x120: steps, 0x132: 0, 0x133: 1, 0xA0: d}, {0x95: 1}, steady)
        f({0x110: step, 0x120: steps, 0x132: 0, 0x133: 1}, {0x95: 1}, steady, told(at=(1.0, 50.0, -2.0)))
    for v in (0.0, 30.0, -30.0) + ODD:
        f({0x104: v}, (), steady, told(floor=v))
    # a tower's own distance, 28: from nothing, or on the way there by 0.2
    for d in (0.0, MINUS_ZERO, 27.7, number(0x41DE6666), next_to(27.8), 27.9, 28.0, next_to(28.0), 28.1, 28.2, next_to(28.2), 29.0, 1.0) + ODD:
        f({0x24C: d}, (), tower=True)
        f({0x24C: d, **FLAT}, (), tower=True)
    for d in (27.0, 27.92, 27.95, 28.0, 28.05, 28.08, 28.09, 29.0, 3e38, -3e38) + ODD:
        f({0x24C: 0.0}, (), give('zoom', d, 20.0), tower=True)
    # rows of other numbers
    for inner, outer in itertools.product((1.0, 3.0, NAN), (3.0, 1.0, 0.5, NAN)):
        f({0x248: 0, 0x254: 0.125}, (), numbers_of(1, {0x1C: inner, 0x20: outer}), *round_tower(1), link((8.0, 1.0, 7.0)), tower=True)
    f({0x248: 0, 0x254: 0.125}, (), numbers_of(1, {0x1C: 2.0, 0x20: 2.0}), *round_tower(1), link((8.0, 1.0, 7.0)), tower=True)   # just as far as both
    for far, step, d in itertools.product((9.0, 0.0, NAN), (0.2, 0.0, -0.2, -5.0, NAN), (0.0, 8.0, 8.9, 9.0, 9.1, 10.0)):
        f({0x24C: d}, (), numbers_of(1, {0x1C: 1.0, 0x20: 3.0, 4: far, 0x10: step}), *round_tower(1), give('zoom', d), tower=True)
    f({}, (), numbers_of(1, {4: 28.0, 0x10: 0.2}))
    # held in the room, looked about, held again
    for m1c, tower, look, m22 in itertools.product((0, 4, 3, 7), (False, True), (0, 0x100), (0, 1)):
        f({0x22: m22, 0x108: 0.5}, (), told(m1c=m1c), give('look', look), tower=tower, looks=full)
        f({0x22: m22, 0x108: 0.5}, (), told(m1c=m1c), give('look', look), tower=tower)
    held = [(0.0, 0.0, 0.0), (0.05, 0.0, 0.0), (next_to(0.05), 0.0, 0.0), (next_to(0.05, -1), 0.0, 0.0), (0.0, 0.03, 0.04), (0.1, 0.0, 0.0), (NAN, 0.0, 0.0), (NEGATIVE_NAN, 0.0, 0.0), (0.0, 0.0, -0.2)]
    for moved, m22, m2cc in itertools.product(held, (0, 1), (0.0, 2.0)):   # nothing looked about: the pad's box leaves the target where it is
        f({0x22: m22, 0x2CC: m2cc, 0x108: 0.5, 0x10C: 0.25}, (), give('look', 0), give('hold', 1.0, 2.0, 3.0, 1.0, 2.0, 3.0, *moved, 0x100),
          give('draw', *(1.0, 2.0, 3.0, 9.0) * 2), give('keep', 0.0, 0.0, 0.0, 0), looks=full)
    for m108, to, m2cc in itertools.product((0.5, 1.0, next_to(1.0, -1), NAN, -1.0, 0.0), (1.0, 2.0, 1.5, 3.0, 9.0, NAN, next_to(3.0)), (2.0, 0.0, NAN, INF)):
        f({0x22: 1, 0x2CC: m2cc, 0x108: m108, 0x22C: 1}, (), told(kind=4), give('look', 0), give('hold', 1.0, 2.0, 3.0, to, 2.0, 3.0, 0.0, 0.0, 0.0, 0x100),
          give('draw', *(1.0, 2.0, 3.0, 9.0) * 2), give('keep', 0.0, 0.0, 0.0, 0), looks=full)
    return f.ops


def eye_ops():
    """0x00350E24 to 0x00351524: the pose's target on its way, and the eye."""
    f = Frames(5)
    full = ((-1.0,) * 3, (1.0,) * 3)
    for kind, m164, m108 in itertools.product(range(9), (0, 1), (0.0, 0.5, 1.0, NAN)):
        f({0x164: m164, 0x20: m164, 0x108: m108}, (), told(kind))
    # at least 0.2 while something is laid on the pitch
    for kind, too, step, more in itertools.product((0, 2, 6), (0, 1), (-1, 0, 3, 28, 29, 30), (0, 0x1000000)):
        f({0x133: too, 0x110: step, 0x120: 30.0, 0x124: 0, 0x128: more, 0x108: 0.5}, {0x8C: more}, told(kind))
    for steps in ODD + (0.0, 4.0, 5.0, next_to(4.0)):
        f({0x110: 3, 0x120: steps, 0x128: 0x1000000}, {0x8C: 0x1000000}, told(2))
    # the target stays; +0x14C; another view's
    for m22c, m22d, flat, m164, m29e, m2b8, m148 in itertools.product((0, 1), (0, 1), (0, 1), (0, 1), (0xFFFF, 0, 1), (0, 1), (0, 1)):
        if m29e == 0xFFFF and m2b8 or not flat and m164:
            continue
        f({0x22C: m22c, 0x22D: m22d, 0x20: flat, 0x164: m164, 0x29E: m29e, 0x2B8: m2b8, 0x148: m148})
    for share, m22c in itertools.product((0.0, 0.5, 1.0, -0.5) + ODD, (0, 1)):
        f({0x1C: share, 0x22C: m22c})
    for m1c, first in itertools.product((0, 1, 2, 3), (0, 1, 0x80)):
        f({**FLAT, 0x164: 1, 0x21: first}, (), told(m1c=m1c), give('turned', 0x100))
    # a flat Link by a wall; an upright one held in the room
    for how in range(3):
        f({**FLAT, 0x22A: how})
    for kind in range(9):
        f({}, (), told(kind), give('look', 0x100))
        f({}, (), told(kind), give('look', 0x100), give('hold', *([1.0] * 9 + [0x100]) * 2), give('push', 0.5, 0.25, 1.0, 0x100, 0))
    zeros = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (NAN, 0.0, 0.0), (0.0, NAN, 0.0), (0.0, 0.0, NAN), (MINUS_ZERO, MINUS_ZERO, MINUS_ZERO)]
    for moved in zeros:
        f({}, (), give('look', 0x100), give('hold', *[1.0] * 6, *moved, 0x100))
    for push, held in itertools.product(zeros, (0, 0x100)):
        f({}, (), give('look', 0x100), give('hold', *[1.0] * 6, 1.0, 1.0, 1.0, 0x100), give('push', *push, held, 0))
    # a tower's: its angle none, the target at the eye
    for m30, m2c in ((0, 0), (1, 0), (0x20000000, 0x20000000), (0xE0000000, 0xE0000000), (0x40000000, 0x40000000), (0x80000000, 0x80000000)):
        for r, h in ((0, 0.0), (0, -200.0), (1, -3.0), (1, 1.0), (1, 5.0), (1, NAN)):
            f({0x248: 0, 0x30: m30, 0x2C: m2c}, (), *round_tower(r), link((5.0, h, 1.0)), tower=True)
    for eye in ((1.0, 2.0, 3.0), (next_to(1.0), 2.0, 3.0), (NAN, 2.0, 3.0), (INF, 2.0, 3.0), (3.0, 2.0, 3.0)):
        f({0x248: 0}, (), told(2), *['pvput pose%d %x' % (3 + i, bits(v)) for i, v in enumerate((1.0, 2.0, 3.0))], give('eye', *eye), tower=True)
    f({0x248: 0}, (), told(2), numbers_of(1, {8: 1.0, 0xC: 1.0}), *round_tower(1), give('eye', 6.0, 1.25, 7.0), tower=True)
    # held from a place
    for i in range(24):
        way = math.radians(15 * i + 1)
        f({**FLAT, 0x29E: 0, 0x2B8: 1, 0x2B4: 0x3000000 * i}, (), link((-5.0 + 4 * math.sin(way), 1.0, 6.0 + 4 * math.cos(way))))
    for at, first in itertools.product(((-5.0, 1.0, 6.0), (-5.0, 1.0, 9.0), (-5.0, 1.0, 3.0), (-1.0, 1.0, 6.0), (-9.0, 1.0, 6.0), (NAN, 1.0, 6.0)), ((-5.0, 1.0, 9.0), (-5.0, 1.0, 6.0), (NAN, 0.0, 0.0))):
        f({**FLAT, 0x29E: 0, 0x2B8: 1, **three(0x2BC, *first)}, (), link(at))
    for m29e, m2b8, m164 in itertools.product((0xFFFF, 0, 1, 0x8000), (0, 1), (0, 1)):
        f({**FLAT, 0x29E: m29e, 0x2B8: m2b8, 0x164: m164, 0x2B0: 5, 0x2B4: 6})
    return f.ops


def over_ops():
    """0x00351528 to the end: a view of a Link in a wall that is over, and what is forgotten."""
    f = Frames(6)
    here = (1.0, 0.25, -2.0)
    wall = {**FLAT, 0x164: 1, 0x135: 1, 0x34: 0x1234, 0x184: 1.0, 0x188: 2.0, 0x194: 3.0, 0x190: 4, 0x18C: 5, 0x174: 6, 0x180: 7}
    for first, m2c, way in itertools.product((0, 1), (0, 1), (0.0, 1.0, MINUS_ZERO, NAN)):
        f({**wall, 0x21: first, **three(0x1A4, 9.0, 9.0, 9.0)}, (), link(here, up=way), told(m2c=m2c), give('turned', 0x100))
    for m137, m148, m1a4 in itertools.product((0, 1), (0, 1), (here, (9.0, 9.0, 9.0))):
        f({**wall, 0x137: m137, 0x148: m148, **three(0x1A4, *m1a4)}, (), link(here, up=0.0))
    for goal in (0x3716FEB4, 0x3716FEB5, 0x3716FEB6):
        a, b = squares_at(goal)
        f({**wall, **three(0x1A4, a, b, 0.0)}, (), link((0.0, 0.0, 0.0), up=0.0))
        f({**wall, **three(0x1A4, 0.0, -a, b)}, (), link((0.0, 0.0, 0.0), up=0.0))
    for v in ODD:
        f({**wall, **three(0x1A4, v, 0.0, 0.0)}, (), link((0.0, 0.0, 0.0), up=0.0))
    for ratio in (0.0, 0.5, 1.0, NAN):
        f({**wall, 0x108: ratio}, (), 'pvput pose6 ' + w(33.0))
    for event, tower in itertools.product(('0', 'other', 'way'), (False, True)):
        f({0x22A: 2}, (), 'fsevent ' + event, tower=tower)
        f({0x22A: 1, 0x22: 1, 0x22D: 1, **FLAT}, (), 'fsevent ' + event, tower=tower)
    f((), (), 'fsevent 0')
    for m22c, m22d in itertools.product((0, 1), repeat=2):
        f({0x22C: m22c, 0x22D: m22d})
    return f.ops


# 0x0034F96C in two, the second without the literals of the first; and what each calls
FIRST = [(0x0034F96C, 0x00350620 - 0x0034F96C), (0x00542330, 32), (0x00553E4C, 120), (0x005548EC, 144), (0x005569A4, 24), (0x00556A90, 12)]
SECOND = [(0x00350620, 0x0035073C - 0x00350620), (0x00350778, 0x003516F4 - 0x00350778), (0x0012159C, 36)]
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread has the place made meanwhile; one thread runs here'
FLOOR = 'the step is 0.01 at least, or no number, which the compare takes as well: so it never leads the other way'
NEAR = 'only a length past the bound of 0x003503F8 goes the other way, and that one was sent elsewhere there'
TABLE = 'the switch\'s own table of addresses, read and never run'
CLOSER = 'the step here is 0.08, a constant, so it never leads the other way'
FLAT_STILL = 'whether he is flat was just asked, and neither what it calls from there on nor it writes +0x20'
FIRST_WAIVE = ([(0x0034FE34, 'failed'), (0x0034FE68, 'failed'), (0x0034FE6C, 'run')] +   # FLOOR
               [(0x00350434, 'failed')] +                                                # NEAR
               [(a, 'run') for a in range(0x00350270, 0x00350294, 4)])                   # TABLE
SECOND_WAIVE = ([(0x00351678, 'held')] +                                                 # GUARD
                [(0x00350ACC, 'held'), (0x00350AF8, 'failed')] +                         # CLOSER
                [(0x00350A6C, 'held'), (0x00350C9C, 'held'), (0x003512E4, 'failed'), (0x003514EC, 'held')])   # FLAT_STILL


@test('follow_step_first', startup_run.SOURCES + ME)
def follow_step_first(c):
    """Up to where the target goes, at the edges of all it goes by."""
    startup_run.run(c, 'follow_step_first', [(NORMAL, START + o, None) for o in (start_ops(), pitch_ops(), ratio_ops())], waive=FIRST_WAIVE, functions=FIRST, start=START)


@test('follow_step_second', startup_run.SOURCES + ME)
def follow_step_second(c):
    """From there to its end."""
    startup_run.run(c, 'follow_step_second', [(NORMAL, START + o, None) for o in (target_ops(), eye_ops(), over_ops())], waive=SECOND_WAIVE, functions=SECOND, start=START)


def stop_cases():
    """What the frame reads through null, each by its address, and where ours stops."""
    out = []

    def one(stop, *args, seed=None, **more):
        f = Frames(7)
        f(*args, **more)
        out.append((NORMAL, START + f.ops[:-1] + ['fsstep %x' % (f.seed() if seed is None else seed)], stop))

    out_of_wall = {**FLAT, 0x228: 12, 0x21: 1}   # a flat Link who is not once 0x0034D780 is through
    off = give('turned', 0)
    no_row = round_tower(5)
    one('fault@34f990', (), (), 'fsno camera')
    one('fault@34fa00', (), (), 'fsno numbers')
    for what, stop in (('link', '34fb8c'), ('way', '34fb94'), ('subject', '34fba8')):
        one('fault@' + stop, FLAT, (), 'fsno ' + what)
    one('fault@34fcb0', (), (), *no_row, tower=True)
    one('fault@34fcc0', (), (), 'fsno link', tower=True)
    one('fault@34fcc4', (), (), 'fsno place', tower=True)
    one('fault@34ffe8', {**out_of_wall, 0x248: 1}, (), *no_row, off, tower=True)
    one('fault@542334', (), (), 'fsno subject')
    one('fault@5569ac', HALF, (), 'fsno link')
    one('fault@115c70', HALF, (), 'fsno player')
    near = link((0.0, 0.0, 0.001), (0.0, 0.0, 0.0))
    one('fault@556a94', {**HALF, 0x22E: 9}, (), near, 'fsno part')
    one('fault@115cac', {**HALF, 0x22E: 9}, (), near, 'fsno place')
    one('fault@3506f4', out_of_wall, (), 'fsno link', off, tower=True)
    one('fault@350700', out_of_wall, (), 'fsno place', off, tower=True)
    one('fault@350710', out_of_wall, (), *no_row, off, tower=True)
    one('fault@350a90', {**FLAT, 0x228: 12}, (), *no_row, tower=True)
    one('fault@12159c', (), {0x88: 1}, row('now', steady=1), 'fsno view')
    one('ours@350e48', (), (), told(9))
    held = {**FLAT, 0x228: 12, 0x29E: 0, 0x2B8: 1}
    one('fault@3513b8', held, (), 'fsno link')
    one('fault@115c70', held, (), 'fsno place')
    wall = {**FLAT, 0x228: 12, 0x164: 1}
    one('fault@351560', wall, (), 'fsno link')
    one('fault@351564', wall, (), 'fsno wall')
    one('fault@351588', wall, (), link(up=0.0), 'fsno place')
    one('fault@351600', wall, (), 'fsno place')
    one('fault@351654', (), (), 'fsno events')
    # with nothing answered: each that ours has not
    one('notported@34d780', {0x21: 1}, seed=0)
    one('notported@589170', FLAT, seed=0)
    one('notported@34efb0', {**FLAT, 0x228: 12, 0x174: 0x30000000}, seed=0)
    one('notported@34e038', {**wall, 0x139: 1}, seed=0)
    one('notported@36f874', (), lo=((-1.0,) * 3, (1.0,) * 3), seed=0)
    one('notported@66fa50', {**FLAT, 0x228: 12, 0x139: 1}, seed=0)
    # 0x00553E4C by itself
    ops = START + ['fspitch 0', 'fspitch 1']
    return out + [(NORMAL, ops, None), (NORMAL, ops + ['fsput 133=0', 'fsno camera', 'fspitch 1', 'fsput 133=1', 'fspitch 0'], 'fault@553e64')]


@test('follow_step_stops', startup_run.SOURCES + ME)
def follow_step_stops(c):
    startup_run.run(c, 'follow_step_stops', stop_cases(), functions=(), start=START)


# --- walks, with nothing answered ---

ZERO = '0 0 0'
PICTURE = 'pfscreen ' + w(0.2, 40.0, math.radians(25.0), 400 / 240)   # as the play camera's view has it


def stage_of(name):
    import byaml
    fs = startup_romfs.romfs()
    entry = fs.find('/World/Byaml/%s_stage.byaml' % name)
    return byaml.parse(bytes(fs.read(entry, 0, entry[2])))


def rooms(stage):
    """Each room's number, middle and size, in the order the game has them."""
    return [(e['UNQ'], e['SRT'][6:9], e['SRT'][:3]) for e in stage['System'] if e['ID'] == 27]


def real(name, room_, at, reach, tower=None):
    """A room of a stage of the player's, with what is held there: a walk about `at`, `reach` from it at most."""
    ops = ['tfile World/Byaml/%s_stage.byaml' % name, 'jheap 80000', 'tstage 2', 'tsystem ' + ZERO, 'tnew', 'trails ' + ZERO, 'cmgr', 'cplace 11 1 ' + name, 'careas', 'cnow %x 1' % room_]
    return ops, at, reach, tower


def walks():
    """A box, two rings, a field's ring, round a tower, and a path, which no room of the game's has: that one is made up."""
    dark = rooms(stage_of('AttractionDark1'))
    hera = rooms(stage_of('DungeonHera1'))
    kame = stage_of('DungeonKame1')
    tower = next(e['SRT'][6:9] for e in kame['Objs'] if e['ID'] == 0x186)
    within = next(i for i, (_, m, z) in enumerate(rooms(kame)) if all(abs(t - c) <= h / 2 for t, c, h in zip(tower, m, z)))
    out = [real('AttractionDark1', next(i for i, e in enumerate(dark) if e[0] == 2), (0.0, 0.0, 1.5), 13.0),
           real('DungeonHera1', 0, (0.0, 0.0, 2.0), 9.0), real('DungeonHera1', 4, (0.0, 14.0, 2.0), 19.0), real('FieldLight3', 0, (0.0, 0.0, 0.0), 45.0),
           real('DungeonKame1', within, tower, 7.0, tower)]
    assert hera[0][0] == 2 and hera[4][0] == 17
    path = held([room(0, 10, RIL=uses(0))], [rail(0, wide(2.0, -8.0, 0.0, 0.0), wide(2.0, 0.0, 0.0, 4.0), wide(2.0, 9.0, 0.0, 3.0))])
    return out + [(path + ['cnow 0 1'], (0.0, 0.0, 2.0), 11.0, None)]


def walk_ops(rng, setting, frames):
    """Link walks about from where he is: on and round, stops, jumps, looks about, and the camera's numbers and laid-on height change."""
    ops, (mx, my, mz), reach, tower = setting
    ops = ops + SCREEN + ROWS + [camera_link(**HERE), 'pvmake', 'pvplace', 'fsstart', 'pfflags 0', 'pfengine 0', 'pfpad 0', 'pflink ' + ZERO + ' 0 0 0 0 0', PICTURE, place(0)] + BASE
    if tower:
        ops += round_tower(rng.randrange(2), *tower) + ['pvput m264 1', 'fsevent other']
    x, y, z, way, speed, kind, height, floor = mx, my, mz, rng.uniform(0, 2 * math.pi), 0.1, 0, 0.0, my
    for i in range(frames):
        extra = []
        if i % 12 == 0:
            way, speed = rng.uniform(0, 2 * math.pi), rng.choice((0.0, 0.03, 0.08, 0.1, 0.13))
            kind = rng.choice((0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8))
            extra.append('pfpad %x' % rng.choice((0, 0, 0x10000, 0x90000, 0x60000)))
            extra.append(row('now', pitch=rng.choice((45.0, 60.0)), distance=rng.choice((12.0, 20.0)), steady=rng.choice((0, 0, 1))))
            extra.append(puts({0x80: rng.choice((0.0, 0.0, 3.0)), 0x8C: rng.choice((0, 0, 0x4000000))}, 'fscam'))
            floor = my + rng.choice((0.0, 0.0, 1.0))
        way += rng.uniform(-0.1, 0.1)
        dx, dz = speed * math.sin(way), speed * math.cos(way)
        if math.hypot(x + dx - mx, z + dz - mz) > reach:
            way += math.pi
            dx, dz = -dx, -dz
        up = 0.3 * math.sin(math.pi * (i % 12) / 12) if kind == 1 else 0.0
        now, was = (x + dx, floor + up, z + dz), (x, floor + height, z)
        (x, height, z), angle = (now[0], up, now[2]), int(way / (2 * math.pi) * 2 ** 32) & 0xFFFFFFFF
        extra += [link(now, was, 1.0, angle), told(kind, now, speed / 0.1, angle, 0, angle, floor)]
        ops += ['fsdo ' + ' ; '.join(extra), 'fsstep 0']
    return ops


def whole_ops(rng, frames):
    """The play camera's own frame (play_camera_read.py's 'pvstep') with that view as its first, from what Link is."""
    ops = STEPS + ['fsstart', 'pfflags 0', 'pfengine 0', 'pfpad 0', PICTURE, place(0)]
    x, z = 1.5, -2.0
    for i in range(frames):
        x, z = x + rng.uniform(-0.1, 0.1), z + rng.uniform(-0.1, 0.1)
        ops += [camera_link(**dict(HERE, px=x, pz=z, way=rng.getrandbits(32))), 'pvstep']
    return ops


@test('follow_step_walks', startup_run.SOURCES + ME + ['tools/byaml.py'])
def follow_step_walks(c):
    if startup_romfs.romfs() is None:
        return
    rng = random.Random(9485)
    startup_run.run(c, 'follow_step_walks', [(NORMAL, walk_ops(rng, one, 72), None) for one in walks()] + [(NORMAL, whole_ops(rng, 48), None)], functions=())


@test('follow_step_drawn', startup_run.SOURCES + ME)
def follow_step_drawn(c):
    """All of it drawn: what goes with what."""
    startup_run.run(c, 'follow_step_drawn', [(NORMAL, START + drawn_ops(485 + i, 130), None) for i in range(3)], functions=(), start=START)
