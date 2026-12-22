"""Model instances of type 2 (0x002C1754 and its +0x1C 0x002C1294, src/game/graphics/model_instance2.cpp; docs/bch.md,
"Type 2"): 0x002C2D00 called alone on both sides for type 2, on the painting's model (World/Actor/FrescoBase.bch, read
from the player's own archive ActorCommon.szs), with the render manager and the render singleton made and an object at
0x0070BB18, and every block it makes and every word it writes in the instance, the model, its file, its states, the
render singleton and the render holder compared byte for byte (tests/objects/instance_image.h), against the original in
Unicorn after main and the run."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, FILTER, HOOK, MINI, NORMAL, SAND, full, placed  # noqa: E402
from test_model_instance import BASE, ME as INSTANCE  # noqa: E402

ME = ['tests/differential/test_model_instance_two.py'] + INSTANCE
FRESCO = 'World/Actor/FrescoBase.bch'
ACTORS = ['brec 2 ActorCommon.szs']   # the archive the painting's model is in, as boot record 2


def fresco(*pokes):
    return ACTORS + full(FRESCO, *pokes, dev='a2')


# the constructor and init of type 2, its meshes' constructor, the passes' constructor, the state number and the
# object at 0x0070BB18's answer (the leaves they call are compared alone: gr_vertex_commands, instance_two_leaves)
FUNCTIONS = [(0x002C1754, 1784), (0x002C1294, 508), (0x002C1490, 176), (0x002C126C, 40), (0x004CE804, 448),
             (0x00522DDC, 36)]

# Not reached, each for the reason given (docs/bch.md, "Type 2"):
WAIVE = (
    # the constructor: the pass number loops 0 and 1, below 2 (the inlined bounds checks)
    [(0x002C18A4, 'failed'), (0x002C18AC, 'failed'), (0x002C1A90, 'failed'), (0x002C1A98, 'failed'),
     (0x002C1DB4, 'failed'), (0x002C1E3C, 'held')] +
    # the array constructor (0x00100118) gives back the block it is given, which was checked just before
    [(a, 'failed') for a in (0x002C18E4, 0x002C18E8, 0x002C1920, 0x002C1924, 0x002C195C, 0x002C1960)] +
    # the vertex object is made just before: its word count is 0 and no constant is set
    [(0x002C1AB0, 'held'), (0x002C1CB0, 'failed')] + [(a, 'run') for a in range(0x002C1CB4, 0x002C1CC4, 4)] +
    # the floats' guard (0x00100174) answers 0 only when another thread made them meanwhile
    [(0x002C1B24, 'held')] +
    # the list is of fixed length, 16-byte aligned without padding; it has commands, 0x228 among them
    [(0x002C1CE0, 'failed')] + [(a, 'run') for a in range(0x002C1CE4, 0x002C1D20, 4)] +
    [(a, 'held') for a in (0x002C1CF4, 0x002C1D00, 0x002C1D08, 0x002C1D18)] +
    [(0x002C1D8C, 'held'), (0x002C1DD8, 'failed')] +
    # init: a model with no materials faults in its meshes' constructor (0x001712B4) first
    [(0x002C12E4, 'failed'), (0x002C12E8, 'failed'), (0x002C12EC, 'held')] +
    # the models tested (FrescoBase, BowA, HookshotA's three, dgn_MiniCommon): no material's third texture word
    # (+0x150) is set; every first shape's commands start with 0x2B0's
    [(0x002C1360, 'failed')] + [(a, 'run') for a in range(0x002C1364, 0x002C1370, 4)] +
    [(0x002C13C8, 'failed')] + [(a, 'run') for a in range(0x002C13CC, 0x002C13E0, 4)] +
    # the meshes' constructor: the type object's guard as above; the mesh's instance (+0x8C) is the instance making it,
    # of type 2
    [(0x002C14E4, 'held'), (0x002C1504, 'held'), (0x002C151C, 'failed'), (0x002C1520, 'run')] +
    # 0x004CE804: its only caller ported gives each instance one number, below 0x10000, where +0x15C starts at -1,
    # and 0 as the third argument; a set of no states needs a model with no materials (above); the set it takes is
    # never at address 0, and the one with the number is the one just found or numbered
    [(0x004CE80C, 'held'), (0x004CE810, 'held'), (0x004CE878, 'held'), (0x004CE950, 'held'),
     (0x004CE890, 'held'), (0x004CE894, 'held'), (0x004CE96C, 'held'), (0x004CE970, 'held'),
     (0x004CE8B8, 'failed'), (0x004CE8BC, 'run'), (0x004CE92C, 'failed')])

T2 = 'minst 2 1 1 0 0 0'   # type 2, mode 1, the model's own states (+0x38 1)
T2OWN = 'minst 2 1 0 0 0 0'   # states of its own

CASES = [
    # the painting's model, its own states (+0x38 1): the state number 5; then 7, then 9 (each set numbered in turn),
    # then 7 again (a set has it)
    (BASE + fresco() + ['mbb18 3 5', T2, 'mbb18 3 7', T2, 'mbb18 3 9', T2, 'mbb18 3 7', T2], None),
    # states of its own, numbered 5 and again 5
    (BASE + fresco() + ['mbb18 3 5', T2OWN, T2OWN], None),
    # the number 3 when the object has no +0xF74, or its +0xF74 no +0x14; the number 0 (the instance's own already)
    (BASE + fresco() + ['mbb18 1', T2, 'mbb18 2', T2OWN, 'mbb18 3 0', T2, T2OWN], None),
    # no object at 0x0070BB18
    (BASE + fresco() + ['mbb18 0', T2], 'fault@522ddc'),
    # other models: a material with no first texture (the filter's: read through null), one whose +0xC4 is 0.0
    # (BowA's), the hookshot's three models, and the twelve materials of dgn_MiniCommon (with dgn_SandCommon's textures)
    (BASE + full(FILTER) + ['mbb18 3 4', T2], 'fault@2c13f4'),
    (BASE + full(BOWA) + ['mbb18 3 4', T2, T2OWN], None),
    (BASE + full(HOOK) + ['mbb18 3 4'] + ['minst 2 1 %d 0 0 %x' % (o, k) for k in range(3) for o in (1, 0)], None),
    (BASE + placed(SAND) + ['bfall 1'] + full(MINI) + ['mbb18 3 6', T2, T2OWN, 'mbb18 3 8', T2, T2OWN], None),
    # no materials (the painting's count at 0x274 made 0: its mesh's material is past them); its first shape's
    # commands none (their count at 0x4DC)
    (BASE + fresco((0x274, 0)) + ['mbb18 3 5', T2], 'fault@1713c8'),
    (BASE + fresco((0x4DC, 0)) + ['mbb18 3 5', T2], None),
    # its first texture's commands without 0x85's (the register at 0xBE4 made 0x84), without 0x82's (0xBD4 made 0x81),
    # without either, and none (their count at 0x550)
    (BASE + fresco((0xBE4, 0x84)) + ['mbb18 3 5', T2], None),
    (BASE + fresco((0xBD4, 0x81)) + ['mbb18 3 5', T2], None),
    (BASE + fresco((0xBE4, 0x84), (0xBD4, 0x81)) + ['mbb18 3 5', T2], None),
    (BASE + fresco((0x550, 0)) + ['mbb18 3 5', T2], None),
    # room in the heap for less and less: the instance alone; and its three arrays' object; and its indices; and each
    # pass's arrays in turn; and the first pass's commands
    # the second instance (its states and skeleton the first's) with room in the heap for less and less: none for the
    # three arrays' object (its indices then none either: written at address 0); none for the indices; room running
    # out among each pass's arrays (each then left with none); none for the first pass's commands, or the second's
    # (copied to address 0); none for a mesh's draw, which the instance then lacks
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 230', T2 + ' s k'], 'fault@2c1878'),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 264', T2 + ' s k'], 'fault@2c1878'),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 1160', T2 + ' s k'], None),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 1e10', T2 + ' s k'], None),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 2690', T2 + ' s k'], None),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 2800', T2 + ' s k'], 'fault@10e4d8'),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 2a00', T2 + ' s k'], None),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 3400', T2 + ' s k'], None),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 4200', T2 + ' s k'], 'fault@10e4d8'),
    (BASE + fresco() + ['mbb18 3 5', T2, 'lfill 4600', T2 + ' s k'], None),
    # the root's current heap none (the current heap used, not set), and slot 0's
    (BASE + fresco() + ['mbb18 3 5', 'lch 0', T2, 'lch r', T2], None),
]


@test('startup_model_instance_two', sources=startup_run.SOURCES + ME)
def model_instance_two(c):
    startup_run.run(c, 'startup_model_instance_two', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE,
                    functions=FUNCTIONS)
