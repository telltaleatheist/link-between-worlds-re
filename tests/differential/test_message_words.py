"""A message's further pages and the words put into it (docs/first-scene.md, "The words"): the writer's next page and what each
tag of a message puts in its place (src/game/common/message_text.cpp), against the original, in the window of the first scene
(test_first_question.py has how it is brought up; tests/objects/startup_window.py the ops). The made-up messages are letters; the
last tests write every message of the player's own message files, read from ALBW_DUMP as they run."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import startup_window  # noqa: E402
import szs_reader  # noqa: E402
import test_startup as start_up  # noqa: E402
from check import test  # noqa: E402
from test_first_question import A, IN, MADE, ME, NORMAL, SCENE, f, tag  # noqa: E402

SOURCES = startup_run.SOURCES + ME + ['tests/differential/test_message_words.py', 'tools/szs_reader.py']


def u(text):
    """A string as 'rwname' and the others take its units; a newline and a space are units too."""
    return ' '.join('%x' % ord(c) for c in text)


def name(n, index=0, colored=0, capital=0):
    """A tag of group 2: the word's kind, then which, whether it is colored and whether it starts with a capital."""
    return tag(n, '%x' % (index | colored << 8), 'cd%02x' % capital, group=2)


def number(digits, which, value, word=0):
    return tag(5, '%x' % (digits | which << 8), '%x' % value, 'cd%02x' % word)


def writes(n):
    return ['rwdo write', 'rwdo shown', 'rwdo full'] * n


def to(message, n=0x18):
    """`message` given to the writer alone, written for `n` frames, then whole."""
    return ['rwmsg t - ' + message] + writes(n) + ['rwdo hurry']


def linked(level, who, user):
    return 'rwlink %x %s / %s' % (level, u(who), u(user))


def name_cases():
    c = []
    one = 'A2 %s B2' % tag(0)
    # the save slot's name: none yet ("Link"), one letter, ten, more than ten, and no slot current
    c.append((MADE + to(one) + ['rwname A'] + to(one) + ['rwname ' + u('ABCDEFGHIJ')] + to(one) + ['rwname ' + u('ABCDEFGHIJKLM')] + to(one) + ['rwname 0'] + to(one) + ['rwname -'] + to(one), None))
    # the name's tag as all there is of the text (put over it), at its end (left, the name after it), twice, at a page's end and at the
    # next one's start, and with a shorter name than the tag
    c.append((MADE + ['rwname ' + u('ABCDEF')] + to(tag(0)) + to('A3 %s' % tag(0)) + to('%s B %s C' % (tag(0), tag(0))) +
              to('A %s a B a C %s a %s D a E' % (tag(0), tag(0), tag(0)), 0x40) + ['rwname B'] + to(tag(0, '1', '2', '3', '4')) + to('A2 %s' % tag(0, '1', '2', '3', '4')), None))
    c.append((MADE + ['rwname ' + u('ABCDEFGHIJ'), 'rwput room 20', 'rwmsg t - A8 %s B' % tag(0)], 'ours@178b2c'))
    # the console's user name: flagged "?", empty, ten letters and the byte that marks it
    user = 'A2 %s B2' % tag(1)
    c.append((MADE + [o for flag, who in ((0, 'ABC'), (0, ''), (0, 'ABCDEFGHIJ'), (1, 'ABC'), (0xFF, 'ABCDEFGHIJ'), (0, 'A'))
                      for o in ['rwuser %x %s' % (flag, u(who))] + to(user)] + to(tag(1)), None))
    c.append((MADE + ['rwuser 0 ' + u('ABCDEFGHIJK') + ' 100', 'rwmsg t - A2 %s B' % tag(1)], 'ours@179df8'))
    # a text the caller gives: its bytes, none, and a count below 0
    given = 'A2 %s B2' % tag(4)
    c.append((MADE + to(given) + ['rwgive ' + u('ABC')] + to(given) + to(tag(4)) + ['rwput m70 0'] + to(given) + ['rwput m70 ffffffff'] + to(given) + ['rwgive -'] + to(given), None))
    c.append((MADE + ['rwput m70 4', 'rwmsg t - A2 %s B' % tag(4)], 'fault@10e444'))
    return c


def play_cases():
    c = []
    all_ = [to('A2 %s B2' % tag(n)) for n in (2, 3, 9, 0xA, 0xB)]
    flat = [o for part in all_ for o in part]
    # no manager in play: nothing put; then with nothing in it
    c.append((MADE + flat + ['rwplay 0'] + flat + ['rwplay 1'] + flat, None))
    # a Shadow Link with names, with empty ones, with the longest; its level's byte with a sign (below 0, the caller's number)
    ops = MADE + ['rwplay 1', 'rwput n0 1234']
    for level, who, user in ((0, 'ABCDEFGHIJ', 'KLMNOPQRS'), (5, '', ''), (0x7F, 'A', ''), (0x80, '', 'B'), (0xFF, 'C', 'D')):
        ops += [linked(level, who, user)] + flat
    c.append((ops + ['rwlink -'] + flat + to(tag(2)) + to(tag(3)), None))
    # the two words of bits: their count, 50 at the most; the record's word, 16 bits with a sign
    ops = MADE + ['rwplay 1']
    for a, b in ((0, 0), (1, 0x80000000), (0x1FFFFFF, 0x1FFFFFF), (0x3FFFFFF, 0x1FFFFFF), (0xFFFFFFFF, 0xFFFFFFFF), (0, 7)):
        ops += ['rwdone %x %x' % (a, b)] + all_[2]
    for v in (0, 7, 0x7FFF, 0x8000, 0xFFFF, 0x12345):
        ops += ['rwrec %x' % v] + all_[4]
    c.append((ops + ['rwrec -'] + all_[4], None))
    c.append((MADE + ['rwplay 1', 'rwlink 0 %s / %s' % (u('A' * 24), ''), 'rwmsg t - A2 %s B' % tag(2)], 'ours@179f0c'))
    c.append((MADE + ['rwplay 1', 'rwlink 0 / %s' % u('A' * 12), 'rwmsg t - A2 %s B' % tag(3)], 'ours@17a000'))
    return c


def unit_cases():
    c = []
    ops = list(MADE)
    # each kind of word, of one and of many and of none, in each language; a kind there is none of; a number of the tag's own has none
    values = ['0', '1', '2', '7fff', 'ffff', '8000', '8001']
    for word in (1, 2, 3):
        for v in values:
            ops += ['rwput n0 ' + v, 'rwmsg t - A2 %s B2' % number(1, 0, 0xFFFF, word)]
        for language in (0, 1, 2, 3, 4, 0x80):
            ops += ['rwlang %x' % language, 'rwput n0 0', 'rwmsg t - A2 %s B2' % number(0, 0, 0xFFFF, word), 'rwput n0 8000', 'rwmsg t - %s' % number(3, 0, 0x8000, word)]
    for word in (0, 4, 0xFF):
        ops += ['rwput n0 1', 'rwmsg t - A2 %s B2' % number(1, 0, 0xFFFF, word)]
    ops += ['rwput n3 1', 'rwmsg t - A2 %s B2' % number(2, 3, 0xFFFF, 1), 'rwmsg t - A2 %s B2' % number(1, 0, 1, 1), 'rwmsg t - A2 %s B2' % number(1, 0, 0, 1)] + writes(0x10)
    c.append((ops, None))
    # with no message file there, or no text "System": the number without its word
    ops = MADE + ['rwhide System']
    for word in (1, 2, 3):
        for v in ('1', '2'):
            ops += ['rwput n0 ' + v, 'rwmsg t - A2 %s B2' % number(1, 0, 0xFFFF, word)]
    c.append((ops, None))
    for word, at in ((1, 0x179214), (2, 0x1792C8), (3, 0x17937C)):
        c.append((MADE + ['rwgone engine', 'rwput n0 0', 'rwmsg t - A2 %s B' % number(1, 0, 0xFFFF, word)], 'fault@%x' % at))
    c.append((MADE + ['rwput n0 1', 'rwgone messages', 'rwmsg t - A2 %s B' % number(1, 0, 0xFFFF, 1)], 'fault@5826dc'))
    c.append((MADE + ['rwgone engine', 'rwmsg t - A2 %s B' % tag(1)], 'fault@179db0'))
    c.append((MADE + ['rwgone save', 'rwmsg t - A2 %s B' % tag(0)], 'fault@584098'))
    return c


def word_cases():
    """Group 2: a character's, a place's and an item's name from their message files, colored or not, with a capital or not."""
    c = []
    ops = list(MADE)
    for kind in (0, 1, 2):
        for index, colored, capital in ((0, 0, 0), (1, 1, 0), (2, 0, 1), (3, 1, 1), (1, 2, 2), (0xFF, 1, 0), (0xFF, 0, 0)):
            w = name(kind, index, colored, capital)
            ops += to('A2 %s B2' % w, 0x10)
        ops += to('A8 %s' % name(kind, 2, 1, 0)) + to('%s B8' % name(kind, 2, 0, 0)) + to(name(kind, 1, 0, 0)) + to(name(kind, 1, 1, 0))
    c.append((ops, None))
    # a kind there is none of stays; a name among others' tags, at a page's end, and in an answer, after its tag
    c.append((MADE + to('A2 %s B %s' % (name(3), name(0xFFFF, 1, 1, 1))) + to('A %s a B a C %s a %s D a E' % (name(2, 1), name(0, 2, 1), name(1, 3)), 0x40) +
              ['rwmsg i - A2 %s B' % name(2, 1, 1, 0), 'rwmsg i - %s B' % name(0, 1), 'rwmsg i - A2 %s' % name(1, 2), 'rwmsg i - A2 %s B %s C' % (name(2, 1, 1, 1), name(2, 2)),
               'rwmsg i - A2 %s B' % name(3)], None))
    # no file of the names: the tag cut, nothing put
    for kind, file in ((0, 'NPCName'), (1, 'LocationName'), (2, 'ItemName')):
        c.append((MADE + ['rwhide ' + file] + to('A2 %s B2' % name(kind, 1)) + to('A2 %s' % name(kind, 1, 1, 0)), None))
    # the colors' texts not there: the name alone
    c.append((MADE + ['rwhide System'] + to('A2 %s B2' % name(2, 1, 1, 0)), None))
    c.append((MADE + ['rwput room 30', 'rwmsg t - A10 %s B' % name(2, 1, 1, 0)], 'ours@178b2c'))
    c.append((MADE + ['rwgone messages', 'rwmsg t - A2 %s B' % name(0, 1)], 'fault@582330'))
    return c


def lines(n, letters='a'):
    """`n` lines of one letter."""
    return ' '.join(['%s a' % letters.upper()] * n)


def page_cases():
    c = []
    # a page taken at a time with the writer alone: three, four, six and seven lines; large letters on the next page; half a page at
    # once (tag 14); one that goes by itself (tag 7); nothing for a writer never begun, or a page with nothing written
    nextp = ['rwdo next'] + writes(0x10)
    for message in ('A2 a B2 a C2 a D2 a E2', 'A a B a C a', 'A a B a C a D a E a F a G', 'A a B a C a %s D a E' % tag(2, 'c8', group=0), 'A a B a C a %s D a E' % tag(14)):
        c.append((MADE + to(message, 0x30) + nextp + ['rwdo hurry'] + nextp + ['rwdo next', 'rwdo next', 'rwput where 0', 'rwdo next', 'rwput begun 0', 'rwdo next'], None))
    c.append((MADE + ['rwmsg t - A2 %s a B a C a D a E' % tag(7, '3')] + writes(0x50), None))
    c.append((MADE + ['rwmsg t - A a B a C a %s %s D a E a F a G' % (tag(7, '2'), tag(14))] + writes(0x60), None))
    # closing tags on every page, and a page that shows half at once dropped again when it has ended with time left
    closed = 'A f 0 2 a B f 0 2 a C f 0 2 a D f 0 2 a E f 0 2 a F f 0 2 a G'
    c.append((MADE + to(closed, 0x20) + nextp * 3 + ['rwmsg t - A a B a C a %s D' % tag(14), 'rwdo hurry', 'rwput end 1', 'rwput left 9', 'rwdo next', 'rwput fit 0', 'rwdo next'], None))
    # many short lines: what is left after a page is long enough, by bytes and by lines, for no more to be read yet
    c.append((MADE + ['rwmsg t - ' + ' '.join(['A10 a'] * 40)] + ['rwdo hurry', 'rwdo next'] * 14, None))
    # short lines then wide ones: long enough in bytes but not in lines, so the next piece is read
    c.append((MADE + ['rwmsg t - A a B a C a D70 a E70 a F70 a G a'] + ['rwdo hurry', 'rwdo next'] * 4, None))
    # five lines left after a page, more than 0x160 bytes of them: fewer than two pages' lines, so the next piece is read
    c.append((MADE + ['rwmsg t - A a B a C a D30 a E30 a F30 a G30 a H30 a I30 a J30 a K30 a'] + ['rwdo hurry', 'rwdo next'] * 4, None))
    # a page dropped by itself; a page that ends with the text; one hurried with its time to stay
    c.append((MADE + to('A a B a C a D a E', 4) + ['rwdo page', 'rwdo page', 'rwdo page'] + to('A a B a C a', 4) + ['rwdo page'] + to('A', 4) + ['rwdo page'], None))
    # more than a piece: the next one read as pages are dropped, by the bytes left or by the newlines left
    long_lines = ' '.join(['A1F a'] * 24)
    wide_lines = ' '.join(['A90 a'] * 10)
    for message in (long_lines, wide_lines, 'A90 a B90 a C90 a D a E a F a G a H a I a J90 a K a'):
        c.append((MADE + ['rwmsg t - ' + message] + ['rwdo hurry', 'rwdo next'] * 14 + writes(8), None))
    # names on the next pages, one in the piece's end left after its tag, expanded again with the next piece
    c.append((MADE + ['rwname ' + u('ABCDEFGHIJ'), 'rwmsg t - %s %s A %s a B a C a D %s' % (lines(12, 'b'), tag(0), name(2, 1, 1, 0), tag(0))] + ['rwdo hurry', 'rwdo next'] * 6, None))
    c.append((MADE + ['rwmsg t - A90 a %s a %s a %s a B90 a C90 a D' % (name(0, 1), tag(0), number(2, 0, 0xFFFF, 1))] + ['rwdo hurry', 'rwdo next'] * 4, None))
    # in the window: pages taken with A, by a touch, going by themselves; the second page's large letters; a message ended with time left
    text = 'A3 a B2 a C2 a D2 a E4 a %s F2 a G' % tag(2, 'c8', group=0)
    c.append((MADE + ['rwmsg n - ' + text] + IN + f(0x60) + f(1, A) + f(0x40) + f(1, A) + f(0x60) + f(1, A) + f(0x30), None))
    c.append((MADE + ['rwmsg n - A3 a B2 a C2 a D2 a %s E2' % tag(7, '8')] + IN + f(0x120), None))
    c.append((MADE + ['rwmsg n - A3 a B2 a C2 a D2'] + IN + f(0x1E) + f(1, 0, 0, 3) + f(3, 0, 0, 1) + f(1, 0, 0, 3) + f(3, 0, 0, 1) + f(0x40), None))
    c.append((MADE + ['rwname ' + u('ABC'), 'rwmsg n - %s %s a B a C a %s D a E' % (name(2, 1, 1, 0), tag(0), name(0, 2))] + IN + f(0x60) + f(1, A) + f(0x60) + f(1, A) + f(0x30), None))
    return c


FUNCTIONS = [(0x00429FCC, 152), (0x00179664, 552), (0x00179BC4, 1464), (0x00584084, 204), (0x00179190, 672), (0x005847EC, 24), (0x005847C0, 24),
             (0x00584438, 80), (0x005847DC, 16), (0x005844EC, 16), (0x0017988C, 704), (0x00178CD8, 116), (0x0017A280, 108)]

# Words that are not code: the table of jumps, the literals and the texts between the functions' code.
WAIVE = (start_up._waive_runs(0x00179C38, 0x00179C64) + start_up._waive_runs(0x00179F28, 0x00179F70) + start_up._waive_runs(0x00179224, 0x00179230) +
         start_up._waive_runs(0x001792D8, 0x001792E4) + start_up._waive_runs(0x0017938C, 0x00179398))
_w = start_up._w
# Read from the original's code, what no input can make it do.
DEAD = (
    _w('a tag just found is looked at again: it is there', (0x001796B4, 'failed'), (0x001797BC, 'failed'), (0x00179860, 'held')) +
    _w('more than 0x160 bytes are left where the lines are counted', (0x00179740, 'held')) +
    _w('the walk that looks for tag 14 ends where the one that measured the page did, never past it', (0x0017982C, 'held')) +
    _w('a page goes by itself only while its end is not marked', (0x0017A2B0, 'held'), (0x0017A2B4, 'held'), (0x0017A2CC, 'held')) +
    _w('the empty text is made at its first use, by the C++ library\'s guard, which a first scene has passed', (0x00179C00, 'held')) +
    _w('a name of the save\'s is cut to ten letters, and the texts the code holds end', (0x00179CCC, 'failed'), (0x00179CD0, 'run'), (0x00179CD8, 'failed'),
       (0x00179CDC, 'run'), (0x00179CF0, 'held'), (0x00179D6C, 'failed'), (0x00179D70, 'run'), (0x00179D78, 'failed'), (0x00179D7C, 'run'), (0x005840FC, 'failed'),
       (0x00584100, 'run'), (0x00584108, 'failed'), (0x0058410C, 'run')) +
    _w('no name in the game\'s memory has 0x40000 letters', (0x00179E0C, 'failed'), (0x00179E10, 'run'), (0x00179E18, 'failed'), (0x00179E1C, 'run'),
       (0x00179E84, 'failed'), (0x00179E88, 'run'), (0x00179E90, 'held'), (0x00179F20, 'failed'), (0x00179F24, 'run'), (0x00179F78, 'failed'), (0x00179F7C, 'run'),
       (0x0017A014, 'failed'), (0x0017A018, 'run'), (0x0017A020, 'failed'), (0x0017A024, 'run'), (0x0017A028, 'run')) +
    _w('0x00584084 is given the buffer on the stack, never none', (0x00584088, 'held')) +
    _w('the count of two words\' bits is never below 0', (0x00584474, 'held'), (0x00584478, 'held')))


@test('startup_message_words', sources=SOURCES)
def message_words(c):
    cases = name_cases() + play_cases() + unit_cases() + word_cases() + page_cases()
    startup_run.run(c, 'startup_message_words', [(NORMAL, o, s) for o, s in cases], functions=FUNCTIONS, dead=DEAD, waive=WAIVE, start=SCENE)


# ---- every message of the player's own message files

CASES = 3   # a language's files are shared out among this many cases, each within our side's time for one


def message_files(language):
    """[(bytes, messages)] of the message files of `language`'s archives, in the order of their names."""
    rom = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    files = []
    for path in sorted(p for p in rom.files if p.startswith(language + '/') and p.endswith('.szs')):
        archive = rom.open_szs(path)
        for entry in archive.entries:
            data = archive.read(entry)
            if data[:8] != b'MsgStdBn':
                continue
            at = 0x20
            while data[at:at + 4] != b'TXT2':
                at = (at + 16 + struct.unpack_from('<I', data, at + 4)[0] + 15) & ~15
            files.append((data, struct.unpack_from('<I', data, at + 16)[0]))
    return files


# What the words come from as every message is written: names of ten letters, a Shadow Link, and numbers of one and of many.
FILLED = ['rwname ' + u('ZZZZZZZZZZ'), 'rwuser 0 ' + u('YYYYYYYYYY'), 'rwplay 1', linked(3, 'XXXXXXXXXX', 'WWWWWWWWWW'), 'rwdone ffff 1',
          'rwrec 2', 'rwgive ' + u('VVVVVVVVVV'), 'rwput n0 1', 'rwput n3 7fff']


def files_cases(language):
    files = message_files(language)
    total = sum(n for _, n in files)
    cases, ops, done = [], [], 0
    for data, n in files:
        ops += ['rwfile ' + data.hex(), 'rwall 0 %x' % n]
        done += n
        if done * CASES >= total * (len(cases) + 1):
            cases.append((NORMAL, MADE + ['rtask 100000'] + FILLED + ops, None))
            ops = []
    assert not ops
    return cases, len(files), total


def every_message(c, name_, language):
    cases, files, total = files_cases(language)
    wrote = {'messages': 0, 'paged': 0, 'pages': 0, 'frames': 0}

    def report(pages, frames):
        wrote['messages'] += 1
        wrote['paged'] += pages > 1
        wrote['pages'] = max(wrote['pages'], pages)
        wrote['frames'] = max(wrote['frames'], frames)

    startup_window.REPORT = report
    try:
        startup_run.run(c, name_, cases, functions=[], start=SCENE)
    finally:
        startup_window.REPORT = None
    # Each message once; one case is also run a second time, from a boot of its own (startup_run.py).
    c.check(wrote['messages'] >= total, '%s: %d messages written of %d' % (name_, wrote['messages'], total))
    print('     %s: %d files, %d messages; %s' % (language, files, total, wrote))


@test('startup_message_files_english', sources=SOURCES)
def files_english(c):
    every_message(c, 'startup_message_files_english', 'US_English')


@test('startup_message_files_french', sources=SOURCES)
def files_french(c):
    every_message(c, 'startup_message_files_french', 'US_French')


@test('startup_message_files_spanish', sources=SOURCES)
def files_spanish(c):
    every_message(c, 'startup_message_files_spanish', 'US_Spanish')
