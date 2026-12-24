"""A place coming into being (src/game/common/stage_made.cpp and stage_load.cpp; docs/stages.md, "A place comes into being, ported" and "A
stage loaded, ported"), against the original in
Unicorn, on the world the title's scene has made with a kind of place made ready (test_world_kind.py): every place the player's copy has a
file for, one after another, with an entrance and without, its file loaded whole and every actor asked for noted; then made-up files and
states for each branch. After each place the stage object is compared whole, with its rooms and
entrances, then what the map keeps of it; after a few of them the whole world with every block of the scene's heap (tests/objects/stage_made.py)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import byaml_file  # noqa: E402
import startup_run  # noqa: E402
import test_stage_file as stage_file  # noqa: E402
from check import test  # noqa: E402
from test_kind_ready import course  # noqa: E402
from test_place_light import player_file  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_stage_file import stage_paths  # noqa: E402
from test_startup import _w  # noqa: E402
from test_world_kind import KINDS, ME as KIND_FILES, START, words  # noqa: E402

ME = ['tests/differential/test_stage_made.py', 'tests/differential/test_stage_file.py', 'tests/differential/test_place_light.py'] + KIND_FILES
FUNCTIONS = [(0x004ABA98, 1384), (0x001BBF24, 24), (0x004AC884, 796), (0x0052A0A0, 276), (0x004D15E8, 72), (0x005821DC, 72)]
LOAD_FUNCTIONS = [(0x002761A0, 1220), (0x0027B7B4, 668), (0x0027AE1C, 124)]
PARTS = 8
NO_ROOM = (None, 'fault@4abd54', 'fault@4abe4c', 'fault@4abcb8')   # the stops that take a branch of their own
DEAD = (_w('the count is not 0 any more', (0x004AC8C8, 'failed'), (0x004AC8CC, 'held'))
        + _w('a register compared with itself', (0x004ACA98, 'held'))
        + _w('the count is where the loop from 1 up has come to: above 0', (0x004ACAB4, 'held'), (0x004ACAB8, 'held'), (0x004ACB34, 'held'))
        + _w('the frame heap is read through before: with none it stops there (0x004ABF50)', (0x004ABF68, 'held'))
        + _w('0x005841A8 gives a place with an actor in it, or the end', (0x004ABFC4, 'failed'))
        + _w('a name in the tree is ended within its 0x41 characters: two that agree end together before 0x40000', (0x0052A150, 'failed'))
        + _w('the node whose name was just read', (0x0052A158, 'failed'), (0x0052A15C, 'held'))
        + _w('words between the code, not code', *words(0x004ABDB8, 0x004ABE44)))
LOAD_DEAD = (_w('words between the code, not code', *words(0x00276578, 0x002765B8), *words(0x0027B810, 0x0027B878), *words(0x0027BA20, 0x0027BA2C),
                *words(0x0027BA30, 0x0027BA44))
             + _w('the way in was 0 or more, and what the loop writes is its count', (0x002763C4, 'held'))
             + _w('a stage has 64 rooms at most, and the list room for 64', (0x002764F0, 'held'))
             + _w('the loop is below the list\'s count', *((pc, 'failed') for pc in (0x00276540, 0x00276548, 0x00276564, 0x0027656C, 0x002765C0, 0x002765C8, 0x002765D0, 0x002765E0)),
                  *((pc, 'held') for pc in (0x00276544, 0x00276568, 0x002765C4, 0x002765D4))))
SHORT = 0x22000   # room for a stage and not for its spare records
MEMORY = 'sm heap 100000'   # what the places are made in
WHOLE = ['sm heap 200000', 'sm real', 'sm makers', 'tmodel all']   # the loader's own; every model's file there already, none asked for


def fl(*v):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', f))[0] for f in v)


def places():
    """The places of each kind with a file: {kind: [(number, name)]}."""
    there = {p.rsplit('/', 1)[1][:-len('_stage.byaml')] for p in stage_paths()}
    out = {}
    for r in player_file('Mapdata.byaml')['scene']:
        if r[2] in KINDS and r[0] in there:
            out.setdefault(r[2], []).append((r[3], r[0]))
    return out


def emptied(ops, most=5):
    """The memory emptied after every `most` places made, as the game empties one half of it for the next."""
    out, made = [], 0
    for o in ops:
        if o == 'sm make':
            if made == most:
                out += ['sm empty', 'sm forget']
                made = 0
            made += 1
        elif o == 'sm empty':
            made = 0
        out.append(o)
    return out


def loaded(k, n, e=0):
    return ['sm sky 0', 'sm room %x %x %x' % (k & 0xFF, n, e & 0xFFFF), 'sm light', 'sm make']


def player_cases(part):
    """Every place, a few to a kind made ready; the ways in taken in turn."""
    groups = [(k, rows[i:i + 5]) for k, rows in sorted(places().items()) for i in range(0, len(rows), 5)]
    out = []
    mine = groups[part::PARTS]
    for i in range(0, len(mine), 4):
        ops = ['seng 0', 'wk state 0']
        for j, (k, rows) in enumerate(mine[i:i + 4]):
            ops += ['wk go %x %x' % (k, rows[0][0])] + ([] if j else ['sm on']) + WHOLE + ['sm mark']
            for m, (n, _) in enumerate(rows):
                ops += ['wk see', 'sm empty', 'sm forget'] if m and m % 2 == 0 else []   # the game never has more than two places at once
                entrance = (0, 0xFFFF, 1, 0x3F, 2)[(m + j) % 5]
                ops += ['sm kept %s 40000000 1 %x' % (fl(1, 2, 3), m & 1)] + loaded(k, n, entrance)
            ops += ['wk see', 'sm empty', 'sm forget', 'wk see']
        out.append((NORMAL, START + ops, None))
    return out


def entrance(n, seed, arg1=0, room=3, unique=4, link=5):
    return '%x %s %x %x %x' % (n, fl(*(seed + i for i in range(6))), 0x1000 * seed, arg1 | room << 16, (unique & 0xFFFF) | link << 16)


def made_up_cases():
    out = []
    rows = places()

    def case(ops, stop=None):
        out.append((NORMAL, START + ['seng 0'] + emptied(ops), stop))

    ready = lambda k, n=0, memory=MEMORY: ['wk go %x %x' % (k, n), 'sm on', memory]
    make = lambda k, n, e=0: ['sm room %x %x %x' % (k & 0xFF, n & 0xFFFFFFFF, e & 0xFFFF), 'sm make']
    give = lambda e, *v: 'sm give %s %s' % (e, ' '.join(v))
    ONE = give('-', entrance(0, 1), entrance(7, 9, arg1=1), entrance(0x3F, 20, room=0x7FFF, unique=-1))

    # Ways in: one there is, none, one the loader changes to another and to none, one kept
    case(ready(0) + [ONE] + make(0, 0) + make(0, 1, 7) + make(0, 0, 0x3F) + make(0, 2, -1) + ['sm kept %s 12345678 abcd0009 1' % fl(4, 5, 6)] + make(0, 0, 7) + make(0, 0, -1)
         + make(0, 0, -1) + ['wk see', 'sm kept %s 87654321 fffe 80' % fl(-4, 5.5, 6), give('7', entrance(0, 1), entrance(7, 9))] + make(0, 3, -1) + [give('ffffffff', entrance(0, 2))]
         + make(0, 3, 7) + [give('ffff8000')] + make(0, 3, 7) + ['wk see', 'sm forget'])
    # The place to come back to, by the kind and what the entrance says
    ways = give('-', entrance(0, 1), entrance(1, 2, arg1=1), entrance(2, 3, arg1=0xFFFF), entrance(3, 4, arg1=0x101))
    ops = ready(0) + [ways]
    for k in (0, 5, 7, 9, 0xC, 0x15, 0x16, 0x1A, 0x20, 0x24, 0x25, 0x3D, 0x40, 0x80, 0xFF):
        ops += ['sm room 1 1 1']
        for e in (0, 1, 2, 3) if k in (9, 0x24) else (0, 1):
            ops += make(k, 0x10 + e, e)
    case(ops + ['wk see'])
    # The kind and number out of what there is: another row's names, the current row the first
    case(ready(2) + [ONE] + [o for k, n in ((2, 1), (2, 500), (2, -1), (0x40, 1), (0x40, 2), (0xFF, 1)) for o in make(k, n)] + ['wk see'])
    case(ready(0) + ['sm row %x' % n for n in (*range(0x60), 0x7FFFFFFF, 0xFFFFFFFF)] + ['sm rows 0'] + make(0, 1) + ['wk see'])
    # The demos' models; a kind with none of them, and the last one's still there
    case(ready(8) + [ONE] + [o for n in (2, 1, 4) for o in make(8, n) + ['wk see']] + ['sm forget', 'wk go 8 0', MEMORY] + make(8, 8) + make(8, 0) + ['wk see'] + make(9, 2) + ['wk see'])
    case(['jfile World/Course/Demo090_Common.bch none'] + ready(8) + [ONE] + make(8, 8) + make(8, 1) + ['wk see'])   # no such file
    # What Link is doing: only in the state A6 the flag goes
    case(ready(0) + [ONE] + [o for v in (0, 0xA5, 0xA6, 0xA7, 0x1A6 & 0xFFFF) for o in ['sm link %x' % v] + make(0, 0)])
    # The simple maps of the fields: shown but for the two Link is in or has just left; none in its place, another kind's, one that is not simple, one of no field
    maps = 'sm maps 1 1 5 0  1 1 5 1  1 1 6 1  0 0 0 0  1 1 7 0  2 1 5 1  1 0 5 1  1 1 0 0'
    ops = ready(0) + [ONE]
    for here, left in ((5, 6), (6, 5), (5, 0), (0, 5), (0, 0), (7, 7)):
        ops += ['sm near %x %x' % (here, left), maps] + make(0, 1) + ['sm maps']
    for k in (9, 0x24, 7, 0xFF):
        ops += ['sm near 5 6', maps] + make(k, 1) + ['sm maps']
    ops += ['sm maps 0 0 0 0'] + make(0, 1) + ['sm maps', 'sm maps 2 1 5 1'] + make(0, 1) + ['sm maps']
    case(ops + ['sm far %x %x %x' % v for v in ((5, 5, 6), (6, 5, 6), (7, 5, 6), (0, 0, 0), (0, 5, 0), (0, 0, 5), (5, 0, 0), (5, 0, 5), (5, 5, 0), (0xFFFFFFFF, 1, 0xFFFFFFFF))] + ['wk see'])
    # Where the course says a place lies: each name of the course's own list, some it lacks, and nowhere to put it
    for k in (0, 1, 2, 4, 9):
        names = [n for _, n in rows[k]]
        case(ready(k) + ['sm origin ' + n for n in names + ['none', 'out', 'same', 'A', 'zzzz', '~', names[0][:-1], names[0] + 'x', names[-1].lower()]])
    # a kind whose course names none
    case([course(0x2F, X=1)] + ready(0x2F, 1) + [ONE, 'sm origin none', 'sm origin A'] + make(0x2F, 1) + ['wk see'])
    # The places visited last
    ring = lambda *v: 'sm ring ' + ' '.join('%x' % (n & 0xFFFFFFFF) for n in v)
    ops = ready(0)
    for k in (0, 1, 5, 6, 0x15, 0x16, 0x1A, 0x1B, 0x3F, 0x80, 0xFF):
        ops += ['sm mark', ring(2, 0, 2, 1, 2), 'sm visit %x 3' % k]
    for first in (0, 1):
        for walk in ((1, 1, 2, 1, 2, 2), (0, 5, 0, 7, 0, 5), (3, 4, 5, 6)):
            ops += [ring(2, first, 0, 0x55, 0x66)]
            for n in walk:
                ops += ['sm mark', 'sm visit 0 %x' % n]
        for a, b in ((1, 2), (2, 1), (4, 4)):
            for n in (1, 2, 3, 4):
                ops += ['sm mark', ring(2, first, 2, a, b), 'sm visit 0 %x' % n]
        for n in (0x7FFFFFFF, -1, 0x1000):   # a place with no state: the first one's goes
            ops += ['sm mark', ring(2, first, 2, n, n), 'sm visit 0 3']
        ops += ['sm mark', ring(1, 0, 1, 2, 9), 'sm visit 0 %x' % (3 - first)]
    # a ring of no places, and one that says it holds more than it can, or fewer than none
    for r in ((0, 0, 0, 1, 2), (-1, 0, 0, 1, 2), (0, 0, 1, 4, 4), (1, 0, 2, 4, 4), (1, 0, 2, 5, 4), (1, 0, 3, 5, 4), (2, 1, 3, 4, 5), (2, 1, 3, 5, 4), (2, 0, 3, 5, 4), (2, 0, 3, 4, 5), (-1, 0, -1, 4, 4),
              (1, 1, 1, 7, 8), (0, 0, 2, 4, 4), (2, 2, 0, 1, 2), (2, 1, 1, 4, 5), (0, 0, 1, 5, 5)):
        ops += ['sm mark', ring(*r), 'sm visit 0 4']
    ops += ['sm mark', 'sm rows 1', ring(2, 0, 2, 1, 2), 'sm visit 0 3', 'sm rows 0', ring(2, 0, 2, 0, 2), 'sm visit 0 3']
    case(ops)
    case(ready(0) + ['sm gone states', ring(2, 0, 2, 1, 2), 'sm visit 0 3'], 'fault@4acaf4')
    # Two stages, the older gone with its kind
    case(ready(0) + [ONE] + make(0, 0) + make(0, 1) + ['wk see', 'sm empty', 'sm forget', 'wk see', 'wk go 2 1', MEMORY] + make(2, 1) + ['wk see'])
    # What may not be there
    for name, at in (('world', 0x004ABB14), ('link', 0x00556E7C), ('kind', 0x001BBF24)):
        case(ready(0) + [ONE, 'sm room 0 0 0', 'sm gone ' + name, 'sm make'], 'fault@%x' % at)
    for name, at in (('actors', 0x004ABC58), ('lists', 0x004ABC5C)):
        case(ready(0) + [ONE, 'sm link a6', 'sm room 0 0 0', 'sm gone ' + name, 'sm make'], 'fault@%x' % at)
    case(ready(0) + [ONE, 'sm gone actors'] + make(0, 0))
    case(ready(8) + [ONE, 'sm room 8 2 0', 'sm gone root', 'sm make'], 'fault@1e24bc')
    case(ready(0) + [ONE, 'sm bare 0'] + make(0, 0), 'fault@4abcb8')
    case(ready(0) + [ONE, 'sm near 5 6', 'sm maps 3 1 5 1'] + make(0, 0), 'fault@4cf484')
    case(ready(0) + ['sm gone map', 'sm far 1 0 0'], 'fault@5821e0')
    case(ready(0) + [ONE, 'sm room 0 0 40', 'sm make'], 'ours@4abd54')
    # No room: for the map's heap (then there is none for the stage either), for the stage; with a way in and without
    for n in (0xB8, 0x1000):
        case(ready(0, memory='sm heap %x' % n) + [ONE] + make(0, 0), 'fault@4abd54')
    case(ready(0, memory='sm heap 1000') + [ONE] + make(0, 0, -1), 'fault@4abe4c')
    return out


FLT_MAX = 3.4028234663852886e+38


def load_cases(rest=False):
    """The loader on made-up files and states, each branch of it, or the rest of them: [(state, ops, stop)]."""
    out = []
    names = {(k, n): name for k, rows in places().items() for n, name in rows}

    def case(ops, stop=None):   # the game never has more than two places at once
        out.append((NORMAL, START + ['seng 0'] + emptied(ops, 2), stop))

    begin = lambda k, n=0: ['wk go %x %x' % (k, n), 'sm on'] + WHOLE
    file = lambda k, n, **parts: 'jfile World/Byaml/%s_stage.byaml %s' % (names[k, n], byaml_file.build(parts).hex())
    kept = lambda r: 'sm kept %s 40000000 %x 1' % (fl(1, 2, 3), r & 0xFFFFFFFF)
    high = lambda i, y, **parts: stage_file.room(i, 100 + i, SRT=[100.0, 0.0, 100.0, 0.0, 0.0, 0.0, 40.0 * i, y, 0.0], **parts)
    way = lambda number, room, unique=7: stage_file.entrance(number, unique, CLP=room)

    # The rooms' layers: of one height, falling, rising, NaN, the least there is, zeros and what is too small to keep; 64 of them; none
    heights = [[0.0, 0.0, 5.0], [5.0, 0.0, 0.0, -1.0, 5.0, 5.0, 6.0], [stage_file.NAN, 1.0, 1.0, stage_file.NAN, 0.0], [0.0, -FLT_MAX, -FLT_MAX, 1.0], [-FLT_MAX],
               [-0.0, 0.0, stage_file.DENORMAL, 1e-3], [float('inf'), float('-inf'), 2.0], [float(i * 7 % 64) for i in range(64)],
               [float(i * 5 % 9) for i in range(64)], []]
    ops = begin(0)
    for n, rooms in enumerate(heights[3:] if rest else heights[:3]):
        if len(rooms) == 64:   # as many as there is room for areas
            ops += ['sm empty', 'sm forget']
        ops += [file(0, n, System=[high(i, y) for i, y in enumerate(rooms)] + [way(0, 0 if rooms else -1)])] + loaded(0, n)
    case(ops)
    # The way in asked for: there, not there with a later or an earlier one that is, the last, none at all, one of no room, of a later room
    rooms = [high(0, 0.0), high(1, 3.0), high(2, 3.0, LNK=[[100]])]
    ops = begin(0)
    for n, (entrances, asked) in enumerate((
            ([way(0, 0), way(1, 1)], (0, 1, 2, 0x3F, -1)), ([way(5, 1), way(0x3F, 2)], (0, 5, 0x3F, 6)), ([way(3, -1), way(9, 2)], (3, 0, 9)),
            ([], (0, 0x3F, -1)), ([way(2, 1, -1), way(4, 2, 0)], (2, 4)), ([way(0, 0, -7)], (0,)))):
        for i, e in enumerate(asked):
            ops += [file(0, 6 * n + i, System=rooms + entrances)] + loaded(0, 6 * n + i, e)
    if not rest:
        case(ops)
    # No way in: the room kept, whose upper half counts only for whether there is one
    ops = begin(0)
    things = [stage_file.thing(i, CLP=i % 3 - (i == 7) * 9) for i in range(9)]
    for n, r in enumerate((0, 2, 0x10001, 0x7FFF0002, 0x8000FFFF) if rest else (1, -1, 0x80000001)):
        ops += [file(0, n, System=rooms, Objs=things), kept(r)] + loaded(0, n, -1)
    case(ops)
    # The kinds of place with floors, and those beside them: the floor Link comes to is noted
    ops = begin(9)
    for k in (8, 0xA, 0xC, 0xD, 0xE, 0xF, 0x10, 0x12, 0x13, 0x15) if rest else (9, 0xB, 0x11, 0x14, 0x16):
        ops += [file(k, 0, System=[high(0, 0.0), high(1, 4.0, ARG=[1, 1, 2 + k % 3, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0.0]), way(0, 1)])] + loaded(k, 0)
    case(ops + ['wk see'])
    # Keys that are missing or of another type; a file that is empty of all
    ops = begin(1)
    for n, parts in enumerate(({}, dict(System=[]), dict(Rails=3, System=5, Objs=1.0), dict(Objs=[stage_file.thing(0)]), dict(Rails=stage_file.TWO + [5], System=rooms + [way(0, 1)]),
                               dict(System=rooms + [5, None, {'UNQ': 1}, way(0, 2)], Objs=[stage_file.thing(0), {'ID': 1.0}, stage_file.thing(1)]),
                               dict(System=rooms + [way(0, 1)], Objs=things), dict(System=[way(0, -1)], Objs=things))):
        ops += [file(1, n, **parts)] + loaded(1, n)
    if rest:
        case(ops)
        return out
    # The actor no file lists: each kind of place, with the numbers that are told apart; when there is one already; the pictures of the screens
    ops = begin(2) + ['sm sky 0']
    for k in (*range(0x1D), 0x20, 0x24, 0x7F, 0x80, 0xFF):
        for n in {0: (0, 1, 0x29, 0x2A, 0x2B, 0xFFFFFFD6), 5: (0, 8, 9, 0xA), 7: range(6), 6: (0, 9), 8: (0, 0x2A)}.get(k, (0, 9)):
            ops += ['sm room %x %x 0' % (k, n), 'sm screens 1b', 'sm queue', 'sm queue', 'sm sky 0']
    ops += ['sm sky 1', 'sm room 0 0 0', 'sm queue', 'sm room 0 2a 0', 'sm queue', 'sm sky 80', 'sm queue', 'sm sky 0']
    ops += [o for v in (0, 7, 0xFFFFFFFF, 0xFFFFFFF8) for o in ('sm screens %x' % v, 'sm queue')]
    ops += ['sm crowd %x' % k for k in (0, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x80, 0xFF, 0x98)]
    # with no room for its model's name
    case(ops + ['sm heap b0', 'sm room 0 0 0', 'sm queue', 'sm sky 0', 'sm room 1 0 0', 'sm queue', 'sm sky 0', 'sm room 2 0 0', 'sm queue', 'sm sky 0', 'sm room 7 1 0', 'sm queue',
                'sm sky 0', 'sm room 5 0 0', 'sm queue'])
    # No room for the spare records
    case(['wk go 0 0', 'sm on', 'sm heap %x' % SHORT] + WHOLE[1:] + [file(0, 0)] + loaded(0, 0))
    return out


def load_stops():
    """The loader where something it needs is not there."""
    out = []

    def case(ops, stop):
        out.append((NORMAL, START + ['seng 0', 'wk go 0 0', 'sm on'] + WHOLE + ops, stop))

    name = 'jfile World/Byaml/%s_stage.byaml ' % dict(places()[0])[0]
    file = lambda **parts: name + byaml_file.build(parts).hex()
    room = [stage_file.room(0, 1)]
    case([name + 'none'] + loaded(0, 0), 'fault@276288')
    case(loaded(0, 0)[:-1] + ['sm gone root', 'sm make'], 'fault@1e204c')
    case([file()] + loaded(0, 0)[:-1] + ['sm gone lights', 'sm make'], 'fault@16b8e4')
    case([file(System=room)] + loaded(0, 0)[:-1] + ['sm gone areas', 'sm make'], 'fault@394890')
    case([file()] + loaded(0, 0, 0x40), 'ours@276378')
    case(['sm heap 1000'] + loaded(0, 0), 'fault@10b3b4')
    case(['sm sky 0', 'sm gone map', 'sm queue'], 'fault@27b7cc')
    case(['sm sky 0', 'sm room 5 9 0', 'sm gone framework', 'sm queue'], 'fault@14a9a0')
    case(['sm sky 0', 'sm room 5 9 0', 'sm gone engine', 'sm queue'], 'fault@14a998')
    return out


@test('stage_load', sources=startup_run.SOURCES + ME)
def stage_load(c):
    """0x002761A0 and the actors no file lists, 0x0027B7B4 and 0x0027AE1C, on made-up files and states."""
    startup_run.run(c, 'stage_load', load_cases(), functions=LOAD_FUNCTIONS, dead=LOAD_DEAD, start=START)


@test('stage_load_files', sources=startup_run.SOURCES + ME)
def stage_load_files(c):
    """0x002761A0 on more made-up files: rooms of every height, dungeons, keys that are missing or broken."""
    startup_run.run(c, 'stage_load_files', load_cases(rest=True), functions=(), start=START)


@test('stage_load_stops', sources=startup_run.SOURCES + ME)
def stage_load_stops(c):
    """0x002761A0 where something it needs is not there."""
    startup_run.run(c, 'stage_load_stops', load_stops(), functions=(), start=START)


@test('stage_made', sources=startup_run.SOURCES + ME)
def stage_made(c):
    """0x004ABA98 and what it calls, each branch on made-up states."""
    startup_run.run(c, 'stage_made', [m for m in made_up_cases() if m[2] in NO_ROOM], functions=FUNCTIONS, dead=DEAD, start=START)


@test('stage_made_stops', sources=startup_run.SOURCES + ME)
def stage_made_stops(c):
    """0x004ABA98 where something it needs is not there, or is not ported."""
    startup_run.run(c, 'stage_made_stops', [m for m in made_up_cases() if m[2] not in NO_ROOM], functions=(), start=START)


def _player(part):
    @test('stage_made_%d' % part, sources=startup_run.SOURCES + ME)
    def run(c):
        startup_run.run(c, 'stage_made_%d' % part, player_cases(part), functions=(), start=START)
    run.__doc__ = "0x004ABA98 on every place of the player's copy, part %d of %d." % (part + 1, PARTS)


for _part in range(PARTS):
    _player(_part)
