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

  'tworld s o k r n c b'  the flags and state rows the checks read, on the object of 'tstage' (hex words): the save's flag array
                          (32; 'none': no save), the object's own set (2), its kind's sets (20 from +0x11C), the kind's row's
                          (1); the stage's number n, the count c of state rows, and the rows (14 each; 'none': null)
  'tcommon i|none j|none'   the kind's common model file (the object's +0x7728) and the one at 0x0070BC24: the first of the
                          actor i's and of the actor j's, loaded before; after 'tworld', which gives none
  'tactors 1|0|none n f c'   the object at 0x00706E20 with a queue of n records, cleared, the first f and c in it; with no
                          memory for them (0); no object
  'tlinks m'              the objects at 0x007142C8 (bit 0) with its +0x12C (1) and at 0x0070FB60 (2) with its +0x14 (3),
                          cleared; none of what m leaves out
  'tprof i a b [n]'       the profile of the actor i given the bytes a at +0x20 and b at +0x21, and the actor's number n
  'tmodel i k v'          its model slot k then holds a file (v 1: the word 1) or none; 'tmodel all': every slot of all
  'tobjs x y z'           0x0027AE98 whole with the origin x, y, z: its answer, the bytes it sets in 0x0070C8E0 (+0x7ABE), in
                          'tlinks''s objects, the model files loaded, the word at 0x0070BC24, and each .bch resource in
                          any heap with the file its last textures were looked for in (+0xE0); the stage object as 'tsystem' has it with the
                          kept records and their names, and the queue. 'tobjs x y z past': nothing is read back
  'tagain'                0x005474CC, 0x00547578, 0x005474F0 and 0x00547550 on each kept and queued record, a bit each
  'tids'                  0x00527AC0 and 0x00527B5C on each of the 640 profiles, a bit each
  'tloadarg name'         what 0x00504BC4 makes for a file of that name
  'tqueue i|none'         0x004C43E0 on the kept record i, or on a cleared one: as 'tobjs'

A record's profile is compared as its actor's number and one. An actor made at once has a maker of the test's (actor_make.py).

0x0027BA50 keeps its nine numbers on the stack without clearing them, so what an entry leaves out would be what earlier
calls left there: its frame is cleared as it starts, as ours starts from 0 (docs/fixes.md).
"""
import struct

import arm_original
import startup_romfs
import startup_sound

OPS = ('tfile', 'tnew', 'trails', 'tjoin', 'tself', 'tlink', 'tcount', 'tdrop', 'tnums', 'tparts', 'tstage', 'tsystem', 'tmeet',
       'tstate', 'ttext', 'tworld', 'tactors', 'tlinks', 'tprof', 'tmodel', 'tobjs', 'tagain', 'tids', 'tloadarg', 'tqueue',
       'tcommon')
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
TEXT = AT + 0x41100   # a SafeString
SAVE, ROW, LINK, LINK_PART, PLAYER, PLAYER_PART = (AT + 0x42000 + 0x400 * i for i in range(6))
LOAD_ARG, STATE_ROWS, OBJECT, OBJECT_SIZE = AT + 0x43800, AT + 0x44000, AT + 0x50000, 0x7AC0   # the object at 0x0070C8E0
ACTORS, QUEUE = AT + 0x58000, AT + 0x60000
SAVE_PTR, ACTORS_PTR, LINK_PTR, PLAYER_PTR, PROFILES = 0x0070B728, 0x00706E20, 0x007142C8, 0x0070FB60, 0x00727C28
MODEL_COUNTS, ACTOR_COUNT = 0x00693CE0, 0x280
MADE_AT_ONCE, IS_MAP_VR, MAKE_LOAD_ARG, QUEUE_RECORD = 0x00527AC0, 0x00527B5C, 0x00504BC4, 0x004C43E0
ROOTS, MODEL_FALLBACK, BCH_RESOURCE = 0x0079E048, 0x0070BC24, 0x006D3BC8   # a .bch resource's vtable (0x00234768)
RECORD_CHECKS = (0x005474CC, 0x00547578, 0x005474F0, 0x00547550)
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
        self.file = self.queued = 0
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_frame, None, PLACE, PLACE))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, orig._not_ported, None, LOG_STATE, LOG_STATE))

    def _clear_frame(self, uc, pc, size, user):
        sp = uc.reg_read(self.orig.A.UC_ARM_REG_SP)
        uc.mem_write(sp - PLACE_FRAME, bytes(PLACE_FRAME))

    def _array(self, at, pieces, own=False):
        """The pointers of the list at `at`, its buffer added to the pieces unless it is inside its owner (`own`: it never is, but may
        be the next thing after it)."""
        u = self.orig.u32
        n, most, buffer = u(at), u(at + 4), u(at + 8)
        if buffer and n and (own or buffer != at + 0xC):
            pieces.append((buffer, self.orig.o.read(buffer, 4 * n)))
        return [u(buffer + 4 * i) for i in range(n)] if buffer else []

    def rails(self, at):
        """The list of rails at `at` with all it holds."""
        o = self.orig
        read = o.o.read
        pieces = [(at, read(at, 0xC))]
        for rail in self._array(at, pieces):
            if not rail:
                continue
            pieces.append((rail, read(rail, RAIL_SIZE)))
            for point in self._array(rail + 0x20, pieces, True):
                if not point:
                    continue
                pieces.append((point, read(point, POINT_SIZE)))
                for links in (0x5C, 0x78):
                    pieces += [(k, read(k, 8)) for k in self._array(point + links, pieces) if k]
                for points in (0x94, 0xA0):
                    self._array(point + points, pieces)
        return pieces

    def _rails(self):
        return self.orig.course._whole(self.rails(LIST))

    def _text(self, s, pieces):
        """The text object at `s` and its buffer."""
        o = self.orig
        pieces += [(s, o.o.read(s, 0xC)), (o.u32(s + 4), o.o.read(o.u32(s + 4), o.u32(s + 8)))]

    def record(self, at, pieces):
        """The record at `at`, its profile as its actor's number and one, and its name."""
        o = self.orig
        profile, name = o.u32(at), o.u32(at + 0x2BC)
        number = o.u32(profile + 8) + 1 if profile else 0
        pieces.append((at, struct.pack('<I', number) + bytes(o.o.read(at + 4, RECORD_SIZE - 4))))
        if name:
            self._text(name, pieces)

    def _stage(self, actors=False):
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
        for k in self._array(at + KEPT, pieces):
            self.record(k, pieces)
        if actors:
            self.queue(pieces)
        return o.course._whole(pieces)

    def queue(self, pieces):
        """The four words of the object at 0x00706E20 that say what is queued, and each record of the ring."""
        pieces.append((ACTORS + 0x28, self.orig.o.read(ACTORS + 0x28, 0x10)))
        for i in range(self.queued):
            self.record(QUEUE + RECORD_SIZE * i, pieces)

    def _told(self):
        o = self.orig
        b = lambda at: o.o.read(at, 1)[0]
        out = ',%x,%x,%x%x%x,%x' % (b(OBJECT + 0x7ABE), b(LINK + 0x340), b(LINK_PART + 0x10), b(LINK_PART + 0x11),
                                    b(LINK_PART + 0x12), b(PLAYER_PART + 0x7C))
        table = struct.unpack('<%dI' % ACTOR_COUNT, o.o.read(PROFILES, 4 * ACTOR_COUNT))
        counts = o.o.read(MODEL_COUNTS, ACTOR_COUNT)
        for i, (p, n) in enumerate(zip(table, counts)):
            for k, m in enumerate(struct.unpack('<%dI' % n, o.o.read(p + 0x1C8, 4 * n))):
                if m > 1:
                    out += ';%x.%x=%x' % (i, k, m)
        out += '|%x' % o.u32(MODEL_FALLBACK)
        found = []
        for heap in startup_sound.heaps(o.u32, ROOTS):
            node = o.u32(heap + 0x44)
            while node != heap + 0x40:   # its disposers, each one's node at +8
                if o.u32(node - 8) == BCH_RESOURCE + 0x2C:
                    found.append(node - 8 - 0xB4)
                node = o.u32(node + 4)
        for b in sorted(found):
            out += ';%x>%x' % (b, o.u32(b + 0xE0))
        return out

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
        if kind == 'tworld':
            words = lambda s: b''.join(struct.pack('<I', int(s[i:i + 8], 16)) for i in range(0, len(s), 8))
            put = o.o.write
            put(OBJECT + 0x44, bytes(OBJECT_SIZE - 0x44))
            put(SAVE, bytes(0x48) + (words(w[0]) if w[0] != 'none' else b''))
            o.put(SAVE_PTR, SAVE if w[0] != 'none' else 0)
            put(OBJECT + 0x76A4, words(w[1]))
            current = OBJECT + 0x44
            put(current + 0x11C, words(w[2]))
            put(ROW, bytes(0x1C) + words(w[3]))
            for at, v in ((current + 0xE8, 1), (current + 0xEC, ROW), (current + 0x10, ROW), (OBJECT + 0x40, current),
                          (OBJECT + 0x5B50, x(4)), (OBJECT + 0x769C, x(5)), (OBJECT + 0x76A0, 0 if w[6] == 'none' else STATE_ROWS)):
                o.put(at, v)
            if w[6] != 'none':
                put(STATE_ROWS, words(w[6]))
            return '-', [], False
        if kind == 'tcommon':
            for at, i in ((OBJECT + 0x7728, w[0]), (MODEL_FALLBACK, w[1])):
                o.put(at, 0 if i == 'none' else o.u32(o.u32(PROFILES + 4 * int(i, 16)) + 0x1C8))
            return '-', [], False
        if kind == 'tactors':
            self.queued = 0
            o.o.write(ACTORS, bytes(0x38))
            o.put(ACTORS_PTR, 0 if w[0] == 'none' else ACTORS)
            if w[0] != 'none':
                self.queued = x(1) if w[0] != '0' else 0
                o.o.write(QUEUE, bytes(RECORD_SIZE * self.queued))
                o.o.write(ACTORS + 0x28, struct.pack('<4I', QUEUE if self.queued else 0, x(1), x(2), x(3)))
            return '-', [], False
        if kind == 'tlinks':
            for at in (LINK, LINK_PART, PLAYER, PLAYER_PART):
                o.o.write(at, bytes(0x400))
            m = x(0)
            for bit, at, v in ((1, LINK_PTR, LINK), (2, LINK + 0x12C, LINK_PART), (4, PLAYER_PTR, PLAYER),
                               (8, PLAYER + 0x14, PLAYER_PART)):
                o.put(at, v if m & bit else 0)
            return '-', [], False
        if kind == 'tprof':
            p = o.u32(PROFILES + 4 * x(0))
            o.o.write(p + 0x20, bytes([x(1), x(2)]))
            if len(w) > 3:
                o.put(p + 8, x(3))
            return '-', [], False
        if kind == 'tmodel':
            if w[0] == 'all':
                for i in range(ACTOR_COUNT):
                    o.o.write(o.u32(PROFILES + 4 * i) + 0x1C8, struct.pack('<32I', *[1] * 32))
            else:
                o.put(o.u32(PROFILES + 4 * x(0)) + 0x1C8 + 4 * x(1), x(2))
            return '-', [], False
        if kind == 'tobjs':
            o.o.write(ORIGIN, struct.pack('<3I', x(0), x(1), x(2)))
            got = o.course._in_heap(lambda: o.call(LOAD, [self.file, ORIGIN], budget=BUDGET))
            if len(w) > 3:
                return '-', [], False
            o.bl = self._stage(actors=True)
            return '%x%s' % (got & 0xFF, self._told()), heaps, False
        if kind == 'tagain':
            kept = self._array(o.u32(OBJECT + 0x38) + KEPT, [])
            queued = [q for q in range(QUEUE, QUEUE + RECORD_SIZE * self.queued, RECORD_SIZE) if o.u32(q)]
            ask = lambda at: '%x' % sum((1 if o.call(f, [at]) & 0xFF else 0) << i for i, f in enumerate(RECORD_CHECKS))
            return ''.join(map(ask, kept)) + '.' + ''.join(map(ask, queued)), [], False
        if kind == 'tids':
            ask = lambda p: '%x' % (o.call(MADE_AT_ONCE, [p]) + 2 * o.call(IS_MAP_VR, [p]))
            return ''.join(ask(o.u32(PROFILES + 4 * i)) for i in range(ACTOR_COUNT)), [], False
        if kind == 'tloadarg':
            o.o.write(KEY, w[0].encode() + b'\0')
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, KEY))
            o.o.write(LOAD_ARG, b'\xAA' * 0x50)
            got = o.call(MAKE_LOAD_ARG, [LOAD_ARG, TEXT])
            v = struct.unpack('<20I', o.o.read(LOAD_ARG, 0x50))
            assert got == LOAD_ARG and v[0] == v[11] == v[15] == SAFE_STRING
            b = o.o.read(LOAD_ARG + 0x34, 5)
            return '%s|%x|%x|%x|%x|%x|%x|%x|%x|%x|%s|%x%x%x%x%x|%s|%x|%x|%x' % (
                (o.cstr(v[1]),) + v[2:11] + (o.cstr(v[12]),) + tuple(b) + (o.cstr(v[16]), v[17], v[18], v[19] & 0xFF)), [], False
        if kind == 'tqueue':
            at = RECORD
            if w[0] == 'none':
                o.o.write(RECORD, bytes(RECORD_SIZE))
            else:
                at = self._array(o.u32(OBJECT + 0x38) + KEPT, [])[x(0)]
            o.course._in_heap(lambda: o.call(QUEUE_RECORD, [o.u32(ACTORS_PTR), at], budget=BUDGET))
            o.bl = self._stage(actors=True)
            return self._told(), heaps, False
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
