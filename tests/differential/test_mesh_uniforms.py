"""What a material gives the shader for itself (src/game/graphics/mesh_uniforms.cpp; docs/bch.md, "What a material gives the shader")
against the original's 0x00565204 and what is under it: the colors, the textures' matrices by each way to place them, and the lights'
colors, on instances of the game's own models with the game's lights made, then with made-up states, views and lights."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_lights  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, NORMAL, full  # noqa: E402
from test_light_calc import FS, ODD, ON  # noqa: E402

ME = ['tests/differential/test_mesh_uniforms.py', 'tests/differential/test_light_calc.py', 'tests/differential/test_lights.py',
      'tests/differential/test_bch_file.py', 'tests/differential/test_resource_load.py', 'tests/differential/test_startup.py']
FUNCTIONS = [(0x00565204, 928), (0x003CBE84, 188), (0x00565D80, 956), (0x00562A88, 156), (0x003FA8AC, 844), (0x003FAC30, 700)]
DEAD = [(0x003FAE90, 'held'),    # the rows of each of the shader's matrices are 3, 3 and 2 (0x006A855A)
        (0x005660C8, 'held'), (0x005660FC, 'held'), (0x00566130, 'held')]   # a byte and a part of a product of two is never below 0
BASE = test_lights.BASE + ['rlight', 'rcon']
VIEW = 'mdview ' + FS(1, .25, 0, -3, .5, .8, .6, 2, 0, -.6, .8, -30)
BEGIN, END = 'fdkeep 0 1 0', 'fdkeep 0 4 0'
MADE = ['minst 1 1 1 0 0 0', 'vb 168 ff', VIEW]
ACTORS = 'Archive/ActorCommon.szs'
# (file, its archive, its meshes, its materials)
MODELS = [('World/Course/dgn_MiniCommon.bch', None, 12, 12), ('World/Demo/Demo10.bch', None, 4, 4), ('World/Environment/TitleLogo.bch', None, 2, 2),
          ('World/GetItem/GtEvBottleBee.bch', None, 1, 1), ('World/PlayerItem/FlatLinkLv1.bch', None, 1, 1), (BOWA, None, 1, 1),
          ('World/Actor/SlitImage.bch', ACTORS, 1, 1),     # the one texture in the dump placed by the camera
          ('World/Actor/RupeeSilver.bch', ACTORS, 1, 1), ('World/Actor/PotStadium.bch', ACTORS, 1, 1),
          ('World/Actor/RockLLightB.bch', ACTORS, 1, 1)]   # of the second kind: which of the shader's matrices each texture's goes to
draw = random.Random(379)
word = lambda: draw.getrandbits(32)


def made(path, archive=None, *more):
    load = ['brec 2 ' + archive.rpartition('/')[2]] + full(path, dev='a2') if archive else full(path)
    return BASE + ON + list(more) + load + MADE


def matrix(size=3.0, move=40.0):
    return [draw.uniform(-move, move) if k % 4 == 3 else draw.uniform(-size, size) for k in range(12)]


def view(j, used, kind, near=None, far=None):
    near, far = draw.uniform(.1, 5) if near is None else near, draw.uniform(6, 300) if far is None else far
    return 'muview %x %x ' % (j, used | kind << 8) + FS(near, far, *matrix(), *matrix())


def unit(t, mark, kind, mapping, camera, *values):
    values = values or (draw.uniform(-3, 3), draw.uniform(-3, 3), draw.uniform(-7, 7), draw.uniform(-2, 2), draw.uniform(-2, 2))
    return 'muunit 0 %x %x ' % (t, mark | kind << 8 | mapping << 16 | (camera & 0xFF) << 24) + FS(*values)


def lit(row):
    """A light row made up: which of its lights are on, their numbers and their colors, and the light around."""
    b = lambda n: ' '.join('%x' % draw.randrange(256) for _ in range(n))
    real = draw.randrange(4)   # else a light has any number, and what our renderer is told isn't compared (mesh_uniforms_ops.h)
    return ['murow %x 168 ' % row + ' '.join(draw.choice(('0', '1', '80', '1')) for _ in range(8)), 'murow %x 1b4 ' % row + b(0x83)] + \
        ['murow %x %x %x' % (row, 8 + 0x2C * i, draw.randrange(8 if real else 256)) for i in range(8)]


def colors(i):
    """The words of a material's state its colors come from, made up."""
    return ['muword %x %x %x' % (i, off, word()) for off in list(range(0x24, 0x54, 4)) + [0x130, 0x134, 0x138, 8]]


@test('startup_mesh_uniforms', sources=startup_run.SOURCES + ME)
def mesh_uniforms(c):
    """Each part given or left out by the state's flags; each way to place a texture, by each camera, marked, changed or only seen by a
    view in use, to each of the shader's matrices; numbers that are none, endless, tiny and 0; the lights' colors with each light on and
    off; and what is read through null."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    # the game's own materials: all given, as made and again, then each part alone
    for path, archive, meshes, states in MODELS:
        ops = made(path, archive) + [BEGIN]
        for flags in (0xFE01, 0xFE01, 0xFE00, 0x200, 0x201, 0x400, 0x800, 0x8000, 0x1001, 0x2001, 0x4001, 1, 0):
            for k in range(states):
                ops += ['mufill %x %x' % (k, word()), 'vst %x 0 %x' % (k, flags)]
            ops += ['mugive %x' % m for m in range(meshes)]
        for k in range(states):
            ops += colors(k) + ['vst %x 0 fe01' % k] + lit(k % 3)
        ops += ['mugive %x' % m for m in range(meshes)] + [END]
        add(ops)
    bow = made(BOWA)
    # colors: every stage's choice, among them the ones past the state's own colors, and each of its flags with the others
    ops = bow + [BEGIN]
    for n in range(16):
        ops += ['mufill 0 %x' % word()] + colors(0) + ['muword 0 8 %x' % (n * 0x11111111), 'vst 0 0 400', 'mugive 0']
        ops += ['muword 0 8 %x' % word(), 'vst 0 0 %x' % ((n << 9 | n >> 3) & 0xFFFF), 'muword 0 e4 %x' % (n & 1), unit(0, n & 1, 0, 0, 0), 'mugive 0']
    ops += ['mumat 0 88 4 0', 'vst 0 0 200', 'mugive 0', 'mumat 0 88 4 7f812345', 'mugive 0', END]
    add(ops)
    # the lights: each row's colors times the material's, its last color as it is or times too, the marks of its lights, sums past 255
    ops = bow + [BEGIN]
    for n in range(24):
        row = (0, 1, 2, 0x32)[n % 4]
        ops += lit(row) + colors(0) + ['vst 0 20 %x' % row, 'mumat 0 6 1 %x' % (n % 16 << 4 | draw.randrange(16))]
        ops += [op for flags, on in ((1, 0), (1, 1), (0x201, 0), (0x201, 0xFF), (1, 0xFE), (0x200, 1)) for op in
                ('murow %x 0 %x' % (row, on), 'vst 0 0 %x' % flags, 'mugive 0')]
        if n % 6 == 5:
            ops += [END, BEGIN]
    for v in (0, 0xFFFFFFFF, 0x010101, 0xFEFEFE):
        ops += ['muword 0 3c %x' % v, 'muword 0 40 ffffffff', 'murow 32 234 ff 1 0', 'vst 0 0 1', 'murow 32 0 1', 'mugive 0', 'murow 32 234 0 fe ff', 'mugive 0']
    add(ops + [END])
    # where a texture is taken from: each way by each view, its kind and whether it is in use, to the matrices of each kind of material
    units = [(mark, kind, mapping, camera) for mark in (0, 1) for kind in (0, 1, 2, 3, 0xFF) for mapping in (0, 1, 2, 3, 4, 5, 6, 0xFF) for camera in (-1, 0, 1)]
    ops = bow + [view(j, 1, j) for j in range(3)]
    for n in range(1200):
        if n % 7 == 0:
            ops += [view(j, draw.choice((0, 1, 0xFE, 0xFF)), draw.choice((0, 1, 2, 3))) for j in range(3)] + ['mumtx ' + FS(*matrix())]
        ops += [unit(t, *draw.choice(units)) for t in range(3)] + ['mufill 0 %x' % word(), 'muword 0 3 %x' % (n % 16), 'muword 0 e4 0']
        ops += ['vst 0 0 %x' % draw.choice((0, 0x1000, 0x2000, 0x4000, 0x7000, 0x8FFF)), 'mutex 0']
    add(ops)
    # the identities a texture placed no way and a light's view make: not there yet, there, and never made
    ops = bow + [view(j, 1, j) for j in range(3)] + ['muword 0 3 0']
    for a, b in ((0, 0), (1, 1), (2, 2), (2, 0), (0, 2), (3, 3)):
        for t, camera in ((3, -1), (0, 1), (3, 0), (4, 1)):
            ops += ['muguard %x %x 40e00000' % (a, b), unit(0, 1, t, 4, camera), unit(1, 1, t, 0, 0), 'mufill 0 7', 'mutex 0']
    add(ops)
    # odd numbers in each place: a texture's size and move, a view's near, far and matrices
    ops = bow + ['muword 0 3 0', 'vst 0 0 0']
    for mapping in (0, 1, 3, 4):
        for kind in (0, 1, 2):
            for odd in ODD:
                for place in (0, 1, 3, 4):
                    values = [1.5, -.75, .5, .25, -2.0]
                    values[place] = odd
                    ops += [view(1, 1, kind), unit(0, 1, kind, mapping, 0, *values), unit(1, 1, kind, mapping, 0, 0.0, 0.0, 0.0, *values[3:]), 'mutex 0']
    for turn in (0.0, '80000000', '1', '80000001', 1e-30, 6.2831855, -6.2831855, 1608.5, -3000.25):
        ops += [op for kind in (0, 1, 2) for op in (unit(0, 1, kind, 0, 0, 1.0, 2.0, turn, .5, .25), 'mutex 0')]
    for kind in (0, 1, 2):
        for near, far in ((1.0, 1.0), (0.0, 0.0), (5.0, 2.0)) + tuple((o, 3.0) for o in ODD) + tuple((3.0, o) for o in ODD) + (('1', '800000'), ('7f800000', '7f800000')):
            ops += [view(1, 1, kind, near, far), unit(0, 1, 0, 4, 0), 'mutex 0']
        for k in range(24):
            m = matrix() + matrix()
            m[k] = ODD[(k + kind) % len(ODD)]
            ops += ['muview 1 %x ' % (1 | kind << 8) + FS(1.0, 50.0, *m)] + [op for mapping in (3, 4) for op in (unit(0, 1, 0, mapping, 0), 'mutex 0')]
    add(ops)
    # the writers alone, and views that are other parts of the lights' block
    ops = bow + [BEGIN] + ['mulight ' + ' '.join('%x' % draw.randrange(8 if k == 0 and n % 4 else 256) for k in range(16)) for n in range(20)] + ['mulight ' + ' '.join(['ff'] * 16)]
    ops += ['murows %x %x ' % (draw.randrange(most), n) + ' '.join('%x' % word() for _ in range(32)) for most in (256, 88) for n in (0, 1, 2, 3, 8, 0xFFFFFFFF)]
    ops += [op for camera in (2, 3, 0x7F, -2, -128) for mapping in (3, 4) for mark in (0, 1) for op in ('vst 0 0 0', unit(0, mark, 0, mapping, camera), 'mutex 0')]
    add(ops + [END])
    # what is read through null, and past the lights' block
    whole = bow + [BEGIN, 'mdlast m0']
    bare = whole + ['mdgone 1', 'vst 0 0 0']
    for mark, mapping, at in ((0, 1, '3fa920'), (0, 3, '3fa920'), (0, 4, '3fa920'), (0, 5, '3fa920'), (1, 1, '3fae34'), (1, 3, '3fac34'), (1, 4, '3faca4')):
        add(bare + [unit(0, mark, 0, mapping, 0), 'mutex 0'], 'fault@' + at)
    add(bare + [unit(0, 1, 0, 5, 0), unit(1, 1, 0, 0, 0), 'mutex 0', unit(0, 1, 0, 5, 0), 'vst 0 0 fe00', 'mugive 0', END])
    add(bare + ['vst 0 0 1', 'mugive 0'], 'fault@565544')
    add(whole + ['munames 0', unit(0, 1, 0, 0, 0), 'vst 0 0 0', 'mugive 0'], 'fault@565384')
    add(whole + ['munames 0', unit(0, 0, 0, 0, 0), 'vst 0 0 200', 'mugive 0'], 'fault@5654e0')
    add(whole + ['vst 0 20 f000', 'vst 0 0 1', 'mugive 0'], 'fault@565558')
    startup_run.run(c, 'startup_mesh_uniforms', cases, functions=FUNCTIONS, dead=DEAD, start=[BASE + ON, BASE])
