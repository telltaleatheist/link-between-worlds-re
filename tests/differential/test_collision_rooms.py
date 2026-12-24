"""A ball moved through the world with nothing answered by the test (docs/collision.md, "A ball"), against the original in Unicorn: the player's collision
files of two dungeons' rooms where they lie, still, with others turned among them and plain shapes, and balls on ways at their faces, over their floors and
against their walls: in one go and in steps, for all rooms and for one, with the faces gathered before and without. After each, what was told of what in
which order, how far it was moved, and every byte of the files' shapes."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision import BOOT as START, ONE, turned, words  # noqa: E402
from test_collision_ball import Balls, asked  # noqa: E402
from test_collision_gather import around  # noqa: E402
from test_collision_line import moved  # noqa: E402
from test_collision_moved import GATHERED, HOWS, IN_ROOM, ME as MOVED, NONE, PUSH, TOLD, roll, world  # noqa: E402
from test_collision_shapes import ROOM, crowd, put, stage, unit  # noqa: E402
from test_collision_tree import ALL, NORMAL  # noqa: E402

ME = ['tests/differential/test_collision_rooms.py', 'tests/differential/test_collision_ball.py', 'tests/differential/test_collision_gather.py'] + MOVED
STAGES = {'water': ('DungeonWater1', 'dgn_Water1F%s.kcl', ('00', '_MoveFloor_In', '03', '_BossShutter')), 'ice': ('DungeonIce1', 'dgn_Ice%s.kcl', ('00', '_Girder5mSpin'))}


class Floors(Balls):
    """The faces of a room's file, and places on its floors."""

    def floor(self, r, top):
        """On a face that looks up, below `top`: the corners of a room's walls are above it."""
        while True:
            start, end, _ = self.ball(r)
            face = self.under(end)
            if face is not None and face < top:
                return [end[0], face, end[2]]

    def under(self, at):
        """How high the highest floor below a place is."""
        found = [y for y, up in self.heights(at[0], at[2]) if up and y <= at[1] + 0.5]
        return max(found) if found else None

    def heights(self, x, z):
        out = []
        for i in range(1, self.count + 1):
            height, corner, *ways, _ = struct.unpack_from('<f6H', self.data, self.places[2] + 16 * i)
            normal, *sides = (self.triple(1, w) for w in ways)
            at = self.triple(0, corner)
            if abs(normal[1]) < 1e-3:
                continue
            y = at[1] - (normal[0] * (x - at[0]) + normal[2] * (z - at[2])) / normal[1]
            past = [sum(s * (p - c) for s, p, c in zip(side, (x, y, z), at)) for side in sides]
            if past[0] <= 0 and past[1] <= 0 and past[2] <= height:
                out.append((y, normal[1] > 0))
        return out


def files_of(name):
    """The stage's collision files that are used, by their bytes."""
    stage_name, path, which = STAGES[name]
    return [('MapActor/' + path % n, file_of(stage_name, (path % n)[:-4])) for n in which]


def file_of(stage_name, name):
    import szs_reader
    files = szs_reader.Sarc(szs_reader.yaz0_decompress(szs_reader.open_dump(os.environ['ALBW_DUMP']).read('Archive/%s.szs' % stage_name)))
    return Floors(bytes(files.read(files.find('World/MapActor/%s.kcl' % name))))


def ways(r, places, shapes, top):
    """A few ways of balls, all with one radius: at a face of a file, over the floor, at a plain shape."""
    out = []
    kind = r.random()
    faces, place, turn = r.choice(places)
    to_world = lambda v: moved(place, turn, (1.0, 1.0, 1.0), v)
    room = places[0][0]
    for _ in range(3):
        if kind < 0.45:
            start, end, radius = faces.ball(r)
            start, end = to_world(start), to_world(end)
            if r.random() < 0.4:   # a longer way there
                far = r.uniform(1, 6) * radius
                start = [e + far * d for e, d in zip(end, unit(r))]
        elif kind < 0.9:   # as one who walks does: a little into the floor, or falling to it
            radius = r.choice((0.4, 0.4, 0.4, 0.52, 0.32))
            start = room.floor(r, top)
            start[1] += r.choice((0.0, 0.0, -0.02, 0.3, 1.0))
            angle, far = r.uniform(0, 2 * math.pi), r.choice((0.0, 0.1, 0.25, 0.5, 1.2, 2.0))
            end = [start[0] + far * math.cos(angle), start[1] - r.choice((0.0, 0.05, 0.3, 1.2)), start[2] + far * math.sin(angle)]
        else:
            radius, end = 0.4, [v + r.uniform(-0.5, 0.5) for v in r.choice(shapes).at]
            start = [e + r.choice((0.1, 1.0)) * d for e, d in zip(end, unit(r))]
        middle = r.choice(((0.0, radius, 0.0), (0.0, radius, 0.0), (0.0, 0.0, 0.0), (0.0, radius - 0.2, 0.0)))
        if kind < 0.45:
            start, end = ([a - m for a, m in zip(v, middle)] for v in (start, end))
        out.append((start, end, radius, middle, r.choice((ALL, ALL, ALL, 0x5BF, 0x18, r.getrandbits(32))), r.choice((ALL, ALL, ALL, 0, r.getrandbits(32)))))
    return out


def in_rooms(c, name, part):
    r = random.Random('%s %d' % (name, part))
    stage_name, _, _ = STAGES[name]
    files, base = files_of(name), 90.0 * (name == 'ice')
    top, ops, places = base + 6.0, ['col link 0'], []
    first = files[0][1]
    for i, (path, faces) in enumerate(files):
        room = i == 0 or path.endswith('03.kcl')
        place, turn = [0.0] * 3 if room else [v + r.uniform(-1, 1) for v in first.floor(r, top)], ONE if room else turned(r)
        places.append((faces, place, turn))
        ops += ['col %s %s' % ('still' if room else 'moved', path)] + ['col turn %x ' % i + words(*turn)] * (not room)
        ops += ['col %s %x ' % ('place' if room else 'at', i) + words(*place), 'col update %x' % i, 'col as %x %x 1 %x 1' % (i, i + 1, i + 1)]
        ops += ['col room %x 0' % i, 'col last %x 0' % i] if i == 0 else put(r, i, r.choice((0, NONE)), r.choice((0, 1, 2, 5)))
    # Plain shapes of every kind about a place on the floor
    at = first.floor(r, top)
    shapes, more = crowd(r, len(files), 10)
    out = []
    for op in more:
        w = op.split()
        if w[1] == 'plain':   # its box and its place are the first nine floats
            f = [struct.unpack('<f', struct.pack('<I', int(v, 16)))[0] for v in w[7:16]]
            wide = abs(f[0]) > 1e5
            f = [v if wide and k < 6 else v + at[k % 3] for k, v in enumerate(f)]
            op = ' '.join(w[:7]) + ' ' + words(*f) + (' ' + ' '.join(w[16:]) if len(w) > 16 else '')
        out.append(op)
    for shape in shapes:
        shape.at = [a + b for a, b in zip(shape.at, at)]
    ops += out + ['col rooms']
    whole = ['col whole %x' % i for i in range(len(files))]
    for k in range(90):
        group = ways(r, places, shapes, top)
        how = r.choice((*HOWS, PUSH | TOLD, PUSH | TOLD)) | r.choice((0, 0, IN_ROOM))
        who, room = r.choice(((0, 0), (0, 0), (0, NONE), (1, 0), (9, 1), (0, 0xFF)))
        if k % 3 == 0:   # gathered for the first of them, a ball larger than it
            how |= GATHERED
            start, end, radius, middle, mask, _ = group[0]
            ops += ['col forget %x' % i for i in range(len(files))]
            ops.append(around(0, 0xFF, who, asked(start, end, radius * r.choice((1.0, 1.9, 4.0)), 0.0, middle, r.choice((ALL, mask)))))
        ops.append(world(how, r.choice((0xFF, 0xFF, 0x3F, 7, 1, 0x26)), who, room, *r.choice(((1.0, 4.0), (2.0, 4.0), (2.0, 4.0), (0.0, 8.0), (1.0, 100.0))),
                         [roll(start, end, radius, middle, mask, replies) for start, end, radius, middle, mask, replies in group]))
        ops += whole
    startup_run.run(c, 'collision_rooms_%s_%d' % (name, part), [(NORMAL, START + ['brec 2 %s.szs' % stage_name, 'col on'] + stage(stage_name) + ops, None)], functions=(), start=ROOM)


for _name in STAGES:
    for _part in range(2):
        def _run(c, v=(_name, _part)):
            in_rooms(c, *v)
        _run.__doc__ = "In a room of the player's %s dungeon, drawn." % _name
        test('collision_rooms_%s_%d' % (_name, _part), sources=startup_run.SOURCES + ME)(_run)
