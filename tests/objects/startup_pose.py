"""A model instance and its joints placed (docs/poses.md), after startup_resload.py's 'minst': pose_ops.h is our side. Every value
is a hexadecimal word, a float its bits. What sets the scene (nothing compared):

  'jflag i n a o'    the flags of joints i up to n: kept where a has bits, then o's set
  'jscale i v*3', 'jown i v*12', 'jat i v*12', 'jall i v*3'   joint i's scale, own matrix, place, and scale so far (kind 2)
  'jparent i p', 'jkind k', 'jcount n'   joint i's parent, the skeleton's kind, how many joints it says it has
  'ji off v...'      words of the instance: +0x74, +0x80, +0xB0, +0xE0, +0x104, +0x134, +0x138 or +0x164
  'jskin v'          its +0x16B: whether it has joints
  'jcall k [i a]...' its +0x16C: nothing (0), or an object (1) that notes the joints it is told of, and for each joint i named
                     writes a place of its own and answers a
  'jlean l v*15'     the render singleton's lean: +0x2B80, then +0x2B68, +0x2B74 and +0x2B84
  'jnone k'          the instance's skeleton (0), its joints (1) or the render singleton (2) made null; no joints counted (3)

What calls the original (compared: all it can write; any other write fails the test):
  'jshare v*3 a b'   0x0051E8AC, 'jturn v*3 a b' 0x0051E5F8, asked for a direction and two shares
  'jplace r c'       0x00676BF4, or 0x00676F18 with the object of 'jcall' (c 1), on the instance's skeleton, from its +0x104 (r 1)
                     or from none
  'jpose'            0x004CEAF0
"""
import struct

import arm_original

OPS = ('jflag', 'jscale', 'jown', 'jat', 'jall', 'jparent', 'jkind', 'jcount', 'ji', 'jskin', 'jcall', 'jlean', 'jnone', 'jshare', 'jturn',
       'jplace', 'jpose')
SINGLETON = 0x0070B960
POSE, TURN, SHARE, PLACE, PLACE_CALL = 0x004CEAF0, 0x0051E5F8, 0x0051E8AC, 0x00676BF4, 0x00676F18
IDENTITY, GUARD = 0x007AF2A4, 0x007270F4   # 0x003E2134's matrix and the word that says it is made
AT, SIZE = 0x2A080000, 0x1000   # this module's own memory
STUB, VTABLE, CALL, FACING, OUT = AT, AT + 0x40, AT + 0x60, AT + 0x80, AT + 0xA0
NAN = 0x7FC00000


class PoseOps:
    def __init__(self, resload):
        self.resload = resload
        self.ready = False
        self.answers, self.told, self.past = {}, '', []

    def _set_up(self):
        from unicorn import UC_HOOK_CODE
        o = self.resload.orig
        o.map(AT, SIZE)
        o.put(STUB, 0xE12FFF1E)   # bx lr
        o.put(VTABLE, STUB)
        o.put(CALL, VTABLE)
        o.uc.hook_add(UC_HOOK_CODE, self._tell, None, STUB, STUB)
        self.ready = True

    def _tell(self, uc, pc, size, user):
        o = self.resload.orig
        A = o.A
        this, sk, joint = (uc.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2))
        if this != CALL or sk != o.u32(self.resload.instance + 0x24):
            raise AssertionError('the object at +0x16C is given %x, %x' % (this, sk))
        place = o.u32(sk + 0x14) + 0x30 * joint
        self.told += '%x:%x:%s,' % (joint, o.u32(o.u32(sk + 0xC) + 0x40 * joint), self._floats(place, 12))
        if joint in self.answers:
            o.o.write(place, struct.pack('<12f', *[joint + 1 + 0.25 * k for k in range(12)]))
        uc.reg_write(A.UC_ARM_REG_R0, self.answers.get(joint, 0))

    def _floats(self, at, n):
        words = struct.unpack('<%dI' % n, self.resload.orig.o.read(at, 4 * n))
        return ','.join('%x' % (NAN if v & 0x7FFFFFFF > 0x7F800000 else v) for v in words)

    def placed(self, inst):
        o, f = self.resload.orig, self._floats
        out = '%x;%s;%s;%s' % (o.u32(inst + 0x164), f(inst + 0xB0, 12), f(inst + 0xE0, 9), f(inst + 0x104, 12))
        sk = o.u32(inst + 0x24)
        if not sk or not o.u32(sk + 0xC) or not o.u32(sk + 0x14):
            return out
        for i in range(o.u32(sk + 0x10)):
            p = o.u32(sk + 0xC) + 0x40 * i
            out += '|%x:%s:%s:%s' % (o.u32(p), f(p + 4, 3), f(p + 0x10, 12), f(o.u32(sk + 0x14) + 0x30 * i, 12))
            if o.u32(sk + 0x20):
                out += ':' + f(o.u32(sk + 0x1C) + 12 * i, 3)
        return out

    def _call(self, fn, ints, floats=(), out=()):
        """A call whose every write must be in `out` (place, bytes) or on the stack."""
        from unicorn import UC_HOOK_MEM_WRITE
        o, stray = self.resload.orig, set()
        places = [(arm_original.STACK_TOP - arm_original.STACK_SIZE, arm_original.STACK_SIZE)] + list(out)

        def written(uc, access, at, size, value, user):
            if not any(p <= at and at + size <= p + n for p, n in places):
                stray.add((uc.reg_read(o.A.UC_ARM_REG_PC), at))
        hook = o.uc.hook_add(UC_HOOK_MEM_WRITE, written)
        try:
            o.call(fn, ints, floats)
        finally:
            o.uc.hook_del(hook)
        if stray:
            raise AssertionError('0x%08X writes what is not compared: %s' % (fn, ', '.join('%x at %x' % (a, pc) for pc, a in sorted(stray)[:8])))

    def places(self, inst):
        o = self.resload.orig
        sk = o.u32(inst + 0x24)
        out = [(inst + 0xB0, 0x84), (inst + 0x164, 4), (IDENTITY, 0x30), (GUARD, 4)] + self.past
        if sk:
            n = o.u32(sk + 0x10)
            out += [(o.u32(sk + 0xC) + 0x40 * i, 4) for i in range(n)]
            out += [(o.u32(sk + 0x14), 0x30 * n), (o.u32(sk + 0x1C), 12 * o.u32(sk + 0x20))]
        return out

    def op(self, kind, words):
        o = self.resload.orig
        if not self.ready:
            self._set_up()
        x = [int(w, 16) for w in words]
        inst = self.resload.instance
        sk, s = o.u32(inst + 0x24), o.u32(SINGLETON)
        write = lambda at, v: o.o.write(at, struct.pack('<%dI' % len(v), *v))
        pose = lambda i: o.u32(sk + 0xC) + 0x40 * i
        if kind == 'jflag':
            for i in range(x[0], x[1]):
                o.put(pose(i), o.u32(pose(i)) & x[2] | x[3])
        elif kind == 'jscale':
            write(pose(x[0]) + 4, x[1:])
        elif kind == 'jown':
            write(pose(x[0]) + 0x10, x[1:])
        elif kind == 'jat':
            write(o.u32(sk + 0x14) + 0x30 * x[0], x[1:])
        elif kind == 'jall':
            write(o.u32(sk + 0x1C) + 12 * x[0], x[1:])
        elif kind == 'jparent':
            o.o.write(o.u32(sk + 4) + 2 * x[0], struct.pack('<H', x[1]))
        elif kind == 'jkind':
            o.o.write(sk + 1, bytes([x[0]]))
        elif kind == 'jcount':
            o.put(sk + 8, x[0])
        elif kind == 'ji':
            write(inst + x[0], x[1:])
        elif kind == 'jskin':
            o.o.write(inst + 0x16B, bytes([x[0]]))
        elif kind == 'jcall':
            self.answers = dict(zip(x[1::2], x[2::2]))
            o.put(inst + 0x16C, CALL if x[0] else 0)
        elif kind == 'jlean':
            o.put(s + 0x2B80, x[0])
            for at, v in ((0x2B68, x[1:4]), (0x2B74, x[4:7]), (0x2B84, x[7:16])):
                write(s + at, v)
        elif kind == 'jnone':
            if x[0] == 3:   # the original changes the first one's flags all the same; ours stops
                self.past = [(pose(0), 4)]
                write(sk + 8, [0])
                write(sk + 0x10, [0])
            else:
                o.put((inst + 0x24, sk + 0xC, SINGLETON)[x[0]], 0)
        elif kind in ('jshare', 'jturn'):
            write(FACING, x[:3])
            if kind == 'jturn':
                self._call(TURN, [s, OUT, FACING], x[3:5], [(OUT, 36)])
                return self._floats(OUT, 9)
            self._call(SHARE, [s, FACING], x[3:5])
            write(OUT, [o.uc.reg_read(o.A.UC_ARM_REG_S0)])
            return self._floats(OUT, 1)
        else:
            if kind == 'jpose':
                self._call(POSE, [inst], out=self.places(inst))
            else:
                self._call(PLACE_CALL if x[1] else PLACE, [sk, inst + 0x104 if x[0] else 0, CALL if x[1] else 0], out=self.places(inst))
            told, self.told = self.told, ''
            return told + ';' + self.placed(inst)
        return '-'
