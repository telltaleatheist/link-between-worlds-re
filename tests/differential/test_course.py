"""The game's read of a course file (World/Byaml/<name>_course.byaml: 0x001BAD4C and what it calls,
src/game/common/map_course.cpp; docs/stages.md, "The game's course reader") and of a course's message set (0x004AE4E0,
src/game/message/msg_mgr.cpp; docs/messages.md), against the original in Unicorn after main: every course of the
player's dump under every kind the game reads one for, then made-up files for what the player's do not reach
(tests/objects/course_read.py)."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import byaml  # noqa: E402
import byaml_file  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from byaml_file import Raw  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_course.py', 'tests/objects/byaml_file.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}

FUNCTIONS = [(0x001BAD4C, 2520), (0x001BBF3C, 320), (0x001BAA38, 88), (0x001BB788, 364), (0x001BB924, 1536),
             (0x001BC1BC, 184), (0x002DFF6C, 16), (0x0013497C, 12)]

# The kinds with a course file of the player's: every kind of 0 to 26 but the sixth, "Dummy7".
KINDS = [k for k in range(27) if k != 6]
FIELDS = [k for k in KINDS if k <= 5 or k >= 0x16]
START = ['bsave 8000', 'jsave 0', 'jroom 1']   # a new object's +0x1600 is as the heap had it

PLAIN = 0x1B   # a kind that is neither a field's nor a dungeon's ("Dummy28": no file of the player's)


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Dead by the functions' own code, each for the reason given (docs/stages.md, "The game's course reader"):
DATA = 'jump tables and key names inside the functions\' ranges, read as data'
DUNGEON = '0x001BB024 lets only a kind less 9 of 0 to 12 past, so the table of 13 at 0x001BB060 is never overrun'
FIELD = ('0x001BBF94 lets only 0 to 5 and 0x16 to 0x1A past, all in the table of 0x1B at 0x001BBFA4, whose Hyrule side '
         'is then 0, 2, 4 and 0x16 alone')
LENGTH = 'a text\'s end is found at 0x40000 or before (the loop above ends past it), so it never counts as longer there'
SIZE = 'a copy\'s size is its length plus one (0x001BBE4C): never 0 or less, never at most the length'
OWN_KEY = ('a node\'s key is its own buffer (0x001BB4B8), never the file\'s text, and at most 0x40 characters (0x001BB41C), '
           'so the compare ends before 0x40000; the node compared is never null (0x001BB5A0)')
MADE = 'the array constructor 0x00100118 gives back the array it was given, not null here (0x001BB7B0)'
WAIVE = (_runs(0x001BAD78, 0x001BADDC) + _runs(0x001BB064, 0x001BB090) + _runs(0x001BB274, 0x001BB288) +
         _runs(0x001BB298, 0x001BB2D4) + _runs(0x001BB2DC, 0x001BB2E0) + _runs(0x001BB698, 0x001BB6A0) +
         _runs(0x001BBB2C, 0x001BBB80) + _runs(0x001BBD04, 0x001BBD0C) + _runs(0x001BBFA8, 0x001BC00C) +
         [(0x001BBCEC, 'run'), (0x001BBF20, 'run')] +                                       # DATA
         [(0x001BB058, 'failed'), (0x001BB05C, 'run')] +                                    # DUNGEON
         [(0x001BBF9C, 'failed'), (0x001BBFA0, 'run'), (0x001BC01C, 'held'), (0x001BC034, 'held'),
          (0x001BC038, 'failed'), (0x001BC03C, 'run'), (0x001BC044, 'failed'), (0x001BC048, 'held'),
          (0x001BC050, 'failed'), (0x001BC054, 'held')] +                                   # FIELD
         [(0x001BB474, 'failed'), (0x001BBDCC, 'failed'), (0x001BBE3C, 'failed'), (0x001BBEB8, 'failed')] +   # LENGTH
         [(0x001BBE5C, 'failed'), (0x001BBE60, 'held'), (0x001BBE64, 'held'), (0x001BBE68, 'failed'),
          (0x001BBECC, 'held')] +                                                           # SIZE
         [(0x001BB534, 'failed'), (0x001BB538, 'failed'), (0x001BB53C, 'held'), (0x001BB57C, 'failed'),
          (0x001BB584, 'failed'), (0x001BB588, 'held')] +                                   # OWN_KEY
         [(0x001BB7C8, 'failed'), (0x001BB7CC, 'failed')])                                  # MADE

NAN = Raw(0xD2, 0x7FA00001)   # a signaling NaN: kept bit for bit
LONG = 'L' * 0x40005


def course(kind='Dummy28', root=None, **parts):
    """'jfile' giving the course of the name `kind` these keys (or this root)."""
    return 'jfile World/Byaml/%s_course.byaml %s' % (kind, byaml_file.build(root if root is not None else parts).hex())


def read(kind, stages=0, room=0x6000, new=True):
    """The kind read in a heap of `room` bytes: into an object made anew, or on top of the last read."""
    return ['jheap %x' % room] + (['jnew'] if new else []) + ['jread %x %x' % (kind, stages & 0xFFFFFFFF)]


ICONS = [
    {'POS': [1.5, -0.0, NAN], 'SCR': [2.5, 1e-40], 'ARG': [0, -1, 0x12345678, 0x18000, 0x1FF, -2, 0x9ABCD, -3], 'MSG': 'a'},
    {'POS': [1, 2.0, 'x'], 'SCR': [3, 4], 'ARG': [0.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0], 'MSG': 7},
    {'POS': ['x', None, 3.0], 'SCR': [0.5], 'ARG': [], 'MSG': ''},
    {'POS': 4, 'SCR': None, 'ARG': 'x', 'MSG': 'three words here'},
    {},
] + [{'ARG': [t]} for t in list(range(1, 25)) + [-1, 0x7FFFFFFF]]
PLAIN_FILES = [
    # nothing in the file, no root, lists that are empty or not lists
    course(X=0), course(root=[]), course(FLR=[], SET=[], CLP=[], ICN=[]), course(FLR=3, SET='a', CLP=None, ICN=1.0),
    # the floors: all five (halfwords of wider numbers), one, none an int
    course(FLR=[0x12345, -2, 3, 0x8000, -0x8001, 6]), course(FLR=[7]), course(FLR=[0.5, None, 'a', 1.0, True]),
    # the clips, up to an entry that is no list
    course(CLP=[[1, 0x18000], [-1], [0.5, 3], ['x', 'y'], [], [5, 6], 9, [7, 8]]),
    course(ICN=ICONS), course(ICN=ICONS[:2] + [5] + ICONS[:1]),
    course(ICN=[{'MSG': LONG}], SET=[{'NME': LONG, 'POS': [1.0, 2.0, 3.0]}])]
STAGES = [{'POS': [9.0, 9.0, 9.0]}, {'NME': 3}, {'NME': 'm'}, {'NME': 'c', 'POS': [1.0, 2.0, 3.0]}, {'NME': 'x', 'POS': [4.0]},
          {'NME': 'cc', 'POS': [5, 6.0, 7]}, {'NME': 'c', 'POS': [NAN, -0.0, 8.0]}, {'NME': 'b', 'POS': 3},
          {'NME': 'caf\u00e9', 'POS': [1.0, 1.0, 1.0]}, {'NME': 'n' * 0x40}, {'NME': 'n' * 0x41, 'POS': [2.0, 2.0, 2.0]},
          {'NME': '', 'POS': [3.0, 3.0, 3.0]}, {'NME': 'zz', 'POS': [0.5, 0.25, 0.125]}, {'NME': 'm', 'POS': [6.0, 6.0, 6.0]},
          {'NME': 'ca', 'POS': [7.0, 7.0, 7.0]}, {'NME': 'caf', 'POS': [8.0, 8.0, 8.0]}]


def cases():
    out = []

    def case(ops, stop=None, start=START):
        out.append((NORMAL, list(start) + list(ops), stop))

    real = []
    for k in KINDS:   # n stages asked for: more than the file has, and fewer
        for n in ((0x30, 3) if k < 2 else (3,)):
            real += read(k, n)
    case(real)
    # the made-up files, under a kind that reads its own file only
    ops = []
    for f in PLAIN_FILES:
        ops += [f] + read(PLAIN, 2, 0x8000)
    case(ops)
    # the stages: with no room asked for, then 1, some and enough of it; a file again on top of itself; a stage that is
    # no hash ends the list
    ops = [course(SET=STAGES)]
    for n in (0, -1, 1, 4, 9, 0x20):
        ops += read(PLAIN, n)
    ops += read(PLAIN, 3, new=False) + read(PLAIN, 0x20, 0x200, new=False)   # the last with no room for the nodes
    ops += [course(SET=STAGES[2:4] + [4] + STAGES[4:])] + read(PLAIN, 8)
    case(ops)
    # each kind's flags, from a save with something in every entry's words; none with the slot's +0x1600 set
    ops = ['jsave 0 %x %s' % (k, bytes((k * 0x40 + i) * 7 + 1 & 0xFF for i in range(0x40)).hex()) for k in range(0x20)]
    for k in list(range(0x23)) + [0x3F, -1]:
        ops += ['jnew', 'jflags %x' % (k & 0xFFFFFFFF)]
    ops += ['jsave 1', 'jnew', 'jflags 0']
    case(ops)
    # the Maiamai, with some already found (the field's words +0x20 to +0x2F of the entry 0): each group, those past
    # the nine, entries that are not two ints, one that is no list; and the other world's icons
    found = 'jsave 0 0 ' + bytes(0x20).hex() + (1 << 5 | 1 << 40 | 1 << 101).to_bytes(16, 'little').hex() + bytes(0x10).hex()
    kst = [[1, 0], [2, 8], [3, 9], [4, -1], [5, 1], [40, 2], [0x65, 3], [0x64, 0x12345], [6, 1.0], [0.5, 1], [7], [], [8, 7],
           [9, 7], 3, [10, 1]]
    ops = [found, course('FieldDark', ICN=ICONS[:2]), course('FieldLight', ICN=ICONS[2:4], KST=kst)] + read(0) + read(1)
    ops += [course('FieldLight', KST=[])] + read(0) + [course('FieldLight', KST=4)] + read(0)
    case(ops)
    # past the flags, and past the groups: ours stops (FIX (A))
    case([course('FieldLight', KST=[[0x80, 1]])] + read(0), 'ours@1bb898')
    case([course('FieldLight', KST=[[-1, 1]])] + read(0), 'fault@1bb898')
    case([course('FieldLight', KST=[[0x66, 1]])] + read(0), 'ours@1bb8d4')
    case(['jnew', 'jflags fffffffe'], 'ours@1bbf84')
    # no save data; no current slot; no course file; no other world's; no object for a dungeon's room; a kind with no name
    case(['jnew', 'jflags 0'], 'fault@1bbf50', ['jroom 1'])
    case(['jsave none', 'jnew', 'jflags 0'], 'fault@1bbf58')
    case(read(PLAIN), 'fault@1baf58')
    case(['jfile World/Byaml/FieldDark_course.byaml none'] + read(0), 'fault@1bb000')
    case(read(9), 'fault@1bb174', START[:2] + ['jroom 0'])
    case(read(0x40), 'fault@1001a6')
    # no room: for the counters with no Maiamai to count, then with one; on top of an earlier read, its counters used
    none = 0xA0   # a heap's own object and less than a block's header
    case([course('FieldLight', X=1), course('FieldDark', X=1)] + read(0, 0, none) +
         [course('FieldLight', KST=[[1, 2]])] + read(0) + read(0, 0, none, new=False))
    case([course('FieldLight', KST=[[1, 2]])] + read(0, 0, none), 'fault@1bb8b8')
    # for the clips: on top of an earlier read's one; with none
    case([course(CLP=[[1, 2]])] + read(PLAIN) + [course(CLP=[[3, 4], [5, 6], [7]])] + read(PLAIN, 0, none, new=False))
    case([course(CLP=[[1, 2]])] + read(PLAIN, 0, none), 'fault@1bb6b8')
    case([course(CLP=[[0.5, 2]])] + read(PLAIN, 0, none), 'fault@1bb6f4')
    # for the icons: on top of an earlier read's; one more than it had; with none, at each member's write
    case([course(ICN=ICONS[:2])] + read(PLAIN) + [course(ICN=ICONS[4:6])] + read(PLAIN, 0, none, new=False))
    case([course(ICN=ICONS[4:5])] + read(PLAIN) + [course(ICN=ICONS[4:6])] + read(PLAIN, 0, none, new=False), 'ours@1bbc08')
    n = None
    for part, stop in (({'POS': [1.0]}, 0x1BBA40), ({'POS': [n, 1.0]}, 0x1BBA5C), ({'POS': [n, n, 1.0]}, 0x1BBA70),
                       ({'SCR': [1.0]}, 0x1BBABC), ({'SCR': [n, 1.0]}, 0x1BBAD0), ({'ARG': [1]}, 0x1BBC08),
                       ({'ARG': [n, 1]}, 0x1BBC2C), ({'ARG': [n] * 2 + [1]}, 0x1BBC48), ({'ARG': [n] * 3 + [1]}, 0x1BBC64),
                       ({'ARG': [n] * 4 + [1]}, 0x1BBC80), ({'ARG': [n] * 5 + [1]}, 0x1BBCA4),
                       ({'ARG': [n] * 6 + [1]}, 0x1BBCC8), ({'ARG': [n] * 7 + [1]}, 0x1BBD24), ({'ARG': []}, 0x1BBD38),
                       ({'MSG': 'a'}, 0x1BBEFC), ({}, 0x1BBF00)):
        case([course(ICN=[part])] + read(PLAIN, 0, none), 'fault@%x' % stop)
    case([course('DungeonDark', ICN=[{'ARG': []}])] + read(0xD, 0, none), 'fault@1bbd34')
    # for an icon's text: its object (none is kept), then its buffer
    text = [course(ICN=[{'MSG': 'a longer text than the heap has room for, by some way'}])]
    case(text + read(PLAIN, 0, TEXT_ROOM))
    case(text + read(PLAIN, 0, TEXT_ROOM + 0x20), 'fault@1bbe68')
    # below its most with no free node: an empty tree, then one with a stage
    case([course(SET=[{'NME': 'a'}])] + ['jheap 6000', 'jnew', 'jmost 1', 'jread %x 0' % PLAIN], 'fault@687f64')
    case([course(SET=[{'NME': 'a'}])] + read(PLAIN, 1) + ['jmost 5', 'jread %x 0' % PLAIN], 'fault@691918')
    return out


TEXT_ROOM = 0xF0   # room for one icon and its block's header, and no more


@test('course_read', sources=startup_run.SOURCES + ME)
def course_read_(c):
    """0x001BAD4C and its parts on the player's courses and on made-up ones, every byte of what they make compared."""
    startup_run.run(c, 'course_read', cases(), waive=WAIVE, functions=FUNCTIONS)


SET_FUNCTIONS = [(0x004AE4E0, 764), (0x00687508, 32)]
# As the render task's prepare gets to the message manager, its archives' records made (test_startup.py).
MESSAGES = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk',
            'brec 1 LanguageBoot.szs', 'brec 3 FieldLight.szs', 'rmsg']
LOADED = '0x004AF2A0 always answers 1 (0x004AF360): the message file\'s object is never deleted'
NAMES = 'a name\'s end is found at 0x40000 or before (the loop above ends past it), so it never counts as longer there'
VALUE = 'the node found is not null, so neither is its value\'s place'
SET_WAIVE = ([(0x004AE64C, 'failed'), (0x004AE650, 'run'), (0x004AE654, 'run'), (0x004AE658, 'run'),
              (0x004AE65C, 'run'), (0x004AE660, 'run'), (0x004AE664, 'run'), (0x004AE668, 'run'), (0x004AE66C, 'run'),
              (0x004AE674, 'held')] +                                                        # LOADED
             [(0x004AE734, 'failed')] +                                                      # NAMES
             [(0x004AE7BC, 'failed')])                                                       # VALUE
# The sets of the player's Message.byaml whose archive the player's copy has.
SETS = ['FieldDark', 'IndoorLight', 'IndoorDark', 'CaveLight', 'CaveDark', 'CrossBattle', 'Demo',
        'DungeonEast', 'DungeonGanon', 'DungeonBoss', 'AttractionLight', 'EnemyAttackS']


def message(texts, magic=b'MsgStdBn'):
    """A made-up message file of `texts` empty texts; with the project's magic, a project of nothing the game reads."""
    body = struct.pack('<I', texts) + bytes(4 * texts)
    section = b'TXT2' + struct.pack('<I', len(body)) + bytes(8) + body
    section += b'\xAB' * (-len(section) % 16)
    head = magic + struct.pack('<HHBBHHI', 0xFEFF, 0, 1, 3, 1, 0, 0x20 + len(section)) + bytes(10)
    return head + section


def set_cases():
    def made(sets, *names, records=()):
        """The message manager made over a Message.byaml of these sets, with a message file for each name. With no
        RegionBoot.szs mounted the manager reads the World folder's own files, here ours (the archive has copies)."""
        def put(path, data):
            return 'jfile %s %s' % (path, data.hex())
        ops = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0',
               put('World/Message/CTRJack.msbp', message(0, b'MsgPrjBn')),
               put('World/Byaml/FlowChart.byaml', byaml_file.build({})),
               put('World/Byaml/Message.byaml', byaml_file.build(dict({'Boot': []}, **sets)))]
        ops += [put('US_English/' + (n + '.msbt')[:63], message(i)) for i, n in enumerate(names)]
        return ops + ['brec %d %s.szs' % r for r in records] + ['rmsg']

    # the start-up's own message manager, a set, the same again (its map has nodes) and one the file has not
    out = [(NORMAL, MESSAGES + ['jheap 20000', 'jset FieldLight', 'jset FieldLight', 'jmap 0 0', 'jset NoSuchSet'],
            None)]
    # the other sets as the file lists them, two archives mounted at a time
    fs = startup_romfs.romfs()
    entry = fs.find('/World/Byaml/Message.byaml')
    real = byaml.parse(fs.read(entry, 0, entry[2]))
    listed = {s: real[s] for s in SETS}
    for i in range(0, len(SETS), 2):
        some = SETS[i:i + 2]
        ops = made(listed, records=list(zip((1, 3), some))) + ['jheap 40000']
        for s in some:
            ops += ['jset ' + s, 'jmap 0 0']
        out.append((NORMAL, ops, None))
    # a file twice, names that are none, one cut to 0x30 characters, one past 0x40000 (it counts as empty)
    cut = 'c' * 0x32
    names = ['m', 'b', 'x', cut, LONG]
    many = {'Many': ['m', 3, 'b', None, 'x', 'm', cut, LONG], 'None': [], 'Text': 'm', 'Odd': [1, 2.0],
            'One': ['m'], 'Four': ['m', 'x', 1, 2]}
    out += [(NORMAL, made(many, *names) + ['jheap 8000', 'jset ' + s], None) for s in ('Many', 'None', 'Text', 'Odd')]
    # no room for the nodes: a map with none finds nothing; one full of an earlier set gives the name it has the new file
    small = 'jheap %x' % SMALL
    out.append((NORMAL, made(many, *names) + [small, 'jset Four'], None))
    out.append((NORMAL, made(many, *names) + ['jheap 8000', 'jset One', 'jmap 1 1', small, 'jset Four'], None))
    # below its most with no free node, its tree empty or not; no room for a file's object; no such file; no Message.byaml
    out.append((NORMAL, made(many, *names) + ['jmap 0 1', small, 'jset Four'], 'fault@687f64'))
    out.append((NORMAL, made(many, *names) + ['jheap 8000', 'jset One', 'jmap 1 5', small, 'jset Four'], 'fault@691918'))
    out.append((NORMAL, made(many, *names) + ['jheap b0', 'jset Four'], 'fault@4af364'))
    out.append((NORMAL, made(many) + ['jheap 8000', 'jset One'], 'fault@4af358'))
    out.append((NORMAL, made(many, *names) + ['jheap 8000', 'jmap x', 'jset One'], 'fault@4ae500'))
    return out


SMALL = 0x1C0   # room for the files' objects of the set 'Four' and not for its nodes (0x150 bytes)


@test('course_messages', sources=startup_run.SOURCES + ME)
def course_messages(c):
    """0x004AE4E0 on the player's sets, each with the archive record the game makes for it, and on made-up ones."""
    startup_run.run(c, 'course_messages', set_cases(), waive=SET_WAIVE, functions=SET_FUNCTIONS)


@test('byaml_by_key', sources=startup_run.SOURCES + ME)
def byaml_by_key(c):
    """The BYAML reader's bool and float by key (0x00560EB0, 0x00560F64) on an entry of each type and a missing one."""
    data = byaml_file.build({'b0': False, 'b1': True, 'b2': Raw(0xD0, 0x80000000), 'f': -2.5, 'nan': NAN, 'i': 1,
                             'n': None, 's': 'a', 'l': []})
    root = struct.unpack_from('<I', data, 12)[0]
    ops = ['mbuf ' + data.hex()] + ['jkey 0 %x %s %s' % (root, t, k) for t in ('bool', 'float')
                                    for k in ('b0', 'b1', 'b2', 'f', 'nan', 'i', 'n', 's', 'l', 'zz')]
    ops += ['jkey 0 n bool b1', 'jkey 0 n float f']
    startup_run.run(c, 'byaml_by_key', [(NORMAL, ops, None)], functions=[(0x00560EB0, 72), (0x00560F64, 60)])
