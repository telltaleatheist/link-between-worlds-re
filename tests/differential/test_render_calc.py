"""The render task's calc (docs/render-task.md, "The calc") against the original in Unicorn: the faders' check and the
cameras' step, each camera set, both eyes' matrices and the two views compared bit for bit, up to the lights."""
import math
import random
import struct

import startup_romfs
import startup_run
import test_layout_anim as anim
import test_model_cull as cull

from check import test
from test_bch_file import full
from test_startup import H_ENTER_BASE, NORMAL, _w

ME = ['tests/differential/test_render_calc.py', 'tests/differential/test_startup.py'] + anim.ME + cull.ME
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
    _w('the shadows\' and the views\' steps: reached only with bit 0 clear, and then the cameras\' step stops before them, its '
       'singletons not made here. startup_calc_input runs them after the whole start, in the game\'s own first scene',
       (0x0014B68C, 'failed'), (0x0014B690, 'run'), (0x0014B694, 'run'), (0x0014B698, 'run'), (0x0014B6A4, 'failed'), (0x0014B6A8, 'run'),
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
    cases += [([cover, 'rcgo 21'], None), ([cover, 'rcgo 0'], 'fault@16aad0'), ([cover, 'rcgo 1'], None), ([cover, 'rcgo 26'], 'fault@16aad0'),
              (['rcgo 0'], 'fault@232d48'), (['rcf 2 0', 'rcgo 0'], 'fault@16aad0'), (['rcgo 1'], 'fault@4ab594'),
              (['rcgo 5'], 'fault@4ab594'), (['rcgo 7'], None), (['rcgo 3'], None)]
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


# All that is drawn: the singletons the render task's prepare makes, in its order, and the parts with no port answered.
DRAW_BASE = BASE + ['rhold', 'rcam', 'rasset', 'rlight', 'rcwire']
DRAW_FUNCTIONS = [
    (0x001312BC, 0xED8), (0x0016AAAC, 0x45C), (0x00232D34, 0x1FC), (0x00233828, 0x4C), (0x00503F50, 0x240), (0x002709CC, 0x60),
    (0x00270954, 0x74), (0x0016D47C, 0x30C), (0x0016D7B8, 0x1E8), (0x0016D37C, 0xE8), (0x0051E940, 0x24), (0x005569BC, 0x18),
    (0x00556A04, 0x28), (0x00522E00, 0x1C), (0x0051E6AC, 0x24), (0x0051E918, 0x14)]
SHOWN = ['rcp f34 1 1', 'rcp f39 4 ff000000', 'rcp f1c 4 0']
# What one part of a boot leaves set, put back before the next.
CALM = ['rcf 0 0', 'rcp e25 1 0', 'rcp s2c1a 1 1', 'rclink 0', 'rcmode 0 0 0', 'rcf74 0 0', 'rcscene 0', 'rcs %s %s %s' % (F(0.1), F(1000.0), F(2.0)),
        'rcw 0 7f8 ' + FS(5.0, 1.0), 'rcw 0 804 ' + FS(1.0, 1000.0)]
DRAW_DEAD = (
    _w('dead: 0x00232D34 answers 1 whenever the camera moved (0x00232F28), so the fourth copy of the instances\' loop, for no answer '
       'and a moved camera, is never entered', (0x00131D54, 'held'), *[(pc, 'run') for pc in range(0x00131EB4, 0x0013200C, 4)]) +
    _w('the loops\' own bounds: two rows of three sets, the instances\' count tested before each is read, two filters',
       *[(pc, 'failed') for pc in (0x00131380, 0x0013138C, 0x001313A8, 0x001313B0, 0x0013160C, 0x00131618, 0x00131634, 0x0013163C,
                                   0x00131BE0, 0x00131BE4, 0x00131C1C, 0x002709F8)] + [(0x00131BE8, 'held')]) +
    _w('the loops\' own bounds: an index is tested against its count before the entry is read',
       *[(pc, 'failed') for pc in (0x001319D8, 0x001319DC, 0x00131D9C, 0x00131DA0, 0x0016AB28, 0x0016AB30, 0x0016AB80, 0x0016AB90, 0x0016ABD0,
                                   0x0016ABD8, 0x0016AC00, 0x0016AC08, 0x0016ADA8, 0x00232E38, 0x00232E3C, 0x00232E44, 0x00232EF0,
                                   0x00232EF4, 0x00232EFC, 0x00504010, 0x00504018, 0x0050402C, 0x00504034, 0x0050404C, 0x00504054,
                                   0x00270A10)],
       *[(pc, 'held') for pc in (0x001319E0, 0x00131DA4, 0x0016AB94, 0x0016ABD4, 0x0016ADAC, 0x00232E48, 0x00232F00, 0x00504014,
                                 0x00504030, 0x00504050)]) +
    _w('dead: a slot is taken off the list once, and the count is above its index', (0x00131C20, 'held'), (0x00131C40, 'held'),
       *[(pc, kind) for a in (0x00131A50, 0x00131DD8) for pc, kind in ((a, 'failed'), (a + 4, 'held'), (a + 0x24, 'held'))]) +
    _w('dead: 0x0016AB40 has just marked every color set', (0x0016AC54, 'held')) +
    _w('dead: the lock is at +0xB8CC of the singleton, so its address is never null',
       *[(pc, 'failed') for pc in (0x00232E14, 0x00232E18, 0x00232E60, 0x00232E64)]) +
    _w('dead: a fade steps only while its count is below its end, so neither is 0 after it', (0x0050409C, 'failed'), (0x005040A0, 'held'),
       (0x005040AC, 'held'), (0x0016D4B4, 'failed'), (0x0016D4BC, 'held')) +
    _w('dead: the guard of a run-time static answers 0 only when another thread set it up meanwhile; one thread runs here',
       (0x0016D7D0, 'held')))


def at(x, y, z):
    """The first set's camera, unturned, so that the point 30 behind it is (x, y, z)."""
    v = [1, 0, 0, -x, 0, 1, 0, -y, 0, 0, 1, 30.0 - z]
    return ['rcw 0 194 ' + FS(*v), 'rcw 0 2c8 1']


def far():
    return 'rcp s29e8 4 ' + F(1000.0)


def moves():
    """How far the camera moved: not at all, each side of 0.12 and 0.5, and a NaN; the byte that says one was drawn before."""
    ops = at(1.0, 2.0, 3.0) + ['rcall 0', 'rcall 0', 'rcall 0']
    x = 1.0
    for d in (0.05, 0.119, 0.121, 0.3, 0.499, 0.501, 2.0):
        for sign in (1, -1):
            x += d * sign
            ops += at(x, 2.0, 3.0) + ['rcall 0']
    ops += at(0.0, 0.0, 0.0) + ['rcall 0', 'rcp s29e8 4 3df5c28f', 'rcall 0', 'rcp s29ec 4 3f000000', 'rcall 0', 'rcp s29f0 4 3f000001', 'rcall 0',
                                'rcp s29f0 4 ' + NAN, 'rcall 0', 'rcp s2c1b 1 0', 'rcall 0', 'rcall 0', 'rcp s2c1b 1 80', 'rcall 0',
                                'rcp s2c1a 1 0', 'rcall 0', 'rcp s2c1a 1 7', 'rcs %s %s %s' % (F(0.5), F(300.0), F(4.0)), 'rcall 0',
                                'rcf 2 0', 'rcall 0', 'rcf 0 1', 'rcall 1', 'rcall 0', 'rcf 1 0', 'rcall 0', 'rcf 3 0', 'rcall 0', 'rcf 1 0', 'rcall 1']
    return ops


def halves():
    """The culling singleton's halves: which was given last, and whether the other has been handed over."""
    ops = at(1.0, 2.0, 3.0) + ['rcall 0']
    for a, b in ((1, 2), (2, 1), (5, 5), (0xFFFFFFFF, 1)):
        for given in range(4):
            for k in (0x10, 0x5C2C):
                ops += ['rcp h%x 1 %x' % (k + 0x7C, given & 1), 'rcp h%x 1 %x' % (k + 0x1608, given >> 1)]
            ops += ['rcp h5c28 4 %x' % a, 'rcp hb844 4 %x' % b, 'rcall 0', 'rcall 0', far(), 'rcall 0']
    # entries taken by no instance and by one: each loses it
    return ops + ['rcp h90 4 2', 'rcp h5cac 4 3', far(), 'rcall 0', 'rcp h8c 1 1', 'rcp h1618 1 1', 'rcp h5ca8 1 1', 'rcp h7234 1 1', 'rcall 0', 'rcall 0']


def pools():
    """The instances (the singletons' own three, and one of a game's model with culling trees): shown and hidden, taken down, with a shadow slot or none, each kind of shadow, seen and not."""
    ready = ['rcp h8c 1 1', 'rcp h1618 1 1', 'rcp h5ca8 1 1', 'rcp h7234 1 1']
    # only the model with trees can have a slot of the first kind
    inst = lambda slot, flags, solid=(1, 1, 1, 1): ['rcinst %d %s %x %s' % (k, slot, flags if k == 4 else flags & ~cull.SLOT, F(float(s)))
                                                   for k, s in zip((0, 1, 2, 4), solid)]
    # everything near 0, 0, 0 is about 30 before the camera
    ops = inst(0, 0x4080003F) + at(1.0, 2.0, 60.0) + ['rcall 0'] + ['rcshow %d 1' % k for k in range(5)] + ['rcall 0']
    for shadow in ('0', '7', 'ffffffff'):
        for flags in (0x4000003E, 0x4200003F, 0x4400003E, 0x4600003F, 0x4200103E, 0x4400103F):
            for solid in ((1, 1, 1, 1), (0, 0, 0, 0), (1, 0, 1, 1)):
                ops += inst(shadow, flags, solid) + ready + ['rcall 0', far(), 'rcall 0', 'rcp h8c 1 0', 'rcp h5ca8 1 0', 'rcall 0']
    ops += ['rclist 0 0', 'rcall 0', 'rclist 1 0', 'rclist 2 0', 'rcall 0', 'rcp s1874 4 2', 'rcall 0', far(), 'rcall 0', 'rcp s1874 4 0', 'rcall 0', 'rcp s1874 4 200'] + ready + ['rcall 0', 'rcp s1874 4 1'] + ready + ['rcall 0', 'rcp s1874 4 200']
    # the game paused, which leaves the instances' poses as they are, in each of the three loops; the volume handed over
    # from either half, which the calc asks for only with the camera still
    for paused, flags in ((1, 0x4600003E), (0, 0x4600003E), (1, 0x4000003E), (0, 0x4000003E)):
        ops += inst(0, flags) + ['rcf 0 %x' % paused] + \
            ready + ['rcall 0', 'rcall 0', far(), 'rcall 0', 'rcp h8c 1 0', 'rcp h5ca8 1 0', 'rcall 0'] + ready + ['rcall 0']
    for half in (0, 1):
        for still in (0, 1):
            ops += ['rcp hb848 1 %x' % half, 'rcp hb904 1 %x' % still, 'rchand']
    # hidden, and taken down with their slot marked or not, from each place in the list
    hide = [['rcshow 0 0'], ['rcshow 2 0', 'rcshow 1 0'], ['rcslot 0 0'], ['rcslot 1 1', 'rcshow 2 0'], ['rcshow 0 0', 'rcshow 1 0', 'rcshow 2 0', 'rcshow 3 0', 'rcshow 4 0'], ['rcslot 4 1', 'rcshow 1 0']]
    for before in ([], ready, [far()], ['rcp h8c 1 0', 'rcp h5ca8 1 0']):
        for h in hide:
            ops += h + before + ['rcall 0'] + inst(0, 0x4200003E) + ['rcshow %d 1' % k for k in range(5)]
    return ops


def color(i, which, own, dirty=0, lit=1, c=(1.0, 0.5, 0.25, 0.0), center=(1.0, 2.0, 3.0)):
    return 'rcsc %x %x %x %x %x ' % (i, which, own, dirty, lit) + FS(*center) + ' ' + ' '.join(v if isinstance(v, str) else F(v) for v in c)


def lights():
    on = ['rcp lfa7 1 0', 'rcp lfa8 1 0', 'rcscene 1', 'rcf74 2 0', 'rcp lfa6 1 1']
    ops = ['rcf74 0 0', 'rcnum', 'rcf74 1 0', 'rcnum', 'rcf74 2 7', 'rcnum', 'rcf74 0 0']
    ops += at(1.0, 2.0, 3.0) + ['rcall 0', 'rcscene 1', 'rcall 1', 'rcp lfa8 1 0', 'rcall 1', 'rcp lfa7 1 0', 'rcall 1', 'rcf74 1 0', 'rcscene 0', 'rcall 1']
    ops += on + [color(0, 1, 0), 'rcrow 0 0', 'rcrow 0 7', 'rcrow 5 3', 'rcrow 32 1', 'rcall 1', 'rcp lf78 4 9', 'rcall 0']
    for first, second in ((1, 1), (1, 0), (0, 1), (0, 0)):   # which of the two lights are on: the places after them
        ops += ['rcp c0 1 %x' % first, 'rcp c1 1 %x' % second, 'rcall 1']
    # the game paused: the lights not stepped; each light's byte; the entries
    ops += ['rcf 0 1', 'rcall 1', 'rcf 0 0', 'rcp k0 1 0', 'rcall 1', 'rcp k1 1 0', 'rcall 1', 'rcp k0 1 80', 'rcall 1', 'rcents 1', 'rcall 1', 'rcents 8', 'rcall 1', 'rcf 0 1', 'rcall 1', 'rcf 0 0', 'rcents ffffffff', 'rcall 1', 'rcents 0']
    # the sets: with a color of their own, of every kind of number; one with no light given; which lists mark their row
    ops += [color(1, 1, 1), color(2, 2, 0xFF, 1, 0), color(0x32, 4, 1, 0, 1, (1.001, -1.0, 2.0, 1e10)),
            color(3, 4, 1, 1, 1, (NAN, INF, NEG_INF, 0.999)), color(4, 4, 0), color(5, 3, 0x80), color(6, 0, 1), 'rcall 1', 'rcall 0',
            'rcp lfa4 1 0', color(7, 4, 0), color(8, 4, 0, 1), color(9, 1, 0), 'rcall 1', 'rcall 1']
    # the light's way along the camera: the set in use, and Link's states that leave it
    ops += ['rclink 1 3f800000 0']
    for t in range(3):
        r = random.Random(t)
        ops += ['rcw 0 194 ' + FS(*view(r)), 'rcall 1']
        for n in (0, 4, 0x32, 0x33, 0xFFFFFFFF):
            ops += ['rcf74 2 %x' % n, 'rcall 1']
    ops += ['rcf74 1 0', 'rcall 1', 'rcf74 2 0']
    for scale, state in (('3f800000', 0x66), ('3f800000', 0x67), ('3f800000', 0x68), ('3f800000', 0x69), ('3f800000', 0x6A), ('3f800000', 0x6B),
                         ('3f800000', 0xFF67), ('3f800001', 0), ('0', 0), (NAN, 0)):
        ops += ['rcw 0 19c ' + F(state / 100.0), 'rclink 1 %s %x' % (scale, state), 'rcall 1']
    return ops


def environments():
    """The camera holder's entries: off, on, fading over their steps, their bytes changed; the projection changed in each word."""
    ops = at(1.0, 2.0, 3.0) + ['rcall 0', 'rcall 0']
    e = lambda i, env, to, n, of, step, on, b, w, v=2.0: 'rcentry %x %x %s %x %x %s %x %x %x ff %x 12 fe %s' % (
        i, env, F(to), n, of, step if isinstance(step, str) else F(step), on, b, w, 0x10 + i, F(v))
    ops += [e(0, 0, 1.0, 0, 0, 0.5, 0, 1, 1), 'rcall 0', e(0, 0, 1.0, 0, 0, 0.5, 1, 1, 0), 'rcall 0', 'rcall 0']
    ops += [e(0, 1, 5.0, 0, 4, 0.25, 1, 1, 0), e(1, 2, -5.0, 2, 3, 0.4, 0x80, 0, 0), e(2, 3, 9.0, 0, 1, 1.0, 1, 0, 0), e(3, 0, 9.0, 7, 7, 1.0, 1, 1, 0),
            e(4, 1, 3.0, 0, 9, 3.0, 1, 0, 0), e(5, 3, 3.0, 0, 9, NAN, 1, 0, 0), e(6, 2, 3.0, 1, 0xFFFFFFFF, 0.9, 1, 0, 1),
            e(7, 2, 3.0, 5, 9, 0.2, 0, 1, 1)]
    ops += ['rcfogof %x %x %s' % (i, i % 5, FS(2.0 + i, 40.0 * i)) for i in range(8)] + ['rcall 0', 'rcfog'] * 6
    # the words of the inverse projection looked at, by the near and far distances it is of, and the view's scale
    for w in ((1.0, 1000.0), (1.0, 900.0), (2.0, 900.0), (2.0, 900.0)):
        ops += ['rcw 0 804 ' + FS(*w), 'rcall 0', 'rcall 0', 'rcfog']
    for word in ('n3c', 'n40', 'n4c', 'n50'):
        ops += ['rcw 0 804 ' + FS(1.0, 1000.0), 'rcall 0', 'rcall 0', 'rcp %s 4 ' % word + F(0.25), 'rcall 0', 'rcall 0']
    ops += ['rcw 0 804 %s %s' % (NAN, F(900.0)), 'rcall 0', 'rcall 0']
    return ops


def filters():
    ops = at(1.0, 2.0, 3.0)
    ops += ['rcall 0', 'rcp f34 1 1', 'rcp f39 4 ff000000', 'rcall 0', 'rcp e25 1 1', 'rcall 0', 'rcp e25 1 0', 'rcall 0', 'rcp f34 1 0', 'rcall 0', 'rcp f34 1 80', 'rcall 0']
    # the color's steps: to each byte up and down, a step that is not a share, a count past its end
    for word, to, n, of, step in (('0', 'ffffffff', 0, 4, 0.25), ('80402010', '10204080', 0, 3, 0.4), ('ff00ff01', '00ff00ff', 0, 1, 1.0),
                                  ('80808080', '1', 3, 0xFFFFFFFF, 3.0), ('12345678', 'fedcba98', 0, 6, NAN), ('12345678', 'fedcba98', 0, 6, 3.0), ('ff', 'ff', 0xFFFFFFFE, 0xFFFFFFFF, 0.1)):
        ops += ['rcp f39 4 ' + word, 'rcp f10 4 ' + to, 'rcp f18 4 %x' % n, 'rcp f1c 4 %x' % of,
                'rcp f20 4 ' + (step if isinstance(step, str) else F(step))] + ['rcall 0'] * 4
    ops += ['rcp f39 4 ff804020', 'rcp f1c 4 0', 'rcp f18 4 0', 'rcp f34 1 1']
    # the fog's size by the field of view and the depth, below 1 and above, and a NaN
    for on in (0, 1):
        ops += ['rcp f37 1 %x' % on]
        for fovy, depth in ((0.6, 5.0), (1.2, 20.0), (0.3, 1.0), (0.6, 900.0), (NAN, 5.0), (0.6, 0.2)):
            ops += ['rcw 0 104 ' + (fovy if isinstance(fovy, str) else F(fovy)), 'rcw 0 7f8 ' + F(depth), 'rcall 0']
    # the direct projection read as if it were a perspective
    r = random.Random(7)
    for _ in range(3):
        ops += direct(0, r) + ['rcall 0']
    ops += at(1.0, 2.0, 3.0) + ['rcw 0 104 ' + F(0.7), 'rcw 0 7f8 ' + F(12.0), 'rcall 0']
    # the scroll: the camera moved each way along both, further than its bound and not, and the places wrapped
    ops += ['rcp f36 1 1', 'rcall 0', 'rcp f37 1 0', 'rcp x8 4 ' + F(0.5), 'rcp xc 4 ' + F(-0.25)]
    for mode in ('0 0 0', '1 0 0', '1 ffffffff 1', '1 5 1', '1 5 2', '1 5 3', '1 80000000 3', '1 7fffffff 2'):
        ops += ['rcmode ' + mode]
        for x, z in ((1.2, 3.0), (1.0, 3.3), (9.0, 30.0), (-9.0, -30.0), (-9.0, -30.0)):
            ops += at(x, 2.0, z) + ['rcall 0']
    for v in ('40a00000', '40a00001', 'c0a00000', 'c0a00001', '40c00000', 'c0c00000', NAN, 'ffc00000', INF, NEG_INF, F(4.999), F(-4.999)):
        ops += ['rcp g%s 4 %s' % (k, v) for k in ('f8', 'fc', '110', '114')] + ['rcall 0']
    # places that land on 5 and -5 themselves with the picture's own drift, the camera still: neither is wrapped
    ops += ['rcp x%x 4 %s' % (0x10 + 4 * i, F(d)) for i, d in enumerate((0.0015, 0.0003, -0.0001, 0.0005))] + ['rcall 0']
    for places in (('409ff3b6', '409ffd8b', '40a000d2', '409ffbe7'), ('c0a00c4a', 'c0a00275', 'c09fff2e', 'c0a00419')):
        ops += ['rcp g%s 4 %s' % (k, v) for k, v in zip(('f8', 'fc', '110', '114'), places)] + ['rcall 0', 'rcall 0']
    ops += ['rcp f28 4 ' + NAN, 'rcp f30 4 ' + NAN, 'rcall 0', 'rcall 0']
    # more filters, and the first one's color taken away while the next one's comes
    ops += ['rcp f36 1 0', 'rcfil 14 1', 'rcall 0', 'rcfil 18 1', 'rcall 0', 'rcfil 14 0', 'rcall 0', 'rcfil 18 0', 'rcp p5c 1 1',
            'rcp f35 1 0', 'rcall 0', 'rcp f10 4 ff102030', 'rcp f39 4 ff102030', 'rcp f1c 4 5', 'rcp f18 4 4', 'rcp f35 1 1', 'rcall 0', 'rcp f35 1 1', 'rcp f34 1 0', 'rcall 0'] + ['rcall 0'] * 3
    ops += ['rcfil 1c 1', 'rcp f18 4 1e', 'rcp f39 4 ff102030', 'rcp f35 1 1', 'rcall 0', 'rcp p5c 1 0'] + ['rcall 0'] * 3
    return ops


def animated():
    """Filters with an animator: a material animation playing, whose materials are marked, a skeletal one, and one of a
    cutscene's that shows and hides meshes (kind 2); the material one with its kind changed marks nothing."""
    return ['rfset Environment/PEHildaFilter.bch 0'] + SHOWN + ['rcplay 0', 'rcall 0'] + \
        [o for kind in (2, 0, 1) for o in ('rcp g0 2 0', 'rcp a5 1 %x' % kind, 'rcall 0')] + [ 'rfset Environment/TitleLogo.bch 0'] + \
        SHOWN + [o for i in range(3) for o in ('rcplay %d' % i, 'rcall 0')] + \
        ['rfset Demo/Demo7.bch 0'] + SHOWN + ['rcplay 23', 'rcall 0', 'rcplay 30', 'rcall 0']


def seen(slot):
    """The last instance made, its slot of the kind `slot`, as the game's own camera goes by: in view, across each side and
    out of it, then turned about it; each step once with the camera moved, which culls it at once, and once with the camera
    still, which only places it."""
    ready = ['rcp h8c 1 1', 'rcp h1618 1 1', 'rcp h5ca8 1 1', 'rcp h7234 1 1']
    ops = ['rcshow 4 1', 'rcinst 4 0 %x 3f800000' % (slot | 0x3E)]
    eye = lambda x, y, z: at(x, y, z + 30.0)   # the camera there, looking the way z falls; the model's place is 0, 0, 0
    places = [eye(0, 0, z) for z in (30, 12, 5, 2, 0.5, -3)] + [eye(side * x, 0, 30) for x in range(16, 38, 2) for side in (1, -1)]
    places += [eye(0, side * y, 30) for y in range(2, 23) for side in (1, -1)]
    for near in (3, 6):   # close by, where the edges cut through the model
        places += [eye(near * k, 0, near) for k in (-1, -0.7, -0.4, 0.4, 0.7, 1)] + [eye(0, near * k, near) for k in (-0.6, -0.4, -0.2, 0.2, 0.4, 0.6)]
    r = random.Random(0x333)
    for _ in range(12):
        places.append(['rcw 0 194 ' + FS(*[v / 8 if i % 4 == 3 else v for i, v in enumerate(view(r))]), 'rcw 0 2c8 1'])
    for place in places:
        ops += place + ready + [far(), 'rcall 0', 'rcall 0']
    return ops


def beside(slot):
    """That instance with the camera moved and then still: the calc hands a half over, the Culling thread works on it while the main
    thread sleeps, and the next calc draws from it."""
    ops = ['rcshow 4 1', 'rcinst 4 0 %x 3f800000' % (slot | 0x3E), far()] + ['rcp %s 1 1' % half for half in ('h8c', 'h1618', 'h5ca8', 'h7234')]
    for x, y, z in ((0, 0, 30), (22, 0, 30), (60, 0, 30), (0, -14, 30), (3, 0, 3), (0, 1.8, 3), (0, 0, -3)):
        ops += at(x, y, z + 30.0) + ['rcall 0', 'rcall 0', 'rcall 0', 'rsleep 200000', 'rcall 0', 'rsleep 200000', 'rcall 0']
    return ops


WATER, SAND = (['brec 2 ' + archive] + full(model, dev='a2') for archive, model in (
    ('DungeonWater2.szs', cull.WATER_FILE), ('DungeonSand1.szs', cull.SAND_FILE)))
# WaterFlowB1Ea's meshes with their trees, drawn once and twice (type 0), and by the sphere round it; Quicksand's, by its bones
SEEN = [WATER + [cull.T1, 'rcon'] + pools() + CALM + seen(cull.SLOT), WATER + [cull.T0, 'rcon'] + seen(cull.SLOT) + seen(cull.SHADOW),
        SAND + [cull.T1, 'rcon'] + seen(cull.SLOT)]
# the same with the camera still and the Culling thread at work
SEEN += [WATER + [cull.T1, 'rcon'] + beside(cull.SLOT), WATER + [cull.T1, 'rcon'] + beside(cull.SHADOW), SAND + [cull.T1, 'rcon'] + beside(cull.SLOT)]


FOG_FUNCTIONS = [(0x00504804, 744), (0x0049EE1C, 104), (0x00564B90, 0x84), (0x003FBEE8, 0x3E8), (0x003CC288, 0x2A8)]
FOG_DEAD = (
    _w('dead: both callers ask for how far the plane is', (0x0049EE74, 'failed')) +
    _w('a shape past the five leaves the array as the stack had it, which is not the same twice (FIX (A), docs/fixes.md)', (0x003FBF20, 'failed'),
       (0x003FBF24, 'run')) +
    _w('not instructions: where each shape\'s loop is', *[(pc, 'run') for pc in range(0x003FBF28, 0x003FBF3C, 4)]))
FOG_FOLDER = 'World/Environment/Fog/'


def eye(near, far):
    """The four numbers a fog reads of the inverse of a perspective between these distances."""
    return 0.0, -1.0, 1 / far - 1 / near, 1 / far


def made_fogs():
    """0x00564B90 alone, on made-up fogs: each shape over ordinary places; no length and the wrong way round; what overflows a word's
    bits both ways; the light buffers' own depths; numbers that are none."""
    fog = lambda n, shape, start, end, density, m, a=0.0, z=1.0, flag=0, color='1 2 3': 'rcfogs %x %x %x %s %s' % (
        n, shape, flag, color, ' '.join(v if isinstance(v, str) else F(v) for v in (start, end, density, a, z, *m)))
    ops = [fog(i & 3, shape, start, end, density, eye(near, far), flag=flag, color=color) for i, (shape, (start, end, density), (near, far), flag, color) in enumerate(
        (shape, place, planes, flag, color) for shape in range(5)
        for place, flag, color in (((26.0, 35.0, 1.0), 0, 'ff 0 80'), ((3.0, 900.0, 2.5), 1, '0 ff 1'), ((0.0, 100.0, 0.3), 0xFE, '7f 80 81'), ((-5.0, 40.0, 7.0), 0xFF, '0 0 0'))
        for planes in ((1.0, 1000.0), (0.2, 50.0), (20.0, 40.0)))]
    for shape in range(5):
        for start, end in ((30.0, 30.0), (40.0, 20.0), (0.0, 0.0), (5000.0, 6000.0), (30.0, 30.000002), (-20.0, -10.0)):
            ops.append(fog(0, shape, start, end, 1.0, eye(1.0, 1000.0)))
        for density in (0.0, -0.0, -1.0, -3.0, -90.0, 90.0, 1e30, -1e30, 1e-30, NAN, INF, NEG_INF):
            ops.append(fog(1, shape, 10.0, 60.0, density, eye(2.0, 80.0)))
        for a, z in ((0.0, 0.0), (1.0, 0.0), (0.5, 1.0), (0.0, 0.5), (0.0, -1.0), (0.25, 0.75), (NAN, 1.0), (0.0, NAN), (INF, 1.0), (0.0, INF), (-3.0, 8.0)):
            ops.append(fog(2, shape, 3.0, 60.0, 1.0, eye(2.0, 80.0), a, z))
        for m in ((0.0, -1.0, 0.0, 0.0), (0.0, 0.0, 0.0, 0.0), (NAN, -1.0, -0.5, 0.0), (0.0, NAN, -0.5, 0.0), (0.0, -1.0, NAN, 0.0), (0.0, -1.0, -0.5, INF), (2.0, -1.0, 1.0, 0.5),
                  (-60.0, -3.0, 0.0, 1.0), (60.0, -3.0, 0.0, 1.0)):
            ops.append(fog(3, shape, 3.0, 60.0, 1.0, m))
        for start, end in ((NAN, 60.0), (3.0, NAN), (NEG_INF, 60.0), (3.0, INF), (INF, 60.0), (3.0, NEG_INF), ('00000001', '00000002')):
            ops.append(fog(0, shape, start, end, 1.0, eye(2.0, 80.0)))
    # the first depth's step and the last one's past what a word holds, up and down
    for density, start, end, m in ((-300.0, 3.0, 60.0, (60.0, -3.0, 0.0, 1.0)), (-20.0, 3.0, 60.0, (60.0, -3.0, 0.0, 1.0)),
                                   (-5.0, -20.0, -10.0, (-60.0, -63.0, 0.0, 1.0)), (-1.0, -20.0, -10.0, (-60.0, -63.0, 0.0, 1.0))):
        ops += [fog(1, shape, start, end, density, m) for shape in (1, 2, 3, 4)]
    # a depth at the very distance where the fog both starts and ends
    ops += [fog(2, shape, 33.0, 33.0, 1.0, (60.0, -3.0, 0.0, 1.0)) for shape in range(5)]
    r = random.Random(0x452)
    for _ in range(150):
        start = r.uniform(-10, 60)
        ops.append(fog(r.randrange(4), r.randrange(5), start, start + r.choice((1, 1, 1, -1)) * r.uniform(0, 100), r.uniform(-1, 4), eye(r.uniform(0.1, 10), r.uniform(20, 9000))))
    for _ in range(60):   # any numbers at all
        ops.append(fog(r.randrange(4), r.randrange(5), *['%x' % r.getrandbits(32) for _ in range(3)], ['%x' % r.getrandbits(32) for _ in range(4)]))
    return ops


def game_fogs():
    """Every fog of the player's files as a place uses it (0x0050419C), one for each of the two numbers at a time, written by the
    calc for the camera as it starts out and with others, nearer and further."""
    rom = startup_romfs.romfs()
    names = sorted(p.split('/')[-1] for p in rom.paths if p.strip('/').startswith(FOG_FOLDER) and rom.paths[p][0] == 'f')
    ops = at(1.0, 2.0, 3.0)
    for name in names:
        ops += ['rjfog - -', 'rjfog 0 ' + name, 'rjfog 1 ' + name]
        for near, far in ((1.0, 1000.0), (10.0, 100.0), (1.0, 9000.0)):
            ops += ['rcw 0 804 ' + FS(near, far), 'rcall 0', 'rcfog']
    return names, ops


def looking(pitch, x=0.0, y=20.0, z=10.0, turn=0.0):
    """The first set's camera at a place, looking `pitch` degrees up (down below 0), turned `turn` to its side."""
    p, t = math.radians(pitch), math.radians(turn)
    back = (math.sin(t) * math.cos(p), -math.sin(p), math.cos(t) * math.cos(p))
    right = (math.cos(t), 0.0, -math.sin(t))
    up = (math.sin(t) * math.sin(p), math.cos(p), math.cos(t) * math.sin(p))
    rows = [[*axis, -sum(a * b for a, b in zip(axis, (x, y, z)))] for axis in (right, up, back)]
    return ['rcw 0 194 ' + FS(*[v for row in rows for v in row]), 'rcw 0 2c8 1']


LOOKS = [looking(p, turn=t) for p, t in ((-30, 0), (-60, 40), (-90, 0), (-8, 200), (0, 0), (25, 10), (90, 0), (-45, -90))]


def kept_fogs():
    """0x00504804 alone, on a fog kept at two heights: worked out as the camera stands, then followed as it looks down, level and up,
    moves over the heights and under them, and lies along one; heights and distances that are no numbers."""
    start = ['rcentry 0 1 3f800000 0 0 3e800000 1 1 1 ff 1 12 fe 3f800000', 'rcfogof 0 0 ' + FS(26.0, 35.0)]
    pin = lambda up, known, s, e, a, b: 'rcpin 0 ' + ' '.join(v if isinstance(v, str) else F(v) for v in (up, known, s, e, a, b))
    lowest, ops = 'ff7fffff', list(start)
    ops += [pin(lowest, lowest, 26.0, 35.0, 1.0, 2.0), 'rcstep 0', pin(NAN, lowest, 26.0, 35.0, 1.0, 2.0), 'rcstep 0', pin(0.0, NAN, 26.0, 35.0, 1.0, 2.0), 'rcstep 0']
    for first in LOOKS:
        ops += first + ['rcall 0', pin(1.0, lowest, 26.0, 35.0, 0.0, 0.0), 'rcstep 0', 'rcstep 0']
        for then in LOOKS:
            ops += then + ['rcall 0', 'rcstep 0']
    for y in (3.0, -4.0, 0.0, 1.0, 5.0):   # over, under, between and at the heights
        for pitch in (-30, 0, 30):
            ops += looking(pitch, y=y) + ['rcall 0', pin(0.0, 0.0, 1.0, 2.0, 1.0, 0.0), 'rcstep 0', pin(0.0, 0.0, 1.0, 2.0, 0.0, 1.0), 'rcstep 0', 'rcstep 0']
    ops += LOOKS[0] + ['rcall 0']
    for a, b in ((NAN, 1.0), (1.0, NAN), (INF, NEG_INF), (1e30, -1e30), (1e-30, 20.0), (20.0, 20.0)):
        ops += [pin(1.0, 0.0, 26.0, 35.0, a, b), 'rcstep 0', pin(1.0, lowest, a, b, 1.0, 2.0), 'rcstep 0', 'rcfogof 0 0 ' + FS(26.0, 35.0)]
    r = random.Random(0x474)
    for _ in range(40):   # a view that is not quite a rotation
        ops += ['rcw 0 194 ' + FS(*view(r)), 'rcw 0 2c8 1', 'rcall 0', pin(1.0, r.choice((0.0, lowest)), r.uniform(0, 60), r.uniform(0, 60), r.uniform(-50, 50), r.uniform(-50, 50)), 'rcstep 0']
    return ops


def game_fogs_kept():
    """The player's fogs with a camera that looks down, level and up, both of a place at once: as the game has them, then kept at the
    heights they start and end at."""
    ops = []
    for name in game_fogs()[0]:
        ops += LOOKS[0] + ['rjfog - -', 'rjfog 0 ' + name, 'rjfog 1 ' + name]
        for up in ('ff7fffff', '0'):
            ops += ['rcheight 0 ' + up, 'rcheight 1 ' + up]
            for look in LOOKS[:6]:
                ops += look + ['rcall 0', 'rcfog']
    return ops


@test('startup_fog', sources=startup_run.SOURCES + ME)
def fog(c):
    """A place's fog: its start and end, for one kept at two heights (0x00504804); and written for the GPU (0x00564B90): its curve (0x003FBEE8), the curve's words (0x003CC288), its color and
    switches, and what is told to our renderer, which has to say what the words do."""
    names, files = game_fogs()
    c.check(len(names) == 20, 'the player has %d fogs, not 20' % len(names))
    cases = [(NORMAL, DRAW_BASE + ['rcon'] + made_fogs(), None), (NORMAL, DRAW_BASE + ['rcon', 'rcblank', 'rjmap'] + files, None),
             (NORMAL, DRAW_BASE + ['rcon'] + kept_fogs(), None), (NORMAL, DRAW_BASE + ['rcon', 'rcblank', 'rjmap'] + game_fogs_kept(), None),
             *[(NORMAL, DRAW_BASE + ['rcon'] + LOOKS[0] + ['rcentry 0 0 3f800000 0 0 3e800000 1 1 1 ff 1 12 fe 40000000', 'rcnull 0 0', 'rcpin 0 0 0 0 0 ' + FS(a, b), 'rcall 0'], stop)
               for a, b, stop in ((1.0, 0.0, 'fault@504a18'), (100.0, 0.0, 'fault@504ab0'))],
             (NORMAL, DRAW_BASE + ['rcon', 'rcentry 0 0 3f800000 0 0 3e800000 1 1 1 ff 1 12 fe 40000000', 'rcnull 0 0', 'rcall 0'], 'fault@564bc4')]
    startup_run.run(c, 'startup_fog', cases, dead=FOG_DEAD, start=DRAW_BASE, functions=FOG_FUNCTIONS)


@test('startup_calc_draw', sources=startup_run.SOURCES + ME)
def calc_draw(c):
    """All that is drawn (0x001312BC past 0x001315B8): the camera's movement, the culling singleton given the space, the
    instances shown and what the game's own camera sees of them, the lights' first view and their step (0x0016AAAC), the environments (0x00503F50) and the post-effect
    filters (0x002709CC), with the calls that have no port answered on both sides and noted with their arguments."""
    on = ['rcp lfa7 1 0', 'rcp lfa8 1 0', 'rcscene 1', 'rcf74 2 0']
    cases = [(NORMAL, DRAW_BASE + ['rcon'] + [o for part in parts for o in part + CALM], None)
             for parts in ((moves(), halves(), lights()), (environments(), filters(), animated()))]
    cases += [(NORMAL, DRAW_BASE + ops, None) for ops in SEEN]
    cases += [(NORMAL, DRAW_BASE + ['rcon'] + ops, stop) for ops, stop in (
        (['rcgone 0', 'rcall 0'], 'fault@13204c'), (['rcgone 1', 'rcall 0'], 'fault@503f68'), (['rcgone 5', 'rcall 0'], 'fault@503fd0'),
        (['rcgone 2', 'rcall 0'], 'fault@2709d4'), (on + ['rcgone 4', 'rcall 1'], 'fault@26f920'),
        (on + ['rclink 1 3f800000 0', 'rcall 1'], 'fault@16aec8'), (on + [color(0, 3, 0), 'rclink 1 3f800000 0', 'rcall 1'], 'fault@16aedc'),
        (on + ['rclink 2 3f800000 0', 'rcall 1'], 'fault@5569c0'), (on + ['rclink 3 3f800000 0', 'rcall 1'], 'fault@556e68'),
        (SHOWN + ['rcp f36 1 1', 'rcmode 2 0 0', 'rcall 0'], 'fault@16d750'),
        (['rfset Environment/PEHildaFilter.bch 0'] + SHOWN + ['rcall 0'], 'fault@51e940'),
        (['rfset Environment/PEHildaFilter.bch 0'] + SHOWN + ['rcplay 0', 'rcnull 2 0', 'rcall 0'], 'fault@51e944'),
        # an entry in use with no source: fading, and its bytes changed
        (['rcentry 0 0 3f800000 0 4 3e800000 1 0 0 ff 1 12 fe 40000000', 'rcnull 0 0', 'rcall 0'], 'fault@5040ec'),
        (['rcentry 0 0 3f800000 0 0 3e800000 1 1 0 ff 1 12 fe 40000000', 'rcall 0',
          'rcentry 0 0 3f800000 0 0 3e800000 1 1 0 ff 1 12 fe 40000000', 'rcnull 0 0', 'rcall 0'], 'fault@504134'),
        # an instance listed with no slot, in each copy of the loop: the camera moved; still, the culling's halves ready and not
        (['rcshow 0 1', 'rcnull 1 0', 'rcall 0'], 'fault@131bec'),
        (at(1.0, 2.0, 3.0) + ['rcshow 0 1', 'rcall 0', 'rcp h8c 1 1', 'rcp h1618 1 1', 'rcp h5ca8 1 1', 'rcp h7234 1 1', 'rcnull 1 0', 'rcall 0'], 'fault@1319e4'),
        (at(1.0, 2.0, 3.0) + ['rcshow 0 1', 'rcall 0', 'rcp h8c 1 0', 'rcp h5ca8 1 0', 'rcnull 1 0', 'rcall 0'], 'fault@131da8'))]
    startup_run.run(c, 'startup_calc_draw', cases, dead=DRAW_DEAD, start=DRAW_BASE, functions=DRAW_FUNCTIONS)
