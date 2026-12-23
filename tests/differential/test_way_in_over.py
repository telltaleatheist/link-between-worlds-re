"""The end of a way in (docs/world-frame.md, "The event of a way in" and "The map of a dungeon"): the event told that Link is
there, for each of its kinds, on a stage with rooms that name each other; what the other rooms do then; and the map of a
dungeon in the interface covered anew, against the original in Unicorn after main. Compared after each call: the event, the
camera, each room's state, the floors visited, both covers whole, the texture map, the course heap and what was called.
tests/objects/way_in_over.py has the operations."""
import itertools
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_camera_area import held, limit, limits  # noqa: E402
from test_play_camera import HERE, ROWS, SCREEN, SOUND, link, w  # noqa: E402
from test_stage_file import NORMAL, room  # noqa: E402
from test_way_in import EVENT, INPUT, STAND, field, kind  # noqa: E402

ME = ['tests/differential/test_way_in_over.py', 'tests/differential/test_way_in.py', 'tests/differential/test_play_camera.py',
      'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py', 'tools/byaml.py']
# the rooms 1 and 2 name 0, 0 and 4 name 1, 0 names 2, none names 3, 4 and 5
ROOMS = held([room(0, 10, (11, 0), (12, 0)), room(1, 11, (10, 0)), room(2, 12, (10, 0)), room(3, 13), room(4, 14, (11, 0)), room(5, 15)],
             files=[limits([limit(10, -4.0, -1.0, -3.0, 4.0, 1.0, 3.0), limit(11)])])
START = ([o.replace('jheap 60000', 'jheap 80000') for o in ROOMS] + ['cnow 0 1'] + SCREEN + ROWS + [link(**HERE), 'pvmake', 'pvplace'] + SOUND +
         STAND + INPUT + EVENT + ['cseen 8 0 0', 'ovkind 8 0', 'ovthere all 1'])
ONE, SOME = '3f800000', '3f19999a'   # 1.0 and 0.6
NONE = 0xFFFFFFFF


def states(*of):
    """The rooms' states: each a state, the one before, its frames."""
    return ['ovstate %x %x %x %x %s' % (i, c & 0xFF, p & 0xFF, n, ONE) for i, (c, p, n) in enumerate(of)]


ALL_ACTIVE = states(*[(2, 1, 0x20 + i) for i in range(6)])

def cases_with(ops_of):
    """The cases `ops_of` gives, each from START on."""
    out = []
    ops_of(lambda ops, stop=None: out.append((NORMAL, START + list(ops), stop)))
    return out


# --- the event told ---

EVENT_FUNCTIONS = [(0x002FD11C, 96), (0x002FD190, 300)]   # between them its table of the kinds
EVENT_WAIVE = [(0x002FD1A8, 'held'), (0x002FD204, 'held')]   # a register just given 1 is compared with 0: Link flat makes no difference


def event_cases(case):
    # each kind, waited for and not, as the camera goes there; then to its end; and told twice
    for k, now, pace, room_ in itertools.product(range(6), (0, 1), (0, 2), (0, 1, 3)):
        ops = ALL_ACTIVE + ['ovanswer d', 'cnow %x 1' % room_] + (field() if k == 3 else []) + kind(k, pace, room_=room_, back=7) + ['wistart', 'pvstep', 'ovarrive %x' % now]
        for _ in range(3):
            ops += ['wistep', 'pvstep', 'ovarrive 0']
        ops += ['pvput v10c 0', 'ovarrive 0', 'ovarrive 1', 'wistep', 'wiend', 'pvstep', 'ovarrive 0', 'ovarrive 1']
        case(ops)
    # the frames the camera has left, around none; the flat Link; kinds past the last
    for k, now, left, flat in itertools.product((1, 2, 3), (0, 1), (0, 1, 2, 0x7FFFFFFF, 0x80000000, NONE), (0, 1)):
        case(ALL_ACTIVE + ['ovanswer d'] + kind(k, flat=flat, back=7) + ['pvput v10c %x' % left, 'ovarrive %x' % now])
    for k, now in itertools.product((6, 7, 0x80, 0xFF), (0, 1)):
        case(ALL_ACTIVE + kind(k) + ['ovarrive %x' % now])
    # it is not the one that runs: it waits, another runs or none, there are none; and the flag alone was set before
    for how, now, k in itertools.product(('none', 'idle', 'ask'), (0, 1, 0x80), (0, 1, 2, 4)):
        case(ALL_ACTIVE + kind(k)[:-1] + ['wievents ' + how, 'ovarrive %x' % now, 'ovarrive %x' % now])
        if how != 'none':
            case(ALL_ACTIVE + kind(k)[:-1] + ['wievents ' + how, 'wievents other', 'ovarrive %x' % now, 'ovarrive %x' % now])
    for k, now in itertools.product(range(5), (0, 1)):
        case(ALL_ACTIVE + kind(k) + ['wiput ending 1', 'ovarrive %x' % now, 'wiput ending 0 letgo 1', 'pvput v10c 0', 'ovanswer d', 'ovarrive %x' % now])
    # the camera will not let its view go: told once, the event asks once and then waits, however long
    for k in (1, 2, 3):
        case(ALL_ACTIVE + ['ovanswer d'] + kind(k) + ['wistart', 'pvput v10c 0', 'wiput id 77', 'ovarrive 0'] + ['wistep', 'pvstep', 'ovarrive 1'] * 8)
    # no map: no room is told
    for k, now in itertools.product((1, 2, 3, 4), (0, 1)):
        case(kind(k) + ['pvput v10c 0', 'wilack map', 'ovarrive %x' % now])
    # where it stops
    for k, first, second in ((1, '2fd1b4', '2fd1bc'), (3, '2fd1b4', '2fd1bc'), (2, '2fd224', '2fd22c')):
        case(kind(k) + ['wilack camera', 'ovarrive 0'], 'fault@' + first)
        case(kind(k) + ['pvput view 0', 'ovarrive 0'], 'fault@' + second)
        case(ALL_ACTIVE + ['ovanswer d'] + kind(k) + ['pvput view 0', 'ovarrive 1'])
        case(ALL_ACTIVE + ['ovanswer d'] + kind(k) + ['pvput v10c 0', 'wipace none', 'ovarrive 0'], 'fault@2fd260')
        case(ALL_ACTIVE + ['ovanswer d'] + kind(k) + ['wipace none', 'ovarrive 1'])
    for k in (1, 2, 4):
        case(kind(k) + ['pvput v10c 0', 'wilack stage', 'ovarrive 0'], 'fault@276ef4')
    case(kind(3) + ['pvput v10c 0', 'wilack stage', 'ovarrive 0'])
    case(ALL_ACTIVE + kind(1) + ['pvput v10c 0', 'ovarrive 0'], 'notported@16e95c')


@test('way_in_over', sources=startup_run.SOURCES + ME)
def way_in_over(c):
    """0x002FD11C: the event told that Link is there: each kind, waiting for the camera and not, running, waiting its turn or
    forgotten, a camera that will not let its view go, and at each stop."""
    startup_run.run(c, 'way_in_over', cases_with(event_cases), functions=EVENT_FUNCTIONS, waive=EVENT_WAIVE, start=START)


# --- the other rooms ---

ROOM_FUNCTIONS = [(0x00276ED4, 736), (0x0027B078, 48)]
ROOM_WAIVE = ([(0x00276F44, 'failed'), (0x00276F48, 'held'), (0x00276F4C, 'failed')] +   # a place below the count just compared with it
              [(0x00276FC8, 'held'), (0x00277094, 'held')])                              # a word whose bit 0 was just seen set is not 0


def rooms_cases(case):
    # Link in each room, both ways; some rooms with nothing there; twice
    for now, fade in itertools.product((0, 1, 2, 3, 4, 5), (0, 1)):
        case(ALL_ACTIVE + ['ovanswer d', 'cnow %x 1' % now, 'ovleave %x' % fade, 'ovthere 3 0', 'ovthere 4 80', 'ovleave %x' % (1 - fade), 'ovleave %x' % fade])
    # from each state, none included, the handler for leaving it plain, by the table or none, and so for the one gone to
    for fade, way in itertools.product((0, 1), 'pv0n'):
        to = 3 if fade else 4
        ops = states((0, 0xFF, 1), (0xFF, 0xFF, 2), (0, 4, 3), (1, 0, 4), (3, 2, 5), (4, 3, 6)) + ['ovanswer d', 'cnow 3 1']
        for i in range(6):
            ops += ['ovexit %x %x %s' % (i, s, way) for s in range(5)] + (['oventer %x %x %s' % (i, to, way)])
        case(ops + ['ovleave %x' % fade, 'cnow ffff 1', 'ovleave %x' % fade])
    case(ALL_ACTIVE + ['cnow 3 1', 'ovleave 0'], 'notported@16e95c')
    # a change that is logged: with names it stops at the writer
    for names, stop in (('5', 'notported@10beb4'), ('1', 'notported@10beb4'), ('0', 'notported@10beb4')):
        case(ALL_ACTIVE + ['ovanswer d', 'cnow 3 1', 'ovlog 4 ' + names, 'ovleave 1'], stop)
    # Link in no room: the rooms that name it are read in an entrance's place
    for count, stop in (('0', None), ('80000000', None), ('bf800000', None), ('3f800000', 'fault@276f4c')):
        case(ALL_ACTIVE + ['ovanswer d', 'cnow ffff 1', 'ovword 33 0 ' + count, 'ovword 33 2 0', 'ovleave 1'], stop)
    # the floors, by the kind of place: visited, or the actors told
    crowd = 'wiactors 0,0,0 1,0,0 - 1,1,0 1,ff,1 0,0,1'
    for k in list(range(7, 0x18)) + [0, 0x7F, 0x80, 0xFF]:
        ops = ALL_ACTIVE + ['ovanswer d', 'ovanswer f', 'ovkind %x 0' % k, crowd, 'ovlast 3', 'cnow 0 1']
        for last, here, seen in ((1, 2, 3), (2, 2, 4), (0, 0, 1), (1, 0, 0xFFFF), (0xFFFF, 1, 0xB), (0, 0xFFFF, 0x7FFF), (1, 0x8000, 0x8000)):
            ops += ['ovfloor 3 %x 9' % last, 'ovfloor 0 %x %x' % (here, seen), 'cseen 8 0 0', 'ovleave 1']
        case(ops)
    for word in ('0', '20001', '30000', 'ffff0000', '2ffff'):   # no room before: its floor is in an entrance's place
        case(ALL_ACTIVE + ['ovanswer d', 'ovanswer f', 'ovkind b 0', crowd, 'ovlast ffff', 'cnow 0 1', 'ovword 21 4 ' + word] +
             [o for here in (0, 2, 3, 0xFFFF) for o in ('ovfloor 0 %x 1' % here, 'ovleave 1')])
    case(ALL_ACTIVE + ['ovanswer d', 'ovkind b 0', 'wiactors', 'ovlast 3', 'cnow 0 1', 'ovfloor 0 2 2', 'ovleave 1'])
    floor = ALL_ACTIVE + ['ovanswer d', 'ovlast 3', 'cnow 0 1', 'ovfloor 3 1 1', 'ovfloor 0 2 2']
    case(floor + ['ovkind b 0', crowd, 'ovleave 1'], 'notported@437438')
    case(floor + ['ovkind 11 0', 'wilack actors', 'ovleave 1'], 'fault@52fd88')
    case(floor + ['ovkind b 0', 'wilack actors', 'ovfloor 0 1 1', 'ovleave 1', 'ovfloor 0 0 1', 'ovleave 1'])
    # what is not there
    case(floor + ['wilack world', 'ovleave 1'], 'fault@27710c')
    case(floor + ['wilack world', 'cnow ffff 1', 'ovword 33 0 0', 'ovleave 1'])
    case(floor + ['wilack ui', 'ovleave 1'])
    case(floor + ['wiui none', 'ovleave 1'])
    # no rooms
    for now in ('0', 'ffff', '3'):
        case(floor + ['ovrooms 0', 'cnow %s 1' % now, 'ovleave 1'])
    # a room past the last: read past the rooms
    past = floor + ['ovanswer f', crowd]
    case(past + ['cnow 60 1', 'ovleave 1'], 'ours@276f30')   # the free memory after it: no room there names it
    case(past + ['cnow 8001 1', 'ovleave 1'], 'fault@276f30')
    case(past + ['ovrooms 0', 'cnow 40 1', 'ovleave 1'], 'ours@277158')
    case(past + ['ovrooms 0', 'cnow 40 1', 'ovkind 9 0', 'ovleave 1'], 'ours@277144')
    for k in (8, 9, 0xB):
        case(past + ['ovkind %x 0' % k, 'ovlast 40', 'ovleave 1'], 'ours@277154')
    case(past + ['ovkind b 0', 'ovlast 7fff', 'ovleave 1'], 'fault@277154')


@test('way_in_over_rooms', sources=startup_run.SOURCES + ME)
def way_in_over_rooms(c):
    """0x00276ED4 and 0x0027B078: the rooms that go and those that stay, from each state with each kind of handler, the floors of
    each kind of place, Link in no room, and at each stop."""
    startup_run.run(c, 'way_in_over_rooms', cases_with(rooms_cases), functions=ROOM_FUNCTIONS, waive=ROOM_WAIVE, start=START)


# --- the map ---

MAP_FUNCTIONS = [(0x0051B20C, 20), (0x0043D874, 36), (0x00467704, 104), (0x00468030, 924), (0x00582178, 60), (0x0052A378, 192)]
MAP_WAIVE = ([(0x00468070, 'held')] +   # the static's guard answers 0 only when another thread has the list made meanwhile
             [(a, 'failed') for a in (0x004680BC, 0x004680C0, 0x004680C4, 0x00468104, 0x0046810C, 0x00468130, 0x00468134, 0x004681CC,
                                      0x004681D8, 0x00468270, 0x00468278)] +             # a place below the count just compared with it
             [(a, 'held') for a in (0x004680C8, 0x00468108, 0x004681D0, 0x004681DC, 0x00468274)] +
             [(a, 'failed') for a in (0x0046818C, 0x00468194, 0x004681A8, 0x004681B0)] +   # the loop runs over the covers 0 and 1
             [(0x00468244, 'held')] +   # the list's count, just seen not to be 0, is counted up from 0
             [(0x0046828C, 'failed')] + [(a, 'run') for a in range(0x00468290, 0x004682A0, 4)] + [(0x004682A4, 'held')])   # 0x2000 words, two at a time
# two floors: 1 with the rooms 1 to 3 and its own picture, the basement -1 with 1 and 2
PICTURES = ['ovpic 0 1 0 0 11', 'ovpic 1 1 1 1 22', 'ovpic 2 1 2 1 33', 'ovpic 3 1 3 1 44', 'ovpic 4 ff 1 1 55', 'ovpic 5 ff 2 1 66']
CLIPS = 'ovclips 1.1 1.2 ffff.1 1.3 ffff.2 2.1 ff.1'
MAP = ['ovkind 9 0', 'ovmap 1 1'] + PICTURES + [CLIPS, 'ovseen 0 0 0 0']


def map_cases(case):
    # the rooms seen one after another, then the other floor and back: each cover made, kept and found again
    ops = MAP + ['ovchanged', 'ovchanged']
    for seen in (1, 3, 3, 1, 0xB, 0, 0xFFFFFFFF, 0x20, 2):
        ops += ['ovseen %x ffffffff 0 0' % seen, 'ovput dirty ff', 'ovchanged']
    for floor in (0xFF, 1, 0xFF, 2, 0, 0xFF, 1):
        ops += ['ovput floor %x' % floor, 'ovchanged', 'ovseen 14 0 0 0', 'ovchanged']
    case(ops)
    # by way of the rooms
    case(MAP + ALL_ACTIVE + ['ovanswer d', 'cnow 0 1', 'ovfloor 0 1 1', 'ovleave 1', 'ovseen 1 0 0 0', 'ovleave 0'])
    # another part of the interface is open, there is no map, no file, a place that is no dungeon
    case(['ovkind 9 0', 'ovmap 1 0'] + PICTURES + [CLIPS, 'ovseen 1 0 0 0', 'ovchanged', 'ovmap 1 none', 'ovchanged', 'wiui none', 'ovchanged'])
    case(MAP + ['ovput file 0', 'ovchanged', 'ovcover none 1'])
    for k in (0, 8, 9, 0x15, 0x16, 0x7F, 0x80, 0xFF):
        case(MAP + ['ovseen 3 0 0 0', 'ovkind %x 0' % k, 'ovlist 40 1', 'ovchanged', 'ovkind %x 1' % k, 'ovlist 40 1', 'ovchanged'])
    # the list: none, full, no room at all, no clips; each floor; the last of the kind's flags, and past them
    case(MAP + ['ovseen ffffffff 0 0 0'] + ['ovlist %s %x' % (m, f) for m in ('none', '0', '1', '2', '3', '40') for f in (1, NONE, 2, 0xFF, 0x10001, 0)] +
         ['ovclips empty', 'ovlist 40 1', 'ovchanged', 'ovclips none', 'ovlist 40 1', 'ovlist none 1', 'ovchanged'])
    many = 'ovclips ' + ' '.join('%x.%x' % (1 + (i % 3 == 0), i) for i in range(0x80))
    case(MAP + [many, 'ovseen 80000001 7fffffff 10001 c0000000', 'ovlist 40 1', 'ovlist 40 2', 'ovseen ffffffff ffffffff ffffffff ffffffff', 'ovlist 40 1',
                'ovlist 40 2', 'ovchanged'])
    case(MAP + [many + ' 2.1 2.2', 'ovseen 1 0 0 0', 'ovlist 40 1'])
    case(MAP + [many + ' 2.1 1.2', 'ovseen 1 0 0 0', 'ovlist 40 1'], 'ours@52a3d4')
    # given a list: rooms on it that have no picture, none on it, the numbers past a byte
    case(MAP + ['ovclips 1.1 1.2 1.3 1.101 1.ffff 1.81', 'ovpic 6 1 81 1 77', 'ovpic 7 80 1 1 =1'] +
         ['ovcover %s %x' % (s, f) for f in (1, 0xFFFFFFFF, 0xFF, 0xFFFFFF80) for s in ('none', '-', '0', '1,0', '3', '4', '5', '2,1,0', '0,1,2,5')])
    # what the covers say they are made of, and which was last
    for last in (0, 1, 2, 3, NONE, 0x80000000):
        case(MAP + ['ovput last %x' % last, 'ovcover none 1', 'ovcover none ffffffff', 'ovcover none 1', 'ovcover - 2', 'ovput last %x' % last, 'ovcover - 2'])
        case(MAP + ['ovput last %x count0 1 count1 1' % last, 'ovcover - 2'])
    for i, count in itertools.product((0, 1), (0, 1, 3, 4)):
        case(MAP + ['ovput count%x %x' % (i, count), 'ovcover none 1', 'ovcover none 2', 'ovcover none 1'])
    # covers with less room than the pictures: the count stays, and none is found again
    case(MAP + ['ovput most0 2 most1 2'] + ['ovcover none 1', 'ovcover none 1', 'ovcover none ffffffff', 'ovcover none 1', 'ovcover - 2'])
    case(MAP + ['ovput most0 3 most1 3'] + ['ovcover none 1', 'ovcover none 1'])
    # one picture taken for two, and more pictures than the list holds
    case(MAP + ['ovpic 2 1 2 1 =1', 'ovcover none 1', 'ovcover none 1'])
    for n in (0x3F, 0x40, 0x41, 0x44):
        case(['ovkind 9 0', 'ovmap 1 1'] + ['ovpic %x 1 %x 1 %s' % (i, i, '9' if i == 0 else 'a' if i == n - 1 else '=0') for i in range(n)] +
             ['ovclips 1.0', 'ovcover none 1', 'ovcover 0 1', 'ovcover none 1'])
    case(['ovkind 9 0', 'ovmap 1 1', CLIPS, 'ovseen 1 0 0 0', 'ovchanged', 'ovcover none 1'])   # no pictures at all
    # where it stops
    case(MAP + ['ovput pixels1 0', 'ovcover none 1'], 'fault@1104a8')
    case(MAP + ['ovput last 1 pixels0 0', 'ovcover none 1'], 'fault@1104a8')
    case(MAP + ['ovput pixels0 0', 'ovcover - 2'])   # made of nothing, as it is asked: its address is taken as it is
    case(MAP + ['ovpic 2 1 2 1 none', 'ovcover none 1'], 'fault@4682ac')
    for what, at in (('pane', '468388'), ('material', '46839c'), ('maps', '404f34')):
        case(MAP + ['ovput %s 0' % what, 'ovcover none 1'], 'fault@' + at)
    case(MAP + ['wilack world', 'ovchanged'], 'fault@582184')
    case(MAP + ['wilack map', 'ovchanged'], 'fault@582194')
    case(MAP + ['wilack map', 'ovkind 9 1', 'ovchanged'])
    case(MAP + ['ovseen none', 'ovchanged'], 'fault@52a39c')
    case(MAP + ['ovseen none', 'ovlist none 1', 'ovkind 8 0', 'ovlist 40 1'])


@test('way_in_over_map', sources=startup_run.SOURCES + ME)
def way_in_over_map(c):
    """0x0051B20C to 0x00468030, with 0x00582178 and 0x0052A378: the rooms of a floor not seen yet covered on the map, both covers
    made, kept and found again, the list at its edges, and at each stop."""
    startup_run.run(c, 'way_in_over_map', cases_with(map_cases), functions=MAP_FUNCTIONS, waive=MAP_WAIVE, start=START)
