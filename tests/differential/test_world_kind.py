"""A kind of place made ready and dropped (src/game/common/world_kind.cpp; docs/world-frame.md, "A kind made ready" and "A kind
dropped"), against the original in Unicorn, on everything the start-up and the title's scene have made: every kind the player's copy
has a course for, one after another as the game goes from one to the next (its task killed with the stage's, then made anew), then
made-up states for what the player's files and the game's own order never do. After each step the world, the kind's course, its
messages, the actors' heaps, the effects, the save and Link's part are compared, with every block of the scene's heap and of the
resource root's (tests/objects/world_kind_read.py). What has no port is answered on both sides, and stopped at in cases of its own."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import byaml_file  # noqa: E402
import startup_run  # noqa: E402
import world_kind_read  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_kind_ready import NO_COURSE, course  # noqa: E402
from test_scene_change import ANSWERED, GOES, LEAVING, _BEHIND  # noqa: E402
from test_startup import _w  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_world_kind.py', 'test_scene_change.py', 'test_startup.py', 'test_game_ui_setup.py', 'test_actor_life.py',
                                          'test_kind_ready.py')] + ['tests/objects/byaml_file.py']
START = LEAVING + ANSWERED + GOES + ['rzframe'] + _BEHIND + ['rtitle put kind 0', 'rtitle take', 'wk on']
KINDS = [k for k in range(0x40) if k not in NO_COURSE]
FUNCTIONS = [(0x004EECD4, 716), (0x004EE5AC, 284), (0x003AE7C4, 48), (0x001E256C, 172), (0x001DB518, 44), (0x00255070, 176), (0x004C4364, 124),
             (0x0052FD7C, 80), (0x004C4870, 20), (0x004AB5F8, 176), (0x0014B0D0, 120), (0x001E0C38, 36), (0x0014B0C0, 16), (0x0014B08C, 52),
             (0x00688770, 56), (0x001BC07C, 320), (0x001BAAF4, 412), (0x006880E4, 124), (0x00688160, 124), (0x002E3494, 372), (0x002E2F20, 88),
             (0x004AF000, 376), (0x004ADFE4, 252), (0x004ADDA8, 308), (0x0050D454, 40), (0x002CB12C, 48), (0x002CB0C0, 80), (0x002CB15C, 72),
             (0x0049D4A0, 8), (0x004CD4D0, 4)]
NO_ROOM = (0x06, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x21, 0x22, 0x23, 0x3E, 0x3F)   # no row in Mapdata.byaml
NO_WORDS = (0x20, 0x24, 0x25, 0x29, 0x2C, 0x31, 0x32, 0x34, 0x35, 0x37, 0x39, 0x3D)   # messages named, and no archive to hold them
TABLE = 'the kinds that get here are 0 to 5 and 16 to 1A, and the function\'s own table sends the odd worlds past these'
RANGE = 'the kinds that get here are below 1B: the function has just asked'
CALL = 'the call made for each entry is the function\'s own constant (0x006F7BFC, 0x006F7BF0): it has an object, and is not virtual'
ADDRESS = 'the address of a member: never 0'
WORDS = 'words between the code, not code'


def words(a, b):
    return tuple((at, 'run') for at in range(a, b, 4))


DEAD = (_w(TABLE, (0x001BC15C, 'held'), (0x001BC174, 'held'), (0x001BC178, 'failed'), (0x001BC184, 'failed'), (0x001BC188, 'held'),
           (0x001BC190, 'failed'), (0x001BC194, 'held'), (0x001BC17C, 'run'))
        + _w(RANGE, (0x001BC0DC, 'failed'), (0x001BC0E0, 'run'))
        + _w(CALL, (0x001BAB58, 'held'), (0x001BAB64, 'failed'), *words(0x001BAB68, 0x001BAB80), (0x001BAB94, 'failed'), (0x001BAB98, 'failed'),
             *words(0x001BAB9C, 0x001BABA8), (0x00688108, 'held'), (0x00688114, 'failed'), *words(0x00688118, 0x0068812C),
             (0x00688138, 'failed'), *words(0x0068813C, 0x00688144), (0x00688184, 'held'), (0x00688190, 'failed'),
             *words(0x00688194, 0x006881A8), (0x006881B4, 'failed'), *words(0x006881B8, 0x006881C0), (0x004ADE00, 'held'),
             (0x004ADE0C, 'failed'), *words(0x004ADE10, 0x004ADE28), (0x004ADE3C, 'failed'), (0x004ADE40, 'failed'),
             *words(0x004ADE44, 0x004ADE50))
        + _w(ADDRESS, (0x001E25B0, 'held'), (0x00255104, 'held'))
        + _w(WORDS, *words(0x004EEF60, 0x004EEF7C), *words(0x002E35E0, 0x002E35F8), *words(0x004AE0CC, 0x004AE0DC), *words(0x001BC0E4, 0x001BC150)))


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, START + ops, stop))

    # Every kind with a course, one after another; every second one dropped by hand first, so its task's end finds nothing
    for i in range(0, len(KINDS), 6):
        ops = ['seng 0', 'wk state 0']
        for j, k in enumerate(KINDS[i:i + 6]):
            ops += ['wk go %x 1' % k] + (['wk drop'] if j % 2 else [])
        case(ops + ['wk go %x 2' % KINDS[i], 'wk exit'])

    P = ['seng 0', 'wk drop']   # nothing made ready before it but the title's kind
    make = lambda k, n=1: ['wk next %x %x' % (k & 0xFFFFFFFF, n), 'wk make']
    TOY = course(0x2F, X=1)   # a kind with a room, but no archive and, but for this, no course ("TestOkane")

    # Where the room comes from: the one asked of the engine, the title's, the scene's other one, and none, so the last one stays
    D = ['wk drop']
    case([TOY, course(0x30, X=1)] + P + ['wk asked 2f 2 3 4', 'wk make'] + D + ['seng 2', 'rtitle put at 2f 5', 'wk make'] + D + ['wk asked 30 1 2 3', 'wk make'] + D +
         ['seng 3', 'wk bc 2f 7', 'wk make'] + D + ['seng 0', 'wk next ff 9', 'wk make'] + D)
    # The demos' effects, asked for twice, dropped twice, and one kind after them
    case([TOY, course(0x26, X=1)] + P + make(8) + ['wk effects 8', 'wk effects 26', 'wk effects 9', 'wk drop', 'wk drop'] + make(0x2F))
    case(P + make(8) + ['wk drop', 'wk effects 8'])   # read anew: its archive is still there
    case([course(0x26, X=1), 'seng 0', 'wk go 8 1', 'wk go 26 1'], 'fault@2e35c8')   # the developers' demos: no file of effects
    # Every other kind there is a name for: some have no room, some ask for messages the copy doesn't have
    for k in NO_ROOM + NO_WORDS:
        case([course(k, X=k), 'seng 0', 'wk go %x 0' % k], 'fault@6898b0' if k in NO_ROOM else 'fault@4af358')
    others = [k for k in NO_COURSE if k not in NO_ROOM + NO_WORDS + (0x26,)]
    case([course(k, X=k) for k in others] + ['seng 0'] + ['wk go %x 0' % k for k in others])
    # What Link holds, kept by the kind left or not; and with no world
    case([TOY, course(0x30, X=1)] + P + make(0x2F) + ['wk hold 1 5 3', 'wk drop'] + make(0x30) + ['wk hold 1 7 ff', 'wk drop', 'wk hold 0 9 2', 'wk drop', 'wk hold 1 20 0', 'wk room ff', 'wk drop',
                                                                                 'wk hold 1 30 1', 'wk gone world', 'wk link'])
    # The kind's flags kept in the save: of the fields and not, of none, and not while the save says so
    case([TOY] + P + ['wk state 0'] + make(0) + ['wk drop'] + [o for k in (1, 0, 2, 5, 9, 0x1F, 0x20, 0x3F, 0xFF) for o in ('wk room %x' % k, 'wk drop')] + ['wk state 1', 'wk room 3', 'wk drop'])
    # What waits is over, the actors told to go but for those that are going
    case([TOY] + P + make(0x2F) + ['wk told 0 1', 'wk drop'] + make(0x2F) + ['wk told 1 0', 'wk drop'])
    case([TOY] + P + make(0x2F) + ['wk wait 5 3', 'wk wait 1 1 end', 'wk wait 7 0', 'wk drop'] + make(0x2F) + ['wk drop'])
    # A message open as the kind goes with its heap
    case([TOY, 'seng 0', 'wk go 2f 1', 'wk open', 'wk go 2f 1', 'wk closed', 'wk go 2f 1'])
    # The loading thread at work: waited for; and the wait by itself
    case([TOY] + P + make(0x2F) + ['wk busy', 'wk drop', 'wk sleep fa0 1', 'wk sleep 1 0', 'wk sleep 0 1'])
    # A list of the map's with no flags, and the kind's texts with none in them
    case([TOY] + P + make(0) + ['wk gone flags', 'wk gone texts', 'wk drop'])
    # The task's slots by hand, and the stage's task
    case([TOY] + P + make(0x2F) + ['wk enter', 'wk exit', 'wk stage', 'wk full t 40', 'wk stage'])
    # Each of what is not ported, stopped at
    for n, at in enumerate((0x005183A4, 0x0051A350, 0x004EA08C, 0x00518CCC, 0x004E985C)):
        case([TOY, 'seng 0', 'wk drop', 'wk left %x' % (3 + n), 'wk go 2f 1'], 'notported@%x' % at)
    for n, at in enumerate((0x004C45C4, 0x004E977C, 0x00518D08)):
        case([TOY] + P + ['wk left %x' % n, 'wk drop'], 'notported@%x' % at)
    case([TOY] + P + ['wk hold 1 5 3', 'wk left 0', 'wk drop'], 'notported@2d455c')
    # The files a kind's messages come in: a list with things that are no names, one that isn't there, and none
    flow = byaml_file.build({'Load': {'TestOkane': ['Boot', 5, 'NotThere']}, 'Table': {'Entry': [], 'File': []}}).hex()
    none = byaml_file.build({'Load': {'TestOkane': []}, 'Table': {'Entry': [], 'File': []}}).hex()
    case([TOY] + P + ['wk flow ' + flow] + make(0x2F) + ['wk drop', 'wk flow ' + none] + make(0x2F) + ['wk drop'])
    # The effects with one heap for all
    case(P + ['wk count 1'] + make(8) + ['wk drop'])
    # No room for what is made
    case([TOY] + P + ['wk full r 70000'] + make(0x18))
    for n in (0x40, 0x2F0, 0x400):
        case([TOY] + P + ['wk full t %x' % n] + make(0x2F), 'fault@%x' % (0x2CB0F8 if n == 0x2F0 else 0x4AE08C))
    for n in (0x4B4, 0x4E4):   # the messages' heap made, with no room in it, and with a little
        case([TOY] + P + ['wk flow ' + none, 'wk full t %x' % n] + make(0x2F), 'fault@2cb0f8')
    case([TOY] + P + ['wk full t 800'] + make(0x2F))
    # Something it needs is not there
    for name, at in (('engine', 0x004EED24), ('map', 0x00582278), ('root', 0x001E0750), ('assets', 0x0027231C), ('actors', 0x004C4764),
                     ('camera', 0x004ED3B0), ('messages', 0x004AF00C), ('render', 0x004EEF3C), ('effects', 0x002E34A0)):
        case([TOY] + P + ['wk next 2f 1', 'wk gone ' + name, 'wk make'], 'fault@%x' % at)
    case([TOY] + P + ['wk next 9 1', 'wk gone root', 'wk make'], 'fault@4eede0')
    for name, at in (('assets', 0x0027136C), ('waits', 0x004EE5D4), ('links', 0x001DB518), ('player', 0x002550B0), ('p614', 0x001DB53C), ('actors', 0x0052FD88), ('map', 0x004AB608),
                     ('messages', 0x004ADDB4), ('engine', 0x004EE66C), ('effects', 0x002E2F28), ('system', 0x001104A8), ('heaps', 0x002E2F40),
                     ('kind', 0x001BAB04), ('save', 0x001BC090), ('current', 0x001BC098)):
        case([TOY] + P + make(0x2F) + ['wk gone ' + name, 'wk drop'], 'fault@%x' % at)
    case(P + ['wk gone render', 'wk exit'], 'fault@14b0b0')
    case(P + ['wk room 0', 'wk gone player', 'wk drop'], 'fault@255094')   # one of the kinds that have their two bytes
    case(P + ['wk gone world', 'wk exit'], 'fault@4ee5b8')
    case(P + ['wk gone world', 'wk prepare'], 'fault@4eece8')
    case(P + ['wk gone busy', 'wk prepare'], 'fault@2df3e8')
    case(P + ['wk gone root', 'wk prepare'], 'fault@1e0f10')
    case(P + ['wk gone sleepers', 'wk sleep 1 1'], 'fault@10c0cc')
    case(['seng 0', 'wk go 2f 1'], 'fault@1baf58')
    case(P + ['seng 2', 'wk gone scene', 'wk make'], 'fault@4eed40')
    case(P + ['seng 3', 'wk gone scene', 'wk make'], 'fault@4eed58')
    case(P + ['wk gone root', 'wk effects 8'], 'fault@1e206c')
    for name, at in (('system', 0x002E34D8), ('heaps', 0x002E35AC)):
        case(P + ['wk gone ' + name, 'wk next 8 1', 'wk make'], 'fault@%x' % at)
    case(P + ['wk state 0', 'wk room 80', 'wk drop'], 'ours@1bc0c4')
    case(P + make(0x40), 'fault@1001a6')
    return out


@test('world_kind', sources=startup_run.SOURCES + ME)
def world_kind(c):
    startup_run.run(c, 'world_kind', cases(), functions=FUNCTIONS, dead=DEAD, start=START)
