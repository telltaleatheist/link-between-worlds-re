"""The title's camera tours (src/game/common/file_select_camera.cpp) and how the animations they play are read
(src/game/sdk/h3d_element.cpp; docs/animations.md, docs/file-select.md), against the original in Unicorn after main: made-up curves
of every kind, made-up tours of every kind, then the player's own tours in the title's scene. tests/objects/camera_tour.py has the
operations of the first two, tests/objects/startup_title.py those of the last."""
import itertools
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_select import BASE, T, put, saved  # noqa: E402
from test_play_camera import STEPS, w  # noqa: E402
from test_stage_file import NORMAL  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_camera_tour.py', 'test_play_camera.py', 'test_camera_area.py', 'test_stage_file.py', 'test_file_select.py',
                                          'test_startup.py', 'test_game_ui_setup.py', 'test_layout_build.py', 'test_actor_life.py')] + ['tests/objects/byaml_file.py']
INF, NAN, TINY = float('inf'), 0x7FC00000, 0x00000001
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread has the place made meanwhile; one thread runs here'


def bits(v):
    return v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]


def single(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


class File:
    """A file's contents as they are built, with the words that are pointers."""

    def __init__(self):
        self.data, self.pointers = bytearray(0x100), []

    def add(self, data):
        at = len(self.data)
        self.data += data + bytes(-len(data) % 4)
        return at

    def point(self, at, to):
        self.pointers += [at, to]

    def op(self):
        return 'gcfile %s ' % self.data.hex() + ' '.join('%x' % p for p in self.pointers)

    def curve(self, between, form, keys, first=0.0, length=None, before=0, after=0, scale=0.25, offset=-3.0, frame_scale=1.0, per_frame=None, said=None):
        """`keys`: (frame, value, slope in, slope out) as they are packed; the frames from the curve's first."""
        pack = {0: lambda t, v, i, o: struct.pack('<4I', bits(t), bits(v), bits(i), bits(o)),
                1: lambda t, v, i, o: struct.pack('<IHH', t & 0xFFF | (v & 0xFFFFF) << 12, i & 0xFFFF, o & 0xFFFF),
                2: lambda t, v, i, o: struct.pack('<BHBH', t & 0xFF, v & 0xFFFF, i & 0xFF, (i >> 8 & 0xF) | (o & 0xFFF) << 4),
                3: lambda t, v, i, o: struct.pack('<3I', bits(t), bits(v), bits(o)),
                4: lambda t, v, i, o: struct.pack('<3H', t & 0xFFFF, v & 0xFFFF, o & 0xFFFF),
                5: lambda t, v, i, o: struct.pack('<BHB', t & 0xFF, v & 0xFFF | (o & 0xF) << 12, o >> 4 & 0xFF),
                6: lambda t, v, i, o: struct.pack('<2I', bits(t), bits(v)),
                7: lambda t, v, i, o: struct.pack('<I', t & 0xFFF | (v & 0xFFFFF) << 12)}.get(form)
        data = b''.join(pack(*k) for k in keys) if pack else b'\0' * 16
        if length is None:
            length = 1.0
        last = single(first + length)
        if per_frame is None:
            per_frame = 1.0 / length if length else 0.0
        at = self.add(struct.pack('<2I4BH4f', bits(first), bits(last), before, after, 0, 0, 0, scale, offset, frame_scale, per_frame) + bytes(6))
        self.data[at + 0xC:at + 0x10] = struct.pack('<2BH', between, form, len(keys) if said is None else said)
        self.data[at + 0x10:at + 0x24] = struct.pack('<4I', bits(scale), bits(offset), bits(frame_scale), bits(per_frame)) + bytes(4)
        self.point(at + 0x20, self.add(data))
        return at

    def element(self, flags, numbers):
        """`numbers`: a float, a curve's place in a list of one, or None."""
        at = self.add(struct.pack('<3I', 0, 0, flags) + bytes(4 * len(numbers)))
        for i, v in enumerate(numbers):
            if isinstance(v, list):
                self.point(at + 0xC + 4 * i, v[0])
            else:
                self.data[at + 0xC + 4 * i:at + 0x10 + 4 * i] = struct.pack('<I', bits(v or 0.0))
        return at


MOST = {0: None, 1: 0xFFF, 2: 0xFF, 3: None, 4: 0xFFFF, 5: 0xFF, 6: None, 7: 0xFFF}


def made_curve(file, draw, between, form, count, length=100.0, **more):
    """A curve of any numbers with `count` keys, the first and last at its ends."""
    if MOST[form] is None:
        times, scale = sorted([0.0, length] + [draw.uniform(0, length) for _ in range(count - 2)])[:count], 1.0
        number = lambda: draw.uniform(-50, 50)
        slope = lambda: draw.uniform(-2, 2)
    else:
        top = draw.randrange(count, MOST[form] + 1)
        times = sorted([0, top] + draw.sample(range(1, top), count - 2))[:count] if count > 1 else [0]
        scale = single(length / top * (32.0 if form == 4 else 1.0))
        number = lambda: draw.getrandbits(20)
        slope = lambda: draw.getrandbits(16)
    keys = [(t, number(), slope(), slope()) for t in times]
    how = dict(length=length, frame_scale=scale, scale=draw.uniform(0, 0.01), offset=draw.uniform(-20, 20))
    return file.curve(between, form, keys, **dict(how, **more)), [t * (1.0 if MOST[form] is None else scale / (32.0 if form == 4 else 1.0)) for t in times]


CURVES = {(0, f): a for f, a in enumerate((0x0067A894, 0x0067A868, 0x0067A838, 0x0067A784, 0x0067A75C, 0x0067A69C, 0x0067A5F0, 0x0067A510))}
CURVES.update({(1, f): a for f, a in enumerate((0x0067B0DC, 0x0067B000, 0x0067AF10, 0x0067AE04, 0x0067AD1C, 0x0067ABB4, 0x0067AAB8, 0x0067A940))})
CURVES.update({(2, f): a for f, a in enumerate((0x0067B770, 0x0067B678, 0x0067B558, 0x0067B458, 0x0067B35C, 0x0067B1D8))})
READ_FUNCTIONS = [(0x005670A0, 0x34), (0x00566F70, 304), (0x006911F4, 64), (0x00691234, 116), (0x00690C88, 388), (0x003E1A24, 76),
                  (0x0067E848, 204), (0x0067E150, 172), (0x0067D648, 184), (0x0067A894, 172), (0x0067A868, 44), (0x0067A838, 48), (0x0067A784, 180),
                  (0x0067A75C, 40), (0x0067A69C, 192), (0x0067A5F0, 172), (0x0067A510, 224), (0x0067B0DC, 252), (0x0067B000, 220), (0x0067AF10, 240),
                  (0x0067AE04, 268), (0x0067AD1C, 232), (0x0067ABB4, 360), (0x0067AAB8, 252), (0x0067A940, 376), (0x0067B770, 248), (0x0067B678, 248),
                  (0x0067B558, 288), (0x0067B458, 256), (0x0067B35C, 252), (0x0067B1D8, 388)]


def read_cases():
    draw, out = random.Random(1401), []
    edges = [bits(v) for v in (0.0, -0.0, 1.0, -1.0, 99.999, 100.0, 100.001, -100.0, 200.0, 250.0, 300.0, -250.0, 1e-39, 1e9, -1e9, 3e38, -3e38, INF, -INF, NAN, 0xFFC00001)]
    for between, form in CURVES:
        file, asks = File(), []
        for count in (1, 2, 3, 9, 40):
            for before, after in ((0, 0), (1, 2), (2, 1), (3, 3)):
                first = draw.choice((0.0, 0.0, 12.5, -40.0))
                at, times = made_curve(file, draw, between, form, count, first=first, before=before, after=after)
                frames = [bits(single(first + t)) for t in times] + [bits(first + draw.uniform(-130, 230)) for _ in range(12)] + edges
                asks.append('gccurve %x ' % at + ' '.join('%x' % f for f in frames))
        # keys that bunch at one end, so that the first guess is far off either way, or begin after the curve does; and numbers of
        # the curve's that are none
        for times in ((0, 1, 2, 3, 4, 5, 200), (0, 195, 196, 197, 198, 199, 200), (20, 30, 50, 90, 120, 180, 200)):
            keys = [(float(t) / 2 if MOST[form] is None else t, 1.0 * i if MOST[form] is None else i * 77, 1.0 if MOST[form] is None else i * 5, 0.5 if MOST[form] is None else i * 9)
                    for i, t in enumerate(times)]
            scale = 16.0 if form == 4 else 0.5
            for more in ({}, dict(scale=NAN), dict(offset=INF), dict(per_frame=0.0), dict(per_frame=NAN)):
                at = file.curve(between, form, keys, length=100.0, frame_scale=scale, **more)
                asks.append('gccurve %x ' % at + ' '.join('%x' % bits(v / 2) for v in range(0, 202)))
        # two keys at once
        keys = [(t, v, v, v) if MOST[form] is not None else (float(t), float(v), 1.0, 1.0) for t, v in ((0, 1), (50, 2), (50, 9), (100, 3))]
        at = file.curve(between, form, keys, length=100.0, frame_scale=32.0 if form == 4 else 1.0)
        asks.append('gccurve %x ' % at + ' '.join('%x' % bits(float(v)) for v in (0, 25, 49.5, 50, 50.5, 75, 100)))
        if form in (0, 3, 6):   # and a key with no number for its frame
            keys = [(0.0, 1.0, 1.0, 1.0), (NAN, 2.0, 1.0, 1.0), (50.0, 3.0, 1.0, 1.0), (100.0, 4.0, 1.0, 1.0)]
            at = file.curve(between, form, keys, length=100.0)
            asks.append('gccurve %x ' % at + ' '.join('%x' % bits(float(v)) for v in (0, 10, 40, 60, 90, 100)))
        out.append((NORMAL, [file.op()] + asks, None))
    # the elements: each number a constant, a curve or not there
    file, asks = File(), []
    for n, tests in (('1', range(4)), ('3', range(64)), ('9', [draw.getrandbits(18) for _ in range(60)] + [0, 0x1FF, 0x3FE00, 0x3FFFF])):
        size = int(n)
        for t in tests:
            constant, none = t & (1 << size) - 1, t >> size
            flags = 0
            for i in range(size):
                at_constant = ((0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x2000, 0x4000, 0x8000)[i]) if size == 9 else 1 << i
                flags |= (at_constant if constant >> i & 1 else 0) | ((0x10000 if size == 9 else 0x100) << i if none >> i & 1 else 0)
            numbers = [draw.uniform(-9, 9) if constant >> i & 1 else [made_curve(file, draw, 2, 3, 5)[0]] for i in range(size)]
            asks.append('gcread %s %x ' % (n, file.element(flags, numbers)) + w(0.0, 33.0, 101.0))
    out.append((NORMAL, [file.op()] + asks, None))
    # a curve of no kind, and one with more keys than the file has: ours stops
    for between, form in ((0, 8), (2, 6), (2, 7), (3, 0)):
        file = File()
        at = file.curve(between, form, [(0, 0, 0, 0)] if form in MOST else [], said=1)
        out.append((NORMAL, [file.op(), 'gccurve %x 0' % at], 'ours@5670d0'))
    for (between, form), reader in CURVES.items():
        file = File()
        at, _ = made_curve(file, draw, between, form, 3, said=60)
        out.append((NORMAL, [file.op(), 'gccurve %x %x' % (at, bits(50.0))], 'ours@%x' % reader))
    return out


@test('camera_curves', sources=startup_run.SOURCES + ME)
def camera_curves(c):
    """A camera animation's numbers: a curve of each of the 22 kinds (0x005670A0's table) at its keys, between them, before and
    past them with each way to go on, with few keys and many, evenly apart and bunched, and with numbers that are none; and the
    elements of one, three and nine numbers, each a constant, a curve or not there."""
    startup_run.run(c, 'camera_curves', read_cases(), functions=READ_FUNCTIONS)


# --- the camera itself ---

TOUR_FUNCTIONS = [(0x001224C8, 192), (0x00122688, 1464), (0x00122C78, 328), (0x00122E08, 92), (0x002E1B70, 68), (0x0048B57C, 88),
                  (0x0051D5CC, 0x24), (0x00122670, 0x14)]


def record(file, draw, mode, goes_round=1, frames=100.0, parts=0x1F, constant=0, own=2, numbers=None):
    """An animation and the still camera of the same number, the last of the file's: where the record is, and the number."""
    made = []

    def element(bit, n):
        if not parts >> bit & 1:
            return 0xFF
        span = (6.2 if bit == 3 else 20.0) if bit < 4 else 0.5
        values = []
        for _ in range(9 if n == 9 else n):
            if constant >> bit & 1:
                values.append(draw.uniform(-span, span) if numbers is None else draw.choice(numbers))
            else:
                keys = [(t, draw.uniform(-span, span), draw.uniform(-0.1, 0.1), draw.uniform(-0.1, 0.1)) for t in (0.0, 20.0, 45.0, frames)]
                values.append([file.curve(2, 3, keys, length=frames, before=draw.randrange(3), after=draw.randrange(3))])
        flags = ((0xEFC0 & 0xFFC0) if n == 9 else 7) if constant >> bit & 1 else 0
        made.append(file.element(flags, values))
        return len(made) - 1

    place, aim, roll, turn, fov = element(0, 9), element(1, 3), element(2, 1), element(3, 3), element(4, 1)
    still_turn = file.add(struct.pack('<4f', *[draw.uniform(-3, 3) for _ in range(4)]))
    lens = file.add(struct.pack('<4f', *[draw.uniform(0.1, 1.5) for _ in range(4)]))
    still = file.add(bytes(0x1C) + struct.pack('<3fB', *[draw.uniform(-30, 30) for _ in range(3)], own) + bytes(15))
    file.point(still + 0x30, still_turn)
    file.point(still + 0x34, lens)
    at = file.add(struct.pack('<3I', 0, goes_round, bits(frames)) + bytes(0xC) + bytes((mode, 0, place, aim, roll, 0xFF, turn, 0xFF, 0xFF, fov)))
    listed = file.add(bytes(4 * max(len(made), 1)))
    for i, e in enumerate(made):
        file.point(listed + 4 * i, e)
    file.point(at + 0xC, listed)
    return at, still


def tours(file, records):
    """The file's two lists: its animations and its still cameras."""
    for at, k in ((0x90, 0), (0x48, 1)):
        listed = file.add(bytes(4 * len(records)))
        file.point(at, listed)
        for i, r in enumerate(records):
            if r[k]:
                file.point(listed + 4 * i, r[k])


def tour_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))

    draw = random.Random(2401)
    ready = STEPS + ['qmode n', 'gcnew']
    times = [bits(v) for v in (0.0, -0.0, 0.5, 45.0, 99.99, 100.0, 100.5, 250.0, -0.25, -100.0, -330.5, 1e9, INF, -INF, NAN)]
    # each way to tell a camera, with each of its parts told or not, by curves or by a number; going round, or not
    for mode in (0, 1, 2, 3, 0xFF):
        kinds = [(goes, parts, own) for goes in (0, 1, 2) for parts in (0x1F, 0, 1, 3, 9, 0x17, 0x1B) for own in ((0, 1, 3) if parts != 0x1F else (2, 2, 2))]
        for some in (kinds[i:i + 21] for i in range(0, len(kinds), 21)):
            file = File()
            records = [record(file, draw, mode, goes, parts=parts, constant=draw.getrandbits(5), own=own) for goes, parts, own in some]
            tours(file, records)
            ops = ready + [file.op()]
            for i in range(len(records)):
                ops += ['gctake %x' % i, 'gcended'] + [o for t in draw.sample(times, 6) for o in ('gcword 8c %x' % t, 'gccalc', 'gcended')] + ['gcagain']
            case(ops + ['gcdemo ' + w(1.5, -2.5, NAN), 'gccalc', 'gcdemo ' + w(1.5, -2.5, 3.5), 'gctake 0', 'gccalc', 'gcdemo none', 'gccalc'])
    # numbers at their edges: places over each other, turns and rolls of any size, none
    edges = (0.0, -0.0, 1.0, 1e-30, 1.5707964, -3.1415927, 1e6, 1e20, -INF, NAN, TINY, 0x7F7FFFFF, 0x7F7FFFFE)
    for mode in (0, 2):
        file = File()
        records = [record(file, draw, mode, parts=0x1F, constant=0x1F, numbers=edges[:draw.choice((3, 7, 13))]) for _ in range(120)]
        tours(file, records)
        case(ready + [file.op()] + [o for i in range(len(records)) for o in ('gctake %x' % i, 'gccalc')])
    # how steeply it looks down, by its own turn
    file = File()
    records = []
    for degrees in [54.9, 55.0, 55.1, 60.0, 70.0, 84.9, 85.0, 85.1, 90.0, 0.0, -60.0, 179.0]:
        at, still = record(file, draw, 2, parts=9, constant=9, numbers=(-degrees * 3.14159265 / 180,))
        records.append((at, still))
    tours(file, records)
    case(ready + [file.op()] + [o for i in range(len(records)) for o in ('gctake %x' % i, 'gccalc')])
    # no file, no animation of the number, no still camera
    file = File()
    records = [record(file, draw, 2), (0, 0), (record(file, draw, 2)[0], 0), (0, record(file, draw, 2)[1])]
    tours(file, records)
    ops = ready + [file.op()] + [o for i in (0, 1, 2, 3, 0) for o in ('gctake %x' % i, 'gcended', 'gccalc', 'gcagain', 'gcstep')]
    case(ops + ['gctake 0', 'gcword 8c ' + w(7.0), 'gctake 1 none', 'gccalc'])

    # its frames: held, begun, on its way at each speed, let go of, begun again
    file = File()
    records = [record(file, draw, mode, frames=60.0) for mode in (2, 0, 1)]
    tours(file, records)
    go = ready + [file.op(), 'pvstand 0']
    for i in range(3):
        ops = go + ['gctake %x' % i, 'gcword 6c %s 70 %s 74 %s' % tuple(w(v) for v in (100.0, 2.0, -50.0)), 'gcstep', 'pvall', 'gcword 94 0', 'gccalc']
        ops += ['gcstep', 'pvall'] * 20 + ['gcword 90 ' + w(15.0)] + ['gcstep', 'pvall', 'gcended'] * 8
        ops += ['gcleave', 'pvall', 'gcstep', 'gctake 0', 'gcstep', 'pvall', 'gcstep', 'pvall', 'gcleave', 'gcleave', 'pvall']
        case(ops)
    # its view let go of in some frames, and with nothing to let go of
    case(go + ['gctake 0', 'gcword 94 0', 'gcstep', 'gcword 8 50000', 'gcstep', 'gcletgo', 'pvall', 'gcletgo', 'gcword 4 77', 'gcletgo', 'pvall'])
    # no room for another view, then room; no view to begin with, or no play camera; and lost on the way
    case(go + ['gctake 0', 'gcword 94 0', 'pvput poses 8', 'gcstep', 'pvall', 'gcstep', 'pvput poses 0', 'gcstep', 'pvall', 'gcstep'])
    case(go + ['gctake 0', 'gcword 94 0', 'pvput view 0', 'gcstep', 'gcword 94 100', 'gcstep', 'gcword 4 1', 'gcletgo', 'gcleave'])
    case(go + ['gctake 0', 'gcword 94 0', 'pvdrop', 'gcstep', 'gcword 4 1', 'gcletgo'])
    case(go + ['gctake 0', 'gcword 94 100', 'pvdrop', 'gcstep'], 'fault@122cc8')
    case(go + ['pvdrop', 'gcleave'], 'fault@122e18')
    return out


@test('camera_tour', sources=startup_run.SOURCES + ME)
def camera_tour(c):
    """The title's camera by itself: made-up animations of each kind taken from a file (0x001224C8), where each has the camera at
    any time (0x00122688), at the edges of its numbers, its frames through a view of the play camera's (0x00122C78) and its end
    (0x00122E08): the camera's every byte, and the play camera's."""
    startup_run.run(c, 'camera_tour', tour_cases(), functions=TOUR_FUNCTIONS, start=STEPS)


# --- the player's own tours, in the title's scene ---

SCENE = BASE + saved(1, 3, 5, -4) + T('make', 'slot 28', 'put cur 1', 'put kind 0', 'put busy 0', 'real')
VIEW = ['pvplaced 0 ' + w(1.0, 0.5, -2.0, 25.0) + ' 20000000 10000000 ' + w(9.0, 3.0, 0.5) + ' 0 ' + w(0.0, 0.0, 0.0), 'pvput count 1', 'qmode n']
SCENE_FUNCTIONS = [(0x0029B9CC, 732), (0x004AC854, 48), (0x004ACBFC, 60)]

SCENE_WAIVE = [(0x0029BC24, 'held'),   # GUARD
               # what it finds the actors by (0x005841A8, by 0x0052FCD4) passes over a slot with none in it
               (0x0029BBEC, 'held')]


def f(v):
    return '%x' % bits(v)


def entrance(square, at=(16.0, 16.0)):
    """The stage's first entrance in that square of the field's map, 32 across, whose middle is at 0, 0."""
    return 'entrance %s 0 %s' % (f(-128.0 + 32.0 * (square & 7) + at[0]), f(-128.0 + 32.0 * (square >> 3) + at[1]))


def fields(*rows):
    return ('fields ' + ' '.join('%x %x %s' % (how, first, ' '.join(f(v) for v in at)) for how, first, at in rows)).strip()


HERE, THERE = (3.0, -1.5, 40.0), (-7.0, 0.25, 9.0)


def scene_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, ops, stop))

    # the tour for each square of the field's map, in the light world and the dark, and from other kinds of place
    started = SCENE + T(fields((1, 0, HERE)))
    case(started + T(*[o for square in range(64) for kind in (0, 1) for o in ('put at %x 5' % kind, entrance(square), 'start', 'camera')]))
    case(started + T(*[o for square in (0, 7, 27, 63) for at in ((0.0, 0.0), (31.99, 0.0), (0.0, 31.99)) for kind in (2, 0xFF) for o in (
        'put at %x 5' % kind, entrance(square, at), 'start', 'camera')]))
    # where the field's map is: the first there is, by its number and its +0x564; among others, or none
    for rows in ([], [(3, 0, HERE)], [(0, 0, HERE), (1, 0, THERE)], [(1, 1, HERE), (1, 0, THERE), (1, 0, HERE)], [(2, 0, HERE), (1, 0, THERE)],
                 [(1, 1, HERE), (3, 0, THERE)], [(1, 0xFF, HERE), (0, 0, HERE), (3, 0, HERE), (1, 0, THERE)]):
        case(SCENE + T(fields(*rows), entrance(27), 'start', 'camera'))
    return out


def ran(square, kind, frames):
    """The tour of that square's, from the title's wait to its end and on, fifteen frames at a time."""
    return (SCENE + VIEW + T('put at %x 5' % kind, entrance(square), fields((1, 0, HERE)), 'slot 60', 'put logo 2 1 0', 'to 2', 'put fast 1',
                             'left 5') + ['pvall'] + T('left %x' % frames) + ['pvall', 'rzstate'])


@test('title_tour', sources=startup_run.SOURCES + ME)
def title_tour(c):
    """The tours of the player's game in the title's scene: which one each square of the field's map has (0x0029B9CC), from where;
    each of the seven run to its end, where the title asks for the main game; one after another as the room behind changes; the
    title left untouched from its start for 3,200 frames; and its stops."""
    code = open(os.environ['ALBW_CODE_BIN'], 'rb').read()
    parts = code[0x0069E0B8 - 0x100000:][:64]
    square = {part: parts.index(part) for part in (2, 4, 0xF, 0x13)}
    small = next(i for i, p in enumerate(parts) if p not in (0, 2, 3, 4, 0xF, 0x11, 0x13, 0x1E, 0x22))
    cases = scene_cases()

    def case(ops, stop=None):
        cases.append((NORMAL, ops, stop))

    for at, kind, long in ((square[2], 0, 2400), (square[2], 1, 2400), (square[0x13], 0, 2760), (square[0xF], 0, 3200), (square[0x13], 1, 2760),
                           (square[4], 0, 1920), (small, 0, 1920)):
        case(ran(at, kind, long // 15 + 6))
    # behind the files: the tour's end, the picture held, another room, and its tour
    case(SCENE + VIEW + T(entrance(square[0x13]), 'slot 60', 'put logo 2 1 0', 'to 3', 'put fast 1', 'left c0', entrance(square[4]), 'left 40') + ['pvall'] +
         T('left 80', 'slot 68') + ['pvall'])
    # left alone: the logo's opening, held still, then the tour as slow as it is, to its end
    case(SCENE + VIEW + T('put at 0 5', entrance(square[0x13]), fields((1, 0, HERE)), 'slot 60', 'left 64', 'put logo 1 0 1', 'left 13c', 'put logo 2 1 1') +
         T('left 100') + ['pvall'] + T(*['left 200'] * 5, 'left e0') + ['pvall', 'rzstate'])
    ready = SCENE + VIEW + T(entrance(27))
    for ops, stop in ((['entrance none', 'start'], 'fault@29b9f0'), (['put maps ffffffff', 'start'], 'fault@29b9e4'), (['put lose 4', 'start'], 'fault@29bab0'),
                      (['put lose 2', 'start'], 'fault@29bb8c'), ([fields((4, 0, HERE)), 'start'], 'fault@29bc54'), (['put lose 4', 'slot 68'], 'fault@2e1b70')):
        case(ready + T(*ops), stop)
    # outside the map: past its last row, before its first; past the end of a row is the next one's beginning
    case(ready + T('entrance %s 0 %s' % (f(130.0), f(0.0)), 'start', 'camera', *['wide %x' % part for part in range(0x30)]))
    for x, z in ((0.0, 128.0), (-129.0, -129.0)):
        case(ready + T('entrance %s 0 %s' % (f(x), f(z)), 'start'), 'ours@4ac874')
    startup_run.run(c, 'title_tour', cases, functions=SCENE_FUNCTIONS, waive=SCENE_WAIVE,
                    start=[SCENE, BASE])
