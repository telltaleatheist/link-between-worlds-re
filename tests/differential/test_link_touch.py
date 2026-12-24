"""What each face or actor Link meets is to him (src/game/player/link_touch.cpp; docs/link.md, "What each thing he meets is to him"),
against the original in Unicorn, on a Link made whole from the player's files: every byte of his move part and his speed after each
face and actor, of every kind and surface, at the edges of each compare and with no number; what he keeps of the ground and of the
walls; which floors' heights count; and the Sand Rod's sand under him."""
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
from test_link_made import DRAWN, FILES, ME as MADE, NORMAL, WORLD, start  # noqa: E402

ME = ['tests/differential/test_link_touch.py'] + MADE
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5'] + WORLD + ['lk make', 'lt on']


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


NAN, NEG_NAN, SNAN, INF, NINF = 0x7FC00000, 0xFFC00000, 0x7F800001, 0x7F800000, 0xFF800000
ONE, HALF, UP = 0x3F800000, 0x3F000000, (0, 0x3F800000, 0)
ODD = [0, 0x80000000, 1, 0x80000001, ONE, 0xBF800000, INF, NINF, NAN, NEG_NAN, SNAN, 0x7F7FFFFF, 0xFF7FFFFF]
# About 0.95 (a floor's way up, and two walls' ways alike), 0.001 (the slope) and -0.95 (a ceiling)
STEEP = [0x3F733332, 0x3F733333, 0x3F733334]
SLOPE = [0x3A83126E, 0x3A83126F, 0x3A831270, 0xBA83126E, 0xBA83126F, 0xBA831270]
UNDER = [0xBF733332, 0xBF733333, 0xBF733334]
SURFACES = [0, 6, 9, 0xB, 0xC, 0x10, 0x11, 0x13, 0x16, 0x18, 0x3F]
MOVED = 0x0C0FFEE1   # an actor's number


def number(r, low=-30.0, high=30.0):
    return r.choice(ODD) if r.random() < 0.25 else bits(r.uniform(low, high))


def normal(r):
    pick = r.random()
    if pick < 0.2:
        return (0, r.choice(STEEP + SLOPE + UNDER + [ONE, 0xBF800000, 0, 0x80000000]), 0)
    if pick < 0.35:
        return (r.choice(SLOPE + [0, 0x80000000, NAN, 1]), r.choice([ONE, HALF, 0x3D000000]), r.choice(SLOPE + [0, NAN]))
    if pick < 0.45:
        return tuple(r.choice(ODD) for _ in range(3))
    v = [r.uniform(-1, 1) for _ in range(3)]
    if r.random() < 0.5:
        v[1] = abs(v[1]) + r.choice([0.5, 3.0])
    if r.random() < 0.3:
        v[1] = -abs(v[1]) - r.choice([0.5, 8.0])
    size = sum(a * a for a in v) ** 0.5 or 1.0
    return tuple(bits(a / size) for a in v)


def contact(n=UP, at=(0, 0, 0), m1c=0, kind=0, surface=0, high=0, flags=0, actor=0):
    return 'lt contact %x %x %x %x %x %x %x %x %x %x' % (*n, *at, m1c, kind | surface << 5 | high, flags, actor)


def put(**what):
    places = {'m164': 0x164, 'm165': 0x165, 'm168': 0x168, 'm16b': 0x16B, 'x1d4': 0x1D4, 'y1d4': 0x1D8, 'm1e0': 0x1E0, 'count': 0x1F4,
              'room': 0x1F8, 'flags': 0x324, 'm01': 0x325, 'm04': 0x328, 'actor': 0x338, 'surface': 0x33C, 'm1c': 0x340, 'm20': 0x344,
              'walls': 0x3CC, 'actors': 0x3F8, 'mb4': 0x3FC, 'm4b8': 0x4B8, 'm4b9': 0x4B9, 'm4ba': 0x4BA, 'kx': 0x4C0, 'ky': 0x4C4,
              'kz': 0x4C8, 'm4cc': 0x4CC, 'm534': 0x534, 'm538': 0x538}
    return 'lt put ' + ' '.join('%x %x' % (places[k], v) for k, v in what.items())


def him(speed=None, wall=None, flippers=None, place=None, angle=None, sand=None):
    out = []
    for at, values in ((0x3DC, speed), (0x3D0, place)):
        if values is not None:
            out += ['%x %x' % (at + 4 * i, v) for i, v in enumerate(values)]
    out += ['%x %x' % (at, v) for at, v in ((0x5B0, wall), (0x4A4, flippers), (0x3E8, angle), (0x624, sand)) if v is not None]
    return 'lt him ' + ' '.join(out)


def clear(r):
    """What the listeners keep, as after 0x003402A8 or with a drawn number."""
    return put(count=r.choice([0, 0, 1, 2]), m164=r.choice([0, 0, 0, 1, 0x80]), m168=r.choice([0, 0, 1]), flags=r.choice([0, 0, 1, 2, 3, 4, 6, 8, 9, 0xC]),
               m1c=r.choice([bits(-99999.0), 0, bits(2.0), NAN]), m4b8=0, m4b9=0, m4ba=0, m16b=0, m165=0, m1e0=0, walls=r.choice([0, 0, 1]),
               actors=r.choice([0, 0, 1]), mb4=0, m534=0xEE, m538=r.choice([0, MOVED]), m4cc=0)


def keep(r):
    return put(kx=r.choice([0, 0x80000000, 1, bits(0.5), NAN, bits(-1.0)]), ky=r.choice([0, 0, bits(1.0)]), kz=r.choice([0, 0, bits(-0.5)]))


# A patch in place 1 with pieces in places 2 and 3; an actor of the kind 0x11 in place 4, of 0x19 in place 5
NUM = {i: i << 22 | 0x101 * i + 7 for i in range(8)}
AT0 = (bits(10.0), bits(2.0), bits(-20.0))


def box(x0, y0, z0, x1, y1, z1):
    return tuple(bits(v) for v in (x0, y0, z0, x1, y1, z1))


def piece(i, on=1, which=0, boxes=3, first=box(-1e4, -1e4, -1e4, 1e4, 1e4, 1e4), second=box(1, 1, 1, -1, -1, -1)):
    return 'lt piece %x %x %x %x %s %s' % (i, on, which, boxes, ' '.join('%x' % v for v in first), ' '.join('%x' % v for v in second))


def actor(i, kind=1, gone=0, type_=0, n=None):
    return 'lt actor %x %x %x %x %x' % (i, NUM[i] if n is None else n, gone, kind, type_)


def patch(i, tiles, count=None):
    return 'lt patch %x %x %s' % (i, (len(tiles) if count is None else count) & 0xFFFF, ' '.join('%x' % v for v in tiles))


SAND = [actor(1, type_=1), actor(2, type_=2), actor(3, type_=2), patch(1, [NUM[2], NUM[3]]), piece(2), piece(3, on=0),
        him(sand=NUM[1], place=AT0, angle=0x20000000)]


def case_list(body):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    body(case)
    return out


def told(case):
    r = random.Random(476)
    # Every kind of thing, with the surfaces that matter and one that doesn't
    for kinds in (range(0, 8), range(8, 16), range(16, 24), range(24, 32)):
        ops = []
        for k in kinds:
            for s in SURFACES if k < 12 else (0, 0x10, 0x13):
                ops += [clear(r), keep(r), 'lt state %x' % r.choice([0, 2, 0x4E, 0x17]), contact(normal(r), kind=k, surface=s, m1c=number(r), actor=r.getrandbits(3), flags=r.choice([0, 2])), 'lt tell']
        case(ops)
    # The ways: at each edge, up and down, for each kind that asks
    for k in (1, 2, 3, 4, 5, 7):
        ops = []
        for y in STEEP + SLOPE + UNDER + ODD:
            s = r.choice([0xB, 0xC, 6, 0x16]) if k == 7 else r.choice([0, 0xB, 0x16, 0x13])
            ops += [clear(r), put(flags=r.choice([0, 1, 8]), m164=r.choice([0, 1]), m168=r.choice([0, 0, 1])), him(speed=[number(r) for _ in range(3)], wall=r.choice([ONE, ONE, 0x3F7FFFFF, 0, NAN])),
                    contact((0, y, 0), kind=k, surface=s, m1c=number(r), actor=r.getrandbits(3)), 'lt tell']
        case(ops)
    ops = []
    for a in SLOPE + [NAN, INF, 0x80000000]:
        for n in ((a, ONE, 0), (0, ONE, a), (a, ONE, a)):
            ops += [put(flags=0, m164=0, m1c=NINF), him(speed=(ONE, ONE, ONE)), contact(n, kind=1, high=r.choice([0, 0x800, 0x1000, 0x1800, 0x2000, 0x8000, 0xA000, 0xB000]), actor=5), 'lt tell']
    case(ops)
    # The speed downward or up as he lands, for each kind that is a floor
    ops = []
    for v in ODD + [bits(-3.0), bits(3.0)]:
        for k, s in ((1, 0), (1, 0x16), (2, 0), (6, 0x18), (7, 6), (7, 0xB), (7, 0xC), (4, 0)):
            ops += [put(flags=r.choice([0, 2, 6, 4]), m164=0, m1c=NINF, m1e0=0), him(speed=(ONE, v, ONE)), contact(kind=k, surface=s), 'lt tell']
    case(ops)
    # What is over him, taken only while +0x164 is set and nothing is under him (+0x324's bits 1 and 8, +0x168)
    ops = [put(m538=MOVED)]
    for flags in (0, 1, 8, 9, 6):
        for m168 in (0, 1):
            for m164 in (0, 1):
                for y in (0xBF800000, NEG_NAN, UNDER[1], UNDER[2]):
                    ops += [put(m164=m164, m168=m168, flags=flags, m04=0, surface=0, actor=0, m20=0, m165=0), contact((0, y, 0), kind=4, surface=6, actor=3), 'lt tell']
    case(ops)
    # The numbers of the actors touched: new, known, and no room
    ops = [put(count=0)]
    for n in (0, 5, 0, 5, 7, 9, 7, 0xFFFFFFFF):
        ops += [contact(kind=2, actor=n), 'lt tell']
    ops += [put(count=0x3F), contact(kind=2, actor=0x1234), 'lt tell', contact(kind=2, actor=0x5678), 'lt tell', contact(kind=2, actor=0x1234), 'lt tell', put(count=2, room=1), contact(kind=2, actor=0x999), 'lt tell', put(room=0x40)]
    # While +0x164 is set: each of the three that put it aside
    for m164 in (0, 1, 0x80):
        for flags, surface, n, m538 in ((2, 0, 1, 0), (0, 0x11, 1, 0), (0, 0, 7, 7), (0, 0, 0, 0), (0, 0, 7, 8), (0xFFFFFFFD, 0x12, 1, 2)):
            ops += [put(m164=m164, m538=m538, flags=0, m1c=NINF), contact(kind=1, surface=surface, flags=flags, actor=n), 'lt tell']
    case(ops)
    # The surface 0x13: by his state, the kind, the sand, what he kept of it, and in the state 0x17 an actor of the kind 0x11
    ops = SAND + [actor(4, kind=0x11)]
    for st in (0, 2, 0x4E, 0x17, 1, 0x16, 0x18):
        for k in (1, 2, 3, 4, 8):
            ops += ['lt state %x' % st, keep(r), put(m164=1), him(speed=[number(r) for _ in range(3)]), contact(normal(r), kind=k, surface=0x13, actor=r.getrandbits(3)), 'lt tell']
    case(ops)
    ops = [him(sand=0)]
    for i in range(140):
        kept = [r.choice([0, bits(r.uniform(-1, 1)), NAN]) for _ in range(3)]
        ops += ['lt state %x' % r.choice([0, 1]), put(m164=0, flags=0, kx=kept[0], ky=kept[1], kz=kept[2]), him(speed=[number(r) for _ in range(3)]),
                contact((bits(r.uniform(-1, 1)), bits(r.uniform(-1, 0)), bits(r.uniform(-1, 1))), kind=1, surface=0x13), 'lt tell']
    # as much against his speed as the one kept
    ops += [put(kx=ONE, ky=0, kz=0), him(speed=(ONE, 0, 0)), contact((ONE, 0, ONE), kind=1, surface=0x13), 'lt tell']
    case(ops)
    for present in ([actor(4, kind=0x11)], [actor(4, kind=0x11, gone=1)], ['lt empty 4'], [actor(4, kind=0x12)]):
        case(['lt state 17', him(sand=0)] + present + [keep(r), contact((ONE, 0, 0), kind=1, surface=0x13), 'lt tell'])
    # Pointers that are not there
    case(['lt gone speed', put(flags=0, m164=0), contact(kind=1), 'lt tell'], 'fault@3429fc')
    case(['lt gone wall', contact((ONE, 0, 0), kind=7, surface=0xC), 'lt tell'], 'fault@342968')
    case(['lt gone player', put(m164=0), contact((ONE, 0, 0), kind=1, surface=0x13), 'lt tell'], 'fault@342ad4')
    case(['lt gone machine', put(m164=0), contact((ONE, 0, 0), kind=1, surface=0x13), 'lt tell'], 'fault@342ad8')
    case(['lt gone speed', him(sand=0), 'lt state 0', put(kx=ONE), contact((ONE, 0, 0), kind=1, surface=0x13), 'lt tell'], 'fault@342b4c')


def kept(case):
    r = random.Random(4760)
    # 0x0038ADC0: the floor or slope under him, the higher of two, and what is over him
    ops = []
    for i in range(220):
        k = r.randrange(32)
        ops += [put(flags=r.getrandbits(8), m01=r.getrandbits(8), m04=r.getrandbits(32), surface=r.getrandbits(8), m1c=number(r), actor=r.getrandbits(32), m20=r.getrandbits(8)),
                contact(normal(r), m1c=number(r), kind=k, surface=r.choice(SURFACES), high=r.randrange(32) << 11, actor=r.getrandbits(32)), 'lt take %x' % (i % 3 == 0)]
    for v in ODD + [bits(2.0)]:
        ops += [put(m1c=bits(2.0)), contact(m1c=v, kind=1), 'lt take 0', put(m1c=v), contact(m1c=bits(2.0), kind=1), 'lt take 0', put(m1c=v), contact(m1c=v, kind=1), 'lt take 0',
                contact((0, v, 0), kind=3, surface=4, actor=9), 'lt take 1']
    for a in SLOPE + [NAN, INF, NINF, 0x80000000]:
        for n in ((a, ONE, 0), (0, ONE, a)):
            ops += [put(flags=0, m1c=0), contact(n, m1c=0, kind=r.choice([2, 3, 6, 7])), 'lt take 0']
    for high in range(32):
        ops += [put(flags=0, m1c=0), contact(kind=1, high=high << 11), 'lt take 0']
    case(ops)
    # 0x00340470: the walls, those nearly the same, how many there is room for, and their actors
    ops = []
    for i in range(160):
        ops += [put(walls=0, actors=0, mb4=0) if i % 14 == 0 else put(mb4=0),
                contact(normal(r), kind=r.randrange(8), flags=r.choice([0, 0x4000, 0x2000000, 0x2004000, 0xFFFFFFFF, 0xFDFFBFFF]), actor=r.choice([0, 1, 2, 3, r.getrandbits(32)])), 'lt add']
    case(ops)
    ops = []
    for y in STEEP + [NAN, INF, NINF, 0x80000000, ONE]:
        ops += [put(walls=0, actors=0), contact((0, ONE, 0), kind=1, actor=1), 'lt add', put(mb4=0), contact((0, y, 0), kind=5, actor=2), 'lt add']
    # Ten walls that differ, then one more with a new actor; ten actors, then one more
    ways = [((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1), (0.6, 0.6, 0.53), (-0.6, -0.6, -0.53), (0.6, -0.6, 0.53), (-0.6, 0.6, -0.53), (0.6, 0.6, -0.53), (-0.6, -0.6, 0.53))[i] for i in range(12)]
    ops += [put(walls=0, actors=0)] + [x for i, n in enumerate(ways) for x in (contact(tuple(bits(v) for v in n), kind=3 + i % 4, actor=100 + i), 'lt add')]
    for walls, actors in ((10, 9), (10, 10), (9, 10), (0, 10), (0, 9)):
        for kind, flags in ((5, 0), (1, 0), (1, 0x4000)):
            ops += [put(walls=walls, actors=actors, mb4=0), contact((ONE, ONE, ONE), kind=kind, flags=flags, actor=0x777), 'lt add']
    case(ops)
    # 0x003417D8 and 0x00342764: which floors ahead count, and their height
    ops = [actor(5, kind=0x19), actor(6, kind=0x18), actor(7, kind=0x19, gone=1)]
    numbers = [0, NUM[5], NUM[6], NUM[7], NUM[5] + 1, NUM[4]]
    for k in range(32):
        for s in (0, 0xB, 0xC, 0x16):
            ops += [put(x1d4=0, y1d4=bits(1.0)), him(flippers=r.choice([0, 1])), contact(at=(number(r), bits(r.choice([0.5, 2.0])), number(r)), kind=k, surface=s, actor=r.choice(numbers)), 'lt ask', 'lt water']
    for kind, s in ((7, 0xC), (7, 0xB), (6, 0xC), (7, 0x2C)):
        for f in (0, 1, 2, 0x80000000):
            ops += [put(y1d4=0), him(flippers=f), contact(at=(ONE, ONE, ONE), kind=kind, surface=s), 'lt ask', 'lt water']
    for n in numbers:
        ops += [put(y1d4=0), contact(at=(ONE, ONE, ONE), kind=1, actor=n), 'lt ask']
    for a in ODD:
        for b in (a, ONE, NAN, 0):
            ops += [put(y1d4=a), contact(at=(bits(3.0), b, bits(4.0)), kind=2), 'lt ask']
    case(ops)
    case(['lt gone player', contact(kind=7, surface=0xC), 'lt ask'], 'fault@52ee94')
    case(['lt gone actors', contact(kind=1), 'lt ask', contact(kind=1, actor=NUM[5]), 'lt ask'], 'fault@52fba8')


def sand(case):
    r = random.Random(47600)
    # 0x005373A0: each side of a piece's box, from both of its boxes
    ops = [actor(2, type_=2)]
    low, high = (-1.0, -2.0, -3.0), (4.0, 5.0, 6.0)
    ops += [piece(2, first=box(*low, *high))]
    inside = [1.0, 1.0, 1.0]
    for axis in range(3):
        for edge in (low[axis], high[axis]):
            for near in (bits(edge), bits(edge) - 1, bits(edge) + 1, NAN, INF, NINF):
                p = [bits(v) for v in inside]
                p[axis] = near
                ops.append('lt has 2 %x %x %x' % tuple(p))
    for edge in (0, 0x80000000, 1, 0x80000001, 0x800000):
        ops += [piece(2, first=box(0, 0, 0, 0, 0, 0)), 'lt has 2 %x %x %x' % (edge, edge, edge), piece(2, first=tuple([edge] * 6)), 'lt has 2 0 0 0', 'lt has 2 80000000 80000000 80000000']
    for _ in range(150):
        ops += [piece(2, on=r.choice([0, 1, 1, 1, 0x80]), which=r.choice([0, 0, 1, 0xFF]), boxes=r.choice([0, 1, 2, 3, 3]),
                      first=tuple(number(r, -3, 3) if i < 3 else number(r, 0, 6) for i in range(6)),
                      second=tuple(number(r, -3, 3) if i < 3 else number(r, 0, 6) for i in range(6))),
                'lt has 2 %x %x %x' % tuple(number(r, -1, 4) for _ in range(3))]
    case(ops)
    # 0x00145B68: no number, no actor, not of the type, gone; a patch's pieces, more than its room, none
    at = '%x %x %x' % AT0
    ops = SAND + ['lt under %s 0' % at, 'lt under %s %x' % (at, NUM[1]), 'lt under %s %x' % (at, NUM[1] + 1), 'lt under %s %x' % (at, NUM[2]), 'lt under %s %x' % (at, NUM[6])]
    ops += [actor(1, type_=1, gone=1), 'lt under %s %x' % (at, NUM[1]), actor(1), 'lt under %s %x' % (at, NUM[1]), actor(1, type_=1), patch(1, [NUM[2], NUM[3]])]
    for tiles, count in (([], 0), ([NUM[2]], -1), ([NUM[2]], -0x8000), ([0], 1), ([NUM[3]], 1), ([NUM[1]], 1), ([NUM[3], NUM[2]], 2), ([NUM[3], NUM[2]], 1), ([NUM[3]] * 16, 20),
                         ([NUM[2]] + [NUM[3]] * 15, 18), ([NUM[3]] * 15 + [NUM[2]], 16)):
        ops += [patch(1, tiles, count), 'lt under %s %x' % (at, NUM[1])]
    case(ops)
    # 0x0052EA80: a step before him and behind, 1.5 down, by the way he faces
    ops = SAND[:-1] + [him(sand=0, place=AT0, angle=0), 'lt near', him(sand=NUM[1])]
    for i in range(60):
        angle = r.choice([0, 0x40000000, 0x80000000, 0xC0000000, r.getrandbits(32)])
        where = [10.0 + r.choice([-1.0, 0.0, 1.0]), 0.5, -20.0 + r.choice([-1.0, 0.0, 1.0])]
        ops += [piece(2, first=box(where[0] - 0.4, where[1] - 0.1, where[2] - 0.4, where[0] + 0.4, where[1] + 0.1, where[2] + 0.4)), him(angle=angle), 'lt near']
    for angle in (0, 0x40000000, 0x80000000, 0xC0000000):
        for dx, dz in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            ops += [piece(2, first=box(9.9 + dx, 0.4, -20.1 + dz, 10.1 + dx, 0.6, -19.9 + dz)), him(angle=angle), 'lt near']
    case(ops)
    case(SAND + ['lt guard 1', 'lt near', 'lt under %s %x' % (at, NUM[1])])


# A type's record is made on the first ask: 0x00100174 answers not 0 then
SAND_DEAD = [(0x00145BB4, 'held'), (0x00145C58, 'held')]


# The search of the actors touched asks for none past its count, which it has just been told is above 0
TOLD_DEAD = [(0x00342828, 'failed'), (0x0034282C, 'held')]


def run(c, name, body, functions, dead=()):
    startup_run.run(c, name, case_list(body), functions=functions, dead=list(dead), start=READY)


@test('link_touch', sources=startup_run.SOURCES + ME)
def link_touch(c):
    run(c, 'link_touch', told, [(0x003427F0, 8), (0x003427F8, 1068)], TOLD_DEAD)


@test('link_touch_kept', sources=startup_run.SOURCES + ME)
def link_touch_kept(c):
    run(c, 'link_touch_kept', kept, [(0x0038ADC0, 340), (0x00340470, 360), (0x003417D8, 224), (0x00342764, 60)])


@test('link_touch_sand', sources=startup_run.SOURCES + ME)
def link_touch_sand(c):
    run(c, 'link_touch_sand', sand, [(0x0052EA80, 192), (0x00145B68, 384), (0x005373A0, 196)], SAND_DEAD)
