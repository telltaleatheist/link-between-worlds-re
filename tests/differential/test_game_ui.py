"""The singleton at 0x0070B800 (0x0012DF9C, its constructor 0x0012EEE8; src/game/common/object_0070b800.cpp,
docs/startup-world.md "Start-up F3"): its disposers, the font code's two drawers (0x00403FCC over 0x00420110), the
matrices (0x00405F20, with the identity matrices made behind their guards), the pointer arrays (0x00688BA4), the
console's stereo settings, and the capture's holder (0x0026E134 over 0x004B9A10, 0x001B6E04, 0x00232540 and
0x0012C9C4) with the screen capture (0x00231EE4), its command list and its state machine of three states, entered in
the first (0x0065EDC8). Made in the render task's heap, alone, twice, and with the heap's room cut at each block;
every byte written of every block it made and the globals it set is compared (tests/objects/startup_render.py,
'rgui'), against the original in Unicorn after main and the run.
"""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_game_ui.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
BASE = ['run', 'rtask 200000', 'rcfg 10']   # the console's stereo settings answered

FUNCTIONS = [(0x0012DF9C, 112), (0x0012EEE8, 328), (0x00403FCC, 24), (0x00420110, 124), (0x00405F20, 448),
             (0x00688BA4, 48), (0x0026E134, 124), (0x004B9A10, 136), (0x001B6E04, 80), (0x00232540, 44),
             (0x0012C9C4, 64), (0x00231EE4, 1084), (0x0065EDC8, 324)]


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Not reached, each for the reason given (docs/startup-world.md, "Start-up F3"):
TEXT = 'the states\' names after the constructor\'s code (cState_Sleep, cState_Capture, cState_Ready)'
BLOCK = ('the singleton\'s block plus 0x10 is never 0; with no block the disposer is made at 0x10 and the original '
         'faults there, so the checks after it for a null block are not reached')
GUARD44 = ('the 4x4 identity\'s guard is set only here and by 0x003FA8AC (not ported), and the singleton is made once: '
           'it is always found clear')
TAKEN = ('the C library\'s guard (0x00100174) is taken right after it is read clear, on one thread: it never fails; '
         'the third copy\'s guard is the second\'s, just set')
THREE = 'the capture has three states, a number in the code: the tables\' loops always run as for three'
NAMES = ('the names are 12 to 14 characters: never 0x40000 long nor cut to the 24-byte buffer; with no names the '
         'first is read through null before the second\'s index is checked')
CHANGE = ('0x0065EDC8, the state machine\'s change (state_mgr.h, the same code as 0x00660BA4), runs once, from the '
          'constructor: with no state before (no exit handler), no logger, and state 0\'s enter handler a virtual one')
WAIVE = ([(a, 'run') for a in range(0x002322EC, 0x00232320, 4)] +                                   # TEXT
         [(0x0012DFCC, 'held'), (0x0012DFEC, 'failed'), (0x0012DFF0, 'held'), (0x0012DFF4, 'failed')] +   # BLOCK
         [(0x00405F78, 'held')] +                                                                   # GUARD44
         [(0x00405F88, 'held'), (0x00406004, 'held'), (0x00406058, 'failed')] + _runs(0x0040605C, 0x004060A8) +  # TAKEN
         [(0x00231FD0, 'held'), (0x00231FDC, 'held'), (0x00231FF4, 'held'), (0x0023201C, 'held'),
          (0x0023202C, 'held')] +                                                                   # THREE
         [(0x002320C0, 'failed'), (0x002320C4, 'run'), (0x002320CC, 'failed'), (0x002320D0, 'run'),
          (0x002320E4, 'held'), (0x00232144, 'failed'), (0x00232148, 'held'), (0x0023214C, 'failed'),
          (0x00232178, 'failed'), (0x0023217C, 'run'), (0x00232184, 'failed'), (0x00232188, 'run'),
          (0x0023219C, 'held'), (0x00232214, 'failed'), (0x00232218, 'held'), (0x0023221C, 'failed'),
          (0x00232248, 'failed'), (0x0023224C, 'run'), (0x00232254, 'failed'), (0x00232258, 'run'),
          (0x0023226C, 'held')] +                                                                   # NAMES
         [(0x0065EDE4, 'failed')] + _runs(0x0065EDE8, 0x0065EE34) + [(0x0065EE54, 'failed')] +
         _runs(0x0065EE58, 0x0065EEA4) + [(0x0065EEB8, 'failed')] + _runs(0x0065EEBC, 0x0065EED0) +
         [(0x0065EEE8, 'held')] + _runs(0x0065EF00, 0x0065EF04))                                    # CHANGE

CASES = [
    # made, then asked for again; made with the 3x4 identity already made
    (BASE + ['rgui'], None),
    (BASE + ['rgui', 'rgui'], None),
    (BASE + ['rgui 1'], None),
    # no room for the singleton: its disposer is made at 0x10, through null (FIX (A))
    (BASE + ['rfill 1850', 'rgui'], 'fault@10da88'),
    # no room for the capture's holder, then for the capture
    (BASE + ['rfill 1870', 'rgui'], None),
    (BASE + ['rfill 1900', 'rgui'], None),
    # no room for the command list's records, the state tables, the exit table, the names: each written or read
    # through null (FIX (A))
    (BASE + ['rfill 19c0', 'rgui'], 'fault@1104a8'),
    (BASE + ['rfill 1a20', 'rgui'], 'fault@231fac'),
    (BASE + ['rfill 1b00', 'rgui'], 'fault@231fe8'),
    (BASE + ['rfill 1b20', 'rgui'], 'fault@232098'),
]


@test('startup_game_ui', sources=startup_run.SOURCES + ME)
def game_ui(c):
    startup_run.run(c, 'startup_game_ui', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
