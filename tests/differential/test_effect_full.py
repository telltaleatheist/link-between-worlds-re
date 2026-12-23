"""Differential tests of the full particles (docs/effects.md, "The full particles"; src/game/effect/effect_full.cpp). The original's code
in Unicorn and ours run on the same scenes of test_effect_frame.py's harness; every modeled member of the particles, the emitter, its
sets and its handler, every command, the draw's state at 0x00716238 and the answers are compared. The trails are drawn too;
test_effect_trails.py has their own cases.

  effect_full_draw    the second handler's draw (0x003F5498) on made-up emitters, held and not, written and not, with particles whose
                      life is over, with and without a trail to run out, and particles that throw off others
  effect_full_player  up to 200 frames of an emitter's step, its particles' draw and its child particles', with the game's own shapes, on
                      every emitter of the kind in the player's effect file, set up by the original's own code: once shown, once not
"""
import random
import struct

from check import test
import test_effect_children as tc
import test_effect_frame as tf
import test_effect_particles as tp
import test_effect_plain as pl
import test_effect_trails as tr
from test_effect_frame import bits, run_cases, SYS, SETS, OWNS
from test_effect_emit import floats, random_tables
from test_effect_particles import CMDS

SRC = tr.SRC + ['tests/differential/test_effect_full.py']
DRAW, MOVE, WRITE, WRITE_HELD, PULSE = 0x003F5498, 0x003EDE3C, 0x003F0A54, 0x003F17EC, 0x003EAA08
tf.SIZES.update({DRAW: 668, MOVE: 1292, WRITE: 1892, WRITE_HELD: 624, PULSE: 128})   # docs/port-inventory.tsv
FULL = 4         # effect_frame_cli's n=, with 1 for held
NUMBERS = 0x7C0   # where a made-up emitter's pulse is in its data


def weights(rng):
    """The 128 weights, drawn here (the game computes them), some odd."""
    return struct.pack('<128I', *[bits(rng.uniform(0, 1)) if rng.random() > 0.05 else rng.choice(tf.ODD) for _ in range(128)])


def drawn(scene, e, h, held, at=CMDS + 0x10):
    scene.entry, scene.answers, scene.arg = (DRAW, [h, at, e, held]), True, h
    scene.words = ['n=%x' % (FULL | held), 'cmds=%x' % at]
    return scene, 'draw', e, 1


def full_scene(rng):
    scene, e, d, h = pl.plain_scene(rng)
    items, p = [], scene.get(e, 0xDC)
    while p:
        items.append(p)
        p = scene.get(p, 0x140)
    ages = [scene.get(p, 0, 'i') for p in items]
    tc.child_data(scene, e, d, tf.PARS[0])
    for p, age in zip(items, ages):   # a field made for one of them may have moved it, not aged it
        assert scene.get(p, 0, 'i') == age
        floats(scene, p, 0xA8, 2, 0, 2)
    scene.put(d, 0x54E, 'H', tc.flags(rng, 1, 2, 4) & 0xFFFF)
    scene.put(d, 0x558, 'H', NUMBERS)
    floats(scene, d, NUMBERS, 1, -1, 2)
    floats(scene, d, NUMBERS + 4, 1, -40, 40)
    scene.put(d, NUMBERS + 8, 'i', rng.choice([0, 0, 1, -3, rng.getrandbits(31)]))
    if rng.random() < 0.4:
        scene.put(d, 0x548, 'I', scene.get(d, 0x548) | 1)
        tc.throwing(scene, e, d, items, 8)
    else:
        scene.put(d, 0x548, 'I', scene.get(d, 0x548) & ~1)
    # Which of them have a trail, and the lists their sets are in; plain_scene's own set goes.
    scene.objs.pop(SETS[0], None)
    for g in range(64):
        scene.put(SYS, 0x340 + 4 * g, 'I', 0)
    for p in items:
        scene.put(p, 0x148, 'I', 0)
    group = rng.randrange(64)
    trailing = rng.sample(items, min(len(items), rng.choice([0, 0, 1, 1, 2])))
    for p, s in zip(trailing, SETS):
        tc.trail(scene, d, p, s)
        scene.put(s, 0x5810, 'i', group)
        if rng.random() < 0.5:   # its life is over
            scene.put(p, 0, 'i', scene.get(p, 4, 'i') + rng.choice([0, 0, 1]))
    tf.link(scene, list(SETS[:len(trailing)]), (SYS, 0x340 + 4 * group), 0x5870, 0x5874)
    scene.put(d, 0x328, 'i', rng.choice([5, 5, 6, 0, 2]))
    if not trailing:
        scene.put(d, 0x55A, 'H', tc.TRAIL)
        scene.put(d, tc.TRAIL + 0x10, 'i', 4)
    length = scene.get(d, tc.TRAIL + 0x10, 'i')
    for s in SETS[:len(trailing)]:   # the last one's ring is the data's: the others go round no further
        if scene.get(s, 0x580C, 'i') > length or scene.get(s, 8, 'i') >= length:
            scene.put(s, 4, '2i', 0, 0)
            scene.put(s, 0x580C, 'i', 0)
    tr.drawn_numbers(scene, d, length, 30)
    tr.strip_lists(scene)
    return scene, e, d, h


DRAW_WAIVE = []


@test('effect_full_draw', sources=SRC)
def draw(c):
    rng = random.Random(0x3F5498)
    cases = []
    for _ in range(3000):
        scene, e, d, h = full_scene(rng)
        cases.append(drawn(scene, e, h, int(rng.random() < 0.2), tr.roomy(scene, 0x6000)))
    run_cases(c, 'draw', cases, [DRAW, MOVE, WRITE, WRITE_HELD, PULSE], DRAW_WAIVE, tables=(*random_tables(rng), weights(rng)))


# --- the player's own effects ---

@test('effect_full_player', sources=SRC)
def player(c):
    import arm_original
    rng = random.Random(0x373)
    emitters, d8 = tp.effect_file()
    o = arm_original.original()
    cases, whose, parents, trails, ribbons = [], [], 0, 0, 0
    for at in emitters:
        data = bytearray(d8[at:at + 0x900].ljust(0x900, b'\0'))
        word = lambda off: struct.unpack_from('<I', data, off)[0]
        if word(0) != 1 or word(4) >> 22 & 1:
            continue
        children = word(0x548) & 1
        parents += children
        trails += word(0x328) == 5
        ribbons += word(0x328) == 6
        struct.pack_into('<I', data, 0x138, 0)   # its curves: a place in the file
        numbers, record = tp.picked(o, bytes(data), word(0x190), children)
        for hidden in (0, 1):
            scene, e, h = pl.player_scene(o, rng, bytes(data), record, 1)
            for i in range(2):   # sets for the particles to start
                scene.add('set', SETS[i])
            scene.put(SYS, 0x33C, 'I', SETS[0])
            scene.put(SYS, 0x450, 'i', 2)
            scene.put(SYS, 0x45C, 'I', 1)
            scene.put(OWNS[0], 0x283, 'B', hidden)
            tr.strip_lists(scene)
            start = tr.roomy(scene, 0xC000 if word(0x328) in (5, 6) else 0x1000)
            drawn(scene, e, h, 0, start)
            scene.then, scene.entry = scene.entry, (tf.UPDATE, [SYS, e])
            if children:
                scene.after = tr.children_too(e, h)
            cases.append((scene, 'frame', e, 200 if children or word(0x328) == 5 else 60))
            whose.append((at, hidden))
    c.check((len(cases), parents, trails, ribbons) == (684, 48, 17, 18), 'the file has %d emitters of the kind, %d with child particles, %d '
            'with trails and %d with one trail through all' % (len(cases) // 2, parents, trails, ribbons))
    theirs = run_cases(c, 'player', cases, [], [], tables=(*random_tables(rng), tr.game_weights()), stand_ins=False)
    nothing = 'A%x' % (tr.ROOM + 0x10)
    shown = {at for (calls, *_), (at, hidden) in zip(theirs, whose) if not hidden and any(w[0] == 'A' and w != nothing for w in calls.split())}
    c.check(len(shown) >= 300, 'only %d of the emitters drew a particle' % len(shown))
