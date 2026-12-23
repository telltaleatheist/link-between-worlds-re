"""Windows and parts drawn (0x00400748 and the visitor's 0x004371D8; src/game/layout/drawer_window.cpp and drawer.cpp;
docs/startup-world.md, "Windows"): layouts of the player's dump drawn as in test_layout_draw.py ('rldraw'), against the
original in Unicorn. Compared: every GPU command, each window's materials' texture rows, the drawer's rows and what it
keeps between panes.

Text boxes are made plain panes, those of the layouts' parts too. For windows the dump doesn't have, the one of four
frames in Gm_PauseT is changed in the loaded file ('rpat') and every other pane of that layout made a plain one.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_layout_build import (ARCHIVES, COMMON, DUNGEON, FIELD, GAME, MENU, blocks, lay, layout_file, pat,  # noqa: E402
                               panes_for_stops, retype, u32)
from test_layout_draw import ALPHA, BASE, FLAGS, GAME_BASE, ORIGIN  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_windows.py', 'test_layout_draw.py', 'test_layout_build.py',
                                          'test_game_ui_setup.py')]
DEMO, STADIUM = 4, 15
NAMES = {DEMO: 'Lyt_Demo', STADIUM: 'Lyt_Stadium'}


def real(slot, name, *draws):
    """`name` as the dump has it, its text boxes plain panes."""
    ARCHIVES.setdefault(slot, NAMES.get(slot))
    return (BASE + ([] if slot == COMMON else ['rarc %x 1' % slot]) + panes_for_stops(slot, name) + [lay(slot, name)] +
            list(draws or ('rldraw',)))


PAUSE = 'Gm_PauseT'
# Its materials: none has more than one texture but TWO, two have none; PROJECTED's texture is projected on its pane.
NONE, ONE, OTHER, PROJECTED, TWO = 1, 4, 5, 14, 17
INFLATE, COUNT, BITS, CONTENT, FRAMES = 0x54, 0x64, 0x65, 0x68, 0x6C   # a window block's fields
SHARED, COLORS, KIND, BARE = 1, 2, 4, 0x10   # its bits: one material for the frames, its colors on them, no content
SIDES, ALONE = 1 * KIND, 2 * KIND


def window(count, bits, frames=(), content=None, inflate=(0, 0, 0, 0), pane=None, bare=(), draws=('rldraw',)):
    """The pause screen's window with `count` frames and `bits`, `frames` (material, flip) the first ones, `content` its
    content's material; `pane`'s changes ({field: bytes}) made too, and `bare`'s materials left with no generators."""
    b = layout_file(GAME, PAUSE)
    at = [a for k, a in blocks(b) if k == 'wnd1' and b[a + COUNT] == 4][0]
    table = at + u32(b, at + FRAMES)
    ops = [pat(GAME, PAUSE, at + COUNT, bytes([count, bits])), pat(GAME, PAUSE, at + INFLATE, struct.pack('<4h', *inflate))]
    if count == 8:   # eight offsets, over the four frames after the table: each to a frame of zeros
        return ops + [pat(GAME, PAUSE, table, struct.pack('<I', INFLATE) * 8), lay(GAME, PAUSE)] + list(draws)
    frames = list(frames) + [(ONE + i, 0) for i in range(len(frames), 4)]
    for i, (material, flip) in enumerate(frames):
        ops.append(pat(GAME, PAUSE, at + u32(b, table + 4 * i), struct.pack('<HB', material, flip)))
    ops.append(pat(GAME, PAUSE, at + u32(b, at + CONTENT) + 0x10, struct.pack('<H', 3 if content is None else content)))
    materials = [a for k, a in blocks(b) if k == 'mat1'][0]
    for m in (ONE, OTHER, PROJECTED):   # as the file has them, but for the generators
        at_word = materials + u32(b, materials + 0xC + 4 * m) + 0x24
        word = u32(b, at_word)
        ops.append(pat(GAME, PAUSE, at_word, struct.pack('<I', word & ~0x30 if m in bare else word)))
    fields = {FLAGS: b[at + FLAGS:at + FLAGS + 1], ORIGIN: b[at + ORIGIN:at + ORIGIN + 1], ALPHA: b[at + ALPHA:at + ALPHA + 1]}
    fields.update(pane or {})
    return ops + [pat(GAME, PAUSE, at + f, d) for f, d in fields.items()] + [lay(GAME, PAUSE)] + list(draws)


def alone(material, bits, *calls, bare=()):
    """The window with one material for its content and its frames, so that nothing changes between them; then each of
    `calls`, 'rldframe''s words."""
    return window(4, bits, [(material, 0)] * 4, material, bare=bare,
                  draws=['rldframe ' + ' '.join('%x' % v for v in c) for c in calls])


def made(*windows):
    """The pause screen with only that window, changed as each of `windows` says and drawn; the task heap with room for
    them all."""
    b = layout_file(GAME, PAUSE)
    ops = [retype(GAME, PAUSE, a, 'pan1') for k, a in blocks(b)
           if k in ('pic1', 'txt1', 'prt1') or k == 'wnd1' and b[a + COUNT] != 4]
    return [{'rtask 200000': 'rtask 600000'}.get(op, op) for op in GAME_BASE] + ops + [op for w in windows for op in w]


def part(flags, alpha, *draws):
    """Mn_FileSelectBtn, its part's flags and alpha changed."""
    name = 'Mn_FileSelectBtn'
    at = [a for k, a in blocks(layout_file(MENU, name)) if k == 'prt1'][0]
    ops = real(MENU, name, *draws)
    where = ops.index(lay(MENU, name))
    return ops[:where] + [pat(MENU, name, at + FLAGS, flags), pat(MENU, name, at + ALPHA, alpha)] + ops[where:]


def shared(slot, name, parts, part, heap, stop=None):
    """`name`, whose part `part` is in the archive `parts`: found through the layout singleton's ring, as in the game.
    With no `part` named, nothing of that archive is changed: it may not have loaded."""
    ops = [op for op in panes_for_stops(slot, name) if not op.startswith('missing')]
    ops += panes_for_stops(parts, part) if part else []
    base = [{'rtask 200000': 'rtask ' + heap}.get(op, op) for op in BASE]
    return base + ['rarc %x 1' % s for s in (slot, parts) if s != COMMON] + ops + [lay(slot, name) + ' g', 'rldraw'], stop


def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    turned = [(ONE, 2), (OTHER, 3), (ONE + 2, 4), (ONE + 3, 5)]
    bare = [(NONE, 0), (OTHER, 1), (NONE, 0), (TWO, 0)]
    return [(real(*c), None) for c in (
        (COMMON, 'Cm_SelectFrame', 'rldraw', 'rldraw', 'rlwmat'), (GAME, PAUSE, 'rldraw', 'rlwmat'),
        (GAME, 'Gm_SRCShadowLinkInfoB'),
        (MENU, 'Mn_FileSelectBtn'), (MENU, 'Mn_KeyBoardGuideT'), (GAME, 'Gm_MainSystemItemSlideTutorialT'),
        (DEMO, 'Cm_SkipB'), (COMMON, 'Cm_MessageWindowNomalT'), (GAME, 'Gm_GameOverT'), (FIELD, 'Gm_PinMenuWindow'),
        (DUNGEON, 'Gm_DungeonNameT'), (STADIUM, 'Gm_StadiumB'))] + [(made(*w), s) for w, s in (
            # a border of one frame, of four with one material and with their own, and of a number with no drawing
            ((window(1, SHARED), window(1, COLORS), window(1, BARE)), None),
            ((window(4, SHARED), window(4, COLORS), window(4, 0, turned)), None),
            ((window(4, SHARED | COLORS, turned), window(4, SHARED, bare), window(4, 0, bare)), None),
            ((window(0, 0), window(2, 0), window(1, 0, bare)), None),
            # a frame at each side of the content
            ((window(1, SIDES), window(1, SIDES | COLORS), window(1, SIDES | BARE)), None),
            ((window(0, SIDES), window(1, SIDES, bare), window(1, SIDES, inflate=(16, -8, 24, 40))), None),
            # the frames alone, and the kind that draws nothing
            ((window(1, ALONE), window(1, ALONE | COLORS), window(0, ALONE)), None),
            ((window(4, ALONE, turned), window(2, ALONE | COLORS), window(3, ALONE)), None),
            ((window(1, ALONE, bare), window(1, 3 * KIND)), None),
            ((window(2, ALONE, bare),), 'fault@110d68'), ((window(2, ALONE, bare[1:]),), 'fault@110d68'),
            # the content larger than its place; the pane's origin and alpha
            ((window(1, 0, inflate=(16, -8, 24, 40)), window(4, COLORS, inflate=(-3, 5, 7, -9), pane={ORIGIN: b'\0'}),
              window(1, SHARED, pane={ORIGIN: b'\x0A', ALPHA: b'\x80'})), None),
            ((window(1, 0, pane={FLAGS: b'\x03', ALPHA: b'\0'}, draws=('rldraw 0 4',)),
              window(1, 0, pane={FLAGS: b'\x01', ALPHA: b'\0'})), None),
            ((window(1, 0, pane={FLAGS: b'\x03', ALPHA: b'\xFF'}), window(1, 0, pane={FLAGS: b'\x03', ALPHA: b'\0'})), None),
            # frames with no coordinates; eight frames
            ((window(1, 0, bare=(ONE,)), window(4, 0, bare=(ONE, OTHER))), None),
            ((window(8, 0),), 'notported@402b98'),
            # the frame functions alone, with a number of frames that is not theirs
            ((alone(ONE, SHARED, (0, 0, 2, 3, 4)), alone(ONE, SHARED, (1, 3, 2, 3, 4)), alone(ONE, 0, (1, 3, 2, 3, 4))), None),
            ((alone(ONE, 0, (2, 0, 2, 3, 4)), alone(ONE, 0, (3, 0, 2, 3, 4)), alone(ONE, 0, (4, 0, 2, 3, 4)),
              alone(ONE, 0, (4, 1, 2, 3, 4))), None),
            # with the drawer's rows all but in use: the rectangles', the matrices', the coordinates'
            ((alone(ONE, SHARED, (1, 4, 0x16, 3, 4)), alone(ONE, SHARED, (1, 4, 2, 0x21, 4), bare=(ONE,)),
              alone(ONE, SHARED, (1, 4, 2, 3, 0x1F))), None),
            ((alone(ONE, 0, (1, 4, 0x17, 3, 4)), alone(ONE, 0, (1, 4, 2, 0x21, 4)), alone(ONE, 0, (1, 4, 2, 3, 0x1A)),
              alone(ONE, 0, (1, 1, 0, 3, 0x1A))), None),
            # with another number of coordinate rows set, and with two
            ((alone(ONE, 0, (0, 1, 2, 3, 4, 9)), alone(PROJECTED, 0, (0, 1, 2, 3, 4))), None),
            # textures projected on the window, drawn again; two textures
            ((window(1, 0, [(PROJECTED, 0)], draws=('rldraw', 'rldraw')), window(4, 0, [(PROJECTED, 0)] * 4)), None),
            ((window(1, 0, [(TWO, 0)], TWO, draws=('rldraw', 'rldraw')), window(4, SHARED, [(TWO, 0), (ONE, 0)])), None),
            # materials there was no room for
            ((window(1, 0, draws=('rldraw 0 0 0 0 4',)), window(1, 0, draws=('rldraw 0 0 0 0 5',)),
              window(4, 0, draws=('rldraw 0 0 0 0 6',))), None),
            ((window(4, SHARED, draws=('rldraw 0 0 0 0 4',)), window(2, ALONE, draws=('rldraw 0 0 0 0 6',)),
              window(2, ALONE, draws=('rldraw 0 0 0 0 4',))), None),
            ((window(1, SIDES, draws=('rldraw 0 0 0 0 4',)), window(1, SIDES, draws=('rldraw 0 0 0 0 5',)),
              window(1, ALONE, draws=('rldraw 0 0 0 0 4',))), None),
            # two and four frames about a content, which no layout has
            ((window(2, SIDES),), 'notported@403848'))] + [
        # parts drawn with others, or that draw for them, with no list of them (what they do with one is play_screen_draw's): of alpha 0,
        # hidden, and seen
        (real(GAME, 'Gm_GameOverT', 'rldraw 0 0 0 0 9', 'rldraw 1 0 0 0 7'), None),
        (real(GAME, 'Gm_GameOverT', 'rldraw 0 0 0 0 a'), None),
        (part(b'\x02', b'\xFF', 'rldraw', 'rldraw 1 0 0 0 7'), None),
        (part(b'\x01', b'\0', 'rldraw'), None),
        (part(b'\x03', b'\xFF', 'rldraw 0 0 0 0 9'), None),
        (part(b'\x03', b'\xFF', 'rldraw 0 0 0 0 a'), 'fault@232600'),
        (part(b'\x03', b'\xFF', 'rldraw 0 0 0 0 7'), None),
        (real(GAME, 'Gm_GameOverT', 'rldraw 0 0 0 0 8'), None),
        # parts of a second archive, and with a heap that has no room for that one
        shared(FIELD, 'Gm_WarpChoices', GAME, 'Gm_CategoryBtn', '600000'),
        shared(GAME, 'Gm_MainSystemItemTutorialT', COMMON, 'Cm_ItemIcon', '600000'),
        shared(FIELD, 'Gm_WarpChoices', GAME, None, '200000', 'fault@3593a4'),
    ]


FUNCTIONS = [(0x00437244, 88), (0x0040500C, 24), (0x004371D8, 108), (0x00400634, 24), (0x00400748, 796),
             (0x00402470, 804), (0x0040279C, 1008), (0x00402F68, 376), (0x00403154, 412), (0x00403360, 224),
             (0x00403444, 240), (0x00403534, 352), (0x00403694, 428), (0x00403A38, 428), (0x00403BEC, 488),
             (0x00401434, 100), (0x005691D4, 56), (0x0056920C, 16)]
LISTED = 'past 0x005036A0, which stops with no list of parts: play_screen_draw goes past it'
WAIVE = [(0x00437218, 'run')]                                                                             # LISTED
# Ruled out by the function itself:
INDEX = 'the frame index asked for its flip: under 4 in the loop, never 8 or more'
MAPS = 'the texture count is two bits: never over 3'
ONE_WAITS = 'the first frame drawn has just put a rectangle among those waiting: never none'
DEAD = [(0x00402994, 'failed'), (0x0040299C, 'failed'), (0x004029A8, 'held'),                             # INDEX
        (0x00402AE4, 'failed'), (0x00402AE8, 'failed'), (0x00402AF0, 'held'),
        (0x00403390, 'held'),                                                                             # MAPS
        (0x0040296C, 'held')]                                                                             # ONE_WAITS


@test('startup_layout_windows', sources=startup_run.SOURCES + ME)
def layout_windows(c):
    starts = [BASE, [{'rtask 200000': 'rtask 600000'}.get(op, op) for op in BASE]]   # the two task heaps
    startup_run.run(c, 'startup_layout_windows', [(NORMAL, o, s) for o, s in cases()], waive=WAIVE, dead=DEAD,
                    functions=FUNCTIONS, start=starts)
