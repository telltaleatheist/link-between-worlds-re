"""The faces near a place (src/game/collision/near_faces.cpp) on the original's side: verbs of collision_read.py's 'col'; tests/objects/collision_near.cpp
runs ours. Numbers and floats' bits are hex.

  nearby how l m g p*3 e d   0x004AAD4C on the lists `l` has bits for: the mask, whether those gathered are asked for, the place, the reach and the radius
  of i how m g p*3 e d     0x004A9178 on the collider i alone
  took i how m             0x0042E8C8 on its shape
                  how: 1 the question's own flags are set before, 2 a visitor wants no more before it begins; from 8 on: at the visitor's so manieth face
                  it says 0x10 that it wants no more, 0x20 that there is one square alone (0x00734498), 0x40 that it took one, 0x80 that the asking of
                  a line ends (the manager's +0xBF4C)
  take i n t      0x00434F68 on the face n of its shape's file, with 1 for t by its transform;  asks c n: 0x004A9B88 while the collider c ('-': none) is asked
                  and its shape's face is n ('-': none)
  infile i p*3      0x004342CC;  long i v: 0x00434418;  most i: 0x005706B0

The visitor is told of a face and asks 0x004A9B88 for it. The first three answer with every face told, in order: the collider that is asked, where in its
file the face is, and a sum over all that is said of it; then what is left of the question, the collider asked, and how many squares there are."""
import struct
import zlib

AT = 0x2E002C00   # in collision_read.py's memory
PLACE, OUT, VISITOR, TABLE, CODE = AT, AT + 0x20, AT + 0x90, AT + 0xA0, AT + 0xC0
ASKED, MGR, QUESTION, CELLS = 0x00709D30, 0x00709D28, 0x007307DC, 0x00734498
NEAR, OF, TOOK, TAKE, ASKS, INTO, LONG, MOST = 0x004AAD4C, 0x004A9178, 0x0042E8C8, 0x00434F68, 0x004A9B88, 0x004342CC, 0x00434418, 0x005706B0
VERBS = ('nearby', 'of', 'took', 'take', 'asks', 'infile', 'long', 'most')
# push {r4, lr}; ldr r1, =OUT; ldr ip, =ASKS; blx ip; nop; pop {r4, pc}
VISIT = struct.pack('<8I', 0xE92D4010, 0xE59F100C, 0xE59FC00C, 0xE12FFF3C, 0xE1A00000, 0xE8BD8010, OUT, ASKS)
BUDGET = 200_000_000


class NearOps:
    def __init__(self, orig):
        self.orig, self.told, self.how, self.left, self.hooked, self.colliders = orig, [], 0, 0, False, []

    def _words(self, at, n):
        return '.'.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _name(self, c):
        return '%x' % self.colliders.index(c) if c in self.colliders else '-'

    def _triangle(self, shape):
        u = self.orig.u32
        data = u(shape + 0x5C)
        return '%x.%x.%x.%s.%x' % (u(OUT) == data, u(OUT + 4) - data, u(OUT + 8), self._words(OUT + 0xC, 22), struct.unpack('<H', self.orig.o.read(OUT + 0x64, 2))[0])

    def _begun(self, uc, pc, size, user):
        self.orig.o.write(OUT, b'\xA5' * 0x68)

    def _visited(self, uc, pc, size, user):
        """After the visitor has asked for the face."""
        o = self.orig
        u, write = o.u32, o.o.write
        c = u(ASKED)
        shape = u(c + 0x10)
        assert uc.reg_read(o.A.UC_ARM_REG_R0) == 1
        self.told.append('%s:%x:%x' % (self._name(c), u(shape + 0x70) - u(shape + 0x5C), zlib.crc32(self._triangle(shape).encode())))
        self.left -= 1
        if self.left == 0:
            if self.how & 0x10:
                write(QUESTION + 0x6F, b'\1')
            if self.how & 0x20:
                o.put(CELLS, 1)
            if self.how & 0x40:
                write(QUESTION + 0x6D, b'\1')
            if self.how & 0x80:
                write(u(MGR) + 0xBF4C, b'\1')

    def _start(self, how):
        o = self.orig
        if not self.hooked:
            from unicorn import UC_HOOK_CODE
            self.hooked = True
            o.o.write(CODE, VISIT)
            o.put(TABLE, CODE)
            o.put(VISITOR, TABLE)
            for at, call in ((CODE, self._begun), (CODE + 0x10, self._visited)):
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, call, None, at, at))
            o.uc.ctl_flush_tb()
        self.told, self.how, self.left = [], how, how >> 8
        flag = how & 1
        o.put(QUESTION + 0x60, 0x40000000 if flag else 0)
        o.o.write(QUESTION + 0x6C, bytes([flag, flag, 0, how >> 1 & 1]))
        o.put(CELLS, 0)

    def _after(self):
        u, read = self.orig.u32, self.orig.o.read
        flags = read(QUESTION + 0x6C, 4)
        if u(MGR):
            self.orig.o.write(u(MGR) + 0xBF4C, b'\0')
        return '%s;%x%x%x%x,%x,%x;%s;%x' % (' '.join(self.told), *flags, u(QUESTION + 0x68), u(QUESTION + 0x60), self._name(u(ASKED)), u(CELLS))

    def op(self, verb, w, colliders):
        """Its answer, or None for a verb of another's."""
        if verb not in VERBS:
            return None
        o, self.colliders = self.orig, colliders
        u, write, put = o.u32, o.o.write, o.put
        x = lambda i: int(w[i], 16)
        if verb == 'nearby':
            self._start(x(0))
            write(PLACE, struct.pack('<3I', x(4), x(5), x(6)))
            o.call(NEAR, [u(MGR), PLACE, VISITOR, x(2), x(1), x(3)], [x(7), x(8)], budget=BUDGET)
            return self._after()
        if verb == 'asks':
            c = 0 if w[0] == '-' else colliders[x(0)]
            shape = u(c + 0x10) if c else 0
            if shape:
                put(shape + 0x70, 0 if w[1] == '-' else u(u(shape + 0x5C) + 8) + 16 * x(1))
            put(ASKED, c)
            write(OUT, b'\xA5' * 0x68)
            met = o.call(ASKS, [u(MGR), OUT])
            put(ASKED, 0)
            if not met:
                assert bytes(o.o.read(OUT, 0x68)) == b'\xA5' * 0x68
            return self._triangle(shape) if met else '-'
        c = colliders[x(0)]
        shape = u(c + 0x10)
        if verb == 'of':
            self._start(x(1))
            write(PLACE, struct.pack('<3I', x(4), x(5), x(6)))
            o.call(OF, [u(MGR), c, PLACE, VISITOR, x(2), x(3)], [x(7), x(8)], budget=BUDGET)
            return self._after()
        if verb == 'took':
            self._start(x(1))
            put(ASKED, c)
            answer = o.call(TOOK, [shape, VISITOR, x(2)], budget=BUDGET)
            out = self._after()
            put(ASKED, 0)
            return '%x;' % answer + out
        if verb == 'take':
            data = u(shape + 0x5C)
            write(OUT, b'\xA5' * 0x68)
            o.call(TAKE, [OUT, data, u(data + 8) + 16 * x(1), shape + 0x4A4 if x(2) else 0, shape + 4])
            return self._triangle(shape)
        if verb == 'infile':
            write(PLACE, struct.pack('<3I', x(1), x(2), x(3)))
            o.call(INTO, [shape, OUT, PLACE])
            return self._words(OUT, 3)
        if verb == 'long':
            o.call(LONG, [shape, OUT], [x(1)])
            return self._words(OUT, 1)
        o.call(MOST, [shape])   # 'most'
        return '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0)
