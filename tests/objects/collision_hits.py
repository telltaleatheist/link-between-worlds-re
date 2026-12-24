"""Who is hit (src/game/collision/target.cpp, collision_mgr.cpp) on the original's side: verbs of collision_read.py's 'col'; tests/objects/
collision_hits.cpp runs ours. Numbers and floats' bits are hex; colliders lend their plain shapes.

  target          a target made (0x004EE484), counted from 0
  aim i c n on l w k g p f z r x*3    its shape that of the collider c ('-': none), whose it is, whether it is on, whether it has someone told (l), what
                  it hits as (w), how hard (k), whom it may touch (g), its +0x30 (p), +0x38 (f), +0x3C (z), its room, and which way it hits
  came c x*3      where the collider c's plain shape was before
  into i l        0x004A8BFC: into the list l of its room;  every i l: 0x004A9948, of every room;  beside i l: its second node put in that list
  leave i         0x004A9120: out of both
  door            a target made as the one a door has;  unasks i v: 0x003249B4 on that door, its +0x474 v
  react k v*19    the reaction k: its group, then how it takes each of the eighteen kinds of hit;  reactof k a j: that of the actor a's profile, the j-th
  actor n k       the reaction k ('-': none) at the actor n's +0x3A0
  instead n j     the actor life_run.py made as the j-th takes the actor n's place in the table, and its number
  tube            0x004336CC: every byte of a cylinder as it is made
  meets i c       0x004EDEDC alone, the target's slot +0x18, with no answer wanted
  hit way mask how n c k r t  a shape that is tried: 'here' 0x004A8F40, 'rooms' 0x004A9640, 'along' 0x004A9BDC on the lists `mask` has bits for, 'one'
                  0x004EDD4C on the target `mask` alone; for the actor n, the shape of the collider c ('-': none), the reaction k ('-': none); r: the
                  replies of those told, its bits, the lowest first, round and round; t: at the so manieth who is told no more are asked (0: never).
                  how: 1 a place is to be moved, 2 the last listener, 4 the first, 8 its +0x20, 0x10 the stack is full of 0xA5

'hit' answers with whether, the place, for 'one' the push, the reaction the question has afterwards, whether the asking was ended, and all who were told, in
order: the listener ('a' the last, 'b' the first, a target by its number), and every field of what it is told, with what a pointer of it leads to. The others answer with
every list of targets that has something in it, from both ends, and the target."""
import struct

import arm_original
import stage_read

AT = 0x2E002000   # in collision_read.py's memory
QUERY, PLACE, PUSH, ASKERS, TABLE, CODE, REACTIONS, HEARD = AT, AT + 0x40, AT + 0x60, AT + 0x100, AT + 0x120, AT + 0x140, AT + 0x200, AT + 0x800
REACTION = 0x38
MGR, MAP, ACTORS = 0x00709D28, 0x0070C8E0, 0x00706E20
NEW, NEW_TARGET, INTO, EVERY, LEAVE, NEW_TUBE, FIND = 0x0010BAB4, 0x004EE484, 0x004A8BFC, 0x004A9948, 0x004A9120, 0x004336CC, 0x0052FBA0
WAYS = {'here': 0x004A8F40, 'rooms': 0x004A9640, 'along': 0x004A9BDC}
VERBS = ('target', 'aim', 'came', 'into', 'every', 'beside', 'leave', 'door', 'unasks', 'react', 'reactof', 'actor', 'instead', 'tube', 'meets', 'hit')
TARGET_SIZE = 0x64
BUDGET = 40_000_000


class HitOps:
    def __init__(self, orig):
        self.orig, self.targets, self.told, self.replies, self.left, self.hooked = orig, [], [], 0, 0, False

    def _words(self, at, n):
        return '.'.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _reaction(self, at):
        return '%x' % ((at - REACTIONS) // REACTION) if at else '-'

    def _hear(self, uc, pc, size, user):
        """The slot +0x00 of who listens: (itself, what it is told)."""
        o = self.orig
        A, u, read = o.A, o.u32, o.o.read
        who, a = uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)
        name = {ASKERS: 'a', ASKERS + 8: 'b'}.get(who) or '%x' % ((who - HEARD) // 8)
        kind, = struct.unpack('<H', read(a + 0x20, 2))
        hit = u(a + 0x2C)
        self.told.append('%s<%s;%s;%s;%x;%x;%x;%s;%x;%s;%x;%s>' % (
            name, self._words(a + 4, 3), self._words(a + 0x10, 3), self._words(a + 0x1C, 1), kind, u(a + 0x24), u(a + 0x28),
            bytes(read(hit, 0x18)).hex() if hit else '-', u(a + 0x30), self._reaction(u(a + 0x34)), read(a + 0x38, 1)[0], self._words(a + 0x3C, 3)))
        self.left -= 1
        if self.left == 0:
            o.o.write(u(MGR) + 0xBF4C, b'\1')
        uc.reg_write(A.UC_ARM_REG_R0, self.replies & 1)
        self.replies = self.replies >> 1 | (self.replies & 1) << 31

    def _start(self):
        o = self.orig
        if self.hooked:
            return
        from unicorn import UC_HOOK_CODE
        self.hooked = True
        o.put(TABLE, CODE)
        o.put(CODE, 0xE12FFF1E)
        o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._hear, None, CODE, CODE))
        o.uc.ctl_flush_tb()
        for at in (ASKERS, ASKERS + 8, *(HEARD + 8 * i for i in range(0x40))):
            o.put(at, TABLE)

    def _lists(self):
        o = self.orig
        u, m = o.u32, o.u32(MGR)
        stage = u(u(MAP) + 0x38) if u(MAP) else 0
        names = {t + at: '%x%s' % (i, mark) for i, t in enumerate(self.targets) for at, mark in ((0x40, ''), (0x50, '!'))}
        heads = [('e%x' % i, m + 0x10 + 12 * i) for i in range(15)] if m else []
        heads += [('r%x.%x' % (r, i), stage + stage_read.ROOMS + stage_read.ROOM_SIZE * r + 0x400 + 12 * i) for r in range(64 if stage else 0) for i in range(15)]
        out = []
        for name, head in heads:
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

    def _whole(self, i):
        """The target's own bytes, the pointers of it but as whether, and its shape's three places."""
        o = self.orig
        t, u = self.targets[i], o.u32
        shape = u(t + 0x10)
        at = [int(u(t + n) != 0) for n in (0x10, 0x1C, 0x4C, 0x5C)]
        return '%s;%x;%x;%s;%s;%s' % (at, u(t + 0x14), struct.unpack('<H', o.o.read(t + 0x18, 2))[0], bytes(o.o.read(t + 0x20, 0x20)).hex(), bytes(o.o.read(t + 0x60, 2)).hex(),
                                      self._words(shape + 4, 9) if shape else '-')

    def op(self, verb, w, colliders):
        """Its answer, or None for a verb of another's."""
        if verb not in VERBS:
            return None
        o = self.orig
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        plain = lambda i: 0 if w[i] == '-' else u(colliders[x(i)] + 0x18)
        self._start()
        if verb in ('target', 'door'):
            t = o.course._in_heap(lambda: o.call(NEW_TARGET, [o.call(NEW, [TARGET_SIZE])]))
            self.targets.append(t)
            return self._whole(len(self.targets) - 1)
        if verb == 'aim':
            t = self.targets[x(0)]
            put(t + 0x10, plain(1))
            put(t + 0x14, x(2))
            write(t + 0x61, bytes([x(3)]))
            put(t + 0x1C, HEARD + 8 * x(0) if x(4) else 0)
            write(t + 0x21, bytes([x(5), x(6)]))
            write(t + 0x24, struct.pack('<3I', x(12), x(13), x(14)))
            write(t + 0x30, struct.pack('<HH', x(8), x(7)))
            write(t + 0x38, struct.pack('<2I', x(9), x(10)))
            write(t + 0x18, struct.pack('<H', x(11)))
            return self._whole(x(0))
        if verb == 'came':
            write(plain(0) + 0x10, struct.pack('<3I', x(1), x(2), x(3)))
            return '-'
        if verb in ('into', 'every', 'beside', 'leave'):
            t, m = self.targets[x(0)], u(MGR)
            if verb == 'beside':
                head, node = m + 0x10 + 12 * x(1), t + 0x50
                last = u(head)
                write(node, struct.pack('<2I', last, head))
                put(t + 0x5C, head)
                put(last + 4, node)
                put(head, node)
                put(head + 8, u(head + 8) + 1)
            else:
                o.call({'into': INTO, 'every': EVERY, 'leave': LEAVE}[verb], [m, t] + ([x(1)] if verb != 'leave' else []))
            return self._lists() + ' ' + self._whole(x(0))
        if verb == 'unasks':
            t = self.targets[x(0)]
            kept = o.u8(t + 0x64)   # what is there is not the door's
            write(t + 0x64, bytes([x(1)]))
            o.call(0x003249B4, [t - 0x410])
            is_in = o.u8(t + 0x64)
            write(t + 0x64, bytes([kept]))
            return '%x ' % is_in + self._lists() + ' ' + self._whole(x(0))
        if verb == 'react':
            write(REACTIONS + REACTION * x(0), bytes(4) + struct.pack('<H', x(1)) + bytes(8) + struct.pack('<18H', *(x(2 + i) for i in range(18))) + bytes(6))
            return '-'
        if verb == 'reactof':
            write(REACTIONS + REACTION * x(0), bytes(o.o.read(u(stage_read.PROFILES + 4 * x(1)) + 0xE8 + REACTION * x(2), REACTION)))
            return bytes(o.o.read(REACTIONS + REACTION * x(0), REACTION)).hex()
        if verb == 'actor':
            put(o.call(FIND, [u(ACTORS) + 0x3DBBC, x(0)]) + 0x3A0, 0 if w[1] == '-' else REACTIONS + REACTION * x(1))
            return '-'
        if verb == 'instead':
            actor = o.life.made[x(1)]
            put(actor + 0x2CC, x(0))
            put(u(u(ACTORS) + 0x3DBC0) + 4 * (x(0) >> 22), actor)
            return '-'
        if verb == 'tube':
            write(QUERY, bytes([0xA5]) * 0x6C)
            o.call(NEW_TUBE, [QUERY])
            got = bytes(o.o.read(QUERY, 0x6C))
            assert got[0x58:0x64] == bytes([0xA5]) * 12 and got[:4] == struct.pack('<I', 0x006F0F20)
            half = lambda n: struct.unpack_from('<H', got, n)[0]
            return '%s;%x;%x;%x;%s;%s;%x;%s' % (self._words(QUERY + 4, 9), half(0x28), u(QUERY + 0x2C), got[0x30], self._words(QUERY + 0x34, 6), self._words(QUERY + 0x4C, 2), half(0x54),
                                               self._words(QUERY + 0x64, 2))
        if verb == 'meets':
            t = self.targets[x(0)]
            write(QUERY, bytes(0x1C) + struct.pack('<2I', plain(1), 0))
            return '%x' % o.call(u(u(t) + 0x18), [t, 0, QUERY])
        way, how, m = w[0], x(2), u(MGR)
        write(PLACE, struct.pack('<3f', 1.0, 2.0, 3.0))
        write(PUSH, bytes(0x18))
        reaction = 0 if w[5] == '-' else REACTIONS + REACTION * x(5)
        write(QUERY, struct.pack('<4IH2x4I', PLACE if how & 1 else 0, ASKERS if how & 2 else 0, ASKERS + 8 if how & 4 else 0, x(3), 0xFFFF, 0xFF, reaction, plain(4), how >> 3 & 1))
        self.told, self.replies, self.left = [], x(6), x(7)
        # What the functions leave unset of what they tell is on the stack below the call
        write(arm_original.STACK_TOP - 0x900, bytes([0xA5 if how & 0x10 else 0]) * 0x800)
        if way == 'one':
            t = self.targets[x(1)]
            met = o.call(u(u(t) + 0x10), [t, PUSH if how & 1 else 0, QUERY], budget=BUDGET)
        else:
            try:
                met = o.call(WAYS[way], [m, QUERY, x(1)], budget=BUDGET)
            except Exception as e:   # noqa: BLE001: a way that never ends, where ours stops
                if way != 'along' or 'budget' not in str(e):
                    raise
                return 'never ends'
        stop = o.o.read(m + 0xBF4C, 1)[0] if m else 0
        if m:
            write(m + 0xBF4C, b'\0')
        return '%x;%s;%s;%s;%x;%s' % (met, self._words(PLACE, 3), self._words(PUSH, 6), self._reaction(u(QUERY + 0x18)), stop, ' '.join(self.told))
