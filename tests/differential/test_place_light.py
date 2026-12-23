"""A place's light made ready and dropped (place_light.cpp and scene_env.cpp; docs/lighting-setup.md, "A place's light"), against
the original in Unicorn, on the singletons the render task's prepare makes: the lights' set-up in the world's making
(0x00271494); then, for every room of the player's own Mapdata.byaml that SceneEnv.byaml has anything for, the change to its kind
(0x002722F8) and to its stage (0x0027170C), one place after another, each dropped before the next (0x002738C0, 0x00271360); then
made-up files and states for what the player's never do. What an area is lit by has its own test (test_area_lights.py). The
lights, the GPU's buffers, the environments, the fogs and the post effects are compared (tests/objects/startup_place_light.py)."""
import re

import byaml_file
import startup_romfs
import startup_run
import test_area
from check import test
from test_light_calc import FS
from test_startup import _w

import byaml   # tools/, on the path once startup_run is

ME = ['tests/differential/test_place_light.py', 'tests/differential/test_area.py', 'tests/differential/test_light_calc.py',
      'tests/differential/test_lights.py', 'tests/differential/test_startup.py', 'tests/objects/byaml_file.py', 'tools/byaml.py']
NORMAL = test_area.NORMAL
START = test_area.START + ['rcam', 'rjmap', 'rjon', 'rjset']
FUNCTIONS = [
    (0x00271494, 0xC), (0x0016AF1C, 0x16C), (0x0016B2E4, 0x118), (0x001E0B94, 0xA0), (0x001B78E0, 0x98), (0x0016B1B8, 0x124),
    (0x001B7980, 0x64), (0x0016A91C, 0x100), (0x0016C710, 0x29C), (0x0026FB30, 0x30), (0x0027170C, 0x23C), (0x002714A4, 0x14C),
    (0x00272128, 0x1CC), (0x002725D8, 0x648), (0x002722F8, 0x1BC), (0x00271360, 0x30), (0x002738C0, 0x2C), (0x002700A8, 0x68),
    (0x00270114, 0xC0), (0x0053F9B8, 0xC), (0x0050419C, 0x2D8), (0x005044B8, 0x54), (0x00504AEC, 0xB4), (0x00387E0C, 0x44),
    (0x00387D10, 0xF4), (0x00300780, 0x48), (0x0030059C, 0x174)]

# A text copied from one environment to another is measured up to 0x40000 characters: after its slot +0x08 has ended it in its buffer
MEASURED = ((0x002726C0, 0x002726C4, 0x002726CC, 0x002726D0, 0x002726DC), (0x00272770, 0x00272774, 0x0027277C, 0x00272780, 0x0027278C),
            (0x0027282C, 0x00272830, 0x00272838, 0x0027283C, 0x00272848), (0x002728E8, 0x002728EC, 0x002728F4, 0x002728F8, 0x00272904),
            (0x00272974, 0x00272978, 0x00272980, 0x00272984, 0x00272990), (0x00272A50, 0x00272A54, 0x00272A5C, 0x00272A60, 0x00272A6C),
            (0x00272B7C, 0x00272B80, 0x00272B88, 0x00272B8C, 0x00272B98))
DEAD = (
    _w('an index is tested against its count before the entry is read: the loop just did, or it is one of a fixed few',
       *[(pc, 'failed') for pc in (0x0016A93C, 0x0016A944, 0x0016B20C, 0x0016B214, 0x0016C750, 0x0016C75C, 0x0016C800, 0x0016C808, 0x0016C82C,
                                   0x0016C834, 0x0016C8FC, 0x0016C904, 0x0016C944, 0x0027187C, 0x00271888, 0x002718D0, 0x002718E4, 0x002718FC,
                                   0x00271918, 0x00272214, 0x00272220, 0x00272248, 0x0027224C, 0x00272254, 0x005041D0, 0x005041D8, 0x00504258,
                                   0x00504260)],
       *[(pc, 'held') for pc in (0x0016A940, 0x0016C804, 0x0016C948, 0x0027174C, 0x00271750, 0x00271770, 0x00271774, 0x002718D4, 0x00271900,
                                 0x0027217C, 0x00272180, 0x00272218, 0x00272224, 0x00272258, 0x0027260C, 0x00272610, 0x0027262C, 0x00272670,
                                 0x00272674, 0x00272718, 0x00272730, 0x002727D4, 0x002727EC, 0x00272890, 0x002728A8, 0x005041D4, 0x0050425C,
                                 0x0050427C)]) +
    _w('dead: whether there is room was tested just before', (0x0016A9EC, 'held'), (0x005043EC, 'held')) +
    _w('dead: a count of 0 left the loop just before', (0x002721FC, 'held')) +
    _w('dead: a null entry faults before it is asked', (0x0016C820, 'held'), (0x0050428C, 'held')) +
    _w('dead: one item is given back, so the loop from it to the next runs once', (0x0016C864, 'failed'), (0x0016C868, 'held'), (0x0016C888, 'held')) +
    _w('dead: the kind\'s name is in a buffer of 64, ended by its copy, and is not empty past the test for that',
       (0x002723C4, 'failed'), (0x002723C8, 'run'), (0x002723D0, 'held'), (0x002723E4, 'held')) +
    _w('dead: the ten digits are a text of the program\'s', (0x00272434, 'failed')) +
    _w('dead: the file\'s name is ended in its buffer by its slot +0x08', (0x00504248, 'failed'), (0x0050424C, 'run')) +
    _w('dead: both texts\' buffers are of one size, and the one copied is ended in its own',
       *[item for loop, out, end, zero, cut in MEASURED
         for item in ((loop, 'failed'), (out, 'run'), (end, 'failed'), (zero, 'run'), (cut, 'held'))]))


def player_file(name):
    rom = startup_romfs.romfs()
    return byaml.parse(rom.read(rom.find('/World/Byaml/' + name), 0, 1 << 24)) if rom else None


def places():
    """Every room (kind, number) of the player's whose stage or kind has environments of its own, and one that has none."""
    rows, env = player_file('Mapdata.byaml')['scene'], player_file('SceneEnv.byaml')
    has = lambda n: n in env or n + '_SW' in env
    out, kinds = [], set()
    for name, _, kind, number, *_ in rows:
        own = has(name)
        if own or kind not in kinds and has(re.sub('[0-9]+$', '', name)):
            out.append((kind, number))
            kinds.add(kind)
    out.append(next((r[2], r[3]) for r in rows if not has(r[0]) and not has(re.sub('[0-9]+$', '', r[0]))))
    return out


def player_cases():
    out, rooms = [], places()
    for i in range(0, len(rooms), 6):
        ops = []
        for j, (kind, number) in enumerate(rooms[i:i + 6]):
            ops += ['rjkind %x %x' % (kind, number), 'rjstage %x %x' % (kind, number)]
            if j % 2:   # the same place again, as when Link comes back to it
                ops += ['rjleave 0', 'rjstage %x %x' % (kind, number)]
            ops += ['rjleave %x' % (j % 2), 'rjleave 2']
        out.append((START + ops, None))
    return out


def made_file(stage=(), kind=(), switches=(), kind_switches=(), stage_name='CaveLight3', kind_name='CaveLight'):
    """A SceneEnv.byaml whose only entries are these: a room's own and its kind's, and what their switches change."""
    root = {stage_name: list(stage), kind_name: list(kind), stage_name + '_SW': list(switches), kind_name + '_SW': list(kind_switches)}
    return 'rjfile ' + byaml_file.build({k: v for k, v in root.items() if v}).hex()


def room(name):
    return next('%x %x' % (r[2], r[3]) for r in player_file('Mapdata.byaml')['scene'] if r[0] == name)


FOG, OTHER_FOG = 'dgn_sand.bch', 'dgn_water.bch'


def made_cases():
    """What the player's files and the game's own order never do: each case from START on."""
    r = room('CaveLight3')
    go = ['rjkind ' + r, 'rjstage ' + r]
    engine = lambda v: 'ryp g 25 1 %x' % v
    poke = lambda name, off, n, v: 'rjp %s %x %x %x' % (name, off, n, v & (1 << 8 * n) - 1)
    out = [
        # the set-up again: in the title, in the credits; with items to give back, and with a count below 0
        ([engine(2), 'rjset', engine(3), 'rjset', 'rjitem 0', 'rjitem ff', 'rjset', poke('l', 0x7C, 4, -1), 'rjset'], None),
        (['rfill 60', 'rjset'], 'fault@270c28'), (['rfill 110', 'rjset'], 'fault@270c28'),
        (['rjload gt_common.bch', 'rjload none.bch', 'rjfull 100', 'rjload gt_common.bch'], None),
        # the devices: a record's, no such record, the 'any' one; a file there or not; a device that may not be asked
        (['rjdev 0 World/Environment/Fog/' + FOG, 'rjdev 0 US/RegionBoot.szs', 'rjdev 3 World/Byaml/Mapdata.byaml', 'rjdev 0 Nothing', 'rjdev ffffffff Nothing', 'rjgone d',
          'rjdev ffffffff World/Byaml/Mapdata.byaml'], None),
        # a color set of an entry whose number is past the 51, and a place past an entry's six
        ([poke('e0', 4, 2, 2), 'rjgive 0 3 ' + FS(0.25, 0.5, 0.75, 1), 'rjgive 0 7 ' + FS(1, 2, 3, 4), poke('e0', 4, 2, 9), 'rjgive 0 1 ' + FS(5, 6, 7, 8),
          poke('e0', 4, 2, -1), 'rjgive 0 0 ' + FS(9, 8, 7, 6)], None),
        # areas: one twice; as many as there is room for, then one more
        (['rjarea %x' % (a & 0xFFFFFFFF) for a in (0, 0, -1, 1, 1, 2, 3, 4, 5, 6)] + ['rjarea 7'], 'fault@16aa08'),
        (['rjarea 0', 'rjgone 6', 'rjarea 0', 'rjarea 1'], 'fault@16aa08'),
        # a stage made ready twice with none dropped; dropped twice
        (go + ['rjstage ' + r, 'rjleave 0', 'rjleave 0', 'rjleave 2'], None),
        # dropped with the shown entry's lights kept: items in its color sets and not, none shown, an entry past the sets
        (go + ['rjitem 6', 'rjitem ff', 'rjitem ff', 'rjitem b', 'rjitem ff', 'rjshown 1', 'rjleave 1', 'rjstage ' + r, 'rjshown ff', 'rjitem 0', 'rjleave 1'], None),
        (go + [poke('e0', 4, 2, 9), 'rjitem 0', 'rjitem 30', 'rjshown 0', 'rjleave 1', 'rjstage ' + r, 'rjitem 0', 'rjshown 1', 'rjleave 0'], None),
        (go + ['rjitem 0', poke('l', 0x7C, 4, -1), 'rjleave 0', poke('l', 0x7C, 4, 0), 'rjshown 0', 'rjleave 1'], None),
        # the two lights fade out when they have an effect and are not fading out already
        ([o for n, state in ((0, 1), (1, 0), (1, 1), (1, 2), (1, 3), (0xFF, 2))
          for o in (poke('g0', 8, 1, n), poke('g0', 0x10, 1, state), 'rjfade 0')], None),
        # the title's own room has no switches; another in the title mode does
        ([engine(2), 'rjkind 0 0', 'rjkind ' + r, engine(0), 'rjkind 0 0'], None),
        # names of digits only, of none, and without any
        (['rjrow %s 12' % r, 'rjkind ' + r, 'rjrow ' + r, 'rjkind ' + r, 'rjrow %s Cave0x12' % r, 'rjkind ' + r], None),
        # the kind's switches kept with less room than there are of them
        (go + [made_file(kind_switches=[{'crs': 0, 'sw': [1]}, {'crs': 0, 'sw': [2]}]), 'rjkind ' + r, poke('a', 0x3D78, 4, 1), 'rjstage ' + r], None),
        # a dark place with the name of its light and without; a fog that is not there, the kind's then
        ([made_file(stage=[{'stg': 0, 'isdark': True, 'darkbgsp': True, 'fog0': 'none.bch', 'fog1': FOG},
                           {'obj': 0, 'isdark': True, 'darkbgsp': True, 'areaId': list(range(40))}, {'obj': 0, 'isdark': True, 'dlgt': 'a.bch', 'areaId': []}],
                    kind=[{'crs': 0, 'isdark': True, 'dlgt': 'b.bch', 'fog0': OTHER_FOG, 'fog1': OTHER_FOG}])] + go + ['rjleave 0'], None),
        # switches: alike but for one thing each, so an area's environment is shared only by those alike in all
        ([made_file(switches=[dict({'stg': 0, 'sw': [5], 'areaId': [3, 4]}, **more) for more in (
            {}, {'isdark': True}, {'areaId': [4, 3]}, {'areaId': [3], 'isdark': True, 'darkbgsp': True}, {'areaId': [3, 5]}, {'sw': [2]}, {'sw': [5, 3]}, {'areaId': []}, {'areaId': []})])] + go, None),
        ([made_file(switches=[{'obj': 0, 'sw': [5, 7, 9, True], 'areaId': [3, 4]}, {'stg': 0, 'sw': [5, 7, 8], 'fog0': FOG, 'fog1': 'b.bch', 'clr': 'SagesPlace.byaml'}, {'obj': 0, 'sw': [7]}, {'obj': 0}])] + go, None),
        ([poke('v20', 0x581, 1, 3), 'rjnums 20 1 2', 'rjnums 10 2 1', poke('v10', 0x581, 1, 3), 'rjnums 11 1 3', poke('v11', 0x581, 1, 3), 'rjnums 12 1',
          poke('v12', 0x581, 1, 3), 'rjtext 0 0 Made', poke('a', 0x1C, 4, 3), 'rjenv 0 20', 'rjnums 20 3 1', 'rjenv 0 20', poke('v11', 0x576, 2, 9), 'rjenv 0 20',
          poke('v10', 0x578, 1, 9), 'rjnums 20 1 2', 'rjenv 0 20', 'rjnums 20', 'rjenv 0 20', 'rjenv 0 ff'], None),
        ([poke('a', 0x1C, 4, 10), 'rjenv 0 ff'], 'fault@2722ac'),
        # a copy with no room for the areas' numbers
        ([made_file(switches=[{'stg': 0, 'sw': [5], 'areaId': [3, 4]}]), poke('v10', 0x5D8, 4, 1)] + go, None),
        # the fogs: found by its name and its number; not there; no room for its file; no room for one more
        (['rjfog 0 ' + FOG, 'rjfog 0 ' + FOG, 'rjfog 0 =', 'rjfog 1 ' + FOG, 'rjfog 1 =', 'rjfog 0 dgn_sand', 'rjfog 0 none.bch', 'rjfog 1 ' + OTHER_FOG, 'rjfog - -', 'rjfog - -',
          'rjfull 100', 'rjfog 0 ' + FOG], None),
        ([poke('n', 0x58, 4, 1), 'rjfog 0 ' + FOG, 'rjfog 1 ' + FOG], 'fault@504404'), (['rjgone 8', 'rjfog 0 ' + FOG], 'fault@504404'),
        # the post effects: the one a kind's change keeps is shown on after it, faded out otherwise
        (['ryroom 1 3', 'rjleave 2', poke('h', 0x5C, 1, 1), 'rjleave 2', 'rjlink 0 0', 'rjkind ' + r, poke('h', 0x5C, 1, 0), 'ryp f4 35 1 1', 'rjleave 2', 'rjlink 2 0',
          'rjkind ' + r, 'rjleave 2', 'rjlink 2 80', 'rjkind ' + r, 'ryp f4 35 1 0', 'rjleave 2', 'rjkind ' + r, 'rjdemo 1', 'rjkind ' + r, 'ryroom 1 8',
          'rjkind ' + r, 'ryroom 1 26', 'rjkind ' + r], None),
        (['ryp f4 35 1 1', 'rjleave 2', 'rjlink 1 0', 'rjkind ' + r], 'fault@53f9c0'),
        # something that is not there
        (['rjgone 0', 'rjset'], 'fault@16af2c'), (['rjgone 7', 'rjset'], 'fault@16af50'), (['rjgone 9', 'rjset'], 'fault@1e0bdc'),
        (['rjgone 7', 'rjkind ' + r], 'fault@272450'), (['rjgone 0', 'rjkind ' + r], 'fault@16b43c'), (['rjgone 2', 'rjkind ' + r], 'fault@27011c'),
        (['rjgone 3', 'rjkind ' + r], 'fault@270120'), (['rjnomap 0', 'rjkind ' + r], 'fault@582278'), (['rjnomap 1', 'rjkind 0 0'], 'fault@6898b0'),
        (['rjgone 0', 'rjstage ' + r], 'fault@16b1cc'), (['rjgone 4', 'rjstage ' + r], 'fault@16b2ac'), (['rjgone 1', 'rjstage ' + r], 'fault@5044c0'),
        ([made_file(stage=[dict({'stg': 0, 'amb': [0.5, 0.5, 0.5]}, **{k: 'bg_Cloud.bch' for k in ('ch0', 'ch1', 'ch2', 'bg0', 'bg1', 'bg2')})]), 'rjgone 5', 'rjstage ' + r], 'fault@2718e8'), (['rjgone 0', 'rjleave 0'], 'fault@16c720'), (['rjgone c', 'rjleave 0'], 'fault@26fb30'),
        (['rjgone 0', 'rjleave 2'], 'fault@16a914'), (['rjgone 2', 'rjleave 2'], 'fault@2700b0'), (['rjgone 3', 'rjleave 2'], 'fault@2700b4'),
        (['rjitem null', 'rjshown 0', 'rjleave 1'], 'fault@16c810'), (['rjgone 0', 'rjarea 0'], 'fault@16a920'),
        (['rjgone 1', 'rjfog 0 ' + FOG], 'fault@5041b0'), (['rjfog 0 ' + FOG, 'rjgone a', 'rjfog 0 ' + FOG], 'fault@5041dc'),
        (['rjfog 0 ' + FOG, 'rjgone b', 'rjfog 0 ' + FOG], 'fault@5041e0')]
    return [(START + ops, stop) for ops, stop in out]


@test('startup_place_light', sources=startup_run.SOURCES + ME)
def place_light(c):
    cases = [(NORMAL, o, s) for o, s in made_cases() + player_cases()]
    startup_run.run(c, 'startup_place_light', cases, dead=DEAD, start=START, functions=FUNCTIONS)
