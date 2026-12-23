"""A model's animations played (docs/animations.md, "How the game plays one"), after startup_resload.py's 'minst': anim_ops.h
is our side. Every value is a hexadecimal word, a float its bits.

  'yaon'             from now on the sixteen functions that read a curve's keys (h3d_curve.h), which have no port, are
                     answered: a made-up span for each curve, each call noted with its kind, slot and frame
  'yago k [f]'       what the ones that go on from the last span answer: 0 (k 0), the span the frame is in (1) or the
                     one after it (2); with f, every curve is flat, at a whole number from 0 to f - 1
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

'yanew', 'yastep' and 'yawrite' answer with the animator, its plays and slots, the calls noted and (not 'yastep') the
model: its joints, weights, bits and materials' states. A write anywhere else fails."""
import math
import struct

import arm_original

OPS = ('yaon', 'yago', 'yanew', 'yaask', 'yaplay', 'yastep', 'yawrite', 'yap', 'yaa', 'yai', 'yaw', 'yapose', 'yatarget', 'yaword')
STEP, WRITE, PLAY = 0x00169A80, 0x00168E9C, 0x001696F8
MAKE, SET, SET_UP, NEW, SET_HEAP = 0x0016A2FC, 0x0016A2A4, 0x0016A02C, 0x0010BAB4, 0x0010983C
FIND = (0x0067EF3C, 0x0067E914, 0x0067E1FC, 0x0067DCE0, 0x0067D700, 0x0067CFE0, 0x0067CBE0, 0x0067C5FC)
GO_ON = (0x0067A334, 0x0067A120, 0x00679EFC, 0x00679D10, 0x00679AEC, 0x006798D0, 0x006796F4, 0x006794E0)
BUDGET = 40_000_000
AT, SIZE = 0x2F000000, 0x2000   # this module's own memory: the request 'yaplay' hands over, and the weights 'yai' makes
WEIGHTS = AT + 0x100


class AnimOps:
    def __init__(self, orig):
        self.orig = orig
        self.animator, self.log, self.go, self.flat, self.on = 0, [], 0, 0, False

    def answer_curves(self):
        """The sixteen functions answered from now on."""
        from unicorn import UC_HOOK_CODE
        if self.on:
            return
        self.on = True
        for a in FIND + GO_ON:
            self.orig.until.add(a)   # answered below, not a stop
            self.orig.uc.hook_add(UC_HOOK_CODE, self._curve, None, a, a)

    def _curve(self, uc, pc, size, user):
        A, o = self.orig.A, self.orig
        curve, slot = uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)
        bits = uc.reg_read(A.UC_ARM_REG_S0)
        frame = struct.unpack('<f', struct.pack('<I', bits))[0]
        n = struct.unpack('<H', o.o.read(curve + 0xA, 2))[0]
        small = abs(frame) < 1e6
        start = float(math.floor(frame)) if small else frame
        got = 1
        if pc in FIND:
            kind = FIND.index(pc)
            self.log.append('F%x,%x,%x' % (kind, n, bits))
            self._span(slot, n, kind, start, 2.0, 1)
        else:
            kind = GO_ON.index(pc)
            self.log.append('G%x,%x,%x' % (kind, n, bits))
            if self.go:
                self._span(slot, n, kind, start + (1.0 if self.go == 2 else 0.0), 1.0, o.u32(slot + 4) + 1)
            else:
                got = 0
        for i in range(1, 8):   # what a real one may leave in the registers a call does not keep
            uc.reg_write(getattr(A, 'UC_ARM_REG_S%d' % i), 0x7F812345)
        uc.reg_write(A.UC_ARM_REG_R0, got)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _span(self, slot, n, kind, start, length, rounds):
        h = n * 7 + kind + (int(start) * 3 if abs(start) < 1e6 else 1) + 64
        part = [(math.fmod(h, 23) - 9) * 0.125, (math.fmod(h, 5) - 2) * 0.0625, (math.fmod(h, 7) - 3) * 0.03125,
                (math.fmod(h, 3) - 1) * 0.015625]
        if self.flat:
            part = [float(abs(h) % self.flat), 0.0, 0.0, 0.0]
        self.orig.o.write(slot, struct.pack('<II', n + 1, rounds & 0xFFFFFFFF) + struct.pack('<6f', start, start + length, *part))

    def take_log(self):
        out = ''.join(';' + e for e in self.log)
        self.log = []
        return out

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
                if u(f):
                    out += self._words(f + 0x10, 4) + ','
        return out + '&' + self.take_log() + '&' + (self._model(inst) if inst else '')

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

    def op(self, kind, words):
        o = self.orig
        inst, a = o.resload.instance, self.animator
        if kind == 'yanew':
            self._make(int(words[0], 16), words[1:])
            return self._line(inst)
        x = [int(w, 16) for w in words]
        u, put, write = o.u32, o.put, o.o.write
        if kind == 'yaon':
            self.answer_curves()
        elif kind == 'yago':
            self.go, self.flat = x[0], x[1] if len(x) > 1 else 0
        elif kind == 'yaask':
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
        elif kind == 'yatarget':
            write(u(u(a + 0x94) + 0x14 * x[0]) + 2 * x[1], struct.pack('<H', x[2]))
        return '-'
