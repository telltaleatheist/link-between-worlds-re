"""A layout's text boxes gone through once it is loaded (the end of 0x001673D0, 0x0012F1DC;
src/game/common/layout_holder.cpp, src/game/layout/text_box.cpp): each game text box's user data looked through for
"RubyMode", "RubyColor" and "AutoScale", and whether its message is then looked up (0x001675BC;
test_layout_auto_scale.py goes on from there; here there is no message manager). A holder is loaded
with a layout of the player's own copy, or one changed at run time ('rpat': made-up inputs), and every byte written of
every block made compared (tests/objects/startup_render.py, 'rlhold ... - s': a text searcher that gives no text, so the
boxes keep their own), against the original in Unicorn after main and the run.
"""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_layout_build import BASE, COMMON, GAME, MENU, NORMAL, blocks, layout_file, pat, u32  # noqa: E402
from test_text_box import GAME_BASE, MENU_BASE, UI  # noqa: E402

ME = ['tests/differential/test_layout_user_data.py', 'tests/differential/test_text_box.py',
      'tests/differential/test_layout_build.py', 'tests/differential/test_layout_setup.py']
# 0x0012F1DC and what it calls, and 0x001673D0's own lines from its call to 0x001675BC
FUNCTIONS = [(0x0012F1DC, 0x170), (0x00568B3C, 12), (0x00568B58, 16), (0x00167588, 0x34)]
# What no input can make the original do, read from its code:
DEAD = [(0x0012F208, 'held'),     # the names' guard, found clear, is taken: one thread at a time loads layouts
        (0x0012F2D8, 'failed'),   # a name in a layout file is never one of the code's own three strings, by address
        (0x0012F2DC, 'failed'), (0x0012F2E0, 'held'),
        (0x0012F304, 'failed'),   # the code's names are nine characters at most: the compare has ended by then
        (0x001675AC, 'held'),     # a box is at no address of -0x99
        (0x0012F338, 'held')]     # the name found is the first, second or third, and the first two have just left
BTN = 'Mn_FileMenuBtn'   # one text box, its user data "AutoScale" alone, no user name


def hold(name):
    return 'rlhold %s - s' % name.encode().hex()


def data_at(slot, name):
    """The first text box's block in the file, and its user data's (the usd1 block right after it)."""
    b = blocks(layout_file(slot, name))
    i = [k for k, _ in b].index('txt1')
    assert b[i + 1][0] == 'usd1'
    return b[i][1], b[i + 1][1]


def btn(off, data, usd=True):
    """A change to that text box's user data block, or to the box's own block."""
    box, at = data_at(MENU, BTN)
    return pat(MENU, BTN, (at if usd else box) + off, data)


def named(text):
    """That box's one user data named `text` instead (ten bytes at most)."""
    _, at = data_at(MENU, BTN)
    assert len(text) < 10
    return btn(0xC + u32(layout_file(MENU, BTN), at + 0xC), text + b'\0')


def cases():
    common = BASE + UI
    made = lambda *ops: MENU_BASE + list(ops) + [hold(BTN)]
    named_at = btn(0x24, b'@', usd=False)   # its user name, which keeps its text from the message files
    return [
        # the player's own: "RubyMode" and "RubyColor"; "AutoScale" alone and after those, the user name "@" and none
        (common + [hold('Cm_MessageWindowSystemT'), hold('Cm_MessageWindowNomalT')], None),
        (GAME_BASE + [hold('Gm_DoButton'), hold('Gm_GetWindowBronzeT'), hold('Gm_MainSystemItemTutorialT')], None),
        (made(), None),
        # one name, each of the three; none of them: cut short, longer, its last letter other, none at all
        (made(named(b'RubyMode')), None),
        (made(named(b'RubyColor')), None),
        (made(named_at), None),
        (made(btn(0x80, b'\0\0\0\0', usd=False)), None),             # "AutoScale" and no text ID
        (made(named(b'AutoScal')), None),
        (made(named(b'AutoScalf')), None),
        (made(named(b'')), None),
        (made(btn(8, b'\0\0')), None),                                  # a count of 0
        (made(btn(0, b'usdx')), None),                                  # no user data: a block of no kind read
        (made(btn(0xC, struct.pack('<I', 0))), 'fault@12f2e4'),         # no name: read through null (FIX (A))
    ]


@test('startup_layout_user_data', sources=startup_run.SOURCES + ME)
def layout_user_data(c):
    startup_run.run(c, 'startup_layout_user_data', [(NORMAL, o, s) for o, s in cases()], functions=FUNCTIONS,
                    dead=DEAD)
