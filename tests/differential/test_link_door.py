"""Link put at his door (src/game/player/player_door.cpp; docs/link.md, "Put at his door"), against the original in Unicorn, on a Link
made whole from the player's files: every byte of him, of his parts and of what is drawn of him after it, from each state he can have
been in and in each place that asks for another, with every number of his that is only kept a drawn one before; then the state he arrives in by itself,
his hearts, the light of being invincible, and what is not there."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_shown import LAST_STATE, ME as SHOWN, NORMAL, READY as MADE, f, give  # noqa: E402

ME = ['tests/differential/test_link_door.py'] + SHOWN
READY = MADE[:-2] + ['lz on'] + MADE[-2:] + ['lz ready']
NAN, INF = float('nan'), float('inf')
DOOR = 'lz door ' + f(3.5, 1.25, -7.75) + ' 23456789'
FIELD, FILE_SELECT = 'lz world 0 1 0', 'lz world 26 0 0'
# The states that lead to one of their own at the door, and some that don't
LEADING = (0x5C, 0x5D, 0x5E, 0x63, 0x64, 0x83, 0x85, 0x87, 0x89, 0x8B, 0x22, 0x58, 0x61, 0x28, 0)
# The first states of the kinds whose own way of saying what the camera looks at is not ported, and where it is
# The place's kind read again (it was 2 or 3, and not 3); a request on a cleared action is never refused;
# a type's record is made on the first ask (0x00100174 answers not 0 then); with no action 0x002D55D8 has faulted before
PLACES_DEAD = [(0x0028F438, 'held'), (0x0028F69C, 'held'), (0x0028F57C, 'held'), (0x0028F59C, 'held')]
# A step is 0.05 or more, and with it a number less a step is never above that number; the words of 0x0055E658's table
PARTS_DEAD = [(0x00290054, 'failed'), (0x00290098, 'failed'), (0x0029009C, 'run')] + [(a, 'run') for a in range(0x0055E660, 0x0055E67C, 4)]
LOOKS = {0xB: 0x556FA4, 0x3A: 0x5573B8, 0x44: 0x546730, 0x6B: 0x546F18, 0x9C: 0x55B848}


def put(**what):
    return 'lz set ' + ' '.join('%s %x' % (k, v if isinstance(v, int) else int(f(v), 16)) for k, v in what.items())


SOUND = ['lz library', 'popen 3 1 6000001 7 1 1 0 0', 'sinfo 1 0 0', 'sid SE_PL_INVINCIBILITY 1234', 'ssnd 0 0 0']
QUIET = 'lz gone listener'   # no sound


def was(state, seed=None, wall=1.0):
    """In `state`, with all that is only kept a drawn number; not in a wall."""
    return ['lz junk %x' % (0x1234567 * (state + 2) if seed is None else seed), give(wall=wall), 'lz was %x' % (state & 0xFFFF)]


def collect(what):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    what(case)
    return out


def from_states(case):
    # As he is made, twice; then from every state there is, and before the first
    case([DOOR, 'lh look', DOOR, 'lh look'])
    states = [s for s in range(-1, LAST_STATE + 1) if s != 0x62]
    for i in range(0, len(states), 9):
        case([FIELD, 'lz covers'] + [x for s in states[i:i + 9] for x in was(s) + [DOOR, 'lh look']])
    # In a wall before it, and with his own numbers of the state he was in
    case([FIELD] + [x for s in (0x61, 0x3F, 0x5C, 0) for w in (0.0, 0.5) for x in was(s, wall=w) + [DOOR, 'lh look']])
    # Where he fell: his last good place instead of the door
    case([FIELD] + [x for y in (1.5, -0.0, NAN) for x in was(0x28) + [put(goodx=4.0, goody=y, goodz=-2.5, left=0, down=1), DOOR, 'lh look']])


def places(case):
    # The states that lead to one of their own: he swam out, something has him and nothing is under him, a hole out of a dungeon
    case([FIELD] + [x for v in (1, 0, 0x80) for x in was(0x5C) + [put(m89=v), DOOR, 'lh look']])
    case([FIELD] + [x for v in (0, 1) for s in (0x22, 0x23, 0) for x in was(s) + ['lz line %x' % v, DOOR]])
    case([FIELD] + [x for s in LEADING for a, b in ((5, 9), (5, 8), (4, 9)) for x in was(s) + [put(m164=a, m168=b), 'lz arrive']])
    # Out of a fissure: the way in needs one to be there, but for the places that ask for another state
    for ops in ([], [put(m164=5, m168=9)]):
        case([FIELD] + was(0x62) + ops + [DOOR], 'fault@3a6a10')
    case([x for where in ('lz world 2 a 0', 'lz world 2f 3 0', 'lz world 4 11 7') for w in (0.0, 1.0) for x in [where] + was(0x62, wall=w) + [DOOR, 'lh look']])
    # Swum out by the number of his state, with an action of another kind
    case([FIELD] + was(0) + [give(state=0x5C), DOOR], 'fault@28f5bc')
    # The places that ask for a state, or for another way of being there
    for kind, numbers, more in ((2, (0, 6, 0xA, 0xB), (0, 1)), (3, (0, 4, 6), (0,)), (4, (0x11, 0x10), (7, 0)), (0x2F, (3, 2), (0,)), (1, (8, 0x11, 0x1A, 0x25, 9), (0,)),
                                (0, (2, 0xF, 0x11, 0x24, 0x2A, 0x25, 8), (0,)), (7, (0,), (0,)), (0x25, (3, 0), (0,)), (0xFF, (0,), (0,))):
        case([x for n in numbers for h in more for s in (0, 0x61, 0x58) for x in ['lz world %x %x %x' % (kind, n, h)] + was(s) + [DOOR, 'lh look']])
    case([x for v in (1, 0) for n in (0xB, 0xA) for x in ['lz flag fb %x' % v, 'lz world 2 %x 1' % n] + was(0) + ['lz arrive']])
    case(['lz world 2f 3 0'] + [x for i in (6, 7, 8, 9, 0xA, 0xB, 0x17, 0xFF, 0x80) for x in was(0) + [give(b2=i), 'lz arrive']])
    case([x for k, n in ((0x2F, 3), (0x2F, 2), (1, 0x25), (1, 0x24), (0, 3), (0, 0x25)) for x in ('lz world %x %x 0' % (k, n), 'lz rs')])
    # The time he can use his things is longer with one of his; and one of his things is not there
    case([FIELD] + [x for v in (1, 0) for x in (give(i26=v), put(m38=1 - v), DOOR)] + ['lz gone slot 3', DOOR])
    # Behind the file select and in the title's demos the game is not played: DemoNoMainGame, and a first frame of it
    for where in (FILE_SELECT, 'lz world 8 0 0', FIELD):
        case([where] + [x for e in (0, 1, 3) for s in (-1, 0, 0x5C, 0x58) for x in ['lh engine %x' % e] + was(s) + [put(bc=1, bf=e), DOOR, 'lh look']])
    case([FILE_SELECT, DOOR, 'lh look', FIELD, DOOR, 'lh look'])
    # His hearts as he comes in: run out of or not, and full where they are counted for StreetPass
    for where in (FIELD, 'lz world 7 0 0', 'lz world 25 0 0', 'lz world 0 2a 0'):
        case([where] + [x for left, most, down in ((0, 12, 1), (0, 12, 0), (0, 24, 1), (0, 31, 1), (0, 32, 1), (0, 40, 1), (0, 80, 1), (0, 8, 1), (0, 0, 1), (1, 80, 1), (5, 12, 0), (0, 0xFF, 1), (12, 12, 0))
                        for s in (0, 0x28) for x in was(s) + [put(left=left, most=most, down=down, safe=0), DOOR]])
    # His items' models read again, and the shadows' way while they are
    case([FIELD] + [x for v in (1, 0) for x in was(0) + ['lz root %x' % v, put(again=1), DOOR, 'lh look']] + [DOOR])
    case([FIELD] + was(0) + [put(again=1), 'lz making'])
    # An item on a button that he has no more
    case([FIELD, give(i0=0, i17=1)] + [x for i in range(0x2D) for x in (give(b0=i, b1=0xFF, b2=0x2D), DOOR if i < 3 else 'lz button %x %x' % (i % 3, i))] + ['lz level %x' % i for i in (0xFF, 0x80, 0, 0x2C, 0x2D)])
    case(['lz level 2e'], 'ours@537b28')
    case([x for v in (1, 0) for m in (0, 1) for x in (put(m38=m), 'lz long %x' % v)])


def parts(case):
    # Hearts given and taken by themselves: at none, at the most, where it is counted, and while nothing can hurt him
    amounts = (0, 1, 4, 80, 0x7FFF, -1, -4, -5, -12, -80, -0x7FFF, -0x80000000)
    case([FIELD] + [x for v in amounts for left, most in ((0, 12), (1, 12), (5, 12), (12, 12), (200, 255)) for safe in (0, 1)
                    for x in (put(left=left, most=most, safe=safe), 'lz hearts %x' % (v & 0xFFFFFFFF))])
    for where in ('lz world 7 0 0', 'lz world 25 1 0'):
        case([where] + [x for street in range(4) if street != 2 for v in amounts for left in (0, 5, 12) for x in ('lz street %x' % street, put(left=left, most=12, safe=0), 'lz hearts %x' % (v & 0xFFFFFFFF))])
    case([put(left=5, most=12, safe=0)] + ['lz add %x' % (v & 0xFFFFFFFF) for v in (3, -2, 0, 100, -100, 5, 0x7FFFFF00)])
    case(['lz street 3'] + ['lz mark %x' % n for n in (0, 0x1F, 0x20, 0x2D, 0x31, 0x32, 0xFFFFFFFF, 5)] + ['lz lost %x' % n for n in (0, 1, 0xFFFF, 0)] + ['lz street 1', 'lz lost 5'])

    # A frame of the light of being invincible: its spring, its counts, what it nears; the sound of it, and its end with the time
    case([QUIET, FIELD] + was(0) + [put(near=1.0, speed=0.0, a4=0, a8=0xFFFFFFFE, ac=0.0, b0=0, b4=0.5, b8=0.5)] + ['lz shine'] * 6)
    for v in (dict(near=0.0, speed=2.5, b4=0.0), dict(near=5.0, speed=-1.0, b4=1.0), dict(near=NAN, b4=0.45), dict(speed=NAN, b4=0.55), dict(ac=NAN, b4=NAN), dict(ac=-3.0, b4=INF), dict(ac=INF, b4=-INF),
              dict(near=INF, b4=1e38), dict(b4=-1e38), dict(b4=-3e38), dict(b4=0.5000001)):
        case([QUIET, FIELD] + was(0) + [put(near=1.0, speed=0.0, ac=0.0, b0=0), put(**v), 'lz shine', put(kind=0xC, flags=2), 'lz shine', 'lz shine', put(kind=0xB), 'lz shine', put(kind=0xC, flags=0xFFFFFFFD), 'lz shine'])
    for before, shine in (([QUIET], 'lz shine'), (SOUND, 'lz glint'), (SOUND[:-1] + ['ssnd 1 0 0'], 'lz glint')):
        case(before + [FIELD] + was(0) + [x for b in (1, 0) for safe in (0, 1) for gauge in (1.0, 0.0, -0.0, NAN) for x in (put(b0=b, safe=safe, gauge=gauge), shine)])
    case([QUIET, FIELD] + was(0) + [put(b0=1)] + [x for m in (0x9D, 0x9E, 0x9F, 0xA0, 0xA1, 0xA2, 0xA3, 0xAA, 0xAB, 0xAC, 0xAD, 0xFFFF) for x in (give(motion=m), 'lz shine')])
    case([QUIET] + was(0) + [put(b0=0)] + [x for v in (0, 1) for k, n in ((2, 0), (2, 1), (3, 0)) for x in ('lz flag 9 %x' % v, 'lz world %x %x 0' % (k, n), 'lz shine')])
    # Where he is held while something has him
    case([x for s in (0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27) for d6 in (0, 1) for d7 in (0, 1) for x in was(s) + [put(d6=d6, d7=d7), 'lz pose']] + [x for s in (0, 0x58) for x in was(s) + ['lz pose']])
    # What the camera looks at, by the kind of state; and what it had before
    case([x for s in list(range(8)) + list(range(0x58, 0x67)) + list(range(0x73, 0x7E)) + list(range(0x7E, 0x9C)) + [0x67, 0xAD, 0xB1] for x in was(s) + ['lz looks'] + (['lz camera'] if s % 4 == 0 else [])] +
         [x for e in (0, 1) for s in (0x58, 0x59) for x in was(s) + [put(e4=e), 'lz looks', 'lz camera', 'lz camera']])
    # The sword by its state and how long it is in it, his shield by the kind of room, and what else he uses
    case([x for s in range(0x2A, 0x31) for n in (0, 0x2C, 0x2D, 0x2E, 0x80000000) for x in was(s) + [put(age=n), 'lz looks']] +
         [x for s in (0x2C, 0x2D, 0x2E, 0x2F) for before in (0x2C, 0x2D, 0x2E, 0x2F) for x in was(s) + [put(age=0x2D, before=before), 'lz looks']] +
         [x for k in (0, 5, 7, 8, 0x24, 0x25, 0x26, 0x87) for s in (0x31, 0x32) for x in ['lz world %x 1 0' % k] + was(s) + ['lz looks']] +
         [x for s in list(range(0x33, 0x3A)) + list(range(0x3F, 0x44)) + list(range(0x4A, 0x58)) for x in was(s) + ['lz looks']])
    for s, at in LOOKS.items():
        case(was(s) + ['lz looks'], 'notported@%x' % at)
    # What is under him
    case(['lz line %x' % v for v in ()] + [x for v in (0, 1) for x in ['lz line %x' % v] + ['lz under %s %x' % (f(*p), m) for p, m in (((1.5, 2.25, -3.0, 1.0), 1), ((0, 1e8, 0, 0.5), 0), ((-0.0, -0.05, 5, 0.0), 0), ((1, 2, 3, -4.0), 1), ((1, 2, 3, INF), 0))]])


def missing(case):
    # What is not there
    def without(what, at, *before, then=DOOR):
        case([QUIET] * (then == 'lz shine' and what != 'sound') + [FIELD] + was(0) + list(before) + ['lz gone ' + what, then], 'fault@%x' % at)
    for what, at in (('links', 0x1DB8D8), ('him', 0x1DB8F8), ('place', 0x1DB990), ('machine', 0x1DBA48), ('contacts', 0x1FE4D4), ('gauge', 0x2D3C74), ('buttons', 0x31E2D4), ('stands', 0x340718),
                     ('hits', 0x361C48), ('camera', 0x2D12BC), ('holder', 0x28F3B0), ('action', 0x2D55D8)):
        without(what, at)
    without('root', 0x1E1ED4, put(again=1))
    without('slot 3', 0x1DB948, put(again=1))
    without('machine', 0x1DB9E4, put(left=0, down=1))
    case([FIELD] + was(0x28) + ['lz gone stands', DOOR], 'fault@1dba90')
    case([FIELD] + was(0) + ['lz gone button 1', DOOR])
    without('button 1', 0x537B28, give(b1=0))
    without('model', 0x28C504, then='lz shine')
    case([FIELD] + was(0x58) + ['lz gone model', 'lz arrive'], 'fault@28d7b4')
    without('gauge', 0x28FF5C, put(b0=0), then='lz shine')
    without('gauge', 0x28FEFC, put(b0=1), then='lz shine')
    without('stands', 0x28FEB4, then='lz shine')
    without('place', 0x28FFC0, then='lz shine')
    without('sound', 0x4E9BEC, put(b0=1, gauge=1.0), then='lz shine')
    without('place', 0x28F3CC, then='lz arrive')
    without('place', 0x52EE60, then='lz rs')
    without('place', 0x1DD4D0, put(left=5, safe=0), then='lz hearts ffffffff')
    without('action', 0x53F75C, then='lz looks')
    without('looker', 0x53F758, then='lz camera')
    without('events', 0x584BB0, 'lz world 2 b 0', then='lz arrive')
    without('events', 0x584BB0, 'lz world 2 0 0', then='lz shine')
    case([FIELD] + was(0x22) + [put(d6=1), 'lz gone model', 'lz pose'], 'fault@28bfc8')
    case([FIELD] + was(0x22) + [put(d6=1), 'lz gone instance', 'lz pose'], 'fault@28bfd0')
    case([FIELD, 'lh gone engine', DOOR], 'fault@28f394')
    case(['lz street 2', 'lz mark 5'], 'fault@2e208c')
    case(['lz street 0', 'lz lost 5'], 'fault@4c69dc')


def cases():
    return [x for what in (from_states, places, parts, missing) for x in collect(what)]


@test('link_door', sources=startup_run.SOURCES + ME)
def link_door(c):
    startup_run.run(c, 'link_door', collect(from_states), functions=[(0x001DB8D8, 8), (0x001FE4C0, 32), (0x005401C8, 24)], start=READY)


@test('link_door_places', sources=startup_run.SOURCES + ME)
def link_door_places(c):
    functions = [(0x001DB8D8, 8), (0x001DB8E0, 908), (0x001E1ECC, 16), (0x001FE4C0, 32), (0x0028F370, 1088), (0x002D3C74, 80), (0x002D3B28, 36), (0x002D4434, 44), (0x0031E2D0, 44), (0x0052EE58, 52), (0x00537B18, 32), (0x005401C8, 24)]
    startup_run.run(c, 'link_door_places', collect(places), functions=functions, dead=PLACES_DEAD, start=READY)


@test('link_door_parts', sources=startup_run.SOURCES + ME)
def link_door_parts(c):
    functions = [(0x00149BD4, 52), (0x001DD48C, 164), (0x0028BFC0, 80), (0x0028FE68, 568), (0x002D12B4, 68), (0x002E2074, 44), (0x003647C4, 152), (0x004C69DC, 44), (0x004E9BEC, 20), (0x0052E454, 288),
                 (0x00537C98, 36), (0x0053F758, 16), (0x00546CC0, 60), (0x005467C0, 36), (0x0055E648, 124), (0x0054D130, 64), (0x005538D4, 72), (0x00557208, 36), (0x0053EEEC, 36),
                 (0x005534AC, 36), (0x00547020, 36), (0x0055B768, 4), (0x00559304, 36), (0x005572E0, 36), (0x00553584, 36)]
    startup_run.run(c, 'link_door_parts', collect(parts), functions=functions, dead=PARTS_DEAD, start=READY)


@test('link_door_missing', sources=startup_run.SOURCES + ME)
def link_door_missing(c):
    startup_run.run(c, 'link_door_missing', collect(missing), functions=[(0x001DB8D8, 8)], start=READY)
