"""What a scene asks of Link (src/game/player/player_scene.cpp; docs/link.md, "What a scene does with him"), against the original in
Unicorn: on a Link made whole from the player's files, every byte of him, of his parts and of what is drawn of him, as he goes from
one state of kind 20 to another and as he is hidden, colored and has what he holds let go; and what is not there. The states by
themselves, every call out in order, are tests/differential/test_link_action_scene.py's."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_file  # noqa: E402
import startup_run  # noqa: E402
import test_effect_links as links  # noqa: E402
from check import test  # noqa: E402
from test_link_door import FIELD, ME as DOOR, NAN, QUIET, READY, SOUND, put, was  # noqa: E402
from test_link_shown import NORMAL, f, give  # noqa: E402

ME = ['tests/differential/test_link_scene.py', 'tests/differential/test_effect_links.py', 'tests/objects/link_file.py'] + DOOR
STATES = range(0x7E, 0x91)
MOTIONS = (0, 0x53, 0x70, 0x72, 0x73, 0x74, 0x89, 0x8F, 0x90, 0x9B, 0xAA, 0xAB, 0xAF, 1)
HEARD = SOUND + ['sid SE_S_WARP_HOLE_SAGE_IN 1234']
# The type's record is made on the first ask (0x00100174 answers not 0 then)
LET_DEAD = [(0x001DC414, 'held')]


def go(state, *params):
    return 'lz go %x' % state + ''.join(' %x' % p for p in params)


def params(state):
    return {0x7F: (0x10000,), 0x85: (0, 0x100, 5), 0x8E: (0x93,), 0x8F: (0, 0, 0, 0, 0x3FC00000, 0xBF000000, 0x40400000, 0x23456789)}.get(state, (0, 0, 5))


def collect(what):
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + [QUIET, FIELD, 'lz covers'] + ops, stop))
    what(case)
    return out


def through(case):
    # From waiting to each of them and on to waiting, with every number of his that is only kept a drawn one; and each motion
    for k in range(3):
        case(HEARD + [x for s in STATES[k::3] for x in was(0) + [go(s, *params(s)), 'lh look', go(0), 'lh look']])
    for k in range(2):
        case(HEARD + [x for m in MOTIONS[k::2] for x in was(0) + [give(held=0), go(0x7E, m, m & 1), 'lh look']])
    # From one to another of them; and left with the machine's +0xC8 set
    pairs = [(p, q) for p, q in ((0x90, 0x7E), (0x85, 0x86), (0x89, 0x8C), (0x87, 0x88), (0x90, 0x8F))]
    # (two of the colors one of his things keeps as its own are others than it shows: which of them a warp gives back)
    case(HEARD + ['lz word 0 1 11223344', 'lz word 0 2 55667788'] + [x for p, q in pairs for x in was(0) + [go(p, *params(p)), go(q, *params(q)), put(c8=p & 1), go(0), 'lh look']])


def hidden(case):   # hidden and shown again; and one of his things not there
    case([x for v in (1, 0, 1, 1, 0, 0) for x in ('lz hide %x' % v, 'lh look')])
    case(['lz gone slot 3', 'lz hide 1', 'lz hide 0'])


def colored(case):   # a color laid over him and taken off; his own colors; materials that are not there
    case([x for v in (1, 0, 0, 1, 1) for x in ('lz lit %x' % v, 'lh look')] + ['lz lit1 %x %x' % (i, v) for v in (0, 1) for i in (0, 3, 0x18)])
    case(['lz word %x %x %x' % (k, v, 0x10203040 + k + v) for k in (0, 3, 9, 0x18) for v in (0, 1, 2)] + [x for v in (1, 0, 2) for x in ('lz plain %x' % v, 'lh look')])
    case([x for n in (0, 1) for x in ('lz bare 2 %x' % n, 'lz lit1 2 1', 'lz lit1 2 0')])


def asked(case):
    case(['lz rate u', 'lz rate l', give(motion=0x9D), 'lz rate u'])
    # What he holds: there or not, of another type or gone, falling already, willing or not
    way = f(0.5, -1.0, NAN)
    case(['lz let %x %x %x %s %x %x %x' % (n, v, a, way, m, falls, had) for n in (0, 0x400001, 0x1C00005) for v in (0, 1, 2, 3) for a in (0, 1, 0x100)
          for m in (0, 1, 7) for falls, had in ((0, 0), (1, 0x80), (0xFF, 3))])
    # A stage's rails, or none
    case(['lz rails %x' % k for k in (0, 1, 2)])
    case(['lz allow'] * 2)
    # A sound of his with nobody to hear it
    case(['lz say SE_PL_INVINCIBILITY'])


def heard(case):
    for ops in (SOUND, SOUND[:-1] + ['ssnd 1 0 0']):
        case(ops + ['lz say SE_PL_INVINCIBILITY'] * 2)


def missing(case):
    for what, op, at in (('model', 'lz hide 1', 0x28C034), ('stands', 'lz hide 1', 0x2D16D0), ('model', 'lz lit 1', 0x28C78C), ('model', 'lz plain 1', 0x28C8AC),
                         ('slot 3', 'lz lit 1', 0x2D4214), ('slot 3', 'lz plain 1', 0x1DE350), ('sound', 'lz allow', 0x4EB178)):
        case(['lz gone ' + what, op], 'fault@%x' % at)
    case(['lz bare 3', 'lz lit 1'], 'fault@2d421c')
    case(['lz bare 3 2', 'lz lit1 3 1'], 'fault@2d4248')
    case(['lz say -'], 'fault@4ea104')
    case(['lz gone covers', go(0x7E), go(0)], 'fault@36748c')
    case(['lz rails 3'], 'fault@581b9c')


def heard_cases():   # his listener there
    return [(n, READY + ops[len(READY) + 1:], stop) for n, ops, stop in collect(heard)]


def _through(k):   # one of through's cases: 0 to 2 the states, 3 and 4 the motions, 5 from one state to another
    name = 'link_scene_through_%d' % k

    @test(name, sources=startup_run.SOURCES + ME)
    def one(c):
        startup_run.run(c, name, collect(through)[k:k + 1], functions=[], start=READY)


for _k in range(6):
    _through(_k)


@test('link_scene_hidden', sources=startup_run.SOURCES + ME)
def link_scene_hidden(c):
    startup_run.run(c, 'link_scene_hidden', collect(hidden), functions=[(0x001DC844, 228)], start=READY)


@test('link_scene_colored', sources=startup_run.SOURCES + ME)
def link_scene_colored(c):
    startup_run.run(c, 'link_scene_colored', collect(colored), functions=[(0x001DE2B0, 56), (0x001DE330, 64), (0x002D4210, 140)], start=READY)


@test('link_scene_asked', sources=startup_run.SOURCES + ME)
def link_scene_asked(c):
    functions = [(0x001DC3C4, 260), (0x001E48E4, 16), (0x004EA104, 20), (0x004EB178, 28), (0x0053EE20, 16), (0x00581B9C, 36), (0x00582250, 16)]
    startup_run.run(c, 'link_scene_asked', collect(asked) + heard_cases(), functions=functions, dead=LET_DEAD, start=READY)


@test('link_scene_missing', sources=startup_run.SOURCES + ME)
def link_scene_missing(c):
    startup_run.run(c, 'link_scene_missing', collect(missing), functions=[(0x001DC844, 8)], start=READY)


@test('link_scene_go', sources=startup_run.SOURCES + ME)
def link_scene_go(c):
    """0x0019C330: the effect "Go" of an actor that has effects, with that name in its file or not, and of one that has none."""
    users = [('Goer', link_file.user(links.CALLS[:2], [('Come', 0, 0), ('Go', 0, 1)])), ('Stays', link_file.user(links.CALLS[:2], [('First', 0, 1)]))]
    ready = links.MADE_UP + links.files(link_file.effects(users + links.USERS)) + ['jheap 40000', 'lnsys 1', 'lnread'] + links.AT + ['lnanswer']
    cases = [(NORMAL, ready + ['lnmake 0', 'lnstart 0 Goer 0', 'lnfloor 0', 'lnmake 1', 'lnstart 1 Stays 0', 'lnfloor 1', 'lnmake 2', 'lnfloor 2'], None)]
    startup_run.run(c, 'link_scene_go', cases, functions=[(0x0019C330, 40)], start=links.MADE_UP)
