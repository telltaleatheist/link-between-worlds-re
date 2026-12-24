"""The game's start-up (src/game/app, src/game/sead's thread, random, resource, file-device and framework classes): the
original's main in Unicorn to 0x00101140 and ours, with the 3DS system calls answered the same way, then the managers made
again in heaps of every size around what they need; the heap tree and every object compared (tests/objects/startup_run.py)."""
import importlib.util
import os
import struct


def _load(name):   # the helpers live in tests/objects (not a harness folder): they are sources of these tests only
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')
    import sys
    if here not in sys.path:
        sys.path.insert(0, here)
    if name in sys.modules:   # one copy of each, the one other tests import: startup_run's snapshots find its objects there
        return sys.modules[name]
    spec = importlib.util.spec_from_file_location(name, os.path.join(here, name + '.py'))
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    try:
        spec.loader.exec_module(mod)
    except BaseException:
        del sys.modules[name]
        raise
    return mod


startup_run = _load('startup_run')
from check import test

ME = ['tests/differential/test_startup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}


def sweep(kind, low, high, answers):
    """One case per size: an operation the original faults on ends its case."""
    return [(answers, ['%s %x' % (kind, n)]) for n in range(low, high, 4)]


@test('startup_chain', sources=startup_run.SOURCES + ME)
def chain(c):
    """main to the framework's run (0x00100F68 to 0x00101288): the device memory sized (0x00102290, 0x00102304, 0x001022F4), sead's start-up
    (0x0010B480, 0x0010CDB8) with the root heap, the thread manager and main thread (0x0010DB24, 0x0010E250, 0x0010E1CC,
    0x0010EFDC, 0x0010F924, 0x0010F8E8, 0x0010F88C at each priority band), the global random generator (0x0010D5C8,
    0x0010FD28) and its disposer's destructor (0x0048BFF4), the system managers' heaps with the resource manager
    (0x0010C894, 0x0010D3F0) and the file-device manager (0x0010C930, 0x0010D78C, 0x0010CAE0, 0x0010D638); then
    "RootHeapMemory", "Framework" and the framework (0x00102070 down to 0x0010DA3C, 0x0010BF5C); the graphics allocator
    (0x00101E00, 0x00103D30, 0x00109904, 0x0010AEF8, 0x0010BB14), "GraphicSystem", the display mode (0x00103198,
    0x001060C0), the resource root (0x00101E6C, 0x00103E9C, 0x001066DC, 0x0010B3EC, the "any" device 0x0010949C,
    0x0010B380, 0x00109470, the VRAM slots 0x001063C0, 0x0010A714, 0x0010A574, 0x0010A644), the two singletons
    (0x00101ED4, 0x00101FBC, 0x00104164) and the run's argument (0x001031B4); each manager's and singleton's
    createInstance again; the managers, the allocator, the resource root and the singletons made anew in heaps of each
    size around what they need, the allocator with the VRAM flag set or missing, its regions' cursors moved around the
    banks, every display mode, and the main thread likewise."""
    cases = [(NORMAL, ['again', 'G']),
             ({'prio': 0x10, 'id': 7, 'rom': 0x2000}, []),
             ({'prio': 0x18, 'id': 0x1234, 'rom': 0}, []),
             ({'prio': 0x1F, 'id': 1, 'rom': 0x44}, []),
             ({'prio': 0x20, 'id': 2, 'rom': 0x1000}, []),
             ({'prio': 0x3F, 'id': 3, 'rom': 0x1000}, []),
             (NORMAL, ['M 400']),
             (NORMAL, ['g']),
             (NORMAL, ['n 40', 'n 4000000']),
             (NORMAL, ['N rom', 'N empty', 'N ' + 'x' * 40, 'N huge']),
             (NORMAL, ['S 0 10000'])]
    cases += [(NORMAL, ['S %x' % n]) for n in range(0xA0, 0x900, 8)]
    cases += [(NORMAL, ['S 0 %x' % n]) for n in range(0xA0, 0x900, 0x40)]
    small = {'prio': 0x30, 'id': 0x20, 'rom': 0x40}
    cases += sweep('R', 0xA8, 0x1B0, NORMAL)
    cases += sweep('F', 0xA8, 0x220, small)
    cases += sweep('T', 0xA8, 0x1D0, NORMAL)
    # What main makes after the framework: the graphics allocator in heaps around its 0x2C bytes and two regions, each
    # followed by the resource root, whose VRAM slots read the allocator's regions; the root in heaps around its parts;
    # the regions' cursors moved to each side of the banks; the two singletons; the display modes.
    big = 'q 3000'
    cases += [(NORMAL, ['x %x' % n, big]) for n in range(0xA8, 0x180, 4)]
    cases += [(NORMAL, ['v 400', big]), (NORMAL, ['Z', big])]
    cases += sweep('q', 0x2000, 0x2400, NORMAL)
    cases += [(NORMAL, ['c %s' % c, big]) for c in ('0 0', '1e000000 1f100000', '80000001 ffffff81', '1f2fff81 1f5fff81',
                                                     '1f2fff00 1f5fff00', '7fffff81 1f000000', 'ffffff00 0',
                                                     '1f000000 1e000000')]
    cases += sweep('l', 0xA8, 0x140, NORMAL) + sweep('e', 0xA8, 0x140, NORMAL)
    cases += [(NORMAL, ['d 700', 'd 701', 'd 701', 'd 702', 'd 703', 'd 6ff', 'D 1', 'D 0', 'd 0'])]
    # The sound system's start in a heap one word short of each of its blocks in turn, then in one that holds them all
    cases += [(NORMAL, ['sound %x' % n]) for n in startup_run.sound_short_sizes(NORMAL)]
    cases += [(NORMAL, ['sound again'])]
    # made up: each machine's change of state (0x0010BB50, 0x0010BC94, 0x0010CF7C) with handlers of the test's own,
    # none, and a logger set
    for m in (1, 2, 3):
        cases += [(NORMAL, ['smto %d 0 1 xe' % m, 'smto %d 1 0 n' % m, 'smto %d 0 1 n' % m])]
        cases += [(NORMAL, ['smto %d 0 1 nl' % m], 'notported@10beb4'),
                  (NORMAL, ['smto %d 0 20 l' % m], 'notported@10beb4')]   # a state past the names
    startup_run.run(c, 'startup_chain', cases, waive=WAIVE)


@test('startup_tasks', sources=startup_run.SOURCES + ME)
def tasks(c):
    """The framework's run (slot +0x10, 0x004A12E0) from its call at the end of main to the call of its slot +0x2C
    (0x00496678): the method tree manager's heap and manager (0x0049AE90, 0x0049546C, 0x0049A188, 0x0048E8AC and the nodes
    and trees they make: 0x001096AC, 0x00490A18, 0x0049FB60, 0x0049FBC4), the task manager (0x0049CE98, 0x0049E510,
    0x0049FA78, 0x0049DC40), its Prepare Thread (0x0049E064, 0x0048FAB0, 0x0049BEAC, started through 0x0049BD4C), its first
    task (0x0048E8DC, 0x0048E140, 0x00109868) and its pool of requests. The heap tree and every block the run allocates
    (written out by tests/objects/tasks_image.cpp) are compared, with the Prepare Thread's start and the thread's id as
    the host table is asked for them, and the run's second argument (the thread's stack size and priority) set each way.
    nn::os maps the priority to the kernel's (0x001042B8): the default 0x11 is 0x31, below the main thread, and waits
    for the core; 5 is 0x25 and runs at once, to its first wait; 0x20, 0x22 and -2 are refused, and the game panics."""
    ops = [['run'], ['a2 4000 -1', 'run'], ['a2 0 20', 'run'], ['a2 6000 22', 'run'], ['a2 0 0', 'run'],
           ['a2 0 -2', 'run'], ['a2 0 5', 'run']]
    cases = [(NORMAL, o) for o in ops]
    cases += [({'prio': 0x10, 'id': 7, 'rom': 0x2000}, ['run'])]
    # a tree node taken out alone (0x0049FB60): with and without a previous sibling, a parent and a next one
    cases += [(NORMAL, ['run'] + ['mdet %d' % n for n in range(8)])]
    startup_run.run(c, 'startup_tasks', cases, waive=TASK_WAIVE, functions=startup_run.TASK_FUNCTIONS)


MAKE_FUNCTIONS = [(0x0049D4A8, 716), (0x0049CEC8, 408), (0x0049D3D8, 200), (0x0057D87C, 112), (0x0049D774, 200),
                  (0x0049D83C, 72), (0x0049F838, 140), (0x0049F920, 144), (0x00588054, 36), (0x003CD8E0, 8),
                  (0x003CD8E8, 0x44), (0x003CD764, 0x2C)]
ONE = 'e0s=2000 e1n=1 e2n=1 e3n=1'      # one heap of 8 KB in the manager's first heap, none in the others
OWN = 'tmake kind=2 fac=n own=1 e0s=2000 e1n=1 e2n=1 e3n=1'
OWN2 = 'tmake kind=2 fac=n own=1 e0s=2000 e1s=1000 e2n=1 e3n=1'   # and one in the second root heap
T2 = 'tcreate kind=2 fac=n e0s=2000 e1s=1000 e2n=1 e3n=1'
CHILD = 'tmake kind=2 fac=n own=1 e0s=800 e1n=1 e2n=1 e3n=1 par=1'   # in a heap of the parent's heap   # a task in a heap of its own, not yet made ready
NONE = 'e0n=1 e1n=1 e2n=1 e3n=1'


# The mutants of the ALBW-157 sample (a comparison or sign changed on one line of the code ALBW-135 and 136 ported) that
# no case can tell from the original, and why. Each names the line by its code, the change, and the reason no real input
# reaches the difference; the others of the sample are killed by cases here and in startup_boot.
MUTANT_WAIVE = [
    ('task_mgr.cpp makeTaskHeaps (0x0049CEC8) and createTask\'s adjust loop (0x0049D4A8): i < count', '<=',
     'the extra entry is one past the root-heap count (2 in the run: RootHeap from 0x0010D978 and RootHeapMemory), '
     'which no caller sets: the argument constructors 0x001031B4 and 0x0049FA78 zero all four entries'),
    ('task_mgr.cpp killTask (0x0049D774) and task.cpp adjustAllHeaps (0x0049F838): i < count', '<=',
     'the task\'s heap one past the count is null in every run here (makeTaskHeaps sets only those below the '
     'count); that every caller leaves it null is not checked'),
    ('sound_system.cpp presetTaskArg: heapIndex >= 4', '>', 'its one caller (0x004ECB20) passes an argument whose '
     'index 0x0049F920 bounds by the root-heap count (cmp at 0x0049F964), so it is never 4'),
    ('safe_string.h calcLength: i <= kMaximumLength', '<', 'no caller passes a text of 0x40000 characters: names '
     'come from file paths and "%s.szs"'),
    ('resource_mgr.cpp load: the decompressors walk (was list28)', '==', 'needs a decompressor registered in the '
     'manager\'s list, which nothing ported puts there'),
    ('safe_string.h FixedSafeString::copy, as makeBootRecord\'s name copy (was nameCapacity - 1)', '+', 'a record is '
     'made only from a file in the dump, whose name is far below the string\'s room'),
    ('resource_root.cpp makeRecord: room - 0x300 - 0x81', '+ 0x81', 'only the largest-buffer branch reads it, which '
     'its one caller (0x001E06D0, passing no heap) never takes'),
    ('resource_mgr.cpp SZSDecompressor (was DirectResource): (size + 0x1F)', '-', 'only a null buffer rounds the '
     'size, and with none the decompressor\'s own work buffer of that size is never had (test_boot_archive.py, '
     'OWN_WORK)'),
    ('delegate.h invoke: object && method', '||', 'differs only with one of the two null; every delegate made by the '
     'code ported so far has both or neither (the null table entries 0x0010D0C0, 0x0010BE44, 0x0010BE70 have neither); '
     'code not ported yet not checked'),
]


@test('startup_make', sources=startup_run.SOURCES + ME + ['tests/objects/startup_make.py'])
def make(c):
    """Tasks made and killed through the task manager, after the run: the heaps a task asks for (0x0049CEC8: the sizes, a
    reserve instead of a size, the top or the bottom, none, the parent task's or the manager's heap when none is given), the
    task made in its heap by its factory (0x0049D3D8, 0x0057D87C), the whole creation (0x0049D4A8: the heaps named, the
    callback, the result, the adjustment, the states 2 and 4), the task and its children killed with their heaps
    (0x0049D774) and through the method tree's lock (0x0049D83C, the lock's try 0x003CD8E8), every heap shrunk
    (0x0049F838), the argument built for a scene task (0x0049F920) and the preset of 0x00588054."""
    run = ['run']
    mk = 'tmake kind=2 fac=n h0=m'
    T1 = 'tcreate kind=2 fac=n ' + ONE
    cases = [(NORMAL, run + ['theaps ' + ONE]),
             (NORMAL, run + ['theaps e0s=0 e0r=1000 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0s=0 e0r=ffffffff e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0s=100 e0r=1000 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0s=0 e0r=0 e1n=1 e2n=1 e3n=1']),
             # A reserve of exactly the parent's room, one below and one above (the `<` at 0x0049CEC8's reserve check).
             (NORMAL, run + ['theaps e0p=m e0s=0 e0f=0 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0p=m e0s=0 e0f=-1 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0p=m e0s=0 e0f=1 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps ' + ONE + ' e0t=1']),
             (NORMAL, run + ['theaps e0s=2000 e1s=1000 e2n=1 e3n=1 ix=1']),
             (NORMAL, run + ['theaps e0s=2000 e1s=1000 e1p=s e2n=1 e3n=1 e0p=m']),
             (NORMAL, run + ['theaps e0s=2000 e1n=1 e2n=1 e3n=1 e0p=r']),
             (NORMAL, run + ['theaps ' + ONE + ' idx=1']),
             (NORMAL, run + ['theaps ' + NONE]),
             (NORMAL, run + [T1, 'theaps e0s=1000 e1n=1 e2n=1 e3n=1 par=1']),
             (NORMAL, run + [T1, 'theaps e0s=1000 e1s=1000 e2n=1 e3n=1 par=1']),
             (NORMAL, run + ['theaps e0s=7fffffff e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['theaps e0s=0 e0r=2000 e1s=0 e1r=2000 e2n=1 e3n=1']),
             (NORMAL, run + [mk]),
             (NORMAL, run + [mk + ' prio=5']),
             (NORMAL, run + ['tmake kind=2 fac=n']),
             (NORMAL, run + [mk + ' ix=1']),
             (NORMAL, run + ['tmake kind=1 fac=n h0=m']),
             (NORMAL, run + ['tmake kind=3 fac=n h0=m']),
             (NORMAL, run + ['tmake kind=0 fac=n h0=m']),
             (NORMAL, run + ['tmake kind=2 h0=m']),
             (NORMAL, run + [mk + ' prm=1234']),
             (NORMAL, run + ['task 1', mk + ' par=1']),
             (NORMAL, run + ['task 1', mk + ' par=1 prio=0', mk + ' par=1 prio=9']),
             (NORMAL, run + [T1]),
             (NORMAL, run + [T1 + ' cb=1 res=1 prio=3']),
             (NORMAL, run + [T1 + ' lnk=0']), (NORMAL, run + [T1, T1 + ' lnk=1', T1 + ' lnk=1']),
             (NORMAL, run + [T1 + ' e0a=1 e0d=40']),
             (NORMAL, run + [T1 + ' e0a=1 e0d=1000000']),
             (NORMAL, run + [T2 + ' e1a=1 e1d=40']),
             (NORMAL, run + ['tcreate kind=2 fac=n e0s=2000 e1s=1000 e2n=1 e3n=1 idx=1']),
             (NORMAL, run + ['tcreate kind=2 fac=n e0s=2000 e1s=1000 e2n=1 e3n=1 idx=1 e0a=1 e1a=1 e0d=20 e1d=20']),
             (NORMAL, run + ['tcreate kind=2 fac=n ' + NONE]),
             (NORMAL, run + ['tcreate kind=2 fac=n e0s=0 e0r=1000 e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['tcreate kind=2 fac=n e0s=0 e0r=ffffffff e1n=1 e2n=1 e3n=1']),
             (NORMAL, run + ['tcreate kind=2 ' + ONE]),
             (NORMAL, run + ['tcreate kind=1 fac=n ' + ONE]),
             (NORMAL, run + [T1, T1 + ' par=1']),
             (NORMAL, run + [T1, 'tkill 1']),
             (NORMAL, run + [T1, T1 + ' par=1 e0s=800', 'tkill 1']),
             (NORMAL, run + [T1, T1 + ' par=1 e0s=800', 'tdestroy 1']),
             (NORMAL, run + [OWN, 'ins 0 1', 'tkill 1']),
             (NORMAL, run + [T2, 'tkill 1']),
             (NORMAL, run + [OWN, CHILD, 'ins 0 1', 'ins 0 2', 'tkill 1']),
             (NORMAL, run + [OWN, CHILD, CHILD.replace('par=1', 'par=2'), 'ins 0 1', 'ins 0 2', 'ins 0 3', 'tkill 1']),
             (NORMAL, run + [OWN, CHILD, 'ins 0 1', 'ins 0 2', 'tkill 2', 'tkill 1']),
             (NORMAL, run + [OWN2, 'ins 0 1', 'tkill 1']),
             (NORMAL, run + [OWN, 'ins 0 1', 'tbyte 60 7 1', 'tkill 1']),
             (NORMAL, run + [OWN, 'theaps e0s=1000 e1s=1000 e2n=1 e3n=1 par=1']),
             (NORMAL, run + [OWN, 'ins 0 1', 'tdestroy 1']),
             (NORMAL, run + [OWN, 'ins 0 1', 'mtctr 0', 'tdestroy 1']),
             (NORMAL, run + [OWN, 'ins 0 1', 'mttry', 'mtctr 0', 'tdestroy 1']),
             (NORMAL, run + [OWN, CHILD, 'ins 0 1', 'ins 0 2', 'tdestroy 1']),
             (NORMAL, run + ['mttry', 'mttry', 'mtctr 0', 'mttry', 'mtctr 5', 'mttry']),
             (NORMAL, run + [OWN, 'tadj 1']),
             (NORMAL, run + [OWN, 'tadj 1', 'tadj 1']),
             (NORMAL, run + [OWN, 'tbyte 54 1 1', 'tadj 1']),
             (NORMAL, run + [OWN2, 'tbyte 54 1 1', 'tadj 1']),
             (NORMAL, run + [OWN2, 'tadj 1']),
             (NORMAL, run + ['task 1', 'tadj 1', 'tadj 0']),
             (NORMAL, run + ['targ2 2 1', 'targ2 1 0', 'targ2 3 ffff']),
             (NORMAL, run + ['tfill kind=2 idx=0', 'tfill kind=2 idx=1', 'tfill idx=3']),
             ]
    startup_run.run(c, 'startup_make', cases, waive=MAKE_WAIVE, functions=MAKE_FUNCTIONS)


@test('startup_gfx', sources=startup_run.SOURCES + ME)
def gfx(c):
    """The framework's slot +0x98 (0x00322CF4), run by main and run anew in heaps of each size around what it allocates: the
    GPU manager's start (0x004966A4, 0x006006B0: the memory hooks' calls, the driver's objects' allocations and failures),
    the block and typed-buffer ids (the bookkeeping of ALBW-122), the screen's buffers (0x004963EC), its two targets
    (0x00490304, 0x0057D740, 0x0057E870), the display state (0x0048B040, 0x0049F3DC, 0x0049F2C4, 0x00491260, 0x0057EAC0)
    and the words that set each target's buffers (0x00561B30); with the service not starting, and with no allocator in the
    creation argument (0x00499738). The heap tree, every block of the slot's own objects and the whole GPU bookkeeping
    (without the command space's contents, the driver's) are compared."""
    cases = [(NORMAL, []), (NORMAL, ['gfx 400000']), (NORMAL, ['gsp 0', 'gfx 400000']),
             (NORMAL, ['noalloc', 'gfx 400000']), (NORMAL, ['vflag', 'gfx 400000']), (NORMAL, ['gfxagain 400000']),
             (NORMAL, ['vflag', 'noalloc', 'gfx 400000']),
             (NORMAL, ['gsize 320 300 400 240', 'gfx 400000']), (NORMAL, ['gsize 400 200 300 300', 'gfx 400000']),
             (NORMAL, ['gsize 320 240 320 240', 'gfx 400000'])]
    sizes = startup_run.gfx_short_sizes(NORMAL)
    cases += [(NORMAL, ['gfx %x' % n]) for n in sizes]
    cases += [(NORMAL, ['gsp 0', 'gfx %x' % n]) for n in sizes[-6:]]
    cases += [(NORMAL, ['noalloc', 'gfx %x' % n]) for n in range(0x20, 0x80, 4)]
    startup_run.run(c, 'startup_gfx', cases, waive=GFX_WAIVE, functions=GFX_FUNCTIONS)


# What the slot's port covers: the whole of each function ported, and of 0x006006B0 its parts before and after the
# driver's register writes (docs/gfx-memory.md).
GFX_FUNCTIONS = [(0x00322CF4, 0x003230E4 - 0x00322CF4), (0x0032312C, 0x00323158 - 0x0032312C), (0x004966A4, 48), (0x00499738, 104), (0x004963EC, 232), (0x00490304, 252),
                 (0x0057D740, 40), (0x0057E870, 372), (0x00561B30, 260), (0x003CBB00, 284), (0x00491260, 216),
                 (0x0048B040, 96), (0x0049F3DC, 52), (0x0049F2C4, 256), (0x0057EAC0, 60), (0x001139F8, 60),
                 (0x00600660, 80), (0x006006B0, 0x00600970 - 0x006006B0), (0x00600F7C, 0x00601054 - 0x00600F7C),
                 (0x006011D8, 0x00601354 - 0x006011D8)]

# With the thread held at the manager's lock: the first message taken while the main thread sleeps, then 32 fill the
# queue and one more is refused.
FULL = ['send 1 1', 'sleep 1'] + ['send 1 1'] * 0x21


@test('startup_prepare_thread', sources=startup_run.SOURCES + ME)
def prepare_thread(c):
    """The Prepare Thread after the framework's run, the 3DS's kernel modelled on both sides (one core, strict
    priority: src/game/sdk/kernel.cpp, tests/objects/ctr_kernel.py). Its kernel priority is 0x31, below the main
    thread's 0x30, so it runs only while the main thread waits: here when the main thread sleeps (0x00106394), waits
    for it, or waits for room in its queue. It starts, waits on its queue (0x00676500) and runs the task manager's
    body (0x0049E3C8) on each message; messages queued before it first runs, messages refused (0x0048C0EC), quitting
    (0x0049BC70) before and after it ran, and waiting for its end (0x0049BE50, 0x0049BC44, 0x0049BC38); the first
    task's changes of state (0x0049DA04), the thread finding the task's request and adjusting its heaps (0x0049F9C8);
    insertion by priority (0x0049D0D8); the queue filled while the thread waits for the manager's lock, a woken waiter
    finding the lock taken again, a yield that never lets the thread run, and the two hangs the 3DS would have. The
    run's blocks are compared after every operation."""
    ops = [['run', 'send 5 1', 'send 0 1', 'send 3 0', 'sleep 1', 'qw 0', 'send 2 1', 'quit 0'],
           ['run', 'sleep 1', 'send 5 1', 'sleep 1', 'quit 1', 'wait', 'wait'],
           ['run', 'qw20 0'],
           ['run', 'sleep 1', 'quit 0', 'send 4 1', 'quit 1', 'sleep 1'],
           ['run', 'sleep 1', 'wait'],
           ['run', 'tbyte 60 0', 'state 1', 'sleep 1'],
           ['run', 'tbyte 60 0', 'treq', 'state 1', 'state 1', 'sleep 1', 'state 4'],
           ['run', 'tbyte 60 0', 'treq', 'tentry 0 100', 'state 1', 'sleep 1', 'state 2', 'state 7', 'state 7'],
           ['run', 'tbyte 60 0', 'treq', 'tentry 0 0', 'tentry 1 40', 'state 1', 'sleep 1', 'state 5'],
           ['run', 'state 2', 'state 7', 'state 8', 'state 3', 'state 5', 'state 5', 'state 0', 'state 6',
            'tbyte 60 4', 'state 6'],
           ['run', 'task 3', 'task 5', 'task 1', 'task 5', 'ins 0 1', 'ins 0 2', 'ins 0 3', 'ins 0 4', 'ins 0 0',
            'ins 2 2', 'ins 0 2', 'ins 5 0'],
           ['run', 'sleep 1', 'lock'] + FULL + ['unlock', 'sleep 1', 'send 6 1', 'sleep 1'],
           ['run', 'sleep 1', 'lock'] + FULL + ['send 1 0'],
           ['run', 'sleep 1', 'lock'] + FULL + ['quit 1'],
           ['run', 'sleep 1', 'lock', 'send 1 1', 'sleep 1', 'tryjam 7', 'tryjam 8', 'trydq', 'trydq', 'trydq',
            'unlock', 'sleep 1'],
           ['run', 'sleep 1', 'lock'] + FULL + ['tryjam 9', 'trydq', 'tryjam 9', 'unlock', 'qw 1'],
           ['run', 'sleep 1', 'lock', 'send 1 1', 'sleep 1', 'quit 0', 'quit 1', 'send 2 0', 'unlock', 'wait'],
           ['run', 'sleep 1', 'tryjam 7', 'sleep 1', 'trydq'],
           ['run', 'task 3', 'tbyte 58 1 1', 'treq 1', 'ins 0 1', 'send 1 1', 'send 1 1', 'sleep 1'],
           ['run', 'tbyte 60 0', 'treq', 'tentry 0 100', 'state 1', 'sleep 1', 'tbyte 60 0', 'state 1', 'sleep 1'],
           ['run', 'tbyte 60 0', 'tpool 0', 'state 1', 'sleep 1'],
           ['run', 'qw 0', 'tbyte 60 0', 'state 1'],
           ['run', 'tbyte 60 0', 'ins 0 0', 'state 7'],
           ['run', 'tbyte 60 0', 'ins 0 0', 'state 4'],
           ['run', 'sleep 1', 'lock', 'send 1 1', 'sleep 1', 'unlock', 'lock', 'sleep 1', 'unlock', 'sleep 1'],
           ['run', 'sleep 0', 'send 1 1', 'sleep 0', 'sleep 10000000000'],
           ['run', 'state 1', 'sleep 1', 'quit 0', 'sleep 1', 'quit 0', 'wait'],
           ['run', 'sleep 1', 'lock'] + FULL + ['unlock', 'send 7 0', 'qw 0'],
           # the thread waiting to receive while 32 are sent, so the semaphore counts them all; the waiting send
           # lets it take one, and the main thread, woken in its receive, sends with the count left above 0
           ['run', 'sleep 1', 'lock'] + ['send 1 1'] * 0x20 + ['send 2 0', 'unlock', 'sleep 1']]
    cases = [(NORMAL, o) for o in ops]
    startup_run.run(c, 'startup_prepare_thread', cases, waive=PREPARE_WAIVE, functions=startup_run.PREPARE_FUNCTIONS)

# Instructions no case can reach, each with its reason.
FAULTS = 'taken only after the original has faulted on running out of memory (the fault cases end there)'
ROOTS = 'HeapMgr::initialize always leaves the root heap array holding one, which main adds to (of 4)'
MAIN_FIXED = 'main makes "Framework" from all the root heap\'s free space, which always holds it and the framework'
NEVER_ZERO = 'the block\'s address plus the disposer\'s offset is never 0 (the compiler\'s check of a derived pointer)'
SYSCALL = 'the system call answers success: the stand-ins and the host never fail it'
UNUSED = '0x0010F8E8 is always given 32 messages here'
FIXED_TEXT = 'an inlined copy of a fixed text ("", "main", "ctr"): its length never nears the caps'
NEW_NODE = 'a node made in this function is in no list yet'
EMPTY = 'the comparison with the empty string ends at its first character'
DEAD = 'the compiler\'s second check of a bound the loop has already kept'
BANKS = 'the allocator\'s two regions are made at the banks\' fixed starts and sizes: A\'s lies in bank A, B\'s in bank B'
CARVED_A = 'slot 0\'s a is carved from bank A\'s region, so it starts below VRAM or ends inside bank A'
CARVED_B = 'slot 0\'s b is carved from bank B\'s region, which ends past bank A and inside bank B'
BELOW_ZERO = 'a cursor below 0 rounds to past the region\'s end, which leaves no rest to carve (0x001063C0)'
AREAS = 'only asked about the two VRAM banks'
CURRENT = 'the slot in use is 0 whenever these run'
FIXED_ARG = 'called only with a fixed count of 1 or more, a buffer, or false'
EXCLUSIVE = 'an exclusive store with one thread running never fails'
NEW_ARRAY = 'an array the constructor has just made holds no pointers yet: none to move up'
SLOTS = 'an array the constructor has just made has a free slot for each object it makes'
STATE_COUNT = 'each builder\'s inlined table fill has its fixed state count (19, 3 or 11: odd and more than 1)'
STATE_NAMES = ('each state\'s name is a fixed text far below the 0x40000 cap; each of machine 2\'s inlined copies copies '
               'one name, which always fits in 24 characters (the first two) or is always cut (the third)')
THREE_NAMES = 'machine 2 always has its three names: the second and third are always found'
RAMP_SET = ('the start sets only ramps just made at 1.0, to 0.0 in 0 frames, before their callbacks are set: the other '
            'paths of 0x0010C7F8 run once the sound code that calls it is ported')
RAMP_LOOP = 'with no ramps, the loop before this one has already faulted (0x0010C7F8)'
VIRTUAL_HANDLER = ('a handler that is a virtual member (the second word\'s low bit, tested at +0x38, +0x58, +0xFC and '
                   '+0x11C of each copy): ours holds none')
CURRENT_HEAP = 'the start always runs with a current heap'
INDEX_0 = 'always asked about index 0'


def _w(reason, *items):
    return [(pc, what) for pc, what in items]


MAKE_COUNT = 'the run has two root heaps: a count of none never occurs'
MAKE_BOUND = 'an index that runs over the count is always below it'
MAKE_INDEX0 = 'the argument\'s constructor sets its heap index to 0: it is below the count'
MAKE_NOCURRENT = ('a task made with no heap at its index is made in the current heap, the first root heap, which the run '
                  'leaves full: it makes none, and both stop at 0x0049D460')
MAKE_NULLTASK = 'a task that is not made stops at 0x0049D460 before these'
MAKE_HANDLERS = 'the handler words at 0x00716650 and +4 are never set: kinds 1 and 3 make none'
MAKE_DATA = 'literal words that end the function, not code'
MAKE_LINKED = ('the slot told of a task made at once: startup_fader_calc runs all of this part')
MAKE_STREX = 'the exclusive store of a single game thread never fails: no retry'
MAKE_WAIVE = (_w(MAKE_COUNT, (0x0049D500, 'held'), (0x0049D594, 'held'), (0x0049CF00, 'held'), (0x0049D7FC, 'failed'),
                 (0x0049D800, 'held'), (0x0049F860, 'failed'), (0x0049F864, 'held'), (0x0049F93C, 'failed'),
                 (0x0049F940, 'held'), (0x0049F970, 'failed'), (0x0049F974, 'held'))
              + _w(MAKE_BOUND, (0x0049D5A0, 'failed'), (0x0049D5A8, 'failed'), (0x0049CF1C, 'failed'),
                   (0x0049CF20, 'failed'), (0x0049F874, 'failed'), (0x0049F878, 'held'))
              + _w(MAKE_INDEX0, (0x0049F968, 'held'))
              + _w(MAKE_NOCURRENT, (0x0049D554, 'held'), (0x0049D558, 'held'), (0x0049D57C, 'failed'),
                   (0x0049D584, 'failed'))
              + _w(MAKE_NULLTASK, (0x0049D47C, 'failed'), (0x0049D480, 'held'))
              + _w(MAKE_HANDLERS, (0x0057D8B0, 'held'), (0x0057D8D0, 'failed'), (0x0057D8D4, 'run'), (0x0057D8D8, 'run'))
              + _w(MAKE_DATA, (0x0049D054, 'run'), (0x0049D058, 'run'), (0x0049D05C, 'run'))
              + _w(MAKE_LINKED, (0x0049D630, 'failed'), (0x0049D640, 'held'), (0x0049D66C, 'held'), (0x0049D670, 'failed'),
                   (0x0049D6C8, 'held'), (0x0049D710, 'held'), (0x0049D720, 'held'),
                   *[(a, 'run') for start, end in ((0x0049D634, 0x0049D65C), (0x0049D674, 0x0049D688))
                     for a in range(start, end, 4)])
              + _w(MAKE_STREX, (0x003CD77C, 'held')))


WAIVE = (_w(ROOTS, (0x00100FE0, 'held'), (0x00100FE4, 'held'), (0x00101000, 'failed'), (0x00101004, 'held'),
            (0x00101010, 'failed'), (0x0010B498, 'failed'), (0x0010B49C, 'held'), (0x0010B4A4, 'failed'),
            (0x0010CDF0, 'failed'), (0x0010CDF4, 'held'), (0x0010CDFC, 'failed'))
         + _w(MAIN_FIXED, (0x00101040, 'held'), (0x00101044, 'held'), (0x00101060, 'failed'), (0x00101068, 'failed'),
              (0x00101124, 'failed'), (0x00101128, 'failed'))
         + _w(FAULTS, (0x0010B564, 'failed'), (0x0010B56C, 'failed'), (0x0010B5DC, 'failed'), (0x0010B5E4, 'failed'),
              (0x0010DB74, 'failed'), (0x0010DB78, 'held'), (0x0010DB7C, 'failed'), (0x0010D618, 'failed'),
              (0x0010D61C, 'held'), (0x0010D620, 'failed'), (0x0010D54C, 'failed'), (0x0010D550, 'held'))
         + _w(NEVER_ZERO, (0x0010DB54, 'held'), (0x0010D5F8, 'held'))
         + _w(SYSCALL, (0x0010E1F0, 'held'), (0x0010F06C, 'held'))
         + _w(UNUSED, (0x0010F8F8, 'held'), (0x0010F920, 'run'))
         + _w(FIXED_TEXT, (0x0010D4FC, 'failed'), (0x0010D500, 'run'), (0x0010D504, 'run'), (0x0010D508, 'run'),
              (0x0010D50C, 'run'), (0x0010D514, 'failed'), (0x0010D518, 'run'), (0x0010D52C, 'held'),
              (0x0010D83C, 'failed'), (0x0010D840, 'run'), (0x0010D848, 'failed'), (0x0010D84C, 'run'),
              (0x0010D860, 'held'), (0x0010CB78, 'failed'), (0x0010CB7C, 'run'), (0x0010CB84, 'failed'),
              (0x0010CB88, 'run'), (0x0010CB94, 'held'))
         + _w(NEW_NODE, (0x0010D564, 'held'), (0x0010D568, 'failed'), (0x0010D56C, 'run'), (0x0010D570, 'run'),
              (0x0010D574, 'run'), (0x0010D578, 'run'), (0x0010D57C, 'run'))
         + _w(EMPTY, (0x0010D6AC, 'failed'), (0x0010D6B0, 'run'), (0x0010D6B4, 'run'), (0x0010D6B8, 'run'))
         + _w(DEAD, (0x0010D6FC, 'failed'))
         + _w(ROOTS, (0x001011DC, 'failed'), (0x001011E0, 'held'), (0x001011E4, 'failed'), (0x001011EC, 'held'),
              (0x001011F0, 'held'), (0x0010123C, 'failed'), (0x00101244, 'failed'))
         + _w(NEVER_ZERO, (0x00101E30, 'held'))
         + _w(FAULTS, (0x00101E50, 'failed'), (0x00101E54, 'held'), (0x00101E58, 'failed'))
         + _w(BANKS, (0x00103DB8, 'failed'), (0x00103DBC, 'failed'), *[(a, 'run') for a in range(0x00103DC0, 0x00103DF0, 4)],
              (0x00103E40, 'held'), (0x00103E44, 'held'), (0x00103E4C, 'held'), (0x00103E6C, 'failed'),
              (0x00103E70, 'failed'), (0x00103E74, 'run'))
         + _w(AREAS, (0x00109914, 'held'), (0x00109918, 'held'), (0x0010BB24, 'held'), (0x0010BB28, 'held'))
         + _w(CURRENT, (0x0010408C, 'held'), (0x001040B4, 'held'), (0x001040D4, 'held'), (0x001064B4, 'failed'))
         + _w(FIXED_ARG, (0x0010B3F0, 'held'), (0x0010B3F8, 'held'), (0x0010B384, 'held'), (0x0010417C, 'held'),
              (0x00104180, 'failed'))
         + _w(FIXED_TEXT, (0x00109554, 'failed'), (0x00109558, 'run'), (0x00109560, 'failed'), (0x00109564, 'run'),
              (0x00109578, 'held'))
         + _w(BELOW_ZERO, (0x0010A598, 'held'), (0x0010A5AC, 'run'), (0x0010A5B0, 'run'), (0x0010A5B4, 'run'),
              (0x0010A668, 'held'), (0x0010A67C, 'run'), (0x0010A680, 'run'), (0x0010A684, 'run'))
         + _w(CARVED_A, (0x0010A5FC, 'failed'), (0x0010A600, 'failed'), (0x0010A610, 'failed'),
              *[(a, 'run') for a in range(0x0010A614, 0x0010A634, 4)])
         + _w(CARVED_B, (0x0010A6CC, 'held'), (0x0010A6D0, 'held'), (0x0010A6FC, 'failed'), (0x0010A700, 'failed'))
         + _w(EXCLUSIVE, (0x00104190, 'held')))


GFX_VRAM_ONLY = 'the only addresses converted are the two screens\' VRAM buffers (0x1F000000 and up): no case gives main memory or a bad one'
GFX_FALLBACK = 'the fallback hooks object (0x00499738) is made in a heap just made for it, with room; its first allocation stops the run'
GFX_FIXED_SIZES = 'the two screens are always 400x240 and 320x240 wide by the framework (the "gsize" op moves them, not past these compares)'
GFX_LOOP = 'the loop over the two screens: its index is below 2 whenever the compiler\'s conditional instruction is reached'
GFX_WORDS = 'the 0x80-byte word buffers always take the 7 words and the cap is never below them'
GFX_CORNERS = 'a screen\'s corners come in order from the framework (low before high), so the swap never happens'
GFX_FORMATS = 'the framework asks for colour format 3 and depth format 3 only (0x004963EC\'s arguments)'
GFX_OVERRIDE = 'no case sets the guard\'s override hook (+0x34)'
GFX_NESTING = 'no case enters the guard while it is entered already (count above 0)'
GFX_FLAGS = 'the framework always writes the commands with the flags 7 and true, on a target with the same byte at +4'
GFX_CACHE = 'the cache of the last screen never equals the next target\'s setup: the two targets differ in their first field'
GFX_AREA = 'the bank start is asked for the two VRAM areas only'
GFX_HOOKS_GIVEN = '0x004966A4 always passes a hooks object with both calls; only the one the framework gives is used'
GFX_DRIVER_OK = 'the driver\'s start-up calls answer success (the stand-ins and the host never fail them)'
GFX_NEW_BLOCK = 'the manager is cleared first, so the block just selected has no memory yet and no list before it'
GFX_CURRENT = 'the current block was selected a few lines earlier: never null here'
GFX_ALIGNED = 'the 0x8010 buffer lands 16-aligned in every heap tried (the sizes before it are multiples of 16 here)'
GFX_BUSY = 'the wait loop leaves the busy flag clear; the stand-in\'s answer takes the queue empty'
GFX_TIMEOUT = 'no case sets a time limit for the wait (the ticks at +0x178): ours stops at 0x00115F28, not ported'
GFX_LOCK = 'the list block\'s own lock object (+0xA0) exists whenever the manager does'
GFX_MODE = 'the block\'s mode is 0x300 and its record index is below the count, set a few lines earlier'

GFX_WAIVE = (_w(GFX_VRAM_ONLY, (0x00113A08, 'held'), (0x00113A0C, 'held'), (0x00113A18, 'failed'), *[(a, 'run') for a in range(0x00113A1C, 0x00113A28, 4)])
             + _w(GFX_FALLBACK, (0x00322D84, 'failed'), (0x00322D88, 'failed'), (0x00322D98, 'run'))
             + _w(GFX_FIXED_SIZES, (0x00322F48, 'held'), (0x00322F54, 'held'))
             + _w(GFX_LOOP, (0x00323054, 'failed'), (0x0032305C, 'failed'))
             + _w(GFX_WORDS, (0x003230CC, 'failed'), (0x00323148, 'failed'))
             + _w(GFX_CORNERS, (0x00490340, 'failed'), (0x00490344, 'failed'), (0x00490348, 'held'),
                  (0x0049034C, 'held'), (0x00490354, 'failed'), (0x00490358, 'failed'), (0x0049035C, 'held'),
                  (0x00490360, 'held'))
             + _w(GFX_FORMATS, (0x00496418, 'held'), (0x00496420, 'failed'), (0x00496424, 'held'),
                  (0x00496428, 'failed'), (0x0049642C, 'failed'), (0x00496430, 'run'), (0x00496478, 'held'),
                  (0x0049647C, 'held'), (0x00496484, 'failed'), (0x00496488, 'held'))
             + _w(GFX_OVERRIDE, (0x0049F2DC, 'failed'), *[(a, 'run') for a in range(0x0049F2E0, 0x0049F2EC, 4)],
                  (0x0049F368, 'failed'), *[(a, 'run') for a in range(0x0049F36C, 0x0049F37C, 4)])
             + _w(GFX_NESTING, (0x0049F304, 'failed'), *[(a, 'run') for a in range(0x0049F308, 0x0049F318, 4)],
                  (0x0049F394, 'held'))
             + _w(GFX_FLAGS, (0x00561B4C, 'held'), (0x00561B5C, 'held'), (0x00561B70, 'held'), (0x00561B74, 'failed'),
                  (0x00561BA0, 'held'))
             + _w(GFX_CACHE, (0x0057E888, 'failed'), *[(a, 'run') for a in range(0x0057E88C, 0x0057E92C, 4)])
             + _w(GFX_AREA, (0x00600670, 'held'), (0x00600674, 'held'))
             + _w(GFX_HOOKS_GIVEN, (0x006006C4, 'failed'), (0x006006CC, 'held'))
             + _w(GFX_DRIVER_OK, (0x0060077C, 'held'), (0x006007B8, 'held'), (0x006007CC, 'held'), (0x006008B4, 'held'),
                  (0x006008C8, 'held'))
             + _w(GFX_NEW_BLOCK, (0x006007F8, 'held'), (0x00600804, 'held'), (0x00600808, 'held'), (0x0060080C, 'failed'),
                  *[(a, 'run') for a in range(0x00600810, 0x00600820, 4)], (0x00600828, 'held'), (0x0060082C, 'held'))
             + _w(GFX_CURRENT, (0x006008A4, 'failed'), (0x00601040, 'held'))
             + _w(GFX_HOOKS_GIVEN, (0x00600FC8, 'held'))
             + _w(GFX_ALIGNED, (0x00600FF0, 'failed'), *[(a, 'run') for a in range(0x00600FF4, 0x00601004, 4)])
             + _w(GFX_BUSY, (0x0060104C, 'failed'), (0x00601050, 'run'), (0x006012D8, 'failed'), (0x006012DC, 'failed'),
                  *[(a, 'run') for a in range(0x006012E0, 0x006012FC, 4)])
             + _w(GFX_MODE, (0x00601200, 'held'), (0x00601210, 'held'))
             + _w(GFX_TIMEOUT, (0x00601244, 'failed'), *[(a, 'run') for a in range(0x00601248, 0x00601254, 4)],
                  (0x0060126C, 'failed'), *[(a, 'run') for a in range(0x00601270, 0x0060129C, 4)])
             + _w(GFX_LOCK, (0x006012C8, 'held')))


def _new_array(at):   # an inlined insert's move of the pointers already there: its test and the call
    return [(at, 'failed')] + [(a, 'run') for a in range(at + 4, at + 0x14, 4)]


def _ran(low, high):
    return [(a, 'run') for a in range(low, high, 4)]


SOUND_WAIVE = (_w(NEW_ARRAY, *_new_array(0x00107A18), *_new_array(0x00107BE8), *_new_array(0x00107F68),
                  *_new_array(0x00109C94), *_new_array(0x001071A4), *_new_array(0x0010730C), *_new_array(0x00107404))
               + _w(SLOTS, (0x00107A38, 'failed'), (0x00107A3C, 'failed'), (0x00107A40, 'failed'),
                    (0x00107C08, 'failed'), (0x00107C0C, 'failed'), (0x00107C10, 'failed'), (0x00107F88, 'failed'),
                    (0x00107F8C, 'failed'), (0x00107F90, 'failed'), (0x00109CB4, 'failed'), (0x00109CB8, 'failed'),
                    (0x00109CBC, 'failed'), (0x00109CC0, 'failed'), (0x001071C4, 'held'), (0x0010732C, 'failed'),
                    (0x00107330, 'failed'), (0x00107334, 'failed'), (0x00107338, 'failed'), (0x00107434, 'failed'),
                    (0x00107438, 'failed'), (0x0010743C, 'held'))
               + _w(STATE_COUNT, (0x0010687C, 'held'), (0x00106888, 'held'), (0x001068A0, 'held'),
                    (0x001068DC, 'held'), (0x001074FC, 'held'), (0x00107508, 'held'), (0x00107520, 'held'),
                    (0x00107548, 'held'), (0x00107558, 'held'), (0x00109F6C, 'held'), (0x00109F78, 'held'),
                    (0x00109F90, 'held'), (0x00109FCC, 'held'))
               + _w(STATE_NAMES, (0x001075EC, 'failed'), (0x001075F0, 'run'), (0x001075F8, 'failed'),
                    (0x001075FC, 'run'), (0x00107610, 'held'), (0x001076BC, 'failed'), (0x001076C0, 'run'),
                    (0x001076C8, 'failed'), (0x001076CC, 'run'), (0x001076E0, 'held'), (0x0010778C, 'failed'),
                    (0x00107790, 'run'), (0x00107798, 'failed'), (0x0010779C, 'run'), (0x001077B0, 'failed'),
                    (0x0010BF14, 'failed'), (0x0010BF18, 'run'), (0x0010BF20, 'failed'), (0x0010BF24, 'run'))
               + _w(THREE_NAMES, (0x00107688, 'failed'), (0x0010768C, 'held'), (0x00107690, 'failed'),
                    (0x00107758, 'failed'), (0x0010775C, 'held'), (0x00107760, 'failed'))
               + _w(RAMP_SET, (0x0010C804, 'held'), (0x0010C808, 'held'), (0x0010C80C, 'held'), (0x0010C81C, 'failed'),
                    *_ran(0x0010C820, 0x0010C834), (0x0010C84C, 'failed'), *_ran(0x0010C850, 0x0010C860))
               + _w(RAMP_LOOP, (0x00109D28, 'failed'), (0x00109D30, 'failed'), (0x00109D34, 'held'),
                    (0x00109D3C, 'failed'))
               + _w(VIRTUAL_HANDLER, *[w for at in (0x0010BB50, 0x0010BC94, 0x0010CF7C) for w in
                                       [(at + 0x3C, 'failed'), (at + 0x40, 'run'), (at + 0x44, 'run'),
                                        (at + 0x5C, 'failed'), (at + 0x60, 'run'), (at + 0x64, 'run'),
                                        (at + 0x100, 'failed'), (at + 0x104, 'run'), (at + 0x108, 'run'),
                                        (at + 0x120, 'failed'), (at + 0x124, 'run'), (at + 0x128, 'run')]])
               + _w(CURRENT_HEAP, (0x0010BA90, 'held'), (0x0010BAAC, 'run'))
               + _w(INDEX_0, (0x0010B3C4, 'held')))
WAIVE += SOUND_WAIVE


# Instructions of the run's functions no case can reach, each with its reason.
def _pause_delegate_calls(first, count, last):
    """The managers' nodes' pause flags set in their constructors (inlined): a node's pause delegate is called when it
    has one, and none has yet. Each check is 0x3C bytes after the last; the call is the five instructions after it."""
    out = []
    for i in range(count):
        a = first + 0x3C * i
        out.append((a, 'failed'))
        out += [(x, 'run') for x in range(a + 4, a + 0x18, 4) if x < (last + 4 if last else 1 << 32)]
    return out


NO_ROOM = 'taken only when a block of the original\'s heap is refused (the fault cases of the allocating functions)'
ROOT_COUNT = 'the root heap array holds at least one here, and every index asked is below its count'
POOL_SIZE = 'the pool is made for 0x20 requests, never fewer, and a request taken is never the last'
POOL_LEFT = 'the one request the start-up takes finds the pool empty of requests and not full'
NO_PARENT = 'the start-up asks for a request with no parent request and no request linked from its argument'
NEW_THREAD = 'a thread made here is in no list yet, and is started once, with the system call answering success'
NO_DELEGATE = 'a node made here has no pause delegate yet'
NEW_NODE_TREE = 'the nodes attached here are new: no parent, no siblings, no children of their own'
LOCKED = 'every node attached here shares the manager\'s lock'
TASK_WAIVE = (_w(NO_ROOM, (0x0049CEB4, 'held'), (0x0049CEC4, 'run'), (0x0049E098, 'held'), (0x0049E0B0, 'held'),
                 (0x0049E150, 'failed'), (0x0049E154, 'failed'), (0x0049E188, 'held'), (0x0049E18C, 'held'),
                 (0x0049E1D4, 'held'), (0x0049BF80, 'held'))
              + _w(NEVER_ZERO, (0x0049E60C, 'held'), (0x0048E1A0, 'held'), (0x0048E1A8, 'held'), (0x0048E204, 'held'),
                   (0x0048E258, 'held'), (0x0048E2F8, 'held'), (0x0048E33C, 'held'), (0x0048E318, 'failed'),
                   (0x0049BFA0, 'held'))
              + _w(ROOT_COUNT, (0x0049E640, 'held'), (0x0049E660, 'failed'), (0x0049E668, 'failed'),
                   (0x0049E66C, 'held'))
              + _w(NO_PARENT, (0x0049E6D4, 'failed'), *[(a, 'run') for a in range(0x0049E6D8, 0x0049E6F8, 4)],
                   (0x0049DCF4, 'failed'), *[(a, 'run') for a in range(0x0049DCF8, 0x0049DD80, 4)],
                   (0x0049DD84, 'failed'), *[(a, 'run') for a in range(0x0049DD88, 0x0049DE10, 4)])
              + _w(POOL_SIZE, (0x0049E1BC, 'held'), (0x0049E1E4, 'failed'), (0x0049E1E8, 'failed'),
                   (0x0049E1F0, 'held'))
              + _w(POOL_LEFT, (0x0049DC6C, 'held'), *[(a, 'run') for a in range(0x0049DE20, 0x0049DE2C, 4)],
                   (0x0049DC7C, 'failed'), (0x0049DC80, 'held'), (0x0049DC84, 'failed'), (0x0049DC88, 'held'),
                   (0x0049DCD8, 'held'))
              + _w(NEW_THREAD, (0x0049BFB4, 'held'), (0x0049BFB8, 'failed'),
                   *[(a, 'run') for a in range(0x0049BFBC, 0x0049BFD0, 4)], (0x0049BD60, 'held'),
                   (0x0049BDD4, 'held'), (0x0049BDE0, 'held'), (0x0049BDE8, 'failed'),
                   *[(a, 'run') for a in range(0x0049BDEC, 0x0049BDF8, 4)], (0x0049BE10, 'held'), (0x0049BE24, 'held'))
              + _w(NO_DELEGATE, (0x0048E2B8, 'failed'), *[(a, 'run') for a in range(0x0048E2BC, 0x0048E2D0, 4)])
              + _w(NO_DELEGATE, *_pause_delegate_calls(0x0049A328, 11, 0x0049A584), *_pause_delegate_calls(0x00495538, 4, 0))
              + _w(NO_ROOM, (0x0049AEA4, 'held'), (0x0049AEB0, 'run'))
              + _w(NEVER_ZERO, (0x001096FC, 'held'))
              + _w(NEW_NODE_TREE, (0x00490A48, 'held'), (0x00490A4C, 'held'),
                   (0x00490A50, 'failed'), *[(a, 'run') for a in range(0x00490A54, 0x00490A8C, 4)])
              + _w('no node here gets a fourth child: the walk to the last child goes round the loop at most once',
                   (0x0049FC0C, 'held'))
              + _w(LOCKED, (0x00490A2C, 'failed'), (0x00490A94, 'failed'), (0x00490A98, 'held'), (0x00490AA8, 'held'),
                   (0x00490AB4, 'run')))

EXCLUSIVE_RETRY = 'an exclusive store with one game thread on the core never fails: no retry'
ONE_CORE_LOCK = ('entered only from 0x0010BFD4 just after it found the lock held, with no switch of thread between: '
                 'the lock is still held')
SMALL_DIVIDEND = 'the queue\'s indices divided are below twice its capacity: the first step always finishes'
SEMAPHORE_MAX = 'a queue\'s semaphores count only messages and senders, never near their most (0x7FFF)'
RESOURCE_LIST = 'the resource manager\'s list at +0x1C is empty: nothing ported adds to it'
JAM_BLOCKING = 'its one caller here, quit (0x0049BC70), always jams waiting'
STARTED = 'the run always starts the Prepare Thread, so it is never waited for unstarted'
JUST_LEFT = 'the task has just left its list (0x0049D0F0): the second look finds it in none'
JUMP_TABLE = 'the words of the jump table at 0x0049DA3C: data, not code'
HAS_THREAD = 'the run always makes the Prepare Thread'
HAS_RESOURCES = 'main always makes the resource manager'
LIST_LINKS = 'a list holding requests always has a first link'
ONE_REQUEST = 'the pool holds only the request the start-up made: no second to look at'
SECOND_SENDER = ('only the main thread sends here and only it calls this: while it waits as a sender it cannot take a '
                 'message too')
RECEIVE_BLOCKING = 'the Prepare Thread receives waiting (its +0x6C is 0)'
ONE_DELEGATE = ('the one two-argument delegate invoked here is the task manager\'s, with its object and a member '
                'function that is not virtual')
PREPARE_WAIVE = (
    _w(EXCLUSIVE_RETRY, (0x0010819C, 'held'), (0x0010A950, 'held'), (0x0010BFEC, 'held'), (0x0010C024, 'held'),
       (0x0010C0A0, 'held'), (0x001103D4, 'held'), (0x001103EC, 'held'), (0x0011040C, 'held'), (0x00110424, 'held'),
       (0x00110440, 'held'), (0x00110458, 'held'), (0x003CD7E0, 'held'), (0x003CD808, 'held'), (0x003CD850, 'held'),
       (0x003CD894, 'held'), (0x006763C8, 'held'), (0x0067644C, 'held'), (0x0067654C, 'held'), (0x006765C8, 'held'),
       (0x0067662C, 'held'), (0x006766AC, 'held'))
    + _w(ONE_CORE_LOCK, (0x0010C014, 'held'), *[(a, 'run') for a in range(0x0010C030, 0x0010C064, 4)])
    + _w(SMALL_DIVIDEND, (0x00110718, 'failed'), *[(a, 'run') for a in range(0x0011071C, 0x00110740, 4)])
    + _w(SEMAPHORE_MAX, (0x003CD884, 'held'), (0x003CD888, 'failed'))
    + _w(RESOURCE_LIST, (0x0048B7F8, 'failed'), *[(a, 'run') for a in range(0x0048B7FC, 0x0048B810, 4)])
    + _w(JAM_BLOCKING, (0x0048C0A4, 'failed'), (0x0048C0A8, 'run'), (0x0048C0AC, 'run'))
    + _w(SYSCALL, (0x0049BC00, 'held'), (0x0049BE80, 'held'))
    + _w(STARTED, (0x0049BE60, 'failed'))
    + _w(JUST_LEFT, (0x0049D150, 'held'), (0x0049D154, 'failed'), *[(a, 'run') for a in range(0x0049D158, 0x0049D16C, 4)],
         (0x0049D1A4, 'held'), (0x0049D1A8, 'failed'), *[(a, 'run') for a in range(0x0049D1AC, 0x0049D1C0, 4)])
    + _w(JUMP_TABLE, *[(a, 'run') for a in range(0x0049DA40, 0x0049DA5C, 4)])
    + _w(HAS_THREAD, (0x0049DA84, 'held'))
    + _w(HAS_RESOURCES, (0x0049DB20, 'failed'))
    + _w(LIST_LINKS, (0x0049E454, 'failed'), (0x0049E458, 'held'))
    + _w(ONE_REQUEST, (0x0049E478, 'held'), (0x0049E47C, 'held'))
    + _w(ROOT_COUNT, (0x0049E494, 'held'))
    + _w(DEAD, (0x0049E4A0, 'failed'), (0x0049E4A8, 'failed'))
    + _w(ROOT_COUNT, (0x0049F9E0, 'failed'), (0x0049F9E4, 'held'))
    + _w(SECOND_SENDER, (0x006762F8, 'failed'), (0x006762FC, 'run'), (0x00676300, 'run'), (0x00676304, 'run'))
    + _w(RECEIVE_BLOCKING, (0x00676508, 'failed'), *[(a, 'run') for a in range(0x0067650C, 0x00676524, 4)])
    + _w(ONE_DELEGATE, (0x0068C470, 'held'), (0x0068C47C, 'failed'), *[(a, 'run') for a in range(0x0068C480, 0x0068C494, 4)],
         (0x0068C4A0, 'failed'), (0x0068C4A4, 'run'), (0x0068C4A8, 'run'), (0x0068C4B4, 'run'), (0x0068C4B8, 'run')))

# What the factories' port covers: the code of each function, its strings and pool left out.
SCENE_FUNCTIONS = [  # the deleting variants (0x00490298, 0x00490CA8) are other classes' and not reached(0x006887E0, 56), (0x0068821C, 56), (0x004A08BC, 0x54), (0x0014CEE4, 0x78), (0x0048D088, 0x108),
                   (0x004900D0, 0x1BC), (0x0049FE74, 0x108), (0x0048D1B0, 0x34), (0x0049FF98, 0x84),
                   (0x0014CF70, 0x28), (0x004A0928, 0x54), (0x00490C38, 0x70), (0x0049FAD8, 0x84),
                   (0x0049FCA8, 0x40), (0x0049FCE8, 0x58), (0x004A07BC, 0x20), (0x0014B1B0, 0x20), (0x0049E800, 0x4C),
                   (0x0058FA5C, 0x40), (0x00490A18, 0x60)]
SCENE_NULL_UPCAST = 'an upcast of a pointer to a task or node already made: never null'
SCENE_PAUSE = ('a node\'s pause listener (+0x48) is set by the manager when it joins a task to its tree; nothing here sets '
               'one (method_tree.h)')
SCENE_LOCKED = ('a node under a manager\'s lock (+0x3C set): these tasks are made with no manager, so no node has a lock; '
                'the locked paths run in startup_tasks and startup_prepare_thread')
SCENE_MGR = 'a task with a manager (+0x5C) destroys its children through the manager (0x0049D83C), the next story\'s'
SCENE_FREE = ('0x0058FA5C of a block no heap holds, or null: the callers pass a block they allocated (0x004A0928 a name '
              'that exists)')
SCENE_PARTS = ('0x0049E800 is called only by 0x004A0928, when the audio manager is set; 0x0049E74C sets it and its '
               'disposer together (with no room it faults), so the disposer is always set there, and the manager still '
               'set after the disposer\'s destructor, which leaves it when it is not the singleton\'s disposer')
SCENE_WAIVE = (_w(SCENE_PARTS, (0x0049E810, 'held'), (0x0049E830, 'held'))
               + _w(SCENE_NULL_UPCAST, (0x004A08F0, 'held'), (0x0014CF2C, 'failed'), (0x0048D0F0, 'held'), (0x0048D15C, 'held'),
                  (0x0048D180, 'failed'), (0x004901DC, 'held'), (0x0049021C, 'held'), (0x0049025C, 'held'),
                  (0x0049FEDC, 'held'), (0x0049FF48, 'held'), (0x0049FF6C, 'failed'))
               + _w(SCENE_PAUSE, (0x0048D120, 'failed'), *[(a, 'run') for a in range(0x0048D124, 0x0048D138, 4)],
                    (0x00490124, 'failed'), *[(a, 'run') for a in range(0x00490128, 0x0049013C, 4)],
                    (0x00490160, 'failed'), *[(a, 'run') for a in range(0x00490164, 0x00490178, 4)],
                    (0x0049019C, 'failed'), *[(a, 'run') for a in range(0x004901A0, 0x004901B4, 4)],
                    (0x004901FC, 'failed'), (0x0049023C, 'failed'), (0x0049027C, 'failed'),
                    (0x0049FF0C, 'failed'), *[(a, 'run') for a in range(0x0049FF10, 0x0049FF24, 4)])
               + _w(SCENE_LOCKED, (0x00490C84, 'held'), (0x00490C98, 'held'), (0x00490A2C, 'held'), (0x00490A48, 'held'),
                    (0x00490A4C, 'held'), (0x00490A50, 'failed'), *[(a, 'run') for a in range(0x00490A54, 0x00490A78, 4)])
               + _w(SCENE_MGR, (0x0049FAF0, 'failed'), *[(a, 'run') for a in range(0x0049FAF4, 0x0049FB18, 4)])
               + _w(SCENE_FREE, (0x0058FA60, 'held'), (0x0058FA80, 'held'), (0x0058FA98, 'run'), (0x004A0944, 'held')))


@test('startup_scene', sources=startup_run.SOURCES + ME)
def scene(c):
    """The tasks the root task's factories make (0x006887E0 "AudioTask", 0x0068821C "TaskRender" and the constructors
    0x004A08BC, 0x0014CEE4, 0x0048D088, 0x004900D0, 0x0049FE74, 0x00109868 and the nodes' 0x001096AC): each block they
    make compared byte for byte (tests/objects/tasks_image.cpp), in heaps of every size around what they need; and the
    destructors (0x0048D1B0, 0x00490298, 0x0049FF98, 0x0014CF70, 0x004A0928, 0x0049FAD8, 0x00490CA8, 0x00490C38) with the
    words they change compared whole: the tree links of the task and its nodes, its place in a list and its state, the two
    instance words and what 0x004A07BC, 0x0014B1B0 and 0x0049E800 do. Nothing here makes a task with children or a task
    manager (the manager's own work is the next story's)."""
    ss = startup_run.startup_scene
    L = 'klist %x' % ss.LIST
    cases = []
    for mk in ('ktask a 20000', 'ktask r 20000'):
        cases += [(NORMAL, [mk]), (NORMAL, [mk, 'kdel']), (NORMAL, [mk, 'kinst']), (NORMAL, [mk, 'kinst', 'kdel']),
                  (NORMAL, [mk, 'kinst', mk, 'kinst', 'kdel']), (NORMAL, [mk, L]), (NORMAL, [mk, L, 'kdel']),
                  (NORMAL, [mk, 'kkid']), (NORMAL, [mk, 'kkid', 'kdel']), (NORMAL, [mk, 'kkid2']),
                  (NORMAL, [mk, 'kkid2', 'kdel']), (NORMAL, [mk, 'kkid3']), (NORMAL, [mk, 'kkid3', 'kdel']),
                  (NORMAL, [mk, 'kkid4', 'kdel']), (NORMAL, [mk, 'kkid5', 'kdel']), (NORMAL, [mk + ' 0']),
                  (NORMAL, [mk + ' 0', 'kdel'])]
    cases += [(NORMAL, ['ktask r 20000', k, 'knode %d' % i]) for k in ('kkid3', 'kkid4', 'kkid5') for i in range(4)]
    cases += [(NORMAL, ['ktask a 20000', 'kparts 1000', 'kdel']),
              (NORMAL, ['ktask a 20000', 'kparts 1000', 'kparts 1000', 'kdel']),
              (NORMAL, ['ktask a 20000', 'kinst', 'kparts 1000', 'kdel'])]
    cases += [(NORMAL, ['ktask a %x' % n, 'kdel']) for n in range(0x80, 0x200, 4)]
    cases += [(NORMAL, ['ktask r %x' % n, 'kdel']) for n in range(0x1C0, 0x340, 4)]
    startup_run.run(c, 'startup_scene', cases, waive=SCENE_WAIVE, functions=SCENE_FUNCTIONS)


# What the sound system's part of the prepare runs, ported (docs/sound.md, "The start-up's second half"); the nn::snd
# effect leaves it reaches are tested alone in test_sound_fx.py.
PREP_FUNCTIONS = [(0x004EC564, 0xB4), (0x00320F90, 0x3B8), (0x00320EBC, 8), (0x00588A64, 0x24), (0x00409F74, 0x18),
                  (0x0068BB24, 0x50), (0x0025B324, 0x64), (0x0025B1B4, 0x158), (0x00493800, 0x28), (0x00493918, 8),
                  (0x00493B9C, 0x1A4), (0x0048C7CC, 0x18), (0x0048C7F8, 0x120), (0x0048C91C, 0x64), (0x0048C980, 0x10),
                  (0x0048CD04, 8), (0x0048CD0C, 0x104), (0x00688DC4, 0x18), (0x00688DA8, 0x18), (0x00688DC0, 4),
                  (0x00688DA4, 4), (0x00691BC8, 8), (0x00691BB8, 8), (0x003DBD0C, 12), (0x003DBD18, 116),
                  (0x003DB7B8, 12), (0x003DB7C4, 64), (0x003DBC48, 8), (0x003DBC50, 116), (0x003DB6F4, 8),
                  (0x003DB6FC, 116), (0x003DC2BC, 40), (0x003DBB54, 40), (0x0048F0B0, 0x13C), (0x00691BC0, 8),
                  (0x00691BB0, 8)]


def _runs(a, b):
    return [(pc, 'run') for pc in range(a, b + 4, 4)]


# What no case reaches, and why (every caller named was found by a scan of code.bin for branches and words that name
# the function: 0x00320F90, 0x0025B324 and 0x00588A64 have one caller each, 0x0025B1B4 one, the factory 0x00493800 two,
# both in 0x0025B1B4).
PREP_WAIVE = (
    # 0x00320F90. Its one caller, the prepare, runs it once (the guard at +0x78), so each array is empty before its
    # fill: the ramps' pointers moved up by the fill, and an insert at i finding pointers past i, need a second run.
    [(0x0032104C, 'failed'), (0x00321178, 'failed'), (0x003212A8, 'failed')] + _runs(0x00321050, 0x00321060) +
    _runs(0x0032117C, 0x00321194) + _runs(0x003212AC, 0x003212C4) +
    # A free slot is always there: the fill and the inserts pass the room check only with a new buffer of a slot for
    # each player.
    [(0x0032107C, 'failed'), (0x00321080, 'failed'), (0x00321084, 'failed'), (0x00321088, 'failed'),
     (0x003211A0, 'held'), (0x003212D0, 'held')] +
    # 0x00588A64: its one caller (0x00320F90) asks only for players below the count.
    [(0x00588A70, 'held'), (0x00588A74, 'held'), (0x00588A84, 'run')] +
    # 0x0068BB24, the delegates' call: the object is null only when the players' array had no room and the delegates'
    # array did, which one heap never gives (8 bytes a player asked first, then 0x14); the pointer to member is always
    # 0x00320EBC, a plain function (never null, never virtual).
    [(0x0068BB2C, 'held'), (0x0068BB38, 'failed'), (0x0068BB5C, 'failed')] + _runs(0x0068BB3C, 0x0068BB4C) +
    _runs(0x0068BB60, 0x0068BB64) + [(0x0068BB70, 'run')] +
    # 0x0025B324 runs once (its one caller is the prepare) and starts the effects only with its new heap; 0x0025B1B4's
    # holders are new (only it builds their effects, once); its parameters are its own constants, giving sizes of
    # 0x12700 and 0x21200 bytes, below 0x34800 and below what the reverb leaves of the heap.
    [(0x0025B338, 'held'), (0x0025B1C4, 'held'), (0x0025B258, 'held'), (0x0025B268, 'held'), (0x0025B2C8, 'held'),
     (0x0025B2EC, 'held'), (0x0025B308, 'run')] +
    # The factory's guard of its run-time type objects: the acquire answers 0 only when another thread finished the
    # set-up meanwhile (one thread here; the native code has no such static: EffectParams::isA).
    [(0x00493BBC, 'held'), (0x00493C9C, 'held')] +
    # 0x0048C7F8: the size is never 0 (the reverb's at least 0x1400 bytes and below 2^32 for any times with the two
    # filter size tables it can have, the delay's at least 0x500), never above 0x7FFFFFFF once it passed the heap's
    # check, and the heap then always gives it; a record that failed faulted before its delete.
    [(0x0048C888, 'held'), (0x0048C8B4, 'held'), (0x0048C8DC, 'held'), (0x0048C8E8, 'failed'),
     (0x0048C8EC, 'failed')] +
    # 0x0048C91C: a record always has its block (above), and is checked on entry.
    [(0x0048C950, 'held'), (0x0048C968, 'held')] +
    # The DSP effects' buffer (0x003DBC50, 0x003DB6FC): 0x0048C7F8 hands only a block it has, of a size above 0, from a
    # heap in linear memory, and sets the buffer and the flag together.
    [(0x003DBC60, 'held'), (0x003DBC68, 'held'), (0x003DBC78, 'failed'), (0x003DBC90, 'held'), (0x003DBC98, 'failed'),
     (0x003DBC7C, 'run'), (0x003DBC9C, 'run'), (0x003DB70C, 'held'), (0x003DB714, 'held'), (0x003DB724, 'failed'),
     (0x003DB73C, 'held'), (0x003DB744, 'failed'), (0x003DB728, 'run'), (0x003DB748, 'run')] +
    # 0x0048F0B0: the guard of its holder's type object (one thread), and the holder's type test, which every holder
    # passes.
    [(0x0048F0EC, 'held'), (0x0048F124, 'failed'), (0x0048F128, 'failed')])
OPEN = 'popen 3 1 6000001 7 1 1 0 0'


@test('startup_sound_prepare', sources=startup_run.SOURCES + ME)
def sound_prepare(c):
    """The sound system's part of the root task's prepare (0x004EC564) after main, with the state the sound library leaves
    once the archive is open made up the same way on both sides and its calls hooked (tests/objects/startup_soundprep.py):
    a volume ramp for each sound player (0x00320F90, its delegate 0x0068BB24 and 0x00320EBC, the players 0x00588A64,
    0x00409F74), the effects' heap and the reverb and delay (0x0025B324, 0x0025B1B4, the factory 0x00493800, the holders'
    buffers 0x0048C7F8, 0x0048C91C, 0x0048C980, 0x0048C7CC, the wrappers' slots, the handing to a bus 0x0048CD04,
    0x0048CD0C), "GROUP_STATIC" looked up and loaded, and the sound heap's level kept."""
    many = 'popen 40 1 6000001 7 1 1 0 0'   # 64 players: the three arrays need 0x700, 0x200 and 0x500 bytes
    bare = [OPEN, 'pprep 1200']
    cases = [(NORMAL, [OPEN, 'pprep 100000', 'pprep 100000', 'pvol 0 3f000000', 'pvol 2 bf800000', 'pvol 1 7fc00001',
                       'pvol 0 80000000', 'pvol 3 3f800000']),
             (NORMAL, ['popen 3 1 ffffffff ffffff9c 0 0 1 2', 'pprep 100000']),   # no such group; both buses busy
             (NORMAL, ['popen 3 0 6000001 7 1 1 0 0', 'pprep 100000']),   # no archive: the lookup reads through null
             (NORMAL, ['popen 1 1 6000001 0 0 0 0 0', 'pprep 100000', 'pvol 0 40000000']),   # both effects refused
             (NORMAL, ['popen 0 1 6000001 7 1 0 0 0', 'pprep 100000']),   # no players; the delay refused
             (NORMAL, [many, 'pprep 100']),    # no room for the ramps: the first ramp's delegate set through null
             (NORMAL, [many, 'pprep 800']),    # the ramps only
             (NORMAL, [many, 'pprep b00']),    # no room for the delegates
             (NORMAL, [many, 'pprep 1200']),   # no room for the effects' heap
             # The effect functions alone. After a whole prepare: a holder that has its effect and buffer, an effect
             # moved to a busy bus from the running list and from the waiting list, the buffer given back twice.
             (NORMAL, [OPEN, 'pprep 100000', 'pfx 0 5 5 0', 'pfx 1 6 6 0', 'pattach 0', 'pbusy 0 2', 'pappend 0 0 0',
                       'pbusy 0 1', 'pappend 0 0 0', 'prelease 0', 'prelease 0']),
             # Holders with no effect yet (no effects heap): kinds past 6, parameters of the other kind, no room
             (NORMAL, bare + ['prelease 0', 'pfx 0 9 5 0', 'pfx 0 ffffffff 0 0', 'pfx 1 0 6 0', 'pfx 1 6 5 100000', 'pattach 1']),
             (NORMAL, bare + ['pfx 0 5 6 100000', 'pattach 0']),   # a reverb with no parameters asked its size
             (NORMAL, bare + ['pfx 0 5 0 0']),                     # no parameter object
             (NORMAL, bare + ['pfx 1 6 0 0']),
             (NORMAL, bare + ['pattach 0']),                       # no effect
             (NORMAL, bare + ['pfx 0 5 5 a0', 'pfx 1 6 6 a0', 'pfx 1 6 6 80']),   # no room for a wrapper
             (NORMAL, bare + ['pfx 0 5 5 c0']),                    # room for the wrapper, not the effect
             (NORMAL, bare + ['pfx 1 6 6 c0']),
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pattach 0']),   # no heap: no buffer record
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pappend 0 0 c0']),   # no room for the record
             # room for the record, not the buffer; then the same heap kept
             (NORMAL, bare + ['pfx 1 6 6 100000', 'pappend 1 1 1000', 'pappend 1 1 0', 'pattach 1']),
             # The DSP effects' sizes and buffers: the constructors' parameters (the reverb's filter sizes given); then
             # times under one frame, no filter sizes, a buffer asked again after it was given back (the effect still
             # holds it and refuses); the delay with no time and four channels
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pappend 0 0 100000', 'prelease 0', 'pparam 0 4 0', 'pparam 0 c 4',
                              'pparam 0 18 0', 'pattach 0']),
             (NORMAL, bare + ['pfx 1 6 6 100000', 'pparam 1 4 0', 'pparam 1 10 1', 'pappend 1 1 100000', 'prelease 1',
                              'pattach 1']),
             # The framework part's hand-off alone: a bus past 1 (bus 0 is given), no holder, no wrapper, and the kinds
             # recorded over a wrapper (3, 4 and past 6, as a kind's low byte), which go to nw::snd's other overloads
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pfx 1 6 6 100000', 'phand 0 2', 'phand 1 7f', 'phand 0 ff']),
             (NORMAL, bare + ['phand 2 0']),
             (NORMAL, bare + ['pfx 0 9 0 0', 'phand 0 0']),
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pfx 0 103 0 0', 'phand 0 1']),
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pfx 0 104 0 0', 'phand 0 1']),
             (NORMAL, bare + ['pfx 0 5 5 100000', 'pfx 0 9 0 0', 'phand 0 1'])]
    startup_run.run(c, 'startup_sound_prepare', cases, waive=PREP_WAIVE, functions=PREP_FUNCTIONS)



# What the AudioTask's prepare runs, ported (docs/sound.md, "The audio manager"); the library's calls are hooked.
AUDIO_FUNCTIONS = [(0x004A081C, 0xA0), (0x0049E74C, 0xB4), (0x0049E9DC, 0x21C), (0x0049F688, 0x54),
                   (0x00321368, 0x6C), (0x0048EF78, 0x11C), (0x004991E4, 0xC), (0x004991F0, 0xFC), (0x004992EC, 8),
                   (0x004992F4, 0x114), (0x0048EB14, 0x6C), (0x0048EB80, 0x68), (0x0048EBE8, 0x108),
                   (0x0048CB18, 0xE4), (0x0048C6A0, 0x100), (0x00112364, 0x24), (0x00493EAC, 0x30),
                   (0x0048CF5C, 0x14), (0x0048CF50, 4), (0x00493D8C, 0x120), (0x0048ED44, 0x4C), (0x0057EE84, 0x24),
                   (0x0057E050, 0x74), (0x0049E800, 0x4C), (0x0049E84C, 0x50), (0x0049EC8C, 0x94), (0x0049EBF8, 0x94),
                   (0x0049E92C, 0xB0), (0x00493EDC, 4), (0x0048CF54, 8), (0x0048EABC, 4), (0x0048F260, 0x28),
                   (0x0057EAB8, 8), (0x0048F20C, 0x54), (0x0048F094, 0x1C), (0x0048ED90, 0xCC),
                   (0x004957DC, 0x58), (0x0048EEB0, 0x10), (0x0048EEC0, 0xB8), (0x00495C2C, 0x7C), (0x0048CEC0, 0x90),
                   (0x0048C7A0, 0x2C)]
# What no case reaches, and why. Callers were found by a scan of code.bin for branches and words naming each function:
# 0x0049E9DC is called only by 0x004A081C, 0x004A081C only through the AudioTask's vtable, and the preset of its word
# (0x00588054) only by the root prepare (at 0x004ECB20), with the sound system's list object.
AUDIO_GUARD = ('the guard of a run-time type object: the acquire answers 0 only when another thread finished the set-up '
               'meanwhile (one thread here; the native code has no such static)')
AUDIO_TYPE = 'a type test that every object it is given passes (the list object, an archive player)'
AUDIO_WAIVE = (
    _w(AUDIO_GUARD, (0x004A0854, 'held'), (0x00499220, 'held'), (0x0048C6CC, 'held'), (0x00493E44, 'held')) +
    _w(AUDIO_TYPE, (0x004A088C, 'failed'), (0x00499258, 'failed'), (0x00499360, 'failed'), (0x0048C704, 'failed'),
       (0x00493E7C, 'failed')) +
    # 0x0049E74C: a block of 0xFFFFFFFC is never given; with no block the disposer is built at 4 and faults (0x0010DA88)
    # before the test of the block.
    [(0x0049E77C, 'held'), (0x0049E79C, 'held')] +
    # 0x0049E9DC: the prepare always passes the current heap, never null.
    [(0x0049E9EC, 'failed'), (0x0049E9F0, 'held')] + _runs(0x0049EA80, 0x0049EA94) +
    # The members are taken off while the count is above 0, so the pop (0x0049F688) never finds the list empty, and a
    # node in the list always has both neighbours.
    [(0x0049EA38, 'failed'), (0x0049EA40, 'failed'), (0x0049F694, 'held'), (0x0049F698, 'held'),
     (0x0049F6A8, 'failed'), (0x0049F6AC, 'failed'), (0x0049F6B8, 'failed'), (0x0049F6BC, 'failed')] +
    # The list object is made once (0x00109758, called only at 0x00105E08, its vtable 0x006F6E1C named only there), in
    # the sound system's constructor, which leaves its third part (+0x08) null: the manager always makes and owns its
    # own.
    [(0x0049EAF4, 'held'), (0x0049EC60, 'failed'), (0x0049EC64, 'failed'), (0x0049ECF8, 'failed'),
     (0x0049ECFC, 'failed')] +
    # The set-up (0x004992F4) always follows the open (0x004991F0), which sets up the same type object first.
    [(0x00499318, 'failed')] + _runs(0x0049931C, 0x0049933C) +
    # The sound players are counted from 1 when the count is not 0 (an unsigned compare after a test for 0).
    [(0x0048ED64, 'held')] +
    # Both members' slot +0x2C is 0x0057EAB8, which answers 0.
    [(0x0057EE9C, 'failed'), (0x0057E08C, 'failed')] + _runs(0x0057E090, 0x0057E094) +
    # 0x0049E800: 0x0049E74C sets the instance and its disposer together, and the disposer's destructor clears both.
    [(0x0049E830, 'held')] +
    # The data manager's +0x220, +0x224 and +0x22C, which its finish (0x004957DC) and destructor (0x00495C2C) let go, are
    # set only by nw::snd's archive opens (0x004959A8, 0x00495834, 0x00495B14): the library's, hooked here.
    [(0x004957F0, 'failed'), (0x00495808, 'failed'), (0x00495824, 'failed')] + _runs(0x004957F4, 0x004957FC) +
    _runs(0x0049580C, 0x00495818) + _runs(0x00495828, 0x0049582C) +
    [(0x00495C50, 'failed'), (0x00495C68, 'failed'), (0x00495C84, 'failed')] + _runs(0x00495C54, 0x00495C5C) +
    _runs(0x00495C6C, 0x00495C78) + _runs(0x00495C88, 0x00495C8C) +
    # The bus part is stopped only by the manager's stop (0x0049E92C), once per start of the manager, which starts it
    # first (0x0048CB18 sets its +0x14).
    [(0x0048CED0, 'held')])
AOPEN = 'aopen 1 1 1 100 80 200 300 40 180 1'


@test('startup_audio_prepare', sources=startup_run.SOURCES + ME)
def audio_prepare(c):
    """The AudioTask's prepare (0x004A081C) after main, with the sound library's calls hooked and answered the same on
    both sides (tests/objects/startup_audioprep.py): the audio manager made (0x0049E74C) and started (0x0049E9DC) with
    the sound system's list object or none, its framework part's start (0x00321368, 0x0048EF78), the archive holder's
    open and set-up (0x004991F0, 0x004992F4) with the archive player's (0x0048EB14, 0x0048EB80, 0x0048EBE8), the bus
    part's and the 3D part's starts (0x0048CB18, 0x0048C6A0, 0x00112364), the default parts; the third part's update
    and slot +0x14 (0x00493D8C, 0x0057EE84, 0x0057E050); the manager deleted directly (0x0049E800) or through its heap
    (0x0049E84C), its stop and destructor (0x0049E92C, 0x0049EC8C, 0x0049EBF8)."""
    big = 'aprep 100000 1'
    cases = [(NORMAL, [AOPEN, big, 'adel 0', 'adel 0']),   # the game's way, then deleted twice
             (NORMAL, [AOPEN, 'aset h 18 41', 'aset h 1c 9', 'aset h 14 3fc00000', big]),   # a user area
             (NORMAL, [AOPEN, 'aset h 10 123', 'aset h 18 20', big]),   # a size given beyond the need
             (NORMAL, [AOPEN, 'aset h 4 2', 'aset h 28 1234', big]),     # opened from memory
             (NORMAL, [AOPEN, 'aset h 4 3', big]),
             (NORMAL, [AOPEN, 'aset h 4 0', big]),                       # no open
             (NORMAL, ['aopen 1 1 0 100 80 0 300 40 180 1', big]),       # no memory for the player; mode 0
             (NORMAL, ['aopen 1 1 2 100 80 200 300 40 180 0', big]),     # the 3D manager refuses; mode 2
             (NORMAL, ['aopen 1 0 3 100 80 200 300 40 180 1', big]),     # the archive not available; mode 3
             (NORMAL, ['aopen 0 1 1 100 80 200 300 40 180 1', big]),     # no archive: read through null
             (NORMAL, [AOPEN, 'aset f 5c 1', big]),                      # the user work only
             (NORMAL, ['aopen 1 1 1 f0000000 f0000000 200 300 40 f0000000 1', 'aset f 5c 1', big]),   # no room
             (NORMAL, ['aopen 1 1 1 f0000000 80 f0000000 f0000000 f0000000 f0000000 1', 'aset h 18 40', big]),
             (NORMAL, [AOPEN, 'aset b 10 0', big]),                      # no buses
             (NORMAL, [AOPEN, 'aset b 10 ffffffff', big]),               # a count below 0
             (NORMAL, [AOPEN, 'aset b 10 20000000', big]),               # no room for the buses' array
             (NORMAL, [AOPEN, 'aset l 4 0', 'aset l c 0', 'aset l 10 0', big]),   # its own parts beside the members
             (NORMAL, [AOPEN, 'aset l c 0', big, 'adel 0']),             # its own player: deleted, it stops
             (NORMAL, [AOPEN, 'aprep 100000 0', 'adel 1']),              # no list object: started, stopped
             (NORMAL, [AOPEN, 'aprep 100000 0', 'adel 0']),
             (NORMAL, [AOPEN, 'aprep a0 0']),                            # no heap
             (NORMAL, [AOPEN, 'aprep c0 0']),                            # no room for the manager
             (NORMAL, [AOPEN, 'aprep 100 0', 'adel 1']),                 # room for the manager alone
             (NORMAL, [AOPEN, 'aprep 100 0', 'aheap 0']),
             (NORMAL, [AOPEN, 'aprep 260 0', 'aheap 0']),                # no room for the player
             (NORMAL, [AOPEN, 'aprep 100000 0', 'aheap 0']),             # its own player destroyed: it stops
             (NORMAL, [AOPEN, 'aprep 100 0', 'aprep 140 0', 'adel 1']),
             (NORMAL, [AOPEN, 'aprep 1a0 0', 'afade 0 0 0 0 1 0']),     # no room for the player: stopped through null
             (NORMAL, [AOPEN, 'aprep 100000 0', 'aslot 0', 'afade 0 0 0 0 1 0']),   # no members, no players
             (NORMAL, [AOPEN, big, 'aopen 1 0 1 100 80 200 300 40 180 1', big]),   # prepared again
             (NORMAL, ['aopen 1 1 1 100 80 0 300 40 180 1', 'aset h 10 123', big]),   # a size given, no need
             (NORMAL, [AOPEN, 'aset h 8 1', big]),                      # the holder's own heap
             (NORMAL, [AOPEN, 'aset b 10 1000', 'aprep 20000 1']),      # no room for every bus
             # Its own player made in no room: the open, the 3D part's start or the set-up reads through null
             (NORMAL, [AOPEN, 'aset l c 0', 'aprep 120 1']),
             (NORMAL, [AOPEN, 'aset l c 0', 'aset h 4 0', 'aprep 120 1']),
             (NORMAL, [AOPEN, 'aset l c 0', 'aset h 4 0', 'aset l 1c 0', 'aprep 120 1']),
             (NORMAL, [AOPEN, 'aprep 260 0', 'adel 1']),
             (NORMAL, [AOPEN, 'aprep 400 0', 'adel 1']),
             (NORMAL, [AOPEN, big, 'aheap 0']),                          # deleted with its heap
             (NORMAL, [AOPEN, big, 'aheap 1']),
             # The parts' stops, once started (ALBW-149)
             (NORMAL, [AOPEN, big, 'adel 1']),                          # the game's way, stopped
             (NORMAL, [AOPEN, 'aset p 1c 3', big, 'adel 1']),           # with sound players
             (NORMAL, [AOPEN, big, 'abus 0 1', 'abus 1 2', 'adel 1']),  # effects running on both buses
             (NORMAL, [AOPEN, 'aset b 10 0', big, 'adel 1']),           # no buses
             (NORMAL, [AOPEN, 'aset b 10 3', big, 'abus 2 1', 'adel 1']),   # a third bus: cleared as bus A
             (NORMAL, [AOPEN, 'aprep 400 0', 'adel 0']),                # its own player with no data manager
             (NORMAL, ['aopen 1 0 1 100 80 200 300 40 180 1', big, 'adel 1']),   # not available: no player stop
             (NORMAL, [AOPEN, 'aset f 5c 1', big, 'adel 1']),           # the user work and the work given back
             (NORMAL, ['aopen 1 1 1 f0000000 80 200 300 40 180 1', 'aset f 5c 1', big, 'adel 1']),   # the user work alone
             (NORMAL, ['aopen 1 1 1 f0000000 f0000000 200 300 40 f0000000 1', 'aset f 5c 1', big, 'adel 1']),   # neither
             (NORMAL, ['aopen 1 1 1 100 80 0 300 40 180 1', big, 'adel 1']),   # no player memory
             (NORMAL, [AOPEN, 'aset l c 0', big, 'adel 1']),            # its own player, stopped and destroyed
             (NORMAL, [AOPEN, 'aset l c 0', 'aset h 18 41', big, 'adel 1']),   # with a user area
             # The third part: its slot +0x14, and the fade's states
             (NORMAL, [AOPEN, 'aset p 1c 3', big, 'aslot 0', 'aslot 1', 'aslot 2',
                       'afade 3f800000 0 10 10 1 1', 'afade 3f800000 0 10 8 1 1', 'afade 0 0 0 0 1 1',
                       'afade 0 3f800000 0 0 1 1', 'afade 3f800000 0 10 10 0 1', 'afade 3f800000 0 10 10 1 2',
                       'afade 3f800000 0 10 10 1 0', 'afade 3f800000 0 10 10 2 1', 'afade 3f800000 0 10 8 0 1',
                       'afade 3f800000 0 10 8 1 0'])]
    startup_run.run(c, 'startup_audio_prepare', cases, waive=AUDIO_WAIVE, functions=AUDIO_FUNCTIONS)


# The input task's making and prepare, ported (docs/input.md); nn::hid's calls are hooked.
INPUT_FUNCTIONS = [(0x006887A8, 0x38), (0x0048D41C, 0x50), (0x0048D484, 0x28), (0x0048D1EC, 0x20),
                   (0x0048D288, 0x184), (0x0048BEE8, 0xCC), (0x0048D77C, 0x28), (0x00489C30, 0x6C),
                   (0x0048F99C, 0xE0), (0x004983C0, 0x44)]
# What no case reaches, and why. Callers were found by a scan of code.bin for branches and words naming each function:
# the factory 0x006887A8 is named only by the request 0x0048E718 (word at 0x0048E7CC), which leaves the task's word null;
# 0x0048D288 is reached only through the task's vtable; 0x0048BEE8, 0x0048D77C, 0x004983C0 only by the prepare.
INPUT_WAIVE = (
    _w(AUDIO_GUARD, (0x0048D2B0, 'held')) +
    # A parameter (the type 0x00727604): the only request leaves the word null.
    [(0x0048D2D0, 'failed'), (0x0048D2F4, 'failed')] + _runs(0x0048D2D4, 0x0048D2E8) + _runs(0x0048D2F8, 0x0048D328) +
    # The array of one controller is the prepare's first block: with no room for it there is none for the device, whose
    # node is then put in the list at address 4 (0x0010F1E4) before the array is used.
    [(0x0048D3B4, 'held')] +
    # 0x0048BEE8's tests of its readers' places (+0x14, +0x54, +0x64 of the device): never null.
    [(0x0048BF4C, 'held'), (0x0048BF50, 'held'), (0x0048BF6C, 'held'), (0x0048BF8C, 'held'), (0x0048BF94, 'held')] +
    # 0x0048F99C's cap of the pad bits at 32: both its callers (0x00489C50, 0x00498258) pass 28.
    [(0x0048FA2C, 'held'), (0x0048FA48, 'held')])


@test('startup_input_prepare', sources=startup_run.SOURCES + ME)
def input_prepare(c):
    """The input task as the root task's request makes it (0x0048E718: the factory 0x006887A8 with a null word, the
    constructor 0x0048D41C, the callback 0x0048D1EC) and its prepare (0x0048D288) after main, with nn::hid's calls hooked
    and compared in order (tests/objects/startup_inputprep.py): the CTR device (0x0048BEE8), the CTR controller
    (0x0048D77C over 0x00489C30 and 0x0048F99C) and its accelerometer addon (0x004983C0), every block made compared byte
    for byte, in heaps of every size around what they need; and the task's destructor (0x0048D484)."""
    cases = [(NORMAL, ['iprep 20000']), (NORMAL, ['iprep 20000', 'idel']),
             (NORMAL, ['iprep 20000', 'iprep 20000', 'idel', 'idel'])]
    cases += [(NORMAL, ['iprep %x' % n]) for n in range(0x100, 0x1C00, 0x40)]
    startup_run.run(c, 'startup_input_prepare', cases, waive=INPUT_WAIVE, functions=INPUT_FUNCTIONS)


# The input task's work each frame, ported (docs/input.md): nn::hid's reads are hooked and answer the same on both sides.
INPUT_FRAME_FUNCTIONS = [(0x0048D210, 0x78), (0x0057E178, 0x48), (0x0048BDDC, 0x10C), (0x00489B3C, 0xF4),
                         (0x0048D4B4, 0x2C8), (0x0048F7D4, 0x1C8), (0x0048F4E4, 0x1E0), (0x004905E0, 0x48),
                         (0x0048F6C4, 0x110), (0x0048F338, 0xA0), (0x0048F330, 0x8), (0x004982DC, 0xE4)]
# What no case reaches, and why (each function's callers from a scan of code.bin for branches and words naming it).
FRAME_ONE_DEVICE = ('the manager\'s only device is the CTR device (id 2): 0x0048BEE8, its constructor, has one caller, the '
                    'prepare 0x0048D288, so the search 0x0057E178 finds it first and the cast to it holds')
INPUT_FRAME_WAIVE = (
    _w(FRAME_ONE_DEVICE, (0x0057E19C, 'held'), (0x0057E1A0, 'held'), (0x0057E1AC, 'held'), (0x0057E1B0, 'held'),
       (0x0057E1B4, 'held'), (0x0048D50C, 'held'), (0x0048D524, 'failed'), (0x0048D528, 'run'), (0x0048D530, 'held'),
       (0x00498334, 'held'), (0x0049834C, 'failed'), (0x00498350, 'run')) +
    # The guard of the cast's type object (0x007275C0): taken by the controller's read (0x0048D4B4), which runs before
    # the addon's each frame, so the addon finds it set; and the acquire answers 0 only for another thread.
    _w(AUDIO_GUARD, (0x0048D4EC, 'held'), (0x00498304, 'failed')) + _runs(0x00498308, 0x00498328) +
    # 0x0048BEE8 makes the accelerometer's reader at +0x64 of the device (never null) and no debug pad reader.
    [(0x0048BE4C, 'held'), (0x0048BEB0, 'failed')] + _runs(0x0048BEB4, 0x0048BECC) +
    # The accelerometer addon (0x004982DC) is the controller's only addon and always answers 0.
    [(0x00489B98, 'held'), (0x00489BBC, 'held')] +
    # Both makers of a controller base (0x00489C50, 0x00498258) give 28 pad bits.
    [(0x0048F8BC, 'held')] +
    # The pointer is on only through 0x0048F6C4, which then holds the touch key's bit (the read gives touchKeyBound 1),
    # so nothing held means the pointer off; the right stick and both triggers are set only to 0 (0x0048D4B4).
    [(0x0048F34C, 'held'), (0x0048F38C, 'held'), (0x0048F3A0, 'held'), (0x0048F3B4, 'failed'),
     (0x0048F3B8, 'failed'), (0x0048F3BC, 'failed'), (0x0048F3C0, 'failed'), (0x0048F3C4, 'failed')])


def _f(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def _frame(n=1, rp=0, hold=0, sx=0, sy=0, sys=0, clr=0, rt=0, tx=0, ty=0, tt=0, ra=0, a=(0, 0, 0),
           g=(0.0, 0.0, 0.0)):
    """n frames; rp: how many entries the HID layer has (0x003E5F2C), with the buttons held and the Circle Pad's raw
    numbers; sys: the byte at 0x007258EB; clr: the bytes at 0x0071483A (low) and 0x00714859"""
    v = [n, rp & 0xFFFFFFFF, hold, sx & 0xFFFF, sy & 0xFFFF, sys, clr, rt, tx, ty, tt, ra] + [q & 0xFFFF for q in a]
    return 'icalc ' + ' '.join('%x' % w for w in v + [_f(q) for q in g])


def _clamp(mins=(0x28, 0x24, 0x28), maxs=(0x91, 0x91, 0x91), mode=0, rng=0x8D, scale=1.5, radius=141.0, speed=0.0,
           last=0.0, change=0.0):
    """the pad reader's clamp set (its set-up's values unless given)"""
    v = [m & 0xFFFF for m in mins + maxs] + [mode, rng & 0xFFFF] + [_f(q) for q in (scale, radius, speed, last, change)]
    return 'iclamp ' + ' '.join('%x' % w for w in v)


def _stick(lx, ly, rx=0.0, ry=0.0, prev=0, hold=0.5, release=0.25):
    return 'istick ' + ' '.join('%x' % w for w in [_f(lx), _f(ly), _f(rx), _f(ry), prev, _f(hold), _f(release)])


def _bound(x0, y0, x1, y1, flag=0):
    return 'ibound ' + ' '.join('%x' % w for w in [_f(x0), _f(y0), _f(x1), _f(y1), flag])


@test('startup_input_frame', sources=startup_run.SOURCES + ME)
def input_frame(c):
    """The input task's method each frame (0x0048D210) after its prepare, with nn::hid's reads hooked and compared in
    order (tests/objects/startup_inputprep.py): the CTR device's reads (0x0048BDDC), the controller's (0x00489B3C), its
    buttons, Circle Pad and touch panel (0x0048D4B4 with the device search 0x0057E178), its derived bits and repeats
    (0x0048F7D4), the pointer (0x0048F6C4), the idle count (0x0048F330, 0x0048F338) and the accelerometer addon
    (0x004982DC); every byte of every block written since the prepare compared. The stick directions (0x0048F4E4) are
    reached through 0x0048F7D4 with the start bits the base's constructor gives, as no controller in this game keeps
    them on, and sead's atan (0x004905E0) with the ratios its atan2 callers divide out."""
    P = 'iprep 20000'
    import math
    cases = [
        # Nothing read; then each read alone; then all, over several frames (the idle count and the pointer's flags)
        (NORMAL, [P, _frame()]), (NORMAL, [P, _frame(5)]),
        (NORMAL, [P, _frame(rp=1, hold=1, sx=0x40, sy=-0x50)]),
        (NORMAL, [P, _frame(rt=1, tx=0x40, ty=0x80, tt=1)]),
        (NORMAL, [P, _frame(rt=1, tx=0xFFFF, ty=0, tt=0), _frame(rt=1, tx=3, ty=4, tt=2)]),
        (NORMAL, [P, _frame(ra=1, a=(0x123, -0x456, 0x7FFF), g=(0.5, -1.25, 3.0))]),
        (NORMAL, [P, _frame(ra=1, a=(1, 2, 3), g=(1.0, 2.0, 3.0)), _frame(ra=0)]),
        (NORMAL, [P, _frame(3, rp=1, rt=1, ra=1, hold=0xFFFFFFFF, sx=0x9C, sy=-0x9C, tx=319, ty=239,
                            tt=1, a=(-1, -2, -3), g=(-0.0, float('inf'), float('nan')))]),
        # Idle: nothing held counts up; the stick, a trigger-free zero, the pointer each reset it
        (NORMAL, [P, _frame(4, rp=1), _frame(1, rp=1, sx=0x29), _frame(2, rp=1), _frame(1, rp=1, sy=-0x29), _frame(1, rp=1, sy=0x60),
                  _frame(1, rt=1, tt=1), _frame(1, rt=1, tt=0), _frame(1, rt=1, tt=0), _clamp(radius=float('nan')), _frame(1, rp=1, sx=0x60)]),
        # Repeats: held past the delay at the default pulse, then other delays and pulses (0 never repeats)
        (NORMAL, [P, _frame(29, rp=1, hold=1), _frame(1, rp=1, hold=1), _frame(1, rp=1, hold=1), _frame(10, rp=1, hold=3),
                  _frame(1, rp=1, hold=2), _frame(1, rp=1)]),
        (NORMAL, [P, 'irep 2 3', _frame(1, rp=1, hold=1), _frame(1, rp=1, hold=1), _frame(1, rp=1, hold=1),
                  _frame(1, rp=1, hold=1), _frame(1, rp=1, hold=1), _frame(1, rp=1, hold=1), _frame(3, rp=1, hold=1)]),
        (NORMAL, [P, 'irep 0 0', _frame(3, rp=1, hold=0x8000001)]),
        (NORMAL, [P, 'irep ff 1', _frame(3, rp=1, hold=0x80)]),
        # No touch key (every maker gives bit 15): the touch sets no pad bit; then bit 0, then bit 31
        (NORMAL, [P, 'itkey ffffffff', _frame(rt=1, tx=5, ty=6, tt=1), _frame(rt=1, tx=5, ty=6, tt=0), 'itkey 0',
                  _frame(rt=1, tx=5, ty=6, tt=1), 'itkey 1f', _frame(rt=1, tx=5, ty=6, tt=1)]),
        # The pointer's bound: inside, its edges, outside, an empty bound, NaN in it; the invalidation flag (8)
        (NORMAL, [P, _bound(10, 20, 100, 200), _frame(rt=1, tx=50, ty=60, tt=1)]),
        (NORMAL, [P, _bound(10, 20, 100, 200), _frame(rt=1, tx=10, ty=20, tt=1), _frame(rt=1, tx=100, ty=200, tt=1)]),
        (NORMAL, [P, _bound(10, 20, 100, 200), _frame(rt=1, tx=9, ty=60, tt=1), _frame(rt=1, tx=50, ty=201, tt=1),
                  _frame(rt=1, tx=101, ty=60, tt=1), _frame(rt=1, tx=50, ty=19, tt=1)]),
        (NORMAL, [P, _bound(100, 20, 10, 200), _frame(rt=1, tx=5, ty=6, tt=1)]),
        (NORMAL, [P, _bound(10, 200, 100, 20), _frame(rt=1, tx=5, ty=6, tt=1)]),
        (NORMAL, [P, _bound(float('nan'), 20, 100, 200), _frame(rt=1, tx=50, ty=60, tt=1)]),
        (NORMAL, [P, _bound(10, 20, 100, float('nan')), _frame(rt=1, tx=50, ty=60, tt=1)]),
        (NORMAL, [P, _frame(rt=1, tx=5, ty=6, tt=1), _bound(-3.4e38, -3.4e38, 3.4e38, 3.4e38, 8),
                  _frame(rt=1, tx=7, ty=8, tt=1), _bound(-3.4e38, -3.4e38, 3.4e38, 3.4e38, 8), _frame(rt=1, tt=0)]),
    ]
    # The stick directions: the eight sectors' middles and edges, the diagonals, the dead zone and the hold threshold
    # with and without a direction held before, a stick at 0 past zero thresholds, NaN, infinities and -0
    sticks = []
    for deg in [0, 22, 22.5, 23, 45, 67.5, 90, 112.5, 135, 157.5, 180, 202.5, 225, 247.5, 270, 292.5, 315, 337.5,
                359.9, 11.25, 191.25, 33.75, 300] + [22.5 + 45 * k + d for k in range(8) for d in (-0.4, 0.4)]:
        r = math.radians(deg)
        sticks.append(_stick(math.cos(r), math.sin(r), -math.sin(r) * 0.7, math.cos(r) * 0.7))
    sticks += [_stick(0.5, 0.5, -0.5, -0.5), _stick(-0.5, 0.5, 0.5, -0.5), _stick(0.2, 0.1), _stick(0.3, 0.1),
               _stick(0.3, 0.1, prev=1 << 0x17), _stick(0.3, 0.1, prev=1 << 0x18), _stick(0.3, 0.1, prev=1 << 0x14),
               _stick(0.25, 0), _stick(0.0, 0.0, hold=0.0, release=0.0), _stick(-0.0, -0.0, 0.0, -0.0, 0, 0.0, -0.0),
               _stick(float('nan'), 0.5), _stick(0.5, float('nan')), _stick(float('nan'), -0.5),
               _stick(-0.5, float('nan')), _stick(float('inf'), 0.5), _stick(float('inf'), float('inf')),
               _stick(-float('inf'), -float('inf')), _stick(0.5, -0.5), _stick(-0.5, -0.5), _stick(-0.7, 0.3),
               _stick(-0.3, 0.7), _stick(-0.3, -0.7), _stick(-0.7, -0.3), _stick(0.3, -0.7), _stick(0.7, -0.3),
               _stick(1.0, 0.0, hold=float('nan')), _stick(1.0, 0.0, release=float('nan')),
               _stick(1e-20, 1e-20, hold=0.0, release=0.0), _stick(1.0, 0.0, 0.0, 1.0, 0xFFFFFFFF)]
    cases += [(NORMAL, [P] + sticks[i:i + 8]) for i in range(0, len(sticks), 8)]
    ts = [0.0, -0.0, 1.0, 0.5, 1 / 128, 127 / 128, 0.99999994, 1e-45, 1e-38, float('nan'), 0.1, 0.3333333, 0.7071068]
    ts += [i / 128 + 1 / 256 for i in range(0, 128, 7)]
    cases += [(NORMAL, ['iatan %x' % _f(t) for t in ts])]
    # The game's input singleton's four wrappers in the controller's list (startup_game_input has the rest)
    cases += [(NORMAL, [P, 'ymake 2000', _frame(2, rp=1, hold=0x8001, sx=0x60, rt=1, tx=3, ty=4, tt=1)])]
    startup_run.run(c, 'startup_input_frame', cases, waive=INPUT_FRAME_WAIVE, functions=INPUT_FRAME_FUNCTIONS)


# nn::hid's pad reader, ported (src/game/sdk/pad_reader.h, docs/input.md "The pad read"): the HID layer's read
# (0x003E5F2C) is hooked and answers the same on both sides; the system's three bytes are written on the original's side
# and answered the same on ours.
PAD_READ_FUNCTIONS = [(0x003D5684, 0x34), (0x003D4CD4, 0x64), (0x003D55A8, 0xC), (0x003D3800, 0x104),
                      (0x003D5638, 0x18), (0x003CD750, 0x10), (0x003D4978, 0x4C), (0x003D4C40, 0x94),
                      (0x003E5C7C, 0xE4), (0x003E5B78, 0x104), (0x003E5D60, 0x1CC), (0x00102AA8, 0x10),
                      (0x0010939C, 0x10), (0x003D5650, 0x1C), (0x003D566C, 0x18), (0x003D49C4, 0x27C)]
PAD_READ_WAIVE = [
    # A mode above 2: its set-up (0x003D4CD4, the only caller 0x003D5684) gives 0; the clamp leaves the numbers, but the
    # stick is then made from registers' leftovers (ours takes 0 for both), so no case sets one.
    (0x003D4C70, 'held'), (0x003D49EC, 'held'), (0x003D4B58, 'held'),
    # The integer square roots' test of a value of 1 (0x003E5C7C, 0x003E5B78): the value is a length squared times
    # 0x4000, never 1.
    (0x003E5CDC, 'held'), (0x003E5C14, 'held'),
]


@test('startup_pad_read', sources=startup_run.SOURCES + ME)
def pad_read(c):
    """nn::hid's pad reader after the input task's prepare (tests/objects/startup_inputprep.py): its constructor
    (0x003D5684 over 0x003D55A8, the clamp's set-up 0x003D4CD4), the read each frame (0x003D3800: the system's byte at
    0x007258EB through 0x003D5638, the clamp's limits 0x003D4978, the HID layer's entries, the clamp 0x003D4C40 in each of
    its modes: the circle 0x003E5C7C, the cross 0x003E5B78 and the square 0x003E5D60, the first read, bit 13, the edges,
    the status cleared by 0x003D5650 after 0x00102AA8 and 0x0010939C) and the stick made from it (0x003D566C over
    0x003D49C4, its calibration over many frames); every block compared byte for byte after each step."""
    P = 'iprep 20000'
    import math
    cases = [
        # Nothing new from the HID layer, none, and more than one; the system's byte at 4 and not
        (NORMAL, [P, _frame(rp=0), _frame(rp=-1, hold=1), _frame(rp=2, hold=3, sx=0x50)]),
        (NORMAL, [P, _frame(rp=1, hold=1, sys=4), _frame(rp=1, hold=1, sys=3), _frame(rp=1, hold=1, sys=4)]),
        # The first read takes its own buttons as the last; bit 13 cleared; pressed and released after
        (NORMAL, [P, _frame(rp=1, hold=0x2001), _frame(rp=1, hold=0x2003), _frame(rp=1, hold=0x6002),
                  _frame(rp=1, hold=0), _frame(2, rp=1, hold=0xFFFFFFFF)]),
        # The status cleared when the second byte is set and the third is not
        (NORMAL, [P, _frame(rp=1, hold=5, sx=0x60, clr=1), _frame(rp=1, hold=5, sx=0x60, clr=0x101),
                  _frame(rp=1, hold=7, sx=0x60, clr=0x100), _frame(rp=1, hold=7, clr=0xFF), _frame(rp=1, hold=1, clr=0x80FF)]),
    ]
    # The circle (mode 0): along each axis and the diagonals, at the dead zone's edge, inside, past the maximum, and
    # where the integer square root's work wraps (lengths of 362 and more)
    def ring(lengths, degs):
        out = []
        for r in lengths:
            for d in degs:
                a = math.radians(d)
                out.append(_frame(rp=1, sx=int(round(r * math.cos(a))), sy=int(round(r * math.sin(a)))))
        return out
    lengths = [0, 1, 39, 40, 41, 45, 80, 101, 105, 106, 144, 145, 146, 154, 200, 361, 362, 363, 512, 724, 1000,
               20000, 32767]
    steps = ring(lengths, [0, 45, 90, 135, 180, 225, 270, 315, 30])
    steps += [_frame(rp=1, sx=-32768, sy=-32768), _frame(rp=1, sx=32767, sy=-32768), _frame(rp=1, sx=-32768, sy=0)]
    cases += [(NORMAL, [P] + steps[i:i + 24]) for i in range(0, len(steps), 24)]
    # The calibration: the stick pushed out slowly, held at the edge (the radius grows), let back, pushed out fast,
    # wobbling about the range, and held inside it
    out = [_frame(rp=1, sx=r) for r in range(40, 150, 6)] + [_frame(30, rp=1, sx=150)]
    back = [_frame(rp=1, sx=r) for r in range(150, 30, -9)]
    fast = [_frame(rp=1, sx=0), _frame(rp=1, sx=150), _frame(5, rp=1, sx=150), _frame(rp=1, sx=60)]
    wobble = [_frame(rp=1, sx=x, sy=y) for x, y in [(140, 0), (141, 5), (146, 0), (139, 3), (147, 1), (100, 100),
                                                     (-120, 90), (0, -146), (143, 0), (142, 0)]]
    cases += [(NORMAL, [P] + out + back), (NORMAL, [P] + fast + wobble), (NORMAL, [P] + wobble + out[:6] + back[:4])]
    # The clamp's limits (raised and lowered), and the other modes over the same points
    # (27 and 28 degrees: where the square's dead zone reaches past the circle of 40 by less than 10 squared)
    pts = ring([0, 20, 36, 37, 40, 60, 101, 109, 110, 145, 146, 200, 400, 1000], [0, 30, 45, 60, 90, 120, 135, 180,
                                                                                    210, 225, 270, 300, 315, 10, 27, 28])
    cases += [(NORMAL, [P, _clamp(mins=(0x10, 0, 5), maxs=(0x200, 0x92, -1)), _frame(rp=1, sx=0x60, sy=0x10)]),
              (NORMAL, [P, _clamp(mins=(0x27, 0x23, 0), maxs=(0x92, 0x7FFF, 0x100)), _frame(rp=1, sx=0x60, sy=0x10)]),
              (NORMAL, [P, _clamp(mins=(0x28, 0x24, 0x28), maxs=(0x91, 0x91, 0x91), mode=0), _frame(rp=1, sx=0x60)])]
    for mode in (1, 2):
        for i in range(0, len(pts), 28):
            cases.append((NORMAL, [P, _clamp(mode=mode)] + pts[i:i + 28]))
    cases += [(NORMAL, [P, _clamp(mode=2, maxs=(0x91, 0x91, 0x30))] + pts[:28])]
    # The calibration's other ways: a scale of 1 or less, a negative one, NaN; speeds either side of 1 and -1; a range
    # past the clamp's travel, and below it
    for kw in [dict(scale=1.0), dict(scale=-2.0), dict(scale=float('nan')), dict(speed=0.5), dict(speed=-0.5),
               dict(speed=-3.0), dict(speed=3.0), dict(speed=float('nan')), dict(radius=float('nan')),
               dict(rng=0x100), dict(rng=0x30), dict(rng=0x28), dict(last=200.0, change=-5.0),
               dict(last=50.0, change=40.0), dict(last=float('nan'), change=float('nan')),
               dict(speed=0.5, last=110.0), dict(speed=1.0, last=110.0), dict(speed=-1.0)]:
        cases.append((NORMAL, [P, _clamp(**kw), _frame(rp=1, sx=0x96), _frame(rp=1, sx=0x60), _frame(rp=1, sx=0x90),
                              _frame(rp=1, sx=0x30, sy=0x30), _frame(rp=1, sx=0)]))
    startup_run.run(c, 'startup_pad_read', cases, waive=PAD_READ_WAIVE, functions=PAD_READ_FUNCTIONS)


# The game's input singleton (src/game/app/game_input.h) and sead's controller wrappers (src/game/sead/controller_wrapper.h).
GAME_INPUT_FUNCTIONS = [(0x0057D214, 8), (0x0019AB64, 0x64), (0x0019AF4C, 0x100), (0x0019ABC8, 0x5C),
                        (0x0019ACC8, 0x88),
                        (0x003E40F4, 0xDC), (0x003E41D0, 0x9C), (0x0038F438, 0x18), (0x0049481C, 0x30),
                        (0x0049823C, 0x50), (0x0049828C, 4), (0x00498290, 0x4C), (0x004981A4, 0x90),
                        (0x004946A4, 0x178), (0x0048F3D8, 8), (0x0048F3E0, 0xC4), (0x00498234, 8),
                        (0x0048F4A4, 0x40)]
# What no case reaches, and why (callers from a scan of code.bin for branches and words naming each function).
WRAPPER_BITS = ('the wrappers\' base has 28 pad bits and the touch key at bit 15: 0x0049823C, its only maker, gives them '
                '(called only by 0x0049481C), and nothing else writes them')
GAME_INPUT_WAIVE = (
    # 0x0019AF4C: the input task's prepare (0x0048D288) always makes its one controller (with no room for it the
    # program faults first: INPUT_WAIVE at 0x0048D3B4), so the first controller is always there.
    [(0x0019AFB0, 'failed'), (0x0019AFB4, 'held'), (0x0019AFB8, 'failed')] +
    # 0x0019ABC8: one instance at a time; 0x0019AB64 sets the instance and its disposer together and only this
    # destructor clears them, so the disposer destroyed is always the one the global names.
    [(0x0019ABE4, 'held')] +
    # 0x00498290: every wrapper is registered when it is made (0x0019AF4C; registering with no controller faults), and
    # registering again only moves it, so a wrapper destroyed always follows a controller.
    [(0x004982A8, 'held')] +
    # 0x004946A4: the only controller is the CTR controller, whose slot +0x14 is 0x0057D214 (mov r0, #1), as is the base
    # Controller's (vtables 0x006F53C4 and 0x006F43E4, the only words naming 0x0057D214).
    [(0x004946DC, 'held')] +
    _w(WRAPPER_BITS, (0x004946FC, 'held'), (0x00494764, 'held'), (0x004947A8, 'held'), (0x0048F404, 'held'),
       (0x0048F414, 'held'), (0x0048F418, 'held'), (0x0048F420, 'held'), (0x0048F4B0, 'failed'),
       (0x0048F4B4, 'failed'), (0x0048F4B8, 'held')))


@test('startup_game_input', sources=startup_run.SOURCES + ME)
def game_input(c):
    """The game's input singleton (0x007124F0) after the input task's prepare (tests/objects/startup_inputprep.py): made
    (0x0019AB64, its constructor 0x0019AF4C with its four wrappers 0x0038F438 over 0x0049481C and 0x0049823C, registered
    with the first controller by 0x004981A4 with their repeats set by 0x0048F4A4, and its generator seeded from the system
    tick twice), its buffer (0x0019ACC8 with the settings 0x003E40F4 and their size 0x003E41D0), the wrappers worked out
    each frame (0x004946A4, and when disabled made idle through 0x0048F3D8 and 0x0048F3E0; idle counted through
    0x00498234), registered again, and the singleton destroyed (0x0019ABC8 with the wrappers' destructor 0x0049828C,
    0x00498290); every block compared byte for byte."""
    P, M = 'iprep 20000', 'ymake 2000'
    cases = [(NORMAL, [P, M]), (NORMAL, [P, M, M]), (NORMAL, [P, 'ymake 100']), (NORMAL, [P, 'ymake a80']),
             (NORMAL, [P, M, 'ybuf 3000']), (NORMAL, [P, M, 'ybuf 3000', 'ybuf 3000']), (NORMAL, [P, M, 'ybuf 1800']),
             (NORMAL, [P, M, 'ydel']), (NORMAL, [P, M, 'ybuf 3000', 'ydel', M]),
             # Each frame: held buttons renumbered (the touch key, bit 15, from the controller's), the sticks and the
             # pointer copied, the repeats of bits 16 to 23, the idle count
             (NORMAL, [P, M, _frame(3, rp=1, hold=0xFFFFFFFF, sx=0x9C, sy=-0x9C, rt=1, tx=319, ty=239,
                                    tt=1), _frame(25, rp=1, hold=0x0F000F00, sx=-0x50), _frame(4, rp=1)]),
             (NORMAL, [P, M, 'irep 3 2', _frame(1, rp=1, hold=0x8000), _frame(1, rt=1, tx=5, ty=6, tt=1),
                       _frame(1, rt=1, tt=0), _clamp(radius=float('nan')), _frame(2, rp=1, sy=0x60)]),
             # Disabled: made idle each frame; enabled again
             (NORMAL, [P, M, _frame(1, rp=1, hold=3, sx=0x60), 'yen 1 0', _frame(2, rp=1, hold=3, sx=0x60), 'yen 1 1',
                       _frame(1, rp=1, hold=1)]),
             # Registered again: out of the list and back at its end, with and without the repeats copied
             (NORMAL, [P, M, 'irep 9 4', 'yreg 0 0', 'yreg 2 1', _frame(2, rp=1, hold=0x10000)]),
             (NORMAL, [P, M, 'yreg 3 1', 'ydel']),
             # The settings' size (0x003E41D0) beyond what its one caller (0x0019ACC8) gives: +0x10 set (below 3, from
             # 3), each of `a` and `b`, +0x1C's two bits, the larger of the two sums either way and equal
             (NORMAL, [P, M, 'ybuf 3000', 'ysize 1 0 a 0 0 0', 'ysize 2 0 0 0 1 1', 'ysize 3 0 0 0 0 0',
                       'ysize ffffffff 3 ffff ffff 1 1', 'ysize 0 0 a 0 1 0', 'ysize 0 0 a 0 0 1', 'ysize 0 1 a 0 0 0',
                       'ysize 0 2 a 0 0 0', 'ysize 0 3 a 0 0 0', 'ysize 0 1 a 0 1 0', 'ysize 0 0 ffff ffff 1 1',
                       'ysize 0 3 ffff 0 0 0', 'ysize 0 fffffffc 7 3 0 0'])]
    startup_run.run(c, 'startup_game_input', cases, waive=GAME_INPUT_WAIVE, functions=GAME_INPUT_FUNCTIONS)


# The engine singleton's prepare (0x0014A6A4): the console's settings read (0x00297AD8, with sead's length-taking
# string copy 0x00689894).
ENGINE_PREPARE_FUNCTIONS = [(0x00297AD8, 328), (0x00689894, 148), (0x0014A6A4, 104), (0x0014A728, 232),
                            (0x0025D640, 156), (0x003AE8B8, 212), (0x0025D488, 92), (0x0034B2BC, 108),
                            (0x0049BD40, 12), (0x0034B278, 20), (0x0049BE9C, 16), (0x0025D5C8, 92), (0x0025D624, 28),
                            (0x0025D598, 44), (0x001E2664, 104), (0x001E2720, 88),
                            (0x0010A7BC, 196), (0x0010A884, 80), (0x0010A8D4, 100), (0x001080D4, 180),
                            (0x0049F688, 84),
                            # the threads' teardown and GameCoin's work (ALBW-161)
                            (0x0049C008, 332), (0x003AEAAC, 44), (0x0048C0C0, 44), (0x0048C144, 72), (0x006766E8, 12), (0x00676724, 12),
                            (0x0025D6E4, 128), (0x003AEAD8, 40), (0x0034B33C, 4), (0x001E26CC, 84), (0x0058080C, 56),
                            (0x002DF504, 192), (0x002DF44C, 184), (0x0048C320, 88), (0x0034B1DC, 124), (0x0034B28C, 48),
                            (0x0034B258, 16), (0x0034B268, 16), (0x0010C180, 56), (0x0049BC44, 44), (0x0049BE50, 76)]
THREAD_GONE = ('a game thread is destroyed here only through 0x0025D6E4, which has already waited for it to end '
               '(quitAndWaitDone or 0x0049BE50 leave the state 4 and the OS thread waited for): the waits for a '
               'running or quitting thread, and a second wait, are never needed')
ENGINE_PREPARE_WAIVE = (
    # 0x00689894: its callers here give the length 2 for "US" and -1 for the language names, all shorter than the
    # 32-byte buffer and than sead's 0x40000-character limit.
    [(0x006898DC, 'failed'), (0x006898E0, 'run'), (0x006898E8, 'failed'), (0x006898EC, 'run'), (0x006898F8, 'held')] +
    # 0x0014A6A4: one root heap (HeapMgr::initialize, 0x0010D8FC and 0x0010D978, pushes one; nothing in the start-up pushes
    # a second), so the buffer goes in the first.
    [(0x0014A6D8, 'failed'), (0x0014A6DC, 'held')] +
    # 0x0014A728: the root task always has a heap (the scene makes it for the task before its prepare), so the current heap
    # is always set and put back; and the task's heap has room for each thread object (with none, the original stores
    # through null at 0x0014A778, 0x0014A7AC or 0x0014A7E0, where ours stops too; a heap too small for a thread's stack
    # is sead::Thread's own path, outside this story).
    [(0x0014A740, 'held'), (0x0014A744, 'held'), (0x0014A768, 'failed'), (0x0014A76C, 'failed'), (0x0014A7A0,
     'failed'), (0x0014A7A4, 'failed'), (0x0014A7D4, 'failed'), (0x0014A7D8, 'failed'), (0x0014A7FC, 'held'),
     (0x0014A80C, 'run')] +
    # 0x0049BE9C: its three callers are thread constructors (0x0025EE2C, 0x003AE97C, 0x003AEA7C), where the state (+0x78) is
    # still 0.
    [(0x0049BEA4, 'failed')] +
    # 0x0025D598: called only from a thread's work, which runs only once the thread has started; and calc (0x0025D5C8) ends a
    # thread asked to quit before its work, so the quit is seen here only if another core sets it during the work.
    [(0x0025D5A0, 'held'), (0x0025D5AC, 'held'), (0x0025D5C0, 'run')] +
    # 0x001E2664: nothing can signal the event between its clear under the lock and the try that follows, on one core.
    [(0x001E26B8, 'held'), (0x001E26C8, 'run')] +
    # 0x001E2720: a node at the list's offset (an element at address 0) never comes.
    [(0x001E2754, 'held')] +
    # nn::os::LightEvent: the exclusive store's retries and the race checks after a failed compare happen only when
    # another core writes the word between the load and the store; the state is only -2 to 1; and a manual-clear event
    # waited for unsignaled (0x0010A7F8) needs a second thread to signal it, which no event here has (all are
    # automatic-clear).
    [(0x0010A7D4, 'held'), (0x0010A7EC, 'held'), (0x0010A7F8, 'run'), (0x0010A7FC, 'run'), (0x0010A800, 'run'),
     (0x0010A804, 'run'), (0x0010A808, 'run'), (0x0010A80C, 'run'), (0x0010A810, 'run'), (0x0010A814, 'run'),
     (0x0010A818, 'run'), (0x0010A81C, 'run'), (0x0010A834, 'held'), (0x0010A840, 'held'), (0x0010A848, 'run'),
     (0x0010A850, 'failed'), (0x0010A8B0, 'held'), (0x0010A904, 'held'), (0x0010A928, 'held'), (0x0010811C,
     'held'), (0x0010815C, 'held')] +
    # 0x0049C008: the thread manager exists throughout (made before the threads, never destroyed here), and a game
    # thread is never its main thread; sead::Thread's constructor (0x0049BEAC) always puts the thread in the manager's
    # list and makes its OS thread object, with a handle once started.
    [(0x0049C02C, 'held'), (0x0049C038, 'held'), (0x0049C04C, 'held'), (0x0049C0EC, 'held'), (0x0049C100, 'held')] +
    _w(THREAD_GONE, (0x0049C06C, 'held'), (0x0049C074, 'failed'), (0x0049C078, 'held'),
       *[(a, 'run') for a in range(0x0049C080, 0x0049C0D8, 4)], (0x0049C114, 'failed'), (0x0049C118, 'run'),
       (0x0049C11C, 'run'), (0x0010C190, 'held'), (0x0010C194, 'failed'),
       *[(a, 'run') for a in range(0x0010C198, 0x0010C1B4, 4)]) +
    # 0x0049BE50: called here only by 0x0025D6E4 for a thread that has ended (state 3): the state is never 0 or 4, and
    # waiting for an ended thread's handle does not fail (a failure would stop the console at 0x0010A98C).
    [(0x0049BE60, 'failed'), (0x0049BE64, 'failed'), (0x0049BE68, 'failed'), (0x0049BE6C, 'held'),
     (0x0049BE80, 'held')] +
    # 0x0048C0C0 and 0x0048C144: a thread's queue always has its buffer (sead::Thread's constructor makes it), and
    # 0x0048C0C0 has given it back by the time 0x0048C144 runs.
    [(0x0048C0D8, 'held'), (0x0048C15C, 'failed'), (0x0048C160, 'run'), (0x0048C164, 'run'), (0x0048C168, 'run')] +
    # 0x0025D6E4: the prepare (0x0014A728) starts each thread right after making it.
    [(0x0025D704, 'held')] +
    # 0x0058080C: only BackgroundLoad parks (0x0025D598's one caller, 0x003AE7BC, is in its work), so the list at
    # 0x007125B0 holds one thread at most and a search never goes past it.
    [(0x00580838, 'held')] +
    # 0x002DF504 and 0x002DF44C, the array of busy threads: four places and three threads, so the array is never full
    # and never holds a second pair; the first loop checks count & 1 places, so it never goes round; and a place found
    # is never negative.
    [(0x002DF548, 'held'), (0x002DF498, 'held'), (0x002DF580, 'failed'), (0x002DF58C, 'held'), (0x002DF5BC, 'held'), (0x002DF4D0, 'held'),
     (0x002DF4FC, 'held')] +
    # 0x0048C320: its caller here (0x002DF4DC) passes a place found in the array and 1.
    [(0x0048C324, 'failed'), (0x0048C328, 'held'), (0x0048C344, 'held')] +
    # 0x0049F688: a node in a list always has both links (the list is a ring through its head).
    [(0x0049F6A8, 'failed'), (0x0049F6AC, 'failed'), (0x0049F6B8, 'failed'), (0x0049F6BC, 'failed')])


@test('startup_engine_prepare', sources=startup_run.SOURCES + ME)
def engine_prepare(c):
    """The engine singleton's prepare (tests/objects/startup_boot.py): the console's settings read into the singleton
    (0x00297AD8) with nn::cfg's seven reads answered the same on both sides and compared in order: every language the
    function tests and others around them, both answers of each flag (the library's wrappers give only 0 and 1), bytes
    of every value in the address and name.
    Every byte written compared."""
    cases = [(NORMAL, ['bsing 20000'] + ['bcfg %s' % a for a in group]) for group in (
        ('1 1 31 1 0 0', '1 2 31 0 1 10', '1 5 31 1 1 20'),
        ('0 0 0 0 0 0', '2 3 ff 1 0 40', '1 4 ff 0 0 80', '6 6 1 1 1 c0'),
        ('1 ff 31 1 1 ff', '1 2 31 1 0 7', '1 1 31 1 0 5'),
        ('1 5 31 1 1 20', '1 2 31 1 1 20'))]
    P = ['iprep 20000', 'ktask r 40000', 'bsing 20000', 'bprep 5 6 1 1 31 1 0 0']
    cases += [(NORMAL, P),
              (NORMAL, P + ['bwake']),
              (NORMAL, P + ['bwake', 'bresume 0', 'bwake']),
              (NORMAL, P + ['bresume 1']),
              (NORMAL, P + ['bquit 0', 'bwake', 'bresume 0']),
              (NORMAL, P + ['bwake', 'bresume 0', 'bquit 0', 'bwake', 'bsend 0 5', 'bsend 0 6']),
              # GameCoin's work (Save told to quit first: its own work is ALBW-162's), resumed and run again
              (NORMAL, P + ['bquit 1', 'bcoin 0 7 0 6', 'bsleep 100000', 'bresume 2', 'bsleep 100000']),
              (NORMAL, P + ['bquit 1', 'bcoin 11464 7 0 6', 'bspend 1', 'bsleep 100000', 'bspend 3',
                            'bcoin 0 5 c8a11465 0', 'bresume 2', 'bsleep 100000', 'bask', 'bcoin 80000000 9 0 0',
                            'bresume 2', 'bsleep 100000']),
              # the destructors: GameCoin waiting to be resumed, BackgroundLoad and Save after they ended
              (NORMAL, P + ['bquit 1', 'bcoin 0 1 0 0', 'bsleep 100000', 'bresume 2', 'btdel 2']),
              (NORMAL, P + ['bwake', 'bresume 0', 'bquit 0', 'bwake', 'btdel 0', 'bquit 1', 'bsleep 100000', 'btdel 1']),
              # BackgroundLoad's deleting destructor (never called by the game; preserved)
              (NORMAL, P + ['bwake', 'bresume 0', 'bquit 0', 'bwake', 'btfree']),
              # unparking, and the busy array
              (NORMAL, P + ['bunpark 0', 'bunpark 0', 'bbusy 2 1', 'bbusy 2 1', 'bbusy 0 1', 'bbusy 1 1', 'bbusy 2 0',
                            'bbusy 2 0', 'bbusy 0 0', 'bbusy 1 0']),
              # each place a search can find its thread: the odd one first, then each of a pair; and not found
              (NORMAL, P + ['bwake', 'bunpark 1', 'bbusy 2 0', 'bbusy 0 1', 'bbusy 1 0', 'bbusy 1 1', 'bbusy 0 1',
                            'bbusy 1 1', 'bbusy 2 1', 'bbusy 1 0', 'bbusy 1 1', 'bbusy 1 0', 'bbusy 2 0', 'bbusy 0 0']),
              # the light event alone: each step from each state it can be in without a second thread
              (NORMAL, ['bev a t s s t s w c s c t', 'bev m t c s s t w c c s t', 'bev a s m c s c'])]
    startup_run.run(c, 'startup_engine_prepare', cases, waive=ENGINE_PREPARE_WAIVE,
                    functions=ENGINE_PREPARE_FUNCTIONS)


# The Save thread's work (src/game/app/save_thread.cpp, docs/saves.md): its states, requests and helpers.
SAVE_THREAD_FUNCTIONS = [(0x0025C280, 172), (0x0025C32C, 312), (0x0025C464, 88), (0x0025C4BC, 320), (0x0025C5FC, 816),
                         (0x0025C92C, 160), (0x0025C9CC, 1340), (0x0025CF08, 1056), (0x0025D328, 88), (0x0025D380, 88),
                         (0x0025D3D8, 88), (0x0025D430, 88), (0x006522F4, 816), (0x0029386C, 312), (0x00256810, 96),
                         (0x001DF478, 332), (0x004A143C, 224), (0x00111A64, 60), (0x001164F4, 64)]
SAVE_DATA_WORDS = ('words of data in the code: the work\'s jump table, and the format strings "%s/%s" and '
                   '"%s/Save_%d.bin" that the states point at with adr (no load names them, so they read as code)')
SAVE_ASCII = ('the paths are ASCII (formatted from "data:", "SaveCommon.bin" and "Save_%d.bin"), so the C library\'s '
              'mbrtowc converts every byte and the loop ends at the terminator')
SAVE_HANDLE = ('the inlined closes test the handle: a failed open leaves it as it was (0, cleared by the last close or '
               'never set), a file read or written was opened, and a close clears it, so a second test finds 0')
SAVE_FAILED = ('reached only with a failure (bit 31 set): the test of bit 31 before 0x0010AC24 always passes')
SAVE_FATAL = 'after nn::err\'s fatal error (0x0010AC24), which shows the error screen and never returns'
SAVE_THREAD_WAIVE = (
    # 0x0025C280: +0xB0 is only ever 0 to 6 (stored by the constructor 0x0025D488, the requests and the states, the last
    # at 0x0025D088 and 0x00652400); and the tail call at 0x0025C2E8 (0x00152218, with a StreetPass object
    # at 0x00709EC0) needs the scene's prepare: startup_first_scene_whole.
    [(0x0025C290, 'failed'), (0x0025C2E0, 'failed'), (0x0025C2E4, 'run'), (0x0025C2E8, 'run')] +
    _w(SAVE_DATA_WORDS, *_runs(0x0025C29C, 0x0025C2B0), *_runs(0x0025C458, 0x0025C45C), *_runs(0x0025C904, 0x0025C910),
       *_runs(0x0025C920, 0x0025C924), *_runs(0x0025CD90, 0x0025CD94), *_runs(0x0025CD9C, 0x0025CDA8),
       *_runs(0x0025D300, 0x0025D304), *_runs(0x0025D314, 0x0025D320)) +
    _w(SAVE_ASCII, *[(a, 'failed') for a in (0x0025CAB8, 0x0025CABC, 0x0025CAC0, 0x0025CC94, 0x0025CC98, 0x0025CC9C,
                                             0x0025D004, 0x0025D008, 0x0025D00C, 0x0025D118, 0x0025D11C, 0x0025D120,
                                             0x0025D1AC, 0x0025D1B0, 0x0025D1B4, 0x0065237C, 0x00652380, 0x00652384,
                                             0x00652494, 0x00652498, 0x0065249C, 0x00652520, 0x00652524, 0x00652528)]) +
    _w(SAVE_HANDLE, (0x0025CB04, 'failed'), *_runs(0x0025CB08, 0x0025CB24), (0x0025CB6C, 'held'), (0x0025CB88, 'held'),
       (0x0025CBDC, 'failed'), *_runs(0x0025CBE0, 0x0025CBEC), (0x0025CCE0, 'failed'), *_runs(0x0025CCE4, 0x0025CCF0),
       (0x0025CD2C, 'held'), (0x0025CD68, 'failed'), *_runs(0x0025CD6C, 0x0025CD78), (0x0025CEB0, 'failed'),
       *_runs(0x0025CEB4, 0x0025CEBC), (0x0025CEE8, 'failed'), *_runs(0x0025CEEC, 0x0025CEF8), (0x0025D274, 'failed'),
       *_runs(0x0025D278, 0x0025D290), (0x006525E8, 'failed'), *_runs(0x006525EC, 0x0065260C)) +
    _w(SAVE_FAILED, (0x0025C598, 'held'), (0x0025C5B8, 'failed'), (0x0025C990, 'failed')) +
    _w(SAVE_FATAL, *_runs(0x0025C5A4, 0x0025C5AC)) +
    # 0x0025C4BC: 0x0025C5BC is reached with a failed format's result (or after a fatal error, which never returns), so
    # it is never 0 or more there.
    [(0x0025C5C8, 'held')] +
    # 0x0029386C: the count of ids made starts at 1, so the search always looks at one.
    [(0x002938B0, 'held')] +
    # 0x004A143C: the save data's constructor (0x004C4268) builds the table before any work of Save's, and every size
    # passed here is 0x1FC, 0x5FC or 0xDFC: never 0, never odd, never 1.
    [(0x004A144C, 'failed'), *_runs(0x004A1450, 0x004A1498), (0x004A14A8, 'held'), (0x004A14B4, 'failed'),
     *_runs(0x004A14B8, 0x004A14C8), (0x004A14D0, 'held')] +
    # 0x001164F4: every clear here is of 4 bytes or more at a word-aligned address (parts of the slots, whose offsets in
    # the save data are multiples of 4, and of the common part).
    [(0x001164FC, 'held'), (0x00116510, 'held'), (0x00116518, 'failed'), *_runs(0x00116520, 0x00116530)])
_COMMON, _S0, _S1, _S2 = 'data:/SaveCommon.bin', 'data:/Save_0.bin', 'data:/Save_1.bin', 'data:/Save_2.bin'
_NF, _EX, _MEDIA = 'c8804478', 'c82044be', 'c8a044f0'


@test('startup_save_thread', sources=startup_run.SOURCES + ME)
def save_thread(c):
    """The Save thread's work (0x0025C280) on both sides (tests/objects/startup_boot.py), its file calls answered by
    the tests' archive (tests/objects/save_fs_script.py) and compared in order with their arguments: the mount with
    every failure it tells apart, the format, the load of a missing, damaged or good save (each check failing in
    turn), the new save with each answer to its creates, the writes of a slot for every set of parts and of the common
    file, the commit tolerated or fatal, and the requests while idle and busy. The save data from +0x9B8 and the random
    state compared whole after each step, and every byte written to the threads."""
    P = ['iprep 20000', 'ktask r 40000', 'bsing 20000', 'bprep 5 6 1 1 31 1 0 0', 'bsfill']
    R = P + ['bsleep 100000']   # Save run once, waiting to be asked
    # mounted, nothing to load: a new save made; its dirty words cleared, so a load's own bit 3 shows
    NEW = R + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12]
    # slot 0 current and the index kept in the common file (the fill left both other)
    LOAD = NEW + ['bsv 3', 'bsleep 100000', 'bsput 9bc 0 0 0 0', 'bsput 9c4 0']
    cases = [
        # the requests: before Save first runs (not waiting), then busy, then each in turn
        (NORMAL, P + ['bsv 2', 'bsv 3', 'bsleep 100000', 'bsv 6', 'bsv 1']),
        (NORMAL, NEW),
        (NORMAL, LOAD + ['bsv 6', 'bsleep 100000', 'bsv 3', 'bsleep 100000']),
        # the mount: not formatted, a bad format (the second mount failing too), the third range, and each fatal end
        (NORMAL, R + ['bfs m c8a04554', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a0456e c8a04570', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a04587', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a04554', 'bfs f c8a044f0', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a044f0', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a0458f', 'bfs f d8e007f7', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m ' + _NF, 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m d8e007f7', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs m c8a04553', 'bsv 2', 'bsleep 100000']),
        # the format asked for: failing once, then the mount and the rest
        (NORMAL, R + ['bfs f ' + _MEDIA, 'bsv 1', 'bsleep 100000']),
        # the load: the common file failing to open or read, its CRC or version wrong, longer than 0x200
        (NORMAL, NEW + ['bfs p ' + _NF, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfs r ' + _MEDIA, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfpoke %s 10 ff' % _COMMON, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfpoke %s 0 5' % _COMMON, 'bfcrc %s 0 1fc' % _COMMON, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfpoke %s 20f 1 2 3' % _COMMON, 'bfpoke %s 200 9 a b c d e f' % _COMMON, 'bsv 3',
                        'bsleep 100000']),
        # a slot failing to open, read short, failing its read, its first part damaged; the second and third repaired
        (NORMAL, NEW + ['bfs p 0 ' + _NF, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfs p 0 0 0 ' + _NF, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bftrunc %s 1000' % _S1, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfs r 0 ' + _MEDIA, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfpoke %s 100 ff' % _S0, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfpoke %s f00 ff' % _S0, 'bfpoke %s 1450 ff' % _S2, 'bfpoke %s 1500 7' % _S1, 'bsv 3',
                        'bsleep 100000']),
        # the new save over files already there (each deleted and made again), a delete failing, the third range
        # (format asked, nothing written), not found taken as made, another failure, the stream failing
        (NORMAL, NEW + ['bfpoke %s 10 ff' % _COMMON, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfs d ' + _NF, 'bfpoke %s 10 ff' % _COMMON, 'bsv 3', 'bsleep 100000']),
        (NORMAL, NEW + ['bfs d 0 ' + _MEDIA, 'bfpoke %s 10 ff' % _COMMON, 'bsv 3', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c8a04586', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c8a04587 0 c8a0458f', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n %s c8a04590 c8a04585 %s' % (_NF, _NF), 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n d8e007f7 c82044b3 c82044c8', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c82044b4 c82044c7', 'bfs o %s 0 %s' % (_MEDIA, _MEDIA), 'bsv 2', 'bsleep 100000']),
        # the commit: tolerated (the state kept; resumed, it runs again), or fatal
        (NORMAL, R + ['bfs c ' + _NF, 'bsv 2', 'bsleep 100000', 'bresume 1', 'bsleep 100000']),
        (NORMAL, R + ['bfs c c8804464 c88044b3', 'bsv 2', 'bsleep 100000', 'bresume 1', 'bsleep 100000',
                      'bresume 1', 'bsleep 100000']),
        (NORMAL, R + ['bfs c ' + _MEDIA, 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs c c88044b4', 'bsv 2', 'bsleep 100000']),
        # the common file written: when it opens and when it does not
        (NORMAL, LOAD + ['bsput 4bd8 1 2 3', 'bsv 6', 'bsleep 100000']),
        (NORMAL, LOAD + ['bfs o ' + _NF, 'bsv 6', 'bsleep 100000']),
    ]
    # a slot written for each set of parts, from each slot and with the slot's index kept out of the common file
    for bits in range(8):
        cases.append((NORMAL, LOAD + ['bsput 4dd8 %x' % bits, 'bsput 9cc 1 2 3', 'bsput 1e00 4 5', 'bsput 2000 6',
                                      'bsv 5', 'bsleep 100000']))
    cases += [
        (NORMAL, LOAD + ['bsput 9bc 2', 'bsput 4de0 5', 'bsv 5', 'bsleep 100000', 'bsput 9c4 1', 'bsput 4de0 3',
                         'bsv 5', 'bsleep 100000']),
        # the slot's file not opening: made by 0x006522F4 and opened again; that open failing too; the make asking
        # for a format
        (NORMAL, LOAD + ['bsput 4dd8 7', 'bfs o ' + _NF, 'bsv 5', 'bsleep 100000']),
        (NORMAL, LOAD + ['bsput 4dd8 6', 'bfs o %s 0 %s' % (_NF, _NF), 'bsv 5', 'bsleep 100000']),
        (NORMAL, LOAD + ['bsput 4dd8 1', 'bfs o ' + _NF, 'bfs n c8a04588', 'bsv 5', 'bsleep 100000']),
        # flushes and writes failing (their results are not looked at); the common file not opening after the slot
        (NORMAL, LOAD + ['bsput 4dd8 5', 'bfs w ' + _MEDIA, 'bfs s ' + _MEDIA, 'bfs l ' + _MEDIA, 'bsv 5',
                         'bsleep 100000']),
        (NORMAL, LOAD + ['bsput 4dd8 2', 'bfs o 0 ' + _NF, 'bsv 5', 'bsleep 100000']),
        # each request before Save first runs (not waiting): it only sets the state
        (NORMAL, P + ['bsv 1', 'bsv 2', 'bsv 5', 'bsleep 100000']),
        (NORMAL, P + ['bsv 3', 'bsleep 100000']),
        (NORMAL, P + ['bsput 9bc 0 0 0 0', 'bsv 5', 'bsleep 100000']),
        (NORMAL, P + ['bsv 6', 'bsleep 100000']),
        # the mount, the commit and the creates failing outside the ranges they test
        (NORMAL, R + ['bfs m c8a04590', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs c d8e007f7', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs c c8804463', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c8804463 d8e007f7 c8804463 c8a04590', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c8a04590', 'bsv 2', 'bsleep 100000']),
        (NORMAL, R + ['bfs n c82044c8', 'bsv 2', 'bsleep 100000']),
        # the new save's ids: the generator set to draw 0xDEAD twice (the first kept, the slot's own drawn again by
        # 0x001DF478; the second skipped) and then one id twice (skipped)
        (NORMAL, R + ['brand 17a4 4a03 13e400 12345678', 'bsv 2', 'bsleep 100000']),
        # and 0xDEAD drawn second, after another id: skipped for itself, not as a repeat
        (NORMAL, R + ['brand 13579 889d 1 2468ace0', 'bsv 2', 'bsleep 100000']),
        # a handle with a write not flushed, which no state leaves: a slot's parts are flushed before the close
        (NORMAL, LOAD + ['bsput 4dd8 1', 'bfs b 1', 'bsv 5', 'bsleep 100000'], None),
    ]
    # and each close that finds one panics: the load's (after a failed read, the common file, a slot), the new save's (the
    # common file, a slot), a slot's write and the common file's after it, and the common file's alone
    cases += [(NORMAL, ops + ['bsleep 100000'], 'fault@' + at) for ops, at in (
        (NEW + ['bfs b 1', 'bfs r ' + _MEDIA, 'bsv 3'], '25cb18'), (NEW + ['bfs b 1', 'bsv 3'], '25cb94'),
        (NEW + ['bfs b 0 1', 'bsv 3'], '25cd38'), (R + ['bfs b 1', 'bsv 2'], '25d258'), (R + ['bfs b 0 1', 'bsv 2'], '6525cc'),
        (LOAD + ['bsput 4dd8 7', 'bfs b 1', 'bsv 5'], '25c7e0'), (LOAD + ['bsput 4dd8 7', 'bfs b 0 1', 'bsv 5'], '25c880'),
        (LOAD + ['bfs b 1', 'bsv 6'], '25c42c'))]
    startup_run.run(c, 'startup_save_thread', cases, waive=SAVE_THREAD_WAIVE, functions=SAVE_THREAD_FUNCTIONS)


SAVE_OPEN_FUNCTIONS = [(0x004C36DC, 188), (0x004C4110, 0x24), (0x004C4160, 184), (0x0029383C, 44)]


@test('startup_save_open', sources=startup_run.SOURCES + ME)
def save_open(c):
    """The save data opened by the first scene (0x004C36DC) and its status step (0x004C4110) on both sides, with Save at
    work behind them as in 'startup_save_thread': an archive made as the game makes it and each way it can be another's or
    fail to say; then each start to its end, one step and one sleep at a time, with a good save, none, an archive not
    formatted and each file damaged; the data opened again; and each status set by hand, those no start reaches (4, 7, 8,
    10) included, the asks refused while Save is busy too. The saves are the ones the new save makes, changed by the ops."""
    P = ['iprep 20000', 'ktask r 40000', 'bsing 20000', 'bprep 5 6 1 1 31 1 0 0', 'bsfill']
    R = P + ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000']   # as the start leaves it: no status, slot 0
    MADE = R + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12, 'bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0']   # with saves
    GO = ['bsopen 0'] + ['bsstep', 'bsleep 100000'] * 4
    cases = [(NORMAL, MADE + GO), (NORMAL, R + GO), (NORMAL, R + ['bfs m c8a04554'] + GO)]
    # the description: a failure, or not the game's own format
    cases += [(NORMAL, MADE + [o] + GO) for o in ('bfs i ' + _NF, 'bfinfo 3 1 1', 'bfinfo 4 2 1', 'bfinfo 4 1 0')]
    # damaged: each file's first part, a slot's second, a file missing or short
    cases += [(NORMAL, MADE + [o] + GO) for o in (
        'bfpoke %s 10 ff' % _COMMON, 'bfpoke %s 100 ff' % _S0, 'bfpoke %s 100 ff' % _S1, 'bfpoke %s f00 ff' % _S2,
        'bfs p ' + _NF, 'bfs p 0 ' + _NF, 'bftrunc %s 1000' % _S1)]
    # opened again: idle with the saves read before or not, and at work; and with no thread
    AGAIN = MADE + GO + ['bsput 1fcc 0', 'bsput 35d0 0', 'bsput 4bd4 0']
    cases += [(NORMAL, AGAIN + ['bsput 9b8 1 1 %s' % b, 'bsput 9c0 %s' % st, 'bsopen 0', 'bsstep', 'bsleep 100000', 'bsstep'])
              for b, st in (('0', '1'), ('1', '1'), ('1', '0'), ('1', '5'))]
    # each status by hand, then the answer taken; the asks refused while Save is busy
    for st in range(13):
        cases.append((NORMAL, MADE + GO + ['bsput 4dd8 f', 'bsput 4de0 f', 'bsput 9c4 1', 'bsput 9c0 %x' % st, 'bsstep',
                                           'bsleep 100000', 'bsstep', 'bsstep']))
    cases += [(NORMAL, MADE + GO + ['bsv 6', 'bsput 9c0 %x' % st, 'bsstep', 'bsleep 100000', 'bsput 9c0 %x' % st, 'bsstep'])
              for st in (2, 3, 4, 7, 8)]
    cases += [(NORMAL, MADE + GO + ['bsput 9bc %d' % i, 'bsput 4dd8 ff 0 0 0 fe 0 0 0 fd', 'bsput 9c0 a', 'bsstep']) for i in (1, 2)]
    cases += [(NORMAL, MADE + ['bsopen 1', 'bsput 9c0 %x' % st, 'bsstep'], stop)
              for st, stop in ((2, 'fault@25d3e0'), (3, 'fault@25d330'), (4, 'fault@25d438'), (7, 'fault@25d388'),
                               (8, 'fault@25c46c'))]
    startup_run.run(c, 'startup_save_open', cases, functions=SAVE_OPEN_FUNCTIONS)


# The save data singleton (src/game/app/save_data.h), the CRC table and sead::Random's four-word seeding.
SAVE_FUNCTIONS = [(0x004C3914, 104), (0x004C3DC0, 52), (0x004C4268, 252), (0x00293C24, 76), (0x004E9534, 80),
                  (0x00320B3C, 56), (0x004A13D4, 104), (0x0049BB88, 68)]
SAVE_WAIVE = (
    # 0x004C3DC0: one instance at a time; 0x004C3914 sets the instance and its disposer together and only this
    # destructor clears them, so the disposer destroyed is always the one the global names.
    [(0x004C3DD4, 'held')])


@test('startup_save_data', sources=startup_run.SOURCES + ME)
def save_data(c):
    """The save data singleton (0x004C3914, 0x004C4268 with its slots and entries, the CRC table 0x004A13D4 and the
    global random generator's seeding 0x0049BB88) on both sides (tests/objects/startup_boot.py): made in heaps around
    its size, made again, destroyed and made anew; the seeding alone with all four words 0 and with each one set.
    Every block written is compared byte for byte, with the singleton's words, the table and its flag."""
    cases = ([(NORMAL, ['bsave %x' % n]) for n in (0x10, 0x4D00, 0x4DC0, 0x4E00, 0x4E40, 0x5000, 0x8000)] + [
        (NORMAL, ['bsave 8000', 'bsagain']),
        (NORMAL, ['bsave 8000', 'bsdel']),
        (NORMAL, ['bsdel']),
        (NORMAL, ['bsave 8000', 'bsdel', 'bsave 8000']),
        (NORMAL, ['bsave 8000', 'bsave 8000']),
        (NORMAL, ['brand 0 0 0 0', 'brand 1 0 0 0', 'brand 0 1 0 0', 'brand 0 0 1 0', 'brand 0 0 0 1',
                  'brand ffffffff ffffffff ffffffff ffffffff'])])
    startup_run.run(c, 'startup_save_data', cases, waive=SAVE_WAIVE, functions=SAVE_FUNCTIONS)


BOOT_FUNCTIONS = [(0x0014A834, 100), (0x0014A898, 232), (0x0014A9B4, 20), (0x0014AE80, 352), (0x001E06D0, 1060),
                  (0x001E1228, 720), (0x00297C44, 484), (0x00489CE0, 36), (0x0048B814, 164), (0x0048B994, 60),
                  (0x0048BAB8, 60), (0x0048BB48, 372), (0x0048BD40, 156), (0x0048BFBC, 56), (0x004929B8, 56),
                  (0x00493250, 316), (0x0049338C, 56), (0x0049B570, 552), (0x0049F76C, 0x30), (0x00688938, 88),
                  (0x00688A00, 88), (0x0068950C, 4), (0x00689650, 108), (0x0068B380, 88), (0x00691568, 388),
                  (0x00691BD0, 24)]
# What no case reaches, and why. Callers were counted by a scan of code.bin for branches and words naming each
# function: 0x0048BB48 has one (0x001E13F0, in 0x001E1228, which always gives it a buffer), 0x0049B570 one (0x0048BBA8,
# in the branch that has no buffer), 0x0048B814 two (0x0048BA98, 0x0048BC74), 0x00493250 one (0x001E1334), 0x0048BD40
# one (0x0014AFBC), 0x0049F76C one (a branch at 0x0014A9C0), 0x0048BFBC, 0x0049338C and 0x0068950C only as words in
# vtables (0x006F50C8, 0x006F6704, 0x006F6F0C).
BOOT_LITERAL = 'words of a jump table or literal pool, not code'
BOOT_GUARD = 'the guard of a run-time static: it answers 0 only when another thread finished the set-up (one thread)'
BOOT_CAP = ('a text past 0x40000 characters reads as empty (every scan is capped there): this one is a literal of the '
            'binary, or has been found to hold a dot, so its length is below the cap')
BOOT_TAIL = ('the text from the dot: the dot lies inside the text (found by the scan that came first), so neither '
             'tail is cut off')
BOOT_COMPARE = ('0x00691568 compares as many characters as the needle has, and the haystack has at least as many past '
                'the position tried: neither text ends before the compare does')
BOOT_FRESH = ('the second listener (0x0048BD40) is made by the constructor 0x0014AE80, so it is never registered and '
              'has no list yet')
BOOT_VTABLE = ('a function named only by a vtable word: nothing here makes the object it belongs to (preserved; the '
               'vtable is not ported)')
BOOT_NO_BUFFER = ('0x0048BB48 is called only by 0x001E13F0, which always passes the resource it made on its stack: the '
                  'branch with none, and the factory chosen by the file name, never run')
BOOT_DELEGATE = ('the two delegates are non-virtual members of the singleton with an object: the null object and the '
                 'virtual member forms never occur')
BOOT_EXISTS = ('the check that the file exists answers true only through 0x0048C590 (the file device, not ported: it '
               'stops the program); the other answers are all tested')
BOOT_CAPACITY = ('a string\'s room is never 0 or less here: both callers of 0x0049B570 give it one of 32 bytes, and ours '
                 'takes that type, so this side of the test cannot be asked for')
BOOT_EXTENSION = ('a factory\'s extension is cut to 31 characters before it is compared (0x00691BD0, called at 0x0048B838, '
                  'writes the NUL of its 32 bytes), so the compare ends long before 0x40000 (0x0048B890)')
BOOT_LENGTH = ('the scan at 0x001E099C to 0x001E09A8 leaves its count at 0x40000 or less when it finds the text\'s end, '
               'the only way to 0x001E09B0')
BOOT_RECORD_NAME = ('the record\'s file is looked for by this very name, formatted into 256 bytes before the load at '
                    '0x001E0960: a name past a text\'s cap finds no file, so no record is made to copy it into')
BOOT_WRAP = 'the address of the member is never 0 (an object at 0xFFFFFFDC would wrap)'
BOOT_NAME = ('a record is made only from a file in the player\'s dump, whose name (without "Archive/" or the region\'s '
             'folder) is far shorter than the string\'s 127 characters')
BOOT_RECORD_KIND = 'the archive factory (the only one 0x001E1228 gives) always makes a record: the type check passes'
BOOT_UNLISTED = ('the decompressor on 0x001E1228\'s stack is never in the manager\'s list (nothing ported registers '
                 'one), so its destructor finds no list to leave')
# Reachable and not tested: the largest-buffer branch of 0x001E1228 (its one caller, 0x001E06D0, passes no heap), the
# default of 0x0048B814 when nothing matches (the default is the first factory, so a wrong answer is the same), the
# store of 0x0014A9B4 (read by nothing here), and 0x0048BAB8 with a decompressor in a list (nothing ported puts one
# there). The record's archive, its name and its two bytes are compared by startup_archive (test_boot_archive.py).
BOOT_WAIVE = (
    _w(BOOT_LENGTH, (0x001E09B4, 'failed')) +
    _w(BOOT_RECORD_NAME, (0x001E09A8, 'failed'), (0x001E09AC, 'run'), (0x001E09B8, 'run')) +
    [(0x0014A8EC, 'held'), (0x00688964, 'held')] +    # a registered listener always has its list
    _w(BOOT_WRAP, (0x0014AF00, 'held'), (0x0014AF08, 'held'), (0x0014AF60, 'held')) +
    _w(BOOT_GUARD, (0x001E1418, 'held')) +
    _w(BOOT_LITERAL, *_runs(0x001E076C, 0x001E0778), *_runs(0x001E0AB4, 0x001E0AB8), *_runs(0x001E0AC0, 0x001E0AD0),
       *_runs(0x001E0AD8, 0x001E0AE0), *_runs(0x001E14E0, 0x001E14E4), *_runs(0x00297E04, 0x00297E04),
       *_runs(0x00297E18, 0x00297E20), (0x0049B78C, 'run'), (0x00493370, 'run')) +
    _w(BOOT_EXISTS, (0x001E08D4, 'failed'), (0x001E08D8, 'run')) +
    _w(BOOT_CAP, (0x00297CD0, 'run'), (0x00297CD8, 'failed'), (0x00297CDC, 'run'), (0x00297D80, 'run'),
       (0x00297D88, 'failed'), (0x00297D8C, 'run'), (0x00297CF0, 'held'), (0x00297DA0, 'held'), (0x004932F4, 'failed'),
       (0x00297CCC, 'failed'), (0x00297D7C, 'failed'),
       (0x004932F8, 'run'), (0x00493300, 'failed'), (0x00493304, 'run'), (0x00493318, 'held'),
       (0x00691668, 'held'), (0x0069166C, 'held'), (0x00691670, 'held'),
       (0x006915B4, 'failed'), (0x006915F4, 'failed'),
       (0x0049B620, 'failed'), (0x0049B624, 'run'), (0x0049B62C, 'failed'), (0x0049B630, 'run'),
       (0x0049B690, 'failed'), (0x0049B6DC, 'failed'), (0x0049B6E0, 'run'), (0x0049B6E8, 'failed'),
       (0x0049B6EC, 'run'), (0x0049B73C, 'failed'), (0x0049B740, 'run'), (0x0049B748, 'failed'), (0x0049B74C, 'run')) +
    _w(BOOT_CAPACITY, (0x0049B590, 'failed'), (0x0049B594, 'failed'), (0x0049B598, 'failed'),
       *_runs(0x0049B59C, 0x0049B5C8)) +
    _w(BOOT_EXTENSION, (0x0048B894, 'failed')) +
    _w(BOOT_TAIL, (0x0049B63C, 'failed'), (0x0049B640, 'failed'), (0x0049B648, 'held'), (0x0049B64C, 'failed'),
       (0x0049B6F4, 'failed'), (0x0049B6F8, 'failed'), (0x0049B700, 'held'), (0x0049B704, 'failed')) +
    _w(BOOT_COMPARE, (0x0069168C, 'held'), (0x00691690, 'held'), (0x00691694, 'held'), (0x0069169C, 'held'),
       (0x006916A8, 'held')) +
    _w(BOOT_FRESH, (0x0048BD58, 'failed'), *_runs(0x0048BD5C, 0x0048BD80), (0x0048BD94, 'held'),
       (0x0048BD98, 'failed'), *_runs(0x0048BD9C, 0x0048BDAC)) +
    _w(BOOT_NO_BUFFER, (0x0048BB94, 'held'), *_runs(0x0048BBA0, 0x0048BC44), (0x0048BC54, 'failed'),
       *_runs(0x0048BC58, 0x0048BC74), (0x0048BC80, 'held'), *_runs(0x0048BC94, 0x0048BCAC)) +
    _w(BOOT_VTABLE, *_runs(0x0048BFBC, 0x0048BFE8), *_runs(0x0049338C, 0x004933B8), (0x0068950C, 'run')) +
    _w(BOOT_NAME, (0x001E09CC, 'held')) +
    _w(BOOT_RECORD_KIND, (0x001E1450, 'failed'), (0x001E1454, 'failed')) +
    _w(BOOT_UNLISTED, (0x0048BAD4, 'failed'), *_runs(0x0048BAD8, 0x0048BAEC)) +
    _w(BOOT_DELEGATE, (0x0068B38C, 'held'), (0x0068B398, 'failed'), *_runs(0x0068B39C, 0x0068B3AC),
       (0x0068B3BC, 'failed'), *_runs(0x0068B3C0, 0x0068B3C4), *_runs(0x0068B3D0, 0x0068B3D4)))


@test('startup_boot', sources=startup_run.SOURCES + ME)
def boot_records(c):
    """The engine singleton (0x0014A834, 0x0014A898, 0x0014AE80, its locale names 0x00297C44 and its two listeners) and
    the boot records the root task registers (0x001E06D0, 0x001E1228, with the resource manager's load 0x0048BB48 and the
    helpers it reaches), on both sides (tests/objects/startup_boot.py): the singleton made in heaps of every size and
    deleted directly, through its heap and with its listeners already gone; the five records by number with names as
    their callers give them, the root's current slot and heap, through the factory's loader into the record's resource
    (0x0049A690) and the archive it reads from the player's dump (test_boot_archive.py compares the archive itself),
    with record 4's sub-heap after it; the helpers the lookup
    branch reaches are called alone with the kind of text it gives them (0x0049B570, 0x00691568, 0x0048B814). Every block written is
    compared byte for byte."""
    cases = ([(NORMAL, ['bsing %x' % n]) for n in (0x10,0x100,0x1100,0x1140,0x1150,0x1158,0x1160,0x1180,0x11a0,0x1200,0x1300,0x11000,0x11140,0x11160,0x11200,0x12000,0x20000)] + [
     (NORMAL, ['bsing 20000', 'bagain']),
     # in the task manager's first heap, after main and the run (the engine's +0x18 and +0x1C still null)
     (NORMAL, ['run', 'rtask 200000', 'bsing 20000 1']),
     (NORMAL, ['bsing 20000', 'bdel']),
     (NORMAL, ['bdel']),
     (NORMAL, ['bheap']),
     (NORMAL, ['bsing 20000', 'bheap']),
     (NORMAL, ['bsing 20000', 'bsing 20000']),
     (NORMAL, ['bsing 20000', 'bsing 20000', 'bsing 20000']),
     (NORMAL, ['bsing 20000', 'blis 0']),
     (NORMAL, ['bsing 20000', 'blis 1']),
     # made up: the first listener connected (nothing here connects it), in a list with another node or in none, let go
     # by its own destructor and by the singleton's
     (NORMAL, ['bsing 20000', 'bjoin 0', 'blis 0', 'bjoined']),
     (NORMAL, ['bsing 20000', 'bjoin 1', 'blis 0', 'bjoined']),
     (NORMAL, ['bsing 20000', 'bjoin 0', 'bdel', 'bjoined']),
     (NORMAL, ['bsing 20000', 'bjoin 1', 'bdel', 'bjoined']),
     (NORMAL, ['bsing 20000', 'binv 5']),
     # a render task with no task manager: put back in the tree, the original reads through null
     (NORMAL, ['ktask r 20000', 'kinst', 'bsing 20000', 'binv 5'], 'fault@580854'),
     (NORMAL, ['bsing 20000', 'brec 0 Boot.szs', 'brec 1 Boot.szs', 'brec 2 Boot.szs', 'brecf 4 Boot']),
     (NORMAL, ['bsing 20000', 'brecf 3 Boot']),
     (NORMAL, ['bsing 20000', 'bperm0', 'brecf 3 Boot']),
     (NORMAL, ['bsing 20000', 'bperm0', 'brec 3 Boot']),
     (NORMAL, ['bsing 20000', 'brec 2 Boot.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 A.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 ' + 'a' * 300]),
     (NORMAL, ['bsing 20000', 'brec 1 ' + 'a' * 300]),
     (NORMAL, ['bsing 20000', 'brecf 4 ' + 'a' * 300]),
     (NORMAL, ['bsing 20000', 'brec 2 ']),
     (NORMAL, ['bsing 20000', 'brec 2 Boot.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 Boot.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 Boot.szs']),
     (NORMAL, ['bsing 20000', 'brec 4 Boot.szs']),
     (NORMAL, ['bsing 20000', 'brec 5 A.szs']),
     (NORMAL, ['bsing 20000', 'brec 6 A.szs']),
     (NORMAL, ['bsing 20000', 'brec 7 A.szs']),
     (NORMAL, ['brec 0 A.szs']),
     (NORMAL, ['brec 1 A.szs']),
     (NORMAL, ['brec 3 A.szs']),
     (NORMAL, ['brec 2 A.szs', 'brec 4 A.szs']),
     (NORMAL, ['bsing 20000', 'bany0', 'brec 3 A.szs']),
     (NORMAL, ['bsing 20000', 'bcur 0', 'brec 2 A.szs']),
     (NORMAL, ['bsing 20000', 'bcur 100', 'brec 4 A.szs']),
     (NORMAL, ['bsing 20000', 'bcur 100000', 'brec 4 A.szs']),
     (NORMAL, ['bsing 20000', 'bcur 100000', 'brec 2 A.szs']),
     (NORMAL, ['bsing 20000', 'bnomgr', 'brec 2 A.szs']),
     (NORMAL, ['bsing 20000', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bcur 60000', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bcur 40000', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bcur 0', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bmake Archive/X.szs']),
     (NORMAL, ['bsing 20000', 'bmake Archive/X.szs', 'bmake Archive/X.szs']),
     # Archives from the player's dump: one read whole, then one unpacked in two pieces (0x5049F bytes packed).
     (NORMAL, ['bsing 20000', 'brec 2 Demo10.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 Demo10.szs', 'brec 2 CaveDark4.szs']),
     (NORMAL, ['bsing 20000', 'brec 2 IndoorDark15.szs']),
     # number 4 makes its own heap: the root goes on in a new one after the record
     (NORMAL, ['bsing 20000', 'brec 4 Demo10.szs']),
     (NORMAL, ['bsing 20000', 'bslot 9', 'brec 4 Demo10.szs']),
     (NORMAL, ['bfind ', 'bfind szs', 'bfind sarc', 'bfind x']),
     (NORMAL, ['bunreg 0']),
     # The lookup with no factory left (the default one gone, as its destructor 0x004929B8 takes it out): the loop's
     # end test met first, the default factory answered.
     (NORMAL, ['bunreg 0', 'bfind x', 'bfind ']),
     (NORMAL, ['bunreg 1']),
     (NORMAL, ['bunreg 2']),
    ]
    + [(NORMAL, ['bsplit ' + t]) for t in ('a.szs', 'dir/a.b/c', 'noext', '.hidden', 'a.', 'x/.y', 'a.b.c', '', 'q/r.sarc', 'a' * 40 + '.' + 'b' * 40)]
    + [(NORMAL, ['brfind %s|%s' % (h, n)]) for h, n in [('a.b/c.d','.'),('abc','abc'),('abc','abcd'),('abc',''),('','x'),('',''),('abcabc','bc'),('abcabc','cab'),('abcabd','abd'),('ab','b'),('a','a'),('aaa','aa'),('x.y','.y'),('/./','./'),('a'*60,'a'*30+'b'),('same','same')]]
    + [(NORMAL, ['bsplit ' + t]) for t in ('x.y.z/w', 'a/b.c/d', '.', '..', 'a./b', 'dir.d/f.e', 'f.' + 'e'*40, 'f.' + 'e'*31, 'f.' + 'e'*32)]
    + [(NORMAL, ['brfind ' + h + '|' + n]) for h, n in (('a' * 0x40001, '.'), ('.', 'a' * 0x40001), ('ab.' + 'c' * 0x40001, '.'))]
    + [(NORMAL, ['bsplit ' + t]) for t in ('x' * 0x40001, 'x.' + 'y' * 0x40001, 'x/' + 'y' * 0x40001 + '.z')]
    + [(NORMAL, ['bsing 20000', 'bcur 100', 'brec 2 A.szs']), (NORMAL, ['bsing 20000', 'bcur 100', 'bmake Archive/X.szs']), (NORMAL, ['bsing 20000', 'bcur 51000', 'bmake Archive/X.szs']), (NORMAL, ['bsing 20000', 'bcur 100', 'bmake Archive/X.szs'])]
    + [(NORMAL, ['bsing 20000', 'bslot %s' % v, 'brec %s A.szs' % i]) for v in ('3', '6', '7', '9', 'ffffffff') for i in (2, 4)]
    + [(NORMAL, ['bsing 20000', 'bslot 9', 'bcur 100000', 'brec 4 A.szs']), (NORMAL, ['bsing 20000', 'bslot 9', 'bmake Archive/X.szs'])]
    + [(NORMAL, ['bsing 20000', 'blis 1', 'bdel']), (NORMAL, ['bsing 20000', 'blis 0', 'bdel']), (NORMAL, ['bsing 20000', 'blis 1', 'blis 0', 'bheap'])]
    # Made up: a listener not registered destroyed again; an older singleton destroyed while the instance is another's;
    # a second factory with an extension, asked for by the first's text (none),
    # by its own, by a prefix of it, by one nobody has and by its own buffer.
    + [(NORMAL, ['bsing 20000', 'blis 1', 'blis 1']), (NORMAL, ['bsing 20000', 'bsing 20000', 'bdelold']),
       (NORMAL, ['bfind2 zzz |zzz|zz|y|@'])])
    startup_run.run(c, 'startup_boot', cases, waive=BOOT_WAIVE, functions=BOOT_FUNCTIONS)


# The sound commands (docs/sound.md, "The sound commands"): what each reaches before its first function not ported.
SCMD_STOPS = set(startup_run.startup_soundcmd.STOPS)
SCMD_ROOTS = [(0x0032178C, 0x24), (0x003217B0, 0x50), (0x00321738, 0x54), (0x0032181C, 0xE4), (0x00321800, 0x1C),
              (0x0032140C, 0xA0), (0x00321610, 0x24), (0x0032153C, 0x24), (0x00321690, 0xA8), (0x00321634, 0x1C),
              (0x00321560, 0x10), (0x00321570, 0xA0), (0x00321650, 0x10), (0x003213FC, 0x10), (0x003214AC, 0x48),
              (0x003214F4, 0x48), (0x00321678, 0x18), (0x00321660, 0x18), (0x00296A38, 0x94), (0x00297298, 0x28),
              (0x00296D70, 0x3C8), (0x0025BDA4, 0xF4), (0x0025B970, 0x13C), (0x00587FCC, 0x38),
              (0x005883B0, 0x38), (0x00588174, 0x20),
              (0x0025BCAC, 60), (0x0025BCE8, 188), (0x0052EF04, 104), (0x0052EF6C, 40), (0x00110DB8, 36),
              (0x00110DDC, 20), (0x0057D86C, 16), (0x004EB4A4, 36), (0x004EA120, 8), (0x004EBB28, 48),
              (0x004EC4FC, 104), (0x00689024, 72), (0x00297140, 344), (0x00540568, 108), (0x005405D4, 128),
              (0x00537E04, 60), (0x00257FC4, 116), (0x00258E74, 96), (0x005883F8, 68), (0x00258F5C, 360),
              (0x0025716C, 956), (0x00588154, 32), (0x006916F0, 404), (0x004B083C, 48), (0x0029740C, 60),
              (0x0054030C, 92), (0x00258038, 84),
              (0x00294404, 192), (0x00297138, 8), (0x00258830, 96), (0x00258998, 96), (0x00257E5C, 68),
              (0x0025825C, 48), (0x00258778, 48), (0x00258B2C, 64), (0x00258C68, 64), (0x00258520, 128),
              (0x00293DC0, 368), (0x00258CA8, 36), (0x00295E40, 344), (0x00537D70, 68), (0x00523958, 132),
              (0x00257528, 1296), (0x00258CF4, 384), (0x00258ED4, 80), (0x00295D34, 268), (0x00540288, 124),
              (0x00540488, 124), (0x00556E64, 24), (0x00259CBC, 8), (0x00293CF0, 32), (0x00293DA0, 32),
              (0x004CDF40, 72), (0x00540368, 8), (0x00540370, 92), (0x00120B44, 20), (0x00539000, 12),
              (0x00540980, 228), (0x00296784, 192), (0x002973C4, 36), (0x002944C4, 72), (0x00295ABC, 148),
              (0x00296434, 96), (0x002960B4, 172), (0x002968E0, 172), (0x00296844, 148), (0x0029699C, 148),
              (0x0058791C, 84), (0x00294D18, 176), (0x005568B0, 12), (0x004EB970, 112), (0x004EBFFC, 104),
              (0x00320E80, 60), (0x00257A40, 40), (0x00547224, 120), (0x00259354, 52), (0x0048BCBC, 28),
              (0x00257A68, 1012), (0x0025808C, 320), (0x002583E4, 316), (0x0025862C, 332), (0x00258890, 264),
              (0x00258B6C, 252), (0x002585A0, 140), (0x002587A8, 136), (0x0025915C, 88), (0x002589F8, 308),
              (0x004EB908, 104), (0x004EC66C, 36), (0x00296D28, 72), (0x00540448, 8), (0x00540450, 56),
              (0x00588090, 24), (0x005883E8, 16), (0x0025A64C, 8), (0x00296B84, 8), (0x00296B8C, 68),
              (0x0031D8C4, 8), (0x0031D8CC, 332), (0x005841A8, 48), (0x0052FCA4, 112), (0x0037C550, 36),
              (0x00588BE4, 12), (0x00584B1C, 120), (0x0048BD2C, 20), (0x0048BCF4, 28),
              (0x00259D28, 0x11C), (0x0025A258, 0x11C), (0x00259E44, 0x414), (0x0025A668, 0x210), (0x0025A4B0, 0xBC), (0x005380E0, 0xBC), (0x005381B4, 0xC0), (0x00539024, 0x168), (0x004EC988, 0x6C), (0x0025BAAC, 0x38), (0x0025BAE4, 0x178), (0x00556E7C, 0x18), (0x001E0634, 0x78), (0x0025B838, 0x14), (0x00539200, 0x10), (0x005822A0, 0x88), (0x0052A07C, 0x24), (0x001BB754, 0x34), (0x00294F4C, 0x8), (0x00294F54, 0x18), (0x00297448, 0x8), (0x00297450, 0x24), (0x00297474, 0x8), (0x0029747C, 0x24), (0x004EC074, 0x8), (0x00256870, 0x8), (0x00256878, 0x30), (0x00540848, 0x8), (0x00540850, 0x130), (0x0010C7F8, 0x6C),
              (0x002DEB34, 8), (0x002DEB3C, 100), (0x002DEAC8, 8), (0x002DEAD0, 100), (0x001E0090, 8),
              (0x001E0098, 272), (0x001E035C, 8), (0x001E0364, 616), (0x0025B6A8, 100), (0x0025B74C, 20),
              (0x0025B70C, 44), (0x001507D8, 232), (0x0010A464, 104), (0x0025B84C, 64), (0x005391EC, 20),
              (0x001E007C, 20), (0x001E01C4, 240), (0x001E0628, 12), (0x001DFE74, 64), (0x001DFECC, 20),
              (0x001DF950, 24), (0x001DF690, 76), (0x001DF744, 96), (0x001E05CC, 28), (0x001E0018, 40),
              (0x0052F210, 52), (0x00322274, 80), (0x003223B8, 160), (0x00379AEC, 8), (0x00379AF4, 88),
              (0x00379B4C, 8), (0x00379B54, 112), (0x00588250, 8), (0x0057049C, 8), (0x005704A4, 104),
              (0x004EB380, 8), (0x00429A78, 8), (0x00429A80, 36), (0x00297948, 8), (0x00297950, 36),
              (0x00588194, 52), (0x00588224, 44), (0x00297674, 8), (0x0029767C, 112), (0x00297574, 8),
              (0x0029757C, 80), (0x00199C7C, 588), (0x0019AA88, 20), (0x0019A848, 404), (0x0019A778, 208), (0x0019A9DC, 104), (0x001E01A8, 28), (0x0056A120, 24), (0x0019A2DC, 16),
              (0x0019A4C4, 16), (0x0040878C, 8), (0x00408794, 84), (0x004087E8, 8), (0x004087F0, 44),
              (0x001DF7F0, 28),
              # ALBW-183: the first machine's field and special-place handlers and what they call
              (0x00259388, 216), (0x00259460, 236), (0x00259800, 80), (0x00259850, 232), (0x00259C6C, 80),
              (0x0025A374, 236), (0x0025A460, 80), (0x0025A56C, 224), (0x0025A878, 472), (0x0025AC00, 648),
              (0x0025AE8C, 92), (0x0025AEE8, 92), (0x0025B61C, 20), (0x0025B680, 20), (0x0025B788, 20),
              (0x0025B810, 20), (0x002DF0B0, 8), (0x002DF0B8, 188), (0x002DF174, 8), (0x002DF17C, 164),
              (0x004E97BC, 64), (0x005391D8, 20), (0x00540304, 8), (0x001DF5C4, 96), (0x001DF80C, 96),
              (0x001DFEE0, 92), (0x001E02FC, 96), (0x001DF678, 24), (0x001DF968, 28)]


def _before_stops(code, start, size):
    """The instructions of [start, start + size) the code can reach from `start` before a call of SCMD_STOPS or one
    of them itself: the ported part, one (address, 4) each. Calls of other functions return; an unconditional return,
    a branch out of the range (a tail call) or a stop ends a path."""
    end, seen, todo = start + size, set(), [start]
    while todo:
        pc = todo.pop()
        while start <= pc < end and pc not in seen:
            if pc != start and pc in SCMD_STOPS:
                break
            seen.add(pc)
            w = struct.unpack_from('<I', code, pc - 0x100000)[0]
            cond = w >> 28
            if (w >> 25) & 7 == 5:   # b, bl
                off = w & 0xFFFFFF
                target = pc + 8 + ((off - (1 << 24)) if off & 0x800000 else off) * 4
                if w >> 24 & 1:      # bl
                    if target in SCMD_STOPS:
                        if cond == 14:
                            break
                    pc += 4
                    continue
                if start <= target < end:
                    todo.append(target)
                if cond == 14:
                    break
                pc += 4
                continue
            returns = (w & 0x0FFFFFFF) == 0x012FFF1E or (w & 0x0FFF8000) == 0x08BD8000 or \
                (w & 0x0FFFFFFF) == 0x049DF004 or (w & 0x0FFFFFF0) == 0x012FFF10 or (w & 0x0FFFF000) == 0x059FF000 \
                or (w & 0x0FFFFFFF) == 0x049DF014
            if returns and cond == 14:
                break
            pc += 4
    return [(pc, 4) for pc in sorted(seen)]


def _scmd_functions():
    code = startup_run.arm_original.code_bin_path().read_bytes()
    return [r for a, n in SCMD_ROOTS for r in _before_stops(code, a, n)]


POPEN = 'popen 1 1 %x 0 0 0 0 0'   # the library's answers (startup_soundprep.py): an archive, the id the name has


# A placed actor's sounds by name (docs/sound.md, "A placed actor's sounds").
PLACED_FUNCTIONS = [(0x0014E670, 252), (0x0014F0F8, 1012), (0x00150A84, 508), (0x0019A014, 12), (0x0019A020, 540),
                    (0x0019A6DC, 156), (0x001DF624, 84), (0x001E02B4, 72), (0x00527794, 136), (0x00569834, 80),
                    (0x005881C8, 92)]


def _placed_data():   # a function: only the test that calls it counts it
    return (_runs(0x0014E768, 0x0014E768) + _runs(0x0014F4D8, 0x0014F4E8) + _runs(0x00150C74, 0x00150C7C) +
            _runs(0x0019A18C, 0x0019A198) + _runs(0x0019A238, 0x0019A238) + _runs(0x001DF674, 0x001DF674) + _runs(0x001E02F8, 0x001E02F8) +
            _runs(0x00527818, 0x00527818))


# The object's virtual setPosition writes nothing of the actor's, so the pointer read again after it is the one the
# test before it saw (0x0014E6CC, 0x00150BD8). The entry 0x0019A020 took is not null where it asks again (0x0019A0EC,
# 0x0019A114), and a value that is not above 0x15 is at most 0x15 (0x0019A188). A scan that found a string's end has
# counted at most 0x40000 (0x0014F194, 0x00150AF8).
PLACED_WAIVE = [(0x0014E6CC, 'held'), (0x00150BD8, 'held'), (0x0019A0EC, 'held'), (0x0019A114, 'held'),
                (0x0019A188, 'failed'), (0x0014F194, 'failed'), (0x00150AF8, 'failed'), (0x0019A0E4, 'failed'),
                (0x0019A0E8, 'failed'), (0x0019A10C, 'failed'), (0x0019A110, 'failed')]


@test('startup_placed_sounds', sources=startup_run.SOURCES + ME)
def placed_sounds(c):
    """A placed actor's sounds by name (0x00150A84, 0x0014F0F8, 0x0014E670, src/game/actor/placed_sound.cpp) and what
    they ask of the sound system and its objects (0x0019A020, 0x0019A014, 0x00527794, 0x0019A6DC, 0x001DF624,
    0x001E02B4, 0x00569834, 0x005881C8), each with names the archive has and ones it has not, on made-up actors,
    objects and archive (tests/objects/startup_placed_sound.py): every call to the sound library in order with what it
    is given, and the words of the entries, their ramps, the objects, the positions and the actors after."""
    code = startup_run.arm_original.code_bin_path().read_bytes()
    kind = startup_run.startup_soundcmd.startup_placed_sound.kind_name
    one = lambda *ops: (NORMAL, list(ops))
    own = kind(code, 1)
    soil, wood = own + '_Soil', 'x_Wood'
    start = [POPEN % 0xFFFFFFFF, 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 1 0 0 7',
             'sactor 1 1 0 0 9', 'pskind 0 2 3', 'pskind 1 18 4', 'sid x 5', 'sid y 6',
             'sapos 0 3f800000 40000000 40400000', 'sapos 1 c0800000 0 bf800000']
    w = lambda *ops: one(*start, *ops)
    play = lambda name, a=0, r=0: 'pscall play %x %s %x' % (a, name, r)
    cases = []
    # Placed once: the first (an object taken, placed, the entry begun and kept), again in the same frame (the object
    # kept, placed where it was), another sound, another actor; moved between
    cases.append(w(play('x', r=1), play('x'), play('y', r=1), play('x', 1), 'sapos 0 0 0 0', play('x')))
    # Going with the actor (0x10000000): the same
    cases.append(w('psup 5 10000000', 'psup 6 10000000', play('x', r=1), play('x'), play('y', r=1), play('x', 1),
                   'sapos 0 41200000 0 0', play('x')))
    # No such sound: the first start failing (the object given back), then with the object kept, both ways
    for marks in ((), ('psup ffffffff 10000000',)):
        cases.append(w(*marks, 'psup 5 %x' % (0x10000000 if marks else 0), play('zz', r=1), play('x'), play('zz', r=1),
                       play('zz')))
    # The objects run out, both ways
    cases.append(w(*['soget ffffffff'] * 0x60, play('x'), 'psup 5 10000000', play('x')))
    # Not while the actor plays it (1), not while it is played anywhere (4), every one stopped first (8), the actor's
    # own stopped first (2): the first, again, and another actor's beside it
    for u in (1, 4, 8, 2, 6, 5, 9, 3, 0x10000001, 0x10000008, 0x10000002):
        cases.append(w('psup 5 %x' % u, play('x'), play('x'), play('x', 1), play('y'), play('x')))
    cases.append(w('psup 5 4', 'sid zz ffffffff', 'psup ffffffff 4', play('zz')))
    cases.append(w('psup ffffffff 2', play('x'), play('zz'), 'psup 6 2', 'sid zz ffffffff', play('zz')))
    cases.append(w('psup 5 1', 'sringl 1 5', play('x'), play('x')))
    # Its kind's own sound (0x8000): none in the archive, one there (its marks then, and the entry answering to both),
    # there with marks of its own, one with no record
    cases.append(w('psup 5 8000', play('x', r=1), 'sid x_%s 21' % own, play('x', r=1), play('x'), 'psup 21 1',
                   play('x'), 'psup 21 10000000', play('x', r=1), 'psup 21 10000001', play('x')))
    # A material's sound (0x4000 by +0x392, 0x2000 by +0x393): there and not; 0x4000 goes before 0x2000; the kind's
    # first, then the material's; the last material of the table
    for bits in (0x4000, 0x2000, 0x6000):
        cases.append(w('psup 5 %x' % bits, play('x'), 'sid x_%s 22' % 'Soil', play('x', r=1), 'sid x_Wood 23',
                       play('x', r=1), play('x', 1), 'sid x_Close2 24', play('x', 1)))
    cases.append(w('psup 5 8000', 'sid x_%s 21' % own, 'psup 21 4000', play('x'), 'sid %s 22' % ('x_%s_Soil' % own),
                   'psup 22 10000000', play('x', r=1)))
    # The check alone, with what it leaves in the string: each mark, a long name, names that fill the string
    ready = lambda name, a=0: 'pscall ready %x %s' % (a, name)
    cases.append(w(ready('x'), 'psup 5 8000', ready('x'), 'sid x_%s 21' % own, ready('x'), 'psup 5 4000',
                   'sid x_Soil 22', ready('x'), 'psup 5 2000', 'sid x_Wood 23', ready('x'), ready('*0'),
                   ready('*3e'), ready('*3f'), 'psup ffffffff e000', ready('*3a'), ready('*3f')))
    cases.append(w('psup ffffffff 8000', ready('*40001')))
    # The name copied: cut at 63 letters, and one longer than sead counts (empty)
    cases.append(w(play('*3f'), play('*40'), play('*80'), play('*40001')))
    # 0x0014E670 alone: with and without the other name and the record
    cases.append(w('pscall follow 0 x y 0 0', 'pscall follow 0 x y 1 1', 'pscall follow 0 x y 1 0',
                   'pscall follow 0 x zz 1 0', 'pscall follow 1 zz y 1 1'))
    # The object's start: refused (+0x49, +0x4B with each player), paused (+0x48), its volumes (+0x40, +0x44) given
    # or held back (0x40000000), +0x4A not asked
    o = 'soget ffffffff'
    at = lambda name, h=0, v=0: 'pscall startat 0 %s %x %x' % (name, h, v)
    go = 'pscall start 0 x'
    cases.append(w(o, go, 'sobj 0 49 0', go, 'sobj 0 49 1', 'sobj 0 4a 0', go, 'sobj 0 4b 1',
                   *[x for p in ('4000004', '4000005', '4000006', '4000007', '4000008', 'ffffffff')
                     for x in ('sinfo %s 0 0' % p, go)]))
    cases.append(w(o, 'sobj 0 40 3f000000', 'sobj 0 44 3e800000', go, 'sobj 0 48 1', go, 'psup 5 40000000', go,
                   'pscall start 0 zz'))
    # With a handle and an answer: the preparing's answers about 0x15, and no handle
    cases.append(w(o, at('x', 1, 1), at('x', 1, 0), 'ssnd 3 0 1', at('x', 1, 1), 'ssnd 15 0 1', at('x', 1, 1),
                   'ssnd 16 0 1', at('x', 1, 1), 'ssnd ff 0 1', at('x', 1, 1), 'ssnd 0 0 1', at('x', 0, 1),
                   at('zz', 1, 1), at('zz', 0, 1)))
    # The pool: an entry handed out while still in the ring's list is passed over; none left
    cases.append(w(o, 'sringl 1 5', 'segive 0', go))
    cases.append(w(o, *['setake'] * 0x80, go))
    cases.append(w(o, 'sringl 1 5', 'segive 0', *['setake'] * 0x7F, go))
    # Which of its entries is the sound, and stopping them: none, the first, the last, both of two, at once and over
    # frames
    plays = lambda name: 'pscall plays 0 %s' % name
    stop = lambda i, n: 'pscall stop 0 %x %x' % (i, n)
    cases.append(w(o, plays('x'), stop(5, 0), go, 'pscall start 0 y', go, plays('x'), plays('y'), plays('zz'),
                   'sid q 30', plays('q'), stop(0x30, 0), stop(5, 8), plays('x'), stop(5, 0), plays('x'), plays('y'),
                   stop(6, 0), plays('y')))
    # 0x00569834 and 0x005881C8 alone, and an entry begun by name, on its own handle and another
    cases.append(w('psup 5 12345678', 'pscall param x', 'pscall param zz', 'pscall has x 8', 'pscall has x 1',
                   'pscall has x 80000000', 'pscall has zz 0'))
    cases.append(w('setake', 'setake', 'pscall begin 0 x', 'pscall begin 1 zz', 'pscall beginat 1 y',
                   'pscall beginat 0 zz', 'setake', 'sebyte 2 110 1', 'pscall begin 2 x'))
    # A name of 64 letters in the caller's string, with a kind's sound asked for: cut at 63 as it is copied
    cases.append(w('psup ffffffff 8000', ready('*40'), ready('*80')))
    # made up: an entry handed out that is still in a list (its node's links set, both or one) is passed over; the
    # last one is, and none is left
    for links in ('1 1', '1 0', '0 1'):
        cases.append(w(o, 'sering 0 %s' % links, go))
    cases.append(w(o, *['setake'] * 0x7F, 'sering 7f 1 1', go))
    # made up: an object with no part (the entry begun through no actor, on its own handle)
    cases.append(w(o, 'pspoke part 0 0', go, at('x', 2, 1), 'pspoke part 0 1'))
    # made up: a list that counts entries, or objects, it does not have
    cases.append(w(o, 'pspoke count 0 1', plays('x'), stop(5, 0), 'pspoke count 0 0', 'psup 5 2',
                   'pspoke actor 0 1', ready('x'), 'pspoke actor 0 0'))
    startup_run.run(c, 'startup_placed_sounds', cases, waive=PLACED_WAIVE, functions=PLACED_FUNCTIONS,
                    dead=_placed_data())


@test('startup_sound_at', sources=startup_run.SOURCES + ME)
def sound_at(c):
    """0x0014DBF4 (src/game/actor/placed_sound.cpp): a sound asked for by name at a place given, on the actors, objects and archive of
    startup_placed_sounds: an object of its own each time, kept in the actor's list once it plays."""
    own = startup_run.startup_soundcmd.startup_placed_sound.kind_name(startup_run.arm_original.code_bin_path().read_bytes(), 1)
    start = [POPEN % 0xFFFFFFFF, 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 1 0 0 7', 'sactor 1 1 0 0 9', 'pskind 0 2 3',
             'pskind 1 18 4', 'sid x 5', 'sid y 6', 'sapos 0 3f800000 40000000 40400000', 'sapos 1 c0800000 0 bf800000']
    at = lambda name, a=0, r=0, p='40a00000 c0c00000 40e00000': 'pscall at %x %s %s %x' % (a, name, p, r)
    play = lambda name, a=0: 'pscall play %x %s 0' % (a, name)
    cases = [
        # two at once, each at its own place, beside one placed at the actor and one that goes with it; odd places
        [at('x', r=1), at('x', p='0 80000000 7fc00000'), at('y', 1, 1), play('x'), at('x', p='7f800000 ff800000 1'), 'pscall playf 0 y 0', at('y')],
        # no such sound: the object given back; none left
        [at('zz', r=1), at('x'), at('zz')], [at('x')] + ['soget ffffffff'] * 0x5F + [at('x'), at('y', 1, 1)],
        # its marks: not twice, not anywhere twice, the others stopped, one that would go with him
        *[['psup 5 %x' % u, at('x'), at('x', r=1), at('x', 1), at('y'), at('x')] for u in (1, 4, 8, 2, 0x10000000)],
        # its kind's own and its material's, and the entry then answering to both names
        ['psup 5 8000', at('x', r=1), 'sid x_%s 21' % own, at('x', r=1), 'psup 21 1', at('x')],
        ['psup 5 4000', at('x'), 'sid x_Soil 22', at('x', r=1), 'psup 5 2000', 'sid x_Wood 23', at('x'), at('x', 1)],
        # names of 63 letters, 64, more, and more than sead counts
        [at('*0'), at('*3f'), at('*40', r=1), at('*80'), at('*40001')]]
    # a letter's place is at most 0x40000 where the loop ends on one, as in 0x00150A84 (PLACED_WAIVE)
    startup_run.run(c, 'startup_sound_at', [(NORMAL, start + ops) for ops in cases], waive=[(0x0014DC6C, 'failed')], functions=[(0x0014DBF4, 0x184)])


STEP_FUNCTIONS = [(0x004EA868, 380), (0x0025B7D8, 56), (0x0025B824, 20), (0x001E05E8, 64), (0x0048BD10, 20)]
STEP_DATA = _runs(0x004EA9C4, 0x004EA9E0) + _runs(0x0025B80C, 0x0025B80C)
# Link's own (0x004EA8F0 to 0x004EA908) are test_link_asks.py's. The record was given one before the second test for it (0x004EA8C0).
# The pitch is given through a handle only when it holds a sound (0x001E0608 before 0x0048BD18).
STEP_APART = _runs(0x004EA8F0, 0x004EA908) + _runs(0x0048BD20, 0x0048BD20)
STEP_WAIVE = [(0x004EA89C, 'held'), (0x004EA8C0, 'held'), (0x0048BD18, 'held')]


@test('startup_step_sounds', sources=startup_run.SOURCES + ME)
def step_sounds(c):
    """A step's sound started for Shadow Link (0x004EA868 with its fourth argument, 0x0025B7D8, 0x0025B824,
    src/game/sound/step_sound.cpp) on the made-up actors and archive of startup_placed_sounds: how loud and how high it is
    by the rate and by chance, its sound player, with a record and without, and when nothing starts."""
    one = lambda *ops: (NORMAL, list(ops))
    start = [POPEN % 0xFFFFFFFF, 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 1 0 0 7',
             'sactor 1 1 0 0 9', 'pskind 0 2 3', 'pskind 1 18 4', 'sid x 5', 'sid y 6',
             'sapos 0 3f800000 40000000 40400000', 'sapos 1 c0800000 0 bf800000']
    step = lambda rate, state='12345678 9abcdef0 fedcba9 87654321', name='x', a='0', r=1: \
        'pscall step %s %s %x %s %s' % (a, name, r, rate, state)
    # The rate: still, slow, at and about 2 (where it is loudest), fast, backward, not a number
    rates = [step(v) for v in ('0', '3f000000', '3f800000', '3fffffff', '40000000', '40000001', '40a00000', 'bf800000',
                               '80000000', '7fc00000')]
    # Chance: none, all of it, the first draw against the second
    draws = [step('3f800000', v) for v in ('0 0 0 0', '1 0 0 0', '0 0 0 ffffffff', 'ffffffff 0 0 0', '0 ffffffff 0 0',
                                           'ffffffff ffffffff ffffffff ffffffff', '80000000 1 7fffffff 80000001')]
    cases = [one(*start, *rates), one(*start, *draws)]
    # No record of its own; another actor; no such sound, with a record and without; nobody there
    cases.append(one(*start, step('3f800000', r=0), step('3f800000', name='y', a='1'), step('3f800000', name='zz'),
                     step('3f800000', name='zz', r=0), step('3f800000', a='n'), step('3f800000', a='n', r=0),
                     step('3f800000')))
    # A record that has an entry already; its actor's object paused: the entry holds no sound
    cases.append(one(*start, 'pscall play 0 y 1', step('3f800000'), 'sobj 0 48 1', step('3f800000'), step('3f800000', r=0)))
    # The record alone: the players it takes and leaves, and the pitch, with no entry, with one that holds a sound, and none
    players = ['pscall player %x' % p for p in (0, 0x04000001, 0x04000002, 0x04000008, 0x0400000A, 0x0400000B, 0xFFFFFFFF)]
    pitches = ['pscall pitch %x' % p for p in (0x3F800000, 0x3F666666, 0, 0x7FC00000)]
    cases.append(one(*start, *players, *pitches, 'sringl 1 5', 'srtake 0', *pitches, *players, 'srdrop', *pitches,
                     'pscall play 0 y 1', *pitches, *players))
    startup_run.run(c, 'startup_step_sounds', cases, waive=STEP_WAIVE, functions=STEP_FUNCTIONS, dead=STEP_DATA + STEP_APART)


@test('startup_following_sound', sources=startup_run.SOURCES + ME)
def following_sound(c):
    """A sound that goes with its actor whatever the archive says of it (0x0014E500, src/game/actor/placed_sound.cpp), on the
    made-up actors and archive of startup_placed_sounds: with a record and without, one there and one not, one its kind has a
    sound of its own for, one that may not be played, and names that are cut."""
    kind = startup_run.startup_soundcmd.startup_placed_sound.kind_name
    own = kind(startup_run.arm_original.code_bin_path().read_bytes(), 1)
    start = [POPEN % 0xFFFFFFFF, 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 1 0 0 7',
             'sactor 1 1 0 0 9', 'pskind 0 2 3', 'pskind 1 18 4', 'sid x 5', 'sid y 6',
             'sapos 0 3f800000 40000000 40400000', 'sapos 1 c0800000 0 bf800000']
    w = lambda *ops: (NORMAL, start + list(ops))
    play = lambda name, a=0, r=0: 'pscall playf %x %s %x' % (a, name, r)
    cases = [w(*marks, play('x', r=1), play('x'), play('y', r=1), play('x', 1), 'sapos 0 41200000 0 0', play('x'), play('zz', r=1), play('zz'))
             for marks in ((), ('psup 5 10000000',))]
    cases += [w('psup 5 %x' % u, play('x'), play('x'), play('x', 1), play('y'), play('x')) for u in (1, 4, 8, 2)]
    cases.append(w('psup 5 8000', play('x', r=1), 'sid x_%s 21' % own, play('x', r=1), play('x'), 'psup 21 1', play('x')))
    cases.append(w(play('*3f'), play('*40'), play('*80'), play('*40001')))
    cases.append(w(*['soget ffffffff'] * 0x60, play('x')))
    # A scan that found a string's end has counted at most 0x40000 (0x0014E574)
    startup_run.run(c, 'startup_following_sound', cases, waive=[(0x0014E574, 'failed')], functions=[(0x0014E500, 252)],
                    dead=_runs(0x0014E5F4, 0x0014E5F8))


@test('startup_sound_commands', sources=startup_run.SOURCES + ME)
def sound_commands(c):
    """The sound commands the event scripts run, through the dispatcher (0x0032178C) after main (tests/objects/
    startup_soundcmd.py): every command with arguments on each side of its tests, each up to the first function not
    ported, where both sides stop at the same one; the records seen in play, (0, 5), (7, 4) and (10, 4); the
    play-by-name path (0x0025BDA4 with the archive's lookup 0x00587FCC and the ring's check 0x0025B970); the music
    stop (0x00297298, 0x00296D70) and marking (0x00296A38) with the third machines moved between the second
    machine's lists; the ring's stop by name (0x0025BCAC, 0x0025BCE8) over its entries; the second machine's play by
    name (0x00297140) through its lists, and the third machine's start (0x00258F5C, also called alone) with the music's
    kinds by label (0x0025716C); the second machine's play (0x00294404), play by id (0x00293DC0) and stop by id
    (0x00295D34), the third machine's start now (0x00258CF4), start or wait (0x00258520), choice of state (0x00257528)
    and the states' starts, each also called alone; the second machine's states' handlers, its four calls, busy, the
    mark, the play held and the players' volumes (commands 2, 10, 12 and 13, and alone); nw::snd's sound calls answered
    by made-up sounds on both sides. The words the commands may change, the handles, the second machine's nodes,
    state and ramps and the players' volume ramps are compared after each."""
    one = lambda *ops: (NORMAL, list(ops))
    cases = [one('scmd 11 0', 'scmd 12 5', 'scmd ffffffff 0'),
             one('scmd 0 47', 'scmd 0 ffffffff', 'scmd 1 47', 'scmd 1 ffffffff', 'scmd 2 d', 'scmd 2 ffffffff',
                 'scmd 3 ffffffff', 'scmd 3 0', 'scmd 4 d', 'scmd 7 d', 'scmd a d', 'scmd a ffffffff',
                 'scmd d 1', 'scmd e ffffffff', 'scmd 3 7fffffff'),
             one(POPEN % 0xFFFFFFFF, 'scmd 0 5', 'scmd 0 46'),         # no such sound: nothing
             one(POPEN % 0x01000005, 'sinfo ffffffff 0', 'scmd 0 5'),   # (0, 5): the ring's +0x84 set: no player asked
             one(POPEN % 0x01000005, 'sinfo ffffffff 0', 'sring 1', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo ffffffff 0', 'sring 0', 'scmd 0 0'),   # +0x84 clear, no such sound: refused
             one('popen 1 0 1000005 0 0 0 0 0', 'sring 0', 'scmd 0 0'),   # no archive at the player's read
             one('popen 1 0 1000005 0 0 0 0 0', 'sring 1', 'scmd 0 0'),   # and at the user parameter's
             # +0x84 clear: each player on each side of the ranges (2 and 3 go on, 4 never, 5 to 7 only with +0x85);
             # the refusals come first and the last goes on through the start (0x0025BDE0 on, ALBW-183)
             one(POPEN % 0x01000005, 'sring 0 0', 'sinfo ffffffff 0', 'scmd 0 0', 'sinfo 4000001 0', 'scmd 0 0',
                 'sinfo 4000004 0', 'scmd 0 0', 'sinfo 4000005 0', 'scmd 0 0', 'sinfo 4000007 0', 'scmd 0 0',
                 'sinfo 4000008 0', 'scmd 0 0', 'sinfo 0 0', 'scmd 0 0', 'sinfo 4000003 0', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sring 0 0', 'sinfo 4000002 0', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sring 0 1', 'sinfo 4000004 0', 'scmd 0 0', 'sinfo 4000008 0', 'scmd 0 0',
                 'sinfo 4000005 0', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sring 0 1', 'sinfo 4000007 0', 'scmd 0 0'),
             # the user parameter's bits, each case through the start: 1 with the ring's list empty and
             # not, 3 (bit 1 after bit 0), 2, 4 (and all bits), 8, 9 and a (bit 3 before bit 1)
             one(POPEN % 0x01000005, 'sinfo 4000002 1', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sringl', 'sinfo 4000002 1', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 3', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 2', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 4', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 ffffffff', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 8', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 9', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sinfo 4000002 a', 'scmd 0 0'),
             one(POPEN % 0x01000005, 'sring 1', 'sinfo 4000004 8', 'scmd 0 0'),   # +0x84 set: the player not asked
             one('popen 1 0 5 0 0 0 0 0', 'scmd 0 5'),                 # no archive: the lookup reads through null
             one(POPEN % 5, 'scmd 1 46'), one(POPEN % 5, 'scmd 1 0'),
             one('scmd 2 0'), one(POPEN % 5, 'scmd 2 5'), one(POPEN % 5, 'scmd 2 c'),
             one('scmd 4 0'), one(POPEN % 5, 'scmd 4 7'),
             one('scmd 7 0'), one(POPEN % 5, 'scmd 7 4'), one(POPEN % 5, 'scmd 7 c'),        # (7, 4)
             one('scmd 8 ffffffff'), one('scmd 8 3'), one('scmd 9 0'),
             one('scmd a 0'), one(POPEN % 5, 'scmd a 4'), one(POPEN % 5, 'scmd a 1'),        # (10, 4)
             one('scmd c 0'), one(POPEN % 5, 'scmd d 0'), one(POPEN % 5, 'scmd e 0'),
             one('scmd 5 ffffffff', 'scmd 5 3', 'scmd 5 0', 'scmd 6 ffffffff', 'scmd 6 7fffffff', 'scmd 6 0',
                 'scmd 6 1', 'scmd 5 1', 'scmd f 0', 'scmd 10 0', 'scmd 10 5', 'scmd f 1'),
             # The marking: machines in each of the first three lists, one left in the fourth
             one('sm3 1 38 12345678', 'smove 1 0', 'smove 2 0', 'smove 3 1', 'smove 4 2', 'smove 5 3', 'scmd b 0',
                 'scmd b 9'),
             one('smove 0 1', 'scmd b 0'),
             # The music stop: held machines kept, the first one not held stopped, a machine in the second or third
             # list asked whether it plays
             one('smove 0 0', 'sm3 0 6a 1', 'scmd 3 0'),
             one('smove 0 0', 'scmd 3 0'),
             one('smove 0 0', 'smove 1 0', 'sm3 0 6a 1', 'scmd 3 5'),
             one('smove 2 1', 'scmd 3 0'),
             one('smove 2 2', 'scmd 3 0'),
             one('smove 2 3', 'smove 3 0', 'sm3 3 6a ff', 'scmd 3 0'),
             one('sm3 0 38 4', 'smove 0 0', 'scmd 3 0')]
    p5 = POPEN % 5
    # The ring's stop by name (command 1, 0x0025BCAC): no such sound, an empty list, and entries not in use (taken
    # out), in use but another sound, the sound by its handle, by +0xE4, and by +0xE0 with +0x109 set
    cases += [one(p5, 'scmd 1 0'), one(POPEN % 0xFFFFFFFF, 'sringl', 'scmd 1 0'),
              one(p5, 'sringl', 'sringl 1 5', 'sringl 1 6', 'sringl 0 0 7 5 1', 'scmd 1 0'),
              one(p5, 'sringl 0 0 5 0 1', 'sringl 0 0 6 6 1', 'sringl 1 5 0 0 1', 'scmd 1 0'),
              # the ring's check (0x0025B970): bit 0 with the sound in the list (refused) and not; bit 1's stop
              one(p5, 'sringl 1 6', 'sringl 1 5', 'sinfo 4000002 1', 'scmd 0 0'),
              one(p5, 'sringl 1 6', 'sinfo 4000002 3', 'scmd 0 0'),
              one(p5, 'sringl 1 5', 'sringl', 'sringl 1 6', 'sinfo 4000002 2', 'scmd 0 0')]
    # The music stopped now (command 9, 0x004EB4A4) with +0x7B set
    cases += [one('ssys 7b 1', 'scmd 9 0')]
    # The second machine's play by name (command 14, 0x00297140): no such name; a machine of the third list playing
    # it (after one with no sound and one with another); one of the second list playing it or about to; the first
    # free machine told what to play next (the second list not empty, or the first and fourth both not) with no
    # sound, the same and another; or started (the first or the fourth list empty)
    cases += [one(POPEN % 0xFFFFFFFF, 'scmd e 0'),
              one(p5, 'smove 0 2', 'smove 1 2', 'sm3h 1 6', 'smove 2 2', 'sm3h 2 5', 'scmd e 0'),
              one(p5, 'smove 0 1', 'smove 1 1', 'sm3h 1 6', 'smove 2 1', 'sm3 2 40 7', 'smove 3 1', 'sm3h 3 5',
                  'scmd e 0'),
              one(p5, 'smove 0 1', 'sm3 0 40 5', 'scmd e 0'),
              one(p5, 'smove 0 1', 'sm3 1 64 1', 'scmd e 0'),
              one(p5, 'smove 0 1', 'sm3h 1 5', 'sm3 1 40 3', 'scmd e 0'),
              one(p5, 'smove 0 1', 'sm3h 1 6', 'scmd e 0'),
              one(p5, 'smove 0 0', 'smove 1 3', 'scmd e 0'),
              one(p5, 'smove 0 0', 'sscene 8', 'slab x', 'scmd e 0'),
              one(p5, 'smove 0 3', 'sscene 8', 'slab x', 'scmd e 0'),
              one(p5, 'sscene 8', 'slab x', 'ssnd 1 0 0', 'scmd e 0')]
    # The third machine's start (0x00258F5C) called alone: no id; a start held back (+0x64) with a sound and
    # without; the sound playing already; another one stopped first (its +0x14 true) or not; a start info for
    # frames above 0; refused; frames below 0
    start = lambda *ops: one(p5, 'sscene 8', 'slab x', *ops)
    cases += [start('sm3s 0 ffffffff 0'), start('sm3 0 64 1', 'sm3h 0 6', 'sm3s 0 5 0'),
              start('sm3 0 64 1', 'sm3s 0 5 0'), start('sm3h 0 5', 'sm3s 0 5 0'),
              start('sm3h 0 6', 'ssnd 0 1 0', 'sm3s 0 5 0'), start('sm3h 0 6', 'sm3s 0 5 3'),
              start('ssnd 2 0 0', 'sm3s 0 5 0'), start('sm3s 0 5 ffffffff'), start('sm3s 0 5 7fffffff')]
    # What the music is (0x0025716C) by its label: none; each of the names it looks for, the code's and the table's
    # (@n: the n'th of 0x00711EB0, from the player's code.bin); the field's by the sound playing; the room's kind
    # (0x00709DF8's +0x18) 8, 0x26 or another, or none, then the engine's +0x25; the user parameter's bits; streams
    label = lambda text, *ops: one(p5, 'sscene 8', 'sid @5 6', 'slab ' + text, *ops, 'sm3s 0 5 0')
    cases += [label('-'), label('x@0y'), label('@2'), label('a@4'), label('BATTLE_ROOM_FIN'), label('xBATTLE_ROOMx'),
              label('BOSS'), label('BOSS_CLEAR'), label('BARD'), label('BARD', 'smove 1 0'),
              label('BARD', 'smove 1 0', 'sm3 1 6a 1'), label('BARD', 'smove 1 0', 'smove 2 0', 'sm3 1 6a 1'),
              label('BARD', 'smove 1 0', 'smove 2 0', 'sm3 1 6a 1', 'sm3 2 6a 1'),
              label('x', 'sid @5 5'), label('x', 'sid @5 6'),
              label('x', 'ssnd 0 0 1'), label('BARD', 'ssnd 0 0 1'),
              label('x', 'sinfo 4000002 400000'), label('x', 'sinfo 4000002 800000'),
              label('x', 'sinfo 4000002 c00000'), label('x', 'sscene 26'), label('x', 'sscene 3'),
              label('x', 'sscene ffffffff'),
              label('x', 'sscene 3', 'bsing 4000'), label('x', 'sscene 3', 'bsing 4000', 'seng 3'),
              label('a' * 70), label('x' * 63), label('x' * 64),
              label('a' * 0x40001)]   # made up: a label past a text's cap
    # made up: 0x006916F0 on its own, with texts past the cap, one text as both and no needle
    cases += [(NORMAL, ['bincl %s|%s' % (h, n)]) for h, n in (('a' * 0x40001, 'x'), ('x', 'a' * 0x40001),
                                                             ('same', 'abc'), ('abc', ''))]
    # the second node raised from 0: at once with no machine in the first list or only held ones, over 30 frames with
    # one not held
    cases += [label('BARD', 'snode 0'), label('BARD', 'smove 1 0', 'snode 0'),
              label('BARD', 'smove 1 0', 'sm3 1 6a 1', 'snode 0')]
    # the play by name called alone, its answer compared: no id, a machine of the third list, the first free one told
    # what to play next, started, refused (still the answer), and none free
    cases += [one(POPEN % 0xFFFFFFFF, 'sm2p'), one(p5, 'smove 0 2', 'sm3h 0 5', 'sm2p'),
              one(p5, 'smove 0 1', 'sm2p'), one(p5, 'sscene 8', 'slab x', 'sm2p'),
              one(p5, 'sscene 8', 'slab x', 'ssnd 2 0 0', 'sm2p'),
              one(p5, *['smove %d 0' % k for k in range(8)], 'sm2p')]
    # the play by name with no machine free, and with a machine of the third list that plays nothing
    cases += [one(p5, *['smove %d 0' % k for k in range(8)], 'scmd e 0'), one(p5, 'smove 0 2', 'scmd e 0')]
    # Commands 4 and 7 played through: the row's music started, or waiting (command 7's marks)
    cases += [one(p5, 'sscene 8', 'slab x', 'bsing 4000', 'scmd 4 7'), one(p5, 'sscene 8', 'slab x', 'scmd 7 4'),
              one(p5, 'sscene 8', 'slab x', 'smove 0 2', 'sm3h 0 5', 'sm3 0 64 1', 'scmd 7 4')]
    # The music stop's second and third lists: a machine waiting to start (a sound or one asked for next, not
    # started, frames to wait) freed, and those that are not; one held kept; a battle room's music among those stopped
    # frees the second and third lists' battle ends (+0x38 bit 8) and clears +0x1A8 and +0x128's bits 0x60
    cases += [one(p5, 'smove 0 1', 'sm3h 0 5', 'sm3 0 44 3', 'scmd 3 0'),
              one(p5, 'smove 0 2', 'sm3 0 40 5', 'sm3 0 44 3', 'scmd 3 0'),
              one(p5, 'smove 0 2', 'sm3 0 44 3', 'scmd 3 0'),
              one(p5, 'smove 0 1', 'sm3h 0 5', 'sm3 0 44 3', 'sm3 0 64 1', 'scmd 3 0'),
              one(p5, 'smove 0 1', 'sm3h 0 5', 'sm3 0 44 0', 'scmd 3 0'),
              one(p5, 'smove 0 1', 'sm3h 0 5', 'sm3 0 44 3', 'sm3 0 6a 1', 'scmd 3 0'),
              one(p5, 'sm2w 128 ffffffff', 'sm2w 1a8 7', 'sm3 0 38 4', 'smove 0 0', 'sm3h 0 5', 'smove 1 1',
                  'sm3 1 38 8', 'smove 2 2', 'sm3 2 38 9', 'smove 3 2', 'smove 4 2', 'sm3 4 38 8', 'scmd 3 5'),
              one(p5, 'sm3 0 38 4', 'smove 0 0', 'sm3h 0 5', 'smove 1 1', 'sm3 1 38 1', 'smove 2 1', 'sm3 2 38 8',
                  'smove 3 2', 'sm3 3 38 2', 'smove 4 2', 'sm3 4 38 8', 'scmd 3 0'),
              one(p5, 'smove 0 1', 'smove 1 1', 'sm3h 1 5', 'sm3 1 44 3', 'smove 2 2', 'sm3h 2 5', 'sm3 2 44 3',
                  'sm3 2 6a 1', 'smove 3 2', 'sm3 3 40 6', 'sm3 3 44 2', 'sm3 3 38 4', 'smove 4 2', 'scmd 3 0'),
              one(p5, 'sm2w 128 60', 'sm2w 1a8 7', 'smove 0 1', 'sm3h 0 5', 'sm3 0 44 3', 'sm3 0 38 4', 'smove 1 2',
                  'sm3 1 38 c', 'scmd 3 0')]
    p77 = POPEN % 0x77   # every name the id 0x77 unless 'sid' gives it another
    # The choice of state (0x00257528) called alone: no engine; held; the engine's +0x25 at 3; the room's kind 8 or
    # 0x26 with the stream's info read or not (the loop's end from its words, either one larger, and wrapping), the
    # code's name or not; each of the table's names (@n, the n'th of 0x00711EB0, from the player's code.bin), the
    # kinds +0x38 0x40 and 0x100, each room kind at the edges of 2 to 5 and 0x16 to 0x17, the save object or none;
    # then the pause for a machine of the first list with kind 4 or 8, done once (+0x65)
    ch = lambda *ops: one(p77, 'bsing 4000', 'slab x', *ops)
    stream = lambda *words: ch('sscene 8', 'ssnd 0 0 1', 'sm3h 0 77', 'sstream ' + ' '.join(words), 'sm3c 0 77')
    cases += [one(p77, 'sm3c 0 5'), ch('sm3 0 6a 1', 'sm3c 0 5'), ch('seng 3', 'sm3c 0 5'),
              ch('sdemo 1', 'seng 3', 'sm3c 0 5'), ch('sscene 8', 'sm3c 0 5'),
              ch('sscene 8', 'ssnd 0 0 1', 'sm3h 0 5', 'sstream 1 0 7 0 0', 'sm3c 0 5'),
              ch('sscene 26', 'sdemo 1', 'ssnd 0 0 1', 'sm3h 0 77', 'sstream 1 1 3 10 100', 'sm3c 0 77'),
              stream('1', 'ff', '3', '500', '100'), stream('1', '80', 'ffff', '0', '5'),
              stream('1', '1', '12345', 'e2', '100'), stream('0', '1', '3', '10', '100'),
              ch('sscene 8', 'sm3h 0 77', 'sm3c 0 77')]
    cases += [ch('sid @%s 5' % n, *ops, 'sm3c 0 5') for n, ops in (
        ('6', ['ssave 1']), ('6', ['ssave 0']), ('6', []), ('a', ['ssave 1']), ('a', []), ('3', []), ('b', []),
        ('c', []), ('d', []), ('d', ['sscene 3']), ('d', ['sscene 16', 'sm3 0 38 100']), ('d', ['sscene 17']),
        ('d', ['sscene 2']), ('d', ['sscene 5']), ('d', ['sscene 6']), ('d', ['sscene 1']), ('d', ['sscene 15']),
        ('d', ['sscene 18']), ('d', ['sscene 3', 'srace 0 4 0 3']), ('7', []), ('8', []), ('1', ['ssave 0']),
        ('1', []), ('0', []))]
    cases += [ch('sm3 0 38 40', 'sm3c 0 5'), ch('sm3 0 38 40', 'sscene 3', 'sm3c 0 5'), ch('sm3c 0 5'),
              ch('sscene 3', 'sm3c 0 5'), ch('sscene 3', 'sm3 0 38 1', 'sm3c 0 5'),
              ch('sscene 4', 'sm3 0 38 2', 'sm3c 0 5'), ch('sscene 3', 'sm3 0 38 102', 'sm3c 0 5'),
              ch('sscene 7', 'sm3c 0 5'),
              ch('smove 1 0', 'sm3 1 38 4', 'sm3c 0 5'), ch('smove 1 0', 'sm3 1 38 8', 'sm3h 0 6', 'sm3c 0 5'),
              ch('smove 1 0', 'sm3 1 38 8', 'sm3h 0 6', 'sm3 0 65 1', 'sm3c 0 5'),
              ch('smove 1 0', 'sm3 1 38 3', 'sm3c 0 5'), ch('smove 1 0', 'smove 2 0', 'sm3 2 38 4', 'sm3c 0 5')]
    # The states' starts (0x0010CF7C's enter): the demo check and the credits with no demo and no engine (it faults),
    # a demo, the engine's +0x25 at 0 or 3; the race with none, +0x70 9, +0x2C0 -1, fractions under, at and over
    # 0.75, 0/0, 1/0, negative and rounded; the two with the save object or none, its +0x44 0 or not; the two boss
    # states' music
    cases += [one(p77, *ops, 'sm3st 0 %d' % st) for st in (2, 3) for ops in
              ([], ['sdemo 1'], ['bsing 4000'], ['bsing 4000', 'seng 3'], ['sdemo 1', 'bsing 4000'])]
    cases += [one(p77, *ops, 'sm3st 0 4') for ops in
              ([], ['srace 9 4 0 3'], ['srace 0 ffffffff ffffffff 3'], ['srace 0 4 0 3'], ['srace 0 2 0 1'],
               ['srace 0 4 0 5'], ['srace 0 0 0 0'], ['srace 0 0 0 1'], ['srace 0 fffffffc ffffffff 3'],
               ['srace 0 0 80000000 1'], ['srace 0 3000001 0 3000000'], ['srace 0 ffffffff 0 bfffffff'],
               ['srace 0 4 0 3', 'sm3st 0 0', 'sm3st 0 4'])]
    cases += [one(p77, *ops, 'sm3st 0 %d' % st) for st in (5, 6) for ops in ([], ['ssave 0'], ['ssave 2'])]
    cases += [one(p77, 'sscene 8', 'slab x', 'sm3st 0 9'), one(p77, 'sscene 8', 'slab x', 'sm3st 0 a')]
    # The third machine's start now (0x00258CF4): no id; started with a sound and without; the sound playing already;
    # another; a start info for +0x48 above 0, none for -1; refused
    n3 = lambda *ops: one(p77, 'bsing 4000', 'sscene 8', 'slab x', *ops)
    cases += [n3('sm3n 0 ffffffff'), n3('sm3 0 64 1', 'sm3h 0 5', 'sm3n 0 5'), n3('sm3 0 64 1', 'sm3n 0 5'),
              n3('sm3h 0 5', 'sm3n 0 5'), n3('sm3h 0 6', 'sm3n 0 5'), n3('sm3 0 48 3', 'sm3n 0 5'),
              n3('sm3 0 48 ffffffff', 'sm3n 0 5'), n3('ssnd 2 0 0', 'sm3n 0 5')]
    # Its start or wait (0x00258520): started; marked (+0x68, +0x69) with frames 0, 5 and -1; frames; none, with no
    # sound or one
    cases += [n3('sm3 0 64 1', 'sm3w 0 5'), n3('sm3 0 68 1', 'sm3w 0 0'), n3('sm3 0 69 1', 'sm3w 0 5'),
              n3('sm3 0 68 1', 'sm3w 0 ffffffff'), n3('sm3w 0 7'), n3('sm3w 0 0'), n3('sm3h 0 5', 'sm3w 0 0'),
              n3('sm3h 0 5', 'sm3w 0 80000000')]
    # The second machine's play (0x00294404): off (+0x1A4 0); with frames or a mark (played by name, the marks set
    # unless started); no such name; none of the three (played by id: no such id, started, refused)
    cases += [n3('sm2w 1a4 0', 'sm2q x 1 1 1'), n3('sm2q x 5 0 0'), n3('sm2q x 0 1 0'), n3('sm2q x 0 0 1'),
              n3('sm2q @2 ffffffff 0 0'), n3('smove 0 2', 'sm3h 0 77', 'sm3 0 64 1', 'sm2q x 0 1 1'),
              one(POPEN % 0xFFFFFFFF, 'sm2q x 1 0 0'), n3(*['smove %d 0' % k for k in range(8)], 'sm2q x 1 0 0'), one(POPEN % 0xFFFFFFFF, 'sm2q x 0 0 0'), n3('sm2q x 0 0 0'),
              n3('ssnd 2 0 0', 'sm2q x 0 0 0'), n3('sm2w 1a4 0', 'sm2q x 0 0 0')]
    # Its play by id (0x00293DC0): played already (not held); held, without and with the hold (stopped first); a
    # machine of the third list or the second; none free; refused; Link's object (0x0070FB60) with no +0x28, at 1.0,
    # and not (the sound's +0xE4 set, unless held)
    cases += [n3('smove 0 0', 'sm3h 0 77', 'sm2i 77 0'), n3('smove 0 0', 'sm3h 0 77', 'sm3 0 6a 1', 'sm2i 77 0'),
              n3('smove 0 0', 'sm3h 0 77', 'sm3 0 6a 1', 'sm2i 77 1'), n3('smove 0 2', 'sm3h 0 77', 'sm2i 77 0'),
              n3('smove 0 1', 'sm3 0 40 77', 'sm2i 77 1'), n3(*['smove %d 0' % k for k in range(8)], 'sm2i 77 0'),
              n3('ssnd 2 0 0', 'sm2i 77 0'), n3('slink 1 0', 'sm2i 77 0'), n3('slink 2 3f800000', 'sm2i 77 0'),
              n3('slink 2 0', 'sm2i 77 0'), n3('slink 2 0', 'sm2i 77 1'), n3('slink 0 0', 'sm2i 77 0'),
              n3('smove 0 0', 'smove 1 0', 'sm3h 1 5', 'sm3 1 6a 1', 'smove 2 0', 'sm3h 2 77', 'sm3 2 6a 1',
                 'sm2i 77 1'), n3('smove 0 0', 'sm2i 77 1')]
    # Its stop by id (0x00295D34): an empty list; all, or held ones only, at once or over frames; any id
    cases += [one(p77, 'sm2x 77 0 0')]
    playing = ('smove 0 0', 'sm3h 0 77', 'smove 1 0', 'sm3h 1 5', 'smove 2 0', 'sm3h 2 77', 'sm3 2 6a 1')
    cases += [one(p77, *playing, 'sm2x %s' % a) for a in ('77 0 0', '77 a 1', 'ffffffff 0 1', 'ffffffff 5 0')]
    # 0x00258ED4: no sound; a sound; held
    cases += [one(p77, 'sm3e 0 3e800000'), one(p77, 'sm3h 0 5', 'sm3e 0 3e800000'),
              one(p77, 'sm3h 0 5', 'sm3 0 6a 1', 'sm3e 0 3e800000')]
    # Made up: the second machine's lists with a count and nothing in them (0x00296D70, 0x00296A38), which their own
    # erase and push never leave; and only two nodes of its three (0x00293CF0, 0x00293DA0), so the third's ramp is
    # set through null
    cases += [one('sm2w 1c 1', 'sm2w 2c 1', 'sm2w 3c 1', 'scmd 3 0', 'scmd 3 5', 'scmd b 0'),
              (*ch('sm2w 164 2', 'sm3 0 38 40', 'sm3c 0 5'), 'fault@10c7f8'),
              (*one(p77, 'bsing 4000', 'sscene 2', 'slab x', 'sm2w 164 2', 'sm3 0 38 1', 'sm3c 0 5'), 'fault@10c7f8')]
    # The first machine's setBit (0x00259CC4, set_flag_of_96): a bit of the first word, then of the second (the
    # first word overwritten); -1 and 0x40; 0x3F and a negative
    cases += [one('sbit 3', 'sbit 21'), one('sbit ffffffff', 'sbit 40'), one('sbit 3f', 'sbit 80000000')]
    # The second machine's part (docs/sound.md, "The second machine's handlers"): command 12's four calls and the
    # indexes past them; command 10's mark over the first three lists; command 13's play held; command 2 past whether
    # the name plays: busy or not (the first list, the second and third lists' waiting machines, held or not), the stop
    # and the play; the states' handlers and the calls alone; 0x0058791C; and command 0's pool test (the user
    # parameter's bit 2). 'popen c' and the prepare give the sound players 4, 8, 9 and 10 their volume ramps.
    vol = ['popen c 1 5 0 0 0 0 0', 'pprep 100000', 'ssnd 0 0 1']
    m0 = ['smove 0 0', 'sm3h 0 5']
    cases += [one(*vol, *m0, 'scmd c 0', 'scmd c 1', 'scmd c 2', 'scmd c 3', 'scmd c 4', 'scmd c ffffffff'),
              one(*vol, 'smove 1 0', 'sm3h 1 7', *m0, 'scmd c 0', 'scmd c 1', 'scmd c 2', 'scmd c 3'),
              one(*vol, 'sid #2 7', 'sid #6 7', 'sid #7 7', *m0, 'scmd c 0', 'scmd c 1', 'scmd c 2', 'scmd c 3'),
              one(p5, 'scmd c 0', 'scmd c 1', 'scmd c 2', 'scmd c 3'),
              one(p5, 'smove 0 0', 'sm3h 0 5', 'smove 1 1', 'sm3h 1 5', 'smove 2 2', 'sm3h 2 5', 'smove 3 2',
                  'sm3h 3 7', 'smove 4 3', 'sm3h 4 5', 'scmd a 1', 'scmd a 5'),
              one(POPEN % 0xFFFFFFFF, 'smove 0 0', 'sm3h 0 5', 'scmd a 1'),
              one(*vol, 'slab x', 'bsing 4000', 'sscene 0', 'smove 0 0', 'sm3h 0 5', 'smove 1 0', 'sm3 1 6a 1', 'sm3h 1 5', 'smove 2 0',
                  'smove 3 0', 'sm3h 3 6', 'sm3 3 64 0', 'scmd d 0', 'scmd d 0'),
              one(*vol, 'slab x', 'bsing 4000', 'sscene 0', 'smove 0 0', 'sm3h 0 5', 'sm3 0 66 1', 'scmd d 0'), one(*vol, 'slab x', 'bsing 4000', 'sscene 0', 'scmd d 0'),
              one(p5, 'sm2w 1a4 0', 'smove 0 0', 'sm3h 0 5', 'scmd d 0'),
              one(POPEN % 0xFFFFFFFF, 'scmd d 0'),
              one(p5, *[op for a in range(1, 13) for op in ('scmd 2 %x' % a,)]),
              one(p5, 'smove 0 0', 'sm3h 0 9', *['scmd 2 %x' % a for a in range(1, 13)]),
              one(p5, 'smove 0 0', 'sm3 0 6a 1', 'sm3h 0 9', 'smove 1 2', 'sm3 1 40 5', 'sm3 1 44 3', 'sm2h 540988',
                  'sm3 1 6a 1', 'sm2h 540988', 'smove 2 1', 'sm3 2 40 5', 'sm3 2 44 3', 'sm2h 540988',
                  'sm3 2 44 0', 'sm2h 540988', 'sm3 2 64 1', 'sm3 2 44 3', 'sm2h 540988', 'scmd 2 1'),
              one(p5, 'smove 0 1', 'sm3 0 40 5', 'sm3 0 44 3', 'scmd 2 3', 'smove 1 2', 'sm3h 1 6', 'sm3 1 44 2',
                  'sm2h 540988', 'sm3 1 6a 1', 'sm2h 540988', 'sm3 0 6a 1', 'sm2h 540988'),
              one(p5, 'smove 0 2', 'smove 3 2', 'smove 1 1', 'sm3 1 6a 1', 'sm3h 1 6', 'sm3 1 44 3', 'smove 2 1', 'sm2h 540988',
                  'scmd 2 4'),
              one(p5, 'scmd 2 0'), one(p5, 'smove 0 0', 'sm3h 0 9', *_room(7, 0), 'scmd 2 0')]
    # the states' handlers: PlayerDown with +0x1A5 clear or set, the sound in the pool or not, the archive lacking it;
    # PlayerDownResurge with Link's byte clear or set, with and without the players' ramps
    cases += [one(*vol, 'slab x', 'bsing 4000', 'sscene 0', 'sm2st 1', 'sm2h 295abc', 'sm2w 1a5 1', 'sm2h 295abc', 'sm2h 295abc'),
              one(*vol, 'sm2st 1', 'sm2w 1a5 1', 'sid ! 9', 'spool 1 9 0 0', 'sm2h 295abc', 'sm2s !', 'sm2s #8'),
              one(p5, 'sm2st 1', 'sm2w 1a5 1', 'sid ! 9', 'spool 0 0 9 1', 'sm2h 295abc'),
              one(p5, 'sm2st 1', 'sm2w 1a5 1', 'sid ! 9', 'spool 0 0 9 0', 'spool 1 8 0 0', 'sm2h 295abc'),
              one(p5, 'slab x', 'bsing 4000', 'sscene 0', 'sm2st 1', 'sm2w 1a5 1', 'sid ! ffffffff', 'spool 1 5 0 0', 'sm2h 295abc', 'sm2s !'),
              one(p5, 'slab x', 'bsing 4000', 'sscene 0', 'sm2st 1', 'sm2w 1a5 1', 'sid ! 9', 'spool 0 0 8 1', 'sm2h 295abc'),
              one(*vol, 'sm2st 2', 'slink 1 0', 'slinkd 0', 'sm2h 296434', 'slinkd 1', 'sm2h 296434', 'sm2h 296434'),
              one('popen 5 1 5 0 0 0 0 0', 'pprep 100000', 'sm2st 2', 'slink 1 0', 'slinkd 80', 'sm2h 296434'),
              one(p5, 'sm2st 2', 'slink 1 0', 'slinkd 1', 'sm2h 296434'),
              one(p5, 'slink 1 0', 'sm2h 296434'), one(p5, 'slink 0 0', 'sm2h 296434')]
    # the calls alone, each with the name first, second or nowhere in the first list
    calls = ['sm2h 2960b4', 'sm2h 29699c', 'sm2h 2968e0', 'sm2h 296844']
    cases += [one(*vol, *m0, *calls), one(*vol, 'smove 1 0', 'sm3h 1 6', *m0, 'sid #2 5', 'sid #6 6', *calls),
              one(p5, 'sid #2 7', 'sid #6 7', 'sid #7 7', *m0, *calls), one(p5, *calls)]
    # command 0 with the user parameter's bit 2: the pool holding the sound (in use by its handle or +0x109, by +0xE0)
    # or not
    cases += [one(p5, 'sinfo 4000003 4', 'spool 1 5 0 0', 'scmd 0 3'),
              one(p5, 'sinfo 4000003 4', 'spool 0 0 5 1', 'scmd 0 3'),
              one(p5, 'sinfo 4000003 4', 'spool 0 0 5 0', 'spool 1 6 0 0', 'scmd 0 3'),
              one(p5, 'sinfo 4000003 4', 'scmd 0 3'), one(p5, 'sinfo 4000003 c', 'scmd 0 3')]
    # The room's music (0x0053900C, 0x00539000): command 8 played through (the name found) or not, and row 0 of
    # commands 2, 4, 7 and 10; command 2's name playing (it ends) or not (on to 0x00540980)
    demo = _room(8, 0) + ['slab x']
    cases += [one(p5, *demo, 'scmd 8 3'), one(POPEN % 0xFFFFFFFF, *demo, 'scmd 8 3'),
              one(p5, *demo, 'scmd 4 0'), one(p5, *demo, 'scmd 7 0'), one(p5, *demo, 'scmd a 0'),
              one(p5, *demo, 'smove 0 0', 'sm3h 0 5', 'scmd 2 0', 'scmd 2 5'),
              one(p5, *demo, 'scmd 2 0'), one(p5, *demo, 'scmd 2 5'),
              one(POPEN % 0xFFFFFFFF, *demo, 'scmd 2 0', 'scmd 4 0', 'scmd 7 0', 'scmd a 0')]
    # The third machine's per-frame handlers (docs/sound.md, "The third machine's handlers"), each called alone on
    # machine 0 (1 for EventTriforce) with a stream sound in its handle. The actor kinds ('ka', 'kb', 'kz') and the
    # credits' stream points are read from the player's code.bin; the points are passed (0x7FFFFFFF) or not (0).
    h = [p5, 'ssnd 0 0 1', 'sm3h 0 5']
    # Race: at 0.75 (then past step 0), below it, the race over (+0x70 9), no race object
    cases += [one(*h, 'srace 0 64 0 4b', 'sm3x 0 25915c', 'sm3x 0 25915c'), one(*h, 'srace 0 64 0 4a', 'sm3x 0 25915c'),
              one(*h, 'srace 9 64 0 64', 'sm3x 0 25915c'), one(*h, 'srace ffffffff', 'sm3x 0 25915c')]
    # DungionCastle: the first machine in state 30 or not, Link's +0x1C value below 1.0 (a negative one too) or not, the
    # room's music and the stopped name found or not
    dc = [*h, 'slab x', 'bsing 4000', *_room(8, 0), 'slink 1 0']
    cases += [one(*dc, 'sm1w 3c 1e', 'slinkh 3f000000', 'smove 1 0', 'sm3h 1 6', 'smove 2 0', 'sm3h 2 5', 'smove 3 1',
                  'sm3h 3 6', 'smove 4 1', 'sm3h 4 5', 'smove 5 2', 'sm3h 5 6', 'smove 6 2', 'sm3h 6 5', 'sm3x 0 2585a0'),
              one(*dc, 'sm1w 3c 1e', 'slinkh 3f000000', 'smove 3 1', 'sm3h 3 6', 'sm3 3 44 1', 'smove 4 1', 'sm3h 4 5',
                  'sm3 4 44 1', 'smove 5 2', 'sm3h 5 6', 'sm3 5 44 1', 'smove 6 2', 'sm3h 6 5', 'sm3 6 44 1',
                  'sm3x 0 2585a0'),
              one(*dc, 'sm1w 3c 1e', 'slinkh 3f800000', 'sm3x 0 2585a0'),
              one(*dc, 'sm1w 3c 1e', 'slinkh bf800000', 'sm3x 0 2585a0'),
              one(*dc, 'sm1w 3c 1d', 'slinkh 3f000000', 'sm3x 0 2585a0'),
              one(POPEN % 0xFFFFFFFF, 'ssnd 0 0 1', 'sm3h 0 5', *dc[3:], 'sm1w 3c 1e', 'slinkh 3f000000',
                  'sm3x 0 2585a0'),
              one(*dc, 'sm1w 3c 1e', 'sm3x 0 2585a0'), one(*h, 'slink 0 0', 'sm1w 3c 1e', 'sm3x 0 2585a0')]
    # EventTriforce: Link's +0x1C value at and around 8.0 and 18.0, NaN and -inf; the 15th music name playing held (machine
    # 0) or not through steps 0 to 2; no sound in the handle; a name the archive lacks; no Link, no +0x1C
    tri = [p5, 'ssnd 0 0 1', 'slink 1 0', 'smove 1 1', 'sm3h 1 6']
    held = ['smove 0 0', 'sm3 0 6a 1', 'sm3h 0 5']
    cases += [one(*tri, 'slinkh %s' % v, 'sm3x 1 25862c')
              for v in ('41a00000', '41900001', '41900000', '41400000', '41000001', '41000000', '40000000', '7fc00000',
                        'ff800000', '80000000')]
    cases += [one(*tri, *held, 'slinkh 41400000', 'sm3x 1 25862c', 'sm3x 1 25862c', 'sm3 0 6a 0', 'sm3x 1 25862c',
                  'sm3x 1 25862c'),
              one(p5, 'slink 1 0', *held, 'slinkh 40000000', 'sm3x 1 25862c'),
              one(POPEN % 0xFFFFFFFF, *tri[1:], 'slinkh 40000000', 'sm3x 1 25862c', 'sm3 1 3c 1', 'sm3x 1 25862c'),
              one(*tri, 'sm3x 1 25862c'), one(*tri, 'slink 0 0', 'sm3x 1 25862c')]
    # BossMediumGanon2nd and its event: past step 1 or not; no stream; the stream before the point, at it and around
    # the 0x442 samples after each period; a negative position and the largest; the name lacking; +0x1A4 clear
    boss = [*h, 'slab x', 'bsing 4000', 'sscene 0', 'sm3 0 3c 1']
    for f, ps in (('258890', ('1000', '33980', '39a63', '39e63', '39da4', '39da5', 'fffffffb', '7fffffff')),
                  ('258b6c', ('ffffff00', '0', '2a9f', '2ee0', '2ee1', '7fffffff'))):
        cases += [one(*boss, 'spos %s' % p, 'sm3x 0 %s' % f) for p in ps]
        cases += [one(*boss, 'sm3 0 3c 0', 'sm3x 0 %s' % f), one(*boss, 'ssnd 0 0 0', 'sm3x 0 %s' % f, 'sm3x 0 %s' % f),
                  one(POPEN % 0xFFFFFFFF, *boss[1:], 'ssnd 0 0 0', 'sm3x 0 %s' % f),
                  one(*boss, 'sm2w 1a4 0', 'ssnd 0 0 0', 'sm3x 0 %s' % f)]
    # 0x002589F8: +0x67 clear; no demo and the engine's +0x25 not 3 (back to state 0); close enough; too far ahead
    # (counted, with and without `count`, the 15th); paused (+0x65, +0x66, the archive player's +0x148); the largest
    # rate and frame count (the products wrap); no sound to let go; no engine
    lp = [*h, 'bsing 4000', 'sm3 0 67 1']
    close = ['sdemo 1', 'sm3 0 62 3c', 'ssysw 68 3c']
    cases += [one(*h, 'sm3l 0 0 1'), one(*lp, 'seng 0', 'sm3st 0 2', 'sm3l 0 0 1'),
              one(*lp, *close, 'sm3l 0 3d 1', 'sm3l 0 3d 1'), one(*lp, *close, 'sm3l 0 3e 1'),
              one(*lp, *close, 'sm3l 0 3f 1', 'sm3l 0 64 0', 'sm3l 0 64 1'),
              one(*lp, 'seng 3', 'sm3 0 62 3c', 'ssysw 68 3c', 'sm3 0 5c e', 'sm3l 0 64 1'),
              one(*lp, 'sdemo 1', 'sm3 0 65 1', 'sm3l 0 7fffffff 1', 'sm3l 0 0 1'),
              one(*lp, 'sdemo 1', 'sm3 0 66 1', 'sm3l 0 7fffffff 1', 'sm3l 0 0 1'),
              one(*lp, 'sdemo 1', 'sp24 1', 'sm3l 0 7fffffff 1', 'sm3l 0 0 1'),
              one(*lp, 'sdemo 1', 'sm3 0 62 ffff', 'ssysw 68 80000000', 'sm3 0 54 1', 'sm3l 0 80000000 1',
                  'sm3l 0 7fffffff 1'),
              one(p5, 'bsing 4000', 'sm3 0 67 1', 'seng 0', 'sm3l 0 0 1'), one(*h, 'sm3 0 67 1', 'sm3l 0 0 1')]
    # DemoFrameCheck: no stream; the stream gone back past +0x58 with +0x6B set, +0x50 after +0x58, not gone back;
    # with the loop's check
    df = list(h)
    cases += [one(*df, 'ssnd 0 0 0', 'sm3x 0 2587a8'),
              one(*df, 'spos 100', 'sm3x 0 2587a8', 'sm3 0 6b 1', 'spos 80', 'sm3x 0 2587a8'),
              one(*df, 'sm3 0 6b 1', 'sm3 0 50 200', 'sm3 0 58 100', 'spos 80', 'sm3x 0 2587a8'),
              one(*df, 'sm3 0 6b 1', 'sm3 0 58 100', 'spos 100', 'sm3x 0 2587a8'),
              one(*df, 'bsing 4000', 'sdemo 1', 'sm3 0 67 1', 'spos 100', 'sm3x 0 2587a8')]
    # StaffCredit: the engine's +0x25 not 3; no scene; no +0x14; the credits in state 3 with +0x169 set past the
    # point (moved to 4, then not again), before it, +0x169 clear, at the last point and past the twelve; no stream
    sc = [*h, 'bsing 4000', 'sm3st 0 2']
    cr = [*sc, 'seng 3', 'sscene 0']
    cases += [one(*sc, 'seng 0', 'sm3x 0 2583e4'), one(*sc, 'seng 3', 'sscene ffffffff', 'sm3x 0 2583e4'),
              one(*cr, 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'spos 7fffffff', 'sm3x 0 2583e4', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'spos 0', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 0', 'spos 7fffffff', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'sm3 0 3c b', 'spos 7fffffff', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'sm3 0 3c c', 'spos 7fffffff', 'sm3x 0 2583e4'),
              one(*cr, 'ssnd 0 0 0', 'scred 3 1', 'sm3x 0 2583e4'), one(*h, 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'sm3 0 6b 1', 'sm3 0 58 100', 'spos 80', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'sm3 0 6b 1', 'sm3 0 50 200', 'sm3 0 58 100', 'spos 80', 'sm3x 0 2583e4'),
              one(*cr, 'scred 3 1', 'sm3 0 6b 1', 'sm3 0 58 100', 'spos 100', 'sm3x 0 2583e4')]
    # EventZora: no save object; +0x44 set with +0x60's bit 1: the actor counted by +0x2E0, by Link's +0x2C or by the
    # virtual (yes, no), another kind, a null slot, an actor passed over, no actors, Link with no +0x2C, no world;
    # then +0x60 2; +0x44 clear with +0x60 2 (crossed back, then not again) and 1
    zw = ['sworld 0']
    cases += [one(*h, 'ssave ffffffff', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', *zw, 'sactor 0 kz 0 2 0', 'sm3x 0 25808c', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', *zw, 'sactor 0 5 0 2 0', 'sactor 2', 'sactor 0 kz 1 2 0', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'ssavev 0', *zw, 'sactor 0 kz 0 0 7', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'ssavev 1', *zw, 'sactor 1 kz 0 0 7', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'slink 1 0', 'slinkc 7', *zw, 'sactor 0 kz 0 0 7', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'ssavev 0', 'slink 1 0', 'slinkc 8', *zw, 'sactor 0 kz 0 0 7', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'slink 1 0', *zw, 'sactor 0 kz 0 0 7', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', *zw, 'sm3x 0 25808c'), one(*h, 'ssave 1', 'sworld ffffffff', 'sm3x 0 25808c'),
              one(*h, 'ssave 1', 'sm3 0 60 2', 'sm3x 0 25808c'),
              one(*h, 'ssave 0', 'sm3 0 60 2', 'sm3 0 6c 1', 'sm3x 0 25808c', 'sm3x 0 25808c')]
    # BardSong: no world; one of its two actors or none; both with no save object; +0x44 set: the first counted, the
    # second counted (of the class or not, when it is not taken as none); +0x60 2; +0x44 clear with +0x60 2 and 1.
    # Once both actors are there it goes on through both actors' sounds (0x001507D8) and the records.
    bw = ['sworld 0', 'sactor 1 ka 0 0 0', 'sactor 1 kb 0 0 0']
    cases += [one(*h, 'sworld ffffffff', 'sm3x 0 257a68'), one(*h, 'sworld 0', 'sactor 1 ka 0 0 0', 'sm3x 0 257a68'),
              one(*h, 'sworld 0', 'sactor 1 kb 0 0 0', 'sm3x 0 257a68'), one(*h, 'sworld 0', 'sm3x 0 257a68'),
              one(*h, 'ssave ffffffff', *bw, 'sm3x 0 257a68'),
              one(*h, 'ssave 1', 'slink 0 0', 'ssavev 0', 'sworld 0', 'sactor 0 ka 0 0 0', 'sactor 1 kb 0 2 0',
                  'sm3x 0 257a68'),
              one(*h, 'ssave 1', 'slink 0 0', 'ssavev 0', 'sworld 0', 'sactor 0 ka 0 0 0', 'sactor 0 kb 0 2 0',
                  'sm3x 0 257a68'),
              one(*h, 'ssave 1', 'sworld 0', 'sactor 0 ka 0 2 0', 'sactor 0 kb 0 0 0', 'sm3x 0 257a68'),
              one(*h, 'ssave 1', 'sm3 0 60 2', *bw, 'sm3x 0 257a68'),
              one(*h, 'ssave 0', 'sm3 0 60 2', *bw, 'sm3x 0 257a68'), one(*h, 'ssave 0', *bw, 'sm3x 0 257a68')]
    # The first machine's dungeon handlers (docs/sound.md, "The first machine's dungeon handlers"), on the sound system's
    # first machine. +0xD8's word puts +0xD9 and +0xDA (0x100, 0x10000). The texts ('%n') and field names ('&nn') are
    # read from the player's code.bin.
    d1 = [p5, 'slink 1 0', 'slink14 0', 'sscene 0 0 0']
    east, wind, hera, castle, hyrule = 'sm1x 259d28', 'sm1x 25a258', 'sm1x 259e44', 'sm1x 25a668', 'sm1x 25a4b0'
    # DungeonEast and DungeonWind: nothing; +0xD9 with no Link, Link's +0x14 at 0x62, the sound lacking, the ring's
    # player test (3, 5 to 7 with +0x85 and without, 2, 8), an entry of the list that is the sound (0x001E0090) or
    # a free one (0x002DEB34), taken by the record; +0xDA with +0xD9 and without, the volumes by room kind and the
    # machine's +0x3C
    cases += [one(*d1, 'sm1w d8 0', east), one(*d1, 'slink 0 0', 'sm1w d8 100', east),
              one(*d1, 'slink14 62', 'sm1w d8 100', wind), one(*d1, 'sid %0 ffffffff', 'sm1w d8 100', east),
              one(*d1, 'slink14 ffffffff', 'sm1w d8 100', east)]
    for player, ring in (('4000003', '0 0'), ('4000005', '0 1'), ('4000006', '0 0'), ('4000007', '0 1'),
                         ('4000002', '0 1'), ('4000008', '0 1'), ('4000004', '0 1')):
        cases.append(one(*d1, 'sinfo %s 0' % player, 'sring %s' % ring, 'sm1w d8 100', east))
    cases += [one(*d1, 'sringl 1 5 0 0 0', 'sm1w d8 100', wind), one(*d1, 'sringl 1 6 0 0 0', 'sm1w d8 100', wind),
              one(*d1, 'sm1w d8 10000', east, east), one(*d1, 'sid %0 ffffffff', 'sm1w d8 10100', east),
              one(*d1, 'sid %1 ffffffff', 'sm1w d8 10100', wind),
              one(*d1, 'sringl 1 6 0 0 0', 'sringl 1 5 0 0 0', 'sm1w d8 100', east)]
    for kind in (0, 1, 2, 3, 4, 5, 6, 8, 9, 0x10, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1B, 0x7F, 0xFF):
        cases.append(one(*d1[:3], 'sscene %x 0 0' % kind, 'sm1w 3c 30', 'sm1w d8 10000', east))
    for state in (0, 2, 3, 7, 8, 9, 0xA, 0xB, 0x16, 0x17, 0x18, 0x21, 0x22):
        cases.append(one(*d1[:3], 'sscene 30 0 0', 'sm1w 3c %x' % state, 'sm1w d8 10000', wind))
    cases.append(one(p5, 'slink 1 0', 'sm1w d8 10000', 'sscene ffffffff', east))
    # The record's volume (an entry set by hand, its states drawn directly): +0x4C at the clamps
    # and between, the entry's +0x100 below the volume with +0x108 clear and set, +0x110 set, a NaN +0x100, no
    # handle's sound; DungeonCastle and DungeonHera with the music busy or not, of kind 0x10 or not
    rec = [*d1, 'sid %2 ffffffff', 'sid %3 ffffffff', 'sringl 1 5 0 0 0', 'srec 0']
    for v, extra in (('-14', []), ('0', []), ('5', []), ('a', []), ('14', []),
                     ('5', ['sentv 0 3f800000 0 0']), ('5', ['sentv 0 3f800000 1 1']), ('5', ['sentv 0 0 0 1']),
                     ('5', ['sentv 0 7fc00000 0 0'])):
        cases.append(one(*rec, *extra, 'sm1w 4c %s' % v, 'sm1w d8 100', castle))
    cases += [one(*d1, 'sid %2 ffffffff', 'sringl 0 5 0 0 0', 'srec 0', 'sm1w d8 100', castle),
              one(*d1, 'sid %2 ffffffff', 'sringl 0 5 0 0 0', 'sentv 0 3f800000 0 0', 'srec 0', 'sm1w d8 100', castle),
              one(*d1, 'slab x', 'bsing 4000', 'sid %3 ffffffff', 'sm1w d8 100', hera),
              one(*d1, 'sid %2 ffffffff', 'sm1w d8 100', 'sm1w 4c 3', castle),
              one(*rec, 'smove 0 0', 'sm3h 0 5', 'sm1w 4c 3', 'sm1w d8 100', castle),
              one(*rec, 'smove 0 0', 'sm3h 0 5', 'sm1w 4c 3', 'sm1w d8 0', castle),
              one(*rec, 'smove 0 0', 'sm3h 0 5', 'sm1w d8 10100', castle),
              one(*rec, 'smove 0 0', 'sm3h 0 5', 'sm1w d8 10000', castle),
              one(*rec, 'sm1w d8 10000', 'sscene 15 0 0', 'sm1w 3c 16', castle)]
    # DungeonHera: the field's 16th name playing (no record) or not; the music busy, of kind 0x10 or not; no save,
    # the save's flag 0x172; the map's flag 0x17 (bank 1) set: +0xDA clear (it ends), the dungeon's name (+0xD9)
    # or the room's music playing or not; clear: +0x4C past +0x50 from 13 or not
    hr = [*rec, 'slab x', 'bsing 4000', 'ssave 0', 'smap1 2 8 10 8 0 0 0 0 0 0 0 0', 'sscene 8 0 0']
    cases += [one(*hr, 'sid &0f 7', 'smove 0 0', 'sm3h 0 7', 'sm1w d8 100', hera),
              one(*hr, 'sm1w 4c 5', 'sm1w d8 100', hera),
              one(*hr, 'smove 0 0', 'sm3h 0 6', 'sm1w 4c 5', 'sm1w d8 100', hera),
              one(*hr, 'smove 0 0', 'sm3h 0 6', 'sm3 0 38 10', 'sm1w 4c 5', 'sm1w d8 100', hera),
              one(*hr, 'smove 0 0', 'sm3h 0 6', 'sm1w 4c 5', 'sm1w d8 0', hera),
              one(*hr, 'smove 0 0', 'sm3h 0 6', 'sm1w d8 0', hera),
              one(*hr, 'ssave ffffffff', 'sm1w d8 10100', hera),
              one(*hr, 'sflag 172 1', 'sm1w d8 10100', hera),
              one(*hr, 'smap1 ffffffff', 'sm1w d8 10100', hera),
              one(*hr, 'smap1 1', 'sm1w d8 10100', hera),
              one(*hr, 'smapb 1 17', 'sm1w d8 100', hera),
              one(*hr, 'smapb 1 16', 'sm1w 4c d', 'sm1w d8 10100', hera),
              one(*hr, 'smapb 1 17', 'sm1w d8 10100', hera),
              one(*hr, 'smapb 1 17', 'sid &0f 7', 'smove 0 0', 'sm3h 0 7', 'sm1w d8 10100', hera),
              one(*hr, 'smapb 1 17', 'sm1w d8 10000', hera),
              one(*hr, 'smapb 1 17', 'sid x 7', 'smove 0 0', 'sm3h 0 7', 'sm1w d8 10000', hera),
              one(*hr, 'smapb 1 17', 'smove 0 0', 'sm3h 0 5', 'sm1w d8 10000', hera),
              one(*hr, 'sm1w 4c d', 'sm1w 50 c', 'sm1w d8 10000', hera),
              one(*hr, 'sm1w 4c d', 'sm1w 50 d', 'sm1w d8 10000', hera),
              one(*hr, 'sm1w 4c c', 'sm1w 50 0', 'sm1w d8 10000', hera),
              one(*hr, 'sm1w 4c 7fffffff', 'sm1w 50 80000000', 'sm1w d8 10000', hera),
              one(*hr, 'sm1w 4c d', 'sm1w d8 0', hera)]
    # The dungeon's name by the room's kind (through DungeonHera's flag-clear path): each target of the jump table,
    # kind 21 with the save's flag 0x2D2 set or clear, kind -1 (none) and 22 and up
    for kind, extra in ((0, []), (1, []), (9, []), (0xC, []), (0x15, []), (0x15, ['sflag 2d2 1']), (0x16, []),
                        (0x7F, []), (0xFF, [])):
        cases.append(one(*hr, 'sscene %x 0 0' % kind, *extra, 'sm1w 4c d', 'sm1w d8 0', hera))
    # CastleHyrule: +0x44 at +0x48; not 3 (+0x58 cleared); 3 with the field's tenth name lacking, playing unheld in
    # the first list, waiting in the third or second (held or not), or not; Link's value at and past 4.0, negative,
    # no Link, no +0x1C
    cy = [*d1, 'sbit ffffffff', 'sm1w 44 3']
    cases += [one(*d1, 'sbit ffffffff', 'sm1w 44 3', 'sm1w 48 3', hyrule), one(*d1, 'sbit ffffffff', 'sm1w 44 2', hyrule),
              one(*cy, 'sid &09 ffffffff', hyrule), one(*cy, hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', 'slinkh 40800001', hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', 'slinkh 40800000', hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', 'slinkh c0800000', hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', 'sm3 0 6a 1', 'slinkh 40800001', hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', 'slink 0 0', hyrule),
              one(*cy, 'smove 0 0', 'sm3h 0 5', hyrule)]
    for l in (1, 2):
        cases += [one(*cy, 'smove 0 %d' % l, 'sm3h 0 5', 'sm3 0 44 1', 'slinkh 40800001', hyrule),
                  one(*cy, 'smove 0 %d' % l, 'sm3h 0 5', 'sm3 0 44 1', 'sm3 0 6a 1', 'slinkh 40800001', hyrule),
                  one(*cy, 'smove 0 %d' % l, 'sm3h 0 5', 'slinkh 40800001', hyrule),
                  one(*cy, 'smove 0 %d' % l, 'sm3h 0 6', 'sm3 0 44 1', 'slinkh 40800001', hyrule),
                  one(*cy, 'smove 0 %d' % l, 'sm3h 0 6', 'sm3 0 44 1', 'smove 1 %d' % l, 'sm3h 1 5', 'sm3 1 44 1',
                      'slinkh 40800001', hyrule)]
    # 0x005822A0 alone: each bank with its flag set and clear, the id 0, bank 5, banks 1 to 3 with no +0x40 and bank
    # 1 with no +0x40's +0x10, bank 4 with the save's flag and with no save
    fl = [p5, 'ssave 0', 'smap1 2']
    for bank in (0, 1, 2, 3):
        top = {0: '3f', 1: '1f'}.get(bank, 'ff')   # each set's last flag (bank 0 holds 64, bank 1 the row's 32)
        cases += [one(*fl, 'smapb %d 21' % bank, 'sflagof 21 %d' % bank, 'sflagof 20 %d' % bank, 'sflagof %s %d' % (top, bank))]
    cases += [one(*fl, 'smapb 0 0', 'sflagof 0 0', 'sflagof 1 5', 'sflagof 1 ffffffff'),
              one(*fl, 'sflag 172 1', 'sflagof 10172 4', 'sflagof 171 4'), one(p5, 'smap1 2', 'sflagof 172 4'),
              one(p5, 'smap1 0', 'sflagof 1 1'), one(p5, 'smap1 0', 'sflagof 1 2'), one(p5, 'smap1 0', 'sflagof 1 3'),
              one(p5, 'smap1 1', 'sflagof 1 1'),
              # past a set into the next of the run: bank 3 into +0x13C and +0x15C, bank 2 into +0x15C, bank 0's last
              one(*fl, 'smapb 2 2c', 'smapb 2 17f', 'smapb 0 3f', 'sflagof 12c 3', 'sflagof 12b 3', 'sflagof 27f 3',
                  'sflagof 17f 2', 'sflagof 17e 2', 'sflagof 3f 0', 'sflagof 3e 0')]
    # Bank 1 is the current row's +0x1C (row 0 of 'smap1 2's four), and the setter 0x001BB754: an id of 32 or more
    # reaches the next rows' group (word 1, 9, ...) and +0x1C (word 8, 16, 24); a row's strings (words 2 to 7) and past
    # the fourth row (word 25) are ours' stops (FIX (A)); the setter with no current row faults on both sides.
    cases += [one(*fl, 'sflagset 5 1', 'sflagof 5 1', 'sflagof 4 1', 'sflagset 5 0', 'sflagof 5 1'),
              one(*fl, 'sflagset 103 1', 'sflagof 103 1', 'sflagof 3 1', 'sflagof 23 1', 'sflagof 102 1', 'sflagset 31f 1',
                  'sflagof 31f 1', 'sflagof 11f 1'),
              one(*fl, 'sflagset 27 1', 'sflagof 27 1', 'sflagof 7 1', 'sflagof 107 1', 'sflagset 13f 1', 'sflagof 13f 1',
                  'sflagset 27 0', 'sflagof 27 1'),
              (NORMAL, [*fl, 'sflagof 40 1'], 'ours@0052a088'), (NORMAL, [*fl, 'sflagof ff 1'], 'ours@0052a088'),
              (NORMAL, [*fl, 'sflagof 320 1'], 'ours@0052a088'), (NORMAL, [*fl, 'sflagset 40 1'], 'ours@1bb76c'),
              (NORMAL, [*fl, 'sflagset 320 0'], 'ours@1bb76c'),
              (NORMAL, [p5, 'smap1 1', 'sflagset 1 1'], 'fault@1bb76c')]
    cases += _entry_cases(one, p5)
    startup_run.run(c, 'startup_sound_commands', cases, waive=SCMD_WAIVE, functions=_scmd_functions())


def _entry_cases(one, p5):
    """The sound entries (docs/sound.md, "The sound entries"), each function called alone with the entry ops."""
    s0 = [p5, 'sring 1', 'ssnd 0 0 1']
    w0 = [*s0, 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 ka 0 0 7', 'sactor 0 kb 0 0 9', 'sid x 5']
    o4 = ['sobj 0 4a 1', 'sobj 0 49 1']
    cases = []
    # The ring's start by id: an empty list (a new entry held), held again by the list's entry, another sound beside
    # it, a hold that fails (the new entry given back), the same sound whose hold fails (the entry kept); with +0x84
    # clear, each player, +0x85 clear and set
    cases += [one(*s0, 'sring1 5', 'sring1 5', 'sring1 6', 'ssnd 3 0 1', 'sring1 7', 'sring1 5'),
              one(*s0, 'sring 0 0', *[x for p in ('4000003', '4000002', '4000005', '4000004', '4000001')
                                      for x in ('sinfo %s 0 0' % p, 'sring1 5')], 'sring 0 1', 'sinfo 4000002 0 0',
                  'sring1 6')]
    # The hold's groups: none, 0x40 (a group named from the label, found and not), 0x20, found by a second entry, an
    # entry held twice, a group found by id beside another, an entry held in a group then begun (stopped). An entry is
    # begun once after its take: begun twice it is pushed on +0x44's list while still in it, and the list loops.
    cases += [one(*s0, 'sinfo 4000002 0 0', 'sehold 0 5', 'sehold 0 6', 'sehold 0 6'),
              one(*s0, 'slab x', 'sid x_PLAY 9', 'sinfo 4000002 40 0', 'sehold 0 5', 'sehold 1 5', 'sgmark 0 10',
                  'sgmark 0 4'),
              one(*s0, 'slab x', 'sid x_PLAY ffffffff', 'sinfo 4000002 40 0', 'sehold 0 5'),
              one(*s0, 'sinfo 4000002 20 0', 'sehold 0 5', 'sehold 1 5', 'sinfo 4000002 60 0', 'sehold 2 6'),
              one(*s0, 'sinfo 4000002 20 0', 'sehold 0 5', 'sehold 1 6', 'sebegin 0 5', 'sebegin 2 6')]
    # The groups run out (0x20 of them): for a hold with 0x20 and 0x40, and for a begin with each kind
    holds = ['sehold %x %x' % (i, i + 1) for i in range(0x20)]
    cases += [one(*s0, 'ssnd 1 0 1', 'sinfo 4000002 20 0', *holds, 'sehold 20 21', 'sinfo 4000002 40 0',
                  'sehold 21 30'),
              one(*s0, 'ssnd 1 0 1', 'sinfo 4000002 20 0', *holds, 'sinfo 4000002 0 7e3f00', 'sebegin 20 30',
                  'sinfo 4000002 80 0', 'sebegin 21 31', 'sinfo 4000002 0 3f00', 'sebegin 22 32',
                  'sinfo 4000002 20 0', 'sebegin 23 33')]
    # Begin: no id; the archive's word (its low byte, the count and the kind) with each user parameter bit, alone and
    # together; kept by +0x48 (then found kept); +0x10B set with the sound held and not
    cases += [one(*s0, 'sebegin 0 ffffffff'),
              one(*s0, 'sinfo 4000002 0 0', 'sebegin 0 5', 'sebegin 1 5', 'sebegin 2 6')]
    for u, k in (('20', '0'), ('80', '0'), ('a0', '0'), ('0', '37'), ('0', '500'), ('20', '500'), ('0', '60000'),
                 ('20', '60000')):
        cases.append(one(*s0, 'sinfo 4000002 %s %s' % (u, k), 'sebegin 0 5'))
    cases += [one(*s0, 'sinfo 4000002 0 7e3f00', 'sebegin 0 5', 'sebegin 1 5'),
              one(*s0, 'sinfo 4000002 0 0', 'sebyte 0 10b 1', 'sebegin 0 5', 'ssnd 4 0 1', 'sebyte 1 10b 1',
                  'sebegin 1 6'),
              one(*s0, 'sinfo 4000002 0 0', 'sebyte 0 110 1', 'sebegin 0 5')]
    # The record: taken, again, by another entry, dropped, its command with no entry and with one; +0x14's bit 2 with
    # the players at and past the ends; none taken
    cases += [one(*s0, 'sringl 1 5', 'sringl', 'srtake 0', 'srtake 0', 'srtake 1', 'srcmd 7', 'srdrop', 'srcmd 7',
                  'srdrop'),
              one(*s0, 'sringl 1 5 0 0 1', *[x for p in ('4000001', '4000002', '400000a', '400000b')
                                             for x in ('srdrop', 'srecw 14 2', 'srecw 20 ' + p, 'srtake 0')]),
              one(*s0, 'sringl 0 0 0 0 0', 'srtake 0', 'srtake ffffffff')]
    # The entries given back: in the ring's list (left), with a record (let go), and not; the pool runs out
    cases += [one(*s0, 'sringl 1 5', 'segive 0', 'spool 1 6', 'srtake 1', 'segive 1', 'spool 1 7', 'segive 2',
                  'setake'),
              one(*s0, *['setake'] * 0x81, 'sring1 5', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 ka 0 0 0',
                  'sasnd 0 x 1')]
    # An actor's sound: its first (an object taken, placed, the entry held and kept by the record), again (the
    # object kept), without a record, one whose hold fails; its first failing (the object given back); the objects
    # run out (0x60 of them); the objects alone
    cases += [one(*w0, 'sapos 0 3f800000 40000000 40400000', 'sasnd 0 x 1', 'sapos 0 40800000 0 bf800000',
                  'sasnd 0 x 1', 'sid y 6', 'sasnd 0 y 0', 'sid z 7', 'ssnd 2 0 1', 'sasnd 0 z 1', 'sasnd 1 x 1'),
              one(*w0, 'ssnd 1 0 1', 'sasnd 0 x 1', 'ssnd 0 0 1', 'sasnd 0 x 0'),
              one(*w0, *['soget ffffffff'] * 0x60, 'soget 0', 'sasnd 0 x 1'),
              one(*w0, 'soget 0', 'soget ffffffff', 'soback 0', 'soback 1')]
    # An object's start: refused (+0x4A, the id, +0x49, +0x4B with each player), then with the record, a handle and
    # the answer word (0, 3, 0x15, 0x16), a new entry's hold failing, the user parameter's 0x40000000; an entry given
    # back while still in the ring's list, then taken by it
    cases += [one(*w0, 'sobj 0 4a 0', 'sostart 0 5 0 0 0', 'sobj 0 4a 1', 'sostart 0 ffffffff 0 0 0', 'sobj 0 49 0',
                  'sostart 0 5 0 0 0', 'sobj 0 49 1', 'sobj 0 4b 1', 'sostart 0 5 0 0 0', 'sinfo 4000004 0 0',
                  'sostart 0 5 0 0 0', 'sinfo 4000008 0 0', 'sostart 0 5 0 0 0', 'sinfo 4000005 0 0',
                  'sostart 0 5 0 0 1', 'sinfo 4000007 0 0', 'sostart 0 6 0 0 1', 'sinfo 4000006 0 0',
                  'sostart 0 7 1 0 1'),
              one(*w0, *o4, 'sobj 0 40 3f000000', 'sobj 0 44 3e800000', 'sostart 0 5 1 1 1', 'sostart 0 5 1 0 1',
                  'ssnd 3 0 1', 'sostart 0 6 1 0 1', 'ssnd 15 0 1', 'sostart 0 7 0 0 1', 'ssnd 16 0 1',
                  'sostart 0 8 0 1 1', 'ssnd 0 0 1', 'sinfo 4000002 40000000 0', 'sostart 0 9 0 0 1'),
              one(*w0, *o4, 'sringl 1 5', 'segive 0', 'sostart 0 6 0 0 1')]
    # Stopping an object's sounds: with +0x48 (unpaused, then stopped over 5 frames; with none), without (those whose
    # user parameter has 0x08000000, or in use with +0x10A set, stopped at once and taken off)
    cases += [one(*w0, 'sostart 0 5 0 0 0', 'sostart 0 6 0 0 0', 'sobj 0 48 1', 'sostop 0', 'sostop 0'),
              one(*w0, 'sobj 0 48 1', 'sostop 0'),
              one(*w0, 'sostart 0 5 0 0 0', 'sostart 0 6 0 0 0', 'sostart 0 7 0 0 0', 'sebyte 1 109 1',
                  'sebyte 1 10a 1', 'sebyte 2 109 1', 'sostop 0', 'sinfo 4000002 8000000 0', 'sostop 0')]
    # Its sounds paused when its actor does not move, and let go again: twice each; with none; one whose user parameter has
    # 0x04000000, one paused already by its own byte or by its sound (1 fading, 2 paused, 3 fading back), one with no sound
    three = [*w0, 'sostart 0 5 0 0 0', 'sostart 0 6 0 0 0', 'sostart 0 7 0 0 0']
    cases += [one(*three, 'sopause 0', 'sopause 0', 'sounpause 0', 'sounpause 0', 'sopause 0'), one(*w0, 'sopause 0', 'sounpause 0'),
              one(*three, 'sinfo 4000002 4000000 0', 'sopause 0', 'sounpause 0'),
              one(*three, 'sebyte 1 10c 1', 'sostate 0 1', 'sostate 2 3', 'sopause 0', 'sounpause 0'),
              one(*three, 'sostate 0 2', 'sostate 1 4', 'sogone 2', 'sopause 0'),
              # a count above 0 with nothing in the list, of an object in use: made up
              one(*w0, 'soget ffffffff', 'socount 0 1', 'sopause 0', 'sounpause 0', 'socount 0 0')]
    # BardSong whole: both started (the floats at +0x38 and +0x3C), run twice; started with no stream to attach;
    # both failing, with a stream and without
    h = [p5, 'ssnd 0 0 1', 'sm3h 0 5', 'ssave 0', 'sinfo 4000002 0 0']
    bw = ['sworld 0', 'sactor 1 ka 0 0 0', 'sactor 1 kb 0 0 0']
    cases += [one(*h, 'ssp30 3f800000 bf000000', *bw, 'sm3x 0 257a68', 'sm3x 0 257a68'),
              one(*h, 'ssnd 0 0 0', *bw, 'sm3x 0 257a68'), one(*h, 'ssnd 1 0 1', *bw, 'sm3x 0 257a68'),
              one(*h, 'ssnd 1 0 0', *bw, 'sm3x 0 257a68')]
    # made up: BardSong with its static's guard already set
    cases += [one(*h, *bw, 'sm3x 0 257a68', 'sguard', 'sm3x 0 257a68')]
    # made up: 0x00584B1C with no +0x44 and with an actor passed over; 0x0052FCA4 from before the first slot and past the
    # last; the credits object's change with handlers of the test's own, none, and a logger
    passed = ['sworld 0', 'sactor 1 0 1 0 0']
    cases += [one(*passed, 'ssave 0', 'schk 0'), one(*passed, 'ssave 1', 'schk 0'),
              one('sworld 0', 'sfind -1', 'sfind 1')]
    cases += [one('sscene 8', 'scred 3 1', 'smto 4 3 4 x', 'scred 3 1', 'smto 4 3 4 e', 'scred 3 1', 'smto 4 3 4 n')]
    cases += [(NORMAL, ['sscene 8', 'scred 3 1', 'smto 4 3 4 %s' % how], 'notported@10beb4') for how in ('nl', 'l')]
    # The first machine's dungeon handlers on through the ring's start
    d1 = [p5, 'slink 1 0', 'slink14 0', 'sscene 0 0 0']
    cases += [one(*d1, 'ssnd 0 0 1', 'sringl 1 5 0 0 0', 'sm1w d8 100', 'sm1x 25a258'),
              one(*d1, 'ssnd 0 0 1', 'sm1w d8 100', 'sm1x 25a258'),
              one(*d1, 'ssnd 1 0 1', 'sm1w d8 100', 'sm1x 259d28')]
    cases += _field_cases(one, p5)
    return cases


def _field_cases(one, p5):
    """The first machine's field and special-place handlers (ALBW-183; docs/sound.md, "The first machine's field
    handlers"). Their sounds ('^n') are read from the player's code.bin; every name has the id 5 ('popen')."""
    volc, mount, holy, water, zora, forest = (
        'sm1x 259388', 'sm1x 259460', 'sm1x 259800', 'sm1x 259850', 'sm1x 259c6c', 'sm1x 25a374')
    under, wpre, hyr, low, epx, epn = (
        'sm1x 25a460', 'sm1x 25a56c', 'sm1x 25a878', 'sm1x 25ac00', 'sm1x 25ae8c', 'sm1x 25aee8')
    f1 = [p5, 'slink 1 0', 'slink14 0', 'sscene 0 0 0']
    cases = []
    # Volcano and Mountain by Link's +0x04 (signed bits above 20.0, at or below 0 with a NaN under it, between);
    # no sound (no record started); no +0x1C (the original faults); Mountain's auto-stop with +0x10D and +0x109
    for y in ('41a00001', '41a00000', '41200000', '3f800000', '0', '80000000', 'bf800000', '7fc00000', 'ffc00000',
              '1'):
        cases.append(one(*f1, 'slinkh %s' % y, volc))
    cases += [one(*f1, 'sid ^0 ffffffff', volc), one(*f1, volc), one(*f1, 'sid ^1 ffffffff', mount),
              one(*f1, 'slinkh 41a00001', mount),
              one(*f1, 'slinkh 41200000', mount), one(*f1, 'sringl 1 5 0 0 0', 'sebyte 0 10d 1', 'slinkh 0', mount),
              one(*f1, 'sringl 0 5 5 0 1', 'sebyte 0 10d 1', 'slinkh 0', mount),
              one(*f1, 'sringl 1 5 0 0 1', 'sebyte 0 10d 1', 'slinkh 0', mount),
              one(*f1, 'sringl 1 5 0 0 0', 'sebyte 0 108 1', 'sebyte 0 10d 0', 'slinkh 0', mount)]
    # A record keeping an entry whose handle holds no sound (the record's start refused: 'ssnd 1'), as when its sound
    # has ended: not in use, and in use (+0x109) with +0x10D
    nos = ['ssnd 1 0 1', 'srec 0']
    cases += [one(*f1, 'sringl 0 5 0 0 0', *nos, 'slinkh 0', mount),
              one(*f1, 'sringl 0 5 5 0 1', 'sebyte 0 108 1', 'sebyte 0 10d 1', *nos, 'slinkh 0', mount),
              one(*f1, 'ssave 0', 'sringl 0 5 0 0 0', *nos, 'sm1w 44 2', 'slinkh 0', 'sm1x 25a878'),
              one(*f1, 'ssave 0', 'sringl 0 5 0 0 0', *nos, 'sm1w 44 0', 'slinkh 0', 'sm1x 25a878')]
    # WaterFall and WaterFallPre by Link's +0x08 (unsigned bits past each bound, at it, between, a NaN either sign)
    for z in ('c2a00001', 'c2a00000', 'c2960000', 'c28c0001', 'c28c0000', '0', '42000000', 'ffc00000', '7fc00000'):
        cases.append(one(*f1, 'slinkh 0 0 %s' % z, water))
    for z in ('c2600000', 'c25c0001', 'c25c0000', 'c2480000', 'c2200001', 'c2200000', '0', 'ffc00000'):
        cases.append(one(*f1, 'slinkh 0 0 %s' % z, wpre))
    cases += [one(*f1, 'sid ^3 ffffffff', water), one(*f1, 'sid ^7 ffffffff', wpre),
              one(*f1, 'sringl 1 5 0 0 0', 'sebyte 0 10d 1', 'slinkh 0 0 c2960000', water)]
    # HolyPlace, ZoraSpring and UnderBridge: started with no record; no Link
    cases += [one(*f1, holy), one(*f1, zora), one(*f1, under), one(p5, 'slink 0 0', zora)]
    # ForestSword: no save; +0x54 clear: started (through the ring's check), the save's +0x44, music unheld or held;
    # +0x54 set: kept, stopped by +0x44 or unheld music (an entry not in use, another sound and the sound in the pool's
    # list), no such sound; the ring's check: its player, bit 0 refusing, bit 1's ring stop, bit 3's pool stop (an
    # entry of the pool alone given back) with the list empty and not
    fs = [*f1, 'ssave 0']
    cases += [one(p5, 'slink 1 0', 'ssave ffffffff', forest), one(*fs, forest), one(*fs, 'ssave 1', forest),
              one(*fs, 'smove 0 0', forest), one(*fs, 'smove 0 0', 'sm3 0 6a 1', forest), one(*fs, forest, forest),
              one(*fs, forest, 'ssave 1', forest), one(*fs, forest, 'smove 0 0', forest),
              one(*fs, 'sm1w 54 1', 'sid ^5 ffffffff', 'ssave 1', forest),
              one(*fs, 'sm1w 54 1', 'ssave 1', 'sringl 0 6 0 0 0', 'sringl 1 6 0 0 0', forest),
              one(*fs, 'sinfo 4000004 0', forest), one(*fs, 'sinfo 4000003 1', 'sringl 1 5 0 0 0', forest),
              one(*fs, 'sinfo 4000003 2', 'sringl 1 5 0 0 0', forest), one(*fs, 'sinfo 4000003 8', forest),
              one(*fs, 'setake', 'sehold 0 5', 'sinfo 4000003 8', forest),
              one(*fs, 'setake', 'sinfo 4000003 8', forest), one(*fs, 'ssnd 1 0 1', forest),
              one(*fs, 'spool 1 6 0 0', 'spool 1 5 0 0', 'sinfo 4000003 8', forest),
              one(*fs, 'sid ^5 ffffffff', forest), one(*fs, *['setake'] * 0x80, forest)]
    # ForestSwordEpilogue: its enter's start, its exit's stop after it and alone, no such sound
    cases += [one(*f1, epn), one(*f1, epn, epx), one(*f1, epx), one(*f1, 'sid ^a ffffffff', epx)]
    # WalkwayHyrule and WalkwayLowrule: no save; in the state 2 and another, a new sound (at once), the same sound
    # again with +0x44 changed (over 60 frames) and not, no sound
    wk = [*f1, 'ssave 0']
    cases += [one(*f1, 'ssave ffffffff', hyr), one(*f1, 'ssave ffffffff', low)]
    for st in ('2', '0'):
        for x in (hyr, low):
            cases += [one(*wk, 'sm1w 44 %s' % st, 'slinkh 0', x), one(*wk, 'sm1w 44 %s' % st, 'slinkh 0', x, x),
                      one(*wk, 'sm1w 44 %s' % st, 'sm1w 48 %s' % st, 'slinkh 0', x, x),
                      one(*wk, 'sid ^%s ffffffff' % ('8' if x == hyr else '9'), 'sm1w 44 %s' % st, 'slinkh 0', x)]
    # WalkwayLowrule's music ramp in the state 2 by Link's +0x00 (signed bits above 60.0, above 15.0, at or below),
    # music held, no Link's +0x1C (the original faults) and no Link
    lw = [*wk, 'sm1w 44 2', 'smove 0 0']
    for x in ('42700001', '42700000', '42200000', '41700001', '41700000', '0', 'c1200000', '7fc00000'):
        cases.append(one(*lw, 'slinkh 0 %s' % x, low))
    cases += [one(*lw, 'sm3 0 6a 1', 'slinkh 0 0', low), one(*lw, low), one(*lw, 'slink 0 0', low)]
    return cases


# 0x00296A40's index test against the five lists: it runs over the first three only.
SCMD_THREE = [(0x00296A54, 'failed'), (0x00296A6C, 'failed'), (0x00296A78, 'failed')]
# 0x0025B970's walk of the ring's list: its one caller (0x0025BDA4) returns before it for the id 0xFFFFFFFF, so the id
# test never fails; and the walk's end is reached only after 0x0052EF04 (a stop) or with a count above 0 and the list
# empty (as SCMD_EMPTY2).
SCMD_RING = [(0x0025BA08, 'failed'), (0x0025BA0C, 'failed'), (0x0025BA2C, 'held')]
# The walks of 0x0025BCE8, 0x00540568, 0x005405D4 and 0x0054030C end at once only with a count above 0 and the list empty, which
# no caller leaves: the lists change only through their own erase and push. 0x00297140's first free machine is never at address 0.
SCMD_EMPTY2 = [(0x0025BD2C, 'held'), (0x00540594, 'held'), (0x00540600, 'held'), (0x002971C0, 'held'),
               (0x00540334, 'held')]
# 0x0025BCE8's two callers (0x0025BCAC from command 1, and 0x0025B970) pass the frames 0 and an id that is not
# 0xFFFFFFFF; 0x00297140 passes the start 0 frames (the direct calls of 0x00258F5C cover the others).
SCMD_STOPPERS = [(0x0025BCEC, 'held'), (0x0025BD70, 'held')]
# A handle that holds a sound (0x0057D86C) has one: the id reads' test of the sound against null never fails. And
# 0x0025716C runs only after a start that succeeded, which leaves the handle holding the sound.
SCMD_HELD = [(0x0052EF4C, 'failed'), (0x0052EF50, 'held'), (0x00537E28, 'failed'), (0x00537E2C, 'held'),
             (0x00257FF8, 'failed'), (0x00258000, 'held'), (0x00258FC4, 'failed'), (0x00258FC8, 'held'),
             (0x00257280, 'held'), (0x00257290, 'failed'), (0x00257298, 'held')]
# The texts' lengths: a label or a name over 0x40000 characters (counted as empty) is not made up; include's
# (0x006916F0) needles are the code's and the table's names, none empty and none at the label's address, so its
# compare never meets a zero inside the range it looks at, and its answer's test of the index against -1 never fails.
# The text scans' own code rules these out: an end found by the scan is at most at 0x40000, so the test after it always
# passes (0x002571F8, 0x0069173C, 0x0069177C); the needle's length is never more than 0x40000, so its cap never applies
# (0x006917EC to 0x006917F4); no byte compared inside both lengths is 0 (0x00691810 to 0x0069182C); and the place found
# is counted from 0, never -1 (0x0069185C to 0x00691864).
SCMD_TEXT = [(0x002571F8, 'failed'), (0x0069173C, 'failed'), (0x0069177C, 'failed'), (0x006917EC, 'held'),
             (0x006917F0, 'held'), (0x006917F4, 'held'), (0x00691810, 'held'), (0x00691814, 'held'),
             (0x00691818, 'held'), (0x00691820, 'held'), (0x0069182C, 'held'), (0x0069185C, 'failed'),
             (0x00691860, 'failed'), (0x00691864, 'run')]
# The second machine keeps three nodes (0x00107018): 0x0029740C's test for a second one never fails.
SCMD_NODES = [(0x0029742C, 'failed'), (0x00297434, 'failed'), (0x0029743C, 'held')]
# 0x00294404 reads +0x1A4 again after the name's id; nothing between changes it.
SCMD_PLAY = [(0x002944A8, 'held')]
# A handle that holds a sound has one (as SCMD_HELD), in 0x00258520 and 0x00258CF4.
SCMD_HELD2 = [(0x00258578, 'failed'), (0x00258584, 'failed'), (0x00258590, 'held'), (0x00258D68, 'failed'),
              (0x00258D6C, 'held'), (0x00258D94, 'failed'), (0x00258DA0, 'failed'), (0x00258DA4, 'held'),
              (0x00258D88, 'held')]
# Lists whose count is above 0 while empty (as SCMD_EMPTY2), and a first free machine at address 0 (as SCMD_EMPTY2).
SCMD_EMPTY3 = [(0x00293EF4, 'failed'), (0x00293EF8, 'held'), (0x00295E80, 'held'), (0x00295F20, 'held'),
               (0x00295D80, 'held'), (0x005402B8, 'held'), (0x005404B8, 'held'), (0x00540398, 'held')]
# 0x00257528 tests +0x6A again after the state's change; no state's start changes it.
SCMD_STATE = [(0x002579D0, 'held')]
# 0x004CDF40's one ported caller sets flag 0xA6 (bit 0xC2, never 0) on.
SCMD_FLAG = [(0x004CDF58, 'held'), (0x004CDF78, 'held'), (0x004CDF7C, 'failed')]
# The second machine's part. Every row of 0x007120E4 has a +4 of 0 or more (read from the player's code.bin), so
# command 2's test of it never fails; a list whose count is above 0 while empty (as SCMD_EMPTY2); 0x0029678C's index
# test against the five lists (it runs over the first three); the second machine keeps four ramps, so 0x00296434's
# test for a second never fails; 0x00294D18 tests +0x1A4 again with nothing between that changes it; 0x00320E80's
# callers pass the players 4, 8, 9 and 10 (never below 0x04000000), and the prepare makes a volume ramp for every
# sound player, so its test of the index against them never fails.
SCMD_MACHINE2 = [(0x003218B4, 'failed'), (0x003218B8, 'failed'), (0x005409C0, 'held'), (0x00540A1C, 'held'),
                 (0x002967F4, 'held'), (0x002960E4, 'held'), (0x00296910, 'held'), (0x00296878, 'held'),
                 (0x002969D0, 'held'), (0x00294D58, 'held'), (0x0054725C, 'held'), (0x002967B8, 'failed'),
                 (0x002967D0, 'failed'), (0x002967E0, 'failed'), (0x00296460, 'failed'), (0x00296464, 'failed'),
                 (0x00296468, 'held'), (0x00294DA8, 'failed'), (0x00320E84, 'held'), (0x00320EA4, 'failed'),
                 (0x00320EA8, 'held'), (0x00320EAC, 'failed')]
# The third machine's handlers. BardSong's guarded static (0x00725B44): its acquire (0x00100174) is reached only with
# bit 0 clear (0x00257ADC) and then answers 1 with one thread (0x00257AF0); the second actor is never null once found
# (0x0052FCA4 passes over null slots, 0x00257B10). 0x0031D8CC's change of state is StateMgr::changeState inlined; ours
# holds no handler that is a virtual member, which the 3DS compiler marks with the second word's low bit (0x0031D910,
# 0x0031D92C, 0x0031D9C8, 0x0031D9E8 and what runs only then).
SCMD_MACHINE3 = [(0x00257AF0, 'held'), (0x00257B10, 'held'), (0x0031D910, 'failed'), (0x0031D92C, 'failed'),
                 (0x0031D9C8, 'failed'), (0x0031D9E8, 'failed')] + \
    [(a, 'run') for a in (0x0031D914, 0x0031D918, 0x0031D930, 0x0031D934, 0x0031D9CC, 0x0031D9D0, 0x0031D9EC,
                          0x0031D9F0)]
# 0x00296D70's two ported callers (0x002972A0, and 0x00296B8C by name) pass the mask 0x10000: the mask's test of each
# machine in the three lists is not reached, nor the end's jump for a mask with bit 4.
SCMD_MASK = [(0x00296E08, 'failed'), (0x00296F2C, 'failed'), (0x00297044, 'failed'), (0x00297090, 'failed')] + \
    [(pc, 'run') for pc in list(range(0x00296E0C, 0x00296E1C, 4)) + list(range(0x00296F30, 0x00296F40, 4)) +
     list(range(0x00297048, 0x00297058, 4)) + [0x00297094]]
# The first machine's dungeon handlers. 0x0025BAE4 never finds an entry at address 0 in its list.
# The callers of 0x00539024 pass a string; of 0x001E0634, frames of 0 (never below); of 0x0025B838, a record they
# have tested for an entry (0x00539200). The second machine always has four ramps (0x00107018), so 0x00294F54's
# third is always there; 0x00256878's callers pass 60 frames. 0x0010C7F8's ramps here have no delegate: its call of
# one, in 0 frames, is covered by startup_sound_prepare. A list whose count is above 0 is never empty (as
# SCMD_EMPTY2).
SCMD_MACHINE1 = [(0x0053902C, 'held'), (0x0025BB54, 'held'),
                 (0x0025BB78, 'held'), (0x001E0690, 'held'), (0x0025B840, 'held'), (0x0025B848, 'run'),
                 (0x00294F5C, 'failed'), (0x00294F60, 'failed'), (0x00294F64, 'held'), (0x0025689C, 'held'),
                 (0x005408A8, 'held'), (0x0054091C, 'held'), (0x0010C84C, 'failed')] + \
    [(a, 'run') for a in range(0x0010C850, 0x0010C860, 4)]
# The sound entries (docs/sound.md, "The sound entries"):
# - 0x001E0098 and 0x001E0364 always get a handle: their callers (0x001E0090, 0x001E035C, 0x001E02B4) pass the entry's
#   own (+0x20), and 0x00199C7C calls 0x001E0628 only with one; so begin's prepare for another handle never runs.
# - A pool's or list's count is above 0 only with an entry in it (as SCMD_EMPTY2): 0x002DEB3C, 0x00379B54, 0x0029767C,
#   0x005704A4, 0x00379AF4, 0x0019A848.
# - A free entry is never in a list: 0x002DEAD0 keeps a listed entry out of the free list, so the takers' loops
#   (0x00199C7C, 0x0025BAE4) never meet a listed one.
# - An entry that held its sound keeps it: nothing ported lets an entry's handle go, so 0x001DF690, 0x001DF744,
#   0x001DF7F0, 0x0052F210 (from 0x0019A848) and 0x001E007C (from BardSong, for a record that took an entry) always
#   find the sound. A record's entry is never another record's: only the first machine's record (+0x78) keeps
#   entries past its caller, and BardSong's two take new ones.
# - An entry always has its five ramps (0x00109A64): 0x001E01C4's and 0x001DF744's index tests never fail; and
#   0x00199C7C passes 0x001DF744 the frames 0.
# - An object always has its part (+0x14, made with it).
# - 0x00199C7C's answer word: after the unsigned test against 0x15 the signed one never holds.
# - A failed hold on an entry already in a list: an entry of the list that is the sound holds it already, and the
#   library answers a hold of the sound a handle holds with 0 (0x00409100), so it never fails.
# - 0x0019A848 passes the stop the frames 5.
# - 0x00408794 is reached only from 0x001507D8 right after the object's take, whose reset (0x004087F0) sets +0x80;
#   0x001507D8 tests the object it took before placing it.
# - BardSong calls 0x005391EC only for a record 0x00539200 found an entry in.
def _waive_runs(a, b):
    return [(pc, 'run') for pc in range(a, b + 4, 4)]


SCMD_ENTRIES = [(0x001E00D8, 'held'), (0x001E0398, 'held'), (0x001E054C, 'failed'), (0x002DEB60, 'held'),
                (0x002DEB6C, 'held'), (0x00379B20, 'held'), (0x00379B80, 'failed'), (0x00379B88, 'held'),
                (0x00379B8C, 'failed'), (0x005704CC, 'held'), (0x002976A4, 'failed'), (0x002976AC, 'held'),
                (0x002976B0, 'failed'), (0x0019A884, 'held'), (0x0019A8DC, 'held'), (0x00199D50, 'failed'),
                (0x00199D54, 'failed'), (0x00199D58, 'failed'), (0x0025BBB8, 'failed'), (0x0025BBBC, 'failed'),
                (0x0025BBC0, 'failed'), (0x001DF6B0, 'held'), (0x001DF6C4, 'held'), (0x001DF768, 'held'),
                (0x001DF800, 'held'), (0x0052F224, 'held'), (0x0052F228, 'held'), (0x0052F238, 'failed'),
                (0x0052F23C, 'held'), (0x001E0088, 'failed'), (0x001DFE88, 'held'), (0x001E024C, 'failed'),
                (0x001E0250, 'held'), (0x001E0254, 'failed'), (0x001DF774, 'held'), (0x001DF77C, 'failed'),
                (0x001DF788, 'failed'), (0x001DF78C, 'held'), (0x00199DAC, 'failed'), (0x00199DB8, 'held'),
                (0x00199DD4, 'failed'), (0x00199DDC, 'held'), (0x00199E08, 'failed'), (0x00199E9C, 'held'),
                (0x0025BC40, 'held'), (0x0019A8F4, 'failed'), (0x0040879C, 'failed'), (0x00150834, 'held'),
                (0x005391F4, 'held')] + \
    _waive_runs(0x001E0550, 0x001E0568) + _waive_runs(0x002DEB98, 0x002DEB9C) + \
    _waive_runs(0x00199D5C, 0x00199D80) + _waive_runs(0x0025BBC4, 0x0025BBE8) + \
    _waive_runs(0x001DF6D4, 0x001DF6D8) + _waive_runs(0x001DF808, 0x001DF808) + \
    _waive_runs(0x001DF79C, 0x001DF7A0) + _waive_runs(0x00199E0C, 0x00199E18) + \
    _waive_runs(0x0019A8F8, 0x0019A90C) + _waive_runs(0x004087A0, 0x004087CC) + _waive_runs(0x005391FC, 0x005391FC)
# The first machine's field handlers and what they reach (ALBW-183; docs/sound.md, "The first machine's field
# handlers"):
# - Mountain, WaterFall and WaterFallPre call the record's auto-stop (0x0025B788) only once 0x00539200 found its
#   entry.
# - The pool's stops: a list whose count is above 0 is never empty (as SCMD_EMPTY2); 0x002DF0B8's two callers pass 120
#   and 300 frames, 0x002DF17C's one (0x0025B970) passes 0.
# - The entry's setters 0x001DF5C4, 0x001DF80C and 0x001E02FC: their callers pass 0 or 60 frames, and an entry always
#   has its five ramps (0x00109A64).
# - The ramp delegates 0x001DF678 and 0x001DF968 run only from a ramp set by a setter that found the handle holding
#   a sound, and nothing ported lets an entry's handle go between the two (as SCMD_ENTRIES).
# - 0x0025BDA4: a free entry is never in a list (as SCMD_ENTRIES); its begin (0x001E035C) is on the entry's own handle
#   with +0x110 clear (a free entry is reset), so the prepare that alone can fail never runs.
SCMD_FIELD = [(0x0025B790, 'held'), (0x002DF108, 'held'), (0x002DF1B8, 'held'), (0x002DF14C, 'failed'),
              (0x002DF1FC, 'held'), (0x001DF5F4, 'held'), (0x001DF5FC, 'failed'), (0x001DF608, 'failed'),
              (0x001DF60C, 'held'), (0x001DF83C, 'held'), (0x001DF844, 'failed'), (0x001DF850, 'failed'),
              (0x001DF854, 'held'), (0x001E032C, 'held'), (0x001E0334, 'failed'), (0x001E0340, 'failed'),
              (0x001E0344, 'held'), (0x001DF684, 'held'), (0x001DF978, 'held'), (0x0025BE00, 'failed'),
              (0x0025BE04, 'failed'), (0x0025BE08, 'failed'), (0x0025BE50, 'held')] + \
    _waive_runs(0x0025B798, 0x0025B798) + _waive_runs(0x001DF68C, 0x001DF68C) + _waive_runs(0x001DF980, 0x001DF980) + \
    _waive_runs(0x0025BE0C, 0x0025BE2C) + _waive_runs(0x0025BE7C, 0x0025BE90)
SCMD_WAIVE = SCMD_FIELD + SCMD_ENTRIES + SCMD_MACHINE1 + SCMD_MASK + SCMD_MACHINE3 + SCMD_MACHINE2 + SCMD_THREE + SCMD_RING + SCMD_EMPTY2 + SCMD_STOPPERS + SCMD_HELD + \
    SCMD_TEXT + SCMD_NODES + SCMD_PLAY + SCMD_HELD2 + SCMD_EMPTY3 + SCMD_STATE + \
    SCMD_FLAG


# The room music's choice (docs/sound.md, "Room music"): the chooser and every function it reaches, whole.
ROOM_FUNCTIONS = [(0x005382AC, 3156), (0x0058843C, 956), (0x0052EF94, 636), (0x005471AC, 0x78), (0x00540A70, 0x78),
                  (0x00537DB4, 80), (0x00582260, 64), (0x004994B0, 76), (0x0049940C, 164), (0x00523718, 92),
                  (0x00584B94, 48), (0x00537B38, 0x48), (0x0053900C, 24), (0x00539000, 12)]
ROOM_DATA = (_runs(0x00538398, 0x00538400) + _runs(0x005385CC, 0x0053861C) + _runs(0x005386FC, 0x0053871C) +
             _runs(0x00538940, 0x00538978) + _runs(0x00538EE0, 0x00538EFC) + _runs(0x005884F8, 0x00588534) +
             _runs(0x005887E8, 0x005887F4) + _runs(0x0052F200, 0x0052F20C) + _runs(0x00537E00, 0x00537E00) +
             _runs(0x00523770, 0x00523770) + _runs(0x00539020, 0x00539020))
ROOM_WAIVE = ROOM_DATA + [
    # A sound group of 37 or more is past the group table (FIX (A): ours stops; Mapdata's groups run 0 to 36).
    (0x005386F4, 'failed'), (0x005386F8, 'run'),
    # 0x0052EF94's inlined copy and search: an end found by a scan is at most at 0x40000, so the test after it always
    # passes (0x0052F04C, 0x0052F104); the copy holds 63 characters at most (made at 0x0052EFEC), so its scan never runs
    # out (0x0052F0B8 to 0x0052F0C8), the name is never at its own address on the stack (0x0052F164), a length inside
    # it is never past 0x40000 (0x0052F16C to 0x0052F174), no byte compared inside both lengths is 0 (0x0052F190 to
    # 0x0052F1AC), and the place found is counted from 0, never -1 (0x0052F1DC to 0x0052F1E4).
    (0x0052F04C, 'failed'), (0x0052F0B8, 'failed'), (0x0052F0BC, 'run'), (0x0052F0C4, 'failed'), (0x0052F0C8, 'run'),
    (0x0052F104, 'failed'), (0x0052F164, 'held'), (0x0052F16C, 'held'), (0x0052F170, 'held'), (0x0052F174, 'held'),
    (0x0052F190, 'held'), (0x0052F194, 'held'), (0x0052F198, 'held'), (0x0052F1A0, 'held'), (0x0052F1AC, 'held'),
    (0x0052F1DC, 'failed'), (0x0052F1E0, 'failed'), (0x0052F1E4, 'run'),
    # A list whose count is above 0 while empty (as SCMD_EMPTY2).
    (0x005471E4, 'held'), (0x00540AA8, 'held'),
    # 0x00537DB4 reads the handle's sound again once it holds one: never null there.
    (0x00537DDC, 'failed'), (0x00537DE4, 'held'),
    # The formats. Not asked for: the C library's vsnprintf answering below 0 (0x004994DC, 0x0049948C) depends on what it
    # is given to convert, and ours is the host's. An end found by a scan is at most at 0x40000 (0x0049945C).
    (0x004994DC, 'held'), (0x0049945C, 'failed'), (0x0049948C, 'held'),
    # 0x00523718 is called only once +0x70 is 4 (0x00538668, 0x00538ADC, 0x00538B28), so never with 9.
    (0x00523720, 'held')]


def _room(kind, group, number=0, a=0, first=0x10, count=8):
    """The ops that put the game in a room of `kind` (a byte) and `number`, with +0x08 `a`, whose Mapdata rows (as many
    as `count`, the kind's +0x00 `first`) all have the sound group `group`."""
    k = kind | 0xFFFFFF00 if kind & 0x80 else kind
    return ['smap %x %x %x 1 %s' % (k, first, count, ' '.join(['%x' % group] * count)),
            'sscene %x %x %x' % (kind & 0xFF, number, a)]


def _subsets(flags, rng, extra):
    """Every subset of `flags` when there are five or fewer, else none, each one alone, all, and `extra` drawn ones."""
    if len(flags) <= 5:
        return [[f for i, f in enumerate(flags) if m >> i & 1] for m in range(1 << len(flags))]
    picks = [[], list(flags)] + [[f] for f in flags]
    return picks + [[f for f in flags if rng.random() < 0.5] for _ in range(extra)]


@test('startup_room_music', sources=startup_run.SOURCES + ME)
def room_music(c):
    """The room's music (0x0053900C over 0x005382AC, tests/objects/startup_soundcmd.py's 'sroomm') on both sides: every
    room kind with no group, every group, each over the flags it asks (every subset of up to five, else each alone, all
    and drawn ones), with the save object or none; the race (0x00523718) on and off; Link's kind (0x00537B38); the
    music playing (0x00540A70, a machine of the second machine's first list holding the name's id); the telepathy
    sound's label in the pool's entries (0x005471AC, 0x0052EF94); the dark field's rule (0x0058843C, 'sdark') over its
    places and flags; a name the archive lacks; the Mapdata row's lookup (0x00582260) at its edges. The answer and the
    name are compared after each, with the words the sound commands may change."""
    import random
    rng = random.Random(126)
    p77 = POPEN % 0x77
    one = lambda *ops: (NORMAL, list(ops))

    room = _room

    def flagged(kind, group, flags, number=0, a=0, extra=6, flag=1):
        ops = room(kind, group, number, a)
        for picked in _subsets(flags, rng, extra):
            ops += ['ssave 0'] + ['sflag %x 1' % f for f in picked] + ['sroomm %x' % flag]
        return ops

    cases = []
    # every kind with no group and no save, at each flag, with the numbers kinds 8, 9 and 12 ask about
    kinds = list(range(0, 29)) + [0x3F, 0x40, 0x7F, 0x80, 0xFE, 0xFF]
    ops = []
    for kind in kinds:
        ops += room(kind, 0) + ['sroomm 1', 'sroomm 0']
    cases.append(one(p77, 'ssave ffffffff', *ops))
    ops = []
    for kind, number in ((8, 0), (8, 9), (8, 0xA), (8, 0xFFFFFFFF), (9, 2), (9, 3), (12, 5), (12, 4)):
        ops += room(kind, 0, number) + ['sroomm 1']
    cases.append(one(p77, 'ssave ffffffff', *ops))
    # the kinds that ask about flags, with the save object
    cases.append(one(p77, *flagged(0, 0, [0xFB, 0x136, 0x174, 0x156, 0x175, 0x176, 1, 0xE1, 0xA6], extra=40)))
    cases.append(one(p77, *flagged(0, 0, [0x174, 0x156, 0x175, 0x176]), *flagged(0, 0, [0xFB, 0x136, 0x174, 0x156])))
    cases.append(one(p77, *flagged(9, 0, [0xFA], number=2), *flagged(9, 0, [0xFA], number=3),
                     *flagged(12, 0, [0x1A4], number=5), *flagged(12, 0, [0x1A4], number=4),
                     *flagged(20, 0, [0x2C6, 0x2C8, 0x2CA, 0x2CC]), *flagged(1, 0, [0x29E, 0x20A]),
                     *flagged(0x1F, 0, [1])))
    # every group (37 and up past the table are FIX (A), not drawn), with no save and each kind group 24 and 25 mark
    ops = []
    for group in range(1, 37):
        ops += room(3, group) + ['sroomm 1']
    for kind in (0, 1, 2, 3, 4, 9, 10, 11, 12, 13, 0x12, 0x16, 0x17):
        ops += room(kind, 0x18) + ['sroomm 0'] + room(kind, 0x19) + ['sroomm 0']
    cases.append(one(p77, 'ssave ffffffff', *ops))
    cases.append(one(p77, *flagged(3, 1, [0x104, 0x6E, 0xD2, 7]), *flagged(3, 10, [0x136]), *flagged(3, 13, [0x144]),
                     *flagged(3, 0x17, [0x2C6, 0x2C8, 0x2CA, 0x2CC]), *flagged(3, 0x1C, [0x69, 0x6E]),
                     *flagged(3, 0x1D, [0x69, 0x6E]), *flagged(3, 0x1E, [0xFB, 0x134, 0x136, 0x19A]),
                     *flagged(3, 0x1F, [0x20A]), *flagged(3, 0x1B, [0x174, 0x156, 0x175, 0x176]),
                     *flagged(0, 0x18, [1, 0xE1, 0xA6]), *flagged(1, 0x19, [0x29E, 0x20A])))
    # the race: on (+0x70 4, time above 0) or not, asked for or not, by kind 2 with no group, the groups 3, 4 and 36
    races = (['srace 4 10 0 3'], ['srace 4 3 0 3'], ['srace 4 2 0 3'], ['srace 9 10 0 3'], ['srace 3 10 0 3'],
             ['srace ffffffff'], ['srace 4 ffffffff ffffffff 3'])
    for kind, group in ((2, 0), (3, 3), (5, 4), (2, 7), (3, 0x24), (0, 0), (3, 0x1B)):
        ops = room(kind, group)
        for r in races:
            ops += r + ['sroomm 1', 'sroomm 0']
        cases.append(one(p77, 'ssave ffffffff', *ops))
    # Link: none, with no +0x10, and each kind of its +0x40C's +0x28; then the master sword's names playing or not
    ops = room(0, 0) + ['slink 0 0', 'sroomm 1', 'slink 1 0']
    for v in (0, 1, 2, 3, 4, 5, 6, 0x80000000):
        ops += ['slinkk %x' % v, 'sroomm 1']
    cases.append(one(p77, 'ssave ffffffff', *ops, 'slinkk ffffffff', 'sroomm 1'))
    # the music playing: the master sword's intro, the light field's intro, the dark field's three, each by its id
    playing = lambda n, *ops: one(p77, 'smove 0 0', 'sm3h 0 5', 'sid &%02x 5' % n, *ops)
    cases += [playing(4, *room(0, 0), 'slink 1 0', 'slinkk 3', 'sroomm 1', 'slinkk 2', 'sroomm 1'),
              playing(1, *room(0, 0), 'ssave 0', 'sroomm 1', 'sflag 1 1', 'sroomm 1'),
              playing(5, *room(1, 0), 'sroomm 1', 'ssave 0', 'sdark'),
              playing(6, *room(1, 0), 'sroomm 1', 'ssave 0', 'sdark'),
              playing(7, *room(1, 0), 'sroomm 1', 'ssave 0', 'sroomm 1', 'sdark'),
              one(p77, 'smove 0 0', 'smove 1 0', 'sm3h 1 6', 'smove 2 0', 'sm3h 2 5', 'sid &01 5', *room(0, 0),
                  'sroomm 1', 'sid &01 7', 'sroomm 1'),
              one(p77, 'smove 0 1', 'sm3h 0 5', 'sid &05 5', *room(1, 0), 'ssave 0', 'sflag 20a 1', 'sroomm 1')]
    # the telepathy sound: its label in an entry in use (a sound held, or +0x109), not in use, cut at 63 characters,
    # elsewhere in the label, no label
    tele = lambda label, *pool: one(p77, 'slab ' + label, *pool, *room(0, 0), 'ssave 0', 'sflag 174 1', 'sflag 156 1',
                                    'sroomm 1', *room(3, 0x1B), 'sroomm 1')
    cases += [tele('$0', 'spool 1 5 0 0'), tele('$0', 'spool 0 0 0 1'), tele('$0', 'spool 0 0 0 0'),
              tele('x$0y', 'spool 0 0 7 0', 'spool 1 5 0 0'), tele('a' * 60 + '$0', 'spool 1 5 0 0'),
              tele('a' * 49 + '$0', 'spool 1 5 0 0'), tele('-', 'spool 1 5 0 0'), tele('$0'), tele('x', 'spool 1 5 0 0')]
    # the dark field's rule alone: each place's number with +0x08 at and beside its values, its flag set and clear;
    # not kind 1; no save
    places = {0: [0x19], 1: [3], 3: [3, 7], 0xA: [3], 0xB: [0x14], 0xC: [4, 2], 0xE: [0], 0xF: [0xD], 0x12: [2],
              0x15: [4], 0x1B: [4], 0x1C: [5, 3], 0x1D: [0x14], 0x1E: [0xC, 1, 0xA, 0xB, 0xD, 0xF],
              0x22: [0x14, 1, 2], 0x23: [2, 4], 0x24: [3, 1]}
    flag_of = {0: 0x230, 1: 0x230, 3: 0x258, 0xA: 0x20B, 0xB: 0x20B, 0xC: 0x20C, 0xE: 0x20C, 0xF: 0x230, 0x12: 0x20C,
               0x15: 0x20C, 0x1B: 0x280, 0x1C: 0x280, 0x1D: 0x20C, 0x1E: 0x26C, 0x22: 0x280, 0x23: 0x280, 0x24: 0x26C}
    ops = ['ssave 0']
    for n in list(range(0, 0x26)) + [0xFFFFFFFF]:
        for a in sorted(set(places.get(n, [0]) + [9, 0xE, 0xFFFF])):
            ops += ['sscene 1 %x %x' % (n, a), 'sdark']
            if n in flag_of and a in places[n]:
                ops += ['sflag %x 1' % flag_of[n], 'sdark', 'sflag %x 0' % flag_of[n]]
    cases.append(one(p77, *room(1, 0), *ops, 'sscene 2 0 19', 'sdark', 'sscene 81 0 19', 'sdark', 'ssave ffffffff',
                     'sscene 1 0 19', 'sdark'))
    # the rule within the choice: a place, so the intro
    cases.append(one(p77, *room(1, 0, 0, 0x19), 'ssave 0', 'sflag 20a 1', 'sroomm 1', 'sflag 230 1', 'sroomm 1'))
    # a name the archive lacks; the Mapdata row's lookup: the number past +0x00 or the count, below 0, no rows, none
    cases += [one(POPEN % 0xFFFFFFFF, *room(0x18, 0), 'sroomm 1', *room(3, 2), 'sroomm 1'),
              one(p77, 'smap 3 2 8 1 1 2 3 4 5 6 7 8', 'sscene 3 1 0', 'sroomm 1', 'sscene 3 2 0', 'sroomm 1',
                  'sscene 3 ffffffff 0', 'sroomm 1', 'smap 3 10 2 1 1 2', 'sscene 3 3 0', 'sroomm 1',
                  'smap 50 10 2 1 1 3', 'sscene 50 1 0', 'sroomm 1', 'smap 3 10 0 0', 'sscene 3 0 0', 'sroomm 1'),
              one(p77, 'smap ffffffff', 'sscene 3 0 0', 'sroomm 1'), one(p77, 'smap 3 10 8 1', 'sroomm 1'),
              one(p77, *room(3, 2), 'sroomm 1 1', 'sroomm 0 1')]
    # as Link's states ask for it (0x004EC4FC), with the engine there and a label to start by: over frames, by the flag; and none
    plays = ['bsing 4000', *room(7, 0), 'slab x']
    cases += [one(answers, *ops) + (None,) for answers, *ops in (   # each to its end
        (p77, *plays, 'sfield 3c 1', 'sfield a 1', 'sfield 0 0'), (p77, *plays, 'sfield a 1'), (p77, *plays, 'sfield 0 1'),
        (POPEN % 0xFFFFFFFF, *room(7, 0), 'sfield a 1'))]
    # row 0's name for commands 2, 4, 7 and 10 (0x00539000): a room's music, and none
    cases += [one(p77, *room(7, 0), 'scmd 4 0'), one(POPEN % 0xFFFFFFFF, *room(7, 0), 'scmd 4 0', 'scmd 2 0',
                                                    'scmd 7 0', 'scmd a 0')]
    # made up: 0x005471AC asked for a name of its own (none, past a text's cap) and a label past the cap
    has = lambda label, name: one(p77, 'slab ' + label, 'spool 1 5 0 0', 'shas ' + name)
    cases += [has('a' * 0x40001, 'x'), has('x', 'a' * 0x40001), has('x', '-'), has('xy', 'y')]
    # made up: 0x004994B0 ('p') and 0x0049940C ('a') on a string of the given room holding n letters, with a format of
    # their own: one that does not fit, and a text past the cap already there
    cases += [one(p77, 'sfmt %s %x %x %s' % (k, size, n, text)) for k in 'pa' for size, n, text in
              ((0x10, 0, 'a' * 20), (0x10, 4, 'abc'), (0x10, 0xC, 'abcdef'), (0x48000, 0x40001, 'abc'))]
    startup_run.run(c, 'startup_room_music', cases, waive=ROOM_WAIVE, functions=ROOM_FUNCTIONS)


# The render task's set-up, ported as far as the resource root's load (docs/render-task.md).
RENDER_FUNCTIONS = [(0x0014BDE0, 808), (0x00504C5C, 100), (0x0050547C, 392), (0x005FF938, 116), (0x005FF7F0, 96),
                    (0x00505094, 456), (0x00504D48, 392), (0x0050525C, 452), (0x005616A0, 360), (0x00504ED0, 452),
                    (0x0016E5A0, 516), (0x004A064C, 84), (0x004A05A0, 172), (0x00580AE8, 360), (0x00580C50, 140),
                    (0x00563170, 176), (0x003CC030, 36), (0x001B79FC, 472), (0x002330F8, 248), (0x00232CA8, 140),
                    (0x002334E0, 216), (0x001B80C0, 64), (0x003A40D0, 20), (0x0057F3D0, 312), (0x0057FEF0, 24)]
RENDER_ONE_CALLER = ('0x0016E5A0, the only caller ported, always writes 14 command words (0x00563A5C ten, 0x00563170 '
                     'four) from its scratch in .bss (0x0074F838), with the scissor on and the end flag 1')
RENDER_WAIVE = (
    # Data, not instructions: jump tables and the texts the code names.
    _runs(0x0014C0CC, 0x0014C0D8) + _runs(0x0014C0F4, 0x0014C100) + _runs(0x005055F4, 0x00505600) +
    _runs(0x005053E0, 0x0050541C) + _runs(0x004A05B8, 0x004A05C8) + _runs(0x00580B0C, 0x00580B1C) +
    _runs(0x00580C80, 0x00580C84) + _runs(0x0057F3F8, 0x0057F414) + _runs(0x0050521C, 0x00505258) +
    # The default shader's .bch check (0x00504E48) runs once a case, with the type record's guard (0x00100174) not yet
    # set, and the one resource it is given is the .bch factory's, so the type check passes. The default shader (the
    # player's own, from US/RegionBoot.szs) has uniforms, so 0x00505094 always makes their table (0x00505148,
    # 0x0050516C), right after its load took far larger blocks from the same heap: no case leaves room for those and
    # not for the table's few words (0x0050515C, 0x00505160). Every case's run makes two root heaps (0x0014BED0).
    [(0x00505148, 'held'), (0x0050516C, 'held'), (0x0050515C, 'failed'), (0x00505160, 'failed'),
     (0x0014BED0, 'failed'), (0x0014BED4, 'held')] +
    _w('a task with no heap of its own faults at 0x0048BA9C, before the prepare\'s end',
       (0x0014C09C, 'failed'), (0x0014C0A4, 'failed')) +
    [(0x00504E54, 'held'), (0x00504E64, 'held'), (0x00504E9C, 'failed')] + _runs(0x00504EC0, 0x00504EC0) +
    # The render manager's command list (+0xB8), the only one the ported callers give, is never null; its records,
    # when there is no buffer, are made before it is cleared (with neither, 0x005FF938 faults first).
    [(0x005FF950, 'held'), (0x005FF7F8, 'held'), (0x005FF810, 'held')] + _runs(0x005FF9A8, 0x005FF9A8) +
    _w(RENDER_ONE_CALLER, (0x0016E6BC, 'failed'), (0x0016E738, 'failed'), (0x0016E740, 'held'),
       (0x0016E744, 'failed'), (0x00504EF4, 'held'), (0x00504F28, 'held'), (0x00505060, 'failed'),
       (0x00505064, 'failed'), (0x005631A0, 'failed'), (0x005631A4, 'held'), (0x003CC034, 'failed'),
       (0x003CC03C, 'held')) + _runs(0x0016E6C0, 0x0016E6F8) +
    # FIX (A): the GPU's part of the upload is the renderer's, skipped on the original's side (startup_render.py).
    _runs(0x00504F50, 0x00505058) +
    # 0x002334E0's arrays are inside a block: their address is never 0.
    [(0x00233528, 'failed'), (0x0023357C, 'failed')] +
    _w(AUDIO_GUARD, (0x0057F434, 'held'), (0x0057F49C, 'held')) +
    # The run's method tree manager (+0x20 of the framework) is always there and of the dual-screen type.
    _w(AUDIO_TYPE, (0x0057F450, 'held'), (0x0057F468, 'failed'), (0x0057F4B8, 'held'), (0x0057F4D0, 'failed')) +
    _runs(0x0057F46C, 0x0057F46C) + _runs(0x0057F4D4, 0x0057F4D4))


def _fl(*xs):
    return ' '.join('%x' % _f(x) for x in xs)


# The room left in the task's heap: none, the singleton's alone, each environment, the holder, the filter and its
# task, the "PEFilter" heap and the SceneEnv.byaml's load in turn.
ASSET_ROOM = [0, 0x7CE0, 0x8280, 0x8820, 0x8E00, 0x8E80, 0x8EC0, 0x8F20, 0x18000, 0x27000, 0x2A000, 0x30000, 0x31000]
byaml_file = _load('byaml_file')
_R = byaml_file.Raw
# Texts at least as long as any the real file put in each field, so each field's marked bytes are the latest text's
_T = ['made_up_character_zero.bch', 'made_up_character_one.bch', 'made_up_character_two.bch',
      'made_up_background_zero.bch', 'made_up_background_one.bch', 'made_up_background_two.bch', 'made_up_fog_zero',
      'made_up_fog_one', 'made_up_color_set.byaml', 'made_up_post_effect']
_FULL = {'cmn': 0, 'sw': [7, 3, 4, True], 'ch0': _T[0], 'ch1': _T[1], 'ch2': _T[2], 'bg0': _T[3], 'bg1': _T[4],
         'bg2': _T[5], 'fog0': _T[6], 'fog1': _T[7], 'clr': _T[8], 'amb': [0.5, 2.0, -1.0], 'isfixed_ch': [1.0, 2.0, 3.0],
         'isfixed': [4.0, 5.0, 6.0], 'follow': 1, 'pe': _T[9], 'peclr': [0.1, 0.2, 0.3, 0.4], 'eft': [1.0, 0.5, 1.0]}
# Parts missing, the other ways of each key, and values of the wrong type
_SPARSE = {'cmn': 0, 'sw': [-5], 'ch2': None, 'amb': [0.25], 'no_pe': 1, 'eft': [1.0, 2.0, 0.0], 'isfixed': [], 'peclr': []}
_HIGH = {'crs': 0, 'sw': [-1, 0x12345, -2, False], 'amb': [float('nan'), 1.0, 0.0], 'eft': [0.0, 0.0, -0.0]}
_WRONG = {'cmn': 0, 'sw': ['made_up_character_zero.bch', 1.0, None, 1], 'ch0': 5, 'bg0': 1.5, 'fog0': True,
          'clr': 3, 'amb': 'made_up_fog_one', 'isfixed_ch': 7, 'follow': 1.0, 'pe': 9, 'no_pe': 'made_up_fog_one',
          'peclr': [1, 'made_up_fog_one', None, True], 'eft': {'cmn': 1.0}}
_KINDS = {'Common': [{'crs': 0, 'ch0': _T[1], 'amb': [-1.0, 0.5, 2.0]}, {'fog1': 0, 'stg': 1, 'fog0': _T[6]},
                     {'obj': 0, 'fog0': _T[6], 'ch0': _T[2], 'amb': [2.0, -1.0, 0.5]}, 5],
          'Common_K': [{'fog1': 0, 'bg2': 'made_up_background_with_a_name_longer_than_sixty_three_characters.bch',
                        'ch1': 'made_up_character_with_a_name_longer_than_sixty_three_characters.bch',
                        'fog0': 'made_up_fog_with_a_name_longer_than_sixty_three_characters_of_text'}]}


def _env_file(*entries, name='Common'):
    return 'rdata ' + byaml_file.build({name: list(entries)}).hex()


_IN_BLOCK = 'an address inside a block is never 0'
_LOOP = 'the index of an unrolled loop over the fields is always below their count'
_COLORS = 'the color block\'s four counts are the constant table\'s (0x0069C634: 26, 5, 2, 5)'
_LENGTH = 'an end found by the scan is at most at 0x40000, so the test after it always passes'
ASSET_WAIVE = (
    _w(_IN_BLOCK, (0x00273914, 'failed'), (0x00273948, 'failed'), (0x002739A8, 'failed'), (0x0016DA20, 'held'),
       (0x00300C50, 'failed')) +
    _w(_COLORS, (0x0016A8A4, 'held'), (0x0016A8A8, 'held'), (0x0016A8C4, 'held'), (0x0016A8D8, 'held'),
       (0x0016A8E0, 'failed'), (0x0016A8E4, 'failed'), (0x0016A670, 'held'), (0x0016A69C, 'failed'),
       (0x0016A6A0, 'held'), (0x0016A6A4, 'failed'), (0x0016A6D0, 'held'), (0x0016A6F8, 'failed'),
       (0x0016A6FC, 'held'), (0x0016A700, 'failed'), (0x0016A72C, 'held'), (0x0016A754, 'failed'),
       (0x0016A758, 'held'), (0x0016A75C, 'failed'), (0x0016A784, 'held'), (0x0016A7AC, 'failed'),
       (0x0016A7B0, 'held'), (0x0016A7B4, 'failed')) +
    _w(_LOOP, (0x001B8B7C, 'held'), (0x001B8BAC, 'held'), (0x001B8BDC, 'held'), (0x001B8414, 'held'),
       (0x001B8500, 'held'), (0x001B85F4, 'held'), (0x001B8854, 'failed'), (0x001B885C, 'failed'),
       (0x001B8870, 'failed'), (0x001B8878, 'failed'), (0x001B8890, 'failed'), (0x001B8898, 'failed')) +
    _w(_LENGTH, (0x001B846C, 'failed'), (0x001B8558, 'failed'), (0x001B864C, 'failed')) +
    _w(_COLORS, (0x0016A560, 'held')) +
    _w('the inlined bounds check of a color: its index is always below the list\'s count', (0x0016A590, 'failed'),
       (0x0016A5C4, 'failed'), (0x0016A5F8, 'failed'), (0x0016A62C, 'failed')) +
    # 0x00689928's own code: an end found by the scan is at most at 0x40000 (0x00689978, 0x006899D0), the count of what is
    # there is never below 0 (0x0068998C), and what is added always ends past where the text ended (0x00689A20).
    [(0x00689978, 'failed'), (0x006899D0, 'failed'), (0x0068998C, 'held'), (0x00689A20, 'failed')])
ASSET_FUNCTIONS = [(0x00272570, 104), (0x002738F4, 432), (0x0016A878, 152), (0x0016A65C, 384), (0x001B8C78, 332),
                   (0x002701E0, 288), (0x0016D9C0, 256), (0x0027139C, 248), (0x002715F8, 276), (0x00271968, 336),
                   (0x00300BE4, 136), (0x001B8B1C, 348), (0x001B8290, 2188), (0x00560E74, 60), (0x00561060, 72), (0x00561114, 112), (0x00561184, 60),
                   (0x001B8114, 380), (0x0016A508, 340), (0x00689928, 260)]
# Made-up color-set files ('rclr', 0x0016A508): every list with parts past a byte, a short one, parts of other types, an
# empty one; then lists missing; then a file whose root is not a hash
_CLR_FULL = {'mat': [0x100 + i for i in range(26 * 4)], 'shd': [1, 2, 3], 'sdw': [1.5, 'made_up_fog_one', None, -7, 300],
             'damb': []}
_CLR_SPARSE = {'shd': [-1] * 20, 'damb': {'mat': 5}}


@test('startup_asset_singleton', sources=startup_run.SOURCES + ME)
def asset_singleton(c):
    """The asset singleton (0x00272570, its constructor 0x002738F4) made in the render task's heap, after the start-up
    and the region's boot record, and compared byte for byte (tests/objects/startup_render.py, 'rasset'): the
    singleton with its color block (0x0016A878, 0x0016A65C) and twenty switch environments (0x00300BE4), its three
    scene environments (0x001B8C78), the post-effect filter's holder (0x002701E0) with the filter and its task
    (0x0016D9C0) and the "PEFilter" heap, World's Byaml/SceneEnv.byaml loaded (0x0027139C) and its "Common" entry read
    (0x002715F8, the reset 0x001B8B1C and the reader 0x001B8290 with the iterator's lookups); "Common_SW" is not in
    the player's file (0x00271968). The entry's color set, World's Byaml/ColorSet/cs_common.byaml, is read into the
    environment's color block (0x001B8114, 0x0016A508) through a frame heap of its own (0x004A107C). The filter's
    set-up (0x0016CF38) loads Environment/GlassFilter.bch into its "Filter" heap and makes its model's instance; the
    filter and its task are compared with what it wrote (startup_post_filter compares the rest). The render manager with
    its default files and the render singleton are made first, as the render task's prepare makes them: the set-up
    loads through the one and makes its instance under the other's lock."""
    base = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef',
            'rcfg 40', 'rsing 0']
    cases = [(NORMAL, base + ['rasset', 'rasset'])]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rasset']) for k in ASSET_ROOM]
    # Made-up files read into the first environment (0x002715F8), each entry's keys by the reader (0x001B8290): every
    # key, keys missing or of the wrong type, a kind of 3 (no fog), kinds below 0 (a key before the kinds' keys, then
    # the reader's search for the kind), a list or a name the file lacks, entries that are not hashes
    made = base + ['rasset']
    cases += [(NORMAL, made + [_env_file({'crs': 0}, _FULL, name='Common_A'), 'renv 0 Common_A']),
              (NORMAL, made + [_env_file(_SPARSE, name='Common_B'), 'renv 0 Common_B', _env_file(_HIGH, name='Common_C'),
                               'renv 1 Common_C']),
              (NORMAL, made + [_env_file(_WRONG, name='Common_D'), 'renv 0 Common_D', 'renv 4 Common_D']),
              (NORMAL, made + ['rasset 1']),
              (NORMAL, made + ['rdata ' + byaml_file.build(_KINDS).hex(), 'renv 3 Common', 'renv ffffffff Common',
                               'renv 1 Common', 'renv 0 Missing', 'renv ffffffff Common_K']),
              (NORMAL, made + ['rdata ' + byaml_file.build({'Common': {'cmn': 0}}).hex(), 'renv 0 Common']),
              (NORMAL, made + ['rdata ' + byaml_file.build(['x']).hex(), 'renv 0 Common']),
              (NORMAL, made + [_env_file(_FULL), 'renv 2 Common']),
              # 0x00271968: no list, entries without the kind's key, then one with it; more than there is room for
              (NORMAL, made + ['rsw 0 Common_SW', _env_file({'crs': 0}, 5, name='Common_SW'), 'rsw 0 Common_SW',
                               'rsw 1 Common_SW', 'rsw fffffff6 Common_SW']),
              (NORMAL, made + [_env_file({'cmn': 0}, name='Common_SW'), 'rsw 0 Common_SW']),
              (NORMAL, made + ['rdata ' + byaml_file.build({'Common_SW': [{'cmn': 0}] * 11}).hex(), 'rsw 0 Common_SW'], 'fault@271a58')]
    # The color set (0x001B8114): an empty name (nothing loaded), a name the archive lacks (_FULL's: the frame heap made
    # and destroyed, nothing read), "Common" again with the resource root's heap (which its loads set) replaced by one
    # with room for the frame heap, by one too small (none made: the original reads its vtable through null) and by none
    # (the current heap, the task's, gives it); then made-up files read into the colors
    cases += [(NORMAL, made + [_env_file({'cmn': 0, 'clr': ''}, name='Common_E'), 'renv 0 Common_E',
                               _env_file(_FULL, name='Common_F'), 'renv 0 Common_F']),
              (NORMAL, made + ['bcur 3000', 'renv 0 Common', 'bcur 2000', 'renv 0 Common'], 'fault@1b8258'),
              (NORMAL, made + ['bcur 0', 'renv 0 Common']),
              (NORMAL, made + ['rclr ' + byaml_file.build(_CLR_FULL).hex(),
                                      'rclr ' + byaml_file.build(_CLR_SPARSE).hex(),
                                      'rclr ' + byaml_file.build(['mat']).hex()])]
    # made up: texts in the file past the copy's cap, and 0x00689928 on strings of the test's own (dst past the cap, the
    # text past it, a length asked for, one that does not fit and none left)
    past = 'm' * 0x40001
    cases += [(NORMAL, made + [_env_file({'cmn': 0, 'ch0': past, 'bg0': past, 'fog0': past}, name='Common_L'),
                               'renv 0 Common_L'])]
    cases += [(NORMAL, made + ['rsapp %s %x %x %x' % w for w in
                               (('48000', 0x40001, 3, 0xFFFFFFFF), ('48000', 0, 0x40001, 0xFFFFFFFF), ('10', 3, 3, 2),
                                ('10', 0, 40, 0xFFFFFFFF), ('10', 15, 3, 0xFFFFFFFF))])]
    startup_run.run(c, 'startup_asset_singleton', cases, waive=ASSET_WAIVE, functions=ASSET_FUNCTIONS,
                    start=base)


@test('startup_render_setup', sources=startup_run.SOURCES + ME)
def render_setup(c):
    """The render task's prepare (0x0014BDE0) to the resource root's load, and what it makes on the way, each compared
    byte for byte after main and the run (tests/objects/startup_render.py): the render manager (0x00504C5C, its
    constructor 0x0050547C with the command list 0x005FF938, 0x005FF7F0), the two viewports (0x0016E5A0 over the
    framework's slot +0x18, 0x0057FEF0 and 0x0057F3D0, with their command words and the upload to VRAM 0x00504ED0), the
    VRAM allocation (0x001B79FC), the second singleton (0x002330F8) and its reset (0x00232CA8), and a uniform record
    (0x0050525C over 0x005616A0) for a made-up shader; in heaps with every amount of room the prepare's blocks need."""
    base = ['run', 'rtask 80000']
    # The prepare's first load asks for the default shader, which the dump has only inside US/RegionBoot.szs: with no
    # boot record the load gives nothing, and the original faults reading it (0x00505130); with the region's record
    # made as the start-up makes it (0x004ECBF4: the engine singleton, the console's settings, record 0), the file is
    # found in the record's archive and read, and both sides place, prepare and set up the .bch file's 60 shaders; it
    # has no models or animations, so create_ runs to its end. With no framework in the engine singleton's +0x1C, the
    # render singleton's constructor reads through null (0x001333E8); with it, the prepare runs through the effect
    # holder's start, JackAll.ptcl's set-up included (0x002E32DC), and the asset singleton (0x00272570) with the
    # post-effect filter's set-up (0x0016CF38) and its color set (0x001B8114), and the light singleton (0x0016B550) with
    # its two lights (0x0026FCE8, 0x0026F2F4), and start-ups C to H, to the prepare's end.
    # Without the language's boot record, the message manager's first message file is not found and the original reads
    # through the null load (0x004AF358; ours stops there too, docs/fixes.md). With it, what C to H
    # made is compared ('rpwire'): the arguments the prepare gives them (the boot record's index,
    # the group, the fonts' heap) show only in what they made. Of the layout singleton, only its two
    # words (startup_layout compares it whole).
    region = ['bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs']
    cases = [(NORMAL, base + ['rprep'], 'fault@505130'), (NORMAL, ['run', 'rtask 80000 0', 'rprep'], 'fault@48ba9c'),
             (NORMAL, ['run', 'rtask 200000'] + region + ['rcfg 10', 'rm1c 0', 'rprep'], 'fault@1333e8'),
             (NORMAL, ['run', 'rtask 200000'] + region + ['rcfg 10', 'rm1c 1', 'rprep'], 'fault@4af358'),
             # with the language's boot record (1), as start-up D's message files need: in a task heap of 0x200000 the
             # fonts' first file finds no room (0x0013B34C); in one of 0x400000, with the task's instance made as the
             # root's callback makes it before the prepare (the pause menu reads it), it runs to its end
             (NORMAL, ['run', 'rtask 200000'] + region + ['brec 1 LanguageBoot.szs', 'rcfg 10', 'rm1c 1', 'rpwire'],
              'fault@13b34c'),
             (NORMAL, ['run', 'rtask 400000'] + region + ['brec 1 LanguageBoot.szs', 'rcfg 10', 'rm1c 1', 'rinst',
                                                           'rpwire'],
              None)]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rprep']) for k in range(0, 0xC00, 0x40)]
    cases += [(NORMAL, base + ['rmk', 'rmk', 'rvp 6 1', 'rvp 9 0', 'rvp 6 0', 'rvp 9 1'])]
    cases += [(NORMAL, base + ['rpos %x' % p, 'rmk', 'rvp 6 0', 'rvp 9 1']) for p in range(0, 9)]
    cases += [(NORMAL, base + ['rmt 1 1', 'rslot 3', 'rslot 2'])]
    cases += [(NORMAL, base + ['rmt 0 0', 'rslot 2', 'rvp 2 0', 'rmt 0 1', 'rslot 2', 'rvp 2 0', 'rmt 1 0', 'rslot 3',
                               'rslot 4', 'rvp 3 0', 'rmt 1 1', 'rslot 3', 'rslot 4', 'rvp 4 0'] +
               ['rslot %x' % n for n in (0, 1, 5, 7, 8, 0xA, 0xB, 0x10, 0x11, 0xFFFFFFFF)] + ['rvp 10 0', 'rvp 11 0'])]
    cases += [(NORMAL, base + ['rtgt ' + _fl(*t), 'rpos %x' % p, 'rvp 6 0'])
              for t in [(400, 240, 0, 0, 240, 400), (320.5, 240.75, 10.5, -3.25, 200.5, 300.25),
                        (-10, -20, -5, -6, -7, -8), (1e10, -1e10, 3e9, -3e9, 0.5, -0.5)]
              for p in (0, 1, 2, 3, 6)]
    cases += [(NORMAL, base + ['rcur 1f300000 1f600000', 'rmk', 'rvp 6 1', 'rvp 9 1'])]
    cases += [(NORMAL, base + ['rvram %x %x %x' % (s, a, p) for s in (0, 0x10, 0x101) for a in (1, 0x10, 0x80)
                               for p in (0, 1, 2)])]
    cases += [(NORMAL, base + ['rcur %x %x' % cur, 'rvram %x 10 %x' % (s, p)])
              for cur in [(0x1F300000, 0x1F600000), (0x1F2FFF00, 0x1F600000), (0x1F300000, 0x1F5FFF00),
                          (0x1F2FFF00, 0x1F5FFF80), (0x1F2FFF80, 0x1F5FFF00), (0x80000010, 0x80000020),
                          (0xFFFFFFF0, 0x1F5FFF00)]
              for s in (0x10, 0x100, 0x200, 0) for p in (0, 1, 2)]
    cases += [(NORMAL, base + ['rcur 1f300000 1f600000', 'rvram %x 10 2' % s]) for s in (0, 0x7FFFFFF0, 0x80000000)]
    cases += [(NORMAL, base + ['rgx 1', 'rcur 1f300000 1f600000', 'rvram 10 10 2', 'rvram 30 20 0', 'rgx 0'])]
    cases += [(NORMAL, base + ['rhold', 'rreset 1', 'rreset 0', 'rhold'])]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rhold']) for k in (0, 0xB000, 0xB910, 0xB920, 0xC000)]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rmk']) for k in range(0, 0xA00, 0x40)]
    syms = 'rsym 0 WrldMtx=50010 NormMtx.x=70072 NormMtx=70070 UnivReg=7c007e HslGCol=5 HslS=10 HslSCol=880088 ' \
           'HslSDir=870087 MatAmbix=10 MatAmbi=78 MatDiff.y=6f'
    cases += [(NORMAL, base + ['rmk', 'rtab %x' % n, syms, 'rsym 1 WrldMtx=10 MatDiff=80', 'runi 0', 'runi 2',
                               'runi 9'])
              for n in (3, 10)]   # a table of 0 entries: past it ours stops (FIX (A)), the original writes on
    cases += [(NORMAL, base + ['rmk', 'rtab 3', syms, 'rsym 1', 'rfill %x' % k, 'runi 0']) for k in (0, 0x40, 0x60)]
    cases += [(NORMAL, base + ['rmk', 'rfill 60', 'rtab 20', syms, 'runi 0'])]
    cases += [(NORMAL, base + ['rmk', 'rtab 3', syms, 'rsym 1 WrldMtx=10'] +
               ['rfind %x %x %s' % (t, k, nm) for t in (0, 1, 2) for k in (0, 1, 2, 3, 4)
                for nm in ('WrldMtx', 'NormMtx', 'UnivReg', 'HslGCol', 'HslSCol', 'HslSDir', 'MatAmbi', 'MatDiff',
                           'Nothing')])]
    cases += [(NORMAL, base + ['rmk', syms, 'rsym 1', 'rfind 1 2 WrldMtx'])]
    startup_run.run(c, 'startup_render_setup', cases, waive=RENDER_WAIVE, functions=RENDER_FUNCTIONS)



# The render task's third singleton (docs/render-task.md, "The render singleton").
SINGLETON_FUNCTIONS = [(0x0012F77C, 100), (0x00132A20, 2544), (0x0025EDD0, 108), (0x0025ED4C, 120), (0x002FEA9C, 92),
                       (0x002FE7B4, 172), (0x0026ED38, 336), (0x00388254, 92), (0x004956E0, 116), (0x00494058, 120),
                       (0x00498624, 176), (0x00494EC0, 144), (0x004928E8, 144), (0x003E22CC, 8), (0x003E22D4, 192),
                       (0x003CCFF4, 12)]
SINGLETON_FIXED = ('the four command lists are built from constants (the fixed commands, the header, two state blocks the '
                   'constructor fills itself), so each list has one length and its padding one path')
SINGLETON_WAIVE = (
    _w('a block\'s address plus 4 (the disposer) or plus 0x14 (the pool\'s slots) is never 0',
       (0x0012F7AC, 'held'), (0x00132AA4, 'held')) +
    _w('with no room for the singleton its disposer is made at address 4, which faults first (the rfill 0 case)',
       (0x0012F7CC, 'failed'), (0x0012F7D0, 'held'), (0x0012F7D4, 'failed')) +
    _w('the two loops index their three slots by their own count, always below 3',
       (0x00132E54, 'failed'), (0x00132E7C, 'failed'), (0x00132EB4, 'failed'), (0x00132EC4, 'failed')) +
    _w(SINGLETON_FIXED, (0x00132EFC, 'failed'), (0x00132FCC, 'failed'), (0x001330AC, 'held'), (0x001330B0, 'held'),
       (0x001330D0, 'failed'), (0x001330D4, 'held'), (0x001330D8, 'failed'), (0x0013316C, 'held'), (0x00133180, 'held'),
       (0x0013318C, 'held'), (0x00133194, 'held'), (0x001331A4, 'held'), (0x001331BC, 'held'), (0x001331D0, 'held'),
       (0x001331DC, 'held'), (0x001331E4, 'held'), (0x001331F4, 'held'), (0x0013327C, 'held'), (0x00133290, 'held'),
       (0x0013329C, 'held'), (0x001332A4, 'held'), (0x001332B4, 'held'), (0x001332CC, 'held'), (0x001332E0, 'held'),
       (0x001332EC, 'held'), (0x001332F4, 'held'), (0x00133304, 'held')) +
    _runs(0x00132F00, 0x00132F38) + _runs(0x00132FD0, 0x00132FEC) + _runs(0x0013304C, 0x00133068) +
    # The tail's type object (0x00726A44, the guard 0x00726A40): made the first time the tail runs, and the tail runs
    # once a run (the singleton is made once), so never found made; the guard's acquire.
    _w('the type object is made the first time the tail runs, and it runs once a run', (0x00133390, 'held')) +
    _w(BOOT_GUARD, (0x001333A4, 'held'), (0x0025ED7C, 'held')) +
    _w('the engine singleton\'s +0x1C is the task manager\'s framework, always the AppFramework when set: its type '
       'check never fails', (0x001333DC, 'failed')) +
    _w('nn::cfg\'s read of the stereo camera block is our console settings, which cannot fail: the panic on a '
       'failure (0x0010C1B8) is an error path', (0x003E2304, 'held')))


@test('startup_render_singleton', sources=startup_run.SOURCES + ME)
def render_singleton(c):
    """The render task's third singleton (0x0012F77C, its constructor 0x00132A20) and everything it makes, compared byte
    for byte after main and the run (tests/objects/startup_render.py): the Culling thread (0x0025EDD0, its calc
    0x0025ED4C run once by its own thread), the camera sets (0x00388254 and 0x0026ED38 with their projections and
    cameras, the console's stereo settings through 0x003E22D4), the GPU memory objects (0x002FEA9C, 0x002FE7B4), the four
    command lists (two uploaded to VRAM, two copied to the heap), and the constructor's last part with and without an
    engine singleton; in heaps with every amount of room its blocks need."""
    base = ['run', 'rtask 200000', 'rgx 1', 'rmk', 'rcfg 40']
    engine = ['run', 'rtask 200000', 'bsing 20000 1', 'rgx 1', 'rmk', 'rcfg 40']
    cases = [(NORMAL, base + ['rsing 0']), (NORMAL, base + ['rsing 0', 'rsing 0']),
             (NORMAL, base + ['rcfg c3', 'rsing 0']), (NORMAL, ['run', 'rtask 200000', 'rmk', 'rcfg 40', 'rsing 0']),
             (NORMAL, ['run', 'rtask 200000', 'rgx 1', 'rcfg 40', 'rsing 0']),
             (NORMAL, base + ['rsing 1']), (NORMAL, engine + ['rm1c 0', 'rsing 1']),
             (NORMAL, engine + ['rm1c 1234', 'rsing 1']),
             # main sleeps 2 ms: the Culling thread (as high as main) runs its calc twice, the first time keeping its wait
             (NORMAL, base + ['rsing 0', 'rsleep 1e8480', 'rsleep 1e8480']),
             (NORMAL, base + ['rsing 0', 'rcull 1', 'rsleep 1e8480'], 'fault@10c0cc')]   # its work, with no culling singleton
    # The room each block needs, from the singleton's own (0x2C44) to the last command list's (0xE5F10): a case with
    # each just short, and one with nothing left.
    need = [0x2C44, 0x2CE4, 0x2D74, 0x3D84, 0x3D9C, 0x45B8, 0x4AF0, 0x530C, 0x5844, 0x6060, 0x6598, 0x65F0, 0x6644,
            0x5D9E0, 0x5DA34, 0xB4DD0, 0xB4E28, 0xB4E7C, 0xC5210, 0xC5264, 0xD5600, 0xD5658, 0xD56AC, 0xDDA40,
            0xDDA94, 0xE5E30, 0xE5EB0, 0xE5F10]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rsing 0']) for k in [0] + [n - 4 for n in need]]
    startup_run.run(c, 'startup_render_singleton', cases, waive=SINGLETON_WAIVE, functions=SINGLETON_FUNCTIONS)

# The start-up's world singletons, start-up C (docs/render-task.md, "The camera holder").
WORLD_FUNCTIONS = [(0x001B8DCC, 272), (0x001B8EDC, 1176), (0x005189DC, 352), (0x004D0134, 96), (0x0050450C, 104), (0x00504698, 364), (0x00498564, 192), (0x002C2574, 104), (0x002C2610, 1676),
                   (0x003CBF44, 236), (0x003CBA44, 160), (0x003CBC1C, 88), (0x003CD350, 56), (0x00562F64, 356),
                   (0x00688BD4, 48), (0x002610A0, 108), (0x0019B064, 1136), (0x0019B04C, 24), (0x002E0150, 24),
                   (0x002E0168, 24), (0x002E01AC, 24)]
ACTOR_PATHS = ('a model file\'s path is "Actor/", a name of 2 to 22 characters and ".bch": no text runs to the length '
               'cap (0x40000), none is empty, and the path never fills its 256 bytes')
# The room left before the shadow shapes are made, and where the original stops: none for the singleton, then short of
# the plane instances' parts (0x00566B9C, 0x002C2EEC).
SHADOW_ROOM = ((0, None), (0x154, None), (0x200, 'fault@566b9c'), (0x400, 'fault@2c2eec'), (0x800, 'fault@566b9c'))
SHADER_LISTS = ('the shader holder\'s lists are built from constants and from the one shader file the dump holds: each '
                'list has one length, so its padding one path, and none is empty')
WORLD_WAIVE = (
    _w('a block\'s address plus 0x68 (the array\'s slots) is never 0', (0x005046D0, 'held')) +
    _w('the two loops index their seven slots by their own count, always below 7',
       (0x002C2750, 'failed'), (0x002C2824, 'failed')) +
    _w('each draw item\'s +0x88 is 0 when its key is packed', (0x002C2790, 'held'), (0x002C2794, 'failed'),
       (0x002C2864, 'held'), (0x002C2868, 'failed')) +
    _w(SHADER_LISTS, (0x002C2A88, 'failed'), (0x002C2B14, 'held'), (0x002C2B28, 'held'), (0x002C2B34, 'held'),
       (0x002C2B3C, 'held'), (0x002C2B4C, 'held'), (0x002C2BAC, 'held'), (0x002C2BB0, 'held'), (0x002C2BD4, 'held'),
       (0x002C2BD8, 'held')) +
    _runs(0x002C2A8C, 0x002C2AC4) +
    _runs(0x002C2C4C, 0x002C2C98) +   # the constructor's strings, after its literal pool
    _w('0x003CBF44, the only caller, asks for the head', (0x003CBA94, 'held')) +
    _w('0x003CBF44 asks for the head; the light buffers\' set-up (0x003F9B70) is start-up A\'s',
       (0x003CBC24, 'held'), (0x003CD354, 'held')) +
    _w('the shader holder, the only caller, asks for the fixed part and sets up no geometry shader, so the mode stays 3',
       (0x00562F70, 'held'), (0x00562F98, 'failed'), (0x00563070, 'held'), (0x0056308C, 'held')) +
    _runs(0x00562F9C, 0x00562FF8) +
    _w('every id has its profile (the test checks the table the static initializers make)', (0x002610DC, 'held')) +
    _w('an actor\'s model names are there exactly when its count is not 0 (tools/gen_actor_names.py checks it)',
       (0x0019B098, 'held'), (0x0019B17C, 'held')) +
    _w('the groups at 0x00693A60 are all 0 or 1', (0x0019B158, 'failed')) +
    _w(ACTOR_PATHS, (0x0019B1D0, 'failed'), (0x0019B1DC, 'failed'), (0x0019B1F4, 'held'), (0x0019B274, 'failed'),
       (0x0019B280, 'failed'), (0x0019B2A0, 'held'), (0x0019B2C8, 'failed'), (0x0019B2D4, 'failed'),
       (0x0019B2E8, 'held'), (0x0019B2F0, 'held'), (0x0019B32C, 'held'), (0x0019B384, 'failed'), (0x0019B3B8, 'failed'),
       (0x0019B3D4, 'held'), (0x0019B400, 'failed'), (0x0019B40C, 'failed'), (0x0019B420, 'held'),
       (0x0019B428, 'held'), (0x0019B464, 'held')) +
    _runs(0x0019B1D4, 0x0019B1D4) + _runs(0x0019B1E0, 0x0019B1E0) + _runs(0x0019B278, 0x0019B278) +
    _runs(0x0019B284, 0x0019B284) + _runs(0x0019B2CC, 0x0019B2CC) + _runs(0x0019B2D8, 0x0019B2D8) +
    _runs(0x0019B388, 0x0019B3B0) +   # the loop's way out past the cap, then the literal pool and its three texts
    _runs(0x0019B3BC, 0x0019B3BC) + _runs(0x0019B404, 0x0019B404) + _runs(0x0019B410, 0x0019B410) +
    _w('the tables\' getters are asked only for ids below 0x280: 0x002610A0 counts to it and each profile\'s id is one',
       (0x0019B054, 'failed'), (0x002E0154, 'failed'), (0x002E0158, 'failed'), (0x002E015C, 'held'),
       (0x002E016C, 'failed'), (0x002E0170, 'failed'), (0x002E0174, 'held'), (0x002E01B0, 'failed'),
       (0x002E01B4, 'failed'), (0x002E01B8, 'held')) +
    _w('the shadow shapes\' loops index their arrays (two lists, eight shapes) by counts below their sizes',
       (0x001B8EA4, 'failed'), (0x001B8FD4, 'failed'), (0x001B8FE0, 'failed'), (0x001B8FE8, 'failed'),
       (0x001B8FF0, 'failed'), (0x00518A48, 'failed'), (0x004D015C, 'failed'), (0x004D0160, 'held'),
       (0x004D0164, 'failed')) +
    _w('a shadow draw item\'s +0x88 is 0 both times its key is packed',
       (0x00518A88, 'held'), (0x00518A8C, 'failed'), (0x00518B0C, 'held'), (0x00518B10, 'failed')) +
    _w('the plane model has one mesh', (0x004D0188, 'held')) +
    _runs(0x001B9294, 0x001B92CC) + _runs(0x001B9364, 0x001B9370))   # the set-up's literal pools and texts


@test('startup_world_singletons', sources=startup_run.SOURCES + ME)
def world_singletons(c):
    """The start-up's singletons after the render task's (start-up C), each compared byte for byte after main and the
    run (tests/objects/startup_render.py): the camera holder (0x0050450C, its constructor 0x00504698 with its array's
    slots inside it and the projection 0x00498564 makes); in heaps with and without room for it."""
    base = ['run', 'rtask 80000']
    cases = [(NORMAL, base + ['rcam']), (NORMAL, base + ['rcam', 'rcam'])]
    cases += [(NORMAL, base + ['rfill %x' % k, 'rcam']) for k in (0, 0x714, 0x718)]
    region = ['bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs']
    render = ['run', 'rtask 200000'] + region + ['rgx 1', 'rmk']
    cases += [(NORMAL, render + ['rshd']), (NORMAL, render + ['rshd', 'rshd']), (NORMAL, ['run', 'rnames'])]
    # The actors' model files: group 0's 81, then one actor's at a time (0x0019B064) for the rest.
    actors = render + ['rdef', 'brec 2 ActorCommon.szs']
    cases += [(NORMAL, actors + ['rgrp 0'])]
    cases += [(NORMAL, actors + ['rload 15 0 0', 'rload 15 0 0', 'rload 6 0 1', 'rload 7 1 0', 'rload 0 0 0']),
              (NORMAL, render + ['rdef', 'rload 15 1 1'])]
    shadows = render + ['rdef', 'rcfg 40', 'rsing 0', 'brec 2 ActorCommon.szs']
    cases += [(NORMAL, shadows + ['rshw']), (NORMAL, shadows + ['rshw', 'rshw'])]
    cases += [(NORMAL, shadows + ['rfill %x' % k, 'rshw'], f) for k, f in SHADOW_ROOM]
    cases += [(NORMAL, shadows + ['rfill %x' % k, 'rshw']) for k in range(0x880, 0x1000, 0x100)]
    cases += [(NORMAL, render + ['rdef', 'rcfg 40', 'rsing 0', 'rshw']),
              (NORMAL, render + ['rdef', 'brec 2 ActorCommon.szs', 'rshw'])]
    # No room for the holder (null), for it but not its copy of the file (copied into null, 0x0010E4D8), for both;
    # with no boot record the file is not found and its size is read through null.
    cases += [(NORMAL, render + ['rfill %x' % k, 'rshd']) for k in (0, 0x37C9C, 0x37CA0, 0x39CA0)]
    cases += [(NORMAL, render + ['rfill 37da0', 'rshd'], 'fault@10e4d8'),
              (NORMAL, ['run', 'rtask 200000', 'rgx 1', 'rmk', 'rshd'], 'fault@2c2948')]
    startup_run.run(c, 'startup_world_singletons', cases, waive=WORLD_WAIVE, functions=WORLD_FUNCTIONS)

# Start-up E (docs/startup-world.md, "Start-up E").
E_FUNCTIONS = [(0x0013B418, 100), (0x0013B020, 1016), (0x00421244, 24), (0x00420EE0, 28), (0x00420308, 216),
               (0x0042128C, 80), (0x00420F0C, 424), (0x003E6600, 128), (0x004210B4, 400), (0x0042021C, 192),
               (0x004201B8, 100), (0x004AB4D0, 120), (0x003303D4, 716), (0x004A0AFC, 272), (0x004945FC, 168),
               (0x0048AB38, 32), (0x00494CF8, 260), (0x004A0988, 60), (0x004A09C4, 228), (0x0048D854, 100),
               (0x001664CC, 160), (0x00503BE4, 100), (0x00503E54, 252), (0x003FE194, 16), (0x003FE044, 44)]
E_TABLE = ('the table at 0x0076F090 is filled from constants: both names are texts that are not empty (their compare with '
           'the empty text stops at the first character), and both folders are the empty text itself')
E_TEXTS = ('the texts copied are "Continue" and "Exit", which the game\'s own static initializer (0x005E6138) puts at '
           '0x0074FAD0 and ours holds as constants: far shorter than the length cap (0x40000) and their buffers (64)')
E_END = 'an end found by the scan is at most at 0x40000, so the test after it always passes (0x00494DA4)'
E_TARGETS = ('the words at 0x00716698 and 0x007257D8 stay 0: no literal in code.bin names them but their two readers '
             '(0x0048AB38, 0x0048ABB8) and two static initializers (0x005CB8A4, 0x005EFF74) that write the words 8 '
             'and 12 past them; so the default view\'s target (0x0079DBA0 +0x118) stays 0')
E_WAIVE = (
    _w(MAKE_DATA, *[(a, 'run') for a in list(range(0x0013B3D0, 0x0013B3F8, 4)) + [0x0013B408, 0x0013B40C,
                                                                               0x00330688, 0x0033068C, 0x00330690]]) +
    _w('the guard word 0x0070D788 is only ever 0 or 1: with its bit 0 clear its guard (0x00100174) always answers 1',
       (0x0013B050, 'held')) +
    _w(E_TABLE, (0x0013B120, 'held'), (0x0013B13C, 'failed'), (0x0013B15C, 'held'), (0x0013B1B8, 'failed'),
       (0x0013B1F4, 'held'), *_runs(0x0013B140, 0x0013B150), *_runs(0x0013B164, 0x0013B168),
       *_runs(0x0013B1BC, 0x0013B1EC), *_runs(0x0013B23C, 0x0013B2B0)) +
    _w('the resource root\'s load (0x001E1EDC) gives every file it finds its bytes; a file not found is a null '
       'resource, which stops at 0x0013B34C', (0x0013B354, 'held')) +
    _w('the room a font file\'s load leaves is never exactly short of the font\'s 0x50 bytes in these heaps (the load '
       'takes several blocks of its own); ours stops there with the original\'s fault (0x00420F18, FIX (A))',
       (0x0013B370, 'held')) +
    _w('the loop\'s index is 0 or 1, always below 2', (0x0013B390, 'failed')) +
    _w('0x00420308 clears the font\'s file just before it tests it', (0x00420370, 'failed'),
       *_runs(0x00420374, 0x004203CC)) +
    _w('both versions asked for (0x03000000, 0x04000000) have a last byte of 0, never above a file\'s',
       (0x003E6650, 'held')) +
    _w('a CFNT or FFNT file reaches the converter and the kerning search only past the header check, which wants at '
       'least two blocks', (0x004210D4, 'held'), (0x00421044, 'held')) +
    _w('the items\' slots are two, made with the page\'s count of 2 (none: a count of 0): while the list is below its '
       'count a slot is free', (0x003305A0, 'failed'), (0x003305A4, 'held'), (0x003305A8, 'failed'),
       (0x003305AC, 'held')) +
    _w(E_TEXTS, (0x00330614, 'failed'), (0x00330620, 'failed'), (0x00330638, 'held'), (0x00330618, 'run'),
       (0x00330624, 'run')) +
    _w(E_END, (0x00494DA4, 'failed')) +
    _w('the harness has no controller manager after the run: the input task cannot be made then (the first root heap '
       'is full) and the original\'s run faults when it is made before; a wrapper\'s registration (0x004981A4) is '
       'tested with the input task\'s', (0x004A0B7C, 'held'), (0x004A0B80, 'held'), (0x004A0B84, 'failed'),
       *_runs(0x004A0B88, 0x004A0B9C)) +
    _w(E_TARGETS, (0x004A0BE4, 'held'), (0x004A0BF0, 'held'), (0x0048AB44, 'failed'), (0x0048AB48, 'failed')) +
    _w('0x004945FC\'s one caller gives it the six entries of 0x006A8A88 ([0, 1, 16, 17, 18, 19]) with its flag 0: no '
       'count above 32, no stick bits looked for, no 0xF in it', (0x00494600, 'held'), (0x0049463C, 'failed'),
       (0x0049467C, 'held'), (0x00494688, 'held'), *_runs(0x00494640, 0x0049466C), (0x0049469C, 'run'),
       (0x004946A0, 'run')) +
    _w('the ring\'s buffer is the singleton\'s own +0x68, never at address 0', (0x00503E88, 'failed')))


def _font_file(magic=b'FFNT', bom=0xFEFF, version=None, size=None, count=None, order='FTWMKG', links=True,
               cfnt=None):
    """A font file of the test's own (no game data): six blocks at fixed places, of the kinds `order` names in turn
    (F FINF at 0x14, T TGLP 0x34, W CWDH 0x54, M CMAP 0x64, K KRNG 0x78, G GLGR 0x88; any other letter a kind no
    reader knows, its magic the letter four times: X above CMAP's, A below), the sheet at 0x98. Offsets name a block's body (+8). `links` False: no widths, maps or next blocks
    (their words 0)."""
    import struct
    cfnt = magic[:3] == b'CFN' if cfnt is None else cfnt
    places = [(0x14, 0x20), (0x34, 0x20), (0x54, 0x10), (0x64, 0x14), (0x78, 0x10), (0x88, 0x10)]
    names = {'F': b'FINF', 'T': b'TGLP', 'W': b'CWDH', 'M': b'CMAP', 'K': b'KRNG', 'G': b'GLGR'}
    out = bytearray(0xD8)
    glyphs, widths, maps = 0x3C, 0x5C if links else 0, 0x6C if links else 0
    for k, (at, size_k) in zip(order, places):   # each place's block of the kind `order` gives
        out[at:at + 8] = names.get(k, k.encode() * 4) + struct.pack('<I', size_k)
    f = 0x1C
    if cfnt:
        out[f:f + 0x18] = struct.pack('<BbHHBBIII3B', 1, 0x12, 3, 0x0A0B, 8, 1, glyphs, widths, maps, 0x10, 0x0C, 0x0E) + b'\0'
    else:
        out[f:f + 0x18] = struct.pack('<BBHHBBIIII', 1, 0x12, 3, 0x0A0B, 8, 1, 0, glyphs, widths, maps)
    t = 0x3C
    out[t:t + 0x18] = struct.pack('<BBBBIHHHHHHI', 0x0C, 0x0D, 2, 0x0E, 0x40, 0x0A, 0x0B, 0x0F, 0x10, 0x20, 0x10, 0x98)
    out[0x60:0x64] = struct.pack('<I', 0x70 if links else 0)   # CWDH's next (into KRNG's body: any body will do)
    out[0x74:0x78] = struct.pack('<I', 0x80 if links else 0)   # CMAP's next
    out[0x98:0xD8] = bytes(range(0x40))
    version = (0x03000000 if cfnt else 0x04000000) if version is None else version
    order_count = len(order) if count is None else count
    out[0:0x14] = magic + struct.pack('<HHIIHH', bom, 0x14, version, 0xD8 if size is None else size, order_count, 0)
    return out.hex()


FONT_FILES = [_font_file(), _font_file(links=False), _font_file(magic=b'CFNT'), _font_file(magic=b'CFNT', links=False),
              _font_file(order='FTWXKG'), _font_file(order='GTWMKG'), _font_file(order='XTWMKG'), _font_file(magic=b'ABCD'),
              _font_file(magic=b'CFNT', bom=0xFFFE), _font_file(bom=0xFFFE), _font_file(version=0x05000000),
              _font_file(version=0x04010000), _font_file(magic=b'CFNT', version=0x03000001), _font_file(size=0x23),
              _font_file(count=1), _font_file(order='FTWAKG'), _font_file(magic=b'FFNU', count=0),
              _font_file(magic=b'CFNU', count=0), _font_file(magic=b'FFNU', order='GTWMKG'),
              _font_file(magic=b'CFNU', order='GTWMKG')]


@test('startup_e_singletons', sources=startup_run.SOURCES + ME)
def e_singletons(c):
    """Start-up E's singletons, each compared byte for byte after main and the run (tests/objects/startup_render.py):
    the font holder (0x0013B418) and its fonts loaded from the region's archive (0x0013B020 over nw::font's ResFont,
    0x00420F0C, converting each .bffnt file in place, 0x004210B4), the table at 0x0076F090 and its guard; the pause
    menu's holder (0x004AB4D0: the menu 0x003303D4, its input 0x004A0AFC, its page and two items); 0x001664CC's and
    0x00503BE4's singletons; in heaps with and without room for each block."""
    region = ['bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs']
    render = ['run', 'rtask 200000'] + region
    cases = [(NORMAL, render + ['rfont 1']), (NORMAL, render + ['rfont 0']), (NORMAL, render + ['rfont 1', 'rfont 1'])]
    top = render + ['rgx 1', 'rmk', 'rtop']
    cases += [(NORMAL, top + ['rpause']), (NORMAL, top + ['rpause', 'rpause'])]
    base = ['run', 'rtask 80000']
    cases += [(NORMAL, base + [op]) for op in ('r850', 'r898')]
    cases += [(NORMAL, base + [op, op]) for op in ('r850', 'r898')]
    cases += [(NORMAL, base + ['rfill 0', op]) for op in ('r850', 'r898', 'rpause')]
    # The pause menu with room for its holder alone, its menu, its page and its items' slots, and around each.
    cases += [(NORMAL, top + ['rfill %x' % k, 'rpause']) for k in (0x14, 0x20, 0x40, 0x100, 0x228) + tuple(range(0x2C4, 0x440, 0x20))]
    # Showing pages (0x004A09C4): the one shown, none, one not in the history with and without remembering, then each
    # page in the history again (it and those after it leave it).
    pages = top + ['rpause', 'rpage', 'rpage', 'rpage']
    cases += [(NORMAL, pages + ['rshow 0 1', 'rshow ff 1', 'rshow 1 1', 'rshow 2 1', 'rshow 3 0', 'rshow 2 1',
                                'rshow 1 1', 'rshow 3 1', 'rshow 0 1'])]
    # nw::font's reader on files of the test's own: each kind, converted with and without its optional links, a block
    # no reader knows, no FINF, and each header check failing; a converted file set again (CFNU, FFNU) into a new font,
    # and a font given a second file.
    cases += [(NORMAL, render + ['rff %s 0' % f]) for f in FONT_FILES]
    cases += [(NORMAL, render + ['rff %s 1' % FONT_FILES[k], 'rff - 0']) for k in (0, 2)]
    # The fonts: no room for the holder (each file then loaded and its font kept in no holder), for the holder alone,
    # and no boot record for the region's archive (the file not found: its bytes read through null).
    cases += [(NORMAL, render + ['rfill %x' % k, 'rfont 1']) for k in (0, 0x18)]
    cases += [(NORMAL, ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'rfont 1'])]
    # made up: a page made with a name longer than its room, and longer than a text's cap
    cases += [(NORMAL, top + ['rpause', 'rmpage %x' % n]) for n in (100, 0x40001)]
    startup_run.run(c, 'startup_e_singletons', cases, waive=E_WAIVE, functions=E_FUNCTIONS,
                    start=['run', 'rtask 200000'] + region)


# Start-up H1 (docs/render-task.md, "Start-up H"): the singleton at 0x0070A500 and its set-up, the fader set, and the
# fader tasks its factories make.
H_FUNCTIONS = [(0x004C8E10, 192), (0x004C86E8, 36), (0x004C870C, 0x348), (0x004A3B28, 208), (0x004A3734, 84),
               (0x004A2704, 68), (0x004A261C, 52), (0x004A25E4, 56), (0x004A6C98, 52), (0x004B070C, 16),
               (0x004A6C60, 56), (0x00120024, 0x374), (0x004A7548, 184), (0x004A72B4, 64), (0x004A6D24, 68),
               (0x0014A250, 192), (0x00688420, 56), (0x0037AD48, 0x48), (0x006885D8, 56), (0x003BCA74, 0x78),
               (0x00688490, 56), (0x003A0528, 0x7C), (0x006884C8, 56), (0x003AA5D0, 0x33C), (0x003BC2F0, 216),
               (0x00688648, 0x3C), (0x003C21F4, 132), (0x00688690, 0x58), (0x00688500, 56), (0x003AF0E4, 160),
               (0x00688700, 56), (0x003C49EC, 180), (0x00688610, 56), (0x003C209C, 172), (0x00688738, 56),
               (0x00429DF4, 180), (0x00688538, 0x50), (0x0068828C, 0x68), (0x006885A0, 56), (0x003BC894, 0x40),
               (0x006883E8, 56), (0x0034B60C, 0x50)]
# Each function's code alone: the texts after it (its names, read with `add rX, pc`) are not code.
# Room left in the task's heap when each of the singleton's and its set-up's 22 blocks is asked for (each with its
# 0x10-byte header), so that block is the first with no room.
H_ROOM = (0, 0x2AC, 0x2FC, 0x4E14, 0x4E34, 0x4E84, 0x4EA0, 0x4F10, 0x4F2C, 0x5004, 0x5020, 0x50F8, 0x5114, 0x5174,
          0x5190, 0x51F0, 0x520C, 0x541C, 0x5430, 0x5468, 0x9C80, 0x9CA0)
H_WAIVE = (
    _w('0x004C8E10 builds its array of 0x18 slots in place (0x00100118 on the singleton\'s own +0x58): never null',
       (0x004C8EA8, 'failed'), (0x004C8EAC, 'failed')) +
    _w('the light names\' guard (0x00709E18) is taken by 0x00100174, which on the 3DS\'s one thread answers not 0 at '
       'its first ask', (0x00120054, 'held')) +
    _w('0x003AA5D0 makes its six states\' tables with the count a constant (6): the loops\' counts are never 0 or odd',
       (0x003AA68C, 'held'), (0x003AA698, 'failed'), (0x003AA6B0, 'held'), (0x003AA6E8, 'held'),
       *[(a, 'run') for a in range(0x003AA69C, 0x003AA6AC, 4)]) +
    _w('the circle wipe\'s and the loading fader\'s returns come after their nodes, which need the interface: '
       'startup_layout_faders runs them; with no room for the node, both fault in 0x004B9958',
       *[(a, 'run') for a in (0x003BCAE0, 0x003BCAE4, 0x003BCAE8, 0x003A0598, 0x003A059C, 0x003A05A0)]))
# The 3DS sizes of the tasks factories 1 to 14 make.
H_TASK_SIZES = (0x1EC, 0x1F0, 0x2D8, 0x320, 0x208, 0x208, 0x1F0, 0x1F0, 0x1F0, 0x1F0, 0x210, 0x1EC, 0x2FC, 0x2D4)


@test('startup_h_tasks', sources=startup_run.SOURCES + ME)
def h_tasks(c):
    """Start-up H1's pieces each made against the original after main, the run and a task's heap
    (tests/objects/startup_render.py): the singleton at 0x0070A500 (0x004C8E10) and its set-up's pools and name lists
    (0x004C870C), the fader set (0x0014A250), and each of the 14 fader tasks its table's factories make; in heaps with
    and without room."""
    base = ['run', 'rtask 80000']
    # The set-up reads the effect system from the effect holder (0x0070A518): made and set up, made only, and none.
    held = ['run', 'eheap 200000', 'ehold', 'emake 1 1', 'rtask 80000']
    cases = [(NORMAL, held + ['r70a']), (NORMAL, held + ['r70a', 'r70a']), (NORMAL, held[:3] + ['rtask 80000', 'r70a']),
             (NORMAL, base + ['r70a'])]
    cases += [(NORMAL, base + ['rfaders']), (NORMAL, base + ['rfaders', 'rfaders']), (NORMAL, base + ['rfill 0', 'rfaders'])]
    cases += [(NORMAL, held + ['rfill %x' % k, 'r70a']) for k in H_ROOM]
    cases += [(NORMAL, base + ['rfmk %x' % i]) for i in range(1, 15)]
    # No room for the task, and room for the task alone.
    cases += [(NORMAL, base + ['rfill 0', 'rfmk %x' % i]) for i in range(1, 15)]
    cases += [(NORMAL, base + ['rfill %x' % (n + 0x10), 'rfmk %x' % i]) for i, n in enumerate(H_TASK_SIZES, 1)]
    # The loading fader (factory 4) with room for the task and each of its capture's blocks, its states' tables and
    # its names in turn.
    cases += [(NORMAL, base + ['rfill %x' % k, 'rfmk 4']) for k in range(0x340, 0x700, 0x10)]
    startup_run.run(c, 'startup_h_tasks', cases, waive=H_WAIVE, functions=H_FUNCTIONS)


# The slots the task manager calls on the new tasks (0x0049F7D4 calls the attaches, the pauses and the enter), the
# method trees' attach by kind (0x00499E80 into 0x00499EF4) and the node's detach (0x00490C38): the fader tasks' (sead's
# Task, their draw slots empty) and the render task's (its bases').
H_SLOT_FUNCTIONS = [(0x0049F7D4, 0x60), (0x0048D960, 104), (0x0049F9B0, 24), (0x0048E0AC, 4), (0x0048E0B0, 104),
                    (0x0048DCD0, 52), (0x0048D9C8, 8), (0x00490C38, 0x70), (0x0048DB9C, 0x14), (0x0025D84C, 8), (0x0025D858, 4),
                    (0x003AF0E0, 4), (0x0048FF84, 104), (0x0048FFEC, 228), (0x0049FE00, 116), (0x0048FC48, 140),
                    (0x0010EE50, 144), (0x0048FDC8, 64), (0x0048FE08, 368), (0x00580850, 16),
                    (0x00499E80, 0x74), (0x00499EF4, 0x0049A010 - 0x00499EF4)]
H_SLOT_WAIVE = (
    _w('the nodes\' pause delegate (+0x48) is never set: nothing in the start-up sets one',
       *[(pc, 'failed') for pc in (0x0048D9A0, 0x0048E0D4, 0x0048FFA8, 0x00490014, 0x00490050, 0x00490080, 0x0049FE30)],
       *[(pc, 'held') for pc in (0x0048E104, 0x0048FFD8, 0x004900BC, 0x0049FE60)],
       *[(pc, 'run') for start in (0x0048D9A4, 0x0048E0D8, 0x0048FFAC, 0x00490018, 0x00490054, 0x00490084, 0x0049FE34)
         for pc in range(start, start + 0x18, 4) if pc not in (0x0048D9B8, 0x0049002C, 0x00490098)]) +
    _w('the words of the jump tables at 0x0048FDD8, 0x0048FE1C, 0x00499E90 and 0x00499F00: data, not code',
       *[(pc, 'run') for pc in list(range(0x0048FDDC, 0x0048FDF0, 4)) + list(range(0x0048FE20, 0x0048FE48, 4))
         + list(range(0x00499E94, 0x00499EA8, 4)) + list(range(0x00499F04, 0x00499F2C, 4))]) +
    _w('the method tree is always the game\'s (0x0049546C): sead\'s check of its type never answers no, and the '
       'check\'s guarded static is taken at its first ask (0x00100174 on the 3DS\'s one thread)',
       (0x0048FE7C, 'held'), (0x0048FE9C, 'held'), (0x0048FEB4, 'failed'), (0x0048FEB8, 'run'), (0x0048FEF8, 'held'),
       (0x0048FF18, 'held'), (0x0048FF30, 'failed'), (0x0048FF34, 'run')))
H_SLOT_BASE = ['run', 'rtask 80000']


@test('startup_h_slots', sources=startup_run.SOURCES + ME)
def h_slots(c):
    """The slots the task manager calls when it enters the start-up's new tasks, against the original after main, the
    run and a task's heap (tests/objects/startup_render.py): each fader task made and entered as the manager enters it
    (0x0049F7D4), one after another; a fader's slots one by one (sead's Task: the calc node under the manager's +0x130,
    the prepare node in the method tree's AppCalc and out again, the pauses, the node got for each kind); the render
    task's (the nodes' pauses, its calc node in the tree as kind 0, as 1, or under its parent's node, its draw nodes as
    7, 0x10 and 0xA, the node got for each kind, the screens of kinds 2 to 4 both ways); and the method tree's attach
    for every kind, kinds 2 to 4 for each screen (put at the front, 0x00490AB8).
    Each answer gives every node's links, lock and pause flag."""
    made = [1] + list(range(4, 15))   # 0, 2 and 3 need the interface: startup_layout_faders
    cases = [(NORMAL, H_SLOT_BASE + ['rfmk %x' % i, 'rent']) for i in made]
    cases.append((NORMAL, H_SLOT_BASE + ['rfmk 6', 'rent', 'rfmk 7', 'rent', 'rfmk 8', 'rent']))
    fader = ['rfs 3c', 'rfs 40', 'rfs 10 1', 'rfs 14 1', 'rfs 10 0', 'rfs 14 0', 'rfs 50 0', 'rfs 50 1', 'rfs 50 2',
             'rfs 50 ffffffff', 'rfs 44', 'rfs 48', 'rfs 3c', 'rfs 30']
    cases += [(NORMAL, H_SLOT_BASE + ['rfmk %x' % i] + fader) for i in (6, 7)]
    # The prepare node detached with the render task's calc node after it in AppCalc, then with that node under it
    # (the render task's parent the fader), and again with no lock.
    cases.append((NORMAL, H_SLOT_BASE + ['rfmk 6', 'rfs 3c', 'rts 3c', 'rfs 44']))
    cases.append((NORMAL, H_SLOT_BASE + ['rfmk 6', 'rfs 3c', 'rtpar', 'rts 3c', 'rfs 44', 'rfs 44']))
    kinds = ['rts 50 %x' % k for k in list(range(0x12)) + [0xFFFFFFFF]]
    cases.append((NORMAL, H_SLOT_BASE + ['rts 3c', 'rts 40', 'rts 10 1', 'rts 14 1', 'rts 10 0', 'rts 14 0'] + kinds
                  + ['rmt 0 0', 'rmt 1 1', 'rts 50 2', 'rts 50 3', 'rts 50 4']))
    cases += [(NORMAL, H_SLOT_BASE + ['rts 50 %x' % k]) for k in (3, 4)]   # the type check's guard first taken here
    cases.append((NORMAL, H_SLOT_BASE + ['rt61 0', 'rts 3c']))
    cases.append((NORMAL, H_SLOT_BASE + ['rfmk 6', 'rtpar', 'rts 3c']))
    attach = ['rmtat %x' % k for k in [0, 1] + list(range(5, 0x12)) + [0xFFFFFFFF]]
    cases.append((NORMAL, H_SLOT_BASE + attach + ['rmt 0 2', 'rmt 1 2', 'rmtat 2', 'rmtat 3', 'rmtat 4']))
    for kind in (2, 3, 4):
        for screen in (0, 1):
            cases.append((NORMAL, H_SLOT_BASE + ['rmt %d %d' % (kind != 2, screen), 'rmtat %x' % kind]))
    startup_run.run(c, 'startup_h_slots', cases, waive=H_SLOT_WAIVE, functions=H_SLOT_FUNCTIONS)


# The root task's base's slots (0x0049B800 to 0x0049BA34) and the method tree's push at the front they reach.
ROOT_SLOT_FUNCTIONS = [(0x0049B800, 140), (0x0049B88C, 140), (0x0049B918, 8), (0x0049B920, 8), (0x0049B928, 56),
                       (0x0049B968, 104), (0x0049B9D0, 104), (0x00490AB8, 160), (0x0049FC24, 64)]
ROOT_SLOT_WAIVE = (
    _w('the words of the jump table at 0x0049B92C: data, not code',
       *[(pc, 'run') for pc in range(0x0049B938, 0x0049B948, 4)]) +
    # Dead: the function itself rules them out.
    _w('the node put in has been written through (0x00490ADC) before it is tested: never null',
       (0x00490B34, 'failed'), (0x00490B38, 'held')))


@test('startup_root_slots', sources=startup_run.SOURCES + ME)
def root_slots(c):
    """The root task's slots (docs/render-task.md, "The root task's slots") against the original after main, the run and
    a task's heap (tests/objects/startup_render.py): its nodes in the method tree as kinds 0 and 2, as 1 and 3, or
    under its parent's nodes (another root task's, the render task's) with the draw node first there, on either screen
    and on none; nodes that carry a subtree of their own put in, so its lock is set over it; the pauses, the detaches
    and the node got for each kind. Each answer gives every node's links, lock and pause flag."""
    b = H_SLOT_BASE + ['rroot']
    both = ['ros 3c', 'ros 40']
    kinds = ['ros 50 %x' % k for k in list(range(8)) + [0xFFFFFFFF]]
    cases = [(NORMAL, b + both + ['ros 10 1', 'ros 14 1', 'ros 10 0', 'ros 14 0'] + kinds + ['ros 44', 'ros 48', 'ros 44',
                                  'ros 48'] + both),
             (NORMAL, b + ['ro61 0'] + both)]
    # Two and three on each screen: the last put in is the first child.
    for screen in (0, 1, 2):
        for flag in ('ro61 0', 'ro61 1'):
            mt = ['rmt 0 %d' % screen, 'rmt 1 %d' % screen]
            cases.append((NORMAL, b + mt + [flag] + both + ['rroot', flag] + both + ['rroot', flag] + both
                          + ['rosel 1', 'ros 48', 'rosel 0'] + both))
    # Under the render task (its nodes in the tree, and not), and under another root task.
    cases.append((NORMAL, b + ['ropar r', 'rts 3c', 'rts 40'] + both))
    cases.append((NORMAL, b + ['ropar r'] + both))
    under = b + ['rroot', 'ropar 0'] + both
    cases.append((NORMAL, under + ['rosel 0'] + both))   # the first one's node goes in with a child below it
    cases.append((NORMAL, under + ['rroot', 'ropar 0'] + both + ['rroot', 'ropar 2'] + both + ['rosel 0'] + both
                  + ['ros 44', 'ros 48']))   # with two children, the first of which has one of its own
    cases.append((NORMAL, under + ['rroot', 'ropar 1'] + both + ['rosel 0'] + both + both))
    # A parent with no node for the draw (a fader), and one with none at all.
    cases.append((NORMAL, b + ['rfmk c', 'ropar f'] + both, 'fault@490ac4'))
    cases.append((NORMAL, b + ['ropar n', 'ros 3c'], 'fault@490a24'))
    # The nodes' pause listeners told, and told again of the flag they have.
    cases.append((NORMAL, b + both + ['ropd'] + ['ros %s %d' % (s, v) for v in (1, 1, 0, 0) for s in ('10', '14')]))
    startup_run.run(c, 'startup_root_slots', cases, waive=ROOT_SLOT_WAIVE, functions=ROOT_SLOT_FUNCTIONS)


# A fader's calc and the task it asks for (sead's Task; src/game/sead/task.cpp, task_mgr.cpp).
FADER_FUNCTIONS = [(0x0048DD08, 932), (0x0048D9D0, 224), (0x0048D934, 44), (0x0049DBDC, 100), (0x0049F8C4, 44),
                   (0x0049DC40, 0x0049DE30 - 0x0049DC40),
                   (0x0049D2FC, 0x0049D3B8 - 0x0049D2FC),   # the rest of 0x0049D1EC: startup_main_loop
                   (0x0049D604, 0x0049D748 - 0x0049D604)]   # the rest of 0x0049D4A8: startup_make
FADER_WAIVE = (   # dead: the function itself rules them out
    _w('the state read again under the lock: the same 1 as just before', (0x0048DF1C, 'held')) +
    _w('0x0048D9D0 has just set the state to 0, so its kill of the old task never runs',
       (0x0048DA28, 'failed'), *[(pc, 'run') for pc in range(0x0048DA2C, 0x0048DA3C, 4)]) +
    _w('with no free request the original has already faulted linking its node (0x0010F1E4)', (0x0049DCD8, 'held')))


@test('startup_fader_calc', sources=startup_run.SOURCES + ME)
def fader_calc(c):
    """A fader's calc (0x0048DD08; docs/render-task.md, "A fader's calc") and what it asks for, against the original after
    main, the run and a task's heap (tests/objects/startup_fade.py), on tasks of the game's plainest fader class: every
    state it steps, one step before, at and after each limit, in each of the five ways it changes tasks, with and without
    the tasks it changes between, those the original reads through null included; the request it makes (0x0048D9D0,
    0x0049DBDC, 0x0049DC40) with room in the pool and none, with one slot, two and the same twice; and the manager's
    beforeCalc telling a request's slots of its task (0x0049D1EC). Every call of the tasks' slots, in order, and every
    word, node and request are compared."""
    b = H_SLOT_BASE + ['fdrop']
    far = 'ffffffff'
    one, two, three = ['fk - -'], ['fk - -'] * 2, ['fk - -'] * 3
    cases = []
    # Idle, a state past the last, and each state around its limit (the steps are signed).
    for state in ('0', '4', 'ff'):
        cases.append((NORMAL, b + one + ['fs 0 0 40 1 2 3 1 ' + state, 'fc 0']))
    for step in (0x1D, 0x1E, 0x1F, 0x80000000, 0xFFFFFFFF):
        for how in (0, 5):
            cases.append((NORMAL, b + one + ['fs 0 %x %x 1e 20 3e 0 1' % (how, step), 'fc 0']))
        for there in (0, 1):
            cases.append((NORMAL, b + two + ['fo 0 - 1', 'fs 0 0 %x 1c 1e 3e %x 2' % (step, there), 'fc 0']))
        cases.append((NORMAL, b + one + ['fs 0 0 %x 2 4 1e 1 3' % step, 'fc 0']))
    cases.append((NORMAL, b + one + ['fs 0 0 5 %s 3 4 0 1' % far, 'fc 0', 'fs 0 0 7fffffff 7ffffffe 3 4 0 1', 'fc 0']))
    # The fade in over: the two tasks' flags, with each, both and none.
    for old, new in (('-', '-'), ('1', '-'), ('-', '2'), ('1', '2')):
        cases.append((NORMAL, b + three + ['ff 1 %s' % far, 'ff 2 7', 'fo 0 %s %s' % (old, new), 'fs 0 0 9 2 4 8 1 3', 'fc 0']))
    # The fade in starting: the new task told in way 1 alone.
    for how in range(6):
        cases.append((NORMAL, b + two + ['fo 0 - 1', 'fs 0 %x 9 2 4 8 1 2' % how, 'fc 0']))
    cases.append((NORMAL, b + one + ['fs 0 1 9 2 4 8 1 2', 'fc 0'], 'fault@48e06c'))
    # The fade out over, in each way.
    out = lambda how: 'fs 0 %x 9 2 4 8 0 1' % how
    cases += [(NORMAL, b + three + ['fo 0 1 2', out(how), 'fc 0', 'fc 0']) for how in (0, 1, 2, 3, 5)]
    cases.append((NORMAL, b + two + ['fk 1 -', 'fo 0 1 -', out(1), 'fc 0']))   # the old task with one below it
    cases += [(NORMAL, b + one + [out(1), 'fc 0'], 'fault@49d790'), (NORMAL, b + one + [out(2), 'fc 0'], 'fault@48df60'),
              (NORMAL, b + two + ['fo 0 1 -', out(2), 'fc 0'], 'fault@48df88'),
              (NORMAL, b + one + [out(3), 'fc 0'], 'fault@48dff8'), (NORMAL, b + one + [out(4), 'fc 0'], 'fault@48de50')]
    # Way 4, back to a task above the old one: with none named, the old one's parent, one named above that.
    chain = b + ['fk - -', 'fk - -', 'fk 1 -', 'fk 2 -']
    cases += [(NORMAL, chain + ['fo 0 3 -', out(4), 'fc 0']), (NORMAL, chain + ['fo 0 3 2', out(4), 'fc 0']),
              (NORMAL, chain + ['f60 2 7', 'fo 0 3 1', out(4), 'fc 0']),
              (NORMAL, chain + ['fo 0 3 1', out(4), 'fc 0'], 'fault@49d790'),
              (NORMAL, chain + ['fo 0 1 3', out(4), 'fc 0'], 'fault@49d790'),
              (NORMAL, chain + ['fo 0 1 -', out(4), 'fc 0'], 'fault@48deb4')]
    # A task asked for by a fader, made, told and faded in to; then a second one the first is killed for.
    ready = ['fb', 'fst 1 2', 'fb']
    whole = b + one + ['fr 0 -'] + ready + ['fs 0 0 9 2 4 8 1 2', 'fc 0', 'fs 0 0 9 2 4 8 1 3', 'fc 0']
    cases.append((NORMAL, whole))
    cases.append((NORMAL, whole + ['fo 0 1 -', out(1), 'fc 0', 'fb', 'fst 2 2', 'fb', 'fc 0']))
    cases.append((NORMAL, whole + ['fr 0 -']))
    cases.append((NORMAL, b + one + ['fr 0 -', 'fr 0 -']))   # not idle
    # The slots: none, another task's, the fader's own twice, one moved from a request to the next.
    cases.append((NORMAL, b + two + ['fr - -', 'fb', 'fst 2 2', 'fb', 'fb']))
    cases.append((NORMAL, b + two + ['fr - 1', 'fb', 'fst 2 2', 'fb']))
    cases.append((NORMAL, b + two + ['fr 0 1', 'fb', 'fst 2 2', 'fb']))
    cases.append((NORMAL, b + two + ['fr 0 0', 'fb', 'fst 2 2', 'fb']))
    cases.append((NORMAL, b + two + ['fr - 1', 'fr - 1', 'fr 0 1', 'fr 1 -']))
    # A task made at once with a slot: free, waiting on a request, and the fader's own.
    cases.append((NORMAL, b + two + ['fk - 1', 'fr - 1', 'fk - 1', 'fb', 'fk 0 0']))
    for how in (0, 1, 2, 3, 4):   # what the fader's own slot makes of the task told
        cases.append((NORMAL, b + two + ['fs 0 %x 0 1 2 3 0 0' % how, 'fr - 0', 'fb', 'fst 2 2', 'fb']))
    for n in (0x1F, 0x20, 0x21):
        cases.append((NORMAL, b + one + ['fpool %x' % n, 'fr 0 -']))
        cases.append((NORMAL, b + one + ['fpool %x' % n, 'fr - -']))
    # Made up: the lock another thread's; a slot with no handler; a slot whose flag and list disagree, before it is put
    # in and as it is told; a pool with no free request below its count.
    cases.append((NORMAL, b + three + ['fo 0 1 2', out(2), 'fcl 0', 'fc 0']))
    told = ['fb', 'fst 2 2', 'fb', 'fb']
    cases += [(NORMAL, b + two + ['fhand 1 %d' % how, 'fr - 1'] + told) for how in (0, 1, 2)]
    cases += [(NORMAL, b + two + ['fhand 1 %d' % how, 'fk - 1']) for how in (0, 1, 2)]
    for again in ('fr - 1', 'fr 1 -', 'fk - 1'):
        cases.append((NORMAL, b + two + ['fslot 1 1 0', again]))
        cases.append((NORMAL, b + two + ['fr - 1', 'fslot 1 0 1', again]))
    cases.append((NORMAL, b + two + ['fempty', 'fr - -'], 'fault@10f1e4'))
    startup_run.run(c, 'startup_fader_calc', cases, waive=FADER_WAIVE, functions=FADER_FUNCTIONS)


FADER_SET_FUNCTIONS = [(0x0014A354, 128), (0x0048E128, 24), (0x0048E118, 16), (0x0025D85C, 16), (0x0034B510, 16),
                       (0x003AA148, 40), (0x003AEF6C, 16), (0x003BC09C, 16), (0x003BC604, 16), (0x003C2178, 12),
                       (0x003AA100, 4)]
FADER_SET_WAIVE = ()


@test('startup_fader_set', sources=startup_run.SOURCES + ME)
def fader_set(c):
    """A fader of the set made ready (0x0014A354), against the original after main, the run and a task's heap
    (tests/objects/startup_fade.py): each of the 15 (FaderNone standing in for the three with layouts, startup_layout_faders'),
    with its class's steps, twice; with each of them busy in turn; with the set's list empty, not empty and below 0; and
    the framework's +0x168 with bits set and none; and the loading fader's handler for its last state (0x003AA100)."""
    b = H_SLOT_BASE + ['bsing 20000 1', 'rm1c 1', 'fset']
    cases = [(NORMAL, b + ['fsgo %x 0' % i, 'fsgo %x fffffff8' % i]) for i in range(15)]
    cases.append((NORMAL, b + [o for i in range(15) for o in ('fsbusy %x %x' % (i, 1 + i % 3), 'fsgo 5 0', 'fsbusy %x 0' % i)]))
    cases.append((NORMAL, b + [o for n in ('1', '2', '0', 'ffffffff') for o in ('fslist ' + n, 'fsgo 6 10')]))
    cases.append((NORMAL, b + ['fsnone 3', 'fsgo 0 0'], 'fault@14a36c'))
    cases.append((NORMAL, H_SLOT_BASE + ['fset', 'fsgo 0 0'], 'fault@14a3b0'))   # no engine singleton
    cases.append((NORMAL, H_SLOT_BASE + ['rfmk 4', 'rfexec 5']))   # the loading fader's one handler that is ported
    startup_run.run(c, 'startup_fader_set', cases, waive=FADER_SET_WAIVE, functions=FADER_SET_FUNCTIONS)


FIRST_FUNCTIONS = [(0x0014ADB4, 96), (0x00688458, 56), (0x0025D9E8, 20), (0x0037B310, 0x0037B6B8 - 0x0037B310),
                   (0x0037B760, 0x0037B7FC - 0x0037B760), (0x0037B1F0, 4)]
FIRST_WAIVE = (   # dead: the constructor itself sets the number of states, 9
    _w('the constructor has just set 9 states: more than none, an odd count, more than one',
       (0x0037B3D8, 'held'), (0x0037B3E4, 'held'), (0x0037B3FC, 'held'), (0x0037B438, 'held')))


@test('startup_first_scene', sources=startup_run.SOURCES + ME)
def first_scene(c):
    """The first scene (docs/render-task.md, "The first scene") against the original after main, the run and a task's
    heap: its task by its factory (0x00688458, 0x0037B310), every block, state table and name, in heaps with less and
    less room and with no engine; and the scene asked for (0x0014ADB4) with a fader, with the set busy and with no
    place in the pool, then its task made by the manager, to the fault in its prepare (0x0025D9A0), which needs the
    render singleton. 'startup_first_scene_start' runs the prepare after the whole start."""
    b = H_SLOT_BASE + ['bsing 20000 1', 'rm1c 1']
    cases = [(NORMAL, b + ['rscene', 'rscene', 'rsenter 6']), (NORMAL, H_SLOT_BASE + ['rscene'], 'fault@37b36c'),
             # no room for the task, the state tables, the exit table, the names
             (NORMAL, b + ['rfill 0', 'rscene']), (NORMAL, b + ['rfill 100', 'rscene'], 'fault@37b3b4'),
             (NORMAL, b + ['rfill 1b0', 'rscene'], 'fault@37b3f0'), (NORMAL, b + ['rfill 200', 'rscene'], 'fault@10bee4')]
    ask = b + ['fset', 'fdrop']
    cases += [(NORMAL, ask + ['rfirst', 'rfirst', 'rbefore', 'lsleep 1'], 'fault@1323a8'),
              (NORMAL, ask + ['fsbusy 4 1', 'rfirst', 'rbefore']), (NORMAL, ask + ['fpool 20', 'rfirst'])]
    startup_run.run(c, 'startup_first_scene', cases, waive=FIRST_WAIVE, functions=FIRST_FUNCTIONS)


# What the root task's prepare needs from the libraries: nn::hid's (ihook), nn::cfg's (bcfgset), the Play Coin
# library's (bcoinset), the sound archive's (popen) and the audio manager's (aopen) answers, and the GPU's (rcfg 0).
ROOT_PREPARE_BASE = ['run', 'ihook', 'rcfg 0', 'bcfgset 1 1 31 1 0 0', 'bcoinset 0 5 0 4', 'popen 3 1 6000001 7 1 1 0 0',
                     'aopen 1 1 1 100 80 200 300 40 180 1']


# The first scene's slots and what they call (docs/render-task.md, "The first scene").
FIRST_SLOT_FUNCTIONS = [
    (0x001339A4, 728), (0x00133C7C, 184), (0x0014A70C, 28), (0x0014A814, 28), (0x0014A980, 12), (0x0014AA1C, 0x12C), (0x0014AB68, 0x4C), (0x0014ABC0, 0xC),
    (0x0014ABEC, 48), (0x0014B188, 40), (0x0014CEA4, 64), (0x00152B6C, 0x128), (0x0019CE50, 160),
    (0x001E0C5C, 0x001E0E30 - 0x001E0C5C), (0x001E0EF8, 8), (0x001E0F00, 312), (0x001E1750, 0xDC),
    (0x0025D92C, 92), (0x0025D9A0, 0x30), (0x00297A04, 0x68), (0x0029FAB4, 0xC0), (0x00328938, 76), (0x00370608, 168),
    (0x003706B0, 164), (0x00370A9C, 100), (0x0037AFFC, 0x24), (0x003C02E0, 0x28), (0x003C03A0, 0x1C), (0x003C03E8, 8), (0x003CEACC, 44),
    (0x003D0ECC, 216), (0x003F7D70, 560), (0x0048DAB4, 232), (0x0049D884, 92), (0x0049E254, 372),
    (0x0049F734, 56), (0x0049F79C, 28), (0x004A1688, 284), (0x004C65A0, 24), (0x0048CF74, 140)]
ROOT_GUARD = ('the guarded static of a type\'s runtime check, set on its first use: each of these is the first and only '
              'use in a run, and the guard\'s acquire always succeeds with one thread at it')
LONG_TEXT = ('an end found by the scan is at most at 0x40000, so the test after it always passes (0x0037066C, 0x00370710 and '
             'what runs only then)')
FIRST_SLOT_WAIVE = (
    _w('the current scene was checked at 0x0014AA54', (0x0014AB34, 'held')) +
    _w('the cursor is not below 0 where there is room left: one below 0 rounds past the region\'s end, which leaves none',
       (0x00133AAC, 'held'), *[(p, 'run') for p in (0x00133AC4, 0x00133AC8, 0x00133ACC)],
       (0x00133B78, 'held'), *[(p, 'run') for p in (0x00133B90, 0x00133B94, 0x00133B98)]) +
    _w('a part carved ends where the region it comes from ends: bank A\'s in bank A, bank B\'s in bank B',
       (0x00133B1C, 'failed'), (0x00133B20, 'failed'), (0x00133B30, 'failed'),
       *[(p, 'run') for p in range(0x00133B34, 0x00133B54, 4)],
       (0x00133BE8, 'held'), (0x00133BEC, 'held'), (0x00133C18, 'failed'), (0x00133C1C, 'failed')) +
    _w(ROOT_GUARD, (0x001E0C8C, 'held'), (0x001E0CF8, 'held')) +
    _w('the array\'s constructor gives back the array it is given, a member', (0x00152C18, 'failed'), (0x00152C1C, 'failed')) +
    _w('the loop\'s first check: 0 against its 20', (0x0019CE94, 'held')) +
    _w('0x504 past the block given is never 0, and with no block the disposer\'s write has faulted by then',
       (0x0029FAEC, 'held'), (0x0029FB0C, 'held')) +
    _w('r5 is 0 from 0x003D0EDC on', (0x003D0F68, 'held')) +
    _w(LONG_TEXT, (0x0037066C, 'failed'), (0x00370670, 'run'), (0x00370710, 'failed'), (0x00370714, 'run')))


@test('startup_first_scene_slots', sources=startup_run.SOURCES + ME)
def first_scene_slots(c):
    """What the first scene's slots call, against the original after main, the run and a task's heap
    (tests/objects/startup_first.py): the resource root's slots and the VRAM's opened and closed at every level; the
    scene's prepare to its stop, and its exit; the next scene asked for each way 0x0014AA1C can answer, with the sound told; two task classes compared, and a running task found by its class; the
    fade from a task;
    the StreetPass object in heaps with less and less room, its texts and the SDK's box."""
    b = H_SLOT_BASE + ['bsing 20000 1', 'rm1c 1']
    s = b + [POPEN % 5, 'rroot', 'rscene', 'rzput e14 1', 'rzput e18 1', 'rzput e28 1', 'rzput r10c 1', 'fset']
    e = H_ENTER_BASE + ['rm1c 1', 'rscene']
    x = ['run', 'eheap 200000', 'ehold', 'emake 1 1', 'rtask 80000', 'bsing 20000 1', 'rm1c 1', 'rscene', 'rinst']
    C = [(NORMAL, b + ops) for ops in (
        ['rzroot o 0', 'rzroot o 1', 'rzroot v 0 1234', 'rzroot v 1 880', 'rzroot o 3', 'rzroot o 2', 'rzroot a 2',
         'rzroot c 4', 'rzroot c 0', 'rzroot c 3', 'rzroot c 1', 'rzroot s 0', 'rzroot x 0'],
        ['rzroot o 7', 'rzroot c 7'], ['rzroot p 8', 'rzroot q 8', 'rzroot p 9', 'rzroot q 9', 'rzroot q 3'], ['rzroot o 6', 'rzroot v 1 11', 'rzroot v 0 7', 'rzroot c 2', 'rzroot p 1', 'rzroot p 5', 'rzroot q 6',
         'rzroot q 0', 'rzroot q 2'],
        ['rzroot v 0 300000', 'rzroot o 2', 'rzroot c 1'], ['rzroot v 1 300000', 'rzroot o 2'],
        # a cursor below 0, below VRAM, and 0
        ['rzroot v 0 80000000', 'rzroot v 1 80000000', 'rzroot o 1'], ['rzroot v 0 ff000000', 'rzroot v 1 ff000000', 'rzroot o 1'],
        ['rzroot v 0 e0f15980', 'rzroot v 1 e0bd3f80', 'rzroot o 1'], ['rzroot v 1 ffc00000', 'rzroot o 1'],
        ['rzroot v 0 1e0000', 'rzroot v 1 200000', 'rzroot o 1', 'rzroot v 0 12345', 'rzroot o 2'],
        # closed below 0, which leaves the level at -2, and opened again
        ['rzroot o 2', 'rzroot q ffffffff', 'rzroot p 0', 'rzroot p ffffffff', 'rzroot q fffffffe', 'rzroot p 2'],
        ['rzstreet', 'rzstreet'], ['rzbox 1', 'rzbox 0', 'rzput cec 1 0', 'rzbox 0', 'rzput cec 0 1', 'rzbox 0'],
        ['rztext %d %s' % (w, t) for w in (0, 1) for t in ('0', '41', '90041', 'a0041', 'b0041', '200041 42', '3042 d83d')],
        ['rzsame ' + p for p in ('2 0 2 0', '2 0 2 1', '1 5 1 5', '1 5 1 6', '1 5 2 0', '3 ab 3 ab', '3 ab 3 ac', '3 ab 3 abc',
                                 '3 abc 3 ab', '0 5 0 5', '4 1 4 1')] + ['rzone 3 ab', 'rzone 2 1'],
        ['rscene', 'rzown', 'rzown'],
        # put in the method tree with a place of its own, with none, and under a parent
        ['rroot', 'rscene', 'rzattach 0'], ['rroot', 'rscene', 'rzput t61 0', 'rzattach 0'], ['rroot', 'rscene', 'rzattach 1'])]
    # a slot opened at -1: its name would be the words before the names' table (FIX (A))
    C.append((NORMAL, b + ['rzroot o 2', 'rzroot c ffffffff', 'rzroot o 0', 'rzroot c ffffffff', 'rzroot o 1'], 'ours@1e0db4'))
    # the StreetPass object: no room for it, for its receiver, for the heaps, for the thread's parts
    C += [(NORMAL, b + ['rfill %x' % n, 'rzstreet']) for n in (0, 0x500, 0x800, 0x1340, 0x1380, 0x1400)]
    C.append((NORMAL, ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk',
                       'brec 1 LanguageBoot.szs', 'rmsg', 'rzinit', 'rzstreet'], None))
    # a class found among the running tasks
    find = ['rzfind ' + w for w in ('2 3', '2 4', '1 7', '1 8', '3 one', '3 two', '5 1')] + ['rzself 1']
    C += [(NORMAL, s + ['fk - -', 'fk - -', 'rzkind %s 1' % k] + find + ['fst 1 4'] + find + ['f60 1 5'] + find)
          for k in ('2 3', '1 7', '3 one', '5 1')]
    # the next scene asked for
    C += [(NORMAL, s + ['rzask 2 %x %x' % kf]) for kf in ((0, 0), (1, 0), (2, 0), (3, 7), (4, 1))]
    C += [(NORMAL, s + ['fk - -', 'rzkind 2 3 0', 'fst 0 4', 'rzask 2 0 2']), (NORMAL, s + ['rzask 1 5 3']),
          (NORMAL, s + ['rznext']), (NORMAL, s + ['rzput o60 0', 'smap 0 1 1 1 4', 'rznext']),
          (NORMAL, s + ['rzput o60 0', 'rznext'], 'fault@582278'),
          (NORMAL, s + ['rzput e22 1', 'rznext'], 'fault@19aaac'),
          (NORMAL, s + ['rzput t30 1', 'rznext']), (NORMAL, s + ['fsbusy 4 1', 'rznext']),
          (NORMAL, s + ['rzput e28 0', 'rznext', 'rzput e28 1', 'rzput o60 1', 'rznext', 'rzput o61 1', 'rznext']),
          (NORMAL, [o for o in s if o != 'fset'] + ['rznext'], 'fault@14a368')]
    # a task made with a fade from the scene
    C += [(NORMAL, s + ['rzfrom 1 1', 'rzfrom 2 1']), (NORMAL, s + ['rzfrom 0 1', 'rzput t30 0', 'rzfrom 0 1']),
          (NORMAL, s + ['fsbusy 0 1', 'rzfrom 1 1']), (NORMAL, s + ['rzput t60 7', 'rzfrom 1 1']), (NORMAL, s + ['rzput t60 5', 'rzfrom 1 1']),
          (NORMAL, s + ['rzfrom 1 0'], 'fault@49d8a4')]
    # the prepare and the exit
    C += [(NORMAL, e + ['rzslot 28'], 'fault@1674fc'), (NORMAL, e + ['rzstreet', 'rzslot 5c'], 'fault@1674fc'),   # no layout set
          (NORMAL, x + ['rzput e20 0', 'rzput e21 1', 'rzroot o 3', 'rzeff 4 4 4 2', 'rzslot 34', 'rzeff', 'rzroot o 1', 'rzslot 68'] +
           [o for n in ('3 3 3 1', '1 1 1 2', '0 0 0 0') for o in ('rzeff ' + n, 'rzslot 34', 'rzeff')]),
          (NORMAL, [o for o in x if o != 'rinst'] + ['rzslot 34'], 'fault@14cec8'),
          (NORMAL, b + ['rscene', 'rzslot 34'], 'fault@3f7d70')]
    # made up: texts past the cap. A Shadow Link's name and comment of 0x40001 units; two classes of one long name,
    # compared and looked for
    long = 'L' * 0x40001
    C.append((NORMAL, b + ['rztext %d ffff0041 ffff0041 ffff0041 ffff0041 50041' % w for w in (0, 1)]))
    C.append((NORMAL, b + ['rzsame 3 %s 3 %s' % (long, long)]))
    named = ['rzfind 3 ' + long]
    C.append((NORMAL, s + ['fk - -', 'fk - -', 'rzkind 3 %s 1' % long] + named + ['fst 1 4'] + named + ['f60 1 5'] + named))
    startup_run.run(c, 'startup_first_scene_slots', C, waive=FIRST_SLOT_WAIVE, functions=FIRST_SLOT_FUNCTIONS)


FIRST_START_FUNCTIONS = [(0x0025D920, 12), (0x0025D994, 12), (0x002DF3F0, 40), (0x0037AE48, 136), (0x0037AED4, 96),
                         (0x0037B080, 0x24), (0x0037B2B8, 88), (0x0019AA9C, 96), (0x0049816C, 56), (0x0066777C, 324)]
FIRST_START_WAIVE = tuple(   # a virtual member as a handler, which our tables can't hold (the 3DS compiler's encoding)
    _w('the per-frame handler virtual', (0x0037AE80, 'failed'), *_ran(0x0037AE84, 0x0037AE90)) +
    _w('the exit handler virtual', (0x006677B8, 'failed'), *_ran(0x006677BC, 0x006677C4), (0x006677D8, 'failed'),
       *_ran(0x006677DC, 0x006677E4)) +
    _w('the enter handler virtual', (0x0066787C, 'failed'), *_ran(0x00667880, 0x00667888), (0x0066789C, 'failed'),
       *_ran(0x006678A0, 0x006678A8)))
# The whole start: the root task's prepare to its end, then the scene the game makes, or one of the test's with Save's
# made-up files, as the console would have left them.
WHOLE_START = ROOT_PREPARE_BASE + ['bcalc', 'bcalc', 'acalc', 'lsleep 1']
# After it, a task's heap and a scene of the test's as the current one, with the root task's of its own.
FIRST_START_BASE = WHOLE_START + ['rzq bsfill', 'rtask 80000', 'rscene', 'rroot', 'rzput e14 1', 'rzput e18 1', 'rzput e28 1']


# The StreetPass box as the save's format empties it, and as a deleted file takes its own link out of it
# (src/game/app/streetpass.cpp, docs/streetpass.md section 7).
SAVE_BOX_FUNCTIONS = [(0x0025C2E4, 8), (0x00152218, 8), (0x00152220, 152), (0x001520C4, 8), (0x001520CC, 88), (0x004C5D80, 40),
                      (0x004C62C4, 144), (0x004C63C4, 132), (0x004C6454, 36), (0x004C6478, 24), (0x004C6584, 28)]
SAVE_BOX_WAIVE = tuple(
    _w('reading a message that waits to be sent (0x004C5DA8) is not ported: both sides stop at it, and ours keeps none',
       *_ran(0x004C6300, 0x004C6338), *_ran(0x004C6340, 0x004C6354)))


@test('startup_save_box', sources=startup_run.SOURCES + ME)
def save_box(c):
    """The StreetPass box's side of the save on both sides (0x00152220 after Save's format, 0x001520C4 for a deleted
    file), its service answered alike (tests/objects/save_fs_script.py) and compared call by call: after each, the
    receiver's own link, its status, the box's words. The format with the box there, missing, another's, giving no
    message or failing, its delete failing, a format that fails, and two formats; a deleted file with nothing waiting to
    be sent, with something (both stop), and no box; each of the box's calls by hand, the open that starts the service
    again (no caller asks for it) included; and an object with no receiver."""
    q = lambda ops: ['rzq ' + o if o.startswith('b') else o for o in ops]
    start = WHOLE_START + q(['bsfill', 'rtask 80000']) + ['rzinit']
    B = start + ['rzstreet']
    FORMAT = ['bsv 1', 'bsleep 100000', 'bcec q']
    boxed = [['bcec f'] + FORMAT]
    boxed += [['bfs O %s' % code, 'bcec f'] + FORMAT for code in ('c8810bef', 'c8810bea', 'c8a10bf0', 'd8e007f7')]
    boxed += [
        ['bfs D ' + _MEDIA, 'bcec f'] + FORMAT,
        ['bfs f ' + _MEDIA, 'bcec f'] + FORMAT,
        ['bcec f'] + FORMAT + ['bcec f'] + FORMAT,
        ['bcec f', 'bcec d 1234', 'bfs O c8810bef', 'bcec d 1234', 'bcec e', 'bcec d 0'],
        ['bcec s', 'bcec s', 'bcec x', 'bcec c', 'bcec o 0', 'bcec x', 'bfs D ' + _MEDIA, 'bcec o 1', 'bcec x', 'bcec o 0',
         'bcec c', 'bcec c', 'bcec z', 'bcec z'],
        ['bfs O c8810bef c8810bea c8a10bf0 c8a044f0 8000000 7fffffff'] + ['bcec o 0'] * 6,
    ]
    cases = [(NORMAL, B + q(ops), None) for ops in boxed]
    cases.append((NORMAL, B + q(['bfs C 1', 'bcec d 1234']), 'notported@4c5da8'))
    cases += [(NORMAL, B + q(['bcec n', 'bcec ' + op]), 'fault@4c5d88') for op in ('e', 'd 1234')]
    startup_run.run(c, 'startup_save_box', cases, waive=SAVE_BOX_WAIVE, functions=SAVE_BOX_FUNCTIONS, start=start)


@test('startup_first_scene_start', sources=startup_run.SOURCES + ME)
def first_scene_start(c):
    """A first scene past its prepare, after the whole start, against the original (tests/objects/startup_first.py):
    entered, and its frames with the save data's step and Save at work behind them, until the next scene is asked for,
    with a good save, none, an archive not formatted or not the game's own, and each file damaged. The files, the save
    data and the task are compared after each frame. The Wait state's enter and frame by hand: the save's status, the
    frames left, the four buttons; the other states with no messages there; and a wrapper let go of. startup_first_scene_whole has the scene the game makes."""
    W, N = WHOLE_START, FIRST_START_BASE
    q = lambda ops: ['rzq ' + o if o.startswith('b') else o for o in ops]
    R = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000']
    MADE = R + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12, 'bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0']
    GO = ['rzto 0', 'rzslot 30'] + ['rzslot 58', 'bsstep', 'bsleep 100000'] * 6 + ['rzslot 58']
    C = [(NORMAL, N + ['rzrel 2 1', 'rzrel 2 5', 'rzput i670 1', 'rzrel 2 1', 'rzrel 0 2', 'rzrel 0 1'], None)]
    C += [(NORMAL, N + q(o + GO), None) for o in (
        [MADE, R, R + ['bfs m c8a04554']] +
        [MADE + [d] for d in ('bfs i ' + _NF, 'bfinfo 3 1 1', 'bfpoke %s 10 ff' % _COMMON, 'bfpoke %s 100 ff' % _S0,
                              'bfpoke %s 100 ff' % _S1, 'bfpoke %s f00 ff' % _S2, 'bfs p ' + _NF, 'bftrunc %s 1000' % _S1)])]
    # Wait entered and its frame: the save's status, the frames left, the four buttons
    C += [(NORMAL, N + ['rzput 9c0 %x' % n, 'rzto 0'], stop) for n, stop in ((0, None), (1, None))]
    C += [(NORMAL, N + [o for h in ('1a', '19', '13', 'b', '1b') for o in ('rzput hold ' + h, 'rzexec 0')], 'fault@440ef8'),
          (NORMAL, N + ['rzput hold ffffffff', 'rzput tbc 1', 'rzexec 0'], 'fault@440ef8'),
          (NORMAL, N + ['rzput hold ffffffff', 'rzput tbc 0', 'rzexec 0'], None), (NORMAL, N + ['rzput tbc ffff', 'rzexec 0'], None)]
    C.append((NORMAL, N + ['rzput e22 1', 'rznext'], None))
    C.append((NORMAL, N + ['rzput 9c0 0', 'rzto 0', 'rzput tbc 5', 'rzput td0 1', 'rzslot 58', 'rzslot 58'], None))
    C.append((NORMAL, N + q(MADE + ['rzto 0', 'rzslot 30', 'rzput s16 1', 'rzput e20 0', 'rzslot 30', 'rzslot 58', 'rzput hold 1b',
                                    'rzslot 58']), 'fault@440ef8'))
    # each other state entered and its frame, with no holder of the messages' window: the original reads through null
    C += [(NORMAL, N + ['rwinit', 'rzput 9c0 2', 'rzto 0'], 'fault@2dfa8c')]
    C += [(NORMAL, N + ['rwinit', 'rzto %x' % s], stop) for s, stop in (
        (1, 'fault@2dfa8c'), (2, 'fault@2dfb0c'), (3, 'fault@440ef8'), (4, 'fault@440ef8'), (5, 'fault@440ef8'), (6, None),
        (7, 'fault@2df6e0'), (8, 'fault@2df8d4'))]
    C += [(NORMAL, N + ['rzput 9c0 0', 'rzexec %x' % s], stop) for s, stop in (
        (1, 'fault@2df644'), (2, 'fault@5473e0'), (3, 'fault@5473e0'), (4, 'fault@5473e0'), (5, 'fault@2df644'), (6, 'fault@2df6e0'),
        (7, 'fault@5473d0'), (8, 'fault@5473e0'))]
    # changes of state made up: an exit handler, no enter handler, both; with a logger set, to a state with a name and
    # to one past the nine
    C.append((NORMAL, N + ['rzput 9c0 0', 'rzto 1 0 x', 'rzto 2 3 n', 'rzto 0 1 xn', 'rzto 8 0 x'], None))
    C += [(NORMAL, N + ['rzto ' + w], 'notported@10beb4') for w in ('0 1 l', '0 9 l', '2 0 xl')]
    startup_run.run(c, 'startup_first_scene_start', C, waive=FIRST_START_WAIVE, functions=FIRST_START_FUNCTIONS,
                    start=N)


# A frame of the game's first scene after its enter: its method, the task manager's part, the save data's step and Save.
SCENE_FRAME = ['rzslot 58', 'rzframe', 'rzq bsstep', 'rzq bsleep 100000']
WHOLE_SCENE_FUNCTIONS = [(0x0037B020, 0x28), (0x0025C2E4, 8), (0x0025D9A0, 0x48), (0x0048FDA4, 8), (0x0049F76C, 0x30)]


@test('startup_first_scene_whole', sources=startup_run.SOURCES + ME)
def first_scene_whole(c):
    """The game's first scene as the game runs it, against the original: after the whole start the root task asks for it,
    and it is made, prepared (the StreetPass object, the message window with its four buttons) and entered by the task
    manager; then its frames with Save at work, the fader that brought it in run to its end with the start-up's loading
    icon coming in, until it asks for the next scene and tells the sound; then the fader of the next, out to its last
    step (startup_scene_change has the scene going). The method trees are compared once the
    scene is made: the render task's calc is put back after it. Once for each kind of save in docs/first-scene.md's first
    table: the files, what Save calls, the save data and the tasks compared after each step; where the game formats the archive, the
    StreetPass box it empties then (0x00152220), and on from it. And its exit, after its first frames."""
    q = lambda ops: ['rzq ' + o if o.startswith('b') else o for o in ops]
    made = WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill']
    none = ['bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0', 'bsleep 100000']
    good = none + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12, 'bsput 9b8 0 0 0 0 0 0 0 0 0 0 0 0 0']
    enter = ['rzframe', 'ftake 0', 'ftrees'] + SCENE_FRAME * 3
    rest = enter + ['frun 0 98'] + SCENE_FRAME * 3 + ['rzslot 58'] + SCENE_FRAME[1:]
    out = ['ftake e', 'frun 1 1e'] + SCENE_FRAME[1:]
    slots = (_S0, _S1, _S2)
    kinds = [none, none + ['bfs m c8a04554'], good]
    kinds += [good + d for d in (
        # the common file: its checksum, its version, short, gone, not opened, not read, too long
        ['bfpoke %s 10 ff' % _COMMON], ['bfpoke %s 0 3' % _COMMON, 'bfcrc %s 0 1fc' % _COMMON], ['bftrunc %s 100' % _COMMON],
        ['bfdel ' + _COMMON], ['bfs p ' + _NF], ['bfs r ' + _MEDIA], ['bfpoke %s 20f 7' % _COMMON],
        # a slot's first part; slot 1 short, gone, not read; its second and third parts; its last bytes; too long
        *(['bfpoke %s 100 ff' % s] for s in slots), ['bftrunc %s 1600' % _S1], ['bfdel ' + _S1], ['bfs r 0 0 ' + _MEDIA],
        ['bfpoke %s f00 ff' % _S1], ['bfpoke %s 1450 ff' % _S1], ['bfpoke %s 1600 1 2 3 4' % _S1], ['bfpoke %s 16ff 7' % _S1],
        ['bfpoke %s 10 ff' % _COMMON] + ['bfpoke %s 100 ff' % s for s in slots],
        # opening the archive failing once
        ['bfs m c8a04554'], ['bfs m c8a04587'])]
    cases = [(NORMAL, made + q(k + rest + out), None) for k in kinds]
    # the archive's description not read, or not the game's; the format failing: the StreetPass box emptied after it
    cases += [(NORMAL, made + q(good + d + rest + out), None) for d in (
        ['bfs i ' + _MEDIA], ['bfs i c8a04554'], ['bfinfo 3 1 1'], ['bfinfo 4 1 0'], ['bfinfo 3 1 1', 'bfs f ' + _MEDIA])]
    cases += [(NORMAL, made + q(good + ['bfs m ' + _MEDIA] + rest), 'fatal ' + _MEDIA), (NORMAL, made + q(good + enter + ['rzslot 34']), None)]
    startup_run.run(c, 'startup_first_scene_whole', cases, functions=WHOLE_SCENE_FUNCTIONS, start=made)


# The render task's enter and the render singleton's start (docs/render-task.md, "The render singleton's start"), with
# the model builders the start's instances reach that had no test listing them.
H_ENTER_FUNCTIONS = [(0x0014B768, 0x18), (0x00132384, 0x304), (0x0026EC7C, 0xAC), (0x0026EBF8, 0x60),
                     (0x00388090, 0x48), (0x0049840C, 0x60), (0x0057D258, 0x6C), (0x00493EE0, 0x178), (0x00115224, 16),
                     (0x00522E1C, 96), (0x00522F44, 96), (0x005666D4, 124)]
H_ENTER_WAIVE = (
    _w('the game\'s Actor/ZSurface.bch has models: the start always takes its first',
       (0x0013244C, 'failed'), (0x00132454, 'failed'), (0x00132460, 'held')) +
    _w(DEAD, (0x001324E0, 'failed'), (0x001324E4, 'held'), (0x001324F4, 'failed'), (0x001324F8, 'held')) +
    _w('0x0049840C sets the dirty flag just before, and the dirty branch sets +0x05',
       (0x0057D26C, 'held'), (0x0057D298, 'held')) +
    _w('the words of the jump table at 0x00493F20: data, not code', *[(pc, 'run') for pc in range(0x00493F2C, 0x00493F40, 4)]) +
    _w('0x002C2D00 and 0x004CE0BC give the skeleton and the bits no heap: the current heap is taken',
       (0x00522E30, 'held'), (0x00522F58, 'held')))
H_ENTER_BASE = ['run', 'rtask 400000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk',
                'rdef', 'brec 2 ActorCommon.szs', 'rcfg 40', 'rsing 0', 'rload 167 0 1', 'rtop', 'rbot']


@test('startup_h_enter', sources=startup_run.SOURCES + ME)
def h_enter(c):
    """The render task's enter (0x0014B768) and the render singleton's start (0x00132384) against the original after
    main, the run, the boot records, the render manager with its default files, the render singleton, actor 0x167's
    model file and the render task's two viewports (tests/objects/startup_render.py): the surface instance (the first
    model of Actor/ZSurface.bch) and the two stencil instances made and hidden, and the six camera sets reset (the
    look-at camera, its inverse, the perspective with the viewports' aspects and its matrices, the direct projection);
    twice, with each instance word cleared before the second; the viewports' corners giving a NaN, an infinite and a
    -0 aspect; no model file, no viewport, no render task and no render singleton (the original reads through null);
    and the direct projection's set-up (0x00493EE0) for every pivot."""
    b = H_ENTER_BASE
    cases = [(NORMAL, b + ['rstart', 'rstart']), (NORMAL, b + ['rstart', 'rsclr 1', 'rstart']),
             (NORMAL, b + ['rstart', 'rsclr 0', 'rstart']), (NORMAL, b + ['rstart', 'rsclr 2', 'rstart'])]
    for top, bottom in ((('0', '0', '0', '0'), ('80000000', '0', '3f800000', '80000000')),
                        (('7fc00000', '0', '0', '3f800000'), ('0', '0', '7f800000', '3f800000')),
                        (('0', '0', '43c80000', '43700000'), ('41200000', '80000000', '43a00000', '43700000'))):
        cases.append((NORMAL, b + ['rvpf 0 ' + ' '.join(top), 'rvpf 1 ' + ' '.join(bottom), 'rstart']))
    cases += [(NORMAL, [o for o in b if o != 'rload 167 0 1'] + ['rstart'], 'fault@53340c'),
              (NORMAL, b + ['rvp0 1', 'rstart'], 'fault@26ec0c'),
              (NORMAL, b + ['rvp0 0', 'rstart'], 'fault@3880a4'),
              (NORMAL, [o for o in b if o != 'rtop'] + ['rstart'], 'fault@3880a0'),
              (NORMAL, [o for o in b if o != 'rsing 0'] + ['rstart'], 'fault@1323a8')]
    cases.append((NORMAL, b + ['rdpj %x' % k for k in list(range(8)) + [0xFFFFFFFF]]))
    startup_run.run(c, 'startup_h_enter', cases, waive=H_ENTER_WAIVE, functions=H_ENTER_FUNCTIONS,
                    start=b[:b.index('rsing 0')])

# The effect system's set-up (docs/effects.md).
EFFECT_FUNCTIONS = [(0x003F8600, 96), (0x003F8500, 24), (0x003F6FF4, 1984), (0x003E70C8, 452), (0x003ECB98, 208),
                    (0x003F3600, 104), (0x001DB4F4, 16), (0x001DB4E4, 16), (0x003E7050, 120), (0x005648E4, 8),
                    (0x003F3854, 2412), (0x003F3668, 488), (0x003F9A00, 164), (0x005FF314, 128), (0x005FF398, 124),
                    (0x00600614, 12)]
EFFECT_WAIVE = (
    # 0x003F8600 sets up only with the configuration's heap, which it checks is there: the set-up's own test of it
    # never finds it missing.
    [(0x003F7520, 'held')] +
    # Each of the six lists the renderer's set-up (0x003F3854) makes has 18 words, or the state's, which always begin
    # with the blend and mask commands: never 0.
    [(a, 'held') for a in (0x003F4004, 0x003F4164)] +
    [(a, 'failed') for a in (0x003F3C7C, 0x003F3C80, 0x003F3D04, 0x003F3D08, 0x003F3E1C, 0x003F3E20, 0x003F3EA0,
                             0x003F3EA4, 0x003F4038, 0x003F403C, 0x003F4194, 0x003F4198)] +
    # With no room for the indices the vertices are freed: they were made just before, so they are always there.
    [(a, 'held') for a in (0x003F3F3C,)] +
    # The renderer's two attribute objects are made with no constant set, and its set-up sets none.
    [(a, 'run') for a in (0x003F3F94, 0x003F3F98, 0x003F3F9C, 0x003F3FA0, 0x003F3FA4, 0x003F40F4, 0x003F40F8,
                        0x003F40FC, 0x003F4100, 0x003F4104)] +
    [(a, 'failed') for a in (0x003F3F90, 0x003F40F0)] +
    # The second table's place is never 0 when the first's was not: read where it is, it is the heap's block, and the
    # graphics allocator (0x001B7C24) hands out VRAM from a cursor with no limit, so after the first table's 0x2B0
    # bytes from a multiple of 0x20 it never rounds to 0.
    [(a, 'run') for a in (0x003F37A8, 0x003F37AC, 0x003F37B0, 0x003F37B4, 0x003F37B8, 0x003F37BC)] +
    [(a, 'failed') for a in (0x003F379C, 0x003F37A4)] +
    # The free hook (0x00714824) is always set: the start-up's hooks (0x004966A4) have both.
    [(a, 'held') for a in (0x003F9A84,)])


@test('startup_effect_setup', sources=startup_run.SOURCES + ME)
def effect_setup(c):
    """The effect system the render task's set-up makes (0x003F8600 over 0x003F6FF4, with the random vectors 0x003E70C8,
    the weights 0x003ECB98 and the renderer, set up by 0x003F3854), each block compared byte for byte after main and
    the run (tests/objects/startup_effect.py), in heaps with every amount of room it needs, with the renderer's tables
    in VRAM bank A or B (through the current GPU block or another, sent or not) or where they are, and with no VRAM;
    the GPU manager's records and the calls its driver gets; the VRAM release (0x003F9A00) on each bank's edges; the
    slot word (0x003F8500), an emitter slot's record released (0x003F3600 through the effect heap's slots 0x001DB4F4
    and 0x001DB4E4), and the sine table at 0x006BE07C, computed, against the game's own."""
    small = 'ecfg 2 2 3 4 1 0 1 1 0'
    cases = [(NORMAL, ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0', 'esys', 'eword 0 0 2e361c'])]
    cases += [(NORMAL, ['run', 'eheap 40000', cfg, 'esys']) for cfg in
              (small, 'ecfg 0 0 0 0 0 1 1 0 1', 'ecfg 1 1 1 0 1 ff 0 ff 2', 'ecfg 3 5 2 7 3 0 0 0 0',
               'ecfg 1 1 1 1 1 0 0 0 0 0')]
    cases += [(NORMAL, ['run', 'eheap 40000', small, 'esys', 'ecfg 1 2 1 1 1 0 0 0 5', 'esys'])]
    cases += [(NORMAL, ['run', 'eheap 40000 0', small, 'esys'])]
    # The renderer set up again, which no caller asks: its lists, blocks and tables there already (kept, or the old given
    # back first when a list's count or the blocks changed), the tables in VRAM bank A, in bank B or where they are
    cases += [(NORMAL, ['run', 'eheap 40000', cfg, 'esys', 'eredo 0', 'eredo 1', 'eredo 2'])
              for cfg in (small, 'ecfg 2 2 3 4 1 0 1 2 0', 'ecfg 2 2 3 4 1 0 1 0 0')]
    cases += [(NORMAL, ['run', 'eheap 40000', small, 'efill %x' % k, 'esys']) for k in range(0, 0x10000, 0x200)]
    cases += [(NORMAL, ['run', 'eheap 40000', small, 'esys'] +
               ['eword %x %x %x' % (lo, hi, 0x100 + lo) for lo, hi in ((0, 0), (7, 0), (3, 0), (8, 0), (9, 0),
                                                                     (0, 1), (5, 0x7FFFFFFF))])]
    cases += [(NORMAL, ['run', 'eheap 40000', 'erec %x %x %x' % r])
              for r in ((1, 1, 1), (1, 0, 1), (0, 1, 1), (0, 0, 1), (1, 1, 0))]
    cases += [(NORMAL, ['run', 'eheap 40000', 'esine'])]
    # The renderer's set-up: VRAM bank B; the copies put in a block of the GPU manager's table rather than the current
    # one; the current block the one being sent, or not (busy, or not sending); no VRAM, then a second set-up with it
    cases += [(NORMAL, ['run', 'eheap 40000', cfg, 'esys']) for cfg in
              ('ecfg 2 2 3 4 1 0 1 2 0', 'ecfg 2 2 3 4 1 0 1 1 1', 'ecfg 2 2 3 4 1 0 1 2 3')]
    cases += [(NORMAL, ['run', 'eheap 40000', 'egpu 1 %x %x 1' % g, cfg, 'esys'])
              for g in ((0, 1), (1, 1), (0, 0)) for cfg in (small, 'ecfg 2 2 3 4 1 0 1 1 2')]
    cases += [(NORMAL, ['run', 'eheap 40000', 'rcur 0 0', cfg, 'esys', 'rcur 1f100000 1f400000', 'esys'])
              for cfg in (small, 'ecfg 2 2 3 4 1 0 1 2 0')]
    # With room for the system and its renderer's blocks up to each in turn: the heap's free space ends where the
    # first case's does (0x78 past a multiple of 0x80), so each step of 0x80 adds one 0x80-aligned block.
    cases += [(NORMAL, ['run', 'eheap 40000', small, 'efill %x' % k, 'esys']) for k in range(0xA478, 0xBE78, 0x80)]
    # The VRAM release (0x003F9A00) on each edge of the two banks, and with the manager not started
    cases += [(NORMAL, ['run'] + ['evram %x %x' % (a, k) for a in
                                 (0x1EFFFFFF, 0x1F000000, 0x1F2FFFFE, 0x1F2FFFFF, 0x1F300000, 0x1F5FFFFE, 0x1F5FFFFF,
                                  0x14000000) for k in (0x102, 0x105)])]
    cases += [(NORMAL, ['run', 'egpu 0 0 0 0', 'evram 1f000100 102'])]
    startup_run.run(c, 'startup_effect_setup', cases, waive=EFFECT_WAIVE, functions=EFFECT_FUNCTIONS)


# The holder the render task's set-up makes for the effect system (docs/effects.md, "The holder").
HOLDER_FUNCTIONS = [(0x002E38E0, 160), (0x002E2F78, 824), (0x0058FAAC, 60)]   # each up to its literals
HOLDER_WAIVE = (
    # The configuration's four counts are rounded up to a power of two by one loop each, on constants (0x80, 0x100,
    # 0x80, 6): each takes one way only.
    [(a, 'failed') for a in (0x002E303C, 0x002E3048, 0x002E304C, 0x002E307C, 0x002E3088, 0x002E308C, 0x002E30B8,
                             0x002E30C4, 0x002E30C8, 0x002E30FC)] +
    [(a, 'run') for a in (0x002E3050, 0x002E3054, 0x002E3058, 0x002E3090, 0x002E3094, 0x002E3098, 0x002E30CC,
                          0x002E30D0, 0x002E30D4)] +
    [(0x002E3108, 'held'), (0x002E310C, 'held')] +
    # Index checks on loop counters and the table at 0x00694FC0 (every entry below 4), the array constructor's answer
    # (never null) and the pools' counts (0x90 and 0x20, never 0 or less): they cannot go the other way.
    [(a, 'failed') for a in (0x002E319C, 0x002E3204, 0x002E3208, 0x002E3214, 0x002E321C, 0x002E327C, 0x002E3288,
                             0x002E3290)] +
    [(0x002E3244, 'held')] +
    # 0x0058FAAC with no current heap: 0x002E2F78 reads the current heap through its vtable first, so it never gets
    # there without one.
    [(0x0058FAC8, 'held'), (0x0058FAE4, 'run')])


@test('startup_effect_holder', sources=startup_run.SOURCES + ME)
def effect_holder(c):
    """The effect system's holder (0x002E38E0) and its set-up (0x002E2F78: its 0xA0000-byte heap, the system with the
    game's configuration, the two 512 KB blocks 0x0058FAAC takes from the current heap, the two effect heaps and the
    four pools), each block compared byte for byte after main and the run (tests/objects/startup_effect.py); in heaps
    with and without room for each, and with no parent heap. 0x002E32DC, where the port stops, is skipped on both
    sides."""
    cases = [(NORMAL, ['run', 'eheap 200000', 'ehold', 'ehold', 'emake 1 1'])]
    cases += [(NORMAL, ['run', 'eheap 200000', 'ehold', 'emake %x %x' % pc]) for pc in ((0, 1), (1, 0), (0, 0))]
    cases += [(NORMAL, ['run', 'eheap 200000', 'efill %x' % k, 'ehold']) for k in (0, 0xF0, 0x100, 0x200)]
    cases += [(NORMAL, ['run', 'eheap 200000', 'ehold', 'efill %x' % k, 'emake 1 1'])
              for k in (0, 0x9FF00, 0xA0000, 0xA0010, 0xA0020, 0xA0030, 0xA0100, 0x120200, 0x1A0300, 0x1A0800)]
    startup_run.run(c, 'startup_effect_holder', cases, waive=HOLDER_WAIVE, functions=HOLDER_FUNCTIONS)


# The effect file's set-up (docs/effects.md, "The effect file"), on files made up for it (tests/objects/ptcl_file.py).
ptcl_file = _load('ptcl_file')
RESOURCE_FUNCTIONS = [(0x003F7CC4, 172), (0x003F99B8, 68), (0x003F8674, 0x3F9530 - 0x3F8674), (0x003F9538, 0x3F99B0 - 0x3F9538),
                      (0x003F41C8, 24), (0x003F41E0, 24), (0x003F6EC0, 0xBC), (0x003F6F80, 0x3C), (0x003F9AA4, 0xC8),
                      (0x003EEF24, 68), (0x003EEF68, 32), (0x003C9E8C, 0x3CA344 - 0x3C9E8C), (0x003CA35C, 0x20)]
RESOURCE_WAIVE = (
    # 0x003F87E8 has already left for a file with no primitives
    [(0x003F8818, 'failed'), (0x003F881C, 'failed'), (0x003F8820, 'held')] +
    # A primitive whose texture coordinates or indices are at address 0 was skipped at 0x003F8A6C, so these never see
    # one; texture coordinates are copied (0x003F8D7C) before 0x003F8DD4, so a buffer of them with no room faults first
    [(0x003F8D38, 'failed'), (0x003F8D3C, 'failed'), (0x003F8ED0, 'failed'), (0x003F8ED4, 'failed'),
     (0x003F8DD4, 'held')] +
    # The release's callers (0x003F7CFC, 0x003F7C98) always give a heap
    [(0x003F9544, 'failed'), (0x003F9550, 'held')] +
    # A texture copied by size is in VRAM (area 1 or 2) or in the file, in main memory below VRAM: never at or past
    # bank B's end
    [(0x003F9618, 'held'), (0x003F96C0, 'held'), (0x003F9780, 'held')] +
    # The primitives' table is made only for a count above 0 (0x003F87E8)
    [(0x003F9858, 'failed'), (0x003F985C, 'failed'), (0x003F9860, 'held')] +
    # 0x003F6EC0 is reached only from 0x003F41C8, which has checked the same two words
    [(0x003F6ED0, 'failed'), (0x003F6ED4, 'failed'), (0x003F6ED8, 'held'), ] +
    # The copy to VRAM is called only for areas 1 and 2
    [(0x003F9AD4, 'failed')] +
    # The tiling as 0x003EEF24 calls it: a source and a destination (checked there), formats 0x64 and 0x65 only
    # (0x003EEF68), a place for the format's number, sizes of 8 or more, and never in place. The jump table's words
    # (0x003C9F14 on) are data. The hooks (0x00714820, 0x00714824) are set by the GPU's start-up, before any effect
    # file; the error hook (0x00725838) never is
    [(0x003C9EA0, 'failed'), (0x003C9EA8, 'failed'), (0x003C9EAC, 'held'), (0x003C9F0C, 'failed'),
     (0x003C9FD0, 'failed'), (0x003CA004, 'failed'), (0x003CA008, 'failed'), (0x003CA00C, 'failed'),
     (0x003CA054, 'held'), (0x003CA064, 'held'), (0x003CA098, 'failed'), (0x003CA0E0, 'held'), (0x003CA10C, 'held'),
     (0x003CA174, 'held'), (0x003CA1B8, 'held'), (0x003CA200, 'held'), (0x003CA208, 'held'), (0x003CA234, 'held'),
     (0x003CA274, 'failed'), (0x003CA28C, 'failed'), (0x003CA2CC, 'held'), (0x003CA370, 'held')] +
    _runs(0x003C9ECC, 0x003C9EDC) + _runs(0x003C9F10, 0x003C9F10) + _runs(0x003C9F18, 0x003C9F40) +
    _runs(0x003C9F60, 0x003C9FC0) + _runs(0x003CA010, 0x003CA048) + _runs(0x003CA09C, 0x003CA0C4) +
    _runs(0x003CA140, 0x003CA164) + _runs(0x003CA278, 0x003CA280) + _runs(0x003CA290, 0x003CA2B0) +
    _runs(0x003CA300, 0x003CA338))


def _ptcl(*a, **k):
    return 'efile ' + ptcl_file.build(*a, **k).hex()


@test('startup_effect_resource', sources=startup_run.SOURCES + ME + ['tests/objects/ptcl_file.py'])
def effect_resource(c):
    """The effect file's set-up (0x003F7CC4 over 0x003F99B8 and 0x003F8674, the shaders 0x003F41E0, 0x003F41C8 and
    0x003F6EC0, the copies to VRAM 0x003F9AA4, the textures tiled by 0x003EEF24 over the SDK's 0x003C9E8C, and the
    release 0x003F9538 with 0x003F6F80 when a resource is made again at its number) on made-up files: every block it
    makes, the file as it leaves it and the system's table compared byte for byte after main and the run."""
    base = ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0', 'esys']
    def full(word):
        return _ptcl([('a', [0, None, 1]), ('b', None), ('c', [])],
                     [{'type': 1, 'flag': 1, 'tex': [('vram', 0x100), ('rows', 2, 8, 8), ('rows', 1, 16, 8)],
                       'table': 4, 'matc': (2, 3), 'matc3': (1, 0)},
                      {'tex': [('none', word), ('rows', 0, 8, 8), ('none', 0)]}],
                     [(1, 4, 1, 2), (5, 2, 0, 0), (0, 0, 0, 0), (6, 3, 2, 0)],
                     [{'count': 3, 'colors': ('copy', 48), 'tex': 24}, {'count': 2, 'colors': ('repeat', 4, 1, 2, 2)},
                      {'count': 1, 'idx': False}, {'count': 4, 'colors': ('repeat', 2, 2, 1, 1)}])
    cases = [(NORMAL, base + [full(0x1234), 'eres 0 1'])]
    # The current heap as the run left it: no room there for the tiling's work buffers
    cases += [(NORMAL, base + [full(0), 'eres 1', 'eres 1'])]
    # Made again at its number: every set's emitters there, so the release runs to its end. Textures of each kind in
    # each of the three places; the third place's command table with a header that differs from "MATC" in its second,
    # third or fourth byte; a shader whose second place is 0
    again = _ptcl([('a', [0, 1]), ('b', None), ('c', [2, 3, 4, 5])],
                  [{'type': 1, 'flag': 1, 'tex': [('vram', 0x100), ('rows', 2, 8, 8), ('rows', 2, 8, 8)], 'table': 4,
                    'matc': (2, 3), 'matc3': (1, 1, b'MXTC')},
                   {'tex': [('none', 0), ('rows', 0, 8, 8), ('none', 0)]},
                   {'type': 1, 'flag': 1, 'tex': [('rows', 1, 8, 8), ('vram', 0x80), ('vram', 0x80)],
                    'matc3': (1, 1, b'MAXC')},
                   {'type': 1, 'flag': 1, 'tex': [('rows', 2, 16, 8), ('rows', 1, 8, 16), ('rows', 1, 8, 8)],
                    'matc3': (1, 1, b'MATX')},
                   {'type': 1, 'flag': 1, 'tex': [('rows', 0, 8, 8), ('none', 0), ('none', 0)]},
                   {'type': 1, 'flag': 0, 'tex': [('none', 0), ('none', 0), ('rows', 0, 8, 8)]}],
                  [(1, 4, 1, 2), (0, 0, 0, 0), (2, 3, 1, 0)],
                  [{'count': 3, 'colors': ('copy', 48), 'tex': 24}, {'count': 2}])
    cases += [(NORMAL, base + [again, 'eres 0 1', 'eres 0 1'])]
    # The mark of the first shader's binary cleared, which nothing does: the release gives the binary back, one in a
    # block of the heap's; then one still in the file, which the heap cannot unlink
    cases += [(NORMAL, base + [again, 'eres 0 1', 'eunset 0 0 1', 'eres 0 1'])]
    cases += [(NORMAL, base + [again, 'eres 0 1', 'eunset 0 0 0', 'eres 0 1'], 'fault@10f204')]
    cases += [(NORMAL, base + [_ptcl([], []), 'eres 0'])]
    # Sets with no shaders or primitives; emitters of type 1 without bit 0 of +0x548, and type 0 with it; the command
    # tables' headers that differ from "MATC" in each of its four bytes; textures that do not tile (sizes not a multiple
    # of 8, a width of 0)
    tables = [{'type': 1, 'flag': 0, 'matc': (1, 1, b'XATC')}, {'type': 0, 'flag': 1, 'matc': (1, 1, b'MXTC')},
              {'matc': (1, 2, b'MAXC'), 'matc3': (0, 0)}, {'matc': (3, 1, b'MATX'),
               'tex': [('rows', 2, 12, 8), ('rows', 1, 8, 4), ('none', 0)]},
              {'tex': [('rows', 2, 0, 8), ('vram', 0x80), ('none', 0)], 'table': 8}]
    cases += [(NORMAL, base + [_ptcl([('t', [0, 1, 2, 3, 4])], tables), 'eres 0 1'])]
    # A count of sets below 0 as a signed number: their records' block made, nothing in it
    cases += [(NORMAL, base + [_ptcl([('t', [0])], tables[:1], set_count=n), 'eres 0', 'eres 0'])
              for n in (-1, -0x40000000)]
    # Primitives whose color counts divide by 0; a shader whose binary, and primitives whose positions, texture
    # coordinates or indices are at address 0 (the file is placed at 0x15D01580), so they are left as made
    cases += [(NORMAL, base + [_ptcl([('p', [])], [], [], [{'count': 2, 'colors': ('repeat', 4, 0, 2, 2)},
                                                           {'count': 2, 'colors': ('repeat', 4, 2, 2, 0)}]), 'eres 0'])]
    cases += [(NORMAL, base + [_ptcl([('p', [])], [], [(1, 4, 1, 2, True)],
                                     [{'count': 1, 'null': [n]} for n in ('pos', 'tex', 'idx')], base=0x15D01580),
                               'eres 0'])]
    # The option's areas in place of the system's
    cases += [(NORMAL, base + [again, 'eres 0 1 1 2', 'eres 0 1 2 1'])]
    # VRAM: the textures (bank A or B) and the primitives (B or A) copied there, then released; through a GPU block of
    # the system's; with no VRAM left
    for areas in ('1 2', '2 1'):
        cfg = 'ecfg 80 100 80 2 8 %s 1 0' % areas
        cases += [(NORMAL, ['run', 'eheap 100000', cfg, 'esys', again, 'eres 0 1', 'eres 0 1'])]
    one = _ptcl([('a', [0])], [{'tex': [('vram', 0x80), ('none', 0), ('none', 0)]}], [], [{'count': 1}])
    cases += [(NORMAL, ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 1 2 1 1', 'esys', one, 'eres 0 1'])]
    cases += [(NORMAL, ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 1 1 1 0', 'esys', 'rcur 0 0', full(0), 'eres 0'])]
    # VRAM's cursors at 0, so its first copy that is not empty is given address 0, which counts as no room: for the
    # colors copied, the colors filled, the texture coordinates copied and filled (every part before them empty)
    vram0 = ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 1 1 1 0', 'esys', 'rcur 0 0']
    for prim in ({'count': 0, 'pos': 0, 'colors': ('copy', 16), 'idx': False},
                 {'count': 1, 'pos': 0, 'idx': False},
                 {'count': 0, 'pos': 0, 'colors': ('copy', 0), 'tex': 16, 'idx': False},
                 {'count': 1, 'pos': 0, 'colors': ('copy', 0), 'idx': False},
                 {'count': 0, 'pos': 0, 'colors': ('copy', 0), 'idx': 2}):
        cases += [(NORMAL, vram0 + [_ptcl([('p', [])], [], [], [prim]), 'eres 0'])]
    # With room for the resource and its blocks up to each in turn
    cases += [(NORMAL, base + [full(0), 'efill %x' % k, 'eres 0 1']) for k in range(0, 0x2400, 0x80)]
    cases += [(NORMAL, base + [full(0), 'efill %x' % k, 'eres 0 1']) for k in range(0x10, 0x400, 0x10) if k % 0x80]
    # Empty parts (no vertices: colors copied or filled, and indices of none) with no room for them, then released
    for prim in ({'count': 0, 'pos': 0, 'colors': ('copy', 0), 'idx': 2}, {'count': 0, 'pos': 0, 'idx': 2}):
        empty = _ptcl([('p', [])], [], [], [prim], set_count=-1)   # no sets' records to write
        cases += [(NORMAL, base + [empty, 'efill %x' % k, 'eres 0', 'eres 0']) for k in range(0, 0x1000, 0x40)]
    startup_run.run(c, 'startup_effect_resource', cases, waive=RESOURCE_WAIVE, functions=RESOURCE_FUNCTIONS)


# The game's BYAML reader and Mapdata's read (src/game/common/byaml_iter.h, world_objects.h; docs/assets.md, "The game's own reader", "The game's
# own reader"): every function 0x004AB7F0 reaches, whole.
BYAML_FUNCTIONS = [(0x004AB7F0, 0x274), (0x001BAC90, 0x64), (0x0032465C, 0xE0), (0x0032473C, 0x180),
                   (0x003C7A20, 0x50), (0x00560CC8, 0x8C), (0x00560D54, 0x44), (0x00560D98, 0x58), (0x00560DF0, 0x6C),
                   (0x00560E5C, 0x18), (0x00560EF8, 0x6C), (0x00560FA0, 0x3C), (0x00560FDC, 0x84), (0x005610A8, 0x6C),
                   (0x005611C0, 0x6C), (0x0056122C, 0x60), (0x0056128C, 0x2C)]
# Mapdata.byaml is the cartridge's own file, read whole from the player's dump: its "numeric" and "scene" lists are
# there, every entry of "numeric" is an int, every row of "scene" an array of six whose texts and ints are where the
# read asks, every kind below 64 and every row's kind given rows, every number below its kind's count. So the read's
# ways for a file without them never run (its FIX (A) stops among them). The start-up's first root heap has room for
# every kind's rows (0x001BAC90).
BYAML_WAIVE = [(0x004AB8A0, 'held'), (0x004AB8B4, 'held'), (0x004AB8D4, 'held'), (0x004AB914, 'held'),
               (0x004AB934, 'held'), (0x004AB950, 'held'), (0x004AB984, 'failed'), (0x004AB990, 'failed'),
               (0x004AB9A4, 'failed'), (0x004AB9B0, 'failed'), (0x004AB9C4, 'failed'), (0x004AB9D0, 'failed'),
               (0x004ABA28, 'failed'), (0x004ABA2C, 'failed'), (0x004ABA30, 'held'), (0x001BACBC, 'held'),
               (0x001BACE4, 'failed'), (0x001BACE8, 'failed'),
               # The string table's check runs its loops in pairs after one lone step for an odd count: the lone
               # steps' loops (0x0032479C, 0x00324814) never go round again, and the count was found above 0 before
               # 0x003247E4.
               (0x0032479C, 'held'), (0x003247E4, 'held'), (0x003247E8, 'held'), (0x00324814, 'held'),
               # A hash's entry is looked up only on a node found to be a hash, so never on null (0x00560CD4,
               # 0x00560D5C), and an entry's address is never 0 (0x00560D30).
               (0x00560CD4, 'held'), (0x00560D5C, 'held'), (0x00560D30, 'held')]


class _Byaml:
    """A BYAML file made up in the test (docs/assets.md, "The game's own reader"): a hash is a dict (its keys in the key table), an array a list,
    an int an int, a string a str (in the string table), None the null node; or a node given as ('raw', bytes)."""

    def __init__(self, root, keys=None, strings=None):
        self.keys = sorted(keys if keys is not None else self._names(root, True))
        self.strings = sorted(strings if strings is not None else self._names(root, False))
        self.root = root

    @staticmethod
    def _names(v, keys):
        out = set()
        if isinstance(v, dict):
            for k, x in v.items():
                if keys:
                    out.add(k)
                out |= _Byaml._names(x, keys)
        elif isinstance(v, list):
            for x in v:
                out |= _Byaml._names(x, keys)
        elif isinstance(v, str) and not keys:
            out.add(v)
        return out

    @staticmethod
    def table(names):
        """A string table (0xC2): its count, the n + 1 offsets, the strings each ended by a zero; padded to a word."""
        n = len(names)
        head = 4 + 4 * (n + 1)
        offs, body = [], b''
        for s in names:
            offs.append(head + len(body))
            body += s.encode('latin-1') + b'\0'
        offs.append(head + len(body))
        out = struct.pack('<I', 0xC2 | n << 8) + struct.pack('<%dI' % (n + 1), *offs) + body
        return out + bytes(-len(out) % 4)

    def _node(self, v, at, out):
        """Writes v's container at `at` (appending to out) and gives its (type, word)."""
        if isinstance(v, tuple) and v[0] == 'raw':
            out += v[1] + bytes(-len(v[1]) % 4)
            return 0xC0 if v[1][:1] == b'\xc0' else 0xC1, at
        if isinstance(v, bool) or v is None:
            return 0xFF, 0
        if isinstance(v, int):
            return 0xD1, v & 0xFFFFFFFF
        if isinstance(v, str):
            return 0xA0, self.strings.index(v)
        items = list(v.items()) if isinstance(v, dict) else list(v)
        n = len(items)
        if isinstance(v, dict):
            size = 4 + 8 * n
            here = bytearray(size)
            struct.pack_into('<I', here, 0, 0xC1 | n << 8)
        else:
            types = (n + 3) & ~3
            size = 4 + types + 4 * n
            here = bytearray(size)
            struct.pack_into('<I', here, 0, 0xC0 | n << 8)
        start = len(out)
        out += here
        ordered = sorted(items, key=lambda kv: self.keys.index(kv[0])) if isinstance(v, dict) else items
        for i, item in enumerate(ordered):
            x = item[1] if isinstance(v, dict) else item
            t, w = self._node(x, at - start + len(out), out)
            if isinstance(v, dict):
                struct.pack_into('<II', out, start + 4 + 8 * i, self.keys.index(item[0]) | t << 24, w)
            else:
                out[start + 4 + i] = t
                struct.pack_into('<I', out, start + 4 + ((n + 3) & ~3) + 4 * i, w)
        return (0xC1 if isinstance(v, dict) else 0xC0), at

    def bytes(self, magic=0x4259, version=1, no_keys=False, no_strings=False, no_root=False):
        head = 0x10
        keys = b'' if no_keys or not self.keys else self.table(self.keys)
        strings = b'' if no_strings or not self.strings else self.table(self.strings)
        ko = head if keys else 0
        so = head + len(keys) if strings else 0
        ro = head + len(keys) + len(strings)
        body = bytearray()
        self._node(self.root, ro, body)
        return struct.pack('<HHIII', magic, version, ko, so, 0 if no_root else ro) + keys + strings + bytes(body)


def _byaml_cases(one):
    """The cases of startup_byaml: drawn files through each function of the reader, then Mapdata's read."""
    import random
    rng = random.Random(184)
    cases = []
    put = lambda data: 'mbuf ' + data.hex()

    # the header: the magic, the version, each table bad or missing, the root missing, the tables' ends against the
    # next part
    good = _Byaml({'a': 1, 'b': [2, 'x'], 'c': {'a': 'y'}})
    g = good.bytes()
    ops = [put(g), 'mhdr 0', put(good.bytes(magic=0x4258)), 'mhdr 0', put(good.bytes(version=2)), 'mhdr 0',
           put(good.bytes(no_root=True)), 'mhdr 0', put(_Byaml(1).bytes(no_root=True)), 'mhdr 0',
           put(_Byaml(1, keys=[], strings=[]).bytes()), 'mhdr 0', put(_Byaml({'a': 1}).bytes()), 'mhdr 0',
           put(_Byaml(['x']).bytes()), 'mhdr 0']
    bad = bytearray(g)
    bad[0x10] = 0xC3   # the key table's type
    ops += [put(bytes(bad)), 'mhdr 0']
    ko, so, ro = struct.unpack_from('<III', g, 4)
    bad = bytearray(g)
    bad[so] = 0xC3   # the string table's type
    ops += [put(bytes(bad)), 'mhdr 0']
    for k, s, r in ((ko, ko, ro), (ko, so, so), (ko, so, ko + 8), (0, so, so + 4), (0, ro, so + 8), (ko, 0, ko + 8),
                    (ko, 0, ro), (ko, so, ro + 0x100), (0, so, 4), (ko, so, 0x10)):
        bad = bytearray(g)
        struct.pack_into('<III', bad, 4, k, s, r)
        ops += [put(bytes(bad)), 'mhdr 0']
    cases.append(one(*ops))

    # string tables: each check failing at each place, with odd and even counts, equal and unsorted names
    ops = []
    for names in (['a'], ['a', 'b'], ['a', 'b', 'c'], ['a', 'b', 'c', 'd'], ['ab', 'ab', 'ac'], ['b', 'a'],
                  ['a', 'c', 'b'], ['a', 'b', 'd', 'c'], ['abc', 'abd', 'abd', 'b', 'c']):
        t = _Byaml.table(names)
        ops += [put(t), 'mstab 0']
        n = len(names)
        for i in range(1, n + 1):   # the zero ending string i - 1
            off = struct.unpack_from('<I', t, 4 * i + 4)[0]
            b = bytearray(t)
            b[off - 1] = 0x41
            ops += [put(bytes(b)), 'mstab 0']
        for i in range(n):   # offset i not below the next
            b = bytearray(t)
            nxt = struct.unpack_from('<I', t, 4 * i + 8)[0]
            struct.pack_into('<I', b, 4 * i + 4, nxt)
            ops += [put(bytes(b)), 'mstab 0']
        b = bytearray(t)
        struct.pack_into('<I', b, 4, struct.unpack_from('<I', t, 4)[0] - 1)   # the first string not after the offsets
        b[struct.unpack_from('<I', t, 4)[0] - 2] = 0
        ops += [put(bytes(b)), 'mstab 0']
    ops += [put(struct.pack('<I', 0xC2)), 'mstab 0', put(struct.pack('<I', 0xC1 | 1 << 8)), 'mstab 0']
    cases.append(one(*ops))

    # the iterator: made over null, a bad header, a file with no root; each call on each kind of node
    data = {'arr': [1, 'two', None, [3], {'k': 4}, 5], 'hash': {'a': 1, 'b': 'bee', 'c': None, 'd': [7], 'e': {'f': 8}},
            'int': 9, 'str': 'nine', 'nul': None, 'empty': [], 'ehash': {}}
    for k in range(1, 12):
        data['k%02d' % k] = k
    f = _Byaml(data)
    fb = f.bytes()
    ro = struct.unpack_from('<I', fb, 0xC)[0]
    ops = [put(fb), 'minit 0', 'minit n', put(fb[:2] + b'\x02\x00' + fb[4:]), 'minit 0',
           put(_Byaml(1, keys=[], strings=[]).bytes(no_root=True)), 'minit 0', put(fb)]
    top = 'mit 0 %x ' % ro

    def nodes():
        """The nodes of f: each list's and hash's offset (found through the file the way the reader goes)."""
        out = {}

        def walk(v, at):
            out[id(v)] = at
            if isinstance(v, dict):
                items = sorted(v.items(), key=lambda kv: f.keys.index(kv[0]))
                for i, (key, x) in enumerate(items):
                    t, w = struct.unpack_from('<II', fb, at + 4 + 8 * i)
                    if isinstance(x, (dict, list)):
                        walk(x, w)
            elif isinstance(v, list):
                n = len(v)
                for i, x in enumerate(v):
                    w = struct.unpack_from('<I', fb, at + 4 + ((n + 3) & ~3) + 4 * i)[0]
                    if isinstance(x, (dict, list)):
                        walk(x, w)
        walk(data, ro)
        return out
    at = nodes()
    arr, hsh = at[id(data['arr'])], at[id(data['hash'])]
    names = sorted(f.keys) + ['', 'zz', 'a0', 'k055', '0']
    for root in ('n', '%x' % ro, '%x' % arr, '%x' % hsh, '%x' % at[id(data['empty'])], '%x' % at[id(data['ehash'])],
                 '4'):
        base = 'mit 0 %s ' % root
        ops += [base + 'size']
        for i in (0, 1, 2, 3, 4, 5, 6, 0xFFFFFFFF, 0x20):
            ops += [base + 'idx %x' % i, base + 'iidx %x' % i, base + 'int %x' % i, base + 'str %x' % i]
        for k in names:
            ops += [base + 'key %s' % (k or '-'), base + 'ikey %s' % (k or '-')]
    ops += ['mit n n size', 'mit n %x idx 0' % arr]
    # a hash whose key table is empty, and the file with no key table (its +0x04 0: the header read as the table)
    e = _Byaml({'a': 1}, keys=['a'])
    eb = bytearray(e.bytes())
    ops += [put(bytes(eb)), 'mit 0 %x key a' % struct.unpack_from('<I', eb, 0xC)[0]]
    struct.pack_into('<I', eb, 0x10, 0xC2)   # the key table's count 0
    ops += [put(bytes(eb)), 'mit 0 %x key a' % struct.unpack_from('<I', eb, 0xC)[0]]
    struct.pack_into('<I', eb, 4, 0)
    ops += [put(bytes(eb)), 'mit 0 %x key a' % struct.unpack_from('<I', eb, 0xC)[0]]
    cases.append(one(*ops))

    # binary searches over drawn hashes: keys found and not, from either side
    for _ in range(4):
        n = rng.randrange(1, 40)
        keys = sorted({''.join(rng.choice('abcdefgh') for _ in range(rng.randrange(1, 4))) for _ in range(n)})
        d = {k: rng.randrange(0, 1000) for k in keys}
        b = _Byaml(d).bytes()
        r = 'mit 0 %x ' % struct.unpack_from('<I', b, 0xC)[0]
        probe = keys + [''.join(rng.choice('abcdefghi') for _ in range(rng.randrange(1, 4))) for _ in range(20)]
        cases.append(one(put(b), *[r + 'key ' + k for k in probe]))

    # Mapdata, read from the dump
    cases.append(one('mread'))
    return cases


@test('startup_byaml', sources=startup_run.SOURCES + ME)
def byaml(c):
    """The game's BYAML reader (src/game/common/byaml_iter.h; tests/objects/startup_byaml.py) on both sides: the header
    and string-table checks on files made up to fail each check at each place, the iterator made over null, a bad
    header and a file with no root, each call on each kind of node and at each edge of an index, binary searches over
    drawn hashes; then Mapdata.byaml read from the player's dump through the resource root (0x004AB7F0) and every kind's
    rows compared with their texts."""
    startup_run.run(c, 'startup_byaml', _byaml_cases(lambda *ops: (NORMAL, list(ops))), waive=BYAML_WAIVE,
                    functions=BYAML_FUNCTIONS)


# The root task's prepare (0x004ECA48) and what it calls first: the framework's system tasks (0x0048E670, its slots
# 0x0048E718, 0x0048C18C and 0x0048C19C), the input task and the AudioTask made through the manager, their attach and
# pause slots (0x0048CF74, 0x0048D01C, 0x0048D008) and the method tree managers' attach (0x00499E80, 0x00499EF4,
# 0x0049B928).
ROOT_PREPARE_FUNCTIONS = [(0x004ECA48, 0x004ECD48 - 0x004ECA48), (0x0048E670, 168), (0x0048E718, 0x0048E7CC - 0x0048E718),
                          (0x0048C18C, 16), (0x0048C19C, 0x0048C1F0 - 0x0048C19C),
                          # the ported paths of the attach and pause slots and the managers' attach
                          (0x0048CF74, 0x0048CFA4 - 0x0048CF74), (0x0048CFE4, 0x0048D000 - 0x0048CFE4),
                          (0x0048D01C, 0x0048D02C - 0x0048D01C), (0x0048D05C, 0x0048D084 - 0x0048D05C),
                          (0x00499E80, 0x00499E90 - 0x00499E80), (0x00499EEC, 8), (0x00499EF4, 8), (0x00499F2C, 12)]
ROOT_PREPARE_CASES = [
    # The whole prepare, run by the Prepare Thread once the first task's state has it start, TaskRender's prepare in it.
    (ROOT_PREPARE_BASE + ['bcalc', 'bcalc', 'acalc', 'lsleep 1'], None),
    # A test-only cut: 'rpskip' skips the call that makes TaskRender (0x004ECCAC) on both sides, so the rest of the
    # prepare runs (the primitive renderer, adjustAllHeaps and +0x10C); the next calc enters the root task (its slots)
    # and faults asking for the first scene (0x0014ADB4): no render task, so no fader set.
    (ROOT_PREPARE_BASE + ['rpskip', 'bcalc', 'bcalc', 'acalc', 'lsleep 1', 'bcalc'], 'fault@14a368'),
    # The same with one root heap in the array (main makes two): TaskRender's one entry, in the root task's first heap.
    (ROOT_PREPARE_BASE + ['rpskip', 'bcalc', 'rroots 1', 'bcalc', 'acalc', 'lsleep 1', 'rroots 2', 'bcalc'],
     'fault@14a368'),
]
ROOT_FRAMEWORK = 'the task manager\'s framework is always set, and always the AppFramework'
ROOT_SOUND = 'the sound system\'s singleton is made by main before the run (0x0058806C faults when it is not)'
ROOT_HEAPS = ('with no root heap at all the prepare never gets here: its first request (the input task\'s) makes its task in a '
              'heap 0x0049CEC8 never set, whatever the stack held')
ROOT_NONE = ('the input task\'s request always makes its task (the heap has room), and Singleton00716638 is made once, in a '
             'heap with room')
ROOT_ATTACH = ('every start-up task has the root as its parent and +0x61 clear, and none is paused: pausing one '
               '(0x0048D02C) is title_scene\'s')
ROOT_KINDS = ('the root task\'s prepare asks the managers\' attach only for kind 0 (sysCalc): the other kinds are '
              'startup_h_tasks\'s')
ROOT_PREPARE_WAIVE = (_w(ROOT_GUARD, (0x004ECA68, 'held'), (0x004ECA78, 'held'), (0x004ECB5C, 'held'), (0x004ECB70, 'held'),
                         (0x004ECCC0, 'held'), (0x004ECCD4, 'held'), (0x0048E780, 'held'), (0x0048E790, 'held'))
                      + _w(ROOT_FRAMEWORK, (0x004ECA98, 'held'), (0x004ECAB0, 'failed'), (0x004ECAB4, 'run'))
                      + _w(ROOT_SOUND, (0x004ECB90, 'held'))
                      + _w(ROOT_HEAPS, (0x004ECC40, 'failed'), (0x004ECC44, 'held'))
                      + _w(ROOT_NONE, (0x0048E7B0, 'held'), (0x0048C1B0, 'held'), (0x0048C1C8, 'held'))
                      + _w(ROOT_ATTACH, (0x0048CF98, 'failed'), (0x0048CFA0, 'failed'), (0x0048D028, 'failed'))
                      + _w(SCENE_PAUSE, (0x0048D070, 'held'))
                      + _w(ROOT_KINDS, (0x00499E88, 'held'), (0x00499EF8, 'failed')))


@test('startup_root_prepare', sources=startup_run.SOURCES + ME)
def root_prepare(c):
    """The root task's prepare (0x004ECA48) run by the Prepare Thread after main and the run, against the original:
    the input task, the audio task and the engine made, the boot archives' records, then TaskRender's request and
    its prepare, to the end; and, with the test-only cut that skips making TaskRender, the primitive renderer read from
    the player's dump, the heaps adjusted and +0x10C. The run's blocks, the calls and the heap trees are compared after
    every operation."""
    startup_run.run(c, 'startup_root_prepare', [(NORMAL, ops, stop) for ops, stop in ROOT_PREPARE_CASES],
                    waive=ROOT_PREPARE_WAIVE, functions=ROOT_PREPARE_FUNCTIONS)


ENTER_FUNCTIONS = [(0x004ECA20, 40), (0x00296ACC, 36), (0x00296AF0, 148), (0x00297750, 48), (0x0019A6C8, 20),
                   (0x00588078, 24), (0x0049105C, 268), (0x004085E8, 64), (0x0025BC5C, 80), (0x00409F64, 16),
                   (0x00588258, 16), (0x00409F74, 24)]
ACTORS_BASE = [POPEN % 0x01000005, AOPEN, 'aprep 100000 1']
ENTER_POOL = 'the pool at the sound system\'s +0x38 is always made with 0x60 objects (0x00297750\'s loop is entered)'
ENTER_TYPES = ('0x0049105C\'s two casts are sead\'s DynamicCast: the type records are made on the first cast (their '
               'guards 0x00727620 and 0x007275E0, set by 0x00100174 when it answers not 0), the first already made by '
               'earlier casts, and the 3DS\'s one thread makes each at its first ask; the objects cast are the manager\'s '
               'archive player and the sound system\'s listener, always of the types cast to (the casts never fail)')
ENTER_WAIVE = (_w(ENTER_POOL, (0x00297764, 'held')) +
               _w(ENTER_TYPES, (0x00491080, 'failed'), (0x004910F0, 'held'), (0x004910C8, 'failed'),
                  (0x00491128, 'failed'), *[(a, 'run') for a in range(0x00491084, 0x004910A8, 4)]))


@test('startup_root_enter', sources=startup_run.SOURCES + ME)
def root_enter(c):
    """The root task's enter (0x004ECA20) after the run and the prepare (cut at TaskRender as startup_root_prepare
    cuts it), its first call (0x0014ADB4, which needs the fader set) answered on both sides; and the sound system's actors set up
    alone (0x00296ACC, 0x00296AF0) after the sound and audio prepares: each sound object's 3D actor (0x00297750,
    0x0019A6C8, 0x00588078, 0x0049105C, 0x004085E8), set up once, the ring's actor and sound (0x0025BC5C) and the
    second machine's actor, players (0x00409F64, 0x00588258, 0x00409F74) and sounds; with no audio manager, and with
    no pool, ring, second machine or archive player. The words they may change are compared after each."""
    cases = [(NORMAL, ROOT_PREPARE_BASE + ['rpskip', 'bcalc', 'bcalc', 'acalc', 'lsleep 1', 'senter']),
             (NORMAL, ACTORS_BASE + ['sid #b 123', 'sid #c 456', 'sactors', 'sactors']),
             (NORMAL, [POPEN % 0x01000005, 'sactors'], 'fault@491070'),             # no audio manager
             (NORMAL, ACTORS_BASE + ['ssysn 38', 'sactors'], 'fault@297754'),     # no pool
             (NORMAL, ACTORS_BASE + ['ssysn 40', 'sactors'], 'fault@4078a4'),     # no ring
             (NORMAL, ACTORS_BASE + ['ssysn 4c', 'sactors'], 'fault@4078a4'),     # no second machine
             # no archive player: the ring's lookup of its sound reads through it first
             (NORMAL, ACTORS_BASE + ['ssysn 24', 'sactors'], 'fault@587ff0'),
             (NORMAL, ACTORS_BASE + ['saudion', 'sactors']),                      # the manager's player null
             (NORMAL, ACTORS_BASE + ['ssysn 34', 'sactors'], 'fault@491134')]     # no listener
    startup_run.run(c, 'startup_root_enter', cases, waive=ENTER_WAIVE, functions=ENTER_FUNCTIONS)


MESSAGE_FUNCTIONS = [(0x002C3034, 100), (0x004AE0E0, 100), (0x002C3304, 408), (0x004AF18C, 276), (0x003CB2E0, 12), (0x004ADEDC, 264), (0x004AE144, 924), (0x004AE81C, 2020), (0x00490724, 588), (0x004AF2A0, 240), (0x004AF390, 32), (0x004AF3B0, 20), (0x00687F18, 460), (0x00689794, 108), (0x0069149C, 196), (0x001164A8, 28), (0x0011E694, 28), (0x0011E6B0, 60), (0x0011E6EC, 60), (0x0011E728, 72), (0x0011E7CC, 88), (0x0011E824, 28), (0x0011E87C, 28), (0x0011E9A4, 72), (0x0011EA68, 60), (0x0011EAE8, 60), (0x0011EB24, 28), (0x0011EED0, 388), (0x0011F054, 16), (0x00490988, 120), (0x0069190C, 204), (0x00111A20, 68), (0x0011F064, 260), (0x0011F1D8, 16), (0x0011F2BC, 104), (0x0011E674, 32), (0x0011EC80, 28), (0x0011EE2C, 164), (0x0011F1E8, 144), (0x0011F188, 16), (0x00490970, 4), (0x00490974, 16), (0x00490A00, 4), (0x00490A04, 16), (0x00687508, 32), (0x00687528, 32), (0x0049EE00, 28), (0x004AF178, 20)]
# The room the message manager's frame heap is left (its data, past its own 0x7C bytes; 'rfill' gives it that plus
# 0xF4) and where it runs out, measured on the player's files: the project's object (0x24), its library object, its
# section table, its colors, its styles; the message files' nodes; the sixth message file's object, its library
# object and its section table; the flow chart's file list, two places in its names, and its entries' nodes.
MESSAGE_ROOM = (0x20, 0x30, 0x100, 0x140, 0xA84, 0x2396, 0x3560, 0x3578, 0x3598, 0x5B60, 0x5F00, 0x5F06, 0xC004)
MSG_FILES = ("the player's Message.byaml and FlowChart.byaml: every key there, every list longer than one, every "
    'entry a string (or a name and a number), every name under 0x30 characters (so under 0x40000), and '
    "every Load/Boot name in the file list (FlowChart.byaml's Table without them is made up: MADE_UP_FLOWS)")
MSG_POOLS = "literal pools and texts inside the functions' ranges"
MSG_GETTERS = ("0x00490724 asks LibMessageStudio's getters for a place only below the count it just read from the "
    'same section, so a missing section, a place past the count (but the colors\', asked alone: \'rcol\') and a null '
    'place never reach them')
MSG_FOUR = '0x0011F2BC compares every section type as four letters: an odd or empty count never occurs'
MSG_FORMAT = "every formatted path fits its 64 bytes and the host's vsnprintf reports no error"
MSG_PAD = "the holder's command list is the same length every time: one padding"
MSG_NEVER_FREED = 'nothing in the start-up closes the message project, so its free never runs'
MSG_NO_FRAME_HEAP = ("the constructor's heap is put back unless there was no frame heap, which faults first at 0x004AF268")
MSG_LOADED = "0x004AF2A0 always answers 1: the message file's object is never deleted (0x004AF3B0 is its destructor)"
MSG_FIRST_FAULT = ("with no room for a message file's object the original faults in 0x004AF2A0 (0x004AF364) before its "
    'null test')
MSG_TREE_RULES = ("the trees' own rules: below its most a tree always has a free node, a tree is full only with "
                  "every name in or with no nodes (so the start-up's find never finds), a new node is never already "
                  'in the tree, the color flip finds its children red (0x00688078 and 0x00688090 check both just '
                  'before), and the compare is always given 0x40000 and two different texts shorter than that')
MSG_SIZES = "a flow file's name's size is its length plus one: never 0 or less, never at most its length"
MSG_COPIES = "the file list holds copies of the names, never the Load/Boot list's own text"
MESSAGE_WAIVE = (_w(MSG_FILES, (0x004AE200, 'held'), (0x004AE218, 'held'), (0x004AE244, 'failed'), (0x004AE248,
                 'failed'), (0x004AE250, 'held'), (0x004AE280, 'held'), (0x004AE2A8, 'held'), (0x004AE3F0, 'failed'),
                 (0x004AE3F4, 'run'), (0x004AE3FC, 'failed'), (0x004AE400, 'run'), (0x004AE410, 'held'), (0x004AE9DC, 'failed'),
                 (0x004AE9E0, 'run'), (0x004AE9E8, 'failed'), (0x004AE9EC, 'run'), (0x004AEA4C, 'failed'),
                 (0x004AEA50, 'run'), (0x004AEA58, 'failed'), (0x004AEA5C, 'run'), (0x004AEAC8, 'failed'),
                 (0x004AEACC, 'run'), (0x004AEAD4, 'failed'), (0x004AEAD8, 'run'), (0x004AEBAC, 'failed'), (0x004AEBB4, 'failed'), (0x004AEBB8, 'held'), (0x004AED64, 'failed'), (0x004AED68, 'run'), (0x004AED70, 'failed'), (0x004AED74, 'run'),
                 (0x004AED84, 'held'), (0x004AEE3C, 'held'), (0x004AEE78, 'held'), (0x004AEFB0,
                 'failed'), (0x004AEFBC, 'failed'), (0x004AEF40, 'held'))
                 + _w(MSG_POOLS, (0x004AE4B4, 'run'), (0x004AE4B8, 'run'), (0x004AE4BC, 'run'), (0x004AE4C0, 'run'),
                 (0x004AE4C4, 'run'), (0x004AE4CC, 'run'), (0x004AE4D0, 'run'), (0x004AE4D8, 'run'), (0x004AE4DC,
                 'run'), (0x004AEC2C, 'run'), (0x004AEC30, 'run'), (0x004AEC34, 'run'), (0x004AEC38, 'run'),
                 (0x004AEC3C, 'run'), (0x004AEC40, 'run'), (0x004AEC48, 'run'), (0x004AEC4C, 'run'), (0x004AEC50,
                 'run'), (0x004AEC54, 'run'), (0x004AEC64, 'run'), (0x004AEC68, 'run'), (0x004AEFE8, 'run'),
                 (0x004AEFEC, 'run'), (0x004AEFF0, 'run'), (0x004AEFF4, 'run'), (0x004AF380, 'run'), (0x004AF384,
                 'run'), (0x0011EFE8, 'run'), (0x0011EFEC, 'run'), (0x0011EFF0, 'run'), (0x0011EFF4, 'run'),
                 (0x0011EFF8, 'run'), (0x0011EFFC, 'run'), (0x0011F000, 'run'), (0x0011F004, 'run'), (0x0011F008,
                 'run'), (0x0011F00C, 'run'), (0x0011F010, 'run'), (0x0011F014, 'run'), (0x0011F018, 'run'),
                 (0x0011F01C, 'run'), (0x0011F020, 'run'), (0x0011F024, 'run'), (0x0011F028, 'run'), (0x0011F02C,
                 'run'), (0x0011F030, 'run'), (0x0011F034, 'run'), (0x0011F038, 'run'), (0x0011F03C, 'run'),
                 (0x0011F040, 'run'), (0x0011F044, 'run'), (0x0011F048, 'run'), (0x0011F04C, 'run'), (0x0011F050,
                 'run'), (0x0011EEA4, 'run'), (0x0011EEA8, 'run'), (0x0011EEAC, 'run'), (0x0011EEB0, 'run'),
                 (0x0011EEB4, 'run'), (0x0011EEB8, 'run'), (0x0011EEBC, 'run'), (0x0011EEC0, 'run'), (0x0011EEC4,
                 'run'), (0x0011EEC8, 'run'), (0x0011EECC, 'run'))
                 + _w(MSG_GETTERS, (0x0011E6B8, 'held'), (0x0011E6CC, 'held'), (0x0011E6DC, 'failed'), (0x0011E6E0,
                 'failed'), (0x0011E6E4, 'run'), (0x0011E6F4, 'held'), (0x0011E708, 'held'), (0x0011E718, 'failed'),
                 (0x0011E71C, 'failed'), (0x0011E720, 'run'), (0x0011E730, 'held'), (0x0011E744, 'held'), (0x0011E754,
                 'held'), (0x0011E768, 'run'), (0x0011E76C, 'run'), (0x0011E7D4, 'held'), (0x0011E7D8, 'held'),
                 (0x0011E9AC, 'held'), (0x0011E9C0, 'held'), (0x0011E9D0,
                 'held'), (0x0011E9E4, 'run'), (0x0011E9E8, 'run'), (0x0011EA70, 'held'), (0x0011EA84, 'held'),
                 (0x0011EA94, 'failed'), (0x0011EA98, 'failed'), (0x0011EA9C, 'run'), (0x0011EAF0, 'held'),
                 (0x0011EB04, 'held'), (0x0011EB14, 'failed'), (0x0011EB18, 'failed'), (0x0011EB1C, 'run'))
                 + _w(MSG_FOUR, (0x0011F1EC, 'held'), (0x0011F1F4, 'held'), (0x0011F204, 'failed'), (0x0011F208,
                 'run'), (0x0011F20C, 'run'), (0x0011F210, 'run'), (0x0011F214, 'run'), (0x0011F218, 'run'),
                 (0x0011F21C, 'run'), (0x0011F220, 'run'), (0x0011F228, 'held'))
                 + _w(MSG_FORMAT, (0x00111A44, 'held'), (0x00111A4C, 'failed'), (0x00111A50, 'run'), (0x00111A54,
                 'run'), (0x00111A58, 'run'), (0x00111A5C, 'run'))
                 + _w(MSG_PAD, (0x002C33FC, 'held'), (0x002C3410, 'held'), (0x002C341C, 'held'), (0x002C3424, 'held'),
                 (0x002C3434, 'held'))
                 + _w(MSG_NEVER_FREED, (0x00490970, 'run'))
                 + _w(MSG_NO_FRAME_HEAP, (0x004AF27C, 'failed'), (0x004AF284, 'failed'))
                 + _w(MSG_LOADED, (0x004AE30C, 'failed'), (0x004AE310, 'run'), (0x004AE314, 'run'), (0x004AE318,
                 'run'), (0x004AE31C, 'run'), (0x004AE320, 'run'), (0x004AE324, 'run'), (0x004AE328, 'run'),
                 (0x004AE32C, 'run'), (0x004AF3B0, 'run'), (0x004AF3B4, 'run'), (0x004AF3B8, 'run'), (0x004AF3BC,
                 'run'), (0x004AF3C0, 'run'))
                 + _w(MSG_FIRST_FAULT, (0x004AE334, 'held'))
                 + _w(MSG_TREE_RULES, (0x004AE360, 'held'), (0x004AE364, 'held'), (0x004AE488, 'failed'), (0x004AE48C,
                 'run'), (0x004AE490, 'run'), (0x004AECD8, 'held'), (0x004AECDC, 'held'), (0x004AEDF4, 'held'),
                 (0x004AEDF8, 'held'), (0x004AEDFC, 'held'), (0x00687FA0, 'held'), (0x006880B8, 'held'), (0x006880BC, 'failed'), (0x006880D0, 'held'),
                 (0x006880D4, 'failed'), (0x006914F0, 'failed'), (0x006914F4, 'failed'), (0x006914F8, 'held'),
                 (0x00691538, 'failed'), (0x00691958, 'held'), (0x00691960, 'held'), (0x00691964, 'held'),
                 (0x00691968, 'held'), (0x00691974, 'held'), (0x006919CC, 'failed'))
                 + _w(MSG_SIZES, (0x004AEA78, 'failed'), (0x004AEA7C, 'held'), (0x004AEA80, 'held'), (0x004AEA84,
                 'failed'), (0x004AEAE4, 'held'))
                 + _w(MSG_COPIES, (0x004AEF84, 'failed'), (0x004AEF88, 'failed'), (0x004AEF8C, 'held')))


def _msbn(magic, sections, encoding=1):
    """A made-up LibMessageStudio file: its 0x20-byte header (the magic, the encoding at +0x0C, the section count at
    +0x0E, the size at +0x12, unaligned), then each section's 16-byte header (its type, size and the half-word at +8)
    and data, the next from the end rounded up to 16 bytes, as 0x0011F064 reads them."""
    body = b''
    for kind, data in sections:
        body += struct.pack('<4sIH6x', kind, len(data), len(body) & 0xFFFF) + data
        body += bytes(-len(body) % 16)
    head = magic + bytes(4) + struct.pack('<BxH', encoding, len(sections)) + bytes(2) + struct.pack('<I', 0x20 + len(body))
    return (head + bytes(0x20 - len(head)) + body).hex()


def _counted(n, *items):
    return struct.pack('<I', n & 0xFFFFFFFF) + b''.join(items)


def _styles(*styles):
    return _counted(len(styles), *(struct.pack('<4i', *w) for w in styles))


def _attributes(*attributes):
    return _counted(len(attributes), *(struct.pack('<B3xi', t, off) for t, off in attributes))


def _flow(**table):
    """'rflow' with a FlowChart.byaml of this Table, and nothing for the start-up to load."""
    return 'rflow ' + _Byaml({'Table': table, 'Load': {'Boot': []}}).bytes().hex()


# Files and entries; no files, no File, no entries, no Entry; entries that are not lists, or not a name and a number
MADE_UP_FLOWS = [_flow(File=['one', 'two'], Entry=[['e1', 3], ['e2', 4]]), _flow(File=[], Entry=[['e1', 3], ['e2', 4]]),
                 _flow(Entry=[['e1', 3], ['e2', 4]]), _flow(File=['one'], Entry=[]), _flow(File=['one']),
                 _flow(File=['one', 5], Entry=[['e1', 3], 5, ['e2', 'x'], [4, 4]])]
PROJECT = b'MsgPrjBn'
# Made-up message projects: every section, the colors, styles (-1 and other negatives in each word) and attributes;
# none; each list empty; each count negative; and the lists alone after an odd-sized section, a three-letter type and
# a TXT2. The files are ours, not the game's.
PROJECTS = [
    _msbn(PROJECT, [(b'CLB1', b'\x01' * 8), (b'CLR1', _counted(3, b'\x11\x22\x33\x44', b'\xff\x00\x80\x7f', bytes(4))),
                    (b'ALB1', bytes(4)), (b'ATI2', _attributes((1, 0x10), (0xFE, -1))), (b'ALI2', bytes(4)),
                    (b'TGG2', bytes(4)), (b'TAG2', bytes(4)), (b'TGP2', bytes(4)), (b'TGL2', bytes(4)),
                    (b'SYL3', _styles((1, 2, 3, 4), (-1, -1, -1, -1), (5, 6, -2, -7), (-11, 0, 0x7FFFFFFF, -12))),
                    (b'SLB1', bytes(4)), (b'CTI1', _counted(4))]),
    _msbn(PROJECT, [], encoding=0),
    _msbn(PROJECT, [(b'CLR1', _counted(0)), (b'SYL3', _counted(0)), (b'ATI2', _counted(0)), (b'CTI1', _counted(0))]),
    _msbn(PROJECT, [(b'CLR1', _counted(-1)), (b'SYL3', _counted(-0x80000000)), (b'ATI2', _counted(-1)),
                    (b'CTI1', _counted(-2))]),
    _msbn(PROJECT, [(b'XYZ1', b'\x05' * 5), (b'CLR', bytes(4)), (b'CLR1', _counted(1, b'\x01\x02\x03\x04')),
                    (b'TXT2', bytes(0x13)), (b'SYL3', _styles((-1, -2, -3, -4))), (b'ATI2', _attributes((7, 7))),
                    (b'CTI1', _counted(0x7FFFFFFF))], encoding=2)]
MESSAGE = b'MsgStdBn'
# Made-up message files: every section with two texts; labels only (no TXT2: the message closed again); none; a
# negative text count.
MESSAGE_FILES = [
    _msbn(MESSAGE, [(b'LBL1', bytes(8)), (b'TXT2', _counted(2, bytes(8))), (b'ATR1', bytes(4)), (b'TSY1', bytes(4))]),
    _msbn(MESSAGE, [(b'LBL1', bytes(8))]),
    _msbn(MESSAGE, []),
    _msbn(MESSAGE, [(b'TXT2', _counted(-0x80000000))])]
# Keys and values put in a tree of 6: a key put again (its old node given back), a shorter and a longer key, keys
# that differ late, then a full tree: a key found (its value set) and one not.
TREE_PUTS = [('mid', 1), ('ab', 2), ('abc', 3), ('mid', 4), ('zz', 5), ('a', 6), ('abd', 7), ('m', 8), ('ab', 9),
             ('nothere', 0xA), ('zz', 0xFFFFFFFF), ('abcd', 0xB)]
# The room 'rfill' leaves before the first project's read: none, its library object's, its section table's, its
# colors', its styles' and its attributes', each a little short and just enough (measured).
PROJECT_ROOM = ((0, 'fault@11eee8'), (0x40, 'fault@11eee8'), (0x50, 'fault@11f0e4'), (0x110, 'fault@11f0e4')) + tuple(
    (k, None) for k in range(0x120, 0x220, 0x10))


@test('startup_messages', sources=startup_run.SOURCES + ME)
def messages(c):
    """Start-up D, each compared byte for byte after main and the run (tests/objects/startup_render.py): the screen
    buffer holder (0x002C3034) and the message manager (0x004AE0E0)."""
    region = ['bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs']
    render = ['run', 'rtask 200000'] + region + ['rgx 1', 'rmk']
    cases = [(NORMAL, render + ['rbuf'], None), (NORMAL, render + ['rbuf', 'rbuf'], None)]
    language = render + ['brec 1 LanguageBoot.szs']
    cases += [(NORMAL, language + ['rmsg'], None), (NORMAL, language + ['rmsg', 'rmsg'], None)]
    cases += [(NORMAL, language + ['rmsg'] + MADE_UP_FLOWS)]
    cases += [(NORMAL, render + ['rfill %x' % k, 'rbuf']) for k in (0, 0x27, 0x28, 0x100, 0x200, 0x300)]
    cases += [(NORMAL, language + ['rfill %x' % k, 'rmsg']) for k in (0, 0x67, 0x68, 0x100)]
    cases += [(NORMAL, language + ['rfill %x' % (0xF4 + r), 'rmsg']) for r in MESSAGE_ROOM]
    made_up = render[:]
    for i, data in enumerate(PROJECTS):
        made_up += ['rpset ' + data, 'rproj %d' % (i & 1), 'rpset ' + data, 'rproj %d' % (1 - (i & 1))]
    for i, data in enumerate(MESSAGE_FILES):
        made_up += ['rtset ' + data, 'rtxt %d' % (i & 1), 'rtset ' + data, 'rtxt %d' % (1 - (i & 1))]
    # a project's colors asked for alone, at each place, past the last and before the first
    made_up += ['rpset ' + PROJECTS[0], 'rproj 1'] + ['rcol ' + i for i in ('0', '1', '2', '3', '4', '7fffffff', 'ffffffff')]
    cases += [(NORMAL, made_up)]
    # more colors, styles or attributes than the project has: the original reads on in the heap, ours stops (FIX (A))
    cases += [(NORMAL, render + ['rpset ' + _msbn(PROJECT, [(kind, _counted(0x40, bytes(16)))]), 'rproj 1'], 'ours@' + at)
              for kind, at in ((b'CLR1', '11e7fc'), (b'SYL3', '11e758'), (b'ATI2', '11e6dc'))]
    trees = render + ['rtree 0 0', 'rput a 1']   # no nodes: a full tree, the key not found in an empty one
    for kind, puts in ((0, TREE_PUTS), (1, TREE_PUTS[:8])):
        trees += ['rtree 6 %d' % kind] + ['rput %s %x' % p for p in puts]
    trees += ['rtree 8 0'] + ['rput %s %x' % (k, i) for i, k in enumerate('abcdefgh')]      # in order: rotations
    trees += ['rtree 8 1'] + ['rput %s %x' % (k, i) for i, k in enumerate('hgfedcba')]      # the other way
    for kind in (0, 1):   # a black node over two red ones, which no put leaves: a put below flips their colors
        trees += ['rtree 8 %d' % kind] + ['rput %s %x' % (k, i) for i, k in enumerate('abcdefg')]
        trees += ['rtred b 1', 'rtred a 1', 'rtred c 1', 'rput c 9']
    trees += ['rtree 3 0', 'rput %s 1' % ('k' * 0x30 + 'X'), 'rput %s 2' % ('k' * 0x31), 'rput %s 3' % ('k' * 0x2F),
              'rput %s 4' % ('k' * 0x40)]   # keys cut to 0x30 characters: the second takes the first's place
    cases += [(NORMAL, trees)]
    cases += [(NORMAL, render + ['rpset ' + PROJECTS[0], 'rfill %x' % k, 'rproj 1'], stop) for k, stop in PROJECT_ROOM]
    startup_run.run(c, 'startup_messages', cases, waive=MESSAGE_WAIVE, functions=MESSAGE_FUNCTIONS,
                    start=render)


# An enemy dies and leaves something (docs/enemies.md, "Dying" and "What is left").
DEATH_FUNCTIONS = [(0x004F8638, 0x14), (0x004F864C, 0x14), (0x002AF82C, 0xC), (0x002AF83C, 0xC), (0x004F499C, 0x90), (0x004F8660, 0x9C), (0x004F9728, 0x138), (0x004FD0B4, 0x7C), (0x004FD130, 0x78),
                   (0x004FD268, 0xE0), (0x004FD348, 0xCC), (0x004D00E4, 0x48), (0x0014EC00, 0x12C),
                   (0x0014FD6C, 0x58), (0x0055C01C, 0xE8), (0x004F059C, 0x78), (0x00547514, 0x20),
                   (0x004AB6A8, 0x60), (0x001CD204, 0xCC), (0x001D6FD0, 0x250), (0x00288224, 0x88),
                   (0x004CBB0C, 0xE8), (0x004E74E8, 0xAC), (0x004E87D4, 0x84), (0x002C42D0, 0xC),
                   (0x002C42E0, 0xC), (0x002C42F8, 0xC), (0x002C4368, 0xC)]
# The four jump tables' words.
DEATH_DATA = (_runs(0x004F9748, 0x004F9764) + _runs(0x004F97EC, 0x004F97FC) + _runs(0x0014EC64, 0x0014EC94) +
              _runs(0x001D7074, 0x001D70A0))
# The type's guard: found not yet set, its acquire takes it (0x001D70DC, 0x001D7188).
DEATH_WAIVE = [(0x001D70DC, 'held'), (0x001D7188, 'held')]


def _floats(*values):
    return ','.join('%x' % struct.unpack('<I', struct.pack('<f', v)) for v in values)


@test('startup_enemy_death', sources=startup_run.SOURCES + ME)
def enemy_death(c):
    """An enemy dies and leaves something (src/game/enemies/enemy_death.cpp, src/game/actor/left_things.cpp): every row
    of the table of what is left over drawn random numbers, under each of the flags, the life and the place's kind that
    change it; each maker with its record whole; the effect and sound of each way of dying; the models' colors taken
    and given back; the entry marked (tests/objects/startup_enemy_death.py): every call in order, and after it the
    enemy's words, the generator, the models, the state rows and the rupee made."""
    import random
    r = random.Random(503)
    cases = []
    call = lambda *a: 'edcall ' + ' '.join(x if isinstance(x, str) else '%x' % (x & 0xFFFFFFFF) for x in a)
    seed = lambda: 'seed=%x,%x,%x,%x' % tuple(r.getrandbits(32) for _ in range(4))
    place = lambda: [r.getrandbits(32) for _ in range(3)]
    pos = [struct.unpack('<I', struct.pack('<f', v))[0] for v in (12.5, -3.0, 700.25)]
    base = lambda *more: ' '.join(['edset', seed(), 'pos=%x,%x,%x' % tuple(pos), 'angle=c0000000', 'room=5',
                                   'link=3,7', 'life=c,c', 'spawn=2'] + list(more))
    # Each row 0 to 25 with every draw it gives: under no flag, one, the other, both; a full life and not
    for row in range(26):
        for flags, life in (((), 'life=c,c'), (('flag=1fe,1',), 'life=4,c'), (('flag=136,1',), 'life=c,c'),
                            (('flag=1fe,1', 'flag=136,1', 'flag=38f,1'), 'life=c,c')):
            cases.append((NORMAL, [base(life, *flags)] + [call('leave', *place(), r.getrandbits(32), row)
                                                          for _ in range(24)]))
    # A made-up row for every branch of the draw
    rows = [[1000] + [0] * 12, [65535] + [0] * 12, [999] + [0] * 12, [0] * 13]
    rows += [[0] * i + [999 if i == 0 else 1000] + [0] * (12 - i) for i in range(13)]
    rows += [[0] * 10 + [300, 300, 400], [77] * 13]
    for flags in ((), ('flag=1fe,1',), ('flag=136,1',)):
        for life in ('life=c,c', 'life=b,c'):
            cases.append((NORMAL, [base(life, *flags)] + [call('pick', *row) for row in rows for _ in range(3)]))
    # The places of kinds 7 and 37, by the actor's kind; and the things left there
    for kind in (7, 0x25):
        for actor in (319, 318, 1):
            cases.append((NORMAL, [base('kind=%x' % kind, 'actor=%x' % actor)] +
                          [call('apart', actor) for _ in range(40)] +
                          [call('leave', *place(), 4, 3) for _ in range(40)]))
    # The makers, each record whole: rupees of every type and way, from each thing that can be made
    for spawn in (0, 1, 2):
        ops = [base('spawn=%x' % spawn)]
        for way in list(range(13)) + [0x10001]:
            ops.append(call('rupee', way % 7, way, *place(), *place(), 9))
        ops += [call('rupee', t, 7, *place(), *place(), -1) for t in range(7)]
        ops += [call('rupee', 0xFFFFFFFF, 0, *place(), *place(), 2), call('rupee', 2, 2, *place(), *place(), -5)]
        cases.append((NORMAL, ops))
    for link in ('link=3,7', 'link=ffff,0', 'link=0,ffffffff'):
        for race in ('race=0', 'race=4', 'race=8', 'race=ffffffff'):
            ops = [base(link, race)]
            ops += [call('part', t, *place(), 1, n) for t in range(4) for n in (6, -1)]
            ops += [call('heart', *place(), n) for n in (2, -1, 0x12345)]
            ops += [call('fairy', *place(), r.getrandbits(32), 4, n) for n in (8, -1)]
            ops += [call('jar', *place(), r.getrandbits(32), n) for n in (3, -1)]
            ops += [call('bee', *place(), way, golden, 0x1234) for way in (0, 1, 4, 5, 0xFFFFFFFF)
                    for golden in (0, 1, 2)]
            cases.append((NORMAL, ops))
    cases.append((NORMAL, [base('flag=38f,1')] + [call('bee', *place(), 0, 0, 0) for _ in range(200)]))
    # The entry marked: its row, the stage's or the first; a bit set where others are
    for stage, count, fill in ((0, 1, 0), (2, 3, 0x0F0F0F0F), (3, 3, 0), (9, 2, 0)):
        for serial in (0, 1, 31, 32, 447, 0x7FFF, 0xFFFF, 0x8000):
            more = ['serial=%x' % serial, 'rows=%x,%x,%x' % (stage, count, fill)]
            if serial == 0x7FFF:
                continue
            cases.append((NORMAL, [base(*more), call('mark')]))
    cases.append((NORMAL, [base('serial=1c0', 'rows=0,1,0'), call('mark')], 'ours@4ab6ec'))
    # made up: the bit taken away, as nothing here asks
    cases.append((NORMAL, [base('rows=1,2,ffffffff'), call('bit', 0x21, 0), call('bit', 0x21, 0), call('bit', 0x21, 1),
                           call('bit', 0x1bf, 0)]))
    # A rupee made at once as the first thing after the start, each of the two ways it is asked its type
    for way in (0, 2, 7):
        cases.append((NORMAL, [base(), call('rupee', 1, way, *place(), *place(), 1)]))
    # Its last frame: with and without what it leaves, marked or not, from its own byte or its reaction's
    for leaves in (0, 1, 3, 7, 24, 25, 26, 0x7F, 0x80, 0xFF):
        for drops in ((), ('drops=7',), ('drops=ffff',), ('drops=209',)):
            for drop, arg0, serial in ((1, 1, 0x25), (0, 1, 0x25), (1, 0, 0x25), (1, 2, 3), (2, 1, 0xFFFF)):
                cases.append((NORMAL, [base('leaves=%x' % leaves, 'arg0=%x' % arg0, 'serial=%x' % serial, 'rows=0,1,0',
                                            'm854=' + _floats(r.uniform(-4, 40)), *drops),
                                       call('dying', drop), call('react', *place(), r.getrandbits(32))]))
    # Each way of dying, each of its two kinds of thing
    for how in list(range(10)) + [0xFF, 0x100, 0xFFFFFFFF]:
        cases.append((NORMAL, [base()] + [call('effect', how, sub) for sub in (0, 1, 2, 3, 4, 5, 0xFF)]))
    # Its models' colors: every `how`, there or not, with no material, one and three
    words = lambda n: ''.join(',%x,%x' % (r.getrandbits(32), r.getrandbits(32)) for _ in range(n))
    for first in range(16):
        models = ['count=4'] + ['model=%x,%x,%x,%x%s' % (i, i != 2, (first + 5 * i) & 0xF, r.getrandbits(32),
                                                       words((first + i) % 4)) for i in range(4)]
        cases.append((NORMAL, [base('m5a0=%x' % r.getrandbits(32), *models), call('tint'), call('uncolor', 0),
                               call('uncolor', 1), call('color', 0x11, 0x22, 0x33, 0x44, 0), call('untint'),
                               call('color', 0xA1, 0xB2, 0xC3, 0xD4, 1), call('untint'), call('tint')]))
    cases.append((NORMAL, [base('count=0'), call('tint'), call('untint'), call('color', 1, 2, 3, 4, 1)]))
    # It dies: the first time and again, seen and unseen, dropping or not, tinted or not
    for m5a0 in (0, 0x10, 0x3000, 0x203000, 0x200010, 0xFFFFFFFF):
        for drop, flag, again in ((0, 0, 0), (1, 1, 0), (1, 0, 0), (0, 1, 1), (1, 1, 1), (2, 3, 0x100)):
            for m858 in (0, 1):
                cases.append((NORMAL, [base('m5a0=%x' % m5a0, 'm858=%x' % m858, 'm4dc=%x' % r.choice((0, 5, 6, 8)),
                                            'm894=%x' % r.randrange(5), 'leaves=%x' % r.choice((2, 3, 30)), 'arg0=1',
                                            'serial=9', 'rows=0,1,0', 'count=1', 'model=0,1,b,1234,aabbccdd,11223344'),
                                       call('die', drop, flag, again), call('die', drop, flag, again),
                                       call('again', r.randrange(256)), call('leaving', r.randrange(256))]))
    cases.append((NORMAL, [base(), call('first'), call('second'), call('leaving', 7), call('leaving', 0x19), call('again', 0xFF)]))
    # 'edset' makes everything anew, so cases go one after another in a few long ones: a case is a process of ours
    joined = []
    for case in cases:
        if len(case) == 2 and joined and len(joined[-1]) == 2 and len(joined[-1][1]) + len(case[1]) <= 250:
            joined[-1][1].extend(case[1])
        else:
            joined.append((case[0], list(case[1])) if len(case) == 2 else case)
    startup_run.run(c, 'startup_enemy_death', joined, waive=DEATH_WAIVE, functions=DEATH_FUNCTIONS,
                    dead=DEATH_DATA)
