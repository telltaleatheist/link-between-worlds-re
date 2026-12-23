"""A model's animations played (docs/animations.md, "How the game plays one"), after startup_resload.py's 'minst': anim_ops.h
is our side. Every value is a hexadecimal word, a float its bits.

  'yanew p i...'     an animator (0x0016A2FC) with room for p plays, its table the last file's animations i... ('n'
                     none), set up for the last instance (0x0016A02C); the matrices of its model's joints numbered
  'yaask c f k (n from rate last share loop)...'   what its next step is to start: how many, the fade's frames and whether
                     what plays goes on meanwhile, then each play asked for
  'yaplay ...'       the same through 0x001696F8 at once
  'yastep [n]'       n steps (0x00169A80)
  'yawrite v'        the animations written into the model (0x00168E9C), v its last argument
  'yap l i off v'    a field of play i of the list l (0 those playing, 1 those fading out)
  'yaa off v'        the animator's +0x00, +0x88, +0x8C, +0xA4, or its slots (+0x94) taken away
  'yai off n'        the instance's states (+0x20) or skeleton (+0x24) taken away, the skeleton with no joints (n 1), or its weights (+0x34)
                     made n floats of 0
  'yaw i v...'       its joints' weights from the i-th float on
  'yapose j off v...'  words of joint j's pose
  'yatarget s t v'   slot s's target of track t
  'yaword a b'       the pointer at the last file's byte a made the one at its byte b
  'yabytes a hex'    the file's bytes from a on
  'yaslot k r f u p...'  a slot of this module's own: its key (its place in the file, 0 none), rounds, from, until and four parts
  'yacurve a f...'   the curve at the file's byte a read at each frame in turn (0x005670D8) with that slot: each value and
                     the slot after it

'yanew', 'yastep' and 'yawrite' answer with the animator, its plays and slots and (not 'yastep') the
model: its joints, weights, bits and materials' states. A write anywhere else fails."""
import struct

import arm_original

OPS = ('yabytes', 'yaslot', 'yacurve', 'yanew', 'yaask', 'yaplay', 'yastep', 'yawrite', 'yap', 'yaa', 'yai', 'yaw', 'yapose', 'yatarget', 'yaword')
STEP, WRITE, PLAY = 0x00169A80, 0x00168E9C, 0x001696F8
MAKE, SET, SET_UP, NEW, SET_HEAP = 0x0016A2FC, 0x0016A2A4, 0x0016A02C, 0x0010BAB4, 0x0010983C
READ = 0x005670D8
BUDGET = 40_000_000
AT, SIZE = 0x2F000000, 0x2000   # this module's own memory: the request 'yaplay' hands over, and the weights 'yai' makes
WEIGHTS = AT + 0x100
SLOT = AT + 0x80


class AnimOps:
    def __init__(self, orig):
        self.orig = orig
        self.animator = 0

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n))) if n else ''

    def _model(self, inst):
        o, w, u, b = self.orig, self._words, self.orig.u32, self.orig.u8
        out, sk = '', u(inst + 0x24)
        if sk:
            out += ''.join(w(u(sk + 0xC) + 0x40 * i, 16) + '|' for i in range(u(sk + 0x10)))
            out += ''.join(w(u(sk + 0x14) + 0x30 * i, 12) + '|' for i in range(u(sk + 0x18)))
        out += '/' + w(u(inst + 0x34), u(inst + 0x38)) + '/'
        out += ''.join('%x,' % b(u(inst + 0x28) + i) for i in range((u(inst + 0x2C) + 7) // 8)) + '%x/' % b(inst + 0x30)
        states = u(inst + 0x20)
        for i in range(u(states + 4) if states else 0):
            s = u(states) + 0x154 * i
            out += '%x,%x,' % (u(s) & 0xFFFF, b(s + 2)) + w(s + 0x24, 12) + ',' + w(s + 0xE8, 18) + ',' + w(s + 0x130, 3) + ',' + w(s + 0x13C, 6) + '|'
        return out

    def animator_line(self, a):
        """The animator as area_ops.h's animator() has it."""
        o, w = self.orig, self._words
        u, b, h = o.u32, o.u8, lambda *v: ','.join('%x' % x for x in v)
        out = h(u(a + 0xC), u(a + 0x18), u(a + 0x24)) + ',' + w(a + 0x88, 2)
        for at in (a + 0xC, a + 0x18):
            for i in range(min(u(at), u(at + 4)) if not u(at) >> 31 else 0):
                p = u(at + 8) + 0x28 * i
                out += '|' + w(p, 7) + ',' + h(b(p + 0x1C)) + ',' + w(p + 0x20, 1) + ',' + h(b(p + 0x24), b(p + 0x25), b(p + 0x26))
        slots = u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            out += '/%x' % b(s + 0x10)
            if b(s + 0x10):
                n = u(s + 4)
                out += ',%x:' % b(s + 0x11) + ''.join('%x,' % v for v in struct.unpack('<%dH' % n, o.o.read(u(s), 2 * n) if n else b''))
                out += ''.join(w(u(s + 8) + 0x20 * k, 4) + ',' for k in range(u(s + 0xC)))
        return out

    def _line(self, inst):
        u, a = self.orig.u32, self.animator
        out, slots = self.animator_line(a) + '&', u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            for k in range(u(s + 0xC) if self.orig.u8(s + 0x10) else 0):
                f = u(s + 8) + 0x20 * k
                if u(f) or u(f + 4):   # read since the clip started
                    out += self._words(f + 0x10, 4) + ','
        return out + '&' + (self._model(inst) if inst else '')

    def _places(self, inst):
        """What the two functions may write (place, bytes): all the answered line shows, and the stack."""
        u, a = self.orig.u32, self.animator
        out = [(arm_original.STACK_TOP - arm_original.STACK_SIZE, arm_original.STACK_SIZE), (a, 0xA8)]
        out += [(u(a + at + 8), 0x28 * u(a + at + 4)) for at in (0xC, 0x18)]
        slots = u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            out += [(s + 0x10, 2), (u(s), 2 * u(s + 4)), (u(s + 8), 0x20 * u(s + 0xC))]
        if inst:
            sk, states = u(inst + 0x24), u(inst + 0x20)
            out += [(u(sk + 0xC), 0x40 * u(sk + 0x10)), (u(sk + 0x14), 0x30 * u(sk + 0x18))] if sk else []
            out += [(u(inst + 0x34), 4 * u(inst + 0x38)), (u(inst + 0x28), (u(inst + 0x2C) + 7) // 8), (inst + 0x30, 1)]
            for i in range(u(states + 4) if states else 0):
                s = u(states) + 0x154 * i
                out += [(s, 3), (s + 0x24, 0x30), (s + 0xE8, 0x54), (s + 0x13C, 0x18)]
        return out

    def _call(self, fn, ints, inst):
        from unicorn import UC_HOOK_MEM_WRITE
        o, places, stray = self.orig, self._places(inst), set()

        def written(uc, access, at, size, value, user):
            if not any(p <= at and at + size <= p + n for p, n in places):
                stray.add((uc.reg_read(o.A.UC_ARM_REG_PC), at))
        hook = o.uc.hook_add(UC_HOOK_MEM_WRITE, written)
        try:
            got = o.call(fn, ints, budget=BUDGET)
        finally:
            o.uc.hook_del(hook)
        if stray:
            raise AssertionError('0x%08X writes what is not compared: %s' % (
                fn, ', '.join('%x at %x' % (at, pc) for pc, at in sorted(stray)[:8])))
        return got

    def _request(self, at, x):
        write, plays = self.orig.o.write, x[3:]
        write(at, struct.pack('<III', x[0], 3, at + 0xC) + struct.pack('<%dI' % len(plays), *plays))
        write(at + 0x54, struct.pack('<IB', x[1], x[2] & 0xFF))

    def _make(self, room, table):
        o, r = self.orig, self.orig.resload
        u, inst = o.u32, r.instance
        prev = o.call(SET_HEAP, [0, r.first_heap()])   # the heap in r1
        try:
            a = o.call(MAKE, [o.call(NEW, [0xA8]), len(table), 0, room])
            for i, t in enumerate(table):
                o.call(SET, [a, i, 0 if t == 'n' else u(u(r.last + 0xDC) + 4 * int(t, 16))])
            o.call(SET_UP, [a, 0xFFFFFFFF, 0xFFFFFFFF, inst], budget=BUDGET)
        finally:
            o.call(SET_HEAP, [0, prev])
        sk = u(inst + 0x24)
        for i in range(u(sk + 0x18) if sk else 0):
            o.o.write(u(sk + 0x14) + 0x30 * i, struct.pack('<12f', *[float(16 * i + k) for k in range(12)]))
        self.animator = a

    def _read(self, curve, frame):
        A, o = self.orig.A, self.orig
        o.call(READ, [curve, SLOT], (frame,), budget=BUDGET)
        return '%x:%s;' % (o.uc.reg_read(A.UC_ARM_REG_S0), self._words(SLOT, 8))

    def op(self, kind, words):
        o = self.orig
        inst, a = o.resload.instance, self.animator
        if kind == 'yanew':
            self._make(int(words[0], 16), words[1:])
            return self._line(inst)
        if kind == 'yabytes':
            o.o.write(o.resload.bch_file[0] + int(words[0], 16), bytes.fromhex(words[1]))
            return '-'
        x = [int(w, 16) for w in words]
        u, put, write = o.u32, o.put, o.o.write
        if kind == 'yaask':
            self._request(a + 0x24, x)
        elif kind == 'yaplay':
            o.map(AT, SIZE)
            self._request(AT, x)
            return '%x %s' % (o.call(PLAY, [a, AT]), self.animator_line(a))
        elif kind == 'yastep':
            for _ in range(max(x[0], 1) if x else 1):
                self._call(STEP, [a], 0)
            return self._line(0)
        elif kind == 'yawrite':
            self._call(WRITE, [a, inst, x[0]], inst)
            return self._line(inst)
        elif kind == 'yap':
            at = u(a + (0x20 if x[0] else 0x14)) + 0x28 * x[1] + x[2]
            write(at, struct.pack('<I', x[3])[:1 if x[2] >= 0x24 or x[2] == 0x1C else 4])
        elif kind == 'yaa':
            put(a + x[0], x[1])
        elif kind == 'yai':
            if x[0] == 0x24 and x[1]:
                put(u(inst + 0x24) + 0x10, 0)
            elif x[0] == 0x34:
                o.map(AT, SIZE)
                write(WEIGHTS, bytes(4 * x[1]))
                put(inst + 0x34, WEIGHTS if x[1] else 0)
                put(inst + 0x38, x[1])
            else:
                put(inst + x[0], 0)
        elif kind == 'yaw':
            write(u(inst + 0x34) + 4 * x[0], struct.pack('<%dI' % (len(x) - 1), *x[1:]))
        elif kind == 'yapose':
            write(u(u(inst + 0x24) + 0xC) + 0x40 * x[0] + x[1], struct.pack('<%dI' % (len(x) - 2), *x[2:]))
        elif kind == 'yaword':
            file = o.resload.bch_file[0]
            put(file + x[0], u(file + x[1]))
        elif kind == 'yaslot':
            o.map(AT, SIZE)
            write(SLOT, struct.pack('<8I', x[0] and o.resload.bch_file[0] + x[0], *x[1:]))
        elif kind == 'yacurve':
            return ''.join(self._read(o.resload.bch_file[0] + x[0], f) for f in x[1:])
        elif kind == 'yatarget':
            write(u(u(a + 0x94) + 0x14 * x[0]) + 2 * x[1], struct.pack('<H', x[2]))
        return '-'
