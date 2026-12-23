"""What each area of a place is lit by, and a dark one's light (area_lights.cpp; docs/lighting-setup.md, "An area's lights" and
"A dark place"), against the original in Unicorn, after test_place_light.py's start: rooms of the player's own made ready whole,
and their lights stepped as the frames go by; then made-up files and states for what the player's never do. The lights, their
lists, the entries' two objects, the environments and the GPU's buffers are compared (tests/objects/startup_place_light.py)."""
import startup_run
import test_place_light
from check import test
from test_light_calc import DENORMAL, F, FS, INF, NAN, NEG_NAN, NEG_ZERO
from test_place_light import NORMAL, START, made_file, room
from test_startup import _w

ME = ['tests/differential/test_area_lights.py'] + test_place_light.ME
FUNCTIONS = [
    (0x00270E38, 0x514), (0x0016B110, 0xA8), (0x001B7660, 0x260), (0x0016C588, 0x17C), (0x0053AD64, 0x14), (0x0016C494, 0x90),
    (0x001B7070, 0x304), (0x0039ABB8, 0x200), (0x0039AE10, 0x110), (0x0039ADF0, 0x1C), (0x0039A8C8, 0x90), (0x0039A96C, 0x234),
    (0x0053AD7C, 0x24), (0x00556A44, 0x18), (0x0052E5E4, 0x3C)]
HERE = ['rylink 0 ' + FS(10, 2, -30), 'ryeye 2 ' + FS(12, 40, 25)]
LAMP, NOTHING = 'rjheld 0 5 c', 'rjheld 0 5 b'


def poke(name, off, n, v):
    return 'rjp %s %x %x %s' % (name, off, n, v if isinstance(v, str) else '%x' % (v & (1 << 8 * n) - 1))


def go(name):
    return ['rjkind ' + room(name), 'rjstage ' + room(name)]


def lit(e, n):
    return poke('d%x' % e, 0x164, 4, n)


def player_cases():
    leave = ['rjleave 0', 'rjleave 2']
    # one field, whole; the title's; caves with three areas and one; a room whose lights the code has a line of its own for
    out = [HERE + go('FieldLight1') + ['rjstep 0 1', 'rjstep 0 5'] + leave + go('CaveLight3') + ['rjstep %x 2' % i for i in range(4)] + leave,
           HERE + ['ryp g 25 1 2', 'rjset'] + go('FieldLight1') + ['rjstep 0 2'],
           HERE + ['ryroom 1 3', 'rjroom 4'] + go('IndoorDark5') + ['rjstep %x 2' % i for i in range(4)] + leave + ['rjroom 3'] + go('IndoorDark5')]
    # dark: a dungeon with its areas, a cave with four, a field, a cave with one that is
    for name, areas in (('DungeonDark1', 3), ('CaveLight18', 5), ('FieldDark20', 1), ('CaveDark9', 2)):
        out.append(HERE + [NOTHING] + go(name) + ['rjstep %x 1' % i for i in range(areas)] + [LAMP] + ['rjstep %x 2' % i for i in range(areas)] + leave + go(name))
    # a dark cave through its levels: with nothing, the lamp, one light more, both, two, and back before the fade is done
    ops = HERE + [NOTHING] + go('CaveDark5') + ['rjstep 0 1', 'rjstep 0 1', LAMP, 'rjstep 0 1', 'rjstep 0 20', 'rjstep 0 56', 'rjstep 0 1', 'rjstep 0 1', 'rjstep 0 2']
    for held, count in ((LAMP, 1), (NOTHING, 1), (NOTHING, 2), (LAMP, 7), (LAMP, -1), (NOTHING, 0)):
        ops += [held, lit(0, count), 'rjstep 0 1', lit(0, count), 'rjstep 0 1', 'rjstep 0 3']
    out.append(ops + ['rylink 1 0 0 0', 'rjdark 0'])
    return out


def made_cases():
    r, dark = go('CaveLight3'), go('CaveDark5')
    near, far, near2 = 'bg_cave_Fairy.bch', 'bg_Cloud.bch', 'bg_SagesPlace.bch'
    all_sets = {'ch0': far, 'ch1': near, 'ch2': near2, 'bg0': near, 'bg1': near2, 'bg2': near}
    none = {k: 'none.bch' for k in all_sets}
    clear = lambda i: ['rjtext %x %x' % (i, k) for k in range(1, 7)]
    files = [
        # no areas; one; several: what each names, and what it leaves to the stage, the kind and the common one
        dict(stage=[dict({'stg': 0}, **all_sets)]),
        dict(stage=[{'stg': 0, 'ch0': near}, dict({'obj': 0}, **all_sets)], kind=[{'crs': 0, 'ch1': far, 'bg2': far}]),
        dict(stage=[dict({'stg': 0}, **none), dict({'obj': 0}, **none), {'obj': 1, 'ch2': far, 'bg0': 'none.bch', 'amb': [0.1, 0.2, 0.3]}, {'obj': 2}],
             kind=[{'crs': 0, 'ch0': near, 'bg0': near2, 'amb': [0.5, 0.25, 2.0]}]),
        # a stage's, a kind's and an area's own switches, each in the place of the one of its kind
        dict(stage=[{'stg': 0, 'ch0': far}], kind=[{'crs': 0, 'ch1': near}], switches=[{'stg': 0, 'sw': [5], 'ch0': near, 'amb': [1.0, 0.0, 0.0]}, {'obj': 0, 'sw': [5, 2], 'ch0': near2}],
             kind_switches=[{'crs': 0, 'sw': [5, 3], 'ch1': far, 'bg1': near}]),
        # dark: the stage; the area alone; each with a file that is there or not, and with "darkbgsp"
        dict(stage=[{'stg': 0, 'isdark': True, 'darkbgsp': True, 'ch0': near, 'ch1': near, 'bg0': near}, {'obj': 0}, {'obj': 1, 'isdark': True, 'dlgt': 'none.bch', 'bg1': near},
                    {'obj': 2, 'isdark': True, 'dlgt': 'darkness_DarkBoss.bch', 'amb': [1.0, 1.0, 1.0]}]),
        dict(stage=[{'stg': 0, 'isdark': True, 'dlgt': 'none.bch'}, {'obj': 0, 'isdark': True, 'dlgt': 'none.bch'}, {'obj': 1, 'isdark': True, 'dlgt': near}]),
        dict(switches=[{'stg': 0, 'sw': [5], 'isdark': True}])]
    out = [([made_file(**f)] + r + ['rjstage ' + r[1][8:]], None) for f in files]
    # no file anywhere for a set
    out += [(['rjuse 0 0'] + clear(0) + [made_file(stage=[{'stg': 0, 'ch0': 'none.bch'}, {'obj': 0, 'bg2': 'none.bch'}])] + r, None)]
    # the areas asked for again: every list and object is there; the one past the pool is the pool's first; the color's fourth part
    # as no file gives it; a kind that is none
    ops = [made_file(stage=[dict({'stg': 0, 'amb': [0.1, 0.2, 0.3]}, **all_sets), {'obj': 0, 'isdark': True}])] + r + ['rjsets 0', 'rjsets ffffffff', 'rjarea 7', 'rjsets 7']
    for v in (NAN, NEG_NAN, NEG_ZERO, DENORMAL, INF, F(-1.0), F(0.0)):
        ops += [poke('v2', 0x364, 4, v), 'rjsets ffffffff', poke('v10', 0x57C, 1, 0), poke('v10', 0x364, 4, v), 'rjsets 0']
    for kind in (0, 1, 2, 3, 0x7F, 0x80, 0xFF):
        ops += [poke('v10', 0x581, 1, kind), 'rjtext 10 1 ' + far, 'rjsets 0']
    ops += [poke('v%x' % i, 0x364, 4, 0) for i in (0, 1, 2)] + ['rjsets ffffffff', poke('a', 0x1C, 4, 0), 'rjsets 0']
    out += [(ops, None)]
    # whose place an area's environment stands in, by its kind, where the stage names nothing
    ops = [made_file(stage=[{'stg': 0}, {'obj': 0}])] + r + ['rjtext 1 1 ' + near, 'rjtext 10 1 ' + far]
    for kind in (0, 1, 2, 3, 0x80, 0xFF):
        ops += [poke('v10', 0x581, 1, kind), 'rjsets 0']
    out += [(ops, None)]
    # an entry of no such area: dark all the same, and lit by nothing
    out += [([made_file(stage=[{'stg': 0, 'isdark': True, 'ch1': near}])] + r + ['rjsets 5', poke('l', 0x90, 4, 0), 'rjsets 5', 'rjnear 1 0 ' + near], None)]
    # a dark one with an environment of its own that no entry is of, or with no entry at all
    out += [([made_file(stage=[{'stg': 0}, {'obj': 0, 'isdark': True}])] + r + ['rjtext 15 b cmn_darkness.bch', poke('v15', 0x57C, 1, 1), poke('v15', 0x581, 1, 3), 'rjsets 5',
                                                                               poke('l', 0x90, 4, 0), 'rjsets 0'], None)]
    # a list found by its file's name; one that is not filled, or has no file; sets and places past the six
    ops = r + ['rjnear 0 ffffffff =', 'rjnear 1 ffffffff ' + near2, 'rjnear 2 ffffffff ' + near2, 'rjnear 2 ffffffff none.bch', poke('i0', 0x50, 1, 2), 'rjnear 0 ffffffff =', poke('i0', 0x50, 1, 3), 'rjnear 4 33 ' + near2, 'rjitem ff',
               'rjnear 4 ffffffff ' + near2[:-1]]
    for k in range(8):
        ops += ['rjlight 0 %x 10' % k, 'rjlight 1 %x 1' % k]
    for k, n in ((0, 0), (1, 3), (1, 4), (1, 5)):
        ops += ['ryroom %x %x' % (k, 3), 'rjroom %x' % n, poke('p0', 4, 4, 0), 'rjnear 4 ffffffff ' + near]
    ops += ['ryroom 1 4', 'rjroom 4', poke('p0', 4, 4, 0), 'rjnear 4 ffffffff ' + near]
    ops += [poke('p0', 0x10, 4, 0x10004), 'rjnear 4 ffffffff ' + near, poke('p0', 0x10, 4, 0x2000005), 'rjnear 5 ffffffff ' + near]
    out += [(ops, None), (r + [poke('e0', 4, 2, 0x20), 'rjnear 1 ffffffff ' + near], 'ours@1b7878')]
    out += [(['rjitem ff'] * 32 + ['rjnear 0 ffffffff ' + 'bg_Hebra.bch'], 'fault@270c28'), (r + ['rjgone f', 'rjnear 0 ffffffff bg_Hebra.bch'], 'fault@270c28')]
    # the places' list full: eighteen sets of its own
    full = lambda o: [poke(o, 4, 4, 18)] + [poke(o, 0x10 + 4 * k, 4, 0x100 + k) for k in range(18)]
    held = lambda o, *sets: full(o) + [poke(o, 0x10 + 4 * k, 4, s) for k, s in enumerate(sets)]
    out += [(r + ['rjlight 0 1 10', 'rjnear 1 ffffffff ' + near] + full('p0') + ['rjnear 4 ffffffff ' + near], 'fault@1b7840')]
    out += [(dark + held('d0') + ['rjsets ffffffff'], 'fault@1b721c'), (dark + held('d0', 0, 2) + ['rjsets ffffffff'], 'fault@1b7354'),
            (dark + held('d0', 0, 2, 3) + [poke('d0', 0x10, 4, 0x10000), poke('d0', 4, 4, 17), 'rjsets ffffffff', poke('d0', 0x18, 4, 0x10003), poke('d0', 4, 4, 5), 'rjsets ffffffff'], None)]
    # no room for the objects
    out += [(['rjnear 1 0 ' + near, 'rjitem ff', 'rjarea 0', 'rjheap 40', 'rjnear 1 0 ' + near], 'fault@1b77b4'),
            ([made_file(stage=[{'stg': 0}])] + r + ['rjheap 100', poke('v2', 0x57C, 1, 1), 'rjtext 2 b cmn_darkness.bch', 'rjsets ffffffff'], 'fault@270c28')]
    # a dark area's step by itself: how far and how fast at each level, the fade done or not; colors past the sets; numbers that no fade has
    ops = HERE + [NOTHING] + dark
    for level in (0, 1, 2, 3, 4, 5, -1):
        ops += [poke('d0', 0x154, 4, level), poke('d0', 0x158, 4, 3), poke('d0', 0x15C, 4, 4), 'rjread 0', poke('d0', 0x15C, 4, 3), 'rjread 0']
    for v in (NAN, NEG_NAN, INF, NEG_ZERO, DENORMAL, F(3.5)):
        ops += [poke('d0', 0x7C, 4, v), poke('d0', 0x80, 4, v), 'rjdark 0', 'rjread 0']
    ops += [poke('d0', 0x10, 4, 0x33), poke('d0', 0xA0, 2, 3), LAMP, poke('l', 0xFA9, 1, 1), poke('l', 0xFAA, 1, 1), 'rjdark 0', poke('d0', 0x15C, 4, 0), 'rjdark 0',
            poke('d0', 0x15C, 4, 0xFFFFFFFF), poke('d0', 0x158, 4, 0xFFFFFFFE), 'rjdark 0', 'rjdark 0', poke('d0', 0x158, 4, 0x80000000), 'rjdark 0', poke('d0', 4, 4, 0),
            lit(0, 0x7FFFFFFF), 'rjdark 0', lit(0, 0x80000000), 'rjdark 0', poke('d0', 0x14C, 4, 0x04030201), poke('d0', 0x14C + 4, 1, 0), 'rjdark 0', lit(0, 2), 'rjdark 0']
    out += [(ops, None), (HERE + ['rjheld ff 80 17'] + ['rjhas %x' % k for k in (0x17, 0x18, 0, 0xC, 0xFFFFFFFF)] + [LAMP, 'rjhas c', 'rjhas 5', 'rjhas 0', 'rjheld 18 0 0', 'rjhas 18'], None)]
    ops = HERE + [LAMP] + dark + [poke('a', 0x7B64 + 4 * k, 4, 0xFF102030 + 0x282828 * k) for k in range(5)]
    for n in (0, 1, 2, 3, -1):
        ops += [poke('a', 0x7AD8, 4, n), poke('d0', 0x154, 4, 9), 'rjdark 0']
    for held, count in ((NOTHING, 0), (LAMP, 0), (NOTHING, 1), (LAMP, 1), (LAMP, 2)):   # each level's own color
        ops += [poke('a', 0x7AD8, 4, 5), held, lit(0, count), poke('d0', 0x148, 1, 1), 'rjdark 0']
    out += [(ops, None)]
    # something that is not there
    out += [(r + ['rjuse 2 ff', 'rjsets ffffffff'], 'fault@270f94'), (r + [poke('v2', 0x364, 4, F(1.0)), 'rjuse 1 ff', 'rjsets ffffffff'], 'fault@2711bc'),
            (r + [poke('v2', 0x364, 4, 0), 'rjuse 1 ff', 'rjsets ffffffff'], 'fault@2710cc'),
            ([made_file(stage=[dict({'stg': 0}, ch0=far, ch1=far, ch2=far)])] + r + ['rjuse 1 ff', poke('v2', 0x364, 4, F(1.0)), 'rjsets ffffffff'], 'fault@2712ac'),
            (['rjitem null', 'rjnear 0 0 ' + near], 'fault@16c5b8'), (r + ['rjgone e', 'rjnear 0 0 ' + near], 'fault@16b15c'), (dark + ['rjgone e', 'rjsets 0'], 'fault@16c4d4'),
            (['rjgone 0', 'rjnear 0 0 ' + near], 'fault@16c594'), (['rjitem ff', 'rjlight 0 0 10'], 'fault@1b769c'), (r + ['rjdull 0 cmn_darkness.bch'], 'fault@10e4c8'),
            (dark + [LAMP] + HERE + ['rjdark 0 1'], 'fault@39aa24'), (dark + ['rylink 1 0 0 0', 'rjdark 0 1'], 'fault@49c178'),
            (dark + ['rjgone 10', 'rjdark 0'], 'fault@53ad8c'), (dark + [poke('d0', 0xA4, 4, 0), 'rjdark 0'], 'fault@39aa98'),
            (dark + [poke('d0', 0xF8, 4, 0), 'rjdark 0'], 'fault@2fec0c'), (dark + ['rylink 2 0 0 0', 'rjdark 0'], 'fault@52e5f8'), (['rylink 1 0 0 0', 'rjhas 4'], 'fault@556a50')]
    return out


DEAD = (
    _w('dead: an index is tested against its count before the entry is read, where the loop has just done so',
       *[(pc, 'failed') for pc in (0x00270F64, 0x00270F68, 0x00270F84, 0x00270FEC, 0x00270FF0, 0x0016B150, 0x0016B158, 0x0016B170, 0x0016B17C,
                                   0x001B77E8, 0x001B7800, 0x0016C5AC, 0x0016C5B4, 0x0016C5C8, 0x0016C5D0, 0x0016C4C8, 0x0016C4D0, 0x0016C4E8,
                                   0x0016C4F0, 0x001B71C0, 0x001B71D8, 0x001B72FC, 0x001B7314, 0x0039AC94, 0x0039AC9C, 0x0039AB3C, 0x0039AB48)],
       *[(pc, 'held') for pc in (0x00270F6C, 0x00270FF4, 0x0027100C, 0x0016B154, 0x0016B184, 0x001B77EC, 0x001B7804, 0x0016C5B0, 0x0016C5CC,
                                 0x0016C6EC, 0x0016C4CC, 0x0016C4F8, 0x001B71C4, 0x001B71DC, 0x001B7300, 0x001B7318, 0x0039AC98, 0x0039AB40)],
       (0x00270F88, 'run'), (0x00271030, 'run'), (0x00271034, 'run')) +
    _w('dead: a loop over a fixed few, whose number is tested against how many there are',
       *[(pc, 'failed') for pc in (0x002710C0, 0x002710E0, 0x002711A8, 0x002711B8, 0x002711E4, 0x00271298, 0x002712A8, 0x002712D4, 0x001B710C,
                                   0x001B7114, 0x001B711C, 0x001B712C, 0x0039AD30, 0x0039AD5C)],
       *[(pc, 'held') for pc in (0x002710C4, 0x002710E4, 0x00271104, 0x0027113C, 0x00271164, 0x00271210, 0x00271224, 0x0027124C)]) +
    _w('dead: an environment of the pool is an address in the singleton, and a member\'s place one in its object: never null',
       (0x00270EAC, 'held'), (0x00270EB4, 'held'), (0x001B76F0, 'failed'), (0x0039AE3C, 'failed')) +
    _w('dead: no text of 0x40000 characters',
       (0x0016C644, 'failed'), (0x0039AD18, 'failed')) +
    _w('dead: whether there is room was asked just before, and the list found was read',
       (0x0016C6A0, 'held'), (0x0016C6FC, 'held')) +
    _w('dead: the first two sets of a dark area are in its list by now',
       (0x001B72F0, 'failed'), (0x001B72F4, 'held')) +
    _w('dead: the guard of a run-time static answers 0 only when another thread set it up meanwhile; one thread runs here',
       (0x0039ABF4, 'held')) +
    _w('dead: the table\'s own names are never the file\'s',
       (0x0039ACE8, 'held')) +
    _w('dead: a change is given 120 frames or 1, and one under way has a frame to go',
       (0x0039A9F0, 'held'), (0x0039A9F4, 'held'), (0x0039AA44, 'failed'), (0x0039AA48, 'held'), (0x0039AA4C, 'failed')) +
    _w('dead: the level was just set to one of the five',
       (0x0039AA78, 'failed')))


@test('startup_area_lights', sources=startup_run.SOURCES + ME)
def area_lights(c):
    cases = [(NORMAL, START + ops, None) for ops in player_cases()] + [(NORMAL, START + ops, stop) for ops, stop in made_cases()]
    startup_run.run(c, 'startup_area_lights', cases, dead=DEAD, start=START, functions=FUNCTIONS)
