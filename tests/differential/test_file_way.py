"""The file select's list from the title's button until it stands still, and how it answers (docs/file-select.md, "How the list
comes in"), against the original in Unicorn ('rtitle', tests/objects/startup_file_way.py), on the player's own layouts and
messages."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_select import (ALONE_MADE, BASE, COMMON, FILES, MADE, ME as TITLE, NAME, SLOT, STARTS, T, by_start,  # noqa: E402
                              put, saved, text, word)
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import _ran, _w  # noqa: E402

ME = TITLE + ['tests/differential/test_file_way.py']
SOUNDS = ['sid SE_S_FILE_SELECT 11', 'sid SE_S_FILE_DECIDE 12', 'sid SE_S_SELECT 13']
UP, DOWN, A = 0x110000, 0x220000, 1
HARD = COMMON + 8   # a new file asks for normal or hard mode


def run(c, name, cases, **more):
    """The cases, those with a start in common one after another."""
    startup_run.run(c, name, [(NORMAL, ops, stop) for ops, stop in by_start(cases, STARTS)], start=STARTS, **more)


def button(mask, after=1):
    """A button of the console pressed for one frame, then `after` more."""
    return ['wpad %x' % mask, 'wsteps 1', 'wpad 0'] + (['wsteps %x' % after] if after else [])


# The list in place by itself, with no scene behind it: called, come in, its headline read.
IN = ALONE_MADE + SOUNDS + T('wcall 4', 'wsteps 20')
FUNCTIONS = [(a, b - a) for a, b in (
    (0x45B450, 0x45B614), (0x456D70, 0x456FBC), (0x456C90, 0x456D70), (0x45737C, 0x45743C), (0x457440, 0x45750C), (0x45B84C, 0x45BB28),
    (0x45B3D8, 0x45B400), (0x45B1DC, 0x45B224), (0x45AB40, 0x45AE94), (0x45B44C, 0x45B450), (0x45A898, 0x45A89C), (0x459630, 0x459634),
    (0x45A3E4, 0x45A3F4), (0x458AD4, 0x458AFC), (0x45A090, 0x45A1CC), (0x458438, 0x458460), (0x459A84, 0x459AE8))]
OWN = [(a, b - a) for a, b in (
    (0x459280, 0x459384), (0x45918C, 0x45927C), (0x459388, 0x4593CC), (0x4593EC, 0x459434), (0x457510, 0x457594), (0x12C738, 0x12C790),
    (0x2DFB38, 0x2DFB68), (0x2DFB78, 0x2DFB9C), (0x2DFCD8, 0x2DFD00), (0x547430, 0x54743C), (0x547454, 0x5474A8), (0x576158, 0x576194),
    (0x1B6C2C, 0x1B6CE4), (0x532C2C, 0x532C74), (0x23194C, 0x231994), (0x16656C, 0x166620), (0x5228A4, 0x5228DC), (0x166C00, 0x166C20))]

WAIVE = (_w('a loop over six that goes on only below 6, and compares with 6 again inside', *[(a, 'failed') for a in (
             0x459324, 0x459204, 0x459220, 0x457554, 0x457578)])
         + _w('its own jump table brings only 0 to 5 here', (0x4593F4, 'failed'))
         + _w('its first look takes one entry at most (the count and 1)', (0x1665A8, 'held'))
         + _w('a place found is counted from 0', (0x1665E4, 'failed'))
         + _w('compares the count with itself less 1', (0x5228BC, 'failed'), (0x5228C0, 'failed'), (0x5228C4, 'held')))

LIST_WAIVE = (
    _w('the compiler\'s check of an index against the array\'s own length, which the loop\'s bound keeps it under', *[(a, 'failed') for a in (
        0x456DE0, 0x456E04, 0x456E44, 0x456E84, 0x457390, 0x4573D4, 0x457404, 0x457454, 0x45749C, 0x4574C0, 0x45B874, 0x45B898, 0x45B8E8,
        0x45AD5C, 0x45AD64, 0x45AD7C, 0x45AD84, 0x45AE60, 0x45AE68, 0x45AE80, 0x45AE88)])
    + _w('none of the list\'s handlers is virtual, and every state has an enter handler and one run each frame (the constructor\'s table at '
         '0x006A5A34)', (0x456CC4, 'failed'), *_ran(0x456CC8, 0x456CD0), (0x456D28, 'failed'), *_ran(0x456D2C, 0x456D38), (0x45BA1C, 'failed'),
         *_ran(0x45BA20, 0x45BA28), (0x45BA3C, 'failed'), *_ran(0x45BA40, 0x45BA48), (0x45BAC0, 'failed'), *_ran(0x45BAC4, 0x45BADC),
         (0x45BAF0, 'failed'), *_ran(0x45BAF4, 0x45BAFC))
    + _w('the name compared with is a constant of 15 characters: its end is met long before the 0x40000th', (0x45A168, 'failed'), (0x45A16C, 'run'))
    + _w('a holder\'s layout is always of the one class its maker makes', (0x45B498, 'held'), *_ran(0x45B5A0, 0x45B5AC))
    + _w('the machine is made with 30 names: the third is there', (0x45BA7C, 'failed'), (0x45BA80, 'held'), (0x45BA84, 'failed'))
    + _w('a second look at a layout found by then', (0x45B4A0, 'failed'))
    + _w('the drawer is a member of the interface: ours takes a reference', (0x45B4A4, 'held'))
    + _w('with no root pane the search for the window has read through null by then (0x005229CC)', (0x45B560, 'held'), (0x45B580, 'held'))
    + _w('every pane\'s chain of kinds ends at the pane', (0x45B5BC, 'failed'), *_ran(0x45B5C0, 0x45B5C8)))


def files(last, kinds, hard=0):
    """The saves read: each file as `kinds` has it (0 empty, 1 named and never played, 2 played), `last` used last."""
    ops = [put(0x9B8, 0, 1, 0, 0), put(COMMON + 4, *word(last)), put(HARD, hard)]
    for i, kind in enumerate(kinds):
        ops.append(put(SLOT[i], *word(3 if kind == 2 else 8), *word(5 if kind == 2 else 0), *word(0)))
        ops.append(put(SLOT[i] + NAME, *((0x4C, 0, 0x69, 0, 0x6E, 0, 0x6B, 0) if kind else (0, 0))))
    return ops


SAVES = [(0, (0, 0, 0)), (1, (0, 2, 0)), (2, (2, 1, 2)), (0, (2, 2, 2)), (1, (2, 0, 1))]
# The title at rest, a button pressed, the logo gone three calcs later.
PRESSED = T('wreal', 'put busy 0', 'to 2', 'wcalc 1', 'put trig 1', 'wcalc 1', 'put trig 0', 'wcalc 3', 'put logo 0 0 0')


@test('file_way_scene', sources=startup_run.SOURCES + ME)
def file_way_scene(c):
    """The scene from the title's button until the list stands still, every calc compared: with no file, one and three, hard mode
    open or not, and each file used last; then the list left alone, moved through both ways, and a file chosen by button and by
    finger, with the room behind going to its place."""
    cases = []
    for i, (last, kinds) in enumerate(SAVES):
        cases.append((BASE + SOUNDS + files(last, kinds, i & 1) + T('make', 'slot 28', 'put kind %x' % (3 if kinds[last] == 2 else 0), 'slot 60', 'put cur 1') + PRESSED + T('wcalc 32'), None))
    # down past the last, up past the first, both at once, and one chosen
    way = [o for m in (DOWN, DOWN, DOWN, UP, UP, UP, UP | DOWN, 0x20000, 0x10000, 0x200000, 0x100000, 0xCCFFFE) for o in (
        'wpad %x' % m, 'wcalc 1', 'wpad 0', 'wcalc 2')]
    for i, (last, kinds) in enumerate(SAVES[1:4]):
        go = MADE + SOUNDS + files(last, kinds, i & 1) + PRESSED + T('wcalc 18')
        cases.append((go + T(*way, 'wpad %x' % A, 'wcalc 1', 'wpad 0', 'wcalc 20'), 'notported@459af0'))
        cases.append((go + T('fin %x 8 0' % i, 'wcalc 2', 'fin %x 10 0' % i, 'wcalc 2'), 'notported@459af0'))
    # the room behind once a file is chosen: the one shown, another, that one again; while the world is on its way; and while
    # the room is
    go = MADE + files(1, (0, 2, 2)) + T('wreal', 'put busy 0', 'to 4', 'slot 64', 'rto 1')
    cases.append((go + T(*[o for f, busy, room in ((-1, 0, 1), (1, 0, 1), (2, 1, 1), (2, 0, 2), (2, 0, 1), (2, 0, 1), (0, 0, 1), (-1, 0, 1)) for o in (
        'wset 214 %x' % (f & 0xFFFFFFFF), 'put busy %x' % busy, 'rto %x' % room, 'exec 4')]), None))
    # the title's music gives way once it has played long enough, unless the scene is on its way out; other music doesn't
    go = MADE + T('wreal', 'put busy 0', 'to 4', 'exec 4') + ['smove 0 0', 'sm3h 0 6']
    music = lambda name: T('wmusic ' + text(name))   # where it is in it, and what each machine plays
    late = ['sid BGM_SELECT 9', 'spos 927bf'] + T('exec 4') + music('BGM_TITLE') + ['spos 927c0'] + T('put step 5', 'exec 4', 'put step 4') + music('BGM_TITLE')
    cases.append((go + late + T('put step 6', 'exec 4') + music('BGM_TITLE') + T('put step 1', 'exec 4', 'exec 4', 'wcalc 2') + music('BGM_SELECT'), None))
    cases.append((go + ['spos 927c0', 'sm3h 0 7'] + T('exec 4') + music('BGM_TITLE'), None))
    cases += [(go + T(*ops), at) for ops, at in (
        (('put step 2', 'exec 4'), 'notported@29d004'), (('put step 3', 'exec 4'), 'notported@29d020'), (('put step 4', 'exec 4'), 'notported@29d038'), (('put step 0', 'put lose 3', 'exec 4'), 'fault@12c740'),
        (('exec 4', 'wset 214 1', 'wstate 0 8', 'exec 4'), 'notported@29cd88'),
        (('exec 4', 'put here 0', 'exec 4'), 'fault@29cf3c'), (('put lose 3', 'exec 4'), 'fault@576158'),
        (('wlose 9', 'exec 4'), 'fault@540a84'), (('exec 4', 'wset 214 1', 'put slot 0', 'rto 1', 'put lose 9', 'exec 4'), 'fault@54d224'))]
    run(c, 'file_way_scene', cases, functions=[(0x29CC88, 0x29CD4C - 0x29CC88), (0x29CD60, 0x28), (0x29CF34, 0x29D004 - 0x29CF34)])


LABELS = ['HeadLineText_%02d' % i for i in range(11)] + ['HeadLineText_1', '']
SAGES = (0x2DA, 0x27D, 0x291, 0x22D, 0x219, 0x241, 0x255, 0x269)


def emblems(i, *v):
    return [put(SLOT[i] + 0xC8 + 0x18, *v)]


@test('file_way_list', sources=startup_run.SOURCES + ME)
def file_way_list(c):
    """The list by itself, no scene behind it, every frame compared: coming in with the file used last there or not and with a
    text or its box missing; standing still, by every button and finger; the headline fading over from each state of its own, with
    the copy's numbers; a file opening with every sage and emblem there or not; its draw with the window over the headline
    everywhere it can be; and each thing it stops at."""
    alone = ALONE_MADE + SOUNDS
    come = T('wslot 24', 'wsteps 1')
    cases = [(alone + [put(COMMON + 4, *word(v))] + come, None) for v in (0, 3, -1)]
    cases += [(alone + T(*ops) + come, None) for ops in (('wlose 1',), ('wlose 2',), ('wlose 3',), ('wlabel ' + text('T_FileFull_00'),),
                                                         ('wlabel ' + text('T_Delete_00'), 'wlabel ' + text('HeadLineText_00')))]
    # shown a second time, its buttons under it already and itself among the open menus; and with its files on their way out
    cases.append((IN + T('wslot 24', 'wsteps 2', 'fcall 1 34', 'wslot 24', 'wsteps 2'), None))
    # standing still: a finger on each file, slid off, let go; with a button at the same time; buttons not listened to
    cases.append((IN + T(*[o for i in range(3) for o in ('fin %x 8 0' % i, *button(DOWN), 'fin %x 20 0' % i, *button(DOWN), 'fin %x 0 0' % i)],
                         'fin 0 28 0', 'fin 1 8 0', 'wsteps 1', 'fin 0 0 0', 'fin 1 0 0', *button(DOWN), 'fin 2 28 0', *button(UP)), None))
    cases += [(IN + T('fin %x %x 0' % (i, f), 'wsteps 3'), 'notported@459af0') for i, f in ((0, 0x10), (1, 0x18), (2, 0x30))]
    cases += [(IN + T(*[o for _ in range(n) for o in button(DOWN)], *button(A, 20)), 'notported@459af0') for n in (0, 1, 2)]
    # Wait begun again with a file chosen before, from each place of the files; and with none
    cases.append((IN + T(*[o for f in (-1, 0, 1, 2) for s, x in ((3, 3), (0, 0), (4, 0), (0, 1)) for o in (
        'wset 214 %x' % (f & 0xFFFFFFFF), 'wset 224 0', 'wset 234 1', *['wfile %x %x %x' % (i, s, x) for i in range(3)], 'wenter 0 0')]), None))
    # Wait left, for each file chosen and none, from each place of the files, the frame there or not
    cases.append((IN + T(*[o for f in (-1, 0, 1, 2) for s, x in ((3, 3), (3, 4), (1, 1), (0, 0), (4, 4)) for o in (
        'wset 214 %x' % (f & 0xFFFFFFFF), *['wfile %x %x %x' % (i, s, x) for i in range(3)], 'put state 5 %x %x' % (s, x), 'wleave')]), None))
    # the light of the file chosen: on already, still coming on, or the button in another state
    cases.append((IN + T('wset 214 2', 'wto 0 1', 'wexec 0 1', 'fto 2 0', 'wexec 0 1', 'wset 214 7', 'wenter 0 1', 'wexec 0 1'), None))
    # what a state is let go into from no state or another; the cursor to a file that is not waiting; loggers with nothing to tell
    cases.append((IN + T(*[o for s in (0xFF, 5) for o in ('wstate 0 %x' % s, 'fin 1 10 0', 'wexec 0 0', 'fin 1 0 0', 'fto 1 0')], 'fto 1 1', 'wmove 1', 'fto 1 0',
                         'wmove 1', 'wstate 0 0', *button(UP), *button(UP), 'wquiet 0', 'wquiet 1', 'wsteps 2', 'fin 1 10 0', 'wsteps 1'), 'notported@10beb4'))
    # the headline: each message, one that is not there; begun from each of its states, and one from none
    cases.append((IN + T(*[o for i, l in enumerate(LABELS) for o in ('whead ' + text(l), 'wset 214 %x' % (i % 3), 'wset 230 %x' % (i * 5 % 3), 'wto 1 1',
                                                                     'wsteps %x' % (30 if i in (0, 4) else 11))]), None))
    cases.append((IN + T('whead 0', 'wset 214 2', 'wenter 1 2', 'wlose 1', 'whead ' + text('HeadLineText_04'), 'wto 1 1', 'wsteps 14'), None))
    cases.append((IN + T(*[o for s in (0, 1, 2, 0xFF) for o in ('wset 214 0', 'wstate 1 %x' % s, 'wenter 0 2')], 'wexec 0 8', 'wexec 1 0', 'wenter 1 0'),
                  None))
    # a file opening: empty, named, played; each sage alone, all, none; each emblem alone, all, and with a sage
    for i, hard in ((0, 0), (1, 1)):
        ops = []
        for kind in (0, 1, 2):
            ops += files(i, [kind] * 3, hard) + T('wset 214 %x' % i, 'wenter 0 2')
            for on in [(s,) for s in SAGES] + [SAGES, ()]:
                ops += T(*['wflag %x %x 1' % (i, s) for s in on], 'wenter 0 2', *['wflag %x %x 0' % (i, s) for s in on])
            for v in ((1, 0, 0), (0, 0xFF, 0), (0, 0, 1), (1, 1, 1), (0, 0, 0)):
                ops += emblems(i, *v) + T('wenter 0 2')
            ops += T('wflag %x 27d 1' % i) + emblems(i, 1, 1, 1) + T('wenter 0 2', 'wflag %x 27d 0' % i)
        cases.append((IN + ops, None))
    cases.append((IN + files(1, (0, 0, 0), 1) + T(*[o for s in (0, 1, 2, 0xFF) for o in ('wset 214 1', 'wstate 1 %x' % s, 'wenter 0 2')]), None))
    # an empty file with a first or a second byte of a name only, and a name without its first byte
    cases.append((IN + [o for n in ((1, 0), (0, 1)) for o in files(2, (0, 0, 0), 1) + [put(SLOT[2] + NAME, *n)] + T('wset 214 2', 'wenter 0 2')], None))
    cases += [(IN + [put(HARD, h)] + T('wset 214 %x' % f, 'wenter 0 2'), 'ours@54d224') for h, f in ((1, 3), (0, 3))]
    # drawn as the frame draws it: the window everywhere, seen or not
    sizes = (0, 0x3F800000, 0x43200000, 0x43200001, 0x43A00000, 0x43A00001, 0xC3200000, 0x42F00000, 0x42F00001, 0x43700000, 0x43700001, 0x7FC00000)
    shift = lambda group: IN + T('wdraw r', *[o for x, y, b, a in group for o in ('wwindow %x %x %x %x' % (x, y, b, a), 'wdraw r 1')])
    cases.append((IN + T('wdraw r', 'wsteps 14', 'wdraw r', 'fcall 1 34', 'wdraw r'), None))
    cases += [(shift(group), None) for group in (
        [(x, 0x41200000, b, 0xFF) for x in sizes for b in (0, 1, 2)], [(0x42C80000, y, b, 0xFF) for y in sizes for b in (0, 4, 8)],
        [(0, 0x43A00000, 2, a) for a in (0, 1)])]
    cases += [(IN + T(*ops, 'wdraw o'), None) for ops in ((), ('wlose 7',), ('wlose 8',))]
    cases += [(IN + T('wlose %x' % k, 'wdraw'), None) for k in (7, 8, 0xA, 0xB)] + [(IN + T('wdraw r', 'wlose f', 'wdraw r 1'), None)]
    # what it goes through null
    cases += [(IN + T(*ops), at) for ops, at in (
        (('put lose 9', 'wslot 24'), 'fault@456e2c'), (('wlose 6', 'wdraw'), 'fault@5229cc'), (('wlose 0', 'wslot 24'), 'fault@166c00'), (('wlose 5', 'wslot 24'), 'fault@5826dc'),
        (('wlose c', 'wmove 0'), 'fault@532c78'), (('wlose d', 'wmove 0'), 'fault@532c78'), (('wlose e', 'wmove 0'), 'fault@450178'),
        (('wlose 0', 'wenter 0 0'), 'fault@166c00'), (('put lose 1', 'wsteps 1'), 'fault@45b934'), (('wlose e', 'wleave'), 'fault@2dfb38'),
        (('put lose 9', 'wenter 0 2'), 'fault@45ab58'), (('wstate 0 ff', 'wslot 28'), 'notported@459cd0'),
        (('wunanswer 0', 'wenter 1 2'), 'notported@1788ec'))]
    run(c, 'file_way_list', cases, functions=FUNCTIONS, waive=LIST_WAIVE)


@test('file_way_parts', sources=startup_run.SOURCES + ME)
def file_way_parts(c):
    """What the list and the states after it are made of, each called by itself: a button chosen with the console's buttons, the
    ones pressed noticed, all sent out, their waiting stopped; the frame, the guide and the file select's screens called and sent
    away from every place; the file taken; a screen brought back; an animation's frame read and set; the open menus; and a file named."""
    places = [(s, x) for s in range(5) for x in range(5)]
    cases = [(IN + T(*[o for s, x in places for n in (2, 4, 5, 3) for o in ('put state %x %x %x' % (n, s, x),)
                       for o in (o, *(('wcall 4',) if n in (2, 4) else ('wcall 5', o, 'wcall 6') if n == 5 else
                                      ('wcall 7', o, 'wcall 8', o, 'wcall 9', o, 'wcall a')))]), None)]
    cases.append((IN + T('wlose 4', 'wcall 7', 'wcall 8', 'wcall 9', 'wcall a'), None))
    cases.append((IN + T(*['wback %x %x %x' % (n, s, x) for n in (0, 3) for s, x in places]), None))
    # the button under the cursor lit up: each, one past them, none; in Wait, and not
    cases.append((IN + T(*[o for s in (0, 5) for b in (-1, 0, 1, 2, 3, 4, 5, 6, 7, 8) for o in (
        'wstate 0 %x' % s, 'wset 210 %x' % (b & 0xFFFFFFFF), 'wset 224 1', 'wtake 1 1', 'wcall 1')]), None))
    # noticed: each in each of its states or marked, two at once, none with the guide there or not and the buttons kept from being heard
    quiet = [o for k in range(8) for o in ('cto %x 0' % k, 'cbyte %x a8 0' % k)]
    cases.append((IN + T(*quiet, *[o for k in range(8) for s in (0, 1, 2) for m in (0, 1) for o in (
        'cto %x %x' % (k, s), 'cbyte %x a8 %x' % (k, m), 'wset 224 1', 'wcall 0', 'cto %x 0' % k, 'cbyte %x a8 0' % k)],
        'cto 6 1', 'cto 7 1', 'cto 0 1', 'wcall 0', 'cto 6 0', 'wcall 0', 'cto 7 0', 'wcall 0', 'cto 0 0',
        *[o for kept in (0, 1) for s in (0, 3) for o in ('wset 218 %x' % kept, 'wset 224 0', 'put state 3 %x %x' % (s, s), 'wcall 0')],
        'wlose 4', 'wset 218 0', 'wset 224 0', 'wcall 0'), None))
    cases.append((IN + T(*[o for s, x in places for o in (*['wnode %x %x %x' % (k, s, x) for k in range(8)], 'wcall 2')]), None))
    cases.append((IN + T(*[o for k in range(8) for on, how in ((1, ''), (0, ''), (1, 'n')) for o in (
        'wwait %x %x %s' % (k, on, how), 'wcall 3', 'wcall 3')]), None))
    # the file taken: in End alone, once start's animation is over
    cases.append((IN + T('wset 214 2', *[o for s in (0, 7, 8, 9) for p in (0, 1) for o in ('wstate 0 %x' % s, 'wplays %x' % p, 'wcall b', 'wcall c')]), None))
    floats = (0, 0x80000000, 0x3F7FFFFF, 0x3F800000, 0x40FFFFFF, 0x41000000, 0xBF800000, 0xC0200000, 0x4F000000, 0xCF000000, 0x7F800000, 0x7FC00000, 1)
    cases.append((IN + T(*['wframe %x %x' % (i, f) for i in (0, 0xC) for f in floats], 'wframe ffff 0', 'wframe 10000 0', 'wframe 40 41000000',
                         *['wplace %x %x' % (i, f) for i in (0, 0xC, 0x40, 0xFFFF, 0x10000) for f in (0, 8, 0xFFFFFFFF, 0x7FFFFFFF, 0x1000001)]), None))
    cases.append((IN + T(*[o for n in (0, 1, 2, 3, 0x1F, 0x20) for o in (
        'wmenus %x' % n, 'wpush 0', 'wtop 0', 'wpush 0', 'wpush 8', 'wtop 8', 'wtop 0', 'wtop 9f', 'wpush 1', 'wpush 8', 'wpush 0', 'wtop 1')],
        'wmenus 0', 'wtop 9f', 'wtop 0', 'wpush 9f', 'wtop 9f', 'wmenus 0', *['wtake %x %x' % (a, v) for a in (0, 1) for v in (0, 1)]), None))
    names = [text('')] + ['%s' % s.encode('utf-16-le').hex() for s in ('A', 'Abcdefghi', 'Abcdefghij', 'Abcdefghijk', '\u3042\u30a2')]
    cases.append((IN + T(*[o for i, n in enumerate(names[1:]) for o in ('wname %x %s' % (i % 3, n), 'wname %x %s' % (i % 3, names[-1]))],
                         *['wnamed 1 %x %s' % (n, names[4]) for n in (0, 1, 9, 10, 11, 0xFFFFFFFF)], 'wnamed 1 5'), None))
    cases.append((IN + T('wname 0 ' + names[1], 'wempty 0', 'wlong 0 10000', 'wlong 0 10003', 'wlong 0 40000', 'wlong 0 40001', 'wlong 0 40002'), None))
    cases += [(IN + T(*ops), at) for ops, at in (
        (('wname 0',), 'fault@2939f8'), (('wname 3 ' + names[1],), 'ours@320da8'), (('wlose 0', 'wstate 0 5', 'wcall 1'), 'fault@166c00'),
        (('wlose e', 'wcall 0'), 'fault@547454'), (('wunanswer 1', 'cto 6 1', 'wcall 0'), 'notported@4576cc'))]
    run(c, 'file_way_parts', cases, functions=OWN, waive=WAIVE)
