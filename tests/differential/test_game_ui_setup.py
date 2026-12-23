"""The set-up of the singleton at 0x0070B800 (0x0012D18C; src/game/common/object_0070b800.cpp, layout_holder.cpp,
src/game/layout/animation.cpp; docs/startup-world.md "Start-up G-b"): its two GPU memory objects, the drawers given the
layout singleton's rect drawer, the three command lists for the screens, the cameras (0x0012D58C), and the HOME
button's and loading icon's nodes with their layouts (0x001673D0) and animations (0x00166C20) bound to their groups.
Made and set up in the render task's heap; every byte written of every block it made and the globals it set is
compared (tests/objects/startup_render.py, 'rgui i 1'), against the original in Unicorn after main and the run.
"""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_game_ui_setup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
# the render manager, the layout singleton set up with Lyt_Common loaded, the fonts, the stereo settings and both
# screens' viewports
BASE = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rmk', 'rlyo',
        'rfont 1', 'rlyt 0', 'rcfg 10', 'rtop 1']

# 0x00561C34 and 0x00562060 are reached here with the set-up's one state block; test_render_commands.py covers them.
# The C library's array constructor and guard (0x00100118, 0x00100174) are C++'s own (src/crt/cxa.h), as in start-up F3.
FUNCTIONS = [(0x0012D18C, 1024), (0x0049663C, 56), (0x00400A64, 80), (0x0041E7C4, 124), (0x00115224, 16),
             (0x0012D58C, 848), (0x004388EC, 160), (0x0016739C, 52), (0x00168434, 132), (0x001673D0, 876),
             (0x00359344, 144), (0x003592C4, 128), (0x00568B4C, 12), (0x003FD6F4, 68), (0x00569248, 12),
             (0x001677CC, 1592), (0x0016773C, 144), (0x00168204, 92), (0x00166C20, 1216), (0x003FD888, 164),
             (0x005689D8, 16), (0x00404550, 88), (0x003FF044, 68), (0x003FE298, 16), (0x003FE2A8, 256),
             (0x005689B4, 16), (0x005689C4, 20), (0x003FDF90, 100), (0x003FDD84, 60), (0x003FEF0C, 312),
             (0x004B9958, 40), (0x0012ED04, 52), (0x0044578C, 296), (0x003FFF48, 208), (0x00569238, 16),
             (0x00569228, 16), (0x003FE664, 612)]



def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Not reached, each for the reason given (docs/startup-world.md, "Start-up G-b"):
GUARD = ('the 3x4 identity\'s guard (0x007270F4) was taken by the constructor just before the set-up: always set')
PAD = ('the state block is the set-up\'s own, fixed: each command list is two words short of 16 bytes, padded with two '
       'zero words; there are three lists, a number in the code')
NODE = ('a node that was never made (no room) faults in 0x004B9958 before the check for it; the node list holds 0x40, '
        'and gets two here')
POOL = 'the animations\' and layouts\' names in the functions\' literal pools, not code'
LENGTH = ('an end found by the scan is at most at 0x40000, so the test after it always passes (0x00167428); the name '
          'looked for at 0x001678A8 is the code\'s own "Localize", so that compare ends long before 0x40000')
TEXT = ('no game text box: these layouts have none, and the build stops at text boxes before this (0x00167E48); what is '
        'done with them once loaded is startup_layout_user_data\'s')
ONE = 'every pane kind\'s type chain ends at the pane, one parent up; a pane is never null inside the loop over them'
CALLERS = ('the callers pass no control creator and no group, indices under the count, and 1 or 3 animations; no file '
           'here has shares (0x00166CF4 is our stop)')
LOCALIZE = ('the user name is never the static string itself; a "Localize" picture\'s texture is not ported '
            '(0x001678B8 '
            'is our stop, where the case of it stops)')
RING = ('the ring is searched with an index under its count, from its head, which is 0 at start-up (no archive is '
        'removed): it never wraps; the textures are looked for only after the animation was found in it, so it is '
        'never empty')
CHECKED = ('a check made again after the same one passed (a count nonzero, a pattern block present, a heap address '
           'nonzero), or a constructor\'s result, which is the block it was given')
GROUPS = ('each layout here has one group under its root (G_All_00, G_InOut_00), with panes; names under 24 '
          'characters; a material is never refused for want of links, as there is one per content')
MATERIAL = ('the panes of these groups are pictures and plain panes, one material at most, each made (no room for one '
            'stops the build first); the bind asks for no search of the children')
KINDS = ('every material content of these files has parts, and every part targets; every material the start-up binds '
         'has cap = used = 0x15: no indirect, alpha test or font shadow part; '
         'there is no room for the links only when there is none for the texture array made before them, which then '
         'has no textures; a file\'s textures are counted nonzero before this; every texture named is loaded')

WAIVE = ([(0x0012D258, 'failed')] + _runs(0x0012D25C, 0x0012D2A8) +                                       # GUARD
         [(0x0012D37C, 'held'), (0x0012D390, 'held'), (0x0012D39C, 'failed'), (0x0012D3A0, 'run'),
          (0x0012D3A4, 'run'), (0x0012D3AC, 'failed'), (0x0012D3B0, 'held'), (0x0012D3C0, 'held'),
          (0x0012D3F8, 'failed')] +                                                                       # PAD
         [(0x0012D544, 'held'), (0x0012ED10, 'held')] +                                                   # NODE
         _runs(0x00438980, 0x00438984) + _runs(0x004458A0, 0x004458B0) + _runs(0x00167714, 0x0016771C) +
         _runs(0x00167DF8, 0x00167DFC) +                                                                  # POOL
         [(0x00167428, 'failed'), (0x001678A8, 'failed')] +                                                # LENGTH
         [(0x0016757C, 'failed')] + _runs(0x00167580, 0x0016762C) + _runs(0x00167688, 0x001676F8) +      # TEXT
         [(0x0016754C, 'held'), (0x00167564, 'held'), (0x00167644, 'held'), (0x00167664, 'failed'),
          (0x00167668, 'failed')] +                                                                       # ONE
         [(0x00167524, 'failed'), (0x00167750, 'held'), (0x00167790, 'failed'), (0x00167794, 'held'),
          (0x00166CB8, 'held'), (0x00166CBC, 'held'), (0x00167018, 'failed')] + _runs(0x00166CF4, 0x00166FD8) +
         _runs(0x0016701C, 0x00167028) +                                                                  # CALLERS
         [(0x001677F8, 'held'), (0x00167878, 'held'), (0x001678B4, 'failed')] + _runs(0x001678B8, 0x00167DE8) +
         # LOCALIZE
         [(0x00359364, 'held'), (0x00359374, 'held'), (0x00359378, 'held'), (0x00359388, 'held'),
          (0x003593C8, 'failed'), (0x003593CC, 'run'), (0x003592DC, 'held'), (0x003592EC, 'held'),
          (0x003592F0, 'held'), (0x00359300, 'held')] +                                                   # RING
         [(0x003FD8D8, 'failed'), (0x003FD8E0, 'held'), (0x00404588, 'held'), (0x003FE2F4, 'held'),
          (0x003FE300, 'failed'), (0x003FE328, 'held'), (0x003FE388, 'failed'), (0x003FE38C, 'failed'),
          (0x005689CC, 'failed'), (0x005689D0, 'failed')] +                                               # CHECKED
         [(0x003FDFA0, 'held'), (0x003FDFC4, 'held'), (0x003FDFE4, 'failed'), (0x003FEF58, 'held'),
          (0x003FEF90, 'held'), (0x003FEFBC, 'held'), (0x003FEFFC, 'failed')] +                           # GROUPS
         [(0x003FFF8C, 'failed'), (0x003FFF90, 'failed'), (0x003FFF94, 'held'), (0x003FFFB8, 'failed'),
          (0x003FFFCC, 'held'), (0x003FFFD4, 'failed'), (0x00569240, 'failed'), (0x0056922C, 'failed'),
          (0x00569230, 'held')] + _runs(0x003FFFD8, 0x0040000C) +                                         # MATERIAL
         [(0x003FE67C, 'held'), (0x003FE680, 'held'), (0x003FE698, 'held'), (0x003FE6B0, 'held'),
          (0x003FE6D4, 'held'), (0x003FE79C, 'held'), (0x003FE7D4, 'held'), (0x003FE7E4, 'held'),
          (0x003FE808, 'failed'), (0x003FE830, 'failed'), (0x003FE858, 'failed')])                        # KINDS

LOOP = 'Mn_LoadIconT_Loop'   # the loading icon's first animation, in Lyt_Boot (archive slot 0)


def _loop(off, data):
    """A change to the Loop animation of Lyt_Boot: `data` (hex) at `off` into the file."""
    return 'rpat 0 %s %x %s a' % (LOOP.encode().hex(), off, data)


# Lyt_Boot loaded, then changes to its Loop animation, then a holder of the loading icon's layout bound to it ('rlhold')
BOOT = BASE + ['rarc 0 0']
HOLD = 'rlhold %s %s' % (b'Mn_LoadIconT'.hex(), b'Loop'.hex())
HOME = 'rlhold %s %s' % (b'Cm_HomeBtnB'.hex(), b'InOut'.hex())
# The material kinds and their targets (each target: its index, kind and curve type): a material color (FLMC) with an
# index past eight and a curve type not 2; the first info of two more contents made indirect (FLIM) and alpha test
# (FLAC) ones, and of the fourth a font shadow (FLFS) one, each with a target that passes and one that fails; two kinds
# none of whose targets are looked at, above and below FLTP; a texture transform with an index past both limits, and one
# past the material's own; a texture pattern of the material's map, a second kind and a curve type 2.
KINDS = [_loop(0x8CC, '000902'), _loop(0x8FC, '000103'),
         _loop(0x428, b'FLIM'.hex()), _loop(0x440, '000002'), _loop(0x458, '000301'), _loop(0x4D0, b'FLZZ'.hex()),
         _loop(0x66C, b'FLAC'.hex()), _loop(0x680, '000002'), _loop(0x6B0, '000100'),
         _loop(0x708, '030501'), _loop(0x7E0, '010002'), _loop(0x864, '010102'),
         _loop(0x954, b'FLFS'.hex()), _loop(0x968, '000002'), _loop(0x980, '000700'), _loop(0x9E0, b'FLPC'.hex())]

CASES = [
    (BASE + ['rgui 0 1'], None),
    # set up twice: the drawers already have the rect drawer's buffers, the loading icon is not made again
    (BASE + ['rgui 0 1', 'rgui 0 1'], None),
    # every pane kind's type information, its parent
    (BASE + ['rtypes'], None),
    # a holder of the loading icon's layout and its Loop animation, as made, and with the animation changed
    (BOOT + [HOLD], None),
    (BOOT + KINDS + [HOLD], None),
    (BOOT + [_loop(0x1E, '0000'), HOLD], None),                     # its tag names no group
    (BOOT + [_loop(0x1E, '0200'), HOLD], 'fault@3fefac'),          # two groups: the second is none (FIX (A))
    (BOOT + [_loop(0x8, '00000004'), HOLD], 'fault@3fe2a0'),       # a version not read: no contents (FIX (A))
    (BOOT + [_loop(0x14, b'pah1'.hex()), HOLD], 'notported@166cf4'),   # its tag made the shares
    (BOOT + [_loop(0x14, b'pax1'.hex()), HOLD], None),              # its tag made a block of no kind read
    (BOOT + [_loop(0x54 + 0xE, '0000'), HOLD], None),                # no contents
    # a pane's content and a material's naming nothing in the group
    (BOOT + [_loop(0xFC + 7, '58'), _loop(0x3FC + 10, '58'), HOLD], None),
    (BOOT + [_loop(0x38, b'RootGroup\0'.hex()), HOLD], 'fault@3fefac'),   # its tag names the root group, which
    # the layout's groups do not list: none (FIX (A))
    (BOOT + [_loop(0x54 + 0x14 + 0x14 + 2, '5858'), HOLD], 'fault@3fe7dc'),   # a texture it names is in no
    # archive: read through null (FIX (A))
    # the HOME button's layout and animation in a holder: its root pane made a bounding pane; with no archive in the
    # ring (the layout singleton not set up); with an animation that is in no archive: each animation file read
    # through null (FIX (A))
    (BASE + ['rpat 2 %s bc %s' % (b'Cm_HomeBtnB'.hex(), b'bnd1'.hex()), HOME], None),
    (BASE[:BASE.index('rlyt 0')] + BASE[BASE.index('rlyt 0') + 1:] + [HOME], 'fault@3e6604'),
    (BASE + ['rlhold %s %s' % (b'Cm_HomeBtnB'.hex(), b'Nope'.hex())], 'fault@3e6604'),
    # made up: a layout's name longer than the holder's 64 bytes, and longer than a text's cap (no such layout)
    (BASE + ['rlhold %s -' % (b'p' * 70).hex()], 'fault@3e6604'),
    (BASE + ['rlhold %s -' % (b'p' * 0x40001).hex()], 'fault@3e6604'),
    # its picture's user name made "Lz" (the compare of "Localize" fails past the first character), then "Localize"
    (BASE + ['rpat 2 %s 13c %s' % (b'Cm_HomeBtnB'.hex(), b'Lz'.hex()), HOME], None),
    (BASE + ['rpat 2 %s 13c %s' % (b'Cm_HomeBtnB'.hex(), b'Localize'.hex()), HOME], 'notported@1678b8'),
    # the heap's room cut at each of the set-up's own blocks: each stops at the first object then used through null
    # (FIX (A)), after a cut that leaves the blocks after it no room either
    (BASE + ['rfill 1ba4', 'rgui 0 1'], 'fault@1104a8'),    # the first GPU memory object
    (BASE + ['rfill 9db8', 'rgui 0 1'], 'fault@1104a8'),    # the second
    (BASE + ['rfill 39fc8', 'rgui 0 1'], 'fault@10e4d8'),   # the first command list
    (BASE + ['rfill 3a188', 'rgui 0 1'], 'fault@10e4d8'),   # the third
    (BASE + ['rfill 3a268', 'rgui 0 1'], 'fault@4b9974'),   # the HOME button's node
    (BASE + ['rfill 3a2ec', 'rgui 0 1'], 'fault@1673e4'),   # its holder
    (BASE + ['rfill 3a370', 'rgui 0 1'], 'fault@4045e0'),   # its layout
    (BASE + ['rfill 3a6e0', 'rgui 0 1'], 'fault@1677bc'),   # its animations
    (BASE + ['rfill 3a728', 'rgui 0 1'], 'fault@166ffc'),   # its transform
    (BASE + ['rfill 3a75c', 'rgui 0 1'], 'fault@60b5c4'),   # the transform's links
    (BASE + ['rfill 3a774', 'rgui 0 1'], 'fault@60b5c4'),   # the loading icon's node
    (BASE + ['rfill 3a804', 'rgui 0 1'], 'fault@1673e4'),   # its holder
    (BASE + ['rfill 3b6c8', 'rgui 0 1'], 'fault@1677bc'),   # its animations
    (BASE + ['rfill 3b7b4', 'rgui 0 1'], 'fault@166ffc'),   # its first transform's textures
    (BASE + ['rfill 3b7d8', 'rgui 0 1'], 'fault@166ffc'),   # their links
    (BASE + ['rfill 3b838', 'rgui 0 1'], 'fault@166ffc'),   # its second transform
]


@test('startup_game_ui_setup', sources=startup_run.SOURCES + ME)
def game_ui_setup(c):
    startup_run.run(c, 'startup_game_ui_setup', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS,
                    start=BASE)
