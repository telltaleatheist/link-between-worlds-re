""".bch files from the player's dump let go of as a .bch resource's delete does when its +0x11D is set (0x003FD0C8,
src/game/graphics/bch_file.cpp, docs/bch.md "Letting a file go"): each file loaded and created to the end
(0x00233F4C, with the render manager's default shader and LUT file to bind its materials from), then the release
called on its prepared file ('brel'), every word it wrote, the header's flags and the prepared file's +0x2C compared
byte for byte (tests/objects/bch_image.h's file as the original leaves it), against the original in Unicorn after
main and the run."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOOMERANG, BOSS, FAIRY, FOG, ITEM, MGR, full, prep  # noqa: E402

ME = ['tests/differential/test_bch_release.py', 'tests/differential/test_bch_file.py',
      'tests/differential/test_resource_load.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x003FD0C8, 292), (0x003FC784, 344)]

MINI = 'World/Course/dgn_MiniCommon.bch'                 # type 6; one model of 12 materials
HOOK = 'World/PlayerItem/HookshotA.bch'                  # three models
CLOUD = 'World/Environment/LightSet/bg_Cloud.bch'        # a light (the contents' +0x3C list) with bit 3
DARK = 'World/Environment/LightSet/bg_dgn_Dark.bch'      # two lights, the only one in the dump without bit 3
DEMO1 = 'World/Demo/Demo1.bch'                           # no models; 8 animations

CASES = [
    # the dump's files, every relocation type they use: types 0 to 3, 5, 8, 11 and 14 (the boomerang), 7, 10, 6
    (MGR + full(BOOMERANG) + ['brel'] + full(FAIRY) + ['brel'], None),
    (MGR + full(BOSS) + ['brel'] + full(MINI) + ['brel'] + full(HOOK) + ['brel'], None),
    # the commands, data and its extension moved to VRAM: words of the commands where they were read, type 3's
    # number moved back from them
    (MGR + full(BOOMERANG, flag='1 0') + ['brel'], None),
    # lights with bit 3 and without; a file with no models; one with no relocation table
    (MGR + full(CLOUD) + ['brel'] + full(DARK) + ['brel'] + full(DEMO1) + ['brel'] + full(FOG, (0x34, 0)) + ['brel'],
     None),
    # a model with no materials (the boomerang's count at +0x214 made 0)
    (MGR + full(BOOMERANG, (0x214, 0)) + ['brel'], None),
    # the header's bit 1 cleared after the set-up (not prepared: nothing done), bits 1 and 2 set (no list: 0x80000010)
    (MGR + full(ITEM) + ['bpoke 40 0', 'brel'] + full(ITEM) + ['bpoke 40 7', 'brel'], None),
    # let go of twice: the second reads the flags of a prepared file with no file
    (MGR + full(BOOMERANG) + ['brel', 'brel'], 'fault@3fd0e0'),
    # placed, not prepared: its file not set
    (['run'] + prep(ITEM)[:-1] + ['brel'], 'fault@3fd0e0'),
    # no room for the prepared file: none to read
    (['run'] + prep(ITEM, extra=['lfill 10'])[:-1] + ['brel'], 'fault@3fd0d4'),
]

# Not reached, each for the reason given (docs/bch.md, "Letting a file go"):
WAIVE = (
    # a material with no parameters: every material of the dump's loose World model files has them
    [(0x003FD138, 'held')] +
    # a word of type 15: a table with one fails the relocation (0x003FCE5C), so its file is never prepared
    [(0x003FC7E4, 'run'), (0x003FC84C, 'run'), (0x003FC850, 'run'), (0x003FC7E0, 'failed')] +
    # the two jump tables' entries (0x003FC7E8, 0x003FC860), which the coverage reads as instructions
    [(a, 'run') for a in range(0x003FC7E8, 0x003FC824, 4)] + [(a, 'run') for a in range(0x003FC860, 0x003FC898, 4)])


@test('startup_bch_release', sources=startup_run.SOURCES + ME)
def bch_release(c):
    startup_run.run(c, 'startup_bch_release', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
