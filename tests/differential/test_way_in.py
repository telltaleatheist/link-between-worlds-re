"""The event of a way in (src/game/common/way_in_event.cpp; docs/world-frame.md, "The event of a way in"): it asked for, each of
its frames and its end, for each of its kinds, with the play camera's frame between, against the original in Unicorn after main:
every byte of the event and of the camera, the events' queues, Link's and the interface's words, the input's wrappers, the
actors told to go, the heap let go of and the pool of sound objects, after each call. And what it calls by itself, at the edges.
tests/objects/way_in.py has the operations. A place's own maps come from the player's dump."""
import itertools
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import byaml  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_camera_area import held, limit, limits  # noqa: E402
from test_play_camera import (HERE, INF, NEGATIVE_NAN, QUIET_NAN, ROWS, SCREEN, SMALL, SOUND, STEPS, away, link, look, place, row, w)  # noqa: E402
from test_stage_file import NORMAL, room  # noqa: E402

ME = ['tests/differential/test_way_in.py', 'tests/differential/test_play_camera.py', 'tests/differential/test_camera_area.py',
      'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py', 'tools/byaml.py']
INPUT = ['iprep 20000', 'ymake 2000']
EVENT = ['wiready', 'wimake', 'wiput start 1 over 1', 'wieyes', 'wilink ' + w(1.5, 0.25, -2.0)]
STAND = ['pvstand 0']   # the view that follows Link: how it steps is not ported
READY = STEPS + STAND + INPUT + EVENT
LOOK = 'wiput fov %s pitch 20000000 yaw 10000000 distance %s depth %s strength %s' % (w(25.0), w(9.0), w(3.0), w(0.5))
AT = 'wiput x %s y %s z %s' % (w(1.0), w(0.5), w(-2.0))


def kind(k, pace=0, room_=1, back=1, **more):
    """The event as whoever asks for it leaves it."""
    return ['wiput kind %x room %x before ffffffff back %x' % (k, room_ & 0xFFFFFFFF, back) + ''.join(' %s %x' % e for e in more.items()),
            LOOK, AT, 'wipace %x' % pace, 'wievents run']


def field(area=0, heaps=(0, 1)):
    """A world with both halves of its memory filled, actors of both, and the pool of sound objects."""
    return (['wiworld %x' % area] + ['wiheap %x 800 3' % i for i in heaps] +
            ['wiactors 0,0,0 1,0,0 - 1,1,0 1,0,1 0,0,1 1,0,2', 'wipool 3'])


def walk(n, start, step):
    """n places Link goes by, both where he is for the camera and where +0x1C says."""
    for i in range(n):
        at = [a + b * i for a, b in zip(start, step)]
        yield [link(**dict(HERE, px=at[0], py=at[1], pz=at[2])), 'wilink ' + w(*at)]


def cases_with(ops_of):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))
    ops_of(case)
    return out


# --- the event from its start to its end ---

EVENT_FUNCTIONS = [(0x002FDFE8, 140), (0x002FE07C, 36), (0x002FDCEC, 288), (0x002FDE84, 328), (0x002FDBC4, 272), (0x002FDE24, 92), (0x002FDFDC, 12),
                   (0x00549BD0, 64), (0x00502768, 84), (0x005027C4, 48), (0x00361658, 20)]
DEAD_COMPARE = 'a register just given 1 is compared with 0: whether Link was flat makes no difference'
EVENT_WAIVE = [(0x002FDDA8, 'held'), (0x002FDED4, 'held')]   # DEAD_COMPARE


def event_cases(case):
    # each kind to its end: asked for, some frames, asked to be over, and its last frame; both ways the camera goes, and with
    # what it is made to do in its delegates
    for k, pace, flat in itertools.product((1, 2, 3), (0, 2, 3), (0, 1)):
        ops = READY + ['cnow 0 1'] + field(k & 1) + kind(k, pace, flat=flat, eyes=int(k == 2 and pace == 2)) + ['wistart', 'pvstep']
        frames = 18 if pace == 0 and not flat else 4
        for lines in walk(frames, (1.5, 0.25, -2.0), (0.5, 0.0, 0.25)):
            ops += lines + ['wistep', 'pvstep']
        for lines in walk(3, (9.0, 0.25, 2.0), (0.5, 0.0, 0.25)):
            ops += lines + ['wiput ending 1', 'wistep', 'pvstep']   # asked to be over, the view not to be let go yet
        ops += ['wiput letgo 1', 'wistep', 'wiend', 'pvstep', 'pvstep', 'wistart', 'wistep']
        case(ops)
    # the kinds with no camera of their own
    for k in (0, 4, 5, 6, 0xFF):
        ops = READY + ['wiui 1 2 3 4'] + kind(k) + ['wistart'] + ['wistep'] * 16 + ['wiput ending 1 letgo 1', 'wistep', 'wiend']
        case(ops)
    # its delegates change its kind: it is read again after the first, and is none by the second
    for before, after in itertools.product((0, 1, 5), (0, 1, 2, 3, 4, 5)):
        ops = READY + ['wiui 1 2 3 4', 'wiact start %x' % after, 'wiact over 4', 'wiother 0 1'] + kind(before) + ['wistart', 'wistep', 'wiput over 0 start 0', 'wistart']
        case(ops)
    # what goes with the stage goes as it starts, but for the kinds 0 and 5; the event itself waits or runs; no events at all
    for k, how in itertools.product(range(6), ('none', 'idle', 'run')):
        ops = READY + ['wiui 1 2 3 4', 'wiother 0 1', 'wiother 1 1'] + kind(k)[:-1] + ['wievents ' + how, 'wistart', 'wiput m12 0', 'wistart']
        case(ops, 'fault@120ff4' if how == 'none' and 0 < k < 4 else None)
    # cut short: withdrawn while it waits, forgotten while it runs, and its object gone, at each point of it
    for k, how in itertools.product((0, 1, 2, 3, 4), ('wiwithdraw', 'wiforget', 'wigone', 'wiend')):
        for point in range(4):
            ops = READY + field() + kind(k, 2, eyes=k & 1) + ['wistart', 'pvstep', 'wistep', 'pvstep'][:point + 1]
            if point == 3:
                ops += ['wiput ending 1']
            case(ops + [how, 'pvstep'])
    for how in ('wiwithdraw', 'wigone'):   # in the queue, and with no events' object
        case(READY + kind(1)[:-1] + ['wievents ask', how])
        case(READY + kind(1) + ['wistart', 'wievents none', how])
    # not let go of though asked to: no camera, no view, a view that is not there any more
    ending = ['wiput ending 1 letgo 1', 'wistep', 'wistep']
    case(READY + kind(1) + ['wistart', 'pvput view 0'] + ending[:1] + ['wilack camera', 'wistart'])
    case(READY + kind(1) + ['wistart', 'wiput id 77'] + ending + ['wiput letgo 1', 'wistep'])
    case(READY + kind(1) + ['wiput id 0'] + ending)
    case(READY + kind(1) + ['wistart', 'wiput ending 1', 'pvput view 0', 'wistep', 'wilack camera', 'wistep'])
    # the room gone into is where Link is; nobody to tell at the end
    for r in range(3):
        case(READY + kind(2, room_=r, eyes=1) + ['wistart', 'wistep', 'pvstep', 'wistep', 'wiput over 0', 'wiend'])
    # who has a part in it
    case(READY + [e for k in (0, 1, 5) for e in ['wiput kind %x' % k] + ['wipart %s' % v for v in ('none', '0', '1', '8', '9', 'fffffff6', '80000001')]])
    # no Link and no lights: the end passes Link over; the lights are asked for in the 15th frame alone
    case(READY + kind(4) + ['wilack lights'] + ['wistep'] * 14 + ['pvwatch', 'wistep'], 'fault@16b8e4')
    case(READY + kind(4) + ['wilack lights', 'wiput frames f'] + ['wistep'] * 3)
    case(READY + kind(1) + ['wistart', 'wilack link', 'wiend'])

    # where it stops
    case(READY + kind(1) + ['wipace none', 'wistart'], 'fault@2fdde0')
    case(READY + kind(5) + ['wilack ui', 'wistart'], 'fault@2fdd74')
    case(READY + kind(3) + ['wilack world', 'wiend'], 'fault@4ef00c')
    case(READY + kind(2, eyes=1) + ['wilack link', 'wiend'], 'fault@2fdc2c')
    case(READY + kind(2) + ['wilack link', 'wistep'], 'fault@2fdf54')
    case(READY + kind(2) + ['wilack map', 'wistep'], 'fault@2fd2fc')
    case(READY + kind(2) + ['wilack stage', 'wistep'], 'fault@5230c0')
    case(READY + kind(2, eyes=1) + ['wilink none', 'wiend'], 'fault@53b408')
    for lost in ('map', 'stage'):   # none is looked for then
        case(READY + kind(2, eyes=1) + ['wilack ' + lost, 'wiend'])
    case(READY + kind(1) + ['wilack camera', 'wiend'], 'fault@2fdc7c')
    case(READY + kind(0) + ['wilack camera', 'wiend'])
    case(READY + kind(1) + ['pvput view 0', 'wiend'], 'fault@1e8b20')
    case(READY + kind(1) + ['pvput states 0', 'wiend'], 'fault@1e8b34')
    case(READY + kind(1) + ['wilack player', 'wiend'], 'fault@36165c')
    case(READY + kind(1) + ['wilack input', 'wiend'], 'fault@19ad68')
    case([o for o in READY if o != 'wieyes'] + kind(2, eyes=1) + ['wiend'], 'fault@12f66c')   # no views to let go of


@test('way_in', sources=startup_run.SOURCES + ME)
def way_in(c):
    """0x002FDCEC, 0x002FDE84 and 0x002FDBC4 with the rest of the class: the event made, and each of its kinds from its start to
    its end, cut short in each way, with its delegates, with and without what it looks for, and at each stop."""
    startup_run.run(c, 'way_in', cases_with(event_cases), functions=EVENT_FUNCTIONS, waive=EVENT_WAIVE, start=STEPS)


# --- the camera on its way after Link into another room ---

ROOM_FUNCTIONS = [(0x002FD2CC, 696), (0x0053B3E8, 316), (0x00276664, 104)]
ROOM_WAIVE = [(0x0027668C, 'failed'), (0x00276690, 'failed'), (0x00276694, 'failed'), (0x00276698, 'held')] + (   # a place below the count just compared with it
    [(0x002FD504, 'failed')] + [(a, 'run') for a in range(0x002FD508, 0x002FD51C, 4)] +   # a square root is below 0 for no numbers alone, and then
    [(0x002FD538, 'failed')] + [(a, 'run') for a in range(0x002FD53C, 0x002FD550, 4)])    # each compare after it is told so too


def room_cases(case):
    draw = random.Random(419)
    edges = (0.0, -0.0, 1e-39, 1.0, -5.0, 1e30, INF, -INF, QUIET_NAN, NEGATIVE_NAN)
    pitches = (0, 0x1FFFFFFF, 0x20000000, 0x7FFFFFFF, 0x80000000, 0xF0000000)
    # the camera's height told from the room's floor or not, tilted in a place of the kind 0x11 alone, held in the room's area
    for steady, kind_ in itertools.product((0, 1), (0x11, 0x10, 8)):
        ops = READY + [place(kind_), 'cnow 0 1', row('now', steady=steady), 'pvplace'] + kind(2, room_=0)
        for pitch in pitches:
            ops += ['wiput pitch %x distance %s' % (pitch, w(9.0)), 'wiaim', 'wiput room 1', 'wiaim', 'wiput room 0']
        for at in ((0.0, 0.0, 0.0), (30.0, 0.0, 0.0), (-30.0, 1.0, 4.0), (1.0, 0.0, 40.0), (QUIET_NAN, 0.0, 1.0), (1.0, QUIET_NAN, 1.0), (1.0, INF, 1.0)):
            ops += [link(**dict(HERE, px=at[0], py=at[1], pz=at[2])), 'wiput pitch 10000000 yaw %x distance %s' % (draw.getrandbits(32), w(draw.uniform(0, 20))), 'wiaim']
        ops += [link(**HERE)]
        for v in edges:
            ops += ['wiput pitch 10000000 yaw 0 distance ' + w(v), 'wiaim']
            ops += [row('now', steady=steady, distance=v), 'wiput pitch 10000000 distance ' + w(5.0), 'wiaim', row('now', steady=steady)]
        case(ops)
    # tilted: from right above, from below, from each side
    ops = READY + [place(0x11), 'cnow 0 1', row('now', steady=1), 'pvplace'] + kind(2, room_=1)
    for distance, away, yaw in itertools.product((-30.0, -12.0, -1.0, 0.0, 0.25, 12.0), (0.0, 0.5, 9.0, 60.0), (0, 0x31234567, 0x80000000)):
        ops += [row('now', steady=1, distance=distance), 'wiput pitch 0 yaw %x distance %s' % (yaw, w(away)), 'wiaim']
    # no numbers across, with the camera under and over; flat on a wall; in a room with no area
    for distance, flat, r in itertools.product((-30.0, 12.0), (0, 1), (1, 2)):
        for away in (QUIET_NAN, 9.0):
            ops += [row('now', steady=1, distance=distance), 'wiplayer %x' % flat,
                    'wiput room %x pitch 0 yaw 0 distance %s' % (r, w(away)), 'wiaim']
    case(ops)

    # which room: boxes beside and over each other, on their edges, no box, a box of no numbers, none that holds the place
    def wide(i, x, y, z, *size):
        return room(i, 10 + i, SRT=[float(v) for v in size + (0, 0, 0, x, y, z)])
    several = held([wide(0, 0, 0, 0, 10, 10, 10), wide(1, 10, 0, 0, 10, 10, 10), wide(2, 2, 0, 2, 10, 10, 10), wide(3, 2, 0, 2, 10, 10, 10),
                    wide(5, 0, 8, 40, 4, 0, 4)])
    ops = several + ['cnow 2 1']
    spots = (-5.1, -5.0, -3.0, 0.0, 2.0, 5.0, 5.0000005, 7.0, 15.0, 15.1, 40.0, 42.0, INF, -INF, QUIET_NAN, SMALL)
    for x, z in itertools.product(spots, repeat=2):
        ops += ['wifind ' + w(x, 1.0, z)]
    for y in spots + (10.0, 10.000001, 8.0, 7.9):
        ops += ['wifind ' + w(1.0, y, 1.0), 'wifind ' + w(1.0, y, 41.0)]
    ops += ['tmid 0 ' + w(QUIET_NAN, 0.0, 0.0), 'wifind ' + w(1.0, 1.0, 1.0), 'tmid 2 ' + w(0.0, 0.0, 1e30), 'wifind ' + w(1.0, 1.0, 1.0)]
    for now in ('ffff', '0', '1', '3f', '8000'):
        ops += ['cnow %s 1' % now, 'wifind ' + w(1.0, 1.0, 1.0), 'wifind ' + w(99.0, 1.0, 1.0)]
    case(ops)
    case(several + ['wifind none'], 'fault@53b408')
    case(held([])[:-1] + ['cnow 3 1', 'wifind none'])   # no rooms: nothing is read of the place
    # the rooms whose links name a room
    linked = held([room(0, 10, (11, 0), (12, 0)), room(1, 11, (10, 0)), room(2, 12, (10, 0), (11, 0)), room(3, 13)])
    case(linked + ['winamed %x %x' % (n & 0xFFFFFFFF, r) for n in (0, 1, 2, 3, -1) for r in range(5)])

    # followed as he goes over from one room to the other: where he comes from is kept, and what is looked for there
    two = (held([wide(0, 0, 0, 0, 20, 10, 20), wide(1, 20, 0, 0, 20, 10, 20)],
                files=[limits([limit(10, -4.0, -1.0, -3.0, 4.0, 1.0, 3.0), limit(11, 16.0, -1.0, -3.0, 24.0, 1.0, 3.0)])]) + ['cnow 0 1'] + SCREEN + ROWS +
           [link(**HERE), 'pvmake', 'pvplace'] + SOUND + STAND + INPUT + EVENT)
    for eyes, backwards, steady in itertools.product((0, 1), (0, 1), (0, 1)):
        ops = two + [row('now', steady=steady), 'cnow %x 1' % backwards] + kind(2, 2, room_=1 - backwards, eyes=eyes) + ['wistart', 'pvstep']
        for lines in walk(12, (20.0 if backwards else 4.0, 0.25, 1.0), (-1.5 if backwards else 1.5, 0.0, 0.1)):
            ops += lines + ['wistep', 'pvstep']
        case(ops + ['wiput ending 1 letgo 1', 'wistep', 'wiend', 'pvstep', 'pvstep'])

    # where it stops
    aim = READY + kind(2)
    for lost, at in (('camera', '2fd2ec'), ('map', '2fd2fc'), ('link', '52e94c')):
        case(aim + ['wilack ' + lost, 'wiaim'], 'fault@' + at)
    case(aim + ['pvput row 0', 'wiaim'], 'fault@2fd364')
    case(aim + ['wilack stage', 'wiaim'], 'fault@5230c0')
    case(aim + [row('now', steady=1), 'wilack stage', 'wiaim'], 'fault@2fd374')
    case(aim + [row('now', steady=1), 'wiput pitch 0', 'wilack world', 'wiaim'], 'fault@2fd3a8')
    case(aim + ['pvput view 0', 'wistep'], 'fault@1e8268')


@test('way_in_room', sources=startup_run.SOURCES + ME)
def way_in_room(c):
    """0x002FD2CC, 0x0053B3E8 and 0x00276664: which room Link is in, and the camera after him into another, held in its area; the
    event of that kind from its start to its end over an edge of two rooms, both ways."""
    startup_run.run(c, 'way_in_room', cases_with(room_cases), functions=ROOM_FUNCTIONS, waive=ROOM_WAIVE)


# --- on the player's own maps ---

# every stage with two rooms that touch, and three where none do
STAGES = ('CaveLight3', 'CaveLight9', 'DungeonCastle1', 'DungeonCastle5', 'DungeonDark3', 'DungeonDokuro1', 'DungeonGanon1', 'DungeonHagure1', 'DungeonIce1',
          'DungeonSand2', 'DungeonWater1', 'DungeonWater2', 'DungeonDark1', 'DungeonHera1', 'FieldLight3')


def rooms_of(path):
    """The rooms of a stage file: its number, and the corners of its box."""
    files = startup_romfs.romfs()
    entry = files.find('/' + path)
    out = {}
    for e in byaml.parse(files.read(entry, 0, entry[2]))['System']:
        if e.get('ID') == 0x1B:
            s = [float(v) for v in e['SRT']]
            low = [s[6 + i] - (0 if i == 1 else s[i] / 2) for i in range(3)]
            out[e['ARG'][0]] = (low, [low[i] + s[i] for i in range(3)])
    return out


def edges_of(rooms):
    """Where two rooms touch: the two, a place on each side of the middle of what they share, and one further in."""
    for a, b in itertools.permutations(sorted(rooms), 2):
        for axis in (0, 2):
            other = 2 - axis
            (al, ah), (bl, bh) = rooms[a], rooms[b]
            low, high = max(al[other], bl[other]), min(ah[other], bh[other])
            floor, top = max(al[1], bl[1]), min(ah[1], bh[1])
            if abs(ah[axis] - bl[axis]) < 0.5 and low < high and floor < top:
                at = [0.0, floor + 0.25, 0.0]
                at[other] = (low + high) / 2
                at[axis] = ah[axis]
                yield a, b, axis, at
                break


def map_cases(case):
    draw = random.Random(4190)
    for name in STAGES:
        path = 'World/Byaml/%s_stage.byaml' % name
        rooms = rooms_of(path)
        edges = sorted(edges_of(rooms))
        ops = ['tfile ' + path, 'jheap 80000', 'tstage 2', 'tsystem ' + w(0.0, 0.0, 0.0), 'tnew', 'trails ' + w(0.0, 0.0, 0.0), 'cmgr',
               'cplace 11 1 ' + name, 'careas'] + SCREEN + ROWS + [link(**HERE), 'cnow 0 1', 'pvmake', 'pvplace'] + SOUND + STAND + INPUT + EVENT
        for low, high in rooms.values():   # each room's middle and corners, and just past them
            for x, z in itertools.product((low[0] - 0.01, low[0], (low[0] + high[0]) / 2, high[0]), (low[2], (low[2] + high[2]) / 2, high[2], high[2] + 0.01)):
                ops += ['wifind ' + w(x, low[1] + 0.5, z)]
        ops += ['winamed %x %x' % (a, b) for a in rooms for b in rooms]
        for a, b, axis, at in draw.sample(edges, min(3, len(edges))):
            ops += [row('now', steady=draw.randrange(2)), 'cnow %x 1' % a] + kind(2, 2, room_=b, eyes=1) + ['wistart', 'pvstep']
            start, step = list(at), [0.0, 0.0, 0.0]
            start[axis] -= 2.0
            step[axis] = 0.5
            for lines in walk(9, start, step):
                ops += lines + ['wistep', 'pvstep']
            ops += ['wiput ending 1 letgo 1', 'wistep', 'wiend', 'pvstep']
        case(ops)


@test('way_in_maps', sources=startup_run.SOURCES + ME)
def way_in_maps(c):
    """The event on maps of the player's: Link over an edge of two rooms of a dungeon, each place on both sides, and which room
    each room's middle and corners are in."""
    startup_run.run(c, 'way_in_maps', cases_with(map_cases), functions=[])


# --- what its end and its start do elsewhere ---

PART_FUNCTIONS = [(0x004EF004, 96), (0x004C4FF8, 52), (0x004C505C, 20), (0x00297534, 64), (0x0051AA0C, 20), (0x00476BA0, 104),
                  (0x001E8B20, 168), (0x0019AD50, 148)]
PART_WAIVE = [(0x001E8B78, 'held'),   # the static's guard answers 0 only when another thread has the record made meanwhile
              (0x001E8B94, 'held')]   # a slot's address inside the object


def part_cases(case):
    # the field left behind: whichever half it had, with nobody, with nothing in the pool, twice
    for area in (0, 1, 2, 0xFFFF):
        case(READY + field(area) + ['widrop', 'widrop', 'wiworld %x' % (1 - (area & 1)), 'widrop'])
    case(READY + field() + ['wiactors', 'wipool 0', 'widrop'])
    for ops, at in ((['wilack actors'], '52fd88'), (['wiheap 1 none'], '4ef040'), (['wilack sound'], '297534'),
                    (['wipool none'], '29753c')):
        case(READY + field() + ops + ['widrop'], 'fault@' + at)
    # the interface's part: each of its states
    ops = READY
    for cc, f0, a, b in itertools.product((0, 1, 2, 3, 0xFF), (0, 0xB, 0xFF), (0, 1, 5, 6), (0, 3, 0x80)):
        ops = ops + ['wiui %x %x %x %x' % (cc, f0, a, b), 'wicrack']
    case(ops + ['wiui none', 'wicrack'])
    for how, at in (('wiui bare', '476bb0'), ('wiui half a', '476bc8'), ('wiui half b', '476bdc')):
        case(READY + ['wiui 1 0 0 0', how, 'wicrack'], 'fault@' + at)
    case(READY + ['wiui 1 0 1 0', 'wiui half b', 'wicrack'])   # the second is not asked for then
    # the views that follow Link: none, one, under others, and with more of them
    ops = READY + ['pvput m108 ' + w(0.5), 'wiclear']
    for i in range(1, 4):
        ops += ['pvput m108 ' + w(0.5), 'wipace 2'] + kind(1) + ['wistart', 'wiclear']
    case(ops + ['pvput count 0', 'pvput m108 ' + w(QUIET_NAN), 'wiclear', 'pvput count ffffffff', 'wiclear'])
    # the input's wrappers
    held_ = 'icalc 2 1 8001 60 3 0 0 1 3 4 1 0 0 0 0 0 0 0'
    ops = READY + [held_]
    for i, on in itertools.product(range(4), (1, 0)):
        ops += ['yen %x %x' % (i, on), 'wiagain %x' % i, held_, 'wiagain %x' % i, 'yen %x 1' % i]
    untouched = 'icalc 1 1 3 60 3 0 0 1 3 4 0'
    ops += [untouched, 'yen 1 0', 'wiagain 1', 'wicontrollers 0', 'wiagain 0', 'wicontrollers 1', 'wiagain 1', untouched]
    case(ops)
    case(READY + ['yen 1 0', 'wicontrollers 0', 'wiagain 1'], 'fault@4981e0')
    case(READY + ['yen 2 0', 'wilack controllers', 'wiagain 2'], 'fault@19ad8c')
    case(READY + ['yen 3 0', 'wiagain 3'])


@test('way_in_parts', sources=startup_run.SOURCES + ME)
def way_in_parts(c):
    """0x004EF004, 0x0051AA0C, 0x001E8B20, 0x0019AD50 and what each calls, by themselves: the field left behind dropped, the
    interface's part closed, the views that follow Link told, and an input wrapper made to follow again."""
    startup_run.run(c, 'way_in_parts', cases_with(part_cases), functions=PART_FUNCTIONS, waive=PART_WAIVE, start=STEPS)


def turn_cases(case):
    # the view that follows Link: none, one, one made anew, and one under others, each turned flat and back
    ops = READY + ['witurn', 'witurn']
    for i in range(1, 4):
        ops += ['pvput flat 1', 'wipace 2'] + kind(1) + ['wistart', 'witurn', 'witurn']
    case(ops + ['pvput count 0', 'witurn', 'pvput count ffffffff', 'witurn'])
    for over in range(1, 4):
        case(READY + ['pvput flat 1'] + [look(i) for i in range(over)] + ['witurn', 'witurn', away(0), 'witurn'])


@test('way_in_turns', sources=startup_run.SOURCES + ME)
def way_in_turns(c):
    """0x001E8A70 and 0x001E8A78: every view that follows Link turned as he goes flat, or comes off the wall."""
    startup_run.run(c, 'way_in_turns', cases_with(turn_cases), functions=[(0x001E8A70, 164)], waive=[(0x001E8AC0, 'held'), (0x001E8ADC, 'held')], start=STEPS)


@test('way_in_asked', sources=startup_run.SOURCES + ME)
def way_in_asked(c):
    """0x002FDB08: the event put in a queue, once; and with no events' object."""
    ops = READY + ['wiask', 'wiask', 'wievents run', 'wiask', 'wievents none', 'wiask', 'wievents other', 'wiother 1 1', 'wiask']
    startup_run.run(c, 'way_in_asked', [(NORMAL, ops, None)], functions=[(0x002FDB08, 52)], start=[READY])
