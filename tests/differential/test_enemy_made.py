"""An enemy made, set up, shown and destroyed (src/game/enemies/enemy.cpp, reactions.cpp, src/game/actor/placed_actor.cpp; docs/enemies.md, "The class"),
against the original in Unicorn: the class alone, given what each of several kinds gives it, on the player's files' profiles and models;
every byte of it and of its parts, compared with the heap. Then what a kind may give it that those don't, no room, and what is not there."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import record, world  # noqa: E402
from test_link_body import DRAWN, NORMAL, start  # noqa: E402

ME = ['tests/differential/test_enemy_made.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_link_body.py',
      'tests/differential/test_link_models.py', 'tests/differential/test_stage_file.py']
NONE = -1
# A kind's number, an archive with its models, and what its own constructor gives the class's: the flags, the model by its place in the file
# or by its name, and which of the profile's shapes each of its is.
KINDS = {
    'Keese': (607, 'DungeonWind1', 0, 0, (0, 0, 0, NONE, NONE)),
    'Gooze': (540, 'DungeonWind1', 0, 0, (0, 0, 1, NONE, NONE)),
    'Bari': (545, 'DungeonWind1', 0, 0, (0, 0, 0, NONE, 1)),
    'RedEyegore': (525, 'DungeonWind3', 0, 0, (0, 0, 0, NONE, 2)),
    'Giibo': (621, 'DungeonKame1', 0, 'Giibo_nucleus', (0, 0, 0, NONE, NONE)),
    'Medium': (556, 'DungeonCastle6', 0, 'Medium_Enemy', (0, 0, 0, 0, NONE)),
    'WirtBody': (574, 'DungeonWater1', 4, 0, (0, 1, 0, NONE, NONE)),
    'FallMaster': (18, 'DungeonDokuro1', 4, 0, (1, 0, 0, NONE, NONE)),
    'Stalfos': (510, 'DungeonDokuro1', 1, 0, (0, 0, 0, NONE, NONE)),
}


FUNCTIONS = [(0x004F500C, 324), (0x004F5174, 540), (0x004F7DFC, 36), (0x004F88A0, 152), (0x004F93D8, 48), (0x004F9A2C, 1300), (0x004FA000, 184), (0x004FC798, 320),
             (0x004FC8D8, 176), (0x004FCD5C, 84), (0x004FCDF4, 64), (0x004FD038, 48), (0x004FD238, 48), (0x004FC988, 12), (0x004FD414, 32), (0x004FD464, 2384), (0x004FDDB4, 24), (0x0014DF18, 268), (0x0014E428, 56), (0x0014EB8C, 116),
             (0x0014EE44, 116), (0x001501C8, 556), (0x0032493C, 32), (0x0034CAA0, 80), (0x004A8BFC, 388), (0x004A9120, 88), (0x004CFF28, 124),
             (0x005330BC, 244), (0x0054D884, 24), (0x0054D89C, 20), (0x0054DD3C, 24), (0x0054DD54, 36), (0x0054DE3C, 24), (0x0058A6B0, 148), (0x004F86FC, 32), (0x004FA890, 16), (0x004FAB0C, 32),
             (0x004FAB30, 48), (0x004FAFA0, 12), (0x004FAFAC, 48), (0x004FAFDC, 12), (0x004FB024, 16), (0x004FC178, 16), (0x004FB064, 12), (0x004FC5EC, 12), (0x004FC78C, 12),
             (0x002B2590, 0x3F0), (0x002B29A8, 0x3EC), (0x002B2E84, 0x3D0), (0x002B335C, 0x1F4), (0x002ABD44, 108), (0x002AB3DC, 4), (0x002AB92C, 28), (0x002AC790, 184), (0x004F5494, 140), (0x004F5520, 104), (0x002AED70, 12),
             (0x002AF604, 20), (0x002AFECC, 36), (0x002B1448, 40), (0x002B1FBC, 32), (0x002B1FFC, 16), (0x002B04E8, 8), (0x002B2010, 8)]
def dead():
    """What no input can make the original do, by why."""
    return [w for why in {
        'the static\'s guard (0x00100174) answers 0 only when another thread made the color since its byte was read': [(0x004FA024, 'held')],
        'without a target 0x0014EBA8, called just before, has written through null': [(0x004F9DCC, 'held'), (0x004F9EA8, 'held')],
        'without a profile 0x0014DF28 or the placed actor\'s constructor (0x00150FA0) has read through null, and that (0x004ED084) without a world':
            [(0x0014DFAC, 'failed'), (0x0014DFB4, 'failed'), (0x0014DFB8, 'held'), (0x004FDC7C, 'held'), (0x004FDD74, 'held')],
        'the loop over an odd first entry goes round once': [(0x004F9E08, 'held'), (0x004F9EE4, 'held'), (0x004FC7E0, 'held'), (0x004FC920, 'held')],
        'there are 33 states': [(0x002B285C, 'held'), (0x002B2868, 'held'), (0x002B2884, 'held'), (0x002B28C4, 'held')],
        'nothing is in the list of shadows: the constructor has just cleared it':
            [(0x004FDCD4, 'held'), (0x004FDCDC, 'failed')] + [(at, 'run') for at in range(0x004FDCE0, 0x004FDD38, 4)],
        'the shadow 0 is one of the four': [(0x004FDCB0, 'held')],
        '0x0054DD54 has just answered that the shadow is there': [(0x0014DFE8, 'failed'), (0x0014DFEC, 'failed')],
        'the compare of two names gives up past 0x40000 characters: a model\'s name ends long before': [(0x0053316C, 'failed')],
    }.values() for w in why]


def f(*values):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', v))[0] for v in values)


def spec(flags, model, shapes, model_flags=1, file=0, how=0xB):
    name = ' ' + model if isinstance(model, str) else ''
    return 'en spec %x %x %x %x %s %x%s' % (flags, model_flags, file, 0xFFFFFFFF if name else model & 0xFFFFFFFF, ' '.join('%x' % (s & 0xFF) for s in shapes),
                                            how, name)


def place():
    """Every case's start: a stage, the lists of what may be touched, and the kinds' profiles as the player's files have them."""
    return start(0x700000) + DRAWN + ['brec 2 ActorCommon.szs', 'rshw'] + world(0xC00000) + ['womake pitch', 'lvheaps c']


def ready(kind, *more, **of):
    """The place, the kind's models, an entry of its kind, and what the kind gives the class; `more` goes before the last two."""
    number, archive, *given = KINDS[kind]
    of.setdefault('room', 1)
    return place() + ['brec 4 %s.szs' % archive, 'rload %x 0 0' % number] + list(more) + [record(actor=number, **of), 'en on', spec(*given)]


def medium():
    """One with two targets and a shadow."""
    return ready('Medium', scale=(1.5, 2, 0.75))


MODELS = (0, 0, 0, 0, 0)


def kind_cases():
    """What each of the kinds gives, from the first to the last of what the class does by itself."""
    out = []
    for kind in KINDS:
        out.append((NORMAL, ready(kind, scale=(1.5, 2, 0.75)) + ['en make', 'en setup x', 'en drop'], None))
    return out


def way_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, medium() + ops, stop))
    made, quiet = ['en make'], ['en make ' + f(1)]   # `quiet`: a kind that says how much it hurts
    # Set up in each kind of room, in each of its modes, with the camera pitched
    for room in (0, 5, 6, 0xB, 0x14, 0x15, 0x16, 0x18, 0x1A, 0x1B):
        case(['lvroom %x 107' % room] + made + ['en pitch ' + f(0.5), 'en set 4f0 4 ' + f(1.25), 'en set 508 2 7'] +
             [o for mode in (0, 1, 2, 5, 0) for o in ('en set 7fc 1 %x' % mode, 'en setup x')])
    case(made + ['en setup'], 'notported@4f5bd8')
    # Shown, or not: all that is asked
    for parts in (0x3000, 0x1000, 0x2000, 0):
        case(made + ['en count u 1', 'en set 5a0 4 %x' % parts] + [o for v in range(16) for o in ('en set 59c 4 %x' % v, 'en show 1')] + ['en show 0'])
    case(made + ['en set 5a0 4 3000', 'en set 59c 4 f', 'en show 1', 'en how 0 a', 'en show 0', 'en how 0 1', 'en show 0'])
    case(made + ['en how 0 a', 'en show 0', 'en how 0 1', 'en show 0'] + ['en count %s 0' % c for c in 'mst'] + ['en show 1'])
    # How much it hurts
    for times in (1, 0, -0.0, 0.5, 2, 1e-6, 1e9, -1, float('nan')):
        case(['en make ' + f(times), 'en attack 5', 'en scale 0', 'en setup x'] +
             [o for n in (0, 1, 4, 0xFFFF) for o in ('en attack %x' % n, 'en scale 0')] + ['en scale 1', 'en scale 2'])
    # What it hits as
    case(quiet + ['en setup x'] + ['en hit %x' % i for i in (0, 1, 2, 3, 0xFF)])
    case(made + ['en set 5a0 4 23000', 'en hit 0'], 'notported@4fad90')
    case([spec(0, 'Medium_Enemy', (0, 0, 0, NONE, NONE))] + made + ['en hit 0', 'en hit 1', 'en set 5a0 4 23000', 'en hit 0'], 'notported@4fad90')
    for m23 in (0, 2):
        case(['lvprof 22c %x 0 7 - - - -' % m23] + made + ['en setup x'])
    case(made + ['lvprof 22c 0 0 ' + '7 - - - -', 'en change 0 0', 'en change 1 0', 'en change 0 1', 'en change 2 2', 'en change ff 0', 'en out', 'en change 1 0'])
    # Its target put in each list, of its room, its actor's, another's, Link's when it has none, and every room's
    case(made + ['en start ff 1', 'en start 0 1', 'en start 1 ffff', 'en start 2 ff', 'en out', 'en out', 'en start 3 2'])
    for link in (0, 1, NONE & 0xFFFF):
        case(['lvstage 6 %x' % link] + made + ['en room %x %x' % p for p in ((0, 0), (3, 2), (0xE, 1), (0xF, 1), (0xFFFFFFFF, 3), (1, 0xFF), (2, 0xFFFF), (2, 0xFFFE))])
    case(made + ['lvgone actors', 'en room 1 ff'])
    # What it has of models and shadows
    case(made + ['en model 0 b ' + f(1), 'en model 1 b ' + f(1), 'en count m 0', 'en model 1 5 ' + f(0.5), 'en count m 0', 'en model 1 2 ' + f(-0.5),
                 'en count m 0', 'en model 1 2 ' + f(-0.0), 'en count m 0', 'en model 1 2 ' + f(float('nan')), 'en count m 7', 'en model 1 1 ' + f(2)])
    case(made + ['en shadow 0', 'en shadow 1', 'en count s 0', 'en shadow 1', 'en count s 7', 'en shadow 1'])
    # A list of each length with it in each place, and in none
    lists = [(n, 1 << at) for n in range(1, 8) for at in range(n)] + [(n, 0) for n in range(8)]
    case(made + [o for n, own in lists for o in ('en list m %x %x' % (n, own), 'en model 1 b ' + f(1))])
    case(made + [o for n, own in lists for o in ('en list s %x %x' % (n, own), 'en shadow 1')])
    # Its shapes made again: its first target is in the list or not, and the second, which is the one it had when none is asked for
    for which in 'tb':
        case(made + [o for n, own in lists for o in ('en list %s %x %x' % (which, n, own), 'en shapes 0 0 0 ff ff')])
    case(made + [o for n in (0, 5, 6, 7) for o in ('en list t %x 0' % n, 'en shapes 0 1 2 ff 1')])
    # More than one of each, and none, shown and not
    for n, own in ((2, 3), (0, 0)):
        case(made + ['en set 5a0 4 3000', 'en set 59c 4 f'] + ['en list %s %x %x' % (k, n, own) for k in 'mstu'] + ['en how 1 b', 'en show 1', 'en show 0', 'en show 1'] +
             ['en parts %s %d' % (k, v) for k in 'mstu' for v in (0, 1)] + ['en how 0 a', 'en parts m 0'])
    for n in (0, 1):
        case(made + ['en list m 0 0', 'en states %x' % n, 'en model 1 b ' + f(1)])
    case(made + ['en list m 0 0', 'en states 2', 'en model 1 b ' + f(1)], 'fault@4fc860')
    case(made + ['en number %x' % i for i in (0, 0)] + ['en number 0 x'])
    case(made + ['en effects 0', 'en effects 1'])
    # The shadows its profile has: whether each is there, its kind, and one of no shape
    for rows in ('0.0.0 0.0.0 0.0.0 0.0.0', '0.1.0 0.1.0 0.0.1 0.1.1', '0.1.1 0.0.0 0.0.0 0.0.0', '0.0.1 0.1.0 0.1.1 0.0.0', 'ffff.1.1 0.1.0 0.0.0 0.0.0', '0.1.0 0.1.0 0.1.0 0.1.0'):
        case(['en rows ' + rows] + made + ['en row %x' % i for i in (0, 1, 2, 3, 4, 0xFFFFFFFF)])
    case(['lvprof 22c 0 0 0 - - - -'] + made)   # no reaction
    # Another list for what hits it, another list its target is in, and one with no shape
    case(['en goes 1 %x' % 5] + made + ['en change 1 0', 'en change 0 0', 'en other', 'en change 1 0'])
    case(made + ['en gone shape', 'en room 3 1'])
    for room in (0, 1, NONE & 0xFFFF):   # its actor found by its number, in a room or in none, where Link is in another
        case(['lvtable 4', 'lvstage 6 2'] + made + ['en there %x' % room, 'en room 1 ff'])
    # What only sets its fields
    case(made + ['en does near %s %x' % (f(v), i) for i, v in enumerate((0, 1.5, -0.25, 1e30, float('nan')))] + ['en does faces', 'en does faces'] +
         ['en does wall ' + f(v) for v in (0.75, -1, 0)] +
         ['en does %s %x %x %x' % (w, *v) for w in ('flash', 'times') for v in ((0, 0, 0), (1, 2, 3), (0x100, 0x1FF, 0xFFFFFFFF), (0, 7, 0), (7, 0, 7))] +
         ['en does color 1020304', 'en does 798 ' + f(0.3), 'en does cc0', 'en does cc1', 'en does 657', 'en does blend 5', 'en does blend 1ff', 'en does life 3', 'en does life ffff'])
    # What only sets its reactions' fields, or answers a number; their state None; and a blow made as new
    signs = (0, 1, 0xFF, 0x12345, 0xFFFFFFFF, 0x80000000)
    case(quiet + ['en reacts 1e2 %x' % v for v in signs] + ['en reacts 18c %x %x' % (v, w) for v in (0, 0x12345) for w in signs] +
         ['en reacts 2a4 %x %x' % (v, w) for v in signs for w in signs] + ['en reacts 1f4 %x %x %x' % (v, 1 << i, i) for i, v in enumerate(signs)] +
         ['en reacts 158 %x %x' % (v, 1 << i) for i, v in enumerate(signs)] + ['en reacts 159 %x' % v for v in signs] + ['en reacts share', 'en reacts two'])
    case(quiet + ['en none %s %x' % (w, v) for v in (0, 0x80, 0x3001, 0xFFFFFFFF) for w in 'se'] + ['en blow'])
    case(quiet + ['en none r 0'], 'notported@2ab3e0')
    # The ground under it
    looks = [(bits, water, lava, how) for bits in (0, 0x80, 0xFFFFFF7F) for water, lava in ((0, 0), (0, 1), (1, 1)) for how in range(8)]
    for met in (False, True):
        ops = ['lvloose 6', 'lvput 0 ' + f(*[0] * 3, 500, *[0] * 11), 'lvupdate 0 1', 'lvcol 0 0 9 1 0 1'] if met else []
        case(made + ops + ['en ground 0 1 80 1 1 1 2 3', 'en ground 1 1 80 1 1 1 2 3'] +
             ['en ground 2 %x %x %x %x %x %x %x' % (how, bits, water, lava, 1 + how, 9 + how, 1 + how % 4) for bits, water, lava, how in (looks if met else looks[:8])])
    # What was known of the ground, and none is met
    case(made + ['en set 38c 4 1010100', 'en set 390 4 4030201', 'en set 394 1 5', 'en set 398 4 80', 'en set 39c 4 7', 'en ground 2 0 0 0 0 5 6 7'])
    # As small as it can be made: how far the ball goes against how big it is
    case(made + ops + [o for k in range(16) for o in ('en big ' + f(*[0.5 ** k] * 3), 'en ground 2 0 0 0 0 5 6 7')])
    for m23 in (0, 1, 2):
        case(['lvprof 22c %x 0 7 - - - -' % m23] + made + ['en ground 2 0 0 0 0 5 6 7'])
    case(made + ['en set 2d0 4 0', 'en ground 2 0 0 0 0 5 6 7'])
    case(['lvprof 22c 0 0 7 - - - -'] + made + ['en set 34c 4 0', 'en ground 2 0 0 0 0 5 6 7'])
    case(made + ['en size'] + ['en big ' + f(*v) for v in ()] +
         [o for v in ((1, 2, 3), (3, 2, 1), (1, 3, 2), (2, 1, 3), (2, 2, 2), (3, 1, 3), (1, 3, 3), (float('nan'), 1, 2), (1, float('nan'), 2), (1, 2, float('nan')))
          for o in ('en big ' + f(*v), 'en size')])
    case(['en colors 01020304 05060708'] + made + ['en color %x' % i for i in (0, 1, 2, 0)] + ['en slot %x %x 7' % (o, a) for o in range(0x50, 0x78, 4) for a in (0, 1, 5)])
    # What a kind may give it
    for flags in range(8):
        case([spec(flags, 0, (0, 0, 0, NONE, NONE), how=0)] + made + ['en setup x', 'en drop'])
    for shapes in ((0, 1, 2, 3, 1), (1, 1, 1, 1, 1), (0, 0, 1, NONE, NONE), (0, 1, 0, NONE, 0), (NONE, NONE, NONE, NONE, NONE), (NONE, 0, 0, 0, NONE),
                   (0, NONE, 0, NONE, NONE), (4, 5, 0x7F, 6, 7), (0, 0, 0, -2, -128)):
        case(['lvprof 22c 0 0 7 6,%s 7,%s 8,%s 6,%s' % tuple(','.join(f(*v).split()) for v in ((2, 1, 1), (1, 2, 3), (3, 2, 1), (1, 4, 1))),
              spec(0, 0, shapes)] + made + ['en setup x', 'en drop'])
    case([spec(0, 0, MODELS)] + made)
    for model in ('Medium', 'medium_enemy', 0x7F):   # none there
        case([spec(0, model, MODELS)] + made, 'fault@53340c')
    case([spec(1, 0, (3, 0, 0, NONE, NONE)), 'lvprof 22c 0 0 7 - - - 9,' + ','.join(f(1, 1, 1).split())] + made)
    for file, model, at in ((0x20, 0, 0x14DF38), (5, 0, 0x14DF38), (5, 'Medium', 0x5330CC)):
        case([spec(0, model, MODELS, file=file)] + made, 'fault@%x' % at)
    case([record(actor=None), spec(2, 0, MODELS)] + made, 'fault@150fa0')
    # Nothing there
    case(['en gone world'] + made, 'fault@4ed084')
    case(made + ['en gone world', 'en setup x'], 'fault@4f50f8')
    case(['en gone pitch'] + made + ['en setup x'], 'fault@4f50a8')
    case(['en gone map'] + made, 'fault@4a8cd0')
    case(made + ['en gone target', 'en start 0 1'], 'fault@14eba8')
    # Room for it and for fewer and fewer of what it is made with
    for flags in (7, 5):
        for room in (0x8B0, 0x8BC, 0x930, 0x94C, 0x9A4, 0xC78, 0x1740):
            case([spec(flags, 0, MODELS), 'en left %x' % room] + made + ['en drop'])
    # Its reactions there, and no room for their states' functions, for the ends of those, or for their names
    for room, at in ((0xE98, 0x2B2838), (0xFB0, 0x2B287C), (0x146C, 0x10BEE4)):
        case([spec(7, 0, MODELS), 'en left %x' % room] + made, 'fault@%x' % at)
    case([spec(2, 0, MODELS), 'lvprof 22c 0 0 7 - - - -', 'en left 1740'] + made, 'fault@566aa8')
    case(['en filled'])
    return out


@test('enemy_made_kinds', sources=startup_run.SOURCES + ME)
def enemy_made_kinds(c):
    startup_run.run(c, 'enemy_made_kinds', kind_cases(), functions=[], start=place())


@test('enemy_made_ways', sources=startup_run.SOURCES + ME)
def enemy_made_ways(c):
    startup_run.run(c, 'enemy_made_ways', way_cases(), functions=FUNCTIONS, dead=dead(), start=medium())
