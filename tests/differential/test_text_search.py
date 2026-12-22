"""Where a layout's text boxes take their words from (docs/text.md): the game's own text searcher (0x00167E48;
src/game/layout/app_text_searcher.cpp) and the message manager's lookup under it (0x00582328, 0x005826A4 and
LibMessageStudio's getters; src/game/message), against the original in Unicorn after main and the run. Every layout of the
player's copy that has a text box is built with that searcher, its message files read from the same copy, every byte
written of every block the build made compared; then messages are looked for one by one, in the game's files and in
made-up ones.

The original's box filled later (its user data '@') keeps bytes of the code after the empty text past its 0, where ours
has zeros (FIX (A)); 'rlay ... m' clears them (tests/objects/startup_render.py).
"""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import byaml_file  # noqa: E402
import startup_run  # noqa: E402
import test_layout_build as built  # noqa: E402
from check import test  # noqa: E402
from test_course import message as empty_message  # noqa: E402
from test_layout_build import ARCHIVES, BASE, COMMON, GAME, MENU, NORMAL, block, blocks, lay, layout_file, pat  # noqa: E402
from test_text_box import UI  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_text_search.py', 'test_text_box.py', 'test_layout_build.py',
                                          'test_layout_setup.py', 'test_course.py')]
FUNCTIONS = [(0x0011EB40, 60), (0x0011EB7C, 40), (0x0011EBA8, 216), (0x0011EC9C, 264), (0x00167E48, 600), (0x003FF924, 64),
             (0x0056F854, 12), (0x0057E9F4, 28), (0x00582328, 96), (0x005826A4, 428), (0x00582858, 48), (0x00582888, 32),
             (0x003C02E0, 0x110)]
# What no input can make the original do, read from its code:
DEAD = (
    # a text at address 0: its table's own address taken away by its offset
    [(0x0011ECCC, 'held')] +
    # a box at -0x99, and a tag at address 0
    [(0x00167E64, 'held'), (0x00168038, 'held')] +
    # the characters counted past 0x40000 at a text's 0: the loop has already left at that count (0x00167F3C)
    [(0x00167FEC, 'failed')] +
    # a number below 0 taken as unsigned, after the signed compare refused it
    [(0x00582874, 'held')] +
    # a tree's node at -0x18
    [(0x00582790, 'failed')] +
    # the manager's two texts of its own (0x006FC366, 0x006FC33A) are 20 and 21 characters, not over 0x40000
    [(0x005827D4, 'failed'), (0x005827D8, 'run'), (0x005827E0, 'failed'), (0x005827E4, 'run'), (0x005827E8, 'run'),
     (0x0058282C, 'failed'), (0x00582830, 'run'), (0x00582838, 'held')])
MESSAGES = ['brec 1 LanguageBoot.szs', 'rmsg']


# A larger heap than BASE's, for several layouts and two of the archives at once
BIG = [w if w != 'rtask 200000' else 'rtask 800000' for w in BASE]


def text_layouts(slot):
    """The archive's layouts that have a text box of their own, by name."""
    layout_file(slot, '')
    return [n for n, b in sorted(built._files[slot].items()) if any(k == 'txt1' for k, _ in blocks(b))]


def hexed(text):
    return text.encode().hex() or '-'


def ask(file, label, *more):
    return ' '.join(['rfmsg', hexed(file), label.hex() or '-' if isinstance(label, bytes) else hexed(label), *more])


def message_file(buckets, texts, encoding=1, lbl1=True, txt2=True):
    """A made-up .msbt: `buckets` lists of (label, number), and its texts' bytes."""
    def section(kind, body):
        return kind + struct.pack('<I', len(body)) + bytes(8) + body + b'\xAB' * (-len(body) % 16)
    head, body = struct.pack('<I', len(buckets)), b''
    for bucket in buckets:
        head += struct.pack('<2I', len(bucket), 4 + 8 * len(buckets) + len(body))
        for label, number in bucket:
            body += bytes([len(label)]) + label + struct.pack('<I', number & 0xFFFFFFFF)
    offs, data = [], b''
    for t in texts:
        offs.append(4 + 4 * len(texts) + len(data))
        data += t
    out = (section(b'LBL1', head + body) if lbl1 else b'') + \
        (section(b'TXT2', struct.pack('<%dI' % (1 + len(texts)), len(texts), *offs) + data) if txt2 else b'')
    return b'MsgStdBn' + struct.pack('<HHBBHHI', 0xFEFF, 0, encoding, 3, lbl1 + txt2, 0, 0x20 + len(out)) + bytes(10) + out


def bucket_of(label, n):
    """The label's bucket (docs/messages.md, "The label hash")."""
    h = 0
    for c in label:
        h = (h * 0x492 + (c - 256 if c > 127 else c)) & 0xFFFFFFFF
    return h % n


def labelled(entries, texts, n=3, **more):
    buckets = [[] for _ in range(n)]
    for label, number in entries:
        buckets[bucket_of(label, n)].append((label, number))
    return message_file(buckets, texts, **more)


def u16s(*v):
    return struct.pack('<%dH' % len(v), *v)


def made_up(files, course=()):
    """The message manager made over made-up files (test_course.py's way: no archive mounted yet), those named in `course`
    in a course's set."""
    ops = BASE[:REGION]
    put = lambda path, data: 'jfile %s %s' % (path, data.hex())
    sets = {'Boot': [n for n in files if n not in course], 'Set': list(course)}
    ops += [put('World/Message/CTRJack.msbp', empty_message(0, b'MsgPrjBn')),
            put('World/Byaml/FlowChart.byaml', byaml_file.build({})),
            put('World/Byaml/Message.byaml', byaml_file.build(sets))]
    ops += [put('US_English/%s.msbt' % n, data) for n, data in files.items()] + ['rmsg']
    return ops + (['jheap 8000', 'jset Set'] if course else [])


REGION = BASE.index('brec 0 RegionBoot.szs')


def cases():
    out = []
    # every layout with a text box, built through the ring as 0x001673D0 builds it, with the game's searcher
    for slot in sorted(ARCHIVES):
        names = text_layouts(slot)
        base = BIG + MESSAGES + ['rarc %x 1' % a for a in sorted({slot, GAME} - {COMMON})] + UI
        out += [(base + [lay(slot, n, 'g', 'm') for n in names[i:i + 6]], None) for i in range(0, len(names), 6)]
    MENU_UI = ['rarc %x 1' % MENU] + UI
    TITLE = lambda off: block(MENU, 'Mn_TitleT', 'txt1') + off
    ID = TITLE(struct.unpack_from('<I', layout_file(MENU, 'Mn_TitleT'), TITLE(0x80))[0])
    change = lambda off, data: pat(MENU, 'Mn_TitleT', off, data)
    TITLE_T = lay(MENU, 'Mn_TitleT', 'g', 'm')
    F = lambda v: struct.pack('<f', v)
    # with no message manager: the block's own text. Made up: the title's box with an ID its file has not, an empty one and
    # one starting with '@'
    out.append((BIG + MENU_UI + [TITLE_T], None))
    IDS = [w for b in (b'Q', b'\0', b'@') for w in (change(ID, b), TITLE_T)]
    # made up: a box filled later: its size and line height for each way its room comes out (below 32, between, above 256;
    # a line height of 0; a size of 0 over it, which is no number; sizes below 0)
    SIZES = [change(TITLE(0x24), b'@\0')]
    for w, h, line in ((1.0, 1.0, 30.0), (100.0, 60.0, 30.0), (400.0, 240.0, 10.0), (100.0, 60.0, 0.0), (100.0, 0.0, 0.0),
                       (-100.0, 60.0, 30.0)):
        SIZES += [change(TITLE(0x4C), F(w) + F(h)), change(TITLE(0x74), F(line)), TITLE_T]
    out.append((BIG + MESSAGES + MENU_UI + IDS + SIZES, None))
    # the title's box given made-up texts, each by its label "T_Copyright_0<letter>": lengths at each step of the room, tags
    # and end tags; last a label whose number is past its file's texts, found with no text
    A = 0x41
    texts = [u16s(*[A] * n, 0) for n in (0, 14, 15, 16, 30, 31, 62, 63, 126, 127, 300)] + \
        [u16s(A, 0xE, 1, 8, 4, 0x55, 0x66, A, 0), u16s(A, 0xE, 0, 2, 2, 90, A, 0xF, 0, 2, A, 0), u16s(*[0xF, 1, 1] * 3, 0)]
    letters = [bytes([0x61 + i]) for i in range(len(texts) + 1)]
    title_file = labelled([(b'T_Copyright_0' + l, i if i < len(texts) else 99) for i, l in enumerate(letters)], texts)
    layouts = BIG[REGION:] + MENU_UI
    asked = [w for l in letters for w in (change(ID + 13, l), TITLE_T)]
    out.append((made_up({'Mn_TitleT': title_file}) + layouts + asked, 'fault@167f28'))
    # the longest text whose characters are counted, and one longer, which counts as none
    LONG = 0x40000
    long_file = labelled([(b'T_Copyright_00', 0), (b'T_Copyright_01', 1)], [u16s(*[A] * n, 0) for n in (LONG, LONG + 1)])
    out.append((made_up({'Mn_TitleT': long_file}) + layouts + [TITLE_T, change(ID + 13, b'1'), TITLE_T], None))

    # messages by name in the game's own files: found, no such label, no such file, a name past the 0x30 characters the
    # manager's tree keeps, empty names, no place for the answer; then with a course's files
    out.append((BIG[:BIG.index('rlyo')] + MESSAGES +
                [ask('Mn_TitleT', 'T_Copyright_00'), ask('Mn_TitleB', 'T_PressButton_00'), ask('Gm_PauseT', 'T_Message_00'),
                 ask('Mn_TitleT', 'T_Copyright'), ask('NoSuchFile', 'T_Copyright_00'), ask('N' * 0x40, 'T_Copyright_00'),
                 ask('Mn_TitleT', ''), ask('', 'T_Copyright_00'), ask('Mn_TitleT', 'T_Copyright_00', 'n'),
                 'brec 3 FieldLight.szs', 'jheap 20000', 'jset FieldLight', ask('Mn_TitleT', 'T_Copyright_00'),
                 ask('NoSuchFile', 'x')], None))
    # made up: labels sharing a bucket, one the start of another, of one length, with bytes over 0x7F; numbers below 0 and
    # past the texts; every encoding, one the library does not know; the same file in both of the manager's trees
    labels = [(b'a', 0), (b'b', 1), (b'ab', 2), (b'abc', 3), (b'abd', 1), (b'\xc3\xa9t\xe9', 2), (b'neg', -5), (b'past', 9)]
    asks = [l for l, _ in labels] + [b'abe', b'\xc3\xa9t', b'zz']
    tagged = {0: [b'\0', b'abc\0', b'a\x0e\1\0\2\0\3\0xyzb\0', b'\x0f\1\0\2\0\0q\0'],
              1: [u16s(0), u16s(A, A, 0), u16s(A, 0xE, 1, 2, 2, 0, A, 0), u16s(0xF, 0, 1, A, 0)],
              2: [struct.pack('<I', 0), struct.pack('<2I', A, 0),
                  struct.pack('<I', 0xE) + u16s(1, 2, 2, 0) + struct.pack('<2I', A, 0),
                  struct.pack('<IH', 0xF, 7) + struct.pack('<I', 0)],
              3: [b'\0\0'] * 4}
    for n in (1, 3):
        out.append((made_up(dict({'e%d' % e: labelled(labels, t, n, encoding=e) for e, t in tagged.items()},
                                 both=labelled(labels, tagged[1], n)), ['both']) +
                    [ask('e%d' % e, l) for e in tagged for l in asks] + [ask('both', b'ab'), ask('e1', b'')] +
                    ['rntext %s %x' % (hexed('e1'), i & 0xFFFFFFFF) for i in (-1, 0, 3, 4, -0x80000000)] +
                    ['rntext %s %x l' % (hexed('e1'), i & 0xFFFFFFFF) for i in (-1, 0, 3, 4, -0x80000000)] +
                    ['rlabel %s %s' % (hexed('e1'), w) for w in ('-', b'ab'.hex(), b'zz'.hex())], None))
    # no labels in the file; the file's object not as the game leaves it, for the checks its own fields keep from failing
    # (no file's bytes, more texts said than the library's, no TXT2); no texts, whose library message is closed: the label
    # is read through null
    none = {'l': message_file([], [u16s(0)], lbl1=False), 't': labelled([(b'a', 0)], [], txt2=False),
            'e1': labelled(labels, tagged[1])}
    out.append((made_up(none) + [ask('l', b'a'), ask('e1', b'b', 'p0.0'), ask('e1', b'past', 'pc.10'),
                                 ask('e1', b'b', 'q14.ffffffff'), ask('t', b'a')], 'fault@11ebb4'))
    # made up: a text with no 0 before its file's end, and one whose last tag's size is past it, in each encoding: the
    # original reads on in the heap (FIX (A)), so only ours is checked, at the read that leaves the file
    for e, unit, reads in ((0, 1, (0x11ED00, 0x11ED24)), (1, 2, (0x11ED34, 0x11ED58)), (2, 4, (0x11ED68, 0x11ED8C))):
        for tail, at in zip((b'A', b'\x0E'), reads):
            # after the texts' count and offset (8 bytes), up to the file's last unit: a section is padded to 16 bytes
            text = (b'A' + bytes(unit - 1)) * ((8 - unit) // unit) + tail + bytes(unit - 1)
            out.append((made_up({'end': labelled([(b'a', 0)], [text], encoding=e)}) + [ask('end', b'a')], 'ours@%x' % at))
    # made up: numbers no good file has that still lead into the file, as the original reads them: no buckets (a label's
    # hash is its bucket), a bucket's and a text's place before their section, a header that says the file is longer
    odd = bytearray(labelled([(b'a', 1), (b'b', 0)], [u16s(A, 0), u16s(A, A, 0)], n=1))
    no_buckets = message_file([[]] * 0x70, [u16s(0)])
    at = 0x30   # LBL1's data; its label "" goes past the buckets, and buckets 0 and 0x61 ("a") lead to it
    no_buckets = bytearray(no_buckets)
    struct.pack_into('<I', no_buckets, at, 0)
    for bucket, count, place in ((0, 1, 4 + 8 * 0x50), (0x61, 1, 4 + 8 * 0x52)):
        struct.pack_into('<2I', no_buckets, at + 4 + 8 * bucket, count, place)
    no_buckets[at + 4 + 8 * 0x50:at + 4 + 8 * 0x50 + 5] = b'\0' + struct.pack('<I', 7)
    no_buckets[at + 4 + 8 * 0x52:at + 4 + 8 * 0x52 + 6] = b'\1a' + struct.pack('<I', 8)
    struct.pack_into('<I', odd, 0x12, 0x7FFFFFFF)
    texts_at = odd.index(b'TXT2') + 0x10
    struct.pack_into('<I', odd, texts_at + 4, (0x32 - texts_at) & 0xFFFFFFFF)   # text 0: the 0 in the bucket count's high half
    backed = bytearray(odd)
    backed[0x16:0x1C] = b'\1a' + struct.pack('<I', 5)   # a label in the header
    struct.pack_into('<2I', backed, at + 4, 1, (0x16 - at) & 0xFFFFFFFF)
    out.append((made_up({'none': bytes(no_buckets), 'odd': bytes(odd), 'back': bytes(backed)}) +
                ['rlabel %s %s' % (hexed('none'), w) for w in ('-', '61')] +
                ['rlabel %s 61' % hexed(f) for f in ('odd', 'back')] +
                ['rntext %s %x' % (hexed('odd'), i) for i in (0, 1)], None))
    # made up, through the whole start: a bucket's place past the file, as the label is looked for
    struct.pack_into('<2I', odd, at + 4, 1, 0x1000)
    out.append((made_up({'odd': bytes(odd)}) + [ask('odd', b'a')], 'ours@11ec24'))
    # made up: the default Shadow Links' names (0x003C02E0): of the room's 10 characters, over it, empty, and not in the
    # file; their second text not in it, then in it; and with no message manager
    names = [u16s(*[A] * n, 0) for n in (10, 12, 0)]
    first = [(b'dsl_player_%02d' % i, i) for i in range(3)] + [(b'dsl_player_7', 0)]
    for labels in (first, first + [(b'dsl_user_name', 1)]):
        out.append((made_up({'DefaultShadowLink': labelled(labels, names)}) + ['rzinit', 'rzstreet'], None))
    out.append((BIG + ['rzinit', 'rzstreet'], None))
    # made up: a box's user data set to other texts than the searcher's "!"
    out.append((BIG + ['rarc %x 1' % GAME] + UI + [lay(GAME, 'Gm_DoButton')] +
                ['ruinfo ' + hexed(t) for t in ('!', 'ab', 'abcdefg', 'abcdefgh', 'abcdefghijk', '')], None))
    return out


@test('startup_text_search', sources=startup_run.SOURCES + ME)
def text_search(c):
    startup_run.run(c, 'startup_text_search', [(NORMAL, o, s) for o, s in cases()], functions=FUNCTIONS, dead=DEAD,
                    start=BIG)
