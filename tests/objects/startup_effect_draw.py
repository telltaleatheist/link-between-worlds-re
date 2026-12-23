"""The effects' drawing (docs/effects.md, "The drawing") on the original's side of startup_run.py, after the whole start, with
sets, emitters and pools of the test's own in the effect system's own slots; effect_draw_ops.h is our side. Every value is
hexadecimal. The three handlers' draws are tested elsewhere (test_effect_plain.py, test_effect_children.py,
test_effect_full.py), so both sides answer for them and note each call.

  'fxon'               from now on each handler's step, draw and child draw is answered on both sides: ';S<handler>,<emitter>',
                       ';D<handler>,<emitter>,<held>,<place>' and ';C...', in the order they come; the place is in words from where
                       the drawing began. A draw writes one to three words of its own. The original's is known by the code called,
                       so its letter is a, b or c for whose code runs, and must be the handler's own
  'fxset i g live n gen held b283'   set i: its whole group word, the emitters alive, how many places, its generation, +0x282, +0x283;
                       no neighbors, and no emitter in any place
  'fxlink g i...'      group g's list made of these sets
  'fxemit i k e h gen rate kind child'   place k of set i is emitter e (ff: none): its handler (0 none, 1 to 3), its +0x20, its rate's
                       +0x0C, its data's kind and +0x548; no particles. What is left of its slot, but for its record, is
                       filled with 0xA5 on both sides: the set-up leaves it as the heap's memory was
  'fxcount h a b c'    a handler's +0x08, +0x10 and +0x14
  'fxends e...'        the emitters whose step ends them (their handler cleared)
  'fxspent e i'        the step of emitter e leaves set i with none alive
  'fxstencil flush'    0x003CBA0C at the block's cursor, and the cursor moved past what it wrote
  'fxlack e w'         emitter e with no rate (0) or no data (1)
  'fxstate a'          each of the system's counters set to a
  'fxdraw i hidden'    0x003F8250; 'fxunlink i': 0x003F8470
  'fxcall h slot held' a handler's own slot, not answered: 8 the step, c the kind, 10 the draw, 14 the child draw; of emitter 0
  'fxkill e i'         emitter e, on its own in group 0's list, of the system's set i, faded out: its own step ends it
  'fxpool p used words at i d ...'   pool p: the sets in it with their depths, and its commands at word `at` of the first frame block
                       (or '-': none); an entry counted but not given is no set, at depth 0
  'fxfill seed'        every camera the drawing reads filled with words drawn from the seed
  'fxeye k d v...'     the camera and projection drawn with: 0 the first stereo set's left eye by the frustum (its six numbers), 1
                       its look-at camera and perspective, 2 its direct ones (the 16 numbers given); d: bit 0 the base to be made,
                       bit 1 the finished one
  'fxview k v...'      the first stereo set's look-at camera's view (0), its direct one's (1), its inverted view (2) or projection (3)
  'fxwrap size x y z ...'   the system's own function (its first word) for emitter 0, its data's +0x14 `size`, on a list of particles at
                       these places: where each is after, and how far the commands moved
  'fxfog a b c d e seed'   environment 0's fog
  'fxuse g v'          group g's flag
  'fxfrom'             places counted from the frame block's cursor as it is now, for a draw of the render task's
  'fxhold v'           0x0070A524
  'fxnone w'           made null: 0 the render singleton, 1 its first set, 2 the projection drawn with, 3 the camera, 4 the game UI, 5
                       the lights' environments, 6 the lights, 7 the engine singleton, 8 pool 3's entries
  'fxplay p left m22 a0 a1 hold none'   0x002E39E8: pool, eye, the engine's +0x22, the holder's +0xA0 and +0xA1, 0x0070A524, and 1 for no
                       holder
"""
import struct

OPS = ('fxon', 'fxset', 'fxlink', 'fxemit', 'fxcount', 'fxends', 'fxspent', 'fxstencil', 'fxlack', 'fxstate', 'fxdraw', 'fxunlink', 'fxcall', 'fxkill', 'fxpool', 'fxfill',
       'fxeye', 'fxfog', 'fxuse', 'fxfrom', 'fxhold', 'fxnone', 'fxplay', 'fxview', 'fxwrap')
HOLDER, ENGINE, RENDER, UI, LIGHTS, HOLD = 0x0070A518, 0x00712468, 0x0070B960, 0x0070B800, 0x0070BB18, 0x0070A524
MGR, CURSOR = 0x0079CAB8, 0x00715480   # the GPU memory's manager, and where its current block is written next
STEPS = {0x003F77B4: 'a', 0x003F5494: 'b', 0x003F4A48: 'c'}
DRAWS = {0x003F43DC: 'a', 0x003F5498: 'b', 0x003F4D34: 'c'}
CHILDREN = {0x003EB73C: 'ac', 0x003F5734: 'b'}
COUNTERS = (0x460, 0x464, 0x468, 0x46C, 0x470, 0x478, 0x47C, 0x480, 0x488, 0x48C, 0x4E0)
GROUPS = tuple(range(12)) + (63,)


def hx(*v):
    return ','.join('%x' % (x & 0xFFFFFFFF) for x in v)


def noise(seed, which, n):
    return [(seed * 0x01000193 + which * 0x00A511E9 + i * 0x9E3779B1) & 0xFFFFFFFF for i in range(n)]


class EffectDrawOps:
    def __init__(self, render):
        self.render = render
        self.log, self.ends, self.spent, self.origin, self.made = [], set(), {}, 0, set()

    # where things are
    def _system(self):
        return self.render.orig.u32(self.render.orig.u32(HOLDER) + 0x10)

    def _set(self, i):
        return self.render.orig.u32(self._system() + 0x14) + 0x288 * i

    def _emitter(self, i):
        return self.render.orig.u32(self._system() + 0x320) + 0x2B0 * i

    def _handler(self, h):
        return self.render.orig.u32(self._system() + 0x494 + 4 * (h - 1))

    def _spare(self, at):   # the second frame block's second half, for what the test makes
        return self.render.orig.u32(self.render.orig.u32(HOLDER) + 0x98) + 0x40000 + at

    def _data(self, e):
        return self._spare(0x600 * e)

    def _rate(self, e):
        return self._spare(0x10000 + 0x10 * e)

    def _name(self, at, base, size):
        return '-' if not at else '%x' % ((at - base) // size)

    def _stand_in(self, uc, pc, size, user):
        from unicorn import arm_const as A
        o = self.render.orig
        r = [uc.reg_read(getattr(A, 'UC_ARM_REG_R%d' % i)) for i in range(4)]
        handler = next(('abc'[h - 1] for h in (1, 2, 3) if self._handler(h) == r[0]), '?')
        kind, code = next((k, t[pc]) for k, t in (('S', STEPS), ('D', DRAWS), ('C', CHILDREN)) if pc in t)
        if handler not in code:
            handler = '?' + handler + code
        at = r[1] if kind == 'S' else r[2]
        e = (at - self._emitter(0)) // 0x2B0
        if kind == 'S':
            self.log.append('S%s,%x' % (handler, e))
            if e in self.ends:
                o.put(at + 0xD4, 0)
            if e in self.spent:
                o.put(self._set(self.spent[e]) + 4, 0)
        else:
            self.log.append('%s%s,%x,%x,%x' % (kind, handler, e, r[3], (r[1] - self.origin) // 4))
            n = e % 3 + 1
            o.o.write(r[1], struct.pack('<%dI' % n, *[(0xC0 if kind == 'C' else 0xD0) << 8 | e] * n))
            uc.reg_write(A.UC_ARM_REG_R0, r[1] + 4 * n)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _canon(self, b):
        return hx(*[0x7FC00000 if v & 0x7FFFFFFF > 0x7F800000 else v for v in struct.unpack('<3I', b)])

    def _state(self):
        """What a call was answered and what it left: the counters, each list's ends and each set's links."""
        u, s, base = self.render.orig.u32, self._system(), self._set(0)
        out, self.log = ''.join(';' + e for e in self.log), []
        name = lambda at: self._name(at, base, 0x288)
        out += '/' + hx(*[u(s + a) for a in COUNTERS]) + ',' + hx(u(s + 0x328), u(s + 0x474))
        out += '/' + ','.join(name(u(s + 0x120 + 4 * g)) + '.' + name(u(s + 0x220 + 4 * g)) for g in GROUPS)
        return out + '/' + ','.join(name(u(self._set(i) + 0x278)) + '.' + name(u(self._set(i) + 0x27C)) + '.' + hx(u(self._set(i) + 4))
                                    for i in sorted(self.made))

    def op(self, kind, words):
        o = self.render.orig
        put, u, write = o.put, o.u32, o.o.write
        x = [0xFFFFFFFF if w == '-' else int(w, 16) for w in words]
        if kind == 'fxon':
            from unicorn import UC_HOOK_CODE
            for a in (*STEPS, *DRAWS, *CHILDREN):
                o.until.add(a)
                o.uc.hook_add(UC_HOOK_CODE, self._stand_in, None, a, a)
        elif kind == 'fxset':
            s = self._set(x[0])
            self.made.add(x[0])   # the others' links are as the heap's memory was
            put(s + 0x198, x[1])
            for i, v in enumerate(x[2:5]):
                put(s + 4 + 4 * i, v)
            write(s + 0x282, bytes(x[5:7]))
            write(s + 0x278, bytes(8))
            write(s + 0x10, bytes(0x44))   # one place past the sixteen, which the original reads too
        elif kind == 'fxlink':
            sets, s = [self._set(i) for i in x[1:]], self._system()
            put(s + 0x120 + 4 * x[0], sets[0] if sets else 0)
            put(s + 0x220 + 4 * x[0], sets[-1] if sets else 0)
            for i, at in enumerate(sets):
                put(at + 0x278, sets[i + 1] if i + 1 < len(sets) else 0)
                put(at + 0x27C, sets[i - 1] if i else 0)
        elif kind == 'fxemit':
            s, e = self._set(x[0]) + 0x10 + 4 * x[1], x[2]
            put(s, 0 if e == 0xFF else self._emitter(e))
            if e != 0xFF:
                at = self._emitter(e)
                write(at, b'\xA5' * 0x23C)   # all but its record at +0x23C, which the set-up writes
                write(at + 0x29C, b'\xA5' * 0x14)
                put(at + 0xD4, self._handler(x[3]) if x[3] else 0)
                put(at + 0x20, x[4])
                put(at + 0x1C, self._rate(e))
                put(at + 0xD8, self._data(e))
                write(at + 0xC, bytes(8))   # as 0x001130F4 makes one: no particles, and lists with neither end
                write(at + 0xDC, bytes(16))
                write(self._rate(e), struct.pack('<4I', 0, 0, 0, x[5]))
                write(self._data(e), bytes(0x600))
                put(self._data(e), x[6])
                put(self._data(e) + 0x548, x[7])
        elif kind == 'fxcount':
            h = self._handler(x[0])
            for at, v in zip((8, 0x10, 0x14), x[1:]):
                put(h + at, v)
        elif kind == 'fxends':
            self.ends = set(x)
        elif kind == 'fxspent':
            self.spent = {x[0]: x[1]}
        elif kind == 'fxstencil':
            at = u(CURSOR)
            end = o.call(0x003CBA0C, [at, x[0]])
            put(CURSOR, end)
            return o.o.read(at, end - at + 0x20).hex()
        elif kind == 'fxlack':
            put(self._emitter(x[0]) + (0xD8 if x[1] else 0x1C), 0)
        elif kind == 'fxstate':
            for a in COUNTERS:
                put(self._system() + a, x[0])
        elif kind == 'fxdraw':
            self.origin = u(u(HOLDER) + 0x94)
            write(self.origin, b'\xCD' * 0x100)
            end = o.call(0x003F8250, [self._system(), self.origin, self._set(x[0]), x[1]])
            return '%x' % ((end - self.origin) // 4) + self._state() + '/' + o.o.read(self.origin, 0x100).hex()
        elif kind == 'fxunlink':
            return self._name(o.call(0x003F8470, [self._system(), self._set(x[0])]), self._set(0), 0x288) + self._state()
        elif kind == 'fxcall':
            h = self._handler(x[0])
            slot = u(u(h) + x[1])
            self.origin = u(u(HOLDER) + 0x94)
            if x[1] == 8:
                o.call(slot, [h, self._emitter(0)])
                return hx(u(self._emitter(0) + 0xD4) != 0, u(self._emitter(0) + 0x20)) + self._state()
            if x[1] == 0xC:
                return '%x' % o.call(slot, [h])
            return '%x' % ((o.call(slot, [h, self.origin, self._emitter(0), x[2]]) - self.origin) // 4)
        elif kind == 'fxkill':
            e, s, owner = self._emitter(x[0]), self._system(), self._set(x[1])
            write(owner + 4, struct.pack('<I', 1))
            write(owner + 0x280, b'\1')
            put(e + 0x18, owner)
            put(e + 0x14, 0)
            put(e + 0x90, 0)
            for at in (0xCC, 0xD0, 0xDC, 0xE0, 0x23C + 0x30):
                put(e + at, 0)
            put(s + 0x20, e)
            put(s + 0x328, 5)
            put(s + 0x474, 5)
        elif kind == 'fxpool':
            p = u(HOLDER) + 0xA4 + 0x14 * x[0]
            put(p, x[1])
            put(p + 0xC, 0 if words[3] == '-' else u(u(HOLDER) + 0x94) + 4 * x[3])
            put(p + 0x10, x[2])
            for i in range((len(x) - 4) // 2):
                write(u(p + 8) + 8 * i, struct.pack('<2I', self._set(x[4 + 2 * i]), x[5 + 2 * i]))
            for i in range((len(x) - 4) // 2, x[1] if x[1] < 0x20 else 0):
                write(u(p + 8) + 8 * i, bytes(8))
        elif kind == 'fxfill':
            first = u(u(RENDER) + 0x28D0)
            for i, (at, n) in enumerate(((first + 0x120, 12), (first + 0x6D0 + 4, 12), (first + 0x14, 12), (first + 0x194, 12), (u(UI) + 0x143C, 24),
                                         (u(UI) + 0x151C, 16), (u(UI) + 0x15BC, 24), (u(UI) + 0x161C, 32))):
                write(at, struct.pack('<%dI' % n, *noise(x[0], i, n)))
        elif kind == 'fxeye':
            r = u(RENDER)
            first = u(r + 0x28D0)
            projection = (r + 0x2A00, first + 0x68, first + 0x1F4)[x[0]]
            put(r + 0x28E8, first)
            put(r + 0x29F8, first + (0x6D0, 0x10, 0x190)[x[0]])
            put(r + 0x29FC, projection)
            put(first + 0x2C8, 3 if x[0] == 2 else 0)
            write(projection + 4, bytes([x[1] & 1, x[1] >> 1]))
            write(projection + 0x94, struct.pack('<%dI' % (len(x) - 2), *x[2:]))
        elif kind == 'fxview':
            write(u(u(RENDER) + 0x28D0) + (0x14, 0x194, 0x120, 0x150)[x[0]], struct.pack('<%dI' % (len(x) - 1), *x[1:]))
        elif kind == 'fxwrap':
            e, data, n = self._emitter(0), self._data(0), (len(x) - 1) // 3
            at = [self._spare(0x12000 + 0x158 * i) for i in range(n)] + [0]
            put(e + 0xD8, data)
            put(e + 0xDC, at[0])
            put(data + 0x14, x[0])
            for i in range(n):
                write(at[i], b'\xCD' * 0x158)
                write(at[i] + 0x2C, struct.pack('<3I', *x[1 + 3 * i:4 + 3 * i]))
                put(at[i] + 0x140, at[i + 1])
            call, to = self._spare(0x11F00), self._spare(0x11F80)
            write(call, struct.pack('<2I', e, to))
            end = o.call(u(self._system() + 0x4C0), [call])
            put(e + 0xDC, 0)
            return '%x' % ((end - to) // 4) + ''.join('/' + self._canon(o.o.read(p + 0x2C, 12)) for p in at[:n])
        elif kind == 'fxfog':
            write(u(u(LIGHTS) + 0x18), bytes(x[:5]) + b'\xEE\0\0' + struct.pack('<132I', *noise(x[5], 9, 132)))
        elif kind == 'fxuse':
            write(u(HOLDER) + 0x34 + 8 * x[0] + 4, bytes([x[1]]))
        elif kind == 'fxfrom':
            self.origin = u(CURSOR)
        elif kind == 'fxhold':
            put(HOLD, x[0])
        elif kind == 'fxnone':
            r = u(RENDER)
            put({0: RENDER, 1: r + 0x28D0, 2: r + 0x29FC, 3: r + 0x29F8, 4: UI, 5: u(LIGHTS) + 0x18, 6: LIGHTS, 7: ENGINE,
                 8: u(HOLDER) + 0xE8}[x[0]], 0)
        elif kind == 'fxplay':
            h, block = u(HOLDER), u(MGR + 0x9C)
            if u(ENGINE):
                write(u(ENGINE) + 0x22, bytes([x[2]]))
            write(h + 0xA0, bytes(x[3:5]))
            put(HOLD, x[5])
            begin, records = u(CURSOR), u(block + 0x20)
            self.origin = begin
            o.call(0x002E39E8, [0 if len(x) > 6 and x[6] else h, x[0], x[1]])
            if u(ENGINE):
                write(u(ENGINE) + 0x22, b'\0')
            write(h + 0xA0, bytes(2))
            put(HOLD, 0)
            end, after = u(CURSOR), u(block + 0x20)
            out = hx(end - begin, u(block + 0xC), u(block + 0x14), records, after) + self._state()
            out += '/' + o.o.read(begin, end - begin + 0x40).hex() + ':' + o.o.read(u(block + 0x18) + 28 * records, 28 * (after - records)).hex()
            out += '/' + o.o.read(h + 0x34, 0x60)[4::8].hex()
            for k in range(4):
                p = h + 0xA4 + 0x14 * k
                n = u(p) if u(p) < 0x20 and u(p + 8) else 0
                out += '/' + hx(u(p), u(p + 0x10)) + ''.join(',%s.%x' % (self._name(u(u(p + 8) + 8 * i), self._set(0), 0x288), u(u(p + 8) + 8 * i + 4))
                                                              for i in range(n))
            first = u(u(RENDER) + 0x28D0)
            for at in (u(RENDER) + 0x2A00, first + 0x68, first + 0x1F4):
                out += '/' + o.o.read(at + 4, 2).hex()
            return out
        return '-'
