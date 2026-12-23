"""The seven events Link's state machine keeps (src/game/player/player_events.cpp; docs/link.md, "The seven events that can take
Link over") and those they are made of (src/game/common/camera_event.cpp, talk_event.cpp, src/game/message/talk.cpp), against the
original in Unicorn after main. Made as the machine makes them, in a real heap: every byte of each, of what each makes, the heaps
and the events' listeners, with each allocation failing in turn. Then what they do as far as it is ported, with the play camera's
frame between. tests/objects/link_events.py has the operations."""
import itertools
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'),):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_play_camera import INF, QUIET_NAN, STEPS, away, look as look_at, w  # noqa: E402
from test_stage_file import HEAP, NORMAL  # noqa: E402

ME = ['tests/differential/test_link_events.py', 'tests/differential/test_play_camera.py', 'tests/differential/test_camera_area.py',
      'tests/differential/test_stage_file.py', 'tests/objects/byaml_file.py']


def cases_with(ops_of):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, list(ops), stop))
    ops_of(case)
    return out


# --- made ---

BUILD_FUNCTIONS = [(0x00293454, 0xF4), (0x001B687C, 0x70), (0x001663BC, 0x94), (0x00230740, 0x94), (0x00230174, 0x3EC), (0x003A55A0, 0x2C), (0x0030CE3C, 0x1A8),
                   (0x002FCFC8, 0x98), (0x002BE9D4, 0x24), (0x00230DD0, 0x4C8), (0x002FCDA0, 0x34), (0x00502E5C, 0x114)]
BUILD_WAIVE = (
    # 0x00230740: the places on the list are an address past the object's start, never 0
    [(0x00230784, 'held')] +
    # 0x0030CE3C, 0x00502E5C: the same for the slot's own delegate
    [(0x0030CF88, 'held'), (0x00502F08, 'held'), (0x00502F10, 'held')] +
    # 0x00230174 and 0x00230DD0: seven states and four: never none, and an odd and an even number
    [(0x00230260 - 4, 'held'), (0x00230268, 'held'), (0x00230280, 'held'), (0x002302B8, 'held')] +
    [(0x00230EC4, 'held'), (0x00230EE8, 'held'), (0x00230F20, 'held'), (0x00230ED0, 'failed')] + [(a, 'run') for a in range(0x00230ED4, 0x00230EE4, 4)] +
    # 0x00230DD0: the names of its states are short, and there are four of them
    [(a, 'held') for a in (0x00230FCC, 0x0023102C + 4, 0x00231084, 0x00231100, 0x0023114C, 0x002311CC, 0x00231220)] +
    [(a, 'failed') for a in (0x00230FB0, 0x00230FBC, 0x0023102C, 0x00231034, 0x00231060, 0x0023106C, 0x002310FC, 0x00231104, 0x00231130, 0x0023113C, 0x002311C8,
                             0x002311D0, 0x00231204, 0x00231210)] +
    [(a, 'run') for a in (0x00230FB4, 0x00230FC0, 0x00231064, 0x00231070, 0x00231134, 0x00231140, 0x00231208, 0x00231214)])
MADE = ['jheap 8000', 'leready', 'leseven']
# what the seven take of the heap in turn: each event, then what it makes itself; and where the original stops without it
TALK_STATES = [(0x40, 'fault@230e9c'), (0x20, 'fault@230f04'), (8 + 4 * 0x24, 'fault@230f88')]
TAKEN = ([(0x108, None), (0xB0, None), (0x334, None)] + TALK_STATES + [(0x10C, None), (0x4000, None), (0x84, None), (0x28C, None)] +
         [(0x70, 'fault@230234'), (0x38, 'fault@230274'), (8 + 7 * 0x24, 'fault@10bee4'), (0x2F8, None)] + TALK_STATES)


def build_cases(case):
    case(MADE)
    for n in range(7):   # each of the seven has no room
        case(['jheap 8000', 'leready', 'leseven %x' % n])
    room = HEAP   # and each of all they take, in a heap with no room left but for what came before it
    for size, stop in TAKEN:
        room += 0x10 + size
        case(['jheap %x' % (room - 4), 'leready', 'leseven'], stop)
    case(['jheap %x' % ((room + 0xF) & ~0xF), 'leready', 'leseven'])
    case(['jheap 8000', 'leready', 'leevents none', 'leseven'], 'fault@10f1dc')
    case(['jheap 8000', 'leready', 'lelack engine', 'leseven'], 'fault@4cd7d0')
    for n in (1, 2, 3):   # nothing listens in the engine's state 2
        case(['jheap 8000', 'leready', 'leengine %x' % n, 'leseven'])
    case(['jheap 8000', 'leready', 'leseven', 'leseven'])   # a second machine's: its talks listen behind the first's
    for actor, rank, leaves in ((0, 0, 0), (0x1234, 0x7F, 1), (0xFFFFFFFF, 0xFF, 0xFF)):
        case(['jheap 8000', 'leready', 'lebase %x %x %x' % (actor, rank, leaves)])


@test('link_events_build', sources=startup_run.SOURCES + ME)
def link_events_build(c):
    """0x002933AC's piece that makes the seven, and each one's constructor with those under it: every byte of every block, the
    model's heap in the event of a thing got, the talks among the events' listeners; each allocation failing in turn."""
    startup_run.run(c, 'link_events_build', cases_with(build_cases), functions=BUILD_FUNCTIONS, waive=BUILD_WAIVE)


# --- run ---

RUN_FUNCTIONS = [(0x00230674, 104), (0x002306DC, 28), (0x002306F8, 72), (0x00532984, 124), (0x00166150, 56), (0x0016625C, 352), (0x001660D0, 128), (0x00166188, 84),
                 (0x002E1B68, 8), (0x00165E7C, 188), (0x00165F3C, 72), (0x00165D88, 152), (0x00584AA0, 124), (0x001B6840, 60), (0x001B681C, 36), (0x002FCD28, 44),
                 (0x002FCD54, 76), (0x002FCCB8, 112), (0x0053283C, 28), (0x002309F8, 16), (0x002BE8DC, 8), (0x0030C88C, 124), (0x0030C474, 20), (0x0030D010, 256),
                 (0x004D9D50, 12), (0x00166460, 36), (0x001B6904, 36), (0x002305D8, 48), (0x002BEA00, 28), (0x002312F4, 36), (0x00502F8C, 100), (0x002FCDDC, 4),
                 (0x0058B708, 28), (0x00230D78, 28), (0x00230D40, 52)]
RUN_WAIVE = [(0x0030D0B4, 'held'), (0x00502FC0, 'held'),   # a listener that is one is in a list
             (0x0030C8F0, 'run'), (0x0030D084, 'run')]      # after 0x00494194, which is not ported: both sides stop there
READY = STEPS + ['pvstand 0', 'leready', 'leseven', 'lebase 0 0 0']
LOOK = '%s 20000000 10000000 %s %s %s 0 0 0 0 ' % (w(25.0), w(9.0), w(3.0), w(0.5))   # then the frames, and the half after them
AT = w(1.0, 0.5, -2.0) + ' '
LISTS = ([], ['11'], ['11', '22', '33'], ['%x' % n for n in range(1, 9)])


def told(i):
    return ['leput %x start 1 over 1' % i]


def run_cases(case):
    # who goes on: the one, those on the list, and whoever the delegate says; then the list given back, by its end and by hand,
    # and taken again
    for i in (7, 0, 1, 3):
        for one, names in itertools.product((0, 0x22, 0x77), LISTS):
            ops = READY + told(i) + ['leput %x actor %x' % (i, one)] + (['lelist %x ' % i + ' '.join(names)] if names else [])
            for check in (2, 0, 1):
                ops += ['leput %x check %x' % (i, check)] + ['lecheck %x %x' % (i, n) for n in (0, 1, 0x11, 0x22, 0x33, 8, 0x77, 0x99)]
            ops += ['lestart %x' % i, 'leend %x' % i, 'lecheck %x 11' % i, 'lelist %x 44 0 55' % i, 'lecheck %x 0' % i, 'lecheck %x 55' % i, 'lewithdraw %x' % i,
                    'leput %x start 0 over 0' % i, 'lestart %x' % i, 'lelist %x 66' % i, 'leend %x' % i]
            case(ops)
    # with nobody on the list; the class all events share asks its delegate and no more
    case(READY + ['lewithdraw 7', 'leforget 7'] + [op for v in (2, 0, 1) for op in ('leput 7 check %x' % v, 'lecommon 7 0', 'lecommon 7 11')])
    case(READY + ['lestep 7', 'lepause 7', 'leresume 7', 'leforget 7', 'lepause 0', 'leresume 0', 'lestep 7'])
    # Irene goes on in the bell's
    case(READY + ['leput 5 irene 55 actor 66'] + ['lecheck 5 %x' % n for n in (0, 0x55, 0x66, 0x77)] + ['leput 5 irene 0', 'lecheck 5 0', 'lecheck 5 55'])

    # the camera sent to the place, over some frames and at once, moved; then back, and the event over once it is there
    for i, frames, move in itertools.product((0, 3), (0, 1, 4), (0, 1)):
        ops = READY + told(i) + ['lemay 1', 'leask %x ' % i + AT + LOOK + '%x' % (0x70000 | frames)]
        ops += ['leevents %x' % i] if i else []
        ops += ['leput %x movex %s movez %s' % (i, w(2.5), w(-0.75))] if move else []
        ops += ['lestart %x' % i, 'lestep %x' % i, 'pvstep', 'lestep %x' % i, 'pvstep']
        ops += ['lelook %x ' % i + w(-1.0, 0.0, 2.0) + ' ' + w(4.0, 1.5, 0.25) + ' ' + LOOK + '%x' % (frames + 1)]
        ops += ['lestep %x' % i, 'pvstep', 'lestep %x' % i, 'leput %x letgo 1' % i, 'lestep %x' % i, 'pvstep', 'leput %x tolook 1' % i, 'lestep %x' % i, 'pvstep']
        ops += ['leput %x ending 1 letgo 1 frames %x' % (i, frames)] + ['lestep %x' % i, 'pvstep'] * 7
        case(ops + ['leend %x' % i, 'pvstep', 'lestart %x' % i, 'lestep %x' % i])
    # asked for with nothing told of the camera, and refused: it runs already, none may be, there are none
    look = AT + LOOK + '5'
    for ask in ('leplain 0', 'leask 0 ' + look):
        case(READY + ['lemay 1', ask, 'lestart 0', 'lestep 0', 'pvstep', 'lewithdraw 0'])
        for refuse in (['lemay 0'], ['lemay 1', 'leevents 0'], ['leevents none'], ['lemay 1', 'lequeue 0 0']):
            case(READY + refuse + [ask])
    # let go of while another camera's event waits, in either queue, behind one that has none
    def let_go(i=0):
        return ['leput %x ending 1 letgo 1' % i, 'lestep %x' % i, 'lestep %x' % i]
    looking = READY + ['leput 0 frames 3 atstart 1', 'lestart 0', 'lestep 0', 'pvstep']
    for queue in ([], ['0 x 0'], ['0 x 1'], ['1 x 1'], ['1 x 0'], ['0 x 0', '0 x 1'], ['0 x 0', '1 x 0', '1 x 2'], ['0 3', '1 x 0'], ['0 1']):
        case(looking + ['lequeue ' + q for q in queue] + ['lewaits'] + let_go())
    case(looking + ['leevents none'] + let_go(), 'fault@584aa0')
    case(READY + ['leevents none', 'leput 0 ending 1 letgo 1', 'lestep 0'])   # nothing to let go of
    for lost in ('lelack camera', 'pvput view 0'):
        case(looking + [lost, 'leput 0 tolook 1', 'lestep 0'] + let_go() + ['leput 1 needs 1 left 4', 'lestep 1', 'leput 1 needs 0', 'lestep 1', 'leend 0'])
    for back in (0xFFFFFFFF, 0, 1, 2, 0x80000000, 0x7FFFFFFF):
        case(looking + ['pvput v10c %x' % back, 'leput 0 ending 1', 'lestep 0'])
    for at in (INF, QUIET_NAN, -0.0, 1e30):   # places at the edges
        case(READY + ['leput 0 x %s y %s z %s movex %s movez %s frames 2 atstart 1' % (w(at), w(at), w(1.0), w(1.0), w(at)), 'lestart 0', 'lestep 0'])
    # no more views fit: it goes on asking
    case(READY + ['leput 0 frames 2 atstart 1', 'lestart 0'] + [look_at(i) for i in range(4)] + ['lestep 0', 'lestep 0', away(3), 'lestep 0', 'lestep 0', 'pvstep'])
    # cut short, at each point
    for i, how, n in itertools.product((0, 3), ('lewithdraw', 'leforget', 'legone', 'leend'), range(4)):
        ops = READY + told(i) + ['lelist %x 11 22' % i, 'leput %x frames 2 tolook 1 atstart 1' % i] + ['leput %x start 0' % i, 'lestart %x' % i, 'lestep %x' % i, 'pvstep'][:n]
        case(ops + ['%s %x' % (how, i), 'pvstep'])

    # the thing got: its delegate dropped, the camera left alone, the effects of the group 8 held; with no effects it stops
    case(READY + told(3) + ['leput 3 atstart 1 ending 1 letgo 1', 'lestart 3', 'lestep 3', 'lestart 3', 'leend 3'])
    case(READY + ['lelack effects', 'lestart 3'], 'fault@2e3614')
    case(READY + ['lelack effects', 'leend 3'], 'fault@2e3614')
    # some frames
    for left, needs in itertools.product((0, 1, 3, 0xFFFF), (0, 1)):
        case(READY + told(1) + ['leput 1 left %x needs 1' % left, 'lestart 1', 'leput 1 needs %x' % needs] + ['lestep 1'] * 5 + ['leend 1'])

    # a talk left, its event gone: its views, the message open, its file, which stops; a cover gone; a change it does not wait for
    for i in (2, 5, 6):
        case(READY + ['letalk %x' % i] if i != 5 else READY)
        case(READY + ['lecover %x' % i, 'lechange %x' % i, 'letold %x' % i])
        case(READY + ['leput %x until 1' % i, 'lechange %x' % i], 'notported@556b94')
        for how in ('leleave', 'legone'):
            for shown in ([], ['lelack text'], ['letext - 0'], ['letext x 0'], ['letext %x 0' % i], ['letext %x 1' % (8 - i if i != 5 else 2)]):
                for owns in (0, 1):
                    stop = 'notported@494194' if owns and shown and shown[0].endswith(' 0') else None
                    case(READY + ['leput %x owns %x m1c 1 m20 2 m24 3' % (i, owns)] + shown + ['%s %x' % (how, i)], stop)
            ops = READY + ['leput 0 frames 1 atstart 1', 'lestart 0', 'lestep 0', 'pvstep']   # its views, one of them the camera's
            for a, b in ((1, 0), (0, 1), (0x77, 1), (1, 0x77)):
                case(ops + ['leput %x tid %x tback 2 tid2 %x tback2 0' % (i, a, b), '%s %x' % (how, i), 'pvstep'])
    case(READY + ['legone %x' % i for i in (6, 5, 4, 3, 2, 1, 0, 7)])
    case(READY + ['leevents none'] + ['legone %x' % i for i in range(8)])
    for i in range(8):   # while it runs, and while it waits
        case(READY + ['leevents %x' % i, 'legone %x' % i])
        case(READY + ['lequeue 0 %x' % i, 'lequeue 1 x 0', 'legone %x' % i])
    case(STEPS + ['pvstand 0', 'leready', 'leengine 2', 'leseven', 'legone 2', 'legone 5', 'legone 6'])   # talks that never listened
    case(READY + ['lejoin', 'legone 2'])   # who goes down listens too, once it has begun
    case(READY + ['lejoin', 'letold 0'], 'notported@502b40')
    case(MADE + ['lebase 1 2 3', 'leall'])   # the heap itself destroys them, some of them twice

    # what is not ported, by the address the original goes to
    slots = ('lestart', 'lestep', 'leend', 'lewithdraw', 'leforget', 'lepause', 'leresume')
    talk = dict(zip(slots, ('230a08', '230adc', '230958', '230aac', '2be97c', '2309c4', '230d18')))
    for i, own in ((2, {'lestart': '502dec', 'leend': '502db0'}), (6, {}),
                   (5, {'lestart': '22ff2c', 'lestep': '1661dc', 'leend': '1660b4', 'lewithdraw': '22ffa0', 'leforget': None, 'lepause': None, 'leresume': None})):
        for slot in slots:
            stop = dict(talk, **own)[slot]
            case(READY + (['leput 6 m2d4 1 m2d5 1'] if i == 6 else []) + ['%s %x' % (slot, i)], stop and 'notported@' + stop)
    # and what is done before it
    case(READY + ['leput 6 m2d4 1 m2d5 1', 'leupto 230a08 lestart 6'])
    for i in (2, 5, 6):
        case(READY + ['leput 0 frames 1 atstart 1', 'lestart 0', 'lestep 0', 'pvstep', 'leput %x owns 1 tid 1 tback 2 tid2 0' % i, 'letext %x 0' % i,
                      'leupto 494194 leleave %x' % i])
    for i in (2, 6):
        case(READY + ['lerun %x 0' % i])
        case(READY + ['lerun %x 1' % i], 'notported@2307e0')
        # the wait's frames, and the camera's way back: over once none are left
        for left in (0, 1, 3, 0xFFFFFFFF):
            case(READY + ['leput %x wait %x' % (i, left)] + ['lerun %x 2' % i] * 5)
        case(READY + [op for v in (1, 0, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000) for op in ('pvput v10c %x' % v, 'leput %x m130 0' % i, 'lerun %x 3' % i)])
        case(READY + ['lelack camera', 'lerun %x 3' % i], 'fault@230d48')
        case(READY + ['pvput view 0', 'lerun %x 3' % i], 'fault@230d4c')
    for s, (enter, run) in enumerate(((0, None), ('22fa14', '22ffe0'), ('22ff04', '22fe54'), ('22fd8c', '230050'), ('22fe74', '22fae8'), ('165e20', None),
                                      (None, None))):
        if enter != 0:
            case(READY + ['leenter 5 %x' % s], enter and 'notported@' + enter)
        case(READY + ['lerun 5 %x' % s], run and 'notported@' + run)
    case(READY + ['leexit 5 3'], 'notported@22fd5c')
    for ops, stop in (('lebranch 2 1 2', '502948'), ('lecall 2 3', '5027fc'), ('lebranch 6 1 2', '2fcf0c'), ('lecall 6 1', '2fcde0'), ('lecall 5 0', '22fa4c')):
        case(READY + [ops], 'notported@' + stop)


@test('link_events_run', sources=startup_run.SOURCES + ME)
def link_events_run(c):
    """What the seven do as far as it is ported: who goes on in each, the camera sent to a place and back, the effects held while
    a thing is got, the frames waited, a talk left and each event destroyed; and each stop at the address the original goes to."""
    startup_run.run(c, 'link_events_run', cases_with(run_cases), functions=RUN_FUNCTIONS, waive=RUN_WAIVE, start=READY)
