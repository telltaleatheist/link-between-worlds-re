"""The .ctpk resource's create_ (0x0023480C; src/game/graphics/render_mgr.cpp, docs/texture-files.md "How the game reads
a CTPK") with 0x0011E4B4, on the player's own World/Layout/Field.ctpk (every .ctpk of the dump is that file),
loaded whole through the 'any' device, then given again to a fresh resource ('cfull') with bytes changed for what the
file does not reach: more levels, no textures, no room in the heap at each step. Every block made, each texture's
units and command words and the resource's words written are compared byte for byte (tests/objects/resload_ops.cpp,
writeCtpk), against the original in Unicorn after main and the run."""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_ctpk.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x0023480C, 568), (0x0011E4B4, 168)]
CTPK = 'World/Layout/Field.ctpk'   # 2 textures at +0x20 and +0x40, one level each; their sizes' words at 0x60, 0x64
# the file loaded (its create_ compared), its bytes taken, a fresh resource made with no bytes of its own
BASE = ['run', 'fload c %s any r r 20 0 0 0' % CTPK, 'bfile', 'lnew c r 4']


def poke(at, *values):
    return ['bpoke %x %x' % (at + i, v) for i, v in enumerate(values)]


CASES = [
    # the file again, in slot 0's heap; with no heap given and no current heap here nothing is made (the units written
    # through null)
    (BASE + ['cfull'], None),
    (BASE + ['cfull 0'], 'fault@234958'),
    # levels: two (an even count of sizes) and three (odd) from the size table, twenty (all the room 0x0023480C
    # has for them), none
    (BASE + poke(0x34, 2) + poke(0x54, 3) + ['cfull'], None),
    (BASE + poke(0x34, 20) + poke(0x54, 0) + ['cfull'], None),
    # no textures: nothing made
    (BASE + poke(6, 0, 0) + ['cfull'], None),
    # no room: for the commands' array (so none for anything: the units written through null); for the units after
    # the commands (they fit from 0x188); for the first texture's words (written through null by the command writer);
    # for the second's (each 0x100 bytes and a header: the first's fit from 0x298, the second's from 0x3A8); room for
    # all
    (BASE + ['lfill 10', 'cfull'], 'fault@234958'),
    (BASE + ['lfill 180', 'cfull'], 'fault@234958'),
    (BASE + ['lfill 188', 'cfull'], 'fault@563230'),
    (BASE + ['lfill 300', 'cfull'], 'fault@563230'),
    (BASE + ['lfill 3c0', 'cfull'], None),
    # 0x0011E4B4 alone, as 0x0023480C never asks: each texture, one past the count, negative numbers; and with no place
    # for the levels, none for the sizes, no file, none of the three
    (BASE + ['ctex %s %d' % a for a in (('0', 0), ('1', 0), ('2', 0), ('7fffffff', 0), ('ffffffff', 0), ('80000000', 0),
                                        ('0', 1), ('0', 2), ('0', 4), ('1', 7))], None),
]

# Not reached, each for the reason given (docs/texture-files.md, "How the game reads a CTPK"):
NO_COMMANDS = ('no room for the commands\' array (12 bytes a texture) leaves none for the units (0xA8 a texture) '
               'either, so the units are written through null (0x00234958) before the commands are looked at again')
ROOM = ('the command writer writes at most 52 words (gr_texture.h, kTextureCommandWords), and each list has room '
        'for 0x40')
OWN = 'the entry\'s address is 0 only by wrapping'
WAIVE = ([(0x002349BC, 'failed'), (0x002349C0, 'failed'), (0x002349D0, 'held'), (0x002349D8, 'held'),
          (0x00234A04, 'failed'), (0x00234A08, 'failed'), (0x00234A10, 'failed'),
          (0x00234A14, 'held')] +                                                                          # NO_COMMANDS
         [(0x00234A28, 'failed')] +                                                                        # ROOM
         [(0x0011E4E0, 'held')])                                                                           # OWN


@test('startup_ctpk', sources=startup_run.SOURCES + ME)
def ctpk(c):
    startup_run.run(c, 'startup_ctpk', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
