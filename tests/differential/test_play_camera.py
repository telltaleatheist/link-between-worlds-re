"""The play camera (src/game/common/play_camera.cpp, follow_view.cpp; docs/stages.md, "The play camera"): made (0x004ED408),
set back (0x004ED394) and put for a stage (0x004ED2F4), and the view that follows Link as far as standing where it starts
(0x0034F5B8), each against the original in Unicorn after main: every byte of the camera, its view, the view's shakes and
states, and what the top screen's camera set is given. tests/objects/play_camera_read.py has the operations. A stage's own
numbers come from an object whose maker is not ported, so the numbers here are made up. Then its frame (0x004ED740), with what
moves it, shakes it and fades it between views, and what the picture and the sound are given."""
import itertools
import math
import os
import random
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_camera_area import INF, NOTCHED, SQUARE, fence, held, limit, limits, uses  # noqa: E402
from test_stage_file import NORMAL, NO_ROOM, room  # noqa: E402

ME = ['tests/differential/test_play_camera.py', 'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py',
      'tests/objects/byaml_file.py']
QUIET_NAN, NEGATIVE_NAN, SMALL = 0x7FC00000, 0xFFC00001, 0x00000001


def w(*values):
    return ' '.join('%x' % (v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]) for v in values)


def row(which, pitch=45.0, m14=2.5, distance=12.0, m1c=0.75, fov=20.0, steady=0, m26=0):
    return 'pvrow %s ' % which + w(pitch, 1.0, 2.0, 3.0, 4.0, m14, distance, m1c, fov, steady | (m26 & 0xFF) << 16)


def link(**fields):
    return 'pvlink ' + ' '.join('%s=%s' % (k, w(v)) for k, v in fields.items())


def place(kind):
    return 'cplace %x 1 -' % (kind & 0xFF)


HERE = dict(px=1.5, py=0.25, pz=-2.0, v0=0.5, v1=0.25, v2=-1.0, way=0x12345678, p2c=0x23456789, t5c=7, t328=0xABCD, z2c=3)
WORLD = (held([room(0, 10), room(1, 11)], files=[limits([limit(10, -4.0, -1.0, -3.0, 4.0, 1.0, 3.0), limit(11)])]) +
         ['tmid 0 0 0 0', 'tmid 1 0 0 0', 'cnow 0 1'])
SCREEN = ['pvscreen ' + w(0.0, 0.0, 400.0, 240.0), 'pvrender ffffffff']
ROWS = [row('now'), row('own', pitch=10.0), row('flat', pitch=20.0), row('field', pitch=30.0)]
READY = WORLD + SCREEN + ROWS + [link(**HERE)]
MADE = READY + ['pvmake']
STANDS = MADE + ['pvplace']
FLAT = dict(HERE, flat=0.5, fx=0.6, fz=-0.8, own=0.5)

FUNCTIONS = [(0x001214F4, 168), (0x00121C24, 428), (0x00121DF8, 124), (0x001222A0, 236), (0x0012FD38, 124), (0x0013080C, 176),
             (0x00152078, 56), (0x001E81A8, 192), (0x001E89AC, 196), (0x001E8DA8, 160), (0x00261574, 64), (0x002E1588, 68),
             (0x0034CC9C, 372), (0x0034F5B8, 424), (0x00351964, 648), (0x00351BEC, 4), (0x00351CF8, 68), (0x003704C8, 148),
             (0x004ED2F4, 160), (0x004ED394, 116), (0x004ED408, 100), (0x004ED47C, 52), (0x004ED868, 48), (0x004ED898, 304)]
# what those call that is ported with them
FUNCTIONS += [(0x0012217C, 32), (0x001520B0, 20), (0x0029F9D0, 76), (0x002E12A0, 32), (0x0034DF14, 292), (0x0034E344, 160), (0x003517A4, 448),
              (0x00351C7C, 52), (0x0036FA1C, 60), (0x00394E3C, 28), (0x00394FA0, 40), (0x004904CC, 276), (0x004D7FBC, 152),
              (0x004D838C, 260), (0x0052E94C, 308), (0x00542330, 32), (0x00546244, 16), (0x005548EC, 144), (0x00556A80, 16),
              (0x005581D4, 276), (0x005582E8, 136), (0x00581D60, 76), (0x00581DAC, 76), (0x00581F68, 76)]

# Dead by the functions' own code, each for the reason given:
EIGHT = 'the loop runs from 0 to 7, so the count is always below the eight it is compared with'
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread has the place made meanwhile; one thread runs here'
ROOM_IS = 'the room\'s address is the stage\'s, just seen not to be null, with a room\'s number of 0 or more times its size and 0x183C added'
STOPPED = 'after the eye of a flat Link (0x00670D14, 0x0066FA50), which is not ported: both sides stop there'
WAIVE = ([(a, 'failed') for a in (0x004ED3A4, 0x004ED3C4, 0x004ED984, 0x004ED9A4)] +                            # EIGHT
         [(0x00558330, 'held')] +                                                                             # GUARD
         [(a, 'failed') for a in (0x00581D94, 0x00581D98, 0x00581DDC, 0x00581DE0, 0x00581DE4, 0x00581F98, 0x00581F9C)] +   # ROOM_IS
         [(a, 'run') for a in (0x0034DF44, 0x0034DF50, 0x0034DF54, 0x0034DF58)] +
         [(a, 'held') for a in (0x0034DF84, 0x0034DF88, 0x0034DF8C)])                                           # STOPPED


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    # a stage of each kind of camera and of each kind of place, with Link at a door; then the same camera put again
    ops = MADE + ['pvkind']
    for kind in (8, 0, 1, 0x20, 0x21, 7, 0x25, 0x40, -1):
        ops += [place(kind), 'pvkind']
        for m26, steady in itertools.product((0, 1, -1), (0, 1)):
            ops += [row('now', steady=steady, m26=m26), 'pvplace']
    case(ops)
    # what is laid on the stage's numbers, taken off by both; the counts that go with the views
    ops = STANDS
    for more, m84 in itertools.product((3.0, QUIET_NAN), (0.0, -0.0, 1.5, QUIET_NAN, SMALL)):
        for call in ('pvback', 'pvplace'):
            ops = ops + ['pvput more ' + w(more), 'pvput m84 ' + w(m84), 'pvput e1 1', 'pvput e2 1', 'pvput a3 5', 'pvput c7 6',
                         'pvput v10c 4', 'pvput v110 4', 'pvput look 5', 'pvput poses 3', 'pvput vectors 2', call]
    case(ops)
    # numbers and places at the edges
    edges = (0.0, -0.0, 1e-39, 1e-20, 89.999, -45.0, 720.5, 3e9, 3e38, -3e38, INF, -INF, QUIET_NAN, NEGATIVE_NAN)
    for steady in (0, 1):
        ops = MADE
        for v in edges:
            ops = ops + [row('now', steady=steady, **{k: v}) for k in ('pitch',)] + ['pvplace']
            for k in ('distance', 'fov', 'm14', 'm1c'):
                ops += [row('now', steady=steady, **{k: v}), 'pvplace']
            ops += [row('now', steady=steady)]
            for k in ('px', 'py', 'pz'):
                ops += [link(**dict(HERE, **{k: v})), 'pvplace']
            ops += [link(**HERE)]
        case(ops)
    # out of the room's box, in no room, where no camera is held, with no stage
    ops = MADE + [row('now', steady=1)]
    for x, z in ((9.0, 0.0), (-9.0, 9.0), (3.0, -30.0)):
        ops += [link(**dict(HERE, px=x, pz=z)), 'cnow 0 1', 'pvplace', 'cnow 1 1', 'pvplace', 'cnow 0 0', 'pvplace', 'cnow ffff 1', 'pvplace']
    case(ops + ['cstage', 'pvplace'])
    # the screen's shape
    for corners in ((0.0, 0.0, 320.0, 240.0), (10.0, 20.0, 30.0, 20.0), (5.0, 5.0, 5.0, 5.0), (0.0, QUIET_NAN, 1.0, 2.0), (4.0, 3.0, 0.0, -9.0)):
        case(READY + ['pvscreen ' + w(*corners), 'pvmake', 'pvplace', 'pvrender 7', 'pvshow', 'pvrender 7', 'pvshow look', 'pvrender 7', 'pvshow proj'])

    # what Link tells
    ops = WORLD + SCREEN[:1]
    for kind in (0, 0x35, 0x37, 0x33, 0x2C, 0x67, 0x10067, 0x34, 0xFFFF):
        ops = ops + [o for p24 in (0.0, 1.0, -1.0, QUIET_NAN, SMALL) for o in (link(**dict(HERE, kind=kind & 0xFFFF, p24=p24)), 'pvtell')]
    for a, b, bits in itertools.product((0.0, -0.0, 1.0, QUIET_NAN, SMALL), (0.0, 2.0, QUIET_NAN), (0, 8, 0xF7, 0xFF)):
        ops += [link(**dict(HERE, a3dc=a, a3e4=b, t324=bits)), 'pvtell']
    case(ops + ['cnow ffff 1', 'pvtell', 'cnow 1 0', 'pvtell', 'cstage', 'pvtell'])

    # made once, let go of, by its own disposer only; no room for it, or for a part of it
    case(MADE + ['pvagain', 'pvmake', 'pvdrop old', 'pvagain', 'pvdrop', 'pvmake', 'pvplace'])
    for size in [NO_ROOM] + [NO_ROOM + n for n in (0x80, 0x200, 0x300, 0x320, 0x340, 0x380, 0x400, 0x1000, 0x1180, 0x1280, 0x1400)]:
        case(READY + ['jheap %x' % size, 'pvmake'])

    # flat on a wall: turned so and back, with what stops it once; where he faces; then the eye, which stops
    ops = STANDS + [link(**FLAT)]
    for flat, m29e, m2a0, m2a1 in itertools.product((0, 1), (0xFFFF, 0, 1), (0, 1), (0, 1)):
        ops += ['pvput flat %x' % flat, 'pvput m29e %x' % m29e, 'pvput m2a0 %x' % m2a0, 'pvput m2a1 %x' % m2a1, 'pvflat']
    case(ops)
    for m26, kind in itertools.product((0, 1), (0, 8)):
        ops = MADE + [place(kind), row('now', m26=m26), 'pvplace', link(**FLAT)]
        for x, z in itertools.product((0.0, 0.3, -0.3, 1.0, -1.0, QUIET_NAN), repeat=2):
            ops += [link(**dict(FLAT, fx=x, fz=z)), 'pvreset 1000']
        for m29e, m2a0, m2a1 in itertools.product((0xFFFF, 0), (0, 1), (0, 1)):
            ops += ['pvput m29e %x' % m29e, 'pvput m2a0 %x' % m2a0, 'pvput m2a1 %x' % m2a1, 'pvreset 0']
        case(ops)
    for kind, steady in ((0, 0), (8, 1)):
        case(MADE + ['pvwatch', place(kind), row('now', steady=steady), link(**FLAT), 'pvplace'], 'notported@670d14')
    for m137 in (0, 1):
        case(STANDS + ['pvwatch', 'pvput m137 %x' % m137, link(**FLAT), 'pvgo 7fffffff'], 'notported@670d14')
    case(STANDS + ['pvwatch', 'pvput flat 1', 'pveye 1 ' + w(5.0)], 'notported@670d14')
    case(STANDS + ['pvwatch', 'pvput flat 1', 'pveye 0 ' + w(5.0)], 'notported@66fa50')

    # started from another way, and what counts for how high a steady one stands
    ops = STANDS + [row('now', steady=1), 'pvplace']
    for too, free in itertools.product((0, 1), (0, 1)):
        ops += ['pvput too %x' % too, 'pvput free %x' % free] + ['pvgo %x ' % yaw + w(floor) for yaw in (0, 0x40000000, 0xDEADBEEF)
                                                               for floor in (0.0, -30.0, -10.75, 1e30, INF, QUIET_NAN)]
        ops += ['pvput more ' + w(2.0), 'pvgo 0', 'pvput more 0']
    for m264, m250 in itertools.product((0, 1), (0, 1)):
        ops += ['pvput m264 %x' % m264, 'pvput m250 %x' % m250, 'pvput free 0', 'pvput above 1', 'pveye 0 ' + w(5.0)]
    ops += ['pvput m264 0', 'pvput m250 0']
    for above, m104 in itertools.product((0, 1), (0.0, -12.0, -40.0, 100.0, QUIET_NAN)):
        ops += ['pvput above %x' % above, 'pvput m104 ' + w(m104), 'pveye 1 ' + w(5.0), 'pveye 0 ' + w(QUIET_NAN)]
    case(ops)
    ops = STANDS + ['pvput more ' + w(4.0), 'pvput from ' + w(1.5), 'pvput m2c8 ' + w(0.125)]
    for m29e, too in itertools.product((0xFFFF, 0, 1), (0, 1)):
        ops += ['pvput m29e %x' % m29e, 'pvput too %x' % too]
        for step, steps in itertools.product((0, 3, 10, 11, -1), (10.0, 0.0, -2.0, QUIET_NAN)):
            ops += ['pvput step %x' % (step & 0xFFFFFFFF), 'pvput steps ' + w(steps), 'pvmore 0', 'pvmore 1']
    case(ops)

    # how far ahead the target is
    ops = STANDS + ['pvput now0 ' + w(1.0), 'pvput now1 ' + w(2.0), 'pvput now2 ' + w(3.0), 'pvput in0 ' + w(0.5), 'pvput in1 ' + w(0.25),
                    'pvput in2 ' + w(0.75), 'pvput too0 ' + w(0.0625), 'pvput too1 ' + w(0.125), 'pvput too2 ' + w(-0.5)]
    for number in (0xFFFF, 0, 1, 10, 11, 0x8000):
        ops += ['pvput room %x' % number, 'cnow 0 1', 'pvlead 1 0', 'cnow 1 0', 'pvlead 1 0', 'cnow ffff 1', 'pvlead 1 0', 'pvlead 0 0']
    for a, c in itertools.product((0.0, 1.0, 5.0, -1.0, QUIET_NAN), repeat=2):
        for x in (1.0, -5.0, QUIET_NAN):
            ops += ['pvput lim0 ' + w(a), 'pvput lim2 ' + w(c), 'pvput now0 ' + w(x), 'pvput now2 ' + w(x), 'pvlead 1 4', 'pvlead 1 -']
    case(ops + ['pvput now0 ' + w(1.0), 'pvgo 0', 'pvput room 0', 'cstage', 'pvlead 1 0'])

    # the target held in the room, from nowhere and from where it was; a room whose ring is turned holds it slowly
    rails = [fence(0, 2.0, *SQUARE), fence(1, 2.0, *SQUARE[::-1]), fence(2, 1.0, *NOTCHED)]
    ops = held([room(i, 10 + i, RIL=uses(i)) for i in range(3)] + [room(3, 13)], rails) + SCREEN + ROWS + [link(**HERE), 'cnow 3 1', 'pvmake', 'pvplace']
    draw = random.Random(356)
    near = lambda: draw.choice((-3.0, -0.5, 0.0, 0.1, 5.0, 9.9, 10.0, 13.0)) + draw.random()
    for i, m22, m58 in itertools.product(range(4), (0, 1), (0, 1)):
        ops += ['cnow %x 1' % i, 'cback %x' % i, 'pvput m22 %x' % m22, 'pvput m58 %x' % m58]
        for _ in range(6):
            at, last = (near(), 1.0, near()), (near(), near(), near())
            ops += ['pvhold ' + w(*at, *at, 6.0), 'pvhold ' + w(*at, 1.0, 2.0, 3.0, 2.0, *last)]
        ops += ['pvhold ' + w(*at, *at, 6.0, *at), 'pvhold ' + w(1.0, 2.0, 3.0, 0.0, 0.0, 0.0, 4.0, 1.0, 2.0, 4.0),
                'pvhold ' + w(1.0, 2.0, 3.0, 0.0, 0.0, 0.0, 4.0, 1.0, 5.0, 3.0), 'pvhold ' + w(1.0, 2.0, QUIET_NAN, 0.0, 0.0, 0.0, 4.0, 1.0, 2.0, 3.0)]
    case(ops)

    # the arithmetic under it
    values = (0.0, -0.0, 1.0, -1.0, 0.5, 3.25, -7.5, 1e-39, 1e30, INF, -INF, QUIET_NAN)
    ops = ['pvangle ' + w(a, b) for a in values for b in values]
    ops += ['pvangle ' + w(draw.uniform(-9, 9), draw.uniform(-9, 9)) for _ in range(200)]
    for _ in range(200):
        ops.append('pvaround ' + w(*[draw.choice(values + (draw.uniform(-50, 50),) * 20) for _ in range(3)], draw.getrandbits(32), draw.getrandbits(32),
                                   draw.choice(values + (draw.uniform(-50, 50),) * 20)))
        a = [draw.choice(values + (draw.uniform(-2, 2),) * 40) for _ in range(6)]
        ops.append('pvnear ' + w(*a, *draw.choice(((0.08, 0.01, 0.2), (0.11, 0.005, 0.7), (2.0, 0.0, 100.0), (QUIET_NAN, 0.0, 1.0), (0.5, 3.0, 1.0)))))
        ops.append('pvnear ' + w(*a[:3], *a[:3], 0.08, 0.0, 0.2))
    case(ops)

    # several views, one left after another, and what each may do to the count
    ops = STANDS
    for count, start in itertools.product(range(6), range(5)):
        for more in ('0 0', '9 1', '1 9'):
            ops = ops + ['pvstack %x %x %s' % (count, start, more), 'pvstack %x %x %s none' % (count, start, more)]
        ops += ['pvstack %x %x 2 2 %s' % (count, start, taken) for taken in ('1', '2', '0 1', '3', '5 1', '0 0 7')]
    case(ops + ['pvstack ffffffff 0 0 0 none'])

    # what it reads through null
    for part, at in (('link', '52e94c'), ('player', '52e95c'), ('part5fc', '52e964'), ('part614', '52e970'), ('part604', '52e9a8'),
                     ('part18', '52e9e8'), ('part618', '546244')):
        case(MADE + ['pvlink no ' + part, 'pvwatch', 'pvplace'], 'fault@' + at)
    case(MADE + ['pvlink no part28', 'pvwatch', 'pvplace'], 'fault@34ccec')
    case(STANDS + ['pvlink no link', 'pvwatch', 'pvreset 0'], 'fault@34cce8')
    case(MADE + ['cplace nomap', 'pvplace'], 'fault@581f68')
    case(STANDS + ['cplace nomap', 'pvput room 0', 'pvlead 1 0'], 'fault@581d60')
    case(STANDS + ['cplace nomap', 'pvwatch', 'pvhold ' + w(*[1.0] * 7)], 'fault@581dac')
    case(MADE + ['cplace none', 'pvkind'], 'fault@4ed870')
    case(MADE + ['pvrow none', 'pvplace'], 'fault@3519b8')
    case(MADE + ['pvput view 0', 'pvplace'], 'fault@152080')
    case(MADE + ['pvput shakes 0', 'pvplace'], 'fault@351c8c')
    case(MADE + ['pvput states 0', 'pvplace'], 'fault@1e89b8')
    case(MADE + ['pvput start 5', 'pvplace', 'pvput start 3', 'pvplace'])   # the ring's start, which nothing moves
    case(MADE + ['pvput buffer 0', 'pvplace'], 'fault@34f5dc')
    for most in ('0', 'ffffffff'):
        case(MADE + ['pvfull ' + most, 'pvwatch', 'pvplace'], 'fault@34f5dc')
    for to, at in (('pvscreen none', '1222bc'), ('pvscreen bare', '1222c4'), ('pvrender none', '13081c'), ('pvrender bare', '130828')):
        case(READY + [to, 'pvmake'], 'fault@' + at)
    case(STANDS + ['pvrender bare', 'pvshow look'], 'fault@1151f0')
    return out


@test('play_camera', sources=startup_run.SOURCES + ME)
def play_camera(c):
    """0x004ED408, 0x004ED394 and 0x004ED2F4 with all under them, on made-up numbers for a stage: every byte of what they make
    and change, for each kind of camera and of place, at the edges of each number, and at each stop."""
    startup_run.run(c, 'play_camera', cases(), functions=FUNCTIONS, waive=WAIVE)


STEP_FUNCTIONS = [(0x00115194, 52), (0x00121634, 1512), (0x0012219C, 244), (0x0012F60C, 32), (0x0012F75C, 32), (0x0012FDD0, 604),
                  (0x0013031C, 24), (0x00149D90, 8), (0x00149D98, 720), (0x001E8C8C, 264), (0x00261564, 12), (0x002E19EC, 112),
                  (0x00351CB0, 72), (0x00394E74, 252), (0x00409250, 8), (0x00409258, 240), (0x00498514, 76), (0x004997A0, 92),
                  (0x004D84E8, 92), (0x004ED740, 280), (0x00520B48, 60), (0x00548610, 156), (0x00554DC0, 156), (0x00554E8C, 24)]
STEP_WAIVE = ([(a, 'held') for a in (0x001E8D3C, 0x00548634, 0x00548680, 0x00554DE4, 0x00554E30, 0x00149EB8, 0x00149FA8)] +   # GUARD
              # the length across is a square root: 0 or more, or no number, and "no number" goes with those not below 0
              [(a, 'run') for a in range(0x0012FEC0, 0x0012FED4, 4)] +
              [(0x0012FEBC, 'failed'), (0x0012FEF0, 'failed')] + [(a, 'run') for a in range(0x0012FEF4, 0x0012FF08, 4)] +
              # the two angles it leans between are 55 and 85 degrees, never the same
              [(0x0012FF48, 'held')])

SOUND = ['pvsound 1 1', 'pvfader 0 0 0']
STEPS = STANDS + SOUND
OVER = [('pvplaced 1 ' + w(1.0, 0.5, -2.0, 25.0) + ' 20000000 10000000 ' + w(9.0, 3.0, 0.5) + ' 7 ' + w(0.5, 1.0, 0.25))]


def step(**fields):
    return 'pvstep' + ''.join(' %s %s' % (k, w(v)) for k, v in fields.items())


def pose(*v):
    return 'pvpose ' + w(*v)


def fade(frames, mode=1):
    """A change from one view to another, as far as its fields go: what starts one is not ported."""
    return dict(v10c=frames, v110=frames, mode=mode, last0=-3.0, last1=8.0, last2=6.0, last3=-2.0, last4=0.0, last5=1.0, last6=40.0,
                lastlook0=1.0, lastlook1=0.25, lastlook2=3)


def step_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    draw = random.Random(357)

    def walk(n):
        """The poses of n frames of a view that goes about, now and then in a jump."""
        at, poses = [0.0, 9.0, 8.0, 0.0, 0.0, 0.0, 25.0], []
        for _ in range(n):
            far = 6.0 if draw.random() < 0.03 else 0.2
            at = [v + draw.uniform(-far, far) for v in at[:6]] + [at[6] + draw.uniform(-0.5, 0.5)]
            poses.append(pose(*at))
        return poses

    # a stage's start and on: the fade in, the ease to where the view is, then the view as it goes
    case(STEPS + ['pvfader 3 1 0', 'pvstand 0'] + walk(160) + ['pvstep'] * 5 + ['pvfader 0 0 2', 'pvstep', 'pvfader 0 0 0'] + ['pvstep'] * 154)
    # the same with shakes, one after another and both at once, each with its wait and its kind of wave
    ops = STEPS + ['pvstand 0'] + walk(200) + ['pvstep'] * 20
    for up, side in (((30, 0.5, 4.0, 0, 0), None), (None, (20, 0.25, -3.0, 1, 5)), ((40, 1.5, 8.0, 1, 0), (12, 0.75, 20.0, 0, 3)),
                     ((1, 1.0, 1.0, 0, 1), (0, 1.0, 1.0, 0, 0))):
        for which, shake in (('up', up), ('side', side)):
            if shake:
                ops += ['pvshake %s %x %s %x %x' % (which, shake[0], w(*shake[1:3]), *shake[3:])]
        ops += ['pvstep'] * 45
    case(ops)
    # a fade between two views: from where the camera stood to the view of one place, in 1 to 60 frames, with and without a shake
    for frames, shaken in ((60, 0), (30, 1), (1, 0), (0, 0)):
        ops = STEPS + OVER + (['pvshake up 28 ' + w(0.5, 5.0) + ' 0 0', 'pvshake side 14 ' + w(0.5, 9.0) + ' 0 4'] if shaken else [])
        case(ops + [step(**fade(frames))] + ['pvstep'] * (frames + 4))
    # and one that eases (the other kind) from wherever it stands, turned back to the first view half way
    case(STEPS + ['pvstand 0'] + walk(40) + OVER + ['pvstep v10c 28 v110 28 mode 0'] + ['pvstep'] * 20 + ['pvcurrent 0', 'pvstep v10c f v110 f'] + ['pvstep'] * 18)
    # the view that follows a view just left, which counts for less each frame
    ops = STEPS + ['pvstand 0', step(left=65, back0=1.0, back1=2.0, back2=3.0)] + ['pvstep'] * 68
    case(ops + OVER + [step(left=3, back0=4.0)] + ['pvstep'] * 5 + ['pvcurrent none', 'pvstep', 'pvstep left 3', 'pvcurrent 0', 'pvpose none', 'pvstep', 'pvstep'])
    # the view of one place, all round
    ops = list(STEPS)
    for _ in range(80):
        ops = ops + ['pvplaced %x ' % draw.randrange(1, 5) + w(*[draw.uniform(-20, 20) for _ in range(3)], draw.uniform(5, 90)) +
                     ' %x %x ' % (draw.getrandbits(32), draw.getrandbits(32)) + w(*[draw.uniform(0, 30) for _ in range(3)]) + ' 1 ' +
                     w(*[draw.uniform(-3, 3) for _ in range(3)]), 'pvstep']
    case(ops)

    # changes at the edges of their numbers
    ops = STEPS + OVER
    big = (0x7FFFFFFF, 0x7FFFFFFE, 1, 2, 15, 0, 0xFFFFFFFF, 0x80000000)
    for mode in (0, 1, 2, 0xFFFFFFFF):
        for frames, left in itertools.product(big, (0, 1, 14, 15, 16, 0x7FFFFFFF)):
            ops = ops + [step(**dict(fade(0, mode), v110=frames, v10c=left))]
    case(ops)
    # poses at the edges: the eye over the target or nearly, no numbers, none at all; what is kept of the last pose
    edges = (0.0, -0.0, 0.1, -0.15, 1e-30, 1e-22, 5.0, 1e30, INF, -INF, QUIET_NAN, NEGATIVE_NAN)
    for keep, frames in ((0, 0xFFFFFFFF), (0, 5), (1, 5), (2, 0xFFFFFFFF), (3, 5), (4, 0xFFFFFFFF)):
        ops = STEPS + ['pvstand 0', 'pvput keep %x' % keep]
        for x, z in itertools.product(edges, repeat=2):
            ops += [pose(1.0, 9.0, 2.0, 1.0, 0.0, 2.0, 25.0), 'pvstep v10c ffffffff', pose(x, 9.0, z, 0.0, 0.0, 0.0, 25.0), 'pvstep v10c %x v110 f mode %x' % (frames, x == z)]
        for v in edges:
            ops += [pose(3.0, v, 2.0, 1.0, 0.0, 2.0, v), 'pvstep v10c %x' % frames, pose(3.0, 1.0, 2.0, v, v, 2.0, 25.0), 'pvstep']
        case(ops)
    # shakes at theirs
    ops = STEPS + OVER
    for size, speed, cosine in itertools.product((0.0, -0.0, 1.0, INF, QUIET_NAN, 1e-39), (0.0, -2.5, 1e12, QUIET_NAN), (0, 1)):
        for which in ('up', 'side'):
            ops = ops + ['pvshake %s 2 %s %x 0' % (which, w(size, speed), cosine), 'pvstep']
    case(ops + ['pvstep running 4', 'pvstep running 0', 'pvshake up 2 ' + w(1.0, 2.0) + ' 0 0', 'pvstep frames 0', 'pvstep'])

    # how deep the picture is: at once, and by and by
    ops = STEPS + OVER
    for kind in (8, 0):
        ops += [place(kind)]
        for flat, m1e0 in itertools.product((0, 1, 2, 3, 4, 0xFFFFFFFF), (0, 1, 2, 5, 0x80000000, 0xFFFFFFFF)):
            ops += ['pvstep wanted0 %s vflat %x m1e0 %x m1dc %s' % (w(1.0), flat, m1e0, w(9.0)), 'pvstep', 'pvstep']
    for v in edges:
        ops += [row('flat', m14=v, m1c=v), row('field', m14=v, m1c=v), 'pvstep vflat 2', 'pvstep m1e0 3 m1dc ' + w(v), 'pvstep']
    case(ops)

    # what is laid on for a frame
    ops = STEPS + OVER
    for more, m84 in itertools.product((0.0, -0.0, 2.0, SMALL, QUIET_NAN), repeat=2):
        ops = ops + [step(more=more, m84=m84), 'pvstep']
    for m8c, m90 in itertools.product((0, 1, 0x80000000), repeat=2):
        for free, m96 in itertools.product((0, 1, 0x80), repeat=2):
            ops += ['pvstep m8c %x m90 %x free %x m96 %x' % (m8c, m90, free, m96), 'pvstep']
    case(ops)

    # how things that stand are leaned
    def looks_down(x, y, z, right=(1.0, 0.0, 0.0), up=(0.0, 0.5, -1.0)):
        return 'pvlean ' + w(*right, 0.0, *up, 0.0, x, y, z, 0.0)

    ops = list(STEPS)
    for x, y, z in itertools.product((0.0, -0.0, 1.0, -0.5, 1e-30, QUIET_NAN, INF), (0.0, -0.0, 1.0, -3.0, 0.25, QUIET_NAN, -INF), (0.0, 1.0, QUIET_NAN)):
        ops += [looks_down(x, y, z)]
    for degrees in range(500, 900, 7):
        a = degrees / 10 * 3.14159265 / 180
        ops += [looks_down(0.6 * math.cos(a), math.sin(a), 0.8 * math.cos(a), (0.8, 0.0, -0.6), (-0.6 * math.sin(a), math.cos(a), -0.8 * math.sin(a)))]
    ops += [looks_down(0.1, 1.0, 0.1, r, u) for r in ((0.0, 0.0, 0.0), (QUIET_NAN, 1.0, 0.0), (3.0, 2.0, 1.0)) for u in ((0.0, 1.0, 0.0), (0.0, 0.0, QUIET_NAN))]
    case(ops)

    # what the sounds are heard from
    for a0, first_time in itertools.product((0, 1), repeat=2):
        ops = STEPS + ['pvsound %x %x' % (a0, first_time)]
        for x, y, z in itertools.product((0.0, 1e-30, 3.0, -7.0, INF, QUIET_NAN), repeat=3):
            ops += ['pvhear ' + w(x, y, z, 0.0, 0.0, 0.0, 30.0)]
        for fov in (0.0, -0.0, 0.0, 20.0, 20.0, 90.0, 180.0, 360.0, -45.0, 800.0, 1e20, INF, QUIET_NAN, QUIET_NAN, SMALL):
            ops += ['pvhear ' + w(3.0, 8.0, 5.0, 1.0, 0.0, 2.0, fov), 'pvhear ' + w(3.0, 1.0, 5.0, 1.0, 1.0, 2.0, fov)]
        case(ops)
    case(['pvtan %x' % v for v in [0, 0x3FFFFFFF, 0x40000000, 0x40000001, 0x80000000, 0xC0000000, 0xFFFFFFFF] + [draw.getrandbits(32) for _ in range(300)]])

    # which kind of view is which
    for order in ((0, 1), (1, 0)):
        case(STEPS + OVER + ['pvis %x %s' % (i, kind) for i in order for kind in ('placed', 'follow', 'base')])

    # where it stops
    case(STEPS + ['pvwatch', 'pvstep'], 'fault@2e1440')   # the first of the following view's frame that nothing here makes
    ready = STEPS + OVER + ['pvwatch']
    case(ready + ['pvlink no link', 'pvstep'], 'fault@52e94c')
    for name, at in (('view', '1221a8'), ('states', '1e8c98'), ('shakes', '394e74')):
        case(ready + ['pvput %s 0' % name, 'pvstep'], 'fault@' + at)
    case(ready + ['pvput vrow 0', 'pvstep vflat 1'], 'fault@1221e0')
    case(ready + ['pvrow none', 'pvstep vflat 2'], 'fault@1221e0')
    case(ready + ['pvrow none', 'cplace none', 'pvstep vflat 2'], 'fault@4ed870')
    case(ready + ['pvrow none', 'pvput vrow 0', 'pvstep vflat 4', 'pvstep'])
    for to, at in (('pvfader none', '520b50'), ('pvfader hole 0', '520b54'), ('pvfader hole e', '520b54')):
        case(ready + [to, 'pvstep started 1'], 'fault@' + at)
    for to, at in (('pvrender none', '130324'), ('pvrender bare', '121bdc'), ('pvsound none', '149d90'), ('pvsound bare', '149df8'),
                   ('pvsound 1 1 no18', '2568a8'), ('pvsound 1 1 noears', '409278'), ('pvsound 0 1 noears', '409278')):
        case(ready + [to, 'pvstep'], 'fault@' + at)
    case(ready + ['pvsound 0 1 no18', 'pvstep'])
    return out


@test('play_camera_step', sources=startup_run.SOURCES + ME)
def play_camera_step(c):
    """0x004ED740 with all under it but the view that follows Link: the camera's frame, some hundreds in a row with and without
    shakes and changes of view, and at the edges of each number: every byte of the camera and of what the picture and the
    sound's listener are given, after each frame, and at each stop. A stand-in moves in the place of the view that follows Link."""
    startup_run.run(c, 'play_camera_step', step_cases(), functions=STEP_FUNCTIONS, waive=STEP_WAIVE, start=STEPS)


LOOK_FUNCTIONS = [(0x00120FBC, 816), (0x001212EC, 520), (0x001E804C, 348), (0x001E8268, 224), (0x001E8660, 844), (0x002E1904, 228),
                  (0x002E1A5C, 268), (0x0034F534, 132), (0x00530780, 196), (0x0053084C, 16), (0x0053A1D8, 12), (0x00554E74, 24), (0x00588F08, 12)]
FIRST_IN = 'a loop of a ring\'s own: the entry taken out was just found in it'
LOOK_WAIVE = ([(a, 'held') for a in (0x00121020, 0x001E82D4)] +                                       # GUARD
              # the slots are inside the states' object, never null
              [(0x001E82F0, 'held'), (0x001E8154, 'held')] +
              # FIRST_IN: with a view's place found the count is 1 or more and past that place
              [(0x001E8738, 'held'), (0x001E8740, 'held'), (0x001E8748, 'held'), (0x001E87C8, 'held'), (0x001E87D4, 'held')] +
              [(0x001E8858, 'held'), (0x001E88DC, 'held'), (0x001E88E4, 'failed'), (0x001E88E8, 'held')])

PLAIN = dict(fov=25.0, pitch=0x20000000, yaw=0x10000000, distance=9.0, depth=3.0, strength=0.5, m08=0, offset=(0.0, 0.0, 0.0), more=0)
ANYWHERE = (-1.0, 0.0, -1.0)


def seen(at=(1.0, 0.5, -2.0), **how):
    v = dict(PLAIN, **how)
    return w(*at, v['fov'], v['pitch'], v['yaw'], v['distance'], v['depth'], v['strength'], v['m08'], *v['offset'], v['more'])


def look(i, frames=0, mode=0, limits=ANYWHERE, **how):
    return 'pvlook %x %x %x %s %s' % (i, frames, mode, w(*limits), seen(**how))


def look_on(i, **how):
    return 'pvlookon %x %s' % (i, seen(**how))


def away(i, frames=0, mode=0):
    return 'pvaway %x %x %x' % (i, frames, mode)


def look_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    draw = random.Random(401)
    ready = STEPS + ['qmode n']
    edges = (0.0, -0.0, 1e-39, 0.999, 1.0, -5.0, 1e30, INF, -INF, QUIET_NAN, NEGATIVE_NAN)

    def anywhere():
        return dict(at=[draw.uniform(-20, 20) for _ in range(3)], fov=draw.uniform(5, 90), pitch=draw.getrandbits(32), yaw=draw.getrandbits(32),
                    distance=draw.uniform(-2, 30), depth=draw.uniform(-3, 9), strength=draw.uniform(0, 1), m08=draw.choice((0, 0, 1, 7, 0x80000000)),
                    offset=[draw.uniform(-3, 3) for _ in range(3)], more=draw.getrandbits(32))

    # one view laid over the one that follows Link, moved each frame, and let go of: at once and by and by, both ways
    for frames, mode, back in ((0, 0, 0), (20, 1, 20), (12, 0, 5), (6, 1, 0)):
        ops = ready + ['pvstand 0'] + [pose(3.0, 9.0 + 0.25 * i, 6.0, 0.5 * i, 0.0, 0.0, 25.0) for i in range(12)] + ['pvstep'] * 4
        ops += [look(0, frames, mode, yaw=0)] + ['pvstep'] * 3
        for i in range(14):
            ops += [look_on(0, at=(0.5 * i, 1.0, -0.25 * i), yaw=0x1000000 * i, distance=9.0 + i), 'pvstep']
        case(ops + [away(0, back, mode)] + ['pvstep'] * 26)
        case([op.replace('pvlook ', 'pvasked ') for op in ops])
    # as many as can be, one more, and let go of from the top, from the bottom, and in every order
    for order in itertools.permutations(range(4)):
        ops = ready + ['pvstand 0', 'pvstep'] + [look(i, i, i & 1, distance=9.0 + i, depth=1.0 + i, m08=i & 1) for i in range(5)]
        for i in order:
            ops += [away(i, 0, 0), 'pvstep']
        case(ops + [away(4), away(0)])
    # the view's own numbers: any, and at their edges; what an event lays on; how far the one before it is
    ops = list(ready)
    for k in range(60):
        ops += [draw.choice(('qmode n', 'qmode o', 'qmode 1', 'qmode 1', 'qmode 2')), 'pvput m8c %x' % draw.choice((0, 1, 0x30000000, 0xD0000000, draw.getrandbits(32))),
                'pvput more ' + w(draw.choice((0.0, 2.0, -40.0))), 'pvput e1 %x' % draw.randrange(2), 'pvput flat %x' % draw.randrange(2),
                'pvput m1bc ' + w(draw.uniform(-1, 9)), look(0, draw.randrange(4), draw.choice((0, 1, 2)), **anywhere()), look_on(0, **anywhere()),
                look(1, 0, 1, **anywhere()), look_on(1, **anywhere()), look_on(0, **anywhere()), away(1), away(0, k & 3, k & 1), 'pvput e2 0']
    case(ops)
    ops = ready + ['pvput flat 1']
    for v, m08 in itertools.product(edges, (0, 1)):
        ops += ['pvput m1bc ' + w(v), look(0, distance=2.0, m08=m08), away(0), 'pvput m1bc ' + w(1.0)]
        for what in ('distance', 'depth', 'strength', 'fov'):
            ops += [look(0, m08=m08, **{what: v}), look_on(0, m08=m08, **{what: v}), away(0)]
        ops += ['pvput used0 ' + w(v), look(0, m08=m08), away(0), 'pvput used0 ' + w(1.0), 'qmode 1', 'pvput more ' + w(v), look(0, m08=m08), away(0),
                'pvput more 0', 'qmode n']
    ops += ['qmode 1']
    for more, pitch in itertools.product((0, 1, 0xFFFFFFFF, 0x3FEDCBC0, 0x7FFFFFFF, 0x80000000), (0, 0x3FEDCBBF, 0x3FEDCBC0, 0xC0123440, 0xC012343F, 0x7FFFFFFF, 0x80000000)):
        ops += ['pvput m8c %x' % more, look(0, pitch=pitch), away(0)]
    case(ops)

    # the place moved as far as the room's camera area moves the camera, past the limits given
    ops = ready + ['cnow 0 1']
    for limits in ((0.0, 0.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 5.0, -1.0), (2.0, 0.0, 2.0), (QUIET_NAN, 0.0, -1.0), (-1.0, 0.0, QUIET_NAN), (-0.0, 0.0, -1.0), (INF, 0.0, INF)):
        for at in ((0.0, 0.0, 0.0), (30.0, 0.0, 0.0), (-30.0, 1.0, 4.0), (1.0, 0.0, 40.0), (5.0, 0.0, -9.0), (QUIET_NAN, 0.0, 1.0)):
            ops += [look(0, limits=limits, at=at, distance=draw.choice((1.0, 6.0, 12.0)), yaw=draw.getrandbits(32)), away(0)]
    ops += ['cnow 1 1', look(0, limits=(0.0, 0.0, 0.0), at=(30.0, 0.0, 0.0)), away(0), 'cnow ffff 1', look(0, limits=(0.0, 0.0, 0.0), at=(30.0, 0.0, 0.0)), away(0)]
    case(ops)
    case(ready + ['cplace nomap', look(0)])
    case(ready + ['cplace nomap', look(0, limits=(0.0, 0.0, 0.0))], 'fault@581e00')

    # numbers no view has, the one of the view that follows Link, and none
    ops = ready + [look(0), look(1), 'pvhandle 2 77', look_on(2), away(2), 'pvhandle 2 ffffffff', look_on(2), away(2)]
    case(ops + ['pvhandle 2 0', away(2), 'pvput id 9', 'pvput id 7fffffff', look(3), 'pvput id 7fffffff', look(4), away(3), away(1), away(0)])
    case(ready + ['pvhandle 2 1', look_on(2), look(0), 'pvhandle 2 1', look_on(2), 'pvhandle 2 1', away(2)])

    # what is remembered of the way it looked, as a view goes in a place of the kinds 7 and 0x25
    for kind in (7, 0x25, 0):
        ops = ready + [place(kind), 'pvplace', 'pvstand 0', pose(3.0, 9.0, 6.0, 1.0, 2.0, 3.0, 25.0), 'pvstep', look(0), look(1), 'pvput ef8 1', away(1), 'pvstep']
        case(ops + [away(0), 'pvput ef8 1', look(0), 'pvcurrent none', away(0)] + ['pvstep'] * 3)
    # the rings begun elsewhere, and with less or more in them than there are views
    for start in range(5):
        ops = ready + ['pvplaced 0 ' + w(1.0, 0.5, -2.0, 25.0) + ' 20000000 10000000 ' + w(9.0, 3.0, 0.5) + ' 0 ' + w(0.0, 0.0, 0.0), 'pvput start %x' % start, 'pvput posesat %x' % (start & 3), 'pvput vectorsat %x' % (start + 1 & 3)]
        ops += [look(i, depth=float(i)) for i in range(3)] + [away(i) for i in (1, 2, 0)]
        case(ops)
        ops = ready + ['pvput posesat %x' % (start & 3), 'pvput vectorsat %x' % (start + 1 & 3)]
        case(ops + [look(i, depth=float(i)) for i in range(4)] + [away(i) for i in range(4)])
    # the last there is, let go of; then none to move or to let go of
    case(ready + ['pvplaced 0 ' + w(1.0, 0.5, -2.0, 25.0) + ' 20000000 10000000 ' + w(9.0, 3.0, 0.5) + ' 0 ' + w(0.0, 0.0, 0.0), 'pvput e1 1', 'pvput count 0',
                  look(0), away(0), 'pvhandle 0 1', look_on(0), away(0)])
    for poses, looks in itertools.product(range(5), repeat=2):
        ops = ready + [look(i, depth=1.0 + i, distance=5.0 + i) for i in range(4)]
        ops += ['pvput poses %x' % poses, 'pvput vectors %x' % looks, 'pvaway %x 0 0 quiet' % draw.choice((0, 1, 2, 3))]
        ops += ['pvput wanted%x 0' % i for i in range(3)]
        case(ops + ['pvall'])
    for full in ('poses 4', 'poses 5', 'vectors 4', 'count 5'):
        case(ready + ['pvput ' + full, look(0)])

    # where the camera then stands: as the last pose kept, or as it was before a view of the other kind
    ops = ready + ['pvstand 0', pose(3.0, 9.0, 6.0, 0.0, 1.0, 0.0, 25.0), 'pvstep']
    for e1, e2, frames, mode in itertools.product((0, 1), (0, 1), (0, 4), (0, 1)):
        ops += [look(0, 0, mode), 'pvstep', 'pvput e1 %x' % e1, 'pvput e2 %x' % e2, away(0, frames, mode), 'pvstep']
    case(ops)
    # the view that follows Link taken up again, to look another way or not
    ops = list(ready)
    for m99, m22, m108 in itertools.product((0, 1, 0xFF), (0, 1), (0.25, QUIET_NAN)):
        ops += ['pvput m99 %x' % m99, 'pvput m9c 87654321', 'pvput m22 %x' % m22, 'pvput m108 ' + w(m108), 'pvput m250 0', 'pvput m58 0', 'pvresume', 'pvput m22 %x' % m22, 'pvresume alone']
    case(ops)

    # what it reads through null
    case(STEPS + ['qmode none', 'pvwatch', look(0)], 'fault@120ff4')
    case(ready + ['pvput states 0', look(0)], 'fault@53084c')
    case(ready + ['pvput states 0', 'pvput e1 1', look(0)], 'fault@1e8068')
    case(ready + ['pvcurrent none', look(0)], 'fault@530850')
    case(ready + ['pvput e1 1', 'pvcurrent none', look(0)])
    case(ready + ['pvput states 0', look_on(0)], 'fault@1e8284')
    case(ready + ['pvput states 0', away(0)], 'fault@530784')
    case(ready + [look(0), 'pvput shakes 0', away(0)], 'fault@351c8c')
    return out


@test('play_camera_look', sources=startup_run.SOURCES + ME)
def play_camera_look(c):
    """A view of one place laid over the others (0x00120FBC), moved (0x001E8268) and let go of (0x001212EC) with all under them:
    the camera whole after each, frame by frame with a stand-in for the view that follows Link, as many as there can be let go of
    in every order, at the edges of each number, held by the room's camera area, and at each stop; and the view that follows Link
    taken up again (0x0034F534)."""
    startup_run.run(c, 'play_camera_look', look_cases(), functions=LOOK_FUNCTIONS, waive=LOOK_WAIVE, start=STEPS)
