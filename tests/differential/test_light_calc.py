"""The game's lights moving, fading and given their places in the GPU's buffers, and the area's environment changing
(docs/render-task.md, "The lights' step"; light_ctrl.cpp, light_give.cpp, light_calc.cpp, asset_singleton.cpp), against the
original in Unicorn with the lights set up as the render task's prepare does: the lights' step (0x0016AAAC) for many frames,
then each function called alone where the step does not reach. Every word of the lights, their copies, the color sets and the
buffers' block is compared after each (tests/objects/startup_light_calc.py)."""
import random
import struct

import startup_run
import test_lights
from check import test
from test_startup import _w

ME = ['tests/differential/test_light_calc.py', 'tests/differential/test_lights.py', 'tests/differential/test_startup.py']
NORMAL = test_lights.NORMAL
START = test_lights.BASE + ['rlight', 'rcon']
FUNCTIONS = [
    (0x00273210, 0x340), (0x0026F910, 0x20C), (0x001B74C0, 0x198), (0x0026FB60, 0xC0), (0x00270D04, 0xF8), (0x002FEB78, 0x90),
    (0x00567904, 0x1F4), (0x00567AFC, 0x434), (0x0026F16C, 0x184), (0x0026F8A4, 0x2C), (0x0026F654, 0x28), (0x002FEC08, 0x45C),
    (0x0049C154, 0x78), (0x004ACC38, 0x4C), (0x003CBDDC, 0x44),
    (0x00352210, 0x6C), (0x00660BA4, 0x140),   # the frame logged, and the change of state
    (0x0026F81C, 0x84), (0x0026F550, 0x100), (0x0026FCC0, 0x28), (0x0026F67C, 0xC0)]   # the fades' four handlers
F = lambda v: v if isinstance(v, str) else '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
FS = lambda *v: ' '.join(F(x) for x in v)
NAN, NEG_NAN, INF, NEG_INF, NEG_ZERO, DENORMAL = '7fc00000', 'ffc00000', '7f800000', 'ff800000', '80000000', '1'
ODD = [NAN, NEG_NAN, INF, NEG_INF, NEG_ZERO, DENORMAL, '0', '7f7fffff', '800000', '80800000', '3f800000', 'bf800000']
VIEW = 'rqview ' + FS(1, 0, 0, -3, 0, .8, .6, 2, 0, -.6, .8, -30) + ' ' + FS(1, 0, 0, -3.5, 0, .8, .6, 2, 0, -.6, .8, -30)
ON = ['rqfill', 'rcscene 1', 'rcf74 2 0', 'rcp lfa7 1 0', 'rcp lfa8 1 0', VIEW]
KIND, FLAGS, SHARES, ON_BYTE = 0x28, 0x2A, 0x2B, 0x29


def poke(name, off, n, v):
    return 'rqp %s %x %x %s' % (name, off, n, v if isinstance(v, str) else '%x' % v)


def color_set(i, which, own=1, mark=0, lit=1, center=(1.0, 2.0, 3.0)):
    """Color set i with a list, whether its color is its own, its row marked, the two lights in it, and its center."""
    return ['rqset %x %x' % (i, which), poke('s%x' % i, 0x14, 1, own), poke('s%x' % i, 0x16, 1, mark), poke('s%x' % i, 0x17, 1, lit)] + \
        [poke('s%x' % i, 8 + 4 * k, 4, F(v)) for k, v in enumerate(center)]


def own_light(r, j, kind=None, base=None, on=1):
    """Own light j: a copy of one of the file's, of a kind, on, with a way it looks, its colors and its reach."""
    base = r.randrange(14) if base is None else base
    kind = r.choice((9, 0xA, 0xB)) if kind is None else kind
    ops = ['rqinst %x %x %x' % (j, base, r.randrange(14)), 'rqlut %x' % j, poke('o%x' % j, KIND, 1, kind), poke('o%x' % j, ON_BYTE, 1, on),
           poke('o%x' % j, FLAGS, 1, r.randrange(4)), poke('o%x' % j, SHARES, 1, r.randrange(256))]
    ops += [poke('o%x' % j, 0x40 + 4 * k, 4, F(r.uniform(-1, 1))) for k in range(3)]
    return ops + [poke('o%x' % j, 0x54, 4, F(r.uniform(0, 5))), poke('o%x' % j, 0x58, 4, F(r.uniform(5, 40)))]


def start(k, effect):
    """Light k set off as an effect's, its place given, in state FadeIn."""
    return [poke('l%x' % k, 8, 1, effect), poke('l%x' % k, 0x10, 1, 1), poke('l%x' % k, 0xC, 4, 0), 'rqh %x 2' % k]


def fades():
    """Each effect from its start to Sleep again, over many frames of the lights' step: those that hold and those that don't,
    kept on for a while and let go; two at once; the two "rodfire" ones following points that move."""
    r = random.Random(1)
    ops = ON + color_set(0, 1) + color_set(1, 2, 1, 0, 1) + color_set(7, 2, 0, 1, 0)
    for effect in range(16):
        ops += start(0, effect) + (start(1, 15 - effect) if effect % 3 == 0 else [])
        for frame in range(20):
            ops += [poke('l0', 0x72, 1, 1), poke('l0', 0x44, 4, F(r.uniform(-50, 50)))]
            if effect in (7, 8):
                n = frame % 5
                ops += ['rqpts 0 %x ' % n + FS(*[frame + r.uniform(-3, 3) for _ in range(3 * n)])]
            ops += ['rqc 1']
        ops += ['rqc %x' % (0x5E if effect == 0xF else 0x40)]
    # held by its caller: from Sleep, while held, let go; then again from each other state
    for state in (0, 1, 2, 3, 4):
        ops += [poke('l0', 0x10, 1, state), poke('l0', 8, 1, 4)]
        for frame in range(3):
            ops += ['rqhold 0 ' + FS(frame, -2.5, NAN if frame == 2 else 7.0), poke('c0', 0x30, 4, 0xFF102030 + frame), 'rqc 1']
        ops += ['rqc 3']
    return ops


def crowds():
    """More lights than a row has places: full lists in the first, a middle and the last row, on and off, with the two
    lights before them; the lights all in one place, at the row's center or at the eye."""
    r = random.Random(2)
    ops = list(ON)
    for j in range(16):
        ops += own_light(r, j, on=j % 5 != 3)
    ops += ['rqlist 0 1 ' + ' '.join('%x' % j for j in range(16)), 'rqlist 1 1 ' + ' '.join('%x' % j for j in range(9)),
            'rqlist 2 0 ' + ' '.join('%x' % j for j in range(7, 16)), 'rqlist 3 3 b']
    ops += color_set(0, 0x10) + color_set(1, 0x11, 1, 1) + color_set(2, 0x12, 1) + color_set(0x1A, 0x10, 0x80, 0, 0) + color_set(0x32, 0x10)
    ops += color_set(5, 0x13, 0, 0, 1, (-3.0, 2.0, -30.0)) + color_set(6, 0x13, 1, 0, 1, (NAN, INF, 0.0)) + ['rqc 2']
    ops += start(0, 7) + start(1, 13) + ['rqc 3'] + [poke('c0', ON_BYTE, 1, 0), 'rqc 2', poke('l1', 0x70, 1, 0), 'rqc 2', poke('l1', 0x70, 1, 1)]
    for center in ((0.0, 0.0, 0.0), (3.0, 1e-40, 30.0), (1e30, -1e30, 1e-30), (NEG_NAN, NAN, NEG_ZERO)):
        ops += color_set(0, 0x10, 1, 0, 1, center) + ['rqc 1']
    return ops


def numbers():
    """One light given alone, of each kind, with odd numbers in each place: its place, its way, its reach, its flags and
    each eye's view."""
    r = random.Random(3)
    ops = ON + ['rqinst 0 0 0', 'rqlut 0', poke('o0', ON_BYTE, 1, 1)]
    for kind in (8, 9, 0xA, 0xB):
        ops += [poke('o0', KIND, 1, kind)]
        for flags in range(4):
            ops += [poke('o0', FLAGS, 1, flags), poke('o0', SHARES, 1, 0x5A + flags), 'rqig 0 %x %x 1 ' % (flags, kind & 7) + FS(1.5, -2.5, 3.5)]
        ops += ['rqig 0 9 3 0 ' + FS(1, 2, 3), poke('o0', ON_BYTE, 1, 0), 'rqig 0 9 3 1 ' + FS(1, 2, 3), poke('o0', ON_BYTE, 1, 0x80), 'rqig 0 9 3 1 ' + FS(1, 2, 3)]
        for v in ODD:
            for k in range(3):
                p = [2.0, -3.0, 4.0]
                p[k] = v
                ops += [poke('o0', 0x40 + 4 * m, 4, F(q)) for m, q in enumerate(p)] + ['rqig 0 4 2 1 ' + FS(*p)]
        # ways on each side of the shortest number the two small floats hold, and past the longest
        for v in (6.2e-5, 6.1e-5, 1e-10, 65504.0, 70000.0, 1e10, 1.9999, 2.0, -2.0, 0.5, -0.0002):
            ops += [poke('o0', 0x40 + 4 * m, 4, F(v * s)) for m, s in enumerate((1, -1, 1))] + ['rqig 0 4 1 1 ' + FS(v, -v, v)]
        for _ in range(12):
            ops += [poke('o0', 0x40 + 4 * m, 4, F(r.uniform(-2, 2))) for m in range(3)]
            ops += ['rqview ' + FS(*[r.uniform(-2, 2) for _ in range(24)]), 'rqig 0 %x %x 1 ' % (r.randrange(51), r.randrange(8)) + FS(*[r.uniform(-99, 99) for _ in range(3)])]
        for k in range(24):
            v = [1.0] * 24
            v[k] = ODD[k % len(ODD)]
            ops += ['rqview ' + FS(*v), 'rqig 0 1 1 1 ' + FS(1, 2, 3)]
        ops += [VIEW]
    ops += [poke('o0', FLAGS, 1, 2)]
    for a in ODD + [1.0, 5.0, 1e-20]:
        for b in (1.0, 5.0, '0', NAN, INF, '7f7fffff', -1e19, 1e-19):
            ops += [poke('o0', 0x54, 4, F(a)), poke('o0', 0x58, 4, F(b)), 'rqig 0 3 7 1 ' + FS(1, 2, 3)]
    # places past a row's eight, up to where the last row's run on into the environments
    for row in (0, 0x31, 0x32):
        ops += ['rqig 0 %x %x 1 ' % (row, place) + FS(1, 2, 3) for place in range(8, 20)]
    return ops


def moves():
    """A light moved toward another (0x002FEC08) and a color mixed (0x0049C154), by every kind of share."""
    r = random.Random(4)
    shares = [F(v) for v in (0.0, 0.25, 0.5, 1.0, 1.5, -0.5, -1000.0, 1e10, -1e10)] + ODD
    ops = list(ON)
    for kind in (8, 9, 0xA, 0xB):
        for source in (9, 0xA, 0xB):
            for take in (0, 1):
                for t in shares:
                    ops += ['rqinst 2 %x 81' % r.randrange(14), 'rqinst 1 %x ff' % r.randrange(14), poke('o2', KIND, 1, kind), poke('o1', KIND, 1, source)]
                    for name in ('o1', 'o2'):
                        ops += [poke(name, 0x30 + 4 * k, 4, r.getrandbits(32)) for k in range(4)]
                        ops += [poke(name, 0x40 + 4 * k, 4, F(r.uniform(-1, 1))) for k in range(3)]
                    ops += ['rqmove 2 81 %x %s' % (take, t)]
        for v in ODD:   # a way of no length, or not a number
            ops += ['rqinst 2 1 81'] + [poke(n, 0x40 + 4 * k, 4, v) for n in ('o1', 'o2') for k in range(3)] + [
                poke('o2', KIND, 1, kind), poke('o1', 0x54, 4, v), 'rqmove 2 81 0 ' + F(0.5)]
        ops += ['rqinst 2 3 5', poke('o2', KIND, 1, kind), 'rqmove 2 5 0 ' + F(0.3), 'rqmove 2 5 1 ' + F(0.3)]   # the file's own
    for t in shares:
        ops += ['rqmix %s %s' % (t, FS(*[r.uniform(-2, 2) for _ in range(8)])), 'rqmix %s %s' % (t, ' '.join(r.choice(ODD) for _ in range(8)))]
    return ops


def entries():
    """The areas' entries: their fades over the frames, with every kind of set, and their two objects' steps."""
    r = random.Random(5)
    ops = list(ON)
    for j in range(8):
        ops += own_light(r, j)
    ops += ['rqlist 0 1 0 1 2', 'rqlist 1 1 3 4 5 6 7', 'rqlist 2 0', 'rqlist 3 4 1']
    ops += color_set(2, 0x10) + color_set(3, 0x11) + color_set(4, 0) + color_set(5, 0x12) + color_set(6, 0x13, 0) + color_set(9, 0x13)
    for i in (2, 3, 5, 6, 9):
        ops += [poke('s%x' % i, 0x18 + 4 * k, 4, F(r.uniform(-0.5, 1.5))) for k in range(8)]
    ops += ['rqent 0 2 3 4 5 6 ff 1 1 0', 'rqent 3 9 ff ff 2 ff 9 0 1 7', 'rqent 7 ff ff ff ff ff ff 1 0 0', 'rqent 5 ff ff ff ff 2 3 0 0 0', 'rcents 8']
    fade = lambda i, n, of, step, on, q: 'rqef %x %x %x %s %x %x' % (i, n, of, F(step), on, q)
    ops += [fade(0, 0, 6, 1 / 6, 1, 1), fade(3, 0, 4, 0.4, 1, 1), fade(7, 0, 3, 1.0, 1, 0), fade(5, 9, 9, 0.1, 0x80, 1)] + ['rqc 8']
    ops += ['rqent 3 9 ff ff 4 ff 9 0 1 0', fade(3, 0, 0, 0.4, 1, 1), 'rqent1 3', fade(3, 0, 4, 0.4, 0, 0x80), 'rqent1 3', 'rqent 3 9 ff ff ff ff 9 0 1 3',
            fade(3, 0xFFFFFFFE, 0xFFFFFFFF, 0.5, 1, 0x80), 'rqent1 3', 'rqent1 3', fade(3, 0xFFFFFFFF, 0xFFFFFFFF, 0.5, 1, 0), 'rqent1 3']
    for step in (NAN, INF, NEG_INF, -1.0, 0.0, 0.5, 3.0):   # shares below 0, over 1 and no number
        ops += [fade(3, n, 5, step, 1, 0) for n in ()] + [o for n in (0, 2, 4) for o in (fade(3, n, 5, step, 1, 0), 'rqent1 3')]
    return ops


def shown():
    """What the parts of a new area read (startup_area tests them): an entry of the lights with no color set for each area, the
    environments in use, Link with one model."""
    ops = ['rynew', 'rymake 0 Environment/GlassFilter.bch', 'ryhis 0 0 0', 'rylink 0 0 0 0', 'ryroom 1 2']
    for i, area in enumerate((0xFFFF, 0, 1, 2, 3, 7, 0xA, 0xB)):
        ops += ['rqent %x ff ff ff ff ff ff 0 0 0' % i, 'ryp e%x 6 2 %x' % (i, area)]
    return ops + ['rcents 8', 'ryf74 0']


def areas():
    """The area's environments on and off by their flags: none, one, several; the last to come on wins, and goes off when its
    flag changes back; kind 3's numbers; a full list; an area with and without a flag; the room told its number."""
    env = lambda i, kind, number, flag, bank, want, on=0, *numbers: 'rqenv %x %x %x %x %x %x %x' % (i, kind, number & 0xFFFF, flag, bank & 0xFF, want, on) + \
        ''.join(' %x' % n for n in numbers)
    maps = lambda a=0, m=1, live=0xFFFFFFFF, stage=1, room=3, count=5, b=0: 'rqmap %x %x %x %x %x %x %x' % (m, live, a, b, stage, room & 0xFFFF, count)
    count = lambda n: poke('a', 0x1C, 4, n)
    ops = ON + shown() + ['rqarea 1', maps(), 'rqarea 1', count(3), env(0, 0, 5, 1, 0, 1), env(1, 1, -7, 2, 0, 1), env(2, 2, 9, 3, 0, 0), 'rqarea 1', 'rqarea 1']
    for a in (2, 6, 0xE, 0xC, 4, 0, 8, 2, 0):   # flags 1, 2 and 3 on and off
        ops += [maps(a), 'rqarea 1', 'rqarea 1', 'rylink 1 0 0 0', 'rqc 1', 'rylink 0 0 0 0']
    # not followed (the flag 1 of set 4 clear, or no object to ask): what is on stays
    ops += [maps(2), 'rqarea 1', maps(0, 1, 0), 'rqarea 1', maps(0xFFFF, 1, 0), 'rqarea 0', maps(0), 'rqarea 1']
    # nothing told with the argument 0
    ops += [maps(2), 'rqarea 0', maps(0xE), 'rqarea 0', maps(0), 'rqarea 0', 'rqarea 0', 'rqarea 0']
    # an environment with no flag; one on already; a flag wanted as neither 0 nor 1
    ops += [env(0, 0, 5, 1, -1, 1), env(1, 1, 6, 2, 0, 1, 1), env(2, 2, 9, 3, 0, 2), maps(0xFFFF), 'rqarea 1', env(0, 0, 5, 1, 0, 1), 'rqarea 1',
            env(0, 0, 5, 1, -1, 1), 'rqarea 1', maps(0), 'rqarea 1', 'rqarea 1']
    # what is on by its place in the list: none (-1), past the pool; with no flag of its own the old area's number counts
    ops += [poke('a', 0x7CB8, 4, 1), poke('a', 0x7CC4, 2, 0xFFFF), 'rqarea 1', poke('a', 0x7CC4, 2, 7), 'rqarea 1', maps(0xFFFF), 'rqarea 1']
    ops += [poke('a', 0x7CB8, 4, 2), poke('a', 0x7CC4, 2, 1), poke('a', 0x7CC6, 2, 0), 'rqarea 1', poke('a', 0x7CB8, 4, 1), 'rqarea 1',
            poke('a', 0x7CB8, 4, 0), 'rqarea 1']
    # kind 3: only for the numbers in its list
    ops += [maps(2), count(2), env(0, 3, 5, 1, 0, 1, 0, 4, 0xFFF0, 6), env(1, 3, 6, 1, 0, 1)]
    for n in (5, 4, 6, 0xFFF0):
        ops += [poke('a', 0x7CB0, 2, n), poke('a', 0x7CB8, 4, 0), env(0, 3, 5, 1, 0, 1, 0, 4, 0xFFF0, 6), 'rqarea 1']
    # the list full: marked on, not listed
    ops += [poke('a', 0x7CB8, 4, 0), poke('a', 0x7CBC, 4, 2), count(4)] + [env(i, 0, i, 1, 0, 1) for i in range(4)] + ['rqarea 1', 'rqarea 1', maps(0), 'rqarea 1', 'rqarea 1',
            'rqarea 1', poke('a', 0x7CBC, 4, 10)]
    # the room: none, below 0, past the stage's, the first, the last
    for i, (stage, room, most) in enumerate(((0, 3, 5), (1, -1, 5), (1, 5, 5), (1, 4, 5), (1, 0, 1), (1, 0x3F, 0x40), (1, 3, 0), (1, 3, -1))):
        ops += [maps(0 if i & 1 else 2, 1, 0xFFFFFFFF, stage, room, most & 0xFFFFFFFF)] + [env(k, 0, k, 1, 0, 1) for k in range(1)] + [count(1), 'rqarea 1']
    return ops


def alone():
    """The state handlers and the two lights' parts alone, where no frame of the step brings them."""
    ops = list(ON)
    for effect in (0, 6, 0xC, 0xF, 0x10, 0x7F, 0x80, 0xFF):   # past the effects: the first one's light
        ops += [poke('l0', 8, 1, effect), poke('l0', 0x73, 1, 1), 'rqh 0 2']
    for effect in (3, 9, 0xC, 0xF):
        for count in (0, 1, 2, 6, 7, 18, 19, 28, 29, 58, 59, 0x7FFFFFFF, 0xFFFFFFFE, 0xFFFFFFFF):
            for state, handler in ((1, 3), (3, 7)):
                ops += [poke('l0', 8, 1, effect), poke('l0', 0x10, 1, state), poke('l0', 0xC, 4, count), 'rqh 0 %x' % handler]
    for asked in (0, 1, 0xFF):
        for handler in (5, 9, 8, 4, 6):
            ops += [poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, asked), 'rqh 0 %x' % handler]
    # points: none, one, four, a count below 0; each state; for other effects
    for effect in (7, 8, 6, 0xFF):
        for state in (0, 1, 2, 3):
            for n, points in ((1, (1.0, 2.0, 3.0)), (4, (1.0, 2.0, 3.0, 4.0, -5.0, 6.0, 7.0, 8.0, 9.0, 1.0, 1.0, 1.0)), (2, (5.0, 5.0, 5.0) * 2),
                              (2, (NAN, 5.0, INF, 5.0, NEG_INF, 1e30)), (3, (1e30, -1e30, 1e-30) * 3), (0xFFFFFFFF, ()), (0, ())):
                if effect == 0xFF and state in (1, 3):
                    continue
                ops += [poke('l0', 8, 1, effect), poke('l0', 0x10, 1, state), poke('l0', 0xC, 4, 1), poke('l0', 0x72, 1, 1), 'rqpts 0 %x ' % n + FS(*points), 'rqstep 0']
    ops += [poke('l0', 0x44 + 4 * k, 4, F(1.0)) for k in range(3)] + [poke('l0', 0x6C, 4, F(1.0)), poke('l0', 0x70, 1, 0), 'rqpts 0 1 ' + FS(1, 2, 3), 'rqstep 0', 'rqgive 0 3 1',
            poke('l0', 0x70, 1, 1)]
    for state, changed, on in ((0, 0, 0), (0, 0, 1), (0, 1, 1), (2, 0, 1), (0xFF, 0, 0x80), (1, 1, 0)):
        ops += [poke('l0', 0x10, 1, state), poke('l0', 0x71, 1, changed), poke('c0', ON_BYTE, 1, on), 'rqgive 0 %x %x' % (state & 7, changed)]
    ops += [poke('l0', 0x10, 1, 0)]
    for own in (0, 1, 0x100):   # a list given alone: filled or not, its lights on or off, from a number on
        for flags in (0, 1, 6):
            ops += ['rqinst 1 2 2', poke('o1', ON_BYTE, 1, 1), 'rqinst 2 3 3', 'rqlist 0 %x 1 2 1' % flags, 'rqlg 0 %x %x %x ' % (0x10004, 0x10003, own) + FS(4, 5, 6)]
    return ops + ['rqlist 0 1', 'rqlg 0 4 3 1 ' + FS(4, 5, 6)]


def machine():
    """The lights' machine by itself: each form a state's handler can have (none, a virtual member, a plain one), entered, left
    and run, by both changes of state (0x0026F16C's own copy of it and 0x00660BA4); and each frame told to a logger's two logs."""
    ops = list(ON)
    for table, s in ((0, 4), (2, 1)):
        for form in (0, 1, 2, 3, 4, 5):
            ops += ['rqrow 0 %x %x %x' % (table, s, form), poke('l0', 0x10, 1, 1), poke('l0', 0x73, 1, 1), 'rqhold 0 ' + FS(1, 2, 3)]
    for table, s in ((0, 3), (2, 2)):
        for form in (0, 1, 2, 3, 4, 5):
            ops += ['rqrow 0 %x %x %x' % (table, s, form), poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, 0), poke('l0', 0x73, 1, 1), 'rqh 0 5']
    ops += [poke('l0', 0x10, 1, 0xFF), 'rqhold 0 ' + FS(4, 5, 6), poke('l0', 0x10, 1, 0xFF), poke('l0', 0x72, 1, 0), 'rqh 0 5']   # from no state
    for form in (1, 2, 3, 5):
        ops += ['rqrow 0 1 2 %x' % form, poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, 1), 'rqstep 0']
    ops += [poke('l0', 8, 1, 6), poke('l0', 0xC, 4, 0x1000000)]
    for k in range(16):
        ops += ['rqlog 0 5 %x %x %x %x' % (k & 1, k >> 1 & 1, k >> 2 & 1, (k >> 3 & 1) * 0x80), poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, 1), 'rqstep 0']
    return ops + ['rqlog 0 0', poke('l0', 0x72, 1, 1), 'rqstep 0']


FADE = [poke('l0', 8, 1, 7), poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, 1), 'rqpts 0 1 ' + FS(1, 2, 3)]
AREA = [poke('a', 0x7CB8, 4, 1), poke('a', 0x7CC4, 2, 0), poke('a', 0x1C, 4, 1), 'rqenv 0 0 0 1 0 1 0']
STOPS = [
    (['rqgone 0', 'rqh 0 2'], 'fault@26f840'), ([poke('l0', 8, 1, 3), 'rqgone 0', 'rqh 0 3'], 'fault@26f5bc'),
    ([poke('l0', 8, 1, 3), 'rqgone 0', 'rqh 0 7'], 'fault@26f6d4'),
    (['rqgone 5', 'rqh 0 2'], 'fault@26f85c'), ([poke('l0', 8, 1, 3), 'rqgone 5', 'rqh 0 3'], 'fault@26f5d8'),
    ([poke('l0', 8, 1, 3), 'rqgone 5', 'rqh 0 7'], 'fault@26f6f0'),
    (['rqgone 1', 'rqh 0 2'], 'fault@26f860'), ([poke('l0', 8, 1, 3), 'rqgone 1', 'rqh 0 3'], 'fault@26f5dc'),
    ([poke('l0', 8, 1, 3), 'rqgone 1', 'rqh 0 7'], 'fault@26f6f4'), (['rqgone 1', 'rqh 0 8'], 'fault@26f8b0'),
    ([poke('l0', 0x10, 1, 4), 'rqgone 1', 'rqhold 0 0 0 0'], 'fault@26f2d4'), (FADE + ['rqgone 1', 'rqstep 0'], 'fault@26fad4'),
    ([poke('l0', 0x71, 1, 1), 'rqgone 1', 'rqgive 0 0 0'], 'fault@26fbc0'), ([poke('l0', 0x71, 1, 0), 'rqgone 1', 'rqgive 0 0 0'], 'fault@26fbf8'),
    (['rqgone 4', 'rqh 0 2'], 'fault@2ff06c'), ([poke('l0', 8, 1, 3), 'rqgone 4', 'rqh 0 3'], 'fault@2fec0c'),
    ([poke('l0', 8, 1, 3), 'rqgone 4', 'rqh 0 7'], 'fault@2ff06c'), (['rqgone 4', 'rqh 0 8'], 'fault@26f8c8'),
    (FADE + ['rqgone 4', 'rqstep 0'], 'fault@26faf4'), ([poke('l0', 0x71, 1, 1), 'rqgone 4', 'rqgive 0 0 0'], 'fault@2feb94'),
    ([poke('l0', 0x71, 1, 0), 'rqgone 4', 'rqgive 0 0 0'], 'fault@26fc0c'),
    ([poke('l0', 0x10, 1, 4), 'rqgone 4', 'rqhold 0 0 0 0'], None),
    (FADE + ['rqpts 0 2 ' + FS(1, 2, 3, 4, 5, 6), 'rqgone 6', 'rqstep 0'], 'fault@115c58'),
    # a count of environments on that is below 0 or past ten: the original reads the words around their list
    (shown() + AREA + [poke('a', 0x7CB8, 4, 0xFFFFFFFD), 'rqmap 1 ffffffff 0 0 0 0 0', 'rqarea 1'], 'ours@27326c'),
    (shown() + AREA + [poke('a', 0x7CB8, 4, 0xB), 'rqmap 1 ffffffff 0 0 0 0 0', 'rqarea 1'], 'ours@27326c'),
    # no effect: the original reads the words before its table; ours stops
    ([poke('l0', 8, 1, 0xFF), 'rqh 0 3'], 'ours@26f570'), ([poke('l0', 8, 1, 0xFF), 'rqh 0 7'], 'ours@26f6a4'),
    (['rqlist 0 1 ff', 'rqlg 0 0 0 1 0 0 0'], 'fault@270d78'),
    (['rqlist 0 1 ff'] + color_set(1, 0x10) + ['rqent 0 1 ff ff ff ff ff 0 0 0', 'rqef 0 0 5 3e4ccccd 1 0', 'rqent1 0'], 'fault@1b75a0'),
    (['rqinst 0 0 ff', 'rqmove 0 ff 0 0'], 'fault@2fec10'),
    (['rqinst 0 0 0', poke('o0', KIND, 1, 0xB), poke('o0', ON_BYTE, 1, 1), 'rqig 0 0 0 1 0 0 0'], 'fault@567a68'),
    (['rqinst 0 0 0', poke('o0', ON_BYTE, 1, 1), 'rqgone 2', 'rqig 0 0 0 1 0 0 0'], 'fault@567b30'),
    # a row past the block: the original writes there; ours stops
    (['rqinst 0 0 0', poke('o0', ON_BYTE, 1, 1), 'rqig 0 80 0 1 0 0 0'], 'ours@567940'),
    (['rqgone 3', 'rqc 1'], 'fault@27324c'), (AREA + ['rqarea 1'], 'fault@4acc38'),
    (shown() + AREA + ['rqmap 1 ffffffff 2 0 1 40 41', 'rqarea 1'], 'ours@2734f8')]
# With no answers given: where each part with no port stops.
UNPORTED = [(['rqlog 0 %x 0 0 0 0' % names, poke('l0', 0x10, 1, 2), poke('l0', 0x72, 1, 0), change], 'notported@10beb4')
             for names in (3, 5) for change in ('rqh 0 5', 'rqhold 0 0 0 0')]
DEAD = _w('an index the loop has just found below the count, and not below 0 (0x002733FC, 0x00273380, 0x0026FA0C, 0x001B7574, '
          'the six sets at 0x001B7540, 0x00270D58)',
          (0x002732F0, 'held'), (0x002732F4, 'held'), (0x00273320, 'held'), (0x00273324, 'held'), (0x00273388, 'failed'),
          (0x0027338C, 'held'), (0x0026F9F0, 'failed'), (0x0026F9F8, 'held'), (0x0026F9FC, 'failed'), (0x0026FA48, 'failed'),
          (0x0026FA50, 'failed'), (0x0026FA54, 'held'), (0x001B7548, 'failed'), (0x001B7588, 'failed'), (0x001B758C, 'held'),
          (0x001B7590, 'failed'), (0x001B759C, 'failed'), (0x001B75A4, 'failed'), (0x001B75A8, 'held'), (0x00270D5C, 'failed'),
          (0x00270D64, 'held'), (0x00270D68, 'failed'))
DEAD += _w('a fade runs only while its count is below its frames (0x001B74E8): there are frames, and one more is not 0',
           (0x001B74F4, 'failed'), (0x001B74F8, 'held'), (0x001B7500, 'held'))
DEAD += _w('the word is odd, just tested (0x0026F298, 0x00660BDC, 0x00660CA0), so it is not 0',
           (0x0026F2A4, 'held'), (0x00660BE8, 'held'), (0x00660CAC, 'held'))
DEAD += _w('0x002FF068 has just faulted with no copy (0x0026F878)', (0x0026F888, 'failed'), (0x0026F890, 'failed'), (0x0026F894, 'held'))


@test('startup_light_calc', sources=startup_run.SOURCES + ME)
def light_calc(c):
    cases = [(NORMAL, START + part(), None) for part in (fades, crowds, numbers, moves, entries, areas, alone, machine)]
    cases += [(NORMAL, START + ON + ops, stop) for ops, stop in STOPS]
    cases += [(NORMAL, START[:-1] + ON + ops, stop) for ops, stop in UNPORTED]
    startup_run.run(c, 'startup_light_calc', cases, dead=DEAD, start=START, functions=FUNCTIONS)


@test('startup_light_start', sources=startup_run.SOURCES + ME)
def light_start(c):
    """0x0026F4EC: a light set off for an effect at a place, over none, over each other effect, and over itself; from each state."""
    pairs = list(ON)
    for before in list(range(16)) + [0xFF]:
        for effect in range(16):
            pairs += [poke('l0', 8, 1, before), poke('l0', 0x40, 4, 0x55), poke('l0', 0xC, 4, 7), 'rqstart 0 %x ' % effect + FS(before, effect, -1.5)]
    states = list(ON)
    for state in (0, 1, 2, 3, 4):
        for v in ODD:
            states += [poke('l1', 0x10, 1, state), poke('l1', 8, 1, 3), 'rqstart 1 2 ' + FS(v, 1.0, v), 'rqc 2']
    states += ['rqstart 0 2 ' + FS(1, 2, 3), 'rqc 10', 'rqstart 0 3 ' + FS(4, 5, 6), 'rqc 40', 'rqstart 0 f 0 0 0', 'rqc 4', 'rqstart 0 2 0 0 0', 'rqc 80']
    # no such effect, over one and as the new one: the original reads past its table (FIX (A))
    odd = [(ON + [poke('l0', 8, 1, 0x10), 'rqstart 0 2 0 0 0'], 'ours@26f508'), (ON + [poke('l0', 8, 1, 0x80), 'rqstart 0 2 0 0 0'], 'ours@26f508'),
           (ON + [poke('l0', 8, 1, 6), 'rqstart 0 10 0 0 0'], 'ours@26f50c')]
    startup_run.run(c, 'startup_light_start', [(NORMAL, START + ops, None) for ops in (pairs, states)] + [(NORMAL, START + ops, stop) for ops, stop in odd],
                    start=START, functions=[(0x0026F4EC, 0x60)])
