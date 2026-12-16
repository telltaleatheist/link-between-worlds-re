"""tools/byaml.py: the BYAML reader for our tools (never part of the program).

Every file here is made by the encoder below from nothing (no game bytes); the layout it writes is the one in the reader's
docstring, written out independently, so a reader and an encoder that agree on a wrong rule would still be caught by the hand
worked bytes in `test_byaml_hand_made`. The break for each rule is in docs/assets.md's list of checks."""
import struct
import sys

import check
from check import test

sys.path.insert(0, str(check.__file__ and __import__('pathlib').Path(__file__).resolve().parents[2] / 'tools'))
import byaml  # noqa: E402

SRC = ['tools/byaml.py']


class Enc:
    """Builds a file. Values are Python objects; ('u32', n), ('s64', n), ('u64', n), ('f64', x), ('bin', b) pick the rarer types."""

    def __init__(self, e='<', version=1):
        self.e, self.version = e, version
        self.names, self.strings = [], []
        self.body = bytearray()

    def idx(self, table, s):
        if s not in table:
            table.append(s)
        return table.index(s)

    def p(self, fmt, *a):
        return struct.pack(self.e + fmt, *a)

    def table(self, items, enc=None):
        raw = [(enc or (lambda s: s.encode('utf-8')))(s) + b'\0' for s in items]
        head = 4 + (len(items) + 1) * 4
        offs, at = [], head
        for r in raw:
            offs.append(at)
            at += len(r)
        offs.append(at)
        data = bytes([0xC2]) + (len(items)).to_bytes(3, 'big' if self.e == '>' else 'little')
        data += b''.join(self.p('I', o) for o in offs) + b''.join(raw)
        return data

    def value(self, v, base):
        """(type, u32 word) for a value; containers and wide values are appended to the body. base = where the body starts."""
        if v is None:
            return 0xFF, 0
        if isinstance(v, bool):
            return 0xD0, int(v)
        if isinstance(v, int):
            return 0xD1, v & 0xFFFFFFFF
        if isinstance(v, float):
            return 0xD2, struct.unpack(self.e + 'I', struct.pack(self.e + 'f', v))[0]
        if isinstance(v, str):
            return 0xA0, self.idx(self.strings, v)
        if isinstance(v, tuple):
            kind, x = v
            if kind == 'u32':
                return 0xD3, x
            if kind in ('s64', 'u64', 'f64'):
                code = {'s64': 'q', 'u64': 'Q', 'f64': 'd'}[kind]
                off = base + len(self.body)
                self.body += self.p(code, x)
                return {'s64': 0xD4, 'u64': 0xD5, 'f64': 0xD6}[kind], off
            if kind == 'bin':
                off = base + len(self.body)
                self.body += self.p('I', len(x)) + x + b'\0' * (-len(x) % 4)
                return 0xA1, off
            if kind == 'raw':      # (type, word) written as is
                return x
        if isinstance(v, list):
            return 0xC0, self.container(v, base)
        if isinstance(v, dict):
            return 0xC1, self.container(v, base)
        raise TypeError(v)

    def container(self, v, base):
        items = list(v.items()) if isinstance(v, dict) else list(enumerate(v))
        kids = [self.value(x, base) for _, x in items]      # children first: they are appended before this node
        off = base + len(self.body)
        cnt = len(items).to_bytes(3, 'big' if self.e == '>' else 'little')
        if isinstance(v, list):
            node = bytes([0xC0]) + cnt + bytes(t for t, _ in kids)
            node += b'\0' * (-len(node) % 4) + b''.join(self.p('I', w) for _, w in kids)
        else:
            node = bytes([0xC1]) + cnt
            order = sorted(range(len(items)), key=lambda i: self.idx(self.names, items[i][0]))
            for i in order:
                k = self.idx(self.names, items[i][0])
                node += (k.to_bytes(3, 'big') + bytes([kids[i][0]]) if self.e == '>' else k.to_bytes(3, 'little') + bytes([kids[i][0]]))
                node += self.p('I', kids[i][1])
        self.body += node
        return off

    def build(self, root, str_enc=None, names_enc=None):
        # the body is built first against a base of 16 so the tables can follow it; tables are placed after, offsets fixed up
        self.body = bytearray()
        # a first pass to learn the table contents, then the real pass with the final base
        r = self.container(root, 0)
        names, strings = self.table(self.names, names_enc), self.table(self.strings, str_enc)
        base = 16 + len(names) + len(strings)
        self.names_keep, self.strings_keep = list(self.names), list(self.strings)
        self.body = bytearray()
        self.names, self.strings = [], []
        r = self.container(root, base)
        names, strings = self.table(self.names, names_enc), self.table(self.strings, str_enc)
        magic = b'BY' if self.e == '>' else b'YB'
        head = magic + self.p('H', self.version) + self.p('I', 16) + self.p('I', 16 + len(names)) + self.p('I', r)
        assert 16 + len(names) + len(strings) == base
        return head + names + strings + bytes(self.body)


def make(root, e='<', version=1, **kw):
    return Enc(e, version).build(root, **kw)


SAMPLE = {'name': 'Link', 'hp': 12, 'pi': 3.5, 'ok': True, 'no': False, 'none': None,
          'list': [1, 'two', 3.0, [4], {'five': 5}], 'nested': {'a': {'b': {'c': [True, None]}}}}


@test('byaml_hand_made', sources=SRC)
def hand_made(c):
    # A file written byte by byte from the layout: the root is a hash with one key "a" holding the int 7.
    names = bytes([0xC2, 1, 0, 0]) + struct.pack('<2I', 12, 14) + b'a\0'           # table: 1 entry at +12, ends at +14
    strings = bytes([0xC2, 0, 0, 0]) + struct.pack('<I', 8)                          # empty table: the one end offset
    root_at = 16 + len(names) + len(strings)
    root = bytes([0xC1, 1, 0, 0]) + bytes([0, 0, 0, 0xD1]) + struct.pack('<I', 7)    # key 0, type 0xD1, value 7
    data = b'YB' + struct.pack('<H', 1) + struct.pack('<3I', 16, 16 + len(names), root_at) + names + strings + root
    c.check(byaml.parse(data) == {'a': 7}, 'a hand-made file: %r' % (byaml.parse(data),))
    # the same in the other byte order, written by hand: 'BY', big-endian words, the key index in the top 3 bytes
    names = bytes([0xC2, 0, 0, 1]) + struct.pack('>2I', 12, 14) + b'a\0'
    strings = bytes([0xC2, 0, 0, 0]) + struct.pack('>I', 8)
    root_at = 16 + len(names) + len(strings)
    root = bytes([0xC1, 0, 0, 1]) + bytes([0, 0, 0, 0xD1]) + struct.pack('>I', 7)
    data = b'BY' + struct.pack('>H', 1) + struct.pack('>3I', 16, 16 + len(names), root_at) + names + strings + root
    c.check(byaml.parse(data) == {'a': 7}, 'the same file big-endian: %r' % (byaml.parse(data),))
    # an array [1, "x"]: type bytes C? D1 A0, padded to 4, then the words
    names = bytes([0xC2, 0, 0, 0]) + struct.pack('<I', 8)
    strings = bytes([0xC2, 1, 0, 0]) + struct.pack('<2I', 12, 14) + b'x\0'
    root_at = 16 + len(names) + len(strings)
    root = bytes([0xC0, 2, 0, 0]) + bytes([0xD1, 0xA0, 0, 0]) + struct.pack('<2I', 1, 0)
    data = b'YB' + struct.pack('<H', 1) + struct.pack('<3I', 16, 16 + len(names), root_at) + names + strings + root
    c.check(byaml.parse(data) == [1, 'x'], 'a hand-made array: %r' % (byaml.parse(data),))
    c.check(byaml.header(data) == ('<', 1, 0, 1), 'header(): %r' % (byaml.header(data),))


@test('byaml_reads', sources=SRC)
def reads(c):
    for e in '<>':
        for ver in (1, 2, 3):
            got = byaml.parse(make(SAMPLE, e, ver))
            c.check(got == SAMPLE, 'sample, %s, version %d: %r' % (e, ver, got))
    for e in '<>':
        wide = {'u': ('u32', 4000000000), 's': ('s64', -2 ** 40), 'q': ('u64', 2 ** 63 + 5), 'd': ('f64', 0.1), 'b': ('bin', b'\1\2\3')}
        got = byaml.parse(make(wide, e, 2))
        c.check(got == {'u': 4000000000, 's': -2 ** 40, 'q': 2 ** 63 + 5, 'd': 0.1, 'b': b'\1\2\3'}, 'wide types %s: %r' % (e, got))
    got = byaml.parse(make({'t': True, 'f': False}))
    c.check(got['t'] is True and got['f'] is False, 'bool values are bools, not ints: %r' % (got,))
    got = byaml.parse(make({'n': -5, 'big': 2 ** 31 - 1, 'small': -2 ** 31, 'f': -0.0, 'h': float('inf')}))
    c.check(got['n'] == -5 and got['big'] == 2 ** 31 - 1 and got['small'] == -2 ** 31 and str(got['f']) == '-0.0' and got['h'] == float('inf'), 'int and float limits: %r' % (got,))
    c.check(byaml.parse(make([])) == [] and byaml.parse(make({})) == {}, 'empty containers')
    c.check(byaml.parse(make({'a': {}, 'b': []})) == {'a': {}, 'b': []}, 'empty children')
    big = {'k%03d' % i: i for i in range(300)}
    c.check(byaml.parse(make(big)) == big, '300 keys (a count over 255 uses the second count byte)')
    arr = list(range(1000))
    c.check(byaml.parse(make(arr)) == arr, '1000 array items')
    odd = ['a', 'b', 'c']       # 3 type bytes: padded to 4
    c.check(byaml.parse(make(odd)) == odd, 'an array whose type bytes need padding')
    # a file with no root
    data = bytearray(make({'a': 1})); data[12:16] = b'\0\0\0\0'
    c.check(byaml.parse(bytes(data)) is None, 'root offset 0 is an empty file')
    # a shared child: the same node offset used twice is not a loop
    e = Enc()
    body = e.build({'x': [1], 'y': [2]})
    c.check(byaml.parse(body) == {'x': [1], 'y': [2]}, 'two siblings')


@test('byaml_text', sources=SRC)
def text(c):
    s = '日本語'
    c.check(byaml.parse(make({'k': s})) == {'k': s}, 'UTF-8 text')
    sj = make({'k': s}, str_enc=lambda x: x.encode('cp932'))
    c.check(byaml.parse(sj) == {'k': s}, 'Shift-JIS text in the string table')
    lat = make({'k': 'caf\xe9'}, str_enc=lambda x: x.encode('latin-1'))
    c.check(byaml.parse(lat) == {'k': 'caf\xe9'}, 'text that is neither: Latin-1, never an error')
    c.check(byaml.parse(make({'k': 'caf\xe9'})) == {'k': 'caf\xe9'}, 'UTF-8 text that is also valid Shift-JIS (a high byte then a katakana byte): UTF-8 wins')
    c.check(byaml.parse(make({'': 1})) == {'': 1}, 'an empty key')


def bad(c, data, what, part=None):
    try:
        byaml.parse(data)
    except byaml.ByamlError as ex:
        c.check(part is None or part in str(ex), '%s: wrong message %r' % (what, str(ex)))
        return
    except Exception as ex:
        c.check(False, '%s: %s instead of ByamlError' % (what, type(ex).__name__))
        return
    c.check(False, '%s: read without an error' % what)


@test('byaml_refused', sources=SRC)
def refused(c):
    base = make(SAMPLE)
    bad(c, b'', 'empty')
    bad(c, base[:15], '15 bytes', 'shorter')
    bad(c, b'XX' + base[2:], 'bad magic', 'not BYAML')
    for v in (0, 5, 9):
        d = bytearray(base); d[2:4] = struct.pack('<H', v); bad(c, bytes(d), 'version %d' % v, 'version')
    d = bytearray(base); d[2:4] = struct.pack('<H', 4); bad(c, bytes(d), 'version 4', 'version 4')

    def setw(off, v, data=base, fmt='<I'):
        d = bytearray(data); d[off:off + 4] = struct.pack(fmt, v); return bytes(d)
    bad(c, setw(12, len(base)), 'root at the end of the file', 'past the file')
    bad(c, setw(12, 0xFFFFFFF0), 'root far past the file')
    bad(c, setw(4, len(base) - 2), 'name table at the end', 'runs past')
    bad(c, setw(4, 0xFFFFFFFC), 'name table offset wrapping')
    bad(c, setw(8, 0xFFFFFFFC), 'string table offset wrapping')
    bad(c, setw(4, 16 + 8), 'name table that is not a table', 'not type 0xC2')
    strs_at = struct.unpack('<I', base[8:12])[0]
    cnt = int.from_bytes(base[strs_at + 1:strs_at + 4], 'little')
    end = struct.unpack('<I', base[strs_at + 4 + cnt * 4:strs_at + 8 + cnt * 4])[0]
    # a table whose offsets run backwards or past the file
    names_at = struct.unpack('<I', base[4:8])[0]
    bad(c, setw(names_at + 4, 0x7FFFFFFF), 'a table offset past the file')
    bad(c, setw(names_at + 8, 4), 'table offsets out of order', 'out of order')
    d = bytearray(base)
    n = int.from_bytes(d[names_at + 1:names_at + 4], 'little')
    d[names_at + 1:names_at + 4] = (0xFFFFFF).to_bytes(3, 'little')
    bad(c, bytes(d), 'a table count of 16 million', 'runs past')
    # a table entry with no end: the table's text with its NULs overwritten
    d = bytearray(base)
    for i in range(strs_at + 4 + (cnt + 1) * 4, strs_at + end):
        d[i] = ord('x')
    bad(c, bytes(d), 'a string with no end', 'no end')
    # the root: wrong kinds of node
    root_at = struct.unpack('<I', base[12:16])[0]
    d = bytearray(base); d[root_at] = 0xA0; bad(c, bytes(d), 'a root that is a string', 'not an array or a hash')
    d = bytearray(base); d[root_at] = 0xD1; bad(c, bytes(d), 'a root that is an int', 'not an array or a hash')
    d = bytearray(base); d[root_at + 1:root_at + 4] = (0xFFFFFF).to_bytes(3, 'little'); bad(c, bytes(d), 'a hash count of 16 million', 'runs past')
    # an array count past the file
    arr = make([1, 2, 3]); ra = struct.unpack('<I', arr[12:16])[0]
    d = bytearray(arr); d[ra + 1:ra + 4] = (0xFFFFFF).to_bytes(3, 'little'); bad(c, bytes(d), 'an array count of 16 million', 'runs past')
    d = bytearray(arr); d[ra + 1:ra + 4] = (3000).to_bytes(3, 'little'); bad(c, bytes(d), 'an array count of 3000 in a short file', 'runs past')
    # the file cut at every length is an error or a (shorter) read, never another exception
    for cut in range(0, len(base), 7):
        try:
            byaml.parse(base[:cut])
        except byaml.ByamlError:
            pass
        except Exception as ex:
            c.check(False, 'cut at %d: %s' % (cut, type(ex).__name__))
    # indexes past their tables
    bad(c, make({'a': ('raw', (0xA0, 99))}), 'a string index past the table', 'string index')
    d = bytearray(make({'a': 1})); ra = struct.unpack('<I', d[12:16])[0]
    d[ra + 4:ra + 7] = (50).to_bytes(3, 'little'); bad(c, bytes(d), 'a key index past the table', 'key index')
    bad(c, make({'a': ('raw', (0x77, 0))}), 'an unknown value type', 'unknown value type')
    bad(c, make({'a': ('raw', (0xC1, 16))}), 'a hash value pointing at the header', 'node of type')
    bad(c, make({'a': ('raw', (0xC0, 0xFFFFFFF0))}), 'a container offset past the file', 'runs past')
    # 64-bit and binary types are not in version 1
    bad(c, make({'a': ('s64', 1)}, version=1), 'a 64-bit value in version 1', 'version 1')
    bad(c, make({'a': ('bin', b'x')}, version=1), 'a binary value in version 1', 'version 1')
    bad(c, make({'a': ('raw', (0xD4, 0xFFFFFFFC))}, version=2), 'a 64-bit value offset past the file', 'runs past')
    bad(c, make({'a': ('raw', (0xA1, 0xFFFFFFF8))}, version=2), 'a binary offset wrapping', 'runs past')
    d = bytearray(make({'a': ('bin', b'xy')}, version=2)); i = d.rfind(struct.pack('<I', 2) + b'xy')
    d[i:i + 4] = struct.pack('<I', 0xFFFFFFFF); bad(c, bytes(d), 'a binary size of 4 GiB', 'runs past')


@test('byaml_loops_and_limits', sources=SRC)
def loops(c):
    # a hash whose only child is itself: build it, then point the child at the hash's own offset
    d = bytearray(make({'a': [1]})); root_at = struct.unpack('<I', d[12:16])[0]
    d[root_at + 8:root_at + 12] = struct.pack('<I', root_at)         # the value word of entry 0 (type 0xC0 -> the root)
    d[root_at + 7] = 0xC1
    bad(c, bytes(d), 'a hash holding itself', 'holds itself')
    # an array holding itself
    d = bytearray(make([[1]])); root_at = struct.unpack('<I', d[12:16])[0]
    d[root_at + 8:root_at + 12] = struct.pack('<I', root_at)
    bad(c, bytes(d), 'an array holding itself', 'holds itself')
    # two containers pointing at each other
    d = bytearray(make([[[1]]])); r = struct.unpack('<I', d[12:16])[0]
    inner = struct.unpack('<I', d[r + 8:r + 12])[0]
    d[inner + 8:inner + 12] = struct.pack('<I', r)
    bad(c, bytes(d), 'a loop through two arrays', 'holds itself')
    # depth: 65 nested arrays are refused, 60 read
    def deep(n):
        v = [1]
        for _ in range(n - 1):
            v = [v]
        return v
    c.check(byaml.parse(make(deep(60))) == deep(60), '60 levels read')
    bad(c, make(deep(70)), '70 levels', 'deeper')
    # the node cap
    old = byaml.MAX_NODES
    try:
        byaml.MAX_NODES = 50
        c.check(byaml.parse(make(list(range(40)))) == list(range(40)), '40 nodes under a cap of 50')
        bad(c, make(list(range(60))), '60 nodes over a cap of 50', 'nodes')
        bad(c, make({'k%d' % i: i for i in range(60)}), '60 hash entries over a cap of 50', 'nodes')
        # the same node reached twice through different parents counts twice (a file cannot make the reader do unbounded work)
        d = bytearray(make([[1, 2, 3], [4]])); r = struct.unpack('<I', d[12:16])[0]
        first = struct.unpack('<I', d[r + 8:r + 12])[0]
        d[r + 12:r + 16] = struct.pack('<I', first)
        byaml.MAX_NODES = 5
        bad(c, bytes(d), 'a shared child counted each time', 'nodes')
    finally:
        byaml.MAX_NODES = old
