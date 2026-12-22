"""One scene going and the next taking its place (docs/first-scene.md, "The scene goes"), against the original in Unicorn."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import NO_PROFILES  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import SCENE_FRAME, WHOLE_START, _w  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_scene_change.py', 'test_startup.py', 'test_game_ui_setup.py', 'test_actor_life.py')]
_NONE = ['rzq bsput 9b8' + ' 0' * 13, 'rzq bsleep 100000']
_GOOD = _NONE + ['rzq bsv 2', 'rzq bsleep 100000', 'rzq bsput 4dd8' + ' 0' * 12, 'rzq bsput 9b8' + ' 0' * 13]
_BEHIND = SCENE_FRAME[1:]   # the task manager's part, the save data's step and Save
# The first scene as the game makes it, at work with a good save.
AT_WORK = (WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill'] + _GOOD + ['rzframe', 'ftake 0', 'ftrees'] +
           SCENE_FRAME * 3 + ['frun 0 98'] + SCENE_FRAME * 3)
# The next scene asked for, its fader at its last step: one more and the first scene goes.
LEAVING = AT_WORK + ['rzslot 58'] + _BEHIND + ['ftake e', 'frun 1 1e'] + _BEHIND
GOES = ['rzleft', 'rzbye', 'frun 1 1', 'rzleft']
ANSWERED = [NO_PROFILES, 'rtitle clear', 'rtitle on', 'rtitle pass 2']
STARTS = [LEAVING, AT_WORK]
FUNCTIONS = [(0x0037B814, 4), (0x0029FB90, 52), (0x00152CB4, 32), (0x003D0FA4, 36), (0x003D0E10, 188), (0x00297A7C, 92), (0x002DF8FC, 80),
             (0x0058EDA0, 24), (0x0044191C, 24), (0x004B9AA0, 84), (0x00166620, 204), (0x0012ED38, 92), (0x0058E960, 40)]

WAIVE = (
    _w('the odd one before the pairs is one entry, so its loop ends after it', (0x0016666C, 'held')) +
    _w('the place found, 0 or more', (0x001666A4, 'held')) +
    _w('the last place, count - 1, checked against the count, which is not 0', (0x001666B0, 'failed'), (0x001666B4, 'failed'),
       (0x001666B8, 'held')) +
    _w('the loop\'s own bound checked again', (0x0012ED5C, 'failed'), (0x0012ED60, 'held'), (0x0012ED64, 'failed')))
ENDED = ['quit', 'start']   # the thread takes the message it finds, and ends


@test('startup_scene_change', sources=startup_run.SOURCES + ME)
def scene_change(c):
    """The start-up, the first scene, and the change to the title's: the next scene's fader at its last step takes the first scene
    away with its heap, the resource root's slot closes, and the task manager makes TaskFileSelect, prepares it on the prepare
    thread and enters it; then its first frames. Every heap with its blocks, free blocks and disposers, the two singletons'
    words, the open menus, the interface's nodes, the resource root and the method trees are compared after each step.
    The world is the real one, compared whole. Answered on both sides (startup_title.py, world_read.py): what the world's making
    calls that has no port, the light behind it, the 3D logo, the tour and the step of the camera of the room behind the title, the
    file select's three other screens and its list's buttons, the StreetPass part of a file, a file's name. No frame is drawn. By hand: a node leaving each list from every place, or not in it; the window going with either
    list's object gone; the message box with each of its flags; the StreetPass thread not started, ended, waited for, and said to be
    running still (what it does, 0x00297974, has no port, so it is told to quit before it starts); and
    either singleton with a disposer the game doesn't know."""
    title = ['rzframe'] + _BEHIND + ['rtitle put kind 0'] + _BEHIND + ['rtitle take', 'wowhole', 'ftake 2', 'ftrees', 'rzleft'] + (['rtitle slot 58', 'frun 2 1'] + _BEHIND) * 3 + ['rtitle take']
    cases = [(NORMAL, LEAVING + ANSWERED + GOES + title, None)]
    cases += [(NORMAL, LEAVING + ['rzother %x' % m] + GOES, None) for m in (0, 1)]
    drops = ['rzdrop %x %x %s' % (l, n, '-' if p == n else '%x' % p) for l in (0, 1) for n in range(6) for p in range(n + 1)]
    boxes = ['rzboxgone %x %x %x %x' % (k & 1, k >> 1 & 1, k >> 2 & 1, k >> 3) for k in range(16)]
    cases.append((NORMAL, AT_WORK + drops + boxes, None))
    cases += [(NORMAL, AT_WORK + ['rzwgone %x' % n], stop) for n, stop in ((0, None), (1, 'fault@166628'), (2, 'fault@12ed3c'))]
    cases += [(NORMAL, AT_WORK + ['rzcross ' + w for w in ways + ['gone']], None)
              for ways in ([], ENDED, ENDED + ['wait'], ENDED + ['as 1'], ENDED + ['as 2'])]
    startup_run.run(c, 'startup_scene_change', cases, functions=FUNCTIONS, waive=WAIVE, start=STARTS)
