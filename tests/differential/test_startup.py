"""The game's start-up (src/game/app, src/game/sead's thread, random, resource, file-device and framework classes): the
original's main in Unicorn to 0x00101140 and ours, with the 3DS system calls answered the same way, then the managers made
again in heaps of every size around what they need; the heap tree and every object compared (tests/objects/startup_run.py)."""
import importlib.util
import os


def _load(name):   # the helpers live in tests/objects (not a harness folder): they are sources of these tests only
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')
    import sys
    if here not in sys.path:
        sys.path.insert(0, here)
    spec = importlib.util.spec_from_file_location(name, os.path.join(here, name + '.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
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
    startup_run.run(c, 'startup_chain', cases, waive=WAIVE)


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


def _w(reason, *items):
    return [(pc, what) for pc, what in items]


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
