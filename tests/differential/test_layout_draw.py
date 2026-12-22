"""A layout's matrices and drawing (0x0040430C, 0x003FF964, 0x00503634; src/game/layout/drawer.cpp; docs/startup-world.md,
"Layout drawing"): a layout of the player's dump built (as in test_layout_build.py) and drawn as the interface object
draws a node's each frame, with its own drawer and draw info (tests/objects/startup_render.py, 'rldraw'), against the
original in Unicorn. Compared: every GPU command written, each pane's flags, alpha and matrix, the draw info and the
drawer; and that the original writes nothing else in the heap.

Pictures, windows and parts are not drawn yet (stops on both sides), so most cases make them plain panes in the loaded
file ('rpat'), and change one pane that has a parent and children, the changes worked out here from the dump.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import BASE as SET_UP, NORMAL  # noqa: E402
from test_layout_build import COMMON, GAME, F32, blocks, lay, layout_file, pat, retype  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_draw.py', 'test_layout_build.py', 'test_game_ui_setup.py')]
BASE = SET_UP + ['rgui 0 1']
GAME_BASE = BASE + ['rarc %x 1' % GAME]
PANES = ('pan1', 'pic1', 'txt1', 'wnd1', 'bnd1', 'prt1')
FLAGS, ORIGIN, ALPHA, MOVE, ROTATE, SCALE = 8, 9, 0xA, 0x2C, 0x38, 0x44   # a pane block's fields


def plain(slot, name):
    """Every picture, text box, window and part of `name` made a plain pane."""
    return [retype(slot, name, at, 'pan1') for k, at in blocks(layout_file(slot, name))
            if k in ('pic1', 'txt1', 'wnd1', 'prt1')]


def middle(slot, name):
    """The blocks (root, pane, child) of the first pane under the root that has a child itself."""
    stack, last, root = [], None, None
    for k, at in blocks(layout_file(slot, name)):
        if k in PANES:
            root = at if root is None else root
            if len(stack) == 2:
                return root, stack[1], at
            last = at
        elif k == 'pas1':
            stack.append(last)
        elif k == 'pae1':
            last = stack.pop()
    raise AssertionError('%s has no pane under a pane under its root' % name)


def changed(name, change, draws=('rldraw',), slot=GAME, which=1):
    """`name` with only plain panes and `change` ({field: bytes}) made to its root, middle pane or child, drawn."""
    at = middle(slot, name)[which]
    return plain(slot, name) + [pat(slot, name, at + f, d) for f, d in change.items()] + [lay(slot, name)] + list(draws)


FUNCTIONS = [(0x0040430C, 68), (0x0040001C, 84), (0x003FF964, 1232), (0x003FFE90, 24), (0x00405EEC, 24),
             (0x00503634, 104), (0x0067F3A8, 232), (0x00403F7C, 76), (0x00420028, 76), (0x00420074, 148),
             (0x00401E14, 48), (0x0041F734, 152), (0x0041F3C0, 120), (0x0041FFA0, 60), (0x0041FFDC, 76),
             (0x00403F18, 40)]
# Not reached, each for the reason given:
NO_NULL = 'the walk\'s checks for a null pane: the child list\'s links are never null, and a pane counting children has one'
SEND = 'drawing state still to be sent when the drawer is ended (+0x30): only a picture, a window or a text box sets it'
BEGIN = 'the send of the state (0x0041F7EC) the drawer\'s begin never asks for: 0x00420028 passes 0'
WAIVE = [(0x0067F3EC, 'held'), (0x0067F428, 'held'), (0x0067F440, 'held'), (0x0067F444, 'failed'),
         (0x0067F470, 'held'), (0x0067F474, 'failed'),                                                    # NO_NULL
         (0x0041FFC0, 'failed'), (0x0041FFC4, 'run'), (0x0041FFC8, 'run'),                                # SEND
         (0x00401E2C, 'failed'), (0x00401E30, 'run'), (0x00401E34, 'run'), (0x00401E38, 'run')]           # BEGIN


def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    tree = 'Gm_SelectItemBtn'
    one = [bytes([v]) for v in range(256)]
    return [
        # as the dump has them: no picture shown, then one shown; a second draw with nothing changed, and one that makes every matrix again
        (GAME_BASE + [lay(GAME, 'Gm_SelectItemEmptyBtn'), 'rldraw', 'rldraw', 'rldraw 1'], None),
        (GAME_BASE + [lay(GAME, 'Gm_HeartEffects'), 'rldraw'], 'notported@43729c'),
        # whole trees of plain panes
        (BASE + plain(COMMON, 'Cm_ScreenB') + [lay(COMMON, 'Cm_ScreenB'), 'rldraw'], None),
        (GAME_BASE + plain(GAME, 'Gm_ExplainItemMaskB') + [lay(GAME, 'Gm_ExplainItemMaskB'), 'rldraw'], None),
        (GAME_BASE + changed(tree, {}, ('rldraw 0 0 1', 'rldraw 1 1', 'rldraw 1 0')), None),
        # hidden: left as it is, forced, and with the draw info's flag that computes hidden panes; then the root
        (GAME_BASE + changed(tree, {FLAGS: one[0]}, ('rldraw', 'rldraw 1', 'rldraw 1 2')), None),
        (GAME_BASE + changed(tree, {FLAGS: one[0]}, ('rldraw', 'rldraw 1'), which=0), None),
        # alpha 0 and passed down: left, forced, computed by the draw info's flag; alpha 0 not passed down
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0]}, ('rldraw', 'rldraw', 'rldraw 1')), None),
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0]}, ('rldraw 1 4',)), None),
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0]}, ('rldraw 1 4',), which=0), None),
        (GAME_BASE + changed(tree, {FLAGS: one[1], ALPHA: one[0]}), None),
        # an alpha passed down, from the root and the middle pane, and a whole one
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0x80]}), None),
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0x33]}, which=0), None),
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0x77]}, which=2), None),
        (GAME_BASE + changed(tree, {FLAGS: one[3], ALPHA: one[0xFF]}), None),
        # the location adjust, and a pane whose matrix is left alone
        (GAME_BASE + changed(tree, {FLAGS: one[5]}, ('rldraw', 'rldraw 1 1')), None),
        (GAME_BASE + changed(tree, {FLAGS: one[0x41]}), None),
        # its own matrix given, and none there
        (GAME_BASE + changed(tree, {FLAGS: one[0x21]}), 'fault@114e84'),
        (GAME_BASE + changed(tree, {FLAGS: one[0x21]}, ('rldraw 0 0 0 1',)), None),
        # what the drawing refuses
        (GAME_BASE + changed(tree, {}, ('rldraw', 'rldrawg')), None),
    ] + [
        # placed from each edge of its parent
        (GAME_BASE + changed(tree, {ORIGIN: one[v], MOVE: F32(3.25) + F32(-7.5) + F32(0.5)}), None)
        for v in (0x10, 0x20, 0x40, 0x80, 0x95, 0xF0)
    ] + [
        # the root placed by a parent it does not have
        (GAME_BASE + changed(tree, {ORIGIN: one[v]}, which=0), 'fault@%x' % pc)
        for v, pc in ((0x10, 0x3FFAD8), (0x20, 0x3FFAE8), (0x40, 0x3FFB0C), (0x80, 0x3FFB1C))
    ] + [
        # turned about each axis and all three, with a scale that differs by axis
        (GAME_BASE + changed(tree, {MOVE: F32(12.5) + F32(-3.0) + F32(2.0), ROTATE: b''.join(F32(a) for a in turn),
                                    SCALE: F32(1.75) + F32(-0.6)}), None)
        for turn in ((30.0, 0.0, 0.0), (0.0, -75.5, 0.0), (0.0, 0.0, 200.25), (12.0, 34.0, 56.0), (-0.0, 0.0, -0.0),
                     (0.0, 0.0, -725.0), (0.0, 0.0, 0.0))
    ]


# A pane is changed by its file: none of these cases needs one the build stops at.
@test('startup_layout_draw', sources=startup_run.SOURCES + ME)
def layout_draw(c):
    startup_run.run(c, 'startup_layout_draw', [(NORMAL, o, s) for o, s in cases()], waive=WAIVE, functions=FUNCTIONS)
