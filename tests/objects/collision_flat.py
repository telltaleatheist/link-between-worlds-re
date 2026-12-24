"""The walls near someone flat (src/game/player/flat_walls.cpp; the plain shapes near a place, near_faces.cpp) on the original's side: verbs of collision_read.py's
'col'; tests/objects/collision_flat.cpp runs ours. Numbers and floats' bits are hex.

  fwnew           what he touches (0x001FE6C8), anew, and the memory at 0x00709C78 emptied. The collision's manager is made before
  fwset at v..    words of it written from +at on; at 0x3BAE and 0x3DC3 a byte
  fwskip n..      the list at +0x3BB0 of these actors, or with '-' none
  fwon s i        +0x28 is the wall i of the set s; '-': none
  fwfill s n      n walls that say nothing put into the set s;  fwdry s: its free places are lost, though it isn't full
  fwface i n      0x001E98DC on the face n of the shape of the collider i;  fwplain i: 0x001E9E40 on its plain shape. With '-' as the last: no collider is asked
  fwshapes how l m p*3 r   0x004AAF44 on the lists `l` has bits for: the mask, the place, the radius. how: from 8 on: at the visitor's so manieth
                  shape it says that there is one square alone (0x00734634)
  fwahead c far (l f*3)..   0x001E9098: past a corner or not, how far, and what 0x00649E18 and 0x0064B4A0, both in the test's hands, say: a length and a direction
                  for each stretch
  fwput i f*18 p*3   0x004352FC with the transform of the collider i ('-': none): a corner, a direction, three sides, depth, height, a kind, and the place
  fwfresh i       0x0043627C on it
  fwbetween a*3 b*3   0x00115B68: the turn from a direction into another
  fwwalls         every free place too;  fwgone: no memory

Those that gather answer with the two sets, each wall with its place in the memory and a sum over all that is said of it, the first free places, the two lists, the
wall he is on, and the box they were looked for in."""
import struct
import zlib

import arm_original

AT = 0x2E004000
CONTACTS, OUT, PLACE, SKIP, VISITOR, TABLE, CODE = AT, AT + 0x4000, AT + 0x4080, AT + 0x4100, AT + 0x4200, AT + 0x4210, AT + 0x4220
SIZE = 0x3DC8
BETWEEN = 0x00115B68
ASKED, MGR, WALLS, CELLS, UP = 0x00709D30, 0x00709D28, 0x00709C78, 0x00734634, 0x007A923C
NEW, FACE, PLAIN, SHAPES, AHEAD, PUT, FRESH, WAYS = 0x001FE6C8, 0x001E98DC, 0x001E9E40, 0x004AAF44, 0x001E9098, 0x004352FC, 0x0043627C, (0x00649E18, 0x0064B4A0)
BYTES = (0x3BAE, 0x3DC3)
WRITTEN = ((0, 0x14), (0x18, 0x24), (0x28, 0x2C), (0x7C, 0xA4))   # what those who gather write of what he touches
BUDGET = 200_000_000


class FlatOps:
    def __init__(self, orig):
        self.orig, self.colliders, self.told, self.left, self.says, self.hooked = orig, [], [], 0, [], False

    def _words(self, at, n):
        return '.'.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _empty(self):
        """What every function that has the walls gathered does when it is done."""
        o = self.orig
        m = o.u32(WALLS)
        for at in (m, m + 0x14):
            for i in range(o.u32(at)):
                slot = o.u32(o.u32(at + 8) + 4 * i)
                o.put(slot, o.u32(at + 0xC))
                o.put(at + 0xC, slot)
            o.put(at, 0)
        o.put(m + 0x28, 0)

    def _name(self, wall):
        u, m = self.orig.u32, self.orig.u32(WALLS)
        for s in (0, 1):
            work = u(m + 0x14 * s + 0x10) if m else 0
            if work and work <= wall < work + 0x8000:
                assert (wall - work) % 0x80 == 0
                return '%x/%x' % (s, (wall - work) // 0x80)
        return '-' if wall == 0 else '?'

    def _wall(self, at):
        o = self.orig
        raw = struct.unpack('<32I', o.o.read(at, 0x80))
        file, face = raw[2:4]
        assert raw[27] >> 16 == 0
        said = [0, 0]
        for i, c in enumerate(self.colliders):
            shape = o.u32(c + 0x10)
            if file and shape and o.u32(shape + 0x5C) == file:
                said = [i + 1, face - file]
        corner = raw[5:8] if file else (0, 0, 0)   # of a plain shape the original leaves what the stack held
        text = '.'.join('%x' % v for v in (*raw[:2], *said, raw[4], *corner, *raw[8:28]))
        return '%s:%x:%x:%x:%x%x' % (self._name(at), raw[0], raw[4], zlib.crc32(text.encode()), raw[28] != 0, raw[29] != 0)

    def _walls(self, free=3):
        u, m = self.orig.u32, self.orig.u32(WALLS)
        if not m:
            return '-'
        out = []
        for at in (m, m + 0x14):
            slot, places = u(at + 0xC), []
            while slot and len(places) < free:
                places.append(self._name(slot))
                slot = u(slot)
            out.append(' '.join(self._wall(u(u(at + 8) + 4 * i)) for i in range(u(at))) + '|' + ' '.join(places))
        return '%s;%x' % (';'.join(out), u(m + 0x28))

    def _lists(self):
        u, out = self.orig.u32, []
        for at in (CONTACTS + 8, CONTACTS + 0x18):
            ways = []
            for step in (4, 0):
                node, way = u(at + step), []
                while node != at:
                    way.append(self._name(node - u(at + 0xC)))
                    node = u(node + step)
                ways.append(' '.join(way))
            assert ways[1].split() == ways[0].split()[::-1]
            out.append('%x %s' % (u(at + 8), ways[0]))
        return '|'.join(out)

    def _state(self):
        o = self.orig
        u, m = o.u32, o.u32(WALLS)
        now = bytes(o.o.read(CONTACTS, SIZE))
        kept = lambda b: b''.join(b[a:z] for a, z in zip([0] + [z for _, z in WRITTEN], [a for a, _ in WRITTEN] + [SIZE]))
        assert kept(now) == kept(self.was), 'something else of what he touches was written'
        sets = ''.join('-' if u(CONTACTS + 4 * k) == 0 else '%x' % ((u(CONTACTS + 4 * k) - m) // 0x14) for k in (0, 1))
        return ';'.join([sets, self._walls(), self._lists(), self._name(u(CONTACTS + 0x28)), self._words(CONTACTS + 0x7C, 10)])

    def _keep(self):
        self.was = bytes(self.orig.o.read(CONTACTS, SIZE))

    def _visited(self, uc, pc, size, user):
        o = self.orig
        A, u = o.A, o.u32
        c = u(ASKED)
        assert [uc.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2)] == [VISITOR, u(c + 0x18), c + 0x20]
        self.told.append('%x:%x' % (self.colliders.index(c), u(c + 0x20)))
        self.left -= 1
        if self.left == 0:
            o.put(CELLS, 1)

    def _gone(self, uc, pc, size, user):
        """0x00649E18 or 0x0064B4A0 is called."""
        o = self.orig
        A, u = o.A, o.u32
        contacts, way, asked = (uc.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2))
        assert contacts == CONTACTS and u(asked + 0x28) == UP and u(asked + 0x30) == CONTACTS + 8
        steps = u(way + 0x2C)
        assert u(steps + 8) == steps + 0xC and bytes(o.o.read(UP, 12)) == struct.pack('<3f', 0, 1, 0)
        self.told.append('%x:%s:%s:%s,%s,%s:%s' % (WAYS.index(pc), self._words(way, 11), self._words(steps, 2), self._name(u(asked)), self._words(asked + 4, 9), self._words(asked + 0x2C, 1),
                                                   self._lists()))
        o.put(steps, len(self.says) // 4)
        o.o.write(steps + 0xC, struct.pack('<%dI' % len(self.says), *self.says))
        uc.reg_write(A.UC_ARM_REG_R0, 3)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _start(self):
        """The test's own code, and nothing on the stack below a call, where 0x001E9E40 reads the direction of a capsule of no length."""
        o = self.orig
        if not self.hooked:
            from unicorn import UC_HOOK_CODE
            self.hooked = True
            o.map(AT, 0x5000)
            o.o.write(CODE, struct.pack('<I', 0xE12FFF1E))
            o.put(TABLE, CODE)
            o.put(VISITOR, TABLE)
            for at, call in ((CODE, self._visited), *((at, self._gone) for at in WAYS)):
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, call, None, at, at))
            o.uc.ctl_flush_tb()
        self.told, self.left = [], 0
        o.o.write(arm_original.STACK_TOP - 0x500, bytes(0x400))

    def op(self, verb, w, colliders):
        """Its answer, or None for a verb of another's."""
        if not verb.startswith('fw'):
            return None
        o, self.colliders = self.orig, colliders
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        if verb == 'fwnew':
            o.map(AT, 0x5000)
            write(CONTACTS, bytes(SIZE))
            o.call(NEW, [CONTACTS])
            if u(WALLS):
                self._empty()
            self._keep()
            return '-'
        if verb == 'fwset':
            write(CONTACTS + x(0), bytes([x(1)]) if x(0) in BYTES else struct.pack('<%dI' % (len(w) - 1), *(x(i) for i in range(1, len(w)))))
            self._keep()
            return '-'
        if verb == 'fwskip':
            if w[0] != '-':
                write(SKIP, struct.pack('<3I', len(w), len(w), SKIP + 0x10) + bytes(4) + struct.pack('<%dI' % len(w), *(x(i) for i in range(len(w)))))
            put(CONTACTS + 0x3BB0, 0 if w[0] == '-' else SKIP)
            self._keep()
            return '-'
        if verb == 'fwon':
            put(CONTACTS + 0x28, 0 if w[0] == '-' else u(u(u(WALLS) + 0x14 * x(0) + 8) + 4 * x(1)))
            return '-'
        if verb in ('fwfill', 'fwdry'):
            at = u(WALLS) + 0x14 * x(0)
            if verb == 'fwdry':
                put(at + 0xC, 0)
                return '-'
            for _ in range(x(1)):
                slot = u(at + 0xC)
                put(at + 0xC, u(slot))
                write(slot, bytes(0x20) + struct.pack('<f', 1) + bytes(0x48) + struct.pack('<I', 0x1F) + bytes(0x10))
                put(u(at + 8) + 4 * u(at), slot)
                put(at, u(at) + 1)
            return '-'
        if verb == 'fwwalls':
            return self._walls(0x100)
        if verb == 'fwgone':
            put(WALLS, 0)
            return '-'
        self._start()
        if verb in ('fwface', 'fwplain'):
            c = colliders[x(0)]
            m = u(WALLS)
            put(CONTACTS, m)
            put(CONTACTS + 4, m + 0x14)
            put(ASKED, 0 if w[-1] == '-' else c)
            if verb == 'fwface':
                shape = u(c + 0x10)
                put(shape + 0x70, u(u(shape + 0x5C) + 8) + 16 * x(1))
                o.call(FACE, [CONTACTS, shape], budget=BUDGET)
            else:
                o.call(PLAIN, [CONTACTS, u(c + 0x18), c + 0x20], budget=BUDGET)
            put(ASKED, 0)
            return self._state()
        if verb == 'fwshapes':
            self.left = x(0) >> 8
            write(PLACE, struct.pack('<3I', x(3), x(4), x(5)))
            put(CELLS, 0)
            o.call(SHAPES, [u(MGR), PLACE, VISITOR, x(2), x(1)], [x(6)], budget=BUDGET)
            return '%s;%x;%x' % (' '.join(self.told), u(CELLS), u(ASKED))
        if verb == 'fwahead':
            self.says = [x(i) for i in range(2, len(w))]
            write(OUT, b'\xA5' * 0x14)
            met = o.call(AHEAD, [CONTACTS, OUT, x(0)], [x(1)], budget=BUDGET)
            assert bytes(o.o.read(OUT + 12, 8)) == b'\xA5' * 8
            return '%x;%s;%s;%s' % (met, self._words(OUT, 3), ' '.join(self.told), self._state())
        if verb == 'fwput':
            v = [x(i) for i in range(1, 22)]
            write(OUT, b'\xA5' * 0x68)
            write(PLACE, struct.pack('<3I', *v[18:]) + bytes(4) + b'\xA5' * 0x1C + struct.pack('<16I', *v[:16]) + b'\xA5' * 4 + struct.pack('<2I', *v[16:18]))
            transform = 0 if w[0] == '-' else u(colliders[x(0)] + 0x14)
            o.call(PUT, [OUT, PLACE + 0x10, transform, PLACE])
            assert bytes(o.o.read(OUT, 0x1C)) == b'\xA5' * 0x1C and bytes(o.o.read(OUT + 0x66, 2)) == b'\xA5' * 2
            return '%s.%x' % (self._words(OUT + 0x1C, 18), struct.unpack('<H', o.o.read(OUT + 0x64, 2))[0])
        if verb == 'fwbetween':
            write(OUT, b'\xA5' * 0x14)
            write(PLACE, struct.pack('<6I', *(x(i) for i in range(6))))
            met = o.call(BETWEEN, [OUT, PLACE, PLACE + 12]) & 0xFF
            assert bytes(o.o.read(OUT + 16, 4)) == b'\xA5' * 4
            return '%s.%x' % (self._words(OUT, 4), met)
        assert verb == 'fwfresh', verb
        t = u(colliders[x(0)] + 0x14)
        o.call(FRESH, [t])
        return '%s.%x' % (self._words(t + 4, 41), o.o.read(t + 0xA8, 1)[0])
