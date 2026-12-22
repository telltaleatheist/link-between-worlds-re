"""The actors made from the queue's records, set up, run and deleted once a frame (0x004C5100 and what it calls, and the
making at once 0x004C4AF4: src/game/common/actor_queue.cpp), each against the original in Unicorn after main. The actors
themselves are stand-ins, the same on both sides (tests/objects/actor_make.py). docs/stages.md, "The actors made, ported"."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import FULL_HEAP, NORMAL, NOTHING, ORIGIN, stage_paths  # noqa: E402

ME = ['tests/differential/test_stage_actors.py', 'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py']
FUNCTIONS = [(0x004C4884, 552), (0x004C4AF4, 396), (0x004C4C80, 164), (0x001E5884, 452), (0x001E5810, 116), (0x00547904, 144),
             (0x00547AE8, 36), (0x003AF224, 32), (0x004C5100, 2008), (0x004C4674, 148)]
# Dead by the functions' own code or a called one's, each for the reason given:
GUARD = ("the static's guard (0x00100174) answers 0 only when another thread made the object since its byte was read")
WAIVE = [(0x004C5154, 'held')]
NO_MARK = ('0x0010983C gives back the thread\'s current heap, null or a heap\'s address; 1 is these functions\' own mark for "none set", '
           'and 0x004C4884 has just found the heap it sets')
END = ("the table's end is raised to the place just taken (0x001E5914), so it is never below its start, and once an actor is found before "
       "it, above")
PLACE = "the end is compared with a place's own next one, which is above the table's start"
FROM_FIRST = 'the place r6 counts from 0 up (0x004C51FC, 0x004C5240)'
SOME_LEFT = 'reached with none made yet and a count above 0 (0x004C51D8), so at least one of the 3 or 8 is left'
SAME = 'the queue\'s address compared with itself'
DEAD = [(0x004C4A94, 'failed'), (0x004C4A9C, 'failed'),    # NO_MARK
        (0x001E5960, 'failed'), (0x001E59E8, 'held'), (0x001E59EC, 'held'),   # END
        (0x001E585C, 'held'),                              # PLACE
        (0x004C52D0, 'failed'),                            # FROM_FIRST
        (0x004C54BC, 'held'),                              # SOME_LEFT
        (0x004C55F4, 'failed')]                            # SAME
RENDER = ['run', 'rtask 200000', 'bsing 20000 1', 'rgx 1', 'rmk']   # a render manager and no archive: every load gives none
BOOT = ['run', 'bsing 20000 1', 'tmodel all']
PLAYER, NO_WALL, GROUND, NPC1, NPC2, NPC3 = 32, 31, 638, 488, 489, 490
WALL, STONE, JAR = 0x15, 6, 173
KINDS = (PLAYER, NO_WALL, GROUND, NPC1, NPC2, NPC3, WALL)
PLACES, ROOM = 0x165, 0x100   # of the table, as 0x004C5B2C makes it; of the queue, as the test's memory has them (0x165 too there)
MINUS = 0xFFFF             # a serial of -1


def heaps(**sizes):
    """The parents of the actors' heaps: 0 takes one away."""
    sizes = dict({'p': 0x1000, 'u': 0, 'm': 0x8000, 's': 0x4000, 'a': 0x10000}, **sizes)
    return ['qheap %s %x' % k for k in sizes.items()]


def world(room=ROOM, first=0, count=0, places=PLACES, free=0, serial=1, again=0, end=0, heap=0x40000, **sizes):
    return ['jheap %x' % heap, 'tactors 1 %x %x %x' % (room, first, count),
            'qnew %s %x %x %x %x' % ('none' if places is None else '%x' % places, free, serial, again, end)] + heaps(**sizes)


def records(kinds, first=0, room=ROOM, where='q', types=(1,)):
    """'qrec' for these actors in turn, from the ring's place `first` on."""
    return ['qrec %s %x %x %x %x %x %x' % (where, (first + i) % room, a, i, types[i % len(types)], i % 5, 0x100 + i)
            for i, a in enumerate(kinds)]


def makers(kinds):
    return ['qmaker %x' % a for a in sorted(set(kinds))]


def actor_cases():
    out = []

    def case(ops, stop=None, start=BOOT):
        out.append((NORMAL, start + list(ops), stop))

    # one actor made, of each kind of heap: by the actor, its "TYP" and its serial
    ops = world(heap=0x80000, s=0x10000, a=0x20000) + makers(KINDS)
    for a in KINDS:
        for t in (0, 1, 4, 5, 6, 7, 9, 10, 0xFFFFFFFF):
            for serial in (MINUS, 0x8000, 0, 3):
                ops += ['qrec s 0 %x %x %x 1 7' % (a, serial, t), 'qmake 0 %x' % (t & 1)]
    case(ops)
    # those of "TYP" 9: sized by their links and their profile's word, from either end; no room; in a unit's parent; no parent
    ops = []
    for end in (0, 1):
        ops += world(end=end, m=0x18000) + makers([WALL])
        for links, kb in ((0, 4), (1, 4), (3, 4), (7, 3), (2, 0), (0xFF, 1), (0xFF, 4), (1, 0x400000), (1, 0xFFFFFFFF), (1, 4)):
            ops += ['qprof %x %x' % (WALL, kb), 'qrec s 0 %x 5 9 %x 0' % (WALL, links), 'qmake 0 0']
    ops += world(u=0x2000) + makers([WALL]) + ['qrec s 0 %x 5 9 2 0' % WALL, 'qmake 0 0', 'qmake 0 0']
    ops += world(u=0, m=0) + makers([WALL]) + ['qrec s 0 %x 5 9 2 0' % WALL, 'qmake 0 0', 'qspawn 0 0']
    # the first keeps all of its parent: nothing for the next; with no parent, the current heap's own bytes
    for a, t in ((PLAYER, 1), (NPC1, 1), (WALL, 1), (WALL, 9)):
        ops += world(u=0x1000) + makers([a]) + ['qplan %x m=b' % a, 'qrec s 0 %x 5 %x 0 0' % (a, t), 'qmake 0 0', 'qmake 0 0',
                                              'qspawn 0 1', 'qframe 1']
    ops += world(p=0, s=0, a=0) + makers(KINDS) + ['qrec s 0 %x 5 1 0 0' % PLAYER, 'qmake 0 0', 'qrec s 1 %x 5 1 0 0' % NPC1,
                                                   'qmake 1 0', 'qrec s 2 %x 5 1 0 0' % WALL, 'qmake 2 0']
    case(ops)

    # the queue made whole: from any place of the ring, twenty of every kind, then their frames
    order = (WALL, PLAYER, JAR, STONE, WALL, NPC3, GROUND, STONE, WALL, NO_WALL, JAR, WALL, 200, 5, 639, 1, WALL, STONE, JAR, 77)
    ops = []
    for room, first in ((ROOM, 0), (24, 24), (24, 0), (24, 13), (20, 0), (20, 19), (24, 23)):
        ops += world(room, first, 20) + makers(order) + records(order, first, room, types=(1, 9, 5)) + ['qframe 1', 'qframe 1', 'qframe 2']
    case(ops)
    # kinds below 0 come first; each what its maker says it is
    ops = ['tprof %x 1 1 80000000' % 300, 'tprof %x 1 1 ffffffff' % 301, 'tprof %x 1 1 7fffffff' % 302]
    ops += world(count=9) + makers(order) + records([WALL, STONE, JAR] * 3) + records([5], where='s')
    ops += ['qplan %x m=k%x,k%x* s=q0' % (WALL, 300, 301), 'qplan %x m=k%x' % (STONE, 302), 'qplan %x m=k%x*' % (JAR, 0), 'qframe 1',
            'qframe 1', 'qframe 1']
    case(ops)

    # each event of an actor's: it is gone from then on, or another is; not set up, or already; the frame's own answers
    ops = []
    three = [STONE, WALL, JAR]
    for plan in ('m=G', 's=G', 'e=G', 'c=G', 'd=G', 'a=G', 'c=F*', 'c=F,G', 'e=N', 'e=N*', 'm=u', 'm=u,G', 'm=n', 'm=n*', 'm=h', 'm=h,u',
                 's=D0', 's=D2', 'e=D0', 'c=D0', 'c=D1', 'c=D2', 'd=D2', 'd=D0', 'a=D2', 'a=D0', 'x=D2', 'e=U', 'd=U'):
        ops += world(count=3) + makers(three) + records(three) + ['qplan %x %s' % (WALL, plan), 'qframe 1', 'qframe 1']
        if 'h' not in plan:
            ops += ['qplan %x c=G' % STONE, 'qframe 1', 'qframe 1', 'qframe 1']
    case(ops)
    # more made meanwhile, queued or at once, at each event; the queue emptied by a maker
    ops = []
    for event in 'msecdax':
        for what in ('q0', 'q0,q1', 's0.0', 's0.1', 's0.2', 's1.1,s0.1', 's0.0,q1', 's0.ffffffff'):
            ops += world(count=3) + makers(three + [5, 639]) + records(three) + records([5, 639], where='s')
            # one made at once by a maker has the number of the one being made: with either gone the table keeps a deleted
            # actor (docs/stages.md), so both stay
            stays = event == 'm' and 's' in what
            ops += ['qplan %x %s=%s%s' % (WALL, event, what, '' if stays or event == 'd' else ' d=G'), 'qframe 1', 'qframe 1', 'qframe 1']
    for count in (1, 2, 3):
        ops += world(count=3) + makers(three) + records(three) + ['qplan %x m=c%x' % (three[count - 1], count), 'qframe 1', 'qframe 1']
    case(ops)

    # made at once: into each list, gone by then, with no room, set up by its maker; with the files to load
    ops = world() + makers(three) + records(three, where='s')
    for how in (0, 1, 2, 0xFFFFFFFF):
        for i in (0, 1, 2, 1, 0):
            ops += ['qspawn %x %x' % (i, how)]
    ops += ['qframe 1', 'qframe 1']
    for plan in ('m=G', 'm=u,G', 'm=u', 's=G', 'e=G', 'm=n', 'm=h', 'e=N'):
        for how in (0, 1):
            ops += world() + makers(three) + records(three, where='s') + ['qspawn 0 1', 'qspawn 2 1', 'qplan %x %s' % (WALL, plan),
                                                                          'qspawn 1 %x' % how, 'qspawn 1 1', 'qstate']
    case(ops)
    ops = world() + makers(three) + records(three, where='s')
    for k in range(4):
        ops += ['tmodel %x 0 %x' % (WALL, k & 1), 'tmodel %x 1 %x' % (WALL, k >> 1), 'qspawn 1 1']
    case(ops + ['tprof %x 1 1 280' % STONE, 'qspawn 0 1'], start=RENDER)

    # a few a frame: by the engine's +0x25 and by what 0x0070B728's +0x44 asks, over counts about 3 and 8, the "TYP" 9 first
    for mode in ('none', 'n', 'o', '0', '1', '2', '3', '4'):
        ops = ['qmode ' + mode]
        for engine in (0xFE, 3, 2):
            ops += ['seng %x' % engine]
            for count, room, first, types in ((0, 24, 0, (1,)), (1, 24, 5, (9,)), (2, 24, 23, (1, 9)), (3, 3, 2, (1,)), (4, 24, 22, (1,)), (4, 24, 24, (1,)),
                                              (8, 8, 6, (1,)), (9, 24, 0, (1,)), (17, 24, 12, (1,)), (17, 17, 9, (1, 1, 9)),
                                              (7, 7, 3, (9, 1)), (12, 12, 11, (9,))):
                if mode in ('n', 'o', '0', '1', '4') and count not in (4, 17):
                    continue
                ops += world(room, first, count, m=0x18000) + makers(order) + records(order[:count], first, room, types=types)
                ops += ['qlink %x 1 %x' % ((first + i) % room, 0x40 + i) for i in range(count)] + ['qframe 1'] * 3
        case(ops)
    # a maker that changes the queue meanwhile
    ops = ['qmode 3']
    mixed = [WALL, STONE, JAR, WALL, STONE, JAR]
    for types in ((9, 1), (1, 9), (1,), (9,), (1, 1, 9)):
        for actor in three:
            for what in ('c0', 'c1', 'c2', 'cffffffff', 'q0', 'q1', 'q0,q1', 'n'):
                ops += world(8, 5, 6, m=0x18000) + makers(mixed) + records(mixed, 5, 8, types=types)
                ops += ['qrec s 0 %x 9 1 0 0' % JAR, 'qrec s 1 %x a 9 1 0' % STONE, 'qplan %x m=%s' % (actor, what), 'qframe 1', 'qframe 1']
    case(ops)

    # the table: places left are taken again, the last's end comes down; full, the first place goes to each one more
    ops = []
    five = [STONE, WALL, JAR, 200, 77]
    for gone in ('2', '4', '0', '1,D2,D3', '4,D3', '4,D2', '4,D3,D2,D1', '3,D4,D0', '1,D4', '2,D3,D4'):
        ops += world(count=5) + makers(five) + records(five) + ['qplan %x a=N,D%s' % (77, gone), 'qframe 1', 'qframe 1']
        ops += records(five[:3], where='s') + ['qspawn 0 1', 'qspawn 1 1', 'qspawn 2 1', 'qframe 1']
    for places in (0, 1, 2, 4, 5, 6):
        ops += world(count=5, places=places) + makers(five) + records(five) + ['qframe 1', 'qplan %x c=G' % STONE, 'qframe 1', 'qframe 1']
    ops += world(places=4) + makers(five) + records(five, where='s') + ['qset 7 5 0', 'qspawn 0 1', 'qspawn 1 1', 'qset 2 9 0', 'qspawn 2 1',
                                                                      'qspawn 3 1', 'qplan %x c=G' % STONE, 'qframe 2']
    case(ops)
    # the serials: to their end and again from 1, those still held passed over; the last one, which is not looked for
    ops = []
    for serial, again in ((0x3FFFFD, 0), (0x3FFFFE, 0), (0x3FFFFF, 0), (0x3FFFFF, 1), (1, 1), (3, 1), (0x3FFFFC, 1)):
        ops += world(count=5) + makers(five) + records(five) + records(five, where='s') + ['qframe 1', 'qset 5 %x %x' % (serial, again)]
        ops += ['qspawn %x 1' % (i % 5) for i in range(7)] + ['qplan %x c=G' % JAR, 'qspawn 0 1', 'qframe 2', 'qspawn 1 1']
    for held in ((0x3FFFFD, 0x3FFFFE), (0x3FFFFE, 0x3FFFFF), (0x3FFFFE, 1), (1, 2, 3)):
        ops += world() + makers(five) + records(five, where='s')
        for i, serial in enumerate(held):
            ops += ['qset %x %x 0' % (i, serial), 'qspawn %x 1' % i]
        for serial in (held[0] - 1, held[-1] - 1 or 0x3FFFFF, 0x3FFFFF):
            ops += ['qset 6 %x 1' % serial, 'qspawn 3 1', 'qspawn 4 1']
    # one gone but not deleted yet does not hold its serial
    ops += world() + makers(five) + records(five, where='s') + ['qplan %x m=G' % STONE, 'qset 0 2 0', 'qspawn 0 1', 'qset 1 1 0', 'qspawn 1 1',
                                                              'qset 2 3fffff 0', 'qspawn 2 1', 'qspawn 3 1']
    case(ops)

    # drawn: any of it at once
    for seed in range(12):
        rng = random.Random(500 + seed)
        ops = []
        for _ in range(6):
            room, count = rng.choice((4, 9, 40)), 0
            count, first = rng.randrange(min(room, 24) + 1), rng.randrange(room)
            kinds = [rng.choice(order) for _ in range(count)]
            ops += ['qmode ' + rng.choice(('none', 'n', '2', '3', '3')), 'seng %x' % rng.choice((0xFE, 0xFE, 3))]
            ops += world(room, first, count, places=rng.choice((3, 12, PLACES)), serial=rng.choice((1, 0x3FFFF8)), again=rng.randrange(2),
                         heap=0x80000, a=0x20000, m=0x18000, u=rng.choice((0, 0x4000)))
            ops += makers(order) + records(kinds, first, room, types=[rng.choice((1, 1, 5, 9)) for _ in range(7)])
            ops += records([rng.choice(order) for _ in range(4)], where='s', types=[rng.choice((1, 6, 9)) for _ in range(4)])
            for a in set(order):
                plan = ['%s=%s' % (e, rng.choice(('G', 'q%x' % rng.randrange(4), 's%x.%x' % (rng.randrange(4), rng.randrange(3)) if e != 'm' else 'G', 'u' if e in 'mse' else 'F',
                                                  'n' if e == 'm' else 'G'))) for e in 'msecda' if rng.random() < .2]
                if plan:
                    ops.append('qplan %x %s' % (a, ' '.join(plan)))
            ops += ['qframe 1', 'qspawn %x %x' % (rng.randrange(4), rng.randrange(3))] + ['qframe 1'] * 4
        case(ops)

    # what stops
    one = makers(three) + records(three, where='s')
    case(world() + ['qrec s 0 %x 1 1 0 0' % WALL, 'qmake 0 0'], 'notported@4c4a70')
    case(world() + one + ['qrec s 0 none 0 1 0 0', 'qmake 0 0'], 'fault@4c48a4')
    case(world() + one + ['qrec s 0 none 0 1 0 0', 'qspawn 0 0'], 'fault@4c4b08')
    for a, t, at in ((PLAYER, 1, 0x4C48CC), (WALL, 9, 0x4C4908), (NPC1, 1, 0x4C49C0), (WALL, 1, 0x4C49EC)):
        for op in ('qmake', 'qspawn'):
            case(world() + ['qrec s 0 %x 1 %x 0 0' % (a, t), 'tactors none', op + ' 0 0'], 'fault@%x' % at)
    case(world() + ['tactors none', 'qframe 1'], 'fault@4c4680')
    case(world() + ['qframe 1'], 'fault@4c51b4', start=['run'])
    case(world(places=None) + one + ['qspawn 0 1'], 'fault@1e58a4')
    case(world() + one + ['qspawn 0 1', 'qplan %x c=G' % STONE, 'qframe 1', 'qset none', 'qframe 1'], 'fault@1e582c')
    case(world() + one + ['qplan %x m=h c=G' % STONE, 'qspawn 0 1', 'qframe 2'], 'fault@4c46e4')
    case(world()[:1] + ['tactors 0 8 0 2'] + world()[2:] + ['qframe 1'], 'fault@4c4894')
    case(world()[:1] + ['tactors 0 8 0 2'] + world()[2:] + ['qmode 3', 'qframe 1'], 'fault@547ae8')

    # the player's rooms: every stage file's entries that are there with nothing done yet, made and run for two frames
    paths = stage_paths()
    for i in range(0, len(paths), 15):
        ops = []
        for p in paths[i:i + 15]:
            ops += ['tfile ' + p, 'jheap %x' % (FULL_HEAP + 0x80000), 'tstage 2', NOTHING, 'tactors 1 %x 0 0' % ROOM, 'tlinks f',
                    'qnew %x 0 1 0' % PLACES] + heaps(m=0x40000, a=0x20000, s=0x10000) + ['qmaker all', 'tobjs ' + ORIGIN, 'qframe 2']
        case(ops, start=RENDER + ['tmodel all'])
    return out


@test('stage_actors', sources=startup_run.SOURCES + ME)
def stage_actors(c):
    """The actors' frame, the making at once and all they call, over the player's rooms and made-up queues: what is called, in
    which order and heap; the lists, the table, the queue's records and the heaps after each."""
    startup_run.run(c, 'stage_actors', actor_cases(), waive=WAIVE, dead=DEAD, functions=FUNCTIONS)
