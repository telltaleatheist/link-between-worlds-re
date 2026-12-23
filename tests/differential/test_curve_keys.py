"""An animation curve read at a frame (src/game/sdk/h3d_curve.cpp's h3dReadCurve, 0x005670D8, and src/game/sdk/h3d_keys.cpp;
docs/animations.md, "The keys"), against the original in Unicorn: made-up curves of each of the eight ways a key is packed,
in the place of a clip's own numbers in one of the game's files. Each is read at many frames in turn, the slot that keeps
the span read last compared after every one (tests/objects/startup_anim.py)."""
import math
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import NORMAL  # noqa: E402
from test_model_anim import HYRULE as FILE, ME as ANIM, bits  # noqa: E402

ME = ['tests/differential/test_curve_keys.py'] + ANIM
NAN, INF = float('nan'), float('inf')
# In the file: the made-up curve, and its keys. Both lie in a baked track's values; the word before the keys is a pointer.
CURVE, KEYS, POINTER = 0x880, 0x96C, 0x964
SIZE = (16, 8, 6, 12, 6, 4, 8, 4)
FRESH = 'yaslot 0 0 0 0 0 0 0 0'


def key(form, frame, value, before, after):
    """A key: its frame and value as they are stored (whole numbers where the form has them), its two slopes too."""
    if form == 0:
        return struct.pack('<4f', frame, value, before, after)
    if form == 1:
        return struct.pack('<I2h', int(frame) | int(value) << 12, int(before), int(after))
    if form == 2:
        return struct.pack('<BH', int(frame), int(value)) + (int(before) & 0xFFF | (int(after) & 0xFFF) << 12).to_bytes(3, 'little')
    if form == 3:
        return struct.pack('<3f', frame, value, after)
    if form == 4:
        return struct.pack('<2Hh', int(frame * 32), int(value), int(after))
    if form == 5:
        return (int(frame) | (int(value) & 0xFFF) << 8 | (int(after) & 0xFFF) << 20).to_bytes(4, 'little')
    if form == 6:
        return struct.pack('<2f', frame, value)
    return struct.pack('<I', int(frame) | int(value) << 12)


def curve(form, keys, way=2, before=0, after=0, start=2.0, end=18.0, scale=1.0, inverse=None, count=None):
    """The file's bytes made such a curve."""
    inverse = 1.0 / (end - start) if inverse is None else inverse
    head = struct.pack('<2f2BH2BH4f', start, end, before, after, 0, way, form, len(keys) if count is None else count,
                       0.1, -3.7, scale, inverse)
    return ['yabytes %x %s' % (CURVE, head.hex()), 'yabytes %x %s' % (KEYS, b''.join(key(form, *k) for k in keys).hex()),
            'yaword %x %x' % (CURVE + 0x20, POINTER)]


def runs_off(form, frame, before, after, start=2.0, end=18.0, scale=1.0, inverse=None):
    """Whether a frame in a round there and back is less than a key's unit from the round's end. A numbered key is looked
    for from there backward as long as its number is 0 or more, so the original leaves the file."""
    how, x = before if frame < start else after, frame - start
    if form in (0, 3, 6) or how != 2 or not abs(frame) < 1e6 or start <= frame < end:
        return False
    rounds = math.floor(x * (1.0 / (end - start) if inverse is None else inverse))
    return rounds & 1 and ((rounds + 1) * (end - start) - x) / scale < (0.03125 if form == 4 else 1.0) * 1.001


def read(*frames, slot=FRESH):
    return [slot, 'yacurve %x %s' % (CURVE, ' '.join(bits(f) for f in frames))]


# Two keys on one frame, slopes of both signs, the least and the most a slope can be.
PLAIN = [(0, 20, 3, -5), (4, 7, -20, 33), (4, 90, 2047, -2048), (9, 90, 11, -1), (16, 4000, -7, 100)]
STEPS = [2.0 + 0.5 * i for i in range(-9, 78)]
AROUND = STEPS + STEPS[::-1] + [2.0 + 0.4375 * i for i in range(60, -60, -7)] + [2.0 + 5.3 * i for i in range(-7, 9)]
JUMPS = [7.0, 2.0, 17.5, 3.0, -2.0, 40.0, 11.0, -20.0, 18.0, 50.0, 2.0, 90.0, 1.0, 0.0, -0.0, NAN, 5.0, NAN, 1e9, 6.0, -1e9, 12.0]
ENDS = [(0, 0), (1, 1), (2, 2), (0, 1), (1, 2), (2, 0), (3, 0xFF)]


def main_ops(form):
    ops = []
    for way in range(4):
        for before, after in ENDS:
            kept = [[f for f in frames if not runs_off(form, f, before, after)] for frames in (AROUND, JUMPS)]
            ops += curve(form, PLAIN, way, before, after) + read(*kept[0]) + read(*kept[1])
            if before == after:
                for f in kept[1]:   # each from nothing
                    ops += read(f)
    return ops


def held(form):
    """Frames that are not finite, where the ends hold; one key; keys that end early, start late or are all on one frame; a
    scale that is not 1; ranges of no length or upside down; a slot left by something else."""
    ops = curve(form, PLAIN) + read(INF, -INF, INF, 5.0, -INF, 5.0, INF, 1e30, -1e30, 3.4028235e38, -3.4028235e38, 1e-40)
    for way in range(3):
        one = [(0, 55, 3, 4)]
        ops += curve(form, one, way) + read(*STEPS[:40])
        ops += curve(form, [(5, 55, 3, 4)], way) + read(9.0, 20.0, 1.0, 9.0)
        ops += curve(form, PLAIN, way, scale=0.3) + read(*AROUND)
        ops += curve(form, PLAIN, way, 1, 1, scale=0.875, end=16.0) + read(*AROUND)
        ops += curve(form, PLAIN, way, end=9.0) + read(*STEPS) + read(30.0)   # held from its end, the last key later
        ops += curve(form, PLAIN, way, end=NAN, inverse=0.0625) + read(*STEPS)
        ops += curve(form, PLAIN, way, start=-7.25, end=8.75, before=2, after=2)
        ops += read(*[f for f in AROUND if not runs_off(form, f, 2, 2, -7.25, 8.75)])
        ops += curve(form, [(k[0] + 3, *k[1:]) for k in PLAIN], way, end=21.0) + read(9.0, 7.0, 5.0, 8.0, 21.0, 20.5)   # starts late
    ops += curve(form, PLAIN, 2, 1, 1, inverse=0.03125) + read(*[2.0 + 0.5 * i for i in range(30)])   # looked for too early
    ops += curve(form, PLAIN, 2, inverse=0.2) + read(2.5, 4.0, 11.5)
    # spans the slot can't have come by itself: a key and rounds that fit no frame, and a count of rounds about to wrap
    size = SIZE[form]
    for before, after in ((0, 0), (1, 1), (2, 2), (0, 2)):
        ops += curve(form, PLAIN, 2, before, after)
        for k in range(5):
            for rounds in (0, 1, 2, -1, -2, -3, 0x7FFFFFFF, -0x80000000):
                for f in (4.0, 8.0, 21.0, -9.0, -20.0):
                    if not runs_off(form, f, before, after):
                        ops += read(f, slot='yaslot %x %x 0 0 0 0 0 0' % (KEYS + k * size, rounds & 0xFFFFFFFF))
        ops += read(6.0, slot='yaslot %x 0 %s %s 3f800000 0 0 0' % (KEYS + size, bits(7.0), bits(9.0)))   # before its span
        ops += read(NAN, 6.0, slot='yaslot %x 0 %s %s 3f800000 0 0 0' % (KEYS + size, bits(5.0), bits(9.0)))
    return ops


def uneven(form):
    """Ends and a scale whose sums round, so their order shows; an end that is no number, gone round; keys that start late,
    looked for before the first, where the file has a pointer."""
    ops, how = [], dict(start=1.1, end=17.4, scale=1.01875)
    frames = [1.1 + 0.74 * i for i in range(-45, 115)]
    for ends in (1, 2):
        kept = [f for f in frames if not runs_off(form, f, ends, ends, **how)]
        ops += curve(form, PLAIN, 2, ends, ends, **how) + read(*kept) + read(*kept[::-3])
    ops += curve(form, PLAIN, 2, 1, 1, end=NAN, inverse=0.0625) + read(*STEPS[:12]) + read(*STEPS[9:])
    ops += ['yabytes %x %s' % (KEYS - 0x2C, '00' * 0x24), 'yabytes %x 00000000' % (KEYS - 4)]
    for way in range(3):
        for ends in (1, 2):
            ops += curve(form, [(k[0] + 3, *k[1:]) for k in PLAIN], way, ends, ends, end=21.0)
            for f in (2.0, 3.0, 4.5, 21.5, 37.5, 38.5):
                ops += [] if runs_off(form, f, ends, ends, end=21.0) else read(f)
    return ops


# The end of the part of the file the keys are in (the original goes on into the file's next part), and the last bytes
# before that part that nothing reads any more. All of it but the curve and its keys is made 0.
PART, PART_END, BEFORE_PART = 0x44, 0x1EDC, 0x28
EMPTY = ['yabytes %x %s' % (a, '00' * (b - a)) for a, b in ((PART, CURVE), (CURVE + 0x24, POINTER), (KEYS + 0x80, PART_END))]


def past_end(form):
    """A frame past every number from the keys to the end of their part, as a key would store it: ours stops there, and
    the original at the greatest number of all, put just after."""
    most = {1: 0xFFF, 2: 0xFF, 4: 0xFFFF, 5: 0xFF, 7: 0xFFF}[form]
    unit = 16.0 / most
    return EMPTY + (curve(form, PLAIN, 0, 1, 1, scale=unit * (32 if form == 4 else 1)) + ['yabytes %x %s' % (PART_END, 'ff' * 24)] +
            read(2.0 + 16.0 + (most - 0.5) * unit))


def endless(form, frame, ends, **how):
    """A frame that is not finite among keys that are floats: the search ends at the first number that is none, put just
    after the part and just before it."""
    return EMPTY + (curve(form, PLAIN, 0, ends, ends, **how) + ['yabytes %x %s' % (PART_END, '0000c07f' * 8), 'yabytes %x %s' % (BEFORE_PART, '0000c07f' * 7)] +
            read(frame))


CASES = []
for _form in range(8):
    CASES += [(FILE + main_ops(_form), None), (FILE + held(_form), None), (FILE + uneven(_form), None)]

# Where the search leaves the keys and doesn't come back.
STOPS = [(FILE + past_end(f), 'ours@%x' % at) for f, at in ((1, 0x67ED68), (2, 0x67E660), (4, 0x67DB34), (5, 0x67D454), (7, 0x67CA34))]
for _form, _up, _down, _back_down, _back_up in ((0, 0x67F294, 0x67F27C, 0x67F118, 0x67F134), (3, 0x67E03C, 0x67E024, 0x67DEC4, 0x67DEE0),
                                                (6, 0x67CF2C, 0x67CF14, 0x67CDBC, 0x67CDD8)):
    STOPS += [(FILE + endless(_form, INF, 1), 'ours@%x' % _up), (FILE + endless(_form, -INF, 1), 'ours@%x' % _down),
              (FILE + endless(_form, INF, 2), 'ours@%x' % _back_down),
              (FILE + endless(_form, 20.0, 2, end=INF, inverse=0.0625), 'ours@%x' % _back_up)]
# Searches nothing ends: the original runs through its heap and faults (runs_off).
STOPS += [(FILE + curve(f, PLAIN, 2, n, n) + read(x), 'fault@%x' % at) for f, x, n, at in (
    (1, INF, 1, 0x67ED68), (1, 33.99, 2, 0x67EB4C), (2, 33.99, 2, 0x67E430), (4, 33.99, 2, 0x67D938), (5, 33.99, 2, 0x67D214), (7, 33.99, 2, 0x67C834))]
# more rounds than the frame has gone: the number looked for is below 0, and only its 32nds keep the sign
STOPS += [(FILE + curve(4, PLAIN, 2, 1, 1, inverse=0.2) + read(19.0), 'fault@67db34')]
FUNCTIONS = [(0x005670D8, 192),
             (0x0067EF3C, 1132), (0x0067E914, 1576), (0x0067E1FC, 1612), (0x0067DCE0, 1136), (0x0067D700, 1504), (0x0067CFE0, 1640),
             (0x0067CBE0, 1024), (0x0067C5FC, 1508),
             (0x0067A334, 476), (0x0067A120, 532), (0x00679EFC, 548), (0x00679D10, 492), (0x00679AEC, 548), (0x006798D0, 540),
             (0x006796F4, 476), (0x006794E0, 532),
             (0x0067C4C0, 316), (0x0067C2C8, 504), (0x0067C0A8, 544), (0x0067BF6C, 316), (0x0067BD88, 484), (0x0067BB60, 552),
             (0x0067BA30, 304), (0x0067B868, 456),
             (0x0067939C, 324), (0x006791A4, 504), (0x00678F84, 544), (0x00678E40, 324), (0x00678C5C, 484), (0x00678A34, 552),
             (0x006788F8, 316), (0x00678718, 480)]


@test('startup_curve_keys', sources=startup_run.SOURCES + ME)
def curve_keys(c):
    startup_run.run(c, 'startup_curve_keys', [(NORMAL, o, s) for o, s in CASES], functions=FUNCTIONS, start=[FILE])


@test('startup_curve_keys_end', sources=startup_run.SOURCES + ME)
def curve_keys_end(c):
    startup_run.run(c, 'startup_curve_keys_end', [(NORMAL, o, s) for o, s in STOPS], functions=[], start=[FILE])
