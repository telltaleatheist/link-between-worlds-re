"""The frame's drawing (docs/startup-world.md, "The frame's drawing"): the framework's slot +0x68 (0x00323180) and what it
is made of, against the original after main and the framework's run (tests/objects/startup_frame_draw.py). The records and
commands of the frame's block are compared byte for byte, and what each screen's buffers are given to the driver as."""
import random
import struct

import startup_run
from check import test

ME = ['tests/differential/test_frame_draw.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x00323180, 296), (0x00496358, 80), (0x004963A8, 68), (0x0049F3C4, 20), (0x003CB588, 104), (0x003CB5F0, 1052),
             (0x004964F8, 324), (0x0049A020, 12), (0x00490B58, 8), (0x0049A018, 8), (0x0049AE4C, 12), (0x0049AAC8, 56),
             (0x0049AE58, 56), (0x0049AA90, 56), (0x00490B60, 12)]
START = ['run', 'mpause 0', 'fdblock 0']


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


ONE_CLASS = ('dead: the framework\'s own slot +0x30 made the manager, always of the class asked for, and the check\'s '
             'static guard is taken by the one thread that runs it')
DEAD = [(0x003231A8, 'held'), (0x003231E0, 'failed')]   # ONE_CLASS


@test('startup_frame_draw', sources=startup_run.SOURCES + ME)
def frame_draw(c):
    """The slot whole with each tree drawing nothing, one pair of words, and more; each bit of the clears' mask, the
    bottom screen left out, each of the three buffers, a paused tree; each draw layer's clear; the clear with drawn and
    edge colors and depths (NaN, the infinities, -0, just under and over 1) in every color and depth format, each flag;
    the picture's copy for each format from places drawn; and each null pointer it can read through."""
    rng = random.Random(348)
    edge = [0, 0x80000000, bits(1.0), bits(1.0) - 1, bits(1.0) + 1, bits(-0.5), bits(2.0), 0x7F800000, 0xFF800000, 0x7FC00000,
            0xFFC00000, 0x7F800001, 1, 0x80000001, bits(0.5), bits(127 / 255), bits(128 / 255), bits(0.3), 0x3EFFFFFF]
    value = lambda: rng.choice(edge) if rng.random() < 0.5 else bits(rng.random())
    slots = [['fddraw 0'], ['fddraw 1'], ['fddraw 5', 'fddraw 0'], ['fdput nobottom 1', 'fddraw 2'],
             ['mpause 1', 'fddraw 3'], ['fdblock 1', 'fddraw 4']]
    slots += [['fdput mask %x' % m, 'fddraw 2'] for m in (0, 1, 2, 4, 3, 5, 6, 0xFFFFFFF8)]
    slots += [['fdput frame %d' % n, 'fdput places %x %x %x %x' % tuple(rng.randrange(0, 0x40) for _ in range(4)),
               'fdput color %x %x %x %x' % tuple(value() for _ in range(4)), 'fddraw 3'] for n in (0, 1, 2)]
    layers = [['fdput mask %x' % m] + ['fdlayer %x' % n for n in (2, 3, 4, 5, 6, 7, 8, 9, 0xA, 0xB, 0xC, 0xD, 0xF, 0x10)]
              for m in (7, 0)]
    clears = []
    for form in (0, 1, 2, 3, 4, 5, 0xFF):
        for depth in (0, 1, 2, 3, 4):
            clears.append(['fdset 1 4 %x' % form, 'fdset 1 28 %x' % depth] + [
                x for f in (7, 1, 2, 4, 6, 3, 0, 8, 0xFFFFFFFF) for x in (
                    'fdset 1 %x %x' % (rng.choice((8, 0xC, 0x2C, 0x30)), rng.choice((0xF0, 0x190, 0x140, 0x100, 0x10000, 1))),
                    'fdclear %x %x %x %x %x %x %x' % ((f, rng.randrange(0, 256)) + tuple(value() for _ in range(5))))])
    for depth in (0, 2, 3):   # each edge as the depth, and as every color
        clears.append(['fdset 1 4 0', 'fdset 1 28 %x' % depth] +
                      ['fdclear 7 a5 %x %x %x %x %x' % ((e,) * 5) for e in edge])
    for form in (2, 3, 4):
        clears.append(['fdset 1 4 %x' % form] + ['fdclear 1 0 0 %x %x %x %x' % ((e,) * 4) for e in edge])
    fills = [['fdclear 7 1 %x %x %x %x %x' % tuple(value() for _ in range(5)), 'fdfill 7 0', 'fdfill 7 1', 'fdfill 4 1',
              'fdfill 1 1', 'fdfill 2 ff']]
    copies = [['fdset 0 4 %x' % form, 'fdset 0 5 %x' % block] + [
        'fdcopy %x %x %x %x' % (rng.randrange(0, 0x100), rng.randrange(0, 0x200), s, f)
        for s in (0x500, 0x501, 0x502, 0x503) for f in (0, 1)] + ['fdset 0 8 100', 'fdset 0 c 1a0', 'fdcopy 0 0 500 0']
        for form in (0, 1, 2, 3, 4, 5, 0xFF) for block in (0, 1)]
    cases = [(NORMAL, START + x) for x in slots + layers + clears + fills + copies]
    cases += [(NORMAL, START + x, 'fault@' + at) for at, x in (
        ('5ffc2c', ['fdblock 2', 'fddraw 0']), ('601f50', ['fdblock 2', 'fdfill 1 0']),
        ('5ffc2c', ['fdblock 2', 'fdcopy 0 0 500 0']), ('57d748', ['fdlayer 0']), ('57d748', ['fdlayer 11']))]
    cases += [(NORMAL, START + ['fdput tree 0', 'fddraw 0'], 'fault@490b68')]
    # a frame above 2: the original takes the word after the three buffers' ids for one
    cases += [(NORMAL, START + ['fdput frame 3', 'fdout %d' % w], 'ours@' + at) for w, at in enumerate(('49aae8', '49ae78', '49aab0'))]
    startup_run.run(c, 'startup_frame_draw', cases, functions=FUNCTIONS, dead=DEAD, start=START)
