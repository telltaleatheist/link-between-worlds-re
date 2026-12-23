"""The file select's top screen, which shows what a file holds (src/game/common/file_select_info.cpp; docs/file-select.md), against
the original in Unicorn ('rtitle', tests/objects/startup_file_info.py). Every save here is made up by the case."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_select import ALONE_MADE, COMMON, MADE, ME as TITLE, NORMAL, SLOT, T, put, run, text, word  # noqa: E402
from test_startup import _ran, _w  # noqa: E402

ME = TITLE + ['tests/differential/test_file_info.py']
KIND, PLACE, SWORD, SHIELD, CLOTHES, RUPEES, NAME, HARD, HARD_OPEN = 0, 0xC, 0xC8, 0xC9, 0xE7, 0x18E, 0xD60, 0xD76, COMMON + 8


def wide(s):
    return s.encode('utf-16-le').hex()


def file(i, kind=3, number=5, sword=2, shield=2, clothes=2, rupees=0, place='LocationName/loc_name_linkhouse', name='Link', hard=0):
    """File i of a save of the test's own."""
    label = place.encode() + b'\0' if isinstance(place, str) else place
    return [put(SLOT[i] + KIND, *word(kind), *word(number)), put(SLOT[i] + PLACE, *label), put(SLOT[i] + SWORD, sword, shield),
            put(SLOT[i] + CLOTHES, clothes), put(SLOT[i] + RUPEES, rupees & 0xFF, rupees >> 8), put(SLOT[i] + HARD, hard),
            put(SLOT[i] + NAME, *(name.encode('utf-16-le') + b'\0\0'))]


def empty(i):
    return file(i, 8, 0, 0, 0, 2, 0, '', '')


FILES = file(0) + file(1, 0, 0, 5, 3, 4, 9999, hard=1) + empty(2) + [put(HARD_OPEN, 0)]
READY = ALONE_MADE + FILES
LAYOUT = text('Mn_FileSelectT')


PICTURES = ('P_Sword_00', 'P_Shield_00', 'P_HardModeAttention_01', 'N_AttentionText_00')
STATE_PARTS = ((0x45D9A8, 0x45DBA0), (0x45DBB0, 0x45DBF4), (0x45DBF8, 0x45DC30), (0x45DC34, 0x45DCA4), (0x45E248, 0x45E280), (0x45E284, 0x45E3BC),
               (0x45E3D8, 0x45E404), (0x45E408, 0x45E420), (0x45E424, 0x45E494), (0x45E49C, 0x45E4A8), (0x45E4AC, 0x45E5B8), (0x45E5C4, 0x45E644))
STATE_FUNCTIONS = [(a, b - a) for a, b in STATE_PARTS]
VIRTUAL = 'no handler of the three machines is virtual, and none has an exit handler (the table at 0x006A5E3C)'
MADE_WAIVE = (_w(VIRTUAL, *[w for a, n in ((0x66D7C8, 2), (0x66D7E8, 2), (0x66D88C, 2), (0x66D8AC, 2)) for w in ((a, 'failed'), *_ran(a + 4, a + 4 * n + 4))])
              + _w('the first table has two entries a state, an even count (0x0066D8E4 doubles it)', (0x66D918, 'failed'), *_ran(0x66D91C, 0x66D92C), (0x66D930, 'held')))
STATE_WAIVE = (_w(VIRTUAL, (0x45D9D8, 'failed'), *_ran(0x45D9DC, 0x45D9E4), (0x45DA38, 'failed'), *_ran(0x45DA3C, 0x45DA48), (0x45DAA0, 'failed'),
                  *_ran(0x45DAA4, 0x45DAB0))
               + _w('the function set it to 0 at 0x0045DAEC, and nothing writes it since', (0x45DB30, 'held')))
SLASH = 'the text looked for is the constant "/", one character long, and what it is looked for in is never that very text'
LENGTH = 'a text\'s end is found at 0x40000 or before (the loop above ends past it), so it never counts as longer there'
PARTS_WAIVE = (
    _w('the room was just found to be used up (0x0058380C, 0x0058388C), and is the same number read again', (0x583828, 'held'), (0x5838B4, 'held'),
       *_ran(0x583864, 0x583874), *_ran(0x5838F0, 0x583900))
    + _w('a tag\'s own address, never null', (0x583888, 'failed'))
    + _w(LENGTH, (0x582438, 'failed'), (0x5825D8, 'failed'), (0x582654, 'failed'))
    + _w(SLASH, (0x58246C, 'failed'), (0x582470, 'run'), (0x582478, 'failed'), (0x58247C, 'run'), (0x5824DC, 'held'), (0x5824E4, 'held'), (0x5824E8, 'held'),
         (0x5824EC, 'held'), (0x5824F8, 'held'), (0x582524, 'held'), (0x582538, 'held'))
    + _w('the slash is looked for only before the text\'s end (0x00582554)', (0x582508, 'held'), (0x58250C, 'held'), (0x582510, 'held'), (0x582518, 'held'))
    + _w('what follows the slash begins at or before the text\'s end, and with no slash at its start', (0x582660, 'failed'), (0x582664, 'failed'),
         (0x582668, 'held'), (0x582678, 'held'), (0x58267C, 'failed'))
    + _w('the font was just found to be there (0x00569330)', (0x569358, 'held')))


def renamed(pane, to):
    return 'rename %s %s %s' % (LAYOUT, text(pane), text(to))


IN = T('icall 24', 'iplace 3 3')   # the screen in place, as the scene leaves it once it has come in
MADE_FUNCTIONS = [(0x45E644, 0x400), (0x45EAEC, 0x45EFE8 - 0x45EAEC), (0x45F0E4, 0x30), (0x66D78C, 0x66D8CC - 0x66D78C), (0x66D8D0, 0x66DA20 - 0x66D8D0)]
# Too little room for: the text writer, the layout's holder, its parts, its animations.
ROOM = ((0x180, '1673e4'), (0x200, '4045e0'), (0x1CA0, '1677bc'), (0x13B50, '41e634'))
SETUP_ROOM = ((0, 3, 'fault@66d94c'), (0x40, 3, 'fault@66d98c'), (0x50, 4, 'fault@66d9b0'), (0x80, 3, None))
BOXES = ('T_FileNumber_00', 'T_Rupy_00', 'T_SavePlace_00', 'T_HardModeAttention_00')
PANES = ('N_AttentionText_00', 'P_HardModeAttention_01', 'T_HardModeAttention_01')


@test('file_info_made', sources=startup_run.SOURCES + ME)
def file_info_made(c):
    """The screen (0x0045E644) made alone, with the player's layout: every block of it; each pane it looks for not there, and each
    text box a pane of another kind; too little room; and its machines' change of state (0x0066D78C) on states made up."""
    cases = [(NORMAL, ALONE_MADE + T('screen 6'), None)]
    cases += [(NORMAL, ALONE_MADE + T(*[renamed(p, 'x') for p in BOXES + PANES], 'screen 6'), None),
              (NORMAL, ALONE_MADE + T(*[o for i, p in enumerate(BOXES) for o in (renamed(p, 'x'), renamed(PICTURES[i], p))], 'screen 6'), None),
              (NORMAL, ALONE_MADE + T(renamed(BOXES[3], 'x'), renamed(PICTURES[0], BOXES[3]), 'screen 6'), None)]
    cases += [(NORMAL, ALONE_MADE + ['rfill %x' % n] + T('screen 6'), 'fault@' + at) for n, at in ROOM]
    cases.append((NORMAL, READY + T(*['ichange %x %x %x %s' % (m, a, b, how) for m, n in enumerate((3, 4, 4)) for a in range(n) for b in range(n)
                                      for how in ('x', 'n', 'xn')], *['ichange %x ff 1' % m for m in range(3)]), None))
    cases += [(NORMAL, READY + T('ichange ' + w), 'notported@10beb4') for w in ('0 0 1 l', '1 1 2 xl', '2 0 4 l', '0 1 7 l')]
    # the set-up of a machine (0x0066D8D0) by itself: no states, one, more; too little room for each table and the names
    cases.append((NORMAL, READY + T(*['isetup %x %x' % (m, n) for m, n in enumerate((0, 1, 5))], 'isetup 0 4'), None))
    cases += [(NORMAL, READY + ['rfill %x' % n] + T('isetup 0 %x' % k), at) for n, k, at in SETUP_ROOM]
    run(c, 'file_info_made', cases, functions=MADE_FUNCTIONS, waive=MADE_WAIVE)


@test('file_info_states', sources=startup_run.SOURCES + ME)
def file_info_states(c):
    """The screen at work: each of its three machines from every state to every state, stepped until its animations have ended; a
    file pointed at, left, and another pointed at in every state and at every frame of the first's coming in; the notice through its
    whole turn, coming and going with the hard mode; and what it stops at."""
    cases = [(NORMAL, READY + IN + T('iwalk %x %x %x' % (m, a, n)), None) for m, k in enumerate((3, 4, 4)) for a in range(k) for n in (0, 3)]
    # a file named and not yet played: shown, though it is a new one
    cases.append((NORMAL, READY + file(0, 8, 0) + IN + T('ishow 1', 'ishow 0', 'isteps 1', 'ishow 2', 'ishow 0'), None))
    # pointed at the same file again; at another in each state of the two machines; left in each
    cases.append((NORMAL, READY + IN + T('ishow 0', 'ishow 2', 'ishow 0', 'isteps 2', 'ishow 0', 'isteps 30', 'ishow 0', 'igone', 'ishow 0', 'isteps 30'), None))
    cases.append((NORMAL, READY + IN + T(*[o for a in range(3) for b in range(4) for f in (0, 1, 2) for o in (
        'ito 0 %x' % a, 'ito 1 %x' % b, 'ishow %x' % f, 'isteps 1')], *[o for b in range(4) for o in ('ito 1 %x' % b, 'igone', 'isteps 2')]), None))
    # the state and what it is told: pointed at the same file while it isn't in place
    cases.append((NORMAL, READY + IN + T('ishow 1', *[o for s in range(5) for x in range(5) for o in (
        'ito 0 0', 'ito 1 2', 'iplace %x %x' % (s, x), 'ishow 1')]), None))
    # the screen starts out with file 0, so another first: else it is told nothing new
    for n in (0, 1, 3, 4, 5, 6, 8, 12):
        cases.append((NORMAL, READY + IN + T('ishow 2', 'ishow 0', 'isteps %x' % n, 'ishow 1', 'isteps %x' % n, 'ishow 0', 'isteps 3', 'ishow 1', 'isteps 1',
                                             'igone', 'isteps %x' % n, 'ishow 0', 'isteps %x' % n, 'ishow 2', 'isteps %x' % n, 'ishow 1', 'isteps 30'), None))
    # come in from nothing, told to leave
    cases.append((NORMAL, READY + T('iplace 0 3', 'isteps 6', 'ishow 0', 'isteps 6', 'iplace 3 4', 'isteps 6'), None))
    # the notice: a whole turn of it and into the next, then the hard mode's file made, gone, and the mode closed
    OPEN = [put(SLOT[1] + HARD, 0), put(HARD_OPEN, 1)]
    turn = ['isteps a8', 'iscroll 43be8000 43bf0000', 'isteps 4', 'iscroll 43bf0000 43bf0000', 'isteps 2', 'iscroll 7fc00000 43bf0000',
            'isteps 1', 'iscroll 0 0', 'isteps 2']
    cases.append((NORMAL, READY + OPEN + IN + T(*turn), None))
    for i in range(3):
        cases.append((NORMAL, READY + OPEN + IN + T('isteps 3') + [put(SLOT[i] + HARD, 1)] + T('isteps 30') + [put(SLOT[i] + HARD, 0)] + T('isteps a5') +
                      [put(HARD_OPEN, 0)] + T('isteps 2') + [put(HARD_OPEN, 1)] + T('isteps 1c'), None))
    # each frame handler with the count at its limit
    cases.append((NORMAL, READY + IN + T(*[o for m, s, ns in ((0, 1, (3, 4, 5, 0x80000000)), (2, 0, (0x9F, 0xA0, 0x80000000)), (0, 0, (9,)), (1, 0, (9,)),
                                                              (1, 2, (9,)), (2, 3, (9,))) for n in ns for o in ('ito %x %x' % (m, s), 'iexec %x %x %x' % (m, s, n))]), None))
    cases.append((NORMAL, READY + IN + T('iquiet', 'isteps 3'), None))
    lost = [(('put lose 3', 'ishow 0'), '45e4ac'), (('put lose 3', 'igone'), '45e5c4'), (('ilose 0', 'ishow 0'), '45e4c0'), (('ilose 0', 'igone'), '45e5cc'),
            (('put lose 9', 'ishow 1'), '54d224'), (('put lose 9', 'isteps 1'), '45dafc'), (('ilose 5', 'icall 24'), '569324'),
            (('ilose 8', 'icall 24'), '45e35c'), (('ilose 7', 'icall 24'), '45e394'), (('ilose 6', 'ito 2 0'), '45e470'),
            (('ilose 6', 'iexec 2 1 0'), '45dc50')]
    cases += [(NORMAL, READY + IN + T(*ops), 'fault@' + at) for ops, at in lost]
    run(c, 'file_info_states', cases, functions=STATE_FUNCTIONS, waive=STATE_WAIVE)


@test('file_info_shows', sources=startup_run.SOURCES + ME)
def file_info_shows(c):
    """What the screen shows of a file (0x0045DCB0): every sword, tunic and shield; every kind of place; every place the game has a
    name for, its message read from the player's copy; rupees at each number of digits; a hard mode's file; one empty and one with
    bytes past the last row of everything; with a box, a pane, the text or a message not there; and what it stops at."""
    each = lambda ops: [o for op in ops for o in (op, T('ifill 0')[0])]
    cases = [(NORMAL, READY + IN + each([put(SLOT[0] + at, v) for at in (SWORD, SHIELD, CLOTHES) for v in (0, 1, 2, 3, 4, 5, 6, 0x7F, 0x80, 0xFF, 1)]), None),
             (NORMAL, READY + IN + each([put(SLOT[0] + KIND, *word(k), *word(n)) for k in range(-1, 0x20) for n in (0, 1)] +
                                        [put(SLOT[0] + KIND, *word(k), *word(0)) for k in (0x7FFFFFFF, -0x80000000)]), None),
             (NORMAL, READY + IN + each([put(SLOT[0] + RUPEES, n & 0xFF, n >> 8) for n in (0, 1, 9, 10, 99, 100, 999, 1000, 9999, 10000, 65535)]), None),
             (NORMAL, READY + IN + each([put(SLOT[0] + HARD, v) for v in (0, 1, 2, 0x80, 0xFF, 0)]), None),
             (NORMAL, READY + IN + T('iplaces 0 ' + text('LocationName'), 'iplaces 2 ' + text('LocationName')), None)]
    # the three files one after another, each with its own of everything
    cases.append((NORMAL, READY + IN + T('ifill 0', 'ifill 1', 'ifill 2', 'ifill 1', 'ifill 0'), None))
    # damaged: every byte of what it shows past any row; a label with no file, no such file or no such label, or that never ends
    # in the 32 bytes the game keeps for it
    bad = file(0, -1, -1, 0xFF, 0xFF, 0xFF, 0xFFFF, name='', hard=0xFF)
    labels = ('', '/', 'LocationName', 'LocationName/', '/loc_name_linkhouse', 'NoSuchFile/loc_name_linkhouse', 'LocationName/none',
              'LocationName/loc_name_linkhouse/', 'LocationName//loc_name_linkhouse', b'A' * 0x3F + b'\0', b'A' * 0x40 + b'/x\0', b'LocationName/' + b'l' * 0x30 + b'\0',
              'LocationName/loc_name_linkhouse')
    cases.append((NORMAL, READY + bad + IN + each([put(SLOT[0] + PLACE, *(n.encode() + b'\0' if isinstance(n, str) else n)) for n in labels]), None))
    # a place with no name, twice; a box not there; a pane; a message
    cases.append((NORMAL, READY + IN + T('ifill 0') + empty(0) + T('ifill 0', 'ifill 0', 'ifill 1'), None))
    cases.append((NORMAL, READY + IN + T(*['inolabel %s %s' % (LAYOUT, text(m)) for m in ('T_FileNumber_00', 'T_Rupee_00')], 'ifill 0', 'ifill 1'), None))
    for k in (2, 3):
        cases.append((NORMAL, READY + IN + T('ilose %x' % k, 'ifill 0', 'ifill 1'), None))
    cases.append((NORMAL, READY + IN + T('ilose b', 'ilose c', 'ifill 0', 'ifill 2', 'ifill 1'), None))
    cases.append((NORMAL, READY + IN + empty(0) + T('ilose 4', 'ifill 0'), None))
    lost = [(('ilose 1', 'ifill 0'), 'fault@45df64'), (('ilose 1', 'ilose 2', 'ifill 0'), 'fault@45dffc'), (('ilose 4', 'ifill 0'), 'fault@45e1bc'),
            (('put lose 9', 'ifill 0'), 'fault@110d50'), (('ilose 9', 'ifill 0'), 'fault@5826dc'), (('iunanswer', 'ifill 0'), 'notported@1788ec')]
    cases += [(NORMAL, READY + IN + T(*ops), at) for ops, at in lost]
    run(c, 'file_info_shows', cases, functions=[(0x45DCB0, 0x45E0A8 - 0x45DCB0), (0x45E104, 0x45E240 - 0x45E104), (0x1788DC, 0x10)],
        waive=_w('the box was just used, at 0x0045E1BC: with none the function has stopped there', (0x45E1E4, 'held')))


F = {'0': 0, '1': 0x3F800000, '-0': 0x80000000, '-1': 0xBF800000, 'big': 0x47000000, 'inf': 0x7F800000, '-inf': 0xFF800000, 'nan': 0x7FC00000}
TAG = '\x0e\x01\x00\x04\u1234\u5678'   # a tag with four bytes of its own
END = '\x0f\x01\x00'


@test('file_info_parts', sources=startup_run.SOURCES + ME)
def file_info_parts(c):
    """What the screen uses of the message and text code: a message's text without its tags (0x00583794), a message found by a path
    (0x005823E0), a text's rectangle in its box (0x00569310, 0x00691454), a text put in the game's text box (0x0012F464), and an animation
    held at a frame (0x002316CC) or moved to one (0x0023194C)."""
    texts = ['', 'A', 'AB', 'ABCDEFG', TAG, 'A' + TAG + 'B', TAG + 'AB', 'AB' + TAG, 'A' + END + 'B', END, 'AB' + END, TAG + TAG + 'A' + END + 'B' + TAG,
             'A\x0e\x00\x00\x00B']
    plain = ['iplain %x %s' % (n & 0xFFFFFFFF, wide(s) or '-') for n in (-1, 0, 1, 2, 3, 7, 8, 0x20, 0x90) for s in texts] + ['iplain 20', 'iplain ffffffff']
    paths = ['', '/', '//', 'a', 'a/', '/a', 'LocationName/loc_name_linkhouse', 'LocationName/loc_name_linkhous', 'LocationName/', 'LocationName',
             'x' * 0x3F + '/a', 'x' * 0x40 + '/a', 'x' * 0x41, 'LocationName/loc/name']
    cases = [(NORMAL, READY + T(*[p.replace(' -', ' ') for p in plain]), None),
             (NORMAL, READY + T(*['ipath ' + text(p) for p in paths]), None)]
    cases += [(NORMAL, READY + T('ilong ' + how), None) for how in 'pset']
    sizes = ((0x43480000, 0x42C80000), (0, 0), (0xC3480000, 0x3F800000), (F['nan'], F['inf']))
    rects = ['irect %x %x %x %x %s' % (b, p, w, h, wide(s)) for b in (0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0xFF, 0x54) for p in (0, 5, 0xA, 0x45, 0xA9)
             for w, h in sizes[:2] for s in ('', 'Hi', 'Two\nlines of it')]
    rects += ['irect 54 %x %x %x %s' % (p, w, h, wide('Two\nlines')) for p in range(0, 0x100, 0x11) for w, h in sizes]
    rects += ['irect 54 %x 43480000 42c80000 %s' % (p, wide('Hi')) for p in (0x100, 0x200, 0x300)]
    cases.append((NORMAL, READY + IN + T(*rects), None))
    sets = ['iset %x %x %x %x %s' % (k, p, n, a, wide(s)) for k in (2, 3, 4) for a in (0, 1) for p, n, s in (
        (0, 0, ''), (0, 1, 'A'), (0, 5, 'Hello'), (2, 3, 'Hello'), (0, 32, 'M' * 32), (0, 33, 'M' * 33), (0, 200, 'W' * 200), (3, 4, 'Two\nlin'))]
    cases.append((NORMAL, READY + IN + T(*sets), None))
    cases.append((NORMAL, READY + IN + T('ilose a', 'iset 4 0 1 0 ' + wide('A')), 'fault@12f4c8'))
    floats = [*F.values(), 0x41200000, 0x40FFFFFF, 0x00000001, 0x80000001]
    holds = ['ihold %x %x' % (i, f) for i in (0, 1, 3, 8, 9, 0xFFFF, 0x10000) for f in floats]
    moves = ['imove %x %x' % (i, f) for i in (0, 1, 3, 8, 9, 0xFFFF, 0x10000) for f in (0, 1, 4, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x1000001)]
    cases.append((NORMAL, READY + IN + T(*holds, *moves), None))
    run(c, 'file_info_parts', cases, functions=[(0x583794, 0x58390C - 0x583794), (0x5823E0, 0x582694 - 0x5823E0), (0x569310, 0x569498 - 0x569310),
                                                (0x691454, 0x48), (0x12F464, 0x70), (0x2316CC, 0xA4), (0x23194C, 0x48)], waive=PARTS_WAIVE)
