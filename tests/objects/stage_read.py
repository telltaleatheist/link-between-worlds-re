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
  'tparts <list>'         0x0027B58C and 0x0027B680 on each entry of the list, in one record: the answers, and the counts,
                          links and rails (+0x58 to +0x29A, +0x29C to +0x2BC), those not written as they were

  'tstage 0|1|2'          the object at 0x0070C8E0: none (0), one of the test's with no stage (1), or with one made in the
                          heap by 0x00277240, as 0x004ABD00 makes it (2): its address, and the stage object
  'tsystem x y z'         0x0027AE98 as far as its "Objs": 0x0027BAFC on each entry of the file's "System", with the origin
                          x, y, z, then 0x002766D0. The stage object with its 64 rooms and what each allocates, its
                          entrances with their names, and its blocks. 'tsystem x y z past': nothing is read back, for an
                          entry the original writes past its lists for, over the heap's own words too; the word past the object
                          that would be a 65th room's count of entrances is 0 (it is other memory's: any count)
  'tmeet'                 0x002766D0 on the stage again: the same
  'tstate r s b x n'      0x0065888C on the room r's machine to the state s, the room's +0x3F8 1.0 before it. The handler b
                          for leaving the state it is in and x for entering s ('-' the table's own, 'c' and 'v' the one
                          that clears +0x3F8, plain and through a vtable, '0' the first slot of the room's, 'n' none); with n names,
                          and with a logger of changes when n is not 5 (5l: five and a logger)
  'ttext n h'             0x006890C8 with a text of n characters and the object's block made in the heap, the buffer from the
                          heap as the current one (h 0) or given it with another current (1): the object and its buffer

0x0027BA50 keeps its nine numbers on the stack without clearing them, so what an entry leaves out would be what earlier
calls left there: its frame is cleared as it starts, as ours starts from 0 (docs/fixes.md).
"""
import struct

import arm_original
import startup_romfs

OPS = ('tfile', 'tnew', 'trails', 'tjoin', 'tself', 'tlink', 'tcount', 'tdrop', 'tnums', 'tparts', 'tstage', 'tsystem', 'tmeet',
       'tstate', 'ttext')
AT = arm_original.HEAP + 0x2B0000   # apart from the other modules' areas
FILE, FILE_SIZE = AT, 0x40000
LIST, ORIGIN, ITER, SUB, ENTRY, KEY = AT + 0x40000, AT + 0x40010, AT + 0x40020, AT + 0x40028, AT + 0x40030, AT + 0x40040
VALUES, RECORD = AT + 0x40080, AT + 0x40100
RECORD_SIZE, RECORD_PART = 0x2C4, (0x28, 0x48)
READ, JOIN, FREE, PLACE, NUMBERS = 0x00279BDC, 0x0027B0F0, 0x0048C22C, 0x0027BA50, 0x0027ACA4
LINKS, RAILS = 0x0027B58C, 0x0027B680
LINKS_PART, RAILS_PART = slice(0x58, 0x29A), slice(0x29C, 0x2BC)
MAKE_ITER, BY_KEY, SIZE, BY_INDEX = 0x003C7A20, 0x00560EF8, 0x0056128C, 0x005610A8
PLACE_FRAME = 0x48   # six registers and 0x30 bytes (0x0027BA50, 0x0027BA54)
RAIL_SIZE, POINT_SIZE = 0x2C, 0xB4
OBJECT, TEXT = AT + 0x41000, AT + 0x41100   # the object at 0x0070C8E0 as far as its +0x40; a SafeString
OBJECT_PTR, NEW = 0x0070C8E0, 0x0010BAB4
MAKE_STAGE, STAGE_SIZE = 0x00277240, 0x15B74
LOAD, LOAD_END, MEET = 0x0027AE98, 0x0027AF50, 0x002766D0
CHANGE_STATE, LOG_STATE, MAKE_TEXT = 0x0065888C, 0x0010BEB4, 0x006890C8
KEPT, BLOCKS, ENTRANCES, ROOMS = 0x10, 0x630, 0xE3C, 0x183C
ENTRANCE_SIZE, ROOM_SIZE, BLOCK_SIZE, COUNT = 0x28, 0x50C, 0x38, 0x40
STATES, NAME_SIZE, SAFE_STRING = 5, 0x24, 0x006F5988
ROOM_VTABLE, CLEAR_AT, CLEAR = 0x006C8914, 0x0069DFFC, 0x0016E898   # the room's vtable; its states' table, whose first word is CLEAR
HANDLERS = {'c': (CLEAR, 0), 'v': (CLEAR_AT - ROOM_VTABLE, 1), '0': (0, 1), 'n': (0, 0)}
BUDGET = 400_000_000


class StageOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.file = 0
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_frame, None, PLACE, PLACE))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, orig._not_ported, None, LOG_STATE, LOG_STATE))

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

    def _text(self, s, pieces):
        """The text object at `s` and its buffer."""
        o = self.orig
        pieces += [(s, o.o.read(s, 0xC)), (o.u32(s + 4), o.o.read(o.u32(s + 4), o.u32(s + 8)))]

    def _stage(self):
        o = self.orig
        u, read = o.u32, o.o.read
        at = u(OBJECT + 0x38)
        pieces = [(at, read(at, STAGE_SIZE))]
        for i in range(COUNT):
            r = at + ROOMS + ROOM_SIZE * i
            pieces.append((u(r + 0x2F8), read(u(r + 0x2F8), 2 * 8 * STATES)))
            pieces.append((u(r + 0x300), read(u(r + 0x300), 8 * STATES)))
            if u(r + 0x2EC):
                pieces.append((u(r + 0x2EC) - 8, read(u(r + 0x2EC) - 8, 8 + NAME_SIZE * STATES)))
            name = u(at + ENTRANCES + ENTRANCE_SIZE * i + 0x24)
            if name:
                self._text(name, pieces)
        pieces += [(b, read(b, BLOCK_SIZE)) for b in self._array(at + BLOCKS, pieces)]
        return o.course._whole(pieces)

    def _load(self, origin):
        """0x0027AE98 up to where it is done with "System"."""
        from unicorn import UC_HOOK_CODE
        o = self.orig
        reached = []

        def at_end(uc, pc, size, user):
            reached.append(pc)
            uc.reg_write(o.A.UC_ARM_REG_PC, arm_original.RETURN)

        h = o.uc.hook_add(UC_HOOK_CODE, at_end, None, LOAD_END, LOAD_END)
        try:
            o.call(LOAD, [self.file, origin], budget=BUDGET)
        finally:
            o.uc.hook_del(h)
        assert reached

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
        if kind == 'tstage':
            o.put(OBJECT_PTR, OBJECT if x(0) else 0)
            o.o.write(OBJECT, bytes(0x44))
            if x(0) != 2:
                return '-', [], False

            def make():
                block = o.call(NEW, [STAGE_SIZE])
                return o.call(MAKE_STAGE, [block], budget=BUDGET) if block else 0

            o.put(OBJECT + 0x38, o.course._in_heap(make))
            o.bl = self._stage()
            return '%x' % o.u32(OBJECT + 0x38), heaps, False
        if kind == 'tsystem':
            o.o.write(ORIGIN, struct.pack('<3I', x(0), x(1), x(2)))
            if len(w) > 3:
                o.put(o.u32(OBJECT + 0x38) + ROOMS + ROOM_SIZE * COUNT + 0x3BC, 0)
            o.course._in_heap(lambda: self._load(ORIGIN))
            if len(w) > 3:
                return '-', [], False
            o.bl = self._stage()
            return '-', heaps, False
        if kind == 'tmeet':
            o.call(MEET, [o.u32(OBJECT + 0x38)], budget=BUDGET)
            o.bl = self._stage()
            return '-', [], False
        if kind == 'tstate':
            room = o.u32(OBJECT + 0x38) + ROOMS + ROOM_SIZE * x(0)
            state, to = room + 0x2E0, x(1)
            now = struct.unpack('<b', o.o.read(state + 4, 1))[0]
            o.put(room + 0x3F8, 0x3F800000)
            if w[2] in HANDLERS:
                o.o.write(o.u32(state + 0x20) + 8 * now, struct.pack('<iI', *HANDLERS[w[2]]))
            if w[3] in HANDLERS:
                o.o.write(o.u32(state + 0x18) + 8 * to, struct.pack('<iI', *HANDLERS[w[3]]))
            if w[4] != '5':
                o.put(state + 8, int(w[4].rstrip('l')))
                o.put(state + 0x10, OBJECT)
            o.call(CHANGE_STATE, [state, to])
            if w[2] in HANDLERS:
                o.o.write(o.u32(state + 0x20) + 8 * now, bytes(8))
            if w[3] in HANDLERS:   # the tables as they were, for the comparison
                o.o.write(o.u32(state + 0x18) + 8 * to, o.o.read(CLEAR_AT + (0, 0x18, 0x28, 0x38, 0x48)[to], 8))
            o.bl = self._stage()
            return '-', [], False
        if kind == 'ttext':
            n = x(0)

            def make():
                text = o.call(NEW, [n + 1])
                o.o.write(text, b'a' * n + b'\0')
                o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, text))
                return o.call(NEW, [0xC])

            block = o.course._in_heap(make)
            if w[1] == '1':
                got = o.call(MAKE_TEXT, [block, o.course.heap, TEXT], budget=BUDGET)
            else:
                got = o.course._in_heap(lambda: o.call(MAKE_TEXT, [block, 0, TEXT], budget=BUDGET))
            pieces = []
            self._text(got, pieces)
            o.bl = o.course._whole(pieces)
            return '%x' % got, heaps, False
        # 'tnums <list>', 'tparts <list>'
        o.o.write(KEY, w[0].encode() + b'\0')
        o.call(MAKE_ITER, [ITER, self.file])
        if not o.call(BY_KEY, [ITER, SUB, KEY]) & 0xFF:
            return 'none', [], False
        out = []
        for i in range(o.call(SIZE, [SUB])):
            o.call(BY_INDEX, [SUB, ENTRY, i])
            o.o.write(RECORD, b'\xAA' * RECORD_SIZE)
            if kind == 'tparts':
                links, rails = o.call(LINKS, [RECORD, ENTRY]), o.call(RAILS, [RECORD, ENTRY])
                record = bytearray(o.o.read(RECORD, RECORD_SIZE))
                out.append('%x,%x%s%s' % (links, rails, record[LINKS_PART].hex(), record[RAILS_PART].hex()))
                record[RAILS_PART] = record[LINKS_PART] = b''
                out[-1] += '' if record == b'\xAA' * len(record) else '!'   # nothing else written
                continue
            o.o.write(VALUES, b'\xAA' * 0x24)
            place = o.call(PLACE, [VALUES, VALUES + 0xC, VALUES + 0x18, ENTRY])
            numbers = o.call(NUMBERS, [RECORD, ENTRY])
            record = bytes(o.o.read(RECORD, RECORD_SIZE))
            a, b = RECORD_PART
            beside = record[:a] + record[b:]
            out.append('%x%s,%x%s%s' % (place, o.o.read(VALUES, 0x24).hex(), numbers, record[a:b].hex(),
                                        '' if beside == b'\xAA' * len(beside) else '!'))   # nothing else written
        return '%x;' % len(out) + ';'.join(out), [], False
