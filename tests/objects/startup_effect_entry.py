"""An effect a link of the player's own file has going (0x00111AA0, 0x004A2934, 0x004A2828, 0x004A323C; docs/effects.md, "An effect
started") on the original's side of startup_run.py, with the game's own effect system and startup_effect_start.py's state of it.
effect_entry_ops.h is our side. Every value is hexadecimal; 'n' is none.

  'fjread'             0x004C8C3C: the player's files of links
  'fjplace i seed [j v]'   the i-th of eight places: a matrix drawn from the seed (startup_effect_start.py), its j-th word v
  'fjlink k user m p s'    0x004A3968 and 0x004A1BFC: the k-th link, of the file's `user`, with a matrix, a position and a scale at places. Its thing has one of
                       the places by most names
  'fjstart k g m o r [v]'  0x00110DF0: an effect of the g-th group for a ground, an option and a light, for the v-th value
  'fjstep k'           0x004A1F20; 'fjone e': 0x004A2934 with the e-th entry; 'fjcolor e': 0x004A2828
  'fjput k c v'        0x004A323C: where the c-th call is put, for the v-th value
  'fjcall k c off v', 'fjvalue k v off v', 'fjgroup k g off v'   a word of the user's in the file
  'fjword k off v'     of the link: a word, or the byte at +0x34 or +0x42; 'n' for the pointers at +0x20, +0x54 and +0x58
  'fjat k c m p'       the c-th call's place, a matrix and a position; 'fjval k v m': the v-th value's
  'fjentry e off v'    a word of the entry's: +0x0C, +0x10 and +0x20 with 'n' only
  'fjdeaf'             nothing at the pool's +0x38; 'fjunmade': the identity (0x007AF2A4) not made yet
  'fjdraw e n'         'fgdraw' with the entry's set, if it has one

After each: each entry that has been a link's, each link's own, and startup_effect_start.py's state. What is told of an effect at the
pool's +0x38 (0x0020029C, 0x001FFE2C) is noted, with what it is given.
"""
import struct

import startup_effect_start

OPS = ('fjread', 'fjplace', 'fjlink', 'fjstart', 'fjstep', 'fjone', 'fjcolor', 'fjput', 'fjcall', 'fjvalue', 'fjgroup', 'fjword', 'fjat', 'fjval',
       'fjentry', 'fjdeaf', 'fjunmade', 'fjdraw')
SINGLETON, NUMBER = 0x0070A500, 0x00714AB0
READ, ARGUMENT, LINK, SET_UP, BEGIN, STEP_LINK, STEP, COLOR, PLACE, COLORS = (
    0x004C8C3C, 0x003529A0, 0x004A3968, 0x004A1BFC, 0x00110DF0, 0x004A1F20, 0x004A2934, 0x004A2828, 0x004A323C, 0x005A3A28)
ENTRIES = 0x12C
THING, VTABLE, CODE, ARG, OUT, OWNER, PLACES, NAMES = 0, 0x10, 0x20, 0x40, 0x200, 0x240, 0x400, 0x1000   # in the second frame block


class EffectEntryOps:
    def __init__(self, render, start):
        self.render, self.start = render, start
        self.links, self.names, self.seen, self.log, self.hooked, self.on = {}, {}, set(), [], set(), False

    def told(self, pc, info):
        """One of the two told of an effect: its words, those of the call's own, the call, the link, its set and itself."""
        o = self.render.orig
        words, count, call, link, at, entry = struct.unpack('<6I', o.o.read(info, 24))
        k = next((k for k, v in self.links.items() if v == link), None)
        c = self._call_of(link, call)
        same = at == entry + 0x20 and words == self._words(link, c) and count == o.u32(self._file(link) + 0x18)
        self.log.append('%x,%x,%s,%s' % (pc, self._number(entry), k, '%x' % c if same else '?'))

    def _reached(self, uc, pc, size, user):
        o = self.render.orig
        i = sum(o.cstr(o.reg(1)).encode()) % 9
        uc.reg_write(o.A.UC_ARM_REG_R0, self._place(i) if i < 8 else 0)

    def _area(self):
        u = self.render.orig.u32
        return u(u(startup_effect_start.HOLDER) + 0x98) + 0x58000

    def _place(self, i):
        return self._area() + PLACES + 0x40 * i

    def _given(self, word):
        return 0 if word == 'n' else self._place(int(word, 16))

    def _pool(self):
        return self.render.orig.u32(self.render.orig.u32(SINGLETON) + 0x10)

    def _entry(self, e):
        return self.render.orig.u32(self._pool() + 0x14) + 0x40 * e

    def _number(self, entry):
        return (entry - self._entry(0)) // 0x40

    def _file(self, link):
        u = self.render.orig.u32
        return u(u(u(link + 0xC) + 0xC))

    def _parts(self, link):
        """Where its user's calls, their words, groups and values are."""
        h, u = self._file(link), self.render.orig.u32
        calls = h + 0x1C
        words = calls + 0x68 * u(h + 4)
        groups = words + 4 * u(h + 0x18) * u(h + 4)
        return calls, words, groups, groups + 0x14 * u(h + 0xC)

    def _words(self, link, c):
        return self._parts(link)[1] + 4 * self.render.orig.u32(self._file(link) + 0x18) * c

    def _call_of(self, link, call):
        return (call - self._parts(link)[0]) // 0x68

    def _place_name(self, v):
        i, rest = divmod(v - self._place(0), 0x40)
        same = lambda *f: self.render.orig.o.read(v, 4 * len(f)) == struct.pack('<%df' % len(f), *f)
        return ('-' if not v else '%x' % i if 0 <= i < 8 and not rest else 'o' if same(1, 1, 1) else 'i' if same(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0) else '?')

    def _state(self):
        o, u = self.render.orig, self.render.orig.u32
        f = lambda v: 0x7FC00000 if v & 0x7FFFFFFF > 0x7F800000 else v
        out = ['%x' % u(NUMBER)]
        raw = o.o.read(self._entry(0), 0x40 * ENTRIES)
        for e in range(ENTRIES):
            w = struct.unpack_from('<16I', raw, 0x40 * e)
            if w[6] in self.links.values():
                self.seen.add(e)
            if e not in self.seen:
                continue
            link = w[6] or self.of[e]
            self.of[e] = link
            _, _, groups, values = self._parts(link)
            of = lambda v, base, size: '%x' % ((v - base) // size) if v else '-'
            k = next(k for k, v in self.links.items() if v == link)
            out.append('e%x:%s' % (e, ','.join([
                of(w[2], groups, 0x14), of(w[3], self._parts(link)[0], 0x68), of(w[4], values, 0x3C), of(w[5], u(link + 0x38), 0xC),
                'l%x' % k if w[6] else '-', '%x' % w[7], self.start.name('S', w[8]), '%x' % (w[9] if w[8] else 0),
                *('%x' % f(v) for v in w[10:14]), '%x' % w[14], '%x' % w[15]])))
        for k, link in sorted(self.links.items()):
            h = self._file(link)
            w = struct.unpack('<23I', o.o.read(link, 0x5C))
            text = ['%x' % v for v in w[9:12]] + ['%x' % (w[13] & 0xFF), '%x' % (w[16] >> 16 & 0xFF), '%x' % w[19]]
            text += [self._place_name(v) for v in w[5:9]]
            if w[21]:
                text += [self._place_name(v) for v in struct.unpack('<%dI' % (2 * u(h + 4)), o.o.read(w[21], 8 * u(h + 4)))]
            out.append('l%x:%s' % (k, ','.join(text)))
        return ' '.join(out) + ' | ' + self.start.state()

    def op(self, kind, w):
        o = self.render.orig
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        at = self._area()
        if not self.on:
            self.on, self.of = True, {}
            o.links.told = self.told
            o.call(COLORS, [])
            put(at + THING, at + VTABLE)
            put(at + VTABLE, at + CODE)
            put(at + CODE, 0xE12FFF1E)
            write(at + OWNER, bytes(0x40))
            for i in range(8):
                write(self._place(i), startup_effect_start.matrix(i))
            if at + CODE not in self.hooked:
                self.hooked.add(at + CODE)
                from unicorn import UC_HOOK_CODE
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._reached, None, at + CODE, at + CODE))
        self.log = []
        out = '-'
        in_heap = lambda f, *args: o.course._in_heap(lambda: o.call(f, list(args), budget=400_000_000))
        if kind == 'fjread':
            in_heap(READ, u(SINGLETON))
        elif kind == 'fjplace':
            write(self._place(x(0)), startup_effect_start.matrix(x(1)))
            if len(w) > 2:
                put(self._place(x(0)) + 4 * x(2), x(3))
        elif kind == 'fjlink':
            write(at + ARG, b'\x77' * 0x24)
            name = at + NAMES + 0x40 * self.names.setdefault(w[1], len(self.names))   # a user keeps where its own is
            write(name, w[1].encode() + b'\0')
            o.call(ARGUMENT, [at + ARG, name, at + THING])
            write(at + ARG + 8, struct.pack('<3I', *(self._given(v) for v in w[2:5])))
            put(at + ARG + 0x14, 3)
            link = self.links[x(0)] = in_heap(LINK, self._pool(), at + ARG, o.course.heap)
            for i in range(3):   # what 0x003525AC gives a user, and its last step
                put(u(link + 0xC) + 0x20 + 4 * i, u(u(SINGLETON) + 0x18 + 4 * i))
            in_heap(SET_UP, link, o.course.heap)
            put(link + 0x30, at + OWNER)   # with no sounds
        elif kind == 'fjstart':
            link = self.links[x(0)]
            _, _, groups, values = self._parts(link)
            valued = len(w) > 5
            write(at + OUT, struct.pack('<6I', 0, 0, groups + 0x14 * x(1), 0, values + 0x3C * x(5) if valued else 0, u(link + 0x38) if valued else 0))
            o.call(BEGIN, [at + OUT, link, at + OUT + 8, x(2), x(3), x(4)], budget=60_000_000)
            out = '%x,%x' % (self._number(u(at + OUT)), u(at + OUT + 4)) if u(at + OUT) else 'none'
        elif kind == 'fjstep':
            o.call(STEP_LINK, [self.links[x(0)]], budget=60_000_000)
        elif kind == 'fjone':
            out = '%x' % o.call(STEP, [self._entry(x(0))], budget=60_000_000)
        elif kind == 'fjcolor':
            o.call(COLOR, [self._entry(x(0))])
        elif kind == 'fjput':
            link = self.links[x(0)]
            calls, _, _, values = self._parts(link)
            o.call(PLACE, [at + OUT, calls + 0x68 * x(1), 0 if w[2] == 'n' else values + 0x3C * x(2), link])
            return self.start.floats(o.o.read(at + OUT, 48))
        elif kind in ('fjcall', 'fjvalue', 'fjgroup'):
            calls, _, groups, values = self._parts(self.links[x(0)])
            put((calls + 0x68 * x(1) if kind == 'fjcall' else values + 0x3C * x(1) if kind == 'fjvalue' else groups + 0x14 * x(1)) + x(2), x(3))
        elif kind == 'fjword':
            link = self.links[x(0)]
            if x(1) in (0x34, 0x42):
                write(link + x(1), bytes([x(2)]))
            else:
                put(link + x(1), 0 if w[2] == 'n' else x(2))
        elif kind == 'fjat':
            write(u(self.links[x(0)] + 0x54) + 8 * x(1), struct.pack('<2I', self._given(w[2]), self._given(w[3])))
        elif kind == 'fjval':
            put(u(self.links[x(0)] + 0x58) + 0x10 * x(1), self._given(w[2]))
        elif kind == 'fjentry':
            put(self._entry(x(0)) + x(1), 0 if w[2] == 'n' else x(2))
        elif kind == 'fjdeaf':
            put(self._pool() + 0x38, 0)
        elif kind == 'fjunmade':
            put(0x007270F4, 0)
            write(0x007AF2A4, b'\xA5' * 48)
        elif kind == 'fjdraw':
            made = u(self._entry(x(0)) + 0x20)
            return self.start.drawn(made, x(1), 0) if made else '-'
        return '%s;%s;%s' % (out, ' '.join(self.log), self._state())
