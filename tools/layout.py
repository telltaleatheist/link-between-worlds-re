"""A reader for the game's layout files (BFLYT) and layout animations (BFLAN) for our own tools and surveys. It never ships in the
program: the game draws its layouts itself, and that code is game code to be decompiled later.

    from layout import parse_layout, parse_anim
    lay = parse_layout(data)     # a Layout; raises LayoutError on anything wrong
    anim = parse_anim(data)      # an Anim

The file (little-endian; the dump has 146 of version 0x03000000 and one of 0x02020000, and 907 animations):

    0   "FLYT" (or "FLAN")   u16 byte-order mark 0xFEFF (bytes FF FE)   u16 header size (0x14)   u32 version
    12  u32 file size   u16 block count   u16 pad
    then blocks, each { char[4] magic, u32 size (the whole block, with these 8 bytes), body }.

Layout blocks: lyt1 (screen size and name), txl1 (texture file names), fnl1 (font file names), mat1 (materials), then the panes
in tree order: pan1 pane, pic1 picture, txt1 text box, wnd1 window, bnd1 bounding box, prt1 part (a reference to another
layout), cnt1 (a layout-wide name list), with pas1 ... pae1 around each pane's children; grp1 groups (char[24] name, u16 pane count, pad, count x char[24] pane names) with grs1 ... gre1 around
a group's children; usd1 user data. Pane bodies:

    pan1: u8 flags (bit 0 visible, bit 1 alpha inherited, bit 2 position adjusted), u8 origin (a 3x3 grid: column
          0 left 1 center 2 right, row ... as origin %3 and origin / 3), u8 alpha, u8 magnify flags, char[24] name,
          char[8] user text, f32 translate x y z, f32 rotate x y z, f32 scale x y, f32 width height          (0x54 in all)
    pic1: pan1, u32 colors[4], u16 material, u8 texture-coordinate sets, pad, then sets x 8 f32
    txt1: pan1, u16 text buffer bytes, u16 string bytes, u16 material, u16 font, u8 position, u8 line alignment, 2 bytes,
          u32 pad, u32 string offset, u32 colors[2], f32 font size x y, f32 character space, line space, u32 offset of
          the text's name, then shadow values; offsets are from the block's start, the string is UTF-16
    wnd1: pan1, 8 bytes, u16 stretch[4], u8 frame count, u8 flags, pad, u32 content offset, u32 frame table offset;
          the content is u32 colors[4], u16 material, u8 sets, pad, sets x 8 f32; each frame is u16 material, u8 flip, pad
    prt1: pan1, u32 property count, f32 magnify x y, count x 40 bytes { char[24] name, 4 flag bytes, 3 u32 offsets },
          then the referenced layout's name (a NUL-ended string, at most 63 bytes) and any overriding pane data
    mat1: u16 count, u16 pad, count x u32 offset (from the block's start); a material is char[28] name, u32 black color,
          u32 white color, u32 flags (bits 0-1 texture maps, 2-3 transforms, 4-5 coordinate generators), then the maps
          (u16 texture index in txl1, u8 wrap, u8 wrap), the transforms (5 f32 each) and the generators (8 bytes each)

Animations: pat1 (name, groups, frame range) and pai1 (length in frames, texture file names, one entry per animated pane
or material with its name and tag count).

Sources: the layout is the NintendoWare layout format that the public community documents (Syroot's BFLYT notes, the
Nintendo-modding wiki); none of those pages was read here, so they are cited for the shape and not checked. Every rule
below was read off the dump's own files (the counts are in docs/touch-screen.md), and the game's loader at 00404664 (it
accepts "FLYT" with version 0x03000000 and walks the blocks by the sizes at +4) is the tiebreak for the framing. The
one rule not settled: what the txt1 bytes after the string offset are for (they are kept raw in Text.raw).

Hostile input: every offset and count is checked against the block before it is used, the block count and the tree depth are
capped, names are cut at a NUL inside their field, and strings must end inside the block.
"""
import struct

MAX_BLOCKS = 20000
MAX_DEPTH = 64
MAX_PANES = 20000


class LayoutError(ValueError):
    pass


def _name(b):
    n = b.split(b'\0', 1)[0]
    try:
        return n.decode('ascii')
    except UnicodeDecodeError:
        return n.decode('latin-1')


def _cstr(blk, off, what):
    """A NUL-ended string at `off` inside the block (offsets are from the block's start)."""
    if off < 8 or off >= len(blk):
        raise LayoutError('%s: string offset %d is outside the block' % (what, off))
    e = blk.find(b'\0', off)
    if e < 0:
        raise LayoutError('%s: unterminated string' % what)
    return _name(blk[off:e + 1])


def _u(fmt, blk, off, what):
    n = struct.calcsize(fmt)
    if off < 0 or off + n > len(blk):
        raise LayoutError('%s: needs %d bytes at %d in a %d-byte block' % (what, n, off, len(blk)))
    return struct.unpack_from(fmt, blk, off)


class Pane:
    __slots__ = ('kind', 'name', 'visible', 'alpha_inherited', 'origin', 'alpha', 'translate', 'rotate', 'scale', 'size',
                 'user', 'material', 'frame_materials', 'text', 'part', 'children')

    def __init__(self):
        self.children = []
        self.material = None
        self.frame_materials = []
        self.text = None
        self.part = None


class Text:
    """A text box: the font (an index into Layout.fonts), the label the game keys its message by (an id name, not the message), and the
    sizes. The default string itself is not kept; only how long it is."""
    __slots__ = ('font', 'material', 'id_name', 'default_length', 'buffer_bytes', 'position', 'line_align', 'font_size')


class Layout:
    def __init__(self):
        self.version = 0
        self.name = ''
        self.width = 0.0
        self.height = 0.0
        self.origin = 0
        self.textures = []      # file names in txl1
        self.fonts = []         # file names in fnl1
        self.materials = []     # dicts: name, flags, textures (file names), map_count
        self.root = None        # the first pane's tree: a Pane (the layout's RootPane), or None
        self.groups = []        # dicts: name, panes (names), in file order; children nest by 'depth'
        self.user_data_blocks = 0
        self.names = []         # cnt1's name list
        self.block_names = []   # the magics in order

    def panes(self):
        out = []
        stack = [self.root] if self.root else []
        while stack:
            p = stack.pop()
            out.append(p)
            stack.extend(reversed(p.children))
        return out


def _blocks(d):
    if len(d) < 0x14:
        raise LayoutError('shorter than a header')
    if d[4:6] != b'\xff\xfe':
        raise LayoutError('byte-order mark is not little-endian')
    hsize, = struct.unpack_from('<H', d, 6)
    ver, size, count = struct.unpack_from('<IIH', d, 8)
    if hsize < 0x14 or hsize > len(d):
        raise LayoutError('bad header size')
    if size != len(d):
        raise LayoutError('the file size field %d is not the file size %d' % (size, len(d)))
    if count > MAX_BLOCKS:
        raise LayoutError('too many blocks')
    pos, out = hsize, []
    for i in range(count):
        if pos + 8 > len(d):
            raise LayoutError('block %d starts past the end' % i)
        magic, bsize = struct.unpack_from('<4sI', d, pos)
        if bsize < 8 or pos + bsize > len(d):
            raise LayoutError('block %d (%r) has a size that does not fit' % (i, magic))
        out.append((magic, d[pos:pos + bsize]))
        pos += bsize
    return ver, out


def _pane(blk, kind):
    flags, origin, alpha, mag = _u('<4B', blk, 8, kind)
    if len(blk) < 0x54:
        raise LayoutError('%s: block shorter than a pane' % kind)
    p = Pane()
    p.kind = kind
    p.name = _name(blk[12:36])
    p.user = _name(blk[36:44])
    p.visible = bool(flags & 1)
    p.alpha_inherited = bool(flags & 2)
    p.origin = origin
    p.alpha = alpha
    p.translate = _u('<3f', blk, 44, kind)
    p.rotate = _u('<3f', blk, 56, kind)
    p.scale = _u('<2f', blk, 68, kind)
    p.size = _u('<2f', blk, 76, kind)
    return p


def _material(lay, blk, off, end):
    if end - off < 40:
        raise LayoutError('mat1: a material shorter than its fixed part')
    name = _name(blk[off:off + 28])
    flags, = struct.unpack_from('<I', blk, off + 36)
    maps = flags & 3
    tex = []
    pos = off + 40
    if pos + 4 * maps + 20 * ((flags >> 2) & 3) + 8 * ((flags >> 4) & 3) > end:
        raise LayoutError('mat1: the texture maps, transforms and generators run past the material')
    for i in range(maps):
        ti, = struct.unpack_from('<H', blk, pos + 4 * i)
        if ti >= len(lay.textures):
            raise LayoutError('mat1: texture index %d, the file lists %d' % (ti, len(lay.textures)))
        tex.append(lay.textures[ti])
    return {'name': name, 'flags': flags, 'textures': tex, 'map_count': maps}


def parse_layout(d):
    magic = bytes(d[:4])
    if magic != b'FLYT':
        raise LayoutError('not a layout file (magic %r)' % magic)
    ver, blocks = _blocks(d)
    lay = Layout()
    lay.version = ver
    lay.block_names = [m.decode('latin-1') for m, _ in blocks]
    stack = []          # open panes: the last is the one pas1 ... pae1 fills
    group_depth = 0
    npanes = 0
    last = None
    for magic, blk in blocks:
        if magic == b'lyt1':
            lay.origin, = _u('<B', blk, 8, 'lyt1')
            lay.width, lay.height = _u('<2f', blk, 12, 'lyt1')
            lay.name = _name(blk[0x1C:]) if len(blk) > 0x1C else ''
        elif magic == b'txl1':
            n, = _u('<I', blk, 8, 'txl1')
            if 12 + 4 * n > len(blk):
                raise LayoutError('txl1: the offset table runs past the block')
            for i in range(n):
                o, = struct.unpack_from('<I', blk, 12 + 4 * i)
                lay.textures.append(_cstr(blk, 12 + o, 'txl1'))
        elif magic == b'fnl1':
            n, = _u('<I', blk, 8, 'fnl1')
            if 12 + 4 * n > len(blk):
                raise LayoutError('fnl1: the offset table runs past the block')
            for i in range(n):
                o, = struct.unpack_from('<I', blk, 12 + 4 * i)
                lay.fonts.append(_cstr(blk, 12 + o, 'fnl1'))
        elif magic == b'mat1':
            n, = _u('<H', blk, 8, 'mat1')
            if 12 + 4 * n > len(blk):
                raise LayoutError('mat1: the offset table runs past the block')
            offs = list(struct.unpack_from('<%dI' % n, blk, 12))
            ends = offs[1:] + [len(blk)]
            for o, e in zip(offs, ends):
                if o < 12 + 4 * n or o > e or e > len(blk):
                    raise LayoutError('mat1: material offsets are not in order inside the block')
                lay.materials.append(_material(lay, blk, o, e))
        elif magic in (b'pan1', b'pic1', b'txt1', b'wnd1', b'bnd1', b'prt1'):
            npanes += 1
            if npanes > MAX_PANES:
                raise LayoutError('too many panes')
            kind = magic.decode()
            p = _pane(blk, kind)
            _pane_extra(lay, p, blk)
            if stack:
                stack[-1].children.append(p)
            elif lay.root is None:
                lay.root = p
            else:
                lay.root.children.append(p)     # a pane after the tree closed: kept under the root, not lost
            last = p
        elif magic == b'pas1':
            if last is None:
                raise LayoutError('pas1 before any pane')
            if len(stack) >= MAX_DEPTH:
                raise LayoutError('the pane tree is deeper than %d' % MAX_DEPTH)
            stack.append(last)
        elif magic == b'pae1':
            if not stack:
                raise LayoutError('pae1 without a pas1')
            stack.pop()
        elif magic == b'grp1':
            name = _name(blk[8:32])
            n, = _u('<H', blk, 32, 'grp1')
            if 36 + 24 * n > len(blk):
                raise LayoutError('grp1: the pane list runs past the block')
            panes = [_name(blk[36 + 24 * i:36 + 24 * (i + 1)]) for i in range(n)]
            lay.groups.append({'name': name, 'panes': panes, 'depth': group_depth})
        elif magic == b'grs1':
            group_depth += 1
            if group_depth > MAX_DEPTH:
                raise LayoutError('groups nest too deep')
        elif magic == b'gre1':
            if group_depth == 0:
                raise LayoutError('gre1 without a grs1')
            group_depth -= 1
        elif magic == b'usd1':
            lay.user_data_blocks += 1
        elif magic == b'cnt1':
            lay.names.append(_name(blk[0x10:]) if len(blk) > 0x10 else '')
    if stack:
        raise LayoutError('%d pas1 blocks were never closed' % len(stack))
    return lay


def _pane_extra(lay, p, blk):
    kind = p.kind
    if kind == 'pic1':
        mat, = _u('<H', blk, 0x54 + 16, 'pic1')
        _check_material(lay, mat, 'pic1')
        p.material = mat
    elif kind == 'txt1':
        t = Text()
        buf, slen, mat, font = _u('<4H', blk, 0x54, 'txt1')
        t.position, t.line_align = _u('<2B', blk, 0x5C, 'txt1')
        stroff, = _u('<I', blk, 0x64, 'txt1')
        t.font_size = _u('<2f', blk, 0x70, 'txt1')
        idoff, = _u('<I', blk, 0x80, 'txt1')
        _check_material(lay, mat, 'txt1')
        if font >= max(len(lay.fonts), 1) and lay.fonts:
            raise LayoutError('txt1: font index %d, the file lists %d' % (font, len(lay.fonts)))
        t.font, t.material, t.buffer_bytes = font, mat, buf
        t.id_name = _cstr(blk, idoff, 'txt1') if idoff else ''
        t.default_length = 0
        if stroff:
            if stroff >= len(blk) or stroff + slen > len(blk):
                raise LayoutError('txt1: the string runs past the block')
            t.default_length = slen // 2
        p.text = t
        p.material = mat
    elif kind == 'wnd1':
        stretch = _u('<4H', blk, 0x5C, 'wnd1')
        nframes, = _u('<B', blk, 0x64, 'wnd1')
        content, ftab = _u('<2I', blk, 0x68, 'wnd1')
        mat, = _u('<H', blk, content + 16, 'wnd1')
        _check_material(lay, mat, 'wnd1')
        p.material = mat
        if nframes:
            if ftab + 4 * nframes > len(blk):
                raise LayoutError('wnd1: the frame table runs past the block')
            for i in range(nframes):
                fo, = struct.unpack_from('<I', blk, ftab + 4 * i)
                fm, = _u('<H', blk, fo, 'wnd1')
                _check_material(lay, fm, 'wnd1')
                p.frame_materials.append(fm)
    elif kind == 'prt1':
        count, = _u('<I', blk, 0x54, 'prt1')
        if 0x54 + 12 + 40 * count > len(blk):
            raise LayoutError('prt1: the property list runs past the block')
        props = [_name(blk[0x60 + 40 * i:0x60 + 40 * i + 24]) for i in range(count)]
        part = _name(blk[0x60 + 40 * count:0x60 + 40 * count + 64])
        p.part = {'layout': part, 'properties': props}


def _check_material(lay, mat, what):
    if lay.materials and mat >= len(lay.materials):
        raise LayoutError('%s: material index %d, the file has %d' % (what, mat, len(lay.materials)))


class Anim:
    def __init__(self):
        self.version = 0
        self.name = ''
        self.groups = []
        self.frame_size = 0
        self.textures = []
        self.targets = []       # (name, kind) per animated pane ('pane') or material ('material')
        self.block_names = []


def parse_anim(d):
    magic = bytes(d[:4])
    if magic != b'FLAN':
        raise LayoutError('not an animation file (magic %r)' % magic)
    ver, blocks = _blocks(d)
    a = Anim()
    a.version = ver
    a.block_names = [m.decode('latin-1') for m, _ in blocks]
    for m, blk in blocks:
        if m == b'pat1':
            ngroups, = _u('<H', blk, 10, 'pat1')
            noff, goff = _u('<2I', blk, 12, 'pat1')
            a.name = _cstr(blk, noff, 'pat1') if noff else ''
            if goff + 28 * ngroups > len(blk):
                raise LayoutError('pat1: the group list runs past the block')
            a.groups = [_name(blk[goff + 28 * i:goff + 28 * (i + 1)]) for i in range(ngroups)]
        elif m == b'pai1':
            a.frame_size, = _u('<H', blk, 8, 'pai1')
            nfiles, ncont, eoff = _u('<HHI', blk, 12, 'pai1')
            if 20 + 4 * nfiles > len(blk):
                raise LayoutError('pai1: the file list runs past the block')
            for i in range(nfiles):
                fo, = struct.unpack_from('<I', blk, 20 + 4 * i)
                a.textures.append(_cstr(blk, 20 + fo, 'pai1'))
            if eoff + 4 * ncont > len(blk):
                raise LayoutError('pai1: the entry table runs past the block')
            for i in range(ncont):
                o, = struct.unpack_from('<I', blk, eoff + 4 * i)
                if o + 30 > len(blk):
                    raise LayoutError('pai1: an entry runs past the block')
                a.targets.append((_name(blk[o:o + 28]), 'material' if blk[o + 29] == 1 else 'pane'))
    return a


def _main(argv):
    """python layout.py FILE...   prints each file's screen size, panes by kind, textures, parts and groups (names and counts only)."""
    import collections
    for path in argv:
        with open(path, 'rb') as f:
            data = f.read()
        if data[:4] == b'FLAN':
            a = parse_anim(data)
            print('%s: animation %r, %d frames, groups %s, targets %d, textures %d' % (path, a.name, a.frame_size, a.groups, len(a.targets), len(a.textures)))
            continue
        lay = parse_layout(data)
        kinds = collections.Counter(p.kind for p in lay.panes())
        print('%s: %r %gx%g, panes %s, textures %d, fonts %s, materials %d, groups %d, parts %s' % (
            path, lay.name, lay.width, lay.height, dict(kinds), len(lay.textures), lay.fonts, len(lay.materials), len(lay.groups),
            sorted({p.part['layout'] for p in lay.panes() if p.part})))


if __name__ == '__main__':
    import sys
    _main(sys.argv[1:])
