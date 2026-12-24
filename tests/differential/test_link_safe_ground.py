"""Back to safe ground (src/game/player/link_safe_ground.cpp, and the stage's floor in stage_object.cpp; docs/link.md, "Back to safe
ground"), against the original in Unicorn, on the Link the player's files make, in a made-up room: a floor, a block over part of it under which
he doesn't fit, a piece of the Sand Rod's sand and no floor at all. Every line and ball in order with what it is given, the stage's highest
place, where the lights that follow him are, and every byte of him and of his parts."""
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
from test_collision import ONE as TURN, words  # noqa: E402
from test_collision_shapes import WIDE  # noqa: E402
from test_link_frame import INF, NAN, NEG_INF, b  # noqa: E402
from test_link_good_place import INSIDE, put  # noqa: E402
from test_link_made import NORMAL  # noqa: E402
from test_link_shown import ME as MADE, READY as SHOWN  # noqa: E402

ME = ['tests/differential/test_link_safe_ground.py', 'tests/differential/test_link_good_place.py', 'tests/differential/test_link_frame.py',
      'tests/differential/test_startup.py', 'tests/differential/test_collision.py', 'tests/differential/test_collision_shapes.py'] + MADE
NEG, NEG_NAN, SNAN, LOWEST = 0x80000000, 0xFFC00000, 0x7F800001, 0xFF7FFFFF
SAND, OTHER = 0x800002, 0xC00003   # the numbers of the actors in the table's places 2 and 3


def bits(v):
    return v if isinstance(v, int) and v > 0xFF else b(v)


# A floor from x -10 to 0, 2 high; a block over x -9 to -7 from 2.5 to 3.5, under which he doesn't fit; the sand's top, 2.6 high, round
# (-3, 5), in the second list of things
SLABS = [((-5, 1, 0), (10, 2, 20), 0xA0, 0x40, 0), ((-8, 3, 0), (2, 1, 2), 0xA3, 0x41, 0), ((-3, 2.3, 5), (1, 0.6, 1), 0xA0, SAND, 1)]


def room():
    ops = INSIDE + ['col gone mgr', 'col mgr', 'col rooms']
    for i, (at, size, kind, number, place) in enumerate(SLABS):
        ops += ['col bare', 'col plain %x 8 %x 0 0 ' % (i, kind) + words(*map(float, (*WIDE, *at, *size, *TURN))), 'col room %x ffff' % i, 'col as %x %x 1 0 0' % (i, number), 'col last %x %x' % (i, place)]
    return ops + ['lf room 0 0', 'lsg highest %x %x %x' % (b(7), b(8), b(9))]


# The Link of link_shown, whose things are drawn: put at a place, what of him is shown is made ready
READY = SHOWN + ['lt on', 'lsg on'] + room()

FREE, UNDER, NOWHERE = (-5, 2, 0), (-8, 2, 0), (20, 2, 20)
ON_SAND = (-3, 2, 5)


def place(i, at, water=0, room_of=(1, 2, 3)):
    """His newest place (0) or the i-th older one."""
    base = 0x68 if i == 0 else 0x90 + 0x28 * (i - 1)
    fields = {}
    for k in range(3):
        fields['m%x' % (base + 4 * k)] = bits(at[k])
        fields['m%x' % (base + 0xC + 4 * k)] = bits(at[k] + 0.5 if not isinstance(at[k], int) or at[k] <= 0xFF else at[k])
        fields['m%x' % (base + 0x18 + 4 * k)] = room_of[k]
    fields['m%x' % (base + 0x22)] = 1
    fields['m%x' % (base + 0x24)] = water
    return put(**fields)


def places(newest=FREE, older=(FREE,) * 4, water=(0,) * 5):
    return [place(0, newest, water[0])] + [place(i + 1, at, water[i + 1], (i + 4, 5, 6)) for i, at in enumerate(older)]


def at3(at):
    return '%x %x %x' % tuple(map(bits, at))


def piece(i, number, box, on=1, kind=0x19, type_=2, gone=0, which=0, boxes=3, other=None):
    low, high = box
    low2, high2 = other or box
    return ['lt actor %x %x %x %x %x' % (i, number, gone, kind, type_),
            'lt piece %x %x %x %x ' % (i, on, which, boxes) + ' '.join('%x' % bits(v) for v in (*low, *high, *low2, *high2))]


HERE_BOX = ((-3.5, 1.5, 4.5), (-2.5, 3, 5.5))
AWAY_BOX = ((3, 1.5, 4.5), (4, 3, 5.5))
NO_SAND = ['lt empty 2', 'lt empty 3']


def direct(r):
    """Put at a place: each value of the place and the way, and the lights that follow him."""
    ops = []
    for n, mask in ((0, 0), (1, 0), (1, 1), (1, 2), (1, 3), (3, 0x39), (8, 0xFFFF)):
        ops += ['lsg lights %x %x %x %x %x %x' % (n, mask, b(3), b(0.6), b(0.8), 0), 'lsg put %s %x' % (at3((1, 2, 3)), 0x40000000)]
    for v in (0, NEG, 1, NAN, NEG_NAN, SNAN, INF, NEG_INF, b(1e30), b(-19.5)):
        for i in range(3):
            at = [v if i == k else b(k + 1) for k in range(3)]
            ops += ['lsg put %x %x %x %x' % (*at, r.getrandbits(32)), 'lsg above']
    ops += ['lsg lights 2 f %x %x %x %x' % (b(2), 0, b(1), 0), 'lsg host %s 80000000' % at3((-5, 2, 1))]
    for _ in range(30):
        ops += ['lsg put %x %x %x %x' % (b(r.uniform(-40, 40)), b(r.uniform(-5, 9)), b(r.uniform(-40, 40)), r.getrandbits(32))]
    return ops


def fits(r):
    """Which of his places he is put on: the first he fits on, or the floor under the newest."""
    ops = []
    for n in range(6):   # how many of them, from the newest, are under the block
        older = tuple(UNDER if i + 1 < n else FREE for i in range(4))
        ops += places(UNDER if n else FREE, older) + ['lsg fit']
    for i in range(4):   # only that older one is free
        ops += places(UNDER, tuple(FREE if i == k else UNDER for k in range(4))) + ['lsg fit']
    # the balls answered: each order of a few, and what none lets through
    ops += places()
    for n in range(6):
        ops += ['lsg ball ' + ' '.join(['1'] * n + ['0'] * (n < 5)), 'lsg fit']
    # none fits, over the floor, over nothing, and with numbers that don't compare
    for newest in (UNDER, NOWHERE, (NEG, 2, NEG), (-0.0, NAN, 0), (NAN, 2, 0), (-5, NEG_NAN, 0), (INF, 2, 0), (-5, LOWEST, 0), (-5, NEG, 0), (-5, SNAN, 0), (-5, 30, 0)):
        ops += places(newest) + ['lsg ball 1 1 1 1 1', 'lsg fit']
    for _ in range(40):
        spot = lambda: (r.choice((-8.0, -5.0, -3.0, 20.0, r.uniform(-10, 1))), r.choice((2.0, 2.0, r.uniform(1, 4))), r.choice((0.0, 5.0, r.uniform(-11, 11))))
        ops += places(spot(), tuple(spot() for _ in range(4))) + ['lsg fit']
    return ops


def backs(r):
    """The whole of it, no sand: with hearts and without, the place in this room or another, in water or not."""
    ops = NO_SAND[:]
    for hearts, water, newest in itertools.product((0, 1, 0x80), (0, 1, 0x80), (FREE, NOWHERE, (-3, 2, 5))):
        ops += places(newest, water=(water,) * 5) + ['lsg hearts %x' % hearts, 'lsg back %x' % r.getrandbits(32)]
    # in none of the stage's rooms, or in the room he is in
    for n in (0, 1, 2, 3, 0xFFFFFFFF):
        for newest in (FREE, NOWHERE, (3000, 2, 3000)):
            ops += ['lgp number %x' % n, 'lsg hearts 0'] + places(newest, water=(1, 0, 0, 0, 0)) + ['lsg back 0']
    ops += ['lgp number 0']
    # the older place that fits decides about water and the room
    for i in range(4):
        ops += places(UNDER, tuple(FREE if k >= i else UNDER for k in range(4)), tuple(int(k == i + 1) for k in range(5))) + ['lsg hearts 0', 'lsg back 0']
    ops += places(UNDER, (UNDER,) * 4, (1,) * 5) + ['lsg hearts 0', 'lsg back 0', 'lsg hearts c']
    return ops


def sand(r):
    """The newest place on the sand: onto it as it is now."""
    ops = NO_SAND + places(ON_SAND, water=(1,) * 5) + ['lsg hearts c']
    one = lambda *a, **k: NO_SAND + piece(2, SAND, *a, **k) + ['lsg back 0']
    ops += one(HERE_BOX) + one(AWAY_BOX) + one(HERE_BOX, on=0) + one(HERE_BOX, kind=0x18) + one(HERE_BOX, type_=0) + one(HERE_BOX, type_=1)
    ops += one(HERE_BOX, gone=1) + one(AWAY_BOX, which=1, other=HERE_BOX) + one(HERE_BOX, which=1, other=AWAY_BOX) + one(HERE_BOX, boxes=0)
    # two pieces: either one, or neither
    for first, second in itertools.product((HERE_BOX, AWAY_BOX), repeat=2):
        ops += piece(2, SAND, first) + piece(3, OTHER, second) + ['lsg back 0']
    ops += NO_SAND + piece(3, OTHER, HERE_BOX) + ['lsg back 0']
    # the box's lowest face: he is taken for a tenth higher than the place
    for y in (2.05, 2.1, 2.15, 2.2, 1.9):
        ops += one(((-3.5, y, 4.5), (-2.5, 3, 5.5))) + one(((-3.5, 1, 4.5), (-2.5, y, 5.5)))
    # on the sand and it isn't there to stand on: no hit, or what is hit is not sand
    for at in ((-5, 2, 0), (20, 2, 20), (-3, -30, 5), (-3, 9, 5), (-3, NAN, 5), (NAN, 2, 5)):
        ops += places(at) + NO_SAND + piece(2, SAND, ((-30, -40, -30), (30, 40, 30))) + ['lsg back 0']
    ops += places(ON_SAND) + NO_SAND + piece(2, 0x800009, HERE_BOX) + ['lsg back 0']
    # with no hearts on the sand, in this room and not
    ops += NO_SAND + piece(2, SAND, HERE_BOX) + ['lsg hearts 0']
    for n in (0, 1, 0xFFFFFFFF):
        ops += ['lgp number %x' % n, 'lsg back 80000000']
    ops += ['lgp number 0']
    # the sand's type record made on the first ask
    ops += NO_SAND + piece(2, SAND, HERE_BOX) + ['lt guard 0', 'lsg sand %x %x' % (b(1), SAND), 'lt guard 0', 'lsg back 0', 'lt guard 0', 'lsg sand %x %x' % (b(1), SAND)]
    # his line's listener alone
    for y, number in itertools.product((0, NEG, NAN, NEG_NAN, SNAN, INF, b(2.6)), (0, SAND, 0x800009, OTHER, 0x1400005)):
        ops += ['lsg sand %x %x' % (y, number)]
    ops += NO_SAND + ['lt actor 2 %x 0 19 0' % SAND, 'lsg sand %x %x' % (b(1), SAND)]
    return ops


def floors(r):
    """The floor under a place, and the highest of what the line tells of."""
    ops = []
    for at, layers in itertools.product((FREE, UNDER, NOWHERE, ON_SAND, (-5, 1, 0), (-5, 23, 0), (-5, -5, 0), (-5, NAN, 0), (NAN, 2, 0), (-5, INF, 0)), (0, 1, 2, 3, 0xFFFFFFFF)):
        ops += ['lsg floor %s %x' % (at3(at), layers)]
    values = (0, NEG, 1, b(-1), b(5), b(5) + 1, NAN, NEG_NAN, SNAN, INF, NEG_INF, LOWEST, 0x7F7FFFFF)
    for held, told in itertools.product(values, repeat=2):
        ops += ['lsg highest %x %x %x' % (b(1), held, b(3)), 'lsg met %x %x %x' % (b(4), told, b(6))]
    return ops


def ticks(r):
    """His machine's count while he has no hearts."""
    ops = NO_SAND + places()
    for hearts, count, flag in itertools.product((0, 1, 0x80), (0, 0x94, 0x95, 0x96, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF), (0, 1, 0x80000000)):
        ops += ['lsg hearts %x' % hearts, 'lsg count %x' % count, 'lsg tick %x' % flag]
    ops += ['lsg hearts 0', 'lsg count 93'] + ['lsg htick 0'] * 4
    return ops


def faults():
    def gone(what, at, op, *before):
        return NORMAL, READY + NO_SAND + ['lsg lights 0 0 0 0 0 0'] + places() + list(before) + ['lsg gone ' + what, op], 'fault@%x' % at
    back, put_, water = 'lsg back 0', 'lsg put 0 0 0 0', places(water=(1,) * 5)
    return [gone('map', 0x581D60, back), gone('moves', 0x1DC4FC, back), gone('actors', 0x1DC520, back), gone('moves', 0x341248, put_), gone('him', 0x115C54, 'lsg above'),
            gone('lights', 0x1DE3C4, put_), gone('machine', 0x28F7B0, back, *water), gone('action', 0x2D55D8, back, *water),
            gone('map', 0x2760A4, 'lsg fit', 'lsg ball 1 1 1 1 1'), gone('stage', 0x276160, 'lsg fit', 'lsg ball 1 1 1 1 1'),
            (NORMAL, READY + NO_SAND + ['lsg lights 2 0 0 0 0 0'] + places() + ['lsg nolight 1', put_], 'fault@1de3e8')]


GROUPS = {'direct': direct, 'fits': fits, 'backs': backs, 'sand': sand, 'floors': floors, 'ticks': ticks}
# The functions without the words that stand between their instructions
SEEN = [(0x001DC4C8, 0x1DC7CC - 0x1DC4C8), (0x001DE378, 0x1DE41C - 0x1DE378), (0x00341240, 0x341288 - 0x341240), (0x003425C4, 0x3426D8 - 0x3425C4),
        (0x001DDA48, 0x1DDAE0 - 0x1DDA48), (0x002760A4, 8), (0x002760AC, 0x276188 - 0x2760AC), (0x002771B4, 0x2771F4 - 0x2771B4), (0x00377308, 0x377354 - 0x377308)]


# A type's record is made on the first ask, and 0x00100174 answers not 0 then
# No slot the search gives is empty (0x0052FCA4 passes one over), and the lights' count is read as the loop goes, so a place in it is below it
DEAD = [(0x001DC578, 'held'), (0x001DC594, 'held'), (0x001DE3DC, 'failed'), (0x001DE3E0, 'held'), (0x001DE3E4, 'failed'), (0x001DDA8C, 'held')]


def group(name):
    return [(NORMAL, READY + GROUPS[name](random.Random(491)), None)]


def run(c, name, names, more=(), **how):
    startup_run.run(c, name, [x for n in names for x in group(n)] + list(more), start=READY, **{'functions': (), **how})


@test('link_safe_ground', sources=startup_run.SOURCES + ME)
def link_safe_ground(c):
    run(c, 'link_safe_ground', tuple(GROUPS), faults(), functions=SEEN, dead=DEAD)
