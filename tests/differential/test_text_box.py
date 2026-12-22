"""The layouts' text boxes (0x0012F4D4 over 0x00405AE0; src/game/layout/text_box.cpp, src/game/graphics/text_writer.cpp,
font_drawer.cpp; docs/text.md): game layouts of the player's own copy with text boxes, built as the game builds them
(tests/objects/startup_render.py, 'rlay'), every byte written of every block the build made compared, and what the game
boxes' text layout writes into the UI singleton's second drawer, against the original in Unicorn after main and the
run.

A text box's text is its block's own unless the build's text searcher gives one. The game always passes a searcher
(0x0016753C), whose lookup in the message files (0x00167E48) is test_text_search.py's; here the searcher is the test's
('rlay ... s'), giving every box one text: real strings from the dump's message files, read at run time.

The cases after the dump's own (those with 'rpat') are made-up inputs, not the game's data.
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
from test_layout_setup import LAYOUT, flim, sarc  # noqa: E402
from test_layout_build import (_runs, by_start, BASE, COMMON, GAME, MENU, NORMAL, block, blocks, lay, layout_file,  # noqa: E402,F401
                               pat, pane_block)

ME = ['tests/differential/test_text_box.py', 'tests/differential/test_layout_build.py',
      'tests/differential/test_layout_setup.py']
LIGHT = 9
# the console's stereo settings answered and the UI singleton made (its second drawer is where the game's boxes lay
# their text out)
UI = ['rcfg 10', 'rgui']
GAME_BASE = BASE + ['rarc %x 1' % GAME] + UI
MENU_BASE = BASE + ['rarc %x 1' % MENU] + UI
LIGHT_BASE = BASE + ['rarc %x 1' % LIGHT] + UI
# the message manager made first, from the game's own files (test_startup.py's startup_messages)
MESSAGES = BASE + ['brec 1 LanguageBoot.szs', 'rmsg']

FUNCTIONS = [(0x0012F0A0, 64), (0x0012F4D4, 312), (0x00178D58, 88), (0x0017A4F8, 40),
             (0x002CB1A4, 524), (0x002CB3B0, 296), (0x002CB4D8, 512), (0x002CB6D8, 116), (0x003593D4, 128), (0x003FDE18, 144),
             (0x003FDEA8, 100), (0x003FE108, 140), (0x003FF20C, 84), (0x00403FE4, 312), (0x00405684, 268),
             (0x00405790, 76), (0x00405810, 256), (0x00405910, 136), (0x00405A44, 156), (0x00405AE0, 1036),
             (0x0041E2D8, 144), (0x0041E368, 692), (0x0041E61C, 120), (0x0041E694, 92), (0x0041E6F0, 32),
             (0x0041E710, 24), (0x0041E750, 108), (0x0041E840, 216), (0x0041E948, 2344), (0x0041F270, 204),
             (0x0041F3C0, 124), (0x0041F43C, 272), (0x004203E0, 84), (0x004202DC, 44), (0x004204D8, 20), (0x00420500, 116),
             (0x0042125C, 48), (0x00503BDC, 8), (0x00545248, 16), (0x0056F3E4, 44), (0x0056F410, 44),
             (0x0056F43C, 44), (0x0056F490, 208), (0x0056F560, 12), (0x0056F56C, 28), (0x0056F588, 120),
             (0x0056F600, 240), (0x0056F6F8, 12), (0x0056F70C, 56), (0x0056F744, 272), (0x0056F860, 24),
             (0x0056F878, 12), (0x0056F884, 12), (0x0056F890, 12), (0x0056F89C, 64), (0x00582388, 88),
             (0x0067F944, 464), (0x0067FB14, 124), (0x0067FB90, 1080), (0x0067FFC8, 232), (0x006800B0, 92),
             (0x0068010C, 1440), (0x006806AC, 68), (0x00680708, 168), (0x006807B0, 428), (0x00680960, 16),
             (0x0069141C, 56)]

def _held(*at):
    return [(a, 'held') for a in at]


def _failed(*at):
    return [(a, 'failed') for a in at]


# What no input can make the original do, read from its code:
DEAD = (
    # the ring's index, tested against its count just before with nothing written between
    _held(0x003593FC, 0x00359400) +
    # the project's color: reached only with its count above an index that is not negative
    _failed(0x005823B0) +
    # the box's tag processor (+0xC8), just cleared, is never the box's own at +0x114
    _failed(0x0012F540, 0x0012F554) + _held(0x0012F544) +
    # a tag's address is not 0: its first halfword has been read
    _held(0x002CB4AC) + _failed(0x002CB6BC) +
    # a font's constructor returns the block it was given, just checked
    _held(0x003FE158) +
    # the room is the length plus 1, a length of 0xFFFFFFFF returning at 0x00404004; an address in a block just checked is
    # not 0
    _held(0x00404060) + _failed(0x0040406C) +
    # the text, checked at the function's start, which nothing after writes
    _failed(0x004057C0) +
    # no characters returns before; an unplaced character is before the end
    _held(0x0041EA00, 0x0041EA94, 0x0041ED7C) +
    # the vertex's deltas (+0x5F8 to +0x5FB), cleared at the start and set by nothing; its fourth component is 5.0 or a
    # color's row, from 7
    _failed(0x0041F090, 0x0041F0B4, 0x0041F0D4, 0x0041F104) + _runs(0x0041F094, 0x0041F0A8) +
    _runs(0x0041F0B8, 0x0041F0C8) + _runs(0x0041F0D8, 0x0041F0EC) + _held(0x0041F0F8) + _runs(0x0041F108, 0x0041F114) +
    # the padding is 1 to 3 words (4 less the two bits just found not both 0), so never none, and its loop of two words
    # runs at most once
    _held(0x0041F204, 0x0041F228) +
    # the font, whose vtable was read just before; the character reader, a pointer to a member function, is the constant
    # at 0x006BB328 (0x004204D8, then 0: bit 0 clear, not virtual) for a font of encoding 1 and null (0, 0) for any other,
    # which is called at address 0
    _held(0x0067FC18) + _failed(0x0067FC80, 0x0067FC88, 0x0067FF8C, 0x0067FF90) + _runs(0x0067FC8C, 0x0067FC94) +
    _runs(0x0067FF94, 0x0067FF9C) + _failed(0x006801F4, 0x006801F8, 0x0068061C, 0x00680620) +
    _runs(0x006801FC, 0x00680204) + _runs(0x00680624, 0x0068062C))

_messages = None


def _tags(u):
    """A message's tags (0x0E group, type, parameter bytes, parameters) and its characters outside them."""
    i, tags, chars = 0, [], []
    while i < len(u):
        if u[i] == 0xE:
            n = u[i + 3] // 2
            tags.append((u[i + 1], u[i + 2], u[i + 4:i + 4 + n]))
            i += 4 + n
        elif u[i] == 0xF:
            i += 3
        else:
            chars.append(u[i])
            i += 1
    return tags, chars


def messages():
    """Every text of the dump's US English message files (.msbt in US_English/*.szs, in path order, then file and text
    order), as UTF-16 bytes with their 0."""
    global _messages
    if _messages is None:
        import szs_reader
        rom = szs_reader.open_dump(os.environ['ALBW_DUMP'])
        _messages = []
        for path in sorted(p for p in rom.files if p.startswith('US_English/') and p.endswith('.szs')):
            sarc = szs_reader.Sarc(szs_reader.yaz0_decompress(rom.read(path)))
            for e in sarc.entries:
                b = sarc.read(e)
                if b[:8] != b'MsgStdBn':
                    continue
                at = 0x20
                for _ in range(struct.unpack_from('<H', b, 0xE)[0]):
                    size = struct.unpack_from('<I', b, at + 4)[0]
                    if b[at:at + 4] == b'TXT2':
                        d = b[at + 0x10:at + 0x10 + size]
                        n = struct.unpack_from('<I', d, 0)[0]
                        offs = [struct.unpack_from('<I', d, 4 + 4 * i)[0] for i in range(n)] + [size]
                        _messages += [d[offs[i]:offs[i + 1]] for i in range(n)]
                    at += 0x10 + ((size + 15) & ~15)
    return _messages


def message(want):
    """The first message `want(tags, characters)` takes."""
    for m in messages():
        u = struct.unpack('<%dH' % (len(m) // 2), m)
        if want(*_tags(u)):
            return m
    raise AssertionError('no message in the dump has that shape')


def colorless(tags):
    return not any(g == 0 and t == 3 for g, t, _ in tags)


def scale(tags, below):
    return any(g == 0 and t == 2 and (p[0] < 100 if below else p[0] > 100) for g, t, p in tags)


def find(length, room, text):
    """The test's searcher giving `text` (bytes with its 0) with that length and buffer length."""
    return 's%x.%x.%s' % (length, room, text.hex() if text else '-')


# Real messages from the dump, read at run time: with a newline and a ×0.9 size; with a ×1.3 size; with group 1's
# tags 8 and 0x11 (no owner here, so they do nothing); the longest plain one with no newline (to wrap); one with a
# color (index 9) and the end of it (0xFFFF), which reads the message manager.
NL_SMALL = lambda: message(lambda t, c: colorless(t) and scale(t, True) and 10 in c)
LARGE = lambda: message(lambda t, c: colorless(t) and scale(t, False))
GROUP1 = lambda: message(lambda t, c: colorless(t) and {(1, 8), (1, 0x11)} <= {(g, k) for g, k, _ in t})
LONG = lambda: max((m for m in messages() if not _tags(struct.unpack('<%dH' % (len(m) // 2), m))[0]
                    and 10 not in struct.unpack('<%dH' % (len(m) // 2), m)), key=len)
GROUP2 = lambda: message(lambda t, c: colorless(t) and any(g == 2 for g, _, _ in t))
COLOR = lambda: message(lambda t, c: any(g == 0 and k == 3 and p[0] < 12 for g, k, p in t))

def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    TXT = lambda: block(GAME, 'Gm_DoButton', 'txt1')
    FONTS = lambda: block(GAME, 'Gm_DoButton', 'fnl1')
    made = [
        (GAME_BASE + [lay(GAME, 'Gm_DoButton')], None),
        (MENU_BASE + [lay(MENU, 'Mn_TitleT')], None),
        (MENU_BASE + [lay(MENU, 'Mn_FileSelectT')], None),
        (LIGHT_BASE + [lay(LIGHT, 'Gm_KMapLight')], None),
        # as the game builds them, through the ring of loaded archives (0x001673D0)
        (GAME_BASE + [lay(GAME, 'Gm_DoButton', 'g')], None),
        (MENU_BASE + [lay(MENU, 'Mn_TitleT', 'g')], None),
        # made up: a ring with no archive; and a font name no archive has, asked of two archives with the ring's head at
        # its last place, so that the second is in its first (every archive has the game's two fonts, so for them the
        # first asked always answers)
        (GAME_BASE + ['rring 0', lay(GAME, 'Gm_DoButton', 'g')], 'fault@41e650'),
        (GAME_BASE + [pat(GAME, 'Gm_DoButton', FONTS() + 0xC + 4, b'Q'), 'rring 10 %x %x' % (COMMON, GAME),
                      lay(GAME, 'Gm_DoButton', 'g')], 'fault@41e650'),
        # made up: the project's colors asked for by index: below 0, its first, past its last, and with no project
        (MESSAGES + ['rcolor ffffffff', 'rcolor 0', 'rcolor 1000', 'rcolor 0 1'], None),
        # with no message manager: below 0 is answered before it is read
        (BASE + ['rcolor ffffffff', 'rcolor 0'], 'fault@582390'),
        # made up, for the watch: memory the game wrote, given back and made a block again, where the heap's header for
        # what was left lies inside the new block (block_compare.BlockWatch)
        (BASE + ['rreuse'], None),
    ]
    # the searcher's text for every box of Gm_DoButton: its length given, or 0 (to its 0); its buffer length given, or 0
    # (the length); none found (the block's own text)
    TOLD = lambda *w: MESSAGES + GAME_BASE[len(BASE):] + [lay(GAME, 'Gm_DoButton', *w)]
    DO = lambda *w: GAME_BASE + [lay(GAME, 'Gm_DoButton', *w)]
    n = lambda m: len(m) // 2 - 1   # its characters, without its 0
    made += [
        (DO(find(0, 0, None)), None),
        (DO(find(n(NL_SMALL()), 0, NL_SMALL())), None),
        (DO(find(n(LARGE()), 0, LARGE())), None),
        (DO(find(4, 0x100, GROUP1())), None),
        (DO(find(0, 0, LONG())), None),
        (DO(find(n(COLOR()), 0, COLOR())), 'fault@582390'),   # no message manager
        (TOLD(find(n(COLOR()), 0, COLOR())), None),   # the game's, its project's colors
        # length 0 is the length up to the first 0, which in a tagged text is its first tag's group: the text is cut
        # after that 0x0E, and laying it out reads the tag's rest past the buffer; ours stops there (FIX (A))
        (DO(find(0, 0, NL_SMALL())), 'ours@2cb6a8'),
    ]
    made += [
        # not laid out as they are built: the byte at 0x0070B878, a '!' starting the pane's user data, the block's +0x5E
        # bit 1 (which also caps the searcher's text at the block's buffer length)
        (GAME_BASE + ['rdefer 1', lay(GAME, 'Gm_DoButton')], None),
        (GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + 0x24, b'!'), lay(GAME, 'Gm_DoButton')], None),
        (GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + 0x5E, b'\x03'), lay(GAME, 'Gm_DoButton', find(0, 0, LONG()))],
         None),
        # made up: a font name no file has ("QessageFont.bffnt"): no font, and laying the text out faults
        (GAME_BASE + [pat(GAME, 'Gm_DoButton', FONTS() + 0xC + 4, b'Q'), lay(GAME, 'Gm_DoButton')], 'fault@41e650'),
        # made up: a tab in the block's own text ("Pick\tup")
        (GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + 0xA0 + 8, b'\x09\x00'), lay(GAME, 'Gm_DoButton')], None),
    ]
    OWN = lambda i, data: pat(GAME, 'Gm_DoButton', TXT() + 0xA0 + 2 * i, data)   # the block's own text from character i
    made += [
        # a real message with group 2's tags (taken by no one in a layout's box)
        (DO(find(n(GROUP2()), 0, GROUP2())), None),
        # made up: an end tag (0x0F, group 0, type 3), whose parameter is the second character after it ('u', 12 or
        # more: the color kept before restored); a control character not a tag (0x01); group 0's types 1 and 4 (taken by no one)
        (GAME_BASE + [OWN(1, b'\x0f\x00\x00\x00\x03\x00'), lay(GAME, 'Gm_DoButton')], None),
        (GAME_BASE + [OWN(1, b'\x01\x00'), lay(GAME, 'Gm_DoButton')], None),
        (GAME_BASE + [OWN(1, b'\x0e\x00\x00\x00\x01\x00\x00\x00'), lay(GAME, 'Gm_DoButton')], None),
        (GAME_BASE + [OWN(1, b'\x0e\x00\x00\x00\x04\x00\x00\x00'), lay(GAME, 'Gm_DoButton')], None),
        # made up: a text of one new line, which has no characters to draw, so no commands
        (DO(find(1, 0, b'\x0a\x00\x00\x00')), None),
    ]
    # made up: the boxes' commands built again after the build with an owner of their tag processor (a made-up object
    # showing a text line by line, 0x40 bytes: o<lines>.<most>.<place>.<+0x2C>.<+0x3C>[.<+0x1E>.<+0x1F>.<+0x20>],
    # render_ops.cpp's rlay), which group 1's tags and a new line reach; and a plain layout's boxes (p), which have the
    # default tag processor
    # The box (Gm_DoButton's one) is kept from laying its text out as it is built (a '!' starting its user data), so it
    # keeps its whole command list: laid out at the build its list is cut to that text's commands, and a color the owner
    # lets change takes more (the original writes past the list, over the heap; ours stops, FIX (A) at 0x0041F4F8).
    OWNED = lambda m, o: GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + 0x24, b'!'),
                                      lay(GAME, 'Gm_DoButton', find(n(m), 0, m), o)]
    TAB = b'a\x00\x09\x00b\x00\x0a\x00c\x00\x00\x00'   # made up: "a<tab>b<newline>c"
    GROUP1_COLOR = lambda: message(lambda t, c: colorless(t) and (1, 0xC) in {(g, k) for g, k, _ in t})
    # made up: a color of the project's, another, then group 1's (1 and 4, not white, the box's own color:
    # a wrong color kept shows)
    THREE = (b'a\x00\x0e\x00\x00\x00\x03\x00\x02\x00\x01\x00b\x00\x0e\x00\x00\x00\x03\x00\x02\x00\x04\x00'
             b'c\x00\x0e\x00\x01\x00\x0c\x00\x00\x00d\x00\x00\x00')
    # made up: "a", group 1's 0xD, "b" (every real 0xD comes after a 0xC, which reads the message manager)
    BACK = b'a\x00\x0e\x00\x01\x00\x0d\x00\x00\x00b\x00\x00\x00'
    made += [
        # a new line on an owner at its most lines: its place moved back to the new line before it; with +0x2C the pen
        # starts lower
        (OWNED(NL_SMALL(), 'o0.1.%x.1.0' % (n(NL_SMALL()) - 1)), None),
        (OWNED(NL_SMALL(), 'o0.9.0.0.0'), None),
        # group 1's tag 8 (the owner's ID once its count reaches +0x3C, and not before) and 0x11 (the pen moved)
        (OWNED(GROUP1(), 'o0.1.0.0.0'), None),
        (OWNED(GROUP1(), 'o0.1.0.0.5'), None),
        # group 1's 0xC (color 9 or 11: the message manager's) and 0xD (the color kept back, made up); with +0x1E
        # clear, neither
        (OWNED(GROUP1_COLOR(), 'o0.1.0.0.0'), 'fault@582390'),
        (OWNED(GROUP1_COLOR(), 'o0.1.0.0.0.1.1.1'), 'fault@582390'),
        (MESSAGES + OWNED(GROUP1_COLOR(), 'o0.1.0.0.0')[len(BASE):], None),
        (MESSAGES + OWNED(GROUP1_COLOR(), 'o0.1.0.0.0.1.1.1')[len(BASE):], None),
        (OWNED(GROUP1_COLOR(), 'o0.1.0.0.0.0.1.0'), None),
        # made up: a color, then group 0's and group 1's with a color already kept
        (MESSAGES + OWNED(THREE, 'o0.1.0.0.0')[len(BASE):], None),
        (OWNED(BACK, 'o0.1.0.0.0'), None),
        (OWNED(BACK, 'o0.1.0.0.0.0.1.0'), None),
        # size tags not taken (+0x1F clear)
        (OWNED(NL_SMALL(), 'o0.9.0.0.0.1.0.0'), None),
        # a plain layout: the default processor's tab and new line, measured and laid out
        (GAME_BASE + [lay(GAME, 'Gm_DoButton', 'p', find(5, 0, TAB), 'o0.0.0.0.0')], None),
    ]
    # made up: kerning. Neither of the game's fonts (RegionBoot.szs's two .bffnt files) has a KRNG block: 0 fonts. The
    # message font is given a table ('rkern', startup_render.py): A then V (-3) or X (+1), T then o (-2), W then A (+2).
    # "0AVAWToAAAZ" looks up firsts below, between and above the table's, and seconds below, between and above A's
    KERN = struct.pack('<7H', 3, 0x41, 7, 0x54, 12, 0x57, 15) + struct.pack('<HHhHh', 2, 0x56, -3, 0x58, 1) + \
        struct.pack('<HHh', 1, 0x6F, -2) + struct.pack('<HHh', 1, 0x41, 2)
    KERNED = '0AVAWToAAAZ'.encode('utf-16-le') + b'\x00\x00'
    made += [(GAME_BASE + ['rkern 0 ' + KERN.hex(), lay(GAME, 'Gm_DoButton', find(11, 0, KERNED))], None)]
    # made up: Gm_DoButton's box with one setting of its block changed (its offset, its bytes), laying out a real
    # message with new lines and size tags, or the made-up "a<tab>b<newline>c": settings no box of the game has (italic,
    # 0 of 170; the shadow's flags; spacing below 0, which turns the measured rectangles around), and alignments and
    # positions beyond the real layouts'
    F = lambda v: struct.pack('<f', v)
    SET = lambda text, *at: GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + o, b) for o, b in at] + \
        [lay(GAME, 'Gm_DoButton', find(n(text), 0, text))]
    SETTINGS = [
        [(0x60, F(0.25))],                                   # italic
        [(0x5E, b'\x01')], [(0x5E, b'\x05')], [(0x5E, b'\x09')],   # the shadow, with its flags 2 and 3
        [(0x5E, b'\x0d'), (0x9C, F(0.5)), (0x84, F(2.0)), (0x8C, F(1.5))],
        [(0x5D, b'\x01')], [(0x5D, b'\x02')], [(0x5D, b'\x03')],  # line alignment left, center, right
        [(0x5C, b'\x02')], [(0x5C, b'\x05')], [(0x5C, b'\x0a')],  # text positions
        [(0x78, F(-6.0))], [(0x7C, F(-40.0))],                 # character and line spacing below 0
        [(0x68, b'\x10\x20\x30\xff'), (0x6C, b'\xf0\xe0\xd0\x80')],   # two colors
        [(0x70, F(40.0)), (0x74, F(48.0))],                    # a larger size
    ]
    made += [(SET(t, *at), None) for at in SETTINGS for t in (NL_SMALL(), TAB)]
    # real layouts for the boxes' other settings: line alignment center (Mn_StoryDemoB), text position 6 and the shadow
    # (Gm_DigitalTimerT), character spacing (Gm_ItemSelectBaloonB), two colors (Gm_TimeUpT), text position 4
    # (Gm_DemoAButton), a part's boxes (Gm_MainSystemCollectContentsB)
    REAL = [(MENU, 'Mn_StoryDemoB'), (GAME, 'Gm_DigitalTimerT'), (GAME, 'Gm_ItemSelectBaloonB'), (GAME, 'Gm_TimeUpT'),
            (4, 'Gm_DemoAButton'), (1, 'Gm_MainSystemCollectContentsB')]
    made += [(BASE + ['rarc %x 1' % slot] + UI + [lay(slot, name)], None) for slot, name in REAL]
    # the heap filled to a room before the build: below 0x628 the box or its material has none; from there one of its
    # text, display buffer or command list has none, and laying the text out faults on the missing display buffer
    made += [(DO('f%x' % room), 'fault@41e634' if room >= 0x628 else None)
              for room in (0x5F0, 0x610, 0x628, 0x67C, 0x6A0, 0xAD4, 0x1000, 0x1BCC)]

    # made up: a text writer of the test's own ('rwrite', startup_render.py) with settings no box gives it: every
    # alignment, a fixed width, width limits, tab widths, spacing and scales below 0, each through the default tag processor
    # and the game's (G: the one of the box a layout has just built)
    U = lambda t: t.encode('utf-16-le') + b'\x00\x00'
    WRITER_BASE = GAME_BASE + [lay(GAME, 'Gm_DoButton')]
    W32 = lambda at, v: 'w%x.%x' % (at, struct.unpack('<I', F(v))[0])
    write = lambda text, *w: 'rwrite 0 %s %s' % (U(text).hex(), ' '.join(w))
    LINES = 'ab\tcd ef\nghi jkl\tm\n\nnopq'
    LIMIT = lambda v: W32(0x30, v)
    FIXED = [W32(0x1C, 20.0), 'w2d.1']
    SMALL = [W32(8, 0.5), W32(0xC, 0.75)]
    WRITES = [[write(LINES, 'M', *p, *w) for p in ([], ['G'])] for w in (
        [[], FIXED, ['w3c.0'], ['w3c.fffffffe'], [W32(8, -1.0), W32(0xC, -1.0)], [W32(0x38, -60.0)], [W32(0x34, -50.0)]] +
        [['w40.%x' % f] for f in (1, 2, 3, 0x10, 0x20, 0x30, 0x100, 0x200, 0x300, 0x301, 0x111, 0x222)] +
        [[LIMIT(v), 'w40.%x' % f, *more] for v in (1.0, 40.0, 70.0, 130.0) for f in (0, 0x111, 0x222)
         for more in ([], FIXED)] +
        [[LIMIT(-5.0)], [LIMIT(60.0), 'w3c.0'], [LIMIT(60.0), 'w3c.1', *SMALL], [LIMIT(45.0), W32(8, -1.0)],
         [LIMIT(60.0), W32(0x34, 9.0), 'w40.111']])]
    made += [(WRITER_BASE + [w for pair in WRITES[k:k + 8] for w in pair], None) for k in range(0, len(WRITES), 8)]
    # made up: the commands: more characters than the buffer has room for; batches ended by 23 vertices, by the rows
    # of colors; the draw's packet kinds (d), its shadow, its commands padded (m2), and characters of two fonts, sheets and
    # texture settings one after another
    MANY = 'The quick brown fox jumps over the lazy dog 0123456789'
    COLORS = ['h%x.%x.%x.0.0' % (i, 0x11111111 * (i % 13 + 1), 0x01020304 * (i % 13)) for i in range(30)]
    SAME = ['h%x.10203040.50607080.8000.0' % i for i in (0, 1, 2, 4, 5)]
    PLAIN = ['h%x.ffffffff.ffffffff.%x.%x' % (i, sheet, f) for i, (sheet, f) in enumerate(
        [(0, 0), (1, 0), (0, 1), (0, 0), (2, 1), (1, 1), (0, 0)])]
    made += [(WRITER_BASE + [write(MANY, *w) for w in w_], None) for w_ in (
        [['n5'], ['n0'], COLORS, SAME, ['S'], ['m2'], ['m2', 'n1'], ['m2', 'n2'], ['m3', 'n3'], ['m2', 'n4']],
        [['v%x' % v, 'F5'] for v in (0xFF0, 0xFE0, 0xF00, 0)] + [['F1', 'n3'], ['F2', 'n3'], ['F3', 'n3']],
        # a print of nothing; a batch ended just at the last character; one color word of the two changed; textures alike but
        # for their sheet, and a sheet at address 0
        [['l0'], ['n10'], ['h1.ffffffff.0.0.0', 'h2.1.2.0.0', 'h3.1.3.0.0'],
         ['t0.80.100.5.6', 't1.80.100.5.6', *PLAIN, 'd0'], ['t0.80.100.5.6', 't1.80.100.5.7', *PLAIN, 'd0', 'm2'],
         ['t0.80.100.5.6', 't1.80.80.5.6', *PLAIN, 'm2'], ['t0.80.100.5.6', 't1.80.80.a.6', *PLAIN, 'm2'],
         ['t0.80.100.5.6.0', 'm2']],
        # made up: a build that starts with vertices left in the batch (its callers flush them before): 8, ended by the 23rd,
        # and a leftover of 3; its commands from 1, 2 and 3 words into the list, padded by the other word counts
        [['V8'], ['V3', 'n3'], ['V16', 'n1'], ['m2', 'D1'], ['m2', 'D2'], ['m2', 'D3'], ['m2', 'n3', 'D1']],
        [['Xwriter'], ['Xbuffer'], ['Xcommands'], ['Xblock']])]
    # made up: characters of two kinds of texture one after another (a format of 8 or 11, or not; linear or not) in each of
    # the draw's packet tables: the tables have no packet for some, and the copy from address 0 faults (0x00110D7C)
    KINDS = [('5', 0), ('b', 0), ('5', 0x8000), ('b', 0x8000)]
    two = lambda a, b, d: write('abcdef', 't0.80.100.%s.6' % KINDS[a][0], 't1.40.200.%s.1006' % KINDS[b][0], 'd%x' % d,
                                *['h%x.ffffffff.ffffffff.%x.%x' % (i, KINDS[(a, b)[i & 1]][1] | i >> 2, i & 1)
                                  for i in range(6)])
    made += [(WRITER_BASE + [two(*w) for w in w_], stop) for w_, stop in (
        ([(0, 0, 0), (0, 2, 0), (2, 0, 0), (2, 2, 0), (1, 1, 2), (0, 1, 2), (2, 1, 2), (0, 2, 2), (3, 3, 2), (0, 1, 3),
          (1, 0, 3), (3, 3, 3), (2, 3, 3)], None),
        ([(0, 3, 2)], 'fault@110d7c'), ([(0, 2, 3)], 'fault@110d7c'), ([(0, 3, 0)], 'fault@110d7c'),
        ([(0, 1, 0)], 'fault@110d7c'))]

    # made up: fonts with other tables ('rtabl') than the two real ones: a width table that does not hold the character,
    # then one that does, and none that does; each kind of character map (direct, table, scan, and one no font has), and
    # none; no widths at all; a font not linear
    def tables():
        widths = struct.pack('<HHI', 0, 1, 0) + bytes([1, 9, 10, 0xFE, 7, 8, 0, 0])
        widths2 = struct.pack('<HHI', 5, 7, 0) + bytes([2, 11, 12, 0, 13, 14, 3, 15, 16, 0, 0, 0])
        direct = struct.pack('<HHHHIHH', 0x41, 0x44, 0, 0, 0, 4, 0)
        table = struct.pack('<HHHHI4H', 0x45, 0x48, 1, 0, 0, 1, 0xFFFF, 6, 0)
        scan = struct.pack('<HHHHIH', 0x49, 0x60, 2, 0, 0, 5) + struct.pack('<10H', 0x49, 0, 0x4B, 5, 0x4E, 7, 0x50, 1, 0x52, 9) + b'\0\0'
        none = struct.pack('<HHHHIHH', 0x61, 0x62, 3, 0, 0, 0, 0)
        empty = struct.pack('<HHHHIHH', 0x63, 0x64, 2, 0, 0, 0, 0)
        out, at = b'', {}
        for name, b in (('widths', widths), ('widths2', widths2), ('direct', direct), ('table', table), ('scan', scan),
                        ('none', none), ('empty', empty)):
            at[name] = len(out)
            out += b + bytes(-len(b) % 4)
        links = ['r%x.%x' % (at['widths'] + 4, at['widths2'])]
        chain = ['direct', 'table', 'scan', 'none', 'empty']
        links += ['r%x.%x' % (at[a] + 8, at[b]) for a, b in zip(chain, chain[1:])]
        return 'rtabl 0 %s %s w%x m%x' % (out.hex(), ' '.join(links), at['widths'], at['direct'])


    # made up: a font drawn without the half texel around each glyph (its byte +0x05), one with no width table and no
    # character map; a control character the default tag processor does not take; a tag processor giving each answer (2, the
    # character space kept, and 4, the end of the text, come from neither of the two)
    made += [
        (WRITER_BASE + [write(MANY, 'c0.5.0', *w) for w in ([], [W32(0x20, 0.5)])] + [write(MANY, 'c0.5.1', 'c0.4.0')], None),
        (WRITER_BASE + [write('a\x01b', 'M')] + [write('ab\x01cd\x01\x01e', 'M', 'Y%x' % a, W32(0x34, 5.0), *w)
                                               for a in range(5) for w in ([], *([LIMIT(30.0)] for _ in range(a > 2)))], None),   # below 3 a broken line never ends
        (WRITER_BASE + ['rtabl 0 00000000 w m', write('abc', 'M')], None),
        (WRITER_BASE + [write('abc', 'M', 'Xfont')], 'fault@56f8a8'),
    ]
    ALL = '@ABCDEFGHIJKLMNOPQRSabcdef'
    NONE = 'rtabl 0 00000000'
    made += [
        (WRITER_BASE + [tables(), write(ALL, 'M')], None),
        (WRITER_BASE + [tables() + ' i0.1', write(ALL, 'M', 'd0'), write(ALL, 'd2'), write(ALL, 'd3')], None),
        # a font whose encoding is not UTF-16 has no character reader
        (WRITER_BASE + [NONE + ' ib.0', write(ALL)], 'fault@0'),
        (WRITER_BASE + [NONE + ' ib.0', write(ALL, 'M')], 'fault@0'),
    ]
    # made up: the boxes' own calls after the build (the words of 'rlay'), on a plain layout's box: its text's room asked
    # for again (none, no more than it has, more), characters set from places in it, past its end and past its room, a
    # first character of 0; with no command list, no width limit, no font, no room
    CALLS = lambda *w: (GAME_BASE + [lay(GAME, 'Gm_DoButton', 'p', *w)], None)
    SETS = 't0.61006200', 't1.6300640065006600', 't%x.6700' % 200, 't0.0000'
    made += [
        CALLS('t0.61006200', 'a0', 'a3', 'af'), CALLS('a0', 'a64', *SETS), CALLS('b80', 'a64', *SETS), CALLS('b80', 'a64', 'b0', 'a80', *SETS),
        CALLS('a4', *SETS, 't2.68006900', 't0.' + U('123456789').hex(), 't3.' + U('123456789012345678901234567890').hex()),
        # some of the three blocks refused: the text's, the display buffer's, both
        CALLS('q1.20'), CALLS('q2.20'), CALLS('q3.20', 'a8'),
        CALLS('l0', *SETS, 'l10'), CALLS('n', *SETS), CALLS('b0', 't0.610062000a006300', 'o0.0.0.0.0'),
    ]
    # made up: Gm_DoButton's block with its lengths (of the room, +0x54, and of its own text, +0x56) 0 or the smaller
    made += [(GAME_BASE + [pat(GAME, 'Gm_DoButton', TXT() + o, b) for o, b in at] + [lay(GAME, 'Gm_DoButton', 'p')], None)
              for at in ([(0x54, b'\0\0')], [(0x56, b'\0\0')], [(0x54, b'\0\0\0\0')], [(0x54, b'\4\0')])]
    # made up: a new line with the owner's place before any new line of its text
    made += [(OWNED(TAB, 'o0.1.2.0.0'), None), (OWNED(TAB, 'o0.1.0.0.0'), None)]

    # a real layout whose part gives a text box another text (Gm_MainSystemDungeonMapB); made up: the block's other settings
    # from the part too (the usage byte of the part's property cleared)
    PART = lambda slot, name, i, off: [at for k, at in blocks(layout_file(slot, name)) if k == 'prt1'][i] + 0x58 + off
    made += [(BASE + ['rarc %x 1' % slot] + UI + more + [lay(slot, name)], None) for slot, name, more in (
        (5, 'Gm_MainSystemDungeonMapB', []), (5, 'Gm_MainSystemDungeonMapB', [
            pat(5, 'Gm_MainSystemDungeonMapB', PART(5, 'Gm_MainSystemDungeonMapB', 0, 0x20), b'\0')]))]

    # no room for a searched text
    made += [(DO(find(0, 0, LONG()), 'f628'), 'fault@41e634')]


    # made up: an archive with fonts ("font/<name>"; no layout archive of the game has one): one got, got again from the
    # list, and destroyed; files that are no font; a name of 0x80 characters, as long as the list keeps; no room for the
    # font or for its place in the list
    def ffnt(magic=b'FFNT'):
        finf = b'FINF' + struct.pack('<I4BHH4B3I', 0x20, 1, 20, 10, 15, 22, 0, 1, 9, 10, 1, 0x3C, 0, 0)
        tglp = b'TGLP' + struct.pack('<I4BIHHHHHHI', 0x20, 9, 19, 1, 10, 0x80, 15, 11, 1, 1, 0x10, 0x20, 0x54)
        body = finf + tglp + bytes(0x80)
        return magic + struct.pack('<HHIIHH', 0xFEFF, 0x14, 0x04000000, 0x14 + len(body), 2, 0) + body


    LONG_NAME = b'n' * 0x80 + b'.bffnt'
    FONT_ARC = sarc([(b'font/a.bffnt', ffnt()), (b'font/b.bffnt', ffnt(b'FFNX')), (b'font/c.bffnt', b''),
                     (b'font/' + LONG_NAME, ffnt()), (b'timg/x.bflim', flim())])
    fonts = lambda *w: (LAYOUT + ['rfarc %s %s' % (FONT_ARC.hex(), ' '.join(w))], None)
    name = lambda b: 'g' + b.hex()
    made += [
        fonts(name(b'a.bffnt'), name(b'a.bffnt'), 'x'),
        fonts(name(b'a.bffnt'), 'h', 'x'),
        # a name in the list with no 0 in its 0x80 characters
        fonts(name(LONG_NAME), 'N', name(LONG_NAME)),
        fonts('e', name(b'none.bffnt'), name(b'a.bffnt')),
        fonts(name(b'none.bffnt'), name(b'b.bffnt'), name(b'c.bffnt'), name(LONG_NAME), name(LONG_NAME), name(b'a.bffnt')),
        *[fonts('f%x' % room, name(b'a.bffnt')) for room in (0x20, 0x60, 0xA0, 0x100)],
    ]
    return made


@test('startup_text_box', sources=startup_run.SOURCES + ME)
def text_box(c):
    starts = [GAME_BASE + [lay(GAME, 'Gm_DoButton')], GAME_BASE, MESSAGES, LAYOUT, BASE]
    startup_run.run(c, 'startup_text_box', [(NORMAL, o, s) for o, s in by_start(cases(), starts)], functions=FUNCTIONS,
                    dead=DEAD, start=starts)
