"""The world's step and the events' queue in it (src/game/common/world_step.cpp), against the original in Unicorn after main, with
made-up events, listeners, rooms and files. tests/objects/world_step.py has the operations; what is not ported is answered on both
sides alike, with what it is given. docs/world-frame.md, "Where it stands in the frame" and "The events"."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
import world_read  # noqa: E402
import world_step  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import NO_PROFILES  # noqa: E402
from test_bch_file import MGR, DEMO, full  # noqa: E402
from test_play_camera import ROWS, SCREEN  # noqa: E402
from test_stage_file import ARCHIVES, NORMAL, bits  # noqa: E402

ME = ['tests/differential/test_world_step.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_play_camera.py',
      'tests/differential/test_camera_area.py', 'tests/differential/test_stage_file.py', 'tests/differential/test_bch_file.py']
ONE = 'jheap 20000'
QUEUE = ['run', ONE, 'womake events', 'woready 1']

EVENT_FUNCTIONS = [(0x0049F634, 84), (0x004CD4D4, 404), (0x004CD668, 60), (0x004CD960, 176), (0x004CDB2C, 192), (0x004CDBEC, 0x1F0), (0x004CDDEC, 340),
                   (0x004CE004, 4), (0x00502718, 28), (0x00502738, 28), (0x005568E8, 12)]
TAKEN = 'a node taken from a queue whose count is above 0 is there: 0x0049F634 and 0x0049F688 give none only with a count of 0'
LINK = 'Link is there: 0x005568E8 has just read through him'
RUNS = 'an event runs here: nothing since 0x004CDCC8 changes that'
FOUND = 'the actor is there (0x004CDCF8), and is not passed over: 0x0052FBA0 gives none with a +0x2D7'
EVENT_DEAD = ([(a, 'failed') for a in (0x004CD5F4, 0x004CD5F8, 0x004CD628, 0x004CD62C, 0x004CD994, 0x004CD998, 0x004CD9C8, 0x004CD9CC)] +   # TAKEN
              [(0x004CDD3C, 'held')] +                                         # LINK
              [(0x004CDD08, 'failed'), (0x004CDD0C, 'held')] +                  # RUNS
              [(0x004CDD18, 'held'), (0x004CDD24, 'held')])                     # FOUND


def event_cases():
    out = []

    def case(ops, stop=None, start=QUEUE):
        out.append((NORMAL, start + ops, stop))

    # Asked for: by rank, behind those of the same; what is turned away
    three = ['woev 0 t 0 0 5 0', 'woev 1 t 0 0 5 0', 'woev 2 t 0 0 80 0', 'woev 3 t 0 0 7f 0', 'woev 4 t 0 0 6 0']
    case(three + ['woask 0', 'womay 1', 'woask none'] + ['woask %d' % k for k in (0, 1, 2, 3, 4, 0, 2)] +
         ['wolast 0'] * 6 + ['wolast 1'])
    case(three + ['wolone 1 0', 'wolast 0', 'wolone 1 1', 'wolast 1'])
    # Over the one that runs: with +0x12 and a higher rank alone
    runs = ['woev 0 t 0 1 0 0', 'worun 0', 'womay 1']
    for m12, rank in ((1, 1), (0, 1), (1, 0), (1, 0xFF), (0, 0)):
        case(runs + ['woev 1 t 0 %x %x 0' % (m12, rank), 'woask 1', 'woask 0', 'woask 1', 'wonext', 'woevents'])
    case(runs + ['woev 1 t 0 1 1 0', 'woev 2 t 0 1 2 0', 'woev 3 t 0 1 2 0', 'woask 1', 'woask 2', 'woask 3', 'wolast 1', 'wolast 1', 'wolast 1'])
    case(runs + ['woev 1 t 0 1 1 0', 'woact 0 interrupted none', 'woask 1'], 'fault@10f1e4')

    # The next one started: those interrupted first; one that is over at once waits for the frame after
    case(['wonext', 'womay 1', 'woev 0 t 0 0 0 1', 'woask 0', 'wonext', 'wonext', 'woevents', 'woevents'])
    case(runs + ['woev 1 t 0 1 1 1', 'woev 2 t 0 0 3 0', 'woask 2', 'woask 1', 'woevents', 'woevents', 'woevents'])
    case(['womay 1', 'woev 0 t 0 0 0 0', 'woask 0', 'woact 0 start none', 'wonext'])
    case(['womay 1', 'woev 0 b 0 0 0 0', 'woask 0', 'wonext', 'worun none', 'womay 1', 'woev 1 b 0 0 0 3', 'woask 1', 'wonext', 'woleft'])
    # The base class's own: started and ended through its delegates; those that go with the stage
    case(['womay 1', 'woev 1 b 1 0 0 3', 'woask 1', 'wonext', 'woleft', 'womay 1', 'woev 0 b 1 0 0 0', 'woask 0', 'wonext', 'woleft'])

    # Withdrawn and forgotten: from either queue, waiting nowhere, running
    case(runs + ['woev 1 t 0 1 1 0', 'woev 2 t 0 0 0 0', 'woev 3 t 0 0 0 0', 'woask 1', 'woask 2', 'woask 3', 'wowithdraw none', 'wowithdraw 1', 'wowithdraw 0',
                 'wowithdraw 2', 'wowithdraw 2', 'woforget 3', 'woforget 0', 'woforget none', 'woforget 1', 'woforget 1'])
    case(runs + ['woforget 0', 'woevents'])
    # As a stage is left: each with +0x11 dropped, the one that runs too; it goes on when it stays
    for m11 in (0, 1):
        for by in ('', ' j'):
            left = runs + ['woev 0 t %d 1 0 0' % m11, 'worun 0'] + \
                ['woev %d t %d 1 %d 0' % (k, k & 1, k) for k in (1, 2, 3)] + ['woev %d t %d 0 0 0' % (k, k & 1) for k in (4, 5, 6, 7)]
            case(left + ['woask %d' % k for k in (1, 2, 3, 4, 5, 6, 7)] + ['woleft' + by, 'woleft', 'worun none', 'woleft', 'worun none', 'woleft', 'worun none',
                                                                            'woleft', 'worun none', 'woleft'])
    case(['woleft', 'womay 1', 'woev 0 t 0 0 0 0', 'woask 0', 'woact 0 start none', 'woleft'])

    # A frame: the listeners, with a handler or none; what each may do while it is told
    case(['wohear 1', 'wohear 0', 'wohear 1', 'woevents', 'womay 1', 'woev 0 t 0 0 0 0', 'woask 0', 'woevents', 'woevents'])
    case(['wohear 1', 'woev 0 t 0 0 0 0', 'woact l0 heard ask 0', 'woevents', 'woevents'])
    case(['wohear 1', 'wohear 1'] + runs + ['woact l0 heard none', 'woevents', 'woevents'])
    # What an event may do in its own step, and at its end
    case(runs + ['woev 1 t 0 1 1 0', 'woev 0 t 0 0 0 1', 'worun 0', 'woact 0 step ask 1', 'woevents', 'woevents', 'woevents'])
    case(runs + ['woev 0 t 0 0 0 1', 'worun 0', 'woact 0 step none', 'woevents'], 'fault@4cdc28')
    case(runs + ['woact 0 step none', 'woevents', 'woevents'])
    case(runs + ['woev 1 t 0 0 0 0', 'woev 0 t 0 0 0 1', 'worun 0', 'woact 0 end ask 1', 'woevents'])
    case(runs + ['woev 1 t 0 0 0 0', 'woask 1', 'woev 0 t 0 0 0 1', 'worun 0', 'woact 0 end withdraw 1', 'woevents'])
    case(runs + ['woact 0 step forget 0', 'woevents', 'woevents'])
    case(runs + ['woev 1 t 0 0 0 0', 'woask 1', 'woact 0 step drop', 'woact 1 start next', 'woevents', 'woev 0 t 1 0 0 0', 'worun 0', 'woevents'])

    # Which effects go on: whether Link has part in it
    number = 0x00C00007
    for link in ('%x 0 0 %x 1' % (number, number), '%x 0 2 %x 1' % (number, number), '%x 0 1 %x %x' % (number, number, number), '%x 0 0 %x none' % (0, number),
                 '%x 1 2 %x 1' % (number, number), '%x 0 2 %x 1' % (number, number + 1), '%x 0 2 %x none' % (number, number)):
        for answer in (0, 2):
            case(['woev 0 t 0 0 0 0', 'worun 0', 'wolink ' + link, 'woevents', 'woev 0 t 0 0 0 %d' % answer, 'worun 0', 'woevents', 'woevents'])
    case(['woev 0 t 0 0 0 0', 'worun 0', 'wolink %x 0 0 %x none' % (number, number), 'woevents'], 'fault@4cdd48')
    # What it needs is not there
    for x, at in (('fx', 0x002E3614), ('link', 0x005568E8), ('player', 0x005568EC), ('render', 0x004CDDD4), ('actors', 0x0052FBA8)):
        case(['woev 0 t 0 0 0 0', 'wolink %x 0 2 %x 1' % (number, number), 'wolack ' + x, 'woevents'] if x not in ('fx',) else ['wolack fx', 'woevents'],
             None if x != 'fx' else 'fault@%x' % at)
        if x != 'fx':
            case(['woev 0 t 0 0 0 0', 'worun 0', 'wolink %x 0 2 %x 1' % (number, number), 'wolack ' + x, 'woevents'], 'fault@%x' % at)
    # The world's own listener, which is not ported
    case([ONE, 'womake world', 'womake events', 'woready 1', 'woengine 0', 'wolisten', 'woevents'], 'notported@4ef2e4', start=ARCHIVES)

    # Anything in any order
    rng = random.Random(387)
    for _ in range(24):
        ops = ['wohear 1'] + ['woev %d t %d %d %x %d' % (k, rng.randrange(2), rng.randrange(2), rng.choice((0, 1, 2, 0xFF)), rng.randrange(4)) for k in range(6)]
        for k in range(6):
            if rng.random() < 0.4:   # nothing that forgets the one that runs in its own step: that is asked for alone above
                ops.append('woact %d %s ask %d' % (k, rng.choice(('step', 'end', 'forgotten', 'withdrawn')), rng.randrange(6)))
        for _ in range(30):
            k = rng.randrange(6)
            ops += rng.choice((['womay 1', 'woask %d' % k],) * 4 + (['woevents'],) * 3 + (['wowithdraw %d' % k], ['woforget %d' % k], ['wonext'], ['woleft']))
        case(ops)
    return out


@test('world_events', sources=startup_run.SOURCES + ME)
def world_events(c):
    startup_run.run(c, 'world_events', event_cases(), functions=EVENT_FUNCTIONS, dead=EVENT_DEAD, start=[QUEUE, ARCHIVES])


STEP_FUNCTIONS = [(0x0016EC48, 116), (0x001E0AF4, 160), (0x002771F4, 76), (0x002CB110, 8), (0x002CB118, 20), (0x004331CC, 40), (0x004AD81C, 0xF4), (0x004EFB10, 0x158)]
BELOW = 'the place is below the count: the loop\'s own condition'
STEP_DEAD = ([(a, 'failed') for a in (0x001E0B38, 0x001E0B40, 0x004AD850, 0x004AD854, 0x004AD858)] +
             [(a, 'held') for a in (0x001E0B3C, 0x004AD85C)])   # BELOW
F = {'0': '0', '-0': '80000000', '1': '3f800000', '-1': 'bf800000', '2': '40000000', '-2': 'c0000000', 'nan': '7fc00000', 'snan': 'ff800001',
     'inf': '7f800000', '-inf': 'ff800000', 'tiny': '1', '-tiny': '80000001', 'least': '800000'}


def step_cases():
    out = []

    def case(ops, stop=None, start=ARCHIVES):
        out.append((NORMAL, start + ops, stop))

    # The six objects alone, with every flag each way
    some = [ONE] + ['womake ' + x for x in ('world', 'events', 'map', 'waits', 'pitch')] + ['woready 1', 'woset 60 0', 'woset scene 0', 'woset load 0', 'woset demo 0', 'woset links 0', 'woset message 0']
    flags = ['wostep', 'woset 60 1', 'wostep', 'woset 60 0', 'woset 66 1', 'wostep', 'woset 60 80', 'wostep', 'woset 60 0', 'woset 66 0', 'wostep']
    case(some + ['woset %x %x' % (a, 0xFFFFFFFE + i) for i, a in enumerate((0x74, 0x78))] + ['woset 7c 5', 'woset 80 7fffffff', 'woset 84 0', 'woset 88 9'] + flags)
    case(some + ['woset 65 1', 'wostep', 'woset 65 0', 'woset scene 1', 'wostep', 'woset load 1', 'wostep', 'woset load 2', 'wostep', 'woset load 0', 'woset message 1', 'wostep',
                 'woset demo 1', 'wostep', 'woset links 1', 'wostep', 'woset 68 1', 'wostep', 'woset 68 100', 'wostep', 'woset 68 0', 'wostep'])
    case(some + ['jheap 1000', 'wofiles 2 3 tn 1', 'wostep', 'woset 67 1', 'wostep', 'wostep'])   # the files of the stage left, once
    # Events while the world steps
    case(some + ['woev 0 t 0 1 0 0', 'woev 1 t 0 1 1 0', 'womay 1', 'woask 0', 'wostep', 'womay 1', 'woask 1', 'wostep', 'woev 2 t 0 0 0 0', 'womay 1', 'woask 2', 'wostep',
                 'woset 60 1', 'wostep', 'woset 60 0', 'wostep'])

    # Each of what is not ported stopped at, in turn
    all_on = ['woset scene 1', 'woset 65 1', 'woset message 1', 'woset demo 1', 'woset links 1', 'woset 68 1']
    for n, at in enumerate(world_step.STOPS[:4]):
        case(some + all_on + ['wostep %x' % n], 'notported@%x' % at)
    for n, at in enumerate(world_step.STOPS[4:]):
        if at == 0x001725D0:   # the race's own step, ported
            continue
        case(some + all_on + ['woset 65 0', 'wostep %x' % (2 + n)], 'notported@%x' % at)
    case(some + ['woset 65 1', 'woset scene 1', 'wocamera', 'pvlink', 'wostep'], 'fault@4ed780')
    case(some + ['woset 65 1', 'woset scene 1', 'wocamera', 'wolack link', 'wostep'], 'fault@52e94c')
    # What it needs is not there
    for x, at in (('world', 0x004EFB18), ('engine', 0x004EFB6C), ('load', 0x004EFB70), ('events', 0x004CDBF8), ('messages', 0x002CB110), ('shown', 0x002CB118),
                  ('map', 0x004AD824), ('pitch', 0x004CD4AC)):
        case(some + ['woset 65 1', 'woset scene 1', 'wolack ' + x, 'wostep'], 'fault@%x' % at)
    case(some + ['woset load 1', 'wolack render', 'wostep'], 'fault@4efb8c')
    case(some + ['woset 67 1', 'wofiles none', 'wostep'], 'fault@1e0b08')
    case(some + ['woset scene 1', 'woset 65 0', 'wolack pitch', 'wolack map', 'wostep', 'woset 65 1', 'woset scene 0', 'wostep'])   # the stage's part alone needs them

    # The rooms, and the timers
    stage = [ONE, 'womake world', 'womake map', 'woready 1']
    case(stage + ['womap', 'woroom 0', 'womap', 'woroom 3 p 0 v 1 p 1', 'womap', 'womap', 'woroom ffffffff p 1', 'womap', 'woroom 1 v 0 p 1', 'womap'])
    case(stage + ['woroom 2 p 1 n 0', 'womap'], 'fault@16ec88')
    order = list(F)
    timers = [(a, b, end, way) for a in order for b in ('0', '1', '-1', 'tiny', 'nan', 'inf') for end in ('0', '1', '-1', 'nan', 'inf', 'tiny') for way in (0, 1)]
    ops = []
    for i in range(0, len(timers), 32):
        some_of = timers[i:i + 32]
        ops += ['wotime %x %s' % (len(some_of), ' '.join('%s %s %s %x' % (F[a], F[b], F[e], way * 0x40) for a, b, e, way in some_of)), 'womap', 'womap']
    case(stage + ops + ['wotime 0', 'womap', 'wotime 1', 'womap', 'wotime ffffffff', 'womap'])
    rng = random.Random(3870)
    one = lambda: int(bits(rng.uniform(-3, 3)), 16)
    case(stage + ['wotime 20 ' + ' '.join('%x %x %x %x' % (one(), one(), one(), rng.randrange(2)) for _ in range(32))] + ['womap'] * 12)

    # The files of the stage that was left
    for slot, m in ((5, 0), (4, 1), (0, 5), (0, 6), (0, 0xFFFFFFFE), (6, 0xFFFFFFFF), (2, 3)):
        case([ONE, 'womake world', 'woready 0', 'wofiles %x %x tntk 1' % (slot, m), 'woempty'])
    case([ONE, 'womake world', 'woready 0', 'wofiles 3 2 - 1', 'woempty'])
    case([ONE, 'womake world', 'woready 0', 'wofiles 3 2 tx 1', 'woempty'], 'fault@1e0b44')
    case([ONE, 'womake world', 'woready 0', 'wofiles 3 2 t 0', 'woempty'], 'fault@1e0b84')
    case(['wounfile 1234567 89abcdef 0 ffffffff', 'wounfile 40 80 c0 100'], start=['run'])
    case(['wounfile none'], 'fault@4331d4', start=['run'])

    # The whole world, as its scene makes it
    whole = ['bsave 8000 1', 'jsave 0', NO_PROFILES] + SCREEN + ROWS + ['jheap c40000', 'woengine 2', 'wostart %x' % len(world_read.STOPS), 'woready 0', 'woset 60 0', 'woset scene 1', 'woset load 0']
    case(whole + ['woset 65 1', 'wostep', 'wowait add 2 1', 'wotime 2 0 3f800000 3fc00000 1 0 3f800000 3fc00000 0', 'wostep', 'wostep', 'woset 65 0', 'wostep', 'woset 65 1', 'woset 66 1',
                  'wostep', 'woset 66 0', 'woset 68 1', 'wostep'])
    case(whole + ['woset 65 1', 'wolack waits', 'wostep'], 'fault@260e3c')
    case(whole + ['woset 67 1', 'wofiles 2 3 - 0', 'wostep'], 'fault@1e0b84')
    return out


@test('world_step', sources=startup_run.SOURCES + ME)
def step(c):
    startup_run.run(c, 'world_step', step_cases(), functions=STEP_FUNCTIONS, dead=STEP_DEAD, start=[ARCHIVES, ['run']])


@test('world_drop_bch', sources=startup_run.SOURCES + ME)
def drop_bch(c):
    """A .bch file let go of as its stage is (0x003FD0C0), by its class's slot +0x20."""
    startup_run.run(c, 'world_drop_bch', [(NORMAL, MGR + full(DEMO) + ['brel v', 'brel v'])], functions=[(0x003FD0C0, 8)])
