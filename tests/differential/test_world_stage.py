"""A stage made ready and dropped (src/game/common/world_stage.cpp; docs/world-frame.md, "A stage made ready" and "A stage dropped"),
against the original in Unicorn, on everything the start-up and the title's scene have made: a stage of every kind of place the
player's copy has a course for, in one block of memory and in two, made, entered, gone on with and dropped as its task does it; then
made-up states for what those never do. What has no port is answered on both sides, and noted with how everything these functions
write stands at that moment, so the order of what they do is compared too; and stopped at in cases of its own. After each step the
world is compared whole, with every block of the scene's heap and of the stages' resources (tests/objects/world_stage_read.py)."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
import test_boot_archive  # noqa: E402
import test_world_kind  # noqa: E402
import world_stage_read  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import _w  # noqa: E402

ME = test_world_kind.ME + ['tests/differential/' + f for f in ('test_world_stage.py', 'test_boot_archive.py')]
START = test_world_kind.START + ['ws on', 'seng 0', 'wk state 0', 'ws play 1', 'ws demo 1', 'pvlink way=1234 p24=3f800000 t328=5 t5c=3f000000 px=41000000 py=3f800000 pz=c1200000 v0=3f800000']
KINDS = test_world_kind.KINDS
ONE_ROOM = (0xB, 0x10, 0x11, 0x14, 0x15)   # and no room 1
# Every branch of these each way, in the cases of made() and of alone().
MADE = [(0x00518CCC, 56), (0x004EE8DC, 1016), (0x00518C2C, 40), (0x00518BBC, 16), (0x004C457C, 72), (0x004C45C4, 176), (0x004C5AF0, 60)]
ALONE = [(0x00518C54, 120), (0x001E18A8, 480), (0x00518BCC, 96), (0x004EFCE8, 364), (0x001E252C, 64), (0x0014AC28, 28), (0x0014A998, 28), (0x001B966C, 24),
         (0x0026110C, 76), (0x003280C4, 80), (0x004AD918, 208), (0x004C8DE8, 40), (0x004C90CC, 28)]
TWO = 'the count of the two halves and of their slots, 4 and 5 of seven: the function\'s own'
OPENED = 'the two it has just called leave the third slot the current one'
PLACE = 'a place in the list counted up to its count, then compared with the same count'
NODE = 'the node taken off the list lies in the thread, at +0x98: never the thread\'s own address there'
PROFILE = 'each kind of actor has its profile: ours keep them in the table itself'
WORDS = 'words between the code, not code'
MADE_DEAD = _w(TWO, (0x004EE9A4, 'failed')) + _w(WORDS, *test_world_kind.words(0x004EEC70, 0x004EEC98))
ALONE_DEAD = (_w(TWO, (0x001E1950, 'held'), (0x001E19B4, 'held')) + _w(OPENED, (0x001E19D0, 'held'))
              + _w(PLACE, *((at, 'failed') for at in (0x004AD99C, 0x004AD9A0, 0x004AD9A8)), (0x004AD9AC, 'held')) + _w(NODE, (0x001E2554, 'held'))
              + _w(PROFILE, (0x00261144, 'failed')) + _w(WORDS, *test_world_kind.words(0x001E1A74, 0x001E1A80)))


def case(ops, stop=None):
    return NORMAL, START + ops, stop


def stage(k, n, *before):
    return ['ws go %x %x' % (k, n), 'ws calc', *before]


def demo_files():
    """A made-up archive for the second of the developers' demos, which the player's copy has a room for and no files."""
    data = bytes.fromhex(test_boot_archive.sarc([('a', b'made up')]))
    return 'jfile Archive/TestDemo2.szs ' + test_boot_archive.yaz0(len(data), list(data))


def rooms():
    """A stage of every kind, one after another as Link goes from one to the next."""
    out = []
    for i in range(0, len(KINDS), 5):
        ops = []
        for j, k in enumerate(KINDS[i:i + 5]):
            ops += ['ws fissures %x' % (j & 1), 'ws counters 1'] + stage(k, int(k not in ONE_ROOM), 'ws dirty', *(['ws exit'] if j % 2 else []))
        out.append(case(ops + ['ws go %x 0' % KINDS[i], 'ws exit']))
    return out


def fields():
    """The fields' rooms: those walked between keep two, and the few that are not."""
    out = []
    for k in (0, 1):
        for some in ((0, 1, 0x25), (0x26, 0x27, 2) if k else (0x26, 0x2C, 2)):
            ops = stage(k, some[0])
            for n in some[1:]:
                ops += ['ws threads 2', 'ws dirty', 'ws again %x %x' % (k, n), 'ws calc']
            out.append(case(ops + ['ws exit']))
    return out


def made():
    """What a place, the story and what is there change."""
    out = []
    # the places with something of their own: the save kept, the bottom screen cleared, the shadows' planes hidden
    for k, n in ((8, 8), (4, 8), (0, 0x2A), (0x1A, 0x2A), (5, 9), (4, 9)):
        out.append(case(stage(k, n, 'ws dirty', 'ws exit')))
    out.append(case(['ws demo 0', 'ws play 0'] + stage(8, 1, 'ws exit')))
    out.append(case(['wk drop', 'wk next 2 1', 'wk make', 'ws busy 0', 'wk stage']))   # its task made, and not yet asked for anything
    # the fissures: by the save's flag, by the kind, and as the engine says
    ops = []
    for flag in (0, 1):
        for k in (0, 1, 2, 4, 5, 8, 0x26):   # 26: the developers' demos
            ops += ['ws fissures %x' % flag, 'ws again %x 1' % k]
    out.append(case([demo_files()] + stage(2, 1) + ops + ['seng 3', 'ws again 5 1', 'seng 2', 'ws again 5 1']))
    # the room gone to and the one there, each its own numbers
    out.append(case(stage(2, 1, 'ws room 5 1', 'ws next 4 2 7 9', 'ws make', 'ws next ff 3 1 2', 'ws make')))
    # actors: those not set up yet, and those living that go already or not
    who = ['ws actor 0 0', 'ws actor 0 1', 'ws actor 1 0', 'ws actor 1 1', 'ws actor 1 0', 'ws actor 1 1']
    out.append(case(stage(2, 1, *who, 'ws dirty', 'ws do marked', 'ws do actors')))
    out.append(case(stage(2, 1, *who, 'ws dirty', 'ws exit')))
    return out


def alone():
    """Each by itself, in the states the game never brings it to."""
    out = [case(stage(2, 1, 'ws do open 1', 'ws do open 0', 'ws do bottom 1', 'ws do screens 1', 'ws do bottom 0', 'ws do screens 0', 'ws do screens 1',
                      'ws do bottom 1', 'ws do screens 0', 'ws do bottom 1', 'ws do bottom 0', 'ws dirty', 'ws do shapes', 'ws do group 1', 'ws do group 0', 'ws do group 2',
                      'ws do values', 'ws room 5 1', 'ws do values', 'ws dirty', 'ws do map', 'ws room 9 1', 'ws dirty', 'ws do map', 'ws room 15 1', 'ws dirty',
                      'ws do map', 'ws room 16 1', 'ws dirty', 'ws do map', 'ws room 8 1', 'ws do map', 'ws do shared', 'ws do shared', 'ws do start 0', 'ws do stop',
                      'ws threads 3', 'ws do threads', 'ws do threads'))]
    # the resource root's slots: one past the seven is the first, and the two halves are taken in turn
    out.append(case(stage(2, 1, 'ws root 4 7', 'ws do open 0', 'ws root 0 fffffffd', 'ws do open 0')))
    # which place says whether the memory is cut: the one gone to, or the one there when there is none
    out.append(case(stage(2, 1, 'ws exit', 'ws room 0 1', 'ws next ff 1 0 0', 'rroots 1', 'ws prepare', 'rroots 2', 'ws exit', 'ws room 2 1', 'ws next 0 1 0 0',
                          'ws prepare', 'ws exit', 'ws room 0 1', 'ws next 2 1 0 0', 'ws prepare')))
    # what counts down is over, and a dungeon's flags are cleared, whichever lists of them there are
    out.append(case(stage(9, 1, 'wk wait 5 3', 'wk wait 1 1 end', 'wk wait 7 0', 'ws dirty', 'ws do map', 'ws dirty', 'ws empty', 'ws do map', 'ws dirty', 'ws exit',
                          'ws dirty', 'ws lists 0', 'ws do map')))
    # no memory left for what its actors share; then dropped with no StreetPass's part and no cutscene
    out.append(case(stage(2, 1, 'ws full 0', 'ws do shared', 'ws play 0', 'ws demo 0', 'ws exit')))
    out.append(case(stage(2, 1, 'ws counters 1', 'ws do stop', 'ws counters 0', 'ws do stop')))
    out.append(case(stage(2, 1, 'ws do start 1', 'ws counters 1', 'ws do start 0', 'ws do start 1', 'ws do stop')))
    out.append(case(stage(2, 1, 'ws rows 2 1', 'ws make'), 'fault@3280f4'))   # a room without its camera
    return out


def stops():
    """A stage made: each part that has no port is stopped at, and where the original faults ours stops with the same address."""
    out = []
    first = stage(2, 1)
    for n, at in ((0, 0x001DCD9C), (1, 0x004C65B8), (4, 0x004C6838), (5, 0x004B1A6C), (6, 0x004B0A0C), (7, 0x00519594), (8, 0x004C40E8)):
        out.append(case(first + ['ws next 8 8 0 0', 'ws left %x' % n, 'ws make'], 'notported@%x' % at))
    # the place itself, its loader the real one: this world's memory has no room for a stage object
    out.append(case(first + ['sm on', 'sm real', 'ws left 2', 'ws make'], 'fault@10b3b4'))
    # a stage made with something it needs gone
    for where, name, at in ((2, 'map', 0x00582278), (2, 'events', 0x00584BB0), (2, 'engine', 0x004EEA54), (2, 'root', 0x001E0750), (2, 'assets', 0x00271724),
                            (2, 'actors', 0x004C45BC), (2, 'areas', 0x00394794), (2, 'values', 0x003280DC), (2, 'camera', 0x004ED2FC), (2, 'pitch', 0x004CCFF4),
                            (2, 'links70', 0x004C8DF0)):
        out.append(case(first + ['ws next %x 1 0 0' % where, 'ws gone ' + name, 'ws make'], 'fault@%x' % at))
    out.append(case(first + ['ws next 0 2a 0 0', 'ws gone renderer', 'ws make'], 'fault@4eec0c'))
    out.append(case(first + ['ws next 5 9 0 0', 'ws gone shapes', 'ws make'], 'fault@4eec38'))
    out.append(case(first + ['ws gone map', 'ws make'], 'fault@582278'))
    out.append(case(first + ['ws next 6 1 0 0', 'ws make'], 'fault@4eeaac'))
    out.append(case(first + ['ws make none'], 'fault@4ee9e8'))
    out.append(case(stage(0, 1) + ['ws make none'], 'fault@4ee950'))
    out.append(case(first + ['ws room 40 1', 'ws past', 'ws do values'], 'ours@3280dc'))
    out.append(case(first + ['ws gone world', 'ws do values'], 'fault@3280cc'))
    out.append(case(first + ['ws gone pool', 'ws do start 0', 'ws do start 1'], 'fault@4c8e00'))
    # the task's own
    for slot, name, at in (('prepare', 'busy', 0x002DF3E8), ('prepare', 'world', 0x00518C78), ('prepare', 'root', 0x001E0F10), ('calc', 'busy', 0x002DF5C4),
                           ('enter', 'engine', 0x0014A990), ('again 2 1', 'busy', 0x002DF3E8)):
        out.append(case(first + ['ws gone ' + name, 'ws ' + slot], 'fault@%x' % at))
    out.append(case(first + ['ws full 0', 'ws root 4 2', 'ws root 8 0', 'ws do open 1'], 'fault@1e1928'))
    out.append(case(first + ['ws gone framework', 'ws do screens 1'], 'fault@14a9a0'))
    return out


def stops_gone():
    """The same of a stage dropped."""
    out = []
    first = stage(2, 1)
    for n, at in ((0, 0x004C77C8), (2, 0x0051C900), (3, 0x00122DC0), (4, 0x0025D4F4)):
        out.append(case(first + ['ws threads 1', 'ws left %x' % n, 'ws exit'], 'notported@%x' % at))
    for name, at in (('render', 0x00518BE4), ('world', 0x004EFCFC), ('shapes', 0x001B9674), ('links70', 0x004C90D0), ('pool', 0x004C90D8), ('assets', 0x002738E4),
                     ('waits', 0x004EFD34), ('actors', 0x0052FD88), ('map', 0x004AD92C), ('events', 0x004CD4E0), ('effects', 0x003F7D70), ('system', 0x001104A8),
                     ('renderer', 0x004EFE00), ('engine', 0x0014AC28), ('framework', 0x0014AC30), ('sleepers', 0x0049F68C)):
        out.append(case(first + ['ws gone ' + name, 'ws exit'], 'fault@%x' % at))
    for name, at in (('list', 0x004AD980), ('flags', 0x004AD9B4)):
        out.append(case(stage(9, 1) + ['ws gone ' + name, 'ws exit'], 'fault@%x' % at))
    out.append(case(first + ['ws gone world', 'ws do map'], 'fault@4ad950'))
    return out


def _run(c, name, cases, **more):
    startup_run.run(c, name, cases, start=START, **more)


@test('world_stage', sources=startup_run.SOURCES + ME)
def world_stage(c):
    _run(c, 'world_stage', rooms(), functions=())


@test('world_stage_fields', sources=startup_run.SOURCES + ME)
def world_stage_fields(c):
    _run(c, 'world_stage_fields', fields(), functions=())


@test('world_stage_made', sources=startup_run.SOURCES + ME)
def world_stage_made(c):
    _run(c, 'world_stage_made', made(), functions=MADE, dead=MADE_DEAD)


@test('world_stage_alone', sources=startup_run.SOURCES + ME)
def world_stage_alone(c):
    _run(c, 'world_stage_alone', alone(), functions=ALONE, dead=ALONE_DEAD)


@test('world_stage_stops', sources=startup_run.SOURCES + ME)
def world_stage_stops(c):
    _run(c, 'world_stage_stops', stops(), functions=())


@test('world_stage_gone', sources=startup_run.SOURCES + ME)
def world_stage_gone(c):
    _run(c, 'world_stage_gone', stops_gone(), functions=())
