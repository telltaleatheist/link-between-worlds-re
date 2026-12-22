"""Text boxes drawn (0x00400C80 and the font code's 0x0041F970; src/game/layout/drawer_text.cpp,
src/game/graphics/font_text_draw.cpp; docs/text.md, "Drawn"): layouts of the player's dump with text boxes drawn as in
test_layout_draw.py ('rldraw'), against the original in Unicorn. Compared: every GPU command, each box's laid-out text
and its commands, the drawer's rows and settings.

What no layout asks for (a shadow with a font shadow's colors, a text's commands called where they are, a projection or
a second matrix given) is made up: a setting of Gm_DoButton's box or material changed in the loaded file ('rpat'), or its
text drawn alone with the parameters given ('rtdraw', startup_render.py).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_layout_build import BASE, F32, GAME, MENU, NORMAL, block, lay, layout_file, pat, u16, u32  # noqa: E402
from test_text_box import GAME_BASE, MENU_BASE  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_text_draw.py', 'test_text_box.py', 'test_layout_build.py',
                                          'test_layout_setup.py')]
BOX = 'Gm_DoButton'
FLAGS, ALPHA, PLACE, SHADOW = 8, 0xA, 0x5C, 0x5E   # a txt1 block's fields

FUNCTIONS = [(0x00400C80, 1096), (0x00401E14, 48), (0x00405614, 4), (0x00405618, 84), (0x0040566C, 24),
             (0x003CC1E4, 76), (0x003CC230, 88), (0x0041F7EC, 80), (0x0041F83C, 308), (0x0041F970, 1584),
             (0x004372F4, 88), (0x00569254, 16), (0x00569264, 156), (0x00569300, 16), (0x005694A0, 192)]


def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    txt = block(GAME, BOX, 'txt1')
    b = layout_file(GAME, BOX)
    mats = block(GAME, BOX, 'mat1')
    mat = mats + u32(b, mats + 0xC + 4 * u16(b, txt + 0x58))   # its material

    def box(change, *draws, at=txt):
        return GAME_BASE + [pat(GAME, BOX, at + f, d) for f, d in change.items()] + [lay(GAME, BOX)] + \
            list(draws or ('rldraw',))
    word = u32(b, mat + 0x24)
    shadow = {0x24: struct.pack('<I', word | 0x20000)}   # a font shadow, its eight bytes those after the material's parts
    return [
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rldraw', 'rldraw 1'], None),
        (MENU_BASE + [lay(MENU, 'Mn_TitleT'), 'rldraw'], None),
        (MENU_BASE + [lay(MENU, 'Mn_FileSelectT'), 'rldraw'], None),
        # a text changed since it was laid out (+0xF4 bit 2): laid out again; made up: with no buffer
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtbox c', 'rldraw'], None),
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtbox c b', 'rldraw'], 'fault@405658'),
        # made up: a changed text in a box with no characters, no font or no material left; and no buffer, unchanged
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtmat', 'rtbox c l', 'rldraw'], None),
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtbox c f', 'rldraw'], None),
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtbox c m', 'rtmat', 'rldraw'], None),
        (GAME_BASE + [lay(GAME, BOX), 'rldraw', 'rtbox b', 'rldraw'], None),
        # a new line alone: nothing to draw once laid out
        (GAME_BASE + [pat(GAME, BOX, txt + 0x24, b'!'), lay(GAME, BOX, 's1.0.0a000000'), 'rldraw'], None),
        # its alpha passed down, 0 and not
        (box({FLAGS: b'\3', ALPHA: b'\0'}, 'rldraw', 'rldraw 1 4'), None),
        (box({FLAGS: b'\3', ALPHA: b'\x80'}), None),
        # the box's alpha 0 and half
        (box({ALPHA: b'\0'}), None),
        (box({ALPHA: b'\x80'}), None),
        (GAME_BASE + [pat(GAME, BOX, txt + 0x24, b'!'), lay(GAME, BOX), 'rldraw'], None),   # laid out by the draw
    ] + [(box({PLACE: bytes([p])}), None) for p in (0, 5, 0xA)] + [
        # a shadow, with its flags; and its colors from the material
        (box({SHADOW: bytes([v])}), None) for v in (1, 5, 9, 0xD)
    ] + [(box(shadow, at=mat), None), (box({**shadow, txt + ALPHA - mat: b'\x80'}, at=mat), None)] + [
        # the text alone
        (box({SHADOW: bytes([v])}, 'rldraw', *('rtdraw ' + w for w in words)), None)
        for v in (0, 1) for words in [('M', 'P M', 'S', 'M S', '', 'i', 'M c1020304 b1', 'n M', 'x', 'X'),
                                      ('f2 M', 'f2 M t2', 'f2 M a1', 'f2 M a2 t3', 'f6 k0 M', 'f6 k4 M'),
                                      ('f2 M l0 t2', 'f2 M l1', 'f2 M l2 t2', 'f2 n M l0', 'f6 k0 M l3 t3')]
    ] + [
        # zeros after a piece of commands of each length, one no list has included
        (BASE + ['rpad %x' % n for n in (0, 1, 4, 8, 0xC, 0x10, 0x13)], None),
        (box({}, *('rplace %x %x %x %x' % (p, *struct.unpack('<2I', F32(w) + F32(h)), up)
                   for p in range(16) for w, h, up in ((100.5, 33.25, 0), (101.0, 33.0, 1), (-7.0, 0.0, 1)))), None),
    ]


# What no input can make the original do, read from its code:
DEAD = (
    # the padding is 4 words less the two bits of the length: 1 to 4
    [(0x003CC1FC, 'held')] +
    # the identity's guard, which 0x00100174 answers with 0 only when it is already set: just found clear, with one thread
    [(0x0041FC98, 'held')])


@test('startup_layout_text_draw', sources=startup_run.SOURCES + ME)
def layout_text_draw(c):
    startup_run.run(c, 'startup_layout_text_draw', [(NORMAL, o, s) for o, s in cases()], functions=FUNCTIONS, dead=DEAD)
