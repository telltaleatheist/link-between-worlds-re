"""Which faces of a collision file are near a place (src/game/collision/file_tree.cpp; docs/collision.md, "Down the tree"), against the
original in Unicorn: the faces of the cube a point is in, of a whole cube, of the part of one a box covers and of all a box reaches, told to
a visitor and gathered; in every collision file the player has, and in made-up trees, with numbers that do not compare, and files whose
words lead out of them."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import kcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_collision_tree.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
BOOT = ['run', 'rtask 500000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef', 'col on', 'jheap 200000',
        'col mgr', 'col still Actor/NotThere.kcl']
# The functions without the words that stand between their instructions.
FUNCTIONS = [(0x0042E990, 0x4A8), (0x0042EE44, 0x16C), (0x0043081C, 0x3C8), (0x00430BF0, 0xBE4), (0x004317D4, 0x380), (0x00431B60, 0x3C8)]
BOX = [(0x0042EFB0, 0x3E4), (0x0042F3A0, 0xF18)]
SPECIAL = [0x00000000, 0x80000000, 0x7FC00000, 0xFFC00001, 0x7F800000, 0xFF800000, 0x00000001, 0x80000001, 0x7F7FFFFF, 0xFF7FFFFF, 0x4F000000, 0xCF000000]
NAN, LARGEST, ALL = 0x7FC00000, 0x7F7FFFFF, 0xFFFFFFFF
GATHER, SEVERAL, KEEP, ENOUGH = 1, 2, 4, 8
ONE, MANY, TELL = GATHER, GATHER | SEVERAL, 0


def bits(*v):
    return ['%x' % kcl_file.bits(x) for x in v]


def ask(way, how, groups):
    return 'col ask %s 0 %x ' % (way, how) + ' '.join(w for g in groups for w in g)


def given(data):
    return ['col read ' + data.hex(), 'col file 0 r']


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a):
    n = math.sqrt(dot(a, a)) or 1.0
    return [x / n for x in a]


def face_of(a, b, c):
    """A triangle's height, and its direction and its sides', away from it."""
    n = unit(cross(sub(b, a), sub(c, a)))
    away = lambda p, q, other: (lambda s: s if dot(sub(other, p), s) <= 0 else [-x for x in s])(unit(cross(sub(q, p), n)))
    last = away(b, c, a)
    return dot(sub(b, a), last), n, away(a, c, b), away(a, b, c), last


class Made:
    """A made-up file: triangles drawn in cubes, each cube's list drawn from all of them."""

    def __init__(self, r, faces, special=0.0, size=4, many=(1, 0, 1), deepest=3, longest=12):
        self.r, self.size, self.many = r, size, many
        self.start = [float(r.randint(-40, 40)) + r.choice((0.0, 0.5)) for _ in range(3)]
        spoil = lambda row: [r.choice(SPECIAL) if r.random() < special else x for x in row]
        corners, normals, rows = [], [], []
        for _ in range(faces):
            a = self.inside()
            b, c = ([x + r.uniform(-6, 6) for x in a] for _ in range(2))
            height, *ways = face_of(a, b, c)
            kind = r.choice((0, 0, 0, 1, 5, 0x1F, 0x8000, 0x9000, 0x8003, 0x9001, 0xB000, 0xA000, 0x1000, 0x4000, r.randrange(0x10000)))
            rows.append((spoil([height])[0], len(corners), *range(len(normals), len(normals) + 4), kind))
            corners.append(spoil(a))
            normals += [spoil(w) for w in ways]
        self.corners = corners
        lists = [[r.randint(1, faces) for _ in range(r.choice((0, 1, 2, r.randint(0, longest))))] for _ in range(24)]
        draw = lambda deep: r.randrange(len(lists)) if deep == 0 or r.random() < 0.6 else [draw(deep - 1) for _ in range(8)]
        self.roots = 1 << sum(many)
        self.data = kcl_file.build(corners, normals, rows, cells=kcl_file.cells([draw(deepest) for _ in range(self.roots)], lists),
                                   cubes=kcl_file.cubes_of(self.start, size, many))

    def inside(self):
        return [s + self.r.uniform(0, 1 << self.size + n) for s, n in zip(self.start, self.many)]

    def place(self, special=0.0):
        """Near a corner of a face, anywhere, on the edge of a cube, or outside."""
        r = self.r
        k = r.random()
        if k < 0.6:
            v = [x + r.uniform(-1.5, 1.5) if isinstance(x, float) else x for x in r.choice(self.corners)]
        elif k < 0.75:
            v = self.inside()
        else:
            v = [s + r.choice((0, 1, 2, 4, 1 << self.size, 1 << self.size + n, -1, -0.5, r.uniform(-30, 60))) for s, n in zip(self.start, self.many)]
        return [r.choice(SPECIAL) if r.random() < special else x for x in v]


def question(r, place, radius=2.0, mask=ALL):
    return ['%x' % mask] + bits(radius, *place)


def questions(r, made, n, special=0.0):
    masks = (ALL, ALL, ALL, 1, 0x80000001, 0x22, 0, r.getrandbits(32))
    radius = lambda: r.choice(SPECIAL + [LARGEST]) if r.random() < special else r.choice((0.5, 1.0, 2.0, 2.0, 5.0, 40.0))
    return [question(r, made.place(special), radius(), r.choice(masks)) for _ in range(n)]


def bounds(r):
    """What of a cube a box covers: as it is asked for (0x0042EFB0), from a place in it to another, all of it, and words that are none of it."""
    if r.random() < 0.35:
        return ['0'] * 3 + ['ffffffff'] * 3
    low, high = [], []
    for _ in range(3):
        a, b = sorted(r.getrandbits(31) & ~((1 << r.randint(20, 30)) - 1) for _ in range(2))
        low.append(r.choice((0, 0, a, a, r.getrandbits(32))) if r.random() < 0.98 else ALL)
        high.append(r.choice((ALL, ALL, b, b, r.getrandbits(32))) if r.random() < 0.98 else 0)
    return ['%x' % v for v in low + high]


def in_ways(r, made, how, points=20, wholes=4, parts=20, special=0.0):
    roots = made.roots
    ops = [ask('point', how, questions(r, made, points, special))]
    ops.append(ask('whole', how, [q + ['0', '%x' % (4 * r.randrange(roots))] for q in questions(r, made, wholes, special)]))
    ops.append(ask('part', how, [q + ['0', '%x' % (4 * r.randrange(roots))] + bounds(r) for q in questions(r, made, parts, special)]))
    return ops


# One face, x and z from 0 to 8 with the corner at 0, in one cube of 16.
HEIGHT, *DIRECTIONS = face_of((0.0, 0.0, 0.0), (8.0, 0.0, 0.0), (0.0, 0.0, 8.0))


def word(n, *more):
    return struct.pack('<I%dH' % len(more), n, *more)


def flat(cells=word(0x80000004, 0, 1, 0, 0), faces=1, many=(0, 0, 0)):
    return kcl_file.build([(0.0, 0.0, 0.0)], DIRECTIONS, [(HEIGHT, 0, 0, 1, 2, 3, 0)] * faces, cells=cells, cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, many))


def third(*face):
    """One whose list has a face that lies past the cubes, so that nothing reads it before, and with no node of its own."""
    return flat(word(0x80000004, 0, 3, 0, 0) + bytes(4) + struct.pack('<I6H', kcl_file.bits(HEIGHT), *face, 0))


def drawn(r, trees, n, most, longest):
    """Made-up trees, each gone down every way: n places, and as many parts of cubes."""
    cases = []
    for special in (0.0, 0.0, 0.02, 0.1, 0.4):
        ops = []
        for k in range(trees):
            made = Made(r, r.randint(5, 60), special, r.randint(2, 6), r.choice(((1, 0, 1), (0, 0, 0), (2, 1, 0), (0, 2, 1))), r.randint(0, most), r.choice(longest))
            ops += given(made.data) + ['col fissures %x' % (k & 1 and r.choice((1, 0xFF)))]
            for how in (TELL, ONE, MANY, ENOUGH, ENOUGH | ONE, 0x100, 0x300, 0x100 | MANY):
                ops += in_ways(r, made, how, n, n // 4, n, special / 2)
            # what is there from before stays: the touched are left out, the gathered are added to
            for way in ('whole', 'part', 'point'):
                for how in (TELL, ONE, MANY):
                    ops += ['col gathered 0 0 0'] + in_ways(r, made, how | KEEP, n // 2, 1, n // 2, special / 2) + ['col forget 0']
        cases.append((NORMAL, BOOT + ops, None))
    return cases


@test('collision_tree', sources=startup_run.SOURCES + ME)
def collision_tree(c):
    """The three ways into made-up trees: every way of going through a list, with the fissures and without, for drawn balls and boxes, some of
    their numbers and the files' that do not compare or are without end; and where a list of gathered faces is full."""
    r = random.Random(456)
    cases = drawn(r, 3, 4, 1, (6,))
    # each number of a place, of the ball and of a face by itself: none, without end, the largest
    made = Made(r, 8, 0.0, 4, (0, 0, 0), 0, 12)
    ops = given(made.data)
    for how in (ONE, MANY):
        for v in SPECIAL:
            for k in range(4):
                q = [2.0] + made.inside()
                q[k] = v
                ops.append(ask('point', how, [['ffffffff'] + bits(*q)]))
                ops.append(ask('whole', how, [['ffffffff'] + bits(*q) + ['0', '0']]))
    cases.append((NORMAL, BOOT + ops, None))
    # more faces than there is room for: they lie together, so each is near
    stacked = lambda lists, root: flat(kcl_file.cells(root, lists), 600)
    near = ['ffffffff'] + bits(2.0, 1.0, 0.5, 1.0)
    parts = {'point': [[]], 'whole': [['0', '0']], 'part': [['0', '0'] + ['0'] * 3 + ['ffffffff'] * 3, ['0', '0', '0', '40000000', '0', 'ffffffff', 'ffffffff', 'ffffffff']]}
    ways_in = [(way, near + more) for way, all_of in parts.items() for more in all_of]
    # as far behind a face as can be, which is what says that a ball doesn't reach it
    far = kcl_file.build([(0.0, LARGEST, 0.0), (0.0, LARGEST | 1 << 31, 0.0)], DIRECTIONS, [(HEIGHT, i, 0, 1, 2, 3, 0) for i in (0, 1)], cells=kcl_file.cells([0], [[1, 2]]),
                         cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, (0, 0, 0)))
    cases.append((NORMAL, BOOT + given(far) + [ask(way, how, [['ffffffff'] + bits(LARGEST, 1.0, 0.0, 1.0) + group[5:]]) for way, group in ways_in for how in (ONE, MANY)], None))
    # past each side and too far on each side of the plane; and a face with no node of its own, which has the first one's
    apart = [ask(way, how, [['ffffffff'] + bits(2.0, *at) + group[5:]]) for way, group in ways_in for how in (TELL, ONE, MANY)
             for at in ((1.0, 5.0, 1.0), (1.0, -5.0, 1.0), (-5.0, 0.0, 1.0), (1.0, 0.0, -5.0), (12.0, 0.0, 12.0), (1.0, 1.0, 1.0))]
    cases.append((NORMAL, BOOT + given(flat()) + apart + given(third(0, 0, 1, 2, 3)) + apart, None))
    long = given(stacked([list(range(1, 601))], [0]))
    several = given(stacked([list(range(1 + 75 * k, 76 + 75 * k)) for k in range(8)], [list(range(8))]))
    ops = []
    for way, group in ways_in:
        for how in (ONE, MANY):
            # as many as there are, one more after them, and one of them again
            ops += long + [ask(way, how, [group]), ask(way, how, [group])]
            for before in (510, 511):
                ops += ['col gathered 0 %x 1' % before, ask(way, how | KEEP, [group] * 3), 'col forget 0']
            if way != 'point':
                ops += several + [ask(way, how, [group]), 'col gathered 0 1ff 200', ask(way, how | KEEP, [group]), 'col forget 0']
        ops += long + ['col gathered 0 200 1', ask(way, MANY | KEEP, [group]), 'col forget 0']   # full, and those there are met again
    cases.append((NORMAL, BOOT + ops, None))
    # none begun, or one past the last: into memory of others
    for (way, group), one, many in zip(ways_in, (0x42EEE4, 0x431D40, 0x430E68, 0x431480), (0x42ECB4, 0x431AA8, 0x430BF4, 0x431228)):
        cases.append((NORMAL, BOOT + long + ['col gathered 0 0 0 0', ask(way, ONE | KEEP, [group])], 'fault@%x' % one))
        for how, at in ((ONE, one), (MANY, many)):
            cases.append((NORMAL, BOOT + given(stacked([[1]], [0])) + ['col gathered 0 200 300', ask(way, how | KEEP, [group])], 'ours@%x' % at))
    startup_run.run(c, 'collision_tree', cases, functions=FUNCTIONS, start=BOOT)


@test('collision_tree_drawn', sources=startup_run.SOURCES + ME)
def collision_tree_drawn(c):
    """More of the same, in deeper trees with longer lists."""
    startup_run.run(c, 'collision_tree_drawn', drawn(random.Random(4561), 3, 12, 3, (6, 30)), functions=(), start=BOOT)


# Where each way into the tree reads a cube's word, and each of its loops a list, a face, its node and what the face names: gathered for
# several, gathered for one, told.
WAYS = {
    'point': (0x42EA64, ((0x42EAC0, 0x42ECD8, 0x42EAEC, None, 0x42EB5C, 0x42EBA4, 0x42EBD0, 0x42EC08, 0x42EC40),
                         (0x42ED00, 0x42EF0C, 0x42ED2C, None, 0x42ED9C, 0x42EDE8, 0x42EE14, 0x42EE5C, 0x42EE9C), (0x42EF24, 0x42EF98, 0x42EF48))),
    'whole': (0x4317E8, ((0x431840, 0x431ACC, 0x43186C, 0x4318CC, 0x431934, 0x431980, 0x4319B0, 0x4319F0, 0x431A28),
                         (0x431AF4, 0x431D68, 0x431B20, 0x431B8C, 0x431BF8, 0x431C48, 0x431C78, 0x431CB0, 0x431CE8),
                         (0x431D8C, 0x431E20, 0x431DAC, 0x431E0C))),
    'full': (0x430944, ((0x430988, 0x430C04, 0x4309B8, 0x430A18, 0x430A80, 0x430AC4, 0x430AF4, 0x430B2C, 0x430B64),
                        (0x430C30, 0x430E78, 0x430C60, 0x430CC0, 0x430D24, 0x430D74, 0x430DA4, 0x430DDC, 0x430E14),
                        (0x430E94, 0x430F2C, 0x430EB8, 0x430F18))),
    'part': (0x4308A0, ((0x4308E0, 0x431244, 0x430910, 0x43105C, 0x4310C4, 0x431108, 0x431138, 0x431170, 0x4311A8),
                        (0x4308E0, 0x4314A0, 0x43127C, 0x4312DC, 0x431344, 0x43138C, 0x4313BC, 0x4313F4, 0x43142C),
                        (0x4314BC, 0x431554, 0x4314E4, 0x431540))),
}


@test('collision_tree_ends', sources=startup_run.SOURCES + ME)
def collision_tree_ends(c):
    """Files whose words lead past their end, one word at a time, in each loop there is; a file with no room for its nodes, and none at all."""
    cases = []
    first, more = flat(cells=word(0x80000002)), flat(cells=word(0x80000004, 0, 1))
    far = 0x1000
    other = [flat(cells=word(0x80000004, 0, far, 0, 0)), None, third(far, 0, 1, 2, 3)]
    other += [third(0, *(far if i == k else i for i in range(4))) for k in (1, 2, 3, 0)]
    begin = BOOT
    q = ['ffffffff'] + bits(2.0, 1.0, 0.5, 1.0)
    group = {'point': q, 'whole': q + ['0', '0'], 'full': q + ['0', '0'] + ['0'] * 3 + ['ffffffff'] * 3,
             'part': q + ['0', '0', '0', '40000000', '0', 'ffffffff', 'ffffffff', 'ffffffff']}
    for way, (tree, loops) in WAYS.items():
        op = lambda how: ask('part' if way == 'full' else way, how, [group[way]])
        for cells in (word(0x100), word(0x7FFFFF00)):
            cases.append((NORMAL, begin + given(flat(cells=cells)) + [op(TELL)], 'fault@%x' % (0x4317E8 if way == 'full' else tree)))
        for how, at in zip((MANY, ONE, TELL), loops):
            for data, stop in zip([first, more] + other, at):
                if data and stop:
                    cases.append((NORMAL, begin + given(data) + [op(how)], 'fault@%x' % stop))
            if way != 'point':   # the faces' nodes are not asked for by a point
                cases.append((NORMAL, begin + ['jheap 240'] + given(flat(faces=40)) + [op(how)], 'fault@%x' % at[3]))
    # the first word itself past the end, which a way that is given its place can ask for
    for way in ('whole', 'full', 'part'):
        out = list(group[way])
        out[6] = '1000'
        cases.append((NORMAL, begin + given(flat()) + [ask('whole' if way == 'whole' else 'part', TELL, [out])], 'fault@%x' % WAYS[way][0]))
    cases.append((NORMAL, begin + ['col file 0 0', ask('point', TELL, [group['point']])], 'fault@42e9b0'))
    # cubes that lie in themselves: the stack ends
    for way, stop in (('whole', '4317d4'), ('full', '4317d4')):
        cases.append((NORMAL, begin + given(flat(cells=bytes(32))) + [ask('whole' if way == 'whole' else 'part', TELL, [group[way]])], 'fault@' + stop))
    startup_run.run(c, 'collision_tree_ends', cases, functions=(), start=begin)


def in_file(r, data):
    """The three ways into the tree of one of the player's files: by its corners, on the cubes' edges, outside on each side."""
    corners, normals = struct.unpack_from('<2I', data)
    start, outside, (size, y, z) = struct.unpack_from('<3f', data, 0x14), struct.unpack_from('<3I', data, 0x20), struct.unpack_from('<3I', data, 0x2C)
    radius = struct.unpack_from('<f', data, 0x38)[0]
    whole = [(~m & 0xFFFFFFFF) + 1 for m in outside]
    roots = 1
    for n in whole:
        roots *= n >> size

    def place():
        k = r.random()
        if k < 0.7:
            return [v + r.uniform(-radius, radius) for v in struct.unpack_from('<3f', data, corners + 12 * r.randrange((normals - corners) // 12))]
        if k < 0.8:
            return [s + r.uniform(0, n) for s, n in zip(start, whole)]
        return [s + r.choice((0, n, n - 1, -1, -0.5, float(r.randrange(n)), float(r.randrange(n) >> size << size))) for s, n in zip(start, whole)]

    ops = []
    for how in (TELL, ONE, MANY):
        ask_for = lambda n: [question(r, place(), radius * r.choice((0.5, 1.0, 1.0)), r.choice((ALL, ALL, 1, 2))) for _ in range(n)]
        cube = lambda: ['0', '%x' % (4 * r.randrange(roots))]
        ops.append(ask('point', how, ask_for(8)))
        ops.append(ask('whole', how, [q + cube() for q in ask_for(1)]))
        ops.append(ask('part', how, [q + cube() + bounds(r) for q in ask_for(3)]))
    return ops


PARTS = 4


def in_files(c, part, name, ops_for, start=BOOT):
    """`ops_for`(r, a file's bytes) for each collision file in one of the PARTS parts of the player's archives."""
    import szs_reader
    r = random.Random(4560 + part)
    dump = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    names = kcl_file.archives()
    seen, cases, ops, size = set(), [], [], 0
    for archive in names[len(names) * part // PARTS:len(names) * (part + 1) // PARTS]:
        for data in kcl_file.in_archive(archive, dump):
            if data in seen:
                continue
            seen.add(data)
            ops += given(data) + ['col fissures %x' % (len(seen) & 1)] + ops_for(r, data)
            size += len(data)
            if size > 2_000_000:
                cases.append((NORMAL, start + ops, None))
                ops, size = [], 0
    if ops:
        cases.append((NORMAL, start + ops, None))
    c.check(len(seen) > 50, 'the player\'s collision files are found: %d' % len(seen))
    startup_run.run(c, '%s_%d' % (name, part), cases, functions=(), start=start)


def _register(part):
    @test('collision_tree_files_%d' % part, sources=startup_run.SOURCES + ME)
    def files(c):
        in_files(c, part, 'collision_tree_files', in_file)


# Every collision file in the player's archives, the archives in as many parts.
for _part in range(PARTS):
    _register(_part)


def box_of(r, start, whole, edge, around, special=0.0):
    """A box in a file whose cubes are `edge` long: about a ball, or on each axis thin, wide, across the cubes' edges, on one, outside or the
    wrong way round."""
    if r.random() < 0.3:
        size = r.choice((0.5, 1.0, 2.0, edge))
        low, high = [v - size for v in around], [v + size for v in around]
    else:
        low, high = [], []
        for s, n in zip(start, whole):
            k = r.random()
            a = r.uniform(0, n)
            if k < 0.35:
                a, b = a, a + r.uniform(0, 3)
            elif k < 0.6:
                a, b = r.choice((0, -1, -0.5, -30, a / 4)), r.choice((n, n - 1, n - 2, n + 1, n + 50, n - a / 4))
            elif k < 0.75:
                a, b = sorted((r.uniform(0, n), r.uniform(0, n)))
            elif k < 0.92:
                a = edge * r.randrange(int(n // edge)) + r.choice((0, 0, -1, -0.5, 0.5))
                b = a + r.choice((0, 1, edge - 1, edge - 1, edge, edge - 2, 2 * edge - 1))
            elif k < 0.94:
                a, b = r.choice(((-5, -1), (-5, -0.5), (-5, 0), (-1, -1.5)))
            elif k < 0.96:
                a, b = n + r.choice((-1, -0.5, 0, 3)), n + 5
            else:
                b = a - r.choice((0, 0.5, 1, 1.5, 4))
            low.append(s + a)
            high.append(s + b)
    return bits(*(r.choice(SPECIAL) if r.random() < special else x for x in low + high))


def box_ways(r, made, n, special=0.0):
    whole = [1 << made.size + k for k in made.many]
    return [q + box_of(r, made.start, whole, 1 << made.size, made.inside(), special) for q in questions(r, made, n, special)]


def boxes(r, trees, n, most, longest):
    """Made-up trees, each asked for n boxes in every way."""
    cases = []
    for special in (0.0, 0.0, 0.05, 0.3):
        ops = []
        for k in range(trees):
            made = Made(r, r.randint(5, 60), special / 4, r.randint(2, 6), r.choice(((1, 1, 1), (2, 1, 1), (1, 2, 1), (1, 1, 2), (0, 0, 0), (2, 0, 1))),
                        r.randint(0, most), r.choice(longest))
            ops += given(made.data) + ['col fissures %x' % (k & 1 and r.choice((1, 0xFF)))]
            for how in (TELL, ONE, MANY, ENOUGH, 0x100, 0x300, 0x100 | MANY):
                ops.append(ask('box', how, box_ways(r, made, n, special)))
            # the touched from before are left out, and let go of at the end, but not by a box that reaches nothing
            for how in (TELL, ONE, MANY):
                part = in_ways(r, made, how | KEEP, 1, 1, 2)[1:]
                nothing = [q + bits(*made.start, *(x - 2 for x in made.start)) for q in questions(r, made, 1)]
                ops += ['col gathered 0 0 0', *part, ask('box', how | KEEP, nothing + box_ways(r, made, 3)), *part, ask('box', how | KEEP, nothing), 'col forget 0']
        cases.append((NORMAL, BOOT + ops, None))
    return cases


EIGHT = (1, 1, 1)
NEAR = ['ffffffff'] + bits(2.0, 1.0, 0.5, 1.0)
# What the function's own code rules out: past 0x0042F0A0 a box's end is after its start and both are 0 or more, so its last cube isn't before
# its first; and such a start moved left, by 31 at most, is never all ones.
BOX_WAIVE = [(at, 'held') for at in (0x42F118, 0x42F138, 0x42F144, 0x42F1F4)] + [(at, 'failed') for at in (0x42F1F0, 0x42F1FC)]
# A box that has the first of a file's eight cubes whole, and one that has a part of it.
BOXES = {'full': NEAR + bits(0.0, 0.0, 0.0, 17.0, 17.0, 17.0), 'part': NEAR + bits(0.0, 0.0, 0.0, 3.0, 3.0, 3.0)}


@test('collision_box', sources=startup_run.SOURCES + ME)
def collision_box(c):
    """The boxes in made-up trees, in every way of going through a list; faces met again; and where a list of gathered faces is full."""
    r = random.Random(462)
    cases = boxes(r, 3, 4, 1, (6,))
    # a box that ends just where the next cube of the same half begins, on each side; an empty list; faces met again, and of the walls with and
    # without their fissures
    made = Made(r, 12, 0.0, 3, (2, 2, 2), 1, 8)
    ops = given(made.data)
    for k in range(3):
        for units in (15, 16, 17, 32):
            high = [s + 60 for s in made.start]
            high[k] = made.start[k] + units - 1
            ops += [ask('box', how, [NEAR + bits(*made.start, *high)]) for how in (TELL, ONE)]
    kinds = kcl_file.build([(0.0, 0.0, 0.0)], DIRECTIONS, [(HEIGHT, 0, 0, 1, 2, 3, kind) for kind in (0, 0x8000, 0x9000, 0x1F)],
                           cells=kcl_file.cells([0] * 8, [[1, 2, 3, 4, 1, 2, 3, 4]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, EIGHT))
    for data in (flat(eight(0x80000020, 0, 0), many=EIGHT), kinds):
        for fissures in (0, 1):
            ops += given(data) + ['col fissures %x' % fissures]
            ops += [ask('box', how, [mask + q[1:]]) for q in BOXES.values() for how in (TELL, ONE, MANY) for mask in (['ffffffff'], ['1'])]
    cases.append((NORMAL, BOOT + ops + ['col fissures 0'], None))
    stacked = lambda lists, root: flat(kcl_file.cells(root, lists), 600, EIGHT)
    # past each side and too far on each side of the plane, and as far behind a face as can be
    apart = [ask('box', how, [['ffffffff'] + bits(2.0, *at) + q[5:]]) for q in BOXES.values() for how in (TELL, ONE, MANY)
             for at in ((1.0, 5.0, 1.0), (1.0, -5.0, 1.0), (-5.0, 0.0, 1.0), (1.0, 0.0, -5.0), (12.0, 0.0, 12.0), (1.0, 1.0, 1.0))]
    far = kcl_file.build([(0.0, LARGEST, 0.0), (0.0, LARGEST | 1 << 31, 0.0)], DIRECTIONS, [(HEIGHT, i, 0, 1, 2, 3, 0) for i in (0, 1)],
                         cells=kcl_file.cells([0] * 8, [[1, 2]]), cubes=kcl_file.cubes_of((0.0, 0.0, 0.0), 4, EIGHT))
    cases.append((NORMAL, BOOT + given(stacked([[1]], [0] * 8)) + apart + given(eighth_face(0, 0, 1, 2, 3)) + apart
                  + given(far) + [ask('box', how, [['ffffffff'] + bits(LARGEST, 1.0, 0.0, 1.0) + q[5:]]) for q in BOXES.values() for how in (ONE, MANY)], None))
    # more faces than there is room for: in one cube, and over several
    long = given(stacked([list(range(1, 601)), []], [0] + [1] * 7))
    several = given(stacked([list(range(1 + 75 * k, 76 + 75 * k)) for k in range(8)], list(range(8))))
    ops = []
    for q in BOXES.values():
        for how in (ONE, MANY):
            ops += long + [ask('box', how, [q, q])]
            for before in (510, 511):
                ops += ['col gathered 0 %x 1' % before, ask('box', how | KEEP, [q] * 3), 'col forget 0']
            ops += several + [ask('box', how, [q]), 'col gathered 0 1ff 200', ask('box', how | KEEP, [q]), 'col forget 0']
        ops += long + ['col gathered 0 200 1', ask('box', MANY | KEEP, [q]), 'col forget 0']
    cases.append((NORMAL, BOOT + ops, None))
    for name, one, many in (('full', 0x42F820, 0x42F5B0), ('part', 0x42FEB4, 0x42FC20)):
        q = BOXES[name]
        cases.append((NORMAL, BOOT + long + ['col gathered 0 0 0 0', ask('box', ONE | KEEP, [q])], 'fault@%x' % one))
        for how, at in ((ONE, one), (MANY, many)):
            cases.append((NORMAL, BOOT + given(stacked([[1], []], [0] + [1] * 7)) + ['col gathered 0 200 300', ask('box', how | KEEP, [q])], 'ours@%x' % at))
    startup_run.run(c, 'collision_box', cases, waive=BOX_WAIVE, functions=BOX, start=BOOT)


@test('collision_box_drawn', sources=startup_run.SOURCES + ME)
def collision_box_drawn(c):
    """More of the same, in deeper trees with longer lists; each number of a box by itself; and a box taken past each side of a file."""
    r = random.Random(4621)
    cases = boxes(r, 4, 12, 3, (6, 30))
    made = Made(r, 12, 0.0, 3, EIGHT, 1, 8)
    ops = given(made.data)
    ends = made.start + [s + 13.5 for s in made.start]
    for v in SPECIAL:
        for k in range(6):
            q = bits(*ends)
            q[k] = '%x' % v
            ops.append(ask('box', TELL, [NEAR + q]))
    # each side of the file, from before its start to past its end, a half at a time
    for k in range(3):
        for half in range(-5, 38):
            for length in (-1.0, -0.5, 0.0, 1.0):
                q = list(ends)
                q[k] = made.start[k] + half / 2
                q[3 + k] = q[k] + length
                ops.append(ask('box', TELL, [NEAR + bits(*q)]))
    cases.append((NORMAL, BOOT + ops, None))
    startup_run.run(c, 'collision_box_drawn', cases, functions=(), start=BOOT)


def eight(first, *more):
    """The cubes of a file with eight, each the same."""
    return struct.pack('<8I%dH' % len(more), *[first] * 8, *more)


def eighth_face(*face):
    """One whose lists have a face that lies past the cubes, so that nothing reads it before, and with no node of its own."""
    return flat(eight(0x80000020, 0, 5, 0, 0) + bytes(8) + struct.pack('<I6H', kcl_file.bits(HEIGHT), *face, 0), many=EIGHT)


# As WAYS: with the first cube whole in the box, and with a part of it.
BOX_WAYS = {
    'full': (0x42F2D0, 0x4317E8, ((0x42F320, 0x42F5C4, 0x42F35C, 0x42F3CC, 0x42F448, 0x42F494, 0x42F4C4, 0x42F4FC, 0x42F534),
                                  (0x42F320, 0x42F848, 0x42F608, 0x42F66C, 0x42F6E8, 0x42F730, 0x42F760, 0x42F798, 0x42F7D0),
                                  (0x42F868, 0x42F904, 0x42F88C, 0x42F8F0))),
    'part': (0x42F210, 0x4308A0, ((0x42F25C, 0x42FC40, 0x42F298, 0x42FA40, 0x42FABC, 0x42FB04, 0x42FB34, 0x42FB6C, 0x42FBA4),
                                  (0x42FC60, 0x42FED8, 0x42FC9C, 0x42FD00, 0x42FD7C, 0x42FDC4, 0x42FDF4, 0x42FE2C, 0x42FE64),
                                  (0x42FEFC, 0x42FF94, 0x42FF20, 0x42FF80))),
}


@test('collision_box_ends', sources=startup_run.SOURCES + ME)
def collision_box_ends(c):
    """Files whose words lead past their end, for a box: one word at a time, in each loop there is; one with no room for its nodes, and none."""
    far = 0x1000
    led = [flat(eight(0x8000001E), many=EIGHT), flat(eight(0x80000020, 0, 1), many=EIGHT), flat(eight(0x80000020, 0, far, 0, 0), many=EIGHT), None,
           eighth_face(far, 0, 1, 2, 3)] + [eighth_face(0, *(far if i == k else i for i in range(4))) for k in (1, 2, 3, 0)]
    cases = []
    for way, (own, below, loops) in BOX_WAYS.items():
        stops = [(b'', TELL, own), (eight(0x100), TELL, below)]
        stops = [(flat(cells, many=EIGHT), how, at) for cells, how, at in stops] + [(flat(eight(0x80000020, 0, 1, 0, 0), 40, EIGHT), how, at[3])
                                                                                  for how, at in zip((MANY, ONE, TELL), loops)]
        stops += [(data, how, stop) for how, at in zip((MANY, ONE, TELL), loops) for data, stop in zip(led, at) if data]
        for data, how, stop in stops:
            room = ['jheap 240'] if stop in [at[3] for at in loops] else []
            cases.append((NORMAL, BOOT + room + given(data) + [ask('box', how, [BOXES[way]])], 'fault@%x' % stop))
    cases.append((NORMAL, BOOT + ['col file 0 0', ask('box', TELL, [BOXES['part']])], 'fault@42efd4'))
    cases.append((NORMAL, BOOT + given(flat(bytes(32), many=EIGHT)) + [ask('box', TELL, [BOXES['full']])], 'fault@4317d4'))
    startup_run.run(c, 'collision_box_ends', cases, functions=(), start=BOOT)


def boxes_in_file(r, data):
    """Boxes in one of the player's files: about its corners, along lines from one to another, and across the file."""
    corners, normals = struct.unpack_from('<2I', data)
    start, outside, size = struct.unpack_from('<3f', data, 0x14), struct.unpack_from('<3I', data, 0x20), struct.unpack_from('<I', data, 0x2C)[0]
    radius = struct.unpack_from('<f', data, 0x38)[0]
    whole = [(~m & 0xFFFFFFFF) + 1 for m in outside]
    corner = lambda: [v + r.uniform(-radius, radius) for v in struct.unpack_from('<3f', data, corners + 12 * r.randrange((normals - corners) // 12))]
    ops = []
    for how in (TELL, ONE, MANY):
        groups = []
        for k in range(6):
            at, size_of = corner(), radius * r.choice((0.5, 1.0, 1.0, 2.0))
            q = question(r, at, size_of, r.choice((ALL, ALL, 1, 2)))
            if k < 2:
                box = bits(*(v - size_of for v in at), *(v + size_of for v in at))
            elif k == 2:
                to = corner()
                box = bits(*map(min, at, to), *map(max, at, to))
            else:
                box = box_of(r, start, whole, 1 << size, at)
            groups.append(q + box)
        ops.append(ask('box', how, groups))
    return ops


def _register_boxes(part):
    @test('collision_box_files_%d' % part, sources=startup_run.SOURCES + ME)
    def files(c):
        in_files(c, part, 'collision_box_files', boxes_in_file)


for _part in range(PARTS):
    _register_boxes(_part)
