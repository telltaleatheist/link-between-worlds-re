"""A file of the file select copied to another slot (docs/file-select.md, "Copy"), against the original in Unicorn ('rtitle',
tests/objects/startup_file_way.py), on the player's own layouts and messages and on saves the tests make up. What has no port
(the name on a file's button, what the button shows of its file, the keyboard) is answered on both sides alike. What the save
archive is left with is compared by the boot's harness, over an archive of the tests' own (startup_save_copy)."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_delete import SOUNDS, ids, pad, rand, ready, stay, to  # noqa: E402,F401
from test_file_open import calcs, finger, part_of  # noqa: E402
from test_file_select import MADE, SLOT, put  # noqa: E402
from test_file_way import DOWN, IN, PRESSED, UP, A, files, run  # noqa: E402
from test_startup import _COMMON, _MEDIA, _NF, _S0, _S1, _S2, _ran, _w, WHOLE_START  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402

ME = ['tests/objects/startup_file_way.py', 'tests/objects/file_way_ops.h', 'tests/differential/test_file_select.py',
      'tests/differential/test_file_way.py', 'tests/differential/test_file_open.py', 'tests/differential/test_file_delete.py',
      'tests/differential/test_file_copy.py']
B, LEFT, RIGHT = 2, 0x440000, 0x880000
(CNT, FULL_START, FULL, FULL_END, CHOICE_START, CHOICE, CHOICE_DECIDED, START, WAIT, DECIDE, COPYING, FINISH, END,
 CANCEL) = (6,) + tuple(range(17, 30))
KEY_ON_COPY, COPY_DEST, SELECTED = 11, 13, 3
T = lambda *ops: [o if o.startswith('rzq ') else 'rtitle ' + o for o in ops]


def pattern():
    """Each slot's three parts, the bytes after them and the dirty words with bytes of their own, so that every byte a copy
    takes or leaves shows."""
    ops = []
    for i, slot in enumerate(SLOT):
        for at in (0x100, 0x6F0, 0xDF8, 0xE00, 0x13F8, 0x1400, 0x15F8, 0x1600):
            n = 4 if at == 0x1600 else 8
            ops.append(put(slot + at, *[(0x31 * (i + 1) + 7 * k + at // 8) & 0xFF for k in range(n)]))
    ops.append(put(0x9CC + 0x440C, 8, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0))
    return ops


def push(op, after):
    """A finger on a button for two steps of the interface and then let go."""
    return [op + ' 8 0', 'wsteps 2', op + ' 10 0', 'wsteps 1', op + ' 0 0', 'wsteps %x' % after]


def press(mask, after):
    return ['wpad %x' % mask, 'wsteps 1', 'wpad 0', 'wsteps %x' % after]


def kinds_with(f, empty):
    """The three files as files() takes them: `empty` of those other than f empty, the rest (and f) named or played."""
    kinds = [2, 1, 2]
    kinds[f] = 2
    for i in [i for i in range(3) if i != f][:len(empty)]:
        kinds[i] = 2
    for i in empty:
        kinds[i] = 0
    return tuple(kinds)


FUNCTIONS = [(a, n) for a, n in (
    (0x45A918, 0x45AAA8 - 0x45A918), (0x459A4C, 56), (0x459634, 52), (0x4570F0, 0x45719C - 0x4570F0), (0x45A324, 192), (0x458A3C, 0x458ABC - 0x458A3C), (0x45AEF0, 748),
    (0x45A538, 56), (0x459E48, 132), (0x457B90, 0x457F64 - 0x457B90), (0x45B400, 76), (0x45B33C, 72), (0x45972C, 800), (0x457594, 312),
    (0x459668, 52), (0x4571B0, 0x457334 - 0x4571B0), (0x459ECC, 136), (0x457F88, 56), (0x458AFC, 4), (0x456FD0, 56), (0x459F54, 256),
    (0x457FC0, 0x4580E8 - 0x457FC0), (0x458B00, 792), (0x457008, 120), (0x459CD0, 376), (0x457974, 540), (0x547404, 44))]
LOOP = 'the index is the loop\'s own, over the files, the choices or the buttons\' groups: always inside its table'
NO_EXIT = 'no state of the list, or of a file\'s button, has an exit handler or a virtual one (their constructors set the tables)'


def _never(*failed, held=(), runs=()):
    return [(a, 'failed') for a in failed] + [(a, 'held') for a in held] + [x for low, high in runs for x in _ran(low, high)]


WAIVE = (
    _w(LOOP, *_never(0x45AA24, 0x45AA48, 0x45B164, 0x45B188, 0x459E68, 0x457BC8, 0x457BE8, 0x457C38, 0x459928, 0x45994C, 0x4599B4, 0x4599E4,
                     0x458C0C, 0x458C24, 0x458C48, 0x458C84, 0x4579E4, 0x4579FC, 0x457A20, 0x457A54))
    + _w(NO_EXIT, *_never(0x457CDC, 0x457D2C, 0x457D80, 0x457DB0, 0x458CBC, 0x458D0C, 0x458D54, 0x458D84, 0x457A8C, 0x457ADC,
                          0x457B24, 0x457B54, held=(0x457C28, 0x458CAC, 0x457A7C),
                          runs=((0x457CE0, 0x457D10), (0x457D30, 0x457D70), (0x457D84, 0x457D9C), (0x457DB4, 0x457DBC),
                                (0x458CC0, 0x458CF0), (0x458D10, 0x458D44), (0x458D58, 0x458D70), (0x458D88, 0x458D90),
                                (0x457A90, 0x457AC0), (0x457AE0, 0x457B14), (0x457B28, 0x457B40), (0x457B58, 0x457B60)))))


def _scene_cases():
    """The scene, every calc compared: a file opened and copy chosen by button and by finger, with two, one and no other file
    empty; the place chosen by button and finger; the question answered both ways; the write refused until the save data can
    take it and its status waited for; OK; where the files' buttons hang and what the save data holds after, and the copy
    opened in its turn. {part: cases}."""
    go = lambda f, empty: (MADE + SOUNDS + files(f, kinds_with(f, empty)) + pattern() + ids(0x1111, 0x2222, 0x3333)
                           + T(rand(0x4444), 'wstreet') + PRESSED + T('wcalc 18'))
    opened = lambda f, how: T(*(calcs(A, 0x30) if how == 'key' else finger('fin %x' % f, 0x30)))
    copy = lambda how: T(*([*calcs(DOWN, 3), *calcs(A, 0x50)] if how == 'key' else finger('cin 1', 0x50)))
    written = lambda ok: T(ready(1, 1, 2), 'wcalc 8', 'wsaved', ready(), *ok, 'wcalc 30', 'wsaved', 'wcalc 8', ready(1, 1, 0),
                           'wcalc 50', 'wtree', *calcs(B, 4))
    after = T('wcalc 40', 'wsaved', 'wtree', *calcs(A, 0x40), *calcs(B, 0x40), 'wtree')
    parts = {p: [] for p in ('two_empty_buttons', 'two_empty_finger', 'one_empty_buttons', 'one_empty_finger', 'none_empty')}
    by = {'key': 'buttons', 'finger': 'finger'}
    # two empty: each place, by the buttons and by a finger
    for f, g, how in ((0, 1, 'key'), (0, 2, 'finger'), (1, 0, 'finger'), (1, 2, 'key'), (2, 0, 'key'), (2, 1, 'finger')):
        other = [i for i in range(3) if i not in (f, g)][0]
        empty = (g, other)
        start = 3 - max(empty) - f   # the place the cursor comes to: the one that is not the last found empty
        choose = (T(*([*calcs(DOWN, 3)] if g != start else []), *calcs(A, 0x60)) if how == 'key'
                  else T(*finger('fin %x' % g, 0x60)))
        ok = calcs(A, 0x10) if how == 'key' else finger('cin 0', 0x10)
        done = calcs(A, 0x50) if how == 'key' else finger('cin 0', 0x50)
        parts['two_empty_' + by[how]].append((go(f, empty) + opened(f, how) + copy(how) + choose + T('wtree') + written(ok) + T(*done) + after, None))
    # one empty: straight to the question
    for f, g, how in ((0, 1, 'finger'), (0, 2, 'key'), (1, 0, 'key'), (1, 2, 'finger'), (2, 0, 'finger'), (2, 1, 'key')):
        ok = calcs(A, 0x10) if how == 'key' else finger('cin 0', 0x10)
        done = calcs(A, 0x50) if how == 'key' else finger('cin 0', 0x50)
        parts['one_empty_' + by[how]].append((go(f, (g,)) + opened(f, how) + copy(how) + T('wtree') + written(ok) + T(*done) + after, None))
    # no empty one: OK, and the opened file again
    for f, how in ((0, 'key'), (1, 'finger'), (2, 'key')):
        done = calcs(A, 0x60) if how == 'key' else finger('cin 0', 0x60)
        parts['none_empty'].append((go(f, ()) + opened(f, how) + copy(how) + T(*calcs(B, 0x20), 'wtree', *done, 'wtree', 'wsaved', *calcs(B, 0x50)),
                                    None))
    # the status idle again while the copy still waits its thirty steps: the calc it goes on at
    parts['none_empty'].append((go(0, (1,)) + opened(0, 'key') + copy('key') + T(ready(), *calcs(A, 0x18), 'wsaved', ready(1, 1, 0), 'wcalc 40',
                                                                                  'wsaved', 'wtree'), None))
    return parts


def _register_scene(part):
    name = 'file_copy_scene_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def scene_part(c):
        run(c, name, _scene_cases()[part], functions=[])


for _part in ('two_empty_buttons', 'two_empty_finger', 'one_empty_buttons', 'one_empty_finger', 'none_empty'):
    _register_scene(_part)


FLOW_PARTS = ('two_empty_first', 'two_empty_second', 'two_empty_third', 'one_empty_first', 'one_empty_second', 'one_empty_third',
              'cursor', 'write')
NTH = ('first', 'second', 'third')   # the file copied


def _flow_cases():
    """The list alone, every step compared: left at each step that can be left, by B, by the back button under a finger and by
    the cursor and A, and then copied all the same; B pressed where nothing hears it; a finger slid off a place; the write
    refused until the save data can take it. {part: cases}."""
    go = lambda f, empty: IN + SOUNDS[-9:] + T('wstreet') + files(f, kinds_with(f, empty)) + pattern() + T(
        'fto %x 3' % f, *to(f, CNT), 'wsteps 40')
    copy = T(*push('cin 1', 0x50))
    ways = lambda back_way: (T(*press(B, 0x60)), T(*push('cin 7', 0x60)), T(*back_way, *press(A, 0x60)))
    parts = {p: [] for p in FLOW_PARTS}
    # where to: left three ways, then chosen after all
    for f, empty in ((0, (1, 2)), (1, (0, 2)), (2, (0, 1))):
        to_back = [*press(DOWN, 3), *press(DOWN, 3)]
        for n, leave in enumerate(ways(to_back)):
            parts['two_empty_' + NTH[f]].append((go(f, empty) + copy + T('wtree') + leave + T('wtree', 'wsaved') + copy
                                                 + T(*push('fin %x' % empty[n % 2], 0x60), 'wtree'), None))
        # are you sure, after a place was chosen: left three ways, then the other place
        for n, leave in enumerate(ways(press(RIGHT, 3))):
            parts['two_empty_' + NTH[f]].append((go(f, empty) + copy + T(*push('fin %x' % empty[n % 2], 0x60)) + leave + T('wtree', 'wsaved') + copy
                                                 + T(*press(A, 0x60), 'wtree', *press(A, 0x60), 'wtree'), None))
    # the same with one empty file, where the question is the first thing
    for f, g in ((0, 1), (0, 2), (1, 0), (1, 2), (2, 0), (2, 1)):
        for leave in ways(press(LEFT, 3))[:: 1 if f == 0 else 2]:
            parts['one_empty_' + NTH[f]].append((go(f, (g,)) + copy + T('wtree') + leave + T('wtree', 'wsaved') + copy + T('wtree'), None))
    # the cursor: up and down from every place, left and right at the question, a finger slid off, B and A while things move
    for f, empty in ((0, (1, 2)), (1, (0, 2)), (2, (0, 1))):
        moves = [o for m in (DOWN, DOWN, DOWN, DOWN, UP, UP, UP, UP, UP | DOWN, 0x20000, 0x10000, 0x200000, 0x100000, A | B)
                 for o in press(m, 3)]
        slid = [o for i in empty for o in ('fin %x 8 0' % i, 'wsteps 2', 'fin %x 20 0' % i, 'wsteps 1', 'fin %x 0 0' % i, 'wsteps 2')]
        parts['cursor'].append((go(f, empty) + copy + T(*moves, *slid, *press(DOWN, 3)), None))
        parts['cursor'].append((go(f, empty) + T(*push('cin 1', 2), *press(B, 2), *press(A, 2), 'wsteps 40', *press(A, 2), *press(B, 2),
                                       'wsteps 4', *press(B, 4), 'wsteps 60'), None))
    moves = [o for m in (LEFT, LEFT, RIGHT, RIGHT, LEFT | RIGHT, 0x40000, 0x80000, UP, DOWN) for o in press(m, 3)]
    parts['cursor'].append((go(0, (1,)) + copy + T(*moves), None))
    # the copy asked for with the save data not ready, then taken; B while it is written and while OK is awaited
    for thread, read, status in ((0, 1, 1), (1, 0, 1), (1, 1, 2)):
        parts['write'].append((go(1, (2,)) + copy + T(ready(thread, read, status), *press(A, 0x40), 'wsaved', ready(), 'wsteps 1', 'wsaved',
                                             *press(B, 2), ready(1, 1, 9), 'wsteps 40', ready(1, 1, 1), 'wsteps 2', *press(B, 2),
                                             *press(A, 2), 'wsteps 60', *press(B, 4), *press(A, 0x50), 'wtree', 'wsaved'), None))
    # the status idle again at once: the copy still waits its thirty steps
    parts['write'].append((go(0, (1,)) + copy + T(ready(), *press(A, 2), *['wsteps 1', ready(1, 1, 0)] * 40), None))
    return parts


def _register_flow(part):
    name = 'file_copy_flow_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def flow_part(c):
        run(c, name, _flow_cases()[part], functions=[])


for _part in FLOW_PARTS:
    _register_flow(_part)


def _list_cases():
    """Each state of the copy by itself: its enter from each state of the headline and of the buttons, its frame with each
    button, finger and animation that it looks at, and each thing they stop at. (ops, stop) or (ops, stop, tag)."""
    go = IN + SOUNDS[-9:] + T('wstreet')
    quiet = [o for k in range(8) for o in ('cto %x 0' % k, 'cbyte %x 8c 0' % k, 'cbyte %x a8 0' % k)]
    places = ((0, 0), (0, 1), (1, 1), (3, 3), (4, 0))
    pairs = [(f, g) for f in range(3) for g in range(3) if f != g]
    at = lambda f, g, s, prev=CNT, n=1: ('wset 214 %x' % f, 'wset 230 %x' % g, 'wset 22c %x' % n, 'wstate 0 %x' % s, 'wprev %x' % prev)
    cases = []
    # the enters that leave the buttons' panes alone or bring them home, over and over
    for state in (FULL_START, FULL, FULL_END, CHOICE, CHOICE_DECIDED, WAIT, DECIDE, COPYING, FINISH, END, CANCEL):
        cases.append((go + T(*[o for k, (s, x) in enumerate(places) for f, g in pairs[k::2] for o in (
            *['wnode %x %x %x' % (b, s, x) for b in range(8)],
            *at(f, g, state, CNT, 1 + k % 2), 'wstate 1 %x' % (0, 1, 2, 0xFF, 0)[k], 'wset 210 %x' % k, 'wtake 0 1',
            'wenter 0 %x' % state, 'wsteps 2', 'wtree')]), None))
        # the same with the files' buttons in each place, which are then not stepped
        cases.append((go + T(*[o for s, x in places for f, g in pairs[::2] for o in (
            *['wfile %x %x %x' % (b, s, x) for b in range(3)], *at(f, g, state, CNT, 2), 'wenter 0 %x' % state, 'wtree')]), None))
    # the place settled after the question of two: it moves no button, whatever the two are
    cases.append((go + T(*[o for s, x in places for f in range(3) for g in range(3) for o in (
        *['wnode %x %x %x' % (b, s, x) for b in range(8)], *['wfile %x %x %x' % (b, s, x) for b in range(3)],
        *at(f, g, START, CHOICE), 'wenter 0 %x' % START, 'wtree')]), None))
    # those that move them, once each from the three files at rest
    for f, g in pairs:
        for state in (CHOICE_START, START):
            cases.append((go + T(*at(f, g, state), 'wenter 0 %x' % state, 'wsteps 3', 'wtree'), None))
            # and with the buttons in each place, not stepped
            for s, x in places:
                cases.append((go + T(*['wfile %x %x %x' % (b, s, x) for b in range(3)], *['wnode %x %x %x' % (b, x, s) for b in range(8)],
                                     *at(f, g, state), 'wenter 0 %x' % state, 'wtree'), None))
    # the animations waited for, each alone and all
    for state, anims in ((FULL_START, (0xF, 0x1C)), (FULL_END, (0xF, 0x1D)), (CHOICE_START, (0xB, 0xF))):
        cases.append((go + T(*at(0, 1, state), 'wenter 0 %x' % state, *[o for n in range(4) for o in (*at(0, 1, state), 'wplaying %x %x' % (anims[0], n & 1),
                                                             'wplaying %x %x' % (anims[1], n >> 1), 'wexec 0 %x' % state, 'wtree')]), None))
    cases.append((go + T(*at(0, 1, END), 'wenter 0 %x' % FINISH, 'wenter 0 %x' % END, *[o for n in range(32) for o in (
        *at(n % 3, (n + 1) % 3, END), *['wplaying %x %x' % (a, n >> i & 1) for i, a in enumerate((0xB, 0x10, 0x11, 0x12))],
        'fto %x %x' % ((n + 1) % 3, 0 if not n >> 4 & 1 else 7), 'wexec 0 %x' % END)]), None))
    cases.append((go + T(*at(0, 1, CANCEL), 'wenter 0 %x' % CANCEL, *[o for n in range(16) for f in (n % 3,) for o in (
        *at(f, (f + 1) % 3, CANCEL), 'wplaying b %x' % (n & 1), 'wplaying f %x' % (n >> 1 & 1),
        'fto %x %x' % (f, SELECTED if n >> 2 & 1 else 0), 'wexec 0 %x' % CANCEL, 'wtree')]), None))
    # the place's light: on once it is in that state and still
    cases.append((go + T(*[o for s in (0, KEY_ON_COPY, COPY_DEST) for playing in (0, 1) for g in range(3) for o in (
        *at((g + 1) % 3, g, CHOICE_DECIDED), 'fto %x %x' % (g, s), 'wfplaying %x 0 %x' % (g, playing), 'wexec 0 %x' % CHOICE_DECIDED)]), None))
    # moved up to the first place: of two, the file's state and the frame; of one, the animations and the frame
    frames = ((0, 0), (0, 1), (1, 1), (3, 3))
    cases.append((go + T(*at(0, 1, START, CHOICE), *[o for s in (COPY_DEST, KEY_ON_COPY) for x in frames for g in range(3) for o in (
        *at((g + 1) % 3, g, START, CHOICE), 'fto %x %x' % (g, s), 'wframeat %x %x' % x, 'wexec 0 %x' % START, 'wtree')]), None))
    cases.append((go + T(*[o for n in range(8) for x in frames for o in (
        *at(1, 0, START, CNT), 'wplaying f %x' % (n & 1), 'wplaying b %x' % (n >> 1 & 1), 'wfplaying 1 0 %x' % (n >> 2),
        'wframeat %x %x' % x, 'wexec 0 %x' % START, 'wtree')]), None))
    # OK with no place to copy to
    buttons = (0, A, B, A | B, DOWN, UP, 0x20000, 0x200000, 0x10000, 0x100000, UP | DOWN, LEFT, RIGHT, 0x40000, 0x400000, 0x80000,
               0x800000, 0xCCFFFC)
    cases.append((go + T(*to(0, FULL), *quiet, *[o for m in (0, A, B) for heard in (0, 1) for ok in (0, 1) for o in (
        *stay(0, FULL), 'wset 224 %x' % heard, 'wset 218 %x' % (1 - heard), 'cbyte 0 8c %x' % ok, 'wkey %x 0 0' % m,
        'wexec 0 %x' % FULL, *quiet)]), None))
    # are you sure: every button from both places of the cursor, and each of the two pressed
    cases.append((go + T(*to(1, WAIT), *quiet, *[o for m in buttons for b in (0, 7, 3, 0xFFFFFFFF) for heard in ((0, 1) if b == 0 else (1,))
                                                  for o in (*at(1, 0, WAIT), 'wset 210 %x' % b, 'wset 224 %x' % heard,
                                                            'wset 218 %x' % (1 - heard), 'wkey %x 0 0' % m, 'wexec 0 %x' % WAIT, *quiet)]), None))
    cases.append((go + T(*to(1, WAIT), *quiet, *[o for n in range(4) for heard in (0, 1) for o in (
        *at(1, 0, WAIT), 'cbyte 0 8c %x' % (n & 1), 'cbyte 7 8c %x' % (n >> 1), 'wset 224 %x' % heard, 'wset 218 %x' % (1 - heard),
        'wkey %x 0 0' % LEFT, 'wexec 0 %x' % WAIT, *quiet)]), None))
    # where to: every button from every place of the cursor, for each file copied
    for f in range(3):
        cases.append((go + T(*to(f, CHOICE), *quiet, *[o for m in buttons for b in (0, 1, 2, 7, 3, 0xFFFFFFFF) for o in (
            *at(f, (f + 1) % 3, CHOICE), 'wset 210 %x' % b, 'wset 224 1', 'wkey %x 0 0' % m, 'wexec 0 %x' % CHOICE, *quiet)]), None,
            'from_%d' % f))
    # what a finger does to each place, listened to or not, two at once, and back pressed
    flags = (0, 8, 0x10, 0x20, 0x18, 0x28, 0x30)
    cases.append((go + T(*to(0, CHOICE), *quiet, *[o for f in range(3) for x in flags for y in flags for heard in (0, 1) for o in (
        *at(f, (f + 1) % 3, CHOICE), 'wset 224 %x' % heard, 'wset 218 %x' % (1 - heard), 'wkey 0 0 0',
        'fin %x %x 0' % ((f + 1) % 3, x), 'fin %x %x 0' % ((f + 2) % 3, y), 'fin %x 10 0' % f, 'wexec 0 %x' % CHOICE)]), None))
    cases.append((go + T(*to(0, CHOICE), *quiet, *['fin %x 0 0' % i for i in range(3)], *[o for heard in (0, 1) for back in (0, 1) for o in (
        *at(0, 1, CHOICE), 'wset 224 %x' % heard, 'wset 218 %x' % (1 - heard), 'cbyte 7 8c %x' % back, 'wkey 0 0 0',
        'wexec 0 %x' % CHOICE, *quiet)]), None))
    # the copy asked for: the save data ready or not, each pair of files
    for f, g in pairs:
        cases.append((go + files(0, (2, 2, 2)) + pattern() + ids(1, 2, 3) + T(*[o for thread, read, status in (
            (0, 1, 1), (1, 0, 1), (1, 1, 2), (1, 1, 9), (1, 1, 0xFFFFFFFF), (1, 1, 0), (1, 1, 1)) for o in (
            *at(f, g, DECIDE), ready(thread, read, status), 'wexec 0 %x' % DECIDE, 'wsaved')]), None))
    # written: the status and the steps gone by
    cases.append((go + T(*[o for s in (0, 1, 2, 5, 7, 0xA, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF) for n in (
        0, 0x1D, 0x1E, 0x1F, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF) for o in (
        *at(0, 1, COPYING), ready(1, 1, s), 'wcount %x' % n, 'wexec 0 %x' % COPYING)]), None, 'written'))
    # OK once it is there: the menus taking input or not, OK pressed or chosen, the two animations
    cases.append((go + T(*to(0, FINISH), *[o for taking in (0, 1) for decided in (0, 1) for chosen in (0, 1) for moving in (0, 1)
                                           for appearing in (0, 1) for m in (0, A, B) for heard in (0, 1) for o in (
        *at(0, 1, FINISH), 'wset 224 %x' % heard, 'wset 218 %x' % (1 - heard), 'wtake %x %x' % (taking, taking),
        'cbyte 0 8c %x' % decided, 'cbyte 0 a8 %x' % chosen, 'wplaying 1e %x' % moving, 'wfplaying 1 0 %x' % appearing,
        'wkey %x 0 0' % m, 'wexec 0 %x' % FINISH, *quiet)]), None, 'ok'))
    # a number past the third for the file copied: the first one's button
    cases.append((go + T(*[o for s in (FINISH, FULL_END) for o in (*at(3, 1, s), 'wenter 0 %x' % s, 'wsteps 2', 'wtree')],
                         *at(3, 1, FULL_END), 'wplaying f 0', 'wplaying 1d 0', 'wexec 0 %x' % FULL_END, 'wtree'), None))
    # the headline in each of its states where the two files go to their places
    for state in (CHOICE_START, START):
        cases.append((go + T(*[o for h in (1, 2, 0xFF, 0) for o in (*at(0, 1, state), 'wstate 1 %x' % h, 'wenter 0 %x' % state, 'wsteps 2', 'wtree')]), None))
    # a list or a file's button with no state yet
    cases.append((go + T(*to(0, CHOICE), *quiet, *at(0, 1, CHOICE), 'wstate 0 ff', 'wset 224 1', 'fin 1 10 0', 'wexec 0 %x' % CHOICE, 'wtree'), None,
                  'unset'))
    for which in range(3):
        cases.append((go + T(*at(0, 1, END), 'wfstate %x ff' % which, 'wenter 0 %x' % END, 'wtree'), None))
        cases.append((go + T(*at(0, 1, CANCEL), 'fto 0 %x' % SELECTED, *(['wfstate %x ff' % which] if which else []), 'wplaying b 0', 'wplaying f 0',
                             'wexec 0 %x' % CANCEL, 'wtree'), None))
    # a button on its way out that has not left yet
    cases.append((go + T(*[o for n in ((3, 0), (3, 1)) for m in range(3) for o in (
        *at(m, (m + 1) % 3, CANCEL), *['wfile %x %x %x' % (b, n[0], n[1]) for b in range(3)], 'wenter 0 %x' % CANCEL, 'wtree')]), None))
    # no frame at all: the cursor's frame is then moved through null on the way in (0x0045018C)
    cases.append((go + T(*at(0, 1, START), 'wenter 0 %x' % START, 'wsteps 10', *at(0, 1, START), 'wlose 17', 'wplaying f 0', 'wplaying b 0',
                         'wfplaying 0 0 0', 'wexec 0 %x' % START), 'fault@45018c'))
    # both places asked about to leave, and each as it is: on its way out, or shown
    for n in ((3, 0), (1, 1)):
        for f, g in ((0, 0), (0, 1), (1, 2), (2, 0)):
            cases.append((go + T(*['wfile %x %x %x' % (b, n[0], n[1]) for b in range(3)], *at(f, g, CANCEL, CNT, 2),
                                 'wenter 0 %x' % CANCEL, 'wtree'), None))
    # a number past the third for either file, or for the other of the two: the first button stands for it
    past = {(0, 3, CHOICE_START): 'ours@45b07c', (0, 0, CHOICE_START): 'ours@45afc0', (0, 3, START): 'ours@459840'}
    for f, g in ((3, 0), (0, 3), (0, 0)):
        for verb, states in (('wenter', (FULL_START, FULL_END, CHOICE_START, CHOICE_DECIDED, START, DECIDE, FINISH, END, CANCEL)),
                             ('wexec', (FULL_END, CHOICE_DECIDED, START, FINISH, END, CANCEL))):
            for state in states:
                for prev in (CNT, CHOICE) if state == START else (CNT,):
                    stop = past.get((f, g, state)) if verb == 'wenter' and (state != START or prev == CNT) else None
                    cases.append((go + T(*at(f, g, state, prev), 'wplaying f 0', 'wplaying b 0', 'wplaying 1d 0', '%s 0 %x' % (verb, state),
                                         *([] if stop else ['wtree'])), stop))
        # the same with the files' buttons away, and where ones that have gone come in again
        for state in (CHOICE_START, START, CANCEL):
            for s, x in ((0, 0), (1, 1)):
                stop = past.get((f, g, state))
                cases.append((go + T(*['wfile %x %x %x' % (b, s, x) for b in range(3)], *at(f, g, state), 'wenter 0 %x' % state,
                                     *([] if stop else ['wtree'])), stop))
    # numbers far past the third that still name a pane (the table's index is times eight, and wraps): the other of the
    # two is then one of the three, and the number copied to stands for the first button, still away
    cases.append((go + T(*['wfile %x 0 0' % b for b in range(3)], *at(0xE0000002, 0x20000000, CHOICE_START), 'wenter 0 %x' % CHOICE_START),
                  'ours@45b07c'))
    # ... and in each frame's handler that asks more of such a number's button
    cases.append((go + T(*at(0, 3, START, CHOICE), 'wfstate 0 %x' % COPY_DEST, 'wframeat 0 0', 'wexec 0 %x' % START, 'wtree'), None))
    cases.append((go + T(*at(0, 3, FINISH), 'wtake 0 0', 'cbyte 0 8c 0', 'cbyte 0 a8 0', 'wplaying 1e 0', 'wfplaying 0 0 0', 'wkey 0 0 0',
                         'wexec 0 %x' % FINISH, 'wtree'), None, 'ok'))
    # what they stop at
    stops = [((*at(0, 1, FULL_START), 'wlose 10', 'wenter 0 11'), 'fault@45a9ec'), (('wlose c', 'wenter 0 11'), 'fault@45aa04'),
             (('wlose d', 'wenter 0 11'), 'fault@45aa2c'), (('wlose 13', 'wenter 0 11'), 'fault@45aa2c'),
             (('wlose 0', 'wenter 0 12'), 'fault@166c00'), (('wlose 0', 'wenter 0 18'), 'fault@166c00'),
             (('wlose e', 'wenter 0 13'), 'fault@2dfb38'), (('wlose e', 'wenter 0 19'), 'fault@2dfb38'),
             (('wlose e', 'wenter 0 16'), 'fault@2dfb38'),
             ((*at(0, 1, CHOICE_START), 'wlose 10', 'wenter 0 14'), 'fault@45b144'),
             ((*at(0, 1, CHOICE_START), 'wlose d', 'wenter 0 14'), 'fault@45b16c'),
             ((*at(0, 1, CHOICE_START), 'wlose 14', 'wenter 0 14'), 'fault@112364'),
             ((*at(0, 1, CHOICE_START), 'wlose 15', 'wenter 0 14'), 'fault@112364'),
             ((*at(0, 1, START), 'wlose 14', 'wenter 0 17'), 'fault@112364'),
             ((*at(0, 1, START), 'wlose 10', 'wenter 0 17'), 'fault@459908'),
             ((*at(0, 1, START), 'wlose d', 'wenter 0 17'), 'fault@459930'),
             ((*at(0, 1, START, CHOICE), 'wlose 13', 'wenter 0 17'), 'fault@459a00'),
             ((*at(0, 1, START, CHOICE), 'fto 1 d', 'wframeat 0 0', 'wlose e', 'wexec 0 17'), 'fault@547404'),
             ((*at(2, 1, START, CHOICE), 'fto 1 d', 'wframeat 0 0', 'wlose 16', 'wexec 0 17'), 'fault@111f04'),
             ((*at(0, 1, END), 'wlose 16', 'wenter 0 1c'), 'fault@111f04'),
             ((*at(0, 1, CANCEL), 'fto 0 3', 'wplaying b 0', 'wplaying f 0', 'wlose 16', 'wexec 0 1d'), 'fault@111f04'),
             ((*at(0, 1, CHOICE), 'wlose 0', 'wenter 0 15'), 'fault@166c00'),
             (('wlose 0', *at(0, 1, FINISH), 'wexec 0 1b'), 'fault@457fd4'),
             ((*at(0, 1, FINISH), 'wtake 0 0', 'wlose 13', 'wexec 0 1b'), 'fault@457fe4'),
             (('put lose 1', *at(0, 1, FULL), 'wset 224 1', 'wexec 0 12'), 'fault@45712c'),
             (('put lose 1', *at(0, 1, WAIT), 'wset 224 1', 'wexec 0 18'), 'fault@4571ec'),
             (('put lose 1', *at(0, 1, CHOICE), 'fin 1 0 0', 'fin 2 0 0', 'wset 224 1', 'wexec 0 15'), 'fault@457c84'),
             (('put lose 1', *at(0, 1, FINISH), 'wtake 1 1', 'wexec 0 1b'), 'fault@458074'),
             (('put lose 9', *at(0, 1, DECIDE), 'wexec 0 19'), 'fault@4c37a0'),
             (('put lose 9', *at(0, 1, COPYING), 'wexec 0 1a'), 'fault@456fd8')]
    cases += [(go + T(*ops), where) for ops, where in stops]
    return cases


# file_copy_list in parts (part_of), by the copy's states. The choice of a place with every button and cursor is a case per file
# copied, of which the third goes with the fingers'; OK has two cases of its own.
LIST_PARTS = {
    'full': ((FULL_START, FULL, FULL_END, CHOICE_DECIDED), (), (), (0x45A918, 0x459A4C, 0x459634, 0x4570F0, 0x45A324, 0x458A3C, 0x45B400, 0x45B33C)),
    'choice_start': ((CHOICE_START,), (), (), (0x45AEF0, 0x45A538, 0x459E48)),
    'choice': ((CHOICE,), ('from_2',), (), (0x459E48, 0x457B90, 0x45B400)),
    'choice_first': ((), ('from_0',), (), (0x459E48, 0x45B400)),
    'choice_second': ((), ('from_1',), (), (0x459E48, 0x45B400)),
    'start': ((START,), (), ('unset',), (0x459E48, 0x45972C, 0x457594, 0x459668, 0x547404)),
    'sure': ((WAIT,), (), (), (0x459668, 0x4571B0)),
    'write': ((DECIDE, COPYING), (), (), (0x459ECC, 0x457F88, 0x458AFC, 0x456FD0)),
    'finish': ((FINISH, END), (), ('written',), (0x456FD0, 0x459F54, 0x458B00, 0x457008)),
    'ok': ((), ('ok',), (), (0x457FC0,)),
    'cancel': ((CANCEL,), (), (), (0x459CD0, 0x457974)),
}


def _register_list(part):
    name = 'file_copy_list_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def list_part(c):
        cases, functions = part_of(c, name, _list_cases(), FUNCTIONS, LIST_PARTS, part)
        run(c, name, cases, functions=functions, waive=WAIVE)


for _part in LIST_PARTS:
    _register_list(_part)


@test('file_copy_parts', sources=startup_run.SOURCES + ME)
def file_copy_parts(c):
    """A file copied in the save data (0x004C3798, 0x002937C4) by itself, every byte of the three slots, the common part and
    the words compared: each pair of slots, a slot over itself, the slot copied to marked as never written by the game or not,
    the save data not ready, and the slots past the third."""
    go = IN + files(0, (2, 0, 2)) + pattern() + T('wstreet')
    cases = []
    for t in range(3):
        for f in range(3):
            cases.append((go + T(ready(), 'wcopy %x %x' % (t, f), 'wsaved'), None))
    for mark in (0, 1, 0xFF):
        cases.append((go + [put(SLOT[1] + 0x1600, mark), put(SLOT[0] + 0x1600, mark ^ 1)] + T(ready(), 'wcopy 1 0', ready(), 'wcopy 0 1'), None))
    cases.append((go + T(*[o for thread, read, status in ((0, 1, 1), (1, 0, 1), (1, 1, 2), (1, 1, 7), (1, 1, 0xFFFFFFFF), (0, 0, 0), (1, 1, 0))
                           for o in (ready(thread, read, status), 'wcopy 1 0')]), None))
    cases += [(go + T(ready(), 'wcopy %x %x' % (t, f)), where) for t, f, where in (
        (0, 3, 'ours@2937fc'), (3, 3, 'ours@4c3808'))]
    run(c, 'file_copy_parts', cases, functions=[(0x4C3798, 140), (0x2937C4, 120)], waive=())


@test('startup_save_copy', sources=startup_run.SOURCES + ME)
def save_copy(c):
    """A file copied and the save written (0x004C3798, the status step 0x004C4110, the Save thread's write), over the tests'
    archive (tests/objects/save_fs_script.py): every call of the archive in order, every write's bytes, the save data after each
    step, and the files read back. Each pair of slots, and the write failing each way the original looks at."""
    q = lambda ops: ['rzq ' + o if o.startswith('b') else o for o in ops]
    start = WHOLE_START + q(['bsfill', 'rtask 80000']) + ['rzinit']
    made = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000', 'bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12,
            'bsv 3', 'bsleep 100000', 'bsopen 0', 'bsput 9b9 1', 'bsput 9bc 0 0 0 0', 'bsput 9c0 1 0 0 0', 'bsput 9c4 0']
    write = ['bsstep', 'bsleep 100000', 'bsstep', 'bsstep']
    back = ['bsv 3', 'bsleep 100000']
    # what each file holds after the write, the bytes no write reaches included
    sums = ['bfsum %s 0 1604' % p for p in (_S0, _S1, _S2)] + ['bfsum %s 0 200' % _COMMON]
    done = lambda f, t, *faults: q(made + list(faults) + ['bcopyfile %x %x' % (f, t)] + write + sums + back)
    cases = [(NORMAL, start + done(f, t), None) for f in range(3) for t in range(3) if f != t]
    for (f, t), faults in (
            ((0, 1), ['bfs o ' + _NF]), ((0, 1), ['bfs o %s 0 %s' % (_NF, _NF)]), ((1, 0), ['bfs o 0 ' + _NF]),
            ((0, 2), ['bfs o ' + _NF, 'bfs n c8a04588']), ((0, 2), ['bfs o ' + _NF, 'bfs n c82044b4']), ((1, 0), ['bfs w ' + _MEDIA]),
            ((1, 0), ['bfs w 0 ' + _MEDIA]), ((2, 1), ['bfs c ' + _NF]), ((2, 1), ['bfs c c8804464']), ((1, 2), ['bfs O c8810bef']),
            ((1, 2), ['bfs O d8e007f7'])):
        cases.append((NORMAL, start + done(f, t, *faults), None))
    # the commit fatal
    cases.append((NORMAL, start + q(made + ['bfs c ' + _MEDIA, 'bcopyfile 0 1', 'bsstep', 'bsleep 100000']), 'fatal c8a044f0'))
    # asked again while the first is being written: refused
    cases.append((NORMAL, start + q(made + ['bcopyfile 0 1', 'bcopyfile 0 2', 'bsstep', 'bcopyfile 0 2', 'bsleep 100000', 'bsstep',
                                            'bcopyfile 0 2'] + write + back), None))
    startup_run.run(c, 'startup_save_copy', cases, start=start, functions=[])
