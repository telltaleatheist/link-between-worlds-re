"""A file picked in the file select's list: it opens, start and back answer, and a new one asks for its name (docs/file-select.md,
"From a picked file"), against the original in Unicorn ('rtitle', tests/objects/startup_file_way.py), on the player's own layouts
and messages. The keyboard and what writes a name on a file's button have no port: both sides are answered alike."""
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_select import MADE, T, text  # noqa: E402
from test_file_way import DOWN, HARD, IN, ME as WAY, PRESSED, SOUNDS, UP, A, files, put, run  # noqa: E402
from test_startup import _ran, _w  # noqa: E402

ME = WAY + ['tests/differential/test_file_open.py']
B, LEFT, RIGHT = 2, 0x440000, 0x880000
SOUNDS = SOUNDS + ['sid SE_S_%s %x' % (n, 0x14 + i) for i, n in enumerate(('GAME_START', 'BACK', 'FILE_COPY_DECIDE', 'FILE_DELETE_DECIDE', 'CHANGE_NAME_DECIDE'))]
NAME_BUTTON, START, BACK = 5, 6, 7
name = lambda s: s.encode('utf-16-le').hex()

OPEN = [(a, b - a) for a, b in (
    (0x457080, 0x4570D4), (0x4576CC, 0x457718), (0x457738, 0x457910), (0x45792C, 0x457974), (0x458694, 0x4589E8), (0x458E18, 0x45914C),
    (0x4596A0, 0x459728), (0x459AF0, 0x459BC4), (0x459BCC, 0x459CC4), (0x45A264, 0x45A31C), (0x45A3F4, 0x45A508))]
PARTS = [(a, b - a) for a, b in ((0x45B640, 0x45B848), (0x532B54, 0x532B94), (0x2937AC, 0x2937C0), (0x320D50, 0x320D74))]

OPEN_WAIVE = (
    _w('the function has compared the button with 6 by then', (0x457744, 'failed'), (0x4577BC, 'held'))
    + _w('its own byte read a second time, with nothing between that writes it but the name shown, which is given the file and the name only',
         (0x458F48, 'failed'), (0x458F9C, 'held'))
    + _w('the state begun by the call before (copy) is not ported and stops there',
         *_ran(0x458858, 0x458860), *_ran(0x45886C, 0x458874), *_ran(0x458880, 0x458888)))
PARTS_WAIVE = (
    _w('the compiler\'s check of an index against the array\'s own length, which the loop\'s bound keeps it under', *[(a, 'failed') for a in (
        0x45B65C, 0x45B680, 0x45B6B8, 0x45B6DC, 0x45B704, 0x45B7A4, 0x45B7F0)])
    + _w('the files are hidden for good by the first loop, and nothing the function does before the second brings one back',
         *[(a, 'failed') for a in (0x45B7B4, 0x45B7B8, 0x45B7BC)], *_ran(0x45B7C0, 0x45B7E8)))


def calcs(mask, after):
    """A button of the console pressed for one calc of the scene, then `after` more."""
    return ['wpad %x' % mask, 'wcalc 1', 'wpad 0', 'wcalc %x' % after]


def finger(op, after):
    """A finger on a button for two calcs and then let go."""
    return [op + ' 8 0', 'wcalc 2', op + ' 10 0', 'wcalc 1', op + ' 0 0', 'wcalc %x' % after]


_STATE = re.compile(r'rtitle (?:wenter|wexec|wto|wstate) 0 ([0-9a-f]+)$')


def state_of(ops):
    """The lowest state of the list that a case enters, runs or puts it in (None: none)."""
    states = [int(m.group(1), 16) for m in map(_STATE.match, ops) if m]
    return min(states) if states else None


def part_of(c, name, cases, functions, parts, part):
    """A test's cases and watched functions cut into parts that each count by themselves. `cases`: (ops, stop) or (ops, stop,
    tag). `parts`: {part: (states, own, also, covers)}. A case is of the part that owns its tag, else of the part with its
    state (state_of). `also`: tags of cases that are another part's and run here too, for a way only they go. `covers`:
    where the functions begin whose coverage this part's cases show. Gives (cases, functions) for startup_run.run; every case
    and every function is some part's."""
    owned = {tag for _, own, _, _ in parts.values() for tag in own}
    tags = [case[2] if len(case) > 2 else None for case in cases]
    owners = [[p for p, (states, own, _, _) in parts.items() if (tag in own if tag in owned else state_of(case[0]) in states)]
              for case, tag in zip(cases, tags)]
    c.check(all(len(o) == 1 for o in owners), '%s: each case is of one part: %s' % (name, [i for i, o in enumerate(owners) if len(o) != 1]))
    watched = {a for _, _, _, covers in parts.values() for a in covers}
    c.check(watched == {a for a, _ in functions}, '%s: each function watched is some part\'s' % name)
    _, _, also, covers = parts[part]
    return ([case[:2] for case, tag, o in zip(cases, tags, owners) if o == [part] or tag in also],
            [(a, n) for a, n in functions if a in covers])


@test('file_open_scene', sources=startup_run.SOURCES + ME)
def file_open_scene(c):
    """The scene from a file picked, every calc compared: a played, a named and an empty file, with hard mode open and not, opened
    by button and by finger, then started or left; a new file's name typed, canceled and typed again; and once left, the list as it
    was, with another file picked."""
    go = lambda last, kinds, hard=0: MADE + SOUNDS + files(last, kinds, hard) + PRESSED + T('wcalc 18')
    taken = None
    around = [o for m in (DOWN, DOWN, RIGHT, LEFT, LEFT, UP, LEFT, RIGHT, 0xFF0000, UP) for o in calcs(m, 2)]
    cases = []
    for hard in (0, 1):
        # a played file by button: every way from button to button, and started; a named one by finger
        cases.append((go(1, (0, 2, 1), hard) + T(*calcs(A, 0x30), *around, *calcs(A, 0x40)), taken))
        cases.append((go(1, (0, 2, 1), hard) + T(*finger('fin 2', 0x30), *finger('cin 6', 0x40)), taken))
        # left by B, and by a finger on back; the list as it was, and another file picked and started
        cases.append((go(0, (2, 1, 0), hard) + T(*calcs(A, 0x30), *calcs(B, 0x50), *calcs(DOWN, 3), *calcs(A, 0x30), *calcs(A, 0x40)), taken))
        cases.append((go(2, (0, 0, 2), hard) + T(*finger('fin 2', 0x30), *finger('cin 7', 0x50), 'wcall b', 'wcall c'), None))
        # an empty file: with hard mode open it asks for the mode, otherwise for the name
        cases.append((go(0, (0, 2, 2), 1) + T(*(calcs(A, 0x40) if hard else finger('fin 0', 0x40))), None))
    empty = go(0, (0, 2, 2)) + T(*calcs(A, 0x40))
    typed = lambda *how: [*calcs(A, 0x28), 'wtyped' + ''.join(' ' + h for h in how), 'wcalc 30']
    # the name typed, canceled and typed again elsewhere in the buffer, and started with it
    cases.append((empty + T(*typed('0', name('Zelda')), *typed(), *typed('20', name('\u3042\u30a2')), *calcs(DOWN, 2), *calcs(DOWN, 2), *calcs(DOWN, 2),
                            *calcs(UP, 2), *calcs(UP, 2), *calcs(A, 0x40)), taken))
    # canceled at once and started with the name it had; an empty text typed
    cases.append((empty + T(*typed(), *finger('cin 6', 0x40)), taken))
    cases.append((empty + T(*finger('cin 5', 0x28), 'wtyped 0 0000', 'wcalc 30', *finger('cin 6', 0x40)), taken))
    # left with a name typed: the file is empty still, and picked again it has the first name
    cases.append((empty + T(*typed('0', name('Zelda')), *calcs(B, 0x50), 'wcall b', 'wcall c', *calcs(A, 0x40)), None))
    run(c, 'file_open_scene', cases, functions=[])


def files_with(names):
    """The three files empty, those in `names` (a mask) with a name."""
    return files(0, [1 if names >> i & 1 else 0 for i in range(3)])


def _list_cases():
    """The states of an opened file with no scene behind the list: each kind of file opened, drawn as the frame draws it, started and
    left; every answer the keyboard can have given; every way from button to button; what each button leads to, a copy with no, one and
    two empty files among them; the hard mode's mark waited for; and each thing they stop at. (ops, stop) or (ops, stop, tag)."""
    go = IN + SOUNDS[-5:]
    cases = []
    to = lambda f, state: ('wset 214 %x' % f, 'wto 0 %x' % state)
    stay = lambda f, state: ('wset 214 %x' % f, 'wstate 0 %x' % state)
    # each kind of file opened, every frame; an empty one with hard mode open asks for the mode
    for hard in (0, 1):
        for kinds in ((0, 1, 2), (2, 0, 1), (1, 2, 0)):
            for f, kind in enumerate(kinds):
                if (hard, kinds[0]) in ((0, 1), (1, 0), (1, 2)) and not (hard and f == 0):
                    continue   # the kinds have been in each place by then
                cases.append((go + files(0, kinds, hard) + T(*to(f, 2), 'wsteps 30',
                    'wdraw r', *(o for m in (DOWN, UP) for o in ('wpad %x' % m, 'wsteps 1', 'wpad 0', 'wsteps 6', 'wdraw r')),
                    'wpad 2', 'wsteps 1', 'wpad 0', 'wsteps 40', 'wdraw r'), None, 'named' if (hard, kinds, f) == (0, (0, 1, 2), 1) else None))
    # opening: on only when the list's animation and the button's are both over
    cases.append((go + files(0, (2, 2, 2)) + T(*to(1, 2), 'wexec 0 2', 'fto 1 3', 'wexec 0 2', 'wset f8 0', 'wexec 0 2', 'wset 214 0', 'wstate 0 2', 'wexec 0 2'), None))
    # a new file: the name's button lit; without its first name, without any message; from each place of the buttons
    cases.append((go + T(*[o for s, x in ((0, 0), (0, 1), (1, 1), (3, 3), (4, 0)) for state in (5, 6) for o in (
        *['wnode %x %x %x' % (k, s, x) for k in range(8)], *stay(s % 3, state), 'wset 218 1', 'wset 224 0', 'wtake 0 1', 'wenter 0 %x' % state)]), None))
    cases.append((go + T('wlabel %s %s' % (text('cmn_initial_playername'), text('Common')), *stay(0, 5), 'wtyped 0 ' + name('A'), 'wkeys 0 1', 'wset 218 1',
                         'wexec 0 5', 'wenter 0 5', 'wlose 5', 'wenter 0 5'), None))
    # what the keyboard can have said, with the guide there or not and the name's button at rest or pressed
    cases.append((go + files(0, (0, 0, 0)) + T(*to(2, 5), *[o for out in (0, 1) for guide in ((3, 3), (3, 4), (1, 3), (0, 0)) for asked in (0, 1) for closed in (0, 1)
                                                            for typed in ('wtyped', 'wtyped 0 ' + name('Zelda'), 'wtyped 2 ' + name('Li'))
                                                            for pressed in ((0, 1) if guide == (3, 3) else (0,)) for heard in ((0, 1) if out else (1,)) for o in (
        'cto 5 %x' % pressed, typed, 'wkeys %x %x' % (asked, closed), 'put state 3 %x %x' % guide, 'wset 218 %x' % out, 'wset 224 %x' % heard, 'wexec 0 5')]), None))
    # buttons: A, B and both, listened to or not; and every way from button to button, of a new file and of one with a name
    buttons = (A, B, A | B, 4, 0x800, DOWN, UP, LEFT, RIGHT, 0x20000, 0x200000, 0x10000, 0x100000, 0x40000, 0x400000, 0x80000, 0x800000, UP | DOWN, LEFT | RIGHT, 0xFF0000, 0xCCFFFC, 0x33FFFC)
    quiet = [o for k in range(8) for o in ('cto %x 0' % k, 'cbyte %x a8 0' % k)]
    for state, at in ((5, (5, 6, 7, 0, 8, 0xFFFFFFFF)), (6, range(8))):
        cases.append((go + T(*to(1, state), *quiet, *[o for m in buttons for b in at for heard in ((0, 1) if b == 6 else (1,)) for o in (
            'wset 210 %x' % b, 'wset 224 %x' % heard, 'wpad %x' % m, 'wexec 0 %x' % state, *(quiet if m & 3 else ()))]), None))
    # what each button leads to, once it has been pressed
    end = lambda b: ('cbyte %x 8c 1' % b,)
    for f, hard, mark in ((0, 0, 0), (1, 1, 0), (2, 1, 1), (0, 0, 1)):
        cases.append((go + files(0, (0, 0, 0), hard) + T(*to(f, 5), 'wset 234 %x' % mark, 'wset 218 1', 'cto 5 1', 'wtyped 0 ' + name('Abc'), *end(6), 'wexec 0 5', 'wsteps 2', 'wcall b', 'wcall c'), None))
        cases.append((go + files(0, (0, 0, 0), hard) + T(*to(f, 5), 'wset 234 %x' % mark, *end(7), 'wexec 0 5', 'wsteps 30'), None))
    cases.append((go + T(*to(0, 6), *end(6), *end(7), 'wexec 0 6', 'wsteps 3', 'wcall b'), None))
    cases.append((go + T(*to(0, 6), *end(7), *end(1), 'wexec 0 6', 'wsteps 30'), None))
    for f in range(3):
        for names in range(8):
            if f == 0 or names in (1, 7):
                cases.append((go + files_with(names) + T(*to(f, 6), *end(1), *end(2), 'wexec 0 6'), None))
    cases.append((go + files(0, (0, 2, 2)) + T(*to(1, 6), *end(1), 'wexec 0 6'), None))
    cases.append((go + T(*to(0, 6), *end(2), 'wexec 0 6', 'wsteps 30'), None))
    # back to the files: from each state of the headline, with the new file marked for hard mode or not; on when both animations are over
    cases.append((go + T(*[o for s in (0, 1, 2, 0xFF) for f in (0, 1, 2) for mark in (0, 1) for o in (
        *stay(f, 7), 'wset 234 %x' % mark, 'wstate 1 %x' % s, 'fto %x 3' % f, 'wmove %x' % f, 'wenter 0 7')], *stay(0, 7), 'fto 0 0', 'wexec 0 7', 'wsteps 30'), None))
    cases.append((go + T(*to(1, 7), 'wsteps 3', 'fto 1 0', 'wexec 0 7', 'fto 1 3', 'wsteps 30', 'fto 1 0', 'wexec 0 7'), None))
    # the end, the list among the open menus or not, on top or not
    cases.append((go + T('wenter 0 8', 'wenter 0 8', 'wpush 8', 'wpush 1', 'wenter 0 8', 'wtop 1'), None))
    cases.append((go + ['smove 0 0', 'sm3h 0 6'] + T('wenter 0 8'), None))   # with music playing: how long it takes to go
    # hard mode chosen or not after all: on once its mark is still and both buttons are away
    cases.append((go + T(*stay(0, 4), 'wexec 0 4', *[o for a in ((3, 3), (0, 0), (0, 1), (4, 0)) for b in ((3, 3), (0, 0), (0, 1), (4, 0)) for o in (
        'wnode 3 %x %x' % a, 'wnode 4 %x %x' % b, 'wstate 0 4', 'wexec 0 4')], 'wset 234 1', 'wenter 0 7', 'wnode 3 0 0', 'wnode 4 0 0', 'wstate 0 4', 'wexec 0 4', 'wsteps 30'), None))
    # with a number past the third for the file, the first one's button is looked at
    cases.append((go + T(*stay(3, 4), 'wexec 0 4', *stay(3, 7), 'wset 234 1', 'wenter 0 7', 'wexec 0 7', 'fto 0 0', 'wset f8 0', 'wexec 0 7', *stay(3, 5), 'wtyped 0 ' + name('B'),
                         'wset 218 1', 'wexec 0 5', *end(7), 'wexec 0 5'), None, 'past'))
    # what they stop at
    cases += [(go + T(*ops), at) for ops, at in (
        (('wset 214 3', 'wstate 0 6', *end(6), 'wexec 0 6'), None), (('put lose 1', *stay(0, 5), 'wset 224 1', 'wexec 0 5'), 'fault@458e54'),
        (('put lose 1', *stay(0, 6), 'wset 224 1', 'wexec 0 6'), 'fault@4586d0'), (('put lose 1', *stay(0, 5), 'wset 224 0', 'wset 218 1', 'wexec 0 5'), 'fault@458f50'),
        (('wlose 0', 'wenter 0 5'), 'fault@166c00'), (('wlose 0', 'wenter 0 6'), 'fault@166c00'), (('wlose 0', 'wenter 0 8'), 'fault@166628'),
        ((*stay(0, 4), 'wlose 12', 'wexec 0 4'), 'fault@532c78'), ((*stay(0, 7), 'wset 234 1', 'wlose 12', 'wenter 0 7'), 'fault@459ca8'),
        ((*stay(0, 5), 'wset 218 1', 'wkeys 0 0', 'wlose e', 'wexec 0 5'), 'fault@2dfcec'), ((*stay(0, 5), 'cbyte 5 a9 1', 'wset 218 1', 'wlose e', 'wexec 0 5'), 'fault@2dfcd8'),
        (('put lose 9', *stay(0, 2), 'fto 0 3', 'wset f8 0', 'wexec 0 2'), 'fault@54d224'),
        (('put lose 9', *stay(0, 5), 'wset 234 1', *end(6), 'wexec 0 5'), 'fault@320d60'),
        ((*stay(3, 6), *end(1), 'wexec 0 6'), None), ((*stay(3, 2), 'fto 0 3', 'wset f8 0', 'wexec 0 2'), 'ours@54d224'),
        (('wunanswer 1', 'wenter 0 5'), 'notported@47fd30'), (('wunanswer 2', *stay(0, 5), *end(7), 'wexec 0 5'), 'notported@47fe10'),
        (('wunanswer 3', *stay(0, 5), 'put state 3 3 3', 'wexec 0 5'), 'notported@19ac24'),
        ((*stay(0, 6), 'wset 210 8', 'wset 224 1', 'wpad %x' % DOWN, 'wexec 0 6'), 'ours@458900'))]
    return cases


# file_open_list in parts (part_of): the list's states 2 (opening), 5 (a new file's name), 6 (start, back and the menu), and
# 4, 7 and 8 (hard mode or not, back to the files, the end).
LIST_PARTS = {
    'opening': ((2,), (), (), (0x459AF0,)),
    'name': ((5,), (), ('past',), (0x457080, 0x457738, 0x458E18, 0x45A264, 0x45A3F4)),
    'buttons': ((6,), (), ('named',), (0x457080, 0x4576CC, 0x458694)),
    'back': ((4, 7, 8), (), (), (0x45792C, 0x4596A0, 0x459BCC)),
}


def _register_list(part):
    name = 'file_open_list_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def list_part(c):
        cases, functions = part_of(c, name, _list_cases(), OPEN, LIST_PARTS, part)
        run(c, name, cases, functions=functions, waive=OPEN_WAIVE)


for _part in LIST_PARTS:
    _register_list(_part)


@test('file_open_parts', sources=startup_run.SOURCES + ME)
def file_open_parts(c):
    """What those states are made of, each called by itself: a button put under the cursor from each other and with a sound or not; the
    list hidden with its parts in every place, itself on top of the open menus, under another or not there, and called again after;
    a file made a hard mode one; an animation's speed."""
    places = [(s, x) for s in range(5) for x in range(5)]
    go = IN + SOUNDS[-5:]
    cases = [(go + T(*[o for state in (0, 5) for b in (0, 1, 2, 3, 4, 5, 6, 7, 8, 0xFFFFFFFF) for loud in (0, 1) for o in (
        'wstate 0 %x' % state, 'wpress %x %x' % (b, loud))], 'wpress 6 1', 'wpress 6 1', 'wset 210 7', 'wpress 6 0', 'wdraw r'), None)]
    cases += [(go + T(*[o for s, x in group for o in (*['wfile %x %x %x' % (i, s, x) for i in range(3)], *['wnode %x %x %x' % (k, s, x) for k in range(8)],
                                                      'wtake 0 0', 'wslot 34', 'cfam', 'wslot 24', 'cfam')]), None) for group in (places[:12], places[12:])]
    # each part in a place of its own; under another menu, not among them, with none; hidden twice
    cases.append((go + T(*['wfile %x %x 0' % (i, i) for i in range(3)], *['wnode %x %x %x' % (k, k % 4, k % 3) for k in range(8)], 'wpush 1', 'wslot 34', 'cfam', 'wtop 1',
                         'wmenus 0', 'wslot 24', 'wmenus 1', 'wslot 34', 'wmenus 0', 'wslot 24', 'wmenus 0', 'wslot 34', 'cfam', 'wslot 34', 'cfam'), None))
    cases += [(go + [put(HARD, v)] + T(*['wmark %x' % i for i in range(3)], 'fhard 1 0', 'wmark 1'), None) for v in (0, 1, 0xFF)]
    speeds = (0, 0x80000000, 0x3F800000, 0xBF800000, 0x7F800000, 0x7FC00000, 1)
    cases.append((go + T(*['wspeed %x %x' % (i, f) for i in (0, 0xC) for f in speeds], 'wspeed ffff 0', 'wspeed 10000 0', 'wspeed 40 3f800000'), None))
    cases += [(go + T(*ops), at) for ops, at in (
        (('wmark 3',), 'ours@320d6c'), (('put lose 9', 'wmark 0'), 'fault@320d60'), (('wlose 0', 'wslot 34'), 'fault@166c00'), (('wlose 10', 'wslot 34'), 'fault@45b724'),
        (('wlose c', 'wslot 34'), 'fault@45b760'), (('wlose d', 'wslot 34'), 'fault@45b6c0'), (('wlose 11', 'wslot 34'), 'fault@45b664'),
        (('wlose 10', 'wstate 0 5', 'wset 210 6', 'wpress 6 0'), 'fault@4577e8'), (('wlose c', 'wstate 0 5', 'wset 210 7', 'wpress 7 0'), 'fault@457874'),
        (('wlose d', 'wstate 0 5', 'wset 210 5', 'wpress 5 0'), 'fault@457750'), (('wlose e', 'wstate 0 5', 'wset 210 8', 'wpress 8 0'), 'fault@2dfb78'))]
    run(c, 'file_open_parts', cases, functions=PARTS, waive=PARTS_WAIVE)
