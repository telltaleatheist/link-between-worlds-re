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
    (UI + ['rm1c 1', 'fset 1', 'fdrop', 'rfirst', 'rfirst', 'rbefore', 'lsleep 1'], 'fault@1323a8'),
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
    startup_run.run(c, 'startup_layout_faders', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS,
                    start=UI)


STEP_FUNCTIONS = [(0x0048DBB0, 0x118), (0x0012C6C4, 0x54), (0x0034B4F0, 0x1C), (0x0034B58C, 0x7C), (0x0051E548, 0x34),
                  (0x0051E57C, 0x30), (0x0012E7BC, 0x2C), (0x0012E85C, 0x1C), (0x0012C790, 0x58), (0x0048E8D0, 8)]
STATES = [(s, n) for s in range(5) for n in range(5)]


def step_cases():
    one = UI + ['fset 1', 'fdrop', 'fk - -']
    count = lambda *w: ['fs 0 5 %x %x %x %x %x %x' % w, 'fg 0']
    c = [(one + [o for s in (0, 4, 0xFF) for o in count(3, 4, 5, 6, 1, s)], None)]
    # fading out: from the first step to past the last, below 0 and at the ends of what a step holds; lengths of 0 and below
    c.append((one + [o for step in (0, 1, 0x1D, 0x1E, 0x1F, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000)
                     for last in (0x1E, 0, 1, 0xFFFFFFFF, 0x7FFFFFFF) for o in count(step, last, 0x20, 0x3E, 0, 1)], None))
    c.append((one + [o for step in (0, 0x1F, 0x7FFFFFFF) for o in count(step, 0x1E, 0x20, 0x3E, 1, 2)], None))   # covered
    # fading in: with ends alike, the other way round, and further apart than a word holds
    c.append((one + [o for step in (0x20, 0x21, 0x3D, 0x3E, 0x3F, 0, 0x80000000) for wait, end in (
        (0x20, 0x3E), (0x20, 0x20), (0x3E, 0x20), (0x80000000, 0x7FFFFFFF), (0, 1)) for o in count(step, 0x1E, wait, end, 1, 3)], None))
    # the loading fader's icon, from every state, told each thing; and with none
    real = UI + ['fset 1']
    c.append((real + [o for v in range(4) for w in STATES for o in ('ficon l %x %x' % w, 'fsslot 0 5c %x' % v, 'ficon l')], None))
    c += [(real + ['ficon l -', 'fsslot 0 5c 1', 'fsslot 0 5c 2', 'fsslot 0 5c 3'], 'fault@12c6dc'),
          (real + ['ficon l -', 'fsslot 0 5c 0'], 'fault@12c700')]
    # the boot fader: its count in each of its states, the next task there or not, before, at and past the wait's end, with
    # the start-up's icon in every state and with none
    boot = real + ['ftake e']
    at = lambda step, there, state: 'fs 0 5 %x 1e 1f 3d %x %x' % (step, there, state)
    c.append((boot + [o for state in (0, 1, 3) for o in ('ficon u 3 3', at(0x1F, 1, state), 'fsslot e 58', 'ficon u')] +
              [o for step, there in ((0x1E, 1), (0x1F, 0), (0x1F, 1), (0x20, 1)) for w in STATES
               for o in ('ficon u %x %x' % w, at(step, there, 2), 'fsslot e 58', 'ficon u')] +
              ['ficon u -', at(0x25, 1, 2), 'fsslot e 58'], None))
    c += [(boot + ['fsslot e 5c 1', 'fsslot e 5c 2', 'fsslot e 5c 3', 'ficon u', 'fsslot e 5c 0', 'ficon u'], None),
          (boot + ['ficon u -', 'fsslot e 5c 0'], None)]
    # what those call, by itself: the icon in every state, none, and no game UI (FIX (A))
    c.append((real + [o for w in STATES for f in ('12c790', '12e85c', '51e548', '51e57c')
                      for o in ('ficon u %x %x' % w, 'fcall ' + f, 'ficon u')] +
              ['ficon u -'] + ['fcall ' + f for f in ('12e85c', '51e548', '51e57c', '12e7bc')], None))
    c += [(BASE + ['fcall ' + f], 'fault@' + a) for f, a in (('12e85c', '12e864'), ('51e548', '51e550'), ('51e57c', '51e584'),
                                                             ('12e7bc', '12e7c4'))]
    # the real faders run from the start of a fade to its end, the loading icons stepped with them; the boot fader's wait
    # goes on for the 150 frames the start-up's icon takes to go out, and then it lets go of the icon
    c.append((real + ['fdrop', 'ftake 0', 'ftake e', 'fs 0 5 0 28 a0 be 1 1', 'frun 0 c2', 'fs 1 5 0 28 a0 be 1 1', 'frun 1 130',
                      'frun 1 20', 'ficon u'], None))
    # no node of the null fader's; the other classes' own, not ported: each stops at its own address
    c.append((real + ['fnull 0', 'fnull 1', 'fnull 2'], None))
    # the capture faders: a count with nothing captured, and told of its first step before their models are made
    for i, at_ in ((4, '3aa284'), (0xB, '1689b0'), (0xD, '3bc658')):
        c += [(real + ['fsslot %x 58' % i], None), (real + ['fsslot %x 5c 0' % i], 'fault@' + at_)]
    for i, count_, told in ((7, 0x3AF0BC, 0x3AEEB4), (8, 0x3AF0BC, 0x3C4950), (9, 0x3AF0BC, 0x3C1FC4), (0xA, 0x3AF0BC, 0x429D40)):
        c += [(real + ['fsslot %x 58' % i], 'notported@%x' % count_), (real + ['fsslot %x 5c 0' % i], 'notported@%x' % told)]
    c.append((real + ['fsslot 0 18'], 'notported@48d8cc'))
    c += [(real + ['fscap 7 ' + s], 'notported@' + a) for s, a in (('0', '2fe1b4'), ('4', '2fe3d0'), ('c', '2fe2dc'), ('10', '2fe0a4'))]
    return c


@test('startup_fader_step', sources=startup_run.SOURCES + ME)
def fader_step(c):
    """A fader's step counted (0x0048DBB0) in each of its states; the loading fader's and the boot fader's own part of it, and
    the start-up's loading icon they send away; two of them run from end to end; and the other faders' own slots, which stop
    (docs/render-task.md, "A fader's calc")."""
    startup_run.run(c, 'startup_fader_step', [(NORMAL, o, s) for o, s in step_cases()], functions=STEP_FUNCTIONS, start=UI)
