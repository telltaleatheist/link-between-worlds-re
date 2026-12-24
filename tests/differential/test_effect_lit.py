"""Effects and the light (src/game/effect/effect_lit.cpp; docs/effects.md, "An effect and the light"), against the original after the whole
start: a set given the color of made-up lights where it is, those lit anew each frame, and the effect lights held by the effects that give
light. tests/objects/startup_effect_lit.py has the operations: the sets, those lit anew, the lights and their copies are compared after each."""
import random

import startup_run

from check import test
from test_effect_entry import F, ODD, START as ENTRY
from test_effect_start import File
from test_startup import NORMAL, _w

ME = ['tests/differential/test_effect_lit.py', 'tests/differential/test_effect_entry.py', 'tests/differential/test_effect_start.py', 'tests/differential/test_effect_particles.py', 'tests/differential/test_startup.py']
FUNCTIONS = [(0x0020029C, 212), (0x00351FC0, 0x70), (0x00352034, 0xEC), (0x0016C004, 84), (0x0016C3C8, 100), (0x0016BCBC, 0x324), (0x0016C0FC, 0x2A4),
             (0x001FFE2C, 1136), (0x003E6D64, 112), (0x003EEF88, 160)]
NOT_BY_AREA, AGAIN, GIVES1, GIVES2, FOURTH, FACING, BRIGHT = 0x10000, 0x20000, 0x80000, 0x100000, 0x200000, 0x400000, 0x800000
MIX = 0x20000000, 0x40000000, 0x80000000
KINDS = 9, 0xA, 0xB, 8


def kinds(file):
    """The sets of the player's file that give light, and the first with each word there is."""
    words = [file.w(0x48 + 0x1C * n) for n in range(len(file.sets))]
    return [n for n, v in enumerate(words) if v & (GIVES1 | GIVES2) or v >> 16 and words.index(v) == n]


def going(more=(), group=0xFF, set_=0):
    """Entry 0: an effect with a set of the file's, the first of three emitters, a frame old."""
    return ['fjlink 0 PlayerObject n n n', 'fjcall 0 0 34 3000000', 'fjcall 0 0 30 %x' % (0x104 | group << 24), 'fjcall 0 0 24 %x' % (set_ << 16), *more,
            'fjstart 0 0 ffffffff ffffffff ffffffff', 'fjstep 0', 'fjdraw 0 2']


def rq(name, off, n, v):
    return 'rqp %s %x %x %s' % (name, off, n, v if isinstance(v, str) else '%x' % v)


def lights(r, kind, dark, reach=None, places=None):
    """An area's lights: its first color set lit by light 0 and its fourth by light 1, dark or not, with a place for the light that shines."""
    out = ['rqfill']
    for j in (0, 1):
        out += ['rqinst %x 0 ff' % j, rq('o%x' % j, 0x28, 1, kind if j == 0 else r.choice(KINDS))]
        out += [rq('o%x' % j, 0x34 + k, 1, r.randrange(256)) for k in range(8)]
        out += [rq('o%x' % j, off, 4, F(r.uniform(-1, 1))) for off in (0x40, 0x44, 0x48)] + [rq('o%x' % j, off, 4, F(r.uniform(-40, 40))) for off in (0x1C, 0x20, 0x24)]
        out += [rq('o%x' % j, off, 4, v if isinstance(v, str) else F(v)) for off, v in zip((0x54, 0x58), reach or (r.uniform(10, 60), r.uniform(1, 40)))]
        out += ['rqlist %x 1 %x' % (j, j), 'rqset %x %x' % (3 * j + 1, 0x10 + j), 'flnumber %x %x' % (3 * j + 1, 3 * j + 1)]
        out += [rq('s%x' % (3 * j + 1), 0x18 + 4 * k, 4, F(r.uniform(0, 1.2))) for k in range(4)]
    out += ['rqent 0 1 ff ff 4 ff ff %x %x 0' % (r.randrange(2), 1 if dark is not None else 0), 'ryf74 0']
    if dark is not None:   # how many of its color sets are at a place, and where the light that shines is
        out += ['fldark %x ' % dark + ' '.join(v if isinstance(v, str) else F(v) for v in places or (r.uniform(-30, 30), 0.0, r.uniform(-30, 30)))]
    return out + ['flglobal %s %s %s' % tuple(F(v) for v in (r.uniform(0.5, 1.5), r.uniform(0, 1), r.uniform(-1.2, 1.2))),
                  'flview ' + ' '.join(F(r.uniform(-1, 1)) for _ in range(12))]


def at(e, x, y, z):
    return ['flset %x %x %s' % (e, off, v if isinstance(v, str) else F(v)) for off, v in ((0x1A8, x), (0x1B8, y), (0x1C8, z))]


def drawn(seed):
    """Lights and flags of the test's own numbers, some that are none."""
    r = random.Random(seed)
    odd = lambda: r.choice(ODD) if r.random() < 0.15 else F(r.uniform(-40, 40))
    out = going() + ['flreal']
    for _ in range(12):
        dark = r.choice((None, 0, 1, 3, 1))
        out += lights(r, r.choice(KINDS), dark, (r.choice((20, 40, odd())), r.choice((8, 30, odd()))) if r.random() < 0.4 else None, (odd(), '0', odd()) if r.random() < 0.3 else None)
        for _ in range(5):
            flags = r.choice((0, NOT_BY_AREA)) | sum(b for b in (FOURTH, FACING, BRIGHT, *MIX) if r.random() < 0.4) | r.randrange(256)
            out += ['flword 0 %x' % flags, 'flset 0 198 %x' % r.choice((0, 1, 9, 2, 0x100, 0x203))] + at(0, odd(), odd(), odd())
            out += ['flset 0 %x %s' % (off, F(r.uniform(0, 2)) if r.random() < 0.9 else odd()) for off in (0x22C, 0x230, 0x234, 0x238)]
            out += [r.choice(('fllit 0', 'flagain 0 %s %s %s' % (F(0.5), F(1.5), odd())))]
    return out


@test('effect_lit', sources=startup_run.SOURCES + ME)
def effect_lit(c):
    cases = []
    case = lambda ops, *stop: cases.append((NORMAL, START + ops, *stop))
    r = random.Random(5)
    for seed in range(16):
        case(drawn(seed))
    # Along the light, against it, just by, and at no number: the area's own, and one that shines from a place
    along = ['flglobal %s %s %s' % (F(1.0), F(0.5), v) for v in (F(1.0), F(-1.0), F(0.999), F(-0.999), '80000000', '7fc00000', F(9), F(-9))]
    case(going() + ['flreal'] + lights(r, 9, None) + ['flword 0 0'] + [o for a in along for o in (a, 'fllit 0', 'flset 0 22c 3f800000', 'flset 0 230 3f800000', 'flset 0 234 3f800000')])
    # No area, one with no sets, and one whose sets are past those there are
    for more in ('ryf74 ff', 'rqent 0 ff ff ff ff ff ff 0 0 0'):
        for flags in (0, FOURTH):
            case(going() + ['flreal'] + lights(r, 9, 1) + color(3, 0) + color(0, 1) + [more, 'flword 0 %x' % flags, 'fllit 0', 'flagain 0 %s' % ' '.join([F(0.5)] * 3)])
    case(going() + ['flreal'] + lights(r, 9, 1) + color(0, 1) + ['flnumber 1 33', 'flnumber 4 ffffffff', 'flword 0 0', 'fllit 0', 'flword 0 %x' % FOURTH, 'fllit 0', 'flword 0 10000', 'fllit 0'])
    # In the dark: at each distance from the light that shines, and with each mix
    for reach, how in (((50.0, 20.0), 0), ((10.0, 80.0), 0), ((25.0, 40.0), 0), (('7fc00000', 20.0), 0), ((50.0, '7fc00000'), 0), (('7f800000', 20.0), 0)):
        case(going() + ['flreal'] + lights(r, 9, 1, reach, (1.0, 0.0, 2.0)) + [o for mix in (0, *MIX, MIX[0] | MIX[2]) for d in (0.0, 10.0, 10.5, 25.0, 40.0, 40.5, 90.0) for o in [
            'flword 0 %x' % (NOT_BY_AREA | mix | 0x80)] + at(0, 1.0 + d, 5.0, 2.0) + ['flagain 0 %s %s %s' % (F(1.0), F(0.5), F(2.0))]])
    # As an effect gets its color: those that are lit anew each frame, with room for them and without, then lit so
    for group in (0, 1, 9, 5):
        for word in (0, AGAIN, AGAIN | NOT_BY_AREA):
            case(going(group=group) + ['flreal'] + lights(r, 0xA, 1) + ['flword 0 %x' % word] + [o for first, n in ((0, 0), (5, 0x17), (0x17, 1), (0x10, 0x18), (0x10, 8)) for o in (
                'flring %x %x' % (first, n), 'fjentry 0 3c b0', 'fjcolor 0', 'flcolor 0 1')] + ['flstep', 'flset 0 4 0', 'fjentry 0 3c b0', 'fjcolor 0', 'flcolor 0 1', 'flstep', 'flstep'])
    # Those that give light: each light, from the file's colors and the newest particle, as strong and as far as asked
    for word in (GIVES1, GIVES2, GIVES1 | GIVES2, 0, AGAIN):
        colors = ['fgpoke 0 %x %x %s' % (i, 0x430 + 4 * k, F((r.uniform(-0.3, 1.4), 2.0)[(k + i) % 5 == 0]) if r.random() < 0.8 else r.choice(ODD)) for i in range(3) for k in range(24)]
        parts = [o for i in range(3) for off, vs in ((0x5C, (0.0, 0.5, 1.0)), (0xA8, (1.0, 2.0)), (0x64, (3.0,)), (0x68, (7.5,)), (0x2C, (4.0,))) for v in vs for o in (
            'flpart 0 %x %x %s' % (i, off, F(v)), 'fjone 0', 'rqseen')]
        parts += [o for v in ODD for o in ('flpart 0 2 5c %s' % v, 'flpart 0 1 5c %s' % v, 'flpart 0 0 5c %s' % v, 'fjone 0', 'rqseen')]
        parts += [o for off in (0x90, 0x1A0) for v in (F(0.25), F(-1.0), '7fc00000') for o in ('flemit 0 0 %x %s' % (off, v), 'fjone 0', 'rqseen')]
        gone = ['flemit 0 0 20 5555', 'fjone 0', 'rqseen', 'flemit 0 1 dc n', 'fjone 0', 'flemit 0 1 20 5555', 'fjone 0', 'rqseen', 'flemit 0 2 20 5555', 'fjone 0', 'flset 0 4 0', 'fjone 0']
        case(going(colors) + ['flreal'] + ['rqfill', 'flword 0 %x' % word] + parts + gone)
    # Each of the file's rows under nothing, and above all
    for v in (-0.5, 2.0):
        case(going(['fgpoke 0 %x %x %s' % (i, 0x430 + 4 * k, F(v)) for i in range(3) for k in range(16)]) + ['flreal', 'rqfill', 'flword 0 %x' % GIVES2] + [
            'flpart 0 %x 5c 3f800000' % i for i in range(3)] + ['fjone 0', 'rqseen'])
    case(going() + ['flreal', 'rqfill', 'flword 0 %x' % GIVES2, 'flset 0 4 0', 'fjone 0', 'rqseen'])   # none alive
    # The player's own effects, one of each kind there is and all that give light, from their start on: with one light, several and none
    for k, n in enumerate(kinds(File())):
        r = random.Random(n)
        lit = lights(r, r.choice(KINDS), (1, None)[k % 2])
        lit += {0: [], 1: ['rqlist 0 1 1 0']}.get(k % 3, ['ryf74 ff'] + color(0, 1))
        case(['flreal'] + lit + going(set_=n) + at(0, 3.0, 1.0, 9.0) + ['fjentry 0 3c b0', 'fjcolor 0'] + ['fjone 0', 'fjdraw 0 1', 'rqseen'] * 3 + ['flstep'])
    # A particle's color
    for seed in range(4):
        r = random.Random(seed)
        some = lambda: r.choice(ODD) if r.random() < 0.2 else F(r.uniform(-2, 2))
        case(going(['fgpoke 0 1 4b8 %s' % some()]) + [o for _ in range(12) for o in (
            [r.choice(['flpart 0 1 %x %s' % (off, some()) for off in (0x5C, 0xA8, 0xB0, 0xB4, 0xB8)] + ['flemit 0 1 %x %s' % (off, some()) for off in (0x90, 0x194, 0x198, 0x19C, 0x1A0)]
                      + ['flset 0 %x %s' % (off, some()) for off in (0x22C, 0x230, 0x234, 0x238)]) for _ in range(5)] + ['flcolor 0 1'])])
    # The n-th of the emitters alive, of a set's own with a handler
    case(going() + ['flalive 0 %x' % n for n in (0, 1, 2, 3, 0xFFFFFFFF)] + ['flemit 0 1 d4 n'] + ['flalive 0 %x' % n for n in (0, 1, 2)] + ['flemit 0 0 20 5555'] + [
        'flalive 0 %x' % n for n in (0, 1)] + ['flset 0 8 0', 'flalive 0 0'])
    # What is not there
    lit = lambda *ops: going() + ['flreal'] + lights(r, 0xA, 1) + ['flset 0 198 0'] + list(ops)
    case(lit('flword 0 0', 'flnone l', 'fllit 0'), 'fault@522e00')
    case(lit('flword 0 %x' % FOURTH, 'flnone l', 'fllit 0'), 'fault@16bd20')
    case(lit('flword 0 10000', 'flnone l', 'fllit 0'), 'fault@16c110')
    case(lit('flword 0 0', 'rqset 1 0', 'fllit 0'), 'fault@16bd70')
    case(lit('flword 0 0', 'rqlist 0 1', 'fllit 0'), 'fault@16bdb0')
    case(lit('flword 0 10000', 'rqset 1 0', 'fllit 0'), 'fault@16c178')
    case(lit('flword 0 10000', 'rqlist 0 1', 'fllit 0'), 'fault@16c190')
    case(lit('flword 0 %x' % AGAIN, 'fjentry 0 3c b0', 'flnone r'), 'fault@200324')
    case(lit('flword 0 %x' % GIVES1, 'flnone l', 'fjone 0'), 'fault@1ffeac')
    startup_run.run(c, 'effect_lit', cases, functions=FUNCTIONS, waive=WAIVE, start=START)


def color(i, which):
    """The color set i with the made-up list `which`, and a color."""
    return ['rqset %x %x' % (i, 0x10 + which)] + [rq('s%x' % i, 0x18 + 4 * k, 4, F(0.2 + k / 8)) for k in range(4)]


WAIVE = (
    _w('a color set with no lights was read through null just before (0x0016BD70)', (0x0016BDAC, 'held')) +
    _w('an area that is dark has its word at +0x20', (0x0016BEF8, 'failed'), (0x0016BF04, 'failed'), (0x0016BF08, 'failed')) +
    _w('with the two reaches the same, what is past the one is past the other', (0x0016C324, 'held')) +
    _w('one of the two bits is set: with not the second, the first', *[(pc, 'failed') for pc in range(0x00200280, 0x00200290, 4)], *[(pc, 'run') for pc in range(0x00200290, 0x0020029C, 4)]))
START = ENTRY + ['rqfill']
