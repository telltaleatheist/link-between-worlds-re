"""Pictures drawn (0x00400AB4 and the material shader 0x00568BD8; src/game/layout/drawer_picture.cpp;
docs/startup-world.md, "Pictures"): layouts of the player's dump drawn as in test_layout_draw.py ('rldraw'), against the
original in Unicorn. Compared: every GPU command, each picture's texture rows, the drawer's rows and the settings it
keeps between pictures.

The layouts are drawn as they are where they have nothing but panes and pictures. For settings no such layout uses, the
first picture's material is written over in the loaded file ('rpat'), the file's later materials giving the room, and
the panes after it made plain ones.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_layout_build import ARCHIVES, COMMON, GAME, F32, blocks, lay, layout_file, pat, retype, u16, u32  # noqa: E402
from test_layout_draw import BASE, GAME_BASE  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_pictures.py', 'test_layout_draw.py', 'test_layout_build.py',
                                          'test_game_ui_setup.py')]
DUNGEON, FIELD, MENU, VERSUS = 5, 7, 10, 11
NAMES = {DUNGEON: 'Lyt_Dungeon', FIELD: 'Lyt_Field', MENU: 'Lyt_Menu', VERSUS: 'Lyt_Versus'}


def real(slot, name, *draws):
    """`name` as the dump has it."""
    ARCHIVES.setdefault(slot, NAMES.get(slot))
    return BASE + ([] if slot == COMMON else ['rarc %x 1' % slot]) + [lay(slot, name)] + list(draws or ('rldraw',))


GAUGE = 'Gm_HangonGauge'   # eleven pictures; its textures 0, 1 and 2 have a color and alpha, color and alpha alone
COLOR, ALPHA = 1, 2
PLAIN_SRT = (0.0, 0.0, 0.0, 1.0, 1.0)


def material(maps=(COLOR,), srts=(PLAIN_SRT,), kinds=(0,), stages=(), test=None, blend=None, blend2=None, projs=(),
             flags=0, colors=(0x00000000, 0xFFFFFFFF)):
    """A mat1 material's bytes from its colors on: `kinds` its coordinate generators', `stages` (mode, alpha mode),
    `test` (function, reference), `blend` and `blend2` four bytes, `projs` (x, y, width, height, layout's size)."""
    word = (len(maps) | len(srts) << 2 | len(kinds) << 4 | len(stages) << 6 | (0x200 if test else 0) |
            (0x400 if blend else 0) | (0x1000 if blend2 else 0) | len(projs) << 15 | flags)
    out = struct.pack('<III', *colors, word)
    out += b''.join(struct.pack('<HBB', m, 0, 0) for m in maps) + b''.join(struct.pack('<5f', *t) for t in srts)
    out += b''.join(struct.pack('<BBHI', 0, k, 0, 0) for k in kinds) + b''.join(bytes([m, a, 0, 0]) for m, a in stages)
    if test:
        out += struct.pack('<If', *test)
    for b in (blend, blend2):
        out += bytes(b) if b else b''
    return out + b''.join(struct.pack('<4fI', *t) for t in projs)


def made(*materials, panes=({},), draws=('rldraw',)):
    """The gauge with only its first pictures left, one for each of `materials`, written over its own; `panes`' changes
    ({offset: bytes}) made to each, the last for the rest."""
    b = layout_file(GAME, GAUGE)
    pics = [at for k, at in blocks(b) if k == 'pic1']
    mats = [at for k, at in blocks(b) if k == 'mat1'][0]
    at = mats + u32(b, mats + 0xC)
    ops = [retype(GAME, GAUGE, p, 'pan1') for p in pics[len(materials):]]
    for i, m in enumerate(materials):
        assert at + 0x1C + len(m) <= mats + u32(b, mats + 4), 'no room for the materials'
        ops += [pat(GAME, GAUGE, mats + 0xC + 4 * i, struct.pack('<I', at - mats)), pat(GAME, GAUGE, at, b'made%d\0' % i),
                pat(GAME, GAUGE, at + 0x1C, m), pat(GAME, GAUGE, pics[i] + 0x64, struct.pack('<H', i)),
                pat(GAME, GAUGE, pics[i] + 8, b'\x01')]
        ops += [pat(GAME, GAUGE, pics[i] + f, d) for f, d in panes[min(i, len(panes) - 1)].items()]
        at += 0x1C + len(m)
    return GAME_BASE + ops + [lay(GAME, GAUGE)] + list(draws)


FUNCTIONS = [(0x0043729C, 88), (0x004054B4, 24), (0x00400AB4, 460), (0x00401160, 700), (0x00401498, 604),
             (0x004016FC, 408), (0x004018A8, 476), (0x00401A98, 504), (0x00401E44, 680), (0x00401C98, 248),
             (0x004010C8, 148), (0x00401D90, 128), (0x004030E4, 112), (0x004032F0, 104), (0x0041F54C, 88),
             (0x0041F5A8, 60), (0x0041F6CC, 44), (0x0041F6F8, 60), (0x0056F468, 36), (0x00568A68, 60),
             (0x00568B68, 88), (0x0040659C, 184), (0x003FF2A8, 768), (0x00568BD8, 188), (0x00568CB8, 776),
             (0x00568FD8, 496)]
# Not reached, each for the reason given:
THREE = 'three textures: 0x00402110 is a stop, and no material of the dump has them; the combiner is partial for it'
WAIVE = [(a, 'run') for a in range(0x00401220, 0x0040123C, 4)]                                             # THREE
# Ruled out by the function itself:
COUNTS = 'the texture and generator counts are two bits: never over 3, nor anything else than 3 once 0, 1 and 2 are out'
NONE = 'the check just before leaves with no generators, so the loop has one at least'
CENTER = 'the middle\'s static guard (0x00714C74): taken once it is seen unset, with one thread'
DEAD = [(0x0040120C, 'held'), (0x004018E4, 'held'), (0x00568C0C, 'held'),                                  # COUNTS
        (0x00568C48, 'held'), (0x00568D04, 'held')]                                                       # NONE, CENTER


COLORS, SETS, ORIGIN, ALPHA_OF, SIZE = 0x54, 0x66, 9, 0xA, 0x4C   # a picture block's fields


def patched():
    """(materials, how) of the gauge's cases: a setting on a picture, or one after another so that what is kept shows."""
    one, alone = material(), material(maps=(ALPHA,))
    none = material(maps=(), srts=(), kinds=())
    red = material(colors=(0x00102030, 0xFF405060))
    two = {'maps': (COLOR, 0), 'srts': (PLAIN_SRT, PLAIN_SRT), 'kinds': (0, 0)}
    turned = (0.25, -0.5, 33.0, 1.5, 0.75)
    many = [one] * 10
    return [
        # the combiner from each number of textures to the next, colors kept and changed
        ((one, one, red, alone, alone, red, none, none, one), {}),
        ((none, red, alone, none, material(maps=(), srts=(), kinds=(), colors=(1, 2)), one), {}),
        ((none, material(flags=0x800), one), {}),
        ((material(flags=0x800), one, material(flags=0x800), alone, material(flags=0x800),
          material(stages=((1, 1),), **two), material(flags=0x800)), {}),
        # two textures: each stage mode, each alpha mode, alpha alone first and second
        (tuple(material(stages=((m, m & 1),), **two) for m in (0, 1, 2)), {}),
        (tuple(material(stages=((m, m & 1),), **two) for m in (3, 5, 4)), {}),
        ((material(projs=((0.0, 0.0, 1.0, 1.0, 0),), **two), material(maps=(ALPHA, COLOR), srts=two['srts'], kinds=(0, 0), stages=((3, 0),)),
          material(maps=(COLOR, ALPHA), srts=two['srts'], kinds=(0, 0), stages=((5, 1),))), {}),
        # the alpha test's functions and references, and no test after one
        (tuple(material(test=(f, r)) for f, r in ((0, 0.0), (1, 0.5), (2, 1.0), (3, 0.25))), {}),
        (tuple(material(test=(f, r)) for f, r in ((4, 0.999), (5, 1.5), (6, -1.0), (7, 0.1))) + (one, one), {}),
        # blending: the usual, each kind given, two kinds, a logic operation, and the usual again
        ((material(blend=(0, 0, 0, 0)), material(blend=(1, 4, 5, 0)), material(blend=(2, 0, 7, 0)),
          material(blend=(3, 7, 1, 0), blend2=(5, 2, 3, 0)), one, one), {}),
        ((material(blend=(0, 0, 0, 1)), material(blend=(0, 0, 0, 16)), material(blend=(1, 9, 9, 0)),
          material(blend=(1, 4, 5, 0), test=(4, 0.5)), one), {}),
        # texture coordinates: turned, scaled, two sets, and none in the file
        ((material(srts=(turned,)), material(srts=((0.1, 0.2, 0.0, 2.0, 1.0),)),
          material(srts=((0.1, 0.2, 0.0, 1.0, 3.0),)), material(srts=((0.0, 0.0, 90.0, 1.0, 1.0),))), {}),
        ((material(srts=((0.1, 0.2, 0.0, 2.0, 0.5),)), material(srts=(turned,)),
          material(maps=(COLOR, 0), srts=(turned, PLAIN_SRT), kinds=(0, 0), stages=((1, 1),))), {'panes': ({SETS: b'\0'},)}),
        # corners that make two rows by one coordinate alone
        ((one, one, one, one), {'panes': tuple({SETS + 2: b''.join(F32(v) for v in uv)} for uv in (
            (0, 0, 1, 0, 0, 1, 1, 1), (0, 0, 1, 0, 0, 1, 0.5, 1), (0, 0, 1, 0.5, 0, 1, 1, 1), (0, 0, 1, 0, 0, 0.5, 1, 1)))}),
        # projected on the pane and from its middle, by the texture's size and the layout's, twice drawn
        ((material(kinds=(3,), projs=((1.0, 2.0, 1.5, 0.5, 0),)), material(kinds=(4,), projs=((-3.0, 4.0, 2.0, 1.0, 1),)),
          material(maps=(COLOR, 0), srts=(turned, PLAIN_SRT), kinds=(4, 3), stages=((1, 0),),
                   projs=((5.0, 6.0, 1.0, 1.0, 0), (0.5, 0.25, -1.0, 2.0, 1))),
          material(maps=(COLOR, 0), srts=(PLAIN_SRT, turned), kinds=(0, 4), stages=((1, 0),),
                   projs=((7.0, 8.0, 1.0, 1.0, 1),)), material(kinds=(5,))), {'draws': ('rldraw', 'rldraw 1')}),
        # corner colors, an alpha, each origin
        (tuple(many[:5]), {'panes': ({COLORS: bytes(range(16)), ALPHA_OF: b'\x80'},
                                     {COLORS: b'\xff' * 8 + bytes(range(8)), ORIGIN: b'\x05'},
                                     {COLORS: b'\xff' * 16, ALPHA_OF: b'\x40', ORIGIN: b'\x0a'},
                                     {COLORS: bytes(range(4)) + b'\xff' * 12, ORIGIN: b'\x06'}, {ALPHA_OF: b'\0'})}),
        # enough together for the matrices' rows to run out
        (tuple(many), {'panes': ({8: b'\x01'},)}),
        # hidden by an alpha of 0 it passes down
        ((one, one), {'panes': ({8: b'\x03', ALPHA_OF: b'\0'}, {8: b'\x03', ALPHA_OF: b'\x7f'})}),
    ]


def cases():
    """The cases, made when the test runs: they read the player's dump, which listing the tests never needs."""
    turned = (0.25, -0.5, 33.0, 1.5, 0.75)
    return [(real(*c), None) for c in (
        (GAME, 'Gm_Key'), (GAME, 'Gm_MGCommonText'), (GAME, 'Gm_HangonGauge', 'rldraw', 'rldraw 1'),
        (DUNGEON, 'Gm_DownButton', 'rldraw', 'rldraw'), (COMMON, 'Cm_LoadIconT'), (MENU, 'Mn_TitleLogoT'),
        (GAME, 'Gm_HeartEffects'), (FIELD, 'Gm_LinkChecker'), (VERSUS, 'Gm_SRCJudgeT'))] + [(made(*c, **k), None)
                                                                                          for c, k in patched()] + [
        # three textures, and a picture with no material
        (made(material(maps=(COLOR, 0, ALPHA), srts=(PLAIN_SRT,) * 3, kinds=(0, 0, 0), stages=((1, 1), (1, 1)))),
         'notported@402110'),
        (made(material(), draws=('rldraw 0 0 0 0 1',)), 'fault@401174'),
        # drawn before: marked as having projected rows with no generators, and with generators that then had none
        (made(material(maps=(), srts=(), kinds=()), material(), material(maps=(COLOR, 0), srts=(PLAIN_SRT,) * 2, kinds=(0, 0),
              stages=((1, 1),)), draws=('rldraw', 'rldraw 0 0 0 0 b')), None),
        # generators past the maps, the transforms, the projection maps and the picture's sets: ours stops
        (made(material(maps=(COLOR,), srts=(PLAIN_SRT,) * 2, kinds=(0, 0))), 'ours@568d24'),
        (made(material(maps=(COLOR, 0), srts=(PLAIN_SRT,), kinds=(0, 0), stages=((1, 1),))), 'ours@568d70'),
        (made(material(maps=(COLOR,), srts=(PLAIN_SRT,), kinds=(0, 0)), panes=({SETS: b'\0'},)), 'ours@568ff0'),
        (made(material(maps=(COLOR,), srts=(PLAIN_SRT,) * 2, kinds=(0, 3), projs=((1.0, 2.0, 1.5, 0.5, 0),)),
              panes=({SETS: b'\0'},)), 'ours@3ff360'),
        (made(material(maps=(COLOR, 0), srts=(PLAIN_SRT,), kinds=(0, 3), stages=((1, 1),),
                       projs=((1.0, 2.0, 1.5, 0.5, 0),))), 'ours@4065b4'),
        (made(material(maps=(COLOR,), srts=(PLAIN_SRT,), kinds=(3,))), 'ours@3ff340'),
        (made(material(kinds=(1,))), 'ours@568ee0'),
        (made(material(kinds=(2,), srts=(turned,))), 'ours@568dd8'),
        # the other format of alpha alone, by itself, after a combiner that is not one's, and as either of two
        (made(material(), material(), material(maps=(), srts=(), kinds=()), material(),
              material(maps=(COLOR, 0), srts=(PLAIN_SRT,) * 2, kinds=(0, 0), stages=((1, 1),)),
              draws=('rldraw', 'rldraw 0 0 0 0 2', 'rldraw 0 0 0 0 3')), None),
        # the drawer alone
        (GAME_BASE + ['rldrawer ' + ' '.join('%x' % v for v in n) for n in (
            (0, 9, 3, 7, 0, 0x1000, 1, 8, 7, 1), (0, 0x1C, 3, 7, 0, 0x1000, 1, 8, 7, 0), (0x17, 9, 9, 7, 7, 0x1000, 1, 8, 7, 1),
            (3, 9, 0, 0x1C, 4, 0x1FD0, 1, 8, 7, 1), (2, 9, 0, 6, 0, 0x1FE0, 1, 8, 7, 1), (1, 0x19, 0, 6, 6, 0x1FF0, 1, 8, 7, 0),
            (3, 0x1A, 0x1A, 6, 0, 0x1FDC, 1, 8, 7, 1))], None),
    ]


@test('startup_layout_pictures', sources=startup_run.SOURCES + ME)
def layout_pictures(c):
    startup_run.run(c, 'startup_layout_pictures', [(NORMAL, o, s) for o, s in cases()], waive=WAIVE, dead=DEAD,
                    functions=FUNCTIONS)
