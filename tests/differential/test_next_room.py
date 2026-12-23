"""Link walks into the next room, on foot or flat along a wall (docs/world-frame.md, "Into the next room"), against the original in
Unicorn: the event asked for, the room made ready and those beside it woken, the room's light, and the pictures of the rooms left
behind. tests/objects/next_room.py has the operations, startup_place_light.py those of the light."""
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
import test_eye_views  # noqa: E402
import test_place_light  # noqa: E402
import test_way_in_over  # noqa: E402
from check import test  # noqa: E402
from test_area import flag_bit  # noqa: E402
from test_area_lights import HERE as LIT_LINK, go, poke  # noqa: E402
from test_place_light import made_file  # noqa: E402
from test_play_camera import HERE, ROWS, SCREEN, SOUND, link, row, w  # noqa: E402
from test_stage_file import room  # noqa: E402
from test_startup import NORMAL  # noqa: E402
from test_camera_area import SQUARE, fence, held, rail, uses, wide  # noqa: E402
from test_way_in import EVENT, INPUT, STAGES, STAND, edges_of, rooms_of as boxes_of, walk  # noqa: E402
from test_way_in_over import ALL_ACTIVE, START, states  # noqa: E402

ME = ['tests/differential/test_next_room.py', 'tests/differential/test_area_lights.py'] + sorted(set(test_place_light.ME + test_way_in_over.ME + test_eye_views.ME))

# --- the room's light ---

LIGHT_START = test_place_light.START + LIT_LINK
LIGHT_FUNCTIONS = [(0x002724E0, 0x88), (0x00272E30, 0x168), (0x00272FA4, 0x268), (0x0016B444, 0x104)]
# A place below the count it was just compared with (0x0027316C: the one taken was; 0x00272EB4: counted up from 0), or one of the two lights
LIGHT_DEAD = ([(a, 'failed') for a in (0x00272EA0, 0x00272EB4, 0x00272F24, 0x002730F8, 0x0016B474, 0x0016B47C, 0x0016B494, 0x0016B498, 0x0016B524)] +
              [(a, 'held') for a in (0x00272EEC, 0x00272EF0, 0x00272F28, 0x00272FDC, 0x00272FE0, 0x00273060, 0x00273064, 0x002730FC, 0x0027316C, 0x0016B478,
                                     0x0016B49C, 0x0016B528)] + [(a, 'run') for a in (0x00272EA4, 0x00272EA8, 0x00272EB8)])
# places with several areas, with flags that change them, dark and in the open
LIT_STAGES = ('CaveLight3', 'DungeonDark1', 'CaveLight18', 'FieldDark20', 'CaveDark9', 'DungeonHagure1', 'FieldLight34', 'FieldLight41', 'DungeonHera1')


def uniques(name):
    """The "UNQ" of each room of a stage of the player's, by its number."""
    files = startup_romfs.romfs()
    entry = files.find('/World/Byaml/%s_stage.byaml' % name)
    rooms = {e['ARG'][0]: e['UNQ'] for e in byaml.parse(files.read(entry, 0, entry[2]))['System'] if e.get('ID') == 0x1B}
    return [rooms.get(i, 0xFFFF) & 0xFFFF for i in range(max(rooms) + 1)]


def maps(live=0, a=0, room=0, count=1, b=0, there=1, stage=1):
    return 'rqmap %x %x %x %x %x %x %x' % (there, live, a, b, stage, room & 0xFFFF, count)


def rooms_of(*uniques_):
    return 'rjrooms ' + ' '.join('%x' % (u & 0xFFFF) for u in uniques_)


def light_cases():
    out = []
    case = lambda ops, stop=None: out.append((NORMAL, LIGHT_START + list(ops), stop))
    every = 0xFFFFFFFF
    # through the rooms of places of the player's, there and back, with none of the story's flags set and with all
    for name in LIT_STAGES:
        there, ops = uniques(name), go(name)
        for live in (0, every):
            order = [i for i, u in enumerate(there) if u != 0xFFFF]
            order = order[:6] + order[:1]
            for i in order:
                ops = ops + [maps(live, 0, i, len(there)), rooms_of(*there), 'rjgo %x %x' % (there[i], i), 'rjstep 0 2']
        case(ops)
    # made-up environments: which is taken, by its kind, its flag and what it asks of it, whose rooms it names and the order they stand in
    env = lambda i, kind, flag, bank, want, *numbers: 'rqenv %x %x 0 %x %x %x 1' % (i, kind & 0xFF, flag, bank & 0xFF, want) + ''.join(' %x' % (n & 0xFFFF) for n in numbers)
    follow = 1 << flag_bit(1)
    base = go('CaveLight3') + [made_file()]
    here = lambda a=0, live=follow, room=1: [maps(live, a, room, 4), rooms_of(7, 8, -9, 8)]
    several = [
        [env(0, 3, 0, -1, 0, 8), env(1, 3, 0, -1, 0, 7, 8), env(2, 3, 0, -1, 0, 0xFFF7)],                      # none has a flag: the first
        [env(0, 3, 1, 0, 1, 8), env(1, 3, 2, 0, 1, 8), env(2, 3, 3, 0, 1, 8, 7)],                             # the furthest on
        [env(0, 3, 3, 0, 1, 8), env(1, 3, 2, 0, 1, 8), env(2, 3, 1, 0, 1, 8)],
        [env(0, 3, 0x8001, 5, 0, 8), env(1, 3, 2, 5, 0, 8), env(2, 3, 0x8001, 5, 0, 8)],                      # numbers without a sign; alike: the first
        [env(0, 3, 2, 5, 0, 8), env(1, 3, 9, 0, 0, 8), env(2, 3, 1, 5, 0, 8)],                                # by its set before its number
        [env(0, 3, 9, 0, 0, 8), env(1, 3, 2, 5, 0, 8), env(2, 3, 0, -1, 0, 8)],
        [env(0, 3, 0, -1, 0, 8), env(1, 0, 2, 0, 1), env(2, 2, 3, 0, 1)],                                     # for no room: the first on ends the looking
        [env(0, 3, 0, -1, 0, 8), env(1, 2, 2, 0, 0), env(2, 1, 1, 0, 1), ],
        [env(0, 0, 0, -1, 0, 8), env(1, 2, 0, -0x80, 1, 7), env(2, -1, 0, -1, 0)],                            # of a room's by having no flag
        [env(0, 3, 1, 0, 2, 8), env(1, 3, 1, 0, 0xFF, 8), env(2, 0, 1, 0, 1)],                                # what no flag is
        [env(0, 3, 1, 0, 1), env(1, 0x7F, 1, 0, 1, 1, 2, 3, 8), env(2, 3, 1, 0, 0, 8)]]
    for envs in several:
        ops = base + [poke('a', 0x1C, 4, 3)] + envs
        for a in (0, 2, 4, 6, 8, 0xE, 0xA):
            ops = ops + here(a) + ['rjstart 8', 'rjstart 7', 'rjstart fff7', 'rjgo 8 1']
        for live in (0, every & ~follow):   # they are not followed: only those with no flag
            ops = ops + here(0xE, live) + ['rjstart 8', 'rjgo 7 0']
        case(ops)
    # the areas of the rooms: none, one of several, and an entry of the lights for each; the list of those on without room
    ops = base + [poke('a', 0x1C, 4, 0)] + here() + ['rjplaces', poke('a', 0x1C, 4, 4)] + [env(i, 3, 0, -1, 0, *n) for i, n in enumerate(((), (8, 7), (7, 9), (0xFFF7,)))]
    case(ops + ['rjplaces', 'rjplaces', rooms_of(), 'rjplaces', rooms_of(9, 1, 7), 'rjplaces'])
    case(base + [poke('a', 0x1C, 4, 1), env(0, 3, 0, -1, 0, 8), 'rqp a 7cbc 4 0'] + here() + ['rjstart 8', 'rqp a 7cbc 4 1', 'rjstart 8', 'rqp a 7cbc 4 ffffffff', 'rjstart 8'])
    case(base + here() + [poke('l', 0x90, 4, 0), 'rjplaces', poke('a', 0x1C, 4, 0), 'rjstart 8'])   # no entry yet, the stage's own one either; no environment
    # Link in no room of the stage: none is told
    for number in (-1, 4, 3):
        case(base + [poke('a', 0x1C, 4, 1), env(0, 3, 0, -1, 0, 8)] + here(room=number) + ['rjgo 8 %x' % (number & every)])
    # the room and the area turned to: a dark one in each kind of place, the lights' numbers past a byte
    dark = go('CaveDark5') + here()
    ops = dark
    for kind in list(range(0x14, 0x20)) + [0, 0x7F, 0x80, 0xFF]:
        for was in (0, 0xFF):
            ops = ops + ['ryroom 1 %x' % kind, 'rjfar %x' % was, 'rjturn %x 0' % (0x100 + kind), 'rjturn 2 ffffffff']
    ops += ['ryroom 0 0', 'rjfar ff', 'rjturn 1 0']
    for state in range(4):
        ops += ['rjp g%x 8 1 1' % k for k in (0, 1)] + ['rjp g%x 10 1 %x' % (k, state) for k in (0, 1)] + ['rjp l f78 4 5', 'rjturn 1 0']
    case(ops)
    case(go('CaveLight3') + here() + ['ryroom 1 18', 'rjfar ff', 'rjturn 1 0'])
    # where it stops
    ready = go('CaveLight3') + here()
    for gone, op, at in (('rjgone 10', 'rjgo 8 1', None), ('rjgone 0', 'rjturn 1 0', '16b44c'), ('rjgone e', 'rjturn 1 0', '16b480'), ('rygone 1', 'rjturn 1 0', '16b510'),
                         ('rjp l 90 4 0', 'rjturn 1 0', '16b4bc'), ('rjnomap 0', 'rjplaces', '272e50'), ('rjgone c', 'rjturn 1 0', '26fb30')):
        if at:
            case(ready + [gone, op], 'fault@' + at)
    case(ready + ['rjturn 1 63'], 'fault@16b4bc')
    case(ready + [maps(follow, 0, 1, 4, stage=0), 'rjplaces'], 'fault@272e7c')
    case(ready + [maps(follow, 0, 1, 4, there=0), 'rjstart 8'])
    case(ready + [poke('a', 0x1C, 4, 2), env(0, 0, 1, 0, 0), env(1, 3, 1, 0, 0, 8), maps(follow, 0, 1, 4, there=0), 'rjstart 8', 'rjstart 7'])
    # a stage of no rooms, and no entry yet: the stage's own is made all the same
    case(base + here() + [poke('l', 0x90, 4, 0), rooms_of(), 'rjplaces'])
    # the light taken has colors of its own
    ops = base + [poke('a', 0x1C, 4, 2), env(0, 3, 0, -1, 0, 8), env(1, 3, 0, -1, 0, 7)] + ['rytext c 0 cs'] + ['ryp v0 %x 4 %x' % (0x3A0 + 4 * k, 0x01020304 * (k % 7 + 1)) for k in range(38)]
    case(ops + here() + ['rjgo 8 1', 'rjgo 7 0', 'rjgo 8 3'])
    return out


@test('next_room_light', sources=startup_run.SOURCES + ME)
def next_room_light(c):
    """0x002724E0 with 0x00272E30, 0x00272FA4 and 0x0016B444: the light of the room Link comes into, through rooms of the player's own
    places with the story's flags and without, on made-up environments, in each kind of place, and at each stop."""
    startup_run.run(c, 'next_room_light', light_cases(), functions=LIGHT_FUNCTIONS, dead=LIGHT_DEAD, start=LIGHT_START)


# --- the event asked for, and the room made ready ---

ASK_FUNCTIONS = [(0x002FD5E4, 0x1A0), (0x002FDB40, 0x84), (0x002769DC, 0x3A4), (0x004A8610, 0x108), (0x0016E8A8, 0x50)]
ASK_DEAD = [(0x002FD6A8, 'failed'), (0x002FD6AC, 'held'), (0x002FD6B0, 'failed')]   # a place below the count it was just compared with
ASK_DEAD += [(0x002FD708, 'held')]   # the map, which it has read through since it began
READY_DEAD = [(a, 'held') for a in (0x00276AB0, 0x00276B6C, 0x00276C1C, 0x00276CE4)]   # a word whose bit 0 was just seen set is not 0
READY_DEAD += [(a, 'failed') for a in (0x00276BB0, 0x00276BB8, 0x004A869C, 0x004A86A4, 0x004A86DC, 0x004A86E4)]   # a place below the count it was
READY_DEAD += [(a, 'held') for a in (0x00276BBC, 0x004A86A0, 0x004A86E0)]                                         # just compared with
# each room tells of what is asked of it as its things come (what they do then is not these functions')
TELL = ['oventer %x %x %s' % (i, s, 'pv'[i & 1]) for i in range(6) for s in (1, 2)] + ['ovexit %x %x p' % (i, s) for i in range(6) for s in range(5)]
READY = START + ['lvmgr 1', 'nrready', 'nrevents 1', 'wievents idle'] + TELL
KINDS = 'ovseen 0 0 0 0'
MIXED = states((0, 0xFF, 1), (4, 3, 2), (3, 2, 3), (2, 1, 4), (1, 0, 5), (0xFF, 0xFF, 6))


def walked(a, b, flat=0, pictures=0, n=3):
    """Link in the room a asks for the way into b, goes it, and it ends."""
    ask = 'nrflat %x' % b if flat else 'nrask %x %x' % (b, pictures)
    out = ['cnow %x 1' % a, 'wiput room %x' % a, ask, 'nrwithdraw', 'wievents run', 'wistart', 'pvstep']
    for lines in walk(n, (1.5, 0.25, -2.0), (0.5, 0.0, 0.25)):
        out += lines + ['wistep', 'pvstep']
    return out + ['wiput ending 1 letgo 1', 'wistep', 'wiend', 'pvstep', 'wievents idle']


def ask_cases():
    out = []
    case = lambda ops, stop=None: out.append((NORMAL, READY + list(ops), stop))
    # from each room into each, itself too, on foot and flat, whatever the rooms were doing; and on from there
    for flat, now in itertools.product((0, 1), (ALL_ACTIVE, MIXED, states(*[(0, 0xFF, i) for i in range(6)]))):
        for a in range(6):
            ops = []
            for b in range(6):
                ops += now + ['nrwas %x 40000000 0' % b] + walked(a, b, flat, n=1) + walked(b, (a + 2 * b + 1) % 6, 1 - flat, n=1)
            case([KINDS, 'ovkind 9 0'] + ops)
    # by the rows of the camera's own values, a room that names his by another of the same "UNQ", Link anywhere
    twins = [room(0, 10, (11, 0)), room(1, 11), room(2, 11, (10, 0)), room(3, 12, (10, 0), (11, 0)), room(4, 0xFFFF, (12, 0)), room(5, 13, (13, 0))]
    twins = [o.replace('jheap 60000', 'jheap 80000') for o in held(twins)] + START[START.index('cnow 0 1'):]
    ops = twins + ['lvmgr 1', 'nrready', 'nrevents 1', 'wievents idle'] + TELL + ALL_ACTIVE
    for a, b in itertools.product(range(6), repeat=2):
        ops = ops + [row('now', steady=(a + b) & 1, pitch=10.0 * a, distance=3.0 + b), 'cnow %x 1' % a, 'wiput room %x' % (a ^ 1), 'nrask %x 0' % b, 'nrwithdraw', 'wievents idle']
    out.append((NORMAL, ops, None))
    # it is refused: no events' object, none may be asked, it runs or waits already; another runs, and one waits
    for op in ('nrask 1 0', 'nrflat 1'):
        for how in (['wievents none'], ['nrevents 0'], ['wievents run'], ['wievents wait']):
            case(ALL_ACTIVE + how + ['wiput m12 1', op, 'wievents idle', op])
        for m12, q in itertools.product((0, 1), (0, 1)):
            case(ALL_ACTIVE + ['wiother %x 1' % q, 'wievents other', 'wiput m12 %x' % m12, op, op])
    # flat with no map: no room is made ready
    case(['wilack map', 'nrflat 2'])
    # where it stops
    case(['wilack camera', 'nrask 1 0'], 'fault@588fd4')
    case(['wilack map', 'nrask 1 0'], 'fault@2fd2fc')
    case(['wilack stage', 'nrask 1 0'], 'fault@5230c0')
    case(['wilack stage', 'nrflat 1'], 'fault@2769fc')
    case(['nrask 1 1'], 'fault@51e528')   # no interface to ask about its screen capture
    # an entrance into no room of the stage, and Link in none
    case(['nrask 7fff 0'], 'fault@5230c0')
    case(['nrflat 7fff'], 'fault@4a8650')
    case(['cnow ffff 1', 'nrask 1 0'], 'fault@2fd67c')
    case(['cnow 60 1', 'nrask 1 0'], 'ours@581f98')
    return out


def enter_cases():
    out = []
    case = lambda ops, stop=None: out.append((NORMAL, READY + list(ops), stop))
    # each room, with its things there at once or faded in, from each state, with each kind of handler or none
    for fade, way in itertools.product((0, 1, 2, 0x80000000), 'pv0n'):
        ops = [KINDS, 'ovkind 15 0'] + ['oventer %x %x %s' % (i, s, way) for i in range(6) for s in (1, 2)] + ['ovexit %x %x %s' % (i, s, way) for i in range(6) for s in range(5)]
        for s in (0, 1, 2, 3, 4, 0xFF, 0x80, 0x7F):
            at = states(*[(s if s < 5 else 0xFF if s == 0xFF else 0, 0xFF, 2)] * 6)
            for r in (range(6) if s in (0, 3) else (0, 1)):
                ops += at + ['nrwas %x 40000000 0' % r, 'nrenter %x %x' % (r, fade)]
        case(ops)
    # the rooms' numbers on the map, in each kind of place
    ops = [KINDS] + ALL_ACTIVE
    for k in list(range(7, 0x18)) + [0, 0x7F, 0x80, 0xFF]:
        ops += ['ovkind %x 0' % k, 'nrarg 3 %x' % (k & 0x1F), 'nrenter 3 1']
    for bit in (0, 0x1F, 0x20, 0x3F, 0x40, 0x7F):
        ops += ['ovkind 9 0', 'nrarg 2 %x' % bit, 'nrenter 2 1', 'nrenter 2 1']
    case(ops)
    # the collision's list: with nothing, some of them, all, and rooms in another order
    for near in ('none', '1', '0', '2 1 0', '5 4 3 2 1 0'):
        case(ALL_ACTIVE + ['pqtargets ' + near] + ['nrenter %x 1' % r for r in (0, 3, 1, 2, 0, 5, 4)])
    # a room past the stage's count is made ready like any other, and its camera's area is left; none has one
    for count in (0, 1, 3, 0x80000000):
        case(ALL_ACTIVE + ['ovrooms %x' % count, 'nrwas 3 40000000 0', 'nrwas 0 40000000 0', 'nrenter 3 1', 'nrenter 0 1'])
    # which room he is in is asked again once the light and the rooms' handlers are done
    for r in ('ffff', '8000', '2', '6', '3f'):
        case(ALL_ACTIVE + ['nrready ' + r, 'nrwas 2 40000000 0', 'nrwas 0 40000000 0', 'nrenter 0 1'])
    # a change that is logged stops at the writer of its name: the room's own, and one's beside it
    for i, names in itertools.product((1, 0), ('5', '1')):
        case(states(*[(0, 0xFF, 1)] * 6) + ['ovlog %x %s' % (i, names), 'nrenter 1 1'], 'notported@10beb4')
    # where it stops
    case(ALL_ACTIVE + ['wilack world', 'nrenter 1 1'], 'fault@16e8b0')
    case(ALL_ACTIVE + ['ovkind 9 0', 'ovseen none', 'nrenter 1 1'], 'fault@16e8e0')
    case(ALL_ACTIVE + [KINDS, 'ovkind 9 0', 'nrarg 1 80', 'nrenter 1 1'], 'ours@16e8e0')
    case(ALL_ACTIVE + ['lvmgr 0', 'nrenter 1 1'], 'fault@4a8640')
    case(['nrenter 7fff 1'], 'fault@4a8650')
    # what the camera's area remembers, a ring's and a path's: forgotten in the room gone into alone
    rails = [fence(i, 1.0, *SQUARE) if i < 3 else rail(i, wide(1.0, 0.0, 0.0, 0.0), wide(3.0, 10.0, 0.0, 0.0)) for i in range(6)]
    fenced = [room(i, 10 + i, (10 + (i + 1) % 6, 0), RIL=uses(i)) for i in range(6)]
    fenced = [o.replace('jheap 60000', 'jheap 80000') for o in held(fenced, rails)] + START[START.index('cnow 0 1'):]
    ops = fenced + ['lvmgr 1', 'nrready', 'nrevents 1', 'wievents idle'] + TELL + ALL_ACTIVE
    for r in (0, 3, 2, 5, 1, 4):
        ops = ops + [o for i in range(6) for o in ('cnow %x 1' % i, 'chold ' + w(0.0, 0.0, 0.0, 9.0 + i, 0.0, 12.0, 5.0, 0.0, 4.0))] + ['nrenter %x 1' % r]
    out.append((NORMAL, ops, None))
    # and he is in another by the time it is asked: that one's is
    for q in ('2', '0', 'ffff', '5'):
        ops = fenced + ['lvmgr 1', 'nrready ' + q, 'nrevents 1', 'wievents idle'] + TELL + ALL_ACTIVE
        for r in (1, 2, 4):
            ops = ops + [o for i in range(6) for o in ('cnow %x 1' % i, 'chold ' + w(0.0, 0.0, 0.0, 9.0 + i, 0.0, 12.0, 5.0, 0.0, 4.0))] + ['nrenter %x 1' % r]
        out.append((NORMAL, ops, None))
    return out


@test('next_room_ready', sources=startup_run.SOURCES + ME)
def next_room_ready(c):
    """0x002769DC with 0x004A8610 and 0x0016E8A8: a room and those beside it made ready from each state, the rooms the collision knows,
    the rooms seen in each kind of place, and at each stop."""
    startup_run.run(c, 'next_room_ready', enter_cases(), functions=ASK_FUNCTIONS[2:], dead=READY_DEAD, start=READY)


# --- on the player's own maps ---

HOUSES = ('IndoorDark5', 'IndoorLight7', 'IndoorLight12', 'IndoorLight16')   # those with several rooms: none touch, so each into each


def map_cases():
    draw = random.Random(445)
    out = []
    for name in STAGES + HOUSES:
        path = 'World/Byaml/%s_stage.byaml' % name
        boxes = boxes_of(path)
        middle = lambda i: [(low + high) / 2 for low, high in zip(*boxes[i])]
        if name in HOUSES:
            edges = [(a, b, 0, middle(b), 0.5) for a, b in itertools.permutations(sorted(boxes), 2)]
        else:
            edges = [e for a, b, axis, at in sorted(edges_of(boxes)) for e in ((a, b, axis, at, 0.5), (b, a, axis, at, -0.5))]
        kind_ = 0x11 if name.startswith('Dungeon') else 1
        ops = ['tfile ' + path, 'jheap 80000', 'tstage 2', 'tsystem ' + w(0.0, 0.0, 0.0), 'tnew', 'trails ' + w(0.0, 0.0, 0.0), 'cmgr',
               'cplace %x 1 %s' % (kind_, name), 'careas'] + SCREEN + ROWS + [link(**HERE), 'cnow 0 1', 'pvmake', 'pvplace'] + SOUND + STAND + INPUT + EVENT
        ops += ['cseen 8 0 0', 'ovkind %x 0' % (9 if name.startswith('Dungeon') else 1), KINDS, 'lvmgr 1', 'nrready', 'nrevents 1', 'wievents idle']
        for i in boxes:
            ops += ['oventer %x %x p' % (i, s) for s in (1, 2)] + ['ovexit %x %x p' % (i, s) for s in range(5)] + ['ovstate %x 0 ff 0 3f800000' % i]
        for n, (a, b, axis, at, way) in enumerate(edges):
            start, step = list(at), [0.0, 0.0, 0.0]
            start[axis] -= 2 * way
            step[axis] = way
            for flat in ((0, 1) if len(edges) < 6 else ((n + n // 2) & 1,)):
                ops += [row('now', steady=draw.randrange(2)), link(**dict(HERE, px=start[0], py=start[1], pz=start[2]))]
                ops += ['cnow %x 1' % a, 'wiput room %x' % a, 'nrflat %x' % b if flat else 'nrask %x 0' % b, 'nrwithdraw', 'wievents run', 'wistart', 'pvstep']
                for lines in walk(5, start, step):
                    ops += lines + ['wistep', 'pvstep']
                ops += ['wiput ending 1 letgo 1', 'wistep', 'wiend', 'pvstep', 'wievents idle']
        if not edges:   # rooms that lie apart: made ready as at a warp
            ops += ['nrenter %x %x' % (b, b & 1) for b in sorted(boxes)]
        out.append((NORMAL, ops, None))
    return out


@test('next_room_maps', sources=startup_run.SOURCES + ME)
def next_room_maps(c):
    """Link over each edge of two rooms of the player's own caves and dungeons, both ways, on foot and flat, and from each room of a
    house into each other: the camera's place, the rooms made ready and those the map shows as seen."""
    startup_run.run(c, 'next_room_maps', map_cases(), functions=[])


# --- the pictures of the rooms left behind ---

PICTURE_FUNCTIONS = [(0x00276D80, 0xE0), (0x001303C8, 0xCC), (0x004CE008, 0xB0), (0x0012F8E8, 0x2C), (0x005478B0, 0x54)]
PICTURE_DEAD = [(a, 'failed') for a in (0x00276E0C, 0x00276E14, 0x004CE050, 0x004CE058, 0x004CE090, 0x004CE098)]   # a place below the count it was
PICTURE_DEAD += [(a, 'held') for a in (0x00276E10, 0x004CE05C, 0x004CE09C)]                                        # just compared with
PICTURE_START = test_eye_views.START
# four rooms, 0 named by 1 and 2; their things: one with a serial in each way, one in no room, one out of the pictures, Link's own
STAGE = ['rqmap 1 0 0 0 1 0 5', 'nrroom 0 2 0 a 1 2', 'nrroom 1 2 1 b 0', 'nrroom 2 1 2 c 0', 'nrroom 3 3 3 d', 'nrroom 4 4 4 e 3']
THINGS = (['eyactors'] + ['eyactor %x 200 0' % i for i in range(7)] + ['nrlink 1800001'] +
          ['nractor 0 3 ffff 0 1', 'nractor 1 4 ffff 0 0', 'nractor 2 ffff ffff 0 0', 'nractor 3 3 5 0 1', 'nractor 4 3 5 0 2', 'nractor 5 4 ffff 1 1', 'nractor 6 4 ffff 0 1'] +
          ['eyinst %x 2 %x %x' % (i, i << 22 | 1, f) for i, f in enumerate((0, 4, 0xFFFFFFFF, 0x80000004, 0x10, 5, 0))] + ['eyinst 7 2 1 4'] +
          ['nrmesh %x %x %x' % e for e in ((0, 2, 0), (1, 1, 3), (2, 0, 0), (3, 3, 2), (4, 1, 1), (5, 1, 1), (6, 2, 2), (7, 0, 1))])


def picture_cases():
    out = []
    case = lambda ops, stop=None: out.append((NORMAL, PICTURE_START + list(ops), stop))
    both = STAGE + THINGS
    # each room gone into, the others in each state; what the array held is gone, and only the last room's are left
    case(both + ['nrfull 5 200'] + ['nrothers %x' % r for r in range(5)])
    for s in (0, 1, 2, 3, 4, 0xFF, 0x80):
        ops = both + ['nrroom %x %x %x a' % (i, s if i & 1 else 2, i) for i in range(5)]
        case(ops + ['nrothers 0', 'nrothers 4', 'nrothers 2'])
    # a room by another number than its place, one named by its number
    case(STAGE[:1] + ['nrroom 0 2 3 a 1', 'nrroom 1 2 4 b', 'nrroom 2 2 3 c', 'nrroom 3 2 4 d', 'nrroom 4 2 0 e 0 1 2 3'] + THINGS + ['nrothers %x' % r for r in range(5)])
    # one room after another; numbers no room has; the array nearly full, full, and with room for none
    case(both + ['nrone %x' % r for r in (0, 1, 2, 3, 4, 5, 0xFFFFFFFF, 0x10003)])
    for most in (0, 1, 2, 5, 6, 0x80000000):
        case(both + ['nrfull 3 %x' % most, 'nrone 3', 'nrone 4'])
    # an instance by itself, taken out of the pictures or put in, at the array's end
    for n, most in ((0, 0x200), (4, 6), (6, 6), (7, 6), (0xFFFFFFFF, 0)):
        ops = both + ['nrfull 0 200', 'nrone 3', 'nrfull %x %x' % (n if n < 0x200 else 0, most)]
        case(ops + ['nrput %x %x' % (i, on) for i in (3, 1, 2, 7) for on in (0, 1, 2, 0xFFFFFFFF)])
    # whose room an actor is
    ops = list(THINGS)
    for room_, serial, flags, how in itertools.product((3, 0, 0xFFFF, 0x8000), (0xFFFF, 0, 5, 0x8000), (0, 1, 2, 0xFFFFFFFE), ('0', '1', '2', 'ff')):
        ops += ['nractor 0 %x %x %x %s' % (room_, serial, flags, how)] + ['nrin 0 %x' % r for r in (3, 0, 0xFFFFFFFF, 0x10003)]
    ops += ['nractor 0 3 ffff 0 none', 'nrin 0 3', 'nractor 0 3 5 1 none', 'nrin 0 3']
    case(ops)
    # no actors, no Link: nothing is done; an instance of nobody's, one gone
    case(both + ['nrnone actors', 'nrone 3', 'nrothers 0'])
    case(both + ['nrnone link', 'nrone 3', 'nrothers 0'])
    case(both + ['eyinst 0 0 0 0', 'nrone 3'])
    case(both + ['eyinst 1 1 0 0', 'nrone 3'])
    case(STAGE + ['eyactors', 'nrlink 1', 'eyinst 0 2 1 0', 'eyinst 1 2 400001 0', 'nrone 0', 'eyput list', 'nrone 3', 'nrothers 0'])
    # the screen capture shown or about to be: nothing is taken; no rooms
    for now, next_ in ((1, 0), (0, 1), (1, 1), (0xFF, 0), (2, 2), (3, 3), (4, 4), (0, 0)):
        case(both + ['nrui %x %x' % (now, next_), 'nrothers 0'])
    for count in (0, 0xFFFFFFFF, 1):
        case(['rqmap 1 0 0 0 1 0 %x' % count] + STAGE[1:] + THINGS + ['nrothers 0', 'nrothers 1'])
    # where it stops
    case(both + ['nrui none', 'nrothers 0'], 'fault@51e528')
    case(['rqmap 1 0 0 0 0 0 5', 'nrothers 0'], 'fault@276dc4')
    case(both + ['nrnone rs', 'nrone 3'], 'fault@130408')
    case(both + ['nrnone rs', 'nrothers 0'], 'fault@130408')
    case(both + ['nrnone rs', 'nrput 3 0'])
    case(both + ['nrnone rs', 'nrput 3 1'], 'fault@12f8f0')
    case(THINGS + ['nractor 0 3 5 0 none', 'nrin 0 3'], 'fault@5478e8')
    case(both + ['nrothers 7fff'], 'fault@276df8')
    return out


# Link walks into a room with pictures of those left behind (next_room_ask): the whole of it, with the views, and at the end they go
WALK_START = PICTURE_START + ['nrviews'] + [o for o in START if o not in ['wieyes'] + SCREEN] + ['lvmgr 1', 'nrready', 'nrevents 1', 'wievents idle'] + TELL


def walk_cases():
    out = []
    case = lambda ops, stop=None: out.append((NORMAL, WALK_START + list(ops), stop))
    scene = [o for o in THINGS if not o.startswith('nrlink')]
    for pictures, now, next_ in ((0, 0, 0), (1, 0, 0), (0x80000000, 0, 0), (1, 1, 0), (1, 0, 1)):
        ops = ALL_ACTIVE + scene + ['nrui %x %x' % (now, next_)]
        for a, b in ((0, 1), (3, 4), (4, 0)):
            ops += ['cnow %x 1' % a, 'wiput room %x eyes 77' % a, 'nrask %x %x' % (b, pictures), 'eylook', 'nrwithdraw', 'wievents run', 'wistart', 'wistep', 'wiend', 'eylook', 'wievents idle']
        case(ops)
    case(ALL_ACTIVE + ['eyput actors', 'nrask 1 1', 'eylook'])   # none can be made ready: the views stay
    case(ALL_ACTIVE + ['nrnone rs', 'nrask 1 1'], 'fault@130408')
    case(ALL_ACTIVE + ['nrnone rs', 'nrnone link', 'nrask 1 1'], 'fault@52e94c')
    return out


@test('next_room_ask', sources=startup_run.SOURCES + ME)
def next_room_ask(c):
    """0x002FD5E4 and 0x002FDB40: Link walks from each room of a stage into each, on foot and flat on a wall, and to the end of the
    event; with the pictures of the rooms left behind made or not; it is refused in each way; and at each stop."""
    startup_run.run(c, 'next_room_ask', ask_cases() + walk_cases(), functions=ASK_FUNCTIONS[:2], dead=ASK_DEAD, start=READY)


@test('next_room_pictures', sources=startup_run.SOURCES + ME)
def next_room_pictures(c):
    """0x00276D80 with 0x001303C8, 0x004CE008, 0x0012F8E8 and 0x005478B0: what is in the rooms left behind given to the pictures: each
    room gone into, each state, actors of each kind, an array with too little room, and at each stop."""
    startup_run.run(c, 'next_room_pictures', picture_cases(), functions=PICTURE_FUNCTIONS, dead=PICTURE_DEAD, start=PICTURE_START)
