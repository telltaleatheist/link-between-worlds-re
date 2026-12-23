"""The game's reads of a course file (0x001BAD4C, src/game/common/map_course.cpp) and of a course's message set
(0x004AE4E0, src/game/message/msg_mgr.cpp) on the original's side of startup_run.py, after main;
tests/objects/course_ops.cpp runs ours. The files are the player's, read through the resource root, unless an operation
gives made-up bytes for one. The kind's object is one of the test's own, cleared; everything is made in the test's heap,
its free bytes cleared too, so every byte of what a read makes is compared (what the original leaves unset reads 0).

  'jfile <path> <hex>'     from now on the RomFS file at <path> holds these bytes, on both sides ('none': no such file;
                           '-': an empty one)
  'jheap n'                a heap of n bytes in the first root heap (after 'run', in the task manager's first), in which the
                           next reads make things
  'jsave f [k hex]'        in the save data (startup_boot.py's 'bsave' makes it): the current slot's byte +0x1600 set to
                           f, and the entry k (0x40 bytes at +0x18 + 0x40 * k) to the bytes given; f 'none' takes the
                           current slot away
  'jroom 0|1'              no object at 0x00709DF8, or a cleared one of the test's
  'jnew'                   the kind's object cleared, then made (0x001BC1BC)
  'jmost n'                the kind's map of stages said to hold n nodes at most, whatever it holds
  'jread k n'              0x001BAD4C on the kind's object: the kind k, n stages. Then the object, its stages' nodes (an earlier read's too),
                           Maiamai counters, icons with their texts, clips, and the room at 0x00709DF8's +0x30
  'jflags k'               0x001BBF3C alone
  'jset name'              0x004AE4E0 on the message manager ('rmsg' makes it): its map at +0x4C, the nodes and the
                           message files' objects (the bytes written by the call, as 'rmsg' compares them)
  'jmap k n'               the message manager's map at +0x4C with no nodes (its tree kept when k is 1, dropped when 0)
                           and said to hold n at most; 'jmap x': the manager's Message.byaml taken away
  'jkey d r bool|float name'   0x00560EB0 or 0x00560F64 on startup_byaml.py's 'mbuf' bytes: the iterator whose file is
                           BUF + d and node BUF + r (hex, or 'n'): the answer and the word ('u': not written)

s16 to s18 (the stages' origin before any is read) are cleared first, as ours
starts from 0, and the bytes 0x001BB174 stores from registers it never set (+0x31 to +0x33 and +0x3B of the object at
0x00709DF8) are not compared (docs/fixes.md).
"""
import struct

import arm_original
import block_compare
import startup_byaml
import startup_romfs

MAP_WORDS = (0x4C, 0x60)   # the course's map in the message manager
OPS = ('jfile', 'jheap', 'jsave', 'jroom', 'jnew', 'jread', 'jflags', 'jset', 'jkey', 'jmost', 'jmap')
AT = arm_original.HEAP + 0x2A0000   # apart from the other modules' areas
KIND, ROOM, NAME, NAME_TEXT = AT, AT + 0x200, AT + 0x300, AT + 0x310
KIND_SIZE, ROOM_SIZE = 0x16C, 0x3C
MAKE_KIND, READ, FLAGS, READ_SET, KEY_BOOL, KEY_FLOAT = 0x001BC1BC, 0x001BAD4C, 0x001BBF3C, 0x004AE4E0, 0x00560EB0, 0x00560F64
SAVE, ROOM_PTR, MESSAGES = 0x00711DE8, 0x00709DF8, 0x0070D7D0
FRAMEWORK = 0x00714FA8
MAKE_HEAP, SET_HEAP = 0x0010B954, 0x0010983C
SAFE_STRING = 0x006F5988
STAGE_NODE, STAGE_NODE_VTABLE, TEXT_NODE = 0x6C, 0x006F4F98, 0x54
UNWRITTEN = 0xAAAAAAAA
BUDGET = 400_000_000


class Overlay:
    """The dump's files with some of them made up."""

    def __init__(self, base):
        self.base, self.made = base, {}

    @property
    def paths(self):   # the dump's own
        return self.base.paths

    def find(self, path):
        at = self.base.normalize(path)
        if at in self.made:
            return ('f', at, len(self.made[at])) if self.made[at] is not None else None
        return self.base.find(path)

    def read(self, entry, offset, n):
        if isinstance(entry[1], str):
            return self.made[entry[1]][offset:offset + n]
        return self.base.read(entry, offset, n)


class CourseOps:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size):
        self.orig, self.name, self.hm = orig, name, heap_mgr_ptr
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])
        self.heap = 0
        self.nodes = []   # each array of stage nodes the kind's object has had, and how many

    def _overlay(self):
        startup_romfs.romfs()
        if not isinstance(startup_romfs._romfs[0], Overlay):
            startup_romfs._romfs[0] = Overlay(startup_romfs._romfs[0])
        return startup_romfs._romfs[0]

    def _in_heap(self, call):
        o = self.orig
        mgr = o.u32(self.hm)
        prev = o.call(SET_HEAP, [mgr, self.heap])
        self.watch.clear()
        self.watch.start()
        try:
            return call()
        finally:
            self.watch.stop()
            if self.heap:
                o.call(SET_HEAP, [mgr, prev])

    def _whole(self, pieces):
        """The pieces' bytes, all marked: [(address, bytes)]."""
        return ' '.join('B%x:%s:%s' % (at, data.hex(), '1' * len(data)) for at, data in sorted(pieces))

    def course_pieces(self, KIND, arrays):
        """What the kind's object at KIND has made of its course: the arrays of stage nodes given, its counters, clips and icons."""
        o = self.orig
        u, read = o.u32, o.o.read
        pieces = []
        for nodes, most in arrays:
            data = bytearray(read(nodes, STAGE_NODE * most))
            for i in range(most):   # past a name's end: what an earlier, longer name left
                at = STAGE_NODE * i + 0x28
                end = data.find(b'\0', at, at + 0x41)
                data[end:at + 0x41] = bytes(at + 0x41 - end)
            pieces.append((nodes, bytes(data)))
        if u(KIND + 0x18):
            pieces.append((u(KIND + 0x18), read(u(KIND + 0x18), 4 * u(KIND + 0x14))))
        if u(KIND + 0x118):
            pieces.append((u(KIND + 0x118), read(u(KIND + 0x118), 4 * u(KIND + 0x114))))
        for at in (KIND + 0x104, KIND + 0x10C):
            count, icons = u(at), u(at + 4)
            if not icons:
                continue
            pieces.append((icons, read(icons, 0x38 * count)))
            for i in range(count):
                s = u(icons + 0x38 * i + 0x20)
                if s:
                    pieces += [(s, read(s, 0xC)), (u(s + 4), read(u(s + 4), u(s + 8)))]
        return pieces

    def _kind_line(self):
        o = self.orig
        u, read = o.u32, o.o.read
        if u(KIND + 0xF8) and u(KIND + 0xF8) not in [at for at, _ in self.nodes]:
            self.nodes.append((u(KIND + 0xF8), u(KIND + 0x100)))
        pieces = [(KIND, read(KIND, KIND_SIZE))] + self.course_pieces(KIND, self.nodes)
        if u(ROOM_PTR):
            data = bytearray(read(ROOM, ROOM_SIZE))
            data[0x31:0x34] = bytes(3)
            data[0x3B] = 0
            pieces.append((ROOM, bytes(data)))
        return self._whole(pieces)

    def _found(self, node):
        """The tree's names and values from a node down, for a map that has lost its nodes."""
        o = self.orig
        if not node:
            return ''
        key = o.cstr(o.u32(node + 0x14))
        return self._found(o.u32(node + 4)) + ';%s:%x' % (key, o.u32(node + 0x18)) + self._found(o.u32(node + 8))

    def _set_line(self, s):
        """What 'jset' compares: the map's words at +0x4C, then the map, its nodes and each message file's object by the
        bytes written."""
        o = self.orig
        u = o.u32
        nodes, most = u(s + 0x54), u(s + 0x5C)
        words = ','.join('%x' % u(s + 0x4C + 4 * i) for i in range(5))
        if not nodes:
            return words + self._found(u(s + 0x4C)), ''
        self.watch.written.update(range(s + 0x4C, s + 0x60))   # with no file put, its root and count stay as made
        pieces = [(s + 0x4C, 0x14), (nodes, TEXT_NODE * most)]
        seen, todo = set(), [u(s + 0x4C)]
        while todo:
            node = todo.pop()
            if not node or node in seen:
                continue
            seen.add(node)
            todo += [u(node + 4), u(node + 8)]
            t = u(node + 0x18)
            pieces.append((t, 0x10))
            pieces += o.render._lms_pieces(u(t + 8), 0x20)
        return words, block_compare.blocks_line(o.o, self.watch, pieces)

    def op(self, kind, rest):
        o = self.orig
        A = o.A
        w = rest.split()
        if kind == 'jfile':
            overlay = self._overlay()
            overlay.made['/' + w[0]] = None if w[1] == 'none' else b'' if w[1] == '-' else bytes.fromhex(w[1])
            return '-', [], False
        if kind == 'jheap':
            tm = o.u32(o.u32(FRAMEWORK) + 0x1C)
            heap = o.call(MAKE_HEAP, [int(w[0], 16), self.name, o.u32(tm + 0x74) if tm else o.root(), 1, 0])
            self.heap = heap
            if heap:
                block = o.u32(heap + 0x7C)   # the first free block: its header, then its bytes
                o.o.write(block + 0x10, bytes(o.u32(block + 8)))
            return '%x' % (o.u32(heap + 0x1C) if heap else 0), [heap] if heap else [], False
        if kind == 'jsave':
            s = o.u32(SAVE)
            if w[0] == 'none':
                o.put(s + 0x14, 0)
            else:
                o.o.write(o.u32(s + 0x14) + 0x1600, bytes([int(w[0], 16)]))
            if len(w) > 1:
                o.o.write(s + 0x18 + 0x40 * int(w[1], 16), bytes.fromhex(w[2]))
            return '-', [], False
        if kind == 'jroom':
            o.o.write(ROOM, bytes(ROOM_SIZE))
            o.put(ROOM_PTR, ROOM if w[0] == '1' else 0)
            return '-', [], False
        if kind == 'jnew':
            o.o.write(KIND, bytes(KIND_SIZE))
            o.call(MAKE_KIND, [KIND])
            self.nodes = []
            return '-', [], False
        if kind == 'jmap':
            s = o.u32(MESSAGES)
            if w[0] == 'x':
                o.put(s + 0x10, 0)
            else:
                if w[0] == '0':
                    o.put(s + 0x4C, 0)
                    o.put(s + 0x58, 0)
                o.o.write(s + 0x50, bytes(8))
                o.put(s + 0x5C, int(w[1], 16))
            return '-', [], False
        if kind == 'jmost':
            o.put(KIND + 0x100, int(w[0], 16))
            return '-', [], False
        if kind == 'jflags':
            o.call(FLAGS, [KIND, int(w[0], 16)])
            o.bl = self._kind_line()
            return '-', [], False
        if kind == 'jread':
            for r in (A.UC_ARM_REG_S16, A.UC_ARM_REG_S17, A.UC_ARM_REG_S18):
                o.uc.reg_write(r, 0)
            self._in_heap(lambda: o.call(READ, [KIND, int(w[0], 16), int(w[1], 16)], budget=BUDGET))
            o.bl = self._kind_line()
            return '-', [self.heap] if self.heap else [], False
        if kind == 'jset':
            s = o.u32(MESSAGES)
            o.o.write(NAME, struct.pack('<2I', SAFE_STRING, NAME_TEXT))
            o.o.write(NAME_TEXT, w[0].encode() + b'\0')
            had = o.u32(s + 0x54)
            self._in_heap(lambda: o.call(READ_SET, [s, NAME], budget=BUDGET))
            wrote = any(MAP_WORDS[0] <= a - s < MAP_WORDS[1] for a in self.watch.written)
            answer, o.bl = self._set_line(s)
            if had:   # it had its nodes: nothing to read, and its own words not written
                o.bl = ''
                answer += ',%d' % wrote
            return answer, [self.heap] if self.heap else [], False
        # 'jkey d r bool|float name'
        at = lambda x: 0 if x == 'n' else startup_byaml.BUF + int(x, 16)
        o.o.write(startup_byaml.IT, struct.pack('<2I', at(w[0]), at(w[1])))
        o.o.write(startup_byaml.OUT, struct.pack('<I', UNWRITTEN))
        o.o.write(startup_byaml.KEY, w[3].encode() + b'\0')
        got = o.call(KEY_BOOL if w[2] == 'bool' else KEY_FLOAT,
                     [startup_byaml.IT, startup_byaml.OUT, startup_byaml.KEY]) & 0xFF
        v = o.u32(startup_byaml.OUT)
        if w[2] == 'bool' and v != UNWRITTEN:
            v &= 0xFF   # one byte
        return '%x,%s' % (got, 'u' if v == UNWRITTEN else '%x' % v), [], False
