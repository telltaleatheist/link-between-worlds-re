"""The world with everything it holds (src/game/common/world_start.cpp, object_00709df8.cpp, world_objects.cpp, collision_mgr.cpp):
made, the plain scene's order of making the rest, what ends with the scene, and each object let go, against the original in Unicorn
after main. tests/objects/world_read.py has the operations. What is not ported is answered on both sides alike.
docs/world-frame.md, "Made and made ready"."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import byaml_file  # noqa: E402
import ptcl_file  # noqa: E402
import startup_run  # noqa: E402
import world_read  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import NO_PROFILES  # noqa: E402
from test_play_camera import ROWS, SCREEN  # noqa: E402
from test_stage_file import ARCHIVES, NORMAL, bits  # noqa: E402

ME = ['tests/differential/test_world.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_play_camera.py',
      'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py',
      'tests/objects/ptcl_file.py']
HEAP = 0xC40000          # the actors' heaps take most of it
ONE = 'jheap 20000'      # for one of the smaller objects
ALL = len(world_read.STOPS)

FUNCTIONS = [(0x0014B148, 64), (0x001B9688, 212), (0x00260D10, 236), (0x00260DFC, 44), (0x00260E30, 372), (0x002738B0, 16),
             (0x00320D34, 20), (0x00320D48, 8), (0x004A26A8, 8), (0x004A26B0, 84), (0x004A90B8, 104), (0x004A9948, 100),
             (0x004A99AC, 72), (0x004AC7EC, 104), (0x004ACDC0, 44), (0x004ACE20, 0x3D4), (0x004ADB44, 0x264), (0x004C90A4, 40),
             (0x004CD000, 148), (0x004CD40C, 72), (0x004CD45C, 112), (0x004CD4CC, 4), (0x004CD6EC, 220), (0x004CD7C8, 0x40),
             (0x004CD8BC, 0x94), (0x004EE484, 188), (0x004EE540, 108), (0x004EE6C8, 420), (0x004EE86C, 112), (0x004EEFA0, 100),
             (0x004EF258, 0x80), (0x004EFCA0, 72), (0x004EFE54, 420), (0x00503970, 284), (0x0051C60C, 48), (0x006881E4, 56),
             (0x00171E8C, 0x5C), (0x0017234C, 0x2C), (0x001725D0, 0x10C), (0x00172828, 0x33C), (0x0058DCB8, 0x2C), (0x002E1BC4, 0xDC), (0x00328114, 0x5C),
             (0x00328178, 0x2C), (0x003281AC, 0x410)]
DATA = [(at, 'run') for at in (*range(0x004AD184, 0x004AD198, 4), 0x004AD1A4, 0x004AD1A8, 0x004AD1B0, 0x004AD1B4)]   # names
BELOW = 'the place is below the count: the loop\'s own condition'
OWN_FIELD = 'the address of a field of the object, or of its block plus 0x10, against 0'
ONCE = 'the slot it moves its last to is one past the first, so it goes round once'
FOUND = 'the place is one it has just found below the count, or -1'
NO_PITCH = 'with no room the disposer is made at 0x10 first, which faults (0x0010DA88)'
FREE_NODE = 'while fewer than the most are there a node is free, and with the most there the tree has a root: its own puts keep both'
NAME = 'the name is in the file and the node\'s in the node; a node\'s is 0x40 long at most, so two alike end before 0x40000'
NODE = 'the node is one just read through'
ENDS = 'a name\'s end is looked for no further than 0x40000'
KIND_20 = 'kind 0x20 is turned away by the first check (0x004EE87C)'
COUNTED = 'the ring\'s count is above the place, which is 0 or more'
FULL = 'a kind\'s rows are walked only when it has some, and with room for them one is free while they are not full'
DEAD = ([(a, 'failed') for a in (0x001B96B8, 0x001B96BC, 0x00260E58, 0x00260E60, 0x00260E88, 0x00260E94, 0x00260F3C, 0x00260F44,
                                 0x00260F64, 0x00260F6C)] +
        [(a, 'held') for a in (0x00260E5C, 0x00260E8C, 0x00260F40, 0x00260F68, 0x005039C4, 0x005039C8)] +   # BELOW
        [(0x00260D7C, 'held'), (0x004ADC18, 'held'), (0x004ADC7C, 'failed'), (0x004ADD24, 'failed'), (0x004CD030, 'held'),
         (0x004CD034, 'held'), (0x004EFF44, 'held')] +                                 # OWN_FIELD
        [(0x00260EF4, 'held'),                                                         # ONCE
         (0x00260ED0, 'failed'), (0x00260ED4, 'held'),                                 # FOUND
         (0x004CD054, 'held'), (0x004CD05C, 'held'),                                   # NO_PITCH
         (0x004ACFD4, 'held'), (0x004AD0D4, 'held'),                                   # FREE_NODE
         (0x004AD11C, 'failed'), (0x004AD120, 'failed'), (0x004AD124, 'held'), (0x004AD164, 'failed'),   # NAME
         (0x004AD16C, 'failed'), (0x004AD170, 'held'),                                 # NODE
         (0x004AD064, 'failed'),                                                       # ENDS
         (0x004EE894, 'failed'), (0x004EE898, 'run'),                                  # KIND_20
         (0x00328484, 'held'), (0x003284CC, 'failed'), (0x003284D0, 'failed'), (0x003284D4, 'held'), (0x0032850C, 'held'),   # FULL
         (0x005039F8, 'held'), (0x00503A00, 'failed'), (0x00503A04, 'held')])          # COUNTED


def icons(entries):
    """'jfile' giving a made-up MapIcon.byaml."""
    return 'jfile World/Byaml/MapIcon.byaml ' + (byaml_file.build(entries).hex() if entries is not None else 'none')


def cases():
    out = []

    def case(ops, stop=None, start=ARCHIVES):
        out.append((NORMAL, start + ops, stop))

    # The whole of it, then the scene's end, and the heap gone with everything in it
    whole = ['bsave 8000 1', 'jsave 0', NO_PROFILES] + SCREEN + ROWS + ['jheap %x' % HEAP, 'woengine 0']
    case(whole + ['wostart %x' % ALL, 'woarch 1ff 0 9 0 1 2 3 4 5 6 7 8', 'woleave 1', 'wodroparch 0', 'wodel'])
    case(whole + ['woengine 3', 'wostart %x' % ALL, 'woleave 1', 'wodel'])
    case(whole + ['woengine 2', 'jsave 1', 'wostart %x' % ALL, 'wodel'])   # the events are not listened to, the save is not taken
    # Each of what is not ported, stopped at
    for n, at in enumerate(world_read.STOPS[:8]):
        if at in world_read.PORTED:   # answered here all the same (test_link_models.py, test_collision.py)
            continue
        case(whole + ['wostart %x' % n], 'notported@%x' % at)
    # Something it needs is not there
    for name, at in (('busy', 0x002DF3E8), ('engine', 0x004EE70C), ('save', 0x004EE7E0)):
        case(whole + ['wogone ' + name, 'wostart %x' % ALL], 'fault@%x' % at)
    case(whole + ['jsave none', 'wostart %x' % ALL], 'fault@4ee7e8')
    case([ONE, 'woengine 0', 'womake world', 'woleave 0'], 'notported@518488')
    case([ONE, 'woengine 0', 'womake world', 'woleave 1 light'], 'fault@16c708')
    case([ONE, 'woengine 0', 'womake world', 'woleave 1 engine'], 'fault@51c614')
    case([ONE, 'woengine 0', 'woarch 0 0 0', 'womake world', 'woleave 1 race'], 'fault@320d34')
    case([ONE, 'woengine 0', 'womake world', 'woleave 1 layouts'], 'fault@503984')

    # Room for all that comes before the actors' object, and not for it
    case(whole[:-2] + ['jheap 30000', 'woengine 0', 'wostart %x' % ALL], 'fault@4c5930')

    # Each object alone: made twice; let go while it is the one that counts, or not; no room for it
    for x in world_read.MADE:
        first = ['jheap 20000'] + (['womake map'] if x == 'camera' else [])
        for heap in ('', ' c'):
            case(first + ['womake %s%s' % (x, heap), 'wodrop ' + x])
        case(first + ['womake ' + x, 'wodrop %s o' % x])
        case(['jheap b0', 'womake ' + x], 'fault@10da88' if x == 'pitch' else None)
    case([ONE, 'wogone input', 'womake events'])

    # The world hears of the events
    both = [ONE, 'womake world', 'womake events']
    case(both + ['wolisten', 'wolisten', 'wodrop events', 'wodrop world'])
    case(both + ['wolisten', 'wodrop world', 'wodrop events'])
    case(both + ['womark c', 'wolisten', 'wodrop events'])
    case(both + ['wolisten', 'womark l', 'wodrop events'])
    case(both + ['wolisten', 'womark n', 'wodrop events'])
    case(both + ['wolisten', 'womark n', 'wodrop world'])
    case(both + ['wolisten', 'woengine 2', 'wolisten'])
    for m25 in (0, 1, 2, 3):
        case(both + ['woengine %d' % m25, 'wolisten', 'wodrop events'])
    case(both + ['wolisten x'], 'fault@10f1dc')
    case(both + ['wogone engine', 'wolisten'], 'fault@4cd7d0')

    # The areas on the squares, and the icons' places
    case(['wosquares 0', ONE, 'womake map', 'wosquares', 'womake map', 'wosquares'])
    case([ONE, 'wofactory'])
    case(['jheap b0', 'wofactory'])

    # The stages' cameras: the player's file above; none, and made up; no map, and no room for a kind's
    camera = lambda file: 'jfile World/Byaml/CameraParamStage.byaml ' + (byaml_file.build(file).hex() if file is not None else 'none')
    case([ONE, 'womake camera'], 'fault@3283e4')
    case([camera(None), ONE, 'womake map', 'womake camera'], 'fault@3282fc', start=['run'])
    nine = [float(i) + 0.5 for i in range(9)]
    keys = ['FlatAppl', 'FlatApplField', 'FlatReal', 'FieldLight_00']
    for lists in ([nine + [True, False, True], nine + [False, True, True], nine + [True, True], nine + [False] * 3],
                  [nine[:4], nine[:4] + [True, False, True], [], nine[:8] + [True]],
                  [nine + [1, True, False], nine + ['a', 2.0, True], [3, 4.0], nine[:2] + ['a'] + nine[3:] + [True] * 3],
                  [nine + [True, 0, True, True], nine[:3] + [False, 1, False, True], [True, False, True, False], [None] * 12]):
        case([camera(dict(zip(keys, lists))), ONE, 'womake map', 'womake camera'], start=['run'])
    case([camera({'FlatAppl': 5, 'FlatReal': {'a': nine}}), ONE, 'womake map', 'womake camera'], start=['run'])
    case([camera([nine]), ONE, 'womake map', 'womake camera'], start=['run'])

    case(['jheap d000', 'womake map', 'womake camera'], 'fault@5611ac', start=['run'])

    # A race: held up, begun, each frame, its limit, and its end, for every kind
    race = [ONE, 'womake race']
    F = 'ffffffff'
    step = lambda *a: ['worace ' + ' '.join(a), 'worstep']
    case(race + ['worstep'])
    case(race + ['worstep x'], 'fault@1725d8')
    case(race + step('0', F, F, '0', '0', 'none', '1', '1', '1'), 'fault@58dcb8')
    case(race + [o for b in ('0', '2', '4', '6', '80000001') for h in ('bare', '0', '1', '2') for o in step('1', F, F, '5', b, h, '1', '0', '1')])
    case(race + [o for k in range(11) for a in ('0', '1', '2') for b in ('0', '1') for o in step('%x' % k, '10', '0', 'e', '4', '0', a, b, '1') + ['worstep']])
    limits = (('0', '0'), ('1', '0'), ('10', '0'), (F, '0'), (F, F), ('fffffffe', F), ('0', '1'), ('0', '80000000'), (F, '7fffffff'))
    case(race + [o for k in ('0', '5', '6', '7', '8') for lo, hi in limits for n in ('0', 'f', '10', '80000000', 'fffffffe', F)
                 for o in step(k, lo, hi, n, '4', '0', '1', '1', '1')])
    for k in range(9):
        case(race + step('%x' % k, '0', '0', '0', '4', '0', '-', '1', '1'), 'notported@%x' % world_read.RACES[0][min(k, 6) - (k > 1)])
        case(race + step('%x' % k, '0', '0', '0', '4', '0', '1', '-', '1'), 'notported@%x' % world_read.RACES[1][min(k, 6) - (k > 1)])
    for k in range(6):
        case(race + step('%x' % k, '0', '0', '0', '4', '0', '1', '1', '-'), 'notported@%x' % world_read.RACES[2][k - (k > 1)])

    # What waits, and what ends
    waits = [ONE, 'womake waits']
    case(waits + ['wowait step', 'wowait add 2 1', 'wowait add 1 3', 'wowait add 0 0', 'wowait add 80000000 80000000', 'wowait add 3 1'] +
         ['wowait step'] * 6)
    case(waits + ['wowait add 1 1'] * 0x20 + ['wowait step'] * 2 + ['wowait add 5 2', 'wowait step', 'wowait step', 'wowait step'])
    case(waits + ['wowait add 5 0', 'wowait again 0', 'wowait lose 0', 'wowait step', 'wowait step'])
    case(waits + ['wowait add 1 0', 'wowait again 0', 'wowait lose 0', 'wowait step'], 'fault@260eec')
    case(waits + ['wowait add 1 0', 'wowait add 5 5', 'wowait again 0', 'wowait lose 0', 'wowait step'], 'fault@260eec')
    case(waits + ['wowait add 40 1'] + ['wowait again 0'] * 0x20 + ['wowait step'] * 2)   # no more can end
    rng = random.Random(358)
    for _ in range(6):
        ops = []
        for _ in range(40):
            ops.append('wowait add %x %x' % (rng.choice((0, 1, 2, 3, 5)), rng.choice((0, 1, 2, 4))) if rng.random() < 0.4 else 'wowait step')
        case(waits + ops)

    # The pitch, below, between and above its bounds
    least = 0x1C71C71C
    case([ONE, 'womake pitch', 'wopitch none', 'wopitch bare'] +
         ['wopitch %x' % (a & 0xFFFFFFFF) for a in [0, 1, -1, 0x7FFFFFFF, -0x80000000, least - 1, least, least + 1, 0x2AAAAAAA, 0x20000001,
                                                     2 * least - 1, 2 * least, 2 * least + 1] + [rng.randrange(least, 2 * least) for _ in range(20)]])

    # Going from one place to another on foot
    numbers = [-0x80000000, -1, 0, 1, 2, 0x20, 0x24, 0x25, 0x26, 0x27, 0x2B, 0x2C, 0x2D, 0x7FFFFFFF]
    case(['wowalk %x %x' % (k & 0xFF, n & 0xFFFFFFFF) for k in (-0x80, -1, 0, 1, 2, 8, 0x1F, 0x20, 0x21, 0x26, 0x7F) for n in numbers])
    case(['wowalk none'], 'fault@4ee86c')

    # What a collision asks
    case([ONE, 'womake mgr'] + ['wotarget new %x' % k for k in range(4)] +
         ['wotarget put 0 0', 'wotarget put 1 0', 'wotarget put 2 14', 'wotarget put 2 e', 'wotarget put 1 f', 'wotarget put 1 3', 'wotarget put50 2', 'wotarget put50 1',
          'wotarget drop 1', 'wotarget drop 0', 'wotarget drop 3', 'wotarget drop 2'])

    # The layouts' archives let go of
    ring = '1ffff 5 5 3 8 2 8 1'
    case(['woarch ' + ring] + ['wodroparch %x' % i for i in (8, 2, 5, 8, 0, 3, 10, 1)])
    case(['woarch 1ffff f 6 0 1 2 3 4 5', 'wodroparch 3', 'wodroparch 2', 'wodroparch 0', 'wodroparch 5', 'wodroparch 1', 'wodroparch 4'])
    case(['woarch 0 0 0', 'wodroparch 4', 'woicon 1', 'woicon 0'])
    case(['woarch 3 0 0', 'wodroparch 1', 'woicon 1'])
    case(['woarch 7 10 11 ' + ' '.join('%x' % i for i in range(0x11)), 'wodroparch 11', 'wodroparch 0', 'wodroparch 10', 'woicon 1'])
    case(['woarch none', 'wodroparch 0'], 'fault@503984')

    # The words of the object at 0x0070A500
    case(['wowords ffffffff', 'wowords ffffffff 12345678', 'wowords 0 0 0', 'wowords'] +
         ['woword %x ffffffff ffffffff 0' % i for i in (0, 1, 2, 0xFFFFFFFF, 0x80000000)])
    for how, at in (('none', 0x004C90AC), ('pool', 0x004A26A8), ('words', 0x004A26BC)):
        case(['wowords ' + how], 'fault@%x' % at)
    # The icons' file, made up (no archive loaded, so it is read by itself)
    p = [1.5, -2.0, 3.25]
    for made_up in ([{'Name': 'a', 'Param': p}, {'Name': 'b', 'Param': [4.0, 5.0, 6.0]}, {'Name': 'a', 'Param': [7.0, 8.0, 9.0]}],
                    [{'Param': p}, {'Name': 'x'}, 3, {'Name': 5, 'Param': p}, {'Name': 'y', 'Param': [1.0]},
                     {'Name': 'z', 'Param': [1, 2.0, 'w']}, {'Name': 'v', 'Param': 2}, {'Name': '', 'Param': p}],
                    [], {'Name': 'a'}, [{'Name': 'n%02d' % (i * 37 % 70), 'Param': [float(i), 0.5, -float(i)]} for i in range(70)] +
                    [{'Name': 'n%02d' % (i * 37 % 70), 'Param': [0.0, float(i), 1.0]} for i in range(70)] +
                    [{'Name': n, 'Param': [9.0, 8.0, 7.0]} for n in ('n', 'n000', 'n3', 'n330')],
                    [{'Name': 'a name longer than the sixty-four bytes there are to keep each one of them in', 'Param': p}]):
        case([icons(made_up), ONE, 'womake map'], start=['run'])
    case([icons(None), ONE, 'womake map'], 'fault@4aceb0', start=['run'])

    long = [{'Name': 'n' * n, 'Param': p} for n in (0x40000, 0x40001)]
    case([icons(long), 'jheap 180000', 'womake map'], start=['run'])
    return out


@test('world_start', sources=startup_run.SOURCES + ME)
def world_start(c):
    startup_run.run(c, 'world_start', cases(), functions=FUNCTIONS, waive=DATA, dead=DEAD, start=[ARCHIVES, ['run']])


EFFECT_FUNCTIONS = [(0x002E4324, 124), (0x003F7C78, 76)]
EFFECT_DEAD = ([(a, 'failed') for a in (0x002E4348, 0x002E4350, 0x002E437C, 0x002E4384)] +
               [(a, 'held') for a in (0x002E434C, 0x002E4380)])   # BELOW


@test('world_leave_effects', sources=startup_run.SOURCES + ME)
def leave_effects(c):
    """The effect files let go of as the scene ends (0x002E4324, 0x003F7C78)."""
    base = ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0', 'esys']
    file = 'efile ' + ptcl_file.build([('a', [0])], [{'tex': [('rows', 2, 8, 8), ('none', 0), ('none', 0)]}], [(1, 4, 1, 2)],
                                      [{'count': 3, 'colors': ('copy', 48), 'tex': 24}]).hex()
    one, two = base + [file, 'eres 0 1'], base + [file, 'eres 0 1', file, 'eres 1 1']
    made = [(NORMAL, two + ['eleave %x %d %d' % (n, a, b)] + again) for n, a, b, again in (
        (2, 1, 1, ['eleave 2 0 0']), (2, 0, 1, []), (2, 1, 0, []), (1, 1, 1, []), (0, 1, 1, []), (0xFFFFFFFF, 1, 1, []))]
    made += [(NORMAL, two + ['eremove 1 1', 'eremove 0 0'])]
    made += [(NORMAL, one + [op], 'fault@%x' % at) for op, at in (
        ('eleave 2 1 1 0', 0x002E432C), ('eleave 2 1 1 2', 0x003F7C80), ('eleave 1 1 1 3', 0x002E4354), ('eleave 2 1 1', 0x003F7C90), ('eremove 0 1 1', 0x003F7C8C),
        ('eremove 1 1', 0x003F954C), ('eremove 0 0 2', 0x003F95B4))]
    startup_run.run(c, 'world_leave_effects', made, functions=EFFECT_FUNCTIONS, dead=EFFECT_DEAD)
