"""The layout build (0x004045A8, 0x00404664; src/game/layout/layout.cpp, pane.cpp, material.cpp; docs/startup-world.md
"Start-up G-a"): layouts of the player's own copy, read from its archives at run time by name, built as the game builds
them (a game layout, vtable 0x006EE450), with and without a control creator; every byte written of every block the
build made is compared (tests/objects/startup_render.py, 'rlay'), against the original in Unicorn after main and the
run.

The cases after the dump's own (those with 'rpat') are made-up inputs, not the game's data: no layout the game ships
has them. They reach code no shipped layout does.

What the dump's layouts never reach before a text box (not ported, so the build stops there on both sides) is reached
by changing the loaded file in memory on both sides ('rpat'), the changes worked out here from the dump at run time: a
txt1 block made a pan1 (its first 0x54 bytes are a pane's), so the usd1 blocks after them are reached, and a
material's maps and stages changed, so every shader kind is. No usd1 block of the dump comes before a text box or a
window (they follow 50 txt1 blocks and 20 prt1 blocks, each after one), and its two-map materials start with the stage
modes 0, 1, 2 and 5 only."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)
_TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools')
if _TOOLS not in sys.path:
    sys.path.insert(0, _TOOLS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_layout_build.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
# the start-up's region record, the layout singleton made and set up with its fonts and Lyt_Common loaded (slot 2)
BASE = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rlyo', 'rfont 1',
        'rlyt 0']
COMMON, DUNGEON, FIELD, GAME, MENU = 2, 5, 7, 8, 10   # archive slots (kLayoutArchives)
ARCHIVES = {COMMON: 'Lyt_Common', DUNGEON: 'Lyt_Dungeon', FIELD: 'Lyt_Field', GAME: 'Lyt_Game', MENU: 'Lyt_Menu'}
NO_UI = 'fault@4058d0'   # a game's text box laid out with no UI singleton


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


def u16(b, o):
    return struct.unpack_from('<H', b, o)[0]


_files = {}


def layout_file(slot, name):
    """The layout file `name` of archive slot `slot`, from the player's dump."""
    if slot not in _files:
        import szs_reader
        rom = szs_reader.open_dump(os.environ['ALBW_DUMP'])
        path = [p for p in rom.files if p.endswith('/%s.arc' % ARCHIVES[slot])][0]
        data = rom.read(path)
        if data[:4] == b'Yaz0':
            data = szs_reader.yaz0_decompress(data)
        sarc = szs_reader.Sarc(data)
        _files[slot] = {e.name.split('/')[-1][:-6]: sarc.read(e) for e in sarc.entries if e.name.endswith('.bflyt')}
    return _files[slot].get(name)


def blocks(b):
    out, at = [], u16(b, 6)
    for _ in range(u16(b, 0x10)):
        out.append((b[at:at + 4].decode('latin1'), at))
        at += u32(b, at + 4)
    return out


def lay(slot, name, *more):
    return ' '.join(['rlay', '%x' % slot, name.encode().hex()] + list(more))


def pat(slot, name, off, data):
    return 'rpat %x %s %x %s' % (slot, name.encode().hex(), off, data.hex())


def panes_for_stops(slot, name, seen=None):
    """Every txt1 block of `name` and the layouts of its parts made a pan1."""
    seen = set() if seen is None else seen
    if name in seen:
        return []
    seen.add(name)
    layout_file(slot, name)
    if name not in _files[slot]:   # a part's layout from another archive: the build reads through null there
        return ['missing ' + name]
    b, ops = _files[slot][name], []
    for k, at in blocks(b):
        if k == 'txt1':
            ops.append(pat(slot, name, at, b'pan1'))
        elif k == 'prt1':
            part = b[at + 0x60 + 0x28 * u32(b, at + 0x54):].split(b'\0')[0].decode()
            ops += panes_for_stops(slot, part, seen)
    return ops


def two_map_material(slot, name):
    """The first picture's material with two maps and a stage: its offset in the file and its flags."""
    b = layout_file(slot, name)
    mats = [at for k, at in blocks(b) if k == 'mat1'][0]
    for k, at in blocks(b):
        if k in ('txt1', 'wnd1', 'prt1'):
            break
        if k != 'pic1':
            continue
        m = mats + u32(b, mats + 0xC + 4 * u16(b, at + 0x64))
        f = u32(b, m + 0x24)
        if f & 3 == 2 and f >> 6 & 7:
            return m, f
    raise AssertionError('%s has no picture with a two-map material before a stop' % name)


def shader(slot, name, maps, stage_bytes):
    """Patches giving the first two-map material `maps` maps and the stage modes `stage_bytes` from stage 0."""
    b = layout_file(slot, name)
    m, f = two_map_material(slot, name)
    f = (f & ~3) | maps
    ops = [pat(slot, name, m + 0x24, struct.pack('<I', f))]
    if maps == 3:   # the third map is the next four bytes: its texture index must be one of the list's
        texl = [at for k, at in blocks(b) if k == 'txl1'][0]
        assert u16(b, m + 0x28 + 8) < u32(b, texl + 8), 'the third map names no texture of the list'
    if len(stage_bytes) > f >> 6 & 7:   # more stages: what follows them is read later in the file
        f = (f & ~0x1C0) | len(stage_bytes) << 6
        ops[0] = pat(slot, name, m + 0x24, struct.pack('<I', f))
    st = m + 0x28 + 4 * (f & 3) + 0x14 * (f >> 2 & 3) + 8 * (f >> 4 & 3)
    assert len(stage_bytes) <= f >> 6 & 7
    for i, s in enumerate(stage_bytes):
        ops.append(pat(slot, name, st + 4 * i, bytes([s])))
    return ops


def wpat(slot, name, off, data):
    """A change to the first window of `name`: `data` (hex) at `off` into its block, or with 'c<off>' into its
    content."""
    at = block(slot, name, 'wnd1')
    if isinstance(off, str):
        off = u32(layout_file(slot, name), at + 0x68) + int(off[1:], 16)
    return pat(slot, name, at + off, bytes.fromhex(data))


def block(slot, name, kind_, n=0):
    """The offset of the n-th block of that kind."""
    return [at for k, at in blocks(layout_file(slot, name)) if k == kind_][n]


def pane_block(slot, name, pane):
    b = layout_file(slot, name)
    return [at for k, at in blocks(b) if k in ('pan1', 'pic1', 'bnd1', 'prt1', 'txt1', 'wnd1')
            and b[at + 0xC:at + 0x24].split(b'\0')[0] == pane.encode()][0]


def material_of(slot, name, pane):
    b = layout_file(slot, name)
    mats = block(slot, name, 'mat1')
    return mats + u32(b, mats + 0xC + 4 * u16(b, pane_block(slot, name, pane) + 0x64))


def retype(slot, name, at, kind_):
    return pat(slot, name, at, kind_.encode())


def name24(slot, name, at, text):
    return pat(slot, name, at, text.encode())


def F32(f):
    return struct.pack('<f', f)


LONG = 'ABCDEFGHIJKLMNOPQRSTUVWX'   # a name of the whole 24 bytes, no 0
KINDS = ['pan1', 'pic1', 'txt1', 'wnd1', 'bnd1', 'prt1', 'lyt1', 'txl1', 'fnl1', 'mat1', 'cnt1', 'pas1', 'pae1', 'grp1',
         'grs1', 'gre1', 'usd1']
# each kind with its first character one more and one less: kinds the loader doesn't know, either side of each it does
UNKNOWN = [chr(ord(k[0]) + d) + k[1:] for k in KINDS for d in (1, -1)]
EMPTY_BTN = 'Gm_SelectItemEmptyBtn'
# blocks whose loss changes nothing but the groups
SAFE = [(GAME, EMPTY_BTN, kd) for kd in ('cnt1', 'grs1', 'gre1', 'grp1')]


def unknown_kinds(i):
    return [retype(GAME, EMPTY_BTN, block(GAME, EMPTY_BTN, kd), new) for (_, _, kd), new in zip(SAFE, UNKNOWN[i:i + 4])]


def rupee_parts():
    """Gm_RupeeT changed: its first part magnified 2 across, its second 2 down, the first part's properties
    overriding everything (0xFF) and all but the visibility and the translation (0x75), its third named whole by the 24 bytes in both the
    property and Gm_RupeeNum's pane, its fourth taking Gm_RupeeT's first picture after the part as its pane; in
    Gm_RupeeNum, one picture sized by the magnification alone (+0x0B 0), one as it is (1), one from the middle (5)."""
    t, b = 'Gm_RupeeT', layout_file(GAME, 'Gm_RupeeT')
    first, second = block(GAME, t, 'prt1'), block(GAME, t, 'prt1', 1)

    def prop(i):
        return first + 0x60 + 0x28 * i
    pic_after = [at for k, at in blocks(b) if k == 'pic1' and at > first][0]
    num = 'Gm_RupeeNum'
    return [pat(GAME, t, first + 0x58, F32(2.0)), pat(GAME, t, second + 0x5C, F32(2.0)),
            pat(GAME, t, prop(0) + 0x19, b'\xff'), pat(GAME, t, prop(1) + 0x19, b'\x75'),
            name24(GAME, t, prop(2), LONG), pat(GAME, t, prop(3) + 0x1C, struct.pack('<I', pic_after - first)),
            pat(GAME, num, pane_block(GAME, num, 'P_Num_01') + 0xB, b'\x00'),
            pat(GAME, num, pane_block(GAME, num, 'P_Num_03') + 0xB, b'\x01'),
            pat(GAME, num, pane_block(GAME, num, 'P_Num_00') + 9, b'\x05'),
            name24(GAME, num, pane_block(GAME, num, 'P_Num_02') + 0xC, LONG)]


def key_groups():
    """Gm_Key's group G_Switch_00 naming the root pane, a pane there is none of, and a pane named by all 24 bytes;
    its picture P_Bright_00 with 4 sets of coordinates (3 kept) and P_OutEffects_00 with none."""
    k = 'Gm_Key'
    g = block(GAME, k, 'grp1', 1)
    return [name24(GAME, k, g + 0x24, 'RootPane\0'), name24(GAME, k, g + 0x24 + 0x18, 'P_None\0'),
            name24(GAME, k, g + 0x24 + 0x30, LONG), name24(GAME, k, pane_block(GAME, k, 'P_Key_00') + 0xC, LONG),
            pat(GAME, k, pane_block(GAME, k, 'P_Bright_00') + 0x66, b'\x04'),
            pat(GAME, k, pane_block(GAME, k, 'P_OutEffects_00') + 0x66, b'\x00')]


def key_material(flags_or, tcg_kinds):
    """Gm_Key's P_Key_00 material with more parts named in its flags (read from the bytes after it) and its
    coordinate generators of those kinds."""
    k, b = 'Gm_Key', layout_file(GAME, 'Gm_Key')
    m = material_of(GAME, k, 'P_Key_00')
    f = u32(b, m + 0x24) | flags_or
    ops = [pat(GAME, k, m + 0x24, struct.pack('<I', f))]
    tcg = m + 0x28 + 4 * (f & 3) + 0x14 * (f >> 2 & 3)
    return ops + [pat(GAME, k, tcg + 8 * i + 1, bytes([kind_])) for i, kind_ in enumerate(tcg_kinds)]


def key_material_set(flags_and, flags_or=0, pane='P_Key_00'):
    """Gm_Key's material of that picture with its flags masked and set (the parts after the flags read where the
    counts say)."""
    k, b = 'Gm_Key', layout_file(GAME, 'Gm_Key')
    m = material_of(GAME, k, pane)
    return [pat(GAME, k, m + 0x24, struct.pack('<I', (u32(b, m + 0x24) & flags_and) | flags_or))]


def key_map_bytes(pane, i, b2, b3):
    """Map i of Gm_Key's material of that picture: its wrap and filter bytes."""
    m = material_of(GAME, 'Gm_Key', pane)
    return [pat(GAME, 'Gm_Key', m + 0x28 + 4 * i + 2, bytes([b2, b3]))]


def key_texture_name(at, data):
    """Bytes of Gm_Key's first texture name changed (from its `at`-th character)."""
    b = layout_file(GAME, 'Gm_Key')
    tx = block(GAME, 'Gm_Key', 'txl1')
    return [pat(GAME, 'Gm_Key', tx + 0xC + u32(b, tx + 0xC) + at, data)]


# 0x00404360 (the base layout's part build) is left out: no base layout is ever made (0x00404C78's two callers set the
# game's vtable), so nothing reaches it; ported and never called.
FUNCTIONS = [(0x00404138, 36), (0x00405138, 892),
             (0x00112354, 16), (0x0026EA80, 244), (0x003FF898, 56), (0x003FFEA8, 132), (0x00400074, 124),
             (0x004001B4, 160), (0x00400254, 728), (0x00400540, 244), (0x0040415C, 432), (0x004045A8, 88),
             (0x00404664, 1556), (0x00404CC8, 40), (0x00404CF0, 564), (0x00404F24, 100), (0x00404F88, 52),
             (0x00404FBC, 80), (0x004054E4, 304), (0x004060E0, 1212), (0x00406674, 64), (0x004066B4, 3400),
             (0x004073FC, 168), (0x004074A4, 128), (0x005037FC, 160), (0x00405F04, 28), (0x0026E7D4, 60),
             (0x0040071C, 44), (0x0050389C, 160), (0x00404C78, 80), (0x00404500, 80), (0x003FD69C, 60),
             (0x0040064C, 68), (0x0058FBE8, 20), (0x0040411C, 28)]
# 0x0040411C (a block given back) is reached on its own ('rfree'): the build's two callers, 0x004074A4 and 0x004060E0,
# give back a block only when the object already has one, and the build calls each once on a new object. It ends in
# the allocator's free (0x00503BDC).


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Not reached, each for the reason given:
TREE = 'every layout archive of the dump holds textures (all 16 Lyt_*.arc have .bflim files): the tree is never empty'
SAME = ("the tree's keys are the archive's own file names, never the layout file's text: a name is never the key's own "
        'address')
NODE = "the lookup ends at the compare only from a node, never null"   # 0x0026EAA4, 0x0026EB64
RECURSIVE = "0x003FFEA8's one caller, 0x00400540, always searches the children"
GUARD = ("the identity's guard gives 0 only when another thread finished its set-up between the two checks: the start-up "
         'is one thread there')
PARTS = ("no base part (type 0x00714C90) is made: the game's own parts are another type, so the size's walk up never "
         'stops at one (docs/discoveries.md)')
BASE_ONLY = ("no base layout is made (0x00404C78's callers set the game's vtable): the game's factory, 0x005037FC, takes "
             "txt1 and prt1 itself and passes only pan1, pic1, bnd1 and wnd1 to the base's")
NOT_ZERO = ('an address of a block of the archive or the heap plus an offset, tested against 0 by the compiler: never 0; '
            "or a constructor's own object, never null")
FRAMES = ('the window\'s frame count is tested nonzero before its array is made, and tested again in the clearing '
          'loop; each entry\'s address is tested against 0 (NOT_ZERO)')
NESTED = ('no part property of the dump overrides a part inside a part (40 parts hold parts, none overridden), and the '
          "dump's nested parts name Cm_ItemIcon, which is Lyt_Common's: reached with the game's own accessor (ALBW-283)")
TABLES = 'jump tables: words, not instructions'
FORMATS = 'textures of formats 0, 1, 4, 6 and 7: the dump has none (its layouts use 2, 3, 5, 8, 9, 10, 11, 18 and 19)'
FILTERS = ("the filter table on the stack holds 0 and 3 only (a filter past it stops, FIX (A)): the filters 2, 4 and 5 "
           'are never read')
SWAPPED = ("every texture of the dump has +0x0F's bits 2 and 3 set (the map straight): the swapped branch is reached "
           'only by maps left as made, whose GPU format word is never 0xC')
NEW = ('the build calls 0x004060E0, 0x004074A4 and 0x004073FC once each on a new object: no block yet, no room yet, '
       'nothing copied yet, and never with a count of 0')
CLAMPS = 'counts of two bits checked against 3 and 6: never past them'
AGAIN = 'the same count tested again after the first test let it through'
INSIDE = "tests of a count's room inside the test of the count itself: the room is at least the count"
UNROLLED = 'the projection maps are copied two at a time: a second round needs 4 or more, past their two bits'
KINDS = ('the kinds after 12 and 13: three maps and an indexed stage always have a stage; maps of 2 bits past 0, 1 '
         'and 2 are 3')

WAIVE = ([(0x00405374, 'held'), (0x00405380, 'failed'), (0x00405384, 'failed')] +                             # FRAMES
         [(0x0026EAA4, 'held')] +                                                                          # TREE
         [(0x0026EAEC, 'failed'), (0x0026EAF0, 'failed'), (0x0026EAF4, 'held')] +                         # SAME
         [(0x0026EB3C, 'failed')] +                                                                       # NODE
         [(0x003FFED0, 'held')] + [(0x004001E8, 'held')] + [(0x00400448, 'held')] +                       # RECURSIVE, GUARD, PARTS
         [(0x00404184, 'held'), (0x004041A4, 'held')] + _runs(0x004041AC, 0x004041C4) +                  # BASE_ONLY
         _runs(0x0040422C, 0x00404260) + _runs(0x004042CC, 0x004042FC) +
         [(0x00404988, 'held'), (0x004049EC, 'failed'), (0x00404B2C, 'held'), (0x00404C24, 'held'),     # NOT_ZERO
          (0x00406568, 'held'), (0x00406960, 'failed'), (0x00406A74, 'held'), (0x00406B50, 'held'),
          (0x00406CE4, 'held'), (0x00406F5C, 'held')] +
         [(0x00404AA0, 'failed'), (0x00404AA4, 'held'), (0x00404AA8, 'failed')] +                         # NESTED
         _runs(0x00404D14, 0x00404D5C) + _runs(0x00407394, 0x004073B0) +                                  # TABLES
         _runs(0x00404D68, 0x00404D74) + _runs(0x00404D90, 0x00404DA4) +                                  # FORMATS
         [(0x00404E34, 'failed'), (0x00404E38, 'held'), (0x00404E68, 'failed'), (0x00404E78, 'held'),   # FILTERS
          (0x00404EB0, 'failed'), (0x00404EB4, 'held'), (0x00404EE8, 'failed'), (0x00404EF4, 'failed')] +
         _runs(0x00404EF8, 0x00404EF8) +
         [(0x00404EC4, 'held'), (0x00404EC8, 'failed')] +                                                 # SWAPPED
         [(0x0040617C, 'failed')] + _runs(0x00406180, 0x004061A0) +                                       # NEW
         [(0x00407404, 'failed'), (0x00407414, 'held'), (0x004074B8, 'held'), (0x004074C8, 'failed'),
          (0x00407504, 'held')] + _runs(0x004074CC, 0x004074D8) +
         [(0x00406848, 'held'), (0x00406854, 'held'), (0x00406864, 'failed'), (0x00406884, 'held')] +   # CLAMPS
         [(0x004069B8, 'held')] +                                                                          # AGAIN
         [(0x00406CDC, 'held'), (0x00406D2C, 'held'), (0x00406F4C, 'failed'), (0x00406F50, 'held'),     # INSIDE
          (0x00406FAC, 'held')] +
         [(0x00407008, 'held')] +                                                                          # UNROLLED
         [(0x00407160, 'failed'), (0x0040718C, 'held'), (0x00407208, 'held'), (0x00407294, 'held')] +   # KINDS
         _runs(0x00407164, 0x00407164))

GAME_BASE = BASE + ['rarc %x 1' % GAME]


def by_start(cases, starts):
    """The cases, those that begin with each of `starts` one after another: startup_run.run keeps the state after a
    start's ops, and only a few such states at once. `starts`: a longer one before the shorter one it begins with."""
    def place(ops):
        return next((k for k, s in enumerate(starts) if ops[:len(s)] == s), len(starts))
    return sorted(cases, key=lambda case: place(case[0]))


def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    return [
        (BASE + [lay(COMMON, 'Cm_ScreenB')], None),
        (GAME_BASE + [lay(GAME, 'Gm_SelectItemEmptyBtn')], None),
        (GAME_BASE + [lay(GAME, 'Gm_SelectItemEmptyBtn', 'c')], None),
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'c')], None),
        (GAME_BASE + [lay(GAME, 'Gm_Key')], None),
        (GAME_BASE + [lay(GAME, 'Gm_DoButton')], NO_UI),
        (BASE + [lay(COMMON, 'Cm_SelectFrame')], None),
        (GAME_BASE + panes_for_stops(GAME, 'Gm_DoButton') + [lay(GAME, 'Gm_DoButton', 'c')], None),
        (BASE + panes_for_stops(COMMON, 'Cm_MessageWindowNomalT') + [lay(COMMON, 'Cm_MessageWindowNomalT', 'c')], None),
        (GAME_BASE + panes_for_stops(GAME, 'Gm_GameOverT') + [lay(GAME, 'Gm_GameOverT')], None),
    ] + [
        # the shader kinds (0x004066B4's end): two maps by stage 0's mode through the jump table at 0x00407388 (past 8
        # and not 9 to 11, kind 3), a stage of mode 9 to 11 (12), three maps (0, 11, 13, and 14 by stage 1's mode 11)
        # three maps and one stage: stage 1 is read all the same, past the block here (FIX (A), docs/fixes.md)
        (GAME_BASE + shader(GAME, 'Gm_Key', maps, stages) + [lay(GAME, 'Gm_Key')],
         'ours@4071e8' if (maps, stages) == (3, [9]) else None)
        for maps, stages in [(2, [m]) for m in (1, 3, 4, 5, 6, 7, 8, 12, 0xFF, 9)] + [
            (2, [0, 10]), (2, [0, 11]), (3, [0]), (3, [4, 5, 1, 2]), (3, [6]), (3, [0, 3]), (3, [9]), (3, [0, 11]),
            (3, [10, 0])]
    ] + [
        # its part's layout (Cm_ItemIcon) is Lyt_Common's: the game finds it through its own accessor over more than one
        # archive (vtable 0x006E36D4, ALBW-283), where this case moves; through Lyt_Game's alone there is no file, read
        # through null (0x003E6600)
        (GAME_BASE + [lay(GAME, 'Gm_SelectItemBtn')], 'fault@3e6604'),
    ] + [
        # Made-up inputs from here on (see above): the loaded files changed in memory, never the game's own layouts.
        # kinds the loader skips, in the place of blocks whose loss changes nothing but the groups
        (GAME_BASE + unknown_kinds(i) + [lay(GAME, EMPTY_BTN)], None)
        for i in range(0, len(UNKNOWN), 4)
    ] + [
        (BASE + [pat(COMMON, 'Cm_ScreenB', 0x10, b'\0\0'), lay(COMMON, 'Cm_ScreenB')], None),   # no blocks
        (BASE + [pat(COMMON, 'Cm_ScreenB', 0x10, b'\x06\0'), lay(COMMON, 'Cm_ScreenB')], None),   # a picture last
        # the groups after the second grp1 one level further down (it made a grs1): not made
        (GAME_BASE + [retype(GAME, 'Gm_RupeeNum', block(GAME, 'Gm_RupeeNum', 'grp1', 1), 'grs1'),
                      pat(GAME, 'Gm_RupeeNum', block(GAME, 'Gm_RupeeNum', 'grp1', 2) + 0x20, b'\0\0'),
                      lay(GAME, 'Gm_RupeeNum')], None),
        (GAME_BASE + [pat(GAME, 'Gm_RupeeNum', block(GAME, 'Gm_RupeeNum', 'grp1', 1) + 0x20, b'\0\0'),
                      lay(GAME, 'Gm_RupeeNum')], None),   # a group of no panes
        (GAME_BASE + rupee_parts() + [lay(GAME, 'Gm_RupeeT')], None),
        # a part with no properties: its layout's name where the first would be
        (GAME_BASE + [pat(GAME, 'Gm_RupeeT', block(GAME, 'Gm_RupeeT', 'prt1') + 0x54, b'\0\0\0\0'),
                      name24(GAME, 'Gm_RupeeT', block(GAME, 'Gm_RupeeT', 'prt1') + 0x60, 'Gm_RupeeNum\0'),
                      lay(GAME, 'Gm_RupeeT')], None),
        (GAME_BASE + key_groups() + [lay(GAME, 'Gm_Key')], None),
        # a texture name no texture has (the first name's place moved to the first material's name)
        (GAME_BASE + [pat(GAME, 'Gm_Key', block(GAME, 'Gm_Key', 'txl1') + 0xC, struct.pack(
            '<I', block(GAME, 'Gm_Key', 'mat1') + u32(layout_file(GAME, 'Gm_Key'), block(GAME, 'Gm_Key', 'mat1') + 0xC)
            - block(GAME, 'Gm_Key', 'txl1') - 0xC)), lay(GAME, 'Gm_Key')], None),
        # every part of a material: alpha compare, both blend modes, indirect, 3 projection maps, the font shadow, 7
        # stages (6 kept), the 0x800 flag, coordinates of the projection kinds; and one blend mode alone
        (GAME_BASE + key_material(0x200 | 0x400 | 0x800 | 0x1000 | 0x4000 | 3 << 15 | 0x20000 | 7 << 6, [3, 4])
         + [lay(GAME, 'Gm_Key')], None),
        (GAME_BASE + key_material(0x400, [5, 1]) + [lay(GAME, 'Gm_Key')], None),
        # textures of the formats 3, 5, 9 and 10
        (GAME_BASE + [lay(GAME, 'Gm_HeartActive')], None),
        (BASE + ['rarc %x 1' % MENU, lay(MENU, 'Mn_TitleB')], NO_UI),   # its textures, then its text box
        (BASE + ['rarc %x 1' % FIELD, lay(FIELD, 'Gm_PinSticked')], None),
        (BASE + ['rarc %x 1' % FIELD, lay(FIELD, 'Gm_LinkChecker')], None),
    ] + [
        # no room: from the first pane on, and from each next block of Cm_ScreenB's build on (each block 0x10 more)
        # (no room for the root pane: the pae1 after its children reads the null parent's parent, 0x00404B5C)
        (BASE + [lay(COMMON, 'Cm_ScreenB', 'f%x' % room)], 'fault@404b5c' if room == 0 else None)
        for room in (0, 0xB4, 0x184, 0x1B4, 0x264, 0x2A0, 0x2BC, 0x300, 0x310, 0xC4, 0x194, 0x1C4, 0x274, 0x2B0, 0x2CC,
                     0x320)
    ] + [
        # room for Gm_SelectItemEmptyBtn's root pane alone (the bounding box not made); for Gm_RupeeT's four panes
        # before its first part (the part not made), and for the part but not its layout (FIX (A): built through null)
        (GAME_BASE + [lay(GAME, EMPTY_BTN, 'fb4')], None),
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'f2d0')], None),
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'f3a4')], 'fault@503914'),
        # the fill's own block takes 0x10 of the room: the same, each 0x10 more
        (GAME_BASE + [lay(GAME, EMPTY_BTN, 'fc4')], None),
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'f2e0')], None),
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'f3b4')], 'fault@503914'),
    ] + [
        (GAME_BASE + [lay(GAME, 'Gm_RupeeT', 'f0')], 'fault@404b5c'),
        (GAME_BASE + [lay(GAME, 'Gm_DoButton', 'f0')], 'fault@404b5c'),
        # room for Gm_DoButton's four panes and picture (its coordinates, material and the material's block), not for
        # its text box (0x14C)
        (GAME_BASE + [lay(GAME, 'Gm_DoButton', 'f580')], None),
        (BASE + [lay(COMMON, 'Cm_SelectFrame', 'f0')], 'fault@404b5c'),
        # a texture name shorter than the tree's (its 4th character 0) with the maps' filters 0 and wraps 1 and 2 (the
        # map left as made: its bits not straight), and one longer (its 0 made a character)
        (GAME_BASE + key_texture_name(3, b'\0') + key_map_bytes('P_Bright_00', 0, 0x01, 0x02) + [lay(GAME, 'Gm_Key')],
         None),
        (GAME_BASE + key_texture_name(len('Bright_00.bflim'), b'Z') + [lay(GAME, 'Gm_Key')], None),
        # a wrap of 3 and a magnification filter of 2: past the original's tables on its stack (FIX (A))
        (GAME_BASE + key_map_bytes('P_Key_00', 0, 0x03, 0x00) + [lay(GAME, 'Gm_Key')], 'ours@404e60'),
        (GAME_BASE + key_map_bytes('P_Key_00', 0, 0x08, 0x00) + [lay(GAME, 'Gm_Key')], 'ours@404e20'),
        # materials with nothing (no block made), no maps, no transforms, no coordinate generators, no stages, and three
        # maps with no stages
        (GAME_BASE + key_material_set(0) + [lay(GAME, 'Gm_Key')], None),
        (GAME_BASE + key_material_set(~3) + [lay(GAME, 'Gm_Key')], None),
        (GAME_BASE + key_material_set(~0xC) + [lay(GAME, 'Gm_Key')], None),
        (GAME_BASE + key_material_set(~0x30) + [lay(GAME, 'Gm_Key')], None),
        # (two maps and no stages: stage 0's mode is read all the same, past the block here: FIX (A), docs/fixes.md)
        (GAME_BASE + key_material_set(~0x1C0) + [lay(GAME, 'Gm_Key')], 'ours@40737c'),
        (GAME_BASE + key_material_set(~0x1C3, 3) + [lay(GAME, 'Gm_Key')], None),
        # materials of one part each, no maps (reserveMem's compares one by one), and two projection maps
    ] + [
        (GAME_BASE + key_material_set(0, part) + [lay(GAME, 'Gm_Key')], None)
        for part in (0x4, 0x10, 0x40, 0x200, 0x400, 0x1000, 0x4000, 1 << 15, 0x20000)
    ] + [
        (GAME_BASE + key_material(2 << 15, []) + [lay(GAME, 'Gm_Key')], None),
        # the root pane with no children (its pas1, pic1 and pae1 made kinds the loader skips): the group finds nothing
        (BASE + [retype(COMMON, 'Cm_ScreenB', block(COMMON, 'Cm_ScreenB', 'pas1'), 'qas1'),
                 retype(COMMON, 'Cm_ScreenB', block(COMMON, 'Cm_ScreenB', 'pic1'), 'qic1'),
                 retype(COMMON, 'Cm_ScreenB', block(COMMON, 'Cm_ScreenB', 'pae1'), 'qae1'),
                 lay(COMMON, 'Cm_ScreenB')], None),
        # the root pane named by all 24 bytes, and a group naming it so
        (GAME_BASE + [name24(GAME, 'Gm_Key', pane_block(GAME, 'Gm_Key', 'RootPane') + 0xC, LONG),
                      name24(GAME, 'Gm_Key', block(GAME, 'Gm_Key', 'grp1', 1) + 0x24, LONG),
                      lay(GAME, 'Gm_Key')], None),
        # groups naming a part, by its name and by all 24 bytes of one
        (GAME_BASE + [name24(GAME, 'Gm_RupeeT', block(GAME, 'Gm_RupeeT', 'grp1', 1) + 0x24, 'L_Num_00\0'),
                      name24(GAME, 'Gm_RupeeT', block(GAME, 'Gm_RupeeT', 'grp1', 2) + 0x24, LONG),
                      name24(GAME, 'Gm_RupeeT', block(GAME, 'Gm_RupeeT', 'prt1', 1) + 0xC, LONG),
                      lay(GAME, 'Gm_RupeeT')], None),
        # a block given back: the allocator's free, not ported; before the layout singleton sets the allocators, none
        (BASE + ['rfree'], None),
        (BASE[:5] + ['rfree'], 'fault@404128'),
        # a name and a texture's alike for the most characters counted, and for one more: found all the same
        (BASE + ['rarc 2 1', 'rtlong 40000 g', 'rtlong 40001 g'], None),
    ] + [
        # Windows (0x00405138; docs/layout-raster.md "Window constructor"). Cm_SelectFrame's window (kind 0, one frame,
        # flags 0x11, no texture coordinates) changed: each inflation alone, the last one negative; kinds 1, 2 and 3;
        # flags 0, 2 and 3; no frames; one and four (three read) sets of texture coordinates
        (BASE + [wpat(COMMON, 'Cm_SelectFrame', off, data), lay(COMMON, 'Cm_SelectFrame')], None)
        for off, data in ((0x54, '0100'), (0x56, '0100'), (0x58, '0100'), (0x5A, 'ffff'), (0x65, '15'), (0x65, '19'),
                          (0x65, '1d'), (0x65, '00'), (0x65, '02'), (0x65, '03'), (0x64, '00'), ('c12', '01'),
                          ('c12', '04'))
    ] + [
        # kind 2 with the pane's width under the frame's, zero, negative, not a number and past 16 bits
        (BASE + [wpat(COMMON, 'Cm_SelectFrame', 0x65, '19'), wpat(COMMON, 'Cm_SelectFrame', 0x4C, w),
                 lay(COMMON, 'Cm_SelectFrame')], None)
        for w in ('00008040', '00000000', '0000a0c0', '0000c07f', '00a08c47')
    ] + [
        # the dump's other kinds of window: kind 1 with coordinates; kind 2 with one frame and with four; kind 0 with
        # flags 1 and coordinates, four frames and flags 0x11, and a part whose property overrides a window; kind 0 with
        # four frames, flags 2 and coordinates (their text boxes made plain panes)
        (BASE + ['rarc %x 1' % FIELD, lay(FIELD, 'Gm_PinMenuWindow')], None),
        (GAME_BASE + [lay(GAME, 'Gm_CategoryIconBtn')], None),
        (GAME_BASE + [lay(GAME, 'Gm_HangonGaugeL')], None),
        (GAME_BASE + panes_for_stops(GAME, 'Gm_MainSystemCollectB') + [lay(GAME, 'Gm_MainSystemCollectB')], None),
        (BASE + ['rarc %x 1' % MENU] + panes_for_stops(MENU, 'Mn_FileSelectBtn') + [lay(MENU, 'Mn_FileSelectBtn')],
         None),
    ] + [
        # no room for Cm_SelectFrame's window, its content's material, its frames, its frame's material and that
        # material's block; each 0x10 more
        (BASE + [lay(COMMON, 'Cm_SelectFrame', 'f%x' % (room + more))], None)
        for room in (0x168, 0x250, 0x300, 0x318, 0x3C8) for more in (0, 0x10)
    ]


@test('startup_layout_build', sources=startup_run.SOURCES + ME)
def layout_build(c):
    starts = [GAME_BASE, BASE]
    startup_run.run(c, 'startup_layout_build', [(NORMAL, o, s) for o, s in by_start(cases(), starts)], waive=WAIVE,
                    functions=FUNCTIONS, start=starts)
