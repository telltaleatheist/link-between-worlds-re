"""The play camera (src/game/common/play_camera.cpp, follow_view.cpp; docs/stages.md, "The play camera"): made (0x004ED408),
set back (0x004ED394) and put for a stage (0x004ED2F4), and the view that follows Link as far as standing where it starts
(0x0034F5B8), each against the original in Unicorn after main: every byte of the camera, its view, the view's shakes and
states, and what the top screen's camera set is given. tests/objects/play_camera_read.py has the operations. A stage's own
numbers come from an object whose maker is not ported, so the numbers here are made up."""
import itertools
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
