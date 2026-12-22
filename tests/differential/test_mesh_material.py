"""A mesh's material written for the GPU (src/game/graphics/mesh_material.cpp; docs/bch.md, "A mesh's drawing") against the original's
0x001708A0: which shader, fog, lights and colors are written again after each kind of mesh, on instances of the game's own models with
the game's lights made. What the lights and the uniforms write is not ported: those cases end there, and the ones that go past them are
of a mesh whose material's lights the mesh before left as they are wanted."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_light_calc  # noqa: E402
import test_lights  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, NORMAL, full  # noqa: E402
from test_light_calc import FS, ON, own_light, poke  # noqa: E402

ME = ['tests/differential/test_mesh_material.py', 'tests/differential/test_light_calc.py', 'tests/differential/test_lights.py',
      'tests/differential/test_bch_file.py', 'tests/differential/test_resource_load.py', 'tests/differential/test_startup.py']
COURSE = 'World/Course/dgn_MiniCommon.bch'    # twelve meshes, a material each: lit, with fog and tables or without, by three shaders
DEMO = 'World/Demo/Demo10.bch'                # four by shaders of two files, with no tables
TITLE = 'World/Environment/TitleLogo.bch'     # lights 0 and 2
BEE = 'World/GetItem/GtEvBottleBee.bch'       # three textures on one material
FUNCTIONS = [(0x001708A0, 2040), (0x00170378, 460), (0x0016B658, 76), (0x00565130, 200), (0x00565B8C, 496), (0x00565A10, 376), (0x004CF6E0, 316),
             (0x00565904, 264), (0x003FC2F8, 92), (0x003CBAE4, 32), (0x00170328, 80)]
DEAD = [(0x00170928, 'held')]   # the guard is taken when its bit is clear, as just seen
WAIVE = [(a, 'run') for lo, hi in (
    (0x00170E20, 0x00170E2C), (0x00170E44, 0x00170E48), (0x00170ED0, 0x00170EE0), (0x00170E6C, 0x00170E74),   # after the lights and the uniforms, which stop
    (0x00565BEC, 0x00565CC8), (0x00565CFC, 0x00565D04)) for a in range(lo, hi + 4, 4)] + [(0x00170ECC, 'failed'), (0x00565CA4, 'failed'), (0x00565CA4, 'held')]

draw = random.Random(377)
BASE = test_lights.BASE + ['rlight', 'rcon']
VIEW = 'mdview ' + FS(1, .25, 0, -3, .5, .8, .6, 2, 0, -.6, .8, -30)
BEGIN, END = 'fdkeep 0 1 0', 'fdkeep 0 4 0'
MADE = ['minst 1 1 1 0 0 0', 'vb 168 ff', VIEW]


def made(path, *more):
    return BASE + ON + list(more) + full(path) + MADE


def plain(n, flags=1):
    """n material states that give the shader nothing of their own, their flags these."""
    return [op for k in range(n) for op in ('mdstate %x e4 0' % k, 'vst %x 0 %x' % (k, flags))]


def again(m, *between, s=1):
    """Mesh m after itself, so that its lights are the ones left, then after nothing that is a mesh."""
    return ['mdlast m%x' % m, 'mdgive %x %x' % (m, s), 'mdlast -'] + list(between) + ['mdgive %x %x' % (m, s)]


def spots(row):
    """Lights of each kind given to a row, with the file's tables for their cones and distances."""
    r = random.Random(row)
    return [op for place in range(8) for op in own_light(r, place, (9, 0xA, 0xB)[place % 3]) + ['rqig %x %x %x 1 ' % (place, row, place) + FS(1, 2, 3)]]


@test('startup_mesh_material', sources=startup_run.SOURCES + ME)
def mesh_material(c):
    """Each part of a material written or left out: its shader (another file's, another of the same one, with a geometry shader or
    without), its fog, its lights by what the mesh before left, its tables, the instance's own colors, the marks in the stencil and what
    is attached to the mesh; then each part with something of it missing."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    # each mesh of a model after itself, after nothing, and after the one before it, by the shader in use then
    for path, n, flags in ((COURSE, 12, 0x11), (DEMO, 4, 1), (TITLE, 2, 0x11), (BOWA, 1, 0)):
        ops = plain(n, flags) + [BEGIN]
        for m in range(n):
            ops += again(m)
        for m in range(n):
            ops += ['mdlast m%x' % m, 'mddraw %x 0' % m, 'mdgive %x 0' % m]
        add(made(path) + ops + [END])
    # the shader: the same, another number of the same file's, a geometry shader come and gone
    keys = ['mdlast m0', 'mdgive 0 1', 'mdgive 0 1', 'mdkeep 18 7', 'mdgive 0 1', 'mdkeep 1a 3', 'mdgive 0 1', 'mdkeep 14 1', 'mdgive 0 1',
            'mdgeometry 0 0', 'mdgive 0 1', 'mdkeep 1a 2', 'mdgive 0 1', 'mdgive 0 1', 'mdkeep 18 8001', 'mdgive 0 1',
            'mdkeep 14 1', 'mdgive 0 0', 'mdkeep 18 7', 'mdgive 0 0',   # not asked for: another's is left as it is
            'mdgive 0 1', 'mdkeep 18 7', 'mdkeep 1a ffff', 'mdgive 0 1']   # both of its numbers another's
    add(made(BOWA) + plain(1) + [BEGIN] + keys + ['mdnolist 0 s', 'mdkeep 14 1', 'mdgive 0 1', END])
    # a thing that is no mesh before it
    add(made(BOWA) + plain(1) + ['mdthings', 'mditem 0 0 0 1 1', BEGIN, 'mdlast m0', 'mdgive 0 1', 'mdlast i0', 'mdgive 0 1', END])
    # the fog: none, on and off, its second byte, colored, the same environment as before and another
    fog = [BEGIN, 'mdlast m0']
    for i in range(4):
        fog += ['mdblock 1 %x %x 4 %x' % (i, 8 + 4 * k, draw.getrandbits(32)) for k in range(0, 0x210 // 4, 7)]
        for on, second in ((0, 0), (1, 0), (0, 1), (0x80, 0xFF)):
            fog += ['mdblock 1 %x 0 2 %x' % (i, on | second << 8), 'mdblock 1 %x 2 4 %x' % (i, draw.getrandbits(32)), 'mdstate 0 22 %x' % i]
            fog += [op for last in (0xFF, i, i ^ 1) for op in ('mdkeep 2d %x' % last, 'mdgive 0 1')]
    add(made(BOWA) + plain(1) + ['vst 0 0 11'] + fog + ['vst 0 0 1', 'mdgive 0 1', END])
    # what the mesh before left: its parameters' name, its light, whether it gave the shader uniforms
    kept = [('mdkeep 28 1', 0), ('mdkeep 2e 7', 0), ('mdkeep 2c 1', 0)]
    first = made(BOWA) + plain(1) + ['vst 0 20 0', 'mdblock 0 0 0 1 0', BEGIN, 'mdlast m0', 'mdgive 0 1', 'mdlast -']
    for left, _ in kept:
        add(first + [left, 'mdgive 0 1'], 'notported@564c14')
        add(first + ['mdblock 0 0 0 1 1', left, 'mdgive 0 1'], 'notported@5655d0')
        add(first + ['vst 0 0 101', left, 'mdgive 0 1'], 'notported@5655d0')
        add(first + ['vst 0 0 0', 'mdkeep 2e ffff', left, 'mdgive 0 1'], 'notported@564c14')
    for own in ('vst 0 0 201', 'vst 0 0 8001', 'mdstate 0 e4 1'):
        for left in ('mdkeep 2c 0', 'mdkeep 2c 1'):
            add(first + [own, left, 'mdgive 0 1'], 'notported@565204')
        add(first + [own, 'mdlast m0', 'mdkeep 2c 1', 'mdgive 0 1', END])
    # the light's row filled for this frame or not, one of the last rows, an unlit material
    rows = []
    for row in (0, 1, 2, 0x31, 0x32):
        for on in (0, 1, 2, 0xFF):
            rows += ['vst 0 0 1', 'vst 0 20 %x' % row, 'mdblock 0 %x 0 1 %x' % (row, on), 'mdkeep 2e %x' % row, 'mdlast -', 'mdkeep 2c 0', 'mdgive 0 1']
    rows += ['vst 0 0 0', 'mdkeep 2e ffff', 'mdkeep 2c 0', 'mdgive 0 1', 'vst 0 20 8000', 'mdlast m0', 'mdgive 0 1', 'vst 0 0 1', 'vst 0 20 0', 'mdgive 0 1']
    add(first + rows + [END])
    # written there and then, for an instance that asks: unlit whole, lit up to the light's colors, moved in depth up to that
    for path, n in ((BOWA, 1), (COURSE, 12)):
        now = made(path) + ['mflags 2000', BEGIN]
        add(now + plain(n, 0) + ['mdgive 0 1', 'mdgive 0 0', 'mdlast -', 'mdkeep 28 1', 'mdgive 0 1', END])
        add(now + plain(n) + ['mdgive 0 1'], 'notported@564da0')
        add(now + plain(n, 0x20) + ['mdgive 0 1'], 'notported@56497c')
    # its lists called: each one missing, first in the GPU's list and not
    gone = lambda n, off: ['mdstate %x %x 0' % (k, off) for k in range(n)]
    for path, n in ((COURSE, 12), (TITLE, 2), (BEE, 1)):
        for order in ([['mdnolist 0 p'], ['mdnolist 0 t'], gone(n, 0x13C), gone(n, 0x144), gone(n, 0x14C)],
                      [['mdnolist 0 t'], gone(n, 0x14C), gone(n, 0x144), gone(n, 0x13C), ['mdnolist 0 p']]):
            for flags, name in ((0, ''), (0x2000, 'mdkeep 28 1')):   # by the lines of 0x001708A0 itself, and by 0x00565B8C
                ops = made(path) + plain(n, 0) + ['mflags %x' % flags, BEGIN, 'mdlast m0', 'mdgive 0 1']
                for less in [[]] + order:
                    give = ['mdlast -', name, 'mdgive 0 0'] if name else ['mdlast -', 'mdgive 0 0']
                    ops += less + [END, BEGIN] + give + give
                add(ops + [END])
    # the material's tables, and the light's three words of how they are looked up
    tables = [BEGIN]
    for m in range(12):
        for v in ((0, 0, 0), (1, 1, 1), (7, 0xFF, 5), (0x81, 2, 0xFF)):
            tables += ['mdblock 0 2 %x 1 %x' % (4 + 0x19C + k, w) for k, w in enumerate(v)] + ['mdtables %x 2' % m]
    for i in range(3):   # the three it has, looked up for both signs or for one
        tables += ['mdtable 2 %x %x' % (i, 0xFE), 'mdtables 2 2', 'mdtable 2 %x %x' % (i, 0x81), 'mdtables 2 2', 'mdtable 2 %x 0' % i, 'mdtables 2 2']
    for i, j in ((3, 0), (4, 1), (5, 2)):   # and the other three, which no model has: each one of those
        tables += ['mdsame 3 %x %x' % (i, j)] + [op for v in (0xFF, 0xFE) for op in ('mdtable 3 %x %x' % (i, v), 'mdtables 3 2')]
    add(made(COURSE) + tables + [END])
    add(made(BOWA) + [BEGIN, 'mdtables 0 0', 'mdtables 0 32', END])
    # the light's own tables: those of its row changed since, by its set's list, or by its marks when the singleton has its own
    change = [BEGIN, 'mdlast m0', 'mdgive 0 1']
    for row in (0, 5, 0x32):
        change += ['vst 0 0 1', 'vst 0 20 %x' % row, 'rqset %x %x' % (row, 0x10)]
        for flags, m17, own in ((4, 0, 0), (0xFB, 0, 1), (0xFB, 1, 0), (0xFB, 1, 1), (0xFF, 0x80, 0)):
            change += [poke('k0', 0x50, 1, flags), poke('s%x' % row, 0x17, 1, m17), 'rcp lfa6 1 %x' % own]
            change += ['mdkeep 2e %x' % (row ^ 1), 'mdgive 0 1', 'mdgive 0 1']
        change += ['rqset %x 0' % row, 'mdkeep 2e %x' % (row ^ 1), 'mdgive 0 1']
    given = ['rqlist 0 0 0'] + [op for row in (0, 5, 0x32) for op in spots(row)]
    add(made(BOWA) + given + plain(1) + change + [END])
    past = ['rqlist 0 0 0', 'rqset 0 10', poke('k0', 0x50, 1, 4), 'vst 0 20 33']   # a set past the last is the first; its row is past them too
    add(made(BOWA) + past + plain(1) + [BEGIN, 'mdlast m0', 'vst 0 0 0', 'mdgive 0 1', 'vst 0 0 1', 'mdkeep 2e 33', 'mdgive 0 1', END])
    add(made(BOWA) + past + plain(1) + ['mdblock 0 33 238 4 1', BEGIN, 'mdlast m0', 'mdkeep 2e 1', 'mdgive 0 1'], 'fault@565978')   # and a table there
    # the row's commands in either list of the lights' table
    table = [BEGIN]
    for which in (0, 1):
        for second in (0, 1):
            table += ['mdblock 2 0 48 4 %x' % which, 'mdblock 2 0 4c 1 %x' % second]
            for row, at, n in ((0, 0, 0x40), (3, 0x80, 0), (0x32, 0x1230, 0xFFF0)):
                table += ['mdplace %x %x %x' % (row, at, n), 'vst 0 20 %x' % row, 'vst 0 0 1', 'mdrow 0', 'vst 0 0 100', 'mdrow 0']
    add(made(BOWA) + table + [END])
    # the instance's own colors, in the stages that take one of them, unless its flags keep them
    colors = [BEGIN, 'mdlast m0', 'mdgive 0 1', 'vco 0 1 0 1 5 14 3d4ccccd 44332211', 'vco 1 2 0 1 5 14 3d4ccccd 88776655', 'vst 0 24 a1b2c3d4', 'vst 0 28 5a6b7c8d']
    for stages in (0, 0x111111, 0x012012, 0x102345, 0xF10E10, 0xFF222222):
        colors += ['mdstate 0 8 %x' % stages] + [op for f in (0x40000, 0x50000, 0xC0000, 0xD0000, 0x90000) for op in ('mflags %x' % f, 'mdgive 0 1')]
    add(made(BOWA) + plain(1) + colors + [END])
    # its marks in the stencil
    marks = [BEGIN, 'mdlast m0', 'mdgive 0 1', 'mdmark 0 1230 4562']
    marks += [op for f in (0x8000, 0x100000, 0x200000, 0x108000, 0x208000, 0x300000, 0x308000, 0x7FFF) for op in ('mflags %x' % f, 'mdgive 0 1')]
    marks += ['mdmarks 9000', 'mflags 1000', 'mdgive 0 1', 'mflags 201000', 'mdgive 0 1', 'mdmarks 0', 'mflags 308000', 'mdgive 0 1', 'mdmarks 308000']
    add(made(BOWA) + plain(1) + marks + ['mdmark 0 ffff 1', 'mflags 8000', 'mdgive 0 1', END])
    # what is attached to it
    links = [BEGIN, 'mdlast m0']
    for held in ('1', '0 0 1', '1 0', '1 0 1n 2u 3', '1 1u', '1 2n', '80 4u 5u 6u'):
        links += ['mdlinks 0 ' + held, 'mddraw 0 0']
    add(made(BOWA) + plain(1) + links + [END])
    # drawn in a pass it is in, and not in one it isn't
    add(made(BOWA) + plain(1) + [BEGIN, 'mdlast m0', 'vme 0 0 9c 1', 'mddraw 0 3', 'vme 0 0 9c 0', 'mddraw 0 3', 'mddraw 0 0', 'vb 168 0', 'mddraw 0 1', END])
    # what is read through null
    same = [BEGIN, 'mdlast m0', 'mdgive 0 1']
    whole = made(BOWA) + plain(1)
    add(whole + same + ['mdgone 0', 'mdgive 0 1'], 'fault@16b668')
    add(whole + same + ['mdgone 1', 'mdlast -', 'mdgive 0 1'], 'fault@170ac0')
    add(whole + same + ['mdgone 1', 'mdlast -', 'mdkeep 28 1', 'mdgive 0 1'], 'fault@170dec')
    add(whole + same + ['mdgone 1', 'mdlast -', 'mdkeep 28 1', 'mflags 2000', 'mdgive 0 1'], 'fault@565bb8')
    add(whole + same + ['mdgone 1', 'vst 0 0 11', 'mdgive 0 1'], 'fault@565144')
    add(whole + ['rqlist 0 0 0', 'rqset 0 10', poke('k0', 0x50, 1, 4), 'vst 0 20 0'] + same + ['mdgone 1', 'mdkeep 2e 1', 'mdgive 0 1'], 'fault@565928')
    add(whole + same + ['mdgone 2', 'mdrow 0'], 'fault@3fc308')
    add(whole + same + ['mdgone 3 0', 'mdgive 0 1'], 'fault@17101c')
    add(whole + same + ['mdgone 4', 'mdkeep 18 9', 'mdgive 0 1'], 'fault@1150cc')
    add(whole + same + ['vnone 4', 'mflags 40000', 'mdgive 0 1'], 'fault@4cf6fc')
    add(whole + same + ['vnone 3', 'mdgive 0 1'], 'fault@1708d8')
    startup_run.run(c, 'startup_mesh_material', cases, functions=FUNCTIONS, dead=DEAD, waive=WAIVE, start=[BASE + ON, BASE])
