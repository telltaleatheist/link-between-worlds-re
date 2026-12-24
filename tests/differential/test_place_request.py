"""Another place asked for (src/game/common/place_request.cpp; docs/world-frame.md, "Asking for another place"): a door's or a
warp's request to each kind of place, with each fade, and each way it is refused; the task that gives way, the fader that took it
and every fader beside it; Link walking in when the event that held him is over; and a stage taken down, by itself and with the
memory it is in: against the original in Unicorn after main. tests/objects/place_request.py has the operations.
The places' own maps come from the player's dump."""
import itertools
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_faders import UI  # noqa: E402
from test_play_camera import FLAT, HERE, INF, NEGATIVE_NAN, QUIET_NAN, ROWS, SCREEN, SOUND, STEPS, link, row, w  # noqa: E402
from test_stage_file import NORMAL  # noqa: E402
from test_way_in import INPUT, STAGES, edges_of, field, rooms_of  # noqa: E402

ME = ['tests/differential/test_place_request.py', 'tests/differential/test_faders.py', 'tests/differential/test_game_ui_setup.py',
      'tests/differential/test_play_camera.py', 'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py', 'tests/differential/test_way_in.py', 'tests/objects/byaml_file.py', 'tools/byaml.py']
WORLD = 'pqworld kind 5 number 1 next ff kind24 5 number24 2 kind30 5 number30 3 kind3c 5 number3c 4 kind54 5 number54 6 m63 0 m64 0'
FREE = 'pqworld next ff'   # nothing on its way
BEGIN = UI + ['rm1c 1', 'fset 1', 'fdrop', 'rscene', 'rzput e28 1', 'fk - -', 'cplace 5 1 -', link(**HERE), 'pqready', 'pqparts', 'pqlink 5f 1', 'pqevents idle']
READY = BEGIN + ['pqtasks 0 1', WORLD]
AGAIN = ['pqagain', FREE, 'pqevents idle']


def collected(ops_of):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))
    ops_of(case)
    return out


REQUEST_FUNCTIONS = [(0x004EF418, 496), (0x004EFA7C, 48), (0x004EFAB0, 48), (0x004EFAE4, 16), (0x004AB708, 232), (0x00518B3C, 116), (0x0014AFE8, 36),
                     (0x0014B00C, 116), (0x0049F7B8, 28), (0x0049F8F0, 48), (0x0043BC3C, 52), (0x0043BCDC, 208), (0x00292528, 60), (0x004EF3B0, 76)]
GUARD = 'the static\'s guard answers 0 only when another thread has the record made meanwhile'
BELOW = 'a place in the list counted up to its count, then compared with the same count'
CAST = 'every fader is of the type the cast asks for (its slot +0x08), and null was passed over'
REQUEST_WAIVE = [(0x004EF4C4, 'held'), (0x004EF4F4, 'held'), (0x004EF4FC, 'held')] + [(a, 'failed') for a in (0x004AB7B4, 0x004AB7B8, 0x004AB7C0)] + [(0x004AB7C4, 'held')]   # GUARD, CAST; BELOW


def request_cases(case):
    # to each kind of place from a few, the fade chosen by where it goes: the same kind and another, whole or not
    for now in (0, 1, 5, 7, 8, 0x26):
        ops = READY + ['pqworld kind %x number 1' % now]
        for to in list(range(0x28)) + [0x7F, 0x80, 0xFF]:
            ops += AGAIN + ['pqask %x 2 0 %d' % (to, to & 1)]
        for whole, number in itertools.product((0, 1), (0, 1, 0x25, 0x26, 0x2C)):
            ops += AGAIN + ['pqask %x %x 0 %d' % (now, number, whole)]
        case(ops)
    # to every number there is of the two fields, whose stages you walk between or not
    for now, from_ in itertools.product((0, 1), (0, 3)):
        ops = READY + ['pqworld kind %x number %x' % (now, from_)]
        for number in list(range(0x30)) + [0xFFFFFFFF]:
            ops += AGAIN + ['pqask %x %x 0 0' % (now, number)]
        case(ops)
    # each fade there is, for a place of the same kind and of another; and by the tasks' own ways
    ops = READY
    for fade, to in itertools.product(range(14), (5, 0, 8)):
        ops = ops + AGAIN + ['pqask %x 2 %x 0' % (to, fade)]
    for fade in range(14):
        ops += AGAIN + ['pqstage %x' % fade] + AGAIN + ['pqcourse %x' % fade]
    case(ops)
    # refused: on its way already, Link can't leave, a fade on, the fader that would take it at work; twice; no stage's task, and then none by its own way
    ops = READY
    for no in (['pqworld next 5'], ['pqworld next 0'], ['pqlink 5f 0'], ['pqbusy 0 1'], ['pqbusy 5 2'], ['pqbusy 0 1', 'pqbusy 5 3']):
        for to, fade in itertools.product((5, 1), (0, 5)):
            ops = ops + AGAIN + no + ['pqask %x 2 %x 0' % (to, fade), 'pqlink 5f 1']
    ops += AGAIN + ['pqask 5 2 0 0', 'pqask 5 3 0 0', FREE, 'pqask 5 3 0 0', FREE, 'pqask 1 3 0 0']
    ops += AGAIN + ['pqask 1 2 0 0', FREE, 'pqask 1 3 0 0', FREE, 'pqask 5 3 0 0']
    case(ops)
    case(BEGIN + ['pqtasks 0 0', WORLD, 'pqask 5 2 0 0', 'pqstage 0', 'pqask 5 2 0 1'])
    case(BEGIN + ['pqtasks - 1', WORLD, 'pqask 5 2 0 0', 'pqask 5 2 0 0'] + AGAIN + ['pqask 5 2 0 1'])   # under no task
    case(BEGIN + ['pqtasks 0 2', WORLD, 'pqask 5 2 0 0', 'pqask 5 2 0 0'])   # the stage's under none
    # the event that is to hold Link: taken, running, refused by the events
    ops = READY
    for how, to in itertools.product(('idle', 'run', 'other', 'shut'), (5, 1)):
        ops = ops + AGAIN + ['pqevents ' + how, 'pqask %x 2 0 0' % to, 'pqhold', 'pqlink 5f 0', 'pqhold', 'pqlink 5f 1']
    case(ops)
    # an event over: the place kept is asked for, until it is taken
    ops = READY
    for no, kind in itertools.product(([], ['pqworld next 5'], ['pqlink 5f 0'], ['pqbusy 0 1']), (5, 0)):
        ops = ops + AGAIN + ['pqworld m63 0 m64 1 kind54 %x' % kind] + no + ['pqtold', 'pqtold', 'pqlink 5f 1']
    case(ops + AGAIN + ['pqworld m64 0', 'pqtold'])
    case(READY + ['pqworld m64 1 kind54 1', 'pqlack map', 'pqtold'], 'fault@4ef3ec')
    # nothing is asked for before the game's own scene is there: yes, and nothing done
    case(READY + ['pqlack scene', 'pqask 5 2 0 0', 'pqask 1 2 0 0'])
    # the change to its end: the old task goes once the screen is covered, and only then the new one is made, and uncovered
    case(READY + ['pqfollow', 'pqask 1 2 5 0'] + ['pqstep'] * 40 + ['pqnew'] + ['pqstep'] * 60)
    for fade in (0, 5):
        case(READY + ['pqask 5 2 %x 0' % fade] + ['pqstep'] * 50, 'fault@1dcd9c')   # Link's object isn't made here
    # the three places kept, and what is remembered of the stages
    for to in ('3c', '24', '30'):
        ops = READY + ['pqstates 3 2 0 5']
        for kind, fade in itertools.product((5, 1), (0, 5)):
            ops += AGAIN + ['pqworld kind%s %x' % (to, kind), 'pqto %s %x' % (to, fade)]
        case(ops)
    ops = READY
    for n, lists in ((0, ''), (1, '1'), (3, '0 2'), (8, '8 0 1 7'), (2, 'ffffffff 3'), (0, '4 4')):
        ops = ops + ['pqstates %x %s' % (n, lists), 'pqforget']
    case(ops)
    # the picture beside "loading"
    ops = READY + ['pqicon %x' % (k & 0xFFFFFFFF) for k in range(-0x80, 0x80)] + ['pqpicture %x' % (k & 0xFFFFFFFF) for k in (0, 1, 2, 0, 3, 1, -1, 0)]
    case(ops)

    # where it stops
    stop = lambda ops, at, ready=READY: case(ready + ops, 'fault@' + at)
    for lost, at in (('engine', '4ef434'), ('link', '53fd24'), ('faders', '14a368')):
        stop(['pqlack ' + lost, 'pqask 5 2 0 0'], at)
    stop(['pqlink bare', 'pqask 5 2 0 0'], '53fd3c')
    stop(['pqlack faders', 'pqask 5 2 5 0'], '14a368')
    stop(['pqlack events', 'pqask 5 2 0 0'], '4cddf4')
    stop(['pqlack map', 'pqask 5 2 0 0'], '4ef594')
    case(READY + ['pqlack map', 'pqask 1 2 0 0'])
    stop(['pqicon none', 'pqicon 0'], '43bd18')
    stop(['pqlack map', 'pqto 3c 0'], '4ab714')
    stop(['pqlack map', 'pqto 24 0'], '4ab714')
    stop(['pqlack link', 'pqhold'], '292528')
    stop(['pqstage null'], '14afe8')
    stop(['pqcourse null'], '14b058')
    case(READY + ['pqstage ffffffff'], 'ours@518b50')
    case(READY + ['pqcourse ffffffff'], 'ours@14b020')


@test('place_request', sources=startup_run.SOURCES + ME)
def place_request(c):
    """0x004EF418 with 0x0014AFE8, 0x0014B00C and what they call: each answer of a request for a place, the task that gives way, and
    the faders; the three places kept; what is remembered of the stages cleared; the loading picture; and each stop."""
    startup_run.run(c, 'place_request', collected(request_cases), functions=REQUEST_FUNCTIONS, waive=REQUEST_WAIVE, start=READY)


# --- Link walks in ---

WALK_FUNCTIONS = [(0x002FD784, 860), (0x004EF2E4, 204), (0x002923B0, 64), (0x001E8C44, 24), (0x00584A38, 72), (0x00588FD4, 88), (0x002FD59C, 68)]
ALWAYS = 'a register just given 1 is compared with 0'
WALK_WAIVE = [(0x002FD814, 'held')]   # ALWAYS
WAITS = ['pqready', 'pqparts', 'pqlink 5f 1', 'pqat ' + w(1.5, 0.25, -2.0), 'pqevents idle', WORLD]
WALKS = STEPS + ['pvstand 0'] + WAITS + ['pqangle 25555555 0']
IN, OUT = w(0.0, 0.0, 1.0), w(0.0, 0.0, -1.0)


def walk_cases(case):
    door = w(3.0, 0.5, -2.5)
    # through a way in and over an edge, in each kind of place and with each kind of camera; the camera there already or on its way
    for kind, steady in itertools.product((5, 0, 1, 0x20, 0x21, 0xFF), (0, 1)):
        ops = WALKS + [row('now', steady=steady), 'pvplace', 'pqworld kind %x' % kind]
        for room, way, by_door, on_way in itertools.product((0, 1), (IN, OUT, w(0.6, 0.0, -0.8), w(-0.8, 0.0, 0.0)), (0, 1), (0xFFFFFFFF, 0, 3)):
            ops += ['pqangle %s' % ('25555555 0' if room else '1A000000 12345678'), 'pvput v10c %x' % on_way, 'pqevents idle', 'pqput m12 1', 'pqenter %s %x %s %x' % (door, room, way, by_door)]
        case(ops + ['pqevents idle', 'pqwalk %s 40000000 1 %s %s' % (door, IN, w(2.5))])
    # as a painting on a wall: the camera's own place there, and how far round
    ops = WALKS + ['pqput yaw 20000000', link(**FLAT)]
    for kind, by_door in itertools.product((5, 0), (0, 1)):
        ops = ops + ['pqworld kind %x' % kind, 'pqevents idle', 'pqenter %s 1 %s %x' % (door, IN, by_door), 'pqround']
    case(ops)
    # places and ways at the edges, held in the room's area on each side or not
    edges = (0.0, -0.0, 1e-39, 1.0, -30.0, 30.0, 1e30, INF, -INF, QUIET_NAN, NEGATIVE_NAN)
    for steady in (0, 1):
        ops = WALKS + [row('now', steady=steady), 'pvplace']
        for v in edges:
            for at, way in ((w(v, 0.5, 1.0), IN), (w(1.0, v, 1.0), OUT), (w(1.0, 0.5, v), OUT), (door, w(v, 0.0, 1.0)), (door, w(0.0, v, -1.0)), (door, w(0.5, 0.0, v))):
                ops = ops + ['pqevents idle', 'pqenter %s 0 %s 1' % (at, way)]
        case(ops)
    # looking level, from below and from right above, where the eye is raised or lowered
    for pitch, yaw, steady in itertools.product((0, 0x038E38E3, 0x20000000, 0x40000000, 0xEAAAAAAB, 0x7F49F49F, 0x80000000), (0, 0x9ABCDEF0), (0, 1)):
        ops = WALKS + [row('now', steady=steady), 'pvplace', 'pqangle %x %x' % (pitch, yaw)]
        for z in (-20.0, 0.0, 20.0):
            for way in (OUT, IN, w(0.0, 0.0, -0.0)):
                ops = ops + ['pqevents idle', 'pqenter %s 0 %s 1' % (w(0.5, 0.5, z), way)]
        case(ops)
    # not taken: in another state, by the events; and the ones that wait on it told so
    ops = WALKS
    for state, how in (('5e', 'idle'), ('0', 'idle'), ('ffff', 'idle'), ('5f', 'none'), ('5f', 'run'), ('5f', 'other'), ('5f', 'shut'), ('5f', 'idle')):
        ops = ops + ['pqlink %s 1' % state, 'pqevents ' + how, 'pqwalk %s 1234 1 %s %s' % (door, IN, w(-1.0)), 'pqworld m63 1', 'pqway %s 20000000 1' % door, 'pqtold', 'pqtold']
        ops += ['pqevents ' + how, 'pqput kind 0', 'pqcrack', 'pqcrack']
    case(ops)
    # an event over: he walks in by the entrance kept, from before it and from past it, and only once
    ops = WALKS
    for angle, at in itertools.product((0, 0x20000000, 0x40000000, 0x80000000, 0xC1234567),
                                       (w(1.5, 0.25, -2.0), w(9.0, 0.0, 9.0), w(-9.0, 1.0, -9.0), w(3.0, 0.5, -2.5), w(QUIET_NAN, 0.0, 0.0), w(0.0, INF, 0.0))):
        ops = ops + ['pqevents idle', 'pqworld m63 1 m64 1', 'pqat ' + at, 'pqway %s %x 1' % (door, angle), 'pqtold']
    case(ops + ['pqworld m63 0 m64 0', 'pqtold'])
    # whether the event is free, and what the camera tells
    ops = WALKS
    for how in ('idle', 'run', 'other', 'shut', 'idle 0', 'idle 1', 'other 0', 'run 1'):
        ops = ops + ['pqput kind 0', 'pqevents ' + how, 'pqfree event', 'pqfree other', 'pqcrack', 'pqfree event', 'pqfree other']
    for name, value in (('m84', 1.5), ('more', 3.0)):
        ops += ['pvput %s %s' % (name, w(value)), 'pqlook']
    case(ops + ['pqangle 12345678 9ABCDEF0', 'pqlook', row('now', pitch=70.0, distance=3.0, fov=35.0), 'pvplace', 'pqlook'])

    case(WALKS + [link(**FLAT), 'pqlack map', 'pqenter %s 0 %s 1' % (door, IN)])   # flat, nothing is asked of the map: nothing made ready then

    # where it stops
    enter = ['pqenter %s 0 %s 1' % (door, IN)]
    stop = lambda ops, at: case(WALKS + ops, 'fault@' + at)
    for lost, at in (('link', '556e64'), ('world', '2fd858'), ('camera', '2fd88c'), ('map', '2fd8a0'), ('stage', '5230c0')):
        stop(['pqlack ' + lost] + enter, at)
    stop([link(**FLAT), 'pqlack camera'] + enter, '588fd4')
    stop([row('now', steady=1), 'pvplace', 'pqlack stage'] + enter, '2fd97c')
    stop(['pvput view 0'] + enter, '588fe0')
    stop(['pvput row 0'] + enter, '2fd96c')
    stop(['pvput states 0', 'pqround'], '1e8c4c')
    walk = ['pqwalk %s 0 1 %s 0' % (door, IN)]
    for ops, at in ((['pqlack link'], '2923b0'), (['pqlink bare'], '2923b8'), (['pqlack event'], '2fd7a4')):
        stop(ops + walk, at)
    told = ['pqworld m63 1', 'pqway %s 0 1' % door]
    for ops, at in ((['pqlack map'], '4ef314'), (['pqlack link'], '4ef354'), (['pqat none'], '115c74')):
        stop(told + ops + ['pqtold'], at)
    stop(['pqevents idle', 'pqfree none'], '584a4c')
    case(WALKS + ['pqenter %s 40 %s 1' % (door, IN)], 'ours@5230c0')
    case(WALKS + [row('now', steady=1), 'pvplace', 'pqenter %s ffff %s 1' % (door, IN)], 'ours@2fd97c')


@test('place_request_walk', sources=startup_run.SOURCES + ME)
def place_request_walk(c):
    """0x002FD784 with 0x002923B0, 0x004EF2E4 and what they call: Link walking in through a door or over an edge, where the camera goes
    for it, the entrance kept until the event that holds him is over; and each stop."""
    startup_run.run(c, 'place_request_walk', collected(walk_cases), functions=WALK_FUNCTIONS, waive=WALK_WAIVE, start=[STEPS, WALKS])


def map_cases(case):
    draw = random.Random(428)
    for name in STAGES:
        path = 'World/Byaml/%s_stage.byaml' % name
        edges = sorted(edges_of(rooms_of(path)))
        zero = w(0.0, 0.0, 0.0)
        ops = ['tfile ' + path, 'jheap 80000', 'tstage 2', 'tsystem ' + zero, 'tnew', 'trails ' + zero, 'cmgr', 'cplace 11 1 ' + name, 'careas'] + SCREEN + ROWS
        ops += [link(**HERE), 'cnow 0 1', 'pvmake', 'pvplace'] + SOUND + ['pvstand 0'] + WAITS + ['pqangle 25555555 0']
        # by each of its own ways in, from a step before it, then over some of the edges between its rooms
        for i in range(12):
            for back in (-2.0, 2.0):
                ops += ['pqevents idle', 'pqworld m63 1 kind %x' % draw.choice((0, 0x11)), 'pqdoor %x' % i, 'pqat ' + w(back, 0.0, back), row('now', steady=i & 1), 'pqtold']
        for a, b, axis, at in draw.sample(edges, min(6, len(edges))):
            way = [0.0, 0.0, 0.0]
            way[axis] = 1.0
            for v10c in (0, 0xFFFFFFFF):
                ops += ['cnow %x 1' % a, 'pvput v10c %x' % v10c, 'pqevents idle', 'pqwalk %s 0 %x %s %s' % (w(*at), b, w(*way), w(2.0)),
                        'pqevents idle', 'pqenter %s %x %s 1' % (w(*at), b, w(*way))]
        case(ops)


@test('place_request_maps', sources=startup_run.SOURCES + ME)
def place_request_maps(c):
    """Link walking in on maps of the player's: by each stage's own ways in, and over edges between its rooms."""
    startup_run.run(c, 'place_request_maps', collected(map_cases), functions=[])


# --- a stage taken down ---

DOWN_FUNCTIONS = [(0x0027735C, 72), (0x0016F13C, 96)]
DOWN_WAIVE = []


def down_cases(case):
    each = [('World/Byaml/%s_stage.byaml' % name, sorted(rooms_of('World/Byaml/%s_stage.byaml' % name))) for name in STAGES]
    for n, (path, rooms) in enumerate(each):
        # its place and its camera areas in a heap of their own, and what looks at it in another
        ops = ['jheap 40000', 'cmgr', 'tfile ' + path, 'jheap 80000', 'tstage 2', 'tsystem ' + w(0.0, 0.0, 0.0), 'tnew', 'trails ' + w(0.0, 0.0, 0.0),
               'cplace %x 1 %s' % (n, STAGES[n]), 'careas', 'lvmgr 1', 'pqkept 0']
        some = [[0], [rooms[-1], 0x3F], list(range(0x40))][n % 3]
        listed = ['pqtargets ' + ' '.join('%x' % r for r in some)]
        case(ops + ['pqleft', 'pqdown', 'pqleft'])
        case(ops + listed + ['pqleft', 'pqdown', 'pqleft'])
        # emptied under it, as the field left behind is: in either half, with its rooms in the collision's list or not
        for half, more in ((0, []), (1, listed)):
            drop = [o for o in field(1 - half) if not o.startswith('wiheap')] + ['pqkept %x' % half] + more
            case(ops[:-1] + ['wiready'] + drop + ['pqleft', 'widrop', 'pqleft'])
        if not n:
            case(ops + listed + ['lvmgr 0', 'pqdown', 'pqleft'])
            case(ops + listed + ['pqdown nomap', 'pqleft'])


@test('place_request_down', sources=startup_run.SOURCES + ME)
def place_request_down(c):
    """0x0027735C and 0x0016F13C: stages of the player's taken down, each by itself and by the memory it is in being emptied (0x004EF004):
    the rooms out of the collision's list, what the map object keeps of it, and the heap."""
    startup_run.run(c, 'place_request_down', collected(down_cases), functions=DOWN_FUNCTIONS, waive=DOWN_WAIVE)
