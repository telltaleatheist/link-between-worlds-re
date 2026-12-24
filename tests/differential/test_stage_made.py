"""A place coming into being (src/game/common/stage_made.cpp; docs/stages.md, "A place comes into being, ported"), against the original in
Unicorn, on the world the title's scene has made with a kind of place made ready (test_world_kind.py): every place the player's copy has a
file for, one after another, with an entrance and without, its file read but for its rails and its actors (which test_stage_file.py and
test_stage_actors.py compare); then made-up states for each branch. After each place the stage object is compared whole, with its rooms and
entrances, then what the map keeps of it; after a few of them the whole world with every block of the scene's heap (tests/objects/stage_made.py)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_kind_ready import course  # noqa: E402
from test_place_light import player_file  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_stage_file import stage_paths  # noqa: E402
from test_startup import _w  # noqa: E402
from test_world_kind import KINDS, ME as KIND_FILES, START, words  # noqa: E402

ME = ['tests/differential/test_stage_made.py', 'tests/differential/test_stage_file.py', 'tests/differential/test_place_light.py'] + KIND_FILES
FUNCTIONS = [(0x004ABA98, 1384), (0x001BBF24, 24), (0x004AC884, 796), (0x0052A0A0, 276), (0x004D15E8, 72), (0x005821DC, 72)]
PARTS = 4
NO_ROOM = (None, 'fault@4abd54', 'fault@4abe4c', 'fault@4abcb8')   # the stops that take a branch of their own
DEAD = (_w('the count is not 0 any more', (0x004AC8C8, 'failed'), (0x004AC8CC, 'held'))
        + _w('a register compared with itself', (0x004ACA98, 'held'))
        + _w('the count is where the loop from 1 up has come to: above 0', (0x004ACAB4, 'held'), (0x004ACAB8, 'held'), (0x004ACB34, 'held'))
        + _w('the frame heap is read through before: with none it stops there (0x004ABF50)', (0x004ABF68, 'held'))
        + _w('0x005841A8 gives a place with an actor in it, or the end', (0x004ABFC4, 'failed'))
        + _w('a name in the tree is ended within its 0x41 characters: two that agree end together before 0x40000', (0x0052A150, 'failed'))
        + _w('the node whose name was just read', (0x0052A158, 'failed'), (0x0052A15C, 'held'))
        + _w('words between the code, not code', *words(0x004ABDB8, 0x004ABE44)))
MEMORY = 'sm heap 100000'   # what the places are made in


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


def player_cases(part):
    """Every place, a few to a kind made ready; the ways in taken in turn."""
    groups = [(k, rows[i:i + 5]) for k, rows in sorted(places().items()) for i in range(0, len(rows), 5)]
    out = []
    mine = groups[part::PARTS]
    for i in range(0, len(mine), 4):
        ops = ['seng 0', 'wk state 0']
        for j, (k, rows) in enumerate(mine[i:i + 4]):
            ops += ['wk go %x %x' % (k, rows[0][0])] + ([] if j else ['sm on 1']) + [MEMORY, 'sm real', 'sm mark']
            for m, (n, _) in enumerate(rows):
                entrance = (0, 0xFFFF, 1, 0x3F, 2)[(m + j) % 5]
                ops += ['sm kept %s 40000000 1 %x' % (fl(1, 2, 3), m & 1)] + ['sm room %x %x %x' % (k, n, entrance), 'sm make']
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

    ready = lambda k, n=0, on='1', memory=MEMORY: ['wk go %x %x' % (k, n), ('sm on ' + on).strip(), memory]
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
    # The loader is not ported; and what may not be there
    case(ready(0, on='') + make(0, 0), 'notported@2761a0')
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
