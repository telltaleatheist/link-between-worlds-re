"""The first scene's questions and the window they are asked in (docs/first-scene.md, "The questions"): the scene's states past Wait
(src/game/common/scene_tasks.cpp), the messages' window (message_window.cpp) and the writer of its text (message_text.cpp),
against the original; tests/objects/startup_window.py has the ops. The messages are the player's own, read by their labels; those made up
here are letters in rows. Every save is made up, in a scripted archive."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import test_startup as start_up  # noqa: E402
from test_message_window import UI  # noqa: E402
from check import test  # noqa: E402

NORMAL = start_up.NORMAL
ME = ['tests/differential/test_first_question.py', 'tests/differential/test_startup.py', 'tests/differential/test_message_window.py', 'tests/differential/test_game_ui_setup.py']
A, B, DOWN, UP, DOWN2, UP2 = 1, 2, 0x20000, 0x10000, 0x200000, 0x100000
TOUCHED, TOUCH = 3, 1   # the panel's flags: touched just now, and still


def q(ops):
    return ['rzq ' + o if o.startswith('b') else o for o in ops]


# Every sound the window starts has a number of its own, so that one for another shows in the calls.
SOUND_NAMES = ['START', 'START_S', 'END', 'CHAR', 'CHAR_END', 'NEXT', 'SELECT_START', 'SELECT', 'DECIDE_YES', 'DECIDE_NO', 'DECIDE']
SOUNDS = ['sinfo 4000003 0', 'sinfo3 0'] + ['sid SE_S_TALK_%s %x' % (n, 0x101 + i) for i, n in enumerate(SOUND_NAMES)] + ['spstop 0']
# The scene the game makes after its whole start (test_startup.py, startup_first_scene_whole), the messages' labels set.
SCENE = start_up.WHOLE_START + ['rzinit', 'rwinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill'] + SOUNDS
NONE = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000']
GOOD = NONE + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12, 'bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0']
CALC = ['rzslot 58', 'rzframe', 'rzq bsstep', 'rzq bsleep 100000']   # the scene's own part of a calc, the save's step and Save


def f(n=1, press=0, hold=None, panel=0, lay=1):
    """`n` calcs of the interface: `press` in the first, `hold` (what was pressed) kept held."""
    return ['rwf %x %x %x %x %x' % (lay, press, press if hold is None else hold, panel, n)]


def each(n, press=0, hold=0, panel=0):
    """`n` whole calcs, the scene's part and the interface's compared one by one."""
    return CALC + f(1, press, press | hold, panel) + (CALC + f(1, 0, hold, panel & 1)) * (n - 1)


# The four buttons held as the scene starts, the question's window brought in, and the opening fade run to its end.
ASKED = ['rzframe', 'ftake 0', 'ftrees', 'rzput hold 1b'] + each(8) + ['rzput hold 0'] + f(6) + ['frun 0 98']
WRITTEN = f(0x60) + f(1, A) + f(0x28)   # half of it written, then A: whole at once; the two buttons come in
YES = f(1, A) + f(0x20, 0, A) + f(0x40) + CALC + f(0x10)   # the first answer, A kept held; the next message begins
LAST = f(1, DOWN) + f(0x14) + f(1, A) + f(0x5C) + CALC + f(0x10)   # the second answer
LEFT = each(12) + f(0x18)


def scene_cases():
    s0 = start_up._S0
    made = lambda save, *ops: SCENE + q(save) + ASKED + [o for part in ops for o in part]
    c = []
    # yes; no, back at the first question, and out by the second answer
    c.append((made(GOOD, WRITTEN, YES, WRITTEN, YES, WRITTEN, LAST, LEFT), None))
    # out by B, twice: to the last answer, then it
    c.append((made(GOOD, f(0x140), f(1, B), f(0x20, 0, B), f(1, B), f(0x5C), CALC, LEFT), None))
    # yes twice: every file deleted and made again blank; and the same with the format failing once, and with no box there
    whole = f(0x20) + each(40) + f(0x40) + each(8) + f(0x100) + each(4) + f(1, A) + f(0x60) + each(12) + f(0x20)
    c.append((made(GOOD, WRITTEN, YES, WRITTEN, LAST, whole), None))
    c.append((made(GOOD + ['bfs f ' + start_up._MEDIA], WRITTEN, YES, WRITTEN, LAST, whole), None))
    # a slot damaged, and no save at all: the files are made again while the question is on the screen, whatever the answer
    c.append((made(GOOD + ['bfpoke %s 100 ff' % s0], WRITTEN, LAST, LEFT), None))
    c.append((made(NONE, WRITTEN, YES, WRITTEN, LAST, whole), None))
    # the format slower than its message: the message that it is done shown too
    c.append((made(GOOD, WRITTEN, YES, WRITTEN, f(1, DOWN2), f(0x14), f(1, A), f(0x5C), ['rzslot 58'], f(0xA0), ['rzslot 58'], f(0x20), ['rzslot 58'], f(0x30), each(8),
                   f(0x30), each(3), f(0x100), f(1, A), f(0x60), LEFT), None))
    # the two states the start never reaches: the status forced
    busy = SCENE + q(GOOD) + ['rzframe', 'ftake 0', 'ftrees'] + each(2) + ['frun 0 98', 'rzput 9c0 5', 'rzto 0'] + f(2) + ['rzslot 58'] + f(0x60)
    c.append((busy + ['rzslot 58'] + f(0x100) + ['rzslot 58'] + f(1, A) + f(0x60) + ['rzslot 58', 'rzput 9c0 0', 'rzslot 58'] + f(0x40) + ['rzslot 58'] + f(0x100) +
              f(1, A) + f(0x60) + ['rzslot 58'] + f(0x40), None))
    # each state asked before the window has done, and with an answer that is neither; the save busy as it is told to delete, and no
    # Save thread
    over = ['rwput base 4', 'rwput at 5', 'rzslot 58', 'rwsee']
    c.append((made(GOOD, ['rzslot 58'], over, ['rwput base 1', 'rzto 4', 'rzslot 58'], over, ['rwput base 1', 'rzput 9c0 0', 'rzto 1', 'rzslot 58', 'rwsee', 'rzput 9c0 5',
                          'rzto 5', 'rzslot 58', 'rwsee', 'rzput 9c0 1', 'rwput thread 0', 'rzslot 58', 'rwsee']), None))
    return c


def bits(v):
    return '%08x' % struct.unpack('<I', struct.pack('<f', v))[0]


def tag(n, *halves, group=1):
    """A tag of a message, as 'rwmsg' takes it: its group, its number, the bytes of its parameters and those."""
    return ' '.join(['e', '%x' % group, '%x' % n, '%x' % (2 * len(halves))] + list(halves))


# The window in the scene, no save there, the fade over, and the room one that talking has its sounds in
MADE = SCENE + q(NONE) + ['rzframe', 'ftake 0', 'ftrees', 'frun 0 98', 'rzput room 0']
IN = ['rwdo back'] + f(0xE)
STEP = ['rwdo step']   # its own step alone, its animations left as they are put
NAN = '7fc00000'
LARGE = tag(2, 'c8', group=0)
MOVES = [DOWN, DOWN2, UP, UP2, UP, DOWN, DOWN, DOWN, DOWN, B, UP]


def writer_cases():
    c = []
    each_ = lambda n: ['rwdo write', 'rwdo shown', 'rwdo full'] * n
    # nothing to write, a choice's texts up to its room, and the tags that put nothing
    c.append((MADE + ['rwmsg i -', 'rwmsg i - A3 a B2', 'rwmsg i - A3F', 'rwmsg i - A3 e 1 7 2 40 B f 1 2 C', 'rwdo hurry'] +
              ['rwmsg t - A3 %s B2' % tag(n) for n in (2, 3, 4, 9, 0xA, 0xB, 8, 0xC, 0xD, 0xE, 0xF, 0x10, 0x11, 0x12)] +
              ['rwmsg t - A3 %s' % tag(0x12), 'rwmsg t - A2 f 1 2 B2 a C3 a D2 a E4 a F', 'rwmsg t - A2 f 0 2 B2 a C'] + each_(0x18) + ['rwdo hurry', 'rwmsg t - A2 a a B2', 'rwput where 4', 'rwdo shown', 'rwput where 3', 'rwdo shown', 'rwmsg t - a a A2', 'rwput where 1', 'rwdo shown',
               'rwput where 2', 'rwdo shown'] +
              ['rwmsg t - A3 %s B2 a C' % tag(2, v, group=0) for v in ('64', '65', 'c8')] +
              ['rwmsg t - A2 a B2 a C2 a %s B2' % LARGE, 'rwmsg t - A2 f 1 2 %s B' % LARGE, 'rwmsg t - A2 f 0 2 %s B' % LARGE,
               'rwmsg t - A2 %s B' % tag(2, 'c8', group=3), 'rwput most 0', 'rwdo hurry', 'rwmsg t - A2 B2', 'rwput most 3', 'rwmsg t cmn_fileformat_ask A3 e 1 6 2 0 B'], None))
    # a number: the file select's own messages, with one the caller gives; and the tag's every shape
    number = lambda digits, which, value, word=0: tag(5, '%x' % (digits | which << 8), '%x' % value, 'cd%02x' % word)
    given = ['0', '1', '270f', 'ffff']
    c.append((MADE + [o for m in ('T_FileNumber_00', 'T_FileNumber_Hard_00', 'T_Rupee_00') for n in given for o in ('rwput n0 ' + n, 'rwmsg t Mn_FileSelectT/' + m)] + each_(8) +
              ['rwput n0 8000', 'rwput n3 7fff'] + ['rwmsg t - A2 %s B2' % number(d, w, v) for d in range(7) for w, v in ((0, 0xFFFF), (3, 0x8000), (0, 0), (0, 42), (9, 0x7FFF))] +
              ['rwmsg t - A2 %s' % number(1, 0, 7), 'rwmsg t - %s' % number(1, 0, 7), 'rwmsg t - %s %s B' % (number(1, 0, 7), number(3, 3, 0xFFFF)), 'rwmsg t - A2 %s B' % number(1, 0, 7, 3)] + each_(8), None))
    c += [(MADE + [o], stop) for o, stop in (('rwmsg t - A2 %s B' % number(1, 0, 0xFFFF, 1), 'notported@17919c'), ('rwmsg t - A2 %s B' % number(1, 4, 0xFFFF), 'ours@179500'),
                                             ('rwmsg t - A2 e 1 5 40 1 0', 'fault@10e4cc'), ('rwmsg t - A2 e 1 7 40 1 0', 'fault@10e4cc'))]
    c.append((MADE + ['rwput room 1a', 'rwmsg t - A2 %s' % number(5, 0, 0x7FFF)], 'ours@178b2c'))
    c.append((MADE + ['rwput m70 4', 'rwmsg t - A2 %s B' % tag(4)], 'notported@17a040'))
    # what no game message is
    c += [(MADE + [o], stop) for o, stop in (
        ('rwmsg t -', 'fault@178f5c'), ('rwmsg i - A41', 'ours@178954'), ('rwmsg i - A40', 'ours@1789bc'), ('rwmsg t - A1C0', 'fault@178858'),
        ('rwmsg t - A2 %s' % tag(0), 'notported@584084'), ('rwmsg t - A2 %s B' % tag(0, group=2), 'notported@17988c'), ('rwmsg i - A2 %s B' % tag(0, group=2), 'notported@17988c'))]
    # a long message's pieces, put at every kind of place
    c.append((MADE + ['rwmsg t - ' + ' '.join(['A1F a'] * 12)] + ['rwdo piece %x' % n for n in (0, 0x100, 0x200, 0x300, 0x380, 0, 0, 0)] +
              ['rwput length 0', 'rwdo piece 0', 'rwmsg t - A7F a B100 C80', 'rwdo piece 0', 'rwmsg t - ' + ' '.join(['A1F a'] * 12), 'rwput length 40', 'rwdo hurry',
               'rwmsg t - A80', 'rwput room 80', 'rwmsg t - B9 a B9 a B9 a B22', 'rwput room 400', 'rwmsg t - ' + ' '.join(['A1F a'] * 24), 'rwdo piece 200', 'rwmsg t - ' + ' '.join(['A1F a'] * 24), 'rwdo piece 300'], None))
    # written letter by letter with a name plate, its sounds heard; more than its lines; a pause; a time to stay; a last letter
    # that waits; and with no text
    c.append((MADE + ['rwmsg t - 20 3000 9 a B C a D a E a F', 'rwput plate 1'] + each_(0x40) + ['rwdo hurry', 'rwmsg t - A2 B'] + each_(8) +
              ['rwput letters 0'] + each_(8) + ['rwdo hurry', 'rwput letters 1', 'rwdo talkn', 'rwput letters 0', 'rwdo talkn', 'rwput letters 1',
               'rwmsg t - A2 a B a C a D a E', 'rwput id 3'] + each_(12) + ['rwput id 5', 'rwdo hurry'] + each_(3) + ['rwmsg t - A2 B', 'rwput id 5', 'rwdo hurry'] +
              ['rwmsg t - A2 %s B2' % tag(7, '4')] + each_(0x18) + ['rwdo hurry', 'rwmsg t - A2 %s B2' % tag(14)] + each_(0xC) + ['rwdo hurry'] +
              ['rwmsg t - A2 %s %s B2' % (tag(7, '3'), tag(14))] + each_(0x18) +
              ['rwmsg t - A2 a B a C a D a %s' % tag(7, '3')] + each_(0x1C) + ['rwput begun 0'] + each_(6) + ['rwdo hurry', 'rwput text 0', 'rwdo write'], None))
    c.append((MADE + ['rwmsg t - A2 a B a C a D a %s' % tag(7, '3')] + each_(0x30), 'notported@179664'))
    c.append((MADE + ['rwmsg t - ' + ' '.join(['A1F a'] * 12), 'rwput where e0', 'rwput bytes 400'] + each_(12) + ['rwput where e0', 'rwput page 0', 'rwput bytes 400', 'rwput fit 1'] + each_(3) +
              ['rwput fit 0', 'rwput page 0', 'rwput where 100', 'rwput bytes 400', 'rwput plate 1'] + each_(6), None))
    return c


def window_cases():
    c = []
    # the menus' stack, the node's way back in from every state, and the inputs' list
    c.append((MADE + ['rwput open 20', 'rwdo push 4', 'rwput open 0', 'rwdo top 0', 'rwdo top 1', 'rwdo touch 0', 'rwdo touch 1'] + ['rwdo push %x' % i for i in (0, 1, 1, 2, 2, 3, 3, 4, 4, 0, 1, 2)] +
              ['rwdo top 0', 'rwdo top 1', 'rwdo touch 1', 'rwput open 20', 'rwdo push 4', 'rwput open 1', 'rwdo top 1', 'rwdo touch 1', 'rwdo touch 0', 'rwput open 0'] +
              [o for state in range(5) for then in range(5) for o in ('rwput node %x' % state, 'rwput next %x' % then, 'rwdo back')] +
              ['rwput node 0', 'rwput next 0', 'rwdo input 1', 'rwdo input 0', 'rwdo input 0', 'rwdo ask', 'rwdo ask', 'rzput 9c0 0', 'rwdo ask 0', 'rwdo ask'], None))
    c.append((MADE + ['rwmsg n cmn_fileformat_formatted'] + IN + ['rwdo leave'] + f(3) + ['rwdo back'] + f(0x14) + ['rwdo leave', 'rwdo back'] + f(0x14) +
              ['rwdo close'] + f(3) + ['rwdo close'] + f(0x14) + ['rwdo close', 'rwdo siconend', 'rwput node 1', 'rwdo close', 'rwput node 3', 'rwput next 2', 'rwdo close'], None))
    # no message by the label: the window shown with what it had, and nothing changed
    c.append((MADE + ['rwdo lost open 2'] + f(4) + ['rwput base 4'] + ['rwdo lost change %x' % i for i in range(1, 6)] + ['rwdo lost open 0'], None))
    c += [(MADE + ['rwdo open %x' % n] + f(4) + [o for i in range(1, 6) for o in ('rwdo input 0', 'rwput base 4', 'rwdo change %x' % i)] + f(4), None) for n in (0, 2)]
    # shown while a fader is at work: nothing is written till it is done; the save asked to be deleted with its archive open
    c.append((SCENE + q(NONE) + ['rzframe', 'ftake 0', 'ftrees', 'rzput room 0', 'rwmsg n - A3 B2'] + IN + f(8) + ['rzput 9c0 0', 'rzq bsput 9b8 0 1 0 0', 'rwdo ask'], None))
    # the save's icon: twice round and gone by itself; until it is told; and every way its animation can stand as it is told
    icon = ['rwmsg n cmn_fileformat_formatting'] + IN
    c.append((MADE + icon + ['rwdo icon 2'] + f(0xC8) + ['rwdo icon 0', 'rwdo icon 0', 'rwdo icon 1', 'rwdo iconend'] + f(0x5A) +
              ['rwdo iconend', 'rwdo sicon', 'rwdo sicon'] + f(0x1E) + ['rwdo sicon', 'rwdo siconend', 'rwdo siconend'] + f(0x5A) + ['rwdo sicon'] + f(3) + ['rwdo close'] +
              f(0x14) + ['rwdo close'], None))
    ways = []
    for now, was, end in [(1, 0, 10), (0, -1, 10), (1, -1, 10), (-2, -1, 10), (-1, 0, 10), (-1, -3, 10), (1, 5, 10), (-1, 5, 10), (1, 5, 3), (-1, 5, 3), (-3, -1, 10), (-3, -1, -2),
                          (3, -1, -.5), (-3, -1, -.5), (-2, -1, -1), (3, 5, 5), (-3, 5, 5), (1, NAN, 5), (-1, NAN, 5), (1, 2, NAN), (-1, 2, NAN), (-2, -1, NAN)]:
        ways += ['rwput sicon 3', 'rwput sindex 8', 'rwput plays 1'] + ['rwput %s %s' % (n, v if v == NAN else bits(v)) for n, v in (('frame', now), ('was', was), ('end_', end))] + STEP
    ways += ['rwput sicon 3', 'rwput sindex 8', 'rwput plays 0'] + STEP
    for speed, now, loops in [(-1, 1, 0), (-1, 0, 0), (NAN, 1, 0), (NAN, 0, 0), (1, 1, 1), (1, 1, 0)]:
        ways += ['rwput sicon 1', 'rwput sindex 7', 'rwput speed %s' % (speed if speed == NAN else bits(speed)), 'rwput frame ' + bits(now), 'rwput loops %x' % loops] + STEP
    for turns, index, plays, rounds in [(1, 0xFFFF, 0, 0), (3, 8, 1, 3), (3, 8, 1, 2), (3, 8, 0, 3)]:
        ways += ['rwput sicon 2', 'rwput turns %x' % turns, 'rwput sindex %x' % index, 'rwput plays %x' % plays, 'rwput round %x' % rounds] + STEP
    c.append((MADE + icon + ways, None))
    # large letters and back; a page whole at once with the window's Action; gone at its end; a time to stay; a least time
    c.append((MADE + ['rwmsg n - A3 %s B2' % LARGE] + IN + f(0x14) + ['rwput base 4', 'rwmsg c - A3 %s B2' % tag(15)] + f(0x40) + ['rwput base 1', 'rwmsg c - A', 'rwput base 4', 'rwmsg c - A3 %s' % LARGE] + f(4) + ['rwput base 4', 'rwmsg c - A3 %s' % LARGE] + f(4), None))
    c.append((MADE + ['rzput room 8', 'rwput whole 1', 'rwmsg n - A3 %s B2' % tag(15)] + IN + f(0x60) + ['rwdo log 1', 'rwdo step', 'rwdo log 0'], None))
    c.append((MADE + ['rwput gone 1', 'rwmsg n - A3 %s B2' % tag(7, '20')] + IN + f(0x60) + f(1, A) + f(0x1E), None))
    c.append((MADE + ['rwput least 20', 'rwmsg n - A3 B2'] + IN + f(0x40) + f(1, A) + f(0x1E), None))
    c.append((MADE + ['rwmsg n - A3 a B2 a C2 a D2'] + IN + f(0x1E) + f(1, A) + f(0x1E), 'notported@429fcc'))
    # touched anywhere: written whole
    c.append((MADE + ['rwmsg n cmn_fileformat_ask'] + IN + f(0x20) + f(1, 0, 0, TOUCHED) + f(3, 0, 0, TOUCH) + f(0x20), None))
    # three choices and four, five asked of room for four, and one: moved round both ways, from none chosen, and taken
    for n in (3, 4, 5, 1):
        o = MADE + ['rwmsg n cmn_CatchInsect_catch_bee A3 e 1 6 2 %x' % n]
        if n < 5:
            o += IN + f(0x40) + [x for m in MOVES for x in f(1, m) + f(9)] + [x for m in (DOWN, UP, A, B) for x in ['rwput at ff'] + f(1) + f(1, m) + f(9)]
            o += f(1, A) + f(0x40) + ['rwput base 4', 'rwmsg c cmn_fileformat_ask'] + f(0x20) + ['rwdo leave'] + f(0x14)
        c.append((o, 'fault@1788e4' if n == 5 else None))
    c.append((MADE + ['rwmsg n f cmn_fileformat_ask A3 e 1 6 2 2'], 'fault@58288c'))
    # the second question: B takes no answer there
    c.append((MADE + ['rwmsg n cmn_fileformat_confirm'] + IN + f(0x88) + f(1, B) + f(9) + f(1, DOWN) + f(9) + f(1, B) + f(9), None))
    # the machines in states of their own choosing: the buttons coming in with another count, and with no animation; a question under
    # another menu
    asked = MADE + ['rwmsg n cmn_fileformat_ask'] + IN
    ask = asked + f(1, A) + f(1)
    c.append((asked + ['rwput choices 5'] + f(1, A) + f(0x30) + ['rwput bcan 0'] + f(1, A) + f(3) + ['rwput bcan 1', 'rwput count 1', 'rwput inner 0'] + f(1, B) +
              ['rwput inner 1', 'rwput count 2'] + f(3) + ['rwdo leave'] + f(0x14), None))
    c.append((asked + f(1, A) + f(8) + ['rwput two ffff'] + f(0x20) + f(1, A) + f(0x28) + ['rwput base 4', 'rwmsg c - A3', 'rwput shown 0'] + f(8) +
              ['rwput shown 1', 'rwput base 4', 'rwmsg c - A3', 'rwput two ffff'] + f(8), None))
    c.append((asked + f(1, A) + f(0x30) + ['rwdo leave'] + f(1) + ['rwput two ffff'] + f(0x14), None))
    c.append((asked + f(1, A) + f(0x30) + ['rwdo leave'] + f(1) + ['rwput sindex 3', 'rwput speed bc23d70a'] + f(0x20), None))   # out before its buttons are
    c.append((MADE + ['rwmsg n - A3 B2'] + IN + ['rwput end 1', 'rwdo step', 'rwdo step'] + f(8), None))
    c += [(asked + ['rwput begun 0', 'rwput end 1', 'rwput left 9'] + f(0xC) + f(1, A) + f(0x20), 'notported@429fcc'),
          (asked + f(4) + ['rwput base 2', 'rwput end 1', 'rwput left 9'] + f(1, A) + f(0x20), 'notported@429fcc')]
    c.append((MADE + ['rwput box 0', 'rwmsg n - A3 B2'] + IN + f(0x20), None))
    for put in (['rwput count 0'], ['rwput count 5'], ['rwput choices 5'], ['rwput choices 7'], ['rwput bcan 0'], ['rwput loop ffff']):
        c.append((ask + put + f(0x30) + f(1, DOWN) + f(9) + f(1, UP) + f(9) + f(1, A) + f(0x18), None))
    c.append((ask + f(0x28) + f(1, DOWN) + ['rwput at ff', 'rwdo push 1', 'rwdo step', 'rwput open 1', 'rwdo step', 'rwdo chosen', 'rwput at ff', 'rwdo chosen'] + [o for s in (0, 2, 4) for o in ['rwput bstate %x' % s, 'rwput bplay ffff'] + f(2)] +
              ['rwput cancel 1', 'rwdo text 0 0', 'rwput cancel 0', 'rwdo text 0 0', 'rwput inner 0', 'rwdo text 0 0', 'rwput inner 1', 'rwdo text 0 4', 'rwdo text 1 1', 'rwput btext 0', 'rwdo text 0 0'], None))
    # no world there, and one of a kind without the sounds of talking
    c += [(UI[:-1] + ['rwinit', 'rzwin'] + k + ['rzwslot w 14', 'rzwslot w 2c'], None) for k in ([], ['rzwin 0'])]
    c.append((MADE + ['rzput room 8', 'rwmsg n - A3 B2'] + IN + f(0x10) + ['rwdo leave'] + f(0x14), None))
    # no text box, and no icon
    c.append((MADE + ['rwmsg n - A3 %s %s B2' % (tag(15), LARGE), 'rwput box 0', 'rwput whole 1'] + IN + f(0x30) + ['rwdo leave'] + f(0x14), None))
    c.append((MADE + ['rwmsg n - A3 B2', 'rwput icon 0'] + IN + f(0x30) + ['rwdo leave'] + f(0x14), None))
    return c


def sound_cases():
    talk = ['rwdo talk %x %x' % (a, k) for a in (0, 1) for k in (0, 1, 2)]
    kinds = [o for w in (0, 1, 2, 0xFFFF) for d in (0, 1) for t in talk for o in ('rwput s74 %x' % w, 'rwput s7c %x' % d, t)]
    ends = [o for k in (0, 1, 0xFFFF) for o in ('rwput s76 %x' % k, 'rwput s80 1', 'rwdo talkend')]
    c = [(MADE + kinds + ends + ['slab SE_S_TALK_DECIDE_YES', 'spool 1 5 0 0'] + ends, None)]
    c.append((MADE + ['rwdo low', 'smove 0 0', 'rwdo low', 'rwdo talkend', 'sm3 0 6a 1', 'rwdo low', 'sm3 0 6a 0', 'smove 1 0', 'sm3 1 6c 1', 'rwdo low', 'sm3 1 6c 0', 'rwdo low',
                      'rwdo talk 0 1', 'rwdo talkend'], None))
    return c


def other_cases():
    """The window of another kind, its name plate and its sounds, and the one without buttons."""
    room = start_up.WHOLE_START + q(['bsfill']) + ['rtask 80000', 'rzinit', 'rwinit'] + SOUNDS + ['rzput room 0']
    plain, bare = room + ['rwuse 0'], room + ['rwuse B']
    whole = lambda text: ['rwmsg n ' + text] + IN + f(0x60) + f(1, A) + f(0x28) + f(1, A) + f(0x40)
    c = []
    for r in (0, 8):
        c.append((plain + ['rzput room %x' % r] + whole('cmn_fileformat_ask') + ['rwput base 4', 'rwmsg c - A3 %s B4' % tag(15)] + f(8) + ['rwdo log 1', 'rwdo step', 'rwdo log 0'] + f(0x58) + f(1, A) + f(0x20) +
                  ['rwdo leave'] + f(0x20), None))
    c.append((plain + whole('cmn_fileformat_ask') + ['rwdo leave'] + f(0x20) + ['rwdo back'] + f(4) + ['rwput loop ffff', 'rwdo leave'] + f(0x20), None))
    c.append((bare + whole('- A3 %s B4' % tag(15)) + ['rwdo leave'] + f(0x20), None))
    c.append((bare + ['rwmsg n cmn_fileformat_ask'] + IN + f(0x100) + ['rwput base 4', 'rwmsg c - A3'] + f(0x20) + ['rwput base 5'] + f(3) + ['rwput base 3', 'rwput at 0'] + f(3), None))
    return c


SCENE_FUNCTIONS = [(0x0037AF34, 96), (0x0037AF94, 48), (0x0037AFC4, 56), (0x0037B054, 44), (0x0037B0AC, 60), (0x0037B0E8, 60),
                   (0x0037B124, 80), (0x0037B174, 76), (0x0037B1C0, 32), (0x0037B1E0, 16), (0x0037B1F4, 32), (0x0037B214, 16),
                   (0x0037B224, 16), (0x0037B234, 32), (0x0037B254, 100), (0x00440EF8, 8), (0x005473D0, 16), (0x005473E0, 24),
                   (0x005473F8, 12)]
# 0x00179BC4 and 0x0017A190 are ported in part: the pieces that run (docs/first-scene.md, "What is left")
WINDOW_FUNCTIONS = [(0x0012F464, 112), (0x0016656C, 180), (0x001787B4, 296), (0x001788DC, 16), (0x001788EC, 508), (0x00178B54, 8),
                    (0x00178B5C, 380), (0x00178DB0, 400), (0x00178F40, 452), (0x00178AE8, 108), (0x00179104, 140), (0x001794DC, 392),
                    (0x00179BC4, 116), (0x00179C68, 188), (0x00179EA8, 16), (0x00179FA0, 16), (0x0017A034, 12), (0x0017A050, 100), (0x0017A0C0, 16),
                    (0x0017A0F8, 16), (0x0017A134, 16), (0x0017A170, 12), (0x0017A190, 240), (0x0017A2EC, 524), (0x001B6C24, 8),
                    (0x001B6C2C, 184), (0x00231320, 32), (0x002313C4, 24), (0x00254E18, 120), (0x00254E90, 60), (0x00254ED8, 36),
                    (0x0025B8E0, 8), (0x0025B8E8, 20), (0x0029733C, 136), (0x002DF63C, 60), (0x002DF678, 96), (0x002DF6D8, 56),
                    (0x002DF710, 128), (0x002DF80C, 120), (0x002DF884, 120), (0x002DF94C, 120), (0x002DF9C4, 120), (0x002DFA3C, 128),
                    (0x002DFABC, 120), (0x00425954, 72), (0x0042599C, 72), (0x00425A04, 48), (0x00425A34, 240), (0x00425B24, 36),
                    (0x00425B48, 72), (0x00425B94, 24), (0x00425BAC, 32), (0x00425BCC, 32), (0x00425BEC, 76), (0x00425C38, 144),
                    (0x004288B0, 60), (0x004288EC, 64), (0x0042892C, 28), (0x00428948, 32), (0x00428968, 12), (0x0042A064, 192),
                    (0x00440C18, 48), (0x00440C48, 120), (0x00440CC0, 36), (0x00440CE4, 28), (0x00440D04, 304), (0x00440E38, 36),
                    (0x00440E6C, 116), (0x00440EE8, 12), (0x00440F14, 12), (0x00440F20, 20), (0x00440F34, 156), (0x00440FD0, 508),
                    (0x004411D0, 36), (0x004411F4, 32), (0x0044121C, 92), (0x00441278, 24), (0x00441298, 68), (0x004412DC, 84),
                    (0x00473148, 800), (0x00473468, 92), (0x004734C4, 84), (0x004877DC, 76), (0x00487828, 208), (0x004878F8, 56),
                    (0x00487930, 88), (0x0048798C, 128), (0x00487A0C, 104), (0x00487A74, 20), (0x00487A88, 116), (0x00487C00, 32),
                    (0x00487C28, 60), (0x00487C64, 20), (0x00487C78, 348), (0x00487DD4, 160), (0x00487E74, 60), (0x00487EB0, 40),
                    (0x00487EE0, 36), (0x00487F04, 48), (0x0048817C, 140), (0x004B9660, 64), (0x004B96A0, 80), (0x004C4218, 80),
                    (0x004EC690, 168), (0x004EC8E8, 160), (0x00522828, 124), (0x005228A4, 56), (0x00524708, 112), (0x005702A0, 28),
                    (0x00573BF4, 8), (0x00573C0C, 8), (0x00573C1C, 8), (0x00573C24, 48), (0x00573C54, 8), (0x00573C5C, 48),
                    (0x0057CB54, 60), (0x0057CB90, 16), (0x0057CBA0, 40), (0x0057CBC8, 40)]


_w, _runs = start_up._w, start_up._waive_runs


def bound(*lookups):
    """An entry of an array looked up, the first when it is past the count: `lookups` are the compare's conditional words, and the last
    of them the one for past the count."""
    return [(a, 'failed') for held, _ in lookups for a in held] + [(a, 'held') for _, past in lookups for a in past]


# Read from the original's code, what no input can make it do.
DEAD = (
    _w('a tag just found is looked at again: it is there', (0x001789F8, 'failed'), (0x00178AA0, 'held'), (0x00178BC8, 'failed'), (0x00178E20, 'held'), (0x00178FCC, 'held'),
       (0x0017A3D0, 'failed'), (0x0017A3D4, 'held'), (0x0042A0E0, 'held')) +
    _w('from is never above from + 0x80 or more', (0x00178848, 'failed'), (0x0017884C, 'held')) +
    _w('0x001787B4 is called for the outer writer only (0x001788EC, 0x00179664)', (0x00178818, 'held')) +
    _w('0x00178DB0 is called by 0x001787B4 only, so for the outer writer', (0x00178EA4, 'failed'), (0x00178EA8, 'failed'), (0x00178EAC, 'held'),
       (0x0017911C, 'failed')) +
    _w('a tag has eight bytes at least, inside the text', (0x00179120, 'held'), (0x0017913C, 'failed')) +
    _w('only a number is put in here, and it has a digit at least', (0x00178AEC, 'held'), (0x00178AF0, 'held')) +
    _w('the menus are looked at in pairs, one alone first when they are odd: that loop goes round once', (0x001665A8, 'held')) +
    _w('the place where a menu was found is 0 or more', (0x001665E4, 'failed')) +
    _w('a loop over the four buttons, or a count cut to them', (0x004412B8, 'failed'), (0x004879E4, 'failed'), (0x00487CD8, 'held')) +
    _w('the count was put to two, three or four just before', (0x00487CE0, 'held')) +
    _w('the page goes by itself only with letters on it: the place is not 0 (+0x2B is cleared at 0)', (0x0017A278, 'failed'), (0x0017A27C, 'failed')) +
    _w('0x0054030C found a machine in the list just before', (0x00297358, 'held'), (0x00297374, 'held')) +
    _w('0x00487EB0 is entered from Reset only, which a window goes to when it has buttons (0x0057CB90)', (0x00487EB8, 'held'), (0x00487ED0, 'run')) +
    _w('a number has fewer than 0x40000 digits', (0x00179598, 'failed'), (0x0017959C, 'run'), (0x00179604, 'failed'), (0x00179608, 'run')) +
    _w('the name put for no name ends', (0x00179CCC, 'failed'), (0x00179CD0, 'run'), (0x00179CD8, 'failed'), (0x00179CDC, 'run'), (0x00179CF0, 'held')))
WAIVE = (
    # an entry looked up by an index its own caller keeps below the count: the layout's animations, the buttons, the answers, the open menus,
    # the second machine's nodes, which its constructor makes two
    bound(((0x0042596C, 0x00425970, 0x00425974), (0x00425978,)), ((0x004259B4, 0x004259B8, 0x004259BC), (0x004259C0,)), ((0x00425B60, 0x00425B64, 0x00425B68), (0x00425B6C,)),
          ((0x00473278, 0x0047327C, 0x00473280), (0x00473284,)), ((0x0047331C, 0x00473320, 0x00473324), (0x00473328,)), ((0x0047333C, 0x00473340, 0x00473344), (0x00473348,)),
          ((0x004733B4, 0x004733B8), ()), ((0x004877F8, 0x004877FC, 0x00487800), (0x00487804,)), ((0x004879C4, 0x004879C8), ()), ((0x00487A4C, 0x00487A50, 0x00487A54), (0x00487A58,)),
          ((0x001790B8, 0x001790C0), (0x001790BC,)), ((0x004410AC, 0x004410B0), (0x004410B4,)), ((0x005702AC, 0x005702B0), (0x005702B4,)), ((0x00487DF0,), ()),
          ((0x0057CBB8,), ()), ((0x0057CBE0,), ()), ((0x00522844, 0x0052284C, 0x00522868, 0x0052286C), (0x00522848, 0x00522870)), ((0x005228BC, 0x005228C0), (0x005228C4,)),
          ((0x002973A8, 0x002973AC), (0x002973B4,))) +
    # a tag that is all of the text: the original goes round for ever, and ours stops (docs/fixes.md)
    [(0x00178EC4, 'failed'), (0x00178ECC, 'failed')] + _runs(0x00178ED0, 0x00178EDC) +
    # a handler that is a virtual function: no table of the game's has one here, and ours, C++ member pointers, cannot hold the original's
    [(0x00440C78, 'failed'), (0x00473180, 'failed'), (0x0048785C, 'failed')] + _runs(0x00440C7C, 0x00440C80) + _runs(0x00473184, 0x0047318C) + _runs(0x00487860, 0x00487868) +
    # what follows a function that is not ported (docs/first-scene.md, "What is left")
    _runs(0x00178FF4, 0x00178FFC) + _runs(0x00440EBC, 0x00440EC8) +
    # the empty name is made at its first use, by the C++ library's guard; and the StreetPass play is not there before a room is
    [(0x00179C00, 'held'), (0x00179EB4, 'failed'), (0x00179FAC, 'failed'), (0x0017A0CC, 'failed'), (0x0017A104, 'failed'), (0x0017A140, 'failed')] +
    # the texts and the tables of jumps between the code, which are not code
    _runs(0x00178CC4, 0x00178CD4) + _runs(0x00178E68, 0x00178E94) + _runs(0x0017962C, 0x00179660) + _runs(0x0017A4D4, 0x0017A4F4) + _runs(0x00254E7C, 0x00254E88) + _runs(0x002DF77C, 0x002DF780) + _runs(0x002DF870, 0x002DF874) +
    _runs(0x002DF8E8, 0x002DF8EC) + _runs(0x002DF9B0, 0x002DF9B4) + _runs(0x002DFA28, 0x002DFA2C) + _runs(0x002DFAA8, 0x002DFAAC) + _runs(0x002DFB20, 0x002DFB24) +
    _runs(0x00425AD8, 0x00425AEC) + _runs(0x00425AF8, 0x00425B20) + _runs(0x00487DB4, 0x00487DC8) + _runs(0x00487E5C, 0x00487E6C) + _runs(0x004EC710, 0x004EC730) +
    _runs(0x004EC960, 0x004EC970) + _runs(0x004EC978, 0x004EC984))


@test('startup_question', sources=startup_run.SOURCES + ME)
def question(c):
    startup_run.run(c, 'startup_question', [(NORMAL, o, s) for o, s in scene_cases()], functions=SCENE_FUNCTIONS, start=SCENE)


@test('startup_question_window', sources=startup_run.SOURCES + ME)
def question_window(c):
    startup_run.run(c, 'startup_question_window', [(NORMAL, o, s) for o, s in writer_cases() + window_cases() + sound_cases() + other_cases()], functions=WINDOW_FUNCTIONS,
                    dead=DEAD, waive=WAIVE, start=SCENE)
