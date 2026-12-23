"""Link made and taken out (src/game/player/player.cpp, src/game/actor/actor_shadow.cpp; docs/link.md, "How he is made"), against the
original in Unicorn: his one object and every part of his in the player's files' models, compared byte by byte with the heap, what is
called in order and who then knows him; then no room for each part, what is not there, and an actor's shadow of every shape."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import NO_PROFILES  # noqa: E402
from test_link_body import DRAWN, FILES, ME as BODY, NORMAL, start  # noqa: E402

ME = ['tests/differential/test_link_made.py'] + BODY
HEAP = 'jheap c00000'
# The holder of the effects' and sounds' links, and in it the player's two files
LINKED = ['eheap 200000', 'ehold', 'emake 1 1', 'r70a']
WORLD = ['rshw', NO_PROFILES] + LINKED + [HEAP, 'lnread', 'lnaudio yes', 'lnanswer'] + [
    'lvroom 5 107', 'lvmgr 1', 'womake events', 'lvnew 0', 'lvheaps c', 'lk on']
# The lights' object, which his painting's bow takes a number from
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5'] + WORLD


# How much of the heap is left for him, 0x10 of it for the heap's own words, each just too few for one more, and where he then
# stops for good, if he does: with no shadow (0x0054D914), or nothing in it to draw (0x00151364), or
# not all that his slit image's picture needs (0x00566B9C).
ROOMS = [('him', 0x20, None), ('his sounds', 0x738, 0x54D914), ('+0x5F4', 0x764, 0x54D914), ('+0x5F8', 0x453C, 0x54D914),
         ('+0x5FC', 0x4588, 0x54D914), ('his model', 0x45D0, 0x54D914), ('+0x604', 0xDC64, 0x54D914), ('the flat Link', 0xE1B0, 0x54D914), ('+0x608', 0xFD98, 0x54D914),
         ('+0x610', 0x1037C, 0x54D914), ('his machine', 0x103AC, 0x54D914), ('its action', 0x10538, 0x566B9C), ('its events', 0x10714, 0x54D914),
         ('its third event', 0x108EC, 0x54D914), ('its last event', 0x1539C, 0x54D914), ('+0x618', 0x157CC, 0x54D914), ('+0x61C', 0x15810, 0x54D914),
         ('his shadow', 0x162DC, 0x54D914), ("the shadow's own", 0x1630C, 0x151364), ('his first slot', 0x163E0, None), ('the arrow', 0x164B0, None),
         ('his last slot', 0x168C8, None)]


def f(*values):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', v)) for v in values)


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    # Made, his effects started, stood still and taken out; then his heap has no room for another, and there is none
    case(['lk rows', 'lk make', 'lk effects', 'lk place head_jnt', 'lk place nowhere', 'lk leave', 'lk drop', 'lk make'])
    case(['lk make', 'lk gone him', 'lk leave'], 'fault@29277c')
    for what, op, at in (('links', 'make', 0x28C994), ('models', 'make', 0x28C99C), ('sound', 'make', 0x14A0E8), ('events', 'make', 0x10F1DC),
                         ('shapes', 'make', 0x2C3A6C)):
        case(['lk gone ' + what, 'lk ' + op], 'fault@%x' % at)
    for what, op, at in (('machine', 'leave', 0x28F7B0), ('action', 'leave', 0x2D55D8), ('links', 'leave', 0x518488), ('links', 'make', 0x518384),
                         ('model', 'effects', 0x28BF80), ('instance', 'effects', 0x28BFA8), ('sound', 'drop', 0x14A0E8)):
        case(['lk make', 'lk gone ' + what, 'lk ' + op], 'fault@%x' % at)
    # By himself in the heap as it is: with room for all of him, then for less and less
    case(['lk alone', 'lk alone', 'lk drop x'])
    for what, n, at in ROOMS:
        case(['lk knows', 'lk room %x' % n, 'lk alone'], at and 'fault@%x' % at)
    case(['lk room 15810', 'lk alone'], 'fault@3613fc')
    # No room for his model, and for his slit image nothing it is a picture of
    case(['lk gone links', 'lk room 46c0', 'lk alone'], 'fault@1debec')
    case(['lk gone models', 'lk room 46c0', 'lk alone'], 'fault@2d4c78')
    # The object that knows him
    case(['lk knows', 'lk knows'])
    case(['lk knows h'])
    case(['lk room 10', 'lk knows'])
    case(['lk button %x' % i for i in (0, 1, 2, 3, 0xFF)])
    # An actor's shadow of each shape, and one of its rows
    case(['lk shape %x' % i for i in range(9)] + ['lk size', 'lk list 1'], 'fault@151364')
    for i in range(8):
        case(['lk room 30', 'lk shape %x' % i])
    case(['lk shape 0', 'lk size', 'lk still', 'lk size', 'lk list 0', 'lk list 1', 'lk list 1', 'lk list 2', 'lk list 0', 'lk gone shadow', 'lk list 0'], 'fault@2c3538')
    case(['lk set 5 %x %x %x %s' % (i, shape, kind, f(1 + i, 2.5, -3, 0.25, -1.5, 7 + i))
          for i, (shape, kind) in enumerate(((0, 0), (4, 1), (7, 2), (0xFFFF, 1)))] + ['lk row 5 %x' % i for i in range(5)])
    case(['lk set 5 0 105 0 ' + f(1, 1, 1, 0, 0, 0), 'lk row 5 0'])
    case(['lk set 5 0 8 0 ' + f(1, 1, 1, 0, 0, 0), 'lk row 5 0'], 'fault@151364')
    case(['lk room 10', 'lk row 5 0'], 'fault@54d914')
    return out


FUNCTIONS = [(0x005182D0, 0xC0), (0x00518488, 8), (0x003614CC, 136), (0x003613F0, 68), (0x0028BF6C, 84), (0x00255D48, 292), (0x001E45E0, 0x30),
             (0x002D4404, 48), (0x0060456C, 44), (0x001DEA54, 2536), (0x001DF43C, 52), (0x001DBEE4, 0x60), (0x00292770, 48), (0x0015137C, 328),
             (0x0054D8B0, 180), (0x00151358, 36), (0x002C3524, 8), (0x002C352C, 120), (0x00388008, 32), (0x002978FC, 56), (0x001FE6C8, 340),
             (0x001FE4E0, 52), (0x001E6898, 84), (0x0014A0E8, 20), (0x00540AF8, 16), (0x004ECF6C, 16), (0x0028F7B0, 8), (0x006874EC, 24)]


PLACE = 'an address worked out from one that is not null, by adding less than 0x4000: never 0'
GUARD = "a type's record is made on the first ask: 0x00100174 answers not 0 then"
ACTOR = 'the maker of his kind (0x0060456C) gives an actor with a place, or nothing'
ARROW = ("the bow's slot is of the bow's class (made by 0x001DEE80 to 0x001DEEAC just before), and is there when the arrow's bigger one is: "
         'nothing is given back between')
TABLE = "the words of 0x001513BC's table"
DEAD = [(0x00518344, 'held'), (0x001DEEF8, 'held'), (0x0051837C, 'failed'), (0x001DEF18, 'held'), (0x001DEF30, 'failed'),
        (0x001DEF34, 'run'), (0x0054D8CC, 'held'), (0x001FE73C, 'failed'), (0x001FE76C, 'failed')] + [(a, 'run') for a in range(0x001513C4, 0x001513E4, 4)]
# GUARD * 2, ACTOR, ARROW * 3, PLACE * 3, TABLE


@test('link_made', sources=startup_run.SOURCES + ME)
def link_made(c):
    startup_run.run(c, 'link_made', cases(), functions=FUNCTIONS, dead=DEAD, start=READY)
