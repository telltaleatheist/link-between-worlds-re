"""The frame's drawing (docs/startup-world.md, "The frame's drawing"): the framework's slot +0x68 (0x00323180) and what it
is made of, against the original after main and the framework's run (tests/objects/startup_frame_draw.py). The records and
commands of the frame's block are compared byte for byte, and what each screen's buffers are given to the driver as."""
import random
import struct

import startup_run
from check import test
from test_game_ui_setup import BASE

ME = ['tests/differential/test_frame_draw.py', 'tests/differential/test_game_ui_setup.py']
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


# What each screen's drawing opens with (ALBW-349).
OPEN_FUNCTIONS = [
    (0x0014A40C, 0x194), (0x0014B3D8, 0x220), (0x00580CDC, 0x74), (0x0048AD94, 80), (0x0048AD08, 0x88), (0x004927C8, 0xA8),
    (0x00494F50, 16), (0x00496F2C, 36), (0x0048B130, 0xB8), (0x004952C0, 16), (0x00495028, 8), (0x0048AF10, 68), (0x0048AFA8, 68),
    (0x0048AE70, 68), (0x00323BFC, 0x88), (0x00539418, 0xB4), (0x00495090, 16), (0x00495080, 16), (0x00497DBC, 0xB8),
    (0x004950C4, 36), (0x00495130, 0xB4), (0x00496A28, 0x8C), (0x004979CC, 0x3C8), (0x004A1828, 0x34), (0x004968B4, 164),
    (0x00601354, 36), (0x00496CBC, 16), (0x003A10E0, 0x8C), (0x00491D78, 264), (0x005630C8, 0xA4), (0x0057EAC0, 60), (0x0025D86C, 4)]
# After 0x0012DCF4, the interface's part, which is not ported: ours stops there ('notported@12dcf4').
OPEN_WAIVE = [(0x0014A444, 'run')]
DRAW = ['primheap 80000', 'primsing 1', 'primprep 1 b', 'mpause 0', 'fdblock 0', 'fdlayer 6', 'fdfresh']
FADERS = ['run', 'rtask 80000', 'fset'] + DRAW   # FaderNone in the place of those with layouts
LOADING = BASE + ['rgui 0 1', 'fset 1', 'fdui'] + DRAW   # the set with the loading fader the start-up uses
TOP, BOTTOM = (0, 0, 400, 240), (0, 0, 320, 240)


def view(rect, posture=1):
    return 'fdview %x %x %x %x %x' % (*(bits(float(v)) for v in rect), posture)


@test('startup_frame_opening', sources=startup_run.SOURCES + ME)
def frame_opening(c):
    """What each screen's drawing opens with: the fader set's draw (0x0014A40C) with no fader on, the first on at each
    depth of its fade, and others that draw nothing; the list's covers (0x0014B3D8) for both flags; each over viewports of
    every posture on both screens' targets, and with every null it can read through. Then the primitive renderer by itself:
    every kind it can be set to after every other, each mesh after each, quads upright and turned, with edge floats. And the
    matrix of a turned quad (0x00491D78) for turns about every axis."""
    rng = random.Random(349)
    edge = [0, 0x80000000, bits(1.0), bits(-1.0), 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 1, 0x80000001, bits(0.5), bits(1e-20),
            bits(3e30), 0x00800000]
    value = lambda: rng.choice(edge) if rng.random() < 0.3 else bits(rng.uniform(-400, 400))
    color = lambda: '%x %x %x %x' % tuple(value() if rng.random() < 0.3 else bits(rng.random()) for _ in range(4))
    amounts = (0, bits(0.25), bits(0.5) - 1, bits(0.5), bits(1.0), 0x80000000, 0x7FC00000, 0xFF800000, 1)
    loading = [[view(TOP)] + [x for a in amounts for x in ('rcov 0 %x 1' % a, 'fdopen 2 1')],
               [x for r, layer in ((TOP, 6), (BOTTOM, 9)) for p in range(1, 8, 2)
                for x in (view(r, p), 'fdlayer %x' % layer, 'rcov 0 %x 3' % bits(0.4), 'fdopen 2 1', 'rcov c %x 1' % bits(0.5), 'fdopen 2 1')]]
    cases = [(NORMAL, LOADING + x) for x in loading]
    cases += [(NORMAL, LOADING + [view(TOP), 'rcov 0 %x 1' % bits(0.5), 'fdopen 0 1'], 'notported@12db6c'),
              (NORMAL, LOADING[:-8] + DRAW + [view(TOP), 'fdopen 0 1'], 'notported@12dcf4'),
              (NORMAL, LOADING[:-8] + DRAW + [view(TOP), 'fdopen 2 1'], 'notported@12d9a8')]
    turns = [[view(r, p), 'fdlayer %x' % layer, 'rcov c 0 1', 'fdopen %x 1' % screen, 'rcent', 'rcent 0 1 3 0', 'fdtint ' + color(), 'fdcovers 1 1']
             for r, layer, screen in ((TOP, 6, 0), (BOTTOM, 9, 2)) for p in range(8)]
    turns += [[view([rng.uniform(-50, 500) for _ in range(4)], rng.randrange(0, 7)), 'rcent', 'rcent 0 1 2 0', 'fdtint ' + color(), 'fdcovers 0 1']
              for _ in range(6)]
    turns += [['fdview %x %x %x %x 1' % tuple(value() for _ in range(4)), 'rcent', 'rcent 0 1 2 0', 'fdcovers 0 1'] for _ in range(8)]
    on = ['rcov c 0 1']
    ops = [sum(turns[n:n + 5], []) for n in range(0, len(turns), 5)]
    ops += [[view(TOP), 'fdopen 0 1', 'fdopen 2 1', 'fdopen 1 0'], [view(TOP), 'fdnone 6', 'fdcovers 0 1', 'fdcovers 1 1'],
            [view(TOP), 'fdnone 3'] + on + ['fdopen 2 1'], [view(TOP), 'fdcovers 0 1', 'fdcovers 1 0'] + [
        x for flags in (0, 1, 2, 3, 1, 0xFE) for x in ('rcent 0 1 %x 0' % flags, 'fdtint ' + color(), 'fdcovers 0 1', 'fdcovers 1 1')]]
    cases += [(NORMAL, FADERS + x) for x in ops]
    cover = ['rcent 0 1 3 0']
    cases += [(NORMAL, FADERS + [view(TOP)] + x, 'fault@' + at) for at, x in (
        ('14a468', ['fdnone 4', 'fdopen 2 1']), ('14a46c', ['fdnone 5', 'fdopen 2 1']), ('14b3f4', ['fdnone 4', 'fdcovers 1 1']),
        ('580ae8', on + ['fdopen 2 0']), ('492810', cover + ['fdcovers 1 0']),
        ('580d28', on + ['fdnone 2', 'fdopen 2 1']), ('580d28', cover + ['fdnone 2', 'fdcovers 1 1']),
        ('494f50', on + ['fdnone 0', 'fdopen 2 1']), ('494f54', cover + ['fdnone 1', 'fdcovers 1 1']),
        ('563bb4', on + ['fdblock 2', 'fdopen 2 1']), ('5624fc', on + ['fdnone 3', 'fdblock 2', 'fdopen 2 1']),
        ('497e08', ['fdblock 2', 'fdbegin']))]
    cases += [(NORMAL, FADERS + [view(TOP), 'rcov %x %x 1' % (i, bits(0.5)), 'fdopen 2 1'], 'notported@' + at) for i, at in (
        (1, '37a9e8'), (4, '3aa330'), (5, '3c2184'), (7, '3aef7c'), (0xB, '3bc218'), (0xD, '3bc77c'), (0xE, '34b520'))]
    quad = lambda turned: 'fdquad %d ' % turned + ' '.join('%x' % value() for _ in range(13))
    kinds = [(k, p) for k in range(4) for p in ((0, 1, 2) if k == 1 else (0,))]
    alone = [['fdbegin'] + [quad(rng.randrange(0, 2)) for _ in range(6)] + ['fdend', quad(0)] for _ in range(4)]
    alone.append(['fdbegin', 'fdkind 1 1'] + ['fdkind %d %d' % x for a in kinds for b in kinds if a != (1, 0) != b for x in (a, b)] + ['fdend'])
    alone.append(['fdbegin'] + ['fdmesh %x' % m for m in (0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 0)] + ['fdconst 2 5', 'fdconst 2 b', 'fdmesh 2', 'fdmesh 0', 'fdkind 2 0', 'fdmesh 1', 'fdkind 0 0', quad(1), 'fdend'])
    near = lambda n: bits(rng.choice((0.0, -0.0, 1.0)) if rng.random() < 0.15 else rng.uniform(-n, n))
    alone.append(['fdsrt ' + ' '.join('%x' % near(n) for n in (400, 7, 400) for _ in range(3)) for _ in range(60)])
    placed = FADERS + [view((3, 5, 200, 120)), 'rcent 0 1 1 0', 'fdcovers 1 1']   # with a view and a projection
    cases += [(NORMAL, placed + x) for x in alone]
    cases += [(NORMAL, FADERS + ['fdbegin', 'fdkind 1 1', 'fdkind 1 0'], 'fault@497cec'), (NORMAL, FADERS + ['fdnone 0', 'fdbegin'], 'fault@495090'),
              (NORMAL, FADERS + ['fdnone 1', quad(0)], 'fault@4951cc')]
    startup_run.run(c, 'startup_frame_opening', cases, functions=OPEN_FUNCTIONS, waive=OPEN_WAIVE, start=FADERS)
