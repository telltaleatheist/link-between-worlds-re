"""The layout singleton's set-up (0x00503A8C; src/game/common/object_0070b898.cpp, docs/startup-world.md "Start-up F1"):
its factory registered for ".arc" files (0x0048B8B8), the font allocator given (0x003FD6D8), the font rectangle drawer
built from World/Shader/nwfont2_RectDrawerShader.shbin (0x003FDFF4, 0x0041F33C, 0x00420574, 0x004205A4 and the
command buffer's 0x003E6A30, 0x003E6A04, 0x003E6A5C; font_rect_drawer.cpp), the archives' slots cleared and Lyt_Common
asked for (0x00503CA4, the resource made by startup_layout_archive's code), with the layout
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
PAST = ('an index past the 17 names faults reading its name (the word after them is 0) before the slot\'s bound '
        'check')
WRAP = ('the ring\'s index wraps only past its head, which nothing here moves from 0: the count and the head stay below '
        '17')
ONCE = '0x00420574 is called only by 0x003FDFF4, which sets +0x28 and +0x2C together: +0x28 is never found set'
NAME = ('the factory was read (0x0048B8CC) before its test against null; and a count whose text ends is at most 0x40000 '
        '(0x0048B8E8 to 0x0048B8FC)')
FORMAT = ('an archive\'s path is formatted from a name of at most 11 characters: it fits the 128 bytes, and '
          'vsnprintf never fails')
WAIVE = (_runs(0x00503B9C, 0x00503B9C) + _runs(0x00503BB0, 0x00503BD4) + _runs(0x00503E3C, 0x00503E4C) +
         _runs(0x005A1348, 0x005A1350) + _runs(0x005A1358, 0x005A1408) +                    # TEXT
         [(0x00503E1C, 'failed'), (0x00503DB4, 'failed'), (0x00503DC0, 'failed')] +         # PAST
         [(0x00503E00, 'held')] +                                                           # WRAP
         [(0x0048B908, 'failed'), (0x0048B944, 'failed'), (0x0048B948, 'held')] +           # NAME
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
    # the factory registered again under other extensions (the game's are three letters): 31 characters, all its text
    # holds, then 32 and 40 (cut to 31)
    (BASE + ['rlyt 1', 'rregf ' + 'n' * 31, 'rregf ' + 'm' * 32, 'rregf ' + 'k' * 40, 'rregf arc'], None),
    # an extension of the most characters counted (cut to 31), and one more (empty then)
    (BASE + ['rlyt 1', 'rregf ' + 'n' * 0x40000, 'rregf ' + 'm' * 0x40001], None),
    # the set-up whole, with the fonts it needs: Lyt_Common loaded through to its textures (no font holder is
    # startup_layout_archive's)
    (BASE + ['rfont 1', 'rlyt 0'], None),
    # the archive load alone: the empty last name takes Lyt_Common's slot, empty and then loaded (slot 2 told apart
    # from the others); a name, with a heap or none
    (BASE + ['rlyt 1', 'rarc 10 0'], None),
    (BASE + ['rfont 1', 'rlyt 1', 'rarc 2 1', 'rarc 10 0'], None),
    # the ring filled: Lyt_Boot loaded 18 times, the 17th filling it, the 18th kept in its slot only
    (BASE + ['rfont 1', 'rlyt 1'] + ['rarc 0 1'] * 18, None),
    (BASE + ['rfont 1', 'rlyt 1', 'rarc 2 1'], None),
    (BASE + ['rfont 1', 'rlyt 1', 'rarc 0 0'], None),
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


# Start-up F2: the layout archive resource (src/game/layout/, docs/startup-world.md "Start-up F2"): the factory's
# newResource_ (0x006892D0), its create_ (0x0023288C) with the accessor (0x003FF260, 0x003FF1AC, 0x003FDE0C/0x003FDE18,
# 0x003FF0D8, 0x003FE0B8), the SARC reader (0x003FD9B4, 0x003FDB08, 0x003FD944, 0x003FDC34, 0x003FDD44, 0x003FDD6C),
# the texture load (0x003FD738, 0x003E6680), the texture tree (0x0026E810, sead's FixedStrTreeMap: 0x00687F18,
# 0x0069190C, 0x00687568), the font allocator (0x00404138) and the wide path's end (0x00691BE8).
F2_FUNCTIONS = [(0x006892D0, 264), (0x0023288C, 816), (0x0026E810, 624), (0x00687F18, 460), (0x0069190C, 204),
                (0x00691BE8, 24), (0x003FE0B8, 80), (0x003FF0D8, 212), (0x003FD738, 336),
                (0x003FD944, 112), (0x003FD9B4, 340), (0x003FDB08, 300), (0x003FDC34, 272), (0x003FDD44, 40),
                (0x003FDD6C, 16), (0x003FDE0C, 12), (0x003FDE18, 144), (0x003FF1AC, 96), (0x003FF260, 72),
                (0x003E6680, 224), (0x00404138, 36), (0x00687568, 32)]


def _sb(c):
    return c - 0x100 if c >= 0x80 else c


def name_hash(name, mult=0x65):
    """The SFAT hash of `name` (bytes) as 0x003FDB08 makes it: each byte signed."""
    h = 0
    for c in name:
        h = (h * mult + _sb(c)) & 0xFFFFFFFF
    return h


def collide(name):
    """Another name of `name`'s hash: its last byte 0x65 less, the one before it one more."""
    return name[:-2] + bytes([(name[-2] + 1) & 0xFF, (name[-1] - 0x65) & 0xFF])


def sarc(files, mult=0x65, magic=b'SARC', bom=0xFEFF, header=0x14, version=0x100, fat=b'SFAT', fat_header=0xC,
         count=None, sfnt=b'SFNT', sfnt_header=8, data_at=None, attrs=None, ranges=None):
    """An archive of `files` [(name bytes, or an unnamed entry's hash, data)], its entries sorted by hash as the format has them (a name's
    attribute: its place among the names of its hash, counted from 1, and its offset in words); each part of the header
    given as a case wants it. `attrs` (a function of the attribute made) and `ranges` ((start, end)) replace an
    entry's by its name."""
    rows, names = [], b''
    for name, data in files:
        rows.append([name_hash(name, mult) if isinstance(name, bytes) else name, name, data])
    rows.sort(key=lambda r: r[0])
    seen = {}
    for r in rows:
        if not isinstance(r[1], bytes):
            r.append(0)
            continue
        seen[r[0]] = seen.get(r[0], 0) + 1
        r.append(seen[r[0]] << 24 | len(names) // 4)
        names += r[1] + b'\0' * (4 - len(r[1]) % 4)
    n = len(rows) if count is None else count
    head_size = 0x14 + 0xC + 16 * len(rows) + 8 + len(names)
    at = (head_size + 0xF) & ~0xF if data_at is None else data_at
    blob, table = b'', b''
    for i, (h, name, data, attr) in enumerate(rows):
        start = len(blob)
        blob += data + b'\0' * (-len(data) % 4)
        start, end = (ranges or {}).get(name, (start, start + len(data)))
        table += struct.pack('<IIII', h, (attrs or {}).get(name, lambda a: a)(attr), start, end)
    total = at + len(blob)
    out = magic + struct.pack('<HHIIHH', header, bom, total, at, version, 0)
    out += fat + struct.pack('<HHI', fat_header, n, mult) + table
    out += sfnt + struct.pack('<HH', sfnt_header, 0) + names
    out += b'\0' * (at - len(out)) + blob
    return out


def flim(fmt=0, w=8, h=8, flags=0, image=0x20, version=0x03000000, magic=b'FLIM', count=None, size=None, blocks=None,
         before=(), bom=0xFEFF):
    """A texture file: `image` bytes of image, then its header and blocks (by default the blocks `before`, then one
    imag block of the size and format given), the file's last word the image's size."""
    imag = b'imag' + struct.pack('<IHHHBBI', 0x14, w, h, 0x80, fmt, flags, image)
    blocks = list(before) + [imag] if blocks is None else blocks
    body = b''.join(blocks)
    tail = b'' if body[-4:] == struct.pack('<I', image) else struct.pack('<I', image)
    head = magic + struct.pack('<HHIIH', bom, 0x14, version, 0x14 + len(body) if size is None else size,
                               len(blocks) if count is None else count) + b'\0\0'
    pic = bytes(range(image % 0x100)) * (image // 0x100) + bytes(image % 0x100)
    return pic + b'\0' * (-image % 4) + head + body + tail


def block(magic, payload=b''):
    return magic + struct.pack('<I', 8 + len(payload)) + payload


def cre(data, h=1, room=None):
    """'rcre' over `data` (None: no archive at all), in the task's heap with h; with `room`, the heap then left with
    that many bytes."""
    return 'rcre %s %d%s' % ('null' if data is None else data.hex() if data else '-', h,
                              '' if room is None else ' %x' % room)


def tex(name, made=0):
    return 'rtex %s %d' % (name.hex() if name else '-', made)


def root(name):
    """'rattach': the last archive's accessor attached to it again, at this folder."""
    return 'rattach ' + name.hex()


LAYOUT = BASE + ['rfont 1', 'rlyt 1']
COMMON = LAYOUT + ['rarc 2 1']
WHITE, WOOD = b'8x8White_00.bflim', b'Wood128_01.bflim'
# two names of one hash, a high byte among them
PAIR = b'timg/pair_a\x58'
FORMATS = [flim(fmt=k, w=w, h=hh, flags=f) for k, w, hh, f in
           [(0, 8, 8, 0), (1, 9, 1, 0x0C), (9, 100, 33, 0x04), (10, 8, 17, 0x08), (10, 0x11, 0x10, 0xF3),
            (11, 0x4000, 0x8001, 0), (19, 0, 0, 0xFF), (20, 1, 1, 0), (24, 0x100, 0x100, 0)]]

# Not reached, each for the reason given (docs/startup-world.md, "Start-up F2"):
F2_NAMES = ("a name of the walk's is at most 255 characters (0x003FDC34 stops its copy there, 0x003FDCAC, and bounds "
            'its "%08x" the same, 0x003FDD10), and the other text counted is "timg" of the code')
F2_COUNT = ('a count whose text ends is at most 0x40000: the loop (0x0026E918 to 0x0026E92C) goes on only while it '
            'is, so the test after its end always passes')
F2_SAME = ('the text looked in is the walk\'s name, on the function\'s own stack (0x00232978), and "timg" is in the '
           'code (0x00232970): never one place')
F2_TIMG = ('"timg" is four characters, none of them 0, and the search stops four short of the name\'s end: the count is '
           'never past 0x40000 or 0, no byte compared is 0, and the place found is never -1')
F2_TEXT = 'texts after the code (".", "timg", "%08x")'
F2_FREE = ('the tree\'s free list runs out only with all 384 nodes in it, when the count is at its limit of 384 and the '
           'tree full path is taken instead')
F2_NODE = 'the node the full tree\'s search stands on is never null there'
F2_BOM = ('a texture\'s header passed isValidBinaryFile (0x003E6600), which takes only the byte-order mark 0xFEFF and at '
          'least one block: the byte-swapped path and a file of no blocks are never reached')
F2_AT = ('an entry past the count is never read: every caller checks the index first, and a negative one never comes '
         '(the lookup returns on -1)')
F2_GIVEN = 'the texture load always passes the range and the size'
F2_ZERO = 'the entries\' address (the archive\'s plus 0x20) and the tree\'s nodes\' (the resource\'s plus 0x144) are never 0'
F2_PATH = ('the path is always "timg/" and a name (never empty), and the search\'s middle is never -1 (both bounds stay '
           '0 or more)')
F2_LLRB = ('a node is never put in twice, and the color flip finds its children red (0x00688078 and 0x00688090 check both '
           'just before)')


def _list(kind, *addrs):
    return [(a, kind) for a in addrs]


F2_WAIVE = (_list('failed', 0x002329B0, 0x002329BC, 0x002329F0, 0x002329FC, 0x00232B2C) +
            _list('run', 0x002329B4, 0x002329C0, 0x002329F4, 0x00232A00, 0x00232B30) +
            _list('held', 0x00232B38) +                                                                   # F2_NAMES
            _list('failed', 0x0026E938) +                                                                  # F2_COUNT
            _list('held', 0x00232A60) +                                                                    # F2_SAME
            _list('held', 0x00232A68, 0x00232A6C, 0x00232A70, 0x00232A7C, 0x00232A8C, 0x00232A90, 0x00232A94,
                  0x00232A9C, 0x00232AA8) + _list('failed', 0x00232AD8, 0x00232ADC) +
            _list('run', 0x00232AE0) +                                                                     # F2_TIMG
            _list('run', 0x00232BA4, 0x00232BB0, 0x00232BB4, 0x003FDD3C, 0x003FDD40) +                     # F2_TEXT
            _list('held', 0x0026E8B0, 0x0026E8B4) +                                                        # F2_FREE
            _list('failed', 0x0026EA40) + _list('held', 0x0026EA44) +                                      # F2_NODE
            _list('held', 0x003E668C, 0x003FD78C) + _list('failed', 0x003E66BC, 0x003E66C0, 0x003E66C4, 0x003FD784) +
            _list('run', *range(0x003E66C8, 0x003E6758, 4)) +                                              # F2_BOM
            _list('failed', 0x003FD94C, 0x003FD950, 0x003FD958, 0x003FD960, 0x003FD974, 0x003FD978, 0x003FDB7C,
                  0x003FDD08, 0x003FDD14) + _list('held', 0x003FD95C, 0x003FD97C, 0x003FDD18) +            # F2_AT
            _list('held', 0x003FD96C) + _list('failed', 0x003FF170, 0x003FF174) +                         # F2_GIVEN
            _list('failed', 0x003FDA88, 0x003FDA8C) + _list('held', 0x00689374) +                          # F2_ZERO
            _list('held', 0x003FDB2C, 0x003FDB74) +                                                        # F2_PATH
            _list('held', 0x00687FA0, 0x006880B8, 0x006880D0) + _list('failed', 0x006880BC, 0x006880D4))  # F2_LLRB

F2_CASES = [
    # Lyt_Common, its 90 textures in the tree; again, then Lyt_Boot (a second archive: the tree's other shapes)
    (COMMON, None),
    (LAYOUT + ['rarc 2 0', 'rarc 0 1'], None),
    # the set-up whole; no font holder: its fonts read through null
    (BASE + ['rfont 1', 'rlyt 0'], None),
    (BASE + ['rlyt 0'], 'fault@2328d8'),
    # textures added by name: one in the tree (its node replaced, the old one freed), one not in the archive, no name,
    # names past 64 bytes (cut to 64, then found again), high bytes
    (COMMON + [tex(WHITE), tex(WOOD), tex(b'NotThere.bflim'), tex(b''), tex(b'A' * 0x50), tex(b'A' * 0x40),
               tex(b'A' * 0x41), tex(b'\xe9t\xe9'), tex(b'\x7ft'), tex(WHITE)], None),
    # the tree full: a name in it takes the new texture, names not in it go left and right to the end
    (COMMON + ['rtmax 5a', tex(WHITE), tex(b'NotThere'), tex(b'zzz'), tex(b''), tex(b'\xe9')], None),
    # archives of the test's own: textures of each format and size, under names of one hash (each found by its name
    # after the first compares wrong), an unnamed entry of the same hash as a texture, a name past "timg"'s place
    (LAYOUT + [cre(sarc([(b'timg/f%d' % k, f) for k, f in enumerate(FORMATS)]))], None),
    (LAYOUT + [cre(sarc([(PAIR, flim()), (collide(PAIR), flim(w=0x20)), (b'timg/x', b''), (b'anim/a', b'1234'),
                         (b'xtimg/y', flim()), (b'tim', flim()), (b'timg', flim())]), 0)], None),
    # a name and an unnamed entry of its hash: the search lands on the unnamed one and takes it; the walk names the
    # unnamed one by its hash
    (LAYOUT + [cre(sarc([(b'timg/u', flim()), (name_hash(b'timg/u'), flim(w=0x40))]))], None),
    # the tree full: a name longer than one in it with its start; an empty tree full (rcre's, no textures)
    (COMMON + ['rtmax 5a', tex(WHITE + b'X'), tex(b'8x8')], None),
    (LAYOUT + [cre(sarc([(b'anim/a', b'1234')])), 'rtmax 0 1', tex(WHITE, 1)], None),
    # textures in more blocks: another block before the imag one, none but another, a file with no texture's header
    # or of another version, a file that ends inside its block
    (LAYOUT + [cre(sarc([(b'timg/b2', flim(before=[block(b'xxxx', b'abcd')])),
                         (b'timg/b1', flim(blocks=[block(b'xxxx', b'1234')])), (b'timg/m', flim(magic=b'FLIX')),
                         (b'timg/v', flim(version=0x02000000)), (b'timg/r', flim())], ranges={b'timg/r': (8, 4)}))],
     None),
    (LAYOUT + [cre(sarc([(b'timg/s', flim(count=2))]))], 'fault@3fd79c'),
    (LAYOUT + [cre(sarc([(b'timg/f', flim(fmt=25))]))], 'ours@3fd7dc'),
    # names the search finds by hash but not by name: the last entry (its index past the table: no file), then one
    # before another hash; a name past the data's start (the walk and the search both refuse it); an attribute whose
    # place among its hash is past the table's start, and one that names the last entry's next
    (LAYOUT + [cre(sarc([(b'atimg/bc', flim()), (collide(b'timg//bc'), flim())]))], None),
    (LAYOUT + [cre(sarc([(b'atimg/bc', flim()), (collide(b'timg//bc'), flim()), (b'zztop', b'')]))], None),
    (LAYOUT + [cre(sarc([(collide(b'timg/k'), flim()), (b'timg/k', flim())],
                        attrs={collide(b'timg/k'): lambda a: 0x01FFFFFF, b'timg/k': lambda a: 2 << 24 | a & 0xFFFFFF}))],
     None),
    (LAYOUT + [cre(sarc([(b'timg/q', flim())], attrs={b'timg/q': lambda a: 0x50 << 24 | a & 0xFFFFFF}))],
     'fault@3fdbb0'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim()), (b'timg/r', flim())], attrs={b'timg/r': lambda a: a & 0xFFFFFF}))],
     None),
    # a path whose hash is below every entry's: the search ends on its upper bound
    (LAYOUT + [cre(sarc([(b'~timg/Q', flim())]))], None),
    # a name of 300 bytes (the walk keeps 255); names whose "timg" is not at their start
    (LAYOUT + [cre(sarc([(b'timg/' + b'a' * 295, flim())] + [(b'%dtimg/%d' % (k, k), flim()) for k in range(8)]))],
     None),
    # archives refused: each check of the header, the SFAT, the SFNT and the data's start failing; the byte-order
    # marks taken as little-endian; no files; no archive
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], magic=b'SARX'))], 'fault@3fdcd8'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], bom=0xFFFE))], 'fault@3fdcd8'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], version=0x101))], 'fault@3fdcd8'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], header=0x10))], 'fault@3fdcd8'),
    (LAYOUT + [cre(None)], 'fault@3fdcd8'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], bom=0x00FE)), cre(sarc([(b'timg/a', flim())], bom=0xFF00)),
               cre(sarc([])), cre(sarc([], fat=b'SFAX'))], None),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], fat=b'SFAX'))], 'fault@3fdc6c'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], fat_header=0x10))], 'fault@3fdc6c'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], count=0x4000))], 'fault@3fdc6c'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], sfnt=b'SFNX'))], 'fault@3fdcb0'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], sfnt_header=0xC))], 'fault@3fdcb0'),
    (LAYOUT + [cre(sarc([(b'timg/a', flim())], data_at=0x10))], None),
    # no room: for the resource; for the font links (the textures' blocks after them fit); for a texture's info, the
    # texture then loaded into it through null; for a texture's holder, written through null
    (LAYOUT + [cre(sarc([(b'timg/a', flim())]), 1, 0)], None),
    (LAYOUT + [cre(sarc([(b'timg/z', b''), (b'timg/a', flim())]), 1, 0x97F0)], None),
    (LAYOUT + [cre(sarc([(b'timg/z', b''), (b'timg/a', flim())]), 1, 0x97C0)], 'fault@3fd848'),
    (LAYOUT + [cre(sarc([(b'timg/t%d' % i, flim()) for i in range(10)]), 1, 0x9A00)], 'fault@26e86c'),
    # a black node over two red ones, which no put leaves: a put below flips their colors
    (LAYOUT + [cre(sarc([(b'timg/%c' % k, flim()) for k in b'abcdefg'])), 'rtred b 1 1', 'rtred a 1 1', 'rtred c 1 1',
               tex(b'c', 1)], None),
    # the archive attached again at other roots (create_'s, the only attach, gives "."): three characters, more than
    # the accessor's 0x40, "./", "..", and "." again
    (LAYOUT + [cre(sarc([(b'timg/a', flim()), (b'x/y/timg/q', flim(w=0x20)), (b'x' * 0x3F + b'/timg/q', flim(w=0x40)),
                         (b'./timg/q', flim(w=0x10))])),
               root(b'x/y'), tex(b'q', 1), root(b'x' * 0x50), tex(b'q', 1), root(b'./'), tex(b'q', 1), root(b'..'),
               tex(b'zz', 1), root(b'.'), tex(b'a', 1)], None),
]


# Texts of the most characters counted, and one more: names added (counted as empty then); the tree full, a name and a
# node's key alike as far as counted; two keys compared at that cap, past it, at 0 and below, and one with itself
# (those with a tree in a task heap of twice the size: the texts are a quarter of a megabyte each)
ROOMY = ['rtask 400000' if op == 'rtask 200000' else op for op in COMMON]
F2_CASES += [
    (ROOMY + [tex(b'L' * 0x40000), tex(b'L' * 0x40001)], None),
    (ROOMY + ['rtlong 40000 p'], None),
    (ROOMY + ['rtlong 40001 p'], None),
    (ROOMY + ['rtlong 5 p s'], None),   # made up: the name added is the root's own key
] + [(BASE + ['rcmp ' + w], None) for w in ('a 40000', 'a 40001', 'a 7fffffff', 's 40000', 'd 0', 'd ffffffff', 'd 1', 'd 3')]


@test('startup_layout', sources=startup_run.SOURCES + ME)
def layout(c):
    startup_run.run(c, 'startup_layout', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS,
                    start=BASE)


@test('startup_layout_archive', sources=startup_run.SOURCES + ME)
def layout_archive(c):
    """Start-up F2's layout archive resource (src/game/layout/, docs/startup-world.md "Start-up F2"): Lyt_Common and
    Lyt_Boot from the dump and archives and textures of the test's own, each made by the archive factory (0x006892D0)
    and created (0x0023288C); textures added by name to the tree (0x0026E810). Every byte of the resource, its font
    links, its textures' holders and infos and the singleton is compared (tests/objects/startup_render.py 'rarc',
    'rlyt', 'rcre', 'rtex'), against the original in Unicorn after main and the run."""
    startup_run.run(c, 'startup_layout_archive', [(NORMAL, o, s) for o, s in F2_CASES], waive=F2_WAIVE,
                    functions=F2_FUNCTIONS, start=BASE)
