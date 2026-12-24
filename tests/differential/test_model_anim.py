"""A model's animations played (src/game/graphics/model_animator.cpp, src/game/sdk/h3d_play.cpp, h3d_curve.cpp;
docs/animations.md, "How the game plays one"): the animator's step (0x00169A80) and its write into the model (0x00168E9C) on
instances 0x002C2D00 made of the game's own models, playing the clips of their own files, against the original in Unicorn
after main and the run. Every value they can write is compared, and a write anywhere else fails (tests/objects/startup_anim.py)."""
import math
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, BOWR, HOOK, NORMAL  # noqa: E402
from test_model_instance import BASE, HOLDER, ME as INSTANCE, full, words  # noqa: E402

ME = ['tests/differential/test_model_anim.py'] + INSTANCE
NAN, INF = float('nan'), float('inf')
WRITE, STEP = 'yawrite 0', 'yastep'
FRAME = [STEP, WRITE]


def bits(v):
    return '%x' % struct.unpack('<I', struct.pack('<f', v))[0]


def play(number, start=0.0, rate=1.0, last=-1.0, share=1.0, loop=-1):
    return '%x %s %s %s %s %x' % (number & 0xFFFFFFFF, bits(start), bits(rate), bits(last), bits(share), loop & 0xFF)


def ask(*plays, frames=10, keep=0, count=None, op='yaask'):
    return ' '.join([op, '%x %x %x' % ((len(plays) if count is None else count) & 0xFFFFFFFF, frames & 0xFFFFFFFF, keep)] + list(plays))


def boot(archive, path, *pokes, model=0, first=()):
    """The file at `path` of `archive` (or of the RomFS itself) loaded, bytes of it changed, and an instance of its model."""
    where = ['brec 2 %s.szs' % archive] + full(path, *pokes, dev='a2') if archive else full(path, *pokes)
    return BASE + list(first) + where + ['minst 1 1 1 0 0 %x' % model]


BEE = boot('ActorCommon', 'World/Actor/Bee.bch')                        # joints by curves (0, 1), a texture's pattern (2)
DOOR = boot('AttractionDark2', 'World/Actor/DoorSwitch.bch')            # joints (0, 1), a color and a texture's place (2, 3)
HYRULE = boot('FieldLight18', 'World/Actor/DoorHyruleSmall.bch')        # baked joints
CHURCH = boot('FieldLight11', 'World/Actor/DoorChurch.bch')             # baked, some with no turn
WATER = boot('DungeonWater2', 'World/MapActor/dgn_WaterSurfaceB1Nb.bch', first=HOLDER)   # colors and all three textures' places
BALL = boot('IndoorDark10', 'World/Actor/CrystalBall.bch')              # colors and a texture's turn
STONE = boot('CaveLight7', 'World/Actor/StoneBeauty.bch')               # the second texture's turn
FLAT = boot('ActorCommon', 'World/Actor/TestFlat6_skl.bch')             # the first and third textures' patterns
FRESCO = boot('ActorCommon', 'World/Actor/FrescoBase.bch')              # the second's
SUN = boot('DungeonDark1', 'World/Actor/SwitchSunlight.bch')            # a texture's size
TAIL = boot('EnemyAttackS5', 'World/Actor/DeguTail.bch')                 # 12-bit frames with 20-bit values; straight lines
DEMO = boot('', 'World/Demo/Demo7.bch')                                 # meshes shown and hidden
START = [BEE, DOOR, HYRULE, CHURCH, WATER, BALL, STONE, FLAT, FRESCO, SUN, DEMO, TAIL]


def floats(at, *values):
    """Numbers written in the file at `at`."""
    return ['bpoke %x %x' % (at + i, b) for i, b in enumerate(struct.pack('<%df' % len(values), *values))]


LONG = 60


def through(number, last, room=1):
    """A clip played whole, past its end: at every frame, or a long one at its first frames and then by steps of more than
    one (LONG in all). Then between frames, backward from its end and past its start, round and held."""
    ops = ['yanew %x %x' % (room, number)]
    ops += [ask(play(0))] + FRAME * (last + 3 if last <= LONG else 6)
    if last > LONG:
        rate = math.ceil(4.0 * last / LONG) / 4.0
        ops += [ask(play(0, rate=rate))] + FRAME * (math.ceil(last / rate) + 3)
    ops += [ask(play(0, 0.0, 0.40625))] + FRAME * 7
    ops += [ask(play(0, last - 1.5, 0.75, loop=1))] + FRAME * 5
    ops += [ask(play(0, last - 1.5, 0.75, loop=0))] + FRAME * 5
    ops += [ask(play(0, 0.0, -0.75, loop=1))] + FRAME * 3
    ops += [ask(play(0, 1.25, -0.75, loop=1))] + FRAME * 4
    ops += [ask(play(0, 1.25, -0.75, loop=0))] + FRAME * 4
    ops += [ask(play(0, 2.0, 0.5, 3.0, loop=1))] + FRAME * 5
    return ops


CLIPS = [(b + through(n, last), None) for b, n, last in (
    (BEE, 0, 12), (BEE, 1, 60), (BEE, 2, 1), (DOOR, 0, 26), (DOOR, 1, 40), (DOOR, 2, 26), (DOOR, 3, 40), (HYRULE, 0, 20),
    (HYRULE, 1, 20), (CHURCH, 0, 11), (WATER, 0, 180), (WATER, 1, 180), (WATER, 2, 900), (BALL, 0, 120), (BALL, 3, 240),
    (STONE, 0, 300), (FLAT, 0, 16), (FLAT, 1, 720), (FRESCO, 0, 5), (SUN, 0, 60), (DEMO, 0x32, 12), (DEMO, 0x30, 3), (TAIL, 0, 32),
    (TAIL, 15, 30))]


def fade(first, second, frames, *ops, keep=0, room=1, table=(0, 1)):
    """`first` played three steps, then `second` over it."""
    return (['yanew %x %s' % (room, ' '.join('%x' % t for t in table)), ask(*first)] + FRAME * 3 +
            [ask(*second, frames=frames, keep=keep)] + list(ops or FRAME * (max(frames, 1) + 2)))


FADES = [(o, None) for o in (
    BEE + fade([play(0)], [play(1)], 10),
    BEE + fade([play(1, 57.5)], [play(0, 9.5, 0.625)], 6, keep=1),            # both go on: one round, one held
    BEE + fade([play(1, 1.0, -0.625)], [play(0)], 5, keep=1),
    BEE + fade([play(0, 10.5)], [play(1)], 6, keep=1),
    BEE + fade([play(1, 1.5, -0.625)], [play(0)], 5, keep=1),
    BEE + ['yanew 1 0 1', ask(play(0), op='yaplay'), ask(play(1), op='yaplay', keep=1)] + FRAME * 3,   # one never stepped
    BEE + ['yanew 1 0 1', ask(play(0)), STEP, 'yaa 88 3f000000', 'yaa 8c 3dcccccd'] + FRAME * 2,   # a fade from nothing
    BEE + ['yanew 1 0 1', ask(play(0)), STEP, 'yaa 88 3f000000', ask(play(1))] + FRAME * 2,
    # two fading out when the next comes, and ones that have no slot
    BEE + fade([play(0), play(1)], [play(1)], 8, *(FRAME * 6 + [ask(play(0), frames=8)] + FRAME * 3), room=2),
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 6 + ['yap 1 0 24 ff', ask(play(0), frames=8), STEP])),
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 2 + ['yap 0 0 24 ff', ask(play(0), frames=8), STEP])),
    # numbers that stay the same for a joint's size and turn
    BEE + floats(0x870, 0.5, 1.5, 2.0, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0) + ['bpoke 86c c0', 'bpoke 86d ff', 'bpoke 86e 0'] +
    fade([play(0)], [play(1)], 4),
    BEE + floats(0x870, 0.5, 1.5, 2.0, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0) + ['bpoke 86c c0', 'bpoke 86d f7', 'bpoke 86e 0', 'yaword 884 8a0'] +
    fade([play(0)], [play(1)], 4),
    # clips with no tracks, and a model with no joints
    BEE + ['bpoke 848 0'] + fade([play(0)], [play(1)], 4),
    BEE + fade([play(0)], [play(1)], 4, STEP, 'yai 24 1', 'yatarget 0 0 ffff', 'bpoke 848 0', 'bpoke 106c 0', WRITE),
    # interrupted while more than half is to be seen (what was fading in goes), at the half, and later (it fades out)
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 2 + [ask(play(0), frames=8)] + FRAME * 9), keep=1),
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 4 + [ask(play(0), frames=8)] + FRAME * 3), keep=1),
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 5 + [ask(play(0), frames=8)] + FRAME * 9), keep=0),
    BEE + fade([play(0)], [play(1)], 0),
    BEE + fade([play(0)], [play(1)], -1),
    # two at once by shares, over one and over two; a clip against itself turned round
    BEE + fade([play(0, 1.0, share=0.75), play(1, 7.0, share=0.25)], [play(1)], 4, room=2),
    BEE + fade([play(0)], [play(1, share=0.25), play(0, 3.0, share=0.75)], 4, room=2, keep=1),
    BEE + fade([play(0, share=1.0), play(0, 5.0, share=-0.25)], [play(1)], 4, room=2),
    # shares of nothing, too small to square, and no numbers
    BEE + fade([play(0, share=0.0)], [play(1, share=0.0)], 4),
    BEE + fade([play(0, share=1e-30)], [play(1, share=1e-30)], 4),
    BEE + fade([play(0, share=NAN)], [play(1, share=INF)], 4),
    # joints no track moves, and weights there before
    BEE + fade([play(0)], [play(1)], 4, 'yatarget 0 1 ffff', 'yatarget 1 1 ffff', 'yatarget 1 2 ffff', 'yaw 9 %s' % ' '.join(
        [bits(v) for v in (0.5, 0.5, 0.5, 0.0, 0.25, NAN)]), *(FRAME * 5)),
    # a skeletal clip and a material's at once: the material's left alone while the joints fade
    BEE + fade([play(0), play(2)], [play(1), play(2)], 4, room=3, table=(0, 1, 2)),
    # with only a material's left there is nothing to add up
    BEE + ['yanew 1 0 2', ask(play(0))] + FRAME * 2 + [ask(play(1), frames=4)] + FRAME * 5,
    # another kind never fades: what played stops at once
    WATER + fade([play(0)], [play(1)], 4, table=(1, 2)),
    WATER + fade([play(0)], [play(1)], 4, keep=1, table=(1, 2)),
)] + [(b + ['yanew 1 0 1', 'yai 34 %x' % n, ask(play(0))] + FRAME * 3 + list(pokes) + [ask(play(1, 1.25, 0.75), frames=5)] + FRAME * 7, None)
      for b, n, pokes in (
    # baked clips, on a model given weights
    (HYRULE, 0x60, []), (CHURCH, 0x60, []),
    (HYRULE, 0x60, ['bpoke 7b4 0']), (HYRULE, 0x60, ['yatarget 0 1 ffff']),
    # a size, from the values of a place; and each part one value that stays (its range's own numbers)
    (HYRULE, 0x60, ['yaword 7dc 7e4', 'bpoke 7d8 10', 'yaword 1378 1380', 'bpoke 1374 10']),
    (HYRULE, 0x60, ['yaword 7dc 7e4', 'bpoke 7d8 15', 'bpoke 7f0 2a', 'yaword 1378 1380', 'bpoke 1374 15', 'bpoke 138c 2a']),
)]

# Frames outside a baked track's own range: held at its ends, round, there and back, and as they are; and one that ends
# between two frames.
# The values are made up, each frame's its own: the door's own hardly change there.
VALUES = floats(0x85C, *(0.25 * k * k - 0.5 for k in range(60))) + floats(0x96C, *(0.25 * k * k - k + 0.5 for k in range(80)))
RANGES = [(HYRULE + ['yanew 1 0'] + VALUES + floats(at, 5.0, 8.0) + ['bpoke %x %x' % (at + 8, k), 'bpoke %x %x' % (at + 9, k)] +
           [ask(play(0, 0.0, 0.875))] + FRAME * 21, None) for at in (0x848, 0x958) for k in range(4)] + [
    (HYRULE + ['yanew 1 0'] + VALUES + floats(at, 0.0, 2.5) + [ask(play(0, 1.0, 0.75))] + FRAME * 4, None) for at in (0x848, 0x958)]

STEPS = [(o, None) for o in (
    # the same clips asked for again start again where they are, however much of the last is still to be seen
    BEE + ['yanew 1 0 1', ask(play(0))] + FRAME * 3 + [ask(play(0, 2.0))] + FRAME * 2 + [ask(play(0, 0.0, -1.0))] + FRAME * 2 +
    [ask(play(0, 0.0, -1.0, 5.0, 0.5, 1))] + FRAME * 2 + [ask(play(0, 3.0, -1.0, NAN, 0.5, 0))] + FRAME * 2,
    WATER + ['yanew 1 1', ask(play(0, 3.0, NAN, 6.0, 0.5, 1))] + FRAME * 2 + [ask(play(0, 0.0, NAN, 6.0, 0.5, 1))] + FRAME * 2,
    WATER + ['yanew 1 1', ask(play(0, NAN))] + FRAME * 2,
    BEE + ['yanew 1 1', ask(play(1))] + FRAME * 3 + [ask(play(1, 2.0))] + FRAME * 2 + [ask(play(1), frames=0, keep=1)] + FRAME * 2,
    BEE + ['yanew 2 0 1', ask(play(0), play(1))] + FRAME * 3 + [ask(play(0, 1.0), play(1, 2.0))] + FRAME * 2 +
    [ask(play(0), play(0))] + FRAME * 2 + [ask(play(0))] + FRAME * 2,
    # a play that found no slot goes by the first one's targets
    BEE + ['yanew 1 0', ask(play(0)), STEP, 'yap 0 0 24 ff', WRITE] + FRAME,
    WATER + ['yanew 1 1', ask(play(0)), STEP, 'yap 0 0 24 ff', WRITE] + FRAME,
    BEE + fade([play(0)], [play(1)], 4, STEP, 'yap 0 0 24 ff', 'yap 1 0 24 ff', WRITE, *FRAME),
    # nothing asked for, then a clip that is not there (past the table: its first), none, and an empty place
    BEE + ['yanew 1 0 n', STEP, WRITE, ask(play(5))] + FRAME * 2 + [ask(play(-1))] + FRAME * 2 + [ask(play(0))] + FRAME * 2 +
    [ask(play(1))] + FRAME * 2 + [ask(count=-1)] + FRAME * 2 + [ask(play(0))] + FRAME,
    # through the other way in, before a step and in the middle of a fade
    BEE + ['yanew 1 0 1', ask(play(0), op='yaplay')] + FRAME * 2 + [ask(play(1), op='yaplay')] + FRAME * 2 + [ask(play(1), op='yaplay')] + FRAME,
    # frames that are no numbers, and one that did not move: written only when asked
    WATER + ['yanew 1 1', ask(play(0))] + FRAME * 2 + ['yap 0 0 10 0'] + FRAME * 3 + ['yawrite 1', 'yawrite ffffff00'] + FRAME +
    ['yap 0 0 10 ' + bits(NAN)] + FRAME * 2 + ['yap 0 0 1c 1', 'yap 0 0 8 0'] + FRAME * 2 + ['yap 0 0 14 ' + bits(NAN), 'yap 0 0 8 0',
                                                                                      'yap 0 0 10 3f800000'] + FRAME * 2,
    # a fade that is no number, or below nothing
    BEE + fade([play(0)], [play(1)], 4, STEP, 'yaa 88 ' + bits(NAN), *(FRAME * 2 + ['yaa 88 bf800000'] + FRAME * 2 + ['yaa 88 3f000000', 'yaa 8c bf800000'] + FRAME * 2)),
)]

MATRICES = ['bpoke 7d6 9', 'bpoke 7de 40', 'bpoke 7df 40', 'yaword 7e4 13f0']   # the first track's, frames 0 to 3


def only_first(slot):
    return [STEP] + ['yatarget %d %d ffff' % (slot, t) for t in range(1, 5)] + [WRITE]


MADE_UP = [(o, None) for o in (
    # whole matrices, alone and in a fade (the place's values read as them)
    HYRULE + ['yanew 1 0'] + MATRICES + [ask(play(0))] + only_first(0) + FRAME * 6,
    HYRULE + ['yanew 1 0'] + MATRICES + ['bpoke 7e1 1', ask(play(0))] + only_first(0) + FRAME * 7,
    HYRULE + ['yanew 1 0 1', 'yai 34 60'] + MATRICES + ['bpoke 1372 9', 'bpoke 137a 40', 'bpoke 137b 40', 'yaword 1380 13f0', ask(play(0))] + only_first(0) + FRAME +
    [ask(play(1), frames=3)] + only_first(1) + FRAME * 3,
    HYRULE + ['yanew 1 0'] + MATRICES + ['bpoke 7b4 0', ask(play(0))] + FRAME * 2,
    # a joint no track moves, in each form
    BEE + ['yanew 1 0', ask(play(0)), STEP, 'yatarget 0 2 ffff', WRITE],
    HYRULE + ['yanew 1 0', ask(play(0)), STEP, 'yatarget 0 2 ffff', WRITE] + FRAME,
)] + [
    # every color, and the kinds that have none
    (WATER + ['yanew 1 1', ask(play(0)), 'bpoke bf8 %x' % k] + FRAME * 2, None if k in (*range(1, 12), 12, 14, 16, 18) else 'fault@3fd444') for k in range(0x14)
] + [
    # two numbers for each part of a texture's place, and one
    (WATER + ['yanew 1 2', ask(play(0)), 'bpoke d0c %x' % k] + FRAME * 2, None if k in (0x13, 0x15, 0x16, 0x18, 0x19, 0x1B) else 'fault@68ff78')
    for k in range(0x12, 0x1D)
] + [(BALL + ['yanew 1 0', ask(play(0)), 'bpoke 874 %x' % k] + FRAME * 2, None) for k in (0x13, 0x14, 0x17, 0x1A)] + [
    # a texture shown in each place and in none, one that is not a number, and forms and kinds the game has none of
    (FLAT + ['yanew 1 1', ask(play(0)), 'bpoke 1f78 %x' % k] + FRAME * 2, None) for k in (0xD, 0xE, 0xF, 0x11)
] + [
    (FLAT + ['yanew 1 1', ask(play(0, NAN))] + FRAME * 2, None),
    (WATER + ['yanew 1 2', ask(play(0)), 'bpoke d0e 1', 'bpoke d22 9'] + FRAME * 2, None),
    (BEE + ['yanew 1 2', ask(play(0)), 'bpoke 19b1 3'] + FRAME * 2, None),
    (FRESCO + ['yanew 1 0', ask(play(0)), 'bpoke 648 d'] + FRAME * 2, None),
    (FRESCO + ['yanew 1 0', ask(play(0)), 'bpoke 648 11'] + FRAME * 2, None),
    # numbers that stay the same
    (FRESCO + ['yanew 1 0', ask(play(0)), 'bpoke 64c 1'] + floats(0x650, 3.75) + FRAME, None),
    (BALL + ['yanew 1 0', ask(play(0)), 'bpoke 878 1'] + floats(0x87C, 1.5) + FRAME, None),
    (WATER + ['yanew 1 2', ask(play(0)), 'bpoke d10 3'] + floats(0xD14, 1.5, 2.5) + FRAME, None),
    # a color's numbers above 1, below 0 and no number
    (WATER + ['yanew 1 1', ask(play(0)), 'bpoke bfc f'] + floats(0xC00, 1.5, 2.0, 1e9, INF) + FRAME +
     floats(0xC00, -0.5, -1e9, -INF, -0.001) + ['yawrite 1'] + floats(0xC00, NAN, 0.5, NAN, 0.25) + ['yawrite 1'], None),
    (WATER + ['yanew 1 1', ask(play(0)), 'bpoke bfd 8'] + FRAME, None),   # its alpha left alone
    # clips with no tracks
    (HYRULE + ['yanew 1 0', ask(play(0)), 'bpoke 7b4 0'] + FRAME, None),
    (WATER + ['yanew 1 1', ask(play(0)), 'bpoke be0 0'] + FRAME, None),
    (DEMO + ['yanew 1 32', ask(play(0)), 'bpoke 3af38 0'] + FRAME, None),
    # shown at a clip's last frame, hidden inside it, and shown throughout
    (DEMO + ['yanew 1 32', 'bpoke 3b09b 7f', 'bpoke 3b080 0', 'bpoke 3b09c 1', ask(play(0))] + FRAME * 3 + [ask(play(0, 221.0))] + FRAME * 3, None),
    (WATER + ['yanew 1 1', ask(play(0)), 'bpoke bfc f'] + FRAME, None),
    # the whole model shown or not, by the kind of a visibility track
    (DEMO + ['yanew 1 32', 'bpoke 3af6c 1', ask(play(0))] + FRAME * 3, None),
    (DEMO + ['yanew 1 32', 'bpoke 3af6c 1', 'bpoke 3af88 1', ask(play(0))] + FRAME * 3, None),   # the second hides it
    # with effects that go by its clips' names: each start tells them its first one's, when it has one
    (BEE + ['yanew 2 0 1', 'yaa a4 1', ask(play(0, 7.5)), STEP, ask(play(0, 3.0)), STEP, ask(play(1, 2.0), play(0)), STEP, 'yaa a4 0', ask(play(0)), STEP, 'yaname 0', 'yaname 1',
            'yaname 2', 'yaname ffffffff'], None),
    (BEE + ['yanew 1 0 n', 'yaname 1', 'yaname 0'], None),
    (BEE + ['yanew 1 0', 'yaa 8 0', 'yaname 0'], 'fault@5229fc'),
    (BEE + ['yanew 1 0', 'yaa a4 1', ask(play(-1)), STEP], 'fault@169c3c'),
    (BEE + ['yanew 2 0 1', 'yaa a4 1', ask(play(1, 9.0), op='yaplay'), ask(play(0, 2.5), play(1), op='yaplay'), STEP], None),
    (BEE + ['yanew 1 0', 'yaa a4 1', ask(play(-1), op='yaplay')], 'fault@169968'),
]

FAULTS = [
    # no slots, no skeleton, no states, no weights
    (BEE + ['yanew 1 0', ask(play(0)), STEP, 'yaa 94 0', WRITE], 'fault@169220'),
    (WATER + ['yanew 1 1', ask(play(0)), STEP, 'yaa 94 0', WRITE], 'fault@16925c'),
    (DEMO + ['yanew 1 32', ask(play(0)), STEP, 'yaa 94 0', WRITE], 'fault@567f60'),
    (BEE + fade([play(0)], [play(1)], 4, STEP, 'yaa 94 0', WRITE), 'fault@169064'),
    (BEE + ['yanew 1 0', ask(play(0)), STEP, 'yai 24 0', WRITE], 'fault@6906d4'),
    (BEE + fade([play(0)], [play(1)], 4, STEP, 'yai 24 0', WRITE), 'fault@690834'),
    (WATER + ['yanew 1 1', ask(play(0)), STEP, 'yai 20 0', WRITE], 'fault@5675f8'),   # its materials marked first
    (WATER + ['yanew 1 1', ask(play(0))] + FRAME + ['yai 20 0'] + FRAME, 'fault@68fe4c'),
    (BEE + fade([play(0)], [play(1)], 4, STEP, 'yai 34 0', WRITE), 'fault@690894'),
    (HYRULE + ['yanew 1 0 1', ask(play(0))] + FRAME + [ask(play(1)), STEP, 'yai 34 0', WRITE], 'fault@690a18'),
    # a number left alone where one is needed: the original goes on with a register's old value
    (BALL + ['yanew 1 0', ask(play(0)), 'bpoke 879 f', STEP, WRITE], 'ours@690090'),
    (BEE + ['yanew 1 2', ask(play(0)), 'bpoke 19e1 f', STEP, WRITE], 'ours@6900ec'),
]
CASES = CLIPS + FADES + RANGES + STEPS + MADE_UP + FAULTS
CASES = [c for b in START for c in CASES if c[0][:len(b)] == b] + [c for c in CASES if not any(c[0][:len(b)] == b for b in START)]
FUNCTIONS = [(0x00169A80, 1452), (0x00168E9C, 1116), (0x0069077C, 864), (0x00690F94, 608), (0x00690ADC, 428), (0x006905DC, 416),
             (0x006784F8, 380), (0x006912A8, 372), (0x00567F30, 312), (0x00566F70, 304), (0x005680A0, 288), (0x0068FC18, 256),
             (0x0068FD18, 228), (0x00678674, 148), (0x0068FDFC, 1000), (0x003FD364, 824), (0x005670D8, 192), (0x00567588, 52), (0x0010DBB4, 8),
             (0x005229E8, 64)]


def dead(kind, *places):
    return [(a, kind) for a in places]


# Loops over the plays ask again whether the number is within the plays (or the request's), which is what the loop goes by.
IN_LOOP = (dead('failed', 0x00169AE0, 0x00169AE4, 0x00169AF0, 0x00169AF8, 0x00169B38, 0x00169B3C, 0x00169B4C, 0x00169B50, 0x00169B58,
                0x00169C98, 0x00169C9C, 0x00169CA0, 0x00169CBC, 0x00169CC4, 0x00169D34, 0x00169D38, 0x00169D3C, 0x00169D58, 0x00169D60,
                0x00169DB0, 0x00169DB4, 0x00169DBC, 0x00169E80, 0x00169E84, 0x00169F5C, 0x00169F60, 0x00168FD4, 0x00168FD8, 0x00168FE0,
                0x00168FEC, 0x00168FF0, 0x00168FF4, 0x001690F0, 0x001690F4, 0x001690F8, 0x00169104) +
           dead('held', 0x00169AE8, 0x00169AFC, 0x00169B5C, 0x00169CA4, 0x00169D40, 0x00169DC0, 0x00168F24, 0x00168F28, 0x00168FE8, 0x00168FF8))
# The plays are more than 0 here: a number that is not 0 (0x00169AB8), and 0x00169344 only counts up from 0.
PLAYING = dead('held', 0x00169ACC, 0x00169B24, 0x00169D24) + dead('failed', 0x00169B20)
# A play's slot is one of the animator's or below 0 (0x00169344), and those below 0 are passed over just before.
SLOT = dead('failed', 0x00169CD4, 0x00169CD8, 0x00169D70, 0x00169D74)
# Both arrays have the same room (the constructor, 0x0016A2FC).
ROOM = dead('failed', 0x00169D10)
# 0x00169344 makes no play of a place with no animation.
ANIMATION = dead('held', 0x00169E90, 0x00169F6C)
# A kind the first jump table has no place for reads through null (0x0068FF78, 0x003FD444) before the second is reached.
KINDS = dead('failed', 0x0068FFDC, 0x003FD590) + dead('run', 0x0068FFE0, 0x003FD594)
# The jump tables' own words, data and not code (the others the coverage takes for literals).
TABLES = dead('run', *range(0x0068FF20, 0x0068FF40, 4), *range(0x0068FFE8, 0x00690008, 4),
              *(a for a in range(0x003FD37C, 0x003FD3C4, 4) if a not in (0x003FD388, 0x003FD38C, 0x003FD3A4, 0x003FD3A8)),
              *(a for a in range(0x003FD59C, 0x003FD5E4, 4) if a not in (0x003FD5C0, 0x003FD5C4)))
# The empty text of a clip with no name.
TEXT = dead('run', 0x00522A24)
DEAD = IN_LOOP + PLAYING + SLOT + ROOM + ANIMATION + KINDS + TABLES + TEXT


@test('startup_model_anim', sources=startup_run.SOURCES + ME)
def model_anim(c):
    startup_run.run(c, 'startup_model_anim', [(NORMAL, o, s) for o, s in CASES], functions=FUNCTIONS, dead=DEAD, start=START)


# What makes a model's animator and asks it to play, and what looks a model's parts up by name.
MINE = ['yanew 1 0 1']
AGAIN = lambda *p, **k: ask(*p, op='yaagain', **k)
WANT = lambda *p, **k: ask(*p, op='yawant', **k)
SHARED = [(o, None) for o in (
    # an animation found by its name and kind, put in its place or past the last; or none
    BEE + MINE + ['yafind 1 0 @2', 'yafind 1 1 @0', 'yafind 0 1 @1', 'yafind 0 7 @1', 'yafind 1 9 @2', 'yafind 0 9 -', 'yafind 1 0 Nothing', 'yafind 1 9 Nothing', 'yaa 0 ffffffff', 'yafind 1 0 -',
                  'yafind 1 0 @2', 'yafind 0 1 @0', 'yaa 0 ffffffff', 'yafind 0 1 @0', 'yabind 0', 'yabind 1', 'yabind 5'],
    DOOR + ['yanew 1 0 1 2 3'] + ['yabind %x' % i for i in range(5)],
    DEMO + ['yanew 1 32', 'yabind 0'],
    # the same animations again: from their starts, wherever they were; others: at once, or over what plays
    BEE + MINE + [AGAIN(play(0))] + FRAME * 2 + [AGAIN(play(0, 3.0, 0.5, loop=0))] + FRAME * 2 + [AGAIN(play(0, 0.0, -1.0)), AGAIN(play(0, 0.0, -1.0, 7.0, loop=1)), AGAIN(play(0, 0.0, 1.0, NAN, loop=0)), AGAIN(play(0, NAN, NAN, NAN)), 'bpoke 83c 1', AGAIN(play(0))] + FRAME,
    BEE + MINE + [AGAIN(play(0)), STEP, AGAIN(play(1), frames=4)] + FRAME * 2 + [AGAIN(play(0), frames=8)] + FRAME * 3 + [AGAIN(play(1), frames=8, keep=1)] + FRAME * 6 +
    [AGAIN(play(0), frames=0), AGAIN(play(1), frames=-1), AGAIN(count=0), STEP, AGAIN(play(-1))] + FRAME * 2,
    BEE + ['yanew 3 0 1 2', AGAIN(play(0), play(2))] + FRAME + [AGAIN(play(0), play(2, 0.5))] + FRAME + [AGAIN(play(0), play(1)), AGAIN(play(0)), AGAIN(play(1), play(0), play(2), frames=6)] + FRAME * 2 +
    [AGAIN(play(2), play(0), play(1), frames=6)] + FRAME,
    # over nothing but what plays, and with two fading out
    BEE + MINE + [AGAIN(play(0)), STEP, 'yaa 88 3f000000', AGAIN(play(1))] + FRAME,
    BEE + ['yanew 2 0 1', AGAIN(play(0), play(1)), STEP, AGAIN(play(1), frames=8)] + FRAME * 6 + [AGAIN(play(0), frames=8)] + FRAME,
    BEE + MINE + [ask(play(1)), AGAIN(count=0), STEP, ask(play(1)), AGAIN(play(0)), STEP],   # what the next step was to start is forgotten
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 6 + ['yap 1 0 24 ff', AGAIN(play(0), frames=8)])),
    BEE + fade([play(0)], [play(1)], 8, *(FRAME * 2 + ['yap 0 0 24 ff', AGAIN(play(0), frames=8)])),
    # what the next step is to start
    BEE + ['yanew 3 0 1 2', WANT(play(0), frames=3, keep=1), WANT(count=0, frames=9), WANT(play(1, 2.0, 0.5, 9.0, 0.25, 0), play(2), play(0), frames=-1), STEP, WANT(play(-1)), STEP],
    BEE + MINE + ['yareq 0 a 0', 'yareq ffffffff 0 1', 'yareq 7 ffffffff ff'],
    # a joint and all below it left out, in order, as far as there is room; again; and one that is not there
    BEE + MINE + [o for room in (0x80, 3, 1) for o in ['yasetup 8 %x' % room] + ['yaout #%x' % k for k in (3, 1, 0, 2)] + ['yaout Nothing', 'yaout -']],
    BEE + MINE + ['yasetup 8 80', 'yaout #1', ask(play(0))] + FRAME * 3 + [WRITE],
    CHURCH + ['yanew 1 0', 'yasetup 4 80', 'yaout #0', 'yaout #1', 'yai 24 0', 'yaout #1', 'yaout Nothing'],
    # joints and meshes by name
    BEE + MINE + ['yajoint #%x' % k for k in range(4)] + ['yajoint Nothing', 'yajoint -'],
    DEMO + ['yanew 1 32'] + ['yamesh %%%x' % k for k in range(4)] + ['yamesh Nothing', 'yamesh #0', 'yajoint %0', 'yajoint #0', 'yaarg', 'yai 5e 3', 'yamesh %0', 'yamesh %3', 'yai 5e 3', 'yai 5d 1', 'yamesh %3', 'yai 5d 0', 'yamesh %3'],
    # its materials' states made: from one heap, two, or the current one; their flags; and of a model with no materials
    BEE + MINE + ['yastates 0 0', 'yastates 1 0', 'yastates 0 1', 'yastates 0 0 101', 'yastates 1 1 100', 'yastates 0 0 0'],
    BASE + full(BOWR) + ['minst 1 1 1 0 0 0', 'yanew 1', 'yastates 0 0'],
    BASE + full(HOOK) + ['minst 1 1 1 0 0 0', 'yanew 1', 'yastates 0 0'],
    BASE + full(BOWA, (0x214, 0), *words(0x220, 0)) + ['minst 1 1 1 0 0 0', 'yanew 1', 'yastates 0 0'],
    # its animation stopped and its joints put back
    BEE + MINE + [ask(play(0))] + FRAME * 5 + ['yarest'] + FRAME * 2 + ['yarest'],
)] + [
    (BEE + MINE + ['yafind 1 0 @2 r'], 'fault@533314'),
    (BEE + MINE + ['yafind 0 0 @0 r'], 'fault@533314'),
    (BEE + MINE + ['yafind 1 0 @2 a'], 'fault@16962c'),
    (BEE + MINE + ['yafind 1 0 @0 a'], 'fault@16965c'),
    (BEE + MINE + ['yafind 0 0 @0 a'], 'fault@1696ac'),
    (BEE + MINE + ['yafind 0 0 @2 a'], 'fault@1696dc'),
    (BEE + MINE + ['yaa 8 0', 'yafind 1 0 @2'], 'fault@169654'),
    (BEE + MINE + ['yaa 8 0', 'yafind 1 0 @0'], 'fault@169670'),
    (BEE + MINE + ['yaa 8 0', 'yafind 0 0 @0'], 'fault@1696d4'),
    (BEE + MINE + ['yaa 8 0', 'yafind 0 0 @2'], 'fault@1696f0'),
    (BEE + MINE + ['yaa a4 1', AGAIN(play(0, 3.0)), STEP, AGAIN(play(0)), AGAIN(play(1, 1.5))], None),
    (BEE + MINE + [AGAIN(play(0)), 'yaa a4 1', AGAIN(play(0))], None),
    (BEE + MINE + ['yaa a4 1', AGAIN(play(-1))], 'fault@168b48'),
    (BEE + MINE + ['yai 50 0', 'yajoint Nothing'], 'fault@564a84'),
    (BEE + MINE + ['yai 50 0', 'yamesh Nothing'], 'fault@584c24'),
    (BEE + MINE + ['yai 50 0', 'yaout Nothing'], 'fault@584d30'),
    (BEE + MINE + ['yai 24 0', 'yaout #0'], 'fault@584de8'),
    (BEE + MINE + ['yamesh Nothing'], 'fault@564acc'),   # its meshes have no names
    (DEMO + ['yanew 1 32', 'yai 5c 0', 'yamesh %3'], 'fault@584c84'),
    (BEE + MINE + ['yarest a'], 'fault@169318'),
    (BEE + MINE + ['yarest i'], 'fault@3b5a00'),
    (BEE + MINE + ['yai 50 0', 'yarest'], 'fault@3b5a08'),
    (BEE + MINE + ['yai 24 0', 'yarest'], 'fault@566764'),
]
SHARED_FUNCTIONS = [(0x0016898C, 980), (0x00169608, 112), (0x00169688, 112), (0x001692F8, 76), (0x00133870, 28), (0x002C11E8, 120), (0x002C2C9C, 92), (0x00564A78, 68),
                    (0x00584C14, 148), (0x00584D1C, 220), (0x0011F6B4, 48), (0x003B59C8, 80), (0x00522E7C, 200)]
# As in the step: a loop's number is within what it goes by, more than none plays, slots are the animator's own, both arrays have the same
# room.
SHARED_DEAD = (dead('held', 0x001689D8, 0x001689F4, 0x00168A08, 0x00168A30, 0x00168A68, 0x00168BB0, 0x00168C30, 0x00168C4C, 0x00168CCC) +
               dead('failed', 0x001689EC, 0x001689F0, 0x001689FC, 0x00168A04, 0x00168A2C, 0x00168A44, 0x00168A48, 0x00168A58, 0x00168A5C, 0x00168A64, 0x00168BA4,
                    0x00168BA8, 0x00168BAC, 0x00168BC8, 0x00168BD0, 0x00168BE0, 0x00168BE4, 0x00168C1C, 0x00168C40, 0x00168C44, 0x00168C48, 0x00168C64, 0x00168C6C,
                    0x00168C7C, 0x00168C80, 0x00168CBC, 0x00168CC0, 0x00168CC8))
# A request has room for three plays and what makes one adds none past them; it has just been made with none, and its own plays' place is not 0.
SHARED_DEAD += dead('failed', 0x0016932C, 0x002C1204) + dead('held', 0x002C1228)
# The loop over the meshes again.
SHARED_DEAD += dead('failed', 0x00584C78, 0x00584C80) + dead('held', 0x00584C7C)


@test('startup_model_play', sources=startup_run.SOURCES + ME)
def model_play(c):
    startup_run.run(c, 'startup_model_play', [(NORMAL, o, s) for o, s in SHARED], functions=SHARED_FUNCTIONS, dead=SHARED_DEAD, start=[BEE, DOOR, DEMO, CHURCH])


def track(number, last, tracks):
    frames = [0.0, 0.25, 1.0, last / 2 + 0.375, last - 1.0, float(last), last + 3.0, -1.0]
    return ['yatrack %x %x %s' % (number, t, ' '.join(bits(f) for f in frames)) for t in range(tracks)]


SAME = floats(0x870, 0.5, 1.5, 2.0, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0)
TRACKS = [(o, None) for o in (
    BEE + track(0, 12, 3) + track(1, 60, 3),
    HYRULE + track(0, 20, 1), CHURCH + track(0, 11, 1),
    # numbers that stay the same, with each part left alone, by one bit of it and by all; and one number of the turn by a curve
    *(BEE + SAME + ['bpoke 86c c0', 'bpoke 86d ff', 'bpoke 86e %x' % e, 'bpoke 86f %x' % f] + track(0, 12, 1) for e, f in ((0, 0), (7, 0), (0x38, 0), (0xC0, 1), (0xFF, 1), (1, 0), (0x20, 0), (0x40, 0))),
    BEE + SAME + ['bpoke 86c c0', 'bpoke 86d f7', 'bpoke 86e 0', 'yaword 884 8a0'] + track(0, 12, 1),
    # of matrices: nothing written
    BEE + ['bpoke 86a 9'] + track(0, 12, 2))]


@test('startup_model_track', sources=startup_run.SOURCES + ME)
def model_track(c):
    """0x00568068: one track of an animation at a frame, with nothing kept from one frame to the next."""
    startup_run.run(c, 'startup_model_track', [(NORMAL, o, s) for o, s in TRACKS], functions=[(0x00568068, 56), (0x00690E0C, 388)], start=[BEE])


@test('startup_model_door', sources=startup_run.SOURCES + ME)
def model_door(c):
    """0x001E4090: a door's animation from its start, shown at once; the one that plays already too, from its start again."""
    one = HYRULE + ['yanew 1 0 1']
    cases = [(one + [op for n in (0, 1, 1, 0) for op in ['yadoor %x' % n] + FRAME * 3], None), (one + ['yadoor 0 a'], 'fault@1689b0'), (one + ['yadoor 0 i'], 'fault@169228')]
    startup_run.run(c, 'startup_model_door', [(NORMAL, o, s) for o, s in cases], functions=[(0x001E4090, 76)], start=[HYRULE])
