"""The field beyond an edge read ahead: the strips along a field's edges (the actor AreaLoad, src/game/actor/area_change_clip.cpp) and what
Link standing in one asks for, handed to the background loading and read there (src/game/common/object_00709df8.cpp,
src/game/app/game_threads.cpp), each against the original in Unicorn after main. docs/world-frame.md, "Read ahead"."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import byaml  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import BOOT, NO_PROFILES, VIEW, b, do, profile, record, world  # noqa: E402
from test_neighbor import SLOTS  # noqa: E402
from test_stage_file import ARCHIVES, NORMAL, NOTHING, id_of  # noqa: E402

ME = ['tests/differential/test_read_ahead.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_neighbor.py',
      'tests/differential/test_model_instance.py', 'tests/differential/test_bch_file.py', 'tests/differential/test_stage_file.py',
      'tests/objects/byaml_file.py', 'tools/byaml.py']
STRIP = 358   # AreaLoad
STANDS = 'lvtarget 0 8 ffffffff 9 1 0 0 ' + b(0, 0, 0, 0, 0, 0)   # what stands in every room, in the list a clip looks in
SHAPE = profile(STRIP, shapes=((8, .5, .5, .5), None, None, None))

STRIP_FUNCTIONS = [(0x0060A600, 116), (0x004A8304, 48), (0x004C5D28, 72), (0x004C5D7C, 4), (0x00584208, 8), (0x0058F3F0, 8), (0x0053FD24, 12)]


def strip_cases():
    out = []

    def case(ops, stop=None, base=None):
        out.append((NORMAL, BOOT + (world() if base is None else base) + [SHAPE] + ops, stop))

    leads = lambda entrance=0, kind=0, number=18: 'lvexit %x %x %x' % (entrance & 0xFFFF, kind & 0xFFFF, number & 0xFFFF)
    strip = [record(STRIP, place=(1, 2, 3), scale=(4, 5, 6)), leads(), 'lvmake l']
    # made to lead everywhere and nowhere, its text, deleted
    ops = []
    for to in ((0, 0, 18), (-1, 1, 26), (5, 0xFF, 3), (0, 3, -1), (0x7FFF, 0x180, 0x7FFF), (-0x8000, 0x7F, -0x8000)):
        ops += [record(STRIP), leads(*to), 'lvmake l']
    case(ops + [do(0, 's48')] + [do(0, 'drop')] * 6)
    # stood in and not, at its sides; when Link may leave and may not; leading nowhere; not looking
    ops = strip + ['lvgo 1', STANDS]
    for place in ((1, 2, 3), (-1, 2, 3), (-1.01, 2, 3), (3, 4.5, 6), (3, 4.51, 6), (3, 4.5, -0.01)):
        ops += ['lvstand 0 ' + b(*place), do(0, 's1c')]
    ops += ['lvstand 0 ' + b(1, 2, 3), 'lvgo 0', do(0, 's1c'), 'lvgo 1', do(0, 'held', 1, 1), 'lvset 0 420 1 0', do(0, 's1c')]
    case(ops)
    # (with +0x80 at 3 an asking would go on to the thread that loads, and there is none here)
    case([record(STRIP), leads(0, 0xFF, 3), 'lvmake l', 'ahsteps 3', 'lvgo 1', do(0, 's4c'), 'lvgo 0', do(0, 's4c')])
    # no room for one, nor for its collider; no Link, nothing at his +0x14, no world
    case([record(STRIP), 'lvmake l'], base=world(0x59900))
    case([record(STRIP), 'lvmake l'], 'fault@151680', base=world(0x59BC0))
    case(strip + ['lvlink none', do(0, 's4c')], 'fault@53fd24')
    case(strip + ['lvgo none', do(0, 's4c')], 'fault@53fd3c')
    case(strip + ['lvgo 1', 'jroom 0', do(0, 's4c')], 'fault@4ef654')
    # a collider taken out of each kind of list, and out of none
    one = ['lvloose 8', 'lvput 0 ' + b(0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1)]
    ops = list(one)
    for i, (layer, how) in enumerate(((0, 0), (5, 0), (3, 1), (0, 2))):
        ops += ['lvcol 0 0 0 0 %x %d' % (layer, how)]
    case(ops + ['lvcolout %d' % i for i in (1, 1, 3, 0, 2, 2)] + ['lvcoladd 1 2 0', 'lvcolout 1'] + ['lvcoldrop 0'] * 4)
    # a field of the player's made from its file, stood in at their edges; as if a strip waited for no room (its profile's +0x21)
    ops = [NO_PROFILES, 'jheap 1000000', 'tfile World/Byaml/FieldLight22_stage.byaml', 'tstage 2', 'lvstage - 0', 'jroom 1', NOTHING, 'tlinks f',
           'lvroom 0 1', 'lvmgr 1', 'lvfx 3', VIEW, 'lvlists 8', 'lvlink ' + b(0, 0, 0), 'lvnew 780000', SHAPE, 'tprof %x 1 0' % STRIP,
           'lvheaps g', 'lvkind 0', 'lvobjs', 'lvgo 1', STANDS,
           'lvframe 1', 'lvstand 0 ' + b(0, 0, -13), 'lvframe 1', 'lvstand 0 ' + b(-13, 0, -5), 'lvframe 1', 'lvdel']
    out.append((NORMAL, ARCHIVES + ['tmodel all'] + ops, None))
    return out


@test('read_ahead_strip', sources=startup_run.SOURCES + ME)
def strips(c):
    """The strips made, stood in and deleted: every byte of them, their shapes and colliders, the lists and the heaps."""
    startup_run.run(c, 'read_ahead_strip', strip_cases(), functions=STRIP_FUNCTIONS, start=BOOT)


# The game's threads, a heap for each of two stages, the one played in slot 4, and the world and the map as the game makes them
THREADS = ['iprep 20000', 'ktask r 40000', 'bcfgset 1 1 31 1 0 0', 'bcoinset 0 0 0 0', 'bsing 20000', 'bprep 5 6 1 1 31 1 0 0']
BASE = THREADS + SLOTS + ['jheap 40000', 'womake world', 'womake map', 'ahsteps 3']
# 0x001E256C's one waived way: a node at the list's offset, an element at address 0.
FUNCTIONS = [(0x004EF64C, 376), (0x004EF628, 32), (0x003AE7F4, 192), (0x003AE744, 124), (0x003AE7C4, 48), (0x001E256C, 164)]
N22, N19 = 'ahask 0 15 1 1', 'ahask 0 12 ffff 0'   # two fields of Hyrule that lead to each other, by their numbers
MS = 1_000_000


def own_strips(name):
    """The strips a field of the player's has, as its file gives them."""
    rom = startup_romfs.romfs()
    entry = rom.find('World/Byaml/%s_stage.byaml' % name)
    return [e for e in byaml.parse(rom.read(entry, 0, entry[2]))['Objs'] if e['ID'] == id_of(STRIP)]


def ahead_cases():
    out = []

    def case(ops, stop=None, base=BASE):
        out.append((NORMAL, base + ops, stop))

    # one asked for, again before it is read and after; the next, which forgets it; and the first again
    case([N19, N19, 'ahwake', N19, 'ahwake', N22, 'ahwake', N22, 'ahwait', N19, 'ahwake', 'ahproc 0', N22, 'ahwake'])
    # below 3 at +0x80; the same number of another kind, and another number
    case(['ahsteps 0', N19, 'ahsteps 2', N19, 'ahsteps ffffffff', N19, 'ahask 1 12 0 0', 'ahask 0 13 0 0', 'ahwake', 'ahask 1 12 0 0', 'ahwake'])
    # while it reads: the same is asked for, another, one of another kind; then waited for, 4 ms at a time
    slow = ['ahslow 1 %x' % (9 * MS), N19, 'ahwake']
    case(slow + [N19, N22, 'ahask 1 12 0 0', 'ahwait', N22, 'ahwake', 'ahwait'])
    case(slow + ['ahsleep 2327 0', N19, 'ahsleep 1 0', N19, 'ahslow 2 %x' % (4 * MS), N22, 'ahwake', 'ahwait'])
    # a place whose file is not there: nothing is held, and it is asked for again; a number and a kind past those there are
    case(['ahask 5 3f 0 0', 'ahwake', 'ahask 5 3f 0 0', 'ahwake', 'ahask ff ffffffff 0 0', 'ahwake'])
    # waited for with nothing asked for; the sleep, waking the parked thread or not
    case(['ahwait', 'ahsleep 0 0', 'ahsleep 1 0', 'ahsleep fffffff 0', N19, 'ahsleep fa0 0', 'ahsleep fa0 1', 'ahsleep 7fffffff 0', 'ahsleep 5 1'])
    # what the thread does with a request that is made while it waits after its last one, and when it is woken twice
    case([N19, 'ahwake', 'ahresume', N22, 'ahresume', 'ahwake', 'ahwake', 'ahresume'])
    for gone, ops, at in (('engine', [N19], 0x4EF670), ('thread', [N19], 0x4EF674), ('map', [N19], 0x582278), ('busy', [N19], 0x2DF508)):
        case(['ahnone ' + gone] + ops, 'fault@%x' % at)
    case([N19, 'ahnone root', N22], 'fault@4ef6b4')
    case([N19, 'ahnone root', 'ahwake'], 'fault@1e1a9c')
    case([N19, 'ahnone loader', 'ahwake'], 'fault@3ae778')
    case([N19, 'ahnone busy', 'ahwake'], 'fault@2df458')
    case(['ahnone parked', 'ahsleep 1 1'], 'fault@10c0cc')
    case(['ahask 3f 0 0 0'], 'fault@4ef77c')   # a kind with no rows
    # the player's own fields: Link beside a field's strips, in each, in none again, and in the last while the one before is read
    if os.environ.get('ALBW_DUMP'):
        for name, number in (('FieldLight22', 21), ('FieldLight19', 18)):
            strips = own_strips(name)
            stand = lambda x, y, z: 'lvstand 0 ' + b(x, y, z)
            ops = world(0x800000) + ['womake world', 'womake map', 'ahmap', 'ahsteps 3', 'lvroom 0 %x' % number, SHAPE, 'lvunits 10']
            for e in strips:
                ops += [record(STRIP, typ=e['TYP'], unique=e['UNQ'], serial=e['SER'], place=e['SRT'][6:9], scale=e['SRT'][:3]),
                        'lvexit %x %x %x' % (e['ARG'][0], e['ARG'][10], e['ARG'][11]), 'lvspawn 1']
            ops += [STANDS, 'lvgo 1', stand(0, 0, 0), 'lvframe 2', 'ahshow']
            for e in strips:
                ops += [stand(*e['SRT'][6:9]), 'lvframe 1', 'ahshow', 'lvframe 1', 'ahwake', 'lvframe 1', 'ahshow', stand(0, 0, 0), 'lvframe 1', 'ahshow']
            ops += ['ahslow 1 %x' % (9 * MS), stand(*strips[0]['SRT'][6:9]), 'lvframe 1', 'ahwake', stand(*strips[1]['SRT'][6:9]), 'lvframe 1',
                    'ahshow', 'ahwait', 'lvframe 1', 'ahwake', 'ahshow', 'ahwait', 'ahshow']
            case(ops, base=THREADS + SLOTS + ['tmodel all'])
    return out


@test('read_ahead', sources=startup_run.SOURCES + ME)
def ahead(c):
    """What a strip asks for, handed to the thread and read there, with the game's own threads: every byte of the threads and the archive."""
    startup_run.run(c, 'read_ahead', ahead_cases(), functions=FUNCTIONS, start=BASE, waive=[(0x001E25B0, 'held')])
