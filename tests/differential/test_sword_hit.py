"""What Link's sword does as it touches something (src/game/player/sword_hit.cpp, docs/link.md, "What his sword touches") against the original in
Unicorn: the method his sword's action is told by (0x0031EBA0), and the answer of the actor whose shape it touched (0x0014FF9C, 0x0014E9A0), with
the sounds, the light and the effect the original's own. tests/objects/sword_hit_read.py has the operations."""
import itertools
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_effect_links import MADE_UP  # noqa: E402
from test_link_body import NORMAL  # noqa: E402
from test_link_step import ME as STEP, READY  # noqa: E402

ME = ['tests/differential/test_sword_hit.py'] + STEP
F = lambda v: v if isinstance(v, str) else '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
FS = lambda *v: ' '.join(F(x) for x in v)
NAN, INF, NEG_INF, NEG_ZERO, LEAST = '7fc00000', '7f800000', 'ff800000', '80000000', '1'
SWING, BACK, WALK, COMPETE = 0x2A, 0x2B, 0x2C, 0x2D
GOES_ON, HELD, QUIET, UNDER = 1, 4, 0x10, 0x800000   # the bits of the mark
METAL, WOOD, GLASS = 5, 3, 7
HEARD = 'pscall param SE_X'   # the sounds' state
COMMON = link_file.user([{'set': 'goes on', 'scale': int(F(1.5), 16), 'turn': [int(F(v), 16) for v in (0.5, 1.0, -2.0)], 'move': [int(F(v), 16) for v in (1.0, 2.0, 3.0)]}],
                        [('ReactInvalid', 0, 0)])
HIM = (10.0, 2.0, -7.0)


def start():
    """Link with the models of what he uses, sounds that can start, and his effects their own but for the emitters."""
    made = [o for o in READY[:READY.index('lk effects') + 1] if o != 'emake 1 1']   # the made-up sets are given to the system itself
    at = made.index('eheap 200000')
    made[at:at + 2] = MADE_UP[1:MADE_UP.index('ehold') + 1]
    at = made.index('lnread')
    made[at:at] = ['lnsys 1', 'lnput e ' + link_file.effects([('CommonUser', COMMON)]).hex()]   # looked in before the game's
    return made + ['lst on', 'lz library', 'popen 3 1 6000001 7 1 1 0 0', 'sinfo 1 0 0', 'sid SE_OBJ_REFLECT_SWORD 1234', 'sid SE_OBJ_REFLECT_SWORD_WOOD 1235',
                                                    'ssnd 0 0 0', 'lnreal'] + ['lnemit %x %x 1' % (i, 5 + i) for i in range(4)] + ['sw make']


def put(**v):
    return 'sw put ' + ' '.join('%s %s' % (k, a if isinstance(a, str) else '%x' % a) for k, a in v.items())


def him(state=SWING, way=0, place=HIM, part=0, **more):
    """In that state, there, turned that way; what the action keeps as it was before anything was met."""
    return put(state=state, way=way, atx=F(place[0]), aty=F(place[1]), atz=F(place[2]), part=part, **{**dict(mark=0x77, pause=0, on=0, m156=0x55, request=0xFFFE, effect=0xFF), **more})


def met(mark=0, surface=METAL, at=(10.0, 2.0, -6.0), place=(10.5, 2.5, -6.5), number='h', kind=0x1F):
    return 'sw met %s %x %x %s %s' % (number, mark, kind | surface << 5, FS(*at), FS(*place))


def surfaces():
    """Each kind of surface there may be, in each state of the sword's and two that aren't, with a mark and without."""
    ops = []
    for surface in range(0x40):
        for state in (SWING, WALK) if surface > 9 else range(0x29, 0x31):
            ops += [him(state), met(0, surface), HEARD]
    return ops + [him(0xFFFF), met(), him(0x7FFF), met(), him(0x12A), met()]


def marks():
    """The mark's bits, each alone and together, in each state; he stands on what he touches, or on another."""
    ops = []
    for state in range(0x29, 0x2F):
        for bits in itertools.chain((1 << i for i in range(32)), (a | b | c | d for a in (0, GOES_ON) for b in (0, HELD) for c in (0, QUIET) for d in (0, UNDER))):
            ops += [him(state, on='h' if bits & 1 or bits == UNDER else 0x123), met(bits)]
        ops += [him(state, on='h'), met(UNDER | QUIET, number='h'), him(state, on=0), met(UNDER, number='0'), him(state, on=0x400001), met(UNDER, number='400001')]
    return ops


def effects():
    """The effects of the sword held, ended as he is stopped: neither, either, both, and one that is another's by now."""
    going = 'sw rebound 0 %x %s' % (WOOD << 5, FS(1, 2, 3))
    ops = [him(), going, put(pause=0), going]
    pairs = (('n 0', 'n 0'), ('0 1', 'n 0'), ('n 0', '1 2'), ('0 1', '1 2'), ('0 2', '1 2'), ('1 2', '0 1'))
    for state, bits, (c, d) in itertools.product((SWING, BACK, WALK, COMPETE), (0, GOES_ON, HELD, HELD | GOES_ON), pairs):
        ops += [him(state, pause=9), 'sw pair c ' + c, 'sw pair d ' + d, met(bits)]
    return ops


def ways():
    """Before him, behind him and beside him, by the way he looks; places with a number that is none, or none away."""
    r = random.Random(518)
    ops = []
    near = lambda x, y, z: (HIM[0] + x, HIM[1] + y, HIM[2] + z)
    for state in (SWING, BACK, WALK, COMPETE, 0x2E):
        for way in (0, 0x40000000, 0x80000000, 0xC0000000, 0x12345678):
            for at in ((0, 0, 1), (0, 0, -1), (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, 0, 0), (0, -5, 0.001), (0, -5, -0.001)):
                ops += [him(state, way), met(0, 0, near(*at))]
    for state, k, v in itertools.product((SWING, WALK), range(3), (NAN, 'ffc00000', INF, NEG_INF, NEG_ZERO, LEAST, '7f7fffff', 'ff7fffff')):
        at = list(map(F, near(1, 1, 1)))
        at[k] = v
        ops += [him(state, 0x20000000), met(0, 0, at)]
        ops += [him(state, 0x20000000, [v if i == k else a for i, a in enumerate(HIM)]), met(0, 0, near(1, 1, 1))]
    for _ in range(150):
        ops += [him(r.choice((SWING, BACK, WALK, COMPETE)), r.getrandbits(32)), met(r.getrandbits(3), 0, near(*(r.uniform(-2, 2) for _ in range(3))))]
    return ops


def answers():
    """The answer of whose shape it is: each surface with each sword; again before its 22 frames are over; what has sounds of its own, what the table doesn't have."""
    ops = [him()]
    for surface, sword in itertools.product((0, 2, WOOD, 4, METAL, 6, GLASS, 8, 9, 10, 0x25, 0x3F), range(4)):
        ops += [put(pause=0, effect=0xFF), 'sw rebound %x %x %s' % (sword << 26 | 0x40000000, surface << 5, FS(sword, surface, -1.5)), HEARD]
    for v in (1, 22, 0x80, 0xFF):
        ops += [put(pause=v), 'sw rebound 0 %x 0 0 0' % (METAL << 5)]
    ops += [put(pause=0), 'sw rebound 0 %x 0 0 0' % (METAL << 5), 'sw rebound 0 %x 0 0 0' % (METAL << 5)]
    # The light: not over one that ranks higher; the word at +0x11C with every other bit, and as a number that is none
    for effect in (0, 6, 7, 0xF):
        ops += [put(pause=0, effect=effect), 'sw rebound 0 a0 ' + FS(4, 5, 6)]
    for part in (0xF3FFFFFF, 0xF7FFFFFF, 0xFBFFFFFF, 0xFFFFFFFF, 0x7FC00000, 0x7F800001):
        ops += [put(pause=0, effect=0xFF), 'sw rebound %x a0 %s' % (part, FS(NAN, INF, NEG_ZERO)), him(part=part), met()]
    ops += ['sw actor m 400001']
    for bits in (0, QUIET, 0xFFFFFFEF, 0xFFFFFFFF):
        for number in ('h', '400001', '400002', '0'):
            ops += [put(pause=0), 'sw hits 0 %s %x a0 %s' % (number, bits, FS(1, 2, 3)), HEARD]
    ops += [him(), met(number='400001'), met(number='400002'), met(number='0')]
    return ops


def asked():
    """A ball in the sword's way asks its target, and that tells the action: near enough or not, before him and behind him, his own and another's."""
    ops = ['sw actor m 400001']
    for state in (SWING, WALK):
        for z in (-9.5, -8.5, -6.0, -5.0, -3.0, 5.0):
            for number, bits, surface in (('400001', 0, METAL), ('400001', GOES_ON, 0), ('0', 0, WOOD), ('h', 0, METAL)):
                ops += [him(state, part=0x44000000), 'sw shape %s %s' % (FS(10.0, 2.0, -7.0), FS(3.0, 2.0)), 'sw ask %s %x %x %s %s' % (number, bits, surface << 5, F(0.5), FS(10.0, 2.5, z))]
    return ops


FUNCTIONS = [(0x0031EBA0, 0x20C), (0x0014FF9C, 0x4C), (0x0014E9A0, 0x54), (0x0014EA1C, 0xF8)]   # but its table of ten places


@test('sword_hit', sources=startup_run.SOURCES + ME)
def sword_hit(c):
    go = start()
    cases = [(NORMAL, go + part(), None) for part in (surfaces, marks, effects, ways, answers, asked)]
    # What is not there
    lit = 'sw rebound %x a0 0 0 0'
    cases += [(NORMAL, go + [him(), 'sw gone singleton', lit % 0], 'fault@14ea80'), (NORMAL, go + [him(), 'sw gone singleton', lit % 0x4000000], 'fault@14ea94'),
              (NORMAL, go + [him(), 'sw gone light', lit % 0], 'fault@26f4f0'), (NORMAL, go + [him(), 'sw gone effects', lit % 0x8000000], 'fault@4c8b28')]
    startup_run.run(c, 'sword_hit', cases, functions=FUNCTIONS, start=go,
                    dead=[(0x0031EBE8, 'held'), (0x0014EAB8, 'failed')])   # a static made by another thread meanwhile
