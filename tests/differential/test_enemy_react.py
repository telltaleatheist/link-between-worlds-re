"""Which reaction a hit gives an enemy, and which way it goes (src/game/enemies/enemy_react.cpp; docs/enemies.md, "Which reaction a hit gives"),
against the original in Unicorn: every weapon, on resistances as the kinds have them and on made-up ones, in each state that is asked about,
from every side. After each call the answer, what was called in order with what it was given, and every byte of the enemy and its parts."""
import itertools
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_enemy_made import ME as MADE  # noqa: E402
from test_enemy_made import NORMAL, f, medium, spec  # noqa: E402

ME = ['tests/differential/test_enemy_react.py'] + MADE
NAN, INF = float('nan'), float('inf')
# Each test's code, without the jump tables and the numbers between
ANSWERS = [(0x004FB4FC, 0x30), (0x004FB578, 0x314), (0x004FB898, 0x180)]
WAYS = [(0x004FA174, 0x4C), (0x004FA228, 0x2FC), (0x004FA538, 0xD8)]
PARTS = [(0x004F9880, 0xE4), (0x004FBA3C, 0x30), (0x004FBAA8, 0x1F0), (0x0014FF58, 0x40), (0x0051E6D0, 0x70)]
TAKES = [(0x004FC244, 0x294), (0x004FBF58, 0x64)]

USUAL = 0x1F390003                        # its +0x59C as the class makes it
NO_LAUNCH, NO_STUN, SPECIAL, NOT_HELD = 0x20000, 0x40000, 0x8000000, 0x20000000
FROZEN = 0x200000
WEAPONS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 0x1F, 0xFF]
SWORD, HAMMER, HOOKSHOT, BOOMERANG, NET = 5, 8, 9, 10, 14
# What kinds give the class's, by the kind: +0x59C, +0x7FC, +0x894, +0x895
REAL = {
    'most': (USUAL, 0, 0, 0), 'Keese': (USUAL, 1, 0, 0), 'Keese, in another state': (USUAL, 2, 0, 0), 'Bari': (USUAL | NOT_HELD, 1, 0, 0),
    'Kyameron': (USUAL | NOT_HELD, 3, 0, 0), 'Bee': (USUAL | NOT_HELD, 2, 0, 0), 'KuChase': (USUAL, 4, 0, 0), 'ShadowLink': (USUAL, 5, 0, 0),
    'Medium': (USUAL, 1, 0, 3), 'DegTail': (USUAL, 0, 0, 5), 'JellyGiibo': (USUAL, 1, 0, 5), 'DeguRock': (USUAL, 1, 0, 4), 'JewelRock': (USUAL, 0, 0, 4),
    'FallMaster': (USUAL | NO_LAUNCH | NO_STUN, 1, 0, 1), 'WirtBody': (USUAL | NO_LAUNCH | NO_STUN, 0, 0, 0),
    'HagureBoss': (USUAL | NO_LAUNCH | NO_STUN, 1, 0, 5), 'MediumGanon': (USUAL | NO_LAUNCH | NO_STUN, 0, 0, 5), 'Tainon': (USUAL | NO_LAUNCH | NO_STUN | 0x800, 2, 0, 0),
    'BigIceGimos': (USUAL | NO_LAUNCH | NO_STUN, 0, 4, 0), 'Amos': (USUAL, 0, 1, 0), 'Bubble': (USUAL, 0, 2, 0),
}
# Both of the shapes it finds what hits it with are there
HERE = [spec(0, 'Medium_Enemy', (0, 0, 0, 0, 0)), 'en make', 'er on', 'er set ' + ' '.join('%x.4.%s' % (0x3D0 + 4 * i, v) for i, v in enumerate(f(3, 5, -7).split())), 'er set 4c4.4.' + f(0.5)]


def cases_of(ways):
    return [(NORMAL, medium() + HERE + ops, stop) for ops, stop in ways]


def q(weapon, element=0, damage=0, part=0, sword=0, life=4, most=4, before=4, how=USUAL, bits=0, mode=0, m848=0, m894=0, m895=0, which=0, state=0):
    return '.'.join('%x' % v for v in (weapon, element, damage, part << 28 | sword << 26, life & 0xFFFF, most, before, how, bits, mode, m848, m894, m895, which, state))


def asks(items, n=400):
    items = list(items)
    return ['er ask ' + ' '.join(items[i:i + n]) for i in range(0, len(items), n)]


def ask_ways():
    out = []

    def case(ops, stop=None):
        out.append((ops, stop))
    every = itertools.product
    case(asks(q(w, e, d, life=life, how=how, bits=b, mode=mode, m894=m4, m895=m5) for how, mode, m4, m5 in REAL.values()
              for w, e, d, life, b in every(WEAPONS, (0, 1, 2, 3), (0, 2, 8), (3, 0), (0, FROZEN))))
    case(asks(q(w, e, d, life=life, how=USUAL | how, bits=b, mode=mode) for w, e, d, life, how, b, mode in every(
        WEAPONS, (0, 1, 2, 3, 0xFF), (0, 1), (1, 0), (0, NO_LAUNCH, NO_STUN), (0, FROZEN), (0, 2, 3, 4, 5))))
    case(asks(q(SWORD, 0, d, part=part, sword=sword, life=life, most=4, before=before, how=how, bits=b) for d, part, sword, life, before, how, b in every(
        (0, 1), (0, 1, 2, 3, 4, 5, 15), (0, 1, 2, 3), (1, 0, -3, -4, -5), (3, 4, 5), (USUAL, USUAL & ~SPECIAL), (0, FROZEN))))
    case(asks(q(HAMMER, 0, d, life=life, mode=mode, m848=k, m894=m4, bits=b) for d, life, mode, k, m4, b in every(
        (0, 1), (1, 0, -1), (0, 4, 5), (0, 1, 0xFF), (0, 1, 2, 4, 5), (0, FROZEN))))
    case(asks(q(w, e, d, m895=m5, mode=mode, bits=b, life=life) for w, e, d, m5, mode, b, life in every(
        (0, 2, 6, 0x13), (0, 3), (0, 1), (0, 1, 2, 3, 0xFF), (0, 5), (0, FROZEN), (1, 0))))
    case(asks(q(NET, 0, d) for d in (0, 1, 7, 8, 9, 0x7FFF, 0x8000, 0xFFFF)))
    thrown = [q(w, e, d, life=life, how=how, bits=b, which=which, state=state) for w, e, d, life, how, b, which, state in every(
        (HOOKSHOT, BOOMERANG), (0, 1), (0, 1), (1, 0), (USUAL, USUAL | NOT_HELD, USUAL | NO_STUN), (0, FROZEN), (0, 1, 2), (0, 6, 7, 8))]
    for of in ('- -', '- a0', 'a0 -', '80 f81f', 'c0 a0', 'e0 c0', '100 120', '120 e0', 'ffff 0', '4b1f 48bf'):
        case(['er surfaces ' + of] + asks(thrown))
    # The hit is another weapon's once the guard has been shown
    for turned in (0, SWORD, HOOKSHOT, BOOMERANG, NET):
        case(['er turns %x' % turned] + asks(q(w, e, 0, sword=sword, bits=b, state=7) for w, e, sword, b in every((HOOKSHOT, BOOMERANG), (0, 1, 2, 3), (0, 1, 2, 3), (0, FROZEN))))
    # What can be seen of it; its middle is at 3 5.5 -7, half a square wide
    sand = [q(3, 2, d, bits=b, life=life) for d, b, life in every((0, 1), (0, FROZEN), (1, 0))]
    for planes in ([(1, 0, 0, -3)], [(1, 0, 0, -2.4)], [(1, 0, 0, -2.5)], [(1, 0, 0, NAN)], [(0, 1, 0, -5)], [(0, 1, 0, -4.9)], [(0, 0, -1, -7), (0, 0, -1, -6)],
                   [(0, 0, 0, 0)] * 3 + [(0, 0, 0, 1)], [(0, 0, 0, 0)] * 6):
        case(['er view %x %s' % (len(planes), ' '.join(f(*p) for p in planes))] + asks(sand))
    for w in (0, 1, 3, SWORD):
        case(['er hit %x 0 2 1 0 %s %s 0' % (w, f(1, 2, 3), f(0, 0, 0)), 'er take h c 1 1', 'er take h c 1 0'])   # nothing hit it
    case(['er view none', 'er ask ' + q(3, 2, 1)], 'fault@51e6dc')
    case(['er calm', 'er surfaces 0 0', 'er ask ' + q(HOOKSHOT, 0, 1), 'er ask ' + q(HOOKSHOT)], 'fault@4fb71c')
    case(['er plain 2af530', 'er ask ' + q(HOOKSHOT, bits=FROZEN)])   # the guard shown for real
    case(['er light out', 'er turns 5', 'er ask ' + q(HOOKSHOT, sword=1, bits=FROZEN)], 'fault@14ff7c')
    return out


def way(reaction, place, start, went, him, angle, list_=0, weapon=0, part=0):
    return '.'.join('%x' % v for v in (reaction, list_, weapon, part)) + '.' + '.'.join(f(*place, *start, *went, *him).split()) + '.%x' % angle


TURNED = (14, 15, 16, 17, 18, 30)   # what a hit's way and Link's have a say in


def way_ways():
    out = []

    def case(items, stop=None, before=()):
        items = list(items)
        out.append((list(before) + ['er way ' + ' '.join(items[i:i + 200]) for i in range(0, len(items), 200)], stop))
    r = random.Random(525)
    spot = lambda: [r.uniform(-9, 9) for _ in range(3)]
    every = itertools.product
    reactions = list(range(34)) + [0xFF, 0xFFFFFFFF]
    case(way(n, spot(), spot(), spot(), spot(), r.getrandbits(32), list_=l, weapon=w, part=p) for n, l, w, p in every(
        reactions, (0, 3, 5, 12), (0, 5, 9, 10, 15), (0, 3)))
    case(way(n, spot(), spot(), spot(), spot(), r.getrandbits(32), list_=l, weapon=w, part=p) for n, l, w, p in every(
        TURNED, range(14), WEAPONS, (0, 1, 2, 3, 4, 5)))
    # From each side, the way he looks turned past it
    case(way(n, (1, 2, 3), (1 + x, 5, 3 + z), (x, 1, z), (1 - z, 0, 3 + x), a << 28, list_=l, weapon=w, part=3) for n in TURNED for x, z in every((-1, 0, 1), (-1, 0, 1))
         for a in range(0, 16, 2) for l, w in ((0, 5), (0, 9), (3, 0), (12, 0), (0, 0), (0, 15)))
    # Numbers that are none, nothing between the two, and ways of nothing
    odd = [(0, 0, 0), (0, 5, 0), (-0.0, 0, 0), (0, 0, -0.0), (-0.0, 0, -0.0), (1e-30, 0, 0), (0, 0, 1e-42), (1e30, 0, 1e30), (NAN, 0, 0), (0, NAN, 0), (0, 0, NAN), (INF, 0, 1), (0, 0, 2)]
    for n in (0, 5, 7, 16, 18):
        for l, w in ((0, 0), (0, SWORD), (0, HOOKSHOT), (3, 0), (12, 0), (0, 15)):
            case([way(n, (1, 2, 3), (2, 2, 5), o, (4, 4, 4), 0x20000000, list_=l, weapon=w, part=3) for o in odd] +
                 [way(n, o, (2, 2, 5), (1, 0, 1), (4, 4, 4), 0x20000000, list_=l, weapon=w, part=3) for o in odd] +
                 [way(n, (0, 0, 0), o, (1, 0, 1), o, 0x20000000, list_=l, weapon=w, part=3) for o in odd])

    def one(n, l=0, w=0, part=0):
        return way(n, (1, 2, 3), (2, 2, 5), (1, 0, 0), (4, 4, 4), 0, l, w, part)
    raw = lambda ops, stop=None: out.append((ops, stop))
    for n in (5, 0, 16):
        raw(['er link none', 'er way ' + one(n)], 'fault@4fa1b4')
    for n in (7, 18):
        raw(['er link nowhere', 'er way ' + one(5), 'er way ' + one(0), 'er way ' + one(n)], 'fault@115c74')
    raw(['er link nowhere', 'er way ' + one(16, w=9)], 'fault@115c74')
    raw(['er link nowhere', 'er way ' + one(16)], 'fault@115c74')
    raw(['er link wayless', 'er way ' + one(16, w=9), 'er way ' + one(7), 'er way ' + one(18)], 'fault@4fa2a0')
    raw(['er link wayless', 'er way ' + one(16, w=5, part=3)], 'fault@4fa354')
    raw(['er link wayless', 'er way ' + one(16, 3), 'er way ' + one(16)], 'fault@4fa488')
    raw(['er waywith 1 ' + one(16, 3), 'er waywith 0 ' + one(16), 'er waywith 0 ' + one(16, 3)], 'fault@4fa458')
    raw(['er waywith 0 ' + one(16, 12)], 'fault@4fa458')
    return out


def part_ways():
    out = []

    def case(ops, stop=None):
        out.append((ops, stop))
    case(['er wait %x %x %s' % (w & 0xFFFFFFFF, e & 0xFFFFFFFF, own) for w in list(range(20)) + [-1] for e in (0, 1, 2, 3, 4, -1) for own in ('7 9',)])
    case(['er wait 5 0 %x %x' % (a & 0xFFFF, b & 0xFFFF) for a in (-1, 0, 1, 3, 40, 0x7FFF, -0x8000) for b in (-1, 0, 1, 7, 50, 0x7FFF)])
    case(['er coming %x %x %s' % (w & 0xFFFFFFFF, a, f(1.5, -2, 3)) for w in list(range(20)) + [-1] for a in (0, 1, 2)])
    for effect in (0xFF, 0, 1, 2, 3, 4):
        case(['er light %x' % effect] + ['er flash %x %s' % (s, f(1 + i, 2, -3)) for i, s in enumerate((2, 0, 0, 1, 1, 0, 3, 0xFFFFFFFF))])
    for gone, stops in (('none', ('26f4f0', '26f4f0')), ('out', ('14ff88', '14ff7c'))):
        for s in (0, 1):
            case(['er light ' + gone, 'er flash 2 ' + f(1, 2, 3), 'er flash %x %s' % (s, f(1, 2, 3))], 'fault@' + stops[s])
    r = random.Random(17)
    num = lambda: r.choice((0, 1, -1, 0.5, r.uniform(-4, 4), r.uniform(-4, 4)))
    for n in range(7):
        for _ in range(4):
            case(['er view %x %s' % (n, ' '.join(f(*(num() for _ in range(4))) for _ in range(n)))] +
                 ['er seen %s' % f(num(), num(), num(), radius) for radius in (0, 0.5, 2, 6, -1, NAN)])
    # At the edge, and with no number to compare
    sides = ((1, 0, 0), (0, 1, 0), (0, 0, 1), (1, 1, 1))
    for side in sides:
        case(['er view 1 ' + f(*side, -1)] + ['er seen ' + f(*(s * d for s in side), radius) for d in (0, 1, 1.5, 1.500001, NAN, INF) for radius in (0.5, NAN, INF, -0.0)])
    case(['er view 1 ' + f(0.1, 0.7, 0.3, -1.1)] + ['er seen ' + f(1 + i / 7, 2 - i / 9, 3 + i / 11, 1.2 + i / 1000) for i in range(-40, 40)])
    case(['er view none', 'er seen ' + f(0, 0, 0, 1)], 'fault@51e6dc')
    return out


# A way to each of the reactions a hit can give: the weapon, the element, the damage, the word at +0x38, and what of the enemy it takes
GIVES = {
    0: ((4, 0, 1, 0), 'er set 508.2.4'), 5: ((12, 0, 1, 0), 'er set 508.2.4'), 6: ((11, 0, 1, 0), 'er set 508.2.4'), 7: ((9, 0, 1, 0), 'er set 508.2.4'),
    8: ((3, 2, 1, 0), 'er set 508.2.4'), 10: ((18, 0, 1, 0), 'er set 508.2.4'), 11: ((1, 0, 1, 0), 'er set 508.2.0'), 15: ((13, 0, 0, 0), 'er set 508.2.4'),
    16: ((7, 0, 3, 0), 'er set 508.2.4'), 17: ((15, 1, 3, 0), 'er set 508.2.4'), 18: ((2, 3, 3, 0), 'er set 508.2.4'), 19: ((2, 3, 3, 0), 'er set 508.2.4 7fc.1.5'),
    20: ((8, 0, 3, 0), 'er set 508.2.0'), 29: ((16, 0, 1, 0), 'er set 508.2.4'), 30: ((5, 0, 9, 1 << 26), 'er set 508.2.fffb 50a.2.4 50c.2.4'),
    31: ((7, 0, 3, 0), 'er set 508.2.0 5a0.4.200000'), 14: ((5, 0, 0, 1 << 28), 'er set 508.2.4'),
}


def take_ways():
    out = []

    def case(ops, stop=None):
        out.append((ops, stop))
    hit = lambda which, w, e, d, word, list_=0, start=(1, 2, 3), went=(1, 0, 0.5): 'er %s %x %x %x %x %x %s %s 1' % (which, w, list_, e, d, word, f(*start), f(*went))
    there = ['er link %s 30000000' % f(-2, 1.25, 4), 'er set 798.4.' + f(0.75)]
    for (w, e, d, word), first in GIVES.values():
        case(there + [first, hit('hit', w, e, d, word), 'er take h c 1 1', 'er take h c 1 0', 'er take h 0 5 0', 'er take h 1 0 1', 'er own'])
    # Every weapon, hurt by it or not; and the element as the blow has it
    for w in WEAPONS:
        case(there + [o for d in (0, 1, 0x1FF, 0x100) for strikes in (0, 1, 2) for o in (hit('hit', w, 0, d, 0, 12), 'er strikes %x' % strikes, 'er take h 1e 2 0', 'er take h 3 1 1')])
    # Hit by another than the one it holds: the way is of the one, the rest of the other
    for l in (0, 3, 12):
        case(there + [hit('hit', 9, 1, 0, 3 << 28, 5, (9, 9, 9), (-1, 4, 2)), hit('other', 7, 0, 6, 0, l, (0, 1, 2), (5, 6, 7)), 'er take o 14 1 1', 'er take o 14 1 0',
                      hit('hit', 9, 1, 0, 3 << 28, 5, (9, 9, 9), (0, 4, 0)), 'er take o 14 1 1'])
    case(there + [hit('hit', 5, 0, 1, 3 << 28), 'er take h ffffffff 1 1', 'er own', 'er take h 7 ffffffff 80000000'])
    usual = hit('hit', 7, 0, 3, 0)
    case([usual, 'er plain 2ac2d4', 'er take h c 1 1'])   # its effects stopped for real
    for at in ('4f5390', '2afa70'):
        case([usual, 'er plain ' + at, 'er take h c 1 1'], 'notported@' + at)
    case([usual, 'er plain 4fad90', 'er take h c 1 1', 'er own'], 'notported@4fad90')
    case([usual, 'er link nowhere', 'er take h c 1 0'], 'fault@115c74')
    case([hit('hit', 5, 0, 1, 3 << 28, 0), 'er link nowhere', 'er take h c 1 0'], 'fault@4fc4a8')
    case([usual, 'er unhit', 'er own'], 'fault@4fb508')
    return out


def dead():
    """What no input can make the original do, by why."""
    return [w for why in {
        'a number the code has just set is compared': [(0x004FB7D8, 'failed'), (0x004FB834, 'held')],
        '0x004FB4FC never gives the reaction 3': [(0x004FC2A4, 'held'), (0x004FC2A8, 'held')],
        'the frames are at least 1 from 0x004FC254 on': [(at, 'held') for at in (0x004FC3F4, 0x004FC3F8, 0x004FC45C, 0x004FC460)],
    }.values() for w in why]


def _run(c, name, ways, functions):
    startup_run.run(c, name, cases_of(ways), functions=functions, dead=[w for w in dead() if any(a <= w[0] < a + n for a, n in functions)], start=medium())


@test('enemy_react_which', sources=startup_run.SOURCES + ME)
def enemy_react_which(c):
    _run(c, 'enemy_react_which', ask_ways(), ANSWERS)


@test('enemy_react_way', sources=startup_run.SOURCES + ME)
def enemy_react_way(c):
    _run(c, 'enemy_react_way', way_ways(), WAYS)


@test('enemy_react_parts', sources=startup_run.SOURCES + ME)
def enemy_react_parts(c):
    _run(c, 'enemy_react_parts', part_ways(), PARTS)


@test('enemy_react_take', sources=startup_run.SOURCES + ME)
def enemy_react_take(c):
    _run(c, 'enemy_react_take', take_ways(), TAKES)
