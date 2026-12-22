"""The start-up's three faders with layouts (src/game/common/fader_tasks.cpp, layout_holder.cpp; docs/startup-world.md
"Start-up H2"): the fader set's first task (0x006883B0, 0x00323C94), the second circle wipe (0x003BCA74) and the second
loading fader (0x003A0528), each with its interface node (0x0043BDF4, 0x00462CB0) and the node's layout and animations.
Made in the render task's heap after the game's interface is set up, by the set's own factories; every byte written of
every block made is compared (tests/objects/startup_render.py, 'rfmk'), against the original in Unicorn after main and
the run.
"""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import BASE  # noqa: E402

ME = ['tests/differential/test_faders.py', 'tests/differential/test_game_ui_setup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
UI = BASE + ['rgui 0 1']
# Bytes of the two layouts changed where they are loaded (Lyt_Common, archive slot 2): then an offset and its bytes
WIPE, ICON = ('rpat 2 %s ' % n.hex() for n in (b'Cm_Wipe', b'Cm_LoadIconT'))
FUNCTIONS = [(0x006883B0, 0x38), (0x00323C94, 0x90), (0x0043BDF4, 0x198), (0x00462CB0, 0x12C), (0x005229AC, 0x3C),
             (0x00167E04, 0x40), (0x003BCA74, 0x78), (0x003A0528, 0x7C),
             (0x00323BF0, 0xC), (0x003BC9A4, 0x10), (0x003A0454, 0x10)]
CASES = [
    (UI + ['rfmk 0'], None),
    (UI + ['rfmk 2'], None),
    (UI + ['rfmk 3'], None),
    (UI + ['rfmk 0', 'rfmk 2', 'rfmk 3', 'rfmk 0'], None),
    # the wipe's picture under another name, then of a kind that is no picture: none
    (UI + [WIPE + '200 51', 'rfmk 2'], None),
    (UI + [WIPE + '1f4 ' + b'bnd1'.hex(), 'rfmk 2'], None),
    # the icon's back pane under another name, then already hidden; the third hidden, so it is shown and its holder told
    (UI + [ICON + 'd38 51', 'rfmk 0'], None),
    (UI + [ICON + 'd34 02', 'rfmk 3'], None),
    (UI + [ICON + '10d8 00', 'rfmk 0'], None),
    # room for no task; for the task alone (the interface's list then sorts a null node, FIX (A)); for its node but not its holder
    (UI + ['rfill 0', 'rfmk 0', 'rfmk 2', 'rfmk 3'], None),
    (UI + ['rfill 2f4', 'rfmk 0'], 'fault@60b5c4'), (UI + ['rfill 200', 'rfmk 2'], 'fault@60b5c4'),
    (UI + ['rfill 2e8', 'rfmk 3'], 'fault@60b5c4'),
    (UI + ['rfill 390', 'rfmk 0'], 'fault@1673e4'), (UI + ['rfill 2a8', 'rfmk 2'], 'fault@1673e4'),
    (BASE + ['rfmk 0'], 'fault@12ed08'),   # no interface to put the node in (FIX (A))
    # the set with all its own faders: each made ready (0x0014A354), with its class's steps
    (UI + ['rm1c 1', 'fset 1'] + [o for i in range(15) for o in ('fsgo %x 0' % i, 'fsgo %x fffffff8' % i)], None),
    # the first scene asked for with its real fader (0x0014ADB4), then made, to the stop at its prepare
    (UI + ['rm1c 1', 'fset 1', 'fdrop', 'rfirst', 'rfirst', 'rbefore', 'lsleep 1'], 'notported@25d9a0'),
]
# A real fader's calc (0x0048DD08) in each state, below, at and past the state's last step, alone and between two tasks,
# in two ways of changing them.
STEPS = [o for f in ('0', '1', '2') for state in (1, 2, 3) for step in (0, 0x27, 0x28, 0x29, 0x9F, 0xA0, 0xBE, 0xBF)
         for o in ('fs %s 5 %x 28 a0 be 1 %x' % (f, step, state), 'fc ' + f)]
CASES += [(UI + ['fset 1', 'fdrop', 'ftake 0', 'ftake 2', 'ftake 3'] + STEPS, None),
          (UI + ['fset 1', 'fdrop', 'ftake 0', 'fk - -', 'fk - -', 'fo 0 1 2', 'fs 0 0 28 28 a0 be 0 1', 'fc 0', 'fc 0',
                 'fs 0 0 a0 28 a0 be 1 2', 'fc 0', 'fs 0 0 be 28 a0 be 1 3', 'fc 0', 'fc 0'], None),
          (UI + ['fset 1', 'fdrop', 'ftake 0', 'fk - -', 'fk - -', 'fo 0 1 2', 'fs 0 2 28 28 a0 be 0 1', 'fc 0', 'fc 0'],
           None)]
WAIVE = []


@test('startup_layout_faders', sources=startup_run.SOURCES + ME)
def layout_faders(c):
    startup_run.run(c, 'startup_layout_faders', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
