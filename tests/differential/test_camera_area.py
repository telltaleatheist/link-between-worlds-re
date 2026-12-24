"""The rooms' camera areas (src/game/common/camera_area.cpp; docs/stages.md, "The rooms' camera areas"): the list at
0x00708974 (0x003947D0, 0x00394D28, 0x00394B90, 0x00394834, 0x00394BC4, 0x00394794), the box, the ring and the path an area can be, and each given
to its room (0x0016E9D4). Each against the original in Unicorn after main: every room of every stage file of the player's
dump, then made-up rooms, rails and camera files for what the player's do not reach. And the floors of a dungeon visited
last (0x004AD1F4, 0x002E0024, src/game/common/world_objects.cpp). tests/objects/camera_read.py has the operations."""
import os
import random
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import byaml_file  # noqa: E402
import startup_run  # noqa: E402
from byaml_file import Raw  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import DENORMAL, HEAP, NAN, NORMAL, NO_ROOM, ORIGIN, made, point, rail, room, stage_paths  # noqa: E402

ME = ['tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py']
ROOM_FOR_ALL = 'jheap 60000'
STAGES_A_CASE = 20
NAME = 'TestStage'
PLACE = 'cplace 8 1 ' + NAME


def setup(rooms, rails=(), place=PLACE):
    """A stage of these rooms and rails, and an empty list of areas."""
    return [made(System=list(rooms), Rails=list(rails)), ROOM_FOR_ALL, 'tstage 2', 'tsystem ' + ORIGIN, 'tnew',
            'trails ' + ORIGIN, 'cmgr', place]


def limits(entries, name=NAME, **others):
    """'cfile' giving the stage `name` these entries."""
    return 'cfile ' + byaml_file.build(dict({name: entries}, **others)).hex()


def collector():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    return out, case


# --- the list and the boxes ---

AREA_FUNCTIONS = [(0x003947D0, 92), (0x00394B90, 44), (0x00394D28, 260), (0x00394834, 816), (0x00394BC4, 356), (0x00394794, 60), (0x0016E9D4, 124),
                  (0x0055A10C, 156), (0x0055A1C0, 156), (0x0055D970, 156)]
# Dead by the functions' own code, each for the reason given:
INSIDE = 'the slots\' address, inside the object the constructor is given'
PLACES = 'the place asked for is below the count the loop took from the same word, which nothing in the loop writes'
FOUND = 'the slot has just been read through (0x00394BF4), so it is not null'
CHECKED = 'the count was just found below the most (0x00394A40, 0x00394B14, 0x00394C28) and neither is written since'
EITHER = 'with a rail or more, the loop at 0x00394C8C has set one of the two'
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread has the record made meanwhile; one thread runs here'
AREA_WAIVE = ([(0x00394D60, 'held')] +                                                                   # INSIDE
              [(0x00394BE8, 'failed'), (0x00394BEC, 'held'), (0x00394BF0, 'failed')] +                   # PLACES
              [(0x00394C10, 'failed'), (0x00394C14, 'run')] +                                            # FOUND
              [(0x00394A6C, 'held'), (0x00394B40, 'held'), (0x00394C58, 'held')] +                       # CHECKED
              [(0x00394CF8, 'held')] +                                                                   # EITHER
              [(a, 'held') for a in (0x0016EA0C, 0x0055A130, 0x0055A17C, 0x0055A1E4, 0x0055A230, 0x0055D994, 0x0055D9E0)])   # GUARD
BOX = [1.0, 2.0, 3.0, 4.0, 5.0, 6.0]


def limit(unique, *box, **parts):
    e = dict({'uniqId': unique, 'type': 0, 'AABB': list(box or BOX)}, **parts)
    return {k: v for k, v in e.items() if v is not ...}


def area_cases():
    out, case = collector()
    paths = stage_paths()
    for i in range(0, len(paths), STAGES_A_CASE):
        ops = ['jheap 40000', 'cmgr']
        for n, p in enumerate(paths[i:i + STAGES_A_CASE]):
            name = p.split('/')[-1][:-len('_stage.byaml')]
            ops += ['tfile ' + p, 'jheap 40000', 'tstage 2', 'tsystem ' + ORIGIN, 'tnew', 'trails ' + ORIGIN,
                    'cplace %x 1 %s' % (n, name), 'careas', 'cis', 'cempty']
        case(ops)

    # the file: no such stage, one that is no list, empty; entries that are no list, of another room, with no number or no
    # type, of another type, with no box; the second of two for one room; boxes back to front, of NaN, of what is too small to
    # keep, short, with what is no float, long
    ops = setup([room(i, 10 + i) for i in range(24)] + [room(24, -7)])
    for e in ([], 3, None, {'uniqId': 10}):
        ops += [limits(e), 'careas', 'cempty']
    ops += [limits([limit(10)], 'Other'), 'careas', 'cempty', 'cfile ' + byaml_file.build([1]).hex(), 'careas', 'cempty']
    ops += [limits([5, None, limit(...), limit(1.0), limit(10, type=...), limit(10, type=1.0), limit(10),
                    limit(11, type=1), limit(11), limit(12, type=2), limit(13, AABB=...), limit(13), limit(14, AABB=3),
                    limit(15, AABB=None), limit(16, AABB=[]), limit(17, 4.0, 5.0, 6.0, 1.0, 2.0, 3.0), limit(17),
                    limit(18, 1.0, 5.0, NAN, 1.0, NAN, 3.0), limit(19, DENORMAL, -0.0, 0.0, 0.0, 0.0, -0.0),
                    limit(20, 1.0, 2.0, 3.0), limit(21, 1, 'x', 3.0, None, 5.0, NAN), limit(22, *BOX + [7.0]), limit(0x10017),
                    limit(-7, type=-1), limit(-8)]), 'careas', 'cis', 'cset 3 0', 'cset 0 none', 'cset 5 5', 'cempty', 'careas',
            'cagain']
    # rows: a kind of 0x40 or more, below 0; a number past the rows
    for place in ('cplace 40 1 ' + NAME, 'cplace ff 1 ' + NAME, 'cplace 3 5 ' + NAME, 'cplace 3 ffffffff ' + NAME):
        ops += [place, 'carea 0']
    case(ops + ['cletgo', 'cmgr', 'carea 0', 'cempty', 'cempty'])

    one = setup([room(0, 10)])
    # no room: for a file's box (its place stays taken by none) and the plain one; then for the plain one alone
    small = 'jheap %x' % NO_ROOM
    case(one + [limits([limit(10)]), small, 'carea 0', 'cset 0 none', 'carea 0', 'cempty', limits([], 'Other'), 'carea 0'])
    # the list full, by the file's boxes and by the plain ones; no slot free in a list with places
    for e, at in (([limit(10)], '394a88'), ([], '394b58')):
        case(one + [limits(e)] + ['carea 0'] * 0x41, 'fault@' + at)
        case(one + [limits(e), 'carea 0', 'cslots', 'carea 0'], 'fault@' + at)
    # none of the objects it reads
    case(one + ['cplace none', 'carea 0'], 'fault@394868')
    case(one + ['cplace nomap', 'carea 0'], 'fault@582278')
    case(one + ['cplace 8 1 -', 'carea 0'], 'fault@394880')
    case(one + ['cfile none', 'carea 0'], 'fault@394898')
    # no room for the list itself; one made after another, whose end does not take the later one away
    case([small, 'cmgr'])
    case(one + ['cmgr', 'cletgo old', 'carea 0', 'cletgo'])

    # rooms with rails: a place used again for the same room, a new one else; full; no slot free
    ring, path = rail(0, point(), point(), RNG=True), rail(1, point(), point())
    ops = setup([room(0, 10, RIL=[[0, 0]]), room(1, 11, RIL=[[1, 0]]), room(2, 12), room(3, 10, RIL=[[1, 0]]),
                 room(4, 14, RIL=[[2, 0], [0, 0]])], [ring, path, rail(2, point(), point((0, 0)))])
    case(ops + ['careas', 'cis', 'careas', 'crail 3', 'crail 1', 'crail 2', 'cset 2 0', 'cset 2 1', 'cset 2 none', small, 'crail 0', 'cempty',
                'crail 1'])
    case(ops + ['carea 2', 'cmake ring 0', 'cfresh', 'cis', 'cfresh', 'cset 0 0', 'cmake path 1', 'cfresh', 'cis', 'crail 2'])
    case(ops + ['carea 2'] * 0x40 + ['crail 2', 'crail 1'], 'fault@394d1c')
    case(ops + ['carea 2'] * 0x40 + ['cuses 0 0', 'crail 0'], 'fault@394d20')
    case(ops + ['cslots', 'crail 0'], 'fault@394d1c')
    case(ops + [small, 'crail 0', 'crail 0'], 'fault@394bf8')
    for n in ('3', 'ffffffff'):   # a rail the stage has not
        case(ops + ['cuses 0 1 ' + n, 'crail 0'], 'fault@394ca8')
    return out


@test('camera_areas', sources=startup_run.SOURCES + ME)
def camera_areas(c):
    """0x00394834 and 0x0016E9D4 on every room of every stage file of the player's, with the stage's name for the camera
    file, and on made-up ones: every byte of the list, the areas and what they make."""
    startup_run.run(c, 'camera_areas', area_cases(), waive=AREA_WAIVE, functions=AREA_FUNCTIONS)


# --- the rails' areas ---

RAIL_FUNCTIONS = [(0x003A1FB0, 1096), (0x0037E190, 820), (0x0037DCFC, 376), (0x0043781C, 84), (0x0049FC64, 68),
                  (0x0049FB60, 96), (0x0049FBC4, 92)]
# Dead by the functions' own code, each for the reason given (PLACES as above):
SAME = 'the same rail, number and points as in the first loop, which has already read through them (0x003A204C, 0x0037E22C, 0x0037E244)'
RAIL_WAIVE = ([(a, 'failed') for a in (0x003A20BC, 0x003A20C0, 0x003A20C4)] + [(0x003A20C8, 'held')] +
              [(0x0037E344, 'held'), (0x0037E348, 'held'), (0x0037E364, 'failed'), (0x0037E368, 'failed'),
               (0x0037E36C, 'failed'), (0x0037E370, 'held')] +                                           # SAME
              [(a, 'failed') for a in (0x003A2118, 0x003A211C, 0x003A2158, 0x003A215C, 0x003A2160, 0x003A21FC, 0x003A2200,
                                       0x003A220C, 0x003A2210, 0x003A2214, 0x003A2268, 0x003A226C, 0x003A2270, 0x003A2300,
                                       0x003A2304, 0x003A230C, 0x003A2314, 0x003A2318, 0x003A2320, 0x0037E254, 0x0037E264,
                                       0x0037E278, 0x0037E280, 0x0037E388, 0x0037E394, 0x0037E3E0, 0x0037E3E8, 0x0037E404,
                                       0x0037E40C, 0x0037DD20, 0x0037DD24, 0x0037DE48, 0x0037DE54, 0x0043783C, 0x00437844)] +
              [(a, 'held') for a in (0x003A2164, 0x003A2218, 0x003A2274, 0x003A2280, 0x003A2284, 0x003A2308, 0x003A2324,
                                     0x0037E258, 0x0037E284, 0x0037E38C, 0x0037E3E4, 0x0037E408, 0x0037DD28, 0x0037DE4C,
                                     0x00437848)])                                                       # PLACES


def at(x, y, z, *links):
    return point(*links, SRT=[1.0, 1.0, 1.0, 0.0, 0.0, 0.0, x, y, z])


def shape(number, *places, **parts):
    """A closed rail through these places (x, z), each at its own height."""
    return rail(number, *[at(p[0], 0.25 * i, p[1]) for i, p in enumerate(places)], RNG=True, **parts)


def uses(*numbers):
    return [[n, 0] for n in numbers]


SQUARE = [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)]
NOTCHED = [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (6.0, 10.0), (6.0, 4.0), (4.0, 4.0), (4.0, 10.0), (0.0, 10.0)]
STAR = [(0.0, -9.0), (2.0, -2.0), (9.0, 0.0), (2.0, 2.0), (0.0, 9.0), (-2.0, 2.0), (-9.0, 0.0), (-2.0, -2.0)]


def make_all(rooms, rails):
    return setup(rooms, rails) + ['careas', 'cis']


def drawn_tree(rng, count):
    """Open rails whose points go on to points of later rails, so none comes back."""
    rails = []
    sizes = [rng.randrange(1, 5) for _ in range(count)]
    for r in range(count):
        points = []
        for _ in range(sizes[r]):
            links = []
            for _ in range(rng.choice((0, 0, 1, 1, 2))):
                if r + 1 < count:
                    to = rng.randrange(r + 1, count)
                    links.append((to, rng.randrange(sizes[to])))
            points.append(at(*[rng.choice((0.0, rng.uniform(-50, 50))) for _ in range(3)], *links))
        rails.append(rail(r, *points))
    return rails


def rail_area_cases():
    out, case = collector()
    # rings: both ways round, with corners that turn back, of one point, two, three; two and more in a room, and the same
    # twice; with an empty rail before, between and after
    shapes = [SQUARE, SQUARE[::-1], NOTCHED, NOTCHED[::-1], STAR, STAR[::-1], SQUARE[:1], SQUARE[:2], SQUARE[:3], SQUARE[:3][::-1],
              [(0.0, 0.0), (5.0, 0.0), (10.0, 0.0), (5.0, 0.0)], [(1.0, 1.0)] * 4, SQUARE[:2] + SQUARE[1:]]
    rails = [shape(i, *s) for i, s in enumerate(shapes)] + [rail(len(shapes), RNG=True)]
    empty = len(shapes)
    sets = [(i,) for i in range(len(shapes))] + [(0, 1), (1, 0), (0, 0, 0, 0), (2, 5, 1), (1, 3, 5, 9), (3, 0), (empty, 0), (0, empty),
                                                 (1, empty, 2), (empty, empty, 1), (1, empty), (empty, 3, empty, 4), (5, 4), (4, 5)]
    case(make_all([room(i, 10 + i, RIL=uses(*s)) for i, s in enumerate(sets)], rails))
    # places that are NaN, infinite, great, too small to keep; edges of no length, straight up; what rounds
    inf = float('inf')
    odd = [[at(0.0, 0.0, 0.0), at(0.0, 5.0, 0.0), at(3.0, 5.0, 0.0)], [at(NAN, 0.0, 0.0), at(1.0, 2.0, 3.0), at(4.0, 5.0, 7.0)],
           [at(0.0, NAN, 0.0), at(1.0, 2.0, 3.0), at(4.0, 5.0, 7.0)], [at(inf, 0.0, 0.0), at(1.0, 2.0, 3.0), at(4.0, inf, 7.0)],
           [at(3e38, 0.0, -3e38), at(-3e38, 1.0, 3e38), at(1e20, 0.0, 1e20)], [at(DENORMAL, 0.0, 1e-20), at(2e-20, 0.0, 0.0), at(0.0, 0.0, 1e-38)],
           [at(0.1, 7.3, 0.7), at(1000.3, 2.9, -33.33), at(-7.7, 1.1, 1e-3), at(16777217.0, 0.3, 5.5)]]
    case(make_all([room(i, 10 + i, RIL=uses(i)) for i in range(len(odd))], [rail(i, *p, RNG=True) for i, p in enumerate(odd)]))
    rng = random.Random(323)
    ops = []
    for _ in range(12):
        rings = [shape(i, *[(rng.uniform(-90, 90), rng.uniform(-90, 90)) for _ in range(rng.randrange(1, 9))]) for i in range(8)]
        ops += make_all([room(i, 10 + i, RIL=uses(*[rng.randrange(8) for _ in range(rng.randrange(1, 5))])) for i in range(16)], rings)
    case(ops)
    # an open rail beside a ring: its last point has none after it, unless it goes on to the ring
    case(make_all([room(0, 10, RIL=uses(0, 1))], [shape(0, *SQUARE), rail(1, at(1.0, 0.0, 1.0), at(2.0, 0.0, 2.0))]), 'fault@115c70')
    case(make_all([room(0, 10, RIL=uses(0, 1)), room(1, 11, RIL=uses(1, 0))],
                  [shape(0, *SQUARE), rail(1, at(1.0, 0.0, 1.0), at(2.0, 0.0, 2.0, (0, 0)))]))
    # rings of nothing: all of them empty, no room for the edges, points given back
    nothing = setup([room(0, 10, RIL=uses(0)), room(1, 11, RIL=uses(0, 1)), room(2, 12)], [rail(0, RNG=True), shape(1, *SQUARE)])
    case(nothing + ['carea 0'], 'fault@3a237c')
    case(nothing + ['jheap %x' % (HEAP + 0x3C + 8), 'carea 1'], 'fault@3a237c')
    case(nothing + ['cuses 0 1 1', 'jheap %x' % (HEAP + 0x3C + 8), 'carea 0'], 'fault@3a2124')
    case(nothing + ['tcount 0 2', 'carea 0'], 'fault@3a2170')
    # with no rails at all, which only the list's own check keeps from it
    case(nothing + ['carea 2', 'cmake ring 2', 'cmake path 2'])
    case(nothing + ['carea 2', 'cuses 2 1 9', 'cmake ring 2'], 'fault@3a204c')

    # paths: one stretch, more; several rails, the same twice; branches; a point with none after it
    straight = [rail(0, at(0.0, 0.0, 0.0), at(5.0, 1.0, 0.0), at(5.0, 2.0, 5.0), at(9.0, 3.0, 5.0)), rail(1, at(1.0, 1.0, 1.0), at(4.0, 1.0, 1.0)),
                rail(2, at(7.0, 0.0, 7.0))]
    case(make_all([room(i, 10 + i, RIL=uses(*s)) for i, s in enumerate(((0,), (1,), (2,), (0, 1), (1, 0), (0, 0), (2, 2, 1), (0, 1, 2, 1)))],
                  straight))
    # branches: three ways on from the first point, from the middle; two ways that meet again; ways of one place; NaN
    fork = [rail(0, at(0.0, 0.0, 0.0, (1, 0), (2, 0)), at(5.0, 0.0, 0.0), at(9.0, 0.0, 0.0)), rail(1, at(0.0, 0.0, 5.0), at(0.0, 0.0, 9.0)),
            rail(2, at(-5.0, 0.0, 0.0), at(-9.0, 0.0, 0.0, (1, 1))), rail(3, at(1.0, 0.0, 1.0), at(2.0, 0.0, 2.0, (0, 0), (2, 0)), at(3.0, 0.0, 3.0)),
            rail(4, at(4.0, 4.0, 4.0), at(4.0, 9.0, 4.0), at(NAN, 0.0, 0.0), at(1e-30, 0.0, inf), at(3e38, 0.0, -3e38), at(-3e38, 0.0, 1.0))]
    case(make_all([room(i, 10 + i, RIL=uses(*s)) for i, s in enumerate(((0,), (1,), (2,), (3,), (4,), (0, 1, 2, 3), (3, 0), (2, 1, 0), (1, 3)))], fork))
    ops = []
    for _ in range(16):
        ops += make_all([room(i, 10 + i, RIL=uses(*[rng.randrange(5) for _ in range(rng.randrange(1, 5))])) for i in range(8)], drawn_tree(rng, 5))
    case(ops)
    # three and four ways on from a point, which no file gives: links changed and joined once more
    ways = [rail(0, at(0.0, 0.0, 0.0, (1, 0)), at(5.0, 0.0, 0.0, (2, 0))), rail(1, at(0.0, 0.0, 5.0)), rail(2, at(-5.0, 0.0, 0.0)), rail(3, at(1.0, 0.0, 1.0))]
    for more in ((), ('tlink l 0 0 2 3 0', 'tjoin')):
        case(setup([room(0, 10, RIL=uses(0))], ways) + ['tlink l 0 0 1 2 0', 'tjoin'] + list(more) + ['careas'])
    # the tree's nodes, moved every way that leaves a tree
    ops = []
    for _ in range(60):
        parent, moves = {}, []
        for _ in range(40):
            how, i, k = rng.choice('dccsss'), rng.randrange(16), rng.randrange(16)
            if how == 'd':
                parent[i] = None
                moves.append('d%x' % i)
                continue
            up = i
            while up is not None and up != k:
                up = parent.get(up)
            if up == k:
                continue
            parent[k] = i if how == 'c' else parent.get(i)
            moves.append('%s%x%x' % (how, i, k))
        ops.append('cnodes ' + ' '.join(moves))
    case(ops)
    # a path that comes back to itself never ends: a point to itself, the last to the first, through another rail
    for loop in ([rail(0, at(0.0, 0.0, 0.0), at(1.0, 0.0, 0.0, (0, 1)))], [rail(0, at(0.0, 0.0, 0.0), at(1.0, 0.0, 0.0, (0, 0)))],
                 [rail(0, at(0.0, 0.0, 0.0), at(1.0, 0.0, 0.0, (1, 0))), rail(1, at(2.0, 0.0, 0.0), at(3.0, 0.0, 0.0, (0, 1)))]):
        case(make_all([room(0, 10, RIL=uses(0))], loop), 'fault@43781c')
    # a rail with no points; a point after one that is none
    paths = setup([room(0, 10, RIL=uses(0)), room(1, 11, RIL=uses(1)), room(2, 12)], [rail(0), dict(straight[0], UNQ=1)])
    case(paths + ['carea 0'], 'fault@37e244')
    case(paths + ['tcount 0 2', 'carea 0'], 'fault@37e244')
    case(paths + ['cnext 1 0 0', 'carea 1'], 'fault@37e268')
    case(paths + ['cnext 1 1 0', 'carea 1'], 'fault@437824')
    case(paths + ['cnext 1 2 0', 'carea 1'], 'fault@437824')
    case(paths + ['carea 2', 'cuses 2 1 9', 'cmake path 2'], 'fault@37e22c')
    # no room for its lists (each stretch is then made and kept in none), nor for a stretch
    case(paths + ['jheap %x' % (HEAP + 0x54 + 8), 'carea 1'], 'fault@37ddac')
    long = setup([room(0, 10, RIL=uses(0))], [rail(0, *[at(float(i), 0.0, 1.0) for i in range(40)])])
    case(long + ['jheap %x' % (HEAP + 0x54 + 0x14 + 0x5C + 8), 'carea 0'], 'fault@37ddac')
    return out


@test('camera_rails', sources=startup_run.SOURCES + ME)
def camera_rails(c):
    """0x003A1FB0 and 0x0037E190, the rings and paths, on made-up rails: every byte of what they make."""
    startup_run.run(c, 'camera_rails', rail_area_cases(), waive=RAIL_WAIVE, functions=RAIL_FUNCTIONS)


# --- the camera held ---

HOLD_FUNCTIONS = [(0x0029FAA4, 4), (0x0037DC1C, 220), (0x0029FAA8, 12), (0x0037E16C, 28), (0x0037DE88, 712), (0x003A16D0, 28),
                  (0x003A11D0, 1272), (0x003A16F0, 2232), (0x0042CF00, 352), (0x005230BC, 36), (0x005230E0, 44), (0x00581DF8, 88),
                  (0x005820C8, 92), (0x0016E87C, 28)]
# Dead by the functions' own code (PLACES and GUARD as above), each for the reason given:
NEARER = 'the distance is not above the least (0x0037DF18), so their difference is not below 0'
A_ROOM = 'a room inside a stage object that is not null (0x00581E10, 0x005820E4)'
LENGTH = 'the root is not below 0; it is a NaN only when a number of the move or the normal is one or two of their products pass the greatest float, and then the first sum (0x003A1D00) is not 0'
RATE = 'this far the first sum is 0 (above it goes at 0x003A1C4C, below at 0x003A1D44) and the root is above 0 (0x003A1D2C)'
SQUARE_OF = 'a sum of squares, a NaN only when what 0x003A1CB4 has found below 0 is one'
HOLD_DEAD = ([(a, 'failed') for a in (0x0037DEF4, 0x0037DF00, 0x0037DF7C, 0x0037DF84, 0x003A1824, 0x003A1828, 0x003A182C, 0x003A18C4, 0x003A18C8)] +
             [(a, 'held') for a in (0x0037DEF8, 0x0037DF80, 0x003A1274, 0x003A1278, 0x003A1830)] +         # PLACES
             [(a, 'held') for a in (0x003A1204, 0x003A1740)] +                                             # GUARD
             [(0x0037DF2C, 'held')] +                                                                      # NEARER
             [(a, 'held') for a in (0x00581E38, 0x0058210C)] +                                             # A_ROOM
             [(0x003A1D50, 'held'), (0x003A1E0C, 'failed')] +                                              # LENGTH
             [(a, 'run') for first, last in ((0x003A1D88, 0x003A1DBC), (0x003A1E10, 0x003A1E20)) for a in range(first, last + 4, 4)] +   # LENGTH
             [(0x003A1D5C, 'failed')] + [(a, 'run') for a in range(0x003A1D60, 0x003A1D74, 4)] +           # RATE
             [(0x003A1ED4, 'held')])                                                                       # SQUARE_OF
INF = float('inf')


def w(*values):
    """Their bits: floats, or words as they are."""
    return ' '.join('%x' % (v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]) for v in values)


def hold(place, followed=(0.0, 0.0, 0.0), push=(0.0, 0.0, 0.0)):
    return 'chold ' + w(*push, *place, *followed)


def move(to, start, followed=(0.0, 0.0, 0.0), push=(9.0, 9.0, 9.0)):
    return 'cmove ' + w(*push, *to, *followed, *start)


def wide(reach, *place):
    """A rail's point that keeps the camera `reach` away."""
    return point(SRT=[1.0, 1.0, 1.0, 0.0, 0.0, 0.0] + list(place), ARG=[0, 0, 0, 0, reach, 0.0])


def fence(number, reach, *places):
    return rail(number, *[wide(reach, p[0], 0.0, p[1]) for p in places], RNG=True)


HOLD_ORIGIN = ' '.join(['0'] * 3)


def held(rooms, rails=(), files=()):
    """A stage at 0 whose rooms have their areas."""
    return [o.replace(ORIGIN, HOLD_ORIGIN) for o in setup(rooms, rails)] + list(files) + ['careas']


def hold_cases():
    out, case = collector()
    # every room of the player's: the camera led about its own walls
    paths = stage_paths()
    for i in range(0, len(paths), STAGES_A_CASE):
        ops = ['jheap 40000', 'cmgr']
        for n, p in enumerate(paths[i:i + STAGES_A_CASE]):
            name = p.split('/')[-1][:-len('_stage.byaml')]
            ops += ['tfile ' + p, 'jheap 40000', 'tstage 2', 'tsystem ' + ORIGIN, 'tnew', 'trails ' + ORIGIN,
                    'cplace %x 1 %s' % (n, name), 'careas', 'cwander %x' % (i + n), 'cempty']
        case(ops)
    # a box: inside it, on each side, a step past it, at a corner, NaN, infinite; the push added to what was there
    box = held([room(0, 10)], files=[limits([limit(10, -4.0, -1.0, -3.0, 4.0, 1.0, 3.0)])]) + ['cnow 0 1']
    past = lambda v: struct.unpack('<f', struct.pack('<I', struct.unpack('<I', struct.pack('<f', v))[0] + 1))[0]
    xs, zs = (0.0, 4.0, past(4.0), 5.5, -4.0, past(-4.0), -9.0, 0x7FC00000, INF, -INF), (0.0, 3.0, past(3.0), 7.25, -3.0, past(-3.0), -8.0, 0x7FC00000)
    case(box + ['tmid 0 0 0 0'] + [hold((x, 50.0, z), push=(1.0, 2.0, 3.0)) for x in xs for z in zs] +
         [move((x, 0.0, z), (0.0, 0.0, 0.0)) for x in xs for z in zs] + ['cback 0'])
    # who is asked: no room, none past the last, the byte clear, a room with no area, no stage
    case(box + ['cnow ffff 1', hold((9.0, 0.0, 9.0)), move((9.0, 0.0, 9.0), (0.0, 0.0, 0.0)), 'cnow 0 0', hold((9.0, 0.0, 9.0)),
                move((9.0, 0.0, 9.0), (0.0, 0.0, 0.0)), 'cnow 0 ff', hold((9.0, 0.0, 9.0)), 'cset 0 none', hold((9.0, 0.0, 9.0)),
                move((9.0, 0.0, 9.0), (0.0, 0.0, 0.0)), 'cback 0', 'cstage', hold((9.0, 0.0, 9.0)), move((9.0, 0.0, 9.0), (0.0, 0.0, 0.0))])
    case(box + ['cbare 0', hold((9.0, 0.0, 9.0))], 'fault@115c74')
    # rings, both ways round: on a grid over their walls and round their corners, going on from place to place and from none
    shapes = [SQUARE, NOTCHED, STAR]
    rails = [fence(2 * i + k, 2.0, *(s[::-1] if k else s)) for i, s in enumerate(shapes) for k in (0, 1)]
    rings = held([room(i, 10 + i, RIL=uses(i)) for i in range(len(rails))], rails)
    grid = [-10.0, -9.05, -2.5, -1.95, -0.1, -0.05, 0.0, 0.05, 0.1, 1.0, 3.9, 5.0, 7.0, 9.95, 10.0, 10.05, 11.4, 12.5]
    for i in range(len(rails)):
        for turn in (0, 1):
            places = [(x, 1.0, z) for x in grid for z in grid]
            shuffled = places[:]
            random.Random(i).shuffle(shuffled)
            ops = rings + ['cnow %x 1' % i, 'cturn %x %x' % (i, turn)]
            ops += [o for p in places for o in (hold(p), 'cback %x' % i)] + [hold(p) for p in places + shuffled]
            ops += [move(a, b) for a, b in zip(shuffled, shuffled[1:] + shuffled[:1])]
            ops += [move((a[0] + d, a[1], a[2] + e), a) for a in shuffled[:60] for d, e in ((0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (-1.5, 0.0), (0.0, -1.5), (3.0, 2.0))]
            case(ops)
    # places of NaN, infinite and great; edges of no length; reaches of nothing, below 0, NaN
    odd = [fence(0, NAN, *SQUARE), fence(1, 0.0, *SQUARE), fence(2, -1.0, *SQUARE), fence(3, INF, *SQUARE), fence(4, 2.0, *SQUARE[:1]),
           fence(5, 2.0, *[(1.0, 1.0)] * 3), fence(6, 2.0, (3e38, 0.0), (0.0, 3e38), (-3e38, -3e38)), fence(7, 2.0, (0.0, 0.0), (0.0, NAN), (4.0, 4.0))]
    ops = held([room(i, 10 + i, RIL=uses(i)) for i in range(len(odd))], odd)
    strange = [(0x7FC00000, 0.0, 0.0), (0.0, 0x7FC00000, 5.0), (INF, 0.0, 0.0), (5.0, 0.0, -INF), (3e38, 0.0, -3e38), (5.0, 0.0, -0.5), (0.0, 0.0, 0.0),
               (1e-39, 0.0, -1e-39)]
    for i in range(len(odd)):
        for turn in (0, 1):
            ops += ['cnow %x 1' % i, 'cturn %x %x' % (i, turn)] + [hold(p) for p in strange * 2] + [move(a, b) for a in strange for b in strange]
    case(ops)
    # a ring of no edges, for a room with no rails
    case(held([room(0, 10)]) + ['cmake ring 0', 'cset 0 0', 'cnow 0 1'] +
         [o for t in (0, 1) for o in ('cturn 0 %x' % t, hold((1.0, 2.0, 3.0), push=(4.0, 5.0, 6.0)), move((1.0, 2.0, 3.0), (3.0, 2.0, 0.0)))])
    # normals that are not flat, which no rail gives: pushes up and down
    for turn in (0, 1):
        ops = rings + ['cnow 0 1', 'cturn 0 %x' % turn] + ['cnormal 0 %x ' % k + w(*n) for k, n in enumerate(((0.0, 0.6, 0.8), (-0.8, -0.6, 0.0), (0.0, 0.8, -0.6)))]
        places = [(x, y, z) for x in (-1.0, 0.05, 5.0, 9.9, 11.0) for y in (-1.5, 0.0, 1.5) for z in (-1.0, 0.0, 0.05, 5.0, 9.9, 11.0)]
        case(ops + [hold(p) for p in places + places[::-1]] + [move(a, b) for a, b in zip(places, places[7:])])
    # and an edge crossed from far on its outer side, pushed back down and up: each edge of the square, both ways round
    ops = rings
    for i in (0, 1):
        ops = ops + ['cnow %x 1' % i, 'cturn %x 1' % i]
        for ny in (-0.6, 0.6):
            for k, (x, z) in enumerate(((0.0, 1.0), (1.0, 0.0), (0.0, -1.0), (-1.0, 0.0))):
                for sign in (0.8, -0.8):
                    ops += ['cnormal %x %x ' % (i, e) + w(x * sign, ny, z * sign) for e in range(4)]
                    for y in (-4.0, -1.0, 0.0, 1.0, 4.0):
                        for off in (-1.5, -0.5, 10.5, 11.5, 13.0):
                            for px, pz in ((off, 5.0), (5.0, off)):
                                ops += ['cback %x' % i, hold((40.0 * (px - 5.0) + 5.0, y, 40.0 * (pz - 5.0) + 5.0)), hold((px, y, pz))]
    case(ops)
    # so far off that no ray comes to an edge: the last one met counts again
    far = [(5.0, 0.0, 20000.0), (20000.0, 0.0, 5.0), (-20000.0, 0.0, -20000.0), (5.0, 0.0, -7000.0), (5.0, 0.0, 5.0), (5.0, 0.0, -1.0), (12.0, 0.0, 5.0)]
    case(rings + [o for i in (0, 1) for t in (0, 1) for o in ['cnow %x 1' % i, 'cturn %x %x' % (i, t)] +
                  [move((a[0] + d, 0.0, a[2] + e), a) for a in far for d, e in ((1.0, 0.0), (0.0, 1.0), (-1.0, 0.0), (0.0, -1.0), (1.0, 1.0))] +
                  [move(a, b) for a in far for b in far]])
    # a ray and a plane: met in front, behind, too far, along it, on it, NaN; with nowhere to put it
    planes = [(0.0, 0.0, 1.0, 5.0), (0.0, 0.0, 1.0, -5.0), (0.6, 0.0, 0.8, 1.0), (0.0, 0.0, 0.0, 1.0), (0x7FC00000, 0.0, 1.0, 1.0)]
    starts = [(1.0, 2.0, 3.0), (0.0, 0.0, 5.0), (0.0, 0.0, -9.0), (0.0, 0x7FC00000, 0.0)]
    ways = [(0.0, 0.0, 1.0), (0.0, 0.0, -1.0), (1.0, 0.0, 0.0), (0.5, 0.25, 1e-8), (0.0, 0.0, 0.0), (0.0, 0.0, 0x7FC00000)]
    case(['cray ' + w(*p, *s, *d, m) + n for p in planes for s in starts for d in ways for m in (10.0, 2.0) for n in ('', ' 0')])
    # paths: one stretch, a bend, a branch, two as near as each other; slack of each kind; near, far, and from none
    lines = [[wide(1.0, 0.0, 0.0, 0.0), wide(3.0, 10.0, 0.0, 0.0), wide(0.0, 10.0, 0.0, 10.0)], [wide(NAN, 0.0, 0.0, 0.0), wide(1.0, 5.0, 0.0, 0.0)],
             [wide(-2.0, 0.0, 0.0, 0.0), wide(-2.0, 0.0, 0.0, 9.0)], [wide(0.5, 0.0, 0.0, 0.0), wide(0.5, 8.0, 0.0, 0.0), wide(0.5, 0.0, 0.0, 0.0), wide(0.5, 8.0, 0.0, 8.0)],
             [wide(0.5, 0.0, 0.0, 0.0), wide(0.5, 4.0, 0.0, 0.0), wide(0.5, 4.0, 0.0, 0.0), wide(0.5, 8.0, 0.0, 0.0)],
             [wide(0.5, 0.0, 0.0, 0.0), wide(0.5, 8.0, 0.0, 0.0), wide(0.5, 2.0, 0.0, 0.0)]]
    ops = held([room(i, 10 + i, RIL=uses(i)) for i in range(len(lines))], [rail(i, *p) for i, p in enumerate(lines)])
    for i in range(len(lines)):
        ops.append('cnow %x 1' % i)
        for f in ((0.0, 0.0, 0.0), (5.0, 9.0, 0.02), (10.0, 0.0, 5.0), (4.0, 0.0, 4.0), (7.9, 0.0, 0.0), (30.0, 0.0, -20.0)):
            for p in ((0.0, 0.0, 0.0), (5.0, 3.0, 0.5), (5.0, 3.0, 2.0), (5.0, 3.0, -12.0), (40.0, 0.0, 40.0), (0x7FC00000, 0.0, 1.0)):
                ops += [hold(p, f), hold(p, f), move(p, p, f)]
            ops.append('cback %x' % i)
    case(ops + ['cwalk %x %x 60' % (i, 77 + i) for i in range(len(lines))])
    one = held([room(0, 10, RIL=uses(0))], [rail(0, *lines[0])]) + ['cnow 0 1']
    case(one + [hold((0.0, 0.0, 0.0), (0x7FC00000, 0.0, 0.0))], 'fault@49eedc')
    case(held([room(0, 10, RIL=uses(0))], [rail(0, wide(1.0, 0.0, 0.0, 0.0))]) + ['cnow 0 1', hold((0.0, 0.0, 0.0))], 'fault@49eedc')
    return out


@test('camera_hold', sources=startup_run.SOURCES + ME)
def camera_hold(c):
    """0x00581DF8 and 0x005820C8: a camera held in the area of the room Link is in, for every room of the player's and for made-up
    boxes, rings and paths; what is pushed and what each area remembers."""
    startup_run.run(c, 'camera_hold', hold_cases(), dead=HOLD_DEAD, functions=HOLD_FUNCTIONS)


# --- the floors visited ---

FLOOR_FUNCTIONS = [(0x002E0024, 60), (0x004ACBA0, 92), (0x004AD1F4, 864)]
# Dead by 0x004AD1F4's own code: 0x004AD450 compares a register with itself, so 0x004AD458 never goes round the loop, and the
# word 0x004AD464 tests is 1 (0x004AD26C), written nowhere else.
FLOOR_DEAD = [(0x004AD458, 'held'), (0x004AD468, 'held'),
              # a floor is dropped only with two or more in the ring (0x004AD470), and forgetting it does not write the ring
              (0x004AD4A0, 'held')]


def seen(most, first, count, *values):
    return 'cseen ' + ' '.join('%x' % (v & 0xFFFFFFFF) for v in (most, first, count) + values)


@test('dungeon_floors', sources=startup_run.SOURCES + ME)
def dungeon_floors(c):
    """0x002E0024, 0x004AD1F4 and 0x004ACBA0: a floor's place, the ring of the floors visited last, and what is forgotten of
    the one that drops out of it or is left."""
    out, case = collector()
    ops = ['cplace 8 1 -']
    for a in (0, 1, -1, 3, -4, 0x7FFF, -0x8000):
        for b in (0, 1, -1, -0x8000, 0x7FFF):
            ops += ['cfloor %x %x %x' % (a & 0xFFFF, b & 0xFFFF, v) for v in (0, 1, 0xFFFFFFFF, 0x80000000)]
    case(ops)
    # floors come to, one after another, that never drop one; every place the ring can start at
    ops = ['cplace 8 1 -']
    for most in (3, 2, 4, 1, 8):
        for first in range(most):
            for walk in ((1, 1, 1), (2, 5), (0, 0, 0, 0), (-1, -5, 0), (10, 11, 0x7FFFFFFF, 9 + 1)):
                ops.append(seen(most, first, 0))
                ops += ['cvisit %x 0' % (v & 0xFFFFFFFF) for v in walk]
            for held in ((1, 2), (2, 1), (1, 1), (2, 2), (3, 1), (1, 3)):
                values = [0] * most
                for i, v in enumerate(held[:most]):
                    values[(first + i) % most] = v
                for again in set(held[:most]):
                    ops += [seen(most, first, len(held[:most]), *values), 'cvisit %x 0' % again, 'cvisit %x 0' % again]
            if most >= 3:
                for again in (1, 2, 3):
                    values = [0] * most
                    for i, v in enumerate((1, 2, 3)):
                        values[(first + i) % most] = v
                    ops += [seen(most, first, 3, *values), 'cvisit %x 0' % again, 'cvisit %x 0' % again]
    # a ring of no places, and one that says it holds more than it can, or fewer than none
    for ring in ((0, 0, 0), (-1, 0, 0), (0, 0, 1, 4, 4), (1, 0, 2, 4, 4, 4), (1, 0, 3, 4, 5, 4, 4), (-1, 3, -1, 4, 4, 4, 4, 4),
                 (3, 3, -1, 4, 4, 4, 4, 4), (0, 3, -2, 4, 4, 4, 4, 4), (0, 0, 2, 4, 4), (1, 0, 3, 5, 4, 4), (2, 0, 3, 5, 4, 4),
                 (3, 3, 0), (3, 3, 2, 4, 5), (3, 5, 2, 5, 5, 4, 5)):
        ops += [seen(*ring), 'cvisit 4 0']
    ops += [seen(3, 0, 1, 5), 'cvisit 0 1']   # what is remembered of the floor 0 stays
    case(ops)
    # a floor left: in each list the floor's place forgotten, the first place when the list has none such, the last one and
    # the one past it; lists of one, of none, and no list at all
    ops = ['cplace 8 1 -']
    for a, b in ((0, 0), (2, 3), (1, 0xFFFF), (3, 0)):
        ops.append('cfloor %x %x 0' % (a, b))
        for floor in (1, 2, 3, 4, 7, 8, 0xFFFFFFFF, 0x7FFFFFFF):
            ops += ['cflags 8 3 4 1 0', 'cvisit %x 1' % floor]
    ops += ['cflags', 'cvisit 3 1', 'cflags 8', 'cvisit 0 1']
    # the oldest floor dropped from the ring: what is forgotten is its floor, not its place
    for ring in ((3, 1, 2, 0, 5, 6), (3, 3, 2, 5, 6), (3, 0, 2, 1, 2), (2, 1, 2, 7, 3), (8, 6, 3, 2, 3, 0, 0, 0, 0, 0, 1)):
        ops += ['cflags 8 6 5 1 0', seen(*ring), 'cvisit 4 0', 'cflags', seen(*ring), 'cvisit 4 0']
    case(ops)
    for lists, at in (('n', 0x4ACBD0), ('8 n', 0x4ACBD0), ('z0', 0x4ACBE4), ('z8', 0x4ACBE4)):
        case(['cplace 8 1 -', 'cfloor 1 1 0', 'cflags ' + lists, 'cvisit 3 1'], 'fault@%x' % at)
    startup_run.run(c, 'dungeon_floors', out, waive=FLOOR_DEAD, functions=FLOOR_FUNCTIONS)
