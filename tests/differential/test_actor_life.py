"""The object at 0x00706E20 made by the game's own code with its heaps, and the first actors of ported classes: made from
the player's rooms' records and from made-up ones, set up, run for frames and deleted (src/game/common/actors_start.cpp,
src/game/actor/, src/game/collision/), each against the original in Unicorn after main. docs/stages.md, "Who makes the actors'
object" and "What an actor is made of"."""
import os
import pathlib
import random
import re
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import arm_original  # noqa: E402
import link_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import ARCHIVES, FULL_HEAP, NORMAL, NOTHING, bits  # noqa: E402

ME = ['tests/differential/test_actor_life.py', 'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py', 'tests/objects/link_file.py']
BOOT = ['run', 'bsing 20000 1', 'tmodel all']
CLIP = 360   # AreaChangeClip
WORLD_ROOM = 0x3E000   # what the object takes, and more
VIEW = 'lvview ' + bits(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0)


FUNCTIONS = [
    # the object and its heaps
    (0x004C4808, 104), (0x004C5B2C, 340), (0x001E5A50, 176), (0x004C4D24, 72), (0x004C5C80, 168), (0x004C5080, 128), (0x001E5B00, 44),
    (0x004C58F0, 512), (0x00325004, 144), (0x004C4708, 256), (0x002E011C, 52), (0x004AD590, 96), (0x0052FBA0, 60),
    # every actor, and the class nearly every kind is built on
    (0x004ED00C, 276), (0x004ECF08, 12), (0x004ECEB0, 44), (0x004ECDE8, 172), (0x004ECF80, 4), (0x004ED124, 104), (0x004ECEAC, 4),
    (0x004ED008, 4), (0x004ECEFC, 4), (0x003529C0, 104), (0x00150E40, 0x200), (0x0015106C, 8), (0x001510A4, 124), (0x0014E5FC, 68),
    (0x0014DDEC, 172), (0x0014E138, 360), (0x0014F794, 112), (0x0051D588, 52), (0x0014E8FC, 8), (0x002C40D8, 12), (0x0014FD48, 36),
    (0x0014E818, 80), (0x00521028, 24), (0x0058F274, 24), (0x0014E2A0, 152), (0x0054DE00, 24), (0x002C42F0, 8),
    (0x00581C9C, 172), (0x00581F54, 20), (0x0053B6B0, 188), (0x0052781C, 16), (0x0019A4C4, 16),
    # shapes, colliders and the object they are in
    (0x004356B4, 96), (0x004364B0, 592), (0x00435714, 524), (0x00435B54, 148), (0x0054DE54, 192), (0x004D7E0C, 164), (0x004D8240, 132),
    (0x0054D978, 964), (0x0054D964, 20), (0x004EDC9C, 100), (0x004EDD04, 72), (0x004EDAD0, 76), (0x004ED9C8, 44), (0x00581A18, 192),
    (0x004A879C, 404), (0x004A7F00, 304), (0x004A8F40, 376), (0x004A9ADC, 172), (0x004A99FC, 224), (0x00589A64, 16), (0x004331A0, 44),
    # the clips
    (0x001515F8, 396), (0x00151558, 160), (0x001514FC, 24), (0x001514C4, 4), (0x001514C8, 52), (0x00605758, 60), (0x00539BD4, 12),
    (0x0058F2E8, 12), (0x002612E4, 4), (0x002611BC, 296)]
NOT_NULL = 'the address of the queue\'s first record, past the block, against 0'
OWN_FIELD = 'the address of a field of its own against 0'
CLEARED = 'the word at +0x408, which this constructor has just cleared (0x00150F88)'
PROFILE = 'the address of one of the 640 profiles, from a table the static initializers fill (0x0019B04C)'
SAME = 'whether it has sounds, asked a second time with nothing in between (0x0052781C)'
STOPPED = 'a target that ends the asking leaves the loop at once (0x004A9A98), so past the loop none has'
CELL = 'the cell 0x00581A18 gives is below 26 * 26'
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread made the object since its byte was read'
KNOWN = 'the type a shape made by 0x00435714 has, which makes none of 10 or more'
DEAD = [(0x004C5B88, 'held'),                                      # NOT_NULL
        (0x004ED0DC, 'held'), (0x004A8FEC, 'failed'), (0x004A8FF0, 'failed'),   # OWN_FIELD
        (0x00150FF4, 'held'),                                      # CLEARED
        (0x004C5A40, 'held'),                                      # PROFILE
        (0x0014E1DC, 'held'),                                      # SAME
        (0x004A9AB0, 'held'),                                      # STOPPED
        (0x004A8828, 'failed'), (0x004A8830, 'failed'), (0x004A88B4, 'failed'), (0x004A88BC, 'failed'),   # CELL
        (0x0054D9F8, 'failed'), (0x0054D9FC, 'run')]               # KNOWN


def data(first, past):
    return [(at, 'run') for at in range(first, past, 4)]


GUARDED = [(0x004ECE30, 'held')]   # GUARD
# Names, and the tables of the two switches on a shape's type
WAIVE = (GUARDED + data(0x00325088, 0x00325094) + data(0x00435730, 0x00435754) + data(0x004C47E0, 0x004C4808) + data(0x004C5A78, 0x004C5AF0) +
         data(0x0054DA04, 0x0054DA28))


def b(*v):
    """Floats as hex words; NAN a quiet one, INF the infinity."""
    return ' '.join({'NAN': '7fc00000', 'INF': '7f800000', '-NAN': 'ffc00001'}.get(x) or bits(x) if isinstance(x, str) else bits(x) for x in v)


def actor_name(actor):
    """An actor's name, from the player's code.bin."""
    rows = (pathlib.Path(__file__).resolve().parents[2] / 'src/game/actor/actor_names_0x005D0FF8.inc').read_text()
    at = int(re.search(r'ACTOR_NAME\(%d, (0x\w+)\)' % actor, rows).group(1), 16) - 0x100000
    code = arm_original.code_bin_path().read_bytes()
    return code[at:code.index(b'\0', at)].decode()


def record(actor=CLIP, typ=6, room=0, m2c0=0, unique=5, serial=3, waits=(0, 0, 0, 0), place=(1, 2, 3), scale=(1, 1, 1), angles=(0, 0, 0),
           links=()):
    return ' '.join(('lvrec %s %x %x %x %x %x %s %s %s %s %s' % (
        'none' if actor is None else '%x' % actor, typ, room, m2c0, unique, serial, ' '.join('%x' % v for v in waits), b(*place),
        b(*scale), ' '.join('%x' % a for a in angles), ' '.join('%x' % v for v in links))).split())


def profile(actor=CLIP, m23=0, far=-1.0, reaction=0, shapes=((8, 1, 1, 1), (8, 1, 1, 1), None, None)):
    return 'lvprof %x %x %s %x %s' % (actor, m23, b(far), reaction,
                                      ' '.join('-' if s is None else '%x,%s' % (s[0] & 0xFFFF, b(*s[1:]).replace(' ', ',')) for s in shapes))


def box(i, number, arg1=0, state=0, low=(-20, -5, -20), high=(20, 5, 20)):
    return 'lvbox %x %x %x %x %s' % (i, number, arg1, state & 0xFF, b(*low, *high))


ROOMS = [box(0, 1), box(1, 2, 1, low=(20, -5, -20), high=(60, 5, 20)), box(2, 1, 2), box(3, 4, 0), box(4, 5, 5, 1), box(5, 6, 6, -1)]


def world(heap=0x400000, own=0, kind=5, stage=2, rooms=6, room=0):
    """A heap with a stage and the object in it, and all that a clip's maker reads."""
    return ['jheap %x' % heap, 'tstage %x' % stage, 'jroom 1', 'lvroom %x 107' % kind, 'lvmgr 1', 'lvfx 3', VIEW, 'lvlink ' + b(1, 2, 3)] + (
        ['lvstage %x %x' % (rooms, room)] + ROOMS if stage == 2 else []) + ['lvnew %x' % own, profile()]


MODES = ['tactors 1 1 0 0', 'qnew 1 0 1 0']   # what 'qmode' sets out by


# Nothing holds the actors up; or something does, and says yes of one with bit 1 of its +0x2E0 and no of one that is to go
HELD = [['qmode ' + mode, 'lvset 0 2e0 4 %d' % yes, 'lvset 0 2d7 1 %d' % gone] for mode, yes, gone in (
    ('none', 0, 0), ('n', 0, 1), ('o', 2, 0), ('o', 2, 1), ('0', 0, 1), ('0', 2, 0))]


def do(i, *words):
    return 'lvdo %x %s' % (i, ' '.join(str(w) for w in words))


def szs(name, data=b'made up', key_of=None):
    """An archive of one file, as Yaz0 with nothing shortened; `key_of`: the name its key is made from."""
    key = 0
    for ch in (key_of or name).encode():
        key = (key * 0x65 + ch) & 0xFFFFFFFF
    text = name.encode() + b'\0'
    text += bytes(-len(text) % 4)
    head = 0x14 + 12 + 16 + 8 + len(text)
    start = (head + 0x7F) & ~0x7F
    sarc = (b'SARC' + struct.pack('<HHIII', 0x14, 0xFEFF, start + len(data), start, 0x100) +
            b'SFAT' + struct.pack('<HHI', 12, 1, 0x65) + struct.pack('<4I', key, 0x01000000, 0, len(data)) +
            b'SFNT' + struct.pack('<HH', 8, 0) + text)
    sarc += bytes(start - len(sarc)) + data
    out = b'Yaz0' + struct.pack('>I', len(sarc)) + bytes(8)
    for i in range(0, len(sarc), 8):
        out += b'\xFF' + sarc[i:i + 8].ljust(8, b'\0')
    return out.hex()


ANOTHERS_KEY = 'jfile Archive/ActorProfile.szs ' + szs('Nothing.byaml', key_of='AreaChangeClip.byaml')   # found, and then no file
NO_PROFILES = 'jfile Archive/ActorProfile.szs ' + szs('Nothing.byaml')


def the_object(case):
    """Made, given its heaps, and deleted."""
    for own in (0, WORLD_ROOM, 0x1000, WORLD_ROOM + 0x200000):
        there = own != 0x1000   # else there is no room for it
        case(world(0x600000, own) + (['lvlists 8', 'lvkind 0'] if there else []) + (['lvdel'] if own else []))
    case(['jheap 60000', 'tstage 1', 'lvmgr 0', 'lvnew 3dc98', 'lvdel'])   # no room for its table
    case(world(0x380000) + ['lvtable %x' % (n & 0xFFFFFFFF) for n in (0, 1, 2, 7, 8, -1, 0x165, 0x7FFFFFF)] + ['lvtable 0'])
    case(world(0x380000, WORLD_ROOM) + ['lvtable 7ffffff', 'lvdel'])   # deleted with no table
    case(world(0x380000, WORLD_ROOM) + ['lvgone disposer', 'lvdel'])   # and when it is not the one the game keeps
    for n in (0, 3, 4, 5, 8):
        for by_links in (0, 1):
            case(world() + ['lvlists %x' % n, 'lvkind %d' % by_links] + (['lvkind %d' % by_links] if n else []) + ['lvagain 0', 'lvagain 3'])
    case(world(0x3E800 + 0x20000) + ['lvlists 8', 'lvkind 0', 'lvkind 1'])   # no room for the heaps
    for size in (0x596E0, 0x596F0, 0x59700, 0x59710, 0x59720):   # nor for the group, once a clip has the rest
        case(world(size) + [record(), 'lvmake m', 'lvlists 8', 'lvkind 0'])
    case(world() + ['lvlists 8', 'lvgone map', 'lvkind 0'], 'fault@4ad59c')
    case(world() + ['lvlists 8', 'lvgone root', 'lvkind 0'], 'fault@4c47b4')
    for own, how in ((0, 'c'), (0x380000, 'g'), (0x380000, 'c')):
        case([NO_PROFILES] + world(0xC00000, own) + ['lvlists 8', 'lvheaps ' + how, 'lvkind 0'] + (['lvdel'] if own else []), start=ARCHIVES)
    case([NO_PROFILES] + world(0x800000, WORLD_ROOM + 0x30000) + ['lvheaps g'], 'fault@325034', start=ARCHIVES)   # no room to read them in
    case([ANOTHERS_KEY] + world(0xC00000) + ['lvheaps c'], start=ARCHIVES)
    case(world(0xC00000) + ['lvheaps c'], 'notported@324ac4', start=ARCHIVES)   # the player's own
    case(['jfile Archive/ActorProfile.szs none'] + world(0x800000) + ['lvheaps c'], 'fault@325034', start=ARCHIVES)
    case([NO_PROFILES] + world(0x800000) + ['lvgone root', 'lvheaps c'], 'fault@10c0cc', start=ARCHIVES)
    case([NO_PROFILES] + world(0x800000, 0x3DCA0) + ['lvheaps g'], 'fault@4c5a60', start=ARCHIVES)


def every_actor(case):
    """What every actor is and does."""
    for typ, m2c0 in ((6, 0), (5, 1), (1, 3)):
        ops = MODES + world() + [record(typ=typ, m2c0=m2c0, waits=(1, 2, 0x103, 0x204), links=(1, -1 & 0xFFFF)), 'lvmake a']
        for how, number in ((1, 6), (1, 7), (0, 0), (2, 6), (1, 0x107)):
            ops += ['lvset 0 2d7 1 0', do(0, 's24', '%x' % how, '%x' % number)]
        ops += [do(0, 's14'), do(0, 's8'), do(0, 's1c'), do(0, 's20', 1), do(0, 's28', 9)]
        for held in HELD:
            ops += held + [do(0, 's18'), do(0, '4eceb0')]
        case(ops + [do(0, 'drop')])
    for heard in (0, 1):   # listening to something when it is deleted, or only said to
        case(world() + [record(), 'lvmake a', 'lvtold 0 %d' % heard, do(0, 'drop')])
    case(world() + [record(), 'lvgone actors', 'lvmake a'], 'fault@4ed06c')
    case(world() + [record(), 'jroom 0', 'lvmake a'], 'fault@4ed084')


def shared_class(case):
    """The class nearly every kind is built on: made, seen or not, its frame's ends, let go."""
    for reaction in (0, 5):
        for far in (400.0, -1.0, 'NAN'):
            ops = world() + [profile(far=far, reaction=reaction), record(place=(3, -4, 'NAN'), angles=(1, 0xFFFFFFF0, 3)), 'lvmake s', do(0, 's48')]
            for how, number in ((1, 6), (1, 7), (0, 0)):
                ops += ['lvset 0 2d7 1 0', do(0, 's24', '%x' % how, '%x' % number)]
            case(ops + ['lvreact %x' % k for k in (0, 3, 4, 0xFFFFFFFF)] + [do(0, 's38'), do(0, 'drop')])
    # seen: by how far it is from the view's middle, and by its room and Link's
    ops = world() + [record(), 'lvmake s']
    for far in (400.0, 25.0, 0.0, -0.0, -1.0, 'NAN', '-NAN', 'INF', 1e-41):
        ops += ['lvset 0 3ac 4 ' + b(far)]
        for place in ((3, 4, 9), (3, -4.0000005, 0), (0, 0, 100), (1e-30, 0, 0), ('NAN', 0, 0), (0, 'INF', 0), (20, 0, 0)):
            ops += [do(0, 'place', b(*place)), do(0, 's34')]
    ops += ['lvview ' + b(0, 1, 0, 2, -1, 0, 0.5, -3, 0, 0, 1, 7), 'lvset 0 3ac 4 ' + b(30.0)]
    for place in ((3, 4, 9), (-4, 1, 2), (1, 2, 3)):
        ops += [do(0, 'place', b(*place)), do(0, 's34')]
    case(ops)
    ops = world() + [profile(far=400.0), record(), 'lvmake s']
    for here in range(6):
        ops += ['lvstage 6 %x' % here]
        for room in (-1, 0, 1, 2, 3, 4, 5, -100):
            ops += ['lvset 0 54 2 %x' % (room & 0xFFFF), do(0, 's34')]
    ops += ['lvstage 0 0', 'lvset 0 54 2 1', do(0, 's34'), 'tstage 1', do(0, 's34'), 'lvgone map', 'lvset 0 54 2 ffff', do(0, 's34')]
    case(ops)
    near = world() + [profile(far=400.0), record(), 'lvmake s']
    case(near + ['lvview none', do(0, 's34')], 'fault@14f7bc')
    case(near + ['lvview bare', do(0, 's34')], 'fault@115ca8')
    case(near + ['lvgone map', do(0, 's34')], 'fault@581ca4')
    case(near + ['lvstage 6 ffff', do(0, 's34')], 'fault@581cfc')
    # whether it moves, and what is kept of its place: of the class itself, and of a made-up kind whose slot +0x38 answers 1
    for cls in 'sk':
        ops = MODES + world() + [profile(far=400.0), record(), 'lvmake ' + cls]
        for held in HELD:
            for seen in (0, 1):
                for a, c in ((0, 0), (1, 0), (0, 1), (1, 1)):
                    ops += held + [do(0, 'place', b(100 * seen, a, c)), 'lvset 0 391 1 %d' % a, 'lvset 0 3cc 1 %d' % c, do(0, 's18')]
        case(ops)
    # the frame's end: its two counts, its sound objects
    ops = world() + [record(), 'lvmake s', 'lvset 0 395 1 2', 'lvset 0 396 1 1'] + [do(0, 's20', how) for how in (0, 1, 2, 2, 2, 0xFFFFFFFF)]
    ops += ['lvsound 0 4', 'lvsnd 1 4d 1', 'lvsnd 2 30 1', 'lvsnd 2 48 1', 'lvsndat 0 3f0 0', 'lvsndat 0 3f4 1', do(0, 's20', 0), 'lvsndat 0 3f4 2',
            do(0, 's20', 0), 'lvsnd 2 48 0', do(0, 's20', 2), do(0, 's20', 1), 'lvsnd 2 30 0', 'lvsndat 0 3f4 3', do(0, 's20', 2),
            'lvsnd 1 4d 0', do(0, 's20', 2)]
    case(ops)
    case(world() + [record(), 'lvmake s', 'lvsound 0 3', do(0, 'drop')])
    case(world() + [record(), 'lvmake s', 'lvsound 0 1', 'lvsnd 0 14 0', 'lvsndat 0 3f0 0', do(0, 's20', 0)], 'fault@19a4c8')
    # set up: gone already, its effects by its name, its models
    case(world() + [record(), 'lvmake m', do(0, 's8'), 'lvset 0 2d7 1 1', do(0, 's8'), do(0, 's3c'), do(0, 's48')])
    case(world() + [record(), 'lvmake s', 'lvset 0 2d7 1 1', do(0, 's8'), 'lvset 0 344 4 1', do(0, 's3c'), do(0, 's40')])
    case(world() + [record(), 'lvmake s', do(0, 's8')], 'notported@544088')
    case(world() + [record(), 'lvmake s', 'lvset 0 344 4 1', do(0, 'drop')], 'notported@352a48')
    for m23 in (0, 1, 2):
        ops = world() + [profile(m23=m23), record(), 'lvmake s', do(0, 's40')] + [do(0, 's44', a, z) for a in (0, 1) for z in (0, 1)]
        ops += ['lvset 0 34c 4 1', do(0, 's44', 0, 0), do(0, 's44', 'ffffffff', '80000000')]
        case(ops + ([do(0, 's40')] if m23 == 0 else []) + ([do(0, 's44', 1, 1)] if m23 == 2 else []))
    models = [profile(m23=1), record(), 'lvmake s', 'lvset 0 34c 4 1']
    case(world() + models + [do(0, 's40')], 'notported@1501d0')
    case(world() + models + [do(0, 's44', 1, 0)], 'notported@4d0194')
    case(world() + models + [do(0, 's44', 0, 1)], 'notported@4d0268')
    case(world() + models + ['lvset 0 2d0 4 0', do(0, 's48'), do(0, 's40'), do(0, 's44', 1, 1)])
    case(world() + models + [do(0, '1507a8')], 'notported@14d9d8')
    for what, at in (('none', 0x151000), ('bare', 0x151004), ('empty', 0x58185C), ('lost', 0x581870)):
        case(world() + ['lvfx ' + what, record(), 'lvmake s'], 'fault@%x' % at)
    case(world() + ['lvfx 0', record(), 'lvmake s'])
    for i in (0, 4):
        # a file of sounds' links with its kind's name in it, and one without
        case(world() + ['lvfx 5 %d %s' % (i, link_file.sounds(['a', actor_name(CLIP)]).hex()), record(), 'lvmake s'], 'notported@2978fc')
        case(world() + ['lvfx 5 %d %s' % (i, link_file.sounds(['a', actor_name(CLIP)[:-1]]).hex()), record(), 'lvmake s'])


def shapes(case):
    """A profile's shapes where an entry stands, of every type."""
    rng = random.Random(1)
    angle = lambda: rng.choice((0, 0, 0x40000000, 0x80000000, 0xC0000000, 0x1000000, 0xFFFFFFFF, 0x00FFFFFF, rng.getrandbits(32)))
    value = lambda: rng.choice((0.0, -0.0, 1.0, -1.0, 0.5, 3.75, 1e-41, 1e20, 'NAN', '-NAN', 'INF', rng.uniform(-50, 50), rng.uniform(-2, 2)))
    plain = lambda: rng.uniform(-30, 30)
    for typ in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, -1):
        ops = world()
        for i in range(24):
            v = plain if i % 3 else value
            four = [(typ, v(), v(), v()) if k == i % 4 else (rng.choice((0, 6, 7, 8)), v(), v(), v()) for k in range(4)]
            ops += [profile(shapes=four), record(typ=rng.choice((0, 1, 4, 5, 6, 7)), place=(v(), v(), v()), scale=(v(), v(), v()),
                                                 angles=(angle(), angle(), angle())), 'lvshape %x' % (i % 4)]
            if typ == 8:
                ops += ['lvupdate %x %x' % (i, rng.randrange(1, 3))]
        case(ops + ['lvshape 4', 'lvshape ffffffff', 'lvloose %x' % (typ & 0xFFFFFFFF)])
    # half a side of each type, as asked and past the four
    ops = world()
    for typ in range(12):
        v = lambda: rng.choice((rng.uniform(-9, 9), 'NAN', 1e-41))
        ops += [profile(shapes=[(typ, v(), v(), v()) for _ in range(4)]), record(scale=(v(), v(), v()))]
        ops += ['lvhalf %x %x' % (k, way) for k in (0, 3, 4, 0x80000000) for way in (0, 1, 2, 0xFFFFFFFF)]
    case(ops)
    for typ, at in ((1, 0x43244C), (5, 0x432374), (6, 0x432F48), (7, 0x433694), (9, 0x433020)):
        case(world() + ['lvloose %x' % typ, 'lvupdate 0 1'], 'notported@%x' % at)
    # no room for one
    case(['jheap 180', 'lvmgr 0', 'tstage 0'] + ['lvloose %x' % t for t in (8, 1, 5, 6, 7, 8, 9)] * 3)
    # a box's own box, with what does not compare and what is lost
    ops = world() + ['lvloose 8']
    for i in range(80):
        v = plain if i % 2 else value
        ops += ['lvput 0 %s' % b(*[v() for _ in range(15)]), 'lvupdate 0 1']
    case(ops)


def colliders(case):
    """Put in the cells, in a room's lists and in every room's; taken out again."""
    small, wide = 0.5, 1.5
    ops = world() + ['lvunits 2', record(), 'lvspawn 2', record(room=1), 'lvspawn 2']   # the actors 1 and 400002, in the rooms 0 and 1
    n = 0
    one = [1, 0, 0, 0, 1, 0, 0, 0, 1]
    for owned in (0, 1):
        for size in ((small,) * 3, (2, 9, 2), (2.0000002, 1, 1), (1, 1, 2.0000002), ('NAN', 1, 1), (1, 1, 'NAN'), (wide, 1, -3)):
            for place in ((0, 0, 0), (-19.9, 1, 19.9), (900, 0, -900), (-900, 0, 900), ('NAN', 0, 'NAN'), (-26, 0, 25.99), (24, 0, -24.0)):
                for actor, room, layer, how in ((0, '0', 0, 0), (1, '-', 5, 0), (0x400002, '-', 6, 0), (1, 'ff9c', 0xFFFFFFFF, 0), (3, '1', 2, 0),
                                                (1, '3', 3, 1), (1, 'ffff', 7, 1)):
                    if rng_skip(n):
                        n += 1
                        continue
                    n += 1
                    ops += ['lvloose 8', 'lvput %x %s' % (len([o for o in ops if o.startswith('lvloose')]), b(*place, *size, *one)),
                            'lvcol %d %x %x %s %x %d' % (owned, len([o for o in ops if o.startswith('lvloose')]), actor, room, layer, how)]
    made = len([o for o in ops if o.startswith('lvcol')])
    for i in range(0, made, 3):
        ops += ['lvcoladd %x %x %d' % (i, i % 7, i % 2)]   # in one already
    ops += ['lvcoldrop %x' % (i * 7 % (made - i)) for i in range(made)] + ['lvcol 0 0 1 - 0 2', 'lvcoldrop 0']   # the last in no list
    case(ops)
    lone = ['lvloose 8', 'lvput 0 ' + b(0, 0, 0, 1, 1, 1, *one)]
    big = ['lvloose 8', 'lvput 0 ' + b(0, 0, 0, 5, 1, 1, *one)]
    case(world() + ['lvcol 0 none 0 0 0 0'], 'fault@4a8858')
    for owned, a, z in ((0, 0x4A889C, 0x4A88A0), (1, 0x4A8810, 0x4A8814)):
        case(world() + lone + ['lvgone map', 'lvcol %d 0 0 ff9c 0 0' % owned], 'fault@%x' % a)
        case(world() + lone + ['tstage 1', 'lvcol %d 0 0 ff9c 0 0' % owned], 'fault@%x' % z)
    case(world() + lone + ['lvgone map', 'lvcol 0 0 0 0 0 0'], 'fault@581a30')
    case(world() + lone + ['tstage 1', 'lvcol 0 0 0 0 0 0'], 'fault@581a40')
    case(world() + lone + ['lvmgr 0', 'lvcol 0 0 0 0 0 0'], 'fault@10f1dc')
    case(world() + big + ['lvmgr 0', 'lvcol 0 0 0 ffff 0 0'], 'fault@10f1dc')
    case(world() + big + ['lvgone map', 'lvcol 0 0 0 0 0 0'], 'fault@4a7fc8')
    case(world() + lone + ['lvgone actors', 'lvcol 0 0 1 0 0 0'], 'fault@52fba8')


def rng_skip(n):
    """Which of the drawn-out combinations are left out: most, the same ones each time."""
    return n * 7919 % 11 > 2


def queries(case):
    """What answers in the lists of a room and of every room."""
    nothing = b(0, 0, 0, 0, 0, 0)
    base = world() + ['lvunits 2', record(), 'lvspawn 2', record(room=1), 'lvspawn 2', 'lvloose 8']
    ops = list(base)
    for k, (l, r, actor, on, answer, stop) in enumerate((
            (0, 0xFFFFFFFF, 9, 1, 1, 0), (0, 0, 9, 1, 0, 0), (0, 0, 1, 1, 1, 0), (0, 1, 9, 1, 1, 1), (8, 0xFFFFFFFF, 0, 1, 1, 0), (8, 0, 7, 0, 1, 0),
            (14, 0, 9, 1, 1, 0), (14, 0xFFFFFFFF, 9, 1, 1, 1), (14, 0xFFFFFFFF, 8, 1, 1, 0), (3, 1, 9, 1, 1, 0), (3, 0, 5, 1, 0, 1), (0, 0xFFFFFFFF, 5, 1, 0, 0))):
        ops += ['lvtarget %x %x %x %x %d %d %d %s' % (k, l, r, actor, on, answer, stop, b(k + 0.25, 0, -k, 0.1 * k, 1e20 if k == 4 else 1, 0))]
    rng = random.Random(3)
    for actor in (0, 1, 2, 9, 0x400002, 0x400001, 5):
        for mask in (0, 1, 0x4100, 0x7FFF, 8, 0x100, 0xFFFF8000, 0x4001, 9):
            place = rng.choice(('none', b(1, 2, 3).replace(' ', ','), b(1e20, -0.0, 5).replace(' ', ',')))
            ops += ['lvquery %x %x %s %s %x %s' % (actor, mask, place, rng.choice(('0', 'none')), rng.choice((0xFFFF, 0, 3)), b(rng.random()))]
    ops += ['lvstage 6 1', 'lvquery 9 7fff 0,0,0 0 0 0', 'lvstage 6 ffff', 'lvquery 9 7fff 0,0,0 0 0 0', 'lvquery 1 1 0,0,0 0 0 0', 'lvquery 2 7fff 0,0,0 0 0 0']
    ops += ['lvask %s %x %x' % (r, i, n) for r in '-01' for i in (0, 3, 8, 14, 15, 0xFFFFFFFF) for n in (2, 9)]
    ops += ['lvset 0 2d7 1 1', 'lvquery 1 7fff 0,0,0 0 0 0']   # one that is to go is not found
    case(ops)
    case(base + ['lvtarget 0 0 ffffffff 9 1 1 0 ' + nothing, 'lvgone map', 'lvquery 9 1 none 0 0 0'], 'fault@4a8fac')
    case(base + ['lvgone map', 'lvquery 1 1 none 0 0 0'], 'fault@4a8fd4')
    case(base + ['tstage 1', 'lvquery 9 1 none 0 0 0'], 'fault@4a8fb8')
    case(base + ['lvmgr 0', 'lvquery 1 1 none 0 0 0'], 'fault@4a9a24')
    case(base + ['lvmgr 0', 'lvstage 6 ffff', 'lvquery 9 1 none 0 0 0'], 'fault@4a9af8')
    case(base + ['lvmgr 0', 'lvstage 6 ffff', 'lvquery 9 0 none 0 0 0'])
    case(base + ['lvgone actors', 'lvquery 9 1 none 0 0 0'], 'fault@52fba8')


def clips(case):
    """The clips made, looking for Link, and what the area change's does once he is there."""
    turned = (0, 0x20000000, 0)
    for cls in 'cm':
        for kind in (5, 0x10):
            for shp in (((8, 1, 1, 1), (8, 1, 2, 1), None, None), ((8, 4, 1, 1), None, None, None), ((8, .5, .5, .5), (6, 1, 1, 1), None, None)):
                if kind == 0x10 and shp[1] and shp[1][0] == 6:
                    continue   # its box is not ported
                ops = world(kind=kind) + [profile(shapes=shp)]
                for room, place, angles in ((0, (1, 2, 3), (0, 0, 0)), (1, (30, 0, -4), turned), (-1, (-7, 1, 8), turned)):
                    ops += [record(room=room & 0xFFFF, place=place, angles=angles), 'lvmake ' + cls]
                ops += ['lvtarget 0 8 ffffffff 9 1 0 0 ' + b(0, 0, 0, 0, 0, 0)]
                for i in range(3):
                    far, near = ('lvset %d 3ac 4 %s' % (i, b(v)) for v in (16.0, -1.0))
                    ops += ([do(i, 's8')] if cls == 'm' else []) + [do(i, 's18'), do(i, 's1c'), do(i, 's20', 2), far, do(i, 's34'), do(i, 's1c'), near,
                            do(i, 's34'), do(i, 'held', 0), do(i, 'held', 1), do(i, 's1c'), 'lvset %d 420 1 0' % i, do(i, 's1c'), 'lvset %d 420 1 1' % i,
                            do(i, 'touches', 0, '4100')]
                if cls == 'c':
                    ops += ['lvtarget 1 e ffffffff 9 1 1 0 ' + b(0, 0, 0, 0, 0, 0)] + [do(i, 's1c') for i in range(3)] + [do(0, 's4c')]
                case(ops + [do(0, 'drop')] * 3)
    case(world() + [profile(shapes=(None,) * 4), record(), 'lvmake c'], 'fault@1516c0')
    # room for the clip and no more: not for its shape, its collider, its second shape (then it has none) or its second collider
    for size, kind, stop in ((0x59B60, 5, 'fault@1516c0'), (0x59BC0, 5, 'fault@151680'), (0x59C00, 0x10, None), (0x59C90, 0x10, 'fault@15170c')):
        case(world(size, kind=kind) + [record(), 'lvmake c'], stop)
    case(world(0x59900) + [record(), 'lvmake m'])   # not for the clip itself
    # with a heap each, from the units: deleted with the object, before and after their first frames
    for run in ([], ['lvframe 1'], ['lvframe 1', 'lvframe 2']):
        ops = world(0x800000, WORLD_ROOM + 0x1000, kind=0x10) + ['lvunits 6']
        for i, room in enumerate((0xFFFF, 0, 1, 0xFFFF, 1)):
            ops += [record(room=room, serial=3 + i), 'lvspawn %d' % (i % 2)]
        case(ops + run + ['lvdel'])
    # Link inside: on his way to an entrance, or not
    here = ['lvtarget 0 8 ffffffff 9 1 1 0 ' + b(0, 0, 0, 0, 0, 0), 'lvent 3 11 ' + b(5, 0, 0), 'lvent 1 12 ' + b(-5, 1, 0), 'lvent 9 13 ' + b(0, 0, 0),
            'lvent 4 11 ' + b(-5, 0, 0), 'lvent 5 14 ' + b('NAN', 0, 0)]
    way = lambda links, link: world() + here + [record(place=(0, 0, 0), links=links), 'lvmake m', 'lvlink ' + b(*link)]
    for links, link in (((), (1, 0, 0)), ((0x11,), (1, 0, 0)), ((0, 0xFFFF, 0x99, 0x12), (-1, 0, 0)), ((0x11, 0x99), (1e-20, 0, 0)), ((0x12,), (-0.1, 0.4, 9)),
                        ((0x14,), (1, 0, 0)), ((0x11,), ('NAN', 0, 0))):
        case(way(links, link) + [do(0, 's1c'), do(0, 's4c')])
    for links, link in (((0x11,), (-1, 0, 0)), ((0, 0x12, 0x11), (-1, 0, 0)), ((0x13,), (4, 4, 4)), ((0x12,), (0.1, 0.4, 9)), ((0x11,), (-0.0, 3, 0))):
        case(way(links, link) + [do(0, 's1c')], 'notported@291cf0')
    case(way((0x11,), (-1, 0, 0)) + [do(0, 'held', 1, 1)])   # held: he goes nowhere
    case(way((0x11,), (-1, 0, 0)) + [do(0, 'held', 0, 1)], 'notported@291cf0')
    case(way((0x11,), (1, 0, 0)) + ['lvlink none', do(0, 's1c')], 'fault@261220')
    case(way((0x11,), (1, 0, 0)) + ['lvlink bare', do(0, 's1c')], 'fault@115c74')
    case(way((0x11,), (1, 0, 0)) + ['tstage 1', do(0, 's4c')])
    case(way((), (1, 0, 0)) + ['lvfind %x %d' % (u, there) for u in (0x11, 0x14, 0x99, 0) for there in (0, 1)])
    case(way((0x11,), (1, 0, 0)) + ['lvgone map', do(0, 's4c')], 'fault@581f54')


# The player's stages that have something to make at once with an empty save, of the 295
WITH_SOME = ('AttractionDark2 CaveDark9 CaveLight18 CaveLight25 DungeonCastle1 DungeonCastle2 DungeonCastle3 DungeonCastle4 DungeonCastle5 '
             'DungeonDark1 DungeonDark2 DungeonDark3 DungeonDokuro1 DungeonDokuro2 DungeonEast1 DungeonEast2 DungeonHagure1 '
             'DungeonIce1 DungeonKame1 DungeonKame2 DungeonSand1 DungeonSand2 DungeonSand3 DungeonWater1 DungeonWater2 '
             'DungeonWind1 DungeonWind2 DungeonWind3 IndoorLight12 IndoorLight16').split()


def frames(case):
    """The player's rooms: every clip of a stage made from its file, run for a few frames and deleted with the object."""
    paths = ['World/Byaml/%s_stage.byaml' % name for name in WITH_SOME]
    for i in range(0, len(paths), 8):
        ops = [NO_PROFILES, 'jheap %x' % (0x7A0000 + 8 * 0x178000)]   # the scenery's heaps stay in it
        for p in paths[i:i + 8]:
            ops += ['tfile ' + p, 'tstage 2', 'lvstage - 0', 'jroom 1', NOTHING, 'tlinks f', 'lvroom 5 1', 'lvmgr 1', 'lvfx 3', VIEW, 'lvlists 8', 'lvnew 780000',
                    profile(), 'lvheaps g', 'lvkind 0', 'lvobjs', 'lvframe 1', 'lvframe 2', 'lvdel']
        case(ops, start=ARCHIVES + ['tmodel all'])


def life_cases():
    out = []

    def case(ops, stop=None, start=BOOT):
        out.append((NORMAL, start + list(ops), stop))

    for f in (the_object, every_actor, shared_class, shapes, colliders, queries, clips, frames):
        f(case)
    return out


@test('actor_life', sources=startup_run.SOURCES + ME)
def actor_life(c):
    """The actors' object, its heaps, and the clips' lives: every byte of the object, the actors, their shapes and colliders, the lists and
    the table, and the heaps, after each step."""
    startup_run.run(c, 'actor_life', life_cases(), waive=WAIVE, dead=DEAD, functions=FUNCTIONS, start=ARCHIVES)
