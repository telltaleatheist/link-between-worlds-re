"""A model that can fade, drawn (src/game/graphics/mesh_pairs.cpp; docs/bch.md, "A model that fades"), and a texture of its own given to a
mesh, against the original's: 0x00330B40, 0x003308E0 and 0x00330018, on type 0 instances of the game's own models; and
0x0038789C, the picture's filter's colors given to its mesh (src/game/graphics/asset_singleton.cpp)."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_mesh_material as material  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, NORMAL, full  # noqa: E402
from test_light_calc import ON, F  # noqa: E402
from test_mesh_material import BASE, BEE, BEGIN, COURSE, END, TITLE, VIEW, plain  # noqa: E402

ME = ['tests/differential/test_mesh_pairs.py'] + material.ME
FUNCTIONS = [(0x00330B40, 576), (0x003308E0, 608), (0x00330018, 456), (0x0068B874, 88), (0x0038789C, 160)]
DEAD = [(0x00330988, 'held'),   # the guard is taken when its bit is clear, as just seen
        (0x00330D60, 'failed'), (0x00330D64, 'failed'), (0x00330D68, 'held'),   # with no mesh it stopped at the first look
        (0x0068B8A0, 'held')]   # an odd number, as just seen, is not 0
SOLID = '3f800000'
FADES = (SOLID, F(0.5), F(0.999), F(0.004), '1', '0', '80000000', F(-1.0), F(1.5), '3f800001', '7f800000', '7fc00000', 'ffc00000')


def pair(path, n=1, flags=1):
    """A type 0 instance of a model, the one before it what a faded one's depth is drawn as; the second half of a pair is mesh 80 on."""
    return BASE + ON + full(TITLE) + ['minst 1 1 1 0 0 0', 'mdother'] + full(path) + ['minst 0 1 1 0 0 0', 'vb 168 ff', 'vme 0 0 9c 1', 'vme 1 0 9c 1', VIEW] + plain(n, flags) + [
        'mdsurface 1', 'mdlists 10 8']


@test('startup_mesh_pairs', sources=startup_run.SOURCES + ME)
def mesh_pairs(c):
    """Each of a pair drawn at each solidity, in each pass, with depth writes on or off and an alpha test or none, after each other, after
    another mesh of the same material and after none; the lists each calls there or not; and a texture attached for each unit."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    ready = ['mdlast m80', 'mdgive 80 1']   # the material is the last one's: its lights are the ones left
    # each at each solidity, with depth writes off or on and tested or not, in a pass it is in, in none and in the first
    for flags in (0, 1):
        for tested in (0, 1):
            ops = [BEGIN]
            for off in (0, 1):
                ops += ['mdtested 0 %x' % tested, 'mdtested 80 %x' % tested, 'vme 0 0 b0 %x' % off, 'vme 1 0 b0 %x' % off]
                for fade in FADES:
                    ops += ['vi 154 ' + fade] + ready
                    ops += [op for k in (0, 2) for op in ('mdlast ' + ('m0' if tested or fade == SOLID else 'o0'), 'mddraw 0 %x' % k)]
                    ops += [op for k in (0, 2) for last in ('m0', 'm80', '-') for op in ready + ['mdlast ' + last, 'mddraw 80 %x' % k]]
            add(pair(BOWA, 1, flags) + ops + [END])
    half = 'vi 154 ' + F(0.5)
    add(pair(BOWA) + [half, BEGIN] + ready + ['vb 168 0', 'mddraw 0 2', 'mddraw 80 2', 'vb 168 ff', 'vme 0 0 9c 0', 'vme 1 0 9c 0', 'mddraw 0 2',
                                              'mddraw 80 2', END])
    # each kind of last mesh before the second: of the same material, of another, a thing that is no mesh, none
    for path, n in ((COURSE, 12), (TITLE, 2)):
        ops = [half, 'mdthings', 'mditem 0 0 0 1 1', BEGIN]
        for last in ['m%x' % k for k in range(4)] + ['m%x' % k for k in range(0x80, 0x84)] + ['i0', 'o0', '-']:
            for m in (0x80, 0x81):
                ops += ['mdlast m%x' % m, 'mdgive %x 1' % m, 'mdlast ' + last, 'mddraw %x 0' % m]
        add(pair(path, n) + ops + [END])
    # what its state's flags are after its lights were left out
    ops = [half, 'mdtested 0 1', BEGIN] + ready
    for flags in (0, 1, 0x100, 0x101, 0x31):
        ops += ['vst 0 0 %x' % flags, 'mdlast m0', 'mddraw 0 0', 'mdlast -', 'mdkeep 2e ffff', 'mddraw 0 0',
                'vst 0 0 %x' % flags, 'mdlast -', 'mdkeep 28 1', 'mddraw 0 0']   # the lights given again
    add(pair(BOWA) + ops + [END])
    # the lists each calls: there or not, first in the GPU's list and not
    ops = [half, 'mdtested 0 1', BEGIN] + ready
    for lists in ('10 8', '0 0', '40 40'):
        for m in ('0', '80'):
            ops += ['mdlists ' + lists, 'mdlast ' + ('m0' if m == '0' else 'm80'), END, BEGIN, 'mddraw %s 0' % m] + ready + ['mdlast -', 'mdkeep 2e ffff', 'mddraw %s 0' % m]
    add(pair(BOWA, 1, 0) + ops + [END])
    # the depth's material not left by the mesh before, and none to take
    add(pair(BOWA) + [half, BEGIN] + ready + ['mdlast m0', 'mddraw 0 0', END])
    add(pair(BOWA) + [half, BEGIN] + ready + ['mdsurface 0', 'mddraw 0 0'], 'fault@330d20')
    add(pair(BOWA) + [half, BEGIN] + ready + ['mdsurface 2', 'mddraw 0 0'], 'fault@1708b4')
    # a texture of its own for each unit, and for none; first in the GPU's list and not; and each way it can be called
    ops = [BEGIN, 'mdlast m0', 'mdgive 0 1']
    for k in ('0', '1', '2', '-'):
        for unit in range(4):
            ops += ['mdtexture 0 0 %s %x' % (k, unit), 'mdtexture 1 0 1 %x' % ((unit + 1) % 3), 'mdlinks 0 1 t0 t1', END, BEGIN, 'mdgive 0 0', 'mdgive 0 0']
    for call in (0, 1, 2, 3):
        ops += ['mdtexture 0 0 0 0', 'mdcall 0 %x' % call, 'mdlinks 0 1 t0', 'mdgive 0 0']
    for unit in range(3):
        ops += ['mdtexture 0 0 0 %x' % unit, 'mdlinks 0 1 t0', 'mdnolist 0 x 0 %x' % unit, 'mdgive 0 0']
    add(BASE + ON + full(BEE) + material.MADE + plain(1) + ops + [END])
    # the filter's colors: each taken or not, by which of the six each stage names
    ops = [BEGIN, 'mdlast m0']
    for named in (0x000000, 0x543210, 0x012345, 0x333333, 0xF16A58, 0xFF6655):
        for taken in (0, 1, 0x3F, 0x2A, 0x15):
            ops += ['mdstate 0 8 %x' % named, 'mdfilter %x 11223344 80000001 ffffffff 0 ff00ff00 7f7f7f7f' % taken, 'mdlinks 0 1 f', 'mdgive 0 0']
    add(material.made(BOWA) + plain(1) + ops + [END])
    startup_run.run(c, 'startup_mesh_pairs', cases, functions=FUNCTIONS, dead=DEAD, start=[BASE + ON, BASE])
