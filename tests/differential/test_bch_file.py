""".bch files from the player's dump placed and prepared as the loader does (docs/bch.md): a .bch resource's create_
(0x00233F4C) up to its call of 0x003FCCF8, then 0x003FCCF8 (the header's checks, the relocation 0x003FCE5C) up to
its call of the shader set-up 0x003FC8DC, each step called alone on both sides and compared there, every block it
writes byte for byte, the relocated words as the original writes them (tests/objects/bch_image.h), against the
original in Unicorn after main and the run. Edges the dump's files don't reach are bytes of the loaded copy changed
at run time (`bpoke`)."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_bch_file.py', 'tests/differential/test_resource_load.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x00233F4C, 1072), (0x003FCCF8, 356), (0x003FCE5C, 612), (0x00529744, 196), (0x00529808, 108),
             (0x00529874, 108),
             (0x003FC8DC, 1052), (0x005613D4, 556), (0x00561600, 160), (0x00561808, 348), (0x00561964, 460),
             (0x003CB2EC, 240), (0x003CB558, 48), (0x003CBE60, 36)]   # the shader set-up

BOOMERANG = 'World/GetItem/GtEvBoomerangA.bch'    # types 0 to 3, 5, 8, 11 and 14; 5 places listed
FAIRY = 'World/GetItem/GtEvBottleFairy.bch'       # and type 7; 12 listed
BOSS = 'World/Layout/MapTexture/Lyt_DungeonBoss.bch'   # type 10
ITEM = 'World/PlayerItem/ItemCommon.bch'          # types 0 to 2 and 5
FILTER = 'World/Environment/BlackFilter.bch'      # types 0 to 3, 8, 11 and 14
FOG = 'World/Environment/Fog/cave_LiftDark.bch'   # types 0 and 1
OLD = 'World/GetItem/Bee.bch'                     # version 0x20
LIGHT = 'World/Environment/LightSet/bg_dgn_Cave.bch'   # version 6, flags 0xB4
DEFAULT = 'World/Shader/nwh3d_DefaultShader.bch'   # 60 shader records; only in US/RegionBoot.szs, through its record
REGION = ['bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs']   # the record as the start-up makes it


def prep(path, *pokes, align='80', flag='0 0', extra=(), heap='', dev='any'):
    """The file read whole into a block aligned as given (the direct factory), a .bch resource, bytes of the file
    changed, what the last load was given, then both steps."""
    ops = ['fload d %s %s r r %s %s 0 0' % (path, dev, align, align), 'bfile', 'lnew b r 4']
    ops += ['bpoke %x %x' % p for p in pokes]
    return ops + ['bflag %s' % flag] + list(extra) + [('bcreate ' + heap).strip(), 'bsetup']


CASES = [
    # the dump's files, every relocation type they use, with the places listed in block A
    ['run'] + prep(BOOMERANG) + prep(FAIRY, flag='0 7'),
    ['run'] + prep(BOSS),
    ['run'] + prep(ITEM) + prep(FILTER) + prep(FOG),
    # the header's checks: the file not aligned, then each part (commands, data, the data's extension) moved off its
    # alignment; no "BCH"; a version past 0x21, an old one (0x20), another (6, with the flags 0xB4); already prepared
    ['run'] + prep(BOOMERANG, align='20') + prep(BOOMERANG, (0x10, 0xA4)) + prep(BOOMERANG, (0x14, 0x84)) +
    prep(BOOMERANG, (0x18, 0x84)),
    ['run'] + prep(ITEM, (0, 0)) + prep(ITEM, (4, 0x22)) + prep(OLD) + prep(LIGHT) + prep(ITEM, (0x40, 3)),
    # the relocation's own failures: a word of type 15 (ItemCommon's table starts at +0x800), a count at +0x42 that
    # is not the places listed; the header's bit 2 (no list, so no count) with types 5, 7, 8 and 11; an empty table
    ['run'] + prep(ITEM, (0x803, 0x1E)) + prep(ITEM, (0x42, 2)) + prep(FAIRY, (0x40, 5)) + prep(FOG, (0x34, 0)),
    # no room for the prepared file, nor block A, in the load's heap: the list written through null, or the
    # prepared file's places
    ['run'] + prep(ITEM, extra=['lfill 10']),
    ['run'] + prep(FOG, extra=['lfill 10']),
    # no heap given
    ['run'] + prep(ITEM, heap='0'),
    # the last load allowed VRAM: the commands, data and its extension moved (the data in bank A, the extension in
    # B), twice; with block B (+0x3C made 0x40); a file with no commands, data or extension
    ['run'] + prep(BOOMERANG, flag='1 0') + prep(BOOMERANG, flag='1 0'),
    ['run'] + prep(BOOMERANG, (0x3C, 0x40), flag='1 0') + prep(FOG, flag='1 0'),
    # ... no room anywhere for the commands, or the data (its extension then to either bank), or the extension
    ['run'] + prep(BOOMERANG, (0x2B, 0x10), flag='1 0') + prep(BOOMERANG, (0x2F, 0x10), flag='1 0') +
    prep(BOOMERANG, (0x33, 0x10), flag='1 0'),
    # ... after the run bank A has 0x215980 bytes of room and B 0x1D3F80, and each part goes to the roomier one: 1 MB
    # of data takes A below B, so the next file's data goes to B and its extension to A, or (0x120000 bytes) to B
    ['run'] + prep(BOOMERANG, (0x2E, 0x10), flag='1 0') + prep(BOOMERANG, flag='1 0'),
    ['run'] + prep(BOOMERANG, (0x2E, 0x10), flag='1 0') + prep(BOOMERANG, (0x32, 0x12), flag='1 0'),
    ['run'] + prep(BOOMERANG, (0x2E, 0x10), flag='1 0') + prep(BOOMERANG, (0x32, 0x1E), flag='1 0'),
    # ... the data in A and a 2 MB extension, which only A has room for; block B with no room, or no heap block
    ['run'] + prep(BOOMERANG, (0x32, 0x20), flag='1 0') + prep(BOOMERANG, (0x3F, 0x10), flag='1 0'),
    ['run'] + prep(BOOMERANG, (0x3C, 0x40), flag='1 0', extra=['lfill 10']),
    # ... both banks filled to their ends (the commands kept out of VRAM: no room for 0x100004A0 bytes): A by data of
    # exactly its room, B by the next file's (A then has none, so its extension has no room), then a file with none
    ['run'] + prep(BOOMERANG, (0x2B, 0x10), (0x2C, 0x80), (0x2D, 0x59), (0x2E, 0x21), flag='1 0') +
    prep(BOOMERANG, (0x2B, 0x10), (0x2C, 0), (0x2D, 0x3D), (0x2E, 0x1D), flag='1 0') + prep(BOOMERANG, flag='1 0'),
]


POOL = 'the words are the two jump tables\' entries (0x003FCEFC, 0x003FCF70), not code'
NULL = ('block A is never at 0 and the work size is never 0 (it is at least 0x98 bytes and 4 words): the null object '
        'and work buffer are for an allocator 0x003FC8DC does not use')
PAD = ('every list is an even number of words (the mode block\'s 82, the code and descriptor loads, which 0x00561600 '
       'pads to even, constants of 2 or 6 words, pairs of 0x26, 0x30 or 0x32), so the zeros put after it are 2 or none')
MODE = 'the object\'s +0xA0 is 3 from its constructor (0x003CB558) on, and setUp only ever sets 3'
POOL2 = 'the words are 0x003FC8DC\'s literal pool (the uniforms\' names and 0x003CBE60), not code'
ROOM = ('VRAM was just checked for room with the same size and alignment (0x00529744), so the allocation after it '
        '(0x001B79FC) never gives 0; and a part with a size has a place in the file, so its old place is never 0')
FLAG = 'the last load\'s flag (0x0070BC20) was set when read at 0x002340B0, and nothing between changes it'
GUARD = 'the static\'s guard (0x00100174) is taken by the only thread that gets there'
BANK = ('VRAM addresses are never below bank A\'s start (0x00600660): the allocation gives bank A or B, B the higher; '
        'and a part with a size has a place in the file')
CURSOR = 'a VRAM cursor is an address from 0x1F000000 up, never negative'
ALIGNED = 'the heap gives block A aligned to 4 and block B (the heap\'s or VRAM\'s) to 0x10, as asked'
WAIVE = ([(a, 'run') for a in range(0x003FCF00, 0x003FCF34, 4)] + [(a, 'run') for a in range(0x003FCF74, 0x003FCFAC, 4)] +
         [(a, 'run') for a in range(0x003FCCC0, 0x003FCCF8, 4)] +                               # POOL2
         [(0x003FC92C, 'held'), (0x003FC934, 'held'), (0x003FC9CC, 'held')] +                    # NULL
         [(a, 'held') for a in (0x003FCAB0, 0x003FCAD0, 0x003FCAE0, 0x003FCB44, 0x003FCB64, 0x003FCB74, 0x003FCBD8,
                                0x003FCBF8, 0x003FCC08)] +
         [(a, 'failed') for a in (0x003FCABC, 0x003FCACC, 0x003FCB50, 0x003FCB60, 0x003FCBE4, 0x003FCBF4)] +
         [(a, 'run') for a in (0x003FCAC0, 0x003FCAC4, 0x003FCB54, 0x003FCB58, 0x003FCBE8, 0x003FCBEC)] +   # PAD
         [(a, 'held') for a in (0x0056157C, 0x00561598, 0x005618F4, 0x00561910)] +           # MODE
         [(0x00234114, 'failed'), (0x00234118, 'failed'), (0x0023411C, 'failed'), (0x00234188, 'held'),
          (0x00234364, 'failed'), (0x00234368, 'failed')] +                                      # ROOM
         [(0x0023412C, 'held')] +                                                                # FLAG
         [(0x002341B8, 'held'), (0x002341F4, 'held')] +                                          # GUARD
         [(0x00234214, 'failed'), (0x00234218, 'failed'), (0x002342FC, 'failed')] +              # BANK
         [(0x003FCD38, 'held'), (0x003FCD44, 'failed')] +                                        # ALIGNED
         [(a, 'held') for a in (0x00529764, 0x005297B0, 0x00529820, 0x0052988C)] +
         [(a, 'run') for r in ((0x0052977C, 0x0052978C), (0x005297D0, 0x005297E4), (0x0052983C, 0x00529850),
                               (0x005298A8, 0x005298BC)) for a in range(*r, 4)])                # CURSOR


def _default_bch():
    """The default shader's .bch, as RegionBoot.szs holds it in the player's dump (its entries have no names: the
    one with the BCH magic and shader records)."""
    sys.path.insert(0, os.path.join(startup_run.ROOT, 'tools'))
    import szs_reader
    archive = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs('US/RegionBoot.szs')
    for e in archive.entries:
        d = bytes(archive.read(e))
        if d[:4] == b'BCH\0' and len(d) > 0x64 and struct.unpack_from('<H', d, 0x44 + 0x1C)[0]:
            return d
    raise RuntimeError('no default shader .bch in RegionBoot.szs')


def _shader_cases():
    """The shader set-up (0x003FC8DC) on the default shader: as it is, with block B in VRAM (the lists' addresses
    moved), and with bytes of its records and binaries changed for the edges its own bytes don't reach: a geometry
    shader chosen (its stage byte set), a record with no binary, code past 0x200 words, binaries of 3 and 1 shaders,
    shaders with no constants or with int and unknown ones and fewer floats (lists of every length mod 16), no
    records."""
    d = _default_bch()
    u32 = lambda at: struct.unpack_from('<I', d, at)[0]
    contents = u32(0x08)
    rec = lambda k: contents + u32(contents + u32(contents + 0x18) + 4 * k)   # record k (4 per binary)
    dvlb = lambda k: contents + u32(rec(k))                                   # record k's binary
    dvle = lambda k, i: dvlb(k) + u32(dvlb(k) + 8 + 4 * i)                    # its shader i
    const = lambda k, i, j: dvle(k, i) + u32(dvle(k, i) + 0x18) + 20 * j      # that shader's constant j
    word = lambda at, v: [(at + i, v >> 8 * i & 0xFF) for i in range(4)]
    half = lambda at, v: [(at, v & 0xFF), (at + 1, v >> 8)]

    def shrink(k, n):
        """Record k's binary cut to n shaders: its program header (DVLP, 0x18 bytes read) moved up to follow the shorter
        table, the offsets in it (+0x08 the code, +0x10 the descriptors, from the header) kept pointing where they
        did."""
        old, new = dvlb(k) + 8 + 4 * d[dvlb(k) + 4], dvlb(k) + 8 + 4 * n
        head = bytearray(d[old:old + 0x18])
        for at in (8, 0x10):
            struct.pack_into('<I', head, at, struct.unpack_from('<I', head, at)[0] + old - new)
        return [(dvlb(k) + 4, n)] + [(new + i, v) for i, v in enumerate(head)]

    grown = word(0x38, u32(0x38) + 0x8000) + word(0x3C, u32(0x3C) + 0x8000)   # blocks A and B grown to fit
    a, b, c = 0, 4, 8   # the first records of three binaries
    # the first binary: shader 1 a geometry shader (+0x14 1, +0x16 set: 0x32-word pairs all written), chosen by
    # records 0 and 3; record 1 has no binary; record 2 takes
    # shader 3; the code 0x210 words
    first = ([(dvle(a, 1) + 6, 1), (dvle(a, 1) + 0x14, 1), (dvle(a, 1) + 0x16, 1)] + half(rec(0) + 0x22, 1) + half(rec(3) + 0x22, 1) + half(rec(3) + 0x20, 0) +
             word(rec(1) + 4, 0) + half(rec(2) + 0x20, 3) + word(dvlb(a) + 8 + 4 * 4 + 0xC, 0x210))
    # the second: 3 shaders (record 7 takes shader 0), shader 0 with no constants, shader 1 with an int, an unknown
    # and a bool where floats were, shader 2 a geometry shader (+0x14 0) chosen by record 5 (record 6 takes shader 0)
    second = (shrink(b, 3) + half(rec(7) + 0x20, 0) + [(dvle(b, 2) + 6, 1)] + half(rec(5) + 0x22, 2) +
              half(rec(6) + 0x20, 0) + word(dvle(b, 0) + 0x1C, 0) +
              half(const(b, 1, 0), 1) + half(const(b, 1, 1), 3) + half(const(b, 1, 2), 0))
    # the third: 1 shader (records 9 to 11 take it), its first float a bool
    third = shrink(c, 1) + [p for k in (9, 10, 11) for p in half(rec(k) + 0x20, 0)] + half(const(c, 0, 0), 0)
    case = lambda *pokes, **kw: ['run'] + REGION + prep(DEFAULT, *pokes, dev='a0', **kw)
    return [
        case(),
        case(flag='1 0'),
        case(*grown, *first),
        case(*grown, *second),
        case(*grown, *third),
        case(*half(contents + 0x1C, 0)),
        case(*shrink(a, 0)),
    ]


@test('startup_bch_file', sources=startup_run.SOURCES + ME)
def bch_file(c):
    cases = _shader_cases() + CASES
    startup_run.run(c, 'startup_bch_file', [(NORMAL, o) for o in cases], waive=WAIVE, functions=FUNCTIONS)


LUT = 'World/LUT/common_lut.bch'                   # the LUT file; only in US/RegionBoot.szs, through its record
MINI = 'World/Course/dgn_MiniCommon.bch'          # 12 models, with LUTs; its sand textures are dgn_SandCommon's
SAND = 'World/Course/dgn_SandCommon.bch'          # no models
DEMO = 'World/Demo/Demo10.bch'                    # 5 models, every texture its own, up to three a material
RENTAL = 'World/PlayerItem/BoomerangR.bch'         # its RentalMark texture is ItemCommon's
DEMO1 = 'World/Demo/Demo1.bch'                     # no models; 8 animations
SLIT = 'World/Environment/SlitChangeFirst.bch'    # no models; one animation, in the first list (+0x60)
DEMO050 = 'World/Course/Demo050_Common.bch'       # no models; one animation, in the second list (+0x6C)
MODEL_FUNCTIONS = [(0x0023437C, 0x360), (0x003FC460, 804), (0x003FC354, 268), (0x00563710, 64), (0x00563750, 456),
                   (0x00563220, 144), (0x005632B0, 664), (0x00563548, 456), (0x00564ABC, 212)]


def full(path, *pokes, dev='any', flag='0 0', fill=None):
    """A file loaded whole, bytes of it changed, then its .bch resource created to the end (0x00233F4C), as the loader
    would; with `fill`, the load's heap left with that much room first."""
    ops = ['fload d %s %s r r 80 80 0 0' % (path, dev), 'bfile', 'lnew b r 4'] + ['bpoke %x %x' % p for p in pokes]
    return ops + ([] if fill is None else ['lfill %x' % fill]) + ['bflag ' + flag, 'bfull']


# the render task's manager with the default shader and the LUT file in it, as 0x00505094 loads them
MGR = (['run'] + REGION + ['rtask 80000', 'rmk'] + full(DEFAULT, dev='a0') + ['bmgr s'] + full(LUT, dev='a0') +
       ['bmgr l'])


def placed(path, *pokes, flag='0 0'):
    """A .bch file placed and prepared up to its models (bytes of it changed first), as create_ has it at 0x0023437C."""
    ops = ['fload d %s any r r 80 80 0 0' % path, 'bfile', 'lnew b r 4'] + ['bpoke %x %x' % p for p in pokes]
    return ops + ['bflag %s' % flag, 'bcreate', 'bsetup']


def models(path, *pokes, flag='0 0'):
    """A model file placed and prepared, then create_'s walk of its models (0x0023437C)."""
    return placed(path, *pokes, flag=flag) + ['bmodels']


def unit(at, kind=None, min=None, bias=None):
    """Pokes for a material's texture mapper record at `at` (in the file): the unit's kind byte (+0), its
    minification filter (+4), its LOD bias (+8, a float)."""
    out = [] if kind is None else [(at, kind)]
    out += [] if min is None else [(at + 4, min)]
    if bias is not None:
        out += [(at + 8 + i, b) for i, b in enumerate(struct.pack('<f', bias))]
    return out


INF, NAN = float('inf'), float('nan')
# Demo10's mapper records (models 0 and 1): every kind of the first unit (1 and 4 a cube map, 5 off), every filter,
# and LOD biases of 0, infinite, NaN, below -16 (-100), from -16 to 0 (-1), from 0 to 16 (1) and from 16 (100)
DEMO_UNITS = (unit(0xB3C, kind=1, min=0) + unit(0xB4C, min=0) +
              unit(0xC7C, kind=2, min=1, bias=INF) + unit(0xC8C, min=2, bias=-100) + unit(0xC9C, min=5, bias=INF) +
              unit(0xDBC, kind=3, min=4, bias=1) +
              unit(0xEFC, kind=4, min=5, bias=NAN) + unit(0xF0C, min=1, bias=100) + unit(0xF1C, min=2, bias=-100) +
              unit(0x1658, kind=5, min=1, bias=-100) + [(0x48DC + 0x18, 0xD)] + unit(0x1668, min=4, bias=1) +
              unit(0x18D8, min=2, bias=100) + unit(0x18E8, min=5, bias=-1) +
              unit(0x1A18, min=1, bias=-1) + unit(0x1A28, min=1, bias=0) +
              unit(0x1B58, min=1, bias=0) + unit(0x1B68, min=1, bias=NAN))
# ... the third units (only model 0's materials 1 and 3 have one) twice more, with every texture's format 0xC
# (+0x18 of the 27 records from 0x459C), then with model 0's four shaders already set (+8 of their parameters) and
# model 4 given no materials
DEMO_THIRD = (unit(0xC9C, min=1, bias=100) + unit(0xF1C, min=4, bias=-1) +
              [(0x459C + 0x20 * k + 0x18, 0xC) for k in range(27)])
DEMO_SET = (unit(0xC9C, min=1, bias=1) + unit(0xF1C, min=1, bias=0) +
            [(a, 1) for a in (0xA34, 0xB74, 0xCB4, 0xDF4)] + [(0x38D8, 0)])

# GtEvBoomerangA's material (its parameters at 0x30C): the first LUT's sampler name with no relocation (its entry
# at 0x1050 moved to the fourth's, the word made 0); the parameters' pointer the same (0x1034 moved to the sixth
# sampler's word); the first sampler's name changed ('X' for 'S' at 0x550)
NO_SAMPLER = [(0x1050, 0xC0), (0x3F8, 0)]
NO_PARAMS = [(0x1034, 0xF2), (0x29C, 0), (0x29D, 0)]
# the LUT file with an empty table (its count at 0x1C0)
MGR_EMPTY = ['run'] + REGION + ['rtask 80000', 'rmk'] + full(DEFAULT, dev='a0') + ['bmgr s'] + \
    full(LUT, (0x1C0, 0), dev='a0') + ['bmgr l']

MODEL_CASES = [
    # textures of its own, shaders from the default shader file; then with the mapper records changed
    MGR + models(DEMO) + models(DEMO, *DEMO_UNITS),
    MGR + models(DEMO, *DEMO_THIRD) + models(DEMO, *DEMO_SET),
    # LUTs from the LUT file, textures from the resource at 0x0070BC24
    MGR + placed(SAND) + ['bfall 1'] + models(MINI),
    # shaders and LUTs found by the third try; a sampler with no name, a material with no parameters, a sampler name
    # not in the table; the table empty
    MGR + models(BOOMERANG) + models(BOOMERANG, *NO_SAMPLER) + models(BOOMERANG, *NO_PARAMS) +
    models(BOOMERANG, (0x550, 0x58)),
    MGR_EMPTY + models(BOOMERANG),
    # a texture from the map's resource (0x0070C8E0's +0x7728), with no such resource, with no map
    MGR + placed(ITEM) + ['bmap 2'] + models(RENTAL) + ['bmap 1'] + models(RENTAL) + ['bmap 0'] + models(RENTAL),
    # the commands moved to VRAM: their list written where the commands were read (one with a cube map's six faces)
    MGR + models(DEMO, *unit(0xB3C, kind=1), flag='1 0'),
    # the texture tree's root pointing at itself (left 0): no texture found
    MGR + models(DEMO, (0x2F0, 0)),
    # no render manager, no default shader, no LUT file (the original reads through null)
    ['run'] + models(DEMO),
    MGR + ['bmgr s 0'] + models(DEMO),
    MGR + ['bmgr l 0'] + models(DEMO),
    # create_ to its end: the models' objects (0x0016E460), moved commands uploaded first; animation objects
    # (0x00133600) from the first list, the second, and the third (SlitChangeFirst's moved there: its +0x60 count 0,
    # +0x7C 1, its relocation (at 0x684) and pointer word moved from +0x60 to +0x78)
    MGR + full(DEMO),
    MGR + full(BOOMERANG, flag='1 0'),
    # ... the parts uploaded: none (cave_LiftDark has none), block B alone, block B too (+0x3C made 0x40), no room
    # for the commands, the data or its extension in VRAM (each then not moved)
    ['run'] + full(FOG, flag='1 0') + full(FOG, (0x3C, 0x40), flag='1 0') + full(ITEM, (0x3C, 0x40), flag='1 0') +
    full(ITEM, (0x2B, 0x10), flag='1 0') + full(ITEM, (0x2F, 0x10), flag='1 0') + full(ITEM, (0x33, 0x10), flag='1 0'),
    # ... no room in the heap for a model's object (0x104 bytes), nor an animation's (0x18)
    ['run'] + full(BOOMERANG, *NO_PARAMS, fill=0x100),
    ['run'] + full(SLIT, fill=0x80),
    # ... no room for the animations' array (8 of them, 4 bytes each) but room for the first object, whose animation
    # has no tracks (its record's +0x10, at 0x14A8, made 0): the object is made and left out of the array
    MGR + full(DEMO1, (0x14A8, 0), fill=0x98),
    MGR + full(SLIT),
    MGR + full(DEMO050),
    MGR + ['fload d %s any r r 80 80 0 0' % SLIT, 'bfile', 'lnew b r 4', 'bpoke a8 0', 'bpoke c0 1', 'bpoke 684 1e',
           'bpoke bc 2c', 'bpoke bd 1', 'bflag 0 0', 'bfull'],
]


ARRAY = ('the models\' array asks for 4 bytes a model (0x0010B380; the dump\'s files have at most 5) before the first '
         'model\'s object asks for 0x104; with no room for the array there is none for the object, and the original '
         'faults at 0x0016DAEC before the array is checked')
SOURCE = ('an uploaded part\'s source is where the file read holds it (+0xEC, +0x110, +0x100): never 0 once the part '
          'has a size and a place in VRAM')
AGAIN = 'r1 is +0xEC again, just found nonzero at 0x003FC534'
ALWAYS = 'r4 is 0 to 2 (0x003FC72C), so the compares from 0x003FC6B4 always leave Z set'
EVEN = ('a list is 42 or 52 words (0x00563710: 6, then 12 or 22, then 12 and 12), so the padding to 16 bytes after its '
        '8-byte end is 0 or 2 words: never odd, never 4')
CLEAR = '0x003FC354 always asks for the clear (r2 = 1 at 0x003FC380 and 0x003FC3EC)'
OWN = '0x00563710 passes 0 for each unit\'s own configuration (0x00563720, 0x00563730, 0x00563748)'
UNSET = ('0x003FC460 sets the kind byte (+0x1C) of the first three units only, and 0x003CD3DC makes +0x7D, +0xA0 and '
         '+0xA1 0')
MODEL_WAIVE = ([(0x002345BC, 'held')] +                                                               # ARRAY
               [(0x0023448C, 'failed'), (0x002344AC, 'failed'), (0x002344EC, 'failed')] +             # SOURCE
               [(0x003FC58C, 'held')] +                                                               # AGAIN
               [(0x003FC720, 'failed'), (0x003FC724, 'failed')] +                                     # ALWAYS
               [(a, 'held') for a in (0x003FC3B0, 0x003FC3BC, 0x003FC3C4, 0x003FC3D4, 0x003FC418, 0x003FC424,
                                      0x003FC42C, 0x003FC43C)] +                                      # EVEN
               [(0x00563224, 'held')] +                                                               # CLEAR
               [(a, 'failed') for a in (0x005632C0, 0x00563558, 0x00563760)] +
               [(a, 'run') for b in (0x005632C4, 0x0056355C, 0x00563764) for a in range(b, b + 12, 4)] +   # OWN
               [(0x00563280, 'held'), (0x00563288, 'held')])                                         # UNSET


@test('startup_bch_models', sources=startup_run.SOURCES + ME)
def bch_models(c):
    startup_run.run(c, 'startup_bch_models', [(NORMAL, o) for o in MODEL_CASES], waive=MODEL_WAIVE,
                    functions=MODEL_FUNCTIONS, start=MGR)


BOWA = 'World/PlayerItem/BowA.bch'                 # one model, one material, two bones; no animations
BOWR = 'World/PlayerItem/BowR.bch'                 # two materials, three bones
HOOK = 'World/PlayerItem/HookshotR.bch'            # three models, five materials, three bones
OBJECT_FUNCTIONS = [(0x0016E460, 320), (0x0016DAD0, 2180), (0x0056613C, 532), (0x00566350, 440), (0x00566508, 460),
                    (0x00566750, 728), (0x00566A28, 488), (0x003FB500, 60), (0x0058BAF0, 92)]


def floats(at, *values):
    """Pokes writing floats from `at` (in the file)."""
    return [(at + i, b) for i, b in enumerate(struct.pack('<%df' % len(values), *values))]


def words(at, *values):
    """Pokes writing 32-bit words from `at` (in the file)."""
    return [(at + i, b) for i, b in enumerate(struct.pack('<%dI' % len(values), *values))]


HEART = 'World/GetItem/Heart.bch'                  # textures of format 0xC
ORE = 'World/GetItem/OreSword.bch'                # a third texture of format 0xD
# BowA (contents at 0x44): its model's record at 0x1DC (+1 its kind, +0x38 its materials' count, +0x44 its shapes'
# count, +0x68 and +0x6C a table of 0x1C-byte records, +0x80 a number of bits), its material's entry at 0x29C (+0 its
# parameters) and parameters at 0x3EC (+4 the flags, +0xCC its command list's count), the list in the commands at 0x670
# (register 0x104's value at 0x7E0, its header at 0x7E4; 0x107's value at 0x7F8), its shape at 0x2C8 (+0x34 its user
# data, at 0x560: +4 the count), the name "OBBox" at 0x619 and the box's value at 0x590 (+0x30 its size), its bones at
# 0x324 and 0x388 (+0 the flags, +0x14 the angles, +0x2C the matrix). The relocation table's entry 49 (0x14D4) names
# the material's parameters, 68 (0x1520) the shape's user data.
BOWA_LIST = [(0x7E0, 0x61), (0x7F9, 0x0F)]       # the alpha test on, depth writes off
BOWA_BONES = ([(0x326, 0x01), (0x1DD, 2)] + floats(0x39C, -5000.0, -6000.0, -7000.0) +   # a bone moving and turned
              floats(0x388 + 0x2C, 0.0, 0.0, 0.0))                                       # far; a model of kind 2
# entry 68 moved to the record's +0x68 word (0x244), which names two records over the box's value (unread with no user
# data), with its count; the shape's user data 0
BOWA_RECORDS = (words(0x1520, 0x80) + words(0x2FC, 0) + words(0x244, 0x54C, 2) + words(0x594, 1) + words(0x5A4, 3) +
                words(0x5B0, 2) + words(0x5C0, 4))
OBJECT_CASES = [
    MGR + full(BOOMERANG) + full(BOWA) + full(BOWR) + full(HOOK) + full(HEART) + full(DEMO),
    MGR + full(ORE),   # with an animation
    MGR + placed(SAND) + ['bfall 1'] + full(MINI),   # twelve models, up to five materials each
    # the state's flags without bit 0; no materials; a list of no commands, one cut short, of one command, one whose
    # first command has a word more, the registers' bits set and cleared, no 0x104 (read to the list's end)
    MGR + full(BOWA, (0x3F0, 0x10)) + full(BOWA, (0x214, 0)) + full(BOWA, (0x4B8, 0)) + full(BOWA, (0x4B8, 5)) +
    full(BOWA, (0x4B8, 2)) + full(BOWA, (0x676, 0x10)) + full(BOWA, *BOWA_LIST) + full(BOWA, (0x7E4, 0x09)),
    # bones moving, turned and with no inverse; no box, no user data, the box longest in its third axis; no shapes; no
    # bits; the +0x68 records; a material with no parameters (entry 49 moved off them)
    MGR + full(BOWA, *BOWA_BONES) + full(BOWA, (0x619, 0x58)) + full(BOWA, (0x564, 0)) +
    full(BOWA, *floats(0x5C8, 5.0)) + full(BOWA, (0x220, 0)) + full(BOWA, (0x25C, 0)) + full(BOWA, *BOWA_RECORDS),
    MGR + full(BOWA, *words(0x14D4, 0x80) + words(0x29C, 0)),
    # the render manager's uniform records: one for each of the default shader's 60 shaders (the material's found),
    # two that are not the material's, and a table with no records in it (the original reads through null)
    MGR + ['rtab 3c'] + ['runi %x %x' % (k, k) for k in range(0x3C)] + full(BOWA) + full(HOOK),
    MGR + ['rtab 2', 'runi 0 0', 'runi 1 1'] + full(BOWA),
    MGR + ['rtab 3'] + full(BOWA),
]
# ... no room in the heap for each block in turn (the states, the skeleton, the uniform records, the flags, the command
# lists; some room left over at each step, so the outcomes are not in the blocks' order)
OBJECT_CASES += [MGR + full(BOWA, fill=k) for k in (0x1B0, 0x480, 0x580, 0x590, 0x810, 0x830, 0x850)]
HEAP = ('create_ reads its heap\'s vtable (0x0023400C) before the models, so 0x0016DAD0 always gets a heap and never '
        'takes the current one')
WITHIN = ('the flags\' counts (+0xB4, +0xBC) are the materials\' count, so a material\'s number is always below them; '
          '0x0058BAF0 loops while the number is below the table\'s count (signed, 0x0058BB40), so its unsigned bound '
          'checks always hold')
GUARD = ('the static table\'s guard (0x00100174) answers 0 only when another thread built the table meanwhile; one '
         'thread runs here')
FIXED = ('each material\'s work arrays have a fixed size that is never 0 (0x0056613C, for three coordinate sets), so '
         '0x00110710\'s answer and the words are never 0')
OBJECT_WAIVE = ([(a, 'failed') for a in (0x0016DB28, 0x0016DBF0)] +
                [(a, 'run') for b in (0x0016DB2C, 0x0016DBF4) for a in range(b, b + 12, 4)] +            # HEAP
                [(0x0016E014, 'failed'), (0x0016E02C, 'failed'), (0x0058BB10, 'failed'), (0x0058BB14, 'held'),
                 (0x0058BB2C, 'failed')] +                                                               # WITHIN
                [(0x0016E134, 'held')] +                                                                 # GUARD
                [(0x00566B80, 'held'), (0x00566BA8, 'held'), (0x00566BAC, 'held')])                      # FIXED


@test('startup_bch_objects', sources=startup_run.SOURCES + ME)
def bch_objects(c):
    """A model file's objects (0x0016E460, read by 0x0016DAD0): the material states, the skeleton, each material's
    uniform record, depth and alpha flags and command list, and the bounding box, compared byte for byte at create_'s
    end (docs/bch.md, "The models' objects")."""
    startup_run.run(c, 'startup_bch_objects', [(NORMAL, o) for o in OBJECT_CASES], waive=OBJECT_WAIVE,
                    functions=OBJECT_FUNCTIONS)


BOOMA = 'World/PlayerItem/BoomerangA.bch'          # a model and a skeletal animation of one track (record 0x58C)
BOMBS = 'World/GetItem/BombS.bch'                  # a model and a material animation
NET = 'World/GetItem/GtEvNet.bch'                  # a model and a material animation with a texture track
DEMO7 = 'World/Demo/Demo7.bch'                     # models and visibility animations
RUPEE = 'World/GetItem/Rupee.bch'                  # a material animation of two tracks (entries 0x568, 0x584)
ANIM_FUNCTIONS = [(0x00133600, 400), (0x003FA0B0, 280), (0x003FA1C8, 280), (0x003FA2E0, 276), (0x003FA3F4, 52),
                  (0x003FB084, 276), (0x003FB198, 56), (0x005675BC, 376)]
# GtEvNet: the material animation's record at 0x7E8 (+5 its kind, +0x10 its tracks' count, +0x1C its textures'), its
# one track's entry at 0x814 (+4 its kind, +6 6), the textures' names' words at 0x808 and 0x80C ("Stick.0" 0x77,
# "Stick.1" 0x7F, "mt_Stick" 0xAF from the strings). BoomerangA: its record at 0x58C, its track's entry at 0x5A8.
# Demo7: the visibility animation's entries at 0x3AE6C and 0x3AE88 ("love_mesh" 0x7CD). Rupee: its second track's name
# word at 0x584 ("tRupee" 0x60). A name's word is moved rather than its text, which the thing it names may share.
ANIM_CASES = [
    MGR + full(BOOMA) + full(BOMBS) + full(NET) + full(SLIT) + full(DEMO050),
    MGR + full(DEMO7),
    # every kind of track a material animation marks, and kinds it doesn't (0, 0x0D, 0x1C, 0x30: taken as 0)
    MGR + [op for k in (7, 8, 9, 10, 11, 0xC, 0xE, 0x10, 0x12, 0x16, 0x19, 0x1A, 0x1B, 0, 0xD, 0x1C, 0x30)
           for op in full(NET, (0x818, k))],
    # names not found: the track's, one texture's, both; the animation of kind 2 (shapes) and 3 (none) on a model; no
    # texture track; no tracks, no textures; kind 0x30 and no tracks for bones and for shapes
    MGR + full(NET, (0x814, 0x77)) + full(NET, (0x808, 0xAF)) + full(NET, (0x808, 0xAF), (0x80C, 0xAF)) +
    full(NET, (0x7ED, 2)) + full(NET, (0x7ED, 3)) + full(NET, (0x81A, 0)) + full(NET, (0x7F8, 0)) +
    full(NET, (0x804, 0)) + full(BOOMA, (0x5AC, 0x30)) + full(BOOMA, (0x59C, 0)) + full(NET, (0x7ED, 2), (0x7F8, 0)) +
    full(NET, (0x7ED, 2), (0x818, 0x30)) + full(RUPEE, (0x584, 0x60)),
    # a visibility animation with a track of kind 0x30 and a name not found
    MGR + full(DEMO7, (0x3AE70, 0x30), (0x3AE71, 0), (0x3AE88, 0xCD), (0x3AE89, 0x07)),
]
# GtEvNet's texture binder (0x003FB084) alone, with arrays no object has: room for none, fewer than its two textures, as
# many, and more, some of the words there already
ANIM_CASES += [MGR + full(NET) + ['atex 0 %x %s' % (len(v), ' '.join(map(str, v))) for v in
                                  ([], [0], [1], [0, 0], [1, 0], [0, 1], [1, 1], [0, 0, 0, 1])]]
# ... no room in the heap for the animation's object, its targets, its textures
ANIM_CASES += [MGR + full(NET, fill=k) for k in (0x7C8, 0x7F8, 0x808)]
ROOMY = ('each array is made for the very count its binder reads (the record\'s +0x10), so there are never '
         'more tracks than room, nor room past them to fill')
BELOW = 'a kind from 1 to 11, less one, is always below 11'
TABLE = 'the words from 0x00567610 to 0x0056767F are 0x005675BC\'s jump table, data and not code'
ANIM_WAIVE = ([(0x00133614, 'failed')] + [(a, 'run') for a in range(0x00133618, 0x00133628, 4)] +          # HEAP
              [(a, k) for a in (0x003FA0D4, 0x003FA0D8, 0x003FA1EC, 0x003FA1F0, 0x003FA304, 0x003FA308, 0x003FA17C,
                                0x003FA294) for k in ('held',)] +
              [(a, 'failed') for a in (0x003FA180, 0x003FA298, 0x003FA3AC)] +
              [(a, 'run') for b in (0x003FA184, 0x003FA29C, 0x003FA3B0) for a in range(b, b + 0x20, 4)] +    # ROOMY
              [(0x0056769C, 'failed'), (0x005676A0, 'held')] +                                            # BELOW
              [(a, 'run') for a in range(0x00567610, 0x00567680, 4)])                                     # TABLE


@test('startup_bch_animations', sources=startup_run.SOURCES + ME)
def bch_animations(c):
    """A .bch file's animation objects (0x00133984, bound by 0x00133600): each track's target in the first model, a
    material animation's textures and the material states it marks, compared byte for byte at create_'s end
    (docs/bch.md, "The animations' objects")."""
    startup_run.run(c, 'startup_bch_animations', [(NORMAL, o) for o in ANIM_CASES], waive=ANIM_WAIVE,
                    functions=ANIM_FUNCTIONS)
