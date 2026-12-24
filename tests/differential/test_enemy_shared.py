"""What an enemy's reactions share (src/game/enemies/reactions_shared.cpp; docs/enemies.md, "What they share"), each function
against the original's on a made-up enemy: every call in order, its answer, and every byte of the enemy and its reactions. What
they ask of code that is not ported is answered by fakes on both sides (tests/objects/reaction_read.py)."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_enemy_made import ME, f, medium  # noqa: E402
from test_link_body import NORMAL  # noqa: E402

NAN, MINUS_NAN, INF = 0x7FC00000, 0xFFC00000, 0x7F800000


def b(value):
    return int(f(value), 16)


def put(off, size, value):
    """A field of its reactions; a float is given as one."""
    return 'en x set %x %x %x' % (off, size, b(value) if isinstance(value, float) else value & 0xFFFFFFFF)


def eput(off, size, value):
    """The same of the enemy."""
    return 'en x eset %x %x %x' % (off, size, b(value) if isinstance(value, float) else value & 0xFFFFFFFF)


def x(verb, *args):
    return ' '.join(['en x', verb] + [a if isinstance(a, str) else '%x' % (b(a) if isinstance(a, float) else a & 0xFFFFFFFF) for a in args])


def vec(verb, a, c, d):
    return x(verb, float(a), float(c), float(d))


# A blow with every field its own.
def blow(at, weapon=3, element=4, m27=1, m28=1):
    words = [float(10 + i) for i in range(9)]
    return ([put(at + 4 * i, 4, v) for i, v in enumerate(words)] +
            [put(at + 0x24 + i, 1, v) for i, v in enumerate((weapon, element, 5, m27, m28, 7, 1))] +
            [put(at + 0x2C, 4, 2.5), put(at + 0x30, 4, 0x1234), put(at + 0x34, 4, 0x5678)] +
            [put(at + 0x38 + 4 * i, 4, float(20 + i)) for i in range(3)])


NOW, BLOW = 0xA8, 0xEC


def stun(now, limit, step=None, level=0.25, spin=5, lean=7):
    step = (1.0 / limit if limit else 0.0) if step is None else step
    return [put(0x268, 4, now), put(0x26C, 4, limit), put(0x270, 4, step), put(0x274, 4, level), put(0x278, 4, spin), put(0x27C, 4, lean)]


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, medium() + ['en make ' + f(1), 'en x on'] + ops, stop))

    # Water, the table of weapons, the answers that are numbers, and the colors
    ops = [vec('place', 1, 2.5, 3)]
    for kind in (0, 3, 4, 5, 6, 0xFFFFFFFF):
        for height in (b(7.0), NAN):
            ops += [x('water', kind, height), x('water?', 0, 1), x('water?', 1, 0), x('inwater')]
    case(ops + [x('dfc'), x('e00'), x('two')] + [x('color', i) for i in range(4)])
    case([x('held', 1 << bit, w) for bit in range(16) for w in (bit, 5, 6, 13, 8, 10, 7, 0, 3, 1, 14, 11, 9, 15, 16, 31)])
    case([x('held', 0xFFFF, w) for w in range(33)] + [x('held', 0, w) for w in (0, 5, 31)])
    # A frame of being stunned: when there is one, and how strong it shows, from its first frame to its last
    ops = [vec('link', 1, 2, 3)]
    for now, limit in ((0, 0), (3, 3), (5, 3), (0xFFFFFFFF, 1)):
        ops += stun(now, limit) + [x('stunframe')]
    for limit in (1, 2, 7, 20, 100):
        for now in sorted({0, 1, limit // 7, limit * 15 // 100, limit * 15 // 100 + 1, limit // 2, limit * 7 // 10, limit * 7 // 10 + 1, limit - 2, limit - 1}):
            if 0 <= now < limit:
                ops += stun(now, limit) + [x('stunframe')]
    case(ops)
    ops = []
    for step in (NAN, MINUS_NAN, -0.5, 0.0, 0.15, 0.7, 2.0, INF):
        ops += stun(1, 100, step) + [x('stunframe')]
    for limit, now in ((0xFFFFFFFF, 0x80000000), (0x80000000, 1), (0x1000000, 0xFFFFFF)):
        ops += stun(now, limit) + [x('stunframe')]
    for level in (0.0, 1.0, -1.0, 1e9, -1e9, NAN):
        for now in (1, 50, 90):
            ops += stun(now, 100, level=level, spin=0x80000000) + [x('stunframe')]
    for degrees in (0, 1, 5, 0x7F, 0x80, 0xFF):
        ops += [eput(0x77E, 1, degrees)] + stun(50, 100) + [x('stunframe')]
    case(ops)
    # It falls while stunned: its mode, its flag and its byte; and it is found to have begun to fall
    ops = []
    for mode, flags, byte in ((0, 0x10, 0), (2, 0x10, 0), (0, 0, 0), (0, 0x10, 1), (1, 0x10, 0)):
        for speed in (0.0, -0.05, -0.08, -0.5, NAN, 3.0):
            ops += [eput(0x7FC, 1, mode), eput(0x59C, 4, flags), eput(0x77F, 1, byte), put(0x40, 4, speed)] + stun(10, 100) + [x('stunframe')]
    case(ops + [eput(0x7FC, 1, 0), eput(0x59C, 4, 0x10), eput(0x77F, 1, 0)] + stun(99, 100) + [x('stunframe')] +
         [x('frame', 2), x('falls', 1)] + stun(10, 100) + [x('stunframe'), x('falls', 0), x('stunframe')])
    case([v for a in (0, 1, 0x100) for v in stun(5, 9) + [x('endstun', a)]])
    # Whether a fall is looked for
    ops = []
    for falls in (0, 1, 0x100):
        ops += [x('falls', falls)] + [v for n in range(6) for v in (x('frame', n), x('looks'))]
    ops += [x('frame', 0), x('falls', 1)]
    ops += [put(4, 1, 0x13), x('looks'), put(4, 1, 0x12), x('looks'), put(4, 1, 0)]
    for off, size, value in ((0x59C, 4, 0x80000000), (0x8B5, 1, 1), (0x8B8, 1, 1), (0x89D, 1, 1), (0x7FC, 1, 5), (0x7FC, 1, 4)):
        ops += [eput(off, size, value), x('looks'), eput(off, size, 0)]
    case(ops + [eput(0x5A0, 4, 0x400000), x('frame', 2), x('looks'), x('gone', 'engine'), x('looks')])
    case([x('gone', 'engine'), x('looks')], 'fault@2b148c')
    # A reaction started: what keeps it out, and what the blow is made of
    heights = [eput(0x3D4, 4, 3.0), eput(0x798, 4, 0.5), vec('link', 1, 100, 2), vec('way', 4, 5, 6)]
    ops = heights + [x('calm')]
    for runs in (0, 1, 3, 4, 19, 20, 21, 22, 32, 0xFF):
        for reaction in (0, 1, 2, 3, 4, 32, 33, 0x80000000):
            ops += [put(4, 1, runs), x('start', reaction, 1, 2, 9, 0)]
    case(ops)
    ops = heights + [x('calm')]
    for weapon in (0, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 30, 31, 32, 0x85, 0xFF):
        ops += [x('hit', weapon), x('start', 7, 1, 0x1FF, 0xFFFFFFFF, 0), x('heightfor', weapon)]
    for runs in (0, 25, 0xFF):
        ops += [put(4, 1, runs), x('start', 3, 1, 1, 2, 1), put(4, 1, runs), x('start', 32, 1, 1, 2, 0x100)]
    case(ops + [x('start', 0, 0, 0, 0, 1)])
    case(heights + [x('start', 2, 1, 0, 0, 0)], 'notported@2acf44')
    case(heights + [x('start', 2, 0, 0, 0, 0)], 'fault@2abe88')
    case(heights + [x('start', 33, 1, 0, 0, 1)], 'ours@662538')
    case([x('gone', 'link'), x('heightfor', 0), x('heightfor', 5)], 'fault@58a7c4')
    # The sound of the damage
    ops = []
    for weapon, element in ((0, 0), (1, 0), (0, 1), (1, 2), (11, 0), (2, 0), (0, 11), (0, 2), (11, 1), (2, 1), (3, 4), (0x81, 0x81)):
        ops += [put(BLOW + 0x24, 1, weapon), put(BLOW + 0x25, 1, element), x('dmg')]
    case(ops)
    # Its effects told to go
    def entry(k, number=50, flags=0xFF, has=1, ident=3, gen=3, live=1):
        return [x('entry', k, number, flags, has, ident, gen, live)]
    ops = []
    for alive in range(8):
        ops += [v for k in range(3) for v in entry(k) + [x('handle', k, k, 50)]] + [x('alive', alive), x('stop'), x('entries')]
    ops += [x('alive', 7)]
    for k in range(3):
        for over in (dict(number=51), dict(flags=0), dict(has=0), dict(gen=4), dict(live=0), dict(live=0xFFFFFFFF), dict(live=2)):
            ops += [v for j in range(3) for v in entry(j, **(over if j == k else {}))] + [x('stop'), x('entries')]
    case(ops + [x('handle', k, 0xFF, 50) for k in range(3)] + [x('stop'), x('entries')])
    # The push into a wall
    ops = []
    for push, wall in (((1, -1), (1, -1)), ((1, 1), (-0.5, -0.25)), ((-1, -1), (0.5, 0.25)), ((3, 4), (-1, 0.5)), ((3, 4), (0.5, -1)), ((0, 0), (1, 1)),
                       ((1, 1), (0, -0.0)), ((NAN, 1), (-1, -1)), ((1, 1), (NAN, -1)), ((-2, 5), (2, -3))):
        for keep in (0.0, 0.3, 1.0, NAN):
            ops += [put(0x3C, 4, float(push[0]) if push[0] != NAN else NAN), put(0x44, 4, float(push[1])), put(0x40, 4, 9.0),
                    eput(0x590, 4, float(wall[0]) if wall[0] != NAN else NAN), eput(0x598, 4, float(wall[1])), eput(0x594, 4, 5.0), x('wall', keep)]
    case(ops)
    # The flash of a blow
    ops = []
    for weapon in (0, 1, 5, 8, 9, 16, 0x80):
        for element, marked in ((0, 0), (0, 1), (1, 0), (1, 1), (2, 1)):
            for which in (0, 1, 2):
                ops += blow(BLOW, weapon, element, marked, which) + [x('showblow')]
    case(ops)
    for marked, which, weapon, at in ((1, 0, 0, 0x14FAF0), (1, 0, 5, 0x14FC5C), (1, 1, 16, 0x14FC50)):
        case(blow(BLOW, weapon, 0, marked, which) + [x('gone', 'light'), x('showblow')], 'fault@%x' % at)
    case(blow(BLOW, 5, 0, 1, 2) + [x('gone', 'light'), x('showblow')])
    # The end of a frame
    ops = [x('calm')]
    for mode in (0, 1, 5):
        for runs in (0, 1, 20, 21, 28, 29, 0xFF):
            ops += [eput(0x7FC, 1, mode), put(4, 1, runs), put(0x28, 4, 0), put(0x2C, 4, 5), x('frameend', 1, 1)]
    for mode in (0, 2, 5):
        for now, limit in ((0, 1), (1, 1), (2, 1), (0xFFFFFFFF, 0)):
            for a, c, falls in ((0, 0, 0), (0, 1, 0), (1, 0, 0), (1, 1, 1), (1, 0, 0x100)):
                ops += [eput(0x7FC, 1, mode), put(4, 1, 3), put(0x28, 4, now), put(0x2C, 4, limit), x('falls', falls)] + blow(BLOW) + [x('frameend', a, c)]
    for flags in (0, 8, 0xF7, 0xFFFF):
        ops += [put(4, 1, 0), put(0x28, 4, 0), put(0x2C, 4, 5), put(0x38, 2, flags), eput(0x5A0, 4, 1), x('frameend', 0, 0)]
    case(ops)
    case([put(0x2C, 4, 0), x('frameend', 0, 1)], 'notported@2acf44')
    # Stunned
    ops = []
    for n, frames in enumerate((0, 1, 2, 90, 0x7FFFFFFF, 0xFFFFFFFF)):
        for a in (0, 1):
            ops += [x('keeps', n % 3, 60 + n), eput(0x73C, 4, 7), eput(0x740, 4, 8)] + stun(3, 4) + [x('stun', frames, a)]
    for which in (0, 5, 0x7F, 0x80, 0xFF):
        ops += [eput(0x77D, 1, which), x('stun', 30, 0)]
    case(ops + [x('alive', 1), x('stun', 30, 1), x('alive', 6), x('stun', 30, 1)])
    # Told of an end, and of a start
    ops = blow(BLOW)
    for reaction in (0, 5, 32):
        for weapon, element, c in ((1, 2, 0), (0x1F, 0, 1), (0xFF, 0xFF, 0x100)):
            ops += [x('tellend', reaction, weapon, element, c)]
    for reaction in (0, 1, 5):
        for life in (0, 1, 0xFFFF, 0x8000):
            for flags in (0, 0x80, 0xFFFFFFFF):
                ops += [eput(0x508, 2, life), eput(0x5A0, 4, flags), eput(0x89C, 1, 7), eput(0x4CC, 4, 2.5), eput(0x58C, 4, 0x77),
                        x('tellstart', reaction, 9, 3, 0x12345678)]
    case(ops)
    # Its life taken: with none left and no weapon it stays as it is
    ops = []
    for life in (4, 0, 0xFFFF, 1):
        for weapon in (0, 1):
            for m3a, over in ((0, (3, 3)), (0x10, (1, 3)), (0xEF, (5, 3))):
                ops += [eput(0x508, 2, life), eput(0x658, 4, over[0]), eput(0x65C, 4, over[1]), eput(0x59C, 4, 0x801 if m3a == 0 else 1),
                        eput(0x5A0, 4, 0xC0000005), eput(0x58C, 4, 1), eput(0x4F0, 4, 9.0), eput(0x4CC, 4, 8.0), put(0x3A, 1, m3a)]
                ops += [put(off + 4 * i, 4, 2.0 + i) for off in (0x3C, 0x48, 0x70) for i in range(3)]
                ops += [put(0x68, 4, 5), put(0x6C, 4, 6), put(0x38, 2, 0xFFFF), put(0x88, 4, 3.5), put(0x8C, 4, 0x99), put(0xA0, 4, 4.5)] + stun(1, 9)
                ops += [x('life', weapon)]
    case(ops)
    # The effects of a hit: kept or not, and whether the handle's number is the entry's
    ops = [vec('link', 10, 2, 30), vec('place', 4, 5, 6)] + blow(BLOW) + [x('entry', k, 50 + k, 0, 0, 0, 0, 0) for k in range(3)]
    shown = [x('showhit'), x('showhitat', 0), x('showhitat', 1), x('guard'), x('cut', 2.0), x('cut2', -0.5)]
    for keeps, number in ((0, 50), (1, 51), (2, 0), (0xFF, 50)):
        ops += [x('keeps', keeps, number)] + shown
    ops += [x('keeps', 0, 50)]
    for way, link, at in (((1, 0, 0), (0, 0, 0), (0, 0, 0)), ((0, 0, -1), (5, 9, 5), (5, 1, 5)), ((-3, 0, 4), (-7, 1, 2), (1, 2, 3)),
                          ((NAN, 0, 1), (1, 2, 3), (4, 5, 6))):
        ops += [put(BLOW + 0x18 + 4 * i, 4, v if v == NAN else float(v)) for i, v in enumerate(way)] + [vec('link', *link), vec('place', *at)] + shown
    for by in (0.0, 1.0, NAN, INF):
        ops += [x('cut', by)]
    case(ops + [vec('link', 1, 100, 2)] + [x('guarded', w) for w in (0, 5, 31, 1)])   # Link well above it
    for verb, at in (('showhitat 0', 0x2AE640), ('cut 0', 0x2B153C), ('cut2 0', 0x2B153C)):
        case(blow(BLOW) + [x('gone', 'link'), 'en x ' + verb], 'fault@%x' % at)
    # What the starts share
    ops = []
    for previous, runs in ((0, 0x14), (0xFF, 0x14), (3, 0x14), (3, 0x13), (3, 0x15), (0, 0)):
        for m3a, m27, weapon, flags in ((0, 0, 0, 0), (0xFF, 1, 8, 0x800), (1, 0x80, 9, 0xFFFFFFFF), (0x10, 0, 8, 0xFFFFF7FF)):
            ops += [put(5, 1, previous), put(4, 1, runs), put(0x3A, 1, m3a), put(0x38, 2, 0xAAAA), put(0x24, 1, 1)] + blow(NOW, weapon, 4, m27)
            ops += [put(off, 4, 7) for off in (0x28, 0x2C, 0x30, 0x68, 0x6C, 0x70, 0x74, 0x78)] + [put(0x2C0, 2, 0xFFFF)]
            ops += [eput(0x3E8, 4, 0x40000000 + m3a), eput(0x4F0, 4, 1.5 + m3a), eput(0x59C, 4, flags), eput(0x5A0, 4, flags ^ 0x80002000),
                    vec('link', m3a, m27, weapon), x('begin')]
    case(ops)
    case([x('gone', 'link'), x('begin')], 'fault@520fc8')
    ops = []
    for byte, mode in ((0, 0), (1, 0), (0, 5), (0, 4)):
        for now, limit in ((0, 1), (1, 1), (2, 1), (0, 0x80000000)):
            ops += [eput(0x853, 1, byte), eput(0x7FC, 1, mode), eput(0x73C, 4, now), eput(0x740, 4, limit), put(0xA4, 1, 7), x('mark')]
    case(ops)
    # What only sets fields, its own and from outside
    signs = (0, 1, 0xFF, 0x12345, 0xFFFFFFFF, 0x80000000)
    ops = [x('set1e2', v) for v in signs] + [x('set18c', v, w) for v in (0, 0x12345) for w in signs] + [x('set2a4', v, w) for v in signs for w in signs]
    ops += [x('set1f4', v, 1 << i, i) for i, v in enumerate(signs)] + [x('set158', v, 1 << i) for i, v in enumerate(signs)]
    ops += [x(verb, v) for verb in ('set249', 'own249', 'set159') for v in signs]
    case(ops)
    for verb, at in (('set1e2 1', 0x2AED74), ('set18c 1 1', 0x2AF60C), ('set2a4 1 1', 0x2AFEDC), ('set1f4 1 1 1', 0x2B1454), ('set158 1 1', 0x2B1FC4),
                     ('set249 1', 0x2B1FEC), ('set159 1', 0x2B2004)):
        case([x('gone', 'reactions'), 'en x ' + verb], 'fault@%x' % at)
    ops = []
    for a, c in ((0.0, 0.0), (-0.0, -0.0), (-1.0, 1.0), (1.0, -1.0), (NAN, 2.0), (2.0, NAN), (MINUS_NAN, MINUS_NAN), (-1e-40, 1e-40)):
        ops += [put(0x254, 2, 0x8001), x('part', a, c, 0x105, 0x106, 3, 9, 0x107, 0x40)]
    for e, g in ((0, 0), (0x100, 0x100), (0xFFFFFFFF, 0xFFFFFFFF), (0x80000000, 0x80000000), (5, 1)):
        ops += [x('part', 0.5, 0.5, 1, 2, e, g, 3, 0x1FFFF)]
    case(ops)
    # The start and the end the knocked back states share
    ops = [vec('link', 1, 2, 3)]
    for mode in (0, 5):
        for reaction, weapon in ((0x12, 0x12), (0x12, 0x13), (0x12, 2), (0x12, 0x1F), (0x12, 5), (0x12, 0), (7, 2), (0x13, 0x12), (7, 0)):
            ops += [eput(0x7FC, 1, mode), eput(0x654, 1, 3), eput(0x655, 1, 9), eput(0x508, 2, 2)] + [put(0x3C + 4 * i, 4, 1.0 + i) for i in range(3)]
            ops += [eput(0x3DC + 4 * i, 4, 7.0) for i in range(3)] + blow(BLOW) + [x('asblow', reaction, weapon)]
    case(ops)
    ops = []
    for m64, shown in ((0, 0xF), (1, 0xF), (0xFF, 0), (1, 3)):
        for reaction, weapon in ((0, 0), (0x10, 1), (5, 0x105)):
            ops += [put(0x64, 1, m64), eput(0x59C, 4, shown), eput(0x654, 1, 3), eput(0x655, 1, 9), eput(0x508, 2, 0)] + blow(BLOW) + [x('endblow', reaction, weapon)]
    case(ops)
    # A frame of its state
    ops = [x('calm'), x('like', 1, 0)]
    for m3a in (0, 1, 2, 0xFF):
        for runs in (0, 1):
            ops += [put(4, 1, runs), put(0, 4, 5), put(0x3A, 1, m3a)] + stun(1, 9) + [x('run')]
    case(ops + [x('like', 5, 0), put(4, 1, 5), put(0x3A, 1, 1)] + stun(1, 9) + [x('run')])   # a state further on
    return out


# The functions, whole. 0x002AB3DC runs on into 0x002AB3E0, 0x002ACDFC into 0x002ACE00 and the like.
FUNCTIONS = [(0x002AB248, 108), (0x002AB2D8, 260), (0x002AB3DC, 4), (0x002AB3E0, 572), (0x002ABDB0, 56), (0x002ABDE8, 224), (0x002ABEC8, 276),
             (0x002AC2D4, 296), (0x002AC858, 204), (0x002ACC68, 32), (0x002ACC88, 140), (0x002ACD14, 232), (0x002ACDFC, 4), (0x002ACE00, 8),
             (0x002AD550, 264), (0x002AD658, 104), (0x002ADE0C, 328), (0x002ADFE4, 204), (0x002AE594, 140), (0x002AE620, 268), (0x002AE72C, 84),
             (0x002AE780, 568), (0x002AED24, 68), (0x002AED68, 8), (0x002AF530, 64), (0x002AF5FC, 8), (0x002AF82C, 4), (0x002AF830, 12),
             (0x002AF83C, 4), (0x002AF840, 12), (0x002AFEC4, 8), (0x002B05F0, 200), (0x002B06B8, 148), (0x002B1440, 8), (0x002B1470, 160),
             (0x002B1510, 4), (0x002B1514, 292), (0x002B1644, 192), (0x002B1FB4, 8), (0x002B1FDC, 8), (0x002B1FE4, 16), (0x002B1FF4, 8),
             (0x002B200C, 4), (0x002B2018, 152), (0x0058A77C, 88), (0x0014FAE0, 28), (0x0014FC2C, 68)]


def words(first, last):
    """Data between the instructions: names and numbers."""
    return [(at, 'run') for at in range(first, last + 4, 4)]


def dead():
    """What no input can make the original do, by why."""
    return [w for why in {
        'data, not instructions': words(0x002AB60C, 0x002AB614) + words(0x002ABF8C, 0x002ABFD8) + words(0x002AD640, 0x002AD648)
            + words(0x002AE720, 0x002AE728) + words(0x002B162C, 0x002B1634),
        'a frame of stun is only run while its count is below its limit: the limit is not 0 and not at or below the count, and the count '
        'is stepped': [(0x002AB420, 'held'), (0x002AB434, 'held'), (0x002AB438, 'held'), (0x002AB550, 'failed'), (0x002AB554, 'failed')],
        'the number it compares with 0 is the 0x5A set just before': [(0x002AE974, 'held'), (0x002AE978, 'held')],
        'the states functions are none of them virtual': [(0x002B2050, 'failed')] + words(0x002B2054, 0x002B205C),
        'nothing sets a logger of state changes': [(0x002B207C, 'failed')] + words(0x002B2080, 0x002B2090),
    }.values() for w in why]


@test('enemy_reactions_shared', sources=startup_run.SOURCES + ME + ['tests/differential/test_enemy_shared.py'])
def enemy_reactions_shared(c):
    startup_run.run(c, 'enemy_reactions_shared', cases(), functions=FUNCTIONS, dead=dead(), start=medium())
