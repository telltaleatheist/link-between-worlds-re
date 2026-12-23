"""The title and file select's own scene (src/game/common/file_select.cpp; docs/title-scene.md), against the original in Unicorn
('rtitle', tests/objects/startup_title.py)."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import NO_PROFILES  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_layout_build import by_start  # noqa: E402
from test_startup import WHOLE_START, _ran, _w  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_file_select.py', 'test_startup.py', 'test_game_ui_setup.py', 'test_layout_build.py', 'test_actor_life.py')]


def text(s):
    return s.encode().hex()


HOLD = 'ranim hold %s ' % text('Cm_SelectFrame') + ' '.join([text('Wait')] * 24)
SLOT, COMMON = [0x9CC + 0x1604 * i for i in range(3)], 0x4BD8


def put(at, *v):
    return 'rzq bsput %x ' % at + ' '.join('%x' % b for b in v)


def word(v):
    return (v & 0xFFFFFFFF).to_bytes(4, 'little')


def saved(last, kind, number, m08=0):
    """The saves read, `last` the file used last, and its place."""
    return [put(0x9B8, 0, 1, 0, 0), put(COMMON + 4, *word(last)),
            put(SLOT[last], *word(kind), *word(number), *word(m08))]


T = lambda *ops: ['rtitle ' + o for o in ops]
HEAP = 0xD40000   # the actors' heaps, which the world is made with, take most of it
START = WHOLE_START + ['popen 5 1 5 0 0 0 0 0', 'pprep 100000', 'ssnd 0 0 1', 'rzq bsfill', 'rtask %x' % HEAP, 'sm2s !', 'rroot', 'rzput e14 1', 'rzput e18 1', HOLD, HOLD, NO_PROFILES]
BASE = START + ['rzq bsopen 1', 'sid SE_S_START_FILE_SELECT 5', 'sid BGM_TITLE 6', 'slab BGM_TITLE'] + T(
    'clear', 'on', 'pass 1')
MADE = BASE + saved(1, 3, 5, -4) + T('make', 'slot 28', 'slot 60', 'put cur 1')
# With no world, and so no course: its task takes what is left of the heap, which more screens need
ALONE_MADE = BASE + saved(1, 3, 5, -4) + T('make', 'slot 6c')
STARTS = [MADE, ALONE_MADE, BASE, START]


def run(c, name, cases, **more):
    """The cases, those with a start in common one after another."""
    startup_run.run(c, name, [(NORMAL, ops, stop) for ops, stop in by_start([case[1:] for case in cases], STARTS)], start=STARTS, **more)


# What goes on: A, B, X, Y and Start, together, with others held, or a touch; and what does not.
GOES = ['trig %x' % b for b in (1, 2, 8, 0x10, 0x800, 0x81B, 0xFFFFFFFF)] + ['touch 2', 'touch ffffffff']
STAYS = ['trig %x' % b for b in (4, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0xFFFFF7E4)] + ['touch 1', 'touch 4', 'touch fffffffd']


def pressed(what, state):
    return T('to %x' % state, 'put logo 2 0 0', 'put ' + what, 'slot 64', 'put %s 0' % what.split()[0], 'slot 64')


ALONE = T('slot 64', 'slot 64', 'put logo 1 1 0', 'slot 64', 'put logo 1 1 1', 'slot 64', 'put logo 1 1 0', 'frames 1', 'frames 40',
          'slot 64', 'frames 100', 'slot 64', 'frames 100', 'slot 64', 'put fast 1', 'slot 64', 'put fast 0', 'slot 64')
ROOM = ((0, None), (0x170, 'fault@29d660'), (0x1D0, 'fault@29d69c'), (0x200, 'fault@10bee4'), (0x210, 'fault@29d660'), (0x270, 'fault@29d69c'),
        (0x2B0, 'fault@10bee4'))
ENDED = 'put path 42c80000 42c80000'   # the camera at the end of its path, 100 frames long
HANDLERS = 'every handler is a plain function: the table at 0x006A4978 the constructor 0x0029D43C copies has no virtual one'
SCENE_WAIVE = (
    _w(HANDLERS, (0x0029B77C, 'failed'), *_ran(0x0029B780, 0x0029B78C), (0x00661C54, 'failed'), *_ran(0x00661C58, 0x00661C60),
       (0x00661C74, 'failed'), *_ran(0x00661C78, 0x00661C80), (0x00661D18, 'failed'), *_ran(0x00661D1C, 0x00661D24),
       (0x00661D38, 'failed'), *_ran(0x00661D3C, 0x00661D44)) +
    _w('the room behind\'s seven frame handlers are plain functions too: its constructor 0x0029C760 copies them from 0x006A49D0',
       (0x0029B814, 'failed'), *_ran(0x0029B818, 0x0029B824)))
MADE_WAIVE = (
    _w('the constructor\'s own number of states, 5', (0x0029D684, 'held'), (0x0029D690, 'held'), (0x0029D6A8, 'held'),
       (0x0029D6E0, 'held')) +
    _w('a member\'s address, never null', (0x0029D5A4, 'held'), (0x002DFBCC, 'held')) +
    _w('with no block the disposer\'s write has faulted by then', (0x002DFBEC, 'held')) +
    _w('the backdrop and the title need over 0x1800 bytes while they are made (their text boxes) and keep under 0x1000: when '
       'one is made, the next screen\'s block fits', (0x002DFE34, 'failed'), (0x002DFE54, 'failed'), (0x002DFE74, 'failed')))
SCENE_FUNCTIONS = [
    (0x00661C18, 324), (0x0029B698, 0x200), (0x0029B99C, 48), (0x0029CBF8, 0x38), (0x0029CC38, 0x4C), (0x0029D0DC, 4),
    (0x0029D0E0, 36), (0x0029D104, 0x54), (0x0029D1B4, 12), (0x0029D1C0, 0x30), (0x0029D438, 4), (0x001E30D0, 0xC),
    (0x002DFB68, 16), (0x0054743C, 24), (0x00520B48, 60)]
MADE_FUNCTIONS = [
    (0x00688340, 56), (0x001E3228, 0x38), (0x0029D43C, 0x29D7E4 - 0x29D43C), (0x0029D854, 0x29D964 - 0x29D854),
    (0x001E316C, 0x64), (0x0029D1F4, 0x1EC), (0x002DFB9C, 144), (0x002DFDA8, 0x114), (0x001E3134, 0x30),
    (0x001E3168, 4), (0x001E30E0, 0x44), (0x0029B8D0, 0x54), (0x0029D164, 0x4C), (0x0029D990, 108), (0x002DFC2C, 0x58),
    (0x002DFD00, 168), (0x002DFEC0, 0x78), (0x0012E60C, 224), (0x001B6B38, 172), (0x00231340, 132)]


@test('title_scene', sources=startup_run.SOURCES + ME)
def title_scene(c):
    """The scene made, prepared and entered with a save's file, then its frames: left alone from Standby through the logo's
    opening to the wait, until the room behind it asks for the main game at its tour's end; each
    button and a touch in each state, and those that do nothing; while a fade is on; and its state machine on states made up."""
    cases = [(NORMAL, MADE + ALONE + T('put busy 0', ENDED, 'slot 64') + ['rzstate'] + T('put trig 1', 'slot 64'), None),
             # the same with the current scene paused as the next one is asked for
             (NORMAL, MADE + T('to 2', 'put m22 1', 'put busy 0', 'slot 64', ENDED, 'slot 64', 'slot 10 0', 'slot 18 0', 'slot 10 1', 'slot 18 1',
                               'slot 50 0', 'slot 50 1', 'slot 50 2', 'slot 50 ffffffff'), None),
             (NORMAL, MADE + [o for w in GOES for s in (0, 1) for o in pressed(w, s)], None),
             (NORMAL, MADE + [o for w in GOES for s in (2, 3, 4) for o in pressed(w, s)], None),
             (NORMAL, MADE + [o for w in STAYS for s in range(5) for o in pressed(w, s)], None),
             # from the title to the file select, the logo gone in between
             (NORMAL, MADE + T('slot 64', 'put trig 8', 'slot 64', 'put trig 0', 'slot 64', 'put logo 2 1 1', 'put touch 2', 'slot 64',
                               'slot 64', 'put logo 0 0 0', 'slot 64', 'slot 64', 'frames 1', 'slot 68', 'gone 1'), None),
             # a fade on: each fader's in turn, and the set's list; the screen covered
             (NORMAL, MADE + [o for i in (0, 7, 14) for o in ['fsbusy %x 1' % i] + T('put trig 1', 'slot 64', 'to 2', 'slot 64', 'to 0') +
                              ['fsbusy %x 0' % i]] + ['fslist 1'] + T('slot 64', 'to 2', 'slot 64') + ['fslist ffffffff'] + T('slot 64') +
              [o for i in range(15) for o in ['fsbusy %x 2' % i] + T('to 0', 'slot 64') + ['fsbusy %x 0' % i] + T('slot 64')], None)]
    # a machine made up: a state with an exit handler, one with no enter handler, both; with a logger set, to a state with a
    # name and to two past the names; and a logger with nothing to tell, the scene's and the room's
    cases.append((NORMAL, MADE + T(*['change %x %x %s' % (a, b, how) for a in range(5) for b in range(5) for how in ('x', 'n', 'xn')],
                                   'change ff 1 n'), None))
    cases += [(NORMAL, MADE + T('change ' + w), 'notported@10beb4') for w in ('0 1 l', '2 4 xl', '0 5 l', '1 7 l')]
    cases.append((NORMAL, MADE + T('to 0', 'put quiet 1', 'slot 64'), 'notported@10beb4'))   # the frame's own change
    cases.append((NORMAL, MADE + T(*[o for s in range(1, 5) for q in (1, 2, 3) for o in (
        'to %x' % s, 'put logo 1 0 0', 'put quiet %x' % q, 'slot 64', 'slot 64', 'put quiet 0')]), None))
    run(c, 'title_scene', cases, functions=SCENE_FUNCTIONS, waive=SCENE_WAIVE)


@test('title_made', sources=startup_run.SOURCES + ME)
def title_made(c):
    """The scene made, prepared, left and destroyed, with too little room for each thing it makes; and its seven screens: put in
    place, sent away, gone at once."""
    good = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000', 'bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12,
            'bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0']
    # the save read by Save, a new file's, then the scene
    cases = [(NORMAL, BASE + ['rzq ' + o for o in good] + T('make') + ['rzq bsstep', 'rzq bsleep 100000'] * 6 +
              T('slot 28') + ['wowhole'] + T('put kind 0', 'slot 60', 'slot 64'), None)]
    # the world made whole for the scene, with the save handed out to it by the world's making too, or not; the scene's end
    cases += [(NORMAL, BASE + saved(1, 3, 5) + [put(slot + 0x1600, v) for slot in SLOT] + T('make', 'slot 28') + ['wowhole', 'lnwhole'] +
               T('slot 60', 'slot 64', 'slot 68') + ['wowhole', 'lnwhole'] + T('gone 0'), None) for v in (0, 1)]
    # the exit: the render singleton's words, the capture dropped or not, each of the file select's four away or not
    # (the list, place 4, is hidden by a handler of its own: a named stop)
    away = [(n, s, x) for n in (2, 3, 5) for s, x in ((3, 4), (4, 4), (1, 1), (2, 2), (0, 1), (3, 3), (0, 0))]
    cases.append((NORMAL, MADE + T('put flags 1 ff 9', *['put state %x %x %x' % a for a in away[2::7]], 'put capture 3 3', 'slot 68',
                                   'put flags 0 0 0', 'put capture 0 0', 'slot 68', 'gone 0'), None))
    cases.append((NORMAL, MADE + T(*[o for a in away for o in ('put state %x %x %x' % a, 'slot 68')]), None))
    cases.append((NORMAL, MADE + T(*[o for s in range(5) for x in range(5) for o in ('put capture %x %x 1' % (s, x), 'drop 1',
                                                                                  'put capture %x %x' % (s, x), 'drop 0',
                                                                                  'put capture %x %x' % (s, x), 'drop 1')]), None))
    # a screen gone at once, from each state, told each thing; a play moved to its end
    cases.append((NORMAL, MADE + T(*['finish %x %x %x' % (n, s, x) for n in (0, 1, 2) for s in range(5) for x in range(5)]), None))
    cases.append((NORMAL, MADE + T(*['end %x %x %x' % (m, i, h) for m in range(5) for i, h in ((0, 1), (3, 1), (0x40, 1), (0xFFFF, 1), (2, 0))]),
                  None))
    # the title in place and leaving, from each state of its own
    cases.append((NORMAL, MADE + T('put logo 0 0 0', *[o for s in range(5) for x in range(5) for g in (0, 1) for o in (
        'put state 0 %x %x' % (s, x), 'put stage %x' % (g * s), 'to 2', 'to 3')]), None))
    # the listener told as an event starts or ends
    cases.append((NORMAL, MADE + T(*[o for m in (0, 1) for r in (0, 1) for s in (0, 3, 4, 0xFF) for o in (
        'put m144 %x' % m, 'put reach %x' % r, 'put step %x' % s, 'event')]) + T('middle', 'exec 0', 'exec 2'), None))
    cases.append((NORMAL, BASE + T('attach'), None))
    cases += [(NORMAL, MADE + T('gone %x' % v), None) for v in (1, 2, 3)]
    # its own prepare a second time, and left with no race's object; with no StreetPass of its own yet: made, and then a file
    # handed out to it
    cases.append((NORMAL, ALONE_MADE + T('slot 6c', 'put cur 1', 'slot 68'), 'fault@320d34'))
    cases.append((NORMAL, MADE + T('put state 4 3 4', 'slot 68'), 'notported@45b640'))
    cases.append((NORMAL, BASE + ['rzinit'] + saved(1, 3, 5) + T('make', 'pass 0', 'slot 28'), 'notported@19cdbc'))
    # too little room: for the task, for its camera, its tables and names, with the room behind made or not; for the holder of the
    # screens; for each screen in turn; for the logo
    cases += [(NORMAL, BASE + saved(1, 3, 5) + ['rfill %x' % n] + T('make'), stop) for n, stop in ROOM]
    cases.append((NORMAL, BASE + saved(1, 3, 5) + T('make') + ['rfill 0'] + T('slot 28'), 'fault@4ee6ec'))   # no world
    cases.append((NORMAL, BASE + saved(1, 3, 5) + T('make') + ['rfill 0'] + T('slot 6c'), 'fault@10da88'))
    # room for the list's block and not its texts; for the list whole and not a screen after it (the frame, the backdrop,
    # the guide); and for every screen and not the logo. No room for the block of the file, the title or the logo can't
    # happen (MADE_WAIVE)
    cases += [(NORMAL, ALONE_MADE + ['rfill %x' % n] + T('screens'), 'fault@' + at)
              for n, at in ((0x20, '60b5c4'), (0x250, '1673e4'), (0x59240, '60b5c4'), (0x59A80, '60b5c4'),
                            (0x5D100, '60b5c4'))]
    cases.append((NORMAL, ALONE_MADE + ['rfill %x' % 0x5D1A0] + T('slot 6c'), 'fault@29d350'))
    run(c, 'title_made', cases, functions=MADE_FUNCTIONS, waive=MADE_WAIVE)


# The title's three screens made by themselves; the logo's layout then with N_JP_00 hidden, and with no pane of that name.
ALONE_SCREENS = ['screen 0', 'screen 1', 'screen 2']
NO_PANE = ['patch %s %s %x' % (text('Mn_TitleLogoT'), text('N_JP_00'), how) for how in (0, 1)]
# The screens coming in, waiting and leaving as the scene tells them, the interface's nodes stepped: in by the logo's own
# word, through its flash, the wait's lines past a turn of Wait, and out at a button.
LIVES = (['frames 1'] * 4 + ['slot 64', 'frames 1', 'put logo 1 0 0', 'slot 64', 'frames 1', 'put logo 1 0 1', 'slot 64'] +
         ['frames 1'] * 3 + ['frames 10'] * 12 + ['slot 64', 'frames 1', 'frames 1'] + ['frames 25'] * 8 +
         ['put trig 1', 'slot 64', 'put trig 0'] + ['frames 1'] * 6 + ['frames 10'] * 5 + ['put logo 0 0 0', 'slot 64', 'frames 1', 'frames 60'] +
         # the flat logo, which this scene doesn't send away, told to go
         ['put state 1 3 4'] + ['frames 1'] * 3 + ['frames 10'] * 8)
# The same cut short: a button before anything is in, and one while the logo comes in.
CUT = ['put trig 1', 'slot 64', 'put trig 0'] + ['frames 1'] * 3 + ['frames 40', 'put trig 8', 'slot 64', 'put trig 0'] + ['frames 1'] * 3
CUT_IN = (['slot 64', 'put logo 1 0 1', 'slot 64', 'frames 1', 'frames 5', 'put trig 1', 'slot 64', 'put trig 0'] + ['frames 1'] * 3 +
          ['frames 40', 'put trig 1', 'slot 64', 'put trig 0', 'frames 1', 'frames 60'])
SCREEN_FUNCTIONS = [(0x00486EE8, 0x487008 - 0x486EE8), (0x00487038, 0x487250 - 0x487038), (0x00489264, 0x4893AC - 0x489264)]


@test('title_screens', sources=startup_run.SOURCES + ME)
def title_screens(c):
    """The title's three screens (0x00487038, 0x00489264, 0x00486EE8): each made alone, every block of it compared; and in the
    scene, their animations and panes compared as they come in, wait and leave."""
    cases = [(NORMAL, ALONE_MADE + T(*ALONE_SCREENS), None),
             (NORMAL, ALONE_MADE + T(NO_PANE[0], 'screen 1'), None),
             (NORMAL, ALONE_MADE + T(NO_PANE[1], 'screen 1'), None)]
    cases += [(NORMAL, MADE + T(*ops), None) for ops in (LIVES, CUT, CUT_IN)]
    run(c, 'title_screens', cases, functions=SCREEN_FUNCTIONS)


PLACE_FUNCTIONS = [(0x004C38B0, 0x58), (0x004C3DF4, 80), (0x004C3A70, 0x128), (0x00320B74, 0x18), (0x00320BF8, 0xD8), (0x0054D224, 28),
                   (0x004AD758, 0x20), (0x0051C84C, 0x80), (0x00320CF8, 60), (0x001726E0, 36), (0x001DBC94, 8)]


@test('title_places', sources=startup_run.SOURCES + ME)
def title_places(c):
    """A save handed out to the game (0x004C3A70): files in every kind of place, new and played, before and after the saves are
    read, with each of the objects it goes to there or not; the room the title shows for each; and Shad's 20 numbers in and
    out of order."""
    go = lambda s: BASE + s + T('make', 'slot 28')
    cases = [(NORMAL, go(saved(0, 8, 0)), None), (NORMAL, go(saved(2, 0, 0x3F, 0x12348000)), None)]
    kinds = [(k, n) for k in (0, 5, 6, 7, 8, 0x1A, 0x1B, -1) for n in (0, 1, 0x3F, 0x40, 0x41, -1, -0x80000000)]
    cases.append((NORMAL, MADE + T('put maps 40') + [o for k, n in kinds for o in saved(1, k, n)[2:] + T('set 1', 'give')], None))
    cases.append((NORMAL, MADE + [o for w, k in ((1, 0), (1, 5), (1, 0x1F), (1, 0x20), (1, 0x7F), (1, -1), (0, 0)) for o in
                                  T('put here %x %x' % (w, k & 0xFF), 'give', 'set 0', 'set 2')], None))
    cases.append((NORMAL, MADE + [put(0x9B8, 0, 0, 0, 0)] + T('give', 'set 2', 'hand') + [put(0x9B8, 0, 1, 0, 0)] + T('pass 0', 'give', 'set 0'),
                  None))
    cases.append((NORMAL, MADE + T('put objects 3', 'hand', 'put objects 7', 'hand', 'put objects b', 'hand', 'put m25 3', 'hand'), None))
    rows = [list(range(20)), list(range(19, -1, -1)), [0] * 20, list(range(1, 21)), list(range(19)) + [0], [1] + list(range(1, 20))]
    cases.append((NORMAL, MADE + T('put m25 0') + [o for i, r in enumerate(rows) for o in
                                                   [put(SLOT[1] + 0x360 + 0xF0, *r, (4, 5, 0xFF, 0, 6, 1)[i])] + T('order')] +
                  T('put m25 2', 'order'), None))
    cases += [(NORMAL, MADE + T('set 3'), 'ours@4c38cc')]
    cases += [(NORMAL, MADE + T(*ops), stop) for ops, stop in (
        (['put m25 0', 'hand'], 'notported@1dbcbc'), (['put objects 1f', 'hand'], 'notported@4c6a78'))]
    run(c, 'title_places', cases, functions=PLACE_FUNCTIONS, waive=_w(
        'the text in the function\'s own code is 31 characters long, under the 0x33 it has room for', (0x00320C78, 'failed'),
        *_ran(0x00320C7C, 0x00320C80), (0x00320C84, 'held'), (0x00320C90, 'held'), *_ran(0x00320CC4, 0x00320CD0)))


@test('title_stops', sources=startup_run.SOURCES + ME)
def title_stops(c):
    """What the scene stops at: each thing it reads through null when it is not there; and, with nothing answered, the first
    function that has no port."""
    cases = []
    cases.append((NORMAL, BASE + T('put lose 9', 'make'), 'fault@4c36e0'))
    COVER = ['fsbusy %x 2' % i for i in range(15)]   # a fader over the screen keeps the scene in state 0
    cases += [(NORMAL, [p for o in MADE + T(*ops) for p in (COVER if o == 'rtitle cover' else [o])], stop) for ops, stop in (
        (['put lose 0', 'slot 64'], 'fault@520b50'), (['put lose a', 'slot 64'], 'fault@520b54'), (['put lose 1', 'slot 64'], 'fault@29b6c8'),
        (['put lose 8', 'slot 64'], 'fault@29b74c'), (['put lose 5', 'to 1', 'slot 64'], 'fault@29b7d4'),
        (['put lose 4', 'to 1', 'slot 64'], 'fault@29b7e4'), (['put lose 4', 'to 2'], 'fault@29cc14'),
        (['put lose 4', 'put logo 0 1 0', 'cover', 'slot 64'], 'fault@29b870'), (['put lose 2', 'put logo 0 1 0', 'slot 64'], 'fault@29b884'),
        (['put lose 2', 'to 2'], 'fault@29cc28'), (['put lose 3', 'to 2'], 'fault@2dfed0'), (['put lose 3', 'to 3'], 'fault@2dfc34'),
        (['put lose 3', 'exec 1'], 'fault@54743c'), (['put lose 3', 'put logo 0 0 1', 'exec 1'], 'fault@2dfb68'),
        (['put lose 3', 'slot 68'], 'fault@2dfd08'), (['put lose 2', 'slot 68'], 'fault@29b8f0'), (['put lose 6', 'drop 1'], 'fault@12e620'),
        (['put lose 7', 'slot 68'], 'fault@12e61c'), (['put maps ffffffff', 'hand'], 'fault@320c10'), (['put objects e', 'hand'], 'fault@10e4d8'),
        (['put objects d', 'hand'], 'fault@1dbc94'))]
    # a place that is none: only the kind's flags need the object at 0x0070C8E0
    cases += [(NORMAL, MADE + saved(1, 0x1B, 0)[2:] + [put(SLOT[1] + 0x1600, v)] + T('put maps ffffffff', 'hand'), stop)
              for v, stop in ((1, None), (0, 'fault@10e4d8'))]
    cases += [(NORMAL, START + ['rzq bsopen 1'] + saved(1, 3, 5) + T('clear', 'make', 'slot 28'), 'notported@271494')]
    run(c, 'title_stops', cases, functions=[(0x0029B99C, 4)])


# The list's constructor between its literals, its change of state and the two parts of that.
LIST_PARTS = ((0x45BB5C, 0x45BF28), (0x45BFC8, 0x45C3CC), (0x45C4C4, 0x45C878), (0x45C928, 0x45CE0C), (0x45CEE0, 0x45D2A0),
              (0x45D374, 0x45D73C), (0x45D808, 0x45D954), (0x66D544, 0x66D614), (0x66D614, 0x66D778), (0x3931EC, 0x39326C))
LIST_FUNCTIONS = [(a, b - a) for a, b in LIST_PARTS]
LIST_LAYOUT = text('Mn_FileSelectB')
# Too little room: for the list and not its texts; for its layout and none of its buttons; and for one file's button and two,
# and not the next.
LIST_ROOM = ((0x260, '1673e4'), (0x33D00, '45c830'), (0x40580, '45c830'), (0x4C7D0, '45c830'))
LIST_WAIVE = (_w('the compiler\'s check of an index against the array\'s own length, which the loop\'s bound keeps it under',
                 (0x45C764, 'failed'), (0x45C818, 'failed'), (0x45C824, 'failed'), (0x45CA24, 'failed'), (0x45CA2C, 'failed'),
                 (0x45CA30, 'failed'), (0x45CA44, 'failed'))
              + _w('no room for the states\' names: the last file\'s button, made just before, needs far more while its layout '
                   'loads and gives that back, so with this little it has already faulted (every size from 0x100 to 0x90000 was '
                   'narrowed down: it stops in that button up to 0x59214, and nowhere after)', (0x66D744, 'held'),
                   (0x66D76C, 'failed'), (0x66D770, 'failed'))
              + _w('the list\'s handlers are none virtual and every state has an enter handler', (0x66D57C, 'failed'),
                   (0x66D580, 'run'), (0x66D584, 'run'), (0x66D59C, 'failed'), (0x66D5A0, 'run'),
                   (0x66D5A4, 'run'), (0x66D5CC, 'failed'), (0x66D5D0, 'run'), (0x66D5D4, 'run'),
                   (0x66D5D8, 'run'), (0x66D5DC, 'run'), (0x66D5E0, 'run'), (0x66D5E4, 'run'),
                   (0x66D5FC, 'failed'), (0x66D600, 'run'), (0x66D604, 'run'), (0x66D610, 'run'))
              + _w('the set-up is given 30 states and 3: the counts are constants, both above zero', (0x66D64C, 'held'),
                   (0x66D674, 'held'), (0x66D6B8, 'held'), (0x66D6E4, 'held'), (0x66D728, 'held'))
              + _w('the tables are two entries a state, an even count', (0x66D65C, 'failed'), (0x66D660, 'run'),
                   (0x66D664, 'run'), (0x66D668, 'run'), (0x66D66C, 'run')))


def renamed(pane, to):
    return 'rename %s %s %s' % (LIST_LAYOUT, text(pane), text(to))


@test('file_list', sources=startup_run.SOURCES + ME)
def file_list(c):
    """The file select's list (0x0045BB5C): made in the scene's prepare (with its world, and by itself) and alone, with the
    player's layouts, every block it allocates compared; each of its two machines from every state to every state
    (0x0066D544), and each stop its own handlers and slots make; a text box not there or not a text box; and too little room."""
    cases = [(NORMAL, MADE, None), (NORMAL, ALONE_MADE + T('screen 3'), None), (NORMAL, ALONE_MADE + T('walk 0', 'walk 1'), None)]
    stops = [('lchange 0 ff 0', '457440'), ('lchange 0 0 1', '45737c'), ('lchange 0 1 2', '45ab40'), ('lchange 1 ff 0', '45a898'),
             ('lchange 1 0 2', '45a090'), ('lslot 10', '45b450'), ('lslot 24', '456d70'), ('lslot 28', '456c90'),
             ('lslot 34', '45b640')]
    cases += [(NORMAL, ALONE_MADE + T(op), 'notported@' + at) for op, at in stops]
    # with a logger set: to a state with a name, and to one past the names
    cases += [(NORMAL, ALONE_MADE + T('lchange 0 1 %x 1' % to), 'notported@10beb4') for to in (2, 40)]
    boxes = (('T_HeadLineText_00', '45c9f4'), ('T_FileFull_00', '45ca08'), ('T_Delete_00', '45ca1c'))
    for name, at in boxes:
        cases.append((NORMAL, ALONE_MADE + T(renamed(name, 'x'), 'screen 3'), 'fault@' + at))
        cases.append((NORMAL, ALONE_MADE + T(renamed('P_BG_00', name), 'screen 3'), 'fault@' + at))
    cases.append((NORMAL, ALONE_MADE + T(renamed('N_FileOne_00', 'x'), 'screen 3'), 'fault@112364'))
    cases += [(NORMAL, ALONE_MADE + ['rfill %x' % n] + T('screen 3'), 'fault@' + at) for n, at in LIST_ROOM]
    run(c, 'file_list', cases, functions=LIST_FUNCTIONS, waive=LIST_WAIVE)


BUTTON_LAYOUT, FRAME_LAYOUT = text('Mn_FileSelectBtn'), text('Cm_SelectFrame')
BUTTON_PARTS = ((0x474FCC, 0x4753B8), (0x475468, 0x47583C), (0x47592C, 0x475ABC), (0x47FE9C, 0x480170), (0x14D0F4, 0x14D130),
                (0x14CFF0, 0x14D02C))
BUTTON_FUNCTIONS = [(a, b - a) for a, b in BUTTON_PARTS]
# A file as each of the three kinds has it: empty, named and not played, and played.
NAME = 0xD60
FILES = [saved(i, 8, 0) + ([put(SLOT[i] + NAME, 0x4C, 0, 0x69, 0, 0x6E, 0, 0x6B, 0)] if named else []) for i, named in ((0, 0), (1, 1))] + [
    saved(2, 3, 5) + [put(SLOT[2] + NAME, 0x4C, 0, 0x69, 0, 0x6E, 0, 0x6B, 0)]]
# Too little room for: its input object, the states' tables, what it shows, the states' names. (Under 0x9FB8 bytes its file's
# node has no room either, and what comes after it still fits.)
BUTTON_ROOM = ((0x9DD8, '2c00d8'), (0x9F00, '475308'), (0x9FB0, '475350'), (0x9FD0, '168110'), (0xBE00, '2c00d8'), (0xBEA0, '475308'),
               (0xBF60, '475350'), (0xC000, '10bee4'))
BUTTON_WAIVE = (_w('the compiler\'s check of an index against the array\'s own length, which the loop\'s bound keeps it under',
                   (0x4800C8, 'failed'), (0x4800D0, 'failed'))
                + _w('the button is given 17 states, a constant: above zero, odd and above one', (0x475334, 'held'),
                     (0x475340, 'held'), (0x475358, 'held'), (0x475394, 'held')))


@test('file_button_made', sources=startup_run.SOURCES + ME)
def file_button_made(c):
    """A file's button (0x00474FCC) with what it shows (0x0047FE9C), made alone for each of the three files, each empty, named and
    played: every block it makes; too little room for each; and another node put with it (0x0014CFF0)."""
    cases = [(NORMAL, ALONE_MADE + [o for f in FILES for o in f] + T('screen 5 0', 'screen 5 1', 'screen 5 2'), None)]
    cases += [(NORMAL, ALONE_MADE + FILES[k] + T('screen 5 %x' % i), None) for k in range(3) for i in range(3) if i != k]
    cases.append((NORMAL, ALONE_MADE + T(*['fother %x %x %x %x' % (i, n, v, u) for i, n, v, u in (
        (0, 0, 0, 0), (0, 0x1F, 0, 1), (0, 0x20, 0, 0), (1, 1, 1, 0), (1, 1, 1, 1), (2, 0x20, 1, 1))]), None))
    cases += [(NORMAL, ALONE_MADE + ['rfill %x' % n] + T('screen 5 1'), 'fault@' + at) for n, at in BUTTON_ROOM]
    run(c, 'file_button_made', cases, functions=BUTTON_FUNCTIONS, waive=BUTTON_WAIVE)


STATE_PARTS = ((0x47481C, 0x474894), (0x474894, 0x4748E8), (0x4748E8, 0x47492C), (0x474930, 0x474A18), (0x474A20, 0x474A9C),
               (0x474AA0, 0x474AC0), (0x474AC4, 0x474B54), (0x474B58, 0x474B7C), (0x474B80, 0x474BA0), (0x474BA4, 0x474C08),
               (0x474C0C, 0x474CD4), (0x474CE0, 0x474D00), (0x474D04, 0x474D54), (0x474D58, 0x474D78), (0x474D7C, 0x474DEC),
               (0x474DF0, 0x474E84), (0x474E8C, 0x474EAC), (0x474EB0, 0x474FB4), (0x474818, 0x47481C), (0x66E58C, 0x66E65C))
STATE_FUNCTIONS = [(a, b - a) for a, b in STATE_PARTS]
STATES = 17
TOUCHES = [(f, n) for f in (0, 8, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38) for n in (0, 1)]
STATE_WAIVE = _w('no handler of the button\'s states is virtual, and none has an exit handler', (0x47484C, 'failed'), *_ran(0x474850, 0x474858),
                 (0x66E5C4, 'failed'), *_ran(0x66E5C8, 0x66E5D0), (0x66E5E4, 'failed'), *_ran(0x66E5E8, 0x66E5F0),
                 (0x66E624, 'failed'), *_ran(0x66E628, 0x66E630), (0x66E644, 'failed'), *_ran(0x66E648, 0x66E650))


def touch(i, state, how=TOUCHES):
    return [o for f, n in how for o in ('fto %x %x' % (i, state), 'fin %x %x %x' % (i, f, n), 'fsteps %x 1' % i)]


@test('file_button_states', sources=startup_run.SOURCES + ME)
def file_button_states(c):
    """The three file buttons' seventeen states (0x0066E58C and each state's handlers): from every state to every state, each
    stepped until its animations have ended, its plays and every animation's frame compared at each step and every pane at the end;
    touched, let go and slid off in the two states that wait for it, with the sound; copied into and deleted, with and without
    the hard mode's mark; and each thing they stop at."""
    sound = ['sid SE_S_SELECT 7']
    cases = [(NORMAL, ALONE_MADE + T('fhard %x %x' % (a % 3, a & 1), 'fwalk %x %x %x' % (a % 3, a, (0, 3, 12)[a % 3])), None)
             for a in range(STATES)]
    cases += [(NORMAL, ALONE_MADE + sound + T(*touch(i, s)), None) for i, s in ((0, 0), (2, 0), (1, 10))]
    # each of the two states' frames with the machine in the other's, and the buttons' other slots
    cases.append((NORMAL, ALONE_MADE + sound + T(*[o for s, cur in ((0, 10), (10, 0)) for f in (0, 8, 0x10) for o in (
        'fin 1 %x 0' % f, 'fexec 1 %x %x' % (s, cur))], 'fcall 0 24', 'fcall 1 28'), None))
    # copied into, then back before what it shows is read again, or after; deleted then, with the mark shown
    for hard in (0, 1):
        cases.append((NORMAL, ALONE_MADE + T('fhard 1 %x' % hard, 'fto 1 e', 'fsteps 1 4', 'fto 1 f', 'fsteps 1 3', 'fto 1 10',
                                             'fsteps 1 4', 'fto 1 f', 'fsteps 1 14', 'fto 1 10', 'fsteps 1 28', 'fto 1 5',
                                             'fsteps 1 6', 'fto 1 6', 'fsteps 1 14', 'fto 1 7', 'fsteps 1 28'), None))
    cases.append((NORMAL, ALONE_MADE + sound + T('flift 1', 'fin 0 8 0', 'fsteps 0 1', 'fto 0 a', 'fin 0 8 0', 'fsteps 0 1'), None))
    cases.append((NORMAL, ALONE_MADE + T('fquiet 0', 'fsteps 0 3'), None))
    cases.append((NORMAL, ALONE_MADE + T('fchange 0 0 3 x', 'fchange 0 3 4 n', 'fchange 0 5 6 xn', 'fchange 0 ff 2'), None))
    cases.append((NORMAL, ALONE_MADE + T('fchange 0 1 2 l'), 'notported@10beb4'))
    stops = [(('fcall 0 14',), 'notported@47f9b0'), (('fcall 0 34',), 'notported@1b6d8c'),
             (('unanswer 0', 'fin 0 8 0', 'fsteps 0 1'), 'notported@45e4ac'), (('unanswer 1', 'fto 0 6'), 'notported@45e5c4'),
             (('unanswer 2', 'fto 0 6', 'fsteps 0 14'), 'notported@47f9cc'), (('fin 0 ffffffff', 'fsteps 0 1'), 'fault@474ec0'),
             (('fto 0 a', 'fin 0 ffffffff', 'fsteps 0 1'), 'fault@474968'), (('put lose 9', 'fto 0 f'), 'fault@474ca4')]
    cases += [(NORMAL, ALONE_MADE + T(*ops), at) for ops, at in stops]
    run(c, 'file_button_states', cases, functions=STATE_FUNCTIONS, waive=STATE_WAIVE)


FRAME_FUNCTIONS = [(0x450158, 0x1C), (0x450178, 8), (0x450180, 0x84), (0x45020C, 0x118)]
PLACES = ((0, 0, 0, 0), (0x42C80000, 0xC2480000, 0x43160000, 0x42200000), (0xC3200000, 0x42F00000, 0x3F800000, 0x7F800000))


@test('file_frame', sources=startup_run.SOURCES + ME)
def file_frame(c):
    """The frame around what is chosen (0x0045020C): made alone, every block of it; from each state of a node to each it can be
    told, stepped until it is at rest; put around each file's button wherever that is (0x00450178); and what it stops at."""
    cases = [(NORMAL, ALONE_MADE + T('screen 4'), None), (NORMAL, ALONE_MADE + T('gwalk'), None)]
    cases.append((NORMAL, ALONE_MADE + T('fmove 0', *[o for i in range(3) for p in PLACES for o in (
        'fpane %x %x %x %x %x' % (i, *p), 'fmove %x' % i)]), None))
    cases += [(NORMAL, ALONE_MADE + T(*ops), at) for ops, at in (
        (('fmove 3',), 'fault@4501a4'), (('noframe', 'fmove 3'), 'fault@45018c'))]
    cases.append((NORMAL, ALONE_MADE + T('put lose 3', 'fmove 3'), 'fault@450178'))
    cases.append((NORMAL, ALONE_MADE[:-1] + T('rename %s %s %s' % (FRAME_LAYOUT, text('W_SelectCursor_00'), text('x')), 'slot 6c',
                                              'fmove 0'), 'fault@4501a8'))
    run(c, 'file_frame', cases, functions=FRAME_FUNCTIONS)
