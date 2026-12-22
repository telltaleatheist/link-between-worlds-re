"""A text box's words narrowed to fit it as its layout is loaded (the end of 0x001673D0 from 0x001675BC, 0x0012F0E0 and
0x00583678; src/game/common/layout_holder.cpp, src/game/layout/text_box.cpp; docs/text.md): a box whose user data has
"AutoScale" has its message measured by its font, and its font made narrower when the message is wider. A holder is
loaded with each layout of the player's own copy that has such a box, with the player's message files, then with one of
them changed and made-up messages, and every byte written of every block made compared (tests/objects/startup_render.py,
'rlhold'), against the original in Unicorn after main and the run.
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
from test_layout_build import MENU, NORMAL, blocks, lay, layout_file, pat, u32  # noqa: E402
from test_layout_user_data import BTN, btn, hold, named  # noqa: E402
from test_text_box import UI  # noqa: E402
from test_text_search import BIG, MESSAGES, REGION, labelled, made_up, u16s  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_auto_scale.py', 'test_layout_user_data.py', 'test_text_search.py',
                                          'test_text_box.py', 'test_layout_build.py', 'test_layout_setup.py',
                                          'test_course.py')]
FUNCTIONS = [(0x001675BC, 0x74), (0x00167688, 0x74), (0x0012F08C, 20), (0x0012F0E0, 0xE4), (0x00583678, 0x110)]
# A text ID of more than 0x40000 characters goes to 0x0016769C, where a shorter one goes too, and its length is used for
# nothing else: both read the ID's first character.
SAME_WAY = [(0x00167628, 'failed'), (0x0016762C, 'run')]
# What no input can make the original do, read from its code:
DEAD = (
    # the ID's length, counted up from 0 to at most 0x40000, over that or below 0
    [(0x0016768C, 'failed'), (0x00167690, 'failed'), (0x00167694, 'held'), (0x00167698, 'held')] +
    # a tag at address 0
    [(0x00583730, 'failed')])
AUTO = [BTN, 'Mn_FileSelectT', 'Mn_KeyBoardGuideT']   # the layouts of the player's copy with a box to narrow
A, LF = 0x41, 0xA


def box(off, data):
    return btn(off, data, usd=False)


def f32(*v):
    return struct.pack('<%df' % len(v), *v)


def text_id():
    """The box's text ID in the file, as its bytes, and its place in the block."""
    b = layout_file(MENU, BTN)
    at = [a for k, a in blocks(b) if k == 'txt1'][0]
    off = u32(b, at + 0x80)
    return b[at + off:b.index(b'\0', at + off)], off


def cases():
    menu = ['rarc %x 1' % MENU] + UI
    out = [(BIG + MESSAGES + menu + [hold(n) for n in AUTO], None),
           (BIG + MESSAGES + menu + ['rlhold %s -' % BTN.encode().hex()], None),   # with the game's own searcher
           (BIG + menu + [hold(BTN)], None)]                                       # no message manager
    label, off = text_id()
    # made up: the box's message on both sides of its width, and past where the font stops narrowing; over several
    # lines, the widest first, last and between; with tags; none; one whose length stops before its text's end (a file
    # that says its texts are UTF-8); no such label
    tag = [0xE, 1, 8, 4, A, A]
    # five letters fit the box, six and seven are narrowed to fit, and from eight on the font is at its narrowest
    texts = [[A] * n for n in (0, 1, 6, 5, 7, 8, 9, 40)] + \
        [[A] * 6 + [LF] + [A] * 3 + [LF, A], [A] * 3 + [LF] + [A] * 6, [A, LF] + [A] * 6 + [LF, A], tag + [A] * 5 + [0xF, 1, 8] + [A]]
    label_of = lambda i: label[:-1] + bytes([0x61 + i])
    entries = [(label_of(i), i) for i in range(len(texts))] + [(label_of(len(texts)), 99), (b'@' + label_of(2)[1:], 2)]
    file = labelled(entries, [u16s(*t, 0) for t in texts])
    layouts = BIG[REGION:] + menu
    pick = lambda i: box(off + len(label) - 1, bytes([0x61 + i]))
    loads = [w for i in range(len(texts) + 2) for w in (pick(i), hold(BTN))]
    out.append((made_up({BTN: file}) + layouts + loads, None))
    out.append((made_up({BTN: labelled(entries, [u16s(*t, 0) for t in texts], encoding=0)}) + layouts +
                [w for i in (2, 7) for w in (pick(i), hold(BTN))], None))
    # an empty text ID and one starting with '@' (which the file has); the pane's scale: 0, below 0, below 1, over it, no
    # number; the font's size: below 0, 0, no whole number
    wide = made_up({BTN: file}) + layouts + [pick(2)]
    nan = struct.pack('<I', 0x7FC00000)
    out.append((wide + [box(off, b'\0'), hold(BTN), box(off, b'@'), hold(BTN)], None))
    out.append((wide + [w for d in (f32(0.0), f32(-1.0), f32(0.5), f32(2.0), nan) for w in (box(0x44, d), hold(BTN))], None))
    out.append((wide + [w for d in (f32(-20.0), f32(0.0), f32(17.3)) for w in (box(0x70, d), hold(BTN))], None))
    # a font not in the archives, in a box not laid out as it is built: the game's first font measures
    font = [a for k, a in blocks(layout_file(MENU, BTN)) if k == 'fnl1'][0]
    out.append((wide + [pat(MENU, BTN, font + 0xC + 4, b'Q'), box(0x24, b'!'), hold(BTN), lay(MENU, BTN)] +
                ['rfit 1 ' + u16s(*[ord(c)] * n, 0).hex() for c in 'AWi.0m' for n in range(3, 15)], None))
    # the narrowing asked for by itself, with and without "AutoScale"
    line = u16s(*[A] * 6, 0).hex()
    out.append((BIG + menu + [lay(MENU, BTN), 'rfit 0 ' + line, 'rfit 1 ' + line, 'rfit 1 ' + u16s(A, 0).hex(), 'rfit 0 ' + line], None))
    return out


@test('startup_layout_auto_scale', sources=startup_run.SOURCES + ME)
def layout_auto_scale(c):
    startup_run.run(c, 'startup_layout_auto_scale', [(NORMAL, o, s) for o, s in cases()], functions=FUNCTIONS,
                    waive=SAME_WAY, dead=DEAD, start=BIG)
