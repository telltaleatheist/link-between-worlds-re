"""The game's reads of a stage file's rails and of an entry's place and numbers (src/game/common/stage_file.cpp) on the
original's side of startup_run.py, after main; tests/objects/stage_ops.cpp runs ours. The rails are made in the heap of
course_read.py's 'jheap', its free bytes cleared, so every byte of a rail, a point and a link is compared (what the
original leaves unset reads 0), a pointer by the block it names.

  'tfile <path>|<hex>|none'   the stage file: the player's at <path> (World/Byaml/...), or these bytes; 'none': no file
  'tnew'                  an empty list of rails
  'trails x y z'          0x00279BDC on the list with the file and the origin x, y, z (floats' bits, hex): its answer, and
                          the list with its rails, their points and links
  'tjoin'                 0x0027B0F0 on the list as it stands: the same
  'tself r p a b'         the point p of the rail r then holds the number a and the place b as its own
  'tlink l|b r p k a b'   the k-th link of its links (l) or its links back (b) then names the point b of the rail a
  'tcount r n'            the rail r then holds n points
  'tdrop r'               0x0048C22C on the rail r's list of points, twice
  'tnums <list>'          0x0027BA50 and 0x0027ACA4 on each entry of the file's list <list>: the answers, the nine
                          numbers and the record's bytes from +0x28 to +0x48, those not written as they were (0xAA)

0x0027BA50 keeps its nine numbers on the stack without clearing them, so what an entry leaves out would be what earlier
calls left there: its frame is cleared as it starts, as ours starts from 0 (docs/fixes.md).
"""
import struct

import arm_original
import startup_romfs

OPS = ('tfile', 'tnew', 'trails', 'tjoin', 'tself', 'tlink', 'tcount', 'tdrop', 'tnums')
AT = arm_original.HEAP + 0x2B0000   # apart from the other modules' areas
FILE, FILE_SIZE = AT, 0x40000
LIST, ORIGIN, ITER, SUB, ENTRY, KEY = AT + 0x40000, AT + 0x40010, AT + 0x40020, AT + 0x40028, AT + 0x40030, AT + 0x40040
VALUES, RECORD = AT + 0x40080, AT + 0x40100
RECORD_SIZE, RECORD_PART = 0x2C4, (0x28, 0x48)
READ, JOIN, FREE, PLACE, NUMBERS = 0x00279BDC, 0x0027B0F0, 0x0048C22C, 0x0027BA50, 0x0027ACA4
MAKE_ITER, BY_KEY, SIZE, BY_INDEX = 0x003C7A20, 0x00560EF8, 0x0056128C, 0x005610A8
PLACE_FRAME = 0x48   # six registers and 0x30 bytes (0x0027BA50, 0x0027BA54)
RAIL_SIZE, POINT_SIZE = 0x2C, 0xB4
BUDGET = 400_000_000


class StageOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.file = 0
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_frame, None, PLACE, PLACE))

    def _clear_frame(self, uc, pc, size, user):
        sp = uc.reg_read(self.orig.A.UC_ARM_REG_SP)
        uc.mem_write(sp - PLACE_FRAME, bytes(PLACE_FRAME))

    def _array(self, at, pieces):
        """The pointers of the list at `at`, its buffer added to the pieces unless it is inside its owner."""
        u = self.orig.u32
        n, most, buffer = u(at), u(at + 4), u(at + 8)
        if buffer and n and buffer != at + 0xC:
            pieces.append((buffer, self.orig.o.read(buffer, 4 * n)))
        return [u(buffer + 4 * i) for i in range(n)] if buffer else []

    def _rails(self):
        o = self.orig
        read = o.o.read
        pieces = [(LIST, read(LIST, 0xC))]
        for rail in self._array(LIST, pieces):
            if not rail:
                continue
            pieces.append((rail, read(rail, RAIL_SIZE)))
            for point in self._array(rail + 0x20, pieces):
                if not point:
                    continue
                pieces.append((point, read(point, POINT_SIZE)))
                for links in (0x5C, 0x78):
                    pieces += [(k, read(k, 8)) for k in self._array(point + links, pieces) if k]
                for points in (0x94, 0xA0):
                    self._array(point + points, pieces)
        return o.course._whole(pieces)

    def _point(self, rail, point):
        u = self.orig.u32
        return u(u(u(u(LIST + 8) + 4 * rail) + 0x28) + 4 * point)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        heaps = [o.course.heap] if o.course.heap else []
        x = lambda i: int(w[i], 16)
        if kind == 'tfile':
            self.file = 0 if w[0] == 'none' else FILE
            if w[0].startswith('World/'):
                fs = startup_romfs.romfs()
                entry = fs.find('/' + w[0])
                data = fs.read(entry, 0, entry[2])
            else:
                data = b'' if w[0] == 'none' else bytes.fromhex(w[0])
            o.o.write(FILE, data + bytes(FILE_SIZE - len(data)))
            return '%x' % len(data), [], False
        if kind == 'tnew':
            o.o.write(LIST, bytes(0xC))
            return '-', [], False
        if kind == 'trails':
            o.o.write(ORIGIN, struct.pack('<3I', x(0), x(1), x(2)))
            got = o.course._in_heap(lambda: o.call(READ, [LIST, self.file, ORIGIN], budget=BUDGET))
            o.bl = self._rails()
            return '%x' % got, heaps, False
        if kind == 'tjoin':
            o.course._in_heap(lambda: o.call(JOIN, [LIST], budget=BUDGET))
            o.bl = self._rails()
            return '-', heaps, False
        if kind == 'tself':
            o.o.write(self._point(x(0), x(1)) + 0x3C, struct.pack('<2I', x(2), x(3)))
            return '-', [], False
        if kind == 'tlink':
            links = self._point(x(1), x(2)) + (0x5C if w[0] == 'l' else 0x78)
            o.o.write(o.u32(o.u32(links + 8) + 4 * x(3)), struct.pack('<2I', x(4), x(5)))
            return '-', [], False
        if kind == 'tcount':
            o.put(o.u32(o.u32(LIST + 8) + 4 * x(0)) + 0x20, x(1))
            return '-', [], False
        if kind == 'tdrop':
            points = o.u32(o.u32(LIST + 8) + 4 * x(0)) + 0x20
            for _ in range(2):
                o.call(FREE, [points])
            o.bl = self._rails()
            return '-', heaps, False
        # 'tnums <list>'
        o.o.write(KEY, w[0].encode() + b'\0')
        o.call(MAKE_ITER, [ITER, self.file])
        if not o.call(BY_KEY, [ITER, SUB, KEY]) & 0xFF:
            return 'none', [], False
        out = []
        for i in range(o.call(SIZE, [SUB])):
            o.call(BY_INDEX, [SUB, ENTRY, i])
            o.o.write(VALUES, b'\xAA' * 0x24)
            o.o.write(RECORD, b'\xAA' * RECORD_SIZE)
            place = o.call(PLACE, [VALUES, VALUES + 0xC, VALUES + 0x18, ENTRY])
            numbers = o.call(NUMBERS, [RECORD, ENTRY])
            record = bytes(o.o.read(RECORD, RECORD_SIZE))
            a, b = RECORD_PART
            beside = record[:a] + record[b:]
            out.append('%x%s,%x%s%s' % (place, o.o.read(VALUES, 0x24).hex(), numbers, record[a:b].hex(),
                                        '' if beside == b'\xAA' * len(beside) else '!'))   # nothing else written
        return '%x;' % len(out) + ';'.join(out), [], False
