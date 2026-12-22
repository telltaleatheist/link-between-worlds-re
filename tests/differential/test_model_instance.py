"""A model's instances (src/game/graphics/model_instance.h; docs/bch.md, "A model's instances"): 0x002C2D00 called
alone on both sides once a .bch file is created whole, with the render manager and the render singleton made, and
every block it makes and every word it writes in the model, the render singleton and the render holder compared byte
for byte (tests/objects/instance_image.h), against the original in Unicorn after main and the run."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import (BOWA, BOWA_LIST, BOWR, DEFAULT, HOOK, FILTER, LUT, ME as BCH, MINI, NORMAL,  # noqa: E402
                           REGION, SAND, full, placed, words)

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
             (0x00584CA8, 32),
             # type 0's init, layer and draws; the culling slots and the culling (ALBW-241)
             (0x002C3B70, 556), (0x002C3DA4, 272), (0x002C3D9C, 8), (0x00330D98, 472), (0x002335E0, 584),
             (0x001B8048, 120), (0x001B7F54, 244), (0x00522FA4, 280), (0x00566D08, 288), (0x00566E28, 328),
             (0x00567198, 1008), (0x005688C0, 244)]

# Not reached, each for the reason given (docs/bch.md, "A model's instances"):
WAIVE = (
    # 0x002C2D00: the instance's node in its model's list (+0x3C) already in a list (+0x48): the constructors clear
    # +0x48, and the inits and setLayers do not set it
    [(0x002C2F40, 'held'), (0x002C2F44, 'failed')] + [(a, 'run') for a in range(0x002C2F48, 0x002C2F5C, 4)] +
    # 0x004CE0BC: the meshes' buffer is made with room for every mesh, so it is never full
    [(0x004CE1FC, 'held')] +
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
    [(0x005334B0, 'failed')] +
    # 0x004CE0BC's culling branch: 0x002335E0 always answers a slot (the first half's), so it is never below 0 and bit
    # 25 is always set; the init sets +0x164 to 0x0080003E before it, so bit 12 is clear
    [(0x004CE380, 'held'), (0x004CE3A4, 'held'), (0x004CE3B8, 'held')] +
    # 0x002C3B70 and 0x00330D98: the flags' counts (+0xB4, +0xBC) are the materials' count, and a draw's material is
    # below it (0x001712B4 faults first otherwise, case 'fault@171420'); the lists are made with room for every mesh
    [(0x002C3C60, 'failed'), (0x002C3C64, 'failed'), (0x002C3C68, 'held'), (0x002C3C84, 'failed'),
     (0x002C3C88, 'failed'), (0x002C3C8C, 'held'), (0x002C3CA8, 'held'), (0x002C3CCC, 'held'), (0x00330DD4, 'failed')] +
    # 0x002C3DA4: it loops below +0x178's count, and +0x184's is the same (0x002C3B70 pushes to both together)
    [(0x002C3DDC, 'failed'), (0x002C3DE0, 'held'), (0x002C3DE4, 'failed'), (0x002C3E0C, 'failed'),
     (0x002C3E10, 'held'), (0x002C3E14, 'failed'), (0x002C3E3C, 'failed'), (0x002C3E40, 'held'),
     (0x002C3E44, 'failed'), (0x002C3E78, 'failed'), (0x002C3E7C, 'held'), (0x002C3E80, 'failed')] +
    # 0x002335E0: its one caller always gives a heap (the current one when +0x28 is null); the second half is reached
    # only from the loop's end (r5 1); the search only reads below the count, its answer is never -1 and always below
    # the count
    [(0x002335FC, 'held'), (0x00233600, 'held'), (0x00233804, 'held'), (0x002336A4, 'held'), (0x002336B0, 'held'),
     (0x002336B4, 'held'), (0x00233620, 'failed'), (0x00233624, 'held'),
     (0x00233658, 'failed'), (0x0023365C, 'failed'), (0x00233660, 'held')] +
    # no room for the runs (0x00566E28 from address 0) or the bytes (0x002335E0): with the heap's one free block
    # probed from 0x2C0 to 0x6C0 bytes (0x10 apart near the edge), the boxes (0xF0 bytes) had no room up to 0x4F0 and
    # every block of both halves found room from 0x500 on, the smaller blocks fitting where the boxes did not
    [(0x00566E9C, 'held'), (0x0023374C, 'held'), (0x00233770, 'failed'), (0x002337CC, 'held')] +
    # 0x001B7F54: the init calls it right after 0x001B8048 took the entry for the instance
    [(0x001B7F84, 'held'), (0x001B7F9C, 'held')] +
    # 0x00567198: whether a node is inside is 0 or 1, never below 0; a run is extended only below a node a plane
    # crossed, so the second part always has planes
    [(0x0056734C, 'failed'), (0x005674E0, 'failed'), (0x0056740C, 'held')])

HOLDER = ['rhold', 'rreset 1']   # the render holder, its shadow slots' arrays made
# models with culling trees (bit 2 of their record's byte 0, docs/bch.md "A model's culling trees"), each in an
# archive with no names: WaterFlowB1Ea's three meshes (one of seven nodes and four segments), vr_Black's one
WATER = 'World/Actor/WaterFlowB1Ea.bch'
VR_BLACK = 'World/Actor/vr_Black.bch'
# 'mbox' and 'mcull' (startup_resload.py) on WaterFlowB1Ea's mesh 1, whose tree is: node 0 the root (children 1 and
# 2, its four segments), 1 a leaf (segment 0), 2 (children 3 and 4, segments 1 to 3), 3 a leaf (1), 4 (children 5 and
# 6, segments 2 and 3), 5 and 6 leaves (2, 3); each node's box drawn over x, the same 0 to 10 in y and z; meshes 0 and
# 2 have one node each
NAN = float('nan')


def fbits(*values):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', v))[0] for v in values)


TREE_X = [(0, 10), (0, 5), (5, 10), (5, 7), (7, 10), (7, 8), (9, 10)]
BOXES = (['mbox %d 1 %d %s' % (h, n, fbits(x0, 0, 0, x1, 10, 10)) for h in (0, 1) for n, (x0, x1) in enumerate(TREE_X)] +
         ['mbox 0 %d 0 %s' % (m, fbits(0, 0, 0, 1, 1, 1)) for m in (0, 2)])   # meshes 0 and 2: one node each


def cull(box=None, planes=(), half=0, mesh=1):
    """'mcull' through a view of `box` (six floats, or none) and `planes` (up to six of four floats)."""
    b = box or (0, 0, 0, 0, 0, 0)
    p = [v for pl in planes for v in pl] + [0.0] * (24 - 4 * len(planes))
    return 'mcull %d %d %d %d %s %s' % (half, mesh, 1 if box else 0, len(planes), fbits(*b), fbits(*p))


# The box test against each node, each of its six compares both ways, before a run is found (the first part of
# 0x00567198) and while one is extended (the second): with a plane across every node (y at 5) and a box over 0 to 10,
# each view's nodes drawn so that one compare leaves each out ('in' passes, 'x<' lies below the box in x, 'x>' above...)
SIDES = {'in': (0, 0, 0, 10, 10, 10), 'x<': (-5, 0, 0, -1, 10, 10), 'x>': (11, 0, 0, 12, 10, 10),
         'y<': (0, -5, 0, 10, -1, 10), 'y>': (0, 11, 0, 10, 12, 10), 'z<': (0, 0, -5, 10, 10, -1),
         'z>': (0, 0, 11, 10, 10, 12),
         # touching the box (y from 10), and touching the plane from below (y to 5): its far corner on it
         'y=': (0, 10, 0, 10, 12, 10), 'p<': (0, 0, 0, 10, 5, 10)}
EDGE_VIEWS = [
    ['x<', 'x>', 'in', 'in', 'in', 'in'],   # before a run: nodes 1 and 2 out
    ['x<', 'in', 'y<', 'y>', 'in', 'in'],   # nodes 3 and 4
    ['x<', 'in', 'z<', 'in', 'z>', 'in'],   # nodes 3 and 5
    ['in', 'x<', 'in', 'in', 'in', 'in'],   # while extending one: node 2 by each compare, then 3, then 4
    ['in', 'x>', 'in', 'in', 'in', 'in'],
    ['in', 'in', 'y<', 'in', 'in', 'in'],
    ['in', 'in', 'y>', 'in', 'in', 'in'],
    ['in', 'in', 'in', 'z<', 'in', 'in'],
    ['in', 'in', 'in', 'z>', 'in', 'in'],
]


def node_view(sides, box=True, plane=True):
    """'mbox' for nodes 0 to 6 (SIDES names), then 'mcull' through the box over 0 to 10 and/or the plane y = 5."""
    return (['mbox 0 1 %d %s' % (n, fbits(*SIDES[k])) for n, k in enumerate(sides)] +
            [cull((0, 0, 0, 10, 10, 10) if box else None, [(0, 1, 0, -5)] if plane else [])])


# The strict edges: a node touching the box (kept: the compare is b > box) through the box alone, before a run (node
# 0) and while extending one (node 2); and each node in turn touching the plane from below with every other node
# beyond it, through the plane alone: across, not inside (the compare is >= 0), so the walk goes down to its children,
# which are left out
TOUCH_VIEWS = ([node_view(['y=', 'in', 'in', 'in', 'in', 'in', 'in'], plane=False),
                node_view(['in', 'in', 'y=', 'in', 'in', 'in', 'in'], plane=False)] +
               [node_view(['p<' if n == k else 'y>' for n in range(7)], box=False) for k in range(7)])


def edge_view(sides):
    return (['mbox 0 1 0 %s' % fbits(*SIDES['in'])] +
            ['mbox 0 1 %d %s' % (n + 1, fbits(*SIDES[k])) for n, k in enumerate(sides)] +
            [cull((0, 0, 0, 10, 10, 10), [(0, 1, 0, -5)])])


QUICKSAND = 'World/Actor/Quicksand.bch'
CULL_SAND = BASE + HOLDER + ['brec 2 DungeonSand1.szs'] + full(QUICKSAND, dev='a2')
CULL = BASE + HOLDER + ['brec 2 DungeonWater2.szs'] + full(WATER, dev='a2')
NO_RECORDS = lambda *pokes: BASE + HOLDER + ['brec 2 DungeonWater2.szs'] + full(WATER, *pokes, dev='a2')
CULL_VR = BASE + HOLDER + ['brec 2 ActorCommon.szs'] + full(VR_BLACK, dev='a2')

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
    # no meshes
    (BASE + full(BOWA, (0x326, 1)) + ['minst 1 1 1 0 0 0'], None),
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
    # type 0 made on the filter's model; type 2's instance made (its constructor 0x002C1754) and its init stopped at
    # the filter's texture, as in startup_model_instance_two; a type past 2 has no instance
    (BASE + full(FILTER) + ['minst 0 1 1 0 0 0'], None),
    (BASE + full(FILTER) + ['mbb18 3 4', 'minst 2 1 1 0 0 0'], 'fault@2c13f4'),
    (BASE + full(FILTER) + ['minst 3 1 1 0 0 0'], 'fault@2c2eec'),
    # the heap with one free block of 0x2B8 bytes (+ its header): a mesh's draw fits and its links (0x14) do not; then the
    # skinned model's weights have no room either
    (BASE + full(HOOK) + ['minst 1 1 1 0 0 0', 'lhold 2b8'] + ['lfill 0'] * 8 + ['lrel', 'minst 1 1 1 0 0 0 s k'],
     'fault@3fa4dc'),
] + [
    # models whose record's byte 0 has bit 2: a slot in each half of the render holder for the model's culling
    # (0x002335E0): mode 0, twice; with heaps given for both halves; mode 1 (its owner and matrix, culled again)
    (CULL + ['minst 1 0 1 0 0 0', 'minst 1 0 1 0 0 0'], None),
    (CULL + ['minst 1 0 1 0 0 0 h H'], None),
    (CULL + ['minst 1 1 1 0 0 0'], None),
    (CULL_VR + ['minst 1 1 1 0 0 0'], None),
    # made up: WaterFlowB1Ea with no culling records (their count at 0x288), and with no meshes too (0x260): nothing to
    # cull; its meshes with no records are culled from no records, the first one's answer written at address 8. (Every
    # model of the dump with bit 2 has a record for each mesh.)
    (NO_RECORDS((0x288, 0), (0x260, 0)) + ['minst 1 1 1 0 0 0', 'minst 0 0 1 0 0 0'], None),
    (NO_RECORDS((0x288, 0)) + ['minst 1 1 1 0 0 0'], 'fault@568920'),
    # type 0 on them; its layer set again with +0x154 below 1.0, negative, 1.0 and NaN (its bits as a number)
    (CULL + ['minst 0 0 1 0 0 0', 'minst 0 1 1 0 0 0', 'mlayer 7 3f000000', 'mlayer ff bf800000', 'mlayer 1 3f800000',
             'mlayer 2 7fc00000'], None),
    # the culling through drawn views, in both halves: a box over all, over node 1, across nodes 3 to 5, over none,
    # with min above max, with a NaN; planes keeping x at most 6, x at least 8 (a negative), a plane through the
    # corners, six planes with y and z of either sign, a NaN in a plane; a box and planes together
    (CULL + ['minst 1 0 1 0 0 0'] + BOXES +
     [cull((-1, -1, -1, 11, 11, 11)), cull((0, 0, 0, 4, 10, 10)), cull((6, 0, 0, 8, 10, 10), half=1),
      cull((20, 20, 20, 30, 30, 30)), cull((8, 8, 8, 2, 2, 2)), cull((NAN, 0, 0, 10, 10, 10)),
      cull((0, 0, 0, 10, NAN, 10), half=1),
      cull(None, [(1, 0, 0, -6)]), cull(None, [(-1, 0, 0, 8)], half=1), cull(None, [(1, 1, 1, -15)]),
      cull(None, [(1, 0, 0, -9.5), (-1, 0, 0, 0.5), (0, 1, 0, -10), (0, -1, 0, 0), (0, 0, 1, -10), (0, 0, -1, 0)]),
      cull(None, [(0, -1, 1, -3), (0, 1, -1, -3)]), cull(None, [(NAN, 0, 0, 0)]), cull(None, [(1, 0, 0, NAN)]),
      cull((0, 0, 0, 7.5, 10, 10), [(-1, 0, 0, 5.5)]),
      cull(None, [], mesh=0), cull((20, 20, 20, 30, 30, 30), mesh=0), cull((0, 0, 0, 1, 1, 1), mesh=2)], None),
    (CULL + ['minst 1 0 1 0 0 0'] + [op for v in EDGE_VIEWS for op in edge_view(v)], None),
    (CULL + ['minst 1 0 1 0 0 0'] + [op for v in TOUCH_VIEWS for op in v], None),
    # no render holder: its halves read through null; the model skinned (its record, at 0x21C, byte 0 made 6)
    (BASE + ['brec 2 DungeonWater2.szs'] + full(WATER, dev='a2') + ['minst 1 0 1 0 0 0'], 'fault@233640'),
    # skinned: Quicksand's model (byte 0 6; two meshes, so an even count of bytes cleared), mode 1, both types
    (CULL_SAND + ['minst 1 1 1 0 0 0', 'minst 0 1 1 0 0 0'], None),
    # slots: one given back (by the instance's destructor) taken again, cleared first; a free one within the count; the
    # first half's slot past the second's count (mode 1 then names the second's first entry); both halves full, their
    # last entries taken again
    (CULL + ['minst 1 0 1 0 0 0', 'mdel', 'minst 1 0 1 0 0 0'], None),
    (CULL + ['mtake 0 0', 'mtake 0 2', 'mtake 1 0', 'minst 1 0 1 0 0 0'], None),
    (CULL + ['mtake 0 0', 'mtake 0 1', 'mtake 0 2', 'minst 1 1 1 0 0 0'], None),
    (CULL + ['mtake %d %x' % (h, i) for h in (0, 1) for i in range(0x30)] + ['minst 1 1 1 0 0 0', 'minst 1 0 1 0 0 0'],
     None),
    # an entry given back that never had its bytes (taken by 'mtake'), within the count
    (CULL + ['mtake 0 0', 'mtake 0 1', 'mgive 0 0', 'minst 1 0 1 0 0 0'], None),
    # WaterFlowB1Ea with no meshes (its record's +0x44, at 0x260, 0), both types and modes; its first culling record (at
    # 0x420) with no nodes and no segments
    (BASE + HOLDER + ['brec 2 DungeonWater2.szs'] + full(WATER, (0x260, 0), dev='a2') +
     ['minst 1 1 1 0 0 0', 'minst 0 0 1 0 0 0'], None),
    (BASE + HOLDER + ['brec 2 DungeonWater2.szs'] + full(WATER, (0x424, 0), (0x434, 0), dev='a2') +
     ['minst 1 1 1 0 0 0'], None),
    # no room (the heap filled to 0x280 bytes): for the slot's culling boxes (written from address 0); for type 0's
    # draws (filled to 0x240: its meshes are null, and its layer writes through them)
    (CULL + ['minst 1 0 1 0 0 0', 'lfill 280', 'minst 1 0 1 0 0 0 s k'], 'fault@566d78'),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 1c0', 'minst 0 1 1 0 0 0 s k'], None),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 200', 'minst 0 1 1 0 0 0 s k'], None),
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'lfill 240', 'minst 0 1 1 0 0 0 s k'], 'fault@2c3dec'),
    # type 0's first draw over command lists (test_bch_file.py's BowA cases): none, one command, the first with a word
    # more, depth writes off and the alpha test on, no 0x104, the first command's header with bit 31; and no meshes
    (BASE + full(BOWA) + ['minst 0 1 1 0 0 0'] + full(BOWA, (0x4B8, 0)) + ['minst 0 1 1 0 0 0'] +
     full(BOWA, (0x4B8, 2)) + ['minst 0 1 1 0 0 0'] + full(BOWA, (0x676, 0x10)) + ['minst 0 1 1 0 0 0'] +
     full(BOWA, *BOWA_LIST) + ['minst 0 1 1 0 0 0'] + full(BOWA, (0x7E4, 0x09)) + ['minst 0 1 1 0 0 0'] +
     full(BOWA, (0x677, 0x80)) + ['minst 0 1 1 0 0 0'] + full(BOWA, (0x220, 0)) + ['minst 0 1 1 0 0 0'], None),
]


@test('startup_model_instance', sources=startup_run.SOURCES + ME)
def model_instance(c):
    startup_run.run(c, 'startup_model_instance', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS,
                    start=[BASE + HOLDER + ['brec 2 DungeonWater2.szs'], BASE])
