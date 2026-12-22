"""A model instance's frame (src/game/graphics/model_cull.cpp, holder_2330f8.cpp; docs/bch.md, "What the camera sees"): on
instances 0x002C2D00 made of the game's own models, which passes draw it (0x004CEF4C), what a view leaves out of it (the
render holder's 0x002330A4, 0x002331F0, 0x002333F4 and 0x00233450), and its meshes, colors and states made ready
(0x004D033C), with the actors, rooms and lights those ask made up here; every value they can write is compared, and a write
anywhere else fails (tests/objects/startup_cull.py), against the original in Unicorn after main and the run."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import NORMAL  # noqa: E402
from test_model_instance import (  # noqa: E402
    BASE, CULL as WATER, CULL_SAND as SAND, HOLDER, QUICKSAND as SAND_FILE, WATER as WATER_FILE)
from test_model_instance_two import ME as INSTANCE_TWO, fresco  # noqa: E402

ME = ['tests/differential/test_model_cull.py'] + INSTANCE_TWO
FUNCTIONS = [(0x002330A4, 76), (0x002331F0, 28), (0x002333F4, 84), (0x00233450, 136), (0x003A4060, 112), (0x001B7D64, 220),
             (0x004CFA28, 1280), (0x004CF600, 224), (0x004CEF4C, 440), (0x004D033C, 1212), (0x001710CC, 476), (0x0026EEE0, 512),
             (0x002C3EB4, 476), (0x00330D80, 24), (0x004ECF14, 80), (0x00582014, 112), (0x005234B8, 88), (0x00550954, 68),
             (0x005507F0, 92), (0x0012F880, 104), (0x0052FBA0, 60), (0x00584150, 88), (0x00588C58, 68), (0x00522E00, 28),
             (0x00522C70, 180), (0x00522D28, 176), (0x00581B24, 48), (0x00581C5C, 56)]
# What no input can make the original do. A list's item is read with its index checked again, inline (`ldrhi`, `movls`): dead
# where the loop round it has just checked the same count, which nothing in between writes.
INLINE = [(0x004D0440, 0x004D0444, 0x004D0448), (0x004D045C, 0x004D0460, 0x004D0464), (0x004D0488, 0x004D048C, 0x004D0490),
          (0x004D0504, 0x004D0510, 0x004D050C), (0x004D053C, 0x004D0540, 0x004D0544), (0x004D0568, 0x004D056C, 0x004D0570),
          (0x004D05E4, 0x004D05F0, 0x004D05EC),   # the meshes (+0x5C, +0x68), each looked at from 0 to the count
          (0x002C3F04, 0x002C3F08, 0x002C3F0C), (0x002C3F34, 0x002C3F38, 0x002C3F3C), (0x002C3F94, 0x002C3F98, 0x002C3F9C),
          (0x002C3FD0, 0x002C3FD4, 0x002C3FD8),   # type 0's firsts
          (0x002C4034, 0x002C4038, 0x002C403C),   # its seconds, once 0x002C3FF4 has found this one (0x002C4010 faults if not)
          (0x00522CB8, 0x00522CBC, 0x00522CC0), (0x00522CD8, 0x00522CE0, 0x00522CDC), (0x00522D84, 0x00522D88, 0x00522D8C),
          (0x00522DA4, 0x00522DAC, 0x00522DA8),   # the lights' entries
          (0x001B7E00, 0x001B7E08, 0x001B7E0C),   # the slot's bytes, a mesh each
          (0x0026EF20, 0x0026EF24, 0x0026EF28)]   # the two colors: 0x0026F0A8 ends the loop at 2
DEAD = [d for hi, ls, hi2 in INLINE for d in ((hi, 'failed'), (ls, 'held'), (hi2, 'failed'))]
# the slot is taken and has an owner: 0x003A4060 and 0x001B8048, called first, have just written both
DEAD += [(0x002334A8, 'failed'), (0x002334AC, 'failed'), (0x002334B0, 'held'),
         (0x001B7D9C, 'failed'), (0x001B7DA0, 'failed'), (0x001B7DA4, 'held')]
# 0x004D0348 has left when no pass draws it (+0x168 is 0), and nothing it calls writes +0x168
DEAD += [(0x004D0414, 'failed'), (0x004D0418, 'failed'), (0x004D07C8, 'held')]
# a mesh's number, 0 or more, asked whether it is below 0 (all the list's meshes would be handed over)
DEAD += [(0x004D04A8, 'failed'), (0x004D0588, 'failed')]
DEAD += [(a, 'run') for first, end in ((0x004D04AC, 0x004D04F8), (0x004D058C, 0x004D05D8)) for a in range(first, end, 4)]
# the steps (+8) are above the step (+4), unsigned (0x0026EFA4), so neither they nor the step after it are 0
DEAD += [(0x0026EFB0, 'failed'), (0x0026EFB4, 'held'), (0x0026EFBC, 'held')]
# 0x0052FBA0 answers no actor whose +0x2D7 is not 0
DEAD += [(0x00584188, 'held')]


INF, NAN = float('inf'), float('nan')
FRESCO = BASE + HOLDER + fresco() + ['mbb18 3 5']
SLOT, SHADOW, POSED, FACES, ASK = 0x2000000, 0x4000000, 0x8000000, 0x10000000, 0x800000   # bits of the instance's +0x164
ROOMED, KEEP1, KEEP2, SHOW, FIRST = 0x20000000, 0x80000, 0x10000, 0x4000, 0x40000
MADE = 0x3E   # as the init leaves it, but for the above: the passes 1 to 5 not its own


def bits(*values):
    return ' '.join('%x' % (v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]) for v in values)


def view(h, k, planes=(), box=None):
    """Half h's view k: a box (six floats, or none) and up to six planes."""
    return 'vview %d %d %d %d %s' % (h, k, box is not None, len(planes),
                                     bits(*[float(v) for v in (box or (0,) * 6)], *[float(v) for p in planes for v in p]))


def matrix(*m):
    return 'vi 104 ' + bits(*[float(v) for v in m])


def flags(v):
    return 'vi 164 %x' % v


def actor(i, gone=0, drawn=1, kind=0, room=0, other=0xFFFF, low=1):
    return 'vactor %x %x %x %x %x %x %x' % (i, i << 22 | low, gone, drawn, kind, room & 0xFFFF, other & 0xFFFF)


IDENTITY = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0)
TURNED = (0.6, 0, 0.8, 3, 0, 1, 0, -2, -0.8, 0, 0.6, 5)
STOOD = (1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0)   # y from z, and from z turned round
HUNG = (1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0)
FLIPPED = (-2, 0, 0, 1, 0, 0.5, 0, 0, 0, 0, -3, 1)

def bones(m):
    return ['vskel %d %s' % (b, bits(*map(float, m))) for b in (1, 2)]


draw = random.Random(333)


def some(n, reach):
    return [draw.uniform(-reach, reach) for _ in range(n)]


def views(half, slot):
    """The four sides of a camera's view and its box, closing in on the model from far to nothing, then drawn ones."""
    out = []
    for r in (100.0, 12.0, 3.0, 1.0, 0.25):   # a square view round the place, the sides leaning in
        sides = [(1, 0, 0, -r), (-1, 0, 0, -r), (0, 0.8, 0.6, -r), (0, -0.8, 0.6, -r)]
        out += [view(half, 1, sides, (-r, -r, -r, r, r, r)), 'vcull 1 %x' % slot]
    for _ in range(12):
        least = some(3, 20)
        out += [matrix(*some(12, 2.0)), view(half, 1, [some(3, 1.0) + some(1, 8.0) for _ in range(draw.randrange(7))],
                                             least + [v + draw.uniform(0, 25) for v in least]), 'vcull 1 %x' % slot]
    return out


# each side of the box and each plane against a box that touches it, is just inside it and just outside: WaterFlowB1Ea's mesh
# 0's box is -1 to 1, -1.245 to 1.255, -2 to 2, moved here to where its corners are whole numbers
def edges(slot=0):
    out = [matrix(1, 0, 0, 1, 0, 1, 0, 10, 0, 0, 1, 2)]   # x 0 to 2, z 0 to 4
    for e in (-0.001, 0.0, 0.001):
        for axis, most in ((0, 2.0), (2, 4.0)):
            far = [-50.0] * 3 + [50.0] * 3
            above, below = list(far), list(far)
            above[axis], below[3 + axis] = most + e, e   # the view starts where the box ends, ends where it starts
            plane = [0.0] * 3
            plane[axis] = 1.0
            back = [-v for v in plane]
            out += [view(1, 1, (), above), 'vcull 1 %x' % slot, view(1, 1, (), below), 'vcull 1 %x' % slot,
                    view(1, 1, [plane + [e]]), 'vcull 1 %x' % slot, view(1, 1, [back + [most + e]]), 'vcull 1 %x' % slot]
    return out


ODD = [matrix(NAN, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0), matrix(1, 0, 0, INF, 0, -INF, 0, 0, 0, 0, 1, 0),
       matrix(0, 0, 0, 0, 0, 0, 0, NAN, 0, 0, 0, 0), matrix(1e38, 1e38, 0, 0, 1e-38, 1e-30, 0, 0, 0, 0, 1e-20, 1e38)]


def sphere(half, slot, center=(1.0, 2.0, 3.0), radius=2.0):
    """The shadow slot's sphere against planes: touching (kept), just past (left out), with a NaN, none; by each scale."""
    x, y, z = center
    out = [matrix(*IDENTITY), 'vi 140 ' + bits(x, y, z, radius)]
    for planes in ([], [(1, 0, 0, radius - x)], [(1, 0, 0, radius - x + 0.01)], [(0, 1, 0, radius - y)],
                   [(0, 0, 1, radius - z + 0.01)], [(1, 0, 0, -9), (0, -1, 0, 9)], [(1, 0, 0, -9), (0, 1, 0, 0.1)],
                   [(NAN, 0, 0, 0)], [(0, 0, 0, NAN), (1, 0, 0, 9)], [(1, 0, 0, INF)], [(0, 0, 0, 0)] * 5 + [(0, 0, 1, 0)]):
        out += [view(half, 2, planes), 'vcull 3 %x' % slot]
    for scale in ((1.0, 2.0, 3.0), (3.0, 2.0, 1.0), (1.0, 3.0, 2.0), (2.0, 1.0, 3.0), (2.0, 2.0, 1.0), (3.0, 1.0, 3.0), (NAN, 2.0, 1.0),
                  (1.0, NAN, 2.0), (3.0, 1.0, NAN), (1.0, 3.0, NAN), (0.0, 0.0, 0.0), (-1.0, -2.0, -3.0)):
        out += ['vi 74 ' + bits(*scale), view(half, 2, [(1, 0, 0, 3.0)]), 'vcull 3 %x' % slot]
    out += ['vi 74 ' + bits(1.0, 1.0, 1.0)]
    for _ in range(12):
        out += [matrix(*some(12, 2.0)), 'vi 74 ' + bits(*some(3, 3.0)),
                view(half, 2, [some(3, 1.0) + some(1, 9.0) for _ in range(4)]), 'vcull 3 %x' % slot]
    return out


T1, T0, T2 = 'minst 1 0 1 0 0 0', 'minst 0 0 1 0 0 0', 'minst 2 0 1 0 0 0'

HOLDER_CASES = [
    # a slot placed in the half that is not being filled, in it, and in one or the other not made; past the count
    (WATER + [T1] + [op for f in (0, 2) for op in (
        matrix(*TURNED), 'vflip 1 1', 'vcull %d 0' % f, 'vflip 1 0', 'vcull %d 0' % f, 'vflip 0 1', 'vcull %d 0' % f, 'vflip 0 0',
        'vcull %d 0' % f, 'vmade 0 0 1', 'vcull %d 0' % f, 'vmade 0 1 0', 'vcull %d 0' % f, 'vmade 0 1 1', 'vcull %d 5' % f,
        'mcount 0 1 3', 'vcull %d 2' % f, 'vcull %d 3' % f, 'mcount 0 1 1')], None),
    # culled in a slot past the count (the first used); a slot of no bytes for meshes
    (WATER + [T1, view(1, 1, [(1, 0, 0, -9)]), 'mcount 1 1 0', 'vcull 1 0', 'vcull 1 1', 'mcount 1 1 1', 'vslotn 1 0 0', 'vcull 1 0',
              'vslotn 1 0 1', view(1, 1, [(1, 0, 0, 9)]), 'vcull 1 0', 'vslotn 1 0 3'], None),
    # the model's file changed: no meshes, a tree of no nodes, no trees, a node's child or a tree's bone past the last
    (WATER + [T1, view(1, 1, [(1, 0, 0, -9)]), 'bpoke 260 0', 'vcull 1 0', 'bpoke 260 3', 'bpoke 424 0', 'vcull 1 0', 'bpoke 424 1',
              'bpoke 288 0', matrix(*TURNED), 'vcull 1 0', 'bpoke 288 3', 'vcull 1 0'], None),
    (SAND + [T1, view(1, 1, [(1, 0, 0, -9)]), 'bpoke 40c 0', 'vcull 1 0', 'bpoke 422 ff', 'vcull 1 0', 'bpoke 422 1', 'bpoke 40c 3',
             'bpoke 2c8 0', 'vcull 1 0', 'bpoke 2c8 2', 'vcull 1 0'], None),
    (WATER + [T1, 'bpoke 904 7', 'vcull 1 0'], 'ours@4cfe14'),
    (SAND + [T1, 'bpoke 851 3', 'vcull 1 0'], 'ours@4cfbf8'),
    (SAND + [T1, 'bpoke 422 3', 'vcull 1 0'], 'ours@4cfaf4'),
    # a tree grown by a node past the room made for its boxes, the added node a leaf: unskinned and skinned
    (WATER + [T1, 'bpoke 440 8', 'bpoke 93c 7', 'vpast', 'vcull 1 0'], 'ours@4cfdb4'),
    (SAND + [T1, 'bpoke 40c 4', 'bpoke 868 3', 'vpast', 'vcull 1 0'], 'ours@4cfb98'),
    # what a view leaves out: unskinned meshes, skinned ones (each by its bone's inverse), both types
    (WATER + [T1, matrix(*IDENTITY)] + views(1, 0) + ['vflip 1 0', matrix(*TURNED)] + views(0, 0), None),
    (WATER + [T1] + edges(), None),
    (WATER + [T0, matrix(*FLIPPED)] + views(1, 0), None),
    (SAND + [T1, view(1, 1, [(0, 1, 0, -4)])] + bones(STOOD) + ['vcull 1 0'] + bones(HUNG) + ['vcull 1 0'], None),
    (SAND + [T1, 'vskel 0 ' + bits(*map(float, TURNED)), 'vskel 1 ' + bits(*map(float, FLIPPED))] + views(1, 0) +
     ['vskel 2 ' + bits(*map(float, TURNED))] + views(1, 0) + ['vcull 0 0', 'vcull 2 0', 'vcull 3 0'], None),
    # NaN and infinite places, and boxes of the children with a NaN (each node's box from the model's)
    (WATER + [T1, view(1, 1, [(1, 0, 0, -5), (0, 1, 0, -5)], (-5, -5, -5, 5, 5, 5))] + [op for m in ODD for op in (m, 'vcull 1 0')],
     None),
    (SAND + [T1, view(1, 1, [(1, 0, 0, -5)], (-5, -5, -5, 5, 5, 5))] +
     [op for m in ODD for k in (1, 2) for op in (m.replace('vi 104', 'vskel %d' % k), 'vcull 1 0')], None),
    # the slot given back before (nothing culled), or no slot (its boxes left, its meshes' bytes made from the runs there);
    # two instances' slots
    (WATER + [T1, view(1, 1, [(1, 0, 0, 50)]), 'mgive 1 0', 'vcull 1 0', 'vslot 1 1 0 1 0 1', 'vcull 1 0', 'vi 13c ffffffff',
              'vcull 1 0', 'vcull 3 0', 'vi 13c 0', T1, 'vcull 1 1', 'vcull 1 0'], None),
    # the shadow slot's sphere
    (FRESCO + [T2] + sphere(1, 0) + ['vflip 1 0'] + sphere(0, 0), None),
    (FRESCO + [T2, view(1, 2, [(1, 0, 0, 90)]), 'vslot 1 2 0 0 1 0 5', 'vcull 3 0', 'vslot 1 2 0 0 0 0 5', 'vcull 3 0'], None),
    # a skinned instance with no skeleton, or one with no inverses
    (SAND + [T1, 'vnone 1', 'vcull 2 0'], 'fault@3a4094'),
    (SAND + [T1, 'vnone 0', 'vcull 2 0'], 'fault@3a4090'),
]

SLEEP = 'rsleep 200000'   # the main thread sleeps 2 ms and more: the Culling thread runs


def placed(slots, half=1):
    """The half `half`, the one not drawn, given each slot of both arrays with the last instance and its matrix."""
    return ['vflip 1 %d' % (1 - half), 'vmade 0 1 1', 'vmade 1 1 1', 'mcount 0 2 %x' % slots, 'mcount 1 2 %x' % slots] + [
        op for i in range(slots) for op in ('vcull 0 %x' % i, 'vcull 2 %x 1' % i)]


def handed(half=1, a=1, b=1):
    return ['vmade %d 0 0' % half, 'vhand %d %d %d' % (half, a, b)]


own = random.Random(361)


def drawn(n, reach):
    return [own.uniform(-reach, reach) for _ in range(n)]


SIDE = [(1, 0, 0, -9)]   # all of the model is on its inner side
OUT = [(1, 0, 0, 90)]    # and here on its outer
MANY = WATER + [T1, T1, T1, matrix(*IDENTITY), 'vi 140 ' + bits(0.0, 0.0, 0.0, 2.0)] + placed(3)
THREAD = MANY + [view(1, 1, SIDE), view(1, 2, OUT), 'rcull 0', SLEEP, 'rcull 1', 'vtimes 9 3 4']

WORK_CASES = [
    # a half handed over in both of its bytes, in one, in none; the other half; the count of calcs only when the calc said so
    (MANY + [view(1, 1, SIDE), view(1, 2, SIDE)] + [op for a, b in ((0, 0), (0, 1), (1, 0), (1, 1), (2, 80)) for op in
                                                   handed(1, a, b) + ['vtimes %x 2 3' % (7 + a), 'vwork']] +
     handed() + ['vflip 0 0', 'vtimes 30 1 2', 'vwork'] + placed(3, 0) + handed(0) + ['vflip 1 1', 'vtimes 31 1 2', view(0, 1, OUT), view(0, 2, OUT), 'vwork', 'vwork'],
     None),
    # each slot in view or not, not taken, of no instance, given back; no slots, or fewer than none; no bytes for its meshes
    (MANY + [op for planes in (SIDE, OUT) for i in range(3) for op in
             [view(1, 1, planes), view(1, 2, planes)] + [o for a, b, own in ((0, 0, 1), (1, 0, 0), (1, 1, 1), (1, 0, 1)) for o in
                                                         ['vslot 1 1 %x %x %x %x' % (i, a, b, own), 'vslot 1 2 %x %x %x %x 5' % (i, a, b, own)] +
                                                         handed() + ['vwork']]] +
     [op for n in ('0', 'ffffffff', '1', '3') for op in ['mcount 1 1 ' + n, 'mcount 1 2 ' + n] + handed() + ['vwork']] +
     ['vslotn 1 1 0'] + handed() + ['vwork', 'vslotn 1 1 3', 'vi 13c ffffffff'] + handed() + ['vwork', 'vi 13c fffffffe'] + handed() + ['vwork'], None),
    # drawn views and places, and NaN and infinite ones
    (MANY + [op for k in range(24) for op in
             [matrix(*(drawn(12, 2.0) if k < 20 else (NAN, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0) if k == 20 else (1, 0, 0, INF, 0, 1, 0, 0, 0, 0, 1, 0)))] +
             placed(3) + [view(1, 1, [drawn(3, 1.0) + drawn(1, 8.0) for _ in range(own.randrange(7))]),
                          view(1, 2, [drawn(3, 1.0) + drawn(1, 8.0) for _ in range(own.randrange(7))] if k != 22 else [(NAN, 0, 0, 0), (0, 0, 0, NAN)])] +
             handed() + ['vwork']], None),
    # the first array's slots alone, with the holder's lock or none
    (MANY + [op for lock in (0, 1) for planes in (SIDE, OUT) for op in [view(1, 1, planes)] + handed() + ['vslots 1 %d' % lock]], None),
    # by the Culling thread, with the half handed over or not
    (THREAD + handed() + [SLEEP, 'vsee', view(1, 2, SIDE), SLEEP, 'vsee'] + handed() + ['rcull 0', SLEEP, 'vsee', 'rcull 1', SLEEP, 'vsee'], None),
    # the thread waits for a lock the main thread has. The holder's second: which half is drawn is read once it has it
    (THREAD + handed(0) + handed(1) + [view(0, 2, SIDE), 'vhold 1 0', SLEEP, 'vsee', 'vflip 1 1', 'vfree 1 0', 'vsee', SLEEP, 'vsee'], None),
    # its first: a slot past the count by then is the first one, not taken before; then the second again at its end, the count of calcs read after
    (THREAD + ['vslot 1 2 0 0 0 1 5'] + handed() + ['vhold 0 0', SLEEP, 'vsee', 'vslot 1 2 0 1 0 1 5', 'vslot 1 2 1 1 1 1 5', 'mcount 1 2 1', 'vhold 1 0', 'vfree 0 0',
                                                  'vsee', SLEEP, 'vsee', 'vtimes 20 3 4', 'vfree 1 0', SLEEP, 'vsee'], None),
    # a slot's own, the same way, the slot given back meanwhile and culled all the same
    (THREAD + ['vslot 1 1 0 0 0 1', view(1, 1, OUT)] + handed() + ['vhold 2 1', SLEEP, 'vsee', 'vslot 1 1 0 1 0 1', 'vslot 1 1 1 0 1 1', 'mcount 1 1 1', 'vfree 2 1', SLEEP, 'vsee'], None),
    # its instance gone meanwhile
    (THREAD + handed() + ['vhold 0 0', SLEEP, 'vslot 1 2 0 1 0 0 5', 'vfree 0 0', SLEEP], 'fault@4cf608'),
    (THREAD + handed() + ['vhold 2 0', SLEEP, 'vslot 1 1 0 1 0 0', 'vfree 2 0', SLEEP], 'fault@4cfa38'),
]

PASS_CASES = [
    # frames one after another and one missed; hidden; each pass its own or not; faded out, and a NaN or negative
    (WATER + [T1, 'vpick 1', 'vpick 2', 'vpick 4', 'vpick 5', 'vpick 5', 'vb 30 0', 'vpick 6', 'vb 30 1', 'vpick 7', flags(SLOT | 0x55),
              'vpick 8', flags(SLOT | 0x7F), 'vpick 9', flags(0), 'vpick a', 'vpick ffffffff', 'vpick 0'] +
     [op for i, f in enumerate((0.0, -0.0, -1.0, NAN, 1e-38, 0.5, 1e-45)) for op in ('vi 154 ' + bits(f), 'vpick %x' % (0x20 + i))],
     None),
    # the shadow slot's byte: in and out of view, a slot not used, a half not made, a slot past the count, another number
    (FRESCO + [T2, 'vpick 1', 'vslot 1 2 0 1 0 1 1', 'vpick 2', 'vslot 1 2 0 1 0 1 0', 'vpick 3', 'vslot 1 2 0 0 0 1 1', 'vpick 4',
               'vslot 1 2 0 1 0 1 1', 'vmade 1 1 0', 'vpick 5', 'vmade 1 1 1', 'vpick 6', 'vi 13c 7', 'vpick 7', 'vi 13c 0',
               'mcount 1 2 0', 'vpick 8', 'vslot 1 2 0 1 0 1 2', 'vpick 9', 'vslot 1 2 0 1 0 1 ff', 'vpick a',
               'vslot 1 2 0 1 0 1 fe', 'vpick b', 'vflip 1 0', 'vpick c'], None),
    (WATER + [T1, flags(SHADOW | MADE), 'vnone 2', 'vpick 1'], 'fault@4cf024'),
    # its actor: none asked for, none of its number, gone, another's id, not drawn, drawn
    (WATER + [T1, 'vactors 1', 'vpick 1', 'vpair 1 400001', 'vpick 2', 'vpair 2 400001', 'vpick 3', actor(1), 'vpick 4',
              actor(1, gone=1), 'vpick 5', actor(1, drawn=0), 'vpick 6', actor(1, low=2), 'vpick 7', 'vpair 2 0', 'vpick 8',
              'vpair 0 0', 'vpick 9', 'vactors 0', 'vpair 2 400001', 'vpick a'], None),
    (WATER + [T1, 'vactors 1', 'vpair 2 2000001', 'vpick 1'], 'ours@52fbb0'),
    # its actor's room fades it: Link's own actor not, no stage, a room below 0 and past the stage's; each type
] + [(where + [t, 'vactors 1', actor(1, room=2), 'vpair 2 400001', flags(ROOMED | MADE), 'vpick 1', 'vmap 1', 'vpick 2', 'vmap 2',
               'vpick 3', 'vstage 3 0', 'vroom 2 %s 0 5' % bits(0.5), 'vpick 4', 'vlink 2 7', 'vpick 5', 'vroom 2 %s 0 7' % bits(1.0),
               'vpick 6', 'vroom 2 %s 0 7' % bits(0.25), 'vlink 2 400001', 'vpick 7', 'vlink 0 0', 'vpick 8', 'vi 158 ' + bits(4.0),
               'vpick 9', 'vi 158 ' + bits(3.0), 'vroom 2 %s 0 ff' % bits(0.25), 'vpick a', 'vroom 2 %s 0 1' % bits(-0.5), 'vpick b',
               'vroom 2 %s 0 1' % bits(NAN), 'vpick c', 'vroom 2 %s 0 1' % bits(0.5), 'vpick d', actor(1, room=3), 'vpick e',
               actor(1, room=0xFFFF), 'vpick f', 'vstage 2 0', actor(1, room=2), 'vpick 10', 'vactors 1', 'vpick 11', 'vpair 0 0',
               'vpick 12', 'vactors 0', 'vpair 1 400001', 'vpick 13', 'vactors 1', actor(1, room=2), 'vpair 1 400001', 'vpick 14',
               'vpair 1 800001', 'vpick 15'], None)
     for where, t in ((WATER, T1), (WATER, T0), (FRESCO, T2))] + [
    (WATER + [T1, 'vactors 1', actor(1), 'vpair 2 400001', flags(ROOMED | MADE), 'vlink 1 0', 'vpick 1'], 'fault@4ecf30'),
    # type 0's layers as a fade starts, goes on and ends: 1.0 and the numbers beside it, below 0, NaN of both signs
    (WATER + ['minst 0 0 1 21 0 0'] + ['vfade %x %x' % (a, f) for a, f in (
        (3, 0x3F800000), (3, 0x3F7FFFFF), (4, 0x3F000000), (4, 0x3F000000), (0, 0x3F800000), (0, 0x3F800001), (0xFF, 0x00000000),
        (2, 0xBF800000), (2, 0x40000000), (0xE0, 0x80000000), (1, 0x7FC00000), (1, 0x7FC00000), (6, 0xFFC00000), (6, 0x3F000000),
        (0x1FF, 0x3F800000), (0x1FF, 0x00000001))] +
     ['vi 178 0', 'vfade 3 3f800000', 'vfade 3 3f000000', 'vfade 3 3f800000', 'vi 178 3', 'vi 184 0', 'vfade 3 3f000000'], 'fault@2c4010'),
    (WATER + [T1, 'vfade 3 3f000000', 'vfade 3 bf800000', 'vfade 0 7fc00000', 'mnomesh'], None),
]

LIGHTS = ['vmap 2', 'vstage 8 1', 'vroom 1 0 11 0', 'vroom 2 0 12 0', 'vroom 3 0 fe 0', 'vlights 2 21 22', 'vlset 0 10 31 41',
          'vlset 1 12 32 42', 'vlset 2 11 n n', 'vlset 3 ffff 35 45', 'vlset 4 12 36 46']
LIGHT_CASES = [
    # each number of the lights: a room's first and second, of the entry for its kind or without one; of no room
    (WATER + [T1] + LIGHTS + ['vlit %d %x' % (k, n) for k in range(3) for n in (0, 1, 2, 3, 0xFFFFFFFF, 0x80000000)] +
     ['vroomn 0', 'vroomn 3f', 'vroomn ffffffff', 'vroomc', 'vstage 8 3f', 'vroomc', 'vstage 8 ffff', 'vroomc', 'vstage 8 2',
      'vlit 2 ffffffff'] +
     [op for l in ('vlights 2 n 22', 'vlights 2 21 n', 'vlights 1 0 0') for op in [l] + ['vlit %d 2' % k for k in range(3)]] +
     ['vmap 1', 'vroomn 1', 'vroomc', 'vlit 1 2', 'vlit 1 ffffffff', 'vlights 2 21 22', 'vlit 1 1', 'vmap 0', 'vlit 1 2', 'vlit 2 2'],
     None),
    (WATER + [T1] + LIGHTS + ['vroomn 40'], 'ours@581b4c'),
    (WATER + [T1] + LIGHTS + ['vstage 8 40', 'vroomc'], 'ours@581c90'),
    (WATER + [T1] + LIGHTS + ['vmap 1', 'vlit 2 1'], 'fault@522d64'),
    (WATER + [T1, 'vlights 0 0 0', 'vlit 0'], 'fault@522e00'),
    (WATER + [T1, 'vlights 0 0 0', 'vlit 1 0'], 'fault@522c9c'),
    (WATER + [T1, 'vlights 0 0 0', 'vlit 2 0'], 'fault@522d68'),
    # an actor's: with nothing at +0x2D0, its first or second, by its +0x56 or its +0x54
    (WATER + [T1, 'vactors 1'] + LIGHTS + [op for k in range(4) for a in ((2, 0xFFFF), (1, 2), (2, 1), (0, 0x8000)) for op in (
        actor(1, kind=k, room=a[0], other=a[1]), 'vact 1')], None),
    # the number asked for when an instance is first drawn: of its actor, of none, or not at all (a number already, no pair, no
    # world), then its pose (0x004CEAF0), left out when it is made (bit 27)
] + [(WATER + [T1, 'vactors 1'] + LIGHTS + ['venv 0 1 0', 'venv 1 1 0', 'vb 168 1', actor(1, kind=1, room=2)] + ops, None) for ops in (
    ['vpair 2 400001', flags(SLOT | ASK | POSED | MADE), 'vdraw 0', flags(SLOT | ASK | POSED | MADE), 'vdraw 1'],
    ['vpair 2 800001', flags(SLOT | ASK | POSED | MADE), 'vdraw 0'],
    ['vpair 1 0', flags(SLOT | ASK | POSED | MADE), 'vdraw 0'],
    ['vpair 0 0', flags(SLOT | ASK | POSED | MADE), 'vdraw 0'],
    ['vactors 0', 'vpair 2 400001', flags(SLOT | ASK | POSED | MADE), 'vdraw 0'],
    ['vpair 2 400001', 'vi 15c 0', flags(SLOT | ASK | POSED | MADE), 'vdraw 0'])] + [
    (WATER + [T1, 'vactors 1'] + LIGHTS + ['vb 168 1', 'vpair 2 400001', 'vdraw 0'], 'notported@4ceaf0'),
    (WATER + [T1, 'vb 168 0', 'vdraw 1', 'vb 168 1', 'venv 0 1 0', 'venv 1 1 0', flags(SLOT | MADE), 'vdraw 1'],
     'notported@4ceaf0'),
]

COLORS = ['venv 0 4 ff000000 ff102030 80ffffff 0', 'venv 1 3 ff808080 ff0000ff 40a0b0c0']


def color(s, now, asked=0xFF, first=0, taken=0, of=0, step=0.0, word=0xFF204060):
    return 'vco %d %x %x %x %x %x %s %x' % (s, now, asked, first, taken, of, bits(step), word)


COLOR_CASES = [
    # a change of color: in twenty steps, in none, in more than are counted; forced; the place past its list, or below 0; a
    # step that is negative, huge or a NaN; the last step; nothing asked for
    (WATER + [T1] + COLORS + [color(0, 0, 1), color(1, 0, 2)] + ['vstep 0'] * 23 + [color(0, 1, 0), color(1, 2, 0)] +
     ['vstep 0'] * 22 + [color(0, 0, 2), color(1, 1, 1), 'vstep 1', 'vstep 0', 'vstep 1', 'vsteps 0', color(0, 0, 2), 'vstep 0',
                         'vsteps 1', color(0, 0, 3), color(1, 2, 0), 'vstep 0', 'vstep 0', 'vsteps ffffffff', color(0, 0, 1),
                         'vstep 0', 'vsteps 3', color(0, 0, 0x7F), color(1, 0, 3), 'vstep 0', 'vstep 0', 'vstep 0', 'vstep 0',
                         color(0, 0x80, 0xFE), color(1, 0x80, 0x80), 'vstep 1'] +
     [op for s in (0.05, -0.05, 0.5, 1e30, NAN, INF, -INF, 0.0, 0.25) for t in (1, 3) for op in (
         color(0, 1, taken=t, of=9, step=s), color(1, 2, taken=t, of=9, step=s, word=0x01FE00FF), 'vstep 0')] +
     [color(0, 1, taken=9, of=9, step=0.1), color(1, 0, taken=0xFFFFFFFF, of=0xFFFFFFFF, step=0.1), 'vstep 0'], None),
    (WATER + [T1, color(0, 1, of=2), 'vstep 0'], 'fault@26f0c8'),
    (WATER + [T1, color(0, 1), color(1, 1, of=2), 'vstep 0'], 'fault@26f000'),
    (WATER + [T1, 'vb 168 1', flags(SLOT | POSED | MADE), 'vnone 4', 'vdraw 0'], 'fault@26ef2c'),
    (WATER + [T1, 'vb 168 1', flags(SLOT | POSED | MADE), 'vnone 4', 'vback 8', 'vdraw 0'], 'fault@4d0640'),
]

MESH_CASES = [
    # which passes a mesh is drawn in, for each class: in view or not, each pass its instance's or not, the pass 7 by its bit;
    # type 0's pair: depth writes off or not, the instance solid, partly faded, faded out, NaN of both signs
    (WATER + [T1, 'vbits 0 5', 'vseen 0 1 7', 'vbits 0 fe', 'vseen 0 1 7', 'vb 168 80', 'vseen 0 1 7', 'vbits 0 5'] + [op for m in (0, 0x55, 0xFF) for v in (0, 1) for op in ['vb 168 %x' % m] + [o for i in range(3) for o in (
        'vme 0 %x 9c %d' % (i, v), 'vseen 0 %x 0' % i, 'vseen 0 %x 1' % i, 'vseen 0 %x 6' % i, 'vseen 0 %x 7' % i)]], None),
    (WATER + [T0, 'vb 168 1'] + ['vme %d %d 9c %d' % (l, i, i < 2) for l in (0, 1) for i in range(3)] + [
        op for f in (0x3F800000, 0x3F7FFFFF, 0, 0x80000000, 0xBF800000, 0x7FC00000, 0xFFC00000, 0x40000000) for d in (0, 1) for op in [
            'vi 154 %x' % f, 'vme 0 0 b0 %d' % d, 'vme 1 0 b0 %d' % d, 'vseen 0 0 0', 'vseen 1 0 0', 'vseen 0 2 0', 'vseen 1 2 0']], None),
    # a mesh brought up to date: its bit, its slot's byte (in either half, past the count, a slot not taken), its state's number
    # (the same, another, past a byte), its state's frame turned, and bit 8 of the state's flags as it comes into view or forced
    (WATER + [T1, view(1, 1, [(1, 0, 0, 50)]), 'vcull 1 0', 'vmesh 0 1 0', 'vflip 1 0', 'vmesh 0 1 0', 'vmade 0 0 1', 'vmesh 0 1 0',
              'vflip 1 1', 'vmade 0 1 1', 'vmade 1 0 1', 'vmesh 0 1 0', 'vmade 1 1 1', 'vmesh 0 2 0', 'vslot 1 1 0 0 0 1', 'vmesh 0 2 0',
              'vslot 1 1 0 1 0 1', 'vi 13c 5', 'vmesh 0 0 0', 'vi 13c 0', 'mcount 1 1 0', 'vmesh 0 0 0', 'mcount 1 1 1', 'vslotn 1 0 2', 'vmesh 0 2 0', 'vslotn 1 0 3', flags(MADE), 'vmesh 0 1 0'] +
     [op for n in (3, 3, 0x1F, 0x20, 0x7F, 0x80, 0xFF, 0x103, 0xFFFF, 0x8003, 0) for op in ('vst 0 20 %x' % n, 'vst 1 20 %x' % n,
                                                                             'vme 0 0 88 %x' % (n & 2), 'vmesh 0 0 0', 'vmesh 0 1 0')] +
     [op for f in (0x80, 0x81, 0x180, 0xFF7E, 1, 0) for c in (0, 1, 2, 0xFFFFFFFF) for op in (
         'vst 1 0 %x' % f, 'vst 1 1c %x' % c, 'vme 0 1 9c %d' % (c & 1), 'vmesh 0 1 0', 'vst 1 0 %x' % f, 'vmesh 0 1 1')] +
     ['vbits 0 0', 'vme 0 1 9c 1', 'vst 1 0 1', 'vmesh 0 1 0', 'vmesh 0 1 1', 'vbits 0 2', 'vst 1 0 0', 'vmesh 0 1 0'], None),
    (WATER + [T0, 'vbits 0 6', 'vmesh 0 0 0', 'vmesh 0 1 1', 'vmesh 0 2 0', 'vme 1 2 9c 0', 'vmesh 0 2 0', 'vmesh 1 0 0'], None),
    (WATER + [T1, 'vnone 2', 'vmesh 0 0 0'], 'fault@171110'),
    (WATER + [T1, 'vnone 6', 'vmesh 0 0 0'], 'fault@171188'),
    (WATER + [T1, 'vnone 7', 'vmesh 0 0 0'], 'fault@1711c8'),
    (WATER + [T1, 'vnone 7', 'vseen 0 0 7'], 'fault@5234d4'),
    # a mesh put in the list, with the lock and without, and one too many
    (WATER + [T1, 'vput 0 1 0', 'vput 0 0 1', 'vdrawn 1ff', 'vput 0 2 1', 'vput 0 1 0', 'vput 0 1 1', 'vdrawn 200', 'vdrawn 1',
              'vput 0 1 1'], None),
    (WATER + [T1, 'vnone 3', 'vput 0 0 0'], 'fault@12f8b0'),
    (WATER + [T1, 'vnone 3', 'vput 0 0 1'], 'fault@10c0cc'),
]


def frame(where, t, *ops):
    """An instance drawn for the first time, then the next frames, by `ops`."""
    return where + [t] + COLORS + [flags(SLOT | POSED | MADE), 'vpick 1', 'vdraw 0'] + list(ops)


HAS = SLOT | MADE   # an instance of WaterFlowB1Ea's with nothing asked for and its pose left alone when `update` is 0
DRAW_CASES = [
    # the frame an instance appears, the next, one hidden, then back; a mesh out of view, one always drawn (+0x9D), each with bit
    # 27 or not; both types, with and without a second list of meshes
    (frame(WATER, t, 'vpick 2', 'vdraw 0', 'vb 30 0', 'vpick 3', 'vdraw 1', 'vb 30 1', 'vpick 4', 'vdraw 0', 'vdrawn 0',
           view(1, 1, [(0, 1, 0, 15)]), 'vcull 1 0', 'vpick 5', 'vdraw 0', 'vme 0 0 9d 1', 'vpick 6', 'vdraw 0', flags(HAS | POSED),
           'vdraw 1', 'vbits 0 0', 'vdraw 0', 'vb 168 40', 'vdraw 0'), None) for t in (T1, T0)] + [
    (frame(WATER, T0, 'vi 154 3f000000', 'vpick 2', 'vdraw 0', 'vme 1 1 b0 1', 'vi 154 3f800000', 'vpick 3', 'vdraw 0',
           'vme 0 0 b0 1', 'vme 1 2 9d 1', 'vpick 4', 'vdraw 0', 'vme 0 2 9d 1', 'vbits 0 0', 'vdraw 0'), None),
    (frame(WATER, T1, 'mtwin 1', 'mtwin 0 2', 'vpick 2', 'vdraw 0', 'mnomesh', 'vdraw 0', 'mtwin 0 0', 'vdraw 0'), None),
    (frame(SAND, T1, 'vpick 2', 'vdraw 0'), None),
    (frame(FRESCO, T2, 'vpick 2', flags(SHADOW | MADE), 'vdraw 0'), None),
    # its colors: each combination of the bits that keep its states' first and second color, the change asked for (bit 14), the
    # render singleton's bit 3 (back to the first color), and whether both are the first color (bit 18)
    (frame(WATER, T1, *[op for keep in (0, KEEP1, KEEP2, KEEP1 | KEEP2) for show in (0, SHOW) for back in (0, 8, 0xF7) for op in (
        flags(HAS | keep | show | (FIRST if back else 0)), 'vback %x' % back, 'vb 169 1', color(0, 1, 2), color(1, 2, 0xFF, first=1),
        'vst 0 24 11223344', 'vst 0 28 a5667788', 'vdraw 0')]), None),
    (frame(WATER, T1, *[op for a in (0, 1) for b in (0, 1) for op in (
        flags(HAS), 'vb 169 1', color(0, 2, first=a), color(1, 2, first=b), 'vdraw 0')],
           flags(HAS | SHOW), 'vst 0 4 0', 'vdraw 0', 'vst 0 4 3'), None),
    # the parts that face the camera: not asked for by its skeleton's byte, asked for, no skeleton
    (frame(SAND, T1, flags(HAS | FACES), 'vskelf 0', 'vdraw 0', flags(HAS | FACES), 'vskelf fe', 'vdraw 0', flags(HAS | FACES),
           'vskelf 1', 'vdraw 0'), 'notported@3fa428'),
    (frame(WATER, T1, flags(HAS | FACES), 'vnone 0', 'vdraw 0'), 'fault@4d07d8'),
    (WATER + [T1, 'vb 168 40', flags(HAS), 'vbits 0 0', 'vnone 3', 'vdraw 0'], 'fault@4d0630'),
]

CASES = HOLDER_CASES + PASS_CASES + LIGHT_CASES + COLOR_CASES + MESH_CASES + DRAW_CASES
CASES = [c for first in (WATER, SAND, FRESCO) for c in CASES if c[0][:len(first)] == first]   # a boot for each model


@test('startup_model_cull', sources=startup_run.SOURCES + ME)
def model_cull(c):
    startup_run.run(c, 'startup_model_cull', [(NORMAL, o, s) for o, s in CASES], functions=FUNCTIONS, dead=DEAD,
                    start=[WATER, SAND, FRESCO])


WORK_FUNCTIONS = [(0x00232F40, 356), (0x001B7E40, 276)]
# the holder's own lock, an address in it, is never null; a mesh's byte read with its place checked again, inline
WORK_DEAD = [(0x00233004, 'failed'), (0x00233024, 'failed'), (0x001B7EF0, 'failed'), (0x001B7EF8, 'held'), (0x001B7EFC, 'failed')]


@test('startup_culling_thread', sources=startup_run.SOURCES + ME)
def culling_thread(c):
    """The Culling thread's work (0x00232F40, 0x001B7E40): by direct calls on halves handed over in every way, and by the thread
    itself (0x0025ED4C) under the kernel both sides share, the main thread holding each of the locks it waits for."""
    startup_run.run(c, 'startup_culling_thread', [(NORMAL, o, s) for o, s in WORK_CASES], functions=WORK_FUNCTIONS, dead=WORK_DEAD, start=WATER)
