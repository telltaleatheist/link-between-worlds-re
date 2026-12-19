""".bch files from the player's dump placed and prepared as the loader does (docs/bch.md): a .bch resource's create_
(0x00233F4C) up to its call of 0x003FCCF8, then 0x003FCCF8 (the header's checks, the relocation 0x003FCE5C) up to
its call of the shader set-up 0x003FC8DC, each step called alone on both sides and compared there, every block it
writes byte for byte, the relocated words as the original writes them (tests/objects/bch_image.h), against the
original in Unicorn after main and the run. Edges the dump's files don't reach are bytes of the loaded copy changed
at run time (`bpoke`)."""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_bch_file.py', 'tests/differential/test_resource_load.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x00233F4C, 1072), (0x003FCCF8, 356), (0x003FCE5C, 612), (0x00529744, 196), (0x00529808, 108),
             (0x00529874, 108)]

BOOMERANG = 'World/GetItem/GtEvBoomerangA.bch'    # types 0 to 3, 5, 8, 11 and 14; 5 places listed
FAIRY = 'World/GetItem/GtEvBottleFairy.bch'       # and type 7; 12 listed
BOSS = 'World/Layout/MapTexture/Lyt_DungeonBoss.bch'   # type 10
ITEM = 'World/PlayerItem/ItemCommon.bch'          # types 0 to 2 and 5
FILTER = 'World/Environment/BlackFilter.bch'      # types 0 to 3, 8, 11 and 14
FOG = 'World/Environment/Fog/cave_LiftDark.bch'   # types 0 and 1
OLD = 'World/GetItem/Bee.bch'                     # version 0x20
LIGHT = 'World/Environment/LightSet/bg_dgn_Cave.bch'   # version 6, flags 0xB4


def prep(path, *pokes, align='80', flag='0 0', extra=(), heap=''):
    """The file read whole into a block aligned as given (the direct factory), a .bch resource, bytes of the file
    changed, what the last load was given, then both steps."""
    ops = ['fload d %s any r r %s %s 0 0' % (path, align, align), 'bfile', 'lnew b r 4']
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
STOP = 'after the shader set-up (0x003FC8DC), where the steps stop: it is not ported'
ROOM = ('VRAM was just checked for room with the same size and alignment (0x00529744), so the allocation after it '
        '(0x001B79FC) never gives 0; and a part with a size has a place in the file, so its old place is never 0')
FLAG = 'the last load\'s flag (0x0070BC20) was set when read at 0x002340B0, and nothing between changes it'
GUARD = 'the static\'s guard (0x00100174) is taken by the only thread that gets there'
BANK = ('VRAM addresses are never below bank A\'s start (0x00600660): the allocation gives bank A or B, B the higher; '
        'and a part with a size has a place in the file')
CURSOR = 'a VRAM cursor is an address from 0x1F000000 up, never negative'
ALIGNED = 'the heap gives block A aligned to 4 and block B (the heap\'s or VRAM\'s) to 0x10, as asked'
WAIVE = ([(a, 'run') for a in range(0x003FCF00, 0x003FCF34, 4)] + [(a, 'run') for a in range(0x003FCF74, 0x003FCFAC, 4)] +
         [(a, 'run') for a in range(0x003FCE40, 0x003FCE50, 4)] +                               # POOL, STOP
         [(0x00234114, 'failed'), (0x00234118, 'failed'), (0x0023411C, 'failed'), (0x00234188, 'held'),
          (0x00234364, 'failed'), (0x00234368, 'failed')] +                                      # ROOM
         [(0x0023412C, 'held')] +                                                                # FLAG
         [(0x002341B8, 'held'), (0x002341F4, 'held')] +                                          # GUARD
         [(0x00234214, 'failed'), (0x00234218, 'failed'), (0x002342FC, 'failed')] +              # BANK
         [(0x003FCD38, 'held'), (0x003FCD44, 'failed')] +                                        # ALIGNED
         [(a, 'held') for a in (0x00529764, 0x005297B0, 0x00529820, 0x0052988C)] +
         [(a, 'run') for r in ((0x0052977C, 0x0052978C), (0x005297D0, 0x005297E4), (0x0052983C, 0x00529850),
                               (0x005298A8, 0x005298BC)) for a in range(*r, 4)])                # CURSOR


@test('startup_bch_file', sources=startup_run.SOURCES + ME)
def bch_file(c):
    startup_run.run(c, 'startup_bch_file', [(NORMAL, o) for o in CASES], waive=WAIVE, functions=FUNCTIONS)
