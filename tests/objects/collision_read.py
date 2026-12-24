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

Which faces of a file are near a place, asked of the shape of the collider i:

  fissures v      the byte at 0x00709C38
  ask way i how n..   one of the ways into its file's tree, once for each group of numbers: the question's mask, its radius and its place, and
                  for 'point' (0x0042E990) no more; for 'whole' (0x004317D4) where the eight cubes are, counted from the first, and how far
                  past it the cube is; for 'part' (0x0043081C) those and six bounds; for 'box' (0x0042EFB0) the box's two corners. how: 1 the faces are gathered, 2 for several places,
                  4 what was there before is kept (else no face is touched or gathered before each), 8 there are enough before it begins, and
                  the bits from 8 on: there are enough after so many faces
  forget i        no face touched, looked at or gathered
  gathered i n v [0]  n faces gathered before, from v up; with 0, the list of them never begun

A line, asked of the shape of the collider i:

  line i how n..  its slot +0x18 (0x00431F44, 0x00434558), once for each group: the mask, the listener's replies, and the line's start and end.
                  how: 1 its end is moved back, 2 there is a listener, 4 the faces gathered are asked, 8 no more are wanted before it begins, 0x10
                  the box of the pushes stays as the last line left it, 0x20 and the bits from 8 on: at the listener's so manieth face it
                  writes 1 to the flags of the shape's transform, else to who wants no more. Its replies are the bits, the lowest first
  push i how n..  a ball: its slot +0x14 (0x0042E4CC, 0x00433D60), once for each group: the mask, the listener's replies, the ball's start and
                  end, how far it is said to go, its radius, and its center from its place. how as for 'line', but 8: only pushes that are steep.
                  The registers in which 0x0068156C and 0x00681D10 have how far the ball is past two sides begin at 0
  was i f*3       where the shape was at its last step (+0x10)
  kept i f*4 v n..  the faces gathered: their ball, for several or not, and the faces, with nothing said of their end
  whose i k n     its kind and number;  normals i f*9: its transform's +0x84
  face i n        0x00433ABC on the face n
  between f*6     0x0068B2DC;  through o f*12..  0x0049EE84 for each line and box; o: 1 where it goes in is wanted, 2 where it goes out

A plain shape, and lines asked of a collider or of the world:

  plain i t g m w f*6 f*3 f..  the collider i has a shape of the type t (made, unless its last was one) at its +0x18, with g at +0x28, m at +0x2C, its place
                  and its own numbers from +0x58 on; its box is the six, or with 0 for w what its slot +0x10 makes;  bare+ i: none
  as i n o p w    whose the collider is, whether it is on, its +0x24, and with 1 for w someone told of what touches it
  meet i how n..  its slot +0x0C (0x00589A8C), the groups as for 'line'. how: 1 the end is moved, 2 there is a listener, 4 the faces gathered are asked,
                  8 no more are wanted before it begins, 0x20 there is no start, 0x40 no end, and from 8 on: at the listener's so manieth no more are wanted
  world how l n n..  0x004A8030 on the lists l has bits for, for the actor n. how: as 'meet'; 8 ours asks as Link's state machine does, 0x10 what is moved is the line's end itself, 0x80 it is
                  the count of the squares that is made 1 then
  pair i a n..    the shape's own function (0x0042D218, 0x0042D464, 0x0042BD5C) for each start, way, length and thickness; a: with an answer
  apart o n..     0x0042D8F4, a place and a line's ends;  lines o n..: 0x0042DA98, two lines' ends;  round f*7: 0x004363B4
  touch i j a n.. 0x0042DD38 for the shapes of the colliders i and j, for each place of i, where it was before, and the same of j; a: with an answer
  flat f*4        0x004323A0: a plane of that direction and distance, every byte;  counts: 0x00433018, the listener to whom everything counts
  faces n..       from then on the test's own answers to a ball asked of a file's faces (slot +0x14), round and round, each: 1 it is met, 2 it is pushed by the
                  three that follow; without it they answer for themselves
  strike i how n..  its slot +0x08 (0x005896AC), once for each group: the mask, the listener's replies, the ball's place, where it was before, its radius,
                  how long the way is said to be, and its middle from its place. how: 1 there is a push, 2 a listener, 4 the faces gathered are asked,
                  0x200 all pushes count
  roll how l n r s s n..  0x004A7620 on the lists l has bits for, for the actor n in the room r, cut from and to so many radii, once for each group: the mask,
                  the replies, start and end, the radius, the middle from the place. how: 1 a place is moved, 2 there is a listener, 4 as above, 8 0x004A9F98,
                  0x10 the place is the end itself, 0x20 no start, 0x40 no end, 0x100 the listener takes the end away then, 0x200 as above; from 0x1000 on: at the listener's so manieth it writes 1
                  to who wants no more, or with 0x80 to the count of one of the four lists of squares, the bits 0x400 and 0x800
  squares l c n.. 0x004A97F8 for the list l with c gathered before, for each line's two ends

The faces gathered around a ball (a ball's group of numbers as for 'push'; how: 8 it is a steep one):

  gather i how count n..   0x0042E7F4 on its shape for `count` of the balls given
  fit i how x y z h count n..   0x004ED9F4 on the collider i: the same when the shape's box meets the box of the ball at x y z of half h
  around how l n n 0x004A8564 on the lists l has bits for, for the actor n
  inroom how l n r c x y z h n..  0x004AA9FC for the actor n in the room r, with c of the balls and the ball at x y z of half h; how: 0x10 0x004AACA0 with
                  the first of them alone
  about l c x y z   0x004A8930 for the list l with c gathered before
  whole i         its shape, every byte
  bounds i f*6    its shape's box, written as it is
How: 0x20 the balls have no start, 0x40 no end.

Each group answers with the faces told, those gathered, a sum over the room for them, the touched from both ends, the last face and the
list looked at by where in the file they are, the mask, and whether there are enough. The visitor is code of the test's own.

Who is hit: the verbs of collision_hits.py. The faces near a place: those of collision_near.py. The walls near someone flat: collision_flat.py.

Each but 'link' answers with what it leads to: a shape's file and the bytes it reads, or every list with something in it, from both ends.

'mgr' and 'drop' compare the loader, the memory for the walls, the shapes' triangles and the corners; 'read' and 'load' the file's object
and its nodes; all by every byte written, with the heaps."""
import struct
import zlib

import arm_original
import block_compare
import collision_flat
import collision_hits
import collision_near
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
QUESTION, FISSURES = 0x007307DC, 0x00709C38
ASK = {'point': (0x0042E990, 5), 'whole': (0x004317D4, 7), 'part': (0x0043081C, 13), 'box': (0x0042EFB0, 11)}
TOLD, TOLD_ROOM = AT + 0x400000, 0x80000   # the faces a visitor is told of
VISITOR, VISITOR_TABLE, VISITOR_CODE = AT + 0x240, AT + 0x250, AT + 0x260
# r0: {its table, the next place in the list, how many are left, where to say that there are enough}; r1: the shape
VISIT = struct.pack('<11I', 0xE5902004, 0xE5913070, 0xE4823004, 0xE5802004,   # the shape's +0x70 put in the list
                    0xE5902008, 0xE2522001, 0xE5802008, 0x0590300C, 0x03A02001, 0x05C32000, 0xE12FFF1E)


def some(v):
    """Many numbers as how many there are and a sum over them."""
    out = '.'.join('%x' % i for i in v)
    return out if len(v) <= 40 else '%x#%x' % (len(v), zlib.crc32(out.encode()))


LINE_FACE, BOX_BETWEEN, LINE_MEETS_BOX = 0x00433ABC, 0x0068B2DC, 0x0049EE84
LISTENER, LISTENER_TABLE, LISTENER_CODE, ANSWER = AT + 0x2C0, AT + 0x2E0, AT + 0x3C0, 0x3C
# r0: {its table, the next place in the list, how many are left, where to write 1 then, its replies}; r1: the answer, of 0x3C bytes
ASKED = 0x00709D30   # the collider that is asked now: put where the answer's +0x2C is, which nobody sets
LISTEN = struct.pack('<23I', 0xE5902004, 0xE3A0303C, 0xE2533004, 0xE791C003, 0xE782C003, 0x1AFFFFFB, 0xE282203C, 0xE59F3034, 0xE5933000, 0xE5023010, 0xE5802004,
                     0xE5902008, 0xE2522001, 0xE5802008, 0x0590300C, 0x03A02001, 0x05C32000, 0xE5901010, 0xE1A020E1, 0xE5802010, 0xE2010001, 0xE12FFF1E, ASKED)
WATCHER, WATCHER_TABLE, WATCHER_CODE, WATCHED = AT + 0x440, AT + 0x450, AT + 0x460, AT + 0x480
# r0: {its table, the next place in the list}; r1: whose touched it; r2: by what
WATCH = struct.pack('<6I', 0xE5903004, 0xE591C000, 0xE483C004, 0xE4832004, 0xE5803004, 0xE12FFF1E)
WORLD_LINE, SQUARES, TO_LINE, OF_LINES, TURN_ROUND, LINE_CELLS = 0x004A8030, 0x004A97F8, 0x0042D8F4, 0x0042DA98, 0x004363B4, 0x007342FC
TOUCH, NEW_PLANE, COUNTS_ALL = 0x0042DD38, 0x004323A0, 0x00433018
MOVE_BALL, MOVE_BALL_IN_ROOM, NEW_BALL, BALL_FACES = 0x004A7620, 0x004A9F98, 0x00432F74, (0x0042E4CC, 0x00433D60)
BALL_SQUARES = (0x007AF404, 0x007342CC, 0x007AF3D4, 0x0073429C)
BALL_AT = AT + 0x800   # the question, its ends, its place, the push, the ball
PAIR = {6: 0x0042D218, 9: 0x0042D464, 8: 0x0042BD5C}
GATHER, FIT, NEAR_ALL, ABOUT, IN_ROOM, NEAR_IN_ROOM = 0x0042E7F4, 0x004ED9F4, 0x004A8564, 0x004A8930, 0x004AA9FC, 0x004AACA0


class CollisionOps:
    def __init__(self, orig):
        self.orig, self.file, self.loaded, self.colliders = orig, 0, set(), []
        self.hits, self.near, self.flat = collision_hits.HitOps(orig), collision_near.NearOps(orig), collision_flat.FlatOps(orig)
        self.faces, self.asked, self.events, self.end_goes, self.hooked = [], 0, None, 0, set()   # how many answers until the listener takes a way's end away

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
        """`line`(), with 1 for where the file's bytes are, the last face and list looked at and the end of those gathered: _leads and what asks read them."""
        o = self.orig
        shape = self._shape(i)
        was = [(shape + n, o.u32(shape + n)) for n in (0x5C, 0x70, 0x74, 0x488) if o.u32(shape + n)] if shape else []
        for at, _ in was:
            o.put(at, 1)
        o.bl = line()
        for at, v in was:
            o.put(at, v)

    def _shape_whole(self, i):
        o = self.orig
        c = self.colliders[i]
        pieces = [(self._shape(i), self._size(i))] if self._shape(i) else []
        if o.u32(c + 0x18) and o.o.read(o.u32(c + 0x18) + 0x54, 1)[0] == 6:   # the others' numbers are only read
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

    def _forget(self, shape, byte):
        """No face touched, looked at or gathered."""
        o = self.orig
        head = shape + 0x78
        node = o.u32(head + 4)
        while node != head:
            after = o.u32(node + 4)
            o.o.write(node, bytes(8))
            node = after
        o.o.write(head, struct.pack('<3I', head, head, 0))
        o.o.write(shape + 0x88, bytes([byte]) * 0x400)
        o.put(shape + 0x488, shape + 0x88 if byte else 0)
        o.o.write(shape + 0x70, bytes(8))

    def _ask(self, shape, way, how, w):
        o = self.orig
        u, write, read = o.u32, o.o.write, o.o.read
        at, each = ASK[way]
        write(shape + 0x4A0, bytes([how >> 1 & 1]))
        file, data = u(shape + 0x58), u(shape + 0x5C)
        nodes = u(file + 0xCC) if file else 0
        out = ''
        for g in range(0, len(w), each):
            v = [int(n, 16) for n in w[g:g + each]]
            if not how & 4:
                self._forget(shape, 0xEE)
            write(QUESTION + 8, struct.pack('<4I', *v[2:5], v[1]))
            o.put(QUESTION + 0x68, 0 if way in ('point', 'box') else v[0])
            write(QUESTION + 0x6E, bytes([how & 1, how >> 3 & 1]))
            write(VISITOR, struct.pack('<4I', VISITOR_TABLE, TOLD, how >> 8, QUESTION + 0x6F))
            write(AT + 0x40, struct.pack('<3I', *v[2:5]))
            before = bytes(read(QUESTION, 0x70))
            if way == 'point':
                o.call(at, [shape, AT + 0x40, v[0], VISITOR], budget=BUDGET)
            elif way == 'box':
                write(AT + 0x50, struct.pack('<6I', *v[5:]))
                o.call(at, [shape, AT + 0x50, AT + 0x5C, v[0], VISITOR], budget=BUDGET)
            else:
                o.call(at, [shape, u(data + 0xC) + v[5] & 0xFFFFFFFF, v[6], VISITOR] + v[7:], budget=BUDGET)
            after = bytes(read(QUESTION, 0x70))
            assert before[:0x68] + before[0x6C:0x6F] == after[:0x68] + after[0x6C:0x6F]
            faces = u(data + 8) if data else 0
            told = struct.unpack('<%dI' % ((u(VISITOR + 4) - TOLD) // 4), read(TOLD, u(VISITOR + 4) - TOLD))
            end = u(shape + 0x488)
            near = bytes(read(shape + 0x88, 0x400))
            gathered = struct.unpack_from('<%dH' % ((end - shape - 0x88) // 2), near) if shape + 0x88 <= end <= shape + 0x488 else ()
            touched = []
            for step in (4, 0):
                node, way_there = u(shape + 0x78 + step), []
                while node != shape + 0x78:
                    way_there.append((node - nodes) // 8)
                    node = u(node + step)
                touched.append(some(way_there))
            where = ['%x' % (u(shape + n) - data) if u(shape + n) else '-' for n in (0x70, 0x74)]
            out += ' %s;%s;%x;%x[%s|%s];%s;%s;%x,%x' % (some([(f - faces) // 16 for f in told]), some(gathered), zlib.crc32(near), u(shape + 0x80), *touched, *where,
                                                    u(QUESTION + 0x68), after[0x6F])
        write(shape + 0x4A0, b'\0')
        return out

    def _ball(self, i, how, w):
        from unicorn import arm_const
        o = self.orig
        u, write, read, put = o.u32, o.o.write, o.o.read, o.put
        shape = self._shape(i)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        push, query, ends = AT + 0x340, AT + 0x360, AT + 0x3A0
        write(push, bytes(0x18))
        out = ''
        for g in range(0, len(w), 13):
            v = [int(n, 16) for n in w[g:g + 13]]
            if not how & 0x10:
                write(push, bytes(0x18))
            flag = u(self.colliders[i] + 0x14) + 0xA8 if how & 0x20 else ends + 0x18
            write(LISTENER, struct.pack('<5I', LISTENER_TABLE, TOLD, how >> 8, flag, v[1]))
            write(ends, struct.pack('<6I', *v[2:8]))
            write(query, bytes(0x3C))
            write(query + 4, struct.pack('<I', LISTENER if how & 2 else 0))
            write(query + 0x14, struct.pack('<I', v[0]))
            write(query + 0x1C, struct.pack('<3I', ends + 12, ends, v[8]))
            write(query + 0x28, bytes([how >> 2 & 1, how >> 3 & 1]))
            write(query + 0x2C, struct.pack('<4I', *v[9:]))
            put(shape + 0x70, 0)
            for register in (arm_const.UC_ARM_REG_S17, arm_const.UC_ARM_REG_S20):
                o.o.uc.reg_write(register, 0)
            met = o.call(u(u(shape) + 0x14), [shape, push if how & 1 else 0, query], budget=BUDGET)
            q, face = QUESTION, u(shape + 0x70)
            flags = read(q + 0x6C, 4)
            out += ' %x;%s;%s;%s,%s,%s,%s,%s,%s,%s,%x,%x%x%x;%s' % (
                met, words(push, 6), self._told(words), words(q + 8, 3), words(q + 0x14, 1), words(q + 0x54, 3), words(q + 0x48, 3), words(q + 0x38, 1), words(q + 0x60, 1),
                words(q + 0x64, 1), u(q + 0x68), flags[0], flags[1], flags[3], '%x' % (face - u(shape + 0x5C)) if face else '-')
        return out

    def _line(self, i, how, w):
        o = self.orig
        u, write, read, put = o.u32, o.o.write, o.o.read, o.put
        shape, m = self._shape(i), u(MGR)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        push, query, ends = AT + 0x340, AT + 0x360, AT + 0x3A0
        write(push, bytes(0x18))
        out = ''
        for g in range(0, len(w), 8):
            v = [int(n, 16) for n in w[g:g + 8]]
            if not how & 0x10:
                write(push, bytes(0x18))
            if m:
                write(m + 0xBF4C, bytes([how >> 3 & 1]))
            flag = u(self.colliders[i] + 0x14) + 0xA8 if how & 0x20 else m + 0xBF4C
            write(LISTENER, struct.pack('<5I', LISTENER_TABLE, TOLD, how >> 8, flag, v[1]))
            write(ends, struct.pack('<6I', *v[2:]))
            write(query, bytes(0x2C))
            write(query + 4, struct.pack('<I', LISTENER if how & 2 else 0))
            write(query + 0x14, struct.pack('<I', v[0]))
            write(query + 0x1C, struct.pack('<2I', ends + 12, ends))
            write(query + 0x28, bytes([how >> 2 & 1]))
            put(shape + 0x70, 0)
            met = o.call(u(u(shape) + 0x18), [shape, push if how & 1 else 0, query], budget=BUDGET)
            told = self._told(words)
            q, face = QUESTION, u(shape + 0x70)
            flags = read(q + 0x6C, 4)
            out += ' %x;%s;%s;%s,%s,%s,%s,%s,%x,%x%x%x;%s' % (met, words(push, 6), told, words(q + 0x18, 3), words(q + 0x24, 3), words(q + 0x48, 3), words(q + 0x38, 1),
                                                              words(q + 0x60, 1), u(q + 0x68), flags[0], flags[1], flags[3], '%x' % (face - u(shape + 0x5C)) if face else '-')
        if m:
            write(m + 0xBF4C, b'\0')
        return out

    def _balls(self, how, number, w):
        """The balls of the groups of numbers in `w`, one after the other."""
        write, out = self.orig.o.write, AT + 0x1000
        for k in range(len(w) // 13):
            v = [int(n, 16) for n in w[13 * k:13 * k + 13]]
            query, ends = out + 0x3C * k, AT + 0x1200 + 0x18 * k
            write(ends, struct.pack('<6I', *v[2:8]))
            write(query, bytes(0x3C))
            write(query + 0xC, struct.pack('<I', number))
            write(query + 0x14, struct.pack('<I', v[0]))
            write(query + 0x1C, struct.pack('<3I', 0 if how & 0x40 else ends + 12, 0 if how & 0x20 else ends, v[8]))
            write(query + 0x28, bytes([how >> 2 & 1, how >> 3 & 1]))
            write(query + 0x2C, struct.pack('<4I', *v[9:]))
        return out

    def _near_end(self, shape):
        end = self.orig.u32(shape + 0x488)
        return '%x' % (((end - shape - 0x88) & 0xFFFFFFFF) // 2) if end else '-'

    def _asked_after(self, shape):
        """What the gathering leaves of the question."""
        o = self.orig
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
        face = o.u32(shape + 0x70)
        flags = o.o.read(QUESTION + 0x6C, 4)
        return '%s,%s,%s,%x,%x%x%x%x,%s' % (self._near_end(shape), words(QUESTION + 8, 3), words(QUESTION + 0x14, 1), o.u32(QUESTION + 0x68), flags[0], flags[1],
                                            flags[2], flags[3], '%x' % (face - o.u32(shape + 0x5C)) if face else '-')

    def _gather_op(self, verb, w):
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        if verb == 'gather':
            shape = self._shape(x(0))
            queries = self._balls(x(1), 0, w[3:])
            put(shape + 0x70, 0)
            write(QUESTION + 0x6C, bytes(4))
            met = o.call(GATHER, [shape, queries, x(2), 0], budget=BUDGET)
            out = '%x,%s' % (met, self._asked_after(shape))
            self._shape_whole(x(0))
            return out, [], False
        if verb == 'fit':
            shape, c = self._shape(x(0)), self.colliders[x(0)]
            if not shape:
                self.orig.call(FIT, [c, self._balls(x(1), 0, w[7:]), x(6), AT + 0x1400, 0], budget=BUDGET)
                return '-', [], False
            queries = self._balls(x(1), 0, w[7:])
            write(AT + 0x1400, bytes(0x5C))
            write(AT + 0x1404, struct.pack('<3I', x(2), x(3), x(4)))
            put(AT + 0x1458, x(5))
            put(shape + 0x70, 0)
            write(QUESTION + 0x6C, bytes(4))
            o.call(FIT, [c, queries, x(6), AT + 0x1400, 0], budget=BUDGET)
            out = self._asked_after(shape)
            self._shape_whole(x(0))
            return out, [], False
        if verb in ('around', 'inroom'):
            inside = verb == 'inroom'
            queries = self._balls(x(0), x(2), w[9 if inside else 3:])
            write(QUESTION + 0x6C, bytes(4))
            if inside:
                write(queries + 0x10, struct.pack('<H', x(3)))   # the first's alone counts
                write(AT + 0x1400, bytes(0x5C))
                write(AT + 0x1404, struct.pack('<3I', x(5), x(6), x(7)))
                put(AT + 0x1458, x(8))
            if inside and not x(0) & 0x10:
                o.call(IN_ROOM, [u(MGR), queries, x(4), AT + 0x1400, x(1), 0], budget=BUDGET)
            else:
                o.call(NEAR_IN_ROOM if inside else NEAR_ALL, [u(MGR), queries, x(1), 0], budget=BUDGET)
            ends = ','.join(self._near_end(self._shape(i)) for i in range(len(self.colliders)) if self._shape(i))
            flags = o.o.read(QUESTION + 0x6C, 4)
            return '%s;%s;%x%x%x%x' % (ends, self._name(u(ASKED)), flags[0], flags[1], flags[2], flags[3]), [], False
        if verb == 'about':
            m = u(MGR)
            write(AT + 0x40, struct.pack('<3I', x(2), x(3), x(4)))
            write(AT + 0x60, struct.pack('<3I', x(1), 9, AT + 0x600))
            o.call(ABOUT, [m, AT + 0x40, AT + 0x60, x(0)])
            n = u(AT + 0x60)
            return '%x' % n + ''.join('.%x' % ((u(AT + 0x600 + 4 * i) - m - 0x11C) // 12) for i in range(x(1), n)), [], False
        if verb == 'bounds':
            write(self._shape(x(0)) + 0x34, struct.pack('<6I', *(x(k) for k in range(1, 7))))
            return '-', [], False
        if verb == 'whole':
            self._shape_whole(x(0))
            return '-', [], False
        return None

    def _told(self, words, named=False):
        """What the listener was told."""
        u, read, out = self.orig.u32, self.orig.o.read, ''
        for at in range(TOLD, u(LISTENER + 4), ANSWER):
            kind, = struct.unpack('<H', read(at + 0x20, 2))
            out += '<%s,%s,%s,%x,%x,%x,%x,%x,%x%s>' % (words(at + 4, 3), words(at + 0x10, 3), words(at + 0x1C, 1), kind, u(at + 0x24), u(at + 0x28), u(at + 0x30), u(at + 0x34),
                                                       read(at + 0x38, 1)[0], ',' + self._name(u(at + 0x2C)) if named else '')
        return out

    def _name(self, c):
        return '%x' % self.colliders.index(c) if c in self.colliders else '-'

    def _met(self, only, how, layers, number, w):
        o = self.orig
        u, write, read = o.u32, o.o.write, o.o.read
        m = u(MGR)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        push, query, ends, place = AT + 0x340, AT + 0x360, AT + 0x3A0, AT + 0x4C0
        out = ''
        for g in range(0, len(w), 8):
            v = [int(n, 16) for n in w[g:g + 8]]
            write(push, bytes(0x18))
            write(ends, struct.pack('<6I', *v[2:]))
            write(place, struct.pack('<3I', *v[5:]))
            write(LISTENER, struct.pack('<5I', LISTENER_TABLE, TOLD, how >> 8, LINE_CELLS if how & 0x80 else m + 0xBF4C, v[1]))
            write(WATCHER, struct.pack('<2I', WATCHER_TABLE, WATCHED))
            at = ends + 12 if how & 0x10 else place
            write(query, struct.pack('<9I', at if how & 1 else 0, LISTENER if how & 2 else 0, 0, number, 0xFFFF, v[0], 0, 0 if how & 0x40 else ends + 12, 0 if how & 0x20 else ends))
            write(query + 0x24, struct.pack('<IBB', 0, how >> 2 & 1, 1))
            if only and m:
                write(m + 0xBF4C, bytes([how >> 3 & 1]))
            if only:
                met = o.call(u(u(only) + 0xC), [only, push if how & 1 else 0, query], budget=BUDGET)
            else:
                met = o.call(WORLD_LINE, [m, query, layers], budget=BUDGET)
            watched = struct.unpack('<%dI' % ((u(WATCHER + 4) - WATCHED) // 4), read(WATCHED, u(WATCHER + 4) - WATCHED))
            told = self._told(words, True) + ''.join('(%x,%x)' % watched[i:i + 2] for i in range(0, len(watched), 2))
            out += ' %x;%s;%s;%s;%s;%x,%s' % (met, words(push, 6), words(place, 3), words(ends + 12, 3), told, read(m + 0xBF4C, 1)[0] if m else 0, self._name(u(ASKED)))
        return out

    def _ball_faces(self, uc, pc, size, user):
        """The slot +0x14 of a shape from a file: (itself, the push, the question)."""
        if self.events is None:
            return
        o = self.orig
        A, u, read = o.A, o.u32, o.o.read
        shape, push, q = (uc.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2))
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        room, = struct.unpack('<H', read(q + 0x10, 2))
        self.events.append('F%x:%s;%s,%s,%s,%s,%x,%x,%x,%s,%s' % ([self._shape(i) for i in range(len(self.colliders))].index(shape), words(push, 6) if push else '-', words(u(q + 0x1C), 3),
                                                                 words(u(q + 0x20), 3), words(q + 0x24, 1), words(q + 0x2C, 4), u(q + 0xC), u(q + 0x14), room, bytes(read(q + 0x28, 2)).hex(),
                                                                 self._name(u(ASKED))))
        how, *way = self.faces[self.asked % len(self.faces)]
        self.asked += 1
        if push and how & 2:
            box = struct.unpack('<6f', read(push, 24))
            f = struct.unpack('<3f', struct.pack('<3I', *way))
            o.o.write(push, struct.pack('<6f', *(min(a, b) for a, b in zip(box, f)), *(max(a, b) for a, b in zip(box[3:], f))))
        uc.reg_write(A.UC_ARM_REG_R0, how & 1)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _hook(self, *what):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        for at, hook, name in what:
            if at not in self.hooked:
                self.hooked.add(at)
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, hook, name, at, at))
                o.uc.ctl_flush_tb()

    def _told_now(self, uc, pc, size, name):
        if self.events is None:
            return
        self.events.append(name)
        if name == 'L' and self.end_goes:
            self.end_goes -= 1
            if not self.end_goes:
                self.orig.put(BALL_AT + 0x1C, 0)

    def _ball_op(self, verb, w):
        """What is asked of a ball on its way, or None for another verb."""
        o = self.orig
        u, write, read = o.u32, o.o.write, o.o.read
        x = lambda i: int(w[i], 16)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        if verb == 'faces':
            self.faces = [[int(n, 16) for n in w[i:i + 4]] for i in range(0, len(w), 4)]
            self.asked = 0
            o.until.update(BALL_FACES)
            self._hook(*((at, self._ball_faces, None) for at in BALL_FACES))
            return '-', [], False
        if verb not in ('strike', 'roll'):
            return None
        self._hook((LISTENER_CODE, self._told_now, 'L'), (WATCHER_CODE, self._told_now, 'W'))
        q, ends, place, push, ball = (BALL_AT + n for n in (0, 0x40, 0x60, 0x70, 0xA0))
        roll, m, out = verb == 'roll', u(MGR), ''
        how = x(0 if roll else 1)
        each = 12 if roll else 13
        for g in range(6 if roll else 2, len(w), each):
            v = [int(n, 16) for n in w[g:g + each]]
            if roll:
                flag = BALL_SQUARES[how >> 10 & 3] if how & 0x80 else m + 0xBF4C
                left, number, room = how >> 12, x(2), x(3)
                write(ends, struct.pack('<6I', *v[2:8]))
                radius, middle, length = v[8], v[9:12], 0x7FC00000
            else:
                flag, left, number, room = m + 0xBF4C, 0, 7, 0x1234
                write(ends, struct.pack('<6I', *v[5:8], *v[2:5]))
                radius, length, middle = v[8], v[9], v[10:13]
            write(LISTENER, struct.pack('<5I', LISTENER_TABLE, TOLD, left, flag, v[1]))
            write(WATCHER, struct.pack('<2I', WATCHER_TABLE, WATCHED))
            write(place, bytes(read(ends + 12, 12)))
            write(push, bytes(0x18))
            at = ends + 12 if how & 0x10 else place
            write(q, struct.pack('<4IH2xI', at if how & 1 else 0, LISTENER if how & 2 else 0, 0, number, room, v[0]) + struct.pack(
                '<3I', 0, 0 if how & 0x40 else ends + 12, 0 if how & 0x20 else ends) + struct.pack('<IBB2x4I', length, how >> 2 & 1, not how & 0x200, radius, *middle))
            self.events, self.end_goes = [], left if how & 0x100 else 0
            if how & 0x100:
                write(LISTENER + 8, bytes(4))
            if roll:
                met = o.call(MOVE_BALL_IN_ROOM if how & 8 else MOVE_BALL, [m, q, x(1)], [x(4), x(5)], budget=BUDGET)
            else:
                o.call(NEW_BALL, [ball])
                write(ball + 4, struct.pack('<9I', *v[2:5], *v[5:8], *v[5:8]))
                write(ball + 0x58, struct.pack('<I', radius))
                c = self.colliders[x(0)]
                met = o.call(u(u(c) + 8), [c, push if how & 1 else 0, q, ball], budget=BUDGET)
            watched = struct.unpack('<%dI' % ((u(WATCHER + 4) - WATCHED) // 4), read(WATCHED, u(WATCHER + 4) - WATCHED))
            out += ' %x;%s;%s;%s;%s;%s;%s;%s;%x,%s' % (met, words(place, 3), words(push, 6), words(ends, 6), words(q + 0x24, 1), self._told(words, True), ''.join(
                '(%x,%x)' % watched[i:i + 2] for i in range(0, len(watched), 2)), '/'.join(self.events), read(m + 0xBF4C, 1)[0] if m else 0, self._name(u(ASKED)))
            self.events = None
            if m:
                write(m + 0xBF4C, b'\0')
        return out, [], False

    def _plain_op(self, verb, w):
        """What is asked of plain shapes, or None for another verb."""
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
        if verb == 'plain':
            c = self.colliders[x(0)]
            shape = u(c + 0x18)
            if not shape or o.o.read(shape + 0x54, 2)[0] != x(1):
                put(AT + 0x4C, x(1))
                shape = o.course._in_heap(lambda: o.call(NEW_SHAPE, [AT + 0x4C]))
                put(c + 0x18, shape)
            write(shape + 0x28, struct.pack('<H', x(2)))
            put(shape + 0x2C, x(3))
            write(shape + 0x34, struct.pack('<6I', *(x(k) for k in range(5, 11))))
            write(shape + 4, struct.pack('<3I', *(x(k) for k in range(11, 14))))
            write(shape + 0x58, struct.pack('<%dI' % len(w[14:]), *(x(k) for k in range(14, len(w)))))
            if x(4) == 0:
                o.call(u(u(shape) + 0x10), [shape])
            return words(shape + 0x34, 6), [o.course.heap], False
        if verb == 'bare+':
            put(self.colliders[x(0)] + 0x18, 0)
            return '-', [], False
        if verb == 'as':
            c = self.colliders[x(0)]
            put(c + 0x20, x(1))
            write(c + 0x44, bytes([x(2)]))
            write(c + 0x24, struct.pack('<H', x(3)))
            put(c + 0x28, WATCHER if x(4) else 0)
            return '-', [], False
        if verb == 'meet':
            line = self._met(self.colliders[x(0)], x(1), 0, 7, w[2:])
            self._shape_whole(x(0))
            return line, [], False
        if verb == 'world':
            return self._met(0, x(0), x(1), x(2), w[3:]), [], False
        line = '-'
        if verb == 'pair':
            shape = u(self.colliders[x(0)] + 0x18)
            for g in range(2, len(w), 8):
                write(AT + 0x40, struct.pack('<6I', *(x(g + k) for k in range(6))))
                write(AT + 0x60, bytes(ANSWER))
                met = o.call(PAIR[o.o.read(shape + 0x54, 1)[0]], [shape, AT + 0x40, AT + 0x4C, AT + 0x60 if x(1) else 0], [x(g + 6), x(g + 7)])
                line += ' %x,%s,%s,%s' % (met, words(AT + 0x64, 3), words(AT + 0x70, 3), words(AT + 0x7C, 1))
            return line, [], False
        if verb in ('apart', 'lines'):
            each = 9 if verb == 'apart' else 12
            for g in range(1, len(w), each):
                write(AT + 0x40, struct.pack('<%dI' % each, *(x(g + k) for k in range(each))) + bytes(48 - 4 * each) + struct.pack('<5f', *[-5] * 5))
                one, two = AT + 0x74 if x(0) & 1 else 0, AT + 0x78 if x(0) & 2 else 0
                o.call(TO_LINE if verb == 'apart' else OF_LINES, [AT + 0x40, AT + 0x4C, AT + 0x58] + ([one, two] if verb == 'apart' else [AT + 0x64, one, two]))
                line += ' %x.%s' % (o.uc.reg_read(o.A.UC_ARM_REG_S0), words(AT + 0x74, 4))
            return line, [], False
        if verb == 'touch':
            a, b = (u(self.colliders[x(k)] + 0x18) for k in (0, 1))
            for g in range(3, len(w), 12):
                for shape, k in ((a, g), (b, g + 6)):
                    write(shape + 4, struct.pack('<6I', *(x(k + i) for i in range(6))))
                write(AT + 0x60, bytes(ANSWER))
                # The stack below a call, where 0x0042ADDC and 0x0042BB2C read the direction of a capsule of no length
                write(arm_original.STACK_TOP - 0x500, bytes(0x400))
                met = o.call(TOUCH, [a, b, AT + 0x60 if x(2) else 0])
                line += ' %x,%s,%s,%s' % (met, words(AT + 0x64, 3), words(AT + 0x70, 3), words(AT + 0x7C, 1))
            return line, [], False
        if verb == 'flat':
            write(AT + 0x40, struct.pack('<4I', *(x(k) for k in range(4))))
            write(AT + 0x60, bytes([0xA5]) * 0x68)
            o.call(NEW_PLANE, [AT + 0x60, AT + 0x40])
            at = AT + 0x60
            tail = [struct.unpack('<H', o.o.read(at + 0x28, 2))[0], u(at + 0x2C), o.o.read(at + 0x30, 1)[0], u(at + 0x4C), u(at + 0x50), struct.unpack('<H', o.o.read(at + 0x54, 2))[0]]
            return ','.join([words(at + k, 3) for k in (4, 0x10, 0x1C, 0x34, 0x40, 0x58)] + [words(at + 0x64, 1)] + ['%x' % v for v in tail]), [], False
        if verb == 'counts':
            return '%x' % o.call(COUNTS_ALL, [0, 0]), [], False
        if verb == 'round':
            write(AT + 0x40, bytes(4) + struct.pack('<7I', *(x(k) for k in range(7))))
            o.call(TURN_ROUND, [AT + 0x40])
            return '%s,%s,%s' % (words(AT + 0x44, 3), words(AT + 0x50, 3), words(AT + 0x5C, 1)), [], False
        if verb == 'squares':
            m = u(MGR)
            for g in range(2, len(w), 6):
                write(AT + 0x40, struct.pack('<6I', *(x(g + k) for k in range(6))))
                write(AT + 0x60, struct.pack('<3I', x(1), 100, AT + 0x600))
                o.call(SQUARES, [m, AT + 0x40, AT + 0x4C, AT + 0x60, x(0)])
                n = u(AT + 0x60)
                line += ' %x' % n + ''.join('.%x' % ((u(AT + 0x600 + 4 * i) - m - 0x11C) // 12) for i in range(x(1), n))
            return line, [], False
        return None

    def _world_op(self, verb, w):
        for others in (self.hits, self.near, self.flat):
            answer = others.op(verb, w, self.colliders)
            if answer is not None:
                return answer, [], False
        plain = self._gather_op(verb, w) or self._ball_op(verb, w) or self._plain_op(verb, w)
        if plain:
            return plain
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        if verb == 'fissures':
            write(FISSURES, bytes([x(0)]))
            return '-', [], False
        if verb == 'ask':
            i, how = x(1), x(2)
            line = self._ask(self._shape(i), w[0], how, w[3:])
            if not how & 4:
                self._forget(self._shape(i), 0)
                self._shape_whole(i)
            return line, [], False
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
        if verb == 'between':
            o.call(BOX_BETWEEN, [AT + 0x40], [x(i) for i in range(6)])
            return words(AT + 0x40, 6), [], False
        if verb == 'through':
            line = '-'
            for g in range(1, len(w), 12):
                write(AT + 0x40, struct.pack('<12I', *(x(g + k) for k in range(12))) + struct.pack('<2f', -5, -5))
                met = o.call(LINE_MEETS_BOX, [AT + 0x40, AT + 0x58, AT + 0x70 if x(0) & 1 else 0, AT + 0x74 if x(0) & 2 else 0])
                line += ' %x,%s' % (met, words(AT + 0x70, 2))
            return line, [], False
        c = self.colliders[x(0)] if w and verb not in ('still', 'moved', 'link') else 0
        if verb == 'push':
            line = self._ball(x(0), x(1), w[2:])
            self._shape_whole(x(0))
            return line, [], False
        if verb == 'was':
            write(u(c + 0x10) + 0x10, struct.pack('<3I', x(1), x(2), x(3)))
            return '-', [], False
        if verb == 'line':
            line = self._line(x(0), x(1), w[2:])
            self._shape_whole(x(0))
            return line, [], False
        if verb == 'kept':
            shape = u(c + 0x10)
            self._forget(shape, 0xEE)
            write(shape + 0x490, struct.pack('<4IB', *(x(k) for k in range(1, 6))))
            write(shape + 0x88, struct.pack('<%dH' % len(w[6:]), *(x(k) for k in range(6, len(w)))))
            put(shape + 0x488, shape + 0x88 + 2 * len(w[6:]))
            return '-', [], False
        if verb == 'face':
            shape = u(c + 0x10)
            data = u(shape + 0x5C)
            o.call(LINE_FACE, [AT + 0x40, data, u(data + 8) + 16 * x(1)])
            put(shape + 0x70, u(data + 8) + 16 * x(1))
            return '%x,%s,%s' % (u(AT + 0x48), words(AT + 0x4C, 3), words(AT + 0x58, 1)), [], False
        if verb == 'forget':
            self._forget(u(c + 0x10), 0)
            self._shape_whole(x(0))
            return '-', [], False
        if verb == 'gathered':
            shape = u(c + 0x10)
            self._forget(shape, 0xEE)
            write(shape + 0x88, struct.pack('<%dH' % x(1), *(x(2) + k & 0xFFFF for k in range(x(1)))))
            put(shape + 0x488, 0 if len(w) > 3 else shape + 0x88 + 2 * x(1))
            return '-', [], False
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
        elif verb == 'whose':
            write(u(c + 0x10) + 0x64, struct.pack('<H', x(1)))
            put(u(c + 0x10) + 0x68, x(2))
        elif verb == 'normals':
            write(u(c + 0x14) + 0x84, struct.pack('<9I', *(x(k) for k in range(1, 10))))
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
            o.map(AT, 0x3000)
            o.map(FILE_START, FILE_END - FILE_START)
            o.map(TOLD, TOLD_ROOM)
            write(VISITOR_TABLE, struct.pack('<I', VISITOR_CODE))
            write(VISITOR_CODE, VISIT)
            write(LISTENER_TABLE, struct.pack('<I', LISTENER_CODE))
            write(LISTENER_CODE, LISTEN)
            write(WATCHER_TABLE, struct.pack('<I', WATCHER_CODE))
            write(WATCHER_CODE, WATCH)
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
