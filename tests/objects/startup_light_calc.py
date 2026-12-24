"""The lights moving, fading and given their places in the GPU's buffers (light_ctrl.cpp, light_give.cpp, light_calc.cpp) and
the change of area (asset_singleton.cpp), after 'rlight'; light_calc_ops.h is our side. Every value is a hexadecimal word,
a float its bits. Used with startup_calc_draw.py's 'rcon' (the calls with no port noted), 'rcscene', 'rcf74', 'rcp' and
'rcents'. An op that calls answers with what it returned, the calls noted, and each thing that changed since the last answer:
the singleton, its lights, their copies, the color sets, the entries made, the area and each word of the buffers' block.

  'rqfill'             the buffers' block filled with 0x5A and set up again (0x003F9B70), so every byte of it is known
  'rqp name off n v'   n bytes at an offset: l0, l1 a light; c0, c1 its copy; f<i> the file's light i; o<j> own light j;
                       k<j> own list j; s<i> color set i; a the asset singleton; w the effect words (0x0070BA40)
  'rqview v..'         the two eyes' views: 24 floats
  'rqinst j b s'       own light j made: a copy of the file's light b (ff: zeros), its source the file light s's, own light
                       s - 80, or none (ff)
  'rqrow l t s f'      light l's handler for state s, table t (0 enter, 1 each frame, 2 leave), f: 0 none; 1 a virtual member that
                       is Manual's enter (each frame: Manual's); 2 a virtual member at 0 that does nothing; 3 Manual's enter;
                       4 none, with an offset; 5 its own again
  'rqlog l n a b x y'  light l's machine given a logger, its two logs there or not (a, b) and told or not (x, y), and n names;
                       'rqlog l 0' none
  'rqlut j'            own light j's +0x50 (the LUT of a spot's edge) the file's word at its +0x4C
  'rqlist j f i..'     own list j (flags f) holding own lights i.. (ff: null)
  'rqset i k'          color set i's list: 0 none, 1 light 0's first, 2 its second, 10 + j own list j
  'rqent i n s.. a b v'  entry i: +0x28 to +0x35 zeros, its six sets (ff none), +0x24 and +0x20 made or not, +0x20's +0x154
  'rqef i c n s f q'   entry i's fade: +0x28, +0x2C, +0x30, +0x34 and +0x35
  'rqpts k n x y z..'  light k given n points
  'rqmap m l a b s r c'  the object at 0x0070C8E0 (m 0: none) with the words a, b at +0x76A4 and a stage (s 0: none) in room r
                       of c; the one at 0x0070B728 with every flag l
  'rqenv i k a b c d e n..'  environment i of the pool: kind, +0x574, +0x576, +0x578, +0x579, +0x584 and its numbers
  'rqgone i'           0 light 0's first list, 1 its second, 2 the buffers' table, 3 the asset singleton: taken away;
                       4 light 0's second list, 5 its first emptied; 6 light 0's second point taken away
  'rqc n'              the lights' step (0x0016AAAC) n times
  'rqstep k', 'rqgive k r p', 'rqhold k x y z', 'rqh k h'   0x0026F910, 0x0026FB60, 0x0026F16C, or state handler h, of light k
  'rqstart k e x y z'  0x0026F4EC of light k: effect e at a place
  'rqent1 i'           entry i's step (0x001B74C0)
  'rqlg j r p o x y z'  own list j given to a row (0x00270D04)
  'rqig j r p o x y z'  own light j given (0x002FEB78)
  'rqmove j s take t'  own light j moved toward a source as 'rqinst' names it (0x002FEC08)
  'rqmix t a.. b..'    0x0049C154
  'rqarea n'           0x00273210 with n
  'rqrows'             0x0016B990: the last three rows given their lights
  'rqone'              0x0016C058: the same rows given their lists' lights for the left view alone
  'rqends'             0x0016AA24: every light marked as not changed
  'rqlo j r p o x y z'  own list j given to a row for the left view alone (0x00270A78)
  'rqseen'             nothing done: what other ops changed
"""
import struct

import arm_original

OPS = ('rqfill', 'rqp', 'rqview', 'rqinst', 'rqrow', 'rqlog', 'rqlut', 'rqlist', 'rqset', 'rqent', 'rqef', 'rqpts', 'rqmap', 'rqenv', 'rqgone', 'rqc', 'rqstep', 'rqstart',
       'rqgive', 'rqhold', 'rqh', 'rqent1', 'rqlg', 'rqig', 'rqmove', 'rqmix', 'rqarea', 'rqrows', 'rqone', 'rqends', 'rqlo', 'rqseen')
LIGHT, ASSETS, MAP, LIVE, EFFECTS = 0x0070BB18, 0x0070BC60, 0x0070C8E0, 0x0070B728, 0x0070BA40
AT = arm_original.HEAP + 0x1F9000
INST, LISTS, POINTS, VIEWS, OUT, OBJECTS = AT, AT + 0x1000, AT + 0x1200, AT + 0x1300, AT + 0x1380, AT + 0x2000
MAP_AT, LIVE_AT, STAGE_AT = arm_original.HEAP + 0x230000, arm_original.HEAP + 0x23E000, arm_original.HEAP + 0x240000
OWN, OWN_LISTS = 20, 4
ROWS, LOG = 0x0069C664, AT + 0x1C00                 # the states' handlers; a logger, its two logs and their lines
LOG_LINES = LOG + 0x100
SET_UP = 0x003F9B70
BLOCK_SIZE = 0x16248                              # 0x003FA02C of the singleton's parameters
PARAMS = struct.pack('<4H4B', 2, 0x33, 4, 0, 0, 0, 1, 0)
HANDLERS = (0x0026F78C, 0x0026F4D8, 0x0026F81C, 0x0026F550, 0x0026F788, 0x0026FCC0, 0x0026F8D0, 0x0026F67C, 0x0026F8A4, 0x0026F654)
BUDGET = 20_000_000


class LightOps:
    def __init__(self, draw):
        self.draw, self.render = draw, draw.render
        self.seen, self.entries, self.envs, self.table = {}, set(), set(), 0

    def _list(self, light, k):
        o = self.render.orig
        return o.u32(o.u32(o.u32(LIGHT) + 0xF9C + 4 * light) + 4 * k)

    def _in(self, items, i):
        o = self.render.orig
        return o.u32(o.u32(items + 8) + 4 * i)

    def _source(self, s):
        o = self.render.orig
        return 0 if s == 0xFF else INST + 0x70 * (s - 0x80) if s >= 0x80 else o.u32(self._in(self._list(0, 0), s) + 0x6C)

    def _place(self, name):
        o, n = self.render.orig, int(name[1:] or '0', 16)
        g = o.u32(LIGHT)
        return {'l': lambda: o.u32(g + 0xF9C + 4 * n), 'c': lambda: self._in(self._list(n, 1), 0),
                'f': lambda: self._in(self._list(0, 0), n), 'o': lambda: INST + 0x70 * n, 'k': lambda: LISTS + 0x60 * n,
                's': lambda: g + 0x284 + 0x38 * n, 'a': lambda: o.u32(ASSETS), 'w': lambda: EFFECTS}[name[0]]()

    def _items(self):
        """Every thing compared, in light_calc_ops.h's order: its name and its text."""
        o, w = self.render.orig, self.render._words
        u, h = o.u32, lambda *v: ','.join('%x' % x for x in v)
        g = u(LIGHT)
        out = [('g', h(*o.o.read(g + 0xFA4, 8), u(g + 0x90)) + ',' + w(g + 0xF78, 1) + ',' + w(g + 0xF88, 1)), ('w', w(EFFECTS, 2))]
        for k in range(2):
            l = u(g + 0xF9C + 4 * k)
            if l:
                out.append(('l%x' % k, h(o.u8(l + 8), *o.o.read(l + 0x10, 2)) + ',' + w(l + 0xC, 1) + ',' + o.o.read(l + 0x30, 16).hex() +
                            ',' + w(l + 0x40, 5) + ',' + w(l + 0x6C, 1) + ',' + h(*o.o.read(l + 0x70, 4))))
                for name, items in (('f', u(l)), ('c', u(l + 4))):
                    if items and (name == 'c' or k == 0):
                        out.append(('%sl%x' % (name, k), h(u(items), o.u8(items + 0x50))))
                        for i in range(u(items)):
                            out.append(('%s%x.%x' % (name, k, i), w(self._in(items, i), 28)))
        for j in range(OWN):
            out.append(('o%x' % j, w(INST + 0x70 * j, 28)))
        for j in range(OWN_LISTS):
            out.append(('k%x' % j, h(*o.o.read(LISTS + 0x60 * j + 0x50, 2))))
        for i in range(51):
            s = g + 0x284 + 0x38 * i
            out.append(('s%x' % i, h(*o.o.read(s + 0x14, 4)) + ',' + w(s + 8, 3) + ',' + w(s + 0x18, 8)))
        for i in sorted(self.entries):
            e = g + 0xA4 + 0x38 * i
            out.append(('e%x' % i, w(e + 0x28, 3) + ',' + h(*o.o.read(e + 0x34, 2))))
        a = u(ASSETS)
        if a:
            n = u(a + 0x7CB8)
            n = n if n <= 10 else 0
            out.append(('a', w(a + 0x7CAC, 1) + ',' + w(a + 0x7CB4, 2) + ''.join(
                ',%x' % v for v in struct.unpack('<%dH' % n, o.o.read(a + 0x7CC4, 2 * n)))))
            for i in sorted(self.envs):
                out.append(('v%x' % i, h(o.u8(a + 0x28 + 0x620 * i + 0x584))))
        if u(MAP) and u(MAP_AT + 0x38):
            out.append(('r', o.o.read(STAGE_AT + 0x183C + 0x3FC, 1).hex() + o.o.read(STAGE_AT + 0x183C + 0x50C * 3 + 0x3FC, 1).hex() +
                        o.o.read(STAGE_AT + 0x183C + 0x50C * 0x3F + 0x3FC, 1).hex()))
        out.append(('log', w(LOG_LINES + 4, 1) + ',' + w(LOG_LINES + 0x10, 1) + ',' + w(LOG_LINES + 0x24, 1) + ',' + w(LOG_LINES + 0x30, 1)))
        table = self.table or u(g + 0x74)
        block = o.o.read(u(table + 0x10), BLOCK_SIZE)
        out += [('b%x' % (4 * i), '%x' % v) for i, v in enumerate(struct.unpack('<%dI' % (BLOCK_SIZE // 4), block))]
        return out

    def _changed(self):
        out = ''.join(';' + e for e in self.draw.log)
        self.draw.log = []
        for name, text in self._items():
            if self.seen.get(name) != text:
                self.seen[name] = text
                out += ' ' + name + '=' + text
        return out

    def op(self, kind, words):
        o = self.render.orig
        put, u, write = o.put, o.u32, o.o.write
        g = u(LIGHT)
        x = [int(v, 16) for v in words] if kind != 'rqp' else []
        light = lambda k: u(g + 0xF9C + 4 * k)
        views = [VIEWS, VIEWS + 0x30]
        if kind == 'rqfill':   # first in every case: what was seen starts afresh
            self.seen, self.entries, self.envs, self.table = {}, set(), set(), 0
            block = u(u(g + 0x74) + 0x10)
            write(block, b'\x5A' * BLOCK_SIZE)
            write(INST, bytes(0x2000))
            write(OUT, PARAMS)
            o.call(SET_UP, [g + 0x10, block, OUT], budget=BUDGET)
            self._changed()
        elif kind == 'rqp':
            off, n, v = (int(w, 16) for w in words[1:])
            write(self._place(words[0]) + off, v.to_bytes(4, 'little')[:n])
        elif kind == 'rqview':
            write(VIEWS, struct.pack('<24I', *x))
        elif kind == 'rqinst':
            j, base, source = x
            write(INST + 0x70 * j, bytes(0x6C) if base == 0xFF else bytes(o.o.read(self._in(self._list(0, 0), base), 0x6C)))
            put(INST + 0x70 * j + 0x6C, self._source(source))
        elif kind == 'rqrow':
            state, t, s, f = light(x[0]) + 0xC, x[1], x[2], x[3]
            manual = ROWS + 0x10 * 4 + 8 + (8 if t == 1 else 0)
            row = {0: (0, 0), 1: ((manual - u(light(x[0]))) & 0xFFFFFFFF, 1), 2: (0, 2 * 0x2C + 1), 3: (HANDLERS[8], 0), 4: (0, 2),
                   5: (0, 0) if t == 2 else (HANDLERS[2 * s + t], 0)}[f]
            if f == 2:   # its "vtable" is the leave table (the word at the light's +0x2C), whose first row is a bare return
                write(u(state + 0x20), struct.pack('<2I', HANDLERS[4], 0))
            write(u(state + (0x18, 0x1C, 0x20)[t]) + 8 * s, struct.pack('<2I', *row))
        elif kind == 'rqlog':
            state = light(x[0]) + 0xC
            put(state + 8, x[1] or 5)
            put(state + 0x10, LOG if x[1] else 0)
            if x[1]:
                write(LOG, bytes(0x140))
                write(LOG + 0x20, struct.pack('<2I', LOG + 0x40 if x[2] else 0, LOG + 0x80 if x[3] else 0))
                write(LOG + 0x3B, bytes(x[4:6]))
                put(LOG + 0x40 + 0x38, LOG_LINES)
                put(LOG + 0x80 + 0x24, LOG_LINES + 0x20)
        elif kind == 'rqlut':
            put(INST + 0x70 * x[0] + 0x50, u(INST + 0x70 * x[0] + 0x4C))
        elif kind == 'rqlist':
            at = LISTS + 0x60 * x[0]
            write(at, struct.pack('<3I', len(x) - 2, 16, at + 0xC) + b''.join(
                struct.pack('<I', 0 if j == 0xFF else INST + 0x70 * j) for j in x[2:]))
            write(at + 0x50, bytes([x[1]]))
        elif kind == 'rqset':
            put(g + 0x284 + 0x38 * x[0], 0 if x[1] == 0 else LISTS + 0x60 * (x[1] - 0x10) if x[1] >= 0x10 else self._list(0, x[1] - 1))
        elif kind == 'rqent':
            i, e = x[0], g + 0xA4 + 0x38 * x[0]
            objects = [OBJECTS + 0x400 * i, OBJECTS + 0x400 * i + 0x200]
            for at, vtable in zip(objects, (0x006E62DC, 0x006E757C)):
                write(at, bytes(0x200))
                write(at, struct.pack('<4I', vtable, 0, 18, at + 0x10))
            put(objects[1] + 0x154, x[9])
            write(e + 8, struct.pack('<6I', *[0 if s == 0xFF else g + 0x284 + 0x38 * s for s in x[1:7]]))
            write(e + 0x20, struct.pack('<2I', objects[1] if x[8] else 0, objects[0] if x[7] else 0))
            write(e + 0x28, bytes(0x10))
            self.entries.add(i)
        elif kind == 'rqef':
            write(g + 0xA4 + 0x38 * x[0] + 0x28, struct.pack('<3I2B', *x[1:6]))
        elif kind == 'rqpts':
            l, n = light(x[0]), x[1]
            put(l + 0x50, n)
            for i in range(len(x[2:]) // 3):
                p = POINTS + 0x40 * x[0] + 12 * i
                write(p, struct.pack('<3I', *x[2 + 3 * i:5 + 3 * i]))
                put(l + 0x5C + 4 * i, p)
        elif kind == 'rqmap':
            write(MAP_AT, bytes(0x7AC0))
            write(STAGE_AT, bytes([0xFF]) * 0x15C00)
            write(LIVE_AT, bytes(0x48) + struct.pack('<32I', *[x[1]] * 32))
            write(MAP_AT + 0x76A4, struct.pack('<2I', x[2], x[3]))
            put(MAP_AT + 0x38, STAGE_AT if x[4] else 0)
            write(STAGE_AT + 0x15B3C, struct.pack('<IH', x[6], x[5] & 0xFFFF))
            put(MAP, MAP_AT if x[0] else 0)
            put(LIVE, LIVE_AT)
        elif kind == 'rqenv':
            e = u(ASSETS) + 0x28 + 0x620 * x[0]
            write(e + 0x574, struct.pack('<2H2B', x[2], x[3], x[4], x[5]))
            write(e + 0x581, bytes([x[1]]))
            write(e + 0x584, bytes([x[6]]))
            write(e + 0x5D4, struct.pack('<I', len(x) - 7))
            write(e + 0x5E0, b''.join(struct.pack('<H', v) for v in x[7:]))
            self.envs.add(x[0])
        elif kind == 'rqgone':
            if x[0] == 2:
                self.table = u(g + 0x74)
            put((light(0), light(0) + 4, g + 0x74, ASSETS, self._list(0, 1), self._list(0, 0), light(0) + 0x60)[x[0]], 0)
        elif kind == 'rqc':
            out = []
            for _ in range(x[0]):
                o.call(0x0016AAAC, [g] + views, budget=BUDGET)
                out.append(self._changed())
            return '|'.join(out)
        elif kind == 'rqseen':
            return self._changed()
        elif kind == 'rqrows':
            o.call(0x0016B990, [g] + views, budget=BUDGET)
            return self._changed()
        elif kind == 'rqone':
            o.call(0x0016C058, [g, VIEWS], budget=BUDGET)
            return self._changed()
        elif kind == 'rqends':
            o.call(0x0016AA24, [g])
            return self._changed()
        elif kind == 'rqlo':
            write(OUT, struct.pack('<3I', *x[4:7]))
            o.call(0x00270A78, [LISTS + 0x60 * x[0], x[1], x[2], g + 0x10, OUT, VIEWS, x[3]])
            return self._changed()
        elif kind == 'rqstep':
            o.call(0x0026F910, [light(x[0])])
            return self._changed()
        elif kind == 'rqgive':
            got = o.call(0x0026FB60, [light(x[0]), g + 0x10, x[1], x[2]] + views)
            return '%x' % (got & 0xFF) + self._changed()
        elif kind == 'rqhold':
            write(OUT, struct.pack('<3I', *x[1:4]))
            got = o.call(0x0026F16C, [light(x[0]), OUT])
            return '%x' % got + self._changed()
        elif kind == 'rqstart':
            write(OUT, struct.pack('<3I', *x[2:5]))
            o.call(0x0026F4EC, [light(x[0]), x[1], OUT])
            return self._changed()
        elif kind == 'rqh':
            o.call(HANDLERS[x[1]], [light(x[0])])
            return self._changed()
        elif kind == 'rqent1':
            o.call(0x001B74C0, [g + 0xA4 + 0x38 * x[0]])
            return self._changed()
        elif kind == 'rqlg':
            write(OUT, struct.pack('<3I', *x[4:7]))
            o.call(0x00270D04, [LISTS + 0x60 * x[0], x[1], x[2], g + 0x10, OUT] + views + [x[3]])
            return self._changed()
        elif kind == 'rqig':
            write(OUT, struct.pack('<3I', *x[4:7]))
            o.call(0x002FEB78, [INST + 0x70 * x[0], x[1], g + 0x10, x[2], OUT] + views + [x[3]])
            return self._changed()
        elif kind == 'rqmove':
            o.call(0x002FEC08, [INST + 0x70 * x[0], self._source(x[1]), x[2]], floats=[x[3]])
            return self._changed()
        elif kind == 'rqmix':
            write(OUT, struct.pack('<8I', *x[1:9]))
            o.call(0x0049C154, [OUT + 0x20, OUT, OUT + 0x10], floats=[x[0]])
            return self.render._words(OUT + 0x20, 4)
        elif kind == 'rqarea':
            o.call(0x00273210, [u(ASSETS), x[0]])
            return self._changed()
        return '-'
