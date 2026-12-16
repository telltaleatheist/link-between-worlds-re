"""A BYAML reader for our own tools and surveys. It never ships in the program: the game parses BYAML itself, and that
parser is game code to be decompiled later.

    from byaml import parse
    root = parse(data)      # dicts, lists, str, int, float, bool, None; raises ByamlError on anything wrong

The file (little-endian for the 3DS; the byte-order mark is "YB" little-endian, "BY" big-endian):

    0   u16  "YB" (bytes 59 42) or "BY" (42 59)
    2   u16  version (1 in the game's files; 2 to 4 add the 64-bit and binary types below)
    4   u32  offset of the key-name table (0 = none)
    8   u32  offset of the string table (0 = none)
    12  u32  offset of the root node (0 = an empty file)       (versions 1 to 3; version 4 adds a data-offset word first)

A table is a node: u8 type 0xC2, u24 count, then count+1 u32 offsets (from the table's start), each string NUL-ended and
the last offset the end of the data. A container node is u8 type, u24 count, then:
    array 0xC0: count type bytes, zero padding to a multiple of 4, count u32 values;
    hash  0xC1: count 8-byte entries {u24 key index into the key table, u8 type, u32 value}, sorted by key index.
A value is by its type: 0xA0 string (index into the string table), 0xA1 binary (offset of {u32 size, bytes}, version 2 up),
0xC0 and 0xC1 containers (offset), 0xD0 bool, 0xD1 s32, 0xD2 f32, 0xD3 u32 (versions 2 up), 0xD4 s64, 0xD5 u64, 0xD6 f64
(these three stored as an offset to 8 bytes), 0xFF null.

Sources: the layout is the one the public zeldamods/byml-v2 (Python) and the Nintendo-modding wiki document, and every rule
was read off the dump's own files (the counts are in docs/assets.md); neither of those was fetched here, so they are cited
for the layout and not checked beyond the dump. The game's own parser is the tiebreak: see docs/assets.md for its address.

Hostile input: every offset and size is checked against the file before it is used, a container may not contain itself
(each container offset is on the path only once), depth is capped, and the number of nodes read is capped.
"""
import struct

MAX_DEPTH = 64
MAX_NODES = 5_000_000

STRING, BINARY, ARRAY, HASH, TABLE = 0xA0, 0xA1, 0xC0, 0xC1, 0xC2
BOOL, S32, F32, U32, S64, U64, F64, NULL = 0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xFF
SCALAR = (BOOL, S32, F32, U32, NULL)
WIDE = {S64: '<q', U64: '<Q', F64: '<d'}


class ByamlError(ValueError):
    pass


def _text(b):
    """UTF-8, else Shift-JIS (some string-table entries are developer comments in it), else Latin-1: never an error"""
    for enc in ('utf-8', 'cp932'):
        try:
            return b.decode(enc)
        except UnicodeDecodeError:
            pass
    return b.decode('latin-1')


class _Reader:
    def __init__(self, data):
        self.d = bytes(data)
        n = len(self.d)
        if n < 16:
            raise ByamlError('shorter than the 16-byte header')
        magic = self.d[:2]
        if magic == b'YB':
            self.e = '<'
        elif magic == b'BY':
            self.e = '>'
        else:
            raise ByamlError('not BYAML (no "YB" or "BY")')
        self.version = self.u16(2)
        if not 1 <= self.version <= 4:
            raise ByamlError('version %d is not one we read' % self.version)
        self.nodes = 0
        names, strings, root = self.u32(4), self.u32(8), self.u32(12)
        if self.version == 4:
            raise ByamlError('version 4 (the data-offset word) is not in the dump and is not read')
        self.names = self.table(names) if names else []
        self.strings = self.table(strings) if strings else []
        self.root = None
        if root:
            if root >= n:
                raise ByamlError('root offset past the file')
            self.root = self.node(root, self.d[root], set(), 0, at_root=True)

    def need(self, off, size):
        if off < 0 or size < 0 or off + size > len(self.d):
            raise ByamlError('read of %d bytes at 0x%X runs past the end (%d)' % (size, off, len(self.d)))

    def u16(self, off):
        self.need(off, 2)
        return struct.unpack_from(self.e + 'H', self.d, off)[0]

    def u32(self, off):
        self.need(off, 4)
        return struct.unpack_from(self.e + 'I', self.d, off)[0]

    def count(self, off):
        self.need(off, 4)
        return int.from_bytes(self.d[off + 1:off + 4], 'big' if self.e == '>' else 'little')

    def table(self, off):
        self.need(off, 4)
        if self.d[off] != TABLE:
            raise ByamlError('the table at 0x%X is not type 0xC2' % off)
        n = self.count(off)
        self.need(off + 4, (n + 1) * 4)
        offs = [self.u32(off + 4 + i * 4) for i in range(n + 1)]
        out = []
        for i in range(n):
            a, b = off + offs[i], off + offs[i + 1]
            if offs[i] > offs[i + 1]:
                raise ByamlError('table entry %d out of order' % i)
            s = self.d[a:b]
            z = s.find(b'\0')
            if z < 0:
                raise ByamlError('table entry %d has no end' % i)
            out.append(_text(s[:z]))
        return out

    def value(self, t, w, path, depth):
        """a value of type t whose 4 stored bytes are w (an offset, or the value itself)"""
        if t == STRING:
            if w >= len(self.strings):
                raise ByamlError('string index %d of %d' % (w, len(self.strings)))
            return self.strings[w]
        if t == BOOL:
            return bool(w)
        if t == S32:
            return struct.unpack(self.e + 'i', struct.pack(self.e + 'I', w))[0]
        if t == U32:
            return w
        if t == F32:
            return struct.unpack(self.e + 'f', struct.pack(self.e + 'I', w))[0]
        if t == NULL:
            return None
        if t in WIDE:
            if self.version < 2:
                raise ByamlError('64-bit type 0x%X in a version 1 file' % t)
            self.need(w, 8)
            return struct.unpack_from(self.e + WIDE[t][1], self.d, w)[0]
        if t == BINARY:
            if self.version < 2:
                raise ByamlError('binary type in a version 1 file')
            size = self.u32(w)
            self.need(w + 4, size)
            return bytes(self.d[w + 4:w + 4 + size])
        if t in (ARRAY, HASH):
            self.need(w, 4)
            if self.d[w] != t:
                raise ByamlError('a type 0x%X value points at a node of type 0x%X' % (t, self.d[w]))
            return self.node(w, t, path, depth + 1)
        raise ByamlError('unknown value type 0x%X' % t)

    def node(self, off, t, path, depth, at_root=False):
        if depth > MAX_DEPTH:
            raise ByamlError('nested deeper than %d' % MAX_DEPTH)
        if t not in (ARRAY, HASH):
            if at_root:
                raise ByamlError('the root is a type 0x%X node, not an array or a hash' % t)
            raise ByamlError('0x%X is not a container' % t)
        if off in path:
            raise ByamlError('a container that holds itself (0x%X)' % off)
        path = path | {off}
        n = self.count(off)
        if t == ARRAY:
            types_at = off + 4
            vals_at = off + 4 + ((n + 3) & ~3)      # padding is from the node's start
            self.need(vals_at, n * 4)
            out = []
            for i in range(n):
                self.nodes += 1
                if self.nodes > MAX_NODES:
                    raise ByamlError('more than %d nodes' % MAX_NODES)
                out.append(self.value(self.d[types_at + i], self.u32(vals_at + i * 4), path, depth))
            return out
        self.need(off + 4, n * 8)
        out = {}
        for i in range(n):
            e = off + 4 + i * 8
            self.nodes += 1
            if self.nodes > MAX_NODES:
                raise ByamlError('more than %d nodes' % MAX_NODES)
            kw = self.u32(e)
            if self.e == '>':
                ki = kw >> 8
                ty = kw & 0xFF
            else:
                ki = kw & 0xFFFFFF
                ty = kw >> 24
            if ki >= len(self.names):
                raise ByamlError('key index %d of %d' % (ki, len(self.names)))
            out[self.names[ki]] = self.value(ty, self.u32(e + 4), path, depth)
        return out


def parse(data):
    return _Reader(data).root


def header(data):
    """(byte order '<' or '>', version, key count, string count) without reading the nodes"""
    r = object.__new__(_Reader)
    r.d = bytes(data)
    if len(r.d) < 16 or r.d[:2] not in (b'YB', b'BY'):
        raise ByamlError('not BYAML')
    r.e = '<' if r.d[:2] == b'YB' else '>'
    names, strings = r.u32(4), r.u32(8)
    return r.e, r.u16(2), len(r.table(names)) if names else 0, len(r.table(strings)) if strings else 0
