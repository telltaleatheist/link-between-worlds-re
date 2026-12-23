"""Link's drawn model made (src/game/player/player_model.cpp; docs/link-models.md, "His body"), against the original in Unicorn, from
the player's files: the object, its two instances, its eight animators, the numbers of his joints and the picture of him; then each
part's versions, each at more than one frame, and what the model asks as four of its joints are placed; then no room and nulls."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_models import FILES, ME as MODELS, NONE, NORMAL, start  # noqa: E402

ME = ['tests/differential/test_link_body.py'] + MODELS
# The render singleton, the holder of the shadows' models and the materials' uniforms, which an instance is entered in
DRAWN = ['rcfg 40', 'rsing 0', 'rhold', 'rreset 1', 'rbuf', 'rtab 3c'] + ['runi %x %x' % (k, k) for k in range(0x3C)]
READY = start() + DRAWN + FILES + ['lm on']
MADE = READY + ['lm make']


def bits(v):
    return '%x' % struct.unpack('<I', struct.pack('<f', v))[0]


def row(loops, rate, first, last):
    return 'lb row %x %s %s %s' % (loops, bits(rate), bits(first), bits(last))


NAN = float('nan')
CHEST, HEAD, HAND, SHOULDER, NECK = range(5)
ARM, HELD = (0x16, 0x17, 0x18, 0x19, 0x1E, 0x1F, 0x76), (0x1A, 0x1B, 0x1C, 0x1D, 0x2C, 0x2D)   # the motions that turn the shoulder, and the hand
FAR = 0x20000000   # at +0x128: from here on neither is turned


def call(joint, motion=0, angle=0, by_hand=0):
    return 'lb call %x %x %x %x' % (joint, motion & 0xFFFF, angle & 0xFFFFFFFF, by_hand)


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # Every part's versions, at whole frames, between them and past the last
    case(['lb make'] + ['lb version %x %s' % (p, bits(f)) for p in range(6) for f in (1, 2, 0, 3, 0.5)] + ['lb drop'])
    case(['lb make', 'lb make'])
    # The first motion's row with other numbers: where it starts, how fast it goes, and where it ends
    for r in (row(0, 0.5, 2.5, 7.0), row(1, 2.0, 0.0, 0.0), row(1, 1.0, NAN, NAN), row(0xFF, -1.0, -0.0, -0.0)):
        case([r, 'lb make'])
    # What the model asks as its joints are placed: the ways the joints stand noted
    case(['lb make'] + [call(j) for j in (HEAD, HAND, SHOULDER, NECK)] +
         [call(SHOULDER, m) for m in range(0x80) if m not in ARM] + [call(HAND, m) for m in range(0x80) if m not in HELD] +
         [call(j, m, a) for j, some in ((SHOULDER, ARM), (HAND, HELD)) for m in some for a in (FAR, 0x7FFFFFFF)] + [call(SHOULDER, -1), call(HAND, -1)])
    for m in ARM:
        case(['lb make', call(SHOULDER, m, FAR - 1)], 'notported@379108')
    for m in HELD:
        case(['lb make', call(HAND, m, -1)], 'notported@3792cc')
    case(['lb make', call(HEAD, 0, 0, 1)], 'notported@379520')
    case(['lb make', call(CHEST)], 'notported@379a28')
    # Something it needs is not there, or has no room
    for name, at in (('links', 0x28C994), ('models', 0x28C99C), ('model', 0x53340C), ('second', 0x53340C), ('file', 0x533314)):
        case(['lb gone ' + name, 'lb make'], 'fault@%x' % at)
    case(['lb gone motion5', 'lb make'])
    case(['lb gone motion0', 'lb make'])
    for room, at in ((0x200, 0x566AA8), (0x1200, 0x56649C), (0x3200, 0x3FA4DC), (0x3820, 0x16A2A8), (0x4200, 0x16A2D8), (0x4A00, 0x3FA418), (0x9200, 0x3FA4DC)):
        case(['rfill %x' % room, 'lb make'], 'fault@%x' % at)
    # Another model in his place, with none of his joints and meshes and no motion of his that would move them
    OTHER = 'lm file PlayerItem/HookshotR.bch'
    case([OTHER, 'lm give s 1', 'lb make'])
    case([OTHER, 'lm give m 0', 'lb gone motion0', 'lb make'], 'ours@28d45c')
    return out


def words(*pairs):
    return tuple((at, 'run') for a, b in pairs for at in range(a, b, 4))


# What the functions' own code rules out. A view begins with its height 1.1 (0x0030022C), so it is never another. A version's animation is
# asked for from frame 0 at a rate of 1, and then is made to stand still, so it is at frame 0 both times that is asked. +0x06 has just been made 0.
HEIGHT = ((0x0028CCDC, 'failed'),) + words((0x0028CCE0, 0x0028CCEC))
AT_START = tuple(p for at in (0x0028CF2C, 0x0028CFE0, 0x0028D0AC, 0x0028D178, 0x0028D22C, 0x0028D2E4) for p in ((at, 'failed'),) + words((at + 4, at + 0x10)))
AT_START += ((0x0028D398, 'held'), (0x0028D39C, 'held'))
NO_FADE = ((0x0028DF34, 'failed'),)
# Room for 0x80 joints left out: of the player's files' models none with a "waist_jnt" has so many (0x00584D1C's own is tested by itself).
MANY_JOINTS = ((0x0028DE68, 'held'),)
# Past the stops of what is not ported; and the numbers and names between the code, which are no code.
STOPPED = words((0x00379108, 0x00379250), (0x003792CC, 0x00379438), (0x00379520, 0x003796B0), (0x003796CC, 0x0037981C), (0x0037984C, 0x00379A18),
                (0x00379A28, 0x00379A98))
NO_CODE = words((0x0028CDA4, 0x0028CE70), (0x0028CE94, 0x0028CEA0), (0x0028D2FC, 0x0028D378), (0x0028DF60, 0x0028DF80))
DEAD = HEIGHT + AT_START + NO_FADE + MANY_JOINTS + STOPPED + NO_CODE
FUNCTIONS = [(0x0028C954, 3100), (0x0028DD64, 576), (0x003790A0, 2576), (0x0028D570, 8), (0x0055326C, 20)]


@test('link_body', sources=startup_run.SOURCES + ME)
def link_body(c):
    startup_run.run(c, 'link_body', cases(), functions=FUNCTIONS, dead=DEAD, start=MADE)
