"""An enemy drawn where it is, and its frame ended (src/game/enemies/enemy_draw.cpp; docs/enemies.md, "Where it is drawn"), against the original in
Unicorn: the class alone, on the player's files' profiles, models and animations. After each call what was called in the kind's place, in order, with
how all of it stood then; its models, the extra ones and their animations whole; and every byte of it, its shapes and its shadow."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_enemy_made import KINDS, NONE, NORMAL, f, medium, place, ready, spec  # noqa: E402
from test_enemy_made import ME as MADE  # noqa: E402

ME = ['tests/differential/test_enemy_draw.py'] + MADE
NAN = float('nan')
# Each test's part of the code, every condition of it both ways. 0x004F5BD8 is one long function: the three take a stretch of it each.
PLACE = [(0x004F5BD8, 0x128), (0x004F6090, 0x43C), (0x00584E64, 12), (0x00584E70, 12)]
COLORS = [(0x004F5D00, 0x390), (0x004F95A0, 392), (0x0058ADE0, 236), (0x00584CA8, 32)]
SHAPES = [(0x004F64CC, 0x3D4), (0x0015133C, 28), (0x006824D4, 468)]
AFTER = [(0x004F68AC, 636), (0x00520FC0, 20), (0x001DDDE8, 8)]
EXTRA = [(0x0026171C, 336)]
LOOK = [(0x001DDDF0, 684)]


def fl(at, *values):
    """Floats from `at` on, as 'ep set' and 'ep react' take them."""
    return ' '.join('%x.4.%s' % (at + 4 * i, v) for i, v in enumerate(f(*values).split()))


def words(at, *values):
    return ' '.join('%x.4.%x' % (at + 4 * i, v & 0xFFFFFFFF) for i, v in enumerate(values))


def small(at, *values):
    return ' '.join('%x.1.%x' % (at + i, v & 0xFF) for i, v in enumerate(values))


def flags(v):
    return 'ep set ' + words(0x59C, v)


# Every pair of like fields apart, so that none can stand in for another
APART = ['ep set ' + ' '.join((
    fl(0x3D0, 3, 5, -7), words(0x3E8, 0x12345678), fl(0x44C, 0.5, 1, 0.25, 2, 3, 4), fl(0x464, -0.5, 1.5, 0.125, 1.25, 2.25, 3.25),
    fl(0x47C, 0.75, 2, -0.25, 1.5, 2.5, 3.5), fl(0x494, -0.75, 2.5, 0.375, 1.75, 2.75, 3.75), fl(0x4E4, 1.25, 0.75, 1.5, 1.375, 1.125, 0.875),
    words(0x500, 0x08765432), fl(0x564, 0.0625, 0.03125, -0.0625, 0.3, 0.2, -0.4, 0.1), words(0x824, 0x40302010), words(0x874, 0x8090A0B0),
    words(0x878, 0x11D2E3F4), small(0x87C, 3, 5, 7), small(0x87F, 4, 2, 6), small(0x851, 0x55))),
    'ep react ' + ' '.join((fl(0x48, 1.1, 0.9, 1.2), words(0x54, 0x20000000), fl(0x58, 1.3, 0.7, 1.4), words(0x68, 0x01010101), fl(0x70, 0.7, -0.6, 0.8),
                            words(0x278, 0x09000000, 0x05000000)))]
USUAL = 0x1F390003 | 0x400   # `m59C` as the constructor leaves it
MADE_ONE = ['en make', 'ep on'] + APART
BOTH = '6,%s 7,%s 8,%s 9,%s' % tuple(','.join(f(*v).split()) for v in ((2, 1, 1), (1, 2, 3), (3, 2, 1), (1, 4, 1)))
FLAT = '1,%s 5,%s 0,%s 9,%s' % tuple(','.join(f(*v).split()) for v in ((2, 1, 1), (1, 2, 3), (3, 2, 1), (1, 4, 1)))


def cases_of(ways):
    return [(NORMAL, medium() + ops, stop) for ops, stop in ways]


def kind_cases():
    out = []
    for i, kind in enumerate(KINDS):
        frames = [o for n in range(4) for o in ('ep engine %x' % n, 'ep pose - 0', 'ep after 0', 'ep after 2')]
        out.append((NORMAL, ready(kind, scale=(1.5, 2, 0.75), place=(4, 1, -9), angles=(0, 0x2000, 0)) + ['en make', 'ep on'] + (['ep sizes'] if i == 0 else []) +
                    ['ep link there', 'ep event 0', 'en setup', 'ep pose - 1', 'ep pose 7654321 0', 'en pitch ' + f(0.5)] + frames +
                    ['en show 0', 'ep pose - 0', 'ep pose - 1', 'en drop'], None))
    return out


def place_ways():
    """Its model put in its place."""
    out = []

    def case(ops, stop=None):
        out.append((MADE_ONE + ops, stop))
    for size in (0, -0.0, 1.5, -2, NAN):
        case(['ep size ' + f(size), 'ep pose - 1', 'ep pose 40000000 1'])
    for held in (0, 0x800):
        for now in (0, 1, 0x12, 0x13, 0x14):
            case([flags(USUAL | held), 'ep react ' + small(4, now), 'ep pose - 1', 'ep react ' + small(0x64, 1), 'ep pose - 1', 'ep react ' + words(0x268, 2, 5), 'ep pose - 1',
                  'ep react ' + small(0x64, 0), 'ep pose - 1'])
        for v in ((1, 1, 1), (2, 1, 1), (1, 2, 1), (1, 1, 2), (NAN, 1, 1), (1, NAN, 1), (1, 1, NAN)):
            case([flags(USUAL | held), 'ep react ' + small(0x64, 1) + ' ' + fl(0x58, *v), 'ep pose - 1'])
        for v in ((0, 0), (0, 5), (4, 5), (5, 5), (6, 5), (0xFFFFFFFF, 5), (5, 0xFFFFFFFF)):
            case([flags(USUAL | held), 'ep react ' + words(0x268, *v), 'ep pose - 1'])
    for v in (0, 1, 0xF0000000, 0x7FFFFFFF, 0x80000000, 0x12345):
        case(['ep react ' + small(0x64, 1) + ' ' + words(0x54, v), 'ep pose - 1'])
    for v in ((NAN, 1, 1), (1, NAN, 1), (1, 1, NAN), (0, -0.0, 1e30)):
        case(['ep react ' + fl(0x48, *v), 'ep pose - 1'])
        case(['ep set ' + fl(0x4E4, *v), 'ep pose - 1'])
        case(['ep set ' + fl(0x3D0, *v), 'ep pose - 1'])
    case([flags(USUAL & ~0x400), 'ep pose - 1'])
    # Whether it is shown, and it, its shapes and its shadow each
    for v in range(4):
        for bit6 in (0, 0x40):
            case([flags((USUAL & ~3) | v | bit6), 'en show 1', 'ep pose - 0', 'ep pose - 1'])
    # What the kind does itself, one by one and all, while a reaction runs too
    for own in [1 << i for i in (2, 3, 4, 5, 6, 8)] + [0x17C, 0x178]:
        case(['ep own %x' % own, 'ep pose - 1', 'ep react ' + small(4, 3), 'ep pose - 1'])
    # Its animations, held or not
    for bits in (0, 0x100, 0x200, 0x300):
        for which in ((), (0,), (1,), (0, 1)):
            case(['ep anim %x 0' % k for k in which] + [flags(USUAL | bits), 'ep own 100'] + ['ep pose - 1'] * 3 + ['ep react ' + '38.2.fffe', 'ep pose - 1', 'ep react 38.2.1', 'ep pose - 1'])
    # Others of its models are lit as it is
    lit = ['ep model 1 b', 'ep model 2 3']
    for a, b in ((5, 3), (0xFF, 0x80), (0x40, 9)):
        case(lit + ['ep lit 0 %x %x' % (a, b), 'ep pose - 1'])
    case(lit + ['ep lit 0 5 3', 'ep pose - 0'])
    case(['en count m 0', 'ep pose - 1'])
    case([flags(USUAL | 0x40), 'ep modelless', 'ep pose - 1', 'ep pose - 0'])
    case(['ep model 1 b none', 'ep pose - 1'], 'fault@4d01c0')
    case(lit + ['ep dull 0', 'ep pose - 1'], 'fault@584e68')
    case(lit + ['ep dull 1', 'ep pose - 1'], 'fault@4d01d0')
    case(['en set 2d0 4 0', 'ep pose - 1'], 'fault@4f5c04')
    case(['ep calm', 'ep pose - 1'], 'fault@4f5c2c')
    return out


def shape_ways():
    """Its shapes of each type, and its shadow."""
    out = []

    def case(ops, stop=None):
        out.append((MADE_ONE + ops, stop))
    for rows, shapes in ((BOTH, (0, 1, 2, 3, 1)), (BOTH, (2, 3, 0, 0, 1)), (FLAT, (0, 1, 0, 3, 1)), (FLAT, (1, 0, 0, 0, 3)), (BOTH, (NONE, 0, 0, 1, NONE)), (BOTH, (0, NONE, 0, NONE, 2))):
        profile = 'lvprof 22c 0 0 7 ' + rows
        out.append(([profile, spec(0, 0, shapes)] + MADE_ONE + ['ep pose - 1', 'ep set ' + fl(0x3D0, 9, 8, 7), 'ep pose 1000000 1', 'en set 59c 4 %x' % (USUAL | 0xC), 'en show 1',
                                                               'ep pose - 1', 'ep set ' + fl(0x3D0, 1, 2, 3), 'ep pose - 0', 'en show 0', 'ep pose - 1'], None))
        out.append(([profile, spec(0, 0, shapes)] + MADE_ONE + ['en set 59c 4 %x' % (USUAL | 0xC), 'en show 1', 'ep own 78', 'ep pose - 1', flags(USUAL | 0x4C), 'ep pose - 1'], None))
        for v in ((NAN, 1, 1), (1, NAN, 1), (1, 1, NAN)):
            out.append(([profile, spec(0, 0, shapes)] + MADE_ONE + ['en set 59c 4 %x' % (USUAL | 0xC), 'en show 1', 'ep set ' + ' '.join(fl(at, *v) for at in (0x458, 0x470, 0x488, 0x4A0)),
                                                                   'ep pose - 1'], None))
    for rows, shapes in ((BOTH, (0, 1, 2, 3, 1)), (FLAT, (1, 0, 0, 0, 3))):
        out.append((['lvprof 22c 0 0 7 ' + rows, spec(0, 0, shapes)] + MADE_ONE + ['en set 59c 4 %x' % (USUAL | 0xC), 'en show 1', 'ep harmless', 'ep pose - 1'], None))
    case(['en show 0', 'ep pose - 0'])
    case(['en set 59c 4 %x' % (USUAL | 0xC), 'en show 1', 'ep odd a', 'ep pose - 1'])
    # One with no model: the shapes that turn with it have nothing to turn with
    for rows, at in (('6', None), ('7', None), ('1', None), ('0', None), ('5', 0x682544), ('8', 0x1151D8), ('9', 0x6825F4)):
        shape = ' '.join([rows + ',' + ','.join(f(1, 2, 3).split())] * 4)
        out.append((['lvprof 22c 0 0 7 ' + shape, spec(1, 0, (0, 0, 0, NONE, NONE))] + MADE_ONE + ['ep pose - 1', 'ep pose - 0'], at and 'fault@%x' % at))
    # Its shadow: up with it, turned, as big as its model
    for bit in (0, 0x200000):
        for up, more in ((0.5, 0.25), (-0.5, 0.25), (0, 0), (0.5, -0.5), (0, 1), (NAN, 0), (0, NAN)):
            case([flags(USUAL & ~0x200000 | bit), 'ep set ' + fl(0x574, up, 7, more), 'ep pose - 1', 'ep react ' + small(4, 2), 'ep pose - 1'])
    for turns in (0, 1):
        for x, z in ((1, 1), (1, 2), (0, -0.0), (NAN, 1), (NAN, NAN)):
            case(['ep under ' + f(x, z), 'ep set ' + small(0x89F, turns), 'ep pose - 1', 'ep react ' + small(4, 2), 'ep pose - 1'])
    for v in ((1, 1, 2), (0, 1, 2), (-1, 2, 0.5), (NAN, 1, 1), (1, 1, NAN)):
        case(['ep set ' + fl(0x4F0, *v), 'ep pose - 1'])
    out.append(([spec(4, 0, (0, 0, 0, NONE, NONE))] + MADE_ONE + ['ep pose - 1', 'ep pose - 0'], None))
    case(['ep under none', 'ep pose - 1'], 'fault@1512d4')
    case(['ep under none', 'ep pose - 0'], 'fault@521384')
    return out


def color_ways():
    """Its colors: while nothing can hit it, and when it is hit."""
    out = []

    def case(ops, stop=None):
        out.append((MADE_ONE + ops, stop))
    models = ['ep model 1 9', 'ep model 2 2', 'ep model 3 b none']   # a list of four, the last not there: it is lit first, so only 'color' takes it
    for bits in (0, 0x4000000, 0x8000000, 0xC000000):
        for m77c in (0, 1, 0xFF):
            case(['ep model 1 9', 'ep set ' + words(0x5A0, 0x3000 | bits) + ' ' + small(0x77C, m77c)] + [o for n in range(8) for o in ('ep engine %x' % n, 'ep pose - 1')] +
                 ['ep set ' + small(0x828, 1), 'ep pose - 1'])
    case(['ep set ' + words(0x5A0, 0x4003000) + ' ' + small(0x77C, 1), 'ep engine 5', 'ep pose - 1', 'ep engine 6', 'ep pose - 1', 'ep engine 6', 'ep pose - 1', 'ep engine fffffffc', 'ep pose - 1'])
    for bits, now in ((0x200000, 0), (0, 0x12), (0, 0x13)):
        case(['ep set ' + words(0x5A0, 0x4003000 | bits) + ' ' + small(0x828, 1) + ' ' + small(0x859, 1), 'ep react ' + small(4, now), 'ep pose - 1'])
    case(['ep engine none', 'ep pose - 1'])
    case(['ep engine none', 'ep set ' + words(0x5A0, 0x8003000), 'ep pose - 1'])
    case(['ep engine none', 'ep set ' + words(0x5A0, 0x4003000), 'ep pose - 1'], 'fault@4f5d40')
    for m848 in (0, 1, 0xFF):
        case(models + ['ep set ' + small(0x848, m848), 'ep color 0', 'en color 1', 'ep color 1', 'ep color 0', 'ep color 2'])
    case(['en colors 01020304 05060708', 'ep set ' + small(0x848, 0), 'ep color 0', 'ep set ' + small(0x848, 1), 'ep color 0', 'en count m 0', 'ep color 0', 'ep first 1'])
    case(['en states 0', 'ep color 0', 'ep first 1'])
    case(['en states 0', 'ep model 1 b', 'ep color 0', 'ep first 0', 'ep first 1', 'ep first 2'])
    case(['ep model 1 b', 'ep model 0 b none', 'ep color 0', 'ep color 1', 'ep first 0', 'ep first 1', 'ep first 2'])
    case(['ep bare 0', 'ep color 0'], 'fault@4cf5f8')
    case(['ep bare 0 none', 'ep color 0'], 'fault@4f96a4')
    case(['ep bare 0', 'ep first 1'], 'fault@58ae74')
    case(['ep bare 0 none', 'ep first 1'], 'fault@58ae58')
    # It flashes: the frames of each kind of it, begun, seen through and begun again
    counting = lambda now, wait: ['ep set ' + words(0x868, now) + ' ' + words(0x85C, wait), 'ep pose - 1']
    for kind in (1, 2, 3):
        case(['ep model 1 9', 'ep model 2 2', 'ep set ' + small(0x859, kind), 'ep pose - 1', 'ep set ' + small(0x859, 0)] + [o for n in range(10) for o in counting(n, n)] +
             ['ep set ' + small(0x859, kind)] + [o for n in range(6, 17) for o in counting(n, n)])
        for life in (0, 0xFFFF, 1):
            case(['ep set 508.2.%x ' % life + small(0x859, kind), 'ep pose - 1', 'ep pose - 1'])
        for times in ((0, 0, 0), (0, 5, 1), (5, 0, 1), (0, 0, 3), (255, 255, 255)):
            case(['ep set ' + small(0x87C if kind == 1 else 0x87F, *times) + ' ' + small(0x859, kind), 'ep pose - 1', 'ep set ' + small(0x859, 0)] + [o for n in (1, 3, 5) for o in counting(n, n)])
    # What its counters may hold besides
    for a85a in (0, 1, 2):
        for now, limit, step in ((1, 8, 0.125), (7, 8, 0.125), (4, 8, 0.25), (3, 8, 0.25), (1, 8, NAN), (1, 8, -1), (8, 8, 0.125), (9, 8, 0.125), (0, 8, 0.125), (0, 0, 1), (2, 0, 1), (0x80000000, 0xFFFFFFFF, 1e-10)):
            for kind in (0, 1):
                case(['ep set ' + words(0x868, now, limit) + ' ' + fl(0x870, step) + ' ' + words(0x85C, 1, 9) + ' ' + small(0x859, kind, a85a, 1), 'ep pose - 1'])
    return out


def after_ways():
    """Its frame ends."""
    out = []

    def case(ops, stop=None):
        out.append((MADE_ONE + ops, stop))
    him = lambda x, z, m6bf=0: 'ep him %s 0 c c 0 20 %x %s' % (f(x, 0, z), m6bf, f(0, 0, 0, 1))
    for how in (0, 1, 2, 3, 0xFFFFFFFF):
        case(['ep link there', him(3, -7), 'ep event 0', 'ep after %x' % how, 'ep blind', 'ep after %x' % how, 'en pitch ' + f(0.5), 'ep after %x' % how])
    for v in ((1.25, 0.5), (NAN, 1), (1, NAN), (0, 1)):   # how high its model is, by the camera
        for how in (0, 2):
            case(['en pitch ' + f(v[1]), 'ep set ' + fl(0x4F0, v[0]), 'ep event 0', 'ep after %x' % how, 'ep after %x' % how])
    # It has Link look at it
    for far in (0, -1, NAN, 4, 1e30):
        for x, z in ((3, -5), (3, -4.99), (3, -5.01), (5, -7), (5.01, -7), (NAN, -7), (3, -7)):
            case(['ep link there', him(x, z), 'ep set ' + fl(0x84C, far) + ' ' + small(0x850, 3), 'ep after 2'])
    for kind in range(4):
        case(['ep link there', him(3, -5.5), 'ep set ' + fl(0x84C, 4) + ' ' + small(0x850, kind), 'ep after 2'])
    near = ['ep set ' + fl(0x84C, 4)]
    case(['ep link none', 'ep after 2'])
    case(near + ['ep link none', 'ep after 2'], 'fault@520fc8')
    case(near + ['ep link nowhere', 'ep after 2'], 'fault@4f693c')
    case(near + [him(3, -7), 'ep link nobody', 'ep after 2'], 'fault@1dde30')
    case(near + [him(3, -7), 'ep link there', 'ep mindless', 'ep after 2'], 'fault@1dde34')
    for how, at in ((0, 0x4F69A0), (2, 0x4F6910)):
        case(['ep pitch', 'ep after %x' % how], 'fault@%x' % at)
    case(['ep pitch', 'ep after 1'])
    # It stands on the ground while an event runs
    bits = USUAL & ~0x4000000
    level = 'ep after 0'   # its height as the camera has it, so that it doesn't change with the next
    for event in (0, 1):
        for b in (0, 0x4000000):
            for m8b6, m848, mode in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (0, 1, 2)):
                case([flags(bits), 'ep event %x' % event, level, flags(bits | b), 'ep own 3', 'ep set ' + small(0x8B6, m8b6) + ' ' + small(0x848, m848) + ' ' + small(0x7FC, mode), level, level])
    case([flags(bits), 'ep event none', level])
    case([flags(bits | 0x4000000), 'ep event none', 'ep after 0'], 'fault@4f69cc')
    case([flags(bits | 0x4000000), 'ep event 1', 'ep after 0'])
    # Its animations are held as it is posed then
    for b in (0, 0x100, 0x200, 0x300):
        for own in (0, 2):
            case(['ep anim 0 0', 'ep anim 1 0', flags(bits | b), 'ep event 0', 'ep own %x' % own, 'en show 1', 'en pitch ' + f(0.75), 'ep after 0'])
    # Its extra models
    for n in range(4):
        case(['ep extra 0 0 1 1 1', 'ep extra 1 1 1 0 1', 'ep extra 2 ffffffff 1 0 1', 'ep list %x' % n, 'ep event 0', 'en pitch ' + f(0.75), 'ep after 0', 'ep after 0'])
    return out


def extra_ways():
    """A model that goes with it."""
    out = []

    def case(ops, stop=None):
        out.append((MADE_ONE + ops, stop))
    posed = ['ep pose - 1']
    for joint in (0, 1, 0xFFFFFFFF):
        for moves in (0, 1):
            for big in (0, 1):
                case(posed + ['ep extra 0 %x %x %x 1' % (joint, moves, big), 'ep anim 2 0', 'ep anim 3 0', 'ep put 0 - - -', 'ep put 0 %s - -' % f(1, 2, 3),
                              'ep put 0 %s 1000000 20000000' % f(1, 2, 3), 'ep put 0 %s 1000000 -' % f(1, 2, 3), 'ep react 38.2.1', 'ep put 0 - - -'])
    case(posed + ['ep extra 0 0 1 1 1', 'ep modelless', 'ep put 0 - - -', 'ep put 0 %s - -' % f(1, 2, 3)])
    for which in ((), (2,), (3,)):
        case(posed + ['ep extra 0 0 1 0 1'] + ['ep anim %x 0' % k for k in which] + ['ep put 0 - - -', 'ep put 0 - - -'])
    case(['ep extra 0 0 0 0 0', 'ep put 0 - - -', 'ep extra 0 0 1 1 0', 'ep put 0 - - -', 'ep put 0 %s - -' % f(1, 2, 3)])
    for k in (2, 3):
        case(['ep extra 0 0 1 0 1', 'ep anim %x 0' % k, 'ep strip 0', 'ep put 0 - - -'], 'fault@169228')
    case(['ep extra 0 ffffffff 0 0 1', 'ep lost 0', 'ep put 0 - - -'])
    case(['ep extra 0 0 0 0 1', 'ep lost 0', 'ep put 0 - - -'], 'fault@261778')
    case(['ep extra 0 ffffffff 1 0 1', 'ep lost 0', 'ep put 0 - - -'], 'fault@2617c0')
    case(['ep extra 0 ffffffff 1 0 1', 'ep calm', 'ep put 0 - - -'], 'fault@2617c4')
    case(['ep extra 0 0 0 0 1', 'ep limp 0', 'ep put 0 - - -'], 'fault@26179c')
    case(['ep extra 0 0 1 0 1', 'ep put 0 %s - 1000000' % f(1, 2, 3)], 'fault@261740')
    out.append(([spec(1, 0, (0, 0, 0, NONE, NONE))] + MADE_ONE + ['ep extra 0 0 0 0 0', 'ep put 0 - - -'], None))
    return out


def look_ways():
    """Where Link looks: his state and how long he has been in it, his hearts, and by which rule he may."""
    out = []

    def case(ops):
        out.append((MADE_ONE + ops, None))
    look = lambda state=0, frames=0x20, life=0xC, most=0xC, m6bf=0, at=(0, 0, 9), angle=0, him=(0, 0, 0): 'ep him %s %x %x %x %x %x %x %s' % (
        f(*him), angle, life, most, state & 0xFFFF, frames, m6bf, f(*at, 0.5))
    to = lambda x, y, z, how=3, pull=0.25: 'ep look %s %x %s' % (f(x, y, z), how, f(pull))
    for how in (0, 1, 2, 3, 0xFF):
        case([o for state in (0, 1, 2, 3, 7, 0x31, 0x32, 0x33, -1) for frames in (0xF, 0x10) for o in (look(state, frames), to(0, 0, 1, how))])
    for how in (1, 2, 3):
        case([o for most in range(4, 0x54, 4) for life in (4, 5, 6, 7, 8, 9, 0xA, 0xB, 0xC, 0xD) for o in (look(0, 0x20, life, most), to(0, 0, 1, how))])
        case([o for state in (1, 0x31, 0x32) for o in (look(state, 0x20, 1, 0xC), to(0, 0, 1, how))])
    case([o for i in range(64) for o in (look(angle=i << 26), to(1, 0.5, 2))])
    case([o for v in ((NAN, 0, 1), (0, NAN, 1), (0, 0, NAN), (0, 0, 0), (0, 5, 0), (float('inf'), 0, 1), (1, 0, -0.0871), (1, 0, -0.0874), (1, 0, -0.08749), (1, 0, -0.0875), (1, 0, 0)) for o in (look(), to(*v))])
    case([o for at in ((0, 0, 9), (0, 0, 1), (0, 0, 0.99), (0, 50, 0.5), (NAN, 0, 1), (3, 1, 4), (0.8, 0, 0.6)) for x, z in ((0, 1), (0.6, 0.8), (3, 4), (0, 5.01)) for o in (look(m6bf=1, at=at), to(x, 2, z))])
    case([look(m6bf=0xFF, at=(1, 1, 9), him=(1, 0, 1)), to(1, 0, 2), look(m6bf=0, at=(1, 1, 1), him=(1, 0, 1)), to(1, 0, 5)])
    return out


def dead():
    """What no input can make the original do, by why."""
    return [w for why in {
        'the statics\' guards (0x00100174) answer 0 only when another thread made the color since its byte was read': [(0x004F95E0, 'held'), (0x0058AE08, 'held')],
        'the words of the table 0x006824F8 jumps by': [(at, 'run') for at in range(0x00682500, 0x00682528, 4)],
        'nothing in the list of its models takes its own away as they are lit': [(0x004F5CE0, 'held')],
        'a reaction in the state 0x12 has set bit 21 of +0x5A0 by then (0x004F5C48), asked just before': [(0x004F5D18, 'held')],
        'one of the bits 26 and 27 is on there, and 26 is not': [(0x004F5D6C, 'failed')],
        'the floats 0 and 1 the start of the function reads': [(at, 'run') for at in (0x004F5F18, 0x004F5F1C)],
    }.values() for w in why]


def _run(c, name, ways, functions):
    startup_run.run(c, name, cases_of(ways), functions=functions, dead=[w for w in dead() if any(a <= w[0] < a + n for a, n in functions)], start=medium())


@test('enemy_draw_kinds', sources=startup_run.SOURCES + ME)
def enemy_draw_kinds(c):
    startup_run.run(c, 'enemy_draw_kinds', kind_cases(), functions=[], start=place())


@test('enemy_draw_place', sources=startup_run.SOURCES + ME)
def enemy_draw_place(c):
    _run(c, 'enemy_draw_place', place_ways(), PLACE)


@test('enemy_draw_shapes', sources=startup_run.SOURCES + ME)
def enemy_draw_shapes(c):
    _run(c, 'enemy_draw_shapes', shape_ways(), SHAPES)


@test('enemy_draw_colors', sources=startup_run.SOURCES + ME)
def enemy_draw_colors(c):
    _run(c, 'enemy_draw_colors', color_ways(), COLORS)


@test('enemy_draw_after', sources=startup_run.SOURCES + ME)
def enemy_draw_after(c):
    _run(c, 'enemy_draw_after', after_ways(), AFTER)


@test('enemy_draw_extra', sources=startup_run.SOURCES + ME)
def enemy_draw_extra(c):
    _run(c, 'enemy_draw_extra', extra_ways(), EXTRA)


@test('enemy_draw_look', sources=startup_run.SOURCES + ME)
def enemy_draw_look(c):
    _run(c, 'enemy_draw_look', look_ways(), LOOK)
