"""Link's models as a stage is made ready (src/game/player/link_models.cpp, flat_link.cpp; docs/link-models.md, "When each is read"),
against the original in Unicorn, on a Link made whole from the player's files: his items' models read again or not for every level of
what he wears, the bodies his painting's picture is taken of, the stage's own motions given to both of his; then each of the functions
by itself, and what is not there."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_made import DRAWN, FILES, ME as MADE_ME, NORMAL, WORLD, start  # noqa: E402

ME = ['tests/differential/test_link_arrives.py'] + MADE_ME
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5', 'lm scene'] + WORLD + ['lk make']
PICTURED = ['lar read ff', 'lar flat 1']   # his painting shown its picture, and no body read
CLOTHES = 0x1F   # the item his painting's bodies go by
ITEMS = (4, 3, 6, 0xB, 8, 7, 9, 0xA, 0xC, 0xD)   # those with models of their own (test_link_models.py)
FILE = 'World/PlayerItem/FlatLinkLv%d.bch'


def stage(level, kind=0, number=1):
    """A stage come to, his clothes that good."""
    return ['lar level %x %x' % (CLOTHES, level), 'lar room %x %x' % (kind, number), 'lar make']


def arrivals():
    out = []

    def case(*ops, stop=None):
        out.append((NORMAL, READY + list(ops), stop))
    # From stage to stage, nothing changed in between, then better clothes, then worse ones, then an item of another kind
    for levels in ((0, 0, 1), (2, 3, 3), (3, 4, 4), (4, 2, 2), (5, 5)):
        case(*(op for v in levels for op in stage(v)))
    case(*stage(2), 'lar level b 2', 'lar make', 'lar make')
    # The kinds of place with bodies of the next clothes, and out of them again
    for kind in (0xE, 0x14):
        case(*stage(2, kind), *stage(3, kind), *stage(4, kind))
    case(*stage(3, 0xE), 'lar room 0 1', 'lar make', 'lar room 14 0', 'lar make')
    # A stage with motions of its own, one without and one with others; his things' sets are let go of, and made-up bodies too
    case(*stage(2), 'lh on', *stage(3))
    case(*stage(2, 1, 0x25))
    case(*stage(2), 'lar room 2 0', 'lar make')
    # The body he has as they are read
    case('lar has 0', *stage(3))
    return out


def alone():
    out = []

    def case(*ops, stop=None):
        out.append((NORMAL, READY + list(ops), stop))
    # The bodies, for each level there is a file of, in a heap given or not; below 0 nothing is read
    case('lar flat 0', *PICTURED, 'lar body 0 1', 'lar body ffffffff 1', 'lar body ffffff80 0', 'lar body 1 0', 'lar body 2 1', 'lar body 3 1')
    case(*PICTURED, 'lar has 2', 'lar body 0 1', 'lar has 3', 'lar body 1 1')
    case(*PICTURED, 'lar gone bow', 'lar body 0 1')
    case('lar gone shown', 'lar body 1 1', 'lar room e 0', 'lar stage')
    case('lar body 1 1', 'lar body 1 1', stop='fault@2ff7d8')
    case(*PICTURED, 'lar body 0 1', 'lar gone shown', 'lar body 0 1', stop='fault@2ff7d8')
    # The level his items' models were read for, and no heap of theirs
    for v in (0, 1, 2, 0xFF):
        case('lar read %x' % v, 'lar flat 1', 'lar flat 0')
    case('lar read 1', 'lar heap', 'lar flat 1')
    # The stage's own bodies, by the level of the others
    case(*PICTURED, *(op for level in (0, 1, 2, 0xFFFFFFFF) for kind in (0xE, 0x14, 0xD, 0) for op in ('lar body %x 1' % level, 'lar room %x 0' % kind, 'lar stage')))
    # The motions, each of his two
    case('lar motions 1', 'lar motions 0', 'lm stage', 'lar motions 0', 'lar motions 1')
    # What the picture is taken of
    case('lar view 2 +1 +2 +3 +1 -1 -5 -2', 'lar view 2 *1 *2 *1 *3 -3 c -1', 'lar view 0 +1 *2 -2 -1', 'lar view 5 +1 +2 +3 +4 +5 -3 -1 -5 -2 -4',
         'lar view 3 +1 *2 -2 +3 -1 c +4', 'lar view 4 +7 +8 +9 -8 -9 -7 +1', 'lar places 4 40')
    case('lar view 5 +1 +2 +3 +4 +5 -9 -5 -4 -1')   # found past the first two looked at, or not at all
    # No room for one of the three animators of either body
    for room in (0x6B0D8, 0x6B458, 0x6B858, 0x6DBD8, 0x6DF58, 0x6FDD8):
        case(*PICTURED, 'lk room %x' % room, 'lar body 0 1', stop='fault@16a2a8')
    return out


def faults():
    out = []

    def case(*ops, stop=None):
        out.append((NORMAL, READY + list(ops), stop))
    case('lar make x', stop='fault@1dcd9c')
    case('lar gone links', 'lar link', stop='fault@1dcdb4')
    case('lar gone models', 'lar make', stop='fault@1dcdb8')
    case('lar link', stop='fault@1dcdd0')
    for i in (0, 9, 0x18):
        case('lar gone slot %x' % i, 'lar make', stop='fault@1dcde0')
    case('lar gone m604', 'lar make', stop='fault@3412cc')
    case(*stage(2), 'lar gone m604', 'lar make', stop='fault@341310')
    case('lar gone flat', 'lar make', stop='fault@3412dc')
    case(*stage(2), 'lar gone flat', 'lar make', stop='fault@2d3050')
    case('lar gone picture', 'lar make', stop='fault@2ff740')
    case('lar gone root', 'lar flat 1', stop='fault@1e1ed4')
    case('lar gone links', 'lar flat 1', stop='fault@3412ec')
    case('lar gone models', 'lar flat 1', stop='fault@3412f8')
    case('lar gone painting', 'lar make', stop='fault@2d1884')
    case('lar gone address', 'lar make', stop='fault@2d188c')
    case('lar gone world', 'lar stage', stop='fault@2d3078')
    case('lar gone world', 'lar mark', stop='fault@2914c4')
    case('lar gone model', *stage(2, 1, 0x25), stop='fault@28d800')
    case('lar gone animator', *stage(2, 1, 0x25), stop='fault@16a2a8')
    case('lar gone links', 'lar motions 1', stop='fault@28d7f0')
    case('lar gone models', 'lar motions 1', stop='fault@28d7fc')
    # Files of his bodies that are not there, or hold no model; and a level past their names
    case('jfile %s none' % (FILE % 1), 'lar make', stop='fault@53340c')
    case('jfile %s none' % (FILE % 2), *stage(2, 0xE), stop='fault@53340c')
    case('lar body 4 1', stop='fault@43719c')
    case('lar gone machine', 'lar make', stop='fault@2914b4')
    for op, at in (('c', 0x2FF740), ('*1', 0x2FF754), ('+1', 0x2FF758), ('-1', 0x2FF7D8)):
        case('lar view x ' + op, stop='fault@%x' % at)
    return out


FUNCTIONS = [(0x001DCD9C, 0xA4), (0x00341290, 0x8C), (0x002FF73C, 0x10), (0x002FF74C, 0x84), (0x002FF7D0, 0xD4), (0x002D175C, 0x14C),
             (0x002D3040, 0xC4), (0x002D1C78, 0x9D0), (0x0028D7DC, 0x40), (0x002914B0, 0x64)]

TEXT = [(at, 'run') for first, last in ((0x002D1FD8, 0x002D1FE0), (0x002D2040, 0x002D2178), (0x002D251C, 0x002D2604)) for at in range(first, last + 4, 4)]


def dead():
    """What no input can make the original do, by why."""
    return [w for why in {
        'the place in the list was just compared with how many there are': [(0x002FF774, 'failed'), (0x002FF778, 'held'), (0x002FF77C, 'failed')],
        'one is looked at by itself, when they are odd': [(0x002FF81C, 'held')],
        'the place it was found at is from 0 and below how many there are': [(0x002FF854, 'failed'), (0x002FF858, 'held')],
        'there is one left': [(0x002FF880, 'failed'), (0x002FF884, 'held'), (0x002FF888, 'failed')],
        'an animation just started by 0x0016898C is at the frame 0 it was asked for, so what puts it back is not run':
            [(0x002D1FD4, 'failed'), (0x002D249C, 'held'), (0x002D24A0, 'held')],
        'and the names between the code': TEXT,
    }.values() for w in why]


@test('link_arrives', sources=startup_run.SOURCES + ME)
def link_arrives(c):
    startup_run.run(c, 'link_arrives', arrivals() + alone() + faults(), functions=FUNCTIONS, dead=dead(), start=READY)
