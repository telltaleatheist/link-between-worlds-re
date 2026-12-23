"""The collision's own start and its files (src/game/collision/collision_file.cpp, wall_shapes.cpp, collision_mgr.cpp) on the original's
side of startup_run.py; tests/objects/collision_ops.cpp runs ours. Everything is made in the heap of course_read.py's 'jheap'. One op,
'col' and a verb; numbers and floats' bits are hex.

  on              the static initializers of what it reads, run as the 3DS runs them before main
  mgr             0x004A90B8: the object at 0x00709D28 made, and with it what 0x004AB3EC makes
  drop [o]        0x004A99AC: its end; with o, when another is said to be the one that counts
  mem             0x001E8E70 alone
  shapes [i..]    0x00435920 with the triangles of the shapes i forgotten
  corners v       0x0043283C after 0x00733E3C is filled with the byte v
  tri f*12        0x00434E18: a triangle of three corners and a normal
  small r d       the least radius and depth of the files read so far
  read hex        0x00689510, then these bytes given to it (0x0048FAF8); '-' for none. The last of them ends where nothing is
                  mapped, so the original faults at the instruction that reads past it
  load path       0x004A8EB4: a file of the archives there are
  letgo           0x004331CC: the last file's first words after it
  end             its slot +0x0C (0x00433684)
  gone x          the pointer to the 'resources' manager, the resource 'root', the collision's 'mgr', the 'map' (0x0070C8E0) or its 'stage' null

What is put into the world: colliders, counted from 0 as they are made, their floats' bits hex:

  still path, moved path   a collider (0x004EDC9C) and its shape from the file, 0x004EDC5C or 0x004EDB28. What the original leaves of the
                  shape as the heap was is cleared after the comparison, so that from then on every byte of it is compared
  bare            one with no shape;  ball i x y z: the collider i has a plain ball (0x00435714) there at its +0x18
  file i r|0      0x00431F28 on its shape: the file of the last 'read' or 'load', or none
  place i x y z   0x004EDAB0;  at i x y z: 0x0043625C;  part i v: 0x004EDB1C
  stretch i x y z 0x0043610C;  turn i f*9: 0x00435ED0;  flags i v: the byte +0xA8 of its transform
  box i           its shape's slot +0x10 (0x004302B8, 0x0043422C);  update i: 0x004ED9C8
  turnbox i f*6   0x00435C2C on that box
  room i r        its room
  first i l, last i l, cell i l   0x004A9510, 0x004A7F00, 0x004A879C: put in the list l;  out i: 0x004A8304
  link r          Link is in the room r of the stage;  rooms: 0x004A872C on it;  near: 0x004A8610 alone

Each but 'link' answers with what it leads to: a shape's file and the bytes it reads, or every list with something in it, from both ends.

'mgr' and 'drop' compare the loader, the memory for the walls, the shapes' triangles and the corners; 'read' and 'load' the file's object
and its nodes; all by every byte written, with the heaps."""
import struct
import zlib

import block_compare
import stage_read

OPS = ('col',)
AT = 0x2E000000   # this module's own memory: arguments, then the file, which ends where the memory does
TRIANGLE, FILE_START, FILE_END = AT + 0x100, AT + 0x100000, AT + 0x300000
INITIALIZERS = (0x005AEFA8, 0x005DE4A8)
MAKE, DROP, MEMORY, SHAPES, CORNERS, NEW_TRIANGLE, SET_TRIANGLE = (0x004A90B8, 0x004A99AC, 0x001E8E70, 0x00435920, 0x0043283C, 0x004355D4,
                                                                   0x00434E18)
NEW, NEW_COLLIDER, STILL, MOVED, SET_FILE, PLACE, AT_PLACE, PART = (0x0010BAB4, 0x004EDC9C, 0x004EDC5C, 0x004EDB28, 0x00431F28, 0x004EDAB0,
                                                                       0x0043625C, 0x004EDB1C)
STRETCH, TURN, UPDATE, TURN_BOX, NEW_SHAPE = 0x0043610C, 0x00435ED0, 0x004ED9C8, 0x00435C2C, 0x00435714
PUT = {'first': 0x004A9510, 'last': 0x004A7F00, 'cell': 0x004A879C}
TAKE_OUT, START_ROOMS, ADD_ROOMS, MAP = 0x004A8304, 0x004A872C, 0x004A8610, 0x0070C8E0
COLLIDER_SIZE, STILL_SIZE, MOVED_SIZE, BALL_SIZE, TRANSFORM = 0x48, 0x4A4, 0x550, 0x5C, 0x4A4
UNSET = ((0x56, 2), (0x66, 2), (0x6E, 2), (0x488, 4), (0x490, 0x14))   # what a shape's maker leaves
UNSET_MOVED = ((TRANSFORM + 0x14, 4), (TRANSFORM + 0xA9, 3))
NEW_FILE, SET_BYTES, LOAD, LET_GO, END = 0x00689510, 0x0048FAF8, 0x004A8EB4, 0x004331CC, 0x00433684
MGR, LOADER, WALLS, SMALLEST, SHAPE_TABLE, FILLED, RESOURCES, ROOT = (0x00709D28, 0x00709D34, 0x00709C78, 0x00709CC8, 0x00734884, 0x00733E3C,
                                                                      0x007153D0, 0x00712538)
SAFE_STRING = 0x006F5988
FILE_SIZE, WALLS_SIZE = 0xEC, 0x14858
BUDGET = 2_000_000_000


class CollisionOps:
    def __init__(self, orig):
        self.orig, self.file, self.loaded, self.colliders = orig, 0, set(), []

    def _whole(self, pieces):
        read = self.orig.o.read
        return self.orig.course._whole([(at, bytes(read(at, n))) for at, n in pieces])

    def _made(self, pieces):
        o = self.orig
        return block_compare.blocks_line(o.o, o.course.watch, pieces)

    def _again(self, line):
        """The blocks of a line as they are now, what was written of each being what it was then."""
        out = []
        for part in line.split():
            at, data, marks = part[1:].split(':')
            out.append('B%s:%s:%s' % (at, bytes(self.orig.o.read(int(at, 16), len(marks))).hex(), marks))
        return ' '.join(out)

    def _memory_pieces(self):
        u = self.orig.u32
        m = u(WALLS)
        return [(m, WALLS_SIZE)] + [(u(m + at), 0x8400) for at in (0x10, 0x24) if u(m + at)] if m else []

    def _shape_pieces(self):
        return [(SHAPE_TABLE, 13 * 8)] + [(at + 0x68 * i, 0x68) for at, n in ((0x007348EC, 2), (0x007349BC, 12)) for i in range(n)]

    def _factories(self):
        o = self.orig
        head = o.u32(RESOURCES) + 0x10
        node, out = o.u32(head + 4), ''
        while node != head:
            out += ',' + o.cstr(o.u32(node + 0x14))
            node = o.u32(node + 4)
        return out

    def _smallest(self):
        return '%x,%x' % (self.orig.u32(SMALLEST), self.orig.u32(SMALLEST + 4))

    def _file_line(self):
        o = self.orig
        at, bytes_at = self.file, o.u32(self.file + 0xB4)
        offsets = ''.join(',%x' % ((o.u32(bytes_at + 4 * i) - bytes_at) & 0xFFFFFFFF) for i in range(4))
        return offsets, [(at, FILE_SIZE)] + ([(o.u32(at + 0xCC), 8 * o.u32(at + 0xC8))] if o.u32(at + 0xCC) else [])

    def _shape(self, i):
        return self.orig.u32(self.colliders[i] + 0x10)

    def _size(self, i):
        return MOVED_SIZE if self.orig.u32(self.colliders[i] + 0x14) else STILL_SIZE

    def _leads(self, i):
        """The file the collider's shape has, and a sum over the bytes it reads of it, past the four words that are kept apart."""
        o = self.orig
        shape = self._shape(i)
        file, at = o.u32(shape + 0x58), o.u32(shape + 0x5C)
        if not file or not at:
            return '%x,%x' % (file, at)
        return '%x,%x,%x' % (file, at == o.u32(file + 0xB4), zlib.crc32(bytes(o.o.read(at + 0x10, o.u32(file + 0x18) - 0x10))))

    def _as_ours(self, i, line):
        """`line`(), with 1 for where the file's bytes are: _leads reads them instead."""
        o = self.orig
        at = self._shape(i) + 0x5C if self._shape(i) else 0
        was = o.u32(at) if at else 0
        if was:
            o.put(at, 1)
        o.bl = line()
        if was:
            o.put(at, was)

    def _shape_whole(self, i):
        o = self.orig
        c = self.colliders[i]
        pieces = [(self._shape(i), self._size(i))] if self._shape(i) else []
        if o.u32(c + 0x18):
            pieces.append((o.u32(c + 0x18), BALL_SIZE))
        self._as_ours(i, lambda: self._whole(pieces))

    def _lists(self):
        """Every list of the collision with something in it: who is in it, from the first on and from the last back."""
        o = self.orig
        u, m = o.u32, o.u32(MGR)
        stage = u(u(MAP) + 0x38) if u(MAP) else 0
        rooms = lambda i: stage + stage_read.ROOMS + stage_read.ROOM_SIZE * i
        names = {c + 0x30: '%x' % i for i, c in enumerate(self.colliders)}
        names[m + 0x114] = '*'
        if stage:
            names.update({rooms(i) + 0x504: 'r%x' % i for i in range(64)})
        heads = [('e%x' % i, m + 0xC4 + 12 * i) for i in range(6)] + [('c%x.%x' % divmod(i, 6), m + 0x11C + 12 * i) for i in range(26 * 26 * 6)]
        heads += [('r%x.%x' % (r, i), rooms(r) + 0x4B4 + 12 * i) for r in range(64 if stage else 0) for i in range(6)]
        out = []
        for name, head in heads + [('n', m + 0xBF3C)]:
            count, ways = u(head + 8), []
            for step in (4, 0):
                node, way = u(head + step), []
                while node != head and len(way) < 0x60:
                    way.append(names.get(node, '?'))
                    node = u(node + step)
                ways.append('.'.join(way))
            if count or ways[0] or ways[1]:
                out.append('%s:%x[%s|%s]' % (name, count, *ways))
        return ' '.join(out) or '-'

    def _world_op(self, verb, w):
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        c = self.colliders[x(0)] if w and verb not in ('still', 'moved', 'link') else 0
        given = lambda k, n: write(AT + 0x40, struct.pack('<%dI' % n, *(x(k + j) for j in range(n))))
        if verb in ('still', 'moved', 'bare'):
            def make():
                made = o.call(NEW, [COLLIDER_SIZE])
                assert made
                o.call(NEW_COLLIDER, [made])
                self.colliders.append(made)
                if verb != 'bare':
                    o.call(STILL if verb == 'still' else MOVED, [made, AT], budget=BUDGET)
            if verb != 'bare':
                write(AT + 0x10, w[0].encode() + b'\0')
                write(AT, struct.pack('<2I', SAFE_STRING, AT + 0x10))
            o.course._in_heap(make)
            i = len(self.colliders) - 1
            shape = self._shape(i)
            self._as_ours(i, lambda: self._made([(self.colliders[i], COLLIDER_SIZE)] + ([(shape, self._size(i))] if shape else [])))
            for at, n in (UNSET + (UNSET_MOVED if self._size(i) == MOVED_SIZE else ()) if shape else ()):
                write(shape + at, bytes(n))
            return ('%x,%x' % (self.colliders[i], shape)) + (';' + self._leads(i) if shape else ''), [o.course.heap], False
        if verb == 'ball':
            write(AT + 0x40, struct.pack('<4I', x(1), x(2), x(3), 6))
            shape = o.course._in_heap(lambda: o.call(NEW_SHAPE, [AT + 0x4C]))
            write(shape + 4, o.o.read(AT + 0x40, 12))
            write(shape + 0x56, bytes(2))
            put(c + 0x18, shape)
            self._shape_whole(x(0))
            return '%x' % shape, [o.course.heap], False
        if verb == 'link':
            write(u(u(MAP) + 0x38) + 0x15B40, struct.pack('<H', x(0)))
            return '-', [], False
        if verb in ('rooms', 'near'):
            o.call(START_ROOMS if verb == 'rooms' else ADD_ROOMS, [u(MGR), u(u(MAP) + 0x38)])
            return self._lists(), [], False
        if verb == 'room':
            write(c + 0x2C, struct.pack('<H', x(1)))
            return '-', [], False
        if verb in PUT or verb == 'out':
            o.call(PUT.get(verb, TAKE_OUT), [u(MGR), c] + ([x(1)] if verb != 'out' else []))
            self._shape_whole(x(0))
            return '%x;%s' % (u(c + 0x1C), self._lists()), [], False
        if verb == 'file':
            o.call(SET_FILE, [u(c + 0x10), self.file if w[1] == 'r' else 0])
        elif verb == 'part':
            o.call(PART, [c, x(1)])
        elif verb == 'flags':
            write(u(c + 0x14) + 0xA8, bytes([x(1)]))
        elif verb == 'box':
            o.call(u(u(u(c + 0x10)) + 0x10), [u(c + 0x10)])
        elif verb == 'update':
            o.call(UPDATE, [c])
        elif verb == 'turnbox':
            given(1, 6)
            o.call(TURN_BOX, [u(c + 0x14), AT + 0x40])
            self._shape_whole(x(0))
            o.bl += ' ' + self._whole([(AT + 0x40, 0x18)])
            return self._leads(x(0)), [], False
        else:
            given(1, len(w) - 1)
            o.call({'place': PLACE, 'at': AT_PLACE, 'stretch': STRETCH, 'turn': TURN}[verb], [c if verb == 'place' else u(c + 0x14), AT + 0x40])
        self._shape_whole(x(0))
        return self._leads(x(0)), [], False

    def op(self, kind, rest):
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        in_heap = o.course._in_heap
        if verb == 'on':
            o.map(AT, 0x1000)
            o.map(FILE_START, FILE_END - FILE_START)
            self.loaded, self.colliders = set(), []
            for at in INITIALIZERS:
                o.call(at, [])
        elif verb in ('mgr', 'drop'):
            if verb == 'mgr' and u(MGR):   # there is one: what was written stays as it was
                in_heap(lambda: o.call(MAKE, [0]))
            elif verb == 'mgr':
                in_heap(lambda: o.call(MAKE, [0], budget=BUDGET))
                m = u(MGR)
                self.line = self._made([(m + 0xBF48, 0x60)] + self._memory_pieces()) if m else ''
            else:
                if w:
                    put(MGR + 4, 0x55)
                o.call(DROP, [u(MGR)])
            m = u(MGR)
            if m:
                o.bl = self._again(self.line) + ' ' + self._whole(self._shape_pieces() + [(FILLED, 0x400)])
            return '%x,%x%s' % (m, u(LOADER), self._factories()), [o.course.heap], False
        elif verb == 'mem':
            in_heap(lambda: o.call(MEMORY, [], budget=BUDGET))
            o.bl = self._made(self._memory_pieces())
            return '%x' % u(WALLS), [o.course.heap], False
        elif verb == 'shapes':
            for i in range(len(w)):
                put(SHAPE_TABLE + 8 * x(i) + 4, 0)
            o.call(SHAPES, [])
            o.bl = self._whole(self._shape_pieces())
        elif verb == 'corners':
            write(FILLED, bytes([x(0)]) * 0x400)
            o.call(CORNERS, [])
            o.bl = self._whole([(FILLED, 0x400)])
        elif verb == 'tri':
            write(AT, struct.pack('<12I', *(x(i) for i in range(12))))
            write(TRIANGLE, bytes(0x68))
            o.call(NEW_TRIANGLE, [TRIANGLE])
            o.call(SET_TRIANGLE, [TRIANGLE, AT, AT + 0x24])
            o.bl = self._whole([(TRIANGLE, 0x68)])
        elif verb == 'small':
            write(SMALLEST, struct.pack('<2I', x(0), x(1)))
        elif verb == 'read':
            data = b'' if w[0] == '-' else bytes.fromhex(w[0])
            at = FILE_END - (len(data) + 3 & ~3)
            write(at, data)
            heap = o.course.heap
            line = '-'

            def both():
                self.file = o.call(NEW_FILE, [0, heap, 4])
                if self.file:
                    o.call(SET_BYTES, [self.file, at, len(data), 0, 0, heap], budget=BUDGET)
            in_heap(both)
            if self.file:
                offsets, pieces = self._file_line()
                line += offsets
                o.bl = self._made(pieces)
            return line + ',' + self._smallest(), [heap], False
        elif verb == 'load':
            write(AT + 0x10, w[0].encode() + b'\0')
            write(AT, struct.pack('<2I', SAFE_STRING, AT + 0x10))
            self.file = in_heap(lambda: o.call(LOAD, [AT], budget=BUDGET))
            line = '%x,%s' % (self.file, self._smallest())
            if self.file:
                offsets, pieces = self._file_line()
                line += offsets
            if self.file and self.file not in self.loaded:   # one there was stays as it was
                self.loaded.add(self.file)
                was = [(at, u(self.file + at)) for at in (0x14, 0xB4)]   # where in the archive is not compared
                for at, _ in was:
                    put(self.file + at, 1)
                o.bl = self._made(pieces)
                for at, v in was:
                    put(self.file + at, v)
            return line, [o.course.heap, u(u(ROOT) + 0x1FA8)], False
        elif verb == 'letgo':
            o.call(LET_GO, [self.file])
            return '-' + ''.join(',%x' % u(u(self.file + 0xB4) + 4 * i) for i in range(4)), [], False
        elif verb == 'end':
            o.call(END, [self.file])
            return '-', [o.course.heap], False
        elif verb == 'gone':
            put(u(MAP) + 0x38 if w[0] == 'stage' else {'resources': RESOURCES, 'root': ROOT, 'mgr': MGR, 'map': MAP}[w[0]], 0)
        else:
            return self._world_op(verb, w)
        return '-', [], False
