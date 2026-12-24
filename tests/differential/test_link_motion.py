"""What plays Link's drawn model (src/game/player/link_motion.cpp, and the turning of his joints in player_model.cpp; docs/link.md, "How
Link moves"), against the original in Unicorn, on the model the player's files make: which motion is chosen, from every number and
for everything it goes by; whole motions, at several speeds, held, stopped, changed and faded into one another, with what they call
for of his effects and sounds; his arm, head and chest turned; his flashing; and then all of it over many frames."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_body import MADE as BODY, ME as BODY_ME, row  # noqa: E402
from test_link_models import NORMAL  # noqa: E402

ME = ['tests/differential/test_link_motion.py'] + BODY_ME
MADE = BODY + ['lb make', 'lo him wall 3f800000']
ONE, NAN = 0x3F800000, 0x7FC00000
MOTIONS = 0xB0
BOTH = ('upper', 'lower')


def b(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def lo(verb, *v):
    return ' '.join(['lo', verb] + [a if isinstance(a, str) else '%x' % (a & 0xFFFFFFFF) for a in v])


def ask(m, n, again=0, fade=0, frames=0):
    return lo('ask', m, n, again, fade, frames)


def step(m, wall=ONE, held=0):
    return lo('step', m, wall, held)


def words(*pairs):
    return tuple((at, 'run') for a, z in pairs for at in range(a, z, 4))


# --- which motion ---

CHOICE = [(0x0028D580, 384), (0x0053EDBC, 100), (0x0053F7CC, 324), (0x0054000C, 60), (0x0053F164, 104), (0x0052E8B4, 8), (0x0052E8BC, 100),
          (0x0052E920, 44), (0x0053FF0C, 36)]
PLAIN = 'lo him sword 1 shield 0 item24 0 wall 3f800000 held 0 b0 0 b1 0 b2 0 ready 0 hearts 28 most 28 water 0 deep 0 state 0 now 0 item 0 c3 0 c4 0 c5 0'


def choice_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # Every number, and those past both ends, with nothing in his hands, a shield, the lamp, and item 0x24
    numbers = list(range(MOTIONS + 4)) + [-1, -2, -3, 0x7FFF, 0x8000, 0x18000, -0x8000]
    for him in ('', 'lo him shield 1', 'lo him b1 c', 'lo him sword 0 item24 1', 'lo him shield 1 b0 c'):
        case([PLAIN] + [him] * bool(him) + ['lo put 52 60'] + [ask('upper', n, n & 1, n >> 1 & 1, n + 3) for n in numbers])
    # What each of those goes by
    asked = [ask('lower', 7, 1, 1, 4), 'lo is shield', 'lo is item24', 'lo is lamp']
    for him in ('shield 1 c3 1', 'shield 1 wall 3f7fffff', 'shield 1 wall 0', 'shield 1 item 1', 'shield ffffffff', 'item24 1', 'sword 0 item24 1 held 5',
                'sword 0 item24 9', 'sword 0 item24 1 state b', 'sword 0 item24 1 state 12', 'sword 0 item24 1 state 95', 'sword 0 item24 1 state 91', 'sword 0 item24 1 state 7b',
                'sword 0 item24 1 state ffff', 'b0 c', 'b1 c', 'b2 c', 'b0 b b1 d b2 ff', 'b2 c now 9c', 'b0 c b1 c now 9c', 'b0 c now 9b'):
        case([PLAIN, 'lo him ' + him] + asked)
    # The one that plays asked for again: one that goes round, and one that ends; with another asked for before, and without
    loops, ends = 0, 0x16
    for n in (loops, ends):
        for before in ([], ['lo put 50 7', 'lo put 41 1', 'lo put 42 1']):
            case([PLAIN, 'lo put 52 %x' % n] + before + [ask('upper', n, 1, 1, 9)])
    for n in (MOTIONS, -3):
        case([PLAIN, 'lo put 52 %x' % (n & 0xFFFF), ask('upper', n)], 'ours@28d6b0')
    # Whether the motion is over
    plays = [(0, ONE, b(5.0), 0), (b(5.0), ONE, b(5.0), 0), (b(5.0), ONE, b(5.0), 1), (b(6.0), ONE, b(5.0), 0), (0, b(-1.0), b(5.0), 0), (b(-0.5), b(-1.0), b(5.0), 0),
             (b(0.5), b(-1.0), b(5.0), 0), (b(5.0), b(-1.0), b(5.0), 0), (0x80000000, b(-1.0), b(5.0), 0), (b(5.0), 0, b(5.0), 0), (NAN, ONE, b(5.0), 0), (NAN, b(-1.0), b(5.0), 0),
             (b(5.0), ONE, NAN, 0), (0, NAN, b(5.0), 0), (b(5.0), NAN, b(5.0), 0), (b(5.0), 0x80000000, b(5.0), 0)]
    case(['%s' % op for p in plays for m in BOTH for op in (lo('play', m, *p), 'lo ended ' + m)])
    # The motion of standing about
    over, going = lo('play', 'lower', b(5.0), ONE, b(5.0), 0), lo('play', 'lower', b(4.0), ONE, b(5.0), 0)
    kinds = [lo('world', k, e) for k in (0, 7, 0x25, 8, 0x80) for e in (0, 1)]
    numbers = [lo('put', 0x72, n) + '|' + p for n in (0, 1, 2, 3, 4, 5, 0x4F, 0x50) for p in (over, going)]
    for him in ('', 'hearts 4', 'ready 1', 'ready 1 c4 1', 'ready 1 c4 1 hearts 4', 'c4 1'):
        ops = [PLAIN] + ['lo him ' + him] * bool(him)
        for k in kinds:
            for n in numbers:
                ops += [k] + n.split('|') + ['lo standing']
        case(ops)
    case([PLAIN, 'lo world 0 0'] + [op for him in ('c5 1', 'c5 0 water 80 deep c', 'deep b', 'deep c water 7f', 'held 4 water 0', 'now 7b', 'now 7d', 'now 7e', 'now ffff', 'held 0')
                                     for op in ('lo him ' + him, 'lo standing')])
    case([PLAIN, 'lo him held 4'] + ['lo is %s %x' % (w, s & 0xFFFFFFFF) for w in ('carries', 'gets') for s in (0, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0xB1, 0xB2, -1)] +
         ['lo him state 7b now 7c', 'lo is gets b2', 'lo is carries b2'])
    # What is not there
    case([PLAIN, 'lo gone owner', ask('upper', 1)], 'fault@54000c')
    case([PLAIN, 'lo gone player', ask('upper', 1)], 'fault@54001c')
    case([PLAIN, 'lo him c3 1', 'lo gone player', ask('upper', 1)], 'fault@53f16c')
    case([PLAIN, 'lo gone player', 'lo is lamp'], 'fault@52e8d4')
    case([PLAIN, 'lo him b0 c', 'lo gone machine', 'lo is lamp'], 'fault@52e8f8')
    case([PLAIN, 'lo him held 1', 'lo gone machine', 'lo is carries 0', 'lo is carries b2'], 'fault@53ff10')
    case([PLAIN, 'lo world 0 0', 'lo gone player', 'lo standing'], 'fault@53f7e8')
    case([PLAIN, 'lo world 0 0', 'lo gone stands', 'lo standing'], 'fault@53f7ec')
    case([PLAIN, 'lo him hearts 1', 'lo world 0 -', 'lo standing'], 'fault@53f838')
    case([PLAIN, 'lo world - 0', 'lo standing'], 'fault@53f850')
    for op in ('carries b3', 'gets b3', 'gets fffffffe'):
        case([PLAIN, 'lo him held 1', 'lo is ' + op], 'ours@53ff18')
    case([PLAIN, 'lo him sword 0 item24 1 state b2', 'lo is item24'], 'ours@53f1a0')
    return out


@test('link_motion_choice', sources=startup_run.SOURCES + ME)
def link_motion_choice(c):
    # The numbers between the code
    dead = words((0x0028D6FC, 0x0028D700), (0x0053EE1C, 0x0053EE20), (0x0053F1C8, 0x0053F1CC), (0x0053F908, 0x0053F910), (0x0053FF2C, 0x0053FF30))
    # A button's place is never null: the Player's plus an offset (0x0052E8EC)
    startup_run.run(c, 'link_motion_choice', choice_cases(), functions=CHOICE, dead=dead + ((0x0052E8F0, 'held'),), start=MADE)


# --- a motion played ---

PLAY = [(0x0028D820, 1348), (0x0028D7B4, 32), (0x00352210, 108), (0x004A1CC8, 20), (0x004A66FC, 20)]


def play_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # Each of his motions started, one after another, with its effects and sounds, its first frames
    for first in range(0, 0x97, 0x10):
        case(['lo effects 1 1 1 1'] + [op for n in range(first, min(first + 0x10, 0x97)) for m in BOTH for op in (ask(m, n), step(m), step(m))])
    # One that is a stage's own, and not read
    case([ask('upper', 7), step('upper'), ask('upper', 0x97), step('upper'), step('upper'), ask('upper', 7), step('upper')])
    # Whole motions: one that ends and one that goes round, at the table's speed and others, forward and back
    for n, rates in ((0x16, (None, 0.5, 2.0, 3.7)), (0x07, (None, 0.3, 2.5)), (0x1E, (-1.0,))):
        for r in rates:
            case([ask('upper', n), ask('lower', n), step('upper'), step('lower')] +
                 [lo('rate', m, b(r)) for m in BOTH if r is not None] + [step(m) for _ in range(40) for m in BOTH])
    # Changed midway, with a fade and without; the same again, with what makes it start anew and without; held; ended in the middle of a fade
    mid = [step(m) for _ in range(6) for m in BOTH]
    case(['lo effects 1 1 0 0', ask('upper', 7), ask('lower', 7)] + mid + [ask('upper', 0x16, 0, 1, 8), ask('lower', 0x16, 0, 1, 3)] + mid + mid +
         [ask('upper', 0, 0, 0, 9), ask('lower', 0, 0, 1, 20)] + mid + ['lo endfade lower', 'lo endfade upper'] + mid)
    case(['lo effects 0 1 1 1', ask('upper', 0x16)] + [step('upper')] * 5 + [ask('upper', 0x16)] + [step('upper')] * 3 + [ask('upper', 0x16, 1, 1, 4)] + [step('upper')] * 5 +
         [ask('upper', 0x4F, 0, 1, -5)] + [step('upper')] * 3 + [ask('upper', 0x50, 0, 1, 0)] + [step('upper')] * 3)
    case(['lo effects 1 0 1 0', ask('lower', 7), step('lower', ONE, 1), step('lower', ONE, 1), step('lower'), step('lower', ONE, 1), step('lower'), ask('lower', 0x16), step('lower', ONE, 1),
          step('lower'), step('lower')])
    # Stopped, and started again
    case(['lo effects 1 1 1 1', ask('upper', 7)] + [step('upper')] * 3 + [ask('upper', -1)] + [step('upper')] * 14 + [ask('upper', 7, 0, 1, 5)] + [step('upper')] * 3 +
         [ask('upper', -1), 'lo put 41 1'] + [step('upper')] * 3)
    # In the wall, where the rate comes and goes; a NaN is no wall
    for n in (0x07, 0x16):
        case([ask('upper', n)] + [step('upper', w) for w in (0, 0, 0, 0x80000000, 0, ONE, 0, NAN, 1, 0, 0)] + [ask('upper', 5), step('upper', 0), step('upper', 0), ask('upper', 9), step('upper'), step('upper', 0)])
    # The first motion with another first frame, last frame, speed and turn: a NaN, below 0, past the end
    for r in ((1, 0.5, 2.5, 7.0), (0, 2.0, 0.0, 0.0), (1, 1.0, float('nan'), float('nan')), (0xFF, 1.0, -0.0, -0.0), (0, 1.0, 1000.0, -3.0), (1, 1.5, 3.0, 2.0)):
        case(['lo effects 1 1 1 1', ask('upper', 7), ask('lower', 7)] + mid[:2] + [row(*r), ask('upper', 0, 0, 1, 4), ask('lower', 0)] + mid)
    # A name with no room for all of it after "btm_", one that just fits, and none
    for name in ('n' * 59, 'n' * 60, 'n' * 63, ''):
        case(['lo effects 1 1 1 1', 'lo name 7 ' + name] + [op for m in BOTH for op in (ask(m, 7), step(m))])
    # What there is not
    for n in (MOTIONS, 0x8000):
        case([ask('upper', n), step('upper')], 'ours@28d8b8')
    case([ask('upper', 0x7FFF), step('upper')], 'fault@28d8b8')
    case(['lo put 61 1', step('lower')], 'ours@28d8b8')
    return out


@test('link_motion_play', sources=startup_run.SOURCES + ME)
def link_motion_play(c):
    startup_run.run(c, 'link_motion_play', play_cases(), functions=PLAY, dead=PLAY_DEAD, start=MADE)


# What the function's own code rules out: the text it puts a name after is "btm_", four letters in a buffer of 0x40, so no count of its letters
# runs past 0x40000, it is not cut and the place after it is not below 0; the guard of that buffer's making is asked again just after it was
# found open; a name of some letters ends past "btm_". And what 0x0028E064 does: its names are the table's, and all have an end.
PLAY_DEAD = ((0x0028D9C0, 'held'), (0x0028DAB8, 'failed'), (0x0028DAC4, 'failed'), (0x0028DAD4, 'held'), (0x0028DB40, 'failed'), (0x0028DB84, 'failed'),
             (0x0028DB9C, 'held'), (0x0028DBC8, 'failed'), (0x0028DBD4, 'failed'), (0x0028DC20, 'failed'), (0x0028DC24, 'failed')) + words(
                 (0x0028DABC, 0x0028DAC0), (0x0028DAC8, 0x0028DACC), (0x0028DB44, 0x0028DB48), (0x0028DB88, 0x0028DB8C), (0x0028DBCC, 0x0028DBD0), (0x0028DBD8, 0x0028DBDC),
                 (0x0028DB48, 0x0028DB80), (0x0028DD60, 0x0028DD64))


# --- his joints ---

JOINTS = [(0x003790A0, 2576), (0x0014D7F4, 176), (0x0014D8A4, 240), (0x004D7EB0, 192)]
CHEST, HEAD, HAND, SHOULDER, NECK = range(5)
ARM, HELD = (0x16, 0x17, 0x18, 0x19, 0x1E, 0x1F, 0x76), (0x1A, 0x1B, 0x1C, 0x1D, 0x2C, 0x2D)
IDENTITY = (1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0)


def turned(rnd, scale=(1.0, 1.0, 1.0), at=(0.0, 0.0, 0.0)):
    """A joint's place: any way round."""
    q = [rnd.gauss(0, 1) for _ in range(4)]
    n = math.sqrt(sum(v * v for v in q))
    w, x, y, z = (v / n for v in q)
    m = ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)), (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
         (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))
    return [v for r in range(3) for v in (m[r][0] * scale[0], m[r][1] * scale[1], m[r][2] * scale[2], at[r])]


def joint(j, place):
    return lo('joint', j, *(b(v) for v in place))


def vector(at, v):
    return [lo('put', at + 4 * i, b(a)) for i, a in enumerate(v)]


def joint_cases():
    out, rnd = [], random.Random(441)

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))

    def way(length=1.0):
        v = [rnd.gauss(0, 1) for _ in range(3)]
        n = math.sqrt(sum(a * a for a in v)) / length
        return [a / n for a in v]

    def angle(v):
        return lo('put', 0x124, v)
    # The arm, by every motion that holds it and some that don't, over frames; drawn ways, one a hair away, and none
    for j, some in ((SHOULDER, ARM), (HAND, HELD)):
        ops = []
        for m in some + (0, 0x15, 0x20):
            ops += [lo('put', 0x52, m)] + vector(0xBC, way())
            ops += [joint(j, turned(rnd, (rnd.uniform(0.5, 2),) * 3, way(3))) for _ in range(4)]
        ops += [lo('put', 0x52, some[0]), lo('put', 0x128, 0x1FFFFFFF), joint(j, turned(rnd)), lo('put', 0x128, 0x20000000), joint(j, turned(rnd)), lo('put', 0x128, 0x80000000), joint(j, turned(rnd))]
        ops += vector(0xBC, (0.0, 0.0, 0.0)) + [joint(j, turned(rnd)) for _ in range(24)] + vector(0xBC, (0.0, 1.0, 0.0)) + [joint(j, IDENTITY), joint(j, [0.0] * 12)]
        # The same way kept to, until the arm is there: from 0.5 away on it goes by the least step
        ops += [lo('put', 0x128, 0)] + vector(0xBC, way()) + [joint(j, turned(rnd)) for _ in range(40)]
        case(ops)
    # The head left to its motion, and the joints nothing is done for
    case([joint(HEAD, turned(rnd, (1.0, 2.0, 0.5))), joint(NECK, turned(rnd))])
    # The head turned toward things all about him, standing every way; at once, as a spring turns it, and then let go
    for at_once in (0, 1):
        ops = ['lo put cb 1', 'lo put ca 1', lo('put', 0xCD, at_once)]
        for _ in range(90):
            ops += vector(0xD0, way(rnd.uniform(0.01, 5))) + [angle(rnd.getrandbits(32))] + [joint(HEAD, turned(rnd, [rnd.uniform(0.5, 2) for _ in range(3)], way(rnd.uniform(0, 2))))]
        case(ops)
    ops = ['lo put cb 1', 'lo put ca 1']
    for _ in range(6):
        head = turned(rnd)
        ops += ['lo put cb 1', 'lo put ca 1'] + vector(0xD0, way(4)) + [angle(rnd.getrandbits(32))] + [joint(HEAD, head) for _ in range(12)] + ['lo put ca 0'] + [joint(HEAD, head) for _ in range(30)]
    case(ops)
    # Set ways: straight up and down, ahead, to each side about the limit of 45 degrees, behind; facing four ways, so that each limit up and down is met
    ops = ['lo put cb 1', 'lo put ca 1', 'lo put cd 1']
    for facing in (0, 0x3FFFFFFF, 0x40000000, 0x80000000, 0xC0000000, 0xC0000001, 0x12345678):
        ops.append(angle(facing))
        for off in (0, 0.1, math.pi / 4 - 1e-3, math.pi / 4 + 1e-3, 1.4, 2.0, 2.2, math.pi, -0.1, -math.pi / 4 + 1e-3, -math.pi / 4 - 1e-3, -1.4, -2.0, -2.2):
            for up in (0.0, 0.55, 0.65, 0.75, 0.85, 0.999999, 1.0, -0.55, -0.65, -0.75, -0.85, -0.999999, -1.0):
                a, flat = facing / 2 ** 31 * math.pi + off, math.sqrt(max(0.0, 1 - up * up))
                ops += vector(0xD0, (math.sin(a) * flat, up, math.cos(a) * flat)) + [joint(HEAD, IDENTITY)]
    case(ops)
    # A head that hardly has an up, one component at a time either side of 0.01 and at it; a NaN; and what is looked at in the head itself
    ops = []
    near = 0x3C23D70A
    for v in ([0, 0, 0], [near, near, near], [near + 1, 0, 0], [near + 0x80000001, 0, 0], [0, near + 1, 0], [0, near + 0x80000001, 0], [0, 0, near + 1], [0, 0, near + 0x80000001],
              [near | 0x80000000] * 3, [NAN, 0, 0], [0, NAN, 0], [0, 0, NAN]):
        place = [b(a) for a in IDENTITY]
        place[1], place[5], place[9] = v
        ops += ['lo put ca 0', 'lo put cb 1'] + vector(0xDC, way()) + vector(0xE8, (0.0, 0.0, 0.0)) + ['lo joint 1 ' + ' '.join('%x' % a for a in place)] * 2
    ops += ['lo put ca 1', 'lo put cb 1'] + vector(0xD0, (0.0, 0.0, 0.0)) + [joint(HEAD, IDENTITY)] * 2
    ops += ['lo put d0 7fc00000', joint(HEAD, IDENTITY), 'lo put d0 0', 'lo put d4 7f800000', joint(HEAD, IDENTITY)]
    case(ops)
    # The chest, by both of its turns
    ops = [joint(CHEST, turned(rnd, (1.0, 2.0, 0.5), way(2)))]
    for _ in range(12):
        ops += [lo('put', 0x114, rnd.getrandbits(32)), lo('put', 0x118, rnd.getrandbits(32)), joint(CHEST, turned(rnd, (1.0, 2.0, 0.5), way(2)))]
    case(ops)
    # The two that pull, and the matrix, by themselves
    drawn = [[rnd.uniform(-3, 3) for _ in range(9)] + [rnd.uniform(0, 1), rnd.uniform(0, 1), rnd.uniform(0, 2)] for _ in range(40)]
    ops = [lo('spring', *(b(v) for v in d)) for d in drawn] + [lo('spring', *([0] * 9), b(0.1), b(0.6), r) for r in (0, 1, b(0.01), NAN)]
    ops += [lo('spring', *([NAN] + [ONE] * 8), b(0.1), b(0.6), ONE)]
    ops += [lo('stand', p, y, *(b(v) for v in way(4))) for p in (0, 1, 0x40000000, 0x80000000, 0xDEADBEEF) for y in (0, 0x20000000, 0x80000000, 0xCAFEF00D)]
    case(ops)
    return out


@test('link_motion_joints', sources=startup_run.SOURCES + ME)
def link_motion_joints(c):
    dead = words((0x00379438, 0x00379444), (0x0037981C, 0x0037984C), (0x00379AA8, 0x00379AB0))
    startup_run.run(c, 'link_motion_joints', joint_cases(), functions=JOINTS, dead=dead, start=MADE)


# --- all of it ---

WHOLE = [(0x0028C068, 328), (0x0028C1B0, 360), (0x0028C4F8, 216), (0x0028C5D0, 368), (0x0028C76C, 28), (0x0028C788, 140), (0x0028C8A0, 76), (0x0028C8EC, 52), (0x004CF5DC, 36)]


def whole(at=(0.0, 0.0, 0.0), yaw=0, scale=(1.0, 1.0, 1.0), wall=ONE):
    return lo('whole', *(b(v) for v in scale), yaw, *(b(v) for v in at), wall)


def whole_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # He stands, walks off, draws a sword stroke, looks round and glows, with what changes in between as his actor changes it
    walk = [ask(m, 7, 0, 1, 6) for m in BOTH]
    ops = ['lo effects 1 1 1 1', whole()] + walk + [whole((0.05 * i, 0.0, 0.1 * i), i * 0x03000000) for i in range(8)]
    ops += ['lo put ac 8000000', 'lo put b0 3dcccccd', 'lo put b4 be000000', 'lo put fc 3f000000', 'lo put 114 4000000', 'lo put 118 f0000000', whole((1.0, 2.0, 3.0), 0x40000000, (1.0, 2.0, 0.5))]
    ops += [ask('upper', 0x16, 0, 1, 3)] + vector(0xBC, (0.6, 0.8, 0.0)) + [whole((1.0, 2.0, 3.0), 0x40000000)] * 6
    ops += ['lo put cb 1', 'lo put ca 1', 'lo put 124 40000000'] + vector(0xD0, (4.0, 2.5, 5.0)) + [whole((1.0, 2.0, 3.0), 0x40000000)] * 6 + ['lo put ca 0'] + [whole((1.0, 2.0, 3.0), 0x40000000)] * 4
    ops += ['lo put c8 1'] + [whole()] * 2 + ['lo put c8 0'] + [whole(wall=0)] * 3
    case(ops)
    # The flash of red, start to end; and the light, on, again, off, again; both at once
    case(['lo lit 1', 'lo plain 2', 'lo put f4 80000000', 'lo put f8 0'] + [whole()] * 44)
    case(['lo glow 0', 'lo glow 1'] + [whole()] * 18 + ['lo glow 1', whole(), 'lo glow 0', whole(), 'lo glow 0', 'lo plain 0', 'lo plain 1'])
    case(['lo glow 1', 'lo put f8 25'] + [whole()] * 6 + ['lo put f8 80000000', whole(), 'lo put f8 fffffffe', whole(), whole()])
    # How much of him is seen
    case(['lo put 100 3f000000'] + [whole()] * 5 + ['lo put 104 0'] + [whole()] * 5 + ['lo show', whole(), 'lo put 100 7fc00000', whole(), 'lo show'])
    # His face, and each other part's version while he moves
    case(['lo face %x' % n for n in (0, 1, 1, 5, 0, 0xFFFFFFFF, 0x7FFFFFFF)] + ['lo face 2', whole(), 'lb version 0 3f800000', 'lb version 3 40000000', whole()])
    # No materials, and materials counted that are not there
    case(['lo bare 0', 'lo lit 1', 'lo lit 0', 'lo plain 2', 'lo glow 1', 'lo light', 'lo glow 0', 'lo light', 'lo put f8 27', 'lo flash', 'lo flash', 'lo flash'])
    case(['lo bare 1', 'lo lit 1', 'lo lit 0'])
    case(['lo bare 2', 'lo lit 1'], 'fault@28c7c0')
    return out


@test('link_motion_whole', sources=startup_run.SOURCES + ME)
def link_motion_whole(c):
    dead = words((0x0028C2FC, 0x0028C318), (0x0028C720, 0x0028C740), (0x0028C784, 0x0028C788))
    startup_run.run(c, 'link_motion_whole', whole_cases(), functions=WHOLE, dead=dead, start=MADE)


def frame_cases():
    out = []
    numbers = (0.0, -0.0, 1.5, 40.0, -2.0, NAN)
    # a motion at each frame by each rate, that of the end taken at 0 when it goes backward, and what follows; two that play at once too
    ops = [ask('upper', 7), ask('lower', 0x16), step('upper'), step('lower')]
    for at in numbers:
        for rate in (1.0, -1.0, 0.0, -0.0, NAN):
            ops += [lo('frame', m, *(v if v == NAN else b(v) for v in (at, rate))) for m in BOTH]
        if at != NAN:   # the original turns a joint by it for as long as it is no number
            ops += [step(m) for m in BOTH]
    out.append((NORMAL, MADE + ops, None))
    out.append((NORMAL, MADE + [lo('frame', 'upper', b(3.0), ONE), ask('upper', 7), step('upper'), step('upper'), ask('upper', 0x16, 0, 1, 8), step('upper'),
                                lo('frame', 'upper', 0, b(-1.0)), step('upper'), step('upper')], None))
    ops = [PLAIN]
    for shield in (0, 1, 0xFFFFFFFF):
        for wall in (ONE, 0, '3f7fffff', NAN):
            for may in (0, 1, 0x80):
                ops += ['lo him shield %x wall %s c9 %x' % (shield, wall if isinstance(wall, str) else '%x' % wall, may), 'lo is follows']
    out.append((NORMAL, MADE + ops, None))
    out.append((NORMAL, MADE + [PLAIN, 'lo gone player', 'lo is follows'], 'fault@53f95c'))
    return out


@test('link_motion_frame', sources=startup_run.SOURCES + ME)
def link_motion_frame(c):
    """0x0028D700, a motion put at a frame, and 0x0053F958, whether his shield may follow what he does."""
    # Each of his two animators has one play
    dead = ((0x0028D714, 'held'), (0x0028D734, 'failed'), (0x0028D738, 'failed'), (0x0028D794, 'held'))
    startup_run.run(c, 'link_motion_frame', frame_cases(), functions=[(0x0028D700, 160), (0x0053F958, 52)], dead=dead, start=MADE)
