"""The frame's drawing (docs/startup-world.md, "The frame's drawing"): the framework's slot +0x68 (0x00323180) and what it
is made of, against the original after main and the framework's run (tests/objects/startup_frame_draw.py). The records and
commands of the frame's block are compared byte for byte, and what each screen's buffers are given to the driver as."""
import math
import random
import struct

import startup_run
import test_layout_anim as anim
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
    (0x0048AE70, 68), (0x00323BFC, 0x88), (0x0034B520, 0x60), (0x00539418, 0xB4), (0x00495090, 16), (0x00495080, 16), (0x00497DBC, 0xB8),
    (0x004950C4, 36), (0x00495130, 0xB4), (0x00496A28, 0x8C), (0x004979CC, 0x3C8), (0x004A1828, 0x34), (0x004968B4, 164),
    (0x00601354, 36), (0x00496CBC, 16), (0x003A10E0, 0x8C), (0x00491D78, 264), (0x005630C8, 0xA4), (0x0057EAC0, 60), (0x0025D86C, 4)]
DRAW = ['primheap 80000', 'primsing 1', 'primprep 1 b', 'mpause 0', 'fdblock 0', 'fdlayer 6', 'fdfresh']
FADERS = ['run', 'rtask 80000', 'fset'] + DRAW   # FaderNone in the place of those with layouts
LOADING = BASE + ['rgui 0 1', 'fset 1', 'fdui'] + DRAW   # the set with the loading fader the start-up uses
TOP, BOTTOM = (0, 0, 400, 240), (0, 0, 320, 240)


def view(rect, posture=1):
    return 'fdview %x %x %x %x %x' % (*(bits(float(v)) for v in rect), posture)


@test('startup_frame_opening', sources=startup_run.SOURCES + ME)
def frame_opening(c):
    """What each screen's drawing opens with: the fader set's draw (0x0014A40C) with no fader on, the first on at each
    depth of its fade, the start-up's own fader, and others that draw nothing; the list's covers (0x0014B3D8) for both flags; each over viewports of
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
    cases += [(NORMAL, LOADING + [view(TOP), 'rcov 0 %x 1' % bits(0.5), 'fdopen 0 1'], 'fault@1150c0'),
              (NORMAL, LOADING[:-8] + DRAW + ['fdclean', view(TOP), 'fdopen 0 1', 'rcov 0 %x 1' % bits(0.5), 'fdopen 0 1', 'fdopen 1 1']),
              (NORMAL, LOADING[:-8] + DRAW + ['fdclean', view(BOTTOM), 'fdlayer 9', 'fdopen 2 1'])]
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
    # the start-up's own fader: each depth of its fade, on both screens' targets in every posture
    cases += [(NORMAL, FADERS + [view(TOP)] + [x for a in amounts for x in ('rcov e %x 1' % a, 'fdopen 2 1')]),
              (NORMAL, FADERS + ['rcov e %x 3' % bits(0.4)] + [x for r, layer in ((TOP, 6), (BOTTOM, 9)) for p in range(1, 8, 2)
                                                               for x in (view(r, p), 'fdlayer %x' % layer, 'fdopen %d 1' % (2 * (layer == 9)))])]
    cover = ['rcent 0 1 3 0']
    cases += [(NORMAL, FADERS + [view(TOP)] + x, 'fault@' + at) for at, x in (
        ('14a468', ['fdnone 4', 'fdopen 2 1']), ('14a46c', ['fdnone 5', 'fdopen 2 1']), ('14b3f4', ['fdnone 4', 'fdcovers 1 1']),
        ('580ae8', on + ['fdopen 2 0']), ('492810', cover + ['fdcovers 1 0']),
        ('580d28', on + ['fdnone 2', 'fdopen 2 1']), ('580d28', cover + ['fdnone 2', 'fdcovers 1 1']),
        ('494f50', on + ['fdnone 0', 'fdopen 2 1']), ('494f54', cover + ['fdnone 1', 'fdcovers 1 1']),
        ('563bb4', on + ['fdblock 2', 'fdopen 2 1']), ('5624fc', on + ['fdnone 3', 'fdblock 2', 'fdopen 2 1']),
        ('497e08', ['fdblock 2', 'fdbegin']))]
    cases.append((NORMAL, FADERS + [view(TOP), 'rcov d %x 1' % bits(0.5), 'fdopen 2 1'], 'notported@3bc77c'))
    quad = lambda turned: 'fdquad %d ' % turned + ' '.join('%x' % value() for _ in range(13))
    kinds = [(k, p) for k in range(4) for p in ((0, 1, 2) if k == 1 else (0,))]
    alone = [['fdbegin'] + [quad(rng.randrange(0, 2)) for _ in range(6)] + ['fdend', quad(0)] for _ in range(4)]
    alone.append(['fdbegin', 'fdkind 1 1'] + ['fdkind %d %d' % x for a in kinds for b in kinds if a != (1, 0) != b for x in (a, b)] + ['fdend'])
    alone.append(['fdbegin'] + ['fdmesh %x' % m for m in (0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 0)] + ['fdconst 2 5', 'fdconst 2 b', 'fdmesh 2', 'fdmesh 0', 'fdkind 2 0', 'fdmesh 1', 'fdkind 0 0', quad(1), 'fdend'])
    alone.append(['fdbegin'] + ['fdkind 2 0'] * 2 + ['fdmesh 1', 'fdend'])   # lines after lines
    near = lambda n: bits(rng.choice((0.0, -0.0, 1.0)) if rng.random() < 0.15 else rng.uniform(-n, n))
    alone.append(['fdsrt ' + ' '.join('%x' % near(n) for n in (400, 7, 400) for _ in range(3)) for _ in range(60)])
    placed = FADERS + [view((3, 5, 200, 120)), 'rcent 0 1 1 0', 'fdcovers 1 1']   # with a view and a projection
    cases += [(NORMAL, placed + x) for x in alone]
    cases += [(NORMAL, FADERS + ['fdbegin', 'fdkind 1 1', 'fdkind 1 0'], 'fault@497cec'), (NORMAL, FADERS + ['fdnone 0', 'fdbegin'], 'fault@495090'),
              (NORMAL, FADERS + ['fdnone 1', quad(0)], 'fault@4951cc')]
    startup_run.run(c, 'startup_frame_opening', cases, functions=OPEN_FUNCTIONS, start=FADERS)


COVER_FUNCTIONS = [
    (0x0037A9E8, 864), (0x003AA330, 508), (0x003C2184, 112), (0x003BC218, 144), (0x003A0464, 180), (0x003BC9B4, 192), (0x00462A34, 108),
    (0x00462AA0, 96), (0x003AEF7C, 320), (0x00532CC0, 688), (0x0048ADE4, 128), (0x0048AFEC, 84), (0x0048AF54, 84),
    (0x0048AEB8, 84), (0x0048B2A8, 112), (0x00494FFC, 44), (0x00496F50, 156), (0x004951F0, 208), (0x00496ABC, 348), (0x0048C55C, 52),
    (0x0048AC50, 12)]
_through = lambda first, last: [(a, 'run') for a in range(first, last + 4, 4)]
COVER_WAIVE = [
    *_through(0x003AA37C, 0x003AA3D0), *_through(0x003AA3E0, 0x003AA3E8),   # from the stops at 0x003AA37C and 0x003BB8EC on
    # each state's step stops but the last's, for which the cover has left at 0x003AA43C
    *_through(0x003AA4F4, 0x003AA520),
    # the states' steps are plain functions: the table at 0x006A4AF4 the constructor 0x003AA5D0 copies has no virtual one
    (0x003AA4DC, 'failed'), *_through(0x003AA4E0, 0x003AA4E8),
    (0x00532DEC, 'held'), (0x00496AF4, 'held')]   # a static's guard, always taken by the one thread that draws
AMOUNTS = (0, bits(0.25), bits(0.5) - 1, bits(0.5), bits(1.0), 0x80000000, 0x7FC00000, 0xFF800000, 1, bits(-0.25), bits(1.5))


@test('startup_fader_covers', sources=startup_run.SOURCES + ME + ['tests/differential/test_layout_anim.py'])
def fader_covers(c):
    """Each fader's cover (slot +0x6C) on each screen, at each depth of its fade and in each part of it. The circle on Link from
    either eye's camera, with him and the camera moved; the plain colors; the mosaics and the loading fader with no picture, with
    one not taken yet and with one, whole or fading; the two that bring their node in and send it out, from every state and next
    state of it. The captured picture alone for each eye, mode, strength and viewport, a textured quad by itself, upright and
    turned, with a picture of another class; each choice of colors written; and every null."""
    rng = random.Random(383)
    ranim = anim.ranim
    base = RENDER_TASK + ['fset 1', 'rgx 1', 'rcfg 40', 'rsing 0'] + DRAW + [view(TOP), 'lypick 0 0']
    shots = [ranim('ui'), ranim('froom', 0x140294)]
    bare = base + ['fdui']
    link = lambda *at: ranim('link', 0x7F, 1, *at)
    each = lambda i, screens=(0, 1, 2), states=(1, 2, 3), amounts=AMOUNTS: [
        x for s in states for a in amounts for n in screens for x in ('rcov %x %x %x' % (i, a, s), 'fdopen %x 1' % n)]
    # the circle
    cases = [(NORMAL, bare + [link(0.5, 1.0, -2.0)] + each(1, states=(1, 3)))]
    moved = []
    for eye in (0, 1, 2):
        for at in ((0.0, 0.0, 0.0), (-37.5, 4.25, 118.0), (1e6, -3e-5, -12.0)):
            moved += [link(*at), 'fdeye 0 %x %x' % (bits(rng.uniform(-9, 9)), bits(rng.uniform(-1, 1))), 'lypick %x 0' % eye,
                      'rcov 1 %x 1' % bits(rng.uniform(0, 0.5)), 'fdopen 0 1']
    cases.append((NORMAL, bare + moved))
    circle = ['rcov 1 %x 1' % bits(0.25), 'fdopen 0 1']
    cases += [(NORMAL, x, 'fault@' + at) for at, x in (
        ('37aab0', bare + [ranim('link', 0, 1, 0, 0, 0)] + circle), ('37aab4', bare + [ranim('link', 0x7D, 1, 0, 0, 0)] + circle),
        ('37ab44', bare + [link(0, 0, 0), 'fdgone 4'] + circle), ('1151ec', bare + [link(0, 0, 0), 'fdgone b'] + circle),
        ('57d5cc', base[:-1] + ['fdui', link(0, 0, 0)] + circle))]
    # plain colors
    colors = [[bits(rng.random()) for _ in range(4)] for _ in range(3)] + [[0x7FC00000, 0x80000000, 0xFF800000, 0]]
    for i in (5, 6):
        cases.append((NORMAL, bare + each(i, states=(1,)) + [x for v in colors for x in (
            'fdfade %x c %x %x %x %x' % (i, *v), 'fdopen 0 1')]))
    # with no picture, and with one not taken
    for i in (7, 8, 9, 0xA):
        cases.append((NORMAL, bare + each(i, amounts=AMOUNTS[:5]) + ['fdfade %x 1d4 1' % i] + [
            x for s in (0, 1) for x in ['fdfade %x 50 %x' % (i, s)] + each(i, states=(1,), amounts=AMOUNTS[:2])]))
    cases.append((NORMAL, bare + each(0xB) + ['fdfade b 1d4 1', 'fdfade b 50 1'] + each(0xB, amounts=AMOUNTS[:1])))
    # the mosaics' picture
    for i, given, mode in ((7, 0, 0), (7, 0, 1), (7, 0, 2), (8, 1, 1)):
        ops = [ranim('make', 2, given, mode, 1), 'fdtask 1b8 1', 'fdfade %x 80' % i, 'fdfade %x 50 2' % i, 'fdfade %x 1d4 1' % i, 'fdui']
        for m90, m91, state in ((0, 0, 1), (4, 0, 1), (4, 1, 1), (4, 5, 3), (4, 0, 3), (4, 0xFE, 3), (4, 8, 2), (5, 3, 3)):
            ops += ['fdfade %x 90 %x' % (i, m90), 'fdfade %x 91 %x' % (i, m91), 'rcov %x %x %x' % (i, bits(0.3), state)] + \
                ['fdopen %x 1' % n for n in (0, 1, 2)]
        cases.append((NORMAL, base + shots + ops + ['fdfade %x 1d4 ffffffff' % i, 'fdfade %x 92 5' % i, 'fdopen 0 1', 'fdfade %x 1d4 0' % i, 'fdopen 0 1']))
    # the loading fader: its state's step where it covers the screen, and none in its last
    cases.append((NORMAL, bare + ['fdleft 4', 'fdfade 4 214 5'] + each(4, amounts=AMOUNTS[:4]) + ['fdleft 4', 'fdfade 4 1d4 1', 'fdfade 4 50 1'] +
                  each(4, states=(1, 3), amounts=AMOUNTS[:2]) + ['fdfade 4 1d4 ffffffff', 'fdfade 4 50 2'] +
                  each(4, states=(1, 3), amounts=AMOUNTS[:2]) + ['fdfade 4 214 0'] + each(4, states=(1, 3), amounts=AMOUNTS[:2]) + ['fdleft 4', 'fdfade 4 1d4 0'] +
                  [x for more in ([], ['rzput o60 0'], ['fdfade 4 d']) for x in more + each(4, states=(2,), amounts=AMOUNTS[:2]) + ['fdleft 4']]))
    for state, at in enumerate(('3aa098', '3aa594', '3a9fb0', '3a9ff8', '3aa540')):
        cases.append((NORMAL, bare + ['fdfade 4 214 %x' % state, 'rcov 4 %x 2' % bits(0.5), 'fdopen %x 1' % (state % 3)], 'notported@' + at))
    ready = lambda i: ['fdfade %x 1d4 1' % i, 'fdfade %x 50 2' % i, 'rcov %x %x 1' % (i, bits(0.5))]
    cases += [(NORMAL, bare + ready(i) + ['fdopen %x 1' % n], 'notported@' + at) for i, n, at in (
        (4, 0, '3aa37c'), (4, 1, '3bb8ec'), (0xB, 0, '3bb8ec'), (0xB, 1, '3bb8ec'))]
    # the nodes brought in and sent out
    nodes = [ranim('ui'), ranim('theirs')]   # after the interface's three: the steps' icon, the circle, the plain icon
    for i, n in ((2, 4), (3, 5)):
        ops = ['fdleft %x' % i]
        for a in range(5):
            for b in range(5):
                for s in (1, 2, 3):
                    ops += [ranim('nset', n, 0xD, a), ranim('nset', n, 0xE, b)] + [
                        ranim('nset', n, at, v) for at, v in ((0x84, 2.0), (0x88, 3.0), (0x8C, 4.0)) if i == 2] + [
                        'rcov %x %x %x' % (i, bits(0.6 if s == 2 else 0.3), s), 'fdopen %x 1' % rng.randrange(0, 2), 'fdleft %x' % i]
            cases.append((NORMAL, base + nodes + ['fdui'] + ops))
            ops = []
        cases.append((NORMAL, bare + each(i, screens=(2,)) + each(i, screens=(0,), states=(2,))))
    cases.append((NORMAL, bare + ['fdfade 2 0'] + each(2, amounts=AMOUNTS[:2])))
    # nothing where something is read
    cases += [(NORMAL, bare + x, 'fault@' + at) for at, x in (
        ('3a04d4', ['fdfade 3 0', 'rcov 3 0 1', 'fdopen 2 1']), ('3af048', ['fdfade 7 0', 'rcov 7 0 1', 'fdopen 2 1']),
        ('3aefc4', ['fdfade 7 0', 'fdfade 7 1d4 1', 'rcov 7 0 1', 'fdopen 0 1']), ('3bc23c', ['fdfade b 0', 'fdfade b 1d4 1', 'rcov b 0 1', 'fdopen 0 1']),
        ('3aa368', ['fdfade 4 0', 'fdfade 4 1d4 1', 'rcov 4 0 1', 'fdopen 0 1']))]
    # the picture alone
    ready = lambda given, mode: base + shots + [ranim('make', 2, given, mode, 1), ranim('capture', 2, 2), 'fdtask 1b8 1']
    placed = ['rcent 0 1 1 0', 'fdcovers 1 1']   # with a view and a projection
    for given, mode in ((0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (1, 2)):
        cases.append((NORMAL, ready(given, mode) + placed + [x for left in (0, 1) for x in [
            'fdlay %x %x' % (left, a) for a in (0, bits(0.5), bits(1.0), 0x7FC00000)]] + [x for r, p in (
                (BOTTOM, 1), ((7, 9, 107, 61), 2), ((400, 240, 0, 0), 3), ((-3.5, 0.25, 512, 1e-3), 0)) for x in (
                    view(r, p), 'fdtask 1b8 1', 'fdlay 1 %x' % bits(0.7))] + [x for s in (0, 1, 3) for x in (ranim('capture', 2, s), 'fdlay 1 0')]))
    cases += [(NORMAL, ready(0, mode) + x, 'fault@' + at) for at, mode, x in (
        ('532d00', 1, ['fdpic 0 0', 'fdlay 1 0']), ('532d60', 1, ['fdpic 0 1', 'fdlay 1 0']), ('532d60', 2, ['fdpic 1 1', 'fdlay 0 0']),
        ('532dc8', 0, ['fdpic 1 0', 'fdlay 0 0']), ('532e50', 0, ['fdtask 1b8 0', 'fdlay 1 0']), ('532e4c', 0, ['fdgone 6', 'fdlay 1 0']))]
    # a textured quad
    value = lambda: rng.choice((0, 0x80000000, bits(1.0), 0x7F800000, 0x7FC00000, 1)) if rng.random() < 0.2 else bits(rng.uniform(-400, 400))
    quad = lambda p, turned: 'fdtex %x %x ' % (p, turned) + ' '.join('%x' % value() for _ in range(17))
    cases.append((NORMAL, bare + placed + ['fdbegin'] + [quad(p, t) for p in (1, 2, 2, 1) for t in (0, 1)] + ['fdend', 'fdorigin'] + [
        'fdcolor %x %x %x %x' % (n & 1, n >> 1 & 1, n >> 2 & 1, n >> 3) for n in range(16)]))
    cases.append((NORMAL, bare + placed + ['fdbegin', quad(0, 0), 'fdend']))   # as none, which is what it was last given
    cases.append((NORMAL, bare + placed + ['fdbegin', quad(1, 0), quad(0, 0)], 'fault@497cec'))
    startup_run.run(c, 'startup_fader_covers', cases, functions=COVER_FUNCTIONS, waive=COVER_WAIVE, start=RENDER_TASK)


TOP_FUNCTIONS = [
    (0x0014C108, 1760), (0x0014B258, 252), (0x0012E6EC, 24), (0x0012DCF4, 464), (0x0012DB6C, 388), (0x0012D8DC, 200),
    (0x003E23F4, 956), (0x00462B00, 320), (0x001150B0, 8), (0x0041F7DC, 12)]   # 0x005FFDC0 and 0x005FF064: test_gpu_memory.py
TOP_WAIVE = [   # after a stop: the same bit of +0x214 or +0x218 has sent the draw to a part not ported, or with nothing to draw, before
    (0x0014C170, 'failed'), (0x0014C174, 'run'), (0x0014C178, 'run'), (0x0014C17C, 'run'),   # bit 0 of +0x218: 0x002C30E8
    (0x0014C1B8, 'failed'), (0x0014C1BC, 'run'), (0x0014C1C0, 'run'), (0x0014C1C4, 'run'),
    (0x0014C1A8, 'held'), (0x0014C1AC, 'held'),   # bit 0 of +0x214: 0x0013066C; its way on is startup_layers_recorded's
    (0x0014C1D0, 'failed'), (0x0014C1D4, 'run'), (0x0014C1D8, 'run'), (0x0014C1DC, 'run'), (0x0014C1E0, 'run')]   # bit 2 of +0x218
TOP_DEAD = [
    # the loop's own test keeps the place below the count, so nothing is read past it, and there is one to take away
    (0x0014C208, 'held'), (0x0014C20C, 'held'), (0x0014C524, 'held'), (0x0014C528, 'held'),
    *[(a, 'held') for a in (0x0014C2C0, 0x0014C2C8, 0x0014C2D0, 0x0014C3C4, 0x0014C3CC, 0x0014C3D4, 0x0014C5D4, 0x0014C5DC, 0x0014C5E4,
                            0x0014C6E0, 0x0014C6E8, 0x0014C6F0)],
    (0x0012DE44, 'held'),   # an empty list has left at 0x0012DD9C
    (0x0012DE54, 'failed'), (0x0012DE58, 'held'), (0x0012DE5C, 'failed'),   # the loop runs below the count
    # 0x0012DB6C's own list: made empty with room for 0x40, then one node put in it
    (0x0012DBBC, 'held'), (0x0012DC70, 'held'), (0x0012DC80, 'failed'), (0x0012DC84, 'held'), (0x0012DC88, 'failed'), (0x0012DCB0, 'held')]
RENDER_TASK = anim.base(anim.GAME, heap='800000')


def eyes_cases():
    """0x003E23F4 with projections and views drawn, both ways, the depth before, at and past the far plane, the slider up, down
    and turned off."""
    rng = random.Random(350)
    out = []
    for slider, off in ((bits(1.0), 0), (bits(0.35), 0), (0, 0), (bits(1.0), 1)):
        ops = ['sl3d %x %x' % (slider, off)]
        for i in range(24):
            near, far = rng.uniform(0.05, 2.0), rng.uniform(5.0, 900.0)
            p = [0.0] * 16
            p[0], p[5], p[2], p[6] = rng.uniform(0.5, 4), rng.uniform(0.5, 4), rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4)
            p[10], p[11], p[14] = far / (far - near), near * far / (far - near), -1.0
            a = rng.uniform(-3, 3)
            v = [math.cos(a), 0.0, -math.sin(a), rng.uniform(-9, 9), 0.0, 1.0, 0.0, rng.uniform(-9, 9),
                 math.sin(a), 0.0, math.cos(a), rng.uniform(-40, 9)]
            depth = (rng.uniform(near, far), far * 1.5, near * 0.5)[i % 3] if i < 21 else (0.0, -3.0, 1e-3)[i - 21]
            ops.append('fdeyes ' + ' '.join('%x' % w for w in [bits(depth), bits(rng.random()), i & 1, bits(rng.uniform(0, 0.1))] +
                                            [bits(x) for x in p + v]))
        out.append(ops)
    return out


@test('startup_top_draw', sources=startup_run.SOURCES + ME + ['tests/differential/test_layout_anim.py'])
def top_draw(c):
    """The top screen's draw whole while the faders cover the screen and while they do not, each part of the scene left out or
    stopped at; the pictures waiting copied each way; the demo's color. The interface's part of it: no node of the top screen's,
    one, and several, drawn or not, the circle wipe on Link, and the loading icon. The eyes made, and the list's records."""
    ranim = anim.ranim
    start = RENDER_TASK + ['fset 1'] + DRAW + ['fdclean', view(TOP), 'fdtask 1bc 1']
    shown = lambda n, order=8: [ranim('nset', n, 0x68, order), ranim('nset', n, 0x18, 3), ranim('call', n, 0x24), ranim('list', n)]
    wipe = [ranim('ui'), ranim('theirs'), ranim('node', 7)] + shown(6)   # after the interface's three and the faders'
    late = [ranim('late')]
    out = ['fdtask 214 3', 'fdtask 218 7']
    cases = [(NORMAL, RENDER_TASK + x) for x in eyes_cases()]
    bad = 'fdeyes 3f800000 %s 0 0 ' + ' '.join(['3f800000'] * 28)
    cases += [(NORMAL, RENDER_TASK + [bad % s], 'fault@' + at) for s, at in (('3f800001', '3e2448'), ('bf800000', '3e2448'))]
    ends = ['fdends 0', 'fdends 0', 'fdlayer 6', 'fdends 1']
    for b in (0, 1):
        ends += ['fdkind 2 0', 'fdends 0', 'fdkind 0 0', 'fdends 0', 'fdopen34 1230 %x' % b, 'fdends 0', 'fdopen34 40 %x' % b,
                 'fdkind 2 0', 'fdends 0', 'fdkind 0 0', 'fdends 1']
    lines = ['fdlines ' + ' '.join('%x' % w for w in x) for x in (
        (0x18000000, 0x1000, 0, 0x14000000, 0xF00, 0x100, 0x1000), (1, 0xFFFFFFF0, 0x7FFFFFFF, 2, 0x80000000, 0x100000, 0xFFFFFFFF))]
    cases.append((NORMAL, start + ['fdbegin'] + ends + lines))
    cases += [(NORMAL, start + ['fdblock 2', x], 'fault@' + at) for x, at in (('fdends 0', '5ffdd4'), (lines[0], '5ff08c'))]
    # the interface's part
    cases.append((NORMAL, start + ['fdtop'] + wipe + late + ['fdtop', ranim('nset', 6, 0x18, 1), 'fdtop', ranim('nset', 6, 0x18, 3),
                                                             ranim('nset', 6, 0x68, 2), 'fdtop', 'fdone 0', 'fdicon', 'fdcam 1',
                                                             ranim('nset', 6, 0x68, 8), 'fdtop']))
    link = ranim('link', 0x7F, 1, 0.5, 1.0, -2.0)
    cases.append((NORMAL, start + wipe + ['rgx 1', 'rcfg 40', 'rsing 0'] + [link, ranim('call', 6, 0x14)] + late + ['fdtop', 'fdone 0'] +
                  [ranim('link', 0x7F, 1, -0.75, 0.25, -1.0), ranim('call', 6, 0x14), 'fdtop'] +   # moved: its picture's place made again
                  [ranim('nset', 6, 0x94, 0), 'fdtop']))
    cases.append((NORMAL, start + wipe + [ranim('node', 6)] + shown(7) + [ranim('node', 6), ranim('under', 7, 8)] + late +
                  ['fdtop', ranim('nset', 8, 0x18, 1), 'fdtop', 'fdone 1']))
    # no node, nodes that are not shown one at a time, nodes under the wipe, and no loading icon
    cases.append((NORMAL, start + wipe + [ranim('node', 6), ranim('under', 6, 7), ranim('node', 6), ranim('under', 6, 8)] + late +
                  ['fdtop', ranim('nset', 8, 0x18, 1), 'fdtop'] + [ranim('nset', n, 0x18, 1) for n in range(6)] +
                  ['fdone %x' % n for n in range(4)] + ['ficon u -', 'fdicon', ranim('empty'), 'fdtop']))
    cases.append((NORMAL, start + wipe + ['fdcam 2', 'fdtop'], 'ours@12d970'))   # its camera is one of two: past them it reads what follows
    cases += [(NORMAL, start + ['fdone ff'], 'fault@12dc8c'), (NORMAL, start + ['fdui', 'fdicon'], 'fault@12e6f0'),
              (NORMAL, start + wipe + ['fdblock 2', 'fdtop'], 'fault@5ffdd4')]
    # the whole draw
    demo = ['fddemo 0 0 0 0 0', 'fdslot', 'fddemo 1 %x 0 %x %x' % (bits(1.0), bits(0.25), bits(0.5)), 'fdslot']
    cases.append((NORMAL, start + wipe + late + ['fdtask 210 1', 'fdslot', 'rcov 0 %x 1' % bits(0.4), 'fdslot', 'fdtask 218 20', 'fdslot',
                                                 'fdtask 218 0'] + demo))
    cases.append((NORMAL, start + wipe + late + out + ['fdslot', 'rcov 0 %x 1' % bits(0.25), 'rcent 0 1 3 0', 'fdslot', 'rcent 0 1 1 0', 'fdslot',
                                                       'rcent 0 1 2 0', 'fdslot', 'fdtask 218 27', 'fdslot']))
    cases += [(NORMAL, start + ['fdtask 214 %x' % a, 'fdtask 218 %x' % b, 'fdslot'], at) for a, b, at in (   # with no screen buffer holder and no render singleton
        (0, 0, 'fault@2c30f4'), (2, 7, 'fault@130344'), (3, 3, 'fault@2e3a1c'))]   # and no effects' holder
    cases += [(NORMAL, start + wipe + late + ['rpause', 'fdtask 214 %x' % a, 'fdtask 218 %x' % b] + x + ['fdslot'], at) for a, b, x, at in (
        (1, 7, [], 'fault@130344'), (3, 5, [], 'fault@1327b0'), (3, 3, ['fxhold 2'], None))]   # the last: the effects held
    # the pictures waiting: one or two of each, whole or half the size, from every place of the ring
    shots = [ranim('ui'), ranim('froom', 0x140294)]
    for mode, given, first in ((0, 0, 0), (0, 1, 2), (1, 0, 1), (1, 1, 2), (2, 0, 0), (2, 1, 1)):
        for width in (0xF0, 0x100, 0x80):
            shots += [ranim('ring', first, 0), ranim('make', 2, given, mode, 1), 'fdset 1 8 %x' % width, 'fdset 1 40 %x' % width, 'fdslot']
        shots += [ranim('ring', first, 0), ranim('make', 2, given, mode, 1), 'fdask %x c %x' % ((first + 1) % 3, given),
                  'fdask %x d 0' % ((first + 1) % 3), 'fdslot']
    cases.append((NORMAL, start + out + shots))
    # three waiting, taken together or all but one, so that those after each are moved up round the ring's end
    full = [ranim('ui'), ranim('froom', 0x140294)]
    for mode, given, first, wide in ((m, g, f, w) for m, w in ((0, 0xF0), (1, 0xF0), (1, 0x200)) for g in (0, 1) for f in (0, 1, 2)):
        both = [ranim('ring', first, 0), ranim('make', 2, given, mode, 1), 'fdask %x 11 %x' % ((first + 2) % 3, first), 'fdask 0 12 3', 'fdset 1 40 %x' % wide]
        full += both + ['fdask %x d 0' % i for i in range(3)] + ['fdask %x c %x' % (i, given) for i in range(3)] + ['fdslot']
        full += both + ['fdask %x d %x' % (i, i == first) for i in range(3)] + ['fdask %x c %x' % (i, given) for i in range(3)] + ['fdslot']
    cases.append((NORMAL, start + out + full))
    ask = [ranim('ui'), ranim('froom', 0x140294), ranim('ring', 0, 0)]
    cases += [(NORMAL, start + out + ask + [ranim('make', 2, given, mode, 1)] + x + ['fdslot'], 'fault@' + at) for given, mode, x, at in (
        (0, 0, ['fdask 0 10 0'], '14c24c'), (1, 0, ['fdask 0 10 0'], '14c568'), (0, 1, ['fdnone 3'], '14c268'),
        (1, 1, ['fdnone 3'], '14c580'), (0, 0, ['fdnone 3'], '14c340'), (1, 0, ['fdnone 3'], '14c658'))]
    cases += [(NORMAL, start + ['fdtask 210 1', 'fdtask 218 20', 'fddemo 1 0 0 0 0', 'fdnone 2', 'fdslot'], 'fault@580d28')]
    startup_run.run(c, 'startup_top_draw', cases, functions=TOP_FUNCTIONS, waive=TOP_WAIVE, dead=TOP_DEAD, start=RENDER_TASK)


SCENE_UI_FUNCTIONS = [(0x0012E048, 1020), (0x0012EC04, 252), (0x0026DEB0, 88), (0x0012EA48, 440), (0x004AB5F0, 8), (0x00330388, 72),
                      (0x004A0AA8, 80), (0x0014A5D4, 208)]
SCENE_UI_DEAD = [   # an empty list has left before the loop (0x0012E18C, 0x0012E338, 0x0012EAE8), which runs below the count
    (0x0012E2B8, 'held'), (0x0012E2C8, 'failed'), (0x0012E2CC, 'held'), (0x0012E2D0, 'failed'),
    (0x0012E3C4, 'held'), (0x0012E3D4, 'failed'), (0x0012E3D8, 'held'), (0x0012E3DC, 'failed'),
    (0x0012EB80, 'held'), (0x0012EB8C, 'failed'), (0x0012EB90, 'held'), (0x0012EB94, 'failed')]


@test('startup_scene_ui', sources=startup_run.SOURCES + ME + ['tests/differential/test_layout_anim.py', 'tests/differential/test_startup.py'])
def scene_ui(c):
    """The scene's interface. In the game's own first scene, with the nodes it has made: recorded, played back for each eye and the
    bottom screen's, over several frames. Then nodes put in each order by hand, alone, together and in both, drawn or not, and in
    the bottom screen's; more of them than a list takes; recorded again and again, played twice, and nothing recorded; the slider
    and the interface's camera moved in between, the scene's two cameras apart; the captured picture not taken, taken and hidden, and taken; the pause menu
    down, up, up with the engine paused, with no page, and its default view given a target; and every null."""
    import test_startup
    ranim = anim.ranim
    base = RENDER_TASK + ['fset 1', 'rgx 1', 'rcfg 40', 'rsing 0'] + DRAW + ['fdclean', view(TOP), 'fdtask 1bc 1', ranim('ui'), ranim('theirs')]
    node = lambda n, order: [ranim('node', 6 + n % 2), ranim('nset', 6 + n, 0x68, order), ranim('nset', 6 + n, 0x18, 3), ranim('call', 6 + n, 0x24),
                             ranim('list', 6 + n)]
    late = [ranim('late')]
    order = lambda n, v: ranim('nset', 6 + n, 0x68, v)
    whole = ['fdscene 0', 'fdscene 1 0', 'fdscene 1 1', 'fdscene 2']
    # the first scene as the game makes it
    made = test_startup.WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill', 'rzframe', 'ftake 0']
    drawn = ['fdblock 0', 'fdlayer 6', 'fdfresh', 'fdclean', view(TOP)]
    cases = [(NORMAL, made + drawn + whole + test_startup.SCENE_FRAME + whole + test_startup.SCENE_FRAME + whole, None)]
    # by hand
    ops = []
    for v in (0, 1, 2, 3, 4, 5, 6, 7, 1, 2, 0xF8):
        ops += [order(0, v)] + whole
    cases.append((NORMAL, base + node(0, 0) + late + ops, None))
    cases.append((NORMAL, base + node(0, 1) + node(1, 2) + node(2, 3) + node(3, 4) + node(4, 7) + late + whole + ['fdscene 1 0', 'fdscene 1 ff'] +
                  [x for n, flag in ((0, 1), (2, 1), (3, 0), (4, 0xFD), (0, 3)) for x in [ranim('nset', 6 + n, 0x18, flag)] + whole] +
                  [ranim('nset', 6 + n, 0xF, 0) for n in range(5)] + whole + [ranim('empty')] + whole, None))
    # nodes not drawn, and a drawn one last: the 0x40th is taken, the next is not (the list is in drawing order: node 6 ends it, 7 is five before)
    cases.append((NORMAL, base + node(0, 7) + node(1, 7) + late + [ranim('nset', 7, 0x18, 1)] + [
        x for n in (0x40, 0x41, 0x48) for x in ['fdnodes %x 5 0' % n] + whole], None))
    cases.append((NORMAL, base + node(0, 3) + node(1, 5) + late + ['fdeye 0 %x %x' % (bits(3.0), bits(0.25)), 'fdeye 1 %x %x' % (bits(-7.0), bits(-0.5))] + [
        x for s, off, cam in ((bits(1.0), 0, 0), (bits(0.35), 0, 1), (0, 0, 1), (bits(0.6), 1, 0)) for x in ['sl3d %x %x' % (s, off), 'fdcam %x' % cam] + whole], None))
    capture = lambda s: [ranim('capture', 2, s)]
    cases.append((NORMAL, base + node(0, 3) + late + [x for s in (0, 1, 2) for x in capture(s) + [ranim('nset', 2, 0x18, 7)] + whole] +
                  capture(1) + [ranim('nset', 2, 0x18, 3)] + whole, None))
    for given, mode in ((0, 0), (0, 1), (1, 1), (0, 2)):   # laid over what is drawn, as strong as its node says
        cases.append((NORMAL, base + node(0, 3) + late + [ranim('froom', 0x140294), ranim('make', 2, given, mode, 1)] + capture(2) + [
            ranim('nset', 2, 0x18, 3), 'fdtask 1b8 1', 'fdscene 0'] + [x for a in (1.0, 0.25, 0.0) for x in (
                ranim('nset', 2, 0x88, a), 'fdscene 1 0', 'fdscene 1 1')], None))
    # the pause menu
    up = base + ['rpause']
    both = ['fdmenu 0', 'fdmenu 1']
    cases.append((NORMAL, up + both + [ranim('pause', 1)] + both + [ranim('pause', 0), 'fdmset 0 1'] + both + [ranim('pause', 1), 'fdmset 1 0'] + both +
                  ['fdmset 1 1', 'fdmset 2 0'] + both, None))
    for given, target, k in ((0, 0, 0), (0, 1, 1), (1, 0, 1)):
        cases.append((NORMAL, up + [ranim('pause', 1), 'fdmset 0 1', 'fdmset 3 %x' % given, 'fdmset 4 %x' % target, 'fdmenu %x' % k], 'notported@494850'))
    # null
    listed = base + node(0, 7) + late
    cases += [(NORMAL, listed + x, 'fault@' + at) for at, x in (
        ('12e090', ['fdui', 'fdscene 0']), ('1150c0', ['fdui', 'fdscene 1 0']), ('1150c0', ['fdui', 'fdscene 2']),
        ('3cc054', ['fdgone 0', 'fdscene 0']), ('3cc054', ['fdgone 1', 'fdscene 0']), ('2fe920', ['fdscene 0', 'fdgone 0', 'fdscene 1 0']),
        ('2fe920', ['fdscene 0', 'fdgone 1', 'fdscene 1 1']), ('26deb8', ['fdscene 0', 'fdgone 2', 'fdscene 1 0']),
        ('26dec0', ['fdscene 0', 'fdgone 3', 'fdscene 1 0']), ('1329bc', ['fdgone 4', 'fdscene 0']), ('12e1a0', ['fdgone 5', 'fdscene 0']),
        ('26dee0', ['fdscene 0'] + capture(2) + [ranim('nset', 2, 0x18, 3), 'fdgone 6', 'fdscene 1 0']),
        ('580ae8', ['fdscene 0'] + capture(2) + [ranim('nset', 2, 0x18, 3), 'fdscene 1 0']),
        ('12e0a8', ['fdgone 7', 'fdscene 0']), ('12eaa4', ['fdgone 7', 'fdscene 2']), ('5ffdd4', ['fdblock 2', 'fdscene 1 0']),
        ('5ffdd4', ['fdblock 2', 'fdscene 2']))]
    cases += [(NORMAL, up + x, 'fault@' + at) for at, x in (
        ('330388', ['fdgone 8', 'fdmenu 0']), ('4ab5f0', ['fdgone 8', 'fdmenu 1']), ('330398', ['fdgone 9', 'fdmenu 0']),
        ('330398', ['fdgone 9', 'fdmenu 1']), ('3303ac', ['fdmset 0 1', 'fdgone a', 'fdmenu 0']))]
    startup_run.run(c, 'startup_scene_ui', cases, functions=SCENE_UI_FUNCTIONS, dead=SCENE_UI_DEAD,
                    start=RENDER_TASK)


LIST_FUNCTIONS = [(0x002FE9A8, 36), (0x002FE9CC, 112), (0x002FEA3C, 96), (0x002FE86C, 172), (0x002FE918, 144), (0x003CC054, 60)]


@test('startup_recorded_lists', sources=startup_run.SOURCES + ME + ['tests/differential/test_layout_anim.py'])
def recorded_lists(c):
    """The lists recorded once and played back, on the render singleton's three: empty, short, at 16 bytes and past it, in one
    piece and in several; recorded again and again, so that each block is written while the other is played; forgotten, also
    while a piece's length is still waited for; ended with the commands closed before; and played with nothing recorded."""
    start = RENDER_TASK + ['rgx 1', 'rcfg 40', 'rsing 0'] + DRAW
    keep = lambda i, *steps: ['fdkeep %x %s' % (i, x) for x in steps]
    ops = []
    for i in (0, 1, 2):
        ops += keep(i, '6', '0', '6', '1', '4', '6', '1', '2 1', '4', '6', '1', '2 2', '4', '6', '6', '1', '2 3', '4', '6', '6')
        ops += keep(i, '1', '2 2', '3 8', '2 5', '4', '6', '6', '1', '3 8', '3 9', '2 1', '3 a', '4', '6', '0', '6')
    cases = [(NORMAL, start + ops)]
    for i, closed in ((0, 0), (1, 0x18), (2, 0x28)):
        cases.append((NORMAL, start + keep(i, '1', '2 5', '8 %x' % closed, '5 %x' % closed, '6', '1', '5 0', '6', '1', '2 4', '8 0', '5 0', '6', '6')))
        # moved by less than a word, which counts as nothing written; a length still waited for when it is forgotten or begun again
        cases.append((NORMAL, start + keep(i, '1', '7 3', '4', '6', '1', '7 b', '4', '6', '1', '2 1', '3 8', '2 2', '5 0', '0', '6',
                                           '1', '3 8', '2 1', '8 18', '5 18', '1', '2 1', '4', '6')))
        # taken into the block but left open, and ended as if closed
        cases.append((NORMAL, start + keep(i, '1', '2 3', '9', '5 18', '6', '1', '2 1', '4', '6')))
    cases += [(NORMAL, start + x, 'fault@' + at) for x, at in (
        (['fdnone 2', 'fdkeep 0 1'], '10e0e8'), (['fdkeep 0 1', 'fdnone 2', 'fdkeep 0 4'], '10e160'),
        (keep(0, '1', '2 4', '4') + ['fdblock 2', 'fdkeep 0 6'], '5ff124'), (keep(0, '1', '3 8', '2 1', '4') + ['fdblock 2', 'fdkeep 0 6'], '5fef78'),
        (['fdblock 2', 'fdkeep 0 8 40'], '5fff90'))]
    startup_run.run(c, 'startup_recorded_lists', cases, functions=LIST_FUNCTIONS, start=start)


OTHER_FUNCTIONS = [(0x0014C804, 1672), (0x0014B788, 1600), (0x0012D9A8, 448), (0x0012E00C, 56), (0x0012E484, 388)]
OTHER_DEAD = [
    # as in TOP_DEAD: the place is below the count, and there is one to take away
    *[(a, 'held') for a in (0x0014C8C8, 0x0014C8CC, 0x0014CBC8, 0x0014CBCC, 0x0014B7FC, 0x0014B800, 0x0014BB08, 0x0014BB0C,
                            0x0014C97C, 0x0014C984, 0x0014C98C, 0x0014CA84, 0x0014CA8C, 0x0014CA94, 0x0014CC7C, 0x0014CC84, 0x0014CC8C,
                            0x0014CD84, 0x0014CD8C, 0x0014CD94, 0x0014B8B0, 0x0014B8B8, 0x0014B8C0, 0x0014B9B8, 0x0014B9C0, 0x0014B9C8,
                            0x0014BBBC, 0x0014BBC4, 0x0014BBCC, 0x0014BCC0, 0x0014BCC8, 0x0014BCD0)],
    (0x0012DAE8, 'held'),   # an empty list has left at 0x0012DA50
    (0x0012DAF8, 'failed'), (0x0012DAFC, 'held'), (0x0012DB00, 'failed'),   # the loop runs below the count
    # 0x0012E484's own list: made empty with room for 0x40, then one node put in it
    (0x0012E4D4, 'held'), (0x0012E588, 'held'), (0x0012E598, 'failed'), (0x0012E59C, 'held'), (0x0012E5A0, 'failed'), (0x0012E5C8, 'held')]


@test('startup_other_draws', sources=startup_run.SOURCES + ME + ['tests/differential/test_layout_anim.py'])
def other_draws(c):
    """The top screen's draw for the right eye and the bottom screen's, each whole: while the faders cover the screen and while
    they do not, each part of the scene left out or stopped at, the pictures waiting for that screen copied each way and those
    for another left. The interface's part of the bottom screen: no node, one and several, drawn or not, and the HOME
    button's sign, off, on and coming."""
    ranim = anim.ranim
    top = RENDER_TASK + ['fset 1'] + DRAW + ['fdclean', view(TOP), 'fdtask 1bc 1']
    low = top + ['fdlayer 9', view(BOTTOM)]
    shown = lambda n, order: [ranim('nset', n, 0x68, order), ranim('nset', n, 0x18, 3), ranim('call', n, 0x24), ranim('list', n)]
    mine = [ranim('ui'), ranim('theirs'), ranim('node', 7)]   # after the interface's three and the faders'
    late = [ranim('late')]
    sign = lambda state, following: [ranim('nset', 0, 0xD, state), ranim('nset', 0, 0xE, following), 'fdicon 1']
    # the interface's part of the bottom screen
    cases = [(NORMAL, low + ['fdtop 1'] + mine + shown(6, 0x10) + late + ['fdtop 1', ranim('nset', 6, 0x18, 1), 'fdtop 1',
              ranim('nset', 6, 0x18, 3), ranim('nset', 6, 0x68, 8), 'fdtop 1']),
             (NORMAL, low + mine + shown(6, 0x10) + [ranim('node', 7)] + shown(7, 0x18) + late + ['fdtop 1', ranim('nset', 7, 0x18, 1), 'fdtop 1',
              ranim('empty'), 'fdtop 1']),
             (NORMAL, low + mine + [ranim('nset', 0, 0x18, 3), ranim('call', 0, 0x24)] + late + ['fdone 0 1', 'fdone 1 1'] + sign(0, 0) + sign(1, 0) +
              sign(0, 1) + sign(3, 2) + [ranim('nset', 0, 0x18, 1)] + sign(1, 1) + ['fdnohome', 'fdicon 1'])]
    cases += [(NORMAL, low + ['fdone ff 1'], 'fault@12e5a4'), (NORMAL, low + ['fdui', 'fdicon 1'], 'fault@12e010'),
              (NORMAL, low + mine + shown(6, 0x10) + ['fdblock 2', 'fdtop 1'], 'fault@5ffdd4')]
    # each draw whole
    out = {1: ['fdtask 218 7', 'fdtask 21c 7'], 2: ['fdtask 218 4', 'fdtask 220 3']}
    start = {1: top, 2: low}
    word = {1: '21c', 2: '220'}
    for s in (1, 2):
        begin = start[s] + mine + shown(6, 0x18) + late
        draw = 'fdslot %d' % s
        cases.append((NORMAL, begin + ['fdtask 210 1', draw, 'rcov 0 %x 1' % bits(0.4), draw, 'fdtask %s 20' % word[s], draw, 'fdtask %s 0' % word[s],
                                       'fddemo 1 %x 0 %x %x' % (bits(1.0), bits(0.25), bits(0.5)), draw]))
        cases.append((NORMAL, begin + out[s] + [draw, 'rcov 0 %x 1' % bits(0.25)] +
                      [x for flags in (3, 1, 2) for x in ('rcent 0 1 %x 0' % flags, draw)] +
                      sign(1, 0)[:2] + [draw, 'fdtask %s 27' % word[s], draw, 'fdtask 218 6', 'fdtask 211 1'] + [draw] * (s == 2)))
    cases += [(NORMAL, top + ['fdtask 218 %x' % a, 'fdtask 21c %x' % b, 'fdslot 1'], at) for a, b, at in (
        (7, 6, 'fault@13225c'), (6, 7, 'fault@1326e8'), (5, 7, 'fault@1327b0'))]   # with no render singleton (startup_world_drawn has one)
    cases += [(NORMAL, low + ['fdtask 218 %x' % a, 'fdtask 211 %x' % m, 'fdtask 220 %x' % b, 'fdslot 2'], at) for a, m, b, at in (
        (7, 0, 2, 'fault@132278'), (7, 0, 1, 'fault@132850'), (7, 1, 1, 'fault@132850'))]
    played = top + mine + shown(6, 0x18) + late + ['rpause']
    cases += [(NORMAL, played + ['fxhold 2', 'fdtask 218 %x' % a, 'fdtask 21c %x' % b, 'fdslot 1']) for a, b in ((7, 5), (7, 3), (3, 7))]   # the effects held
    cases.append((NORMAL, low + ['fxhold 2', 'fdtask 218 3', 'fdtask 220 3', 'fdslot 2']))
    # the pictures waiting for the screen, and for another: one alone from each place of the ring, then three, all the
    # screen's or all but one
    # (few draws a case, so that their commands stay in the block)
    for s, given, (mode, wide) in ((s, g, m) for s in (1, 2) for g in (0, 1) for m in ((0, 0x100), (1, 0xF0), (1, 0x100), (1, 0x200))):
        ring = [ranim('ui'), ranim('froom', 0x140294)]
        for first in (0, 1, 2):
            made = [ranim('ring', first, 0), ranim('make', 2, given, mode, 1), 'fdset %d 40 %x' % (s, wide), 'fdset %d 8 %x' % (s, 0xF0 if first else 0x100)]
            ring += made + ['fdask %x d %x' % (first, s), 'fdslot %d' % s]
            three = made + ['fdask %x 11 %x' % ((first + 2) % 3, first), 'fdask 0 12 3'] + ['fdask %x c %x' % (i, given) for i in range(3)]
            for other in (3, first):
                ring += three + ['fdask %x d %x' % (i, 0 if i == other else s) for i in range(3)] + ['fdslot %d' % s]
        cases.append((NORMAL, start[s] + out[s] + ring))
    ask = [ranim('ui'), ranim('froom', 0x140294), ranim('ring', 0, 0)]
    where = {1: (('14c908', '14c924', '14c9fc'), ('14cc0c', '14cc24', '14ccf4')), 2: (('14b83c', '14b858', '14b930'), ('14bb4c', '14bb64', '14bc3c'))}
    cases += [(NORMAL, start[s] + out[s] + ask + [ranim('make', 2, given, mode, 1), 'fdask 0 d %x' % s, x, 'fdslot %d' % s], 'fault@' + where[s][given][n])
              for s in (1, 2) for given in (0, 1) for n, mode, x in ((0, 0, 'fdask 0 10 0'), (1, 1, 'fdnone 3'), (2, 0, 'fdnone 3'))]
    startup_run.run(c, 'startup_other_draws', cases, functions=OTHER_FUNCTIONS, dead=OTHER_DEAD, start=RENDER_TASK)
