"""The draws with commands or shaders of their own against the original's: a type 2 instance's mesh (0x00171510, src/game/graphics/
model_instance2.cpp; docs/bch.md, "Type 2") and the shader holder's two draws (0x002C1E4C, 0x002C21E0, src/game/graphics/shader_holder.cpp;
docs/bch.md, "The shader holder's draws"), which nothing in the game fills or calls, on made-up things."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_mesh_material as material  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, NORMAL, full  # noqa: E402
from test_light_calc import FS, ON  # noqa: E402
from test_mesh_material import BASE, BEGIN, END, VIEW, plain  # noqa: E402
from test_model_instance_two import fresco  # noqa: E402

ME = ['tests/differential/test_own_draw.py', 'tests/differential/test_model_instance_two.py', 'tests/differential/test_model_instance.py'] + material.ME
MADE = ['minst 2 1 1 0 0 0', 'vb 168 ff', 'vme 0 0 9c 1', VIEW] + plain(1)
# Each of the two: the shader's number (0 to 2) and the pass (0 to 5) are below the bounds looked at again; the thing's number is below how
# many there are, as just seen.
DEAD = [(at + a, 'failed') for a in (0x002C1F30, 0x002C1F34, 0x002C1F3C) for at in (0, 0x394)] + [
    (at + a, 'held') for a in (0x002C1FA4, 0x002C20D4) for at in (0, 0x394)]
READY = ['mdlast m0', 'mdgive 0 1']   # the material is the last one's: its lights are the ones left


@test('startup_own_mesh', sources=startup_run.SOURCES + ME)
def own_mesh(c):
    """The fresco's model and another, with no triangles, one and all, by each pass and one past them, in passes it is in and not, its place
    and its shader's switches changed; and with no commands of its own;
    and one whose first shape sets no switches."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    r = random.Random(381)
    for model in (fresco(), full(BOWA)):
        ops = [BEGIN, 'mzwords']
        for n in (0, 1, 2, 0x5A, 0x55555556, 0xFFFFFFFF, 0x80000000):
            for use in (0, 1, 2, 0xFFFFFFFF):
                ops += ['mztri %x' % n, 'mzuse %x' % use, 'mzbool %x' % (0x7FFF0000 | r.getrandbits(16))] + READY + ['mddraw 0 0', 'mzwords']
            ops += [END, BEGIN]
        ops += ['mztri 3', 'mzuse 0'] + [op for k in (0, 1, 2, 5, 7) for op in READY + ['mddraw 0 %x' % k]]
        ops += ['mzat ' + FS(*(r.uniform(-9, 9) for _ in range(12)))] + READY + ['mddraw 0 0', 'mdlast -', 'mddraw 0 0', 'mzwords']
        ops += ['mdkeep 14 1', 'mddraw 0 0', 'mdkeep 18 7', 'mddraw 0 0']   # another binary's shader there, then another of the same
        ops += ['vb 168 0', 'mddraw 0 0', 'vb 168 ff', 'vme 0 0 9c 0', 'mddraw 0 0', 'mddraw 0 7', 'mzwords']
        ops += ['vme 0 0 9c 1', 'mzbare 0', 'mzuse 0', 'mzbool 7fff1234', 'mztri 4', 'mddraw 0 0', 'mzwords', 'mzuse 1', 'mddraw 0 0', 'mzbare 1', 'mzbool 7fff5678',
                'mztri 5', 'mddraw 0 0', 'mzwords']   # with no list of its own
        ops += ['mdmadeup 1', 'mzbool %x' % r.getrandbits(32), 'mzuse 0', 'mddraw 0 0', 'mzwords']   # its switches' word taken whole
        add(BASE + ON + model + MADE + ops + [END])
    add(BASE + ON + fresco((0x4DC, 0)) + MADE + [BEGIN, 'mztri 2'] + READY + ['mddraw 0 0'], 'fault@1715c0')
    startup_run.run(c, 'startup_own_mesh', cases, functions=[(0x00171510, 344)], start=[BASE + ON, BASE])


@test('startup_shader_draws', sources=startup_run.SOURCES + ME)
def shader_draws(c):
    """Both of the shader holder's draws in every pass and one past them: with nothing of its own, as in the game, left out or not; then with
    made-up things in its arrays, each drawn in the ways it has; lists taken away; things that change the array as they are drawn."""
    cases = []
    add = lambda ops, at=None: cases.append((NORMAL, ops, at))
    every = lambda: ['mzdraw %x %x' % (d, k) for d in (0, 1) for k in range(8)] + ['mzdraw 0 ffffffff']
    start = BASE + ['rshd', BEGIN]
    ops = every()
    for out in (1, 2, 3, 0xFFFFFFFC, 0):
        ops += ['mzout %x' % out] + every()
    add(start + ops + [END])
    things = ['mzitem %x %x 3 0' % (i, i) for i in range(16)]
    r = random.Random(3810)
    ops = list(things)
    for n in range(12):
        ops += ['mzfill %x ' % a + ' '.join(r.choice(['-'] + ['%x' % i for i in range(16)] * 2) for _ in range(r.randrange(5))) for a in range(3)]
        ops += ['mzpass %x %x %x' % (a, k, r.choice((0, 1, 0x80))) for a in range(3) for k in range(6)] + every() + [END, BEGIN]
    add(start + ops + [END])
    on = ['mzpass %x %x 1' % (a, k) for a in range(3) for k in range(6)]
    full_ = things + on + ['mzfill 0 f 1 2 4', 'mzfill 1 8 f - f', 'mzfill 2 5 a']
    ops = list(full_)
    for k in range(4):
        ops += ['mznolist %x' % k] + every() + [END, BEGIN]
    add(start + ops + [END])
    # each kind of list the first one called since the recording began
    ops = list(full_)
    for left in ([], ['mznolist 0']):
        ops += left + [op for d, k in ((0, 0), (0, 1), (1, 0), (1, 5)) for op in (END, BEGIN, 'mzdraw %x %x' % (d, k), 'mzdraw %x %x' % (d, k))]
    add(start + ops + [END])
    # the number of things less, more and none once one is drawn
    for n in (0, 1, 2, 4):
        ops = things + on + ['mzitem 0 f 0 %x' % n, 'mzfill 0 f f f f', 'mzfill 0 0 f', 'mzdraw 0 0', 'mzfill 0 0 f', 'mzdraw 0 1', 'mzfill 0 0 f', 'mzdraw 1 0',
                             'mzfill 0 0 f', 'mzdraw 1 5']
        add(start + ops + [END])
    add(start + ['mzgone', 'mzdraw 0 6', 'mzout 1', 'mzdraw 0 0', 'mzout 0', 'mzdraw 0 0'], 'fault@2c1e8c')
    add(start + ['mzgone', 'mzdraw 1 6', 'mzout 2', 'mzdraw 1 0', 'mzout 0', 'mzdraw 1 0'], 'fault@2c2220')
    startup_run.run(c, 'startup_shader_draws', cases, functions=[(0x002C1E4C, 908), (0x002C21E0, 908)], dead=DEAD, start=[BASE])
