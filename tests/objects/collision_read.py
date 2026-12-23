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
  gone x          the pointer to the 'resources' manager or the resource 'root' null

'mgr' and 'drop' compare the loader, the memory for the walls, the shapes' triangles and the corners; 'read' and 'load' the file's object
and its nodes; all by every byte written, with the heaps."""
import struct

import block_compare

OPS = ('col',)
AT = 0x2E000000   # this module's own memory: arguments, then the file, which ends where the memory does
TRIANGLE, FILE_START, FILE_END = AT + 0x100, AT + 0x100000, AT + 0x300000
INITIALIZERS = (0x005AEFA8, 0x005DE4A8)
MAKE, DROP, MEMORY, SHAPES, CORNERS, NEW_TRIANGLE, SET_TRIANGLE = (0x004A90B8, 0x004A99AC, 0x001E8E70, 0x00435920, 0x0043283C, 0x004355D4,
                                                                   0x00434E18)
NEW_FILE, SET_BYTES, LOAD, LET_GO, END = 0x00689510, 0x0048FAF8, 0x004A8EB4, 0x004331CC, 0x00433684
MGR, LOADER, WALLS, SMALLEST, SHAPE_TABLE, FILLED, RESOURCES, ROOT = (0x00709D28, 0x00709D34, 0x00709C78, 0x00709CC8, 0x00734884, 0x00733E3C,
                                                                      0x007153D0, 0x00712538)
SAFE_STRING = 0x006F5988
FILE_SIZE, WALLS_SIZE = 0xEC, 0x14858
BUDGET = 2_000_000_000


class CollisionOps:
    def __init__(self, orig):
        self.orig, self.file, self.loaded = orig, 0, set()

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

    def op(self, kind, rest):
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        in_heap = o.course._in_heap
        if verb == 'on':
            o.map(AT, 0x1000)
            o.map(FILE_START, FILE_END - FILE_START)
            self.loaded = set()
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
            put({'resources': RESOURCES, 'root': ROOT}[w[0]], 0)
        else:
            raise ValueError(verb)
        return '-', [], False
