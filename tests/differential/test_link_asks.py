"""What Link's states ask the game (src/game/player/player_host.h; docs/link.md, "What is answered from outside"), against the original in
Unicorn: his whole frame on the floor of his own house, with everything the game gives his state machine run for real on both sides, and every
byte of him and of his parts after it; and each question by itself, with what its callers give it."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import kcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_body import NORMAL  # noqa: E402
from test_link_door import SOUND  # noqa: E402
from test_link_frame import ONE, b  # noqa: E402
from test_link_step import ME as STEP, READY  # noqa: E402

ME = ['tests/differential/test_link_asks.py', 'tests/differential/test_link_door.py', 'tests/objects/kcl_file.py'] + STEP


def house():
    """From nothing: Link made in his own house, on its floor and between its walls (x -6 to 6.4, z -10 to -2, the floor at 0)."""
    i = READY.index('jheap c00000') + 1
    floor = kcl_file.in_archive('IndoorLight1.szs')[-1].hex()
    made = READY.index('lk make')
    return READY[:i] + ['tfile World/Byaml/IndoorLight1_stage.byaml', 'tstage 2', 'tsystem 0 0 0'] + READY[i:made] + ['la host'] + READY[made:] + ['lh on', 'lf room 2 0', 'col on'] + SOUND + [
        'slab SE_X', 'lnanswer', 'col read ' + floor, 'col still Actor/NotThere.kcl', 'col file 0 r', 'col place 0 0 0 0', 'col box 0', 'col update 0',
        'col as 0 77 1 0 0', 'col room 0 0', 'col first 0 0', 'col link 0', 'col rooms', 'la on', at(0, 0, -5)]


def at(x, y, z, way=0):
    return 'lf put atx %x aty %x atz %x way %x' % (b(x), b(y), b(z), way)


def stick(x, z):
    return 'lf stick %x %x' % (b(x), b(z))


def frames(n, each=1):
    return ['la frames %x' % each] * n


def press(bits, n=1, after=40):
    """A button pressed, held n frames and let go."""
    return ['la pad %x %x' % (bits, bits), 'la frames 1', 'la pad %x 0' % bits] + frames(n) + ['la pad 0 0'] + frames(after)


def ran(c, name, scenes):
    """Each scene's ops from house(), and where the original stops."""
    start = house()
    startup_run.run(c, name, [(NORMAL, start + frames(3) + ops, stop) for ops, stop in scenes], functions=(), start=start)


@test('link_asks_walks', sources=startup_run.SOURCES + ME)
def link_asks_walks(c):
    """He stands, walks, turns, stops, walks slowly and stands for long; walks against a wall and along it; and falls from three units up."""
    ran(c, 'link_asks_walks', [
        ([stick(0, -1)] + frames(20) + [stick(1, 0)] + frames(20) + [stick(0, 0)] + frames(20) + [stick(0.3, 0)] + frames(10) + [stick(0, 0)] + frames(10, 60), None),
        ([stick(-1, 0)] + frames(80) + [stick(-1, 1)] + frames(20) + [stick(0, 0)] + frames(4, 15), None),
        ([op for x, z in ((1, 1), (-1, 1), (-1, -1), (0.9, -1), (0.02, 0.01), (0, 1), (0, -1)) for op in [stick(x, z)] + frames(9)], None),
        ([at(0, 3, -5)] + frames(60), 'notported@4eb5e8')])


# Every state of the kinds of action that are ported, asked for with nothing it needs told: where the original stops, if it does. Those that go
# on until then ask what is ported; what a state is told, and the world it needs, are in the tests of each kind.
STATES = {0x0: None, 0x1: None, 0x2: 'notported@377220', 0x3: 'notported@377220', 0x4: None, 0x5: 'notported@4eb5e8', 0x6: 'notported@4eb5e8',
    0x7: 'notported@4eb5e8', 0x8: 'notported@4eb5e8', 0x9: None, 0xA: None, 0x31: None, 0x32: None, 0x33: None, 0x34: None, 0x35: None,
    0x36: 'notported@4e2880', 0x4A: None, 0x4B: None, 0x53: 'notported@148724', 0x54: None, 0x55: None, 0x56: 'notported@4c4a70', 0x57: None,
    0x58: 'fault@520a9c', 0x59: 'notported@28d700', 0x5A: 'fault@520b50', 0x5B: None, 0x5C: 'fault@52138c', 0x5D: None, 0x5E: None,
    0x5F: 'notported@2defcc', 0x60: None, 0x61: 'fault@3a6a10', 0x63: 'notported@4d80ec', 0x64: 'notported@4d80ec', 0x65: None,
    0x66: None, 0x78: None, 0x79: None, 0x7A: None, 0x91: 'fault@52a064'}
# His items, each by its number, on the button of the first slot
ITEMS = {0x1: None, 0x2: 'notported@38df24', 0x3: 'notported@1dd3a0', 0x4: 'notported@4e2880', 0x5: None, 0x6: 'notported@347950',
    0x7: 'notported@148724', 0x8: None, 0x9: 'notported@4c4a70', 0xA: 'notported@366fc8', 0xB: 'notported@3782d4', 0xC: 'notported@38df24',
    0xD: 'notported@38df24', 0xE: 'notported@38df24', 0xF: None, 0x10: 'notported@52e2b8', 0x11: 'notported@38df24', 0x16: 'notported@38df24',
    0x17: None}


@test('link_asks_states', sources=startup_run.SOURCES + ME)
def link_asks_states(c):
    ran(c, 'link_asks_states', [(['lf put request %x' % state] + frames(40), stop) for state, stop in STATES.items()])


@test('link_asks_items', sources=startup_run.SOURCES + ME)
def link_asks_items(c):
    """Each of his items used, and the two buttons that are no item's: the sword's and the action button's."""
    ran(c, 'link_asks_items', [(['lf put b1has %x' % item] + press(0x10, 15), stop) for item, stop in ITEMS.items()] +
        [(press(1), 'notported@2dca80'), (press(2), 'notported@32079c')])


def ask(what, *values):
    return 'la ask %s %s' % (what, ' '.join('%x' % (b(v) if isinstance(v, float) else v) for v in values))


NAN, INF, BIG = 0x7FC00000, 0x7F800000, 0x7F7FFFFF
SOUNDS = ('SE_PL_SLIDE', 'SE_PL_FALL', 'SE_S_URAOMOTE_AFTER')


@test('link_asks_each', sources=startup_run.SOURCES + ME)
def link_asks_each(c):
    """What none of the frames above gets to, asked by itself with what its callers give it, in the middle of a walk."""
    walked = [stick(0, -1)] + frames(12)
    kinds = [ask('class', i) for i in range(10)]
    # The last of his hearts gone: counted while nothing has him, and from 150 on he is put back on safe ground. Out through the door and down, he lands there
    ran(c, 'link_asks_each', [(walked + [ask('hearts', 0, 0)] + frames(6, 30), 'notported@4eb5e8')] + [(walked + ops, None) for ops in (
        [ask('hearts', 0, 0), stick(0, 0)] + frames(6, 30),
        [ask('size', v) for v in (0, 1, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0xC0000000, 0x40B60B60)] +
        [ask('way', *v) for v in ((0.0, 0.0, 1.0), (1.0, 5.0, 0.0), (-0.25, 0.0, -3.0), (0.0, 1.0, 0.0), (0.0, 0.0, NAN), (INF, 0.0, 1.0))] +
        # How fast he goes along a path (0x0037B4D4's three rates), and a gap that is under the least step
        [ask('chase', v, to, rate, least, BIG) for v in (0.0, 0.0179, 0.06, NAN) for to, rate, least in ((0.018, 0.02, 0.0003), (0.02, 0.1, 0.001), (0.06, 0.1, 0.001))] +
        [ask('row', 0x23), ask('row', 0x24), ask('side', 1, 0), ask('side', 0xFF, 1), ask('bits', 0), ask('bits', 0x81), ask('place')],
        # Him, his model and his gauge of hearts
        [ask('wall', v) for v in (0, 0x3F800000, 0xFFFFFFFF)] + [ask('hand'), ask('last', 0), ask('last', 1)] +
        [ask('hearts', has, v) for has in (12, 1, 0) for v in (0, 0xFFFFFFFE, 0xFFFFFFFC, 4, 0x7F)] +
        [ask('gone', v) for v in (0, 0x95, 0x96, 0x80000000)] + [ask('ended', 5)] + [ask('let', number, mark, 0.5, -1.0, 0.0) for number in (0, 0x400001) for mark in (0, 1)] +
        [ask('look', on, 1.5, 0.5, -7.0, 0.1, 0.5) for on in (1, 0)] + frames(3),
        # Whether he may leave the wall, by how free of it he is asked to be and by the byte at +0x5AD, whatever he is now
        [ask('leave', to, held, now) for to in (1.0, 0.5, 0.0, NAN) for held in (0, 1, 0xFF) for now in (1.0, 0.5, 0.0)] +
        # What each of these reads has others like it beside it: all apart
        [ask('stands', now, was, *more) for now in (0, 1, 8, 9, 0xF6) for was in (0, 9) for more in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (0x80, 1, 1))] +
        [ask('stick', far, up, way, 0x1234) for far, up in ((0.0, 1.0), (1.0, 0.0), (0.1, -1.0), (-1.0, 1.0), (NAN, 1.0)) for way in (0, 0x40000000, 0xFFFFFFFF)] +
        [ask('bottles', none) for none in (0, 0x12, 0x14, 0x16)],
        [ask('sort'), ask('sort', 2.5), ask('sort', 3.0, 1.0, 2.0, 0.5), ask('sort', *(float((5 * i) % 8) for i in range(8))), ask('sort', 1.0, 1.0, 0.0, NAN, INF)] +
        [ask('flat', empty, anyway, 1.0) for empty in (0, 1) for anyway in (0, 1)] + frames(2),
        # Part way out of the wall he is asked into one of two states, by whether his gauge is empty
        [ask('flat', 0, 1, 0.5)], [ask('flat', 1, 0, 0.5)], [ask('flat', 0, 0, 0.5)], [ask('flat', 1, 1, 0.5)],
        # What it is that he found, and what it waits on
        kinds + [ask('sand', 0), ask('sand', 1), ask('events'), ask('room')] +
        [op for v in (1, 0) for op in (ask('flag', 0x161, v), ask('kind', 4, 4, 0x161, 0x162), ask('kind', 0, 4, 0x21, 0x161))] + [ask('flag', 0x3C4, 1), ask('kind', 5, 4, 1, 0x3C4)],
        [ask('class', i) for i in range(10, 15)],
        [ask('light', 1.5, 0.5, -7.0, 4.8), ask('light', 0.0, -1.0, 2.0, 0.0)] + ['la ask effect Land', 'la ask effect -'] +
        ['la ask named %x SE_PL_JUMP' % kind for kind in (0, 1, 8, 0x18)] +
        [op for name in SOUNDS for op in ('la ask start ' + name, 'la ask stop %s 0' % name, 'la ask hold ' + name, 'la ask stop %s 5' % name)] +
        [op for i, name in enumerate(SOUNDS[:2]) for op in ('la ask speak %x %s' % (i, name), 'la ask stop %s 0' % name)] +
        [op for rate in ('0', '3f800000', '40000000', '40a00000') for name in (SOUNDS[0], 'SE_NONE') for op in
         ('la ask step %s %s' % (name, rate), 'la ask stop %s 0' % name)] +
        [ask('variable', 4, 1), ask('variable', 4, 0), ask('music')] + frames(2))])
