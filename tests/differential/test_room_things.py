"""The rooms' things made as a room fills and sent off as it empties (docs/world-frame.md, "How a room fills and empties"),
against the original in Unicorn after main: a room taken through all its states and changed midway, frame by frame, on a
made-up stage and on a dungeon and a house of the player's own, and each kind of actor the two askings tell apart. Compared
after each call: each room's state, fade and flag, what was called, every actor, the actors' object, the queue's records and
the course heap. tests/objects/way_in_over.py has the operations."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import (AT_ONCE, ENTRY_HEAP, FULL_HEAP, NORMAL, NOTHING, ORIGIN, WALL, id_of, load, room,  # noqa: E402
                             thing, world)
from test_stage_actors import RENDER  # noqa: E402
from test_way_in_over import ME as OVER_ME, START as OVER  # noqa: E402

ME = OVER_ME + ['tests/differential/test_room_things.py', 'tests/differential/test_stage_actors.py']
# 0x0016E7AC to 0x0016E95C: the handlers of a room's states; then what makes a room's things and what sends actors off
FUNCTIONS = [(0x0016E7AC, 104), (0x0016E820, 20), (0x0016E834, 64), (0x0016E8F8, 52), (0x0016E930, 44), (0x0016E95C, 104),
             (0x0027A3A8, 300), (0x00547AC4, 36), (0x0052FBDC, 96), (0x0027B0A8, 56), (0x00437560, 608),
             (0x00437438, 276), (0x00547724, 12), (0x005821B4, 32), (0x0058F214, 80), (0x001E536C, 8)]
WAIVE = []
# The guard's acquire (0x00100174) answers 0 only for a word that is not 0 (0x00100178), and it writes 1 (0x00100180) to a word
# whose bit 0 was just seen clear: never 0. The actor asked about is not null: it was read through before (0x00437568 and
# 0x00437444).
GONE_WAIVE = ([(a, 'held') for a in (0x00437600, 0x00437664, 0x004376F4, 0x00437764, 0x004374E4)] +
              [(a, 'held') for a in (0x0043761C, 0x00437680, 0x00437710, 0x00437780, 0x00437504)] +
              # the group's loop: the index is below the count as each member is read
              [(0x0058F234, 'failed'), (0x0058F238, 'held'), (0x0058F23C, 'failed')])
# the harness's way_in_over start, but for its empty crowd of actors: no room has anything there yet
START = RENDER + [op for op in OVER if op not in ('ovcrowd', 'run')] + ['ovthere all 0']
B, C = 6, 173   # two more actors; B waits by its floor, C not at all
KINDS = ['tprof %x 1 1' % WALL, 'tprof %x 1 2' % B, 'tprof %x 1 0' % C]
# 0x40 records of queue, and actors made by the test's maker in a heap of their own
QUEUE = '1 40 0 0'
SAVE_ROWS = 6
MADE = ['qnew 40 0 1 0', 'qheap a 20000', 'qmaker all']
FRAMES = ['ovstep'] * 22
# a stage read anew: the place's kind and the floors visited set again
HERE_AGAIN = ['cseen 8 0 0', 'ovkind 8 0', 'ovhold ffff eeee']


def floors(*of):
    """Rooms 0.. with these floors ("ARG" 1 of their entries)."""
    return [room(i, 10 + i, ARG=[i, f & 0xFFFF, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 2.5]) for i, f in enumerate(of)]


def on(number, serial, actor=WALL, **parts):
    """A thing in the room `number` (-1: none)."""
    return thing(serial, ID=id_of(actor), CLP=number, **parts)


def filled(things, rooms=None, state=NOTHING, queue=QUEUE, heap=ENTRY_HEAP):
    return KINDS + load(things, floors(0, 0, 1, 2, 7, -1) if rooms is None else rooms, state, heap=heap, queue=queue, before=MADE) + HERE_AGAIN


# room 0 with one thing, 1 with many, 2 and 3 with some, 4 with nothing; some things away
THINGS = ([on(0, 0)] + [on(1, 1 + i, (WALL, B, C)[i % 3]) for i in range(0x12)] + [on(2, 0x20), on(2, 0x21, B), on(3, 0x22, B),
          on(5, 0x23, B), on(-1, 0x24), on(-1, 0x25, B)])


def cases_with(ops_of):
    out = []
    ops_of(lambda ops, stop=None, start=START: out.append((NORMAL, start + list(ops), stop)))
    return out


# --- a room through its states ---

def state_cases(case):
    ROOM_STATES = ['ovto 0 1'] + ['ovstep'] * 3 + ['qframe 4'] + FRAMES + ['ovstep', 'ovto 0 3'] + FRAMES + ['ovstep', 'qframe 2', 'ovstep']
    # through them all, one room after another: with many things, one and none
    for r in (0, 1, 4):
        case(filled(THINGS) + [op.replace('ovto 0 ', 'ovto %x ' % r) for op in ROOM_STATES])
    # there at once, taken out at once, asleep from each, and filled again
    case(filled(THINGS) + ['ovto 1 2', 'qframe 4', 'ovstep', 'ovto 1 4', 'ovstep', 'ovstep', 'qframe 2', 'ovto 1 2', 'qframe 4', 'ovto 1 0',
                           'ovto 1 4', 'qframe 2', 'ovto 1 4', 'ovto 1 1', 'qframe 4'] + FRAMES)
    # changed midway: left as it fills, come back to as it empties, taken out as it fades
    case(filled(THINGS) + ['ovto 1 1', 'qframe 4'] + ['ovstep'] * 7 + ['ovto 1 3'] + ['ovstep'] * 3 + ['ovto 1 1'] + ['ovstep'] * 5 +
         ['ovto 1 3'] + ['ovstep'] * 2 + ['ovto 1 2', 'ovstep', 'ovto 1 3'] + ['ovstep'] * 2 + ['ovto 1 4', 'ovstep', 'ovto 1 1'] + FRAMES +
         ['qframe 4'] + FRAMES)
    # the fade waits while records are queued or actors made and not yet run
    case(filled(THINGS) + ['ovto 1 1', 'ovstep', 'ovstep', 'qframe 1', 'ovstep', 'ovbusy 1 0', 'ovstep', 'ovbusy 0 1', 'ovstep',
                           'ovbusy ffffffff 0', 'ovstep', 'ovbusy 0 7fffffff', 'ovstep', 'ovbusy 0 0', 'ovstep', 'ovstep'])
    # each end of the fade: just short, at and past it, what is no number and what is past any
    base = filled([on(0, 0)]) + ['ovto 0 1', 'qframe 4']
    ops = []
    for f in (0x3F733332, 0x3F733333, 0x3F733334, 0x3F7FFFFF, 0x3F800000, 0x40000000, 0x7FC00000, 0xFFC00000, 0x7F800000,
              0xFF800000, 0x80000000, 0xBD4CCCCD, 0xBF800000, 0x00000001):
        ops += ['ovstate 0 1 0 5 %x' % f, 'ovstep', 'ovstep']
    case(base + ops)
    ops = []
    for f in (0x3D4CCCCC, 0x3D4CCCCD, 0x3D4CCCCE, 0x3DCCCCCD, 0x00000000, 0x80000000, 0x7FC00000, 0xFFC00000, 0x7F800000,
              0xFF800000, 0x3F800000, 0xBF800000, 0x00000001):
        ops += ['ovthere 0 1', 'ovstate 0 3 2 5 %x' % f, 'ovstep']
    case(base + ops)
    # a dungeon's kinds with the floors there at once: the floor of an emptied room is told, but for the ground floor
    for kind in (8, 0xC, 0x10, 0x12, 0x13, 0x15, 0):
        case(filled(THINGS) + ['ovworld %x' % kind, 'ovto 3 2', 'qframe 4', 'ovto 3 4', 'ovstep'])
    for kind in (0xB, 0x11, 0x14):
        case(filled(THINGS) + ['ovworld %x' % kind, 'ovto 0 2', 'qframe 4', 'ovto 0 4', 'ovstep'])
        case(filled(THINGS) + ['ovworld %x' % kind, 'ovto 2 2', 'qframe 4', 'ovto 2 4', 'ovstep'])
        case(filled(THINGS) + ['ovworld %x' % kind, 'ovto 5 2', 'qframe 4', 'ovto 5 4', 'ovstep'])
    case(filled(THINGS) + ['ovworld b', 'ovfloors none', 'ovto 2 2', 'qframe 4', 'ovto 2 4'], 'fault@2e0030')
    case(filled(THINGS) + ['ovworld b', 'wilack map', 'ovto 2 2', 'ovto 2 4'], 'fault@27a3bc')
    case(filled(THINGS) + ['ovworld b', 'ovto 2 2', 'qframe 4', 'wilack map', 'ovto 2 4'], 'fault@2e002c')
    case(filled(THINGS) + ['ovto 2 2', 'qframe 4', 'ovworld none', 'ovto 2 4'], 'fault@16e994')
    case(filled(THINGS) + ['ovthere 0 0', 'wilack actors', 'ovstate 0 1 0 0 0', 'ovstep'], 'fault@16e7b4')


@test('room_states', sources=startup_run.SOURCES + ME)
def room_states(c):
    """0x0016E7AC to 0x0016E95C: a room with many things, one and none through every state and changed midway, the fade frame
    by frame and at its ends, the floor told as a room empties, and at each stop."""
    startup_run.run(c, 'room_states', cases_with(state_cases), start=START, functions=FUNCTIONS[:6], waive=WAIVE)


# --- the things made ---

def fill_cases(case):
    # every room, twice: what waits by its floor is made once; and past the rooms, where nothing is
    case(filled(THINGS) + ['ovfill 0', 'ovfill 1', 'qframe 4', 'ovfill 1', 'qframe 4', 'ovfill 2', 'ovfill 3', 'ovfill 4', 'ovfill 5',
                           'qframe 4', 'ovfill 0', 'qframe 4'])
    # the saves: things left out and taken, serials below 0
    for seed in (1, 2, 3):
        things = [on(i % 3, i, (WALL, B, C)[i % 3 and i % 2], FLG=[i % 6, (i // 6) % 6, 7 * (i % 4 == 1), 9 * (i % 4 == 2)])
                  for i in range(0x18)]
        case(filled(things, state=world(seed, .5, .4, seed, SAVE_ROWS), heap=FULL_HEAP) + ['ovfill 0', 'ovfill 1', 'ovfill 2', 'qframe 4'])
    # one number for two things that wait by their floor, and numbers of 0 and below: all made again
    things = [on(1, 1, B, UNQ=7), on(1, 2, B, UNQ=7), on(1, 3, B, UNQ=0), on(1, 4, B, UNQ=-3), on(3, 5, B, UNQ=7)]
    rooms = floors(0, 4, 0, 4)
    case(filled(things, rooms) + ['ovfill 1', 'qframe 4', 'ovfill 1', 'qframe 4', 'ovfill 3', 'qframe 4', 'ovtake 1', 'ovfill 1'])
    # made at once: the kinds that do not wait in the queue
    at_once = [on(1, i, a) for i, a in enumerate(AT_ONCE)] + [on(1, 0x20), on(1, 0x21, B)]
    case(filled(at_once) + ['ovfill 1', 'qframe 4', 'ovtake 1', 'qframe 2'])
    # a queue of few places, of none, and one full
    for queue in ('1 3 0 0', '1 3 2 0', '1 8 7 0', '1 0 0 0'):
        case(filled(THINGS, queue=queue) + ['ovfill 1', 'qframe 4', 'ovfill 0'])
    for queue in ('1 3 2 3', '1 8 7 6', '1 8 1 ffffffff'):   # with what the queue counts already: none of it is run
        case(filled(THINGS, queue=queue) + ['ovfill 1', 'ovfill 0'])
    case(filled(THINGS) + ['wilack map', 'ovfill 0'], 'fault@27a3bc')
    case(filled(THINGS) + ['wilack stage', 'ovfill 0'], 'fault@27a3c0')
    case(filled(THINGS) + ['wilack actors', 'ovfill 3'], 'fault@52fbe8')
    case(filled(THINGS) + ['ovfill ffffffff'])   # in no room: its floor is read in an entrance's place
    case(filled([]) + ['ovfill 0', 'ovfill 1'])
    # what is kept and then is not to be made: its profile's byte 0, its flags set, its serial taken, one below 0 once cut
    case(filled(THINGS) + ['tprof %x 1 0' % B, 'tprof %x 1 0' % WALL, 'ovfill 0', 'ovfill 1'])
    later = [on(1, i, (WALL, B)[i % 2], FLG=[i % 6, i % 6, 0, 7]) for i in range(8)]
    for seed, flags, taken in ((4, 1, 0), (5, 0, 1), (6, .5, .5)):
        case(filled(later) + [world(seed, flags, taken)] + HERE_AGAIN + ['ovfill 1', 'qframe 4'])
    # no entry with a serial below 0 is kept: what a kept one would then get is made up
    case(filled(THINGS) + ['ovserial 0 ffff', 'ovserial 1 8000', 'ovfill 0', 'ovfill 1', 'qframe 4'])
    # the looking for one already there: places left empty, one gone, and one to be passed over first
    mixed = [on(1, 0), on(1, 0x10, UNQ=7)] + things
    case(filled(mixed, rooms) + ['ovfill 1', 'qframe 4', 'ovfind 7 0', 'ovfind 7 1', 'ovfind 7 2', 'ovfind 7 ffffffff', 'ovfind 0 0',
                                  'ovfind fffffffd 0', 'ovfind 9 0', 'ovtake 3', 'ovfill 3', 'ovtake 1', 'ovfind 7 0', 'ovfind 9 0', 'ovfill 1',
                                 'qframe 4', 'ovfind 7 0', 'ovfind 9 0', 'ovfill 3'])
    case(filled(THINGS) + ['ovfill 40'], 'ours@27a46c')


@test('room_fill', sources=startup_run.SOURCES + ME)
def room_fill(c):
    """0x0027A3A8: a room's things made, by the queue or at once, with what is left out, taken, there already or on another
    room's floor, queues of every size, and at each stop."""
    startup_run.run(c, 'room_fill', cases_with(fill_cases), start=START, functions=FUNCTIONS[6:9], waive=WAIVE)


# --- the actors told ---

def actor(cls, kind=WALL, serial=0, at=1, c0=0, arg3=0, number=1, gone=''):
    """A word of 'ovcrowd': class, profile, serial, room, the word at +0x2C0, "ARG" 3, the actor's number."""
    return '%s.%x.%x.%x.%x.%x.%x%s' % (cls, kind, serial & 0xFFFF, at & 0xFFFF, c0, arg3, number, gone)


LIFT = 0x111   # MojLiftJumpStandL


def take_cases(case):
    # each class, with a serial and none, in the room, another and none, the bit of +0x2C0, each way of waiting
    crowds = []
    for cls in 'amhg':
        crowds.append([actor(cls, serial=-1, number=1), actor(cls, serial=-1, at=2, number=2), actor(cls, serial=-1, at=-1, number=3),
                       actor(cls, serial=-1, c0=1, number=4), actor(cls, number=5), actor(cls, at=2, number=6),
                       actor(cls, kind=B, number=7), actor(cls, kind=C, number=8)])
        crowds.append([actor(cls, serial=0x8000, at=0x8000, number=1), actor(cls, serial=-1, at=-1, c0=2, number=2),
                       actor(cls, at=-1, number=3), '-', actor(cls, number=5, gone='*'), actor(cls, serial=-1, c0=0xFFFFFFFE, number=6),
                       actor(cls, serial=-1, number=7), actor(cls, number=8)])
    for held in (5, 1, 0xEEEE):
        ops = []
        for crowd in crowds:
            ops += ['ovcrowd ' + ' '.join(crowd), 'ovhold 7 %x' % held, 'ovtake 1']
        case(KINDS + ops + ['ovcrowd', 'ovtake 1', 'ovcrowd ' + ' '.join(crowds[0]), 'ovhold 7 5', 'ovtake ffffffff', 'ovtake 2'])
    # no Link: nothing held; with an actor there to be asked about, his number is read through null
    case(KINDS + ['ovcrowd', 'ovhold gone', 'ovtake 1'])
    case(KINDS + ['ovcrowd ' + ' '.join(crowds[2]), 'ovhold gone', 'ovtake 1'], 'fault@5568e8')
    one = KINDS + ['ovcrowd ' + actor('a'), 'ovhold 7 5']
    case(one + ['ovhold 7 none', 'ovtake 1'], 'fault@27b0bc')
    case(one + ['wilack actors', 'ovtake 1'], 'fault@52fd88')
    case(KINDS + ['ovcrowd ' + actor('a', kind=0xFFFFFFFF), 'ovhold 7 5', 'ovtake 1'], 'fault@4376b4')
    # a group told to go tells each of its members, and not its own effects
    case(KINDS + ['ovcrowd ' + ' '.join(actor(cls, serial=-1, number=i + 1) for i, cls in enumerate('gGHG')), 'ovhold 7 5', 'ovtake 1'])
    case(KINDS + ['ovcrowd ' + actor('G'), 'ovhold 7 5', 'ovtake 1'])
    case(KINDS + ['ovcrowd ' + actor('g'), 'ovview 0'])
    case(KINDS + ['ovcrowd ' + actor('N', serial=-1), 'ovhold 7 5', 'ovtake 1'], 'fault@58f240')
    case(KINDS + ['ovcrowd ' + actor('D', serial=-1), 'ovhold 7 5', 'ovtake 1'], 'fault@58f23c')


def floor_cases(case):
    # the rooms 0 to 5 on the floors -1, 0, 1, 2, 7 and 9, then others; each floor told
    KIN = KINDS + ['tprof %x 1 2' % LIFT]
    crowds = [[actor(cls, kind=B, at=r, number=r + 1) for cls, r in zip('amhgamhg', range(8))],
              [actor('a', kind=B, at=-1, number=1), actor('m', kind=WALL, at=4, number=2), actor('h', kind=C, at=4, number=3), '-',
               actor('a', kind=B, at=4, number=5, gone='*'), actor('g', kind=B, at=0, number=6), actor('m', kind=B, serial=-1, at=5, number=7)],
              [actor('a', kind=LIFT, at=r, arg3=r & 1, number=r) for r in range(6)] +
              [actor('m', kind=LIFT, at=-1, arg3=1, number=6), actor('a', kind=LIFT, at=4, arg3=0xFFFF, number=7)]]
    sets = ((0xFFFF, 0, 1, 2, 7, 9), (6, 7, 8, 9, 10, 11), (0x8000, 0x7FFF, 0xFFFE, 3, 0, 1))
    for heights in sets:
        base = KIN + ['ovfloor %x %x 0' % (i, f) for i, f in enumerate(heights)] + ['ovfloor 6 5 0', 'ovfloor 7 5 0']
        for crowd in crowds:
            ops = []
            for f in (0, 0xFFFFFFFF, 1, 2, 3, 6, 7, 8, 9, 10, 0xFFFFFFFE, 0x7FFF, 0x7FFFFFFF, 0x80000000):
                ops += ['ovcrowd ' + ' '.join(crowd), 'ovfloorgone %x' % f]
            case(base + ops)
    # an actor in no room: the floor read is in an entrance's place
    for word in (0, 0x70000, 0x80000, 0xFFFF0000, 0x80000000):
        case(KIN + ['ovword 21 4 %x' % word] + ['ovcrowd ' + ' '.join(crowds[1] + [actor('a', kind=LIFT, at=-1, arg3=1, number=8)])] +
             ['ovfloorgone %x' % f for f in (7, 2, 0)])
    one = KIN + ['ovcrowd ' + actor('a', kind=B)]
    case(one + ['wilack map', 'ovfloorgone 5'], 'fault@5821b4')
    case(one + ['wilack stage', 'ovfloorgone 5'], 'fault@43746c')
    case(one + ['wilack actors', 'ovfloorgone 5'], 'fault@52fd88')
    case(KIN + ['ovcrowd ' + actor('a', kind=0xFFFFFFFF), 'ovfloorgone 5'], 'fault@43744c')
    case(KIN + ['ovcrowd ' + actor('a', kind=B, at=0x40), 'ovfloorgone 5'], 'ours@43746c')
    case(KIN + ['ovcrowd ' + actor('a', kind=B, at=-2), 'ovfloorgone 5'], 'ours@43746c')
    case(KIN + ['ovfloor 4 7 0', 'ovcrowd ' + ' '.join(actor(cls, kind=B, serial=-1, at=4, number=i + 1) for i, cls in enumerate('GHg')),
                'ovfloorgone 1', 'ovfloorgone 7'])


@test('room_actors_gone', sources=startup_run.SOURCES + ME)
def room_actors_gone(c):
    """0x0027B0A8 with 0x00437560, and 0x00437438: each class of actor, with and without a serial, in the room, another and
    none, held by Link or him, gone already, each way of waiting, the floors at their edges, and at each stop."""
    def cases(case):
        take_cases(case)
        floor_cases(case)
    startup_run.run(c, 'room_actors_gone', cases_with(cases), start=START, functions=FUNCTIONS[9:], waive=GONE_WAIVE)


# --- the player's own ---

def own_cases(case):
    paths = startup_romfs.romfs().paths
    for name, kinds in (('DungeonEast1', (9, 0xB)), ('IndoorLight1', (6,))):
        path = 'World/Byaml/%s_stage.byaml' % name
        assert '/' + path in paths, path
        stage = ['tfile ' + path, 'jheap %x' % FULL_HEAP, 'tstage 2', NOTHING, 'tactors 1 100 0 0', 'tlinks f', 'qnew 200 0 1 0',
                 'qheap a 80000', 'qmaker all', 'tobjs ' + ORIGIN] + HERE_AGAIN
        ops = ['ovworld %x' % kinds[0]]
        # the first eight rooms, each filled, faded in, left and faded out, the next coming as this one goes
        for r in range(8):
            ops += ['ovto %x 1' % r, 'ovstep', 'qframe 8'] + FRAMES
            if r:
                ops += ['ovto %x 3' % (r - 1)] + ['ovstep'] * 8 + ['ovto %x 1' % (r - 1)] + ['ovstep'] * 4 + ['ovto %x 3' % (r - 1)] + FRAMES
        case(stage + ops + ['ovfloorgone 0', 'ovfloorgone 1', 'qframe 2', 'ovtake 7', 'qframe 2'])


@test('room_states_player', sources=startup_run.SOURCES + ME)
def room_states_player(c):
    """The rooms of a dungeon and a house of the player's own filled and emptied one after another, frame by frame."""
    startup_run.run(c, 'room_states_player', cases_with(own_cases), start=START, functions=[])
