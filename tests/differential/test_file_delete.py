"""A file of the file select deleted, and a new one's mode chosen (docs/file-select.md, "The choice of mode" and "Delete"),
against the original in Unicorn ('rtitle', tests/objects/startup_file_way.py), on the player's own layouts and messages and on
saves the tests make up. What has no port (the name on a file's button, what the button shows of its file, the keyboard) is
answered on both sides alike. What the save archive is left with is compared by the boot's harness, over an archive of the
tests' own (startup_save_delete)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_open import SOUNDS as OPENED, calcs, finger, part_of  # noqa: E402
from test_file_select import MADE, NAME, SLOT, put, text  # noqa: E402
from test_file_way import DOWN, IN, ME as WAY, PRESSED, UP, A, files, run  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import _MEDIA, _NF, _S0, _S1, _S2, _COMMON, _ran, _w, WHOLE_START  # noqa: E402

def T(*ops):
    """The verbs for 'rtitle'; an op that is for the save data ('rzq ...') as it is."""
    return [o if o.startswith('rzq ') else 'rtitle ' + o for o in ops]


ME = WAY + ['tests/differential/test_file_open.py', 'tests/differential/test_file_delete.py']
B, LEFT, RIGHT = 2, 0x440000, 0x880000
X, L, R, Y = 8, 0x2000, 0x4000, 0x10
ALL = X | L | R
SOUNDS = OPENED + ['sid SE_S_FILE_DELETE 19', 'sid SE_S_DECIDE_S 1a', 'sid SE_S_DECIDE 1b', 'sid SE_S_FILE_DELETE_X 20']
(MODE, MODE_SELECTED, NEW, CNT, TO_WAIT, TO_DELETE, DELETE_WAIT, COMMAND, DECIDE, DELETING, FINISH, FINISH_TO_WAIT,
 CANCEL) = 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16
OK, DELETE, NORMAL_MODE, HARD_MODE, NAMED, START, BACK = 0, 2, 3, 4, 5, 6, 7
IDS = [s + 0x260 for s in SLOT]


def pad(trig=0, release=0, hold=0, steps=1):
    """What the controller has for `steps` steps of the interface."""
    return ['wkey %x %x %x' % (trig, release, hold), 'wsteps %x' % steps]


def held(trig=0, release=0, hold=0, n=1):
    """The same for `n` calcs of the scene."""
    return ['wkey %x %x %x' % (trig, release, hold), 'wcalc %x' % n]


def stay(f, state):
    return ('wset 214 %x' % f, 'wstate 0 %x' % state)


def to(f, state):
    return ('wset 214 %x' % f, 'wto 0 %x' % state)


def ids(*v):
    return [put(at, i & 0xFF, i >> 8) for at, i in zip(IDS, v)]


def ready(thread=1, read=1, status=1):
    return 'wsave %x %x %x' % (thread, read, status)


def rand(first, *more):
    """The generator's state from which `first` is drawn first (its state's last word alone decides the draw, with a first
    word of 0; with two 0 words before it, the second draw gives it again)."""
    return 'wrand 0 %x %x %x' % (more[0] if more else 0, more[1] if len(more) > 1 else 0, first)


@test('file_delete_scene', sources=startup_run.SOURCES + ME)
def file_delete_scene(c):
    """The scene, every calc compared, the save data after each step: a file opened and delete chosen by button and by finger;
    back from it by B, by its button and by finger; X, L and R held for 179, 180 and 181 calcs, together and one after another,
    one let go and pressed again, a fourth button, one held from before; A and B while they are held; the delete itself
    refused until the save data can take it, the write's status waited for, OK by button and finger, and the list as it is
    after; a new file's mode chosen both ways by button and finger, or left."""
    go = lambda last, kinds, hard=0: MADE + SOUNDS + files(last, kinds, hard) + ids(0x1111, 0x2222, 0x3333) + T(rand(0x4444), 'wstreet') + PRESSED + T('wcalc 18')
    opened = lambda f, how: go(f, (2, 2, 2)) + T(*(calcs(A, 0x30) if how == 'key' else finger('fin %x' % f, 0x30)))
    by_key = [*calcs(DOWN, 3), *calcs(RIGHT, 3), *calcs(A, 0x30)]
    by_finger = finger('cin 2', 0x30)
    cases = []
    # left again: B, the button, a finger on it; then delete chosen once more
    for f, how, leave in ((0, 'key', calcs(B, 0x40)), (1, 'key', [*calcs(UP, 3), *calcs(A, 0x40)]), (2, 'finger', finger('cin 7', 0x40))):
        cases.append((opened(f, how) + T(*(by_key if how == 'key' else by_finger), *leave, *by_finger, 'wcalc 10'), None))
    # the three held: for one calc more or less than it takes
    wait = lambda f: opened(f, 'key') + T(*by_key)
    for n in (0xB3, 0xB4, 0xB5):
        cases.append((wait(0) + T(*held(ALL, 0, ALL), *held(0, 0, ALL, n), *held(), 'wsaved'), None))
    # one after another; one let go halfway and pressed again, and kept from the start over; a fourth button; all let go; and one let go
    # in the very calc it was pressed
    cases.append((wait(1) + T(*held(X, 0, X, 0x20), *held(L, 0, X | L, 0x20), *held(R | Y, 0, ALL | Y, 0x60), *held(0, L, X | R, 0x10),
                              *held(L, 0, ALL, 0x60), *held(0, ALL, 0, 0x20), *held(X, X, 0, 4), *held(ALL, 0, ALL, 0xC0), 'wsaved'), None))
    # held since before delete was chosen: nothing counts until each is pressed again
    cases.append((opened(2, 'key') + T(*calcs(DOWN, 3), *calcs(RIGHT, 3), *held(ALL | A, 0, ALL), *held(0, 0, ALL, 0xF0), *held(0, ALL, 0, 8),
                                       *held(ALL, 0, ALL, 0xC0)), None))
    # A and B while they are held: the cursor is on back
    for button in (A, B):
        cases.append((wait(0) + T(*held(ALL, 0, ALL), *held(0, 0, ALL, 0x40), *held(button, 0, ALL), *held(0, 0, ALL, 0x40)), None))
    # deleted: the save data not ready, then ready; the write waited for; OK; and the list again, the file opened anew
    delete = [*held(ALL, 0, ALL), *held(0, 0, ALL, 0xC0), *held()]
    for f, ok, shared in ((0, calcs(A, 0x50), 0), (1, finger('cin 0', 0x50), 1), (2, calcs(A, 0x50), 0)):
        cases.append((wait(f) + T(ready(0, 0, 0), *delete, 'wsaved', ready(1, 1, 2), 'wcalc 10', 'wsaved', ready(),
                      'wcalc 1', 'wsaved', 'wcalc 30', ready(1, 1, 9), 'wcalc 30', ready(1, 1, 0), 'wcalc 60', *calcs(B, 4), *ok, 'wsaved', 'wcalc 40',
                          *calcs(A, 0x40)), None))
    # a new file: normal or hard by button and by finger, or left
    new = lambda kinds: go(0, kinds, 1) + T(*calcs(A, 0x40))
    for hard_one in (0, 1):
        way = [*(calcs(DOWN, 3) if hard_one else []), *calcs(A, 0x50)]
        cases.append((new((0, 2, 2)) + T(*way, *calcs(B, 0x50), *calcs(A, 0x40), *finger('cin %x' % (3 + hard_one), 0x50)), None))
        cases.append((new((0, 2, 2)) + T(*way, 'wcalc 20', *finger('cin 6', 0x40), 'wsaved'), None))
    cases.append((new((0, 2, 2)) + T(*calcs(B, 0x50), *calcs(A, 0x40), *finger('cin 7', 0x50)), None))
    cases.append((new((0, 2, 2)) + T(*calcs(UP, 3), *calcs(A, 0x50)), None))
    run(c, 'file_delete_scene', cases, functions=[])


STATES = [(a, b - a) for a, b in (
    (0x45A1E4, 0x45A260), (0x458460, 0x458668), (0x45A89C, 0x45A910), (0x45A570, 0x45A6D4), (0x45943C, 0x459474), (0x45A054, 0x45A08C),
    (0x4580FC, 0x4583E8), (0x45B384, 0x45B3D0), (0x45AEC8, 0x45AEF0), (0x45A7A4, 0x45A804), (0x4594AC, 0x459500), (0x457350, 0x457378),
    (0x45A808, 0x45A894), (0x459504, 0x459614), (0x45B224, 0x45B32C), (0x45AAC8, 0x45AB40), (0x45A6E4, 0x45A798), (0x459474, 0x4594AC),
    (0x587B7C, 0x587BA8))]
STATES_WAIVE = (
    _w('the index runs from 0 to 5 over the six choices: always below six',
       (0x45A620, 'failed'), (0x45A644, 'failed'))
    + _w('the index runs from 0 to 2 over the three checks: always below three',
         (0x45A670, 'failed'), (0x45A680, 'failed'), (0x45A694, 'failed'), (0x45A698, 'failed'), (0x45A69C, 'held'),
         (0x4581D8, 'failed'), (0x4581E8, 'failed'), (0x4581FC, 'failed'), (0x458204, 'failed'), (0x458208, 'held'),
         (0x458224, 'failed'), (0x45822C, 'failed'), (0x458244, 'failed'), (0x45824C, 'failed'), (0x4582B8, 'failed'),
         (0x4582C0, 'failed'), (0x4582D8, 'failed'), (0x4582E0, 'failed'), (0x4582F8, 'failed'), (0x458300, 'failed'),
         (0x458324, 'failed'), (0x458328, 'failed'), (0x45832C, 'held')))


def _list_cases():
    """Each state of the choice of mode and of delete with no scene behind the list: its enter from each state of the headline
    and of the buttons, its frame with each button and combination that it looks at, listened to or not, and with its
    animations playing or not; the held buttons' count at its edges; and each thing they stop at. (ops, stop) or (ops, stop, tag)."""
    go = IN + SOUNDS[-9:] + T('wstreet')
    quiet = [o for k in range(8) for o in ('cto %x 0' % k, 'cbyte %x 8c 0' % k, 'cbyte %x a8 0' % k)]
    places = ((0, 0), (0, 1), (1, 1), (3, 3), (4, 0))
    cases = []
    # every enter, from each state of the headline, for each file, with the buttons in each place
    for state in (MODE, MODE_SELECTED, TO_DELETE, DELETE_WAIT, COMMAND, DECIDE, DELETING, FINISH, FINISH_TO_WAIT, CANCEL):
        cases.append((go + T(*[o for k, (s, x) in enumerate(places) for o in (
            *['wnode %x %x %x' % (b, s, x) for b in range(8)], *stay(k % 3, state), 'wstate 1 %x' % (0, 1, 2, 0xFF, 0)[k], 'wset 210 %x' % k,
            'wset 228 55', 'wtake 0 1', 'wenter 0 %x' % state, 'wsteps 3', 'wdraw r')]), None))
        # and followed frame by frame to where it leads by itself
        cases.append((go + files(1, (2, 2, 2)) + T(*to(1, state), *[o for _ in range(24) for o in ('wsteps 2', 'wdraw r')]), None))
    # the mode: A and B listened to or not, each direction from each place, each button pressed, and two pressed at once
    buttons = (A, B, A | B, DOWN, UP, 0x20000, 0x200000, 0x10000, 0x100000, UP | DOWN, LEFT, RIGHT, X, 0xCCFFFC)
    cases.append((go + T(*to(0, MODE), *quiet, *[o for m in buttons for at in (3, 4, 7, 0, 5, 6, 8, 0xFFFFFFFF) for heard in ((0, 1) if at == 4 else (1,)) for o in (
        'wset 210 %x' % at, 'wset 218 %x' % (1 - heard), 'wset 224 %x' % heard, 'wkey %x 0 0' % m, 'wexec 0 3', *quiet)]), None))
    cases.append((go + T(*to(2, MODE), *quiet, *[o for which in range(8) for heard in (0, 1) for f in (0,) for o in (
        *stay(1, MODE), 'wset 218 %x' % (1 - heard), 'wset 224 %x' % heard, 'wkey 0 0 0', *['cbyte %x 8c %x' % (b, which >> i & 1) for i, b in enumerate((3, 4, 7))],
        'wset 234 0', 'wexec 0 3', 'wsteps 2', *quiet)]), None))
    cases.append((go + T(*to(0, MODE), *quiet, *stay(3, MODE), 'cbyte 4 8c 1', 'wexec 0 3'), None))
    # leaving the three checks and coming back: each animation waited for alone and both
    for state, one, two in ((TO_DELETE, 0xF, 0x13), (CANCEL, 0xF, 0x1A)):
        cases.append((go + T(*stay(0, state), 'wenter 0 %x' % state, *[o for a in (0, 1) for b in (0, 1) for o in (*stay(0, state), 'wplaying %x %x' % (one, a), 'wplaying %x %x' % (two, b),
                                                                          'wexec 0 %x' % state)]), None))
    cases.append((go + T(*[o for a in (0, 1) for o in (*stay(0, COMMAND), 'wplaying 1b %x' % a, 'wexec 0 b')]), None))
    # the held buttons: every combination held, pressed and let go, on checks at frame 0 and past it, on and off
    checks = lambda frame, index=(0x14, 0x15, 0x16): ['wenter 0 9'] + ['wplace %x %x' % (i, frame) for i in index]
    combos = [(m, n) for m in range(8) for n in range(8)]
    bits = lambda v: (X if v & 1 else 0) | (L if v & 2 else 0) | (R if v & 4 else 0)
    for frame in (0, 1):
        cases.append((go + T(*stay(0, DELETE_WAIT), *quiet, *checks(frame), *[o for m, n in combos for o in (
            *stay(0, DELETE_WAIT), 'wset 224 1', 'wset 228 3', 'wkey 0 %x %x' % (bits(m), bits(n) | (Y if m & 1 else 0)), 'wexec 0 a',
            'wplace 14 %x' % frame, 'wplace 15 %x' % frame, 'wplace 16 %x' % frame)]), None, 'combos'))
        cases.append((go + T(*stay(0, DELETE_WAIT), *quiet, *[o for m in range(8) for o in (
            *stay(0, DELETE_WAIT), *checks(frame), *stay(0, DELETE_WAIT), 'wkey %x %x %x' % (bits(m), bits(m), ALL), 'wexec 0 a', 'wkey 0 0 %x' % ALL,
            'wexec 0 a', 'wsteps 1', 'wexec 0 a', 'wkey 0 %x %x' % (bits(m), ALL), 'wexec 0 a', 'wkey 0 0 %x' % ALL, 'wexec 0 a')]), None, 'combos'))
    # the count at its edges, compared unsigned, and what takes it on from there
    cases.append((go + T(*stay(0, DELETE_WAIT), *quiet, *[o for n in (0, 1, 0xB2, 0xB3, 0xB4, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF) for o in (
        *stay(0, DELETE_WAIT), *checks(2), *stay(0, DELETE_WAIT), 'wset 228 %x' % n, 'wkey 0 0 %x' % ALL, 'wexec 0 a', *quiet)]), None))
    # A, B and back, listened to or not, with the three held and not
    cases.append((go + T(*stay(0, DELETE_WAIT), *quiet, *checks(2), *[o for m in (0, A, B, A | B, X) for heard in (0, 1) for back in (0, 1) for hold in (0, ALL) for o in (
        *stay(0, DELETE_WAIT), *checks(2), *stay(0, DELETE_WAIT), 'wset 210 7', 'wset 218 %x' % (1 - heard), 'wset 224 %x' % heard, 'wset 228 b3', 'cbyte 7 8c %x' % back,
        'wkey %x 0 %x' % (m, hold), 'wexec 0 a', *quiet)]), None, 'combos'))
    # an archive with no sound of that name: the three sounds are the ids either side of none
    cases.append((go + ['sid SE_S_FILE_DELETE_X ffffffff'] + T(*stay(0, DELETE_WAIT), *quiet, *checks(2), *stay(0, DELETE_WAIT), 'wkey 0 0 %x' % ALL, 'wexec 0 a'), None))
    # a sound with a player the ring does not take: nothing is held (0x00587B90)
    cases.append((go + ['sring 0', 'sinfo 0 0'] + T(*stay(0, DELETE_WAIT), *quiet, *checks(2), *stay(0, DELETE_WAIT), 'wkey 0 0 %x' % ALL, 'wexec 0 a'), None))
    # given a record too, which the list never does: with a sound to hold (0x00587B98) and with none
    cases.append((go + T('whold 20', 'whold 21', 'whold 20') + ['sring 0', 'sinfo 0 0'] + T('whold 22'), None))
    # the delete asked for: the file's button still or not, the save data ready or not, each file
    for f in range(3):
        cases.append((go + files(0, (2, 2, 2)) + ids(1, 2, 3) + T(rand(9)) + T(*[o for playing in (1, 0) for thread, read, status in (
            (0, 1, 1), (1, 0, 1), (1, 1, 2), (1, 1, 9), (1, 1, 0xFFFFFFFF), (1, 1, 0), (1, 1, 1)) for o in (
            *stay(f, DECIDE), 'wfplaying %x 0 %x' % (f, playing), ready(thread, read, status), 'wexec 0 c', 'wsaved')]), None))
    cases.append((go + T(*[o for s in (0, 1, 2, 5, 9, 0xA, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF) for o in (*stay(0, DELETING), ready(1, 1, s), 'wexec 0 d', 'wsaved')]), None))
    # OK: the menus taking input or not, OK pressed or chosen or neither, the file's button changed or not; A, listened to or not
    cases.append((go + T(*to(0, FINISH), *[o for taking in (0, 1) for decided in (0, 1) for chosen in (0, 1) for changing in (0, 1) for m in (0, A, B)
                                           for heard in (0, 1) for o in (
        *stay(0, FINISH), 'wset 218 %x' % (1 - heard), 'wset 224 %x' % heard, 'wtake %x %x' % (taking, taking), 'cbyte 0 8c %x' % decided, 'cbyte 0 a8 %x' % chosen, 'wfplaying 0 1 %x' % changing,
        'wkey %x 0 0' % m, 'wexec 0 e', *quiet)]), None))
    # back to the files once every animation is over
    cases.append((go + T(*stay(0, FINISH_TO_WAIT), 'wenter 0 b', 'wenter 0 f', *[o for n in range(32) for f in (n % 3,) for o in (
        *stay(f, FINISH_TO_WAIT), *['wplaying %x %x' % (a, n >> i & 1) for i, a in enumerate((0x10, 0x11, 0x12, 0x1B))], 'fto %x %x' % (f, 0 if not n >> 4 & 1 else 7),
        'wexec 0 f')]), None))
    # a number past the third for the file: the first one's button
    cases.append((go + T(*[o for s in (DECIDE, FINISH, FINISH_TO_WAIT) for o in (*stay(3, s), 'wenter 0 %x' % s, 'wsteps 2')],
                         *stay(3, FINISH), 'wexec 0 e', *stay(3, FINISH_TO_WAIT), 'wsteps 40', 'wexec 0 f'), None, 'past'))
    # what they stop at
    cases += [(go + T(*ops), at) for ops, at in (
        (('wlose 0', 'wenter 0 3'), 'fault@166c00'), (('wlose c', 'wenter 0 3'), 'fault@45a234'),
        (('wlose 0', 'wenter 0 a'), 'fault@166c00'), (('wlose 10', 'wenter 0 9'), 'fault@45a600'), (('wlose d', 'wenter 0 9'), 'fault@45a628'),
        (('wlose e', 'wenter 0 4'), 'fault@2dfb38'), (('wlose e', 'wenter 0 9'), 'fault@2dfb38'), (('wlose e', 'wenter 0 b'), 'fault@2dfb38'),
        (('wlose e', 'wenter 0 f'), 'fault@2dfb38'), (('wlose e', 'wenter 0 10'), 'fault@2dfb38'),
        ((*stay(0, MODE), *quiet, 'cbyte 4 8c 1', 'wlose 12', 'wexec 0 3'), 'fault@458560'),
        ((*stay(0, FINISH), *quiet, 'wtake 0 0', 'wlose 12', 'wexec 0 e'), 'fault@532c78'),
        (('wlose 0', *stay(0, FINISH), *quiet, 'wexec 0 e'), 'fault@459518'),
        (('put lose 9', *stay(0, DECIDE), 'wfplaying 0 0 0', 'wexec 0 c'), 'fault@4c382c'),
        (('put lose 9', *stay(0, DELETING), 'wexec 0 d'), 'fault@457358'))]
    return cases


# file_delete_list in parts (part_of): the choice of mode, leaving it, the held buttons (every combination of them apart), the
# delete asked for and written, and after it. None: the cases that put the list in no state.
LIST_PARTS = {
    'mode': ((MODE,), (), (), (0x45A1E4, 0x458460, 0x45A89C)),
    'left': ((MODE_SELECTED, CANCEL), (), (), (0x45A89C, 0x45A6E4, 0x459474)),
    'held': ((TO_DELETE, DELETE_WAIT, None), (), (), (0x45A570, 0x45943C, 0x45A054, 0x45B384, 0x587B7C)),
    'held_combos': ((), ('combos',), (), (0x4580FC, 0x45B384)),
    'asked': ((COMMAND, DECIDE, DELETING), (), (), (0x45B384, 0x45AEC8, 0x45A7A4, 0x4594AC, 0x457350, 0x45AAC8)),
    'finish': ((FINISH, FINISH_TO_WAIT), (), ('past',), (0x45A808, 0x459504, 0x45B224)),
}


def _register_list(part):
    name = 'file_delete_list_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def list_part(c):
        cases, functions = part_of(c, name, _list_cases(), STATES, LIST_PARTS, part)
        run(c, name, cases, functions=functions, waive=STATES_WAIVE)


for _part in LIST_PARTS:
    _register_list(_part)


PARTS = [(a, b - a) for a, b in ((0x4C3824, 0x4C38AC), (0x293AE4, 0x293C14), (0x320DB0, 0x320E78), (0x5278B4, 0x527924))]
PARTS_WAIVE = (
    _w('the loop goes on only up to index 0x40000, so a 0 it finds is at no larger one (the other way out is its own)',
       (0x320E38, 'failed'))
    + _w('the name has been read through that pointer by then (0x00320E18)', (0x320E50, 'failed')))
LABEL = 'wlabel %s %s' % (text('cmn_initial_playername'), text('Common'))


@test('file_delete_parts', sources=startup_run.SOURCES + ME)
def file_delete_parts(c):
    """A file deleted in the save data (0x004C3824) by itself, every byte of the three slots, the common part and the words
    compared: each slot, the ids of the three alike and not, a drawn id that is 0xDEAD, another slot's or the slot's own; the save
    data not ready. And the name given to a played file that has none (0x00320DB0): with and without one, the message of the
    new file's name of each length, without it, and with no messages."""
    go = IN + files(0, (2, 2, 2)) + T('wstreet')
    cases = []
    # ids alike in every pattern, for each slot
    for trio in ((1, 2, 3), (1, 1, 2), (1, 2, 1), (2, 1, 1), (5, 5, 5), (0xDEAD, 2, 3)):
        cases.append((go + ids(*trio) + T(ready()) + T(*[o for f in range(3) for o in (rand(0x1000 + f), 'wdelete %x' % f, ready())]), None))
        cases += [(go + ids(*trio) + T(ready(), rand(0x2000), 'wdelete %x' % f), None) for f in (1, 2)]
    # with the StreetPass object there (it has no receiver in this harness): asked when no other slot has the id, not otherwise
    bare = IN + files(0, (2, 2, 2))
    cases += [(bare + ids(1, 2, 3) + T(ready(), rand(9), 'wdelete %x' % f), 'fault@4c5d88') for f in range(3)]
    cases += [(bare + ids(5, 5, 5) + T(ready(), rand(9), 'wdelete %x' % f), None) for f in range(3)]
    # what is drawn refused: 0xDEAD, each other slot's id; the slot's own old one taken
    for f in range(3):
        cases.append((go + ids(0x11, 0x22, 0x33) + T(ready()) + T(*[o for first in (0xDEAD, 0x11, 0x22, 0x33) for o in (
            put(IDS[f], (0x11, 0x22, 0x33)[f], 0), rand(first, 0x1234, 0x5678), ready(), 'wdelete %x' % f)]), None))
    # 0xDEAD drawn and then another slot's id: the new game would draw over a 0xDEAD by itself, so only this tells the two apart
    t = (0x1234 ^ (0x1234 << 11)) & 0xFFFFFFFF
    after = (0xDEAD ^ t ^ (t >> 8)) & 0xFFFF
    cases.append((go + ids(after, 0x22, 0x33) + T(ready(), rand(0xDEAD, 0x1234, 0x5678), 'wdelete 1'), None))
    cases.append((go + T(*[o for thread, read, status in ((0, 1, 1), (1, 0, 1), (1, 1, 2), (1, 1, 7), (1, 1, 0xFFFFFFFF), (0, 0, 0), (1, 1, 0)) for o in (
        ready(thread, read, status), rand(3), 'wdelete 1')]), None))
    # a name given: only to a file with none, told by its first character
    name = lambda v: put(SLOT[0] + NAME, *v)
    cases.append((go + [name((0, 0, 0x41, 0))] + T('wfilename 0', 'wfilename 1') + [name((0, 1, 0, 0))] + T('wfilename 0') + [name((0x41, 0, 0, 0))] + T('wfilename 0'), None))
    empty = name((0, 0))
    for n in (0, 1, 9, 10, 11, 12):
        cases.append((go + [empty] + T('wmessage ' + ('41' + '00') * n if n else 'wmessage', 'wfilename 0'), None))
    cases.append((go + [empty] + T(LABEL, 'wfilename 0'), None))
    cases.append((go + [empty] + T('wlose 5', 'wfilename 0'), None))
    for n in (0, 3, 0x10003, 0x10000, 0x40000, 0x40001):
        cases.append((go + [empty] + T('wlose 5', 'wfirstname %x 42' % n, 'wfilename 0'), None))
    run(c, 'file_delete_parts', cases, functions=PARTS, waive=PARTS_WAIVE)


@test('startup_save_delete', sources=startup_run.SOURCES + ME)
def save_delete(c):
    """A file deleted and the save written (0x004C3824, the status step 0x004C4110, the Save thread's write), over the tests' archive
    (tests/objects/save_fs_script.py): every call of the archive and of StreetPass in order, every write's bytes, the save data
    after each step, and the files read back. Each slot; the write that works, and each failure the original looks at: the slot's
    file not opening, its remaking failing, the common file not opening, writes failing, the commit refused."""
    q = lambda ops: ['rzq ' + o if o.startswith('b') else o for o in ops]
    start = WHOLE_START + q(['bsfill', 'rtask 80000']) + ['rzinit']
    # a new save made and read, the save data opened, idle
    made = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000', 'bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12,
            'bsv 3', 'bsleep 100000', 'bsopen 0', 'bsput 9b9 1', 'bsput 9bc 0 0 0 0', 'bsput 9c0 1 0 0 0', 'bsput 9c4 0']
    write = ['bsstep', 'bsleep 100000', 'bsstep', 'bsstep']
    back = ['bsv 3', 'bsleep 100000']
    done = lambda f, *faults: q(made + list(faults) + ['bdelfile %x' % f] + write + back)
    cases = []
    for street in ([], ['rzstreet']):
        cases += [(NORMAL, start + street + done(f), None) for f in range(3)]
    s = start + ['rzstreet']
    for f, faults in (
            (1, ['bfs o ' + _NF]), (1, ['bfs o %s 0 %s' % (_NF, _NF)]), (0, ['bfs o 0 ' + _NF]), (2, ['bfs o ' + _NF, 'bfs n c8a04588']),
            (2, ['bfs o ' + _NF, 'bfs n c82044b4']), (0, ['bfs w ' + _MEDIA]), (0, ['bfs w 0 ' + _MEDIA]), (1, ['bfs c ' + _NF]),
            (1, ['bfs c c8804464']), (2, ['bfs O c8810bef']), (2, ['bfs O d8e007f7'])):
        cases.append((NORMAL, s + done(f, *faults), None))
    # the commit fatal
    cases.append((NORMAL, s + q(made + ['bfs c ' + _MEDIA, 'bdelfile 0', 'bsstep', 'bsleep 100000']), 'fatal c8a044f0'))
    # asked again while the first is being written: refused
    cases.append((NORMAL, s + q(made + ['bdelfile 0', 'bdelfile 1', 'bsstep', 'bdelfile 1', 'bsleep 100000', 'bsstep', 'bdelfile 1'] + write + back), None))
    startup_run.run(c, 'startup_save_delete', cases, start=start, functions=[])
