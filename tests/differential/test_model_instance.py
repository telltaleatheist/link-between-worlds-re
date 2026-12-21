"""A model's instances (src/game/graphics/model_instance.h; docs/bch.md, "A model's instances"): 0x002C2D00 called
alone on both sides once a .bch file is created whole, with the render manager and the render singleton made, and
every block it makes and every word it writes in the model, the render singleton and the render holder compared byte
for byte (tests/objects/instance_image.h), against the original in Unicorn after main and the run."""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import (BOWA, BOWR, DEFAULT, HOOK, FILTER, LUT, ME as BCH, MINI, NORMAL, REGION, SAND, full,  # noqa: E402
                           placed, words)

ME = ['tests/differential/test_model_instance.py'] + BCH
# the render task's manager and singleton (its constructor's last part stood in for), then the default shader and the
# LUT file, as 0x00505094 loads them, and the manager's uniform record for each of the default shader's 60 (0x0050525C)
BASE = (['run'] + REGION + ['rtask 200000', 'rgx 1', 'rmk', 'rcfg 40', 'rsing 0'] + full(DEFAULT, dev='a0') +
        ['bmgr s'] + full(LUT, dev='a0') + ['bmgr l', 'rtab 3c'] + ['runi %x %x' % (k, k) for k in range(0x3C)])

# 0x002C2D00 and what it calls that this story ports: the type 1 instance's constructor, init, setLayer and helpers,
# the meshes, the shadow slot, the render singleton's list and pool, the name lookup; then show, attach, state words
FUNCTIONS = [(0x002C2D00, 648), (0x004D08D4, 392), (0x004CE0BC, 1036), (0x004CF230, 100), (0x004CE738, 48),
             (0x001712B4, 604), (0x003714B4, 44), (0x0026F124, 72), (0x0026F0F0, 0x0026F124 - 0x0026F0F0),
             (0x003FA4B8, 52), (0x0048C258, 200), (0x00429EB4, 48), (0x0023328C, 228), (0x001329C4, 92),
             (0x001300D4, 96), (0x00504CC0, 136), (0x00533400, 240), (0x004CF478, 156), (0x004CE68C, 172),
             (0x00584CA8, 32)]

# Not reached, each for the reason given (docs/bch.md, "A model's instances"):
WAIVE = (
    # 0x002C2D00: the instance's node in its model's list (+0x3C) already in a list (+0x48): type 1's constructor
    # clears +0x48, and its init and setLayer do not set it (nor type 2's init; type 0 is not ported)
    [(0x002C2F40, 'held'), (0x002C2F44, 'failed')] + [(a, 'run') for a in range(0x002C2F48, 0x002C2F5C, 4)] +
    # 0x004CE0BC: the meshes' buffer is made with room for every mesh, so it is never full; past 0x002335E0, not ported
    [(0x004CE1FC, 'held')] + [(a, 'run') for a in range(0x004CE378, 0x004CE408, 4)] +
    # 0x004CF230: the mesh number is always below the count it loops to
    [(0x004CF258, 'failed'), (0x004CF25C, 'held'), (0x004CF260, 'failed')] +
    # 0x001712B4: the slot number loops 0 to 6, below 7; +0x88 is cleared just before both reads of it
    [(0x00171320, 'failed'), (0x00171360, 'held'), (0x00171364, 'failed'), (0x001714A0, 'held'),
     (0x001714A4, 'failed')] +
    # 0x0048C258: a forward pass starts below its end, and a backward pass runs only past its start
    [(0x0048C284, 'held'), (0x0048C2D4, 'held')] +
    # 0x0023328C: the slot number is always below the count (found below it, or the old count before one more)
    [(0x002332DC, 'failed'), (0x002332E0, 'failed'), (0x002332E4, 'held'), (0x00233324, 'held'),
     (0x00233330, 'failed'), (0x00233334, 'failed'), (0x00233338, 'failed'), (0x0023333C, 'held')] +
    # 0x001329C4: its one caller here passes the instance just made, not null and in no list
    [(0x001329CC, 'failed'), (0x001329D0, 'held'), (0x001329E0, 'held'), (0x001329E4, 'failed')] +
    [(a, 'run') for a in range(0x001329E8, 0x00132A00, 4)] +
    # 0x001300D4: the free list holds as many slots as the array has room, so a slot is free while there is room
    [(0x001300F8, 'held'), (0x00130118, 'held')] +
    # 0x00504CC0: the type record's guard is never held by another thread here; the test's stand-in resources answer
    # every type check, so a resource of the name that is not a .bch file's is not made
    [(0x00504CF0, 'held'), (0x00504D28, 'failed')] +
    # 0x00533400: a name of more than 0x40000 characters
    [(0x005334B0, 'failed')])

HOLDER = ['rhold', 'rreset 1']   # the render holder, its shadow slots' arrays made

CASES = [
    # the start-up's filter: type 1, mode 1, the model's own states (+0x38 1), layer 0xF0; then its state words, shown
    # and hidden, and an attachment attached twice
    (BASE + full(FILTER) + ['minst 1 1 1 f0 0 0', 'mword 0 0', 'mword 0 2', 'mshow 1', 'mshow 0', 'mshow 0',
                            'mshow 1', 'mattach 0 0', 'mattach 0 0'], None),
    # attachments: to a mesh the instance does not have; one marked attached with no list, one in a list not marked
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mattach 0 5'], 'fault@4ce6ac'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mattflag 0 1', 'mattach 0 0', 'mattflag 0 0', 'mattach 0 0'],
     None),
    # shown again with no pool slot (the pool full when it was made), hidden with no slot; hidden with +0x164's bits 1
    # to 5 not all set (its slot not marked to go)
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mslot 1ff', 'minst 1 1 1 0 0 0', 'mshow 0', 'mshow 1'], None),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mflags 3c', 'mshow 0'], None),
    # states of its own: +0x38 0, or +0x38 1 with flag bit 0
    (BASE + full(FILTER) + ['minst 1 1 0 0 0 0', 'minst 1 1 1 0 1 0'], None),
    # found by name in the root's current slot (a loaded file's resource has an empty name): by the model's name; a
    # name no model has (none has the resource's empty name either); a name no resource in the slot has
    (BASE + full(FILTER) + ['lslot 0 l', 'minst 1 1 1 0 0 n - BlackFilter'], None),
    (BASE + full(FILTER) + ['lslot 0 l', 'minst 1 1 1 0 0 n - Nothing'], 'fault@2c2d90'),
    (BASE + full(FILTER) + ['lslot 0 l', 'minst 1 1 1 0 0 n - -'], 'fault@2c2d90'),
    (BASE + full(FILTER) + ['lslot 0 l', 'minst 1 1 1 0 0 n %s BlackFilter' % FILTER], 'fault@53340c'),
    # by a model's own name (the file's characters), its first model's not it, twice (the type check set up once);
    # in a resource whose models are not made yet (none)
    (BASE + full(HOOK) + ['lslot 0 l', 'minst 1 1 1 0 0 n - =1', 'minst 1 1 1 0 0 n - =2'], None),
    (BASE + placed(FILTER) + ['lslot 0 l', 'minst 1 1 1 0 0 n - Nothing'], 'fault@2c2d90'),
    # an instance's model and states shared (its source, +0x14): the model's own states, then states of its own;
    # states given (+0x34), and a skeleton given (+0x30)
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'minst 1 1 0 0 0 i', 'minst 1 1 1 0 0 i', 'minst 1 1 1 0 0 0 s',
                            'minst 1 1 1 0 0 0 k', 'minst 1 1 0 0 0 i s k'], None),
    # no room: for the states built, for the skeleton, and for an instance of each type (its states and skeleton
    # given)
    (BASE + full(FILTER) + ['lfill 4', 'minst 1 1 0 0 0 0'], 'fault@566a74'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 10', 'minst 1 1 1 0 0 0 s'], 'fault@566394'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 100', 'minst 0 1 1 0 0 0 s k'], 'fault@2c2eec'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 100', 'minst 1 1 1 0 0 0 s k'], 'fault@2c2eec'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 100', 'minst 2 1 1 0 0 0 s k'], 'fault@2c2eec'),
    # room for the instance and less: for the model's bits (one byte, copied with no block: 0x0010E3C4's byte store);
    # for the world pair, with no object at 0x00706E20 and with one; for the pair but not every mesh
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 190', 'minst 1 1 1 0 0 0 s k'], 'fault@10e408'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 1a0', 'minst 1 1 1 0 0 0 s k'], None),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mworld 1', 'lfill 1a0', 'minst 1 1 1 0 0 0 s k'], 'fault@4ce158'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 1b0', 'minst 1 1 1 0 0 0 s k'], None),
    # a skinned model with a shadow slot (mode 0, the holder made); a file of five models, its meshes sorted
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'minst 1 0 0 0 0 0'], None),
    # BowA's model record is at 0x1DC in its file (test_bch_file.py): a bone of flags 0x10000 (its first, at 0x324);
    # the record's byte 0 with bit 2 (0x002335E0's slot, not ported), with no heap given and with one; no meshes
    (BASE + full(BOWA, (0x326, 1)) + ['minst 1 1 1 0 0 0'], None),
    (BASE + full(BOWA, (0x1DC, 6)) + ['minst 1 1 1 0 0 0'], 'notported@2335e0'),
    (BASE + full(BOWA, (0x1DC, 6)) + ['minst 1 1 1 0 0 0 h'], 'notported@2335e0'),
    (BASE + full(BOWA, *words(0x220, 0)) + ['minst 1 1 1 0 0 0'], None),
    # the object at 0x00706E20: with no object at +0x3DBDC, with one of +0x23 0 and of +0x23 2
    (BASE + full(FILTER) + ['mworld 1', 'minst 1 1 1 0 0 0', 'mworld 2 0', 'minst 1 1 1 0 0 0', 'mworld 2 2',
                            'minst 1 1 1 0 0 0'], None),
    # the render singleton's pool full (0x200 slots); the holder's shadow slots: a slot let go taken again (in the first
    # half; the second has none free), then both halves full (0x140 each)
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mslot 1ff', 'mslot 1'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mclaim 2', 'mfree 0 1', 'mclaim 1', 'mclaim 13e', 'mclaim 1',
                                   'minst 1 0 1 0 0 0'], None),
    # mode 0 with a model of no radius (no shadow slot claimed): BowA with its shape's box named other than "OBBox"
    (BASE + HOLDER + full(BOWA, (0x619, 0x58)) + ['minst 1 0 1 0 0 0'], None),
    # the shadow mode set for all: 0 over an instance's 1 (a slot claimed), 1 over an instance's 0 (none)
    (BASE + HOLDER + full(BOWA) + ['mmode 0', 'minst 1 1 1 0 0 0', 'mmode 1', 'minst 1 0 1 0 0 0'], None),
    (BASE + full(HOOK) + ['minst 1 1 1 0 0 %x' % k for k in range(3)], None),
    (BASE + full(BOWR) + ['minst 1 1 1 0 0 0'], None),
    # meshes out of order, by their layers (byte +6): HookshotR's model 0's three (at 0x3DC, 0x414 and 0x44C) as 3, 1,
    # 2, and BowR's two (0x310, 0x348) as 1, 0; dgn_MiniCommon's twelve, with dgn_SandCommon's textures
    (BASE + full(HOOK, (0x3E2, 3), (0x41A, 1), (0x452, 2)) + ['minst 1 1 1 0 0 0'], None),
    (BASE + full(BOWR, (0x316, 1)) + ['minst 1 1 1 0 0 0'], None),
    (BASE + placed(SAND) + ['bfall 1'] + full(MINI) + ['minst 1 1 1 0 0 0'], None),
    # a mesh whose material (BowA's mesh at 0x2C8: +0) is past the model's one
    (BASE + full(BOWA, (0x2C8, 1)) + ['minst 1 1 1 0 0 0'], 'fault@171420'),
    # no render singleton: its lock is read through null (in 0x0010C0B8)
    ([o for o in BASE if o != 'rsing 0'] + full(FILTER) + ['minst 1 1 1 0 0 0'], 'fault@10c0cc'),
    # type 0 stops where its own code is not ported; type 2's instance made (its constructor 0x002C1754) and its init
    # stopped at the filter's texture, as in startup_model_instance_two; a type past 2 has no instance
    (BASE + full(FILTER) + ['minst 0 1 1 0 0 0'], 'notported@2c3b70'),
    (BASE + full(FILTER) + ['mbb18 3 4', 'minst 2 1 1 0 0 0'], 'fault@2c13f4'),
    (BASE + full(FILTER) + ['minst 3 1 1 0 0 0'], 'fault@2c2eec'),
    # the heap with one free block of 0x2B8 bytes (+ its header): a mesh's draw fits and its links (0x14) do not; then the
    # skinned model's weights have no room either
    (BASE + full(HOOK) + ['minst 1 1 1 0 0 0', 'lhold 2b8'] + ['lfill 0'] * 8 + ['lrel', 'minst 1 1 1 0 0 0 s k'],
     'fault@3fa4dc'),
]


@test('startup_model_instance', sources=startup_run.SOURCES + ME)
def model_instance(c):
    startup_run.run(c, 'startup_model_instance', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
