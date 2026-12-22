"""The render task's calc (docs/render-task.md, "The calc") against the original in Unicorn: the faders' check and the
cameras' step, each camera set, both eyes' matrices and the two culling volumes compared bit for bit, up to the lights."""
import random
import struct

import startup_run
import test_layout_anim as anim

from check import test
from test_startup import H_ENTER_BASE, NORMAL, _w

ME = ['tests/differential/test_render_calc.py', 'tests/differential/test_startup.py'] + anim.ME
# The singleton at 0x0070A500 reads the effect system: made first, as startup_h_tasks does.
EFFECTS = ['run', 'eheap 200000', 'ehold', 'emake 1 1']
BASE = EFFECTS + H_ENTER_BASE[1:] + ['rm1c 1', 'fset', 'rstart', 'r70a']
# What the calc needs without the start's models, for the cases that end at a stop.
STOP_BASE = EFFECTS + ['rtask 400000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rcfg 40', 'rsing 0',
             'rm1c 1', 'fset', 'r70a', 'rcset']
FUNCTIONS = [
    (0x0014A5B8, 28), (0x0014B610, 344), (0x001312BC, 0x2FC), (0x003880E8, 364), (0x003E23A4, 80), (0x003E27CC, 824),
    (0x003E2B04, 868), (0x003E2E88, 308), (0x003FB1D0, 816), (0x004212DC, 188), (0x00421398, 184), (0x0048A2C4, 176),
    (0x0048E924, 408), (0x0049224C, 76), (0x00492298, 876), (0x00495670, 56), (0x004956A8, 56), (0x00498470, 164),
    (0x004A3B14, 20), (0x004A3BF8, 100), (0x004A7528, 28), (0x00520A8C, 188), (0x00539404, 20), (0x0053AB8C, 380),
    (0x0055A3B0, 24), (0x0055A3C8, 20), (0x0055A3DC, 156), (0x0055A52C, 180), (0x0055F1A8, 20), (0x00564688, 68),
    (0x0057D5C4, 108), (0x0057EEA8, 16), (0x0058FBCC, 28)]
BOOTS = 4   # how many boots the camera cases share
WAIVE = (
    _w('behind 0x004C8F04 or 0x001B9410, which are not ported: the calc stops at the first of each pair of calls. The scene\'s '
       'pair is reached only with bit 0 clear, and then the cameras\' step stops at 0x001315B8 or 0x0016AAAC before it',
       (0x0014B674, 'failed'), (0x0014B678, 'run'), (0x0014B67C, 'run'), (0x0014B680, 'run'), (0x0014B68C, 'failed'),
       (0x0014B690, 'run'), (0x0014B694, 'run'), (0x0014B698, 'run'), (0x0014B6A4, 'failed'), (0x0014B6A8, 'run'),
       (0x0014B6AC, 'run'), (0x0014B6B0, 'run')) +
    _w('the loops\' own bounds: two rows of three sets',
       *[(pc, 'failed') for pc in (0x00131380, 0x0013138C, 0x001313A8, 0x001313B0)]) +
    _w('the box is always of eight corners', (0x004212F8, 'held')) +
    _w('sead\'s run-time type: another thread making the type at the same moment', (0x0055A408, 'held')) +
    _w('sead\'s type check of the set copied to: there is one and it is a stereo set, as the start-up makes them',
       (0x0055A428, 'held'), (0x0055A440, 'failed'), (0x0055A444, 'run'), (0x0055A44C, 'held'), (0x0055A468, 'run'),
       (0x0055A540, 'failed'), (0x0055A570, 'held'),
       *[(pc, 'run') for a, b in ((0x0055A544, 0x0055A564), (0x0055A57C, 0x0055A5C4)) for pc in range(a, b + 4, 4)]))
F = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
FS = lambda *v: ' '.join(F(x) for x in v)
NAN, INF, NEG_INF, NEG_ZERO, DENORMAL = '7fc00000', '7f800000', 'ff800000', '80000000', '1'
# A console's settings: plain round lengths, in the unit the game's are in (+0x0C the screen's height, +0x04 how far off it is).
DEVICE = 'rcdev ' + FS(62.0, 289.0, 76.8, 46.08, 10.0, 5.0, 58.0, 47.0)


def view(r):
    """A turned and moved camera's view matrix, not quite a rotation."""
    return [r.uniform(-1, 1) if i % 4 < 3 else r.uniform(-40, 40) for i in range(12)]


def frustum(r):
    """A projection matrix of a frustum off its center."""
    n, f = r.uniform(0.1, 5), r.uniform(50, 2000)
    w, h = r.uniform(0.5, 3), r.uniform(0.5, 3)
    return [2 * n / w, 0, r.uniform(-.3, .3), 0, 0, 2 * n / h, r.uniform(-.3, .3), 0,
            0, 0, -f / (f - n), -f * n / (f - n), 0, 0, -1, 0]


def direct(k, r, m=None):
    """Set k using its direct camera and projection."""
    return ['rcw %x 194 ' % k + FS(*view(r)), 'rcw %x 288 ' % k + FS(*(m or frustum(r))), 'rcb %x 1f8 1' % k, 'rcw %x 2c8 3' % k]


# The six sets as the start leaves them, after another case in the same boot.
AFRESH = ['rcs %s %s %s' % (F(0.1), F(1000.0), F(2.0)), 'rcf 0 0', 'sl3d 0 0'] + [
    o for k in range(6) for o in ['rcw %x 2c8 0' % k, 'rcb %x 1f8 1' % k, 'rcb %x 27c 0' % k] +
    (['rcw %x 7f8 ' % k + FS(5.0, 1.0), 'rcw %x 804 ' % k + FS(1.0, 1000.0), 'rcb %x 800 0' % k] if k < 3 else [])] + ['rstart']


def camera_cases():
    r = random.Random(0x301)
    cases = []
    # As the start leaves the sets: the slider down, up, partway and turned off; then again on what the first step made.
    cases.append(['rcup 1', 'sl3d 3f800000 0', 'rcup 1', 'sl3d 3f000000 0', 'rcup 1', 'sl3d 3f800000 1', 'rcup 1'])
    cases.append([DEVICE, 'sl3d 3f333333 0', 'rcf 0 5a', 'rcup 1', 'rcf 1 ff', 'rcup 1', 'rcf 2 1', 'rcup 0', 'rcf 3 0', 'rcup 0'])
    # The depth the pictures meet at: below the least (0.1), at it, none, at and past the far distance; the strengths.
    for eyes in ('0', '1'):
        ops = [DEVICE, 'sl3d 3f800000 0', 'rcb 0 800 ' + eyes]
        for depth in (F(0.05), '3dcccccd', '3dccccce', F(-1.0), NAN, NEG_ZERO, F(20.0), F(999.0), F(1000.0), F(1500.0), F(1e6), INF):
            ops += ['rcw 0 7f8 ' + depth, 'rcup 1']
        cases.append(ops)
        ops = [DEVICE, 'sl3d 3f400000 0', 'rcb 0 800 ' + eyes]
        for strength in (F(0.0), F(0.5), F(1.0), NEG_ZERO, 'ffc00000', '3f7fffff'):
            ops += ['rcw 0 7fc ' + strength, 'rcup 1']
        ops += ['sl3d 3f800000 1', 'rcup 1']   # the slider turned off
        cases.append(ops)
        # Direct cameras and projections, and the near and far distances of the inverse projection.
        for _ in range(4):
            ops = [DEVICE, 'sl3d %s 0' % F(r.random()), 'rcf 1 0']
            for k in range(3):
                ops += direct(k, r) + ['rcb %x 800 %s' % (k, eyes), 'rcw %x 7f8 ' % k + FS(r.uniform(.2, 60), r.random()),
                                       'rcw %x 804 ' % k + FS(r.uniform(.1, 5), r.uniform(100, 3000))]
            for k in range(3, 6):
                ops += direct(k, r, [r.uniform(-3, 3) for _ in range(16)])
            cases.append(ops + ['rcup 1', 'rcf 0 0', 'rcup 1'])
        # A view with no inverse, one with a NaN, and a projection of zeros.
        cases.append([DEVICE, 'rcf 1 0', 'rcb 0 800 ' + eyes] + direct(0, r) + ['rcw 0 194 %s %s' % (NAN, F(1.0)), 'rcup 1'])
        cases.append([DEVICE, 'rcf 1 0', 'rcb 0 800 ' + eyes] + direct(0, r, [0.0] * 16) + ['rcup 1'])
        # The console's settings each at 0, and all of them odd.
        for i in range(5):
            v = [62.0, 289.0, 76.8, 46.08, 10.0, 5.0, 58.0, 47.0]
            v[i] = 0.0
            cases.append(['rcdev ' + FS(*v), 'sl3d 3f800000 0', 'rcb 0 800 ' + eyes, 'rcup 1'])
        cases.append(['rcdev ' + FS(62.0, -289.0, 76.8, 46.08, 10.0, 5.0, 58.0, 47.0), 'sl3d 3f800000 0', 'rcb 0 800 ' + eyes, 'rcup 1'])
    # A screen so near, and pictures that meet so far off, that the far distance would come before the near one.
    cases.append(['rcdev ' + FS(62.0, 1.0, 76.8, 46.08, 10.0, 5.0, 58.0, 47.0), 'sl3d 3f800000 0', 'rcb 0 800 1'] +
                 [o for depth in (1500.0, 3000.0) for o in ('rcw 0 7f8 ' + F(depth), 'rcup 1')])
    # Each camera with each projection, and the pivots of a direct projection.
    for flags in range(4):
        ops = [DEVICE, 'rcf 1 0', 'rcup 1']
        for k in range(6):
            ops += direct(k, r) + ['rcw %x 2c8 %x' % (k, flags)]
        cases.append(ops + ['rcup 1'])
    ops = [DEVICE, 'rcf 1 0']
    for pivot in range(7):
        ops += direct(4, r) + ['rcb 4 27c %x' % pivot, 'rcup 1']
    cases.append(ops)
    # A projection with no inverse gives the identity; one with a NaN; one so small its determinant is flushed to 0.
    for m in (FS(*[0.0] * 16), FS(*[1.0] * 16), ' '.join([NAN] + [F(1.0)] * 15), FS(*[1e-12] * 5 + [2e-12] * 11),
              ' '.join([DENORMAL] * 16), ' '.join([INF] + [F(1.0)] * 15)):
        cases.append([DEVICE, 'rcf 1 0'] + direct(3, r) + ['rcw 3 288 ' + m, 'rcup 1'])
    # The volumes: their distances and how far back the second one is.
    for a, b, c in ((F(0.1), F(1000.0), F(0.0)), (F(1.0), F(1.0), F(-3.0)), (F(0.0), F(10.0), F(2.0)), (NAN, F(10.0), F(2.0)),
                    (F(2.0), INF, NAN), (F(-1.0), F(5.0), F(100.0))):
        cases.append([DEVICE, 'sl3d 3f800000 0', 'rcs %s %s %s' % (a, b, c), 'rcup 1'])
    return cases


def calc_cases():
    counters = 'rcnt 3 0 1 0 0 7 1 1 ff 2 1 fffffffe 1 7fffffff'
    none, leave = 'rcov 0 0 0', 'rcgo 27'
    cases = []
    # What covers the screen: a fader half way or more, one of the mosaics waiting (state 2).
    ops = []
    for i in range(15):
        for v, s in (('3effffff', 0), ('3f000000', 0), ('3f800000', 1), ('bf800000', 3), (NAN, 0), ('ffc00000', 0), ('0', 1),
                     ('0', 2), ('0', 3)):
            ops += ['rcov %x %s %x' % (i, v, s), leave]
        ops.append('rcov %x 0 0' % i)
    cases.append((ops, None))
    # The list's entries: each half's bit, an entry that does not count, one finished taken off from each place.
    for entries in (['0 1 3 0'], ['0 1 1 0', '0 1 2 0'], ['0 1 1 0', '0 0 2 0'], ['1 1 3 0', '0 1 fc 0'], ['0 1 2 1'],
                    ['0 1 1 1', '0 1 2 0', '0 ffff 0 0'], ['0 1 1 0', '0 1 2 1', '0 1 3 0'], ['0 1 0 0', '0 1 0 0', '0 1 3 1'],
                    ['0 1 3 1', '0 1 3 1', '8000 1 3 1']):
        cases.append((['rcent ' + e for e in entries] + [leave, leave], None))
    cases.append((['rcent 0 1 3 0', 'fslist 0', leave, 'fslist ffffffff', leave], None))
    cases.append((['fslist 1', leave], None))   # a count with nothing in the list
    # The counters: running, at their end, wrapped, held, none to count to.
    cases.append(([counters] + [leave] * 4 + ['rcnt 3 1 1 0 1 0 1 0 1 0 1 0 1 0', leave, 'rcnt 0 0 1 0 1 0 1 0 1 0 1 0 1 0', leave,
                   'rcnt ffffffff 0 1 0 1 0 1 0 1 0 1 0 1 0', leave], None))
    # Each part left out by its bit, and where each stops that has no port.
    cover = 'rcov 3 3f800000 0'
    cases += [([cover, 'rcgo 21'], None), ([cover, 'rcgo 0'], 'notported@16aaac'), ([cover, 'rcgo 1'], None), ([cover, 'rcgo 26'], 'notported@16aaac'),
              (['rcgo 0'], 'notported@1315b8'), (['rcf 2 0', 'rcgo 0'], 'notported@16aaac'), (['rcgo 1'], 'notported@4c8f04'),
              (['rcgo 5'], 'notported@4ab57c'), (['rcgo 7'], None), (['rcgo 3'], 'notported@4c8f04')]
    # A strength outside 0 to 1 panics, whichever way the eyes are made.
    cases += [([cover, 'rcb 0 800 %x' % eyes, 'rcw 0 7fc ' + v, 'rcgo 0'], stop) for eyes, stop in enumerate(('fault@3e2810', 'fault@3e2b4c'))
              for v in (F(1.5), F(-0.5), NAN, '3f800001', '80800000')]
    cases += [(['rcnone 0', 'rcgo 0'], 'fault@520a9c'), (['fsnone 3', 'rcgo 0'], 'fault@520aa0'), (['rcnone 1', 'rcgo 0'], 'fault@4a7530'),
              (['rcnone 2', 'rcgo 0'], 'fault@4a3b14'), ([cover, 'rcnone 4', 'rcgo 0'], 'fault@131308'),
              ([cover, 'rcnone 3', 'rcgo 0'], 'fault@131328'), ([cover, 'rcnone 5', 'rcgo 21'], 'fault@14b6e8')]
    return cases


def interface_case():
    """The interface's late step (0x0012ED94), made unless bit 5 is set: a node of its own list brought in, its state after each."""
    look = 'ranim pause 0'
    ops = anim.base(anim.GAME)
    return ops[:1] + EFFECTS[1:] + ops[1:] + ['ranim ui'] + anim.hold(anim.GAME, anim.BTN, 'OnOff', 'Loop') + \
        anim.hold(anim.GAME, anim.BTN, 'Loop') + anim.node(anim.NODE, 3, 3) + [
            anim.ranim('nset', 3, 0x68, 0x10), anim.ranim('list', 3), 'fset', 'r70a', 'rcset', 'rcov 3 3f800000 0',
            anim.go(3, anim.IN), 'rcgo 1', look, 'rcgo 1', look, 'rcgo 21', look, 'rcgo 1', look]


@test('startup_render_calc', sources=startup_run.SOURCES + ME)
def render_calc(c):
    cameras = camera_cases()
    cases = [(NORMAL, BASE + [o for ops in cameras[i::BOOTS] for o in ops + AFRESH], None) for i in range(BOOTS)]
    runs = [ops for ops, stop in calc_cases() if stop is None]
    cases.append((NORMAL, STOP_BASE + [o for ops in runs for o in ops + ['rcent', 'rcov 3 0 0', 'rcf 0 0']], None))
    cases += [(NORMAL, STOP_BASE + ops, stop) for ops, stop in calc_cases() if stop is not None]
    cases.append((NORMAL, interface_case(), None))
    startup_run.run(c, 'startup_render_calc', cases, waive=WAIVE, functions=FUNCTIONS)
