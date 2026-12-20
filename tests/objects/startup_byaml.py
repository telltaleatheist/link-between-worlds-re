"""The game's BYAML reader (src/game/common/byaml_iter.h) and Mapdata's read (0x004AB7F0, world_objects.h) on the
original's side of startup_run.py, after main; tests/objects/byaml_ops.cpp runs ours. The bytes a test gives are put
at BUF (0x10000 bytes, zero past them); offsets in the answers are from BUF ('n' for null, 'u' for a word the call did
not write):

  'mbuf <hex>'          the bytes at BUF
  'mhdr o'              0x0032465C on BUF + o: 1 or 0
  'mstab o'             0x0032473C on BUF + o: 1 or 0
  'minit o'             0x003C7A20 over BUF + o ('n': null): the iterator's file and node
  'mit d r <call>'      a call on the iterator whose file is BUF + d and node BUF + r (either 'n'):
                          'size'          0x0056128C: the count
                          'idx i'         0x005611C0: the answer, the word and the type
                          'key name'      0x00560FDC: the same
                          'ikey name'     0x00560EF8: the answer and the iterator it gives
                          'iidx i'        0x005610A8: the same
                          'int i'         0x00560FA0: the answer and the int
                          'str i'         0x0056122C: the answer and the string's offset
                        (a name '-' is the empty one)
  'mread'               0x004AB7F0 on an object of its own, cleared, with the first root heap current: World/Byaml/
                        Mapdata.byaml read from the dump through the resource root, then each kind with a count or
                        rows: its +0x00 and count, and each row's group and three texts (a byte outside the printable
                        ASCII, a space and '|', ';' and ':' as \\xNN)
"""
import struct

import arm_original

OPS = ('mbuf', 'mhdr', 'mstab', 'minit', 'mit', 'mread')
AT = arm_original.HEAP + 0x280000   # apart from the other modules' areas
BUF, BUF_SIZE = AT, 0x10000
KEY, IT, OUT, OBJ = AT + 0x10000, AT + 0x10200, AT + 0x10210, AT + 0x11000
OBJ_SIZE = 0x76B0
KINDS, KIND_SIZE, ROW_SIZE = 0x44, 0x16C, 0x20
HDR, STAB, INIT, SIZE, IDX, KEYF = 0x0032465C, 0x0032473C, 0x003C7A20, 0x0056128C, 0x005611C0, 0x00560FDC
IKEY, IIDX, INT, STR, READ = 0x00560EF8, 0x005610A8, 0x00560FA0, 0x0056122C, 0x004AB7F0
SET_HEAP = 0x0010983C
UNWRITTEN = 0xAAAAAAAA


class ByamlOps:
    def __init__(self, orig, heap_mgr_ptr):
        self.orig, self.heap_mgr_ptr = orig, heap_mgr_ptr

    def _pos(self, p):
        if p == 0:
            return 'n'
        return '%x' % (p - BUF) if BUF <= p < BUF + BUF_SIZE else '!'

    def _at(self, word):
        return 0 if word == 'n' else BUF + int(word, 16)

    def _text(self, p):
        o = self.orig.o
        out = b''
        while len(out) < 0x200:
            b = o.read(p + len(out), 1)
            if b == b'\0':
                break
            out += b
        return ''.join(chr(b) if 0x20 < b < 0x7F and b not in b'|;:' else '\\x%02x' % b for b in out)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        if kind == 'mbuf':
            data = bytes.fromhex(rest.strip()) if rest.strip() else b''
            o.o.write(BUF, data + bytes(BUF_SIZE - len(data)))
            return '-', [], False
        if kind in ('mhdr', 'mstab'):
            return '%x' % (o.call(HDR if kind == 'mhdr' else STAB, [BUF + int(w[0], 16)]) & 0xFF), [], False
        if kind == 'minit':
            o.o.write(IT, struct.pack('<2I', UNWRITTEN, UNWRITTEN))
            o.call(INIT, [IT, self._at(w[0])])
            d, r = struct.unpack('<2I', o.o.read(IT, 8))
            return '%s,%s' % (self._pos(d), self._pos(r)), [], False
        if kind == 'mread':
            o.o.write(OBJ, bytes(OBJ_SIZE))
            mgr = o.u32(self.heap_mgr_ptr)
            prev = o.call(SET_HEAP, [mgr, o.root()])
            o.call(READ, [OBJ])
            o.call(SET_HEAP, [mgr, prev])
            parts = []
            for i in range(0x40):
                base = OBJ + KINDS + i * KIND_SIZE
                m00, count, rows = o.u32(base), o.u32(base + 0xE8), o.u32(base + 0xEC)
                if not (m00 or count or rows):
                    continue
                line = '%x:%x:%x:' % (i, m00, count)
                cells = []
                for j in range(count):
                    r = rows + j * ROW_SIZE
                    cells.append('%x|%s|%s|%s|%x' % (o.u32(r), self._text(o.u32(r + 8)), self._text(o.u32(r + 0x10)),
                                                     self._text(o.u32(r + 0x18)), o.u32(r + 0x1C)))
                parts.append(line + ';'.join(cells))
            return ' '.join(parts), [o.root()], False
        # 'mit d r call ...'
        o.o.write(IT, struct.pack('<2I', self._at(w[0]), self._at(w[1])))
        o.o.write(OUT, struct.pack('<3I', UNWRITTEN, UNWRITTEN, UNWRITTEN))
        call, args = w[2], w[3:]
        if call == 'size':
            return '%x' % o.call(SIZE, [IT]), [], False
        if call in ('key', 'ikey'):
            name = b'' if args[0] == '-' else args[0].encode('latin-1')
            o.o.write(KEY, name + b'\0')
            arg = KEY
        else:
            arg = int(args[0], 16)
        fn = {'idx': IDX, 'key': KEYF, 'ikey': IKEY, 'iidx': IIDX, 'int': INT, 'str': STR}[call]
        got = o.call(fn, [IT, OUT, arg]) & 0xFF
        v, t, _ = struct.unpack('<3I', o.o.read(OUT, 12))
        if call in ('idx', 'key'):
            return '%x,%x,%x' % (got, v, t & 0xFF), [], False
        if call in ('ikey', 'iidx'):
            return '%x,%s,%s' % (got, self._pos(v) if v != UNWRITTEN else 'u', self._pos(t) if t != UNWRITTEN else 'u'), [], False
        if call == 'int':
            return '%x,%s' % (got, 'u' if v == UNWRITTEN else '%x' % v), [], False
        return '%x,%s' % (got, 'u' if v == UNWRITTEN else self._pos(v)), [], False
