"""The camera's limit areas (src/game/common/camera_area.cpp) on the original's side of startup_run.py, after main;
tests/objects/camera_ops.cpp runs ours. The rooms are those of stage_read.py's 'tstage' and 'tsystem', the rails those of its
'trails', and everything is made in the heap of course_read.py's 'jheap', its free bytes cleared, so what the original leaves
unset reads 0. 0x003A16F0's frame is cleared as it starts too: it can read a place it never wrote (docs/fixes.md).

  'cmgr'                  0x003947D0: the object at 0x00708974 made anew (none before), its file read: the object
  'cagain'                0x003947D0 with one there
  'cletgo'                0x00394B90 on its disposer: whether there is one after; 'cletgo old': on that of the one before it
  'cfile <hex>|none'      the bytes of its file are these; none: it has no file
  'cplace k n <name>|-'   the place 0x00709DF8 says the game is in: the kind k (a byte) and the stage n of it. The kind k (2
                          when it is 0x40 or more) then has two rows, the second of that name ('-': no row)
  'cplace none|nomap'     no object at 0x00709DF8; none at 0x0070C8E0
  'careas'                for each room of the stage 0x00394834, then 0x0016E9D4: each room's area and its +0x3FF, and the
                          object's list with each area and all it made. 'carea i': the room i alone
  'crail i'               0x00394BC4 on the room i: the same
  'cmake ring|path i'     0x003A1FB0 or 0x0037E190 on the room i, whatever its rails: the area goes in the first place
  'cset i k|none'         0x0016E9D4 on the room i with the area k of the list, or none
  'cempty'                0x00394794
  'cis'                   what each area's type check (its slot +0x00) answers for each of the four classes and for another
  'cslots'                the list's free slots lost: none is left
  'cuses i n [r ...]'     the room i then has n rails, the numbers given
  'cfresh'                the classes' type records as before anything asked for them
  'cnodes [d<i>|c<i><k>|s<i><k> ...]'   16 nodes of a tree with no links, then the node i detached (0x0049FB60), k put last under
                          i (0x0049FBC4) or k last beside i (0x0049FC64): each node's links
  'cnext r p k'           the point p of the rail r then has none as its k-th next
  'cfloor a b x'          0x002E0024 for the floor x with a and b the first two of the current kind's "FLR"
  'cseen most first count [v ...]'   the ring of the floors visited last: its words, and its places' values from the first place
  'cvisit v n'            0x004AD1F4 for the floor v, the flag n: the ring's words
  'cnow i b'              Link is in the room i (a halfword), and the byte +0x7ABC of the object at 0x0070C8E0 is b
  'chold p t f ...'       0x00581DF8 with a push, a place and the place followed, three floats each, as many times as given: each
                          answer, the push, and what the room's area remembers
  'cmove p t f g ...'     0x005820C8, the same with the place the camera comes from
  'cback i'               0x0016E87C on the room i
  'cray n d s w most [0]' 0x0042CF00: a plane's normal and distance, a ray's start and way, the most; 0: with nowhere for the hit
  'cbare i' / 'cturn i t' the area of the room i is in no room; the ring of the room i has the byte +0x29 t
  'cwalk i seed n'        the area of the room i held n times at places drawn along its own walls, near and far from them, with
                          0x00581DF8 and then 0x005820C8 from the last place. 'cwander seed': Link in each room of the stage in
                          turn, and that: 8 times in a box, 60 in the others
  'cstage'                no stage at the object's +0x38
  'tmid i x y z'          the middle of the room i
  'cnormal i k x y z'     the normal of the edge k of the room i's ring

0x00394834 keeps the six numbers of a box on the stack without clearing them: its frame is cleared as it starts, as ours starts
from 0 (docs/fixes.md). 'cflags a..'            the map's lists of place flags: each the count it says and eight places of three words, 'n' no list where
                          one should be, 'z<count>' a list with no places; none without an argument. A visit answers their words too
"""
import struct

import arm_original
import startup_romfs  # noqa: F401  (the dump's files, which the object's own is one of)
import stage_read

OPS = ('cmgr', 'cagain', 'cletgo', 'cfile', 'cplace', 'careas', 'carea', 'crail', 'cmake', 'cset', 'cempty', 'cis', 'cslots', 'cuses',
       'cnext', 'cfloor', 'cseen', 'cvisit', 'cflags', 'cfresh', 'cnodes', 'cnow', 'chold', 'cmove', 'cback', 'cray', 'cbare', 'cturn', 'cwalk', 'cwander',
       'cstage', 'tmid', 'cnormal')
AT = arm_original.HEAP + 0x330000   # apart from the other modules' areas
FILE, FILE_SIZE = AT, 0x20000
ROOM, ROWS, NAME, SEEN, NODES = AT + 0x20000, AT + 0x20100, AT + 0x20200, AT + 0x20400, AT + 0x20600
INSTANCE, DISPOSER, ROOM_PTR = 0x00708974, 0x00708978, 0x00709DF8
CREATE, DROP, EMPTY = 0x003947D0, 0x00394B90, 0x00394794
MAKE, MAKE_RAIL, SET = 0x00394834, 0x00394BC4, 0x0016E9D4
RING_MAKE, PATH_MAKE = 0x003A1FB0, 0x0037E190
FLOOR, VISIT = 0x002E0024, 0x004AD1F4
MAKE_FRAME = 0x60   # seven registers and 0x44 bytes (0x00394834, 0x0039483C)
HOLD, HOLD_MOVE, FORGET_PLACE, RAY = 0x00581DF8, 0x005820C8, 0x0016E87C, 0x0042CF00
RING_MOVE, RING_MOVE_FRAME = 0x003A16F0, 0x1D8   # 13 registers, 12 floats and 0x174 bytes
PLACES, HIT = AT + 0x20800, AT + 0x20900
LIST_PTRS, LISTS, FLAGS, FLAG_PLACES = AT + 0x21000, AT + 0x21100, AT + 0x21200, 8
ALONG, OFF = (0.0, 0.25, 0.5, 1.0), (0.0, 0.0, 0.05, -0.05, 0.5, -0.5, 3.0, -3.0, 40.0, -40.0)
MANAGER_SIZE = 0x228
BOX, PATH, RING = 0x006E5F14, 0x006E5F34, 0x006E820C   # the classes' vtables
SIZES = {BOX: 0x28, PATH: 0x44, RING: 0x2C}
EDGE_SIZE, SEGMENT_SIZE = 0x24, 0x4C
RECORDS = (0x00726680, 0x00726E08, 0x00726E10, 0x00726F98)   # each class's guard, its record after it
NODE_CALLS = {'d': 0x0049FB60, 'c': 0x0049FBC4, 's': 0x0049FC64}
CLASSES = (0x00726684, 0x00726E0C, 0x00726E14, 0x00726F9C, 0x00726F98)   # the base's type record, each class's, and none's
OBJECT, OBJECT_PTR, KIND_SIZE = stage_read.OBJECT, stage_read.OBJECT_PTR, 0x16C
RING_AT = OBJECT + 0x7684
BUDGET = 400_000_000


class CameraOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.made = []
        self.flags = 0
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_frame, None, MAKE, MAKE))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_move_frame, None, RING_MOVE, RING_MOVE))

    def _clear_frame(self, uc, pc, size, user):
        sp = uc.reg_read(self.orig.A.UC_ARM_REG_SP)
        uc.mem_write(sp - MAKE_FRAME, bytes(MAKE_FRAME))

    def _clear_move_frame(self, uc, pc, size, user):
        sp = uc.reg_read(self.orig.A.UC_ARM_REG_SP)
        uc.mem_write(sp - RING_MOVE_FRAME, bytes(RING_MOVE_FRAME))

    def _held(self, answer, at):
        """What a camera held did: the answer, the push at `at` and what the room's area remembers."""
        o = self.orig
        words = lambda a, n: list(struct.unpack('<%dI' % n, o.o.read(a, 4 * n)))
        out = [answer] + words(at, 3)
        stage = o.u32(OBJECT + 0x38)
        i = struct.unpack('<h', o.o.read(stage + 0x15B40, 2))[0] if stage else -1
        a = o.u32(self._room(i) + 0x3D0) if i >= 0 else 0
        if a and o.u32(a) == RING:
            out += words(a + 0x1C, 3) + [o.u8(a + 0x28)]
        elif a and o.u32(a) == PATH:
            out += words(a + 0x1C, 7)
        return ','.join('%x' % v for v in out)

    def _hold(self, push, place, followed, start=None):
        """0x00581DF8, or 0x005820C8 when the camera comes from `start`; each three words."""
        o = self.orig
        o.o.write(PLACES, struct.pack('<12I', *push, *place, *followed, *(start or (0, 0, 0))))
        at = [PLACES + 12 * i for i in range(4)]
        r = o.call(HOLD_MOVE if start else HOLD, [OBJECT] + at[:4 if start else 3])
        return self._held(r, PLACES)

    def _walk(self, i, seed, steps):
        o = self.orig
        room = self._room(i)
        floats = lambda a, n=3: struct.unpack('<%df' % n, o.o.read(a, 4 * n))
        a, middle, anchors = o.u32(room + 0x3D0), floats(room + 0x3C4), []
        if o.u32(a) == BOX:
            anchors = [[m + c for m, c in zip(middle, floats(a + at))] for at in (0x10, 0x1C)]
        elif o.u32(a) == RING:
            anchors = [floats(o.u32(o.u32(a + 0x18) + EDGE_SIZE * k) + 0x18) for k in range(o.u32(a + 0x10))]
        else:
            anchors = [floats(o.u32(o.u32(o.u32(a + 0x18) + 4 * k) + at) + 0x18) for k in range(o.u32(a + 0x10)) for at in (0x14, 0x18)]

        def draw(n):
            nonlocal seed
            seed = (seed * 1103515245 + 12345) & 0xFFFFFFFF
            return (seed >> 16) % n

        def place():
            a = draw(len(anchors))
            b = (a + 1) % len(anchors) if draw(2) else draw(len(anchors))
            t = ALONG[draw(4)]
            v = [anchors[a][k] + (anchors[b][k] - anchors[a][k]) * t + OFF[draw(10)] for k in range(3)]
            return struct.unpack('<3I', struct.pack('<3f', *v))

        out, start = [], place()
        for _ in range(steps):
            to, followed = place(), place()
            out.append(self._hold((0, 0, 0), to, followed) + '/' + self._hold((0, 0, 0), to, followed, start))
            start = to
        return ';'.join(out)

    def _room(self, i):
        o = self.orig
        return o.u32(OBJECT + 0x38) + stage_read.ROOMS + stage_read.ROOM_SIZE * i

    def pieces(self):
        """The object, its areas and what they made."""
        o = self.orig
        u, read = o.u32, o.o.read
        at = u(INSTANCE)
        pieces = [(at, read(at, MANAGER_SIZE))]
        for i in range(u(at + 0x10)):
            slot = u(u(at + 0x18) + 4 * i)
            a = u(slot) if slot else 0
            if not a:
                continue
            kind = u(a)
            pieces.append((a, read(a, SIZES[kind])))
            if kind == RING and u(a + 0x18):
                pieces.append((u(a + 0x18), read(u(a + 0x18), EDGE_SIZE * u(a + 0x14))))
            if kind == PATH:
                for n, most, buffer in ((u(a + 0x10), u(a + 0x14), u(a + 0x18)), (u(a + 0x38), u(a + 0x3C), u(a + 0x40))):
                    if buffer:
                        pieces.append((buffer, read(buffer, 4 * most)))
                for k in range(u(a + 0x10)):
                    s = u(u(a + 0x18) + 4 * k)
                    pieces.append((s, read(s, SEGMENT_SIZE)))
        return pieces

    def _areas(self):
        return self.orig.course._whole(self.pieces())

    def _told(self, rooms):
        o = self.orig
        return ';'.join('%x,%x,%x' % (i, o.u32(self._room(i) + 0x3D0), o.o.read(self._room(i) + 0x3FF, 1)[0]) for i in rooms)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        heaps = [o.course.heap] if o.course.heap else []
        x = lambda i: int(w[i], 16)
        if kind in ('cmgr', 'cagain'):
            if kind == 'cmgr':
                o.o.write(INSTANCE, bytes(8))
            got = o.course._in_heap(lambda: o.call(CREATE, [o.course.heap], budget=BUDGET))
            if got:
                self.made.append(got)
                o.bl = self._areas()
            return '%x,%x,%x' % (got, o.u32(INSTANCE), o.u32(DISPOSER)), heaps, False
        if kind == 'cletgo':
            o.call(DROP, [self.made[-2] if w else o.u32(DISPOSER)])
            return '%x,%x' % (o.u32(INSTANCE), 1 if o.u32(DISPOSER) else 0), heaps, False
        if kind == 'cfile':
            at = o.u32(INSTANCE) + 0x224
            if w[0] == 'none':
                o.put(at, 0)
            else:
                data = bytes.fromhex(w[0])
                o.o.write(FILE, data + bytes(0x40))
                o.put(o.u32(at) + 0x14, FILE)
            return '-', [], False
        if kind == 'cplace':
            self.flags = 0
            o.o.write(OBJECT + 0x76AC, bytes(4))
            o.o.write(ROOM, bytes(0x40))
            o.put(ROOM_PTR, ROOM if w[0] != 'none' else 0)
            o.put(OBJECT_PTR, OBJECT if w[0] != 'nomap' else 0)
            if w[0] in ('none', 'nomap'):
                return '-', [], False
            o.o.write(ROOM + 0x18, bytes([x(0)]))
            o.put(ROOM + 0x1C, x(1))
            o.o.write(OBJECT + 0x44, bytes(0x40 * KIND_SIZE))
            number = struct.unpack('<b', bytes([x(0)]))[0] & 0xFFFFFFFF
            k = OBJECT + 0x44 + KIND_SIZE * (number if number < 0x40 else 2)
            if w[2] != '-':
                o.o.write(NAME, w[2].encode() + b'\0')
                row = lambda text: struct.pack('<8I', 0, stage_read.SAFE_STRING, text, *[stage_read.SAFE_STRING, text] * 2, 0)
                o.o.write(NAME + 0x1F0, b'First\0')
                o.o.write(ROWS, row(NAME + 0x1F0) + row(NAME))
                o.put(k, 2)
                o.put(k + 0xE8, 2)
                o.put(k + 0xEC, ROWS)
            return '-', [], False
        if kind in ('careas', 'carea', 'crail'):
            stage = o.u32(OBJECT + 0x38)
            rooms = range(o.u32(stage + 0x15B3C)) if kind == 'careas' else [x(0)]
            make = MAKE_RAIL if kind == 'crail' else MAKE

            def run():
                for i in rooms:
                    a = o.call(make, [o.u32(INSTANCE), self._room(i), stage_read.LIST], budget=BUDGET)
                    o.call(SET, [self._room(i), a])
            o.course._in_heap(run)
            o.bl = self._areas()
            return self._told(rooms), heaps, False
        if kind == 'cmake':
            make, size = (RING_MAKE, SIZES[RING]) if w[0] == 'ring' else (PATH_MAKE, SIZES[PATH])
            area = o.course._in_heap(lambda: o.call(make, [o.call(stage_read.NEW, [size]), self._room(x(1)), stage_read.LIST],
                                                    budget=BUDGET))
            o.put(o.u32(o.u32(o.u32(INSTANCE) + 0x18)), area)
            o.bl = self._areas()
            return '-', heaps, False
        if kind == 'cset':
            at = o.u32(INSTANCE)
            o.call(SET, [self._room(x(0)), 0 if w[1] == 'none' else o.u32(o.u32(o.u32(at + 0x18) + 4 * x(1)))])
            o.bl = self._areas()
            return self._told([x(0)]), [], False
        if kind == 'cempty':
            o.call(EMPTY, [o.u32(INSTANCE)])
            o.bl = self._areas()
            return '-', [], False
        if kind == 'cis':
            at = o.u32(INSTANCE)
            areas = [o.u32(o.u32(o.u32(at + 0x18) + 4 * i)) for i in range(o.u32(at + 0x10))]
            return ''.join('%x' % sum(o.call(o.u32(o.u32(a)), [a, c]) << i for i, c in enumerate(CLASSES)) for a in areas), [], False
        if kind == 'cslots':
            o.put(o.u32(INSTANCE) + 0x1C, 0)
            return '-', [], False
        if kind == 'cuses':
            o.put(self._room(x(0)) + 0x3F4, x(1))
            for i in range(2, len(w)):
                o.put(self._room(x(0)) + 0x3D4 + 8 * (i - 2), x(i))
            return '-', [], False
        if kind == 'cfresh':
            for record in RECORDS:
                o.o.write(record, bytes(8))
            return '-', [], False
        if kind == 'cnodes':
            o.o.write(NODES, bytes(16 * 16))
            for s in w:
                o.call(NODE_CALLS[s[0]], [NODES + 16 * int(i, 16) for i in s[1:]])
            links = struct.unpack('<64I', o.o.read(NODES, 16 * 16))
            return ''.join('-' if not v else '%x' % ((v - NODES) // 16) for v in links), [], False
        if kind == 'cnext':
            o.put(o.u32(o.stage._point(x(0), x(1)) + 0x9C) + 4 * x(2), 0)
            return '-', [], False
        if kind == 'cnow':
            o.o.write(o.u32(OBJECT + 0x38) + 0x15B40, struct.pack('<H', x(0)))
            o.o.write(OBJECT + 0x7ABC, bytes([x(1)]))
            return '-', [], False
        if kind in ('chold', 'cmove'):
            v = [int(e, 16) for e in w]
            each = 9 if kind == 'chold' else 12
            return ';'.join(self._hold(*[v[at + k:at + k + 3] for k in range(0, each, 3)]) for at in range(0, len(v), each)), [], False
        if kind == 'cback':
            o.call(FORGET_PLACE, [self._room(x(0))])
            o.o.write(PLACES, bytes(12))
            return self._held(0, PLACES), [], False
        if kind == 'cray':
            o.o.write(PLACES, bytes(0x58) + struct.pack('<10I', *[int(e, 16) for e in w[:10]]))
            o.o.write(HIT, bytes(0x20))
            r = o.call(RAY, [PLACES, PLACES + 0x68, PLACES + 0x74, 0 if len(w) > 11 else HIT], [x(10)])
            return '%x' % r + ''.join(',%x' % e for e in struct.unpack('<7I', o.o.read(HIT + 4, 0x1C))), [], False
        if kind == 'cbare':
            o.put(o.u32(self._room(x(0)) + 0x3D0) + 0xC, 0)
            return '-', [], False
        if kind == 'cturn':
            o.o.write(o.u32(self._room(x(0)) + 0x3D0) + 0x29, bytes([x(1)]))
            return '-', [], False
        if kind == 'cwander':
            stage, out = o.u32(OBJECT + 0x38), ''
            o.o.write(OBJECT + 0x7ABC, b'\x01')
            for i in range(o.u32(stage + 0x15B3C)):
                o.o.write(stage + 0x15B40, struct.pack('<H', i))
                box = o.u32(o.u32(self._room(i) + 0x3D0)) == BOX
                out += '|' + self._walk(i, (x(0) * 64 + i) & 0xFFFFFFFF, 8 if box else 60)
            return out, [], False
        if kind == 'cstage':
            o.put(OBJECT + 0x38, 0)
            return '-', [], False
        if kind == 'tmid':
            o.o.write(self._room(x(0)) + 0x3C4, struct.pack('<3I', x(1), x(2), x(3)))
            return '-', [], False
        if kind == 'cnormal':
            edges = o.u32(o.u32(self._room(x(0)) + 0x3D0) + 0x18)
            o.o.write(edges + EDGE_SIZE * x(1) + 4, struct.pack('<3I', x(2), x(3), x(4)))
            return '-', [], False
        if kind == 'cwalk':
            return self._walk(x(0), x(1), x(2)), [], False
        if kind == 'cfloor':
            o.o.write(OBJECT + 0x44 + 4, struct.pack('<2H', x(0), x(1)))
            o.put(OBJECT + 0x40, OBJECT + 0x44)
            return '%x' % o.call(FLOOR, [x(2)]), [], False
        if kind == 'cflags':
            self.flags = len(w)
            for i, s in enumerate(w):
                words = FLAGS + 12 * FLAG_PLACES * i
                o.o.write(words, struct.pack('<%dI' % (3 * FLAG_PLACES), *[0xA0000000 + 0x100 * i + k for k in range(3 * FLAG_PLACES)]))
                o.o.write(LISTS + 12 * i, struct.pack('<3I', 0x55, int(s.lstrip('z'), 16) if s != 'n' else 0, 0 if s[0] == 'z' else words))
                o.put(LIST_PTRS + 4 * i, 0 if s == 'n' else LISTS + 12 * i)
            o.o.write(OBJECT + 0x76AC, struct.pack('<3I', len(w), 0x10, LIST_PTRS))
            return '-', [], False
        if kind == 'cseen':
            o.o.write(SEEN, bytes(0x100))
            o.o.write(RING_AT, struct.pack('<4I', SEEN, x(0), x(1), x(2)))
            for i in range(3, len(w)):
                o.put(SEEN + 4 * (i - 3), x(i))
            return '-', [], False
        # 'cvisit v n'
        o.call(VISIT, [OBJECT, x(0), x(1)])
        return ','.join('%x' % v for v in struct.unpack('<3I', o.o.read(RING_AT + 4, 12)) +
                        struct.unpack('<8I', o.o.read(SEEN, 32)) +
                        struct.unpack('<%dI' % (3 * FLAG_PLACES * self.flags), o.o.read(FLAGS, 12 * FLAG_PLACES * self.flags))), [], False
