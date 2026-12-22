"""A world, a set of caves or a dungeon made ready when the player comes to it (0x004AC000 and what it calls,
src/game/common/kind_ready.cpp; docs/stages.md, "Making a kind ready"), against the original in Unicorn after main: every
kind of place, on the player's courses and models, with the story's flags of each place the file select can show; and a
flag set in each of the five sets, with made-up actors waiting on it (tests/objects/kind_ready.py)."""
import os
import random
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import arm_original  # noqa: E402
import byaml_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_kind_ready.py', 'tests/objects/byaml_file.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}

READY_FUNCTIONS = [(0x004AC000, 2028), (0x0027A4DC, 296), (0x0063ADA0, 64), (0x0063ADE0, 20)]
STORY_FUNCTIONS = [(0x0029BD88, 492), (0x004ACDF4, 44), (0x004F042C, 52)]
FLAG_FUNCTIONS = [(0x004AD9E8, 348), (0x004C4D6C, 512), (0x001E5374, 280), (0x001BB8F4, 48), (0x001BB724, 48)]

# As the loader has it: the save data, the render task's heap, the render manager with its default files.
MODELS = ['run', 'bsave 8000 1', 'jsave 0', 'rtask 1000000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs',
          'rgx 1', 'rmk', 'rdef', 'seng 0', 'yobj 3', 'ymap']
# Without the renderer, for a kind with no model of its own.
PLAIN = ['bsave 8000', 'jsave 0', 'bsing 20000', 'seng 0', 'jheap 20000', 'yobj 2']
NO_MODEL = 0x1B   # such a kind ("Dummy28")
# The rooms whose number picks the common model, by kind, and one it does not pick; every other kind has one room here.
NUMBERS = {0: (0, 0x2A), 2: (0, 4, 6, 0xC), 3: list(range(0xE)) + [0xFFFFFFFF], 5: (0, 1), 7: (0, 1, 2),
           0x25: (1, 2, 3, 4), 0x28: (0xD, 0xE)}
# The kinds the player's copy has no course for, by the names the game has for them (0x00120024).
NO_COURSE = {6: 'Dummy7', 0x1B: 'Dummy28', 0x1C: 'Dummy29', 0x1D: 'Dummy30', 0x1E: 'Dummy31', 0x1F: 'Dummy32',
             0x20: 'E3Field', 0x21: 'Dummy34', 0x22: 'Dummy35', 0x23: 'Dummy36'}
NO_COURSE.update({
    0x24: 'TestLocalize', 0x25: 'TestCrossBattle', 0x26: 'TestDemo', 0x27: 'TestSystem', 0x28: 'TestDesigner',
    0x29: 'TestTominaga', 0x2A: 'TestYamada', 0x2B: 'TestYamamura', 0x2C: 'TestMouri', 0x2D: 'TestNakamura',
    0x2E: 'TestSakuraba', 0x2F: 'TestOkane', 0x30: 'TestIkkaku', 0x31: 'TestTakeuchi', 0x32: 'TestSakasai',
    0x33: 'TestIwata', 0x34: 'TestShikata', 0x35: 'TestKanno', 0x36: 'TestImamura', 0x37: 'TestSRD',
    0x38: 'TestMinato', 0x39: 'TestYamashitaY', 0x3A: 'TestKiuchi', 0x3B: 'TestNarita', 0x3C: 'TestShirakawa',
    0x3D: 'TestAkama', 0x3E: 'Dummy63', 0x3F: 'Dummy64'})


def course(kind, **parts):
    """'jfile' giving a kind (by its name, or one of NO_COURSE) a made-up course."""
    name = kind if isinstance(kind, str) else NO_COURSE[kind]
    return 'jfile World/Byaml/%s_course.byaml %s' % (name, byaml_file.build(parts).hex())


def ready(kind, number=1, heap=''):
    return ['yroom %x %x' % (kind & 0xFF, number), ('yready ' + heap).strip()]


def words(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# What no input can make the original do.
#   Data in the functions: the branch tables' words after the first (0x004AC1D8, 0x004AC410) and the models' texts.
#   0x004AC224: a kind outside 9 to 0x15, though the same byte was 0xB, 0x11 or 0x14 just before (0x004AC118 to 0x004AC124)
#   and nothing is written between.
#   0x004AC310, 0x004AC314: the array null, though it was not at 0x004AC2F8: the array constructor 0x00100118 returns the
#   array it is given.
#   0x004AC35C, 0x004AC360, 0x004AC364: a kind that is not 0x13, though more than 0x10 (0x004AC1C4), less than 0x14
#   (0x004AC33C) and neither 0x11 nor 0x12.
#   0x004AC608: the path's text the one at 0x004AC490; it is the one at 0x006C57E0 or one of the models'.
#   0x004AC62C to 0x004AC638: past a first character that is the same in both: the text at 0x004AC490 is empty.
READY_DEAD = (words(0x004AC1D8, 0x004AC210) + words(0x004AC410, 0x004AC438) + words(0x004AC45C, 0x004AC548) +
              words(0x004AC704, 0x004AC7DC) + words(0x0027A5B8, 0x0027A600) +
              [(0x004AC224, 'held'),
               (0x004AC310, 'failed'), (0x004AC314, 'failed'),
               (0x004AC35C, 'failed'), (0x004AC360, 'failed'), (0x004AC364, 'run'),
               (0x004AC608, 'held'), (0x004AC62C, 'failed')] + words(0x004AC630, 0x004AC638))

NONE = 0xE0   # the smallest heap the game makes: its own object, and no room for any of these


def ready_cases():
    out = []

    def case(ops, stop=None, base=PLAIN):
        out.append((NORMAL, list(base) + list(ops), stop))

    # every kind of place, on the player's own courses and models
    ops = [course(k, X=k) for k in NO_COURSE]
    for kind in range(0x40):
        for n in NUMBERS.get(kind, (1,)):
            ops += ready(kind, n)
    case(ops, base=MODELS)
    # the models only a region's archive has (docs/assets.md): the kinds' own, and none when it is not mounted
    ops = []
    for archive, kinds in (('FieldLight', (0, 1)), ('FieldDark', (0, 1)), ('EnemyAttackL', (0x18, 0x19, 0x1A, 0x17))):
        ops += ['brec 3 %s.szs' % archive]
        for kind in kinds:
            ops += ready(kind)
    case(ops, base=MODELS)
    # the floors a dungeon's course gives, for the three kinds that count them; and a common model the copy lacks
    ops = []
    for kind, name in ((0xB, 'DungeonHera'), (0x11, 'DungeonIce'), (0x14, 'DungeonGanon')):
        most = [(-0x8000, 0x7FFF), (-300, 300)] if kind == 0xB else []
        for floors in [(0, 5), (5, 0), (-2, 3), (2, -3), (3, -7), (2, 3), (-2, -3)] + most:
            ops += [course(name, FLR=list(floors))] + ready(kind)
    ops += [course('DungeonEast', FLR=[-2, 3])] + ready(9)
    ops += ['jfile World/Course/dgn_EastCommon.bch none'] + ready(9)
    case(ops, base=MODELS)
    # a kind's count of rows: none, below none, one and many, each time over the last ones' flags; no lists
    ops = [course(NO_MODEL)]
    for n in (0, 3, 1, 0xFFFFFFFF, 0xFFFFFFFE, 0x20):
        ops += ['yjunk', 'ycount %x %x' % (NO_MODEL, n)] + ready(NO_MODEL, heap='j')
    ops += ['yobj 0'] + ready(NO_MODEL, heap='j')
    case(ops)
    case([course('DungeonWind'), course('DungeonHera'), 'yobj 0'] + ready(0xA) + ready(0xB), base=MODELS)
    # no room for some of the stages' states, the lists' and the course's own, or for any: the earlier ones kept
    ops = [course(NO_MODEL), 'ycount %x 2' % NO_MODEL] + ready(NO_MODEL, heap='j')
    for size in (NONE, 0x120, 0x160, 0x1E0, 0x220, 0x2A0, 0x420, 0x460):
        ops += ['jheap %x' % size, 'ycount %x 5' % NO_MODEL] + ready(NO_MODEL, heap='j')
    case(ops)
    case([course('DungeonHera'), course('DungeonWind'), 'jheap %x' % NONE] + ready(0xB, heap='j'), base=MODELS)
    case([course('DungeonWind'), 'jheap %x' % NONE] + ready(0xA, heap='j'), base=MODELS)
    # the file select: the shown place's flags first (0x0029BD88), then the kind as ever
    select = [course(NO_MODEL), 'seng 2', 'yfile 1 ' + 'ff' * 0x80, 'ylive 0', 'ypass 1', 'yworld -']
    case(select + ['yroom %x 1' % NO_MODEL, 'ypart 1 0 2', 'yready j'])
    # what is missing (FIX (A))
    case([course(NO_MODEL), 'yroom none', 'yready j'], 'fault@4ac030')
    case(ready(0x40, heap='j'), 'fault@1001a6')
    case(ready(0x80, heap='j'), 'fault@1001a6')
    # a kind below 0 with a name where the original looks for it: it goes on with what lies before the kinds
    case([course(6), 'yname ff Dummy7'] + ready(0xFF, heap='j'), 'ours@1001a6')
    case([course(NO_MODEL)] + ready(NO_MODEL, heap='j'), 'fault@4ac048', [o for o in PLAIN if o[:4] not in ('bsin', 'seng')])
    case([course(NO_MODEL), 'seng 2', 'yroom %x 1' % NO_MODEL, 'ypart none', 'yready j'], 'fault@4ac05c')
    case([course(NO_MODEL), 'seng 2', 'yroom %x 1' % NO_MODEL, 'ypart nop', 'yready j'], 'fault@29bd94')
    case([course(NO_MODEL), 'seng 2', 'yroom %x 1' % NO_MODEL, 'ypart noback', 'yready j'], 'fault@29bda0')
    case([course(NO_MODEL), 'yobj 2 1', 'ycount %x 0' % NO_MODEL] + ready(NO_MODEL, heap='j'), 'fault@4ac18c')
    case([course('DungeonHera'), 'yobj 2 1'] + ready(0xB, heap='j'), 'fault@4ac2bc')
    case([course('DungeonWind'), 'yobj 2 0'] + ready(0xA, heap='j'), 'fault@4ac310')
    return out


@test('kind_ready', sources=startup_run.SOURCES + ME)
def kind_ready_(c):
    """0x004AC000 on every kind of place there is a name for, and what it calls for the kind's own model: the stages' states,
    each list of place flags, the course read and the models loaded; the floors of a dungeon; no room; what is missing."""
    startup_run.run(c, 'kind_ready', ready_cases(), functions=READY_FUNCTIONS, dead=READY_DEAD)


# What no input can make the original do.
#   0x0029BE34: `bit + 1 <= 0`, the bit from 0x00120B44, whose own code ends in a halfword's read (0x00120B4C): 0 to 0xFFFF.
STORY_DEAD = [(0x0029BE34, 'held')]


def story_rows():
    """The rows at 0x00712978 from the player's code.bin, their rooms as 0x005CAAD4 writes them (checked by 'yrooms')."""
    code = arm_original.code_bin_path().read_bytes()
    rooms = [(0, n) for n in (2, 3, 0xD, 0x13, 0xF, 0x1E, 0x1A, 0x22, 0xA, 0x11, 0x18, 0x14, 6, 1)]
    rooms += [(1, n) for n in (2, 4, 0, 0xF, 0x1E, 0x20, 0x14, 0x1A, 0x22, 0x13, 0x11, 0xB, 3)]
    return [(room, struct.unpack_from('<10H5i', code, 0x00712978 - 0x00100000 + 0x34 * i + 0xC))
            for i, room in enumerate(rooms)]


def flag_bit(code, i):
    return struct.unpack_from('<H', code, 0x0069BC52 - 0x00100000 + 2 * i)[0]


def story_cases():
    code = arm_original.code_bin_path().read_bytes()
    rng = random.Random(321)
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(PLAIN) + ['yroom 0 1', 'yrow 0 0'] + list(ops), stop))

    def bits(ids):
        flags = bytearray(0x80)
        for i in ids:
            flags[flag_bit(code, i) >> 3] |= 1 << (flag_bit(code, i) & 7)
        return flags.hex()

    entries = bytes(rng.getrandbits(8) for _ in range(0x80)).hex()
    ops = ['yrooms', 'ylive ffffffff', 'yworld -', 'ypass 0']
    for room, values in story_rows():
        story, own, kept = values[:5], values[5:10], values[10:]
        ops += ['ypart 2 0 0', 'yrow %x 0' % room[0]]
        # nothing reached; each part of the story reached; the place's own flags, each alone; everything; drawn flags
        saves = [bits([])] + [bits([s]) for s in story] + [bits([s]) for s in own] + ['ff' * 0x80]
        saves += [bytes(rng.getrandbits(8) for _ in range(0x80)).hex() for _ in range(2)]
        for k, flags in enumerate(saves):
            entry = '00' * 0x80 if k == 1 else 'ff' * 0x80 if k == 2 else entries
            ops += ['yfile 2 %s %s' % (flags, entry), 'ygive %x %x' % room]
    # rooms the table has not (the number of one kind's in the other, a kind of neither), and each slot
    ops += ['ygive 0 4', 'ygive 1 d', 'ygive 2 2', 'ygive ff 2']
    for s in range(3):
        ops += ['ypart %x 0 0' % s, 'yfile %x %s %s' % (s, 'a5' * 0x80, entries), 'ygive 0 13']
    # no live flags, no object with the kinds, and each StreetPass manager there may be
    ops += ['ylive none', 'ygive 0 13', 'ylive 0', 'yobj none', 'ygive 0 13', 'ypass none', 'ygive 0 13']
    for i in (2, 1, 0):
        ops += ['ypass %x' % i, 'ygive 0 13']
    case(ops)
    # what is missing (FIX (A)), and what is not ported
    every = ['yfile 0 %s %s' % ('ff' * 0x80, 'ff' * 0x80), 'ylive 0', 'yworld -']
    case(every + ['ypart 0 0 0', 'ypass 1 own', 'ygive 0 13'], 'notported@19cdbc')
    case(every + ['ypart 3 0 0', 'ygive 0 13'], 'ours@29be18')
    case(every + ['ypart ffffffff 0 0', 'ygive 0 13'], 'ours@29be18')
    case(every + ['ypart 3 0 0', 'ypass 1', 'ygive 0 4'], 'ours@29bf40')   # a room the table has not
    case(every + ['ypart 0 0 0', 'yrow none', 'ygive 0 13'], 'fault@4acdfc')
    out.append((NORMAL, PLAIN[2:] + ['yroom 0 1', 'yrow 0 0', 'ypart 0 0 0', 'ylive 0', 'ygive 0 13'], 'fault@29be18'))
    return out


@test('kind_story', sources=startup_run.SOURCES + ME)
def kind_story(c):
    """0x0029BD88 on each of the 27 places the file select can show, for saves at each part of the story the table names,
    and the table itself against the static initializer's."""
    startup_run.run(c, 'kind_story', story_cases(), functions=STORY_FUNCTIONS, dead=STORY_DEAD)


ACTORS = ('- a:0:1.5.2.6 l:0:1.5.2.6 l:0:2.6.1.5 l:0:1.5.1.5 l:1:1.5.1.5 l:0:0.5.4.8005 '
          'g:0:1.5.1.5:LLL:1.5.2.6/2.6.1.5/1.5.1.5 g:0:0.0.0.0::1.5.1.5 g:0:0.0.0.0:LL: g:1:0.0.0.0:L:1.5.1.5 '
          'g:0:0.0.0.0:L-L:3.105.0.5/1.1.1.1/4.5.4.5')


# What no input can make the original do.
#   0x004ADA18 to 0x004ADA24: the branch table's other four words, read by 0x004ADA0C and never run.
#   0x004C4DD8, 0x004C4E80: a class record's guard not taken; it was read clear just before (0x004C4DC0, 0x004C4E68), and
#   0x00100174 takes a clear guard and answers 1 (0x0010017E), with no other thread at it.
#   0x004C4EA0: the actor null, though its +0x2D7 was read before (0x004C4DB0; a null one leaves at 0x004C4DAC).
FLAG_DEAD = ([(a, 'run') for a in range(0x004ADA18, 0x004ADA28, 4)] +
             [(0x004C4DD8, 'held'), (0x004C4E80, 'held'), (0x004C4EA0, 'held')])


def flag_cases():
    rng = random.Random(0x4AD9E8)
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(PLAIN) + ['ymap', 'ylive 0', 'yrow 0 1'] + list(ops), stop))

    # each set, a flag set twice and cleared twice, with values past 1 too; the actors that wait on it
    ops = ['yworld ' + ACTORS]
    for bank in (0, 1, 2, 3, 4, 5, 0xFFFFFFFF):
        for i in (0, 5, 6, 0x1F):
            for value in (1, 1, 0, 0, 2, 1, 3, 0x80000000, 0):
                ops.append('yflag %x %x %x' % (i, bank, value))
    ops += ['yflag 105 3 1', 'yflag 105 3 0', 'yflag 10005 4 1', 'yflag 3f 0 1', 'yflag 3f 0 0']
    # drawn: flags of every set, some past it into the next (the kind's), no actors
    ops += ['yworld -']
    for _ in range(200):
        bank = rng.randrange(5)
        most = {0: 0x40, 1: 0x20, 2: 0x180, 3: 0x280, 4: 0x400}[bank]
        ops.append('yflag %x %x %x' % (rng.randrange(1, most), bank, rng.randrange(2)))
    case(ops)
    # a world with no actors, and one waiting on two flags of which neither is the changed one's set
    case(['yworld', 'yflag 5 3 1', 'yworld a:0:4.5.2.5 l:0:3.6.1.5', 'yflag 5 3 0'])
    # what is missing or past the object's flags (FIX (A))
    case(['yworld none', 'yflag 5 3 0', 'yflag 5 3 1'], 'fault@4c4d80')
    case(['ylive none', 'yflag 5 4 1'], 'fault@584bb0')
    case(['yworld -', 'yflag 40 0 1'], 'ours@4ada38')
    case(['yworld -', 'yflag 8005 1 0'], 'ours@52a088')
    case(['yworld -', 'yflag 180 2 1'], 'ours@52a1bc')
    case(['yworld -', 'yflag 280 3 1'], 'ours@52a064')
    case(['yrow none', 'yflag 5 1 1'], 'fault@52a07c')
    case(['yrow none', 'yflag 5 2 1'], 'fault@52a1bc')
    case(['yrow none', 'yflag 5 3 1'], 'fault@52a064')
    for value, where in (('1', ('1e5418', '1e53fc')), ('0', ('1e5480', '1e5464'))):
        for i, stop in enumerate(where):
            waits = ('3.5.0.0', '0.0.3.5')[i]
            for told in ('-', ''):   # a null listener, and fewer listeners than entries
                group = 'yworld g:0:0.0.0.0:L%s:0.0.0.0/%s' % (told, waits)
                case(['yworld -', 'yflag 5 3 1', group] * (value == '0') + [group, 'yflag 5 3 ' + value], 'fault@' + stop)
    case(['yworld g:0:0.0.0.0:L:-', 'yflag 5 3 1'], 'fault@1e53bc')
    return out


@test('kind_flags', sources=startup_run.SOURCES + ME)
def kind_flags(c):
    """0x004AD9E8 on each of the five sets of flags, and the actors that wait on a flag told of its change (0x004C4D6C,
    0x001E5374)."""
    startup_run.run(c, 'kind_flags', flag_cases(), functions=FLAG_FUNCTIONS, dead=FLAG_DEAD)
