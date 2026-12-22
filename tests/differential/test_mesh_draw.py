"""The meshes drawn (src/game/graphics/mesh_draw.cpp and render_singleton.cpp's walks; docs/bch.md, "A mesh's drawing") against the
original: a layer's meshes sorted and drawn one by one (0x00130160, 0x001304F0), on things made up to draw, after the whole start;
and a mesh's shape written for the GPU (0x00170558), on instances 0x002C2D00 made of the game's own models, after main and the run.
What a mesh writes of its material (0x001708A0) is not ported: a mesh drawn whole stops there."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
import szs_reader  # noqa: E402
from romfs_reader import RomFs  # noqa: E402
from test_bch_file import BOWA, BOWR, NORMAL, full, words  # noqa: E402
from test_model_instance import (  # noqa: E402
    BASE, CULL as WATER, CULL_SAND as SAND, HOLDER, ME as INSTANCE)
from test_scene_steps import START  # noqa: E402

ME = ['tests/differential/test_mesh_draw.py', 'tools/szs_reader.py', 'tests/differential/test_scene_steps.py', 'tests/differential/test_frame_end.py',
      'tests/differential/test_light_calc.py', 'tests/differential/test_lights.py', 'tests/differential/test_startup.py']
SHAPE_ME = ME + [m for m in INSTANCE if m not in ME]
TITLE = 'World/Environment/TitleLogo.bch'          # four meshes: three rigid of one bone, one smooth of several
BEE = 'World/Actor/Bee.bch'                        # one mesh of four smooth groups, five bones (Archive/ActorCommon.szs)
FAIRY = 'World/GetItem/GtEvBottleFairy.bch'        # three meshes, one of them rigid of several bones
WALK_FUNCTIONS = [(0x00130160, 328), (0x001304F0, 380), (0x0048C428, 308), (0x00429F14, 60)]
SHAPE_FUNCTIONS = [(0x00170328, 80), (0x00170558, 836), (0x005683D0, 968), (0x00568224, 428), (0x005681C0, 100), (0x00568798, 296)]

WALK_DEAD = [
    (0x00130198, 'failed'), (0x0013019C, 'held'), (0x001301A0, 'failed'),   # the place is below the count, compared just before
    (0x0048C45C, 'held')]   # twice a number up to half the count is not past it
SHAPE_DEAD = [(0x0017058C, 'held'), (0x00170628, 'held')]   # the guard is taken when its bit is clear, as just seen
SHAPE_WAIVE = [(a, 'run') for a in range(0x00170364, 0x00170374, 4)]   # after the material's stop

draw = random.Random(375)


def item(i, hi, lo, layer, yes):
    return 'mditem %x %x %x %x %x' % (i, hi, lo, layer, yes)


def walked(k, *more):
    return ['fdkeep 0 1 0', *more, 'mdwalk %x' % k, 'fdkeep 0 4 0']


def drawn_items(n, over, yes):
    """n things with keys drawn from a few numbers, so that some are the same; `over` and `yes` how many of ten are above the world
    and say they were drawn."""
    keys = [draw.getrandbits(32) for _ in range(3)] + [0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]
    return [item(i, draw.choice(keys), draw.choice(keys), draw.choice((0xF1, 0xFF)) if draw.randrange(10) < over else draw.choice((0, 0x70, 0xF0)),
                 draw.randrange(10) < yes) for i in range(n)]


@test('startup_meshes_walked', sources=startup_run.SOURCES + ME)
def meshes_walked(c):
    """Arrays and lists of none to 40 things, in order, the other way and mixed, with keys the same and differing in either word;
    those above the world's layers and those not, that say they were drawn and that don't; each kind of pass; the state's commands
    there and not, called more than once in a list; and no layer chosen."""
    cases = []
    for turn in range(14):
        ops = ['mdthings', 'lychoose 0', 'lychoose %x' % (1 + turn % 2)] + (['lyput nolist 1'] if turn % 5 == 4 else [])
        for n in (0, 1, 2, 3, 4, 5, 9)[turn % 7:turn % 7 + 1] + (7, draw.randrange(6, 41)):
            order = list(range(n))
            if turn % 3 == 1:
                order.reverse()
            elif turn % 3 == 2:
                draw.shuffle(order)
            line = ' '.join('%x' % i for i in order)
            ops += drawn_items(n, (0, 5, 10, 3)[turn % 4], (10, 7, 5)[turn % 3])
            ops += ['mdfill 0 ' + line] + walked(0) + ['mdfill 1 ' + line] + walked(2)
            ops += ['mdfill %x ' % (4 + turn % 2) + line]
            for flag, k in ((0, 1), (1, 1), (0, 3 + turn % 3)):
                ops += ['lyput flag 1 %x' % flag] + walked(k)
        cases.append((NORMAL, START + ops, None))
    # in a row: above, world, above, world and so on, so that every place the state is begun again is met; one that isn't drawn between
    for yes in ((1,) * 8, (1, 0) * 4, (0, 1) * 4, (1, 1, 0, 1, 1, 0, 0, 1)):
        ops = ['mdthings', 'lychoose 0', 'lychoose 1']
        for first in (0, 1):
            ops += [item(i, i, 7 - i, 0xF1 if (i + first) % 2 else 0xF0, yes[i]) for i in range(8)]
            ops += ['mdfill 0 0 1 2 3 4 5 6 7'] + walked(0) + ['mdfill 4 7 6 5 4 3 2 1 0', 'lyput flag 1 0'] + walked(1) + walked(3)
        cases.append((NORMAL, START + ops, None))
    cases += [(NORMAL, START + ['lyput flag 1 %x' % f] + walked(k), at) for f in (0, 1) for k, at in (
        (0, 'fault@48c430'), (1, 'fault@49f444'), (3, 'fault@49f444'), (4, 'fault@49f444'))]
    startup_run.run(c, 'startup_meshes_walked', cases, functions=WALK_FUNCTIONS, dead=WALK_DEAD, start=START)


class File:
    """Where the groups of a model's meshes are in its file (docs/bch.md), to change their bytes."""
    rom = None

    def __init__(self, path, archive=None, model=0):
        if archive:
            szs = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs(archive)
            self.d = bytes(szs.read(szs.find(path)))
        else:
            if File.rom is None:
                File.rom = RomFs(os.environ['ALBW_DUMP'])
            entry = File.rom.find(path)
            self.d = File.rom.read(entry, 0, entry[2])
        m = self.contents = self.u32(8)
        self.record = m + self.u32(m + self.u32(m) + 4 * model)
        self.meshes = m + self.u32(self.record + 0x40)

    def u32(self, at):
        return struct.unpack_from('<I', self.d, at)[0]

    def group(self, mesh, k=0):
        return self.contents + self.u32(self.meshes + 0x38 * mesh + 0x10) + 0x34 * k

    def groups(self, mesh, n):
        return words(self.meshes + 0x38 * mesh + 0x14, n)

    def bones(self, mesh, flags, *ids, k=0):
        """Group k of a mesh made one of these bones, its flags' low two bits `flags`."""
        g = self.group(mesh, k)
        return [(g, self.d[g] & ~3 | flags), (g + 2, len(ids)), (g + 3, 0)] + [(g + 4 + 2 * i + j, (b >> 8 * j) & 0xFF) for i, b in enumerate(ids) for j in (0, 1)]


def fs(*values):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', v))[0] for v in values)


def pose(n):
    """n bones posed anyhow."""
    return ['vskel %x %s' % (i, fs(*[draw.uniform(-40, 40) if j % 4 == 3 else draw.uniform(-1.5, 1.5) for j in range(12)])) for i in range(n)]


PLACE = 'vi 104 ' + fs(.5, .25, -.75, 12, -.125, 2, .375, -30, 1.5, -.625, .0625, 7)
MADE = 'minst 1 1 1 0 0 0'
SEEN = 'vi 164 %x'


def shapes(n, lasts=('-',)):
    """Each of n meshes' shape, after each of `lasts`, one after another in one list."""
    return ['fdkeep 0 1 0'] + [op for last in lasts for k in range(n) for op in ('mdlast ' + last, 'mdshape %x' % k)] + ['fdkeep 0 4 0']


@test('startup_mesh_shape', sources=startup_run.SOURCES + SHAPE_ME)
def mesh_shape(c):
    """Meshes with bones and without, after a mesh of the same instance, of another, a thing that is no mesh and nothing; groups that
    are rigid, smooth and neither, of one bone, several, twenty and none, one group a mesh, several and none; with the segments the
    camera sees, none of them, one and all, from either half of the render holder; lists of commands there and not; and a mesh
    drawn whole up to its material."""
    a, r, b = File(BOWA), File(BOWR), File(BEE, 'Archive/ActorCommon.szs')
    bee = lambda *pokes: BASE + ['brec 2 ActorCommon.szs'] + full(BEE, *pokes, dev='a2') + [MADE] + pose(5)
    thing = item(0, 0, 0, 1, 1)
    lasts = ('-', 'm0', 'o0', 'i0')
    cases = [
        (BASE + full(BOWR) + [MADE, 'mdother', 'mdthings', thing] + full(BOWA) + [MADE] + pose(2) + shapes(1, lasts), None),
        (BASE + HOLDER + ['brec 2 DungeonWater2.szs'] + full(BOWR) + [MADE] + pose(3) + shapes(2, ('-', 'm1')), None),
        (BASE + full(TITLE) + [MADE] + pose(8) + shapes(4, ('-', 'm2')), None),
        (BASE + full(FAIRY) + [MADE] + pose(9) + shapes(3), None),
        (bee() + shapes(1, ('-', 'm0')), None),
        (BASE + full(BOWR) + [MADE, 'vb 168 0', 'mddraw 0 0'], 'notported@1708a0'),
        (BASE + full(BOWR) + [MADE, 'vb 168 ff', 'vme 0 1 9c 1', 'mddraw 1 3'], 'notported@1708a0'),
        (BASE + full(BOWR) + [MADE, 'vb 168 0', 'mddraw 0 1', 'mddraw 1 ff', 'vb 168 ff', 'vme 0 0 9c 0', 'mddraw 0 3'], None),
    ]
    # BowA's one group made each kind; the bee's four made several
    for flags in (0, 1, 2, 3):
        cases.append((BASE + full(BOWA, *a.bones(0, flags, 1, 0)) + [MADE] + pose(2) + shapes(1, ('-', 'm0')), None))
    for f0, f1 in ((0, 0), (1, 2), (2, 1), (1, 1), (2, 2), (1, 0)):
        cases.append((bee(*b.bones(0, f0, 2, 1, 0), *b.bones(0, f1, 0, 4, k=1), *b.bones(0, f1, 3, 1, 0, 2, k=2)) + shapes(1), None))
    for flags in (1, 2):   # no bones: the first row of the group before
        cases.append((bee(*b.bones(0, flags, 1, 2), *b.bones(0, flags, k=1), *b.bones(0, flags, k=2)) + shapes(1), None))
        cases.append((BASE + full(BOWA, *a.bones(0, flags, *([0, 1] * 10))) + [MADE] + pose(2) + shapes(1), None))   # twenty
    cases.append((BASE + full(BOWR, *r.groups(0, 0)) + [MADE] + pose(3) + shapes(2), None))
    for gone in (('o',), ('c',), ('0',), ('o', 'c', '0')):
        cases.append((BASE + full(BOWA) + [MADE] + ['mdnolist 0 ' + g for g in gone] + pose(2) + shapes(1), None))
    # no bones: WaterFlowB1Ea's three meshes, whole (its instance's bit 25 cleared; the groups it has none of made none and one) and seen
    whole = [MADE, PLACE, SEEN % 0x4080003F]
    cases.append((WATER + whole + shapes(3, ('-', 'm0')), None))
    runs = ['mdruns %x 0 0' % h for h in (0, 1)] + ['mdruns 0 1 1 80000003 9', 'mdruns 1 1 2 3 9 7f 100', 'mdruns 0 2 1 0 0', 'mdruns 1 2 1 5 6']
    two = runs[:4]

    def turned(n):   # each half the one looked at last, its segments found or not
        return [op for here in (0, 1) for made in ((1, 1), (0, 1), (1, 0), (0, 0))
                for op in ['vflip 0 %x' % here] + ['vmade %x %x 0' % (h, made[h]) for h in (0, 1)] + shapes(n, ('-', 'm0'))]
    cases.append((WATER + [MADE, PLACE] + runs + turned(3), None))
    cases.append((WATER + [MADE, PLACE, 'mdother', MADE] + runs + shapes(3, ('-', 'o1', 'm1')), None))
    cases.append((WATER + [MADE, 'mcount 0 1 0', 'mcount 1 1 0'] + runs + turned(3), None))   # past the half's count: its first slot
    # the second instance's slot, the second in each half; with one slot counted, the first's
    both = [MADE] + runs + [MADE] + [r.replace(' 9', ' 5') for r in runs]
    cases.append((WATER + both + turned(3) + ['mcount 0 1 1', 'mcount 1 1 1'] + turned(3), None))
    for gone in ('o', 'c'):
        cases.append((WATER + [MADE, 'mdnolist 1 ' + gone] + runs + shapes(3), None))
    # with bones and a culling tree: Quicksand's two
    cases.append((SAND + [MADE] + pose(3) + two + turned(2), None))
    cases.append((SAND + [MADE, 'mcount 0 1 0', 'mcount 1 1 0'] + pose(3) + two + turned(2), None))
    cases.append((SAND + [MADE, SEEN % 0x4080003F] + pose(3) + shapes(2, ('-', 'm1')), None))
    for gone in ('o', 'c'):
        cases.append((SAND + [MADE, 'mdnolist 0 ' + gone] + pose(3) + two + shapes(2), None))
    # what is read through null
    begin = ['fdkeep 0 1 0', 'mdlast -']
    for base, flags in ((WATER, '568808'), (SAND, '568308')):
        cases.append((base + [MADE, 'vslot 0 1 0 0 0 1', 'vslot 1 1 0 0 0 1'] + begin + ['mdshape 0'], 'fault@' + flags))
    cases += [(WATER + [MADE] + begin + ['vnone 2', 'mdshape 0'], 'fault@1707d0'), (SAND + [MADE] + begin + ['vnone 2', 'mdshape 0'], 'fault@1706f8'),
              (BASE + full(BOWA) + [MADE, 'vnone 3', 'mdshape 0'], 'fault@17056c'), (SAND + [MADE] + begin + ['vnone 0', 'mdshape 0'], 'fault@568288'),
              (SAND + [MADE] + begin + ['vnone 1', 'mdshape 0'], 'fault@1150cc')]
    for flags, skeleton, bones in ((1, '568444', '114e78'), (2, '56856c', '56858c'), (0, '568698', '1150cc')):
        for k, at in ((0, skeleton), (1, bones)):
            cases.append((BASE + full(BOWA, *a.bones(0, flags, 0, 1)) + [MADE] + begin + ['vnone %x' % k, 'mdshape 0'], 'fault@' + at))
    # what the original reads past: a bone past the skeleton's two, and a group's twenty-first bone
    for flags, at in ((1, '114e78'), (2, '56858c'), (0, '1150cc')):
        cases.append((BASE + full(BOWA, *a.bones(0, flags, 2, 1)) + [MADE] + pose(2) + begin + ['mdshape 0'], 'ours@' + at))
    for flags, at in ((1, 'ours@568440'), (2, 'fault@5685cc')):   # (the rigid ones' room ends at the stack's end)
        more = a.bones(0, flags, *([0, 1] * 10)) + [(a.group(0) + 2, 21)]
        cases.append((BASE + full(BOWA, *more) + [MADE] + pose(2) + begin + ['mdshape 0'], at))
    startup_run.run(c, 'startup_mesh_shape', [(NORMAL, ops, at) for ops, at in cases], functions=SHAPE_FUNCTIONS, dead=SHAPE_DEAD, waive=SHAPE_WAIVE,
                    start=[BASE + HOLDER + ['brec 2 DungeonWater2.szs'], BASE])
