"""The game's reads of a stage file (World/Byaml/<stage>_stage.byaml): its rails (0x00279BDC, 0x0027A604, 0x0027B0F0), and
the place and numbers of an entry of its lists (0x0027BA50, 0x0027ACA4), src/game/common/stage_file.cpp; and the stage
object with the rooms, entrances and blocks its "System" list makes (src/game/common/stage_object.cpp). docs/stages.md,
"The game's stage loader". Each against the original in Unicorn after main: every stage file of the player's dump, then
made-up files for what the player's do not reach (tests/objects/stage_read.py)."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import byaml_file  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from byaml_file import Raw  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
NAN = Raw(0xD2, 0x7FA00001)   # a signaling NaN: kept bit for bit by the reader, the default NaN once added to
DENORMAL = Raw(0xD2, 0x00000001)


def bits(*floats):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', f))[0] for f in floats)


ORIGIN = bits(37.5, -2.25, 1000.1)
STAGES_A_CASE = 40


def stage_paths():
    return sorted(p[1:] for p in startup_romfs.romfs().paths if p.startswith('/World/Byaml/') and p.endswith('_stage.byaml'))


def made(**parts):
    """'tfile' giving a stage file these keys."""
    return 'tfile ' + byaml_file.build(parts).hex()


# --- the rails ---

FUNCTIONS = [(0x00279BDC, 56), (0x0027A604, 1696), (0x0027B0F0, 1180), (0x0048C22C, 44), (0x0027BA50, 172)]


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Dead by the functions' own code, each for the reason given:
DATA = 'the key names inside the functions, read as data'
COUNT = 'the count of rails, above 0 since 0x0027A644 (kept in the frame, and written nowhere else)'
LINKS = ('0x0027B144 has just found the count above 0, so the list\'s end (0x0027B158) is its start only for a count of '
         '0x40000000 or a multiple: pointers filling all of the 3DS\'s 32-bit addresses')
PLACES = ('the place asked for is below the count the loop took from the same word (0x0027B220, 0x0027B410, 0x0027B438, '
          '0x0027B4D4), which nothing in the loop writes: it adds to other lists')
NO_POINTS = 'a rail with a buffer and no points has already faulted in the loop before (0x0027B334)'
WAIVE = (_runs(0x0027A9B8, 0x0027A9C4) + [(0x0027A9CC, 'run'), (0x0027BAF4, 'run')] +   # DATA
         [(0x0027A6E4, 'held')] +                                                                       # COUNT
         [(0x0027B160, 'held')] +                                                                       # LINKS
         [(0x0027B248, 'failed'), (0x0027B24C, 'held'), (0x0027B250, 'failed'), (0x0027B258, 'failed'),
          (0x0027B25C, 'held'), (0x0027B264, 'failed'), (0x0027B42C, 'failed'), (0x0027B430, 'held'),
          (0x0027B434, 'failed'), (0x0027B46C, 'failed'), (0x0027B470, 'failed'), (0x0027B474, 'held'),
          (0x0027B508, 'failed'), (0x0027B50C, 'failed'), (0x0027B510, 'held')] +                       # PLACES
         [(0x0027B41C, 'held')])                                                                        # NO_POINTS

ARG = [1, -2, 0x12345678, 4, 0.5, -1.5]
SRT = [1.0, 2.0, 3.0, 45.0, 90.0, -180.0, 10.0, 20.0, 30.0]
CTL = [0.25, 0.5, 0.75, -0.25, -0.5, -0.75]
BUFFER, RAIL, POINT, LINK = 0x14, 0x3C, 0xC4, 0x18   # what one pointer's list, a rail, a point and a link take of a heap
HEAP = 0x98                                          # and the heap's own object
NO_ROOM = HEAP + 8


def point(*links, **parts):
    """A point's entry with these links; a key given as `...` is left out."""
    p = dict({'SRT': SRT, 'ARG': ARG, 'CTL': CTL, 'LNK': [list(k) if isinstance(k, tuple) else k for k in links]}, **parts)
    return {k: v for k, v in p.items() if v is not ...}


def rail(number, *points, **parts):
    r = dict({'UNQ': number, 'RNG': False, 'ARG': ARG, 'PNT': list(points)}, **parts)
    return {k: v for k, v in r.items() if v is not ...}


def read(rails, room=0x4000, new=True, origin=ORIGIN):
    return [made(Rails=rails), 'jheap %x' % room] + (['tnew'] if new else []) + ['trails ' + origin]


P = point()
TWO = [rail(0, P, P)]
RING = [rail(0, P, P, RNG=True)]


def rail_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    paths = stage_paths()
    for i in range(0, len(paths), STAGES_A_CASE):
        ops = []
        for p in paths[i:i + STAGES_A_CASE]:
            ops += ['tfile ' + p, 'jheap 10000', 'tnew', 'trails ' + ORIGIN]
        case(ops)
    # no file, no rails, a list of none or no list
    ops = ['tfile none', 'jheap 4000', 'tnew', 'trails ' + ORIGIN, made(Objs=[]), 'trails ' + ORIGIN]
    for r in ([], 3, None, {}, 'a', 1.0):
        ops += read(r)
    # an entry that is no list, one with no number or another type's, after a good one
    for r in ([rail(0, P), 5], [rail(0, P), rail(..., P)], [rail(0, P), rail(1.0, P)], [None]):
        ops += read(r)
    # numbers with gaps, from 0 and not; rings, and what is no bool
    ops += read([rail(0, P), rail(3, P, P), rail(4), rail(9, P, P, P, RNG=True)])
    ops += read([rail(2, P, RNG=True), rail(3, P, P, RNG=...), rail(4, P, P, RNG=1), rail(5, P, P, RNG=Raw(0xD0, 0x80000000))])
    # a rail's numbers: none, none that are ints, some, no floats, one float
    ops += read([rail(i, P, ARG=a) for i, a in enumerate((..., 3, [], [1, 2, 3.0, 4, 5.0, 6.0], [1, 2, 3, 4],
                                                          [1, 2, 3, 4, 5, 6.0], [1, 2, 3, 4, 5.0, 6], [1, 2, 3, 4, 5.0, 6.0, 7]))])
    # a rail with no list of points, an empty one, what is no list, null
    for r in (..., [], 3, None):
        ops += read([rail(0, P), rail(1, PNT=r), rail(2, P)])
    # a point that is no list, first and later: its rail has none; then the rails after it
    ops += read([rail(0, 5, P), rail(1, P, P)]) + read([rail(0, P, 5), rail(1, P, P, RNG=True)])
    # a point with no place, no numbers or not all, no links
    for p in (point(SRT=...), point(SRT=3), point(ARG=...), point(ARG=[1, 2, 3.0, 4]), point(ARG=[1, 2, 3, 4, 5.0, 6]),
              point(CTL=[1.0, 2.0, 3.0, 4.0, 5.0]), point(CTL=[1, 2.0]), point(LNK=...), point(LNK=3), None,
              point(5), point([1]), point([1.0, 0]), point([0, 'x'])):
        ops += read([rail(0, P, p, P), rail(1, P)])
    # with no place in a later rail: the point keeps its rail's place in the file, not its number
    ops += read([rail(0, P), rail(5, P, point(SRT=...))])
    case(ops)
    # places: numbers left out and not floats, NaN, zeros and what is too small to keep; no handles
    odd = [[], [1, 2.0, 'x', None, 5.0], [NAN] * 9, [-0.0] * 9, [DENORMAL] * 9, [3e38] * 9, SRT + [1.0]]
    ops = []
    for o in (ORIGIN, bits(0.0, -0.0, 1e-40), bits(3e38, float('inf'), float('nan')), bits(-1.0, 1e-38, 16777216.0)):
        ops += read([rail(0, *[point(SRT=s, CTL=c) for s in odd for c in (..., (s + CTL)[:6])
                               if c is ... or all(isinstance(x, (float, Raw)) for x in c)])], origin=o)
    case(ops)
    # links: one, two (the second among the links back), three, and past the four a list holds; more than four back at one
    # point; the second to a point its rail has not (none is kept); four listed of five, the fourth no link
    ops = read([rail(0, point((1, 0)), P), rail(1, point((0, 1), (0, 0)), point((1, 1), (0, 1), (5, 5)))])
    ops += read([rail(0, *[point((1, 0)) for _ in range(6)]), rail(1, P, P)])
    ops += read([rail(0, point((0, 0), (0, 7)), P)])
    ops += read([rail(0, point((0, 0), (0, 0), (0, 0), 7, (0, 0)))])
    # joined again and again, until every list is full; then with no room for anything
    for r in (RING, [rail(0, point((0, 0)), P, P), rail(1, point((0, 2)), RNG=True)]):
        ops += read(r) + ['tjoin'] * 5 + ['jheap %x' % NO_ROOM, 'tjoin']
    # a point whose own place is past its rail's points: none is kept for the links to it
    ops += read(TWO) + ['tself 0 1 0 63', 'tjoin']
    # read again over a list that has rails; a list of points given back
    ops += read(TWO) + read([rail(1, P)], new=False) + read(TWO) + ['tdrop 0', 'tjoin'] + read([rail(0)]) + ['tdrop 0']
    # an empty list joined
    ops += ['tnew', 'tjoin']
    case(ops)
    # a number at or below one before it, or below 0: rails are made until the heap is full
    for r in ([rail(0, P), rail(0, P)], [rail(3, P), rail(1, P)], [rail(-1, P)]):
        case(read(r), 'fault@27a768')
    # one so great that the list's size wraps
    for number in (0x3FFFFFFF, 0x40000000, 0x7FFFFFFF):
        case(read([rail(number, P)]), 'fault@27a768')
    # no room: for the list and its first rail; for the points' list and its first point, with and without its place
    case(read(TWO, NO_ROOM), 'fault@27a768')
    room = HEAP + BUFFER + RAIL
    case(read([rail(0, P)], room), 'fault@27a98c')
    case(read([rail(0, P)], room + BUFFER), 'fault@27a98c')
    case(read([rail(0, point(SRT=...))], room) + read([rail(0, 5)], room) +
         read([rail(0, P, 5, *[P] * 60)], room + POINT))   # room for a point and not for the points' list
    # for a point's link
    case(read([rail(0, point((0, 0)))], room + BUFFER + POINT), 'fault@27b16c')
    # links to a rail or a point the stage has not, and to a rail whose points were given back; the second link's rail
    case(read([rail(0, point((1, 0)))]), 'fault@27b184')
    case(read([rail(0, point((-1, 0)))]), 'fault@27b184')
    case(read([rail(0, point((0, 1)))]), 'fault@27b1b0')
    case(read([rail(0, P, 5), rail(1, point((0, 0)))]), 'fault@27b1b0')
    case(read([rail(0, point((0, 0), (1, 0)))]), 'fault@27b52c')
    # a point's fourth link: ours stops (FIX (A))
    case(read([rail(0, point((0, 0), (0, 0), (0, 0), (0, 0)), P)]), 'ours@27ac0c')
    # joined as it cannot come from a file: a rail with a buffer and no points, a point said to be of another rail, a link
    # to a point past its rail's with no room for the link back
    case(read(TWO) + ['tcount 0 0', 'tjoin'], 'fault@27b334')
    case(read(TWO) + ['tself 0 1 9 1', 'tjoin'], 'fault@27b490')
    case(read(TWO) + ['tlink l 0 0 0 0 9', 'jheap %x' % NO_ROOM, 'tjoin'], 'fault@27b1bc')
    # no room for the links between points, the ring's, and those back
    case(read(TWO) + ['jheap %x' % NO_ROOM, 'tjoin'], 'fault@27b478')
    case(read(RING) + ['jheap %x' % NO_ROOM, 'tjoin'], 'fault@27b478')
    case(read([rail(0, point((0, 0)))]) + ['jheap %x' % NO_ROOM, 'tjoin'], 'fault@27b514')
    return out


@test('stage_rails', sources=startup_run.SOURCES + ME)
def stage_rails(c):
    """0x00279BDC and what it calls on every stage file of the player's and on made-up ones, every byte of the rails,
    points and links compared."""
    startup_run.run(c, 'stage_rails', rail_cases(), waive=WAIVE, functions=FUNCTIONS)


# --- an entry's place and numbers ---

NUMBER_FUNCTIONS = [(0x0027BA50, 172), (0x0027ACA4, 376)]
NUMBER_WAIVE = [(0x0027BAF4, 'run'), (0x0027AE14, 'run')]   # DATA
WIDE = [0x12345, -2, 0x18000, 0xFFFF, 0x1FF, -1, 0x7FFFFFFF, -0x80000000, 0x101, 0x80, 65536, 65535, -32769]


def entry(**parts):
    e = dict({'SRT': SRT, 'ARG': WIDE + [2.5], 'FLG': [0x104, -1, 0x103B6, -0x8000]}, **parts)
    return {k: v for k, v in e.items() if v is not ...}


ENTRIES = ([entry(), {}, 5, None, [], [1, 2]] +
           [entry(SRT=s) for s in (..., 3, None, [], SRT[:5], [1, 'x', 3.0, None, NAN, -0.0, DENORMAL, 8.0, 9.0], SRT + [7.0])] +
           [entry(ARG=a) for a in (..., 3, [], WIDE, WIDE[:5], WIDE[:5] + [1.0] + WIDE[6:] + [2.5], WIDE + [2], WIDE + [NAN, 3])] +
           [entry(FLG=f) for f in (..., 3, [], [1, 2, 3], [1, 2.0, 3, 4], [1, 2, 3, 4, 5])])


@test('stage_numbers', sources=startup_run.SOURCES + ME)
def stage_numbers(c):
    """0x0027BA50 and 0x0027ACA4 on every entry of "Objs" and "System" of the player's stage files, and on made-up ones."""
    paths = stage_paths()
    cases = [(NORMAL, [op for p in paths[i:i + STAGES_A_CASE] for op in ('tfile ' + p, 'tnums Objs', 'tnums System')], None)
             for i in range(0, len(paths), STAGES_A_CASE)]
    cases.append((NORMAL, [made(Objs=ENTRIES), 'tnums Objs', 'tnums System', 'tfile none', 'tnums Objs'], None))
    startup_run.run(c, 'stage_numbers', cases, waive=NUMBER_WAIVE, functions=NUMBER_FUNCTIONS)


# --- the stage object: its rooms, entrances and blocks ---

SYSTEM_FUNCTIONS = [(0x00277240, 284), (0x0016ECBC, 1152), (0x0065888C, 324), (0x00234BEC, 68), (0x00689C64, 20),
                    (0x00689C78, 20), (0x0027BAFC, 1052), (0x0027B58C, 244), (0x0027B680, 308), (0x002767E8, 168),
                    (0x0016EA5C, 492), (0x00276950, 140), (0x00276EAC, 40), (0x002766D0, 280), (0x006890C8, 376)]
# Dead by the functions' own code, each for the reason given (DATA as above):
FIVE = 'the count of states is 5 (0x0016EDE0, kept at +0x2E6 by 0x0016EDE8): not 0, odd, and 2 once halved'
ODD = 'the word is odd, just tested (0x006588C4, 0x00658988), so it is not 0'
SOME = ('the size is above 0: 0 left at 0x0027B5D0 and 0x0027B6C8, and 0x0056128C gives the 24 bits of a list\'s count '
        '(0x005612A8) or 0')
ROOMS_THERE = 'the count of rooms was above this one\'s place (0x002766E4, 0x002767D4), and nothing in the loop writes it'
COUNTED = ('a text\'s zero is looked for at 0x40000 at most: a place past that ends the loop before (0x00689104, 0x00689174, '
           '0x006891E8)')
LENGTH = 'the size is a length of 0 or more and 1 (0x00689190), and the same text counted again gives the same length'
SYSTEM_WAIVE = (_runs(0x0016F08C, 0x0016F098) + _runs(0x0016F0A0, 0x0016F0D8) + [(0x0027BE64, 'run'), (0x0027BE70, 'run'),
                 (0x0027BE78, 'run'), (0x0027B67C, 'run')] +                                              # DATA
                [(0x0016EE58, 'held'), (0x0016EE64, 'held'), (0x0016EE7C, 'held'), (0x0016EEB4, 'held')] +   # FIVE
                [(0x006588D0, 'held'), (0x00658994, 'held')] +                                               # ODD
                [(0x0027B5DC, 'failed'), (0x0027B5E4, 'held'), (0x0027B6D4, 'failed'), (0x0027B6DC, 'held')] +   # SOME
                [(0x0027672C, 'held')] +                                                                     # ROOMS_THERE
                [(0x00689114, 'failed'), (0x00689184, 'failed'), (0x006891F8, 'failed')] +                   # COUNTED
                [(0x006891A0, 'failed'), (0x006891A4, 'held'), (0x006891A8, 'held'), (0x006891AC, 'failed'),
                 (0x00689208, 'held')])                                                                      # LENGTH

STAGE_HEAP = 0x28000
STAGE, TABLES, EXITS, NAMES = 0x15B84, 0x60, 0x38, 0xCC   # what the stage and each room's three blocks take of a heap
A_ROOM = TABLES + EXITS + NAMES
WHOLE = HEAP + STAGE + 64 * A_ROOM   # a heap with room for a stage and nothing more
BLOCK, TEXT = 0x48, 0x1C             # a block; a text's object, its buffer apart
ROOM, ENTRANCE, GRASS = 0x1B, 7, 100


def system(kind, number, unique, *links, **parts):
    """An entry of "System"; a key given as `...` is left out."""
    e = dict({'ID': kind, 'UNQ': unique, 'SRT': SRT, 'ARG': [number, -2, 3, 0x12344, 5, 0x106, 7, 8, 9, 10, 11, 12, 13, 2.5],
              'FLG': [1, 2, 3, 4], 'LNK': [list(k) if isinstance(k, tuple) else k for k in links], 'RIL': [], 'CLP': 0}, **parts)
    return {k: v for k, v in e.items() if v is not ...}


def room(number, unique, *links, **parts):
    return system(ROOM, number, unique, *links, **parts)


def entrance(number, unique, *links, **parts):
    return system(ENTRANCE, number, unique, *links, **parts)


def stage(entries, room=STAGE_HEAP, new=True, origin=ORIGIN):
    return [made(System=entries)] + (['jheap %x' % room, 'tstage 2'] if new else []) + ['tsystem ' + origin]


def system_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    paths = stage_paths()
    for i in range(0, len(paths), 20):
        ops = []
        for p in paths[i:i + 20]:
            ops += ['tfile ' + p, 'jheap %x' % STAGE_HEAP, 'tstage 2', 'tsystem ' + ORIGIN]
        case(ops)
    # no "System", an empty one, no list, entries that are no list or have no ID
    ops = [made(Objs=[]), 'jheap %x' % STAGE_HEAP, 'tstage 2', 'tsystem ' + ORIGIN]
    for e in ([], 3, [5, None, {'UNQ': 1}, {'ID': 1.0}]):
        ops += stage(e, new=False)
    # each kind with a part missing or of another type; the UNQ counted all the same once it is read
    for kind in (ENTRANCE, ROOM, GRASS):
        ops += stage([system(kind, 1, 10 + i, **{key: v}) for i, (key, v) in enumerate(
            (key, v) for key in ('UNQ', 'SRT', 'ARG', 'FLG', 'LNK', 'RIL', 'CLP', 'NME') for v in (..., 3, 1.0, [], [1]))])
    # kinds past 16 bits and below 0: cut to the low half
    ops += stage([system(0x10000 + ROOM, 2, 5), system(0x10000 + ENTRANCE, 3, 6), system(-1, 4, 7), system(-0x10000 + ENTRANCE, 5, 8)])
    # the greatest UNQ: rising, falling, below 0, past 16 bits, an entry's that is then passed over
    ops += stage([system(GRASS, 0, u) for u in (5, 3, 0x12345, -7)]) + stage([room(0, -7)]) + stage([entrance(0, 0x18001)])
    ops += stage([system(GRASS, 0, 5), system(GRASS, 1, 9, SRT=...)])
    case(ops)

    # places and sizes: NaN, zeros, what is too small to keep, what rounds; angles past a turn, NaN, infinite
    odd = [[NAN] * 9, [-0.0] * 9, [DENORMAL] * 9, [3e38] * 9, [1.1, 0.3, 7.7, 359.9, -720.5, 1e10, 0.1, 1000.3, -5.7],
           [1e-3, 1e6, 3.3, 1e25, float('inf'), float('-inf'), 1e7, 0.7, 16777217.0], [1.0, 'x', None, 2]]
    ops = []
    for o in (ORIGIN, bits(0.0, -0.0, 1e-40), bits(3e38, float('inf'), float('nan'))):
        ops += stage([system(k, i, i + 1, SRT=v) for k in (ROOM, ENTRANCE, GRASS) for i, v in enumerate(odd)], origin=o)
    case(ops)

    # links: none, one, 0x5F, 0x60 and more; a link that is no list, one with numbers left out (each the one before it in
    # the link), cut to 16 bits
    ops = []
    for kind in (ROOM, ENTRANCE):
        ops += stage([system(kind, i, i + 1, *k) for i, k in enumerate(
            ([], [(3, 4, 5)], [(1, 2, 3)] * 0x5F, [(9, i, -i) for i in range(0x60)], [(9, i, 1) for i in range(0x61)],
             [(1, 2, 3)] * 300, [(1, 2, 3), 7, (4, 5, 6)], [7], [(1,), (), ('x', 2), (5, 'x', 6), (0x12345, -0x8001, 0xFFFF)]))])
        ops.append('tparts System')
    # rails: none to five, a number below 0 among them, entries that are no list or lack a number
    good = [3, 40]
    ops += stage([room(i, i + 1, RIL=r) for i, r in enumerate(
        ([], [good], [good, [0, -1]], [good] * 3, [good] * 4, [good] * 5, [[-1, 5], good], [good, [-2, 5], good, good],
         [good, good, [-1, -1], good], [good, good, good, [-1, 0]], [good, 5], [5], [[], good], [['x', 3], good, [1.0]],
         [good, [4]], [[4, 'x'], good], [good] * 3 + [None], ...))]) + ['tparts System']
    case(ops)

    # neighbors: both ways and one way; more than four named by one room and naming one; itself; a room not there; 0 and
    # below, which end them; 0x60 links; two rooms with one UNQ (the first is found); rooms left out between; joined again
    ops = []
    for e in ([room(0, 10, (11,)), room(1, 11, (10,)), room(2, 12, (10,), (11,))],
              [room(0, 10, *[(11 + i,) for i in range(6)])] + [room(1 + i, 11 + i) for i in range(6)],
              [room(0, 10)] + [room(1 + i, 11 + i, (10,)) for i in range(6)],
              [room(0, 10, (10,), (99,), (11,)), room(1, 11, (0,), (10,)), room(2, 12, (-1,), (10,)), room(3, 13, (0x1000A,))],
              [room(0, 10, *[(11 + i % 2,) for i in range(0x60)]), room(1, 11), room(2, 12)],
              [room(0, 0), room(1, 11, (0,)), room(2, 12, (13,)), room(3, 13), room(4, 13)],
              [room(9, 10, (11,)), room(4, 11, (10,)), room(63, 12, (10,))],
              [room(0, 10, (11,)), room(0, 12, (11,)), room(1, 11, (12,))]):
        ops += stage(e) + ['tmeet']
    case(ops)

    # entrances: every number, one twice, in rooms with no entry of their own, in none, in one past 16 bits; names
    ops = stage([entrance(i, i + 1, CLP=i % 5) for i in range(64)])
    ops += stage([entrance(3, 1, CLP=1), entrance(3, 2, CLP=2), entrance(0x10004, 3, CLP=0x10003), entrance(5, 4, CLP=-1),
                  entrance(6, 5, CLP=-0x8000), entrance(7, 6, CLP=0x8000), entrance(8, 7, CLP=63)])
    ops += stage([entrance(i, i, NME=n) for i, n in enumerate(('a', 'Name', '', 'b' * 70, None, 'a', 'c' * 300))])
    # more than 64 in one room: the 65th goes over the count (docs/fixes.md has why it can go no further)
    for last in (0, 5, 63):
        many = [entrance(i % 64, i, CLP=2) for i in range(64)] + [entrance(last, 64, CLP=2)]
        ops += stage(many) + stage(many + [entrance(9 + i, 65 + i, CLP=2) for i in range(4)])
    case(ops)
    ops = stage([entrance(63, i, CLP=2) for i in range(65 * 2 + 3)])
    # 0x200 blocks, and one more: kept in no list
    grass = [system(GRASS, i, i) for i in range(0x201)]
    ops += stage(grass[:0x200]) + stage(grass)
    # read again over a stage
    ops += stage([room(0, 1, (2,)), room(1, 2), entrance(0, 3), grass[0]]) + stage([room(0, 5), entrance(1, 6)], new=False)
    case(ops)

    # a room's change of state, with handlers for leaving one that the game's rooms do not have
    ops = stage([room(0, 1), room(1, 2)])
    for change in ('0 3 - - 5', '0 0 - - 5', '1 3 c - 5', '1 0 v 0 5', '1 1 0 c 5', '1 2 - v 5', '1 4 - 0 5', '1 3 c - 5', '0 2 n n 5'):
        ops.append('tstate ' + change)
    case(ops)
    for change, stop in (('0 3 - - 5l', 'notported@10beb4'), ('0 3 - - 3', 'notported@10beb4')):
        case(stage([room(0, 1)]) + ['tstate ' + change], stop)

    # texts of any length: past 0x40000 characters they count as empty
    ops = ['jheap 180000']
    for n in (0, 1, 3, 0x40, 0x3FFFF, 0x40000, 0x40001):
        ops.append('ttext %x %d' % (n, n & 1))
    case(ops)

    # no object, no stage
    ops = [made(System=[system(GRASS, 0, 1)]), 'jheap %x' % STAGE_HEAP]
    case(ops + ['tstage 0', 'tsystem ' + ORIGIN], 'fault@27bb44')
    case(ops + ['tstage 1', 'tsystem ' + ORIGIN], 'fault@27bb50')
    # no room for a room's tables, its exits, its names: the first room's, the last's
    for n in (0, 63):
        at = HEAP + STAGE + n * A_ROOM
        case(['jheap %x' % at, 'tstage 2'], 'fault@16ee34')
        case(['jheap %x' % (at + TABLES), 'tstage 2'], 'fault@16ee70')
        case(['jheap %x' % (at + TABLES + EXITS), 'tstage 2'], 'fault@10bee4')
    # for a block; for a name's object (it has none), and its text
    case(stage([system(GRASS, 0, 1), system(GRASS, 1, 2)], WHOLE + BLOCK), 'fault@27bc68')
    case(stage([entrance(0, 1, NME='Name')], WHOLE))
    case(stage([entrance(0, 1, NME='Name')], WHOLE + TEXT), 'fault@6891ac')
    # an entrance, a room and an entrance's room past the stage's 64, and below 0: ours stops (FIX (A)). Far enough past, the
    # original faults there itself
    def past(e, stop):
        case(stage([e], origin=ORIGIN + ' past'), stop)

    for n in (64, -1, 0x7FFF, -0x8000):
        past(entrance(n, 1), 'ours@276964')
    past(room(64, 1), 'ours@276844')
    past(room(-1, 1), 'ours@276844')
    past(room(0x7FFF, 1), 'fault@276844')
    past(room(-0x8000, 1), 'fault@276844')
    past(entrance(0, 1, CLP=64), 'ours@27be44')
    past(entrance(0, 1, CLP=0x7FFF), 'fault@27be44')
    return out


@test('stage_system', sources=startup_run.SOURCES + ME)
def stage_system(c):
    """0x00277240 and what 0x0027AE98 makes of "System" in every stage file of the player's and in made-up ones: every byte
    of the stage object, its rooms, entrances, blocks and texts, and of what each room allocates."""
    startup_run.run(c, 'stage_system', system_cases(), waive=SYSTEM_WAIVE, functions=SYSTEM_FUNCTIONS)
