"""tools/layout.py: the layout (BFLYT) and layout animation (BFLAN) reader for our tools (never part of the program).

Every file here is made by the encoder below from nothing (no game bytes). The encoder is written from the field list in the
reader's docstring, independently of the reader; `layout_hand_made` also checks a file written byte by byte, so a reader and an
encoder that agree on a wrong rule are still caught there."""
import struct
import sys

import check
from check import test

sys.path.insert(0, str(__import__('pathlib').Path(__file__).resolve().parents[2] / 'tools'))
import layout  # noqa: E402

SRC = ['tools/layout.py']


def blk(magic, body):
    return magic + struct.pack('<I', 8 + len(body)) + body


def fixed(s, n):
    return s.encode() + b'\0' * (n - len(s.encode()))


def file(magic, blocks, version=0x03000000, size_delta=0, bom=b'\xff\xfe', count=None):
    body = b''.join(blocks)
    n = len(blocks) if count is None else count
    return magic + bom + struct.pack('<HIIHH', 0x14, version, 0x14 + len(body) + size_delta, n, 0) + body


def pane_body(name, flags=1, origin=4, alpha=255, t=(0, 0, 0), s=(1, 1), size=(100, 50), user=''):
    return (bytes([flags, origin, alpha, 0]) + fixed(name, 24) + fixed(user, 8) + struct.pack('<3f', *t) + struct.pack('<3f', 0, 0, 0)
            + struct.pack('<2f', *s) + struct.pack('<2f', *size))


def lyt1(name, w=320, h=240, origin=1):
    return blk(b'lyt1', bytes([origin, 0, 0, 0]) + struct.pack('<4f', w, h, 0, 0) + fixed(name, 20))


def txl1(names):
    strs, offs, at = b'', [], 4 * len(names)
    for n in names:
        offs.append(at + len(strs))
        strs += n.encode() + b'\0'
    return blk(b'txl1', struct.pack('<I', len(names)) + b''.join(struct.pack('<I', o) for o in offs) + strs)


def fnl1(names):
    b = txl1(names)
    return b'fnl1' + b[4:]


def material(name, textures=(), color_black=0, color_white=0xFFFFFFFF, extra=b'', srt=None, gens=None):
    n = len(textures)
    srt = n if srt is None else srt
    gens = n if gens is None else gens
    flags = n | (srt << 2) | (gens << 4)
    body = fixed(name, 28) + struct.pack('<III', color_black, color_white, flags)
    for t in textures:
        body += struct.pack('<HBB', t, 4, 4)
    body += struct.pack('<5f', 0, 0, 0, 1, 1) * srt + b'\0' * 8 * gens
    return body + extra


def mat1(mats):
    head = 4 + 4 * len(mats)
    offs, at = [], 8 + head
    for m in mats:
        offs.append(at)
        at += len(m)
    return blk(b'mat1', struct.pack('<HH', len(mats), 0) + b''.join(struct.pack('<I', o) for o in offs) + b''.join(mats))


def pan1(name, **kw):
    return blk(b'pan1', pane_body(name, **kw))


def pic1(name, mat, **kw):
    return blk(b'pic1', pane_body(name, **kw) + b'\xff' * 16 + struct.pack('<HBB', mat, 1, 0) + b'\0' * 32)


def txt1(name, mat, font, id_name, text='ab', **kw):
    s = text.encode('utf-16-le') + b'\0\0'
    id_b = id_name.encode() + b'\0'
    tail_at = 0xB8
    body = pane_body(name, **kw)
    body += struct.pack('<4H', len(s), len(s) - 2, mat, font)
    body += bytes([4, 0, 0, 0]) + struct.pack('<I', 0) + struct.pack('<I', tail_at)          # position, align; pad; string offset
    body += b'\xff' * 8 + struct.pack('<2f', 18, 24) + struct.pack('<2f', 0, 0) + struct.pack('<I', tail_at + len(s))
    body += b'\0' * (0xB8 - 8 - len(body))
    return blk(b'txt1', body + s + id_b)


def wnd1(name, content_mat, frame_mats, **kw):
    content_at = 0x70
    ftab = content_at + 16 + 4 + 0           # after colors and the material/coord header (no sets)
    body = pane_body(name, **kw) + b'\0' * 8 + struct.pack('<4H', 32, 32, 64, 64)
    body += bytes([len(frame_mats), 0x0B, 0, 0]) + struct.pack('<II', content_at, ftab)
    body += b'\xff' * 16 + struct.pack('<HBB', content_mat, 0, 0)
    fr_at = ftab + 4 * len(frame_mats)
    body += b''.join(struct.pack('<I', fr_at + 4 * i) for i in range(len(frame_mats)))
    body += b''.join(struct.pack('<HBB', m, 0, 0) for m in frame_mats)
    return blk(b'wnd1', body)


def bnd1(name, **kw):
    return blk(b'bnd1', pane_body(name, **kw))


def prt1(name, part, props, **kw):
    body = pane_body(name, **kw) + struct.pack('<I', len(props)) + struct.pack('<2f', 1, 1)
    for p in props:
        body += fixed(p, 24) + bytes([0, 0, 0, 0]) + struct.pack('<3I', 0, 0, 0)
    body += fixed(part, 32) + b'\0' * 8
    return blk(b'prt1', body)


def grp1(name, panes):
    return blk(b'grp1', fixed(name, 24) + struct.pack('<HH', len(panes), 0) + b''.join(fixed(p, 24) for p in panes))


PAS, PAE = blk(b'pas1', b''), blk(b'pae1', b'')
GRS, GRE = blk(b'grs1', b''), blk(b'gre1', b'')


def back_flags(l, name):
    p = [q for q in l.panes() if q.name == name][0]
    return p.visible, p.alpha_inherited


def sample():
    mats = [material('P_Back', [0]), material('P_Two', [1, 0]), material('T_Text'), material('W_Win', [2])]
    return file(b'FLYT', [
        lyt1('Gm_Made'), txl1(['a.bflim', 'b.bflim', 'c.bflim']), fnl1(['MadeFont.bffnt']), mat1(mats),
        pan1('RootPane', size=(320, 240)), PAS,
        pic1('P_Back_00', 0, flags=1, alpha=200, t=(10, 20, 0), size=(64, 32)),
        pan1('N_Group_00', flags=0), PAS,
        txt1('T_Label_00', 2, 0, 'T_Label_00', text='hi'),
        bnd1('B_Btn_00', t=(5, 6, 0), flags=2),
        PAE,
        wnd1('W_Win_00', 3, [3, 3, 1]),
        prt1('L_Part_00', 'Gm_Other', ['P_A_00', 'T_B_00']),
        PAE,
        grp1('RootGroup', []), GRS, grp1('G_One_00', ['P_Back_00', 'T_Label_00']), grp1('G_LongGroupName_012345', ['N_Group_00']), GRE,
        blk(b'usd1', b'\0' * 8),
    ])


def bad(c, data, what, needle=None, fn=None):
    fn = fn or layout.parse_layout
    try:
        fn(data)
    except layout.LayoutError as e:
        c.check(needle is None or needle in str(e), '%s: message %r lacks %r' % (what, str(e), needle))
        return
    except Exception as e:  # anything but LayoutError is a bug
        c.check(False, '%s: raised %s: %s' % (what, type(e).__name__, e))
        return
    c.check(False, '%s: was read' % what)


@test('layout_hand_made', sources=SRC)
def hand_made(c):
    # A file written byte by byte: one lyt1 block and one pan1 block.
    lyt = b'lyt1' + struct.pack('<I', 0x30) + bytes([1, 0, 0, 0]) + struct.pack('<4f', 400.0, 240.0, 0, 0) + b'Hand' + b'\0' * 16
    pan = (b'pan1' + struct.pack('<I', 0x54) + bytes([3, 4, 128, 0]) + b'RootPane' + b'\0' * 16 + b'\0' * 8
           + struct.pack('<3f', 1.5, -2.0, 0) + struct.pack('<3f', 0, 0, 0.25) + struct.pack('<2f', 2.0, 3.0) + struct.pack('<2f', 400.0, 240.0))
    data = b'FLYT' + b'\xff\xfe' + struct.pack('<HIIHH', 0x14, 0x03000000, 0x14 + len(lyt) + len(pan), 2, 0) + lyt + pan
    l = layout.parse_layout(data)
    c.check(l.version == 0x03000000 and l.name == 'Hand' and (l.width, l.height) == (400.0, 240.0) and l.origin == 1, 'lyt1 fields')
    p = l.root
    c.check(p is not None and p.kind == 'pan1' and p.name == 'RootPane' and p.visible and p.alpha_inherited and p.origin == 4 and p.alpha == 128,
            'pan1 flags, origin, alpha and name')
    c.check(p.translate == (1.5, -2.0, 0.0) and p.rotate == (0.0, 0.0, 0.25) and p.scale == (2.0, 3.0) and p.size == (400.0, 240.0),
            'pan1 translate, rotate, scale and size: %r %r %r %r' % (p.translate, p.rotate, p.scale, p.size))
    c.check(l.block_names == ['lyt1', 'pan1'], 'block names')


@test('layout_reads', sources=SRC)
def reads(c):
    l = layout.parse_layout(sample())
    c.check(l.name == 'Gm_Made' and (l.width, l.height) == (320.0, 240.0), 'name and size')
    c.check(l.textures == ['a.bflim', 'b.bflim', 'c.bflim'] and l.fonts == ['MadeFont.bffnt'], 'texture and font lists')
    m = l.materials
    c.check([x['name'] for x in m] == ['P_Back', 'P_Two', 'T_Text', 'W_Win'], 'material names')
    c.check([x['textures'] for x in m] == [['a.bflim'], ['b.bflim', 'a.bflim'], [], ['c.bflim']], 'material texture names in map order: %r' % ([x['textures'] for x in m],))
    c.check([x['map_count'] for x in m] == [1, 2, 0, 1], 'texture map counts')
    names = [p.name for p in l.panes()]
    c.check(names == ['RootPane', 'P_Back_00', 'N_Group_00', 'T_Label_00', 'B_Btn_00', 'W_Win_00', 'L_Part_00'], 'tree order: %r' % (names,))
    root = l.root
    c.check([p.name for p in root.children] == ['P_Back_00', 'N_Group_00', 'W_Win_00', 'L_Part_00'], 'root children: %r' % ([p.name for p in root.children],))
    grp = [p for p in l.panes() if p.name == 'N_Group_00'][0]
    c.check([p.name for p in grp.children] == ['T_Label_00', 'B_Btn_00'], 'pas1 ... pae1 nests: %r' % ([p.name for p in grp.children],))
    c.check(not grp.visible and not grp.alpha_inherited, 'a pane with flags 0 is hidden and does not inherit alpha')
    c.check(back_flags(l, 'P_Back_00') == (True, False), 'flags 1: visible, alpha not inherited')
    back = [p for p in l.panes() if p.name == 'P_Back_00'][0]
    c.check(back.kind == 'pic1' and back.alpha == 200 and back.translate == (10.0, 20.0, 0.0) and back.size == (64.0, 32.0) and back.material == 0, 'pic1')
    t = [p for p in l.panes() if p.name == 'T_Label_00'][0]
    c.check(t.kind == 'txt1' and t.text.id_name == 'T_Label_00' and t.text.font == 0 and t.text.material == 2 and t.text.default_length == 2
            and t.text.font_size == (18.0, 24.0), 'txt1: id name, font, material, default length and font size')
    b = [p for p in l.panes() if p.name == 'B_Btn_00'][0]
    c.check(b.kind == 'bnd1' and b.translate == (5.0, 6.0, 0.0) and not b.visible and b.alpha_inherited, 'bnd1, flags 2: hidden, alpha inherited')
    w = [p for p in l.panes() if p.name == 'W_Win_00'][0]
    c.check(w.kind == 'wnd1' and w.material == 3 and w.frame_materials == [3, 3, 1], 'wnd1 content and frame materials')
    pt = [p for p in l.panes() if p.name == 'L_Part_00'][0]
    c.check(pt.kind == 'prt1' and pt.part == {'layout': 'Gm_Other', 'properties': ['P_A_00', 'T_B_00']}, 'prt1: layout name and property names: %r' % (pt.part,))
    c.check([(g['name'], g['panes'], g['depth']) for g in l.groups] == [('RootGroup', [], 0), ('G_One_00', ['P_Back_00', 'T_Label_00'], 1), ('G_LongGroupName_012345', ['N_Group_00'], 1)], 'groups and their depth: %r' % (l.groups,))
    c.check(l.user_data_blocks == 1, 'user data block counted')
    c.check(l.block_names[:4] == ['lyt1', 'txl1', 'fnl1', 'mat1'], 'block order')


@test('layout_refused', sources=SRC)
def refused(c):
    base = sample()
    bad(c, b'', 'empty', 'not a layout')
    bad(c, base[:10], '10 bytes', 'shorter')
    bad(c, b'XXXX' + base[4:], 'bad magic', 'not a layout')
    bad(c, base[:4] + b'\xfe\xff' + base[6:], 'big-endian byte-order mark', 'byte-order')
    bad(c, base[:-1], 'file one byte short', 'file size')
    bad(c, base + b'\0', 'file one byte long', 'file size')
    d = bytearray(base); d[6:8] = struct.pack('<H', 0x13); bad(c, bytes(d), 'header size 0x13', 'header size')
    d = bytearray(base); d[6:8] = struct.pack('<H', 0xFFFF); bad(c, bytes(d), 'header size past the file', 'header size')
    d = bytearray(base); d[16:18] = struct.pack('<H', 0xFFFF); bad(c, bytes(d), 'more blocks than the file has', 'block')
    d = bytearray(base); d[16:18] = struct.pack('<H', 30000); bad(c, bytes(d), 'a huge block count', 'too many blocks')
    # a block whose size is under 8 or past the file
    d = bytearray(base); d[0x14 + 4:0x14 + 8] = struct.pack('<I', 7); bad(c, bytes(d), 'block size 7', 'does not fit')
    d = bytearray(base); d[0x14 + 4:0x14 + 8] = struct.pack('<I', 0xFFFFFFF0); bad(c, bytes(d), 'block size wrapping', 'does not fit')
    # lists
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'txl1', struct.pack('<I', 5))]), 'txl1 count past the block', 'offset table')
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'txl1', struct.pack('<II', 1, 4) + b'abc')]), 'txl1 string with no NUL', 'unterminated')
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'txl1', struct.pack('<II', 1, 0x7FFFFFFF))]), 'txl1 string offset far away', 'outside')
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'fnl1', struct.pack('<I', 9))]), 'fnl1 count past the block', 'offset table')
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), blk(b'mat1', struct.pack('<HH', 3, 0))]), 'mat1 table past the block', 'offset table')
    # materials
    good = [material('M', [0])]
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), mat1([material('M', [1])])]), 'a texture index past txl1', 'texture index')
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), mat1([material('M', [0])[:30]])]), 'a material shorter than its fixed part', 'shorter')
    d = bytearray(mat1(good)); d[12:16] = struct.pack('<I', 0xFFFF0000); bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), bytes(d)]), 'a material offset past the block', 'offsets')
    d = bytearray(mat1([material('A'), material('B')])); d[12:16] = d[16:20]; d[16:20] = struct.pack('<I', 12)
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), bytes(d)]), 'material offsets out of order', 'order')
    d = bytearray(mat1(good)); f = 8 + 4 + 4 + 36
    d[f:f + 4] = struct.pack('<I', 3 | 3 << 2 | 3 << 4)
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), bytes(d)]), 'a material that claims 3 maps with room for 1', 'run past')
    d = bytearray(mat1([material('M', [0], srt=1)])); f = 8 + 4 + 4 + 36
    d[f:f + 4] = struct.pack('<I', 1 | 2 << 2 | 1 << 4)
    bad(c, file(b'FLYT', [lyt1('x'), txl1(['a']), bytes(d)]), 'a material claiming 2 transforms with room for 1', 'run past')
    # panes
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'pan1', b'\0' * 40)]), 'a pane block too short', 'shorter than a pane')
    bad(c, file(b'FLYT', [lyt1('x'), pan1('A'), PAE]), 'pae1 with no pas1', 'without a pas1')
    bad(c, file(b'FLYT', [lyt1('x'), PAS]), 'pas1 with no pane', 'before any pane')
    bad(c, file(b'FLYT', [lyt1('x'), pan1('A'), PAS, pan1('B')]), 'a pas1 never closed', 'never closed')
    bad(c, file(b'FLYT', [lyt1('x'), GRE]), 'gre1 with no grs1', 'without a grs1')
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'grp1', fixed('G', 24) + struct.pack('<HH', 9, 0))]), 'a group naming more panes than it holds', 'runs past')
    # pane kinds
    bad(c, file(b'FLYT', [lyt1('x'), mat1([material('M')]), pic1('P', 5)]), 'a picture with a material past mat1', 'material index')
    bad(c, file(b'FLYT', [lyt1('x'), fnl1(['f']), mat1([material('M')]), txt1('T', 0, 3, 'id')]), 'a text box with a font past fnl1', 'font index')
    d = bytearray(txt1('T', 0, 0, 'id')); d[0x80:0x84] = struct.pack('<I', 0xFFFF); bad(c, file(b'FLYT', [lyt1('x'), fnl1(['f']), mat1([material('M')]), bytes(d)]), 'a text id offset past the block', 'outside')
    d = bytearray(txt1('T', 0, 0, 'id')); d[0x64:0x68] = struct.pack('<I', 0xFFFF)
    bad(c, file(b'FLYT', [lyt1('x'), fnl1(['f']), mat1([material('M')]), bytes(d)]), 'a text string offset past the block', 'string runs past')
    bad(c, file(b'FLYT', [lyt1('x'), mat1([material('M')]), blk(b'wnd1', pane_body('W') + b'\0' * 8)]), 'a window block cut short', 'needs')
    d = bytearray(wnd1('W', 0, [0, 0])); d[0x64] = 200
    bad(c, file(b'FLYT', [lyt1('x'), mat1([material('M')]), bytes(d)]), 'a window with 200 frames', 'frame table')
    bad(c, file(b'FLYT', [lyt1('x'), blk(b'prt1', pane_body('L') + struct.pack('<I', 1000) + b'\0' * 8)]), 'a part with 1000 properties and no room', 'property list')


@test('layout_limits', sources=SRC)
def limits(c):
    # nesting: 64 open panes is read, 65 is refused
    def nest(n):
        blocks = [lyt1('x')]
        for i in range(n):
            blocks += [pan1('N%d' % i), PAS]
        blocks += [PAE] * n
        return file(b'FLYT', blocks)
    try:
        l = layout.parse_layout(nest(64))
        c.check(len(l.panes()) == 64, '64 nested panes are read')
    except layout.LayoutError as e:
        c.check(False, '64 nested panes were refused: %s' % e)
    bad(c, nest(65), '65 nested panes', 'deeper')
    # groups nest the same way
    deep = file(b'FLYT', [lyt1('x')] + [GRS] * 65 + [GRE] * 65)
    bad(c, deep, '65 nested groups', 'too deep')
    # a long flat list of panes
    flat = file(b'FLYT', [lyt1('x')] + [pan1('P%d' % i) for i in range(3000)])
    c.check(len(layout.parse_layout(flat).panes()) == 3000, '3000 sibling panes are read: %d' % len(layout.parse_layout(flat).panes()))
    # names stop at the first NUL and are decoded without raising
    odd = file(b'FLYT', [lyt1('x'), blk(b'pan1', pane_body('A') [:4] + b'AB\0CD' + b'\xff' * 19 + pane_body('A')[28:])])
    c.check(layout.parse_layout(odd).root.name == 'AB', 'a name is cut at its first NUL')
    c.check(layout.parse_layout(file(b'FLYT', [lyt1('x'), pan1('A')])).root.name == 'A', 'a plain name')
    c.check(layout.parse_layout(file(b'FLYT', [lyt1('x'), pan1('A'), pan1('B')])).root.children[0].name == 'B', 'a second top-level pane is kept under the first, not lost')
    c.check(layout.parse_layout(file(b'FLYT', [])).root is None, 'a file with no blocks has no panes')
    c.check(layout.parse_layout(file(b'FLYT', [lyt1('x')], version=0x02020000)).version == 0x02020000, 'the old version number is kept')


def anim_file(group_names=('G_One',), textures=('t.bflim',), targets=(('P_Pane', 0), ('M_Mat', 1)), name='Loop', frames=30):
    ngr = len(group_names)
    # pat1 (offsets are from the block's start, its 8 bytes of magic and size included): u16 8, u16 group count, u32 name
    # offset, u32 group list offset, u16 0, u16 frames, u32 0; the name at 0x1C, the groups after it at 4-byte alignment
    name_off = 0x1C
    goff = (name_off + len(name) + 1 + 3) & ~3
    pat_body = struct.pack('<HHIIHHI', 8, ngr, name_off, goff, 0, frames, 0) + name.encode() + b'\0'
    pat_body = pat_body.ljust(goff - 8, b'\0') + b''.join(fixed(g, 28) for g in group_names)
    # pai1: u16 frames, u8 flags, pad, u16 file count, u16 entry count, u32 entry table offset, file offsets (from 20), entries
    files_at = 20
    file_strs, file_offs, at = b'', [], 4 * len(textures)
    for t in textures:
        file_offs.append(at + len(file_strs))
        file_strs += t.encode() + b'\0'
    file_part = b''.join(struct.pack('<I', o) for o in file_offs) + file_strs
    file_part = file_part.ljust((len(file_part) + 3) & ~3, b'\0')
    table_at = 20 + len(file_part)
    entries = b''
    ent_offs = []
    ent_base = table_at + 4 * len(targets)
    for n, kind in targets:
        ent_offs.append(ent_base + len(entries))
        entries += fixed(n, 28) + bytes([0, kind, 0, 0])
    pai = struct.pack('<HBBHHI', frames, 1, 0, len(textures), len(targets), table_at)
    pai_body = pai + file_part + b''.join(struct.pack('<I', o) for o in ent_offs) + entries
    # the header counts from the block start: the block's 8 bytes of magic and size come first, and offsets are from there
    return file(b'FLAN', [blk(b'pat1', pat_body), blk(b'pai1', pai_body)])


@test('anim_reads', sources=SRC)
def anim_reads(c):
    a = layout.parse_anim(anim_file())
    c.check(a.name == 'Loop' and a.groups == ['G_One'] and a.frame_size == 30, 'name, groups and frame size: %r %r %r' % (a.name, a.groups, a.frame_size))
    c.check(a.textures == ['t.bflim'], 'texture names: %r' % (a.textures,))
    c.check(a.targets == [('P_Pane', 'pane'), ('M_Mat', 'material')], 'targets and kinds: %r' % (a.targets,))
    a = layout.parse_anim(anim_file(group_names=(), textures=(), targets=()))
    c.check(a.groups == [] and a.textures == [] and a.targets == [], 'an animation with nothing in it')
    a = layout.parse_anim(anim_file(group_names=('A', 'B', 'C'), textures=('x.bflim', 'y.bflim')))
    c.check(a.groups == ['A', 'B', 'C'] and a.textures == ['x.bflim', 'y.bflim'], 'three groups and two textures')


@test('anim_refused', sources=SRC)
def anim_refused(c):
    base = anim_file()
    bad(c, base, 'a layout parsed as an animation', 'not an animation', fn=lambda d: layout.parse_anim(b'FLYT' + d[4:]))
    bad(c, base[:30], 'cut short', None, fn=layout.parse_anim)
    bad(c, base[:-1], 'a byte short', 'file size', fn=layout.parse_anim)
    d = bytearray(base); d[0x14 + 10:0x14 + 12] = struct.pack('<H', 5000)
    bad(c, bytes(d), 'a group count past the block', 'group list', fn=layout.parse_anim)
    pai = 0x14 + struct.unpack_from('<I', base, 0x14 + 4)[0]
    d = bytearray(base); d[pai + 12:pai + 14] = struct.pack('<H', 4000)
    bad(c, bytes(d), 'a file count past the block', 'file list', fn=layout.parse_anim)
    d = bytearray(base); d[pai + 14:pai + 16] = struct.pack('<H', 4000)
    bad(c, bytes(d), 'an entry count past the block', 'entry table', fn=layout.parse_anim)
    d = bytearray(base); d[pai + 16:pai + 20] = struct.pack('<I', 0xFFFFFFF0)
    bad(c, bytes(d), 'an entry table far past the block', 'entry table', fn=layout.parse_anim)
    d = bytearray(base); d[0x14 + 12:0x14 + 16] = struct.pack('<I', 0xFFFF)
    bad(c, bytes(d), 'a name offset past the block', 'outside', fn=layout.parse_anim)
