"""The layout singleton's set-up (0x00503A8C; src/game/common/object_0070b898.cpp, docs/startup-world.md "Start-up F1"):
its factory registered for ".arc" files (0x0048B8B8), the font allocator given (0x003FD6D8), the font rectangle drawer
built from World/Shader/nwfont2_RectDrawerShader.shbin (0x003FDFF4, 0x0041F33C, 0x00420574, 0x004205A4 and the
command buffer's 0x003E6A30, 0x003E6A04, 0x003E6A5C; font_rect_drawer.cpp), the archives' slots cleared and Lyt_Common
asked for (0x00503CA4, which stops at the archive factory's resource, 0x006892D0, not ported), with the layout
archives' names (0x005A123C). The singleton is made in the render task's heap; its set-up runs with its archive load cut
('rlyt 1') or not; the archive load runs alone; the drawer is built again from shader files made here ('rshb'), so
that every count and output its commands tell apart is drawn. Every byte written of the singleton, the drawer's block,
the resource manager's list and the allocator words is compared (tests/objects/startup_render.py), against the original
in Unicorn after main and the run.
"""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_layout_setup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
# the start-up's region record (its World archive has the drawer's shader), and the layout singleton made
BASE = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rlyo']

FUNCTIONS = [(0x00503A8C, 336), (0x00503CA4, 432), (0x0048B8B8, 220), (0x003FD6D8, 28), (0x00404350, 16),
             (0x003FDFF4, 80), (0x0041F33C, 132), (0x00404478, 36), (0x0058FAA0, 12), (0x00420574, 48),
             (0x004205A4, 1784), (0x003E6A30, 44), (0x003E6A04, 44), (0x003E6A5C, 52), (0x00689578, 108),
             (0x00111A20, 68), (0x005A123C, 472)]


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


# Not reached, each for the reason given (docs/startup-world.md, "Start-up F1"):
TEXT = 'texts after the code ("arc", the shader\'s path, "/Archive", "%s.arc", the archives\' names)'
LOADED = ('the archive load\'s tail: the load stops in the archive factory\'s resource (0x006892D0, not ported, '
          'ALBW-280) before it returns, so the slot, the ring and the ring\'s wrap are reached with that story')
PAST = ('an index past the 17 names faults reading its name (the word after them is 0) before the slot\'s bound '
        'check')
ONCE = '0x00420574 is called only by 0x003FDFF4, which sets +0x28 and +0x2C together: +0x28 is never found set'
NAME = ('the factory is named "arc", three characters, never 0x40000 long nor as long as its 32-byte buffer; the '
        'factory is the singleton\'s own, never null')
FORMAT = ('an archive\'s path is formatted from a name of at most 11 characters: it fits the 128 bytes, and '
          'vsnprintf never fails')
WAIVE = (_runs(0x00503B9C, 0x00503B9C) + _runs(0x00503BB0, 0x00503BD4) + _runs(0x00503E3C, 0x00503E4C) +
         _runs(0x005A1348, 0x005A1350) + _runs(0x005A1358, 0x005A1408) +                    # TEXT
         _runs(0x00503DA8, 0x00503E0C) +                                                    # LOADED
         [(0x00503E1C, 'failed')] +                                                         # PAST
         [(0x0048B8FC, 'failed'), (0x0048B900, 'run'), (0x0048B908, 'failed'), (0x0048B90C, 'run'),
          (0x0048B918, 'held'), (0x0048B944, 'failed'), (0x0048B948, 'held')] +             # NAME
         [(0x00420584, 'held')] +                                                           # ONCE
         [(0x00111A44, 'held'), (0x00111A4C, 'failed')] + _runs(0x00111A50, 0x00111A5C))   # FORMAT


def _u32s(words):
    return b''.join(struct.pack('<I', w & 0xFFFFFFFF) for w in words)


def shbin(code=4, ops=2, consts=(), outs=(), entry=0x1234, dvle8=0x5678, claim=None):
    """A shader file of one shader: `code` instruction words, `ops` operand descriptors, `consts` (register, x, y, z,
    w) as 24-bit words, `outs` (kind, register, mask); the code's count given as `claim` when given. As an 'rshb' op."""
    code_at, ops_at = 0x20, 0x20 + 4 * code
    dvle = 0x0C + ops_at + 8 * ops
    const_at = 0x40
    out_at = const_at + 0x14 * len(consts)
    head = b'DVLB' + _u32s([1, dvle])
    program = b'DVLP' + _u32s([0, code_at, code if claim is None else claim, ops_at, ops, 0, 0])
    program += _u32s(0x9A000000 + 0x101 * i for i in range(code))
    program += b''.join(_u32s([0x0000036F + 0x10 * i, 0x0F]) for i in range(ops))
    shader = b'DVLE' + _u32s([0, dvle8]) + struct.pack('<HH', 0x7777, entry)
    shader += _u32s([0, 0, const_at, len(consts), 0, 0, out_at, len(outs)])
    shader += b'\0' * (const_at - len(shader))
    for reg, x, y, z, w in consts:
        shader += struct.pack('<HH', 0, reg) + _u32s([x, y, z, w])
    for kind, reg, mask in outs:
        shader += struct.pack('<HHHH', kind, reg, mask, 0)
    data = head + program + shader
    return 'rshb ' + data.hex()


# every output kind, each register's mask drawn so the positions of three or more components and each kind's bit show
ALL_KINDS = [(0, 0, 0xF), (1, 1, 0xF), (2, 2, 0xF), (3, 3, 3), (4, 4, 1), (5, 5, 3), (6, 6, 3)]

CASES = [
    # the names 0x005A123C makes, and the four words after the singleton's
    (BASE + ['rlytn'], None),
    # the set-up with its archive load cut, then again: the factory already in the list, the drawer already built
    (BASE + ['rlyt 1'], None),
    (BASE + ['rlyt 1', 'rlyt 1'], None),
    # the set-up whole: Lyt_Common's load stops in the archive factory's resource
    (BASE + ['rlyt 0'], 'notported@6892d0'),
    # the archive load alone: the empty last name takes Lyt_Common's slot; a name, with a heap or none, stops as above
    (BASE + ['rlyt 1', 'rarc 10 0'], None),
    (BASE + ['rlyt 1', 'rarc 2 1'], 'notported@6892d0'),
    (BASE + ['rlyt 1', 'rarc 0 0'], 'notported@6892d0'),
    # an index past the names (FIX (A)): the word after them is 0, read as the name
    (BASE + ['rlyt 1', 'rarc 11 0'], 'fault@503cc4'),
    # no room for the drawer's block: written through null
    (BASE + ['rfill 1000', 'rlyt 1'], 'fault@4206b0'),
    # shader files made here: no code, descriptors, constants or outputs; groups of 0x80 and what is left (odd and
    # even); constants' packing; outputs past seven, kind 9 skipped, a kind past 7 marking a register, register 8's
    # map over the kinds' masks, every kind's bit, positions of two and three components
    (BASE + ['rlyt 1', shbin(code=0, ops=0)], None),
    (BASE + ['rlyt 1', shbin(code=0x80, ops=0x7F), shbin(code=0x101, ops=0x80), shbin(code=0x102, ops=0x103),
             shbin(code=1, ops=0x81)], None),
    (BASE + ['rlyt 1', shbin(consts=[(0x5F, 0x123456, 0x789ABC, 0xDEF012, 0x345678),
                                     (0x20, 0xFF00FF, 0x00FF00, 0xFFFFFF, 0)])], None),
    (BASE + ['rlyt 1', shbin(outs=ALL_KINDS), shbin(outs=[(0, 0, 3), (7, 1, 0xF)]),
             shbin(outs=[(9, 0, 0xF), (8, 2, 1), (0, 8, 0xF), (0x13, 0xB, 0xF), (2, 6, 4), (3, 3, 2), (4, 4, 8),
                         (5, 5, 1), (6, 1, 2)])], None),
    # a file shorter than its code's count says: the code read past its end (FIX (A))
    (BASE + ['rlyt 1', shbin(code=0x10, claim=0x80)], 'ours@420780'),
]


@test('startup_layout', sources=startup_run.SOURCES + ME)
def layout(c):
    startup_run.run(c, 'startup_layout', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
