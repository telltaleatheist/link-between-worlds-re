"""The shadows (src/game/graphics/shadow.cpp; docs/render-task.md, "The shadows drawn") against the original's: made and destroyed
(0x002C3980, 0x002C3B08), whether each is seen (0x002C35A4, 0x0051E740), each drawn (0x002C3870), and a kind's drawn (0x00518694,
0x0058D680), with the shapes of the game's own file."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_lights  # noqa: E402
import test_mesh_material as material  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import NORMAL  # noqa: E402
from test_light_calc import ON, F, FS  # noqa: E402
from test_mesh_material import BEGIN, END, VIEW  # noqa: E402

ME = ['tests/differential/test_shadow.py'] + material.ME
FUNCTIONS = [(0x002C3980, 392 - 0x24), (0x002C3B08, 96), (0x002C35A4, 716 - 12), (0x0051E740, 268 - 4), (0x002C3870, 272 - 8),
             (0x0058D680, 64), (0x00518694, 840 - 28)]
DEAD = [(0x002C3A68, 'failed'), (0x002C3A9C, 'failed'), (0x002C3AA4, 'failed')]   # its kind is 0, and a shape with a box is below 5
BASE = test_lights.BASE + ['rlight', 'rcon', 'brec 2 ActorCommon.szs', 'rshw'] + ON
WIDE = 'mhview 1 0 ' + FS(-1e6, -1e6, -1e6, 1e6, 1e6, 1e6)
NOWHERE = 'mhview 1 0 ' + FS(5e6, 5e6, 5e6, 6e6, 6e6, 6e6)
ODD = ('0', '80000000', '7f800000', 'ff800000', '7fc00000', 'ffc00000', '1', F(1.0), F(-1.0))


@test('startup_shadow', sources=startup_run.SOURCES + ME)
def shadow(c):
    """A shadow of each shape and of one past them made, moved, looked for and drawn; its box against views whose box and planes just
    miss it, and against odd numbers; and each kind's draw with shadows seen and not, of shapes there and not."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    r = random.Random(380)
    some = lambda n, top: [r.uniform(-top, top) for _ in range(n)]
    where = lambda i: 'mhat %x ' % i + FS(*some(9, 1.5), *some(3, 200.0), *some(3, 30.0))
    # each made, asked before and after it moves, hidden and shown again, its box kept while it does not move
    for shape in (0, 1, 2, 3, 4, 5, 7, 8, 0xFF):
        ops = [WIDE, 'mhmake 0 %x' % shape, 'mhseen 0 1', 'mhset 0 a4 1', 'mhseen 0 1', 'mhseen 0 12e']
        for _ in range(3):
            ops += [where(0), 'mhset 0 a0 1', 'mhset 0 a3 0', 'mhseen 0 1', 'mhset 0 a3 0', 'mhseen 0 1']
        ops += ['mhset 0 a1 0', 'mhseen 0 2', 'mhset 0 a1 1', NOWHERE, 'mhseen 0 2', WIDE, 'mhseen 0 1', NOWHERE, 'mhset 0 a4 3', 'mhseen 0 5',
                'mhset 0 a4 0', 'mhset 0 a3 1', 'mhseen 0 2', 'mhset 0 a7 1', 'mhset 0 a6 1', 'mhset 0 a3 0', WIDE, 'mhseen 0 1', 'mhfree 0']
        add(BASE + ops)
    # odd numbers where it is
    ops = [WIDE, 'mhmake 0 2']
    for a in ODD:
        for b in ODD[::2]:
            ops += ['mhat 0 ' + ' '.join([a, b, F(1.0)] * 3 + [F(2.0)] * 3 + [F(1.0), b, a]), 'mhset 0 a0 1', 'mhset 0 a3 0', 'mhseen 0 1']
    add(BASE + ops)
    # a box and a view's box and planes: each side just past, just touching, odd
    box, ops = (-2.0, 1.0, 3.0, 4.0, 5.0, 9.0), []
    for k in range(3):
        for low, high in ((4.0, 9.0), (4.5, 9.0), (-9.0, -2.0), (-9.0, -2.5), (0.0, 1.0)):
            view = [-1e3] * 3 + [1e3] * 3
            view[k], view[3 + k] = low + (0, 1, 6)[k], high + (0, 1, 6)[k]
            ops += ['mhview %x 0 ' % on + FS(*view) for on in (1,)] + ['mhin ' + FS(*box)] + ['mhview 0 0 ' + FS(*view), 'mhin ' + FS(*box)]
    whole = FS(*[-1e3] * 3, *[1e3] * 3)
    for a in ODD:
        for k in range(6):
            words = whole.split()
            words[k] = a
            of = FS(*box).split()
            of[k] = a
            ops += ['mhview 1 0 ' + ' '.join(words), 'mhin ' + FS(*box), 'mhview 1 0 ' + whole, 'mhin ' + ' '.join(of)]
        for k in range(4):
            plane = FS(0.5, -0.25, 0.125, -20.0).split()
            plane[k] = a
            ops += ['mhview 1 1 ' + whole + ' ' + ' '.join(plane), 'mhin ' + FS(*box)]
    # planes so near the box's corner that the order of the sum decides
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    near = 0
    while near < 12:
        p = [f32(v) for v in some(3, 1.0)]
        x, y, z = (f32(p[k] * (box[k] if p[k] >= 0 else box[3 + k])) for k in range(3))
        p.append(f32(-(x + y + z)))
        sums = f32(f32(y + z) + f32(p[3] + x)), f32(f32(f32(x + y) + z) + p[3])
        if (sums[0] > 0) != (sums[1] > 0):
            near += 1
            ops += ['mhview 1 1 ' + whole + ' ' + FS(*p), 'mhin ' + FS(*box)]
    for _ in range(150):
        n = r.choice((1, 2, 4, 6))
        ops += ['mhview 1 %x ' % n + whole + ' ' + FS(*[v for _ in range(n) for v in some(3, 1.0) + some(1, 9.0)]), 'mhin ' + FS(*box)]
    add(BASE + ops)
    # each drawn, moved since or not, with each shape
    ops = [VIEW, 'mhmake 0 0', 'mhmake 1 2', 'mhmake 2 5', BEGIN]
    for i in range(3):
        ops += [op for k in range(5) for op in ('mhone %x %x' % (i, k), where(i), 'mhset %x a0 1' % i, 'mhone %x %x' % (i, k), 'mhone %x %x' % (i, k))]
    add(BASE + ops + [END])
    # the lists: each kind's, one past them in the first, destroyed out of order and twice made
    add(BASE + ['mhmake %x %x' % (i, i) for i in range(4)] + ['mhfree 1', 'mhfree 3', 'mhfree 0', 'mhmake 5 0', 'mhfree 2', 'mhfree 5', 'mhmake 6 1',
                                                              'mhset 6 a2 2', 'mhfree 6'])
    # which passes each draw is in
    ops = []
    for made in ([], ['mhmake 0 0']):
        ops += made + [op for on in (0, 1) for op in ['mhuse 1' + ' %x' % on * 4] + ['mhpass %x %x' % (d, k) for d in range(4)
                                                                                    for k in (0, 1, 5, 6, 0xFFFFFFFF)]]
    add(BASE + ops)
    # a kind's drawn: each of its draws, with its lights kept and not, by the shader in use
    five = [op for i in range(6) for op in ('mhmake %x %x' % (i, i), where(i))]
    ready = BASE + [VIEW, WIDE] + five + ['mhuse 1 1 1 1 1', 'mhset 1 a1 0', 'mhset 4 a1 0', BEGIN]
    ops = ['mhdraw 0 6']
    for flags in (0x100, 0x101, 0, 1):
        for left in ([], ['mdkeep 14 1'], ['mdkeep 18 7'], ['mdkeep 1a 3'], ['mdkeep 18 7', 'mdkeep 1a 3']):
            ops += [op for d in (0, 1) for op in ['mhdraw %x 0' % d, 'mhstate %x' % flags] + left + ['mhdraw %x 5' % d]]
    # after another's draw, that left its own there
    ops += ['mdthings', 'mditem 0 0 0 1 1'] + [op for d in (0, 1) for op in ('mdlast i0', 'mdkeep 2c 1', 'mdkeep 28 1', 'mhdraw %x 0' % d)]
    add(ready + ops + [END])
    # its shadows: none, seen, not seen, of a shape there is not, of one past them; the second kind; a kind past them; not set up
    ops = ['mhdraw 2 0', 'mhkind 2 2', 'mhdraw 2 0', 'mhkind 2 0', NOWHERE] + ['mhset %x a3 0' % i for i in range(6)] + ['mhdraw 0 0', WIDE, 'mhdraw 0 0']
    ops += ['mhshape 2 -', 'mhdraw 0 0', 'mhshape 2 1', 'mhset 3 18 9', 'mhdraw 0 0', 'mhuse 0 1 1 1 1', 'mhdraw 0 0', 'mhuse 1 0 0 0 0', 'mhdraw 0 0']
    add(ready + ops + [END])
    ops = ['mhset 2 a2 0', 'mhfree 1', 'mhfree 2', 'mhfree 3', 'mhfree 4', 'mhfree 5', 'mhoff 0 1', 'mhdraw 0 0']   # counted, and none there
    add(ready + ops + [END])
    # a shader with a geometry shader, after one without and after itself
    ops = ['mhdraw 0 0', 'mhgeometry 0', 'mhdraw 0 0', 'mhdraw 0 0', 'mdkeep 18 7', 'mhdraw 0 0', 'mhgeometry ffff', 'mhdraw 0 0']
    add(ready + ops + [END])
    # nothing to call: no list, and one first in the GPU's list
    ops = [BEGIN, 'mhstate 0', 'mhdraw 0 0', END, BEGIN, 'mdkeep 18 7', 'mhdraw 0 0', 'mhnolist', 'mdkeep 14 1', 'mhdraw 0 0']
    add(ready + [END] + ops + [END])
    # taken out of its list before it goes
    add(BASE + ['mhmake 0 0', 'mhmake 1 1', 'mhoff 0 1', 'mhfree 0', 'mhfree 1'])
    startup_run.run(c, 'startup_shadow', cases, functions=FUNCTIONS, dead=DEAD, start=[BASE])
