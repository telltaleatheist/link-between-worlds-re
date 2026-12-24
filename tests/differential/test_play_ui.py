"""The owner of the game's windows (src/game/common/play_ui.cpp; docs/game-menus.md, "The owner of the windows"), against the
original in Unicorn ('rown', tests/objects/startup_play_ui.py), on the layouts of the player's own copy."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import BASE  # noqa: E402
from test_layout_build import GAME, layout_file, pane_block, pat  # noqa: E402

ME = ['tests/differential/test_play_ui.py', 'tests/differential/test_game_ui_setup.py', 'tests/differential/test_layout_build.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}


def P(*ops):
    return ['rown ' + o for o in ops]


def localized():
    """The pictures of the mini-games' common text that would get their language's texture (0x001678B8, not ported) made
    plain ones."""
    data, at, out = layout_file(GAME, 'Gm_MGCommonText'), 0, []
    while (at := data.find(b'Localize', at)) >= 0:
        out.append(pat(GAME, 'Gm_MGCommonText', at, b'M'))
        at += 1
    assert out
    return out


def starts():
    """The game set up as far as the owner needs, then with the owner made, then with its windows (the mini-games' words
    answered among them: their pictures would get their language's texture)."""
    start = (['run', 'popen 5 1 5 0 0 0 0 0', 'pprep 100000', 'ssnd 0 0 1', 'rtask 900000', 'sm2s !'] + BASE[2:]
             + ['rarc 0 0', 'rarc 8 1', 'brec 1 LanguageBoot.szs', 'rmsg', 'rgui', 'r850', 'rm1c 1'] + P('names', 'rows 3', 'room 1', 'race 9 0 0', 'm25 0'))
    owner = start + P('make')
    return start, owner, owner + P('windows')


def odd_panes():
    """The words' layout with a pane of them not to be found, and with one hidden already."""
    data = layout_file(GAME, 'Gm_MGCommonText')
    return [[pat(GAME, 'Gm_MGCommonText', data.index(b'N_Start_00'), b'M')],
            [pat(GAME, 'Gm_MGCommonText', pane_block(GAME, 'Gm_MGCommonText', 'N_Start_00') + 8, b'\0')]]


def odd_rupee_panes():
    """The same two for a pane of the rupee count's layout."""
    data = layout_file(GAME, 'Gm_RupeeT')
    return [[pat(GAME, 'Gm_RupeeT', data.index(b'N_KimoB_00'), b'M')],
            [pat(GAME, 'Gm_RupeeT', pane_block(GAME, 'Gm_RupeeT', 'N_KimoB_00') + 8, b'\0')]]


def words():
    """The mini-games' words made for real, their pictures made plain ones first."""
    return localized() + P('text')


def run(c, name, cases, functions, **more):
    start, owner, made = starts()
    startup_run.run(c, name, [(NORMAL, ops, stop) for ops, stop in cases], start=[made, owner, start], functions=functions, **more)


OWNER_CODE = [(0x0051AA64, 108), (0x0051CC00, 384)]
MAKING = [(0x005191F4, 624), (0x0014D78C, 104), (0x0043B4F0, 220), (0x00486E28, 192), (0x0044F34C, 252), (0x001E38D4, 1460)]
STEP = [(0x0051C3C8, 356), (0x0058DDB0, 224)]
ROWS = [(0x001E3704, 460), (0x001E3294, 112), (0x001E38D0, 4)]
WINDOWS = [(0x0043B484, 52), (0x0043B4B8, 56), (0x00486DDC, 36), (0x00486E00, 40), (0x0044F2BC, 144), (0x0044F2B8, 4)]


@test('play_ui_make', sources=startup_run.SOURCES + ME)
def make(c):
    START, OWNER, MADE = starts()
    cases = [(MADE + P('again', 'see') + words() + P('see'), None), (START + P('m25 1', 'make', 'windows'), None), (START + P('c5 1', 'make', 'windows', 'again'), None),
             (START + ['rfill 100'] + P('make'), 'fault@10da88'), (MADE + P('text'), 'notported@1678b8')]
    # no room, from the first thing the windows take on: each amount left (found by trying every 0x200) stops somewhere else
    for left, stop in ((0, 0x4B9974), (0x400, 0x404B5C), (0x600, 0x1677BC), (0xC00, 0x60B5C4), (0x1600, 0x41E634), (0x4600, 0x503914),
                       (0xFE00, 0x38A938), (0x10000, 0x38AD68), (0x10200, 0x168110), (0x10C00, 0x166FFC), (0x11800, 0x4A4DA8),
                       (0x11A00, 0x4B9974), (0x12400, 0x60B5C4), (0x21600, 0x38A938), (0x22400, 0x166FFC), (0x23000, 0x4A4DA8),
                       (0x24000, 0x10BEE4), (0x24200, 0x31C064), (0x24800, 0x31CDB8), (0x24C00, 0x19972C), (0x25800, 0x60B5C4),
                       (0x25A00, 0x4B92EC), (0x25C00, 0x404B5C), (0x25E00, 0x1677BC),
                       # the dimming screens, Game over and the wipe with no block of their own; the rupee count's node, tables and names
                       (0x11AA0, 0x60B5C4), (0x11ED0, 0x60B5C4), (0x25890, 0x60B5C4), (0x25960, 0x60B5C4), (0x25A80, 0x1E39AC),
                       (0x2BB00, 0x1E3AA0), (0x2BB40, 0x1E3AE4), (0x2BB60, 0x1E3B94)):
        cases.append((OWNER + ['rfill %x' % left] + P('windows'), 'fault@%x' % stop))
    cases.append((OWNER + ['rfill 2bc00'] + P('windows', 'see'), None))   # no block for the mini-games' words alone
    for patches in odd_panes():
        cases.append((MADE + localized() + patches + P('text', 'see'), None))
    for patches in odd_rupee_panes():
        cases.append((MADE + patches + P('count', 'see'), None))
    run(c, 'play_ui_make', cases, functions=OWNER_CODE + MAKING, dead=dead())


def dead():
    """What no input can make the original do in the owner's making, by reason."""
    held = lambda *at: [(a, 'held') for a in at]
    failed = lambda *at: [(a, 'failed') for a in at]
    ran = lambda *at: [(a, 'run') for a in at]
    out = []
    # 0x0051AA64: with no block the disposer's address is 4, never 0, and building it there faults (0x0010DA88) before
    # the block is asked about again
    out += held(0x51AA94, 0x51AAB8) + failed(0x51AAB4, 0x51AABC)
    # 0x005191F4: past the frame heap's own call (0x00519418) there is a frame heap, so there was a heap before it
    out += failed(0x519420, 0x519428)
    # 0x001E38D4: three states, so the tables' counts and which entry is taken are fixed; three short names, none cut off
    # at its buffer or at the longest a string is
    out += held(0x1E3ACC, 0x1E3AD8, 0x1E3AF0, 0x1E3B1C, 0x1E3B2C, 0x1E3C28, 0x1E3C90, 0x1E3CE4, 0x1E3D64, 0x1E3DB8)
    out += failed(0x1E3BBC, 0x1E3C10, 0x1E3C8C, 0x1E3C94, 0x1E3CC0, 0x1E3CCC, 0x1E3D60, 0x1E3D68, 0x1E3D94, 0x1E3DA0)
    out += ran(0x1E3BC0, 0x1E3C14, 0x1E3CC4, 0x1E3CD0, 0x1E3D98, 0x1E3DA4)
    # the strings and words kept among the code
    out += ran(0x519440, 0x519444, 0x519448, 0x519450, 0x519454, 0x519458, 0x51945C, 0x519460)
    out += ran(0x43B5B4, 0x43B5B8, 0x43B5BC, 0x43B5C4, 0x43B5C8, 0x486EDC, 0x486EE0, 0x44F438, 0x44F43C)
    out += ran(0x1E3BD0, 0x1E3BD4, 0x1E3BD8, 0x1E3BDC, 0x1E3BE0, 0x1E3BE4, 0x1E3BE8, 0x1E3BEC, 0x1E3BF0, 0x1E3BF4, 0x1E3C00, 0x1E3C04, 0x1E3C08)
    out += ran(0x1E3E64, 0x1E3E68, 0x1E3E6C, 0x1E3E70, 0x1E3E74, 0x1E3E78, 0x1E3E7C, 0x1E3E80)
    return out


def steps():
    """The play screen and the dimming screen in every state, and every question of 0x0058DDB0 answered both ways."""
    START, _, MADE = starts()
    out, go = [], P('step', 'hides')
    states = ((0, 0), (0, 1), (1, 0), (1, 3), (2, 0), (3, 3), (3, 4), (3, 0), (4, 0))
    buried = P('set m33e 1')
    for state, nxt in states:
        out.append((MADE + P('node play %x %x' % (state, nxt)) + go + buried + P('node play %x %x' % (state, nxt)) + go, None))
    for bits in (0, 8, 0x10, 0x20, 0x200, 0x238, 0x24, 0x3FF, 0xFC00, 0xFFFF):
        for blocked in (0, 1):
            out.append((MADE + P('set m118 %x' % blocked) + sum((P('node dim %x %x' % s, 'set m33e %x' % bits) + go for s in ((0, 0), (1, 0), (3, 3), (3, 4), (2, 0), (0, 1))), []), None))
    ask = []
    for bit in range(16):
        ask += P('set m33e %x' % (1 << bit), 'hides')
    ask += P('set m33e 0')
    for win in ('none', '0', '1', '2', '3'):
        for state, nxt in ((0, 0), (0, 1), (3, 3)):
            ask += P('win1 ' + win) + (P('node slot1 %x %x' % (state, nxt)) if win != 'none' else []) + P('hides')
    ask += P('win1 none')
    for win in ('none', 'there'):
        for state, nxt in ((0, 0), (0, 1), (3, 3)):
            ask += P('duel ' + win) + (P('node duel %x %x' % (state, nxt)) if win != 'none' else []) + P('hides')
    ask += P('duel none', 'set m114 1', 'hides', 'set m114 0', 'hides')
    for kind in (8, 0x26, 7, 0x25, 0):
        ask += P('room %x' % kind, 'hides')
    ask += P('room none', 'hides')
    for race in range(10):
        for a, b in ((0xFF, 0), (0, 0), (1, 0), (0, 0xFF), (0x80, 0x7F), (0x7F, 0x80), (3, 3), (4, 3)):
            ask += P('race %x %x %x' % (race, a, b), 'hides')
    out.append((MADE + ask, None))
    out.append((START + P('c5 1', 'make', 'windows', 'hides', 'node play 3 3', 'step', 'node play 0 0', 'step'), None))
    for win in ('none', 'there'):
        for state, nxt in ((0, 0), (0, 1), (1, 0), (3, 3)):
            tail = P('node slot2 %x %x' % (state, nxt)) if win != 'none' else []
            out.append((MADE + P('win2 ' + win) + tail + P('step'), None))
    out.append((MADE + P('m25 1', 'step', 'm25 0', 'step'), None))
    out.append((MADE + P('lose engine', 'step'), 'fault@51c3d8'))
    out.append((MADE + P('lose count', 'step'), 'fault@1e3710'))
    out.append((MADE + P('lose play', 'step'), 'fault@51c3f4'))
    out.append((MADE + P('lose dim', 'step'), 'fault@51c470'))
    out.append((MADE + P('lose over', 'hides'), 'fault@58de0c'))
    out.append((MADE + P('lose duel', 'hides'), 'fault@58de1c'))
    out.append((MADE + P('race none', 'hides'), 'fault@58de50'))
    return out


@test('play_ui_step', sources=startup_run.SOURCES + ME)
def step(c):
    run(c, 'play_ui_step', steps(), functions=STEP)


def counts():
    """The rupee count's row: its parts to be shown or not, the one up gone or not, and the room in both lists."""
    START = starts()[0]
    out = []
    for rows in (0, 1, 3, 4):
        out.append((START + P('rows %x' % rows, 'make', 'windows', 'rstep', 'rstep'), None))
    four = START + P('rows 4', 'make', 'windows')
    want = lambda *w: P(*('row %x 0 0 %x' % (i, v) for i, v in enumerate(w)))
    out.append((four + want(1, 0, 1, 1) + P('rstep', 'row 0 3 3 0', 'rstep', 'row 0 0 0 0', 'rstep', 'rstep', 'row 2 1 0 0', 'rstep', 'row 2 0 0 1', 'rstep', 'rstep', 'rstep'), None))
    out.append((four + want(0, 1, 0, 0) + P('rstep', 'rstep', 'row 1 0 1 0', 'rstep', 'row 1 0 0 0', 'rstep', 'rstep'), None))
    out.append((four + want(1, 1, 1, 1) + P('rstep', 'rstep', 'list showing 0 1 2 3', 'list idle 3', 'rstep', 'list showing 0 1 2 3', 'list idle 0 1 2 3', 'rstep'), None))
    out.append((four + want(0, 0, 0, 0) + P('rflags 2', 'rstep', 'rflags 0', 'rstep', 'rflags 1', 'rstep', 'rflags 3', 'rstep', 'step'), None))
    for kind in (0, 6, 7, 8, 0x24, 0x25, 0x26, 0xFF):
        out.append((four + P('rflags 2', 'room %x' % kind, 'kind', 'rstep'), None))
    out.append((four + P('list showing 0', 'list idle 0 1 2 3', 'rstep'), None))   # no room to go back to
    out.append((START + P('rows 0', 'make', 'windows', 'kind'), None))
    out.append((four + P('room none', 'kind'), 'fault@1e32b0'))
    out.append((four + P('list idle 0 ff', 'kind'), 'fault@1e32e4'))
    out.append((four + P('list idle 0 ff', 'rstep'), 'fault@1e3838'))
    out.append((four + P('list showing ff', 'rstep'), 'fault@1e37a0'))
    out.append((four + P('rstate 1', 'rstep'), 'notported@1e3270'))
    out.append((four + P('rstate 2', 'rstep'), 'notported@1e3304'))
    return out


def dead_counts():
    """What no input can make the original do in the rupee count's step, by reason."""
    # none of the machine's handlers is virtual, and it was given no counter of frames (0x001E3978 passes none)
    out = [(0x1E3740, 'failed'), (0x1E3770, 'failed')] + [(a, 'run') for a in (0x1E3744, 0x1E3748, 0x1E374C, 0x1E3774, 0x1E3778, 0x1E377C, 0x1E3780, 0x1E3784)]
    # past the test for an empty row the row is not empty: its first entry is always taken, and there is one to take out
    out += [(0x1E3794, 'failed'), (0x1E3798, 'failed'), (0x1E379C, 'held'), (0x1E37B8, 'held'), (0x1E37BC, 'held'),
            (0x1E3810, 'failed'), (0x1E3814, 'failed'), (0x1E3818, 'held')]
    return out


@test('play_ui_counts', sources=startup_run.SOURCES + ME)
def count(c):
    run(c, 'play_ui_counts', counts(), functions=ROWS, dead=dead_counts())


def windows():
    MADE = starts()[2] + words()
    out = []
    for word in (0, 1, 2, 3, 4, 5, 0xFFFFFFFF):
        out.append((MADE + P('word %x' % word, 'word %x' % ((word + 1) % 5), 'node text 3 3', 'word 0', 'node text 0 0', 'word %x' % word, 'word 2'), None))
    for state, nxt in ((0, 1), (1, 0), (3, 0)):
        out.append((MADE + P('node text %x %x' % (state, nxt), 'word 1'), None))
    for state, nxt in ((0, 0), (1, 1), (3, 3), (3, 0), (4, 0)):
        out.append((MADE + P('node text %x %x' % (state, nxt), 'shown', 'see'), None))
    for flag in (0, 1):
        out.append((MADE + P('dim dim in %x' % flag, 'dim dim in %x' % flag, 'dim dimb in', 'dim dim out %x' % flag, 'dim dim out %x' % flag, 'dim dimb out', 'dim dimb hide', 'dim dim hide 0'), None))
    out.append((MADE + P('dim dim in 1', 'dim dimb in', 'dim dim out 1', 'dim dimb hide', 'dim dimb hide'), None))
    # a word whose pane is not found is passed over
    out.append((starts()[2] + localized() + odd_panes()[0] + P('text', 'word 1', 'node text 0 0', 'word 0'), None))
    out.append((MADE + P('lose menus', 'dim dim in 1'), 'fault@166570'))
    out.append((MADE + P('lose menus', 'dim dim out 1'), 'fault@166628'))
    return out


@test('play_ui_windows', sources=startup_run.SOURCES + ME)
def window(c):
    run(c, 'play_ui_windows', windows(), functions=WINDOWS)
