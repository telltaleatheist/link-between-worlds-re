"""How Link stands and moves, and him as a painting, made (src/game/player/player_move.cpp, flat_link.cpp; docs/link.md, "How he stands
and moves", and docs/link-models.md, "The painting"), against the original in Unicorn, from the player's files: the object and the flat
Link by every byte, the painting and its bow with their animators; then what clears it and what sets it as he comes in at a door, on
drawn numbers in every field; then no room and nulls."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_move_read  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_body import MADE as BODY_READY, ME as BODY, NORMAL  # noqa: E402

ME = ['tests/differential/test_link_move.py'] + BODY
# The lights' object, for the number both his models' materials take from it
READY = BODY_READY + ['mbb18 3 5', 'lb make', 'lw on']


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


FRESCO, BOW = 'World/Actor/FrescoBase.bch', 'World/PlayerItem/FlatLightBow.bch'
FLAT, NOT_FLAT = (0, 0x3F7FFFFF, 0x3F800001, 0x7FC00000, 0xBF800000), 0x3F800000   # his +0x5B0
ODD = [0, 0x80000000, 1, 0x3F800000, 0xBF800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0x7F7FFFFF, 0xFFFFFFFF]


def drawn(r):
    """A number in every field of the object."""
    out, places = [], sorted(link_move_read.FIELDS)
    for i in range(0, len(places), 60):
        words = ['%x %x' % (at, r.choice(ODD) if r.random() < 0.2 else r.getrandbits(32) if r.random() < 0.5 else bits(r.uniform(-300, 300)))
                 for at in places[i:i + 60]]
        out.append('lw put ' + ' '.join(words))
    return out


def him(r, wall):
    at = [bits(r.uniform(-300, 300)) for _ in range(3)]
    if r.random() < 0.3:
        at[r.randrange(3)] = r.choice(ODD)
    return 'lw him ' + ' '.join('%x %x' % p for p in ((0x3D0, at[0]), (0x3D4, at[1]), (0x3D8, at[2]), (0x2CC, r.getrandbits(32)), (0x5B0, wall)))


def cases():
    out = []
    r = random.Random(426)

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    case([him(r, NOT_FLAT), 'lw make', 'lw ask 194', 'lw drop'])
    # Twice: the picture's size and the bow's states are in the files, which the second is made from as the first left them
    case(['lw make', him(r, NOT_FLAT), 'mbb18 3 7', 'lw make'])
    case(['mbb18 1', 'lw make'])
    case(['mbb18 0', 'lw make'], 'fault@522ddc')
    # In at a door, just made and then with a number in every field; with him flat on a wall his good places are as they were
    ops = ['lw make', him(r, NOT_FLAT), 'lw world 1 2 fffd 1', 'lw enter']
    for i in range(24):
        ops += drawn(r) + ['lw speed %x' % r.getrandbits(32), him(r, FLAT[i % len(FLAT)] if i % 3 == 2 else NOT_FLAT), 'lw world %x %x %x %x' % (r.getrandbits(8), r.getrandbits(32), r.getrandbits(16), r.getrandbits(8)), 'lw enter']
    case(ops)
    ops = ['lw make']
    for _ in range(12):
        ops += drawn(r) + ['lw speed %x' % r.choice(ODD), 'lw forget'] + drawn(r) + ['lw still'] + drawn(r) + ['lw ground 0', 'lw ground 1', 'lw forget', 'lw still', 'lw forget']
    case(ops)
    # The questions about each thing in his way: every kind; and ways that face the one he keeps, nearly, or not
    ops = ['lw make'] + ['lw ask 1a4 %x 0 0 0' % (r.getrandbits(11) << 5 | k) for k in range(0x20)]
    for on in (0, 1, 0x80):
        for _ in range(60):
            way = [r.uniform(-1, 1) for _ in range(3)]
            size = sum(v * v for v in way) ** 0.5
            way = [v / size for v in way]
            near = [bits(-v * r.uniform(0.9, 1.0)) for v in way] if r.random() < 0.7 else [r.choice(ODD) if r.random() < 0.3 else bits(r.uniform(-1, 1)) for _ in way]
            ops += ['lw put 16d %x 1e8 %x 1ec %x 1f0 %x' % (on, *map(bits, way)), 'lw ask 1b4 0 %x %x %x' % tuple(near)]
        for v in (0xBF733332, 0xBF733333, 0xBF733334, 0x7F800000, 0xFF800000, 0x7FC00000):
            ops += ['lw put 16d %x 1e8 3f800000 1ec 0 1f0 0' % on, 'lw ask 1b4 0 %x 0 0' % v]
        ops += ['lw put 16d %x 1e8 0 1ec 0 1f0 0' % on, 'lw ask 1b4 0 7f800000 0 0']   # no number: 0 times infinity
    case(ops)
    # Something it needs is not there, or has no room
    for name, at in (('model', 0x34427C), ('picture', 0x34468C)):
        case(['lw gone ' + name, 'lw make'], 'fault@%x' % at)
    case(['lw make', 'lw gone his', 'lw forget'], 'fault@340460')
    case(['lw make', 'lw gone world', 'lw enter'], 'fault@340764')
    case(['lw make', 'lw gone world', 'lw him 5b0 0', 'lw enter'])
    # Another file in the place of one of his (the third boot archive's, by number): with none of the names asked for, with no texture, with
    # one bone, with no models; and none at all. The painting's class asked for the first time
    for path, i, at in ((FRESCO, '0', None), (FRESCO, '1', 0x2C13F4), (FRESCO, '-', 0x2D35C0), (FRESCO, '0 bare', 0x53340C), (BOW, '5', None),
                        (BOW, '0', 0x564ACC), (BOW, '0 bare', 0x53340C), (BOW, '0 empty', 0x2D37F4)):
        case(['lw file %s %s' % (path, i), 'lw make'], at and 'fault@%x' % at)
    case(['lw untyped', 'lw make'])
    for room, at in ROOMS:
        case(['rfill %x' % room, 'lw make'], at and 'fault@%x' % at)
    return out


# How much of the heap is left, and where he then stops: with no flat Link he goes on
ROOMS = [(0x560, None), (0x668, 0x566A74), (0x7E8, 0x566394), (0x818, 0x2C2EEC), (0xCE0, 0x432EDC), (0xD70, 0x2D36C4), (0xE60, 0x16A2A8),
         (0xF50, 0x1693D8), (0x1460, 0x2C2EEC), (0x1688, 0x16A2A8), (0x1C58, 0x16A2A8), (0x1EF8, 0x16A2A8), (0x2018, None), (0x2120, None)]
FUNCTIONS = [(0x003441F0, 1216), (0x002D34B4, 0x3F8), (0x002D3950, 0x15C), (0x003402A8, 456), (0x00341328, 180), (0x0038AF14, 72), (0x003441D8, 24), (0x00340704, 416),
             (0x003417D0, 8), (0x003446B0, 4), (0x003418B8, 40), (0x003427A0, 76)]
ADDED = 'an address and 0xC: never 0'
GUARD = "a type's record is made on the first ask: 0x00100174 answers not 0 then"
CLASS = 'an instance of type 2 is of the class it is asked for (made just before by 0x002C2D00, which stops with none)'
FIRST = "the animation has just been started at its first frame, 0"
DEAD = [(0x00344420, 'failed'), (0x002D3644, 'held'), (0x002D3664, 'held'), (0x002D367C, 'failed'), (0x002D3680, 'run'), (0x002D37B0, 'held'),
        (0x002D37B4, 'held')]   # ADDED, GUARD, CLASS * 3, FIRST * 2


@test('link_move', sources=startup_run.SOURCES + ME)
def link_move(c):
    startup_run.run(c, 'link_move', cases(), functions=FUNCTIONS, dead=DEAD, start=READY)
