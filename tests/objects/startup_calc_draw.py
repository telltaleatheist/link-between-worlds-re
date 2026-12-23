"""The render singleton's calc whole (0x001312BC; docs/render-task.md, "The calc"), with the functions of it that have no port
answered on both sides; calc_draw_ops.h is our side. Every value is a hexadecimal word, a float its bits.

  'rcon'             from now on those functions are answered: each call is noted with its arguments, and
                     returns (the start of the calc's own statics, 0x005A5A6C and 0x005A1414, run first)
  'rcall c'          the calc, c its second argument (whether the screen is covered): the calls noted; the singleton's
                     fields and both pools, the free slots' order; the culling singleton;
                     each instance with its slot (cull_ops.h's lines) and where it is placed (pose_ops.h's); the lights' singleton with its
                     first view, rows and lights; the environments and the camera holder; the filter and its instance;
                     its animator (startup_anim.py)
  'rcnum'            the number of the color set in use (0x00522E00)
  'rchand'           the culling singleton's volume handed over (0x00233828), answered as 'rcall' is
  'rcp name n v'     n bytes at a field: s the singleton, h the culling singleton, l the lights', f the filter, g its first
                     material's state, p its holder, e the engine singleton, k light 0 or 1's +0x71, c its copy's +0x29, n the camera holder, a the record of the filter's playing animation, x the scrolls' floats
                     (0x0070BBA0), then the offset
  'rcshow w v'       0x004CF478 on instance w (0 the surface, 1 and 2 the stencils, 3 the filter's, 4 the last 'minst' made)
  'rcinst w s f d'   its slot in the culling singleton (+0x13C), flags (+0x164) and how solid it is (+0x154); that slot's
                     matrices and boxes set to cull_ops.h's kUnset
  'rcslot w l'       its slot's instance taken away, and the slot's byte +4
  'rclist w m'       its mesh m put at the end of the singleton's first list (+0x288C)
  'rcrow i k'        entry k of row i of the lights' table marked in use
  'rcscene v'        the engine singleton's scene (+0x28): one, or none
  'rcf74 k v'        the lights' +0xF74: none (0), one with no +0x08 (1), or one whose +0x08's +0x04 is v (2)
  'rcsc i w ...'     color set i: its list (none, the first light's two, an empty one, a made-up one of one light), +0x14,
                     +0x16, +0x17, three floats at +0x08, four at +0x18
  'rclink k a b'     Link's object (0x0070FB60): none, or with +0x28's +0x04 and +0x14's +0x42 (2: no +0x14, 3: no +0x28)
  'rcmode a v b'     0x00708998 none, or with its +0x18's +0x10C (2: no +0x18); 0x0070B728 none (0), or its +0x44 none (1), of
                     another kind (2), of the kind asked for (3)
  'rcfil off v'      the filters' holder's word at off: the filter, or none
  'rcplay i'         animation i of the filter's animator playing (its first play's +0x04)
  'rcentry i ...'    the camera holder's entry i made (its count i + 1): +0x70, +0x78, +0x7C, +0x80, +0x84, +0x88 to +0x8A, then
                     its source's +0x29, +0x2C to +0x2E and +0x38
  'rcfogof i k s e'  entry i's source: its fog's shape (+0x28), start and end (+0x30, +0x34)
  'rcfog'            the four environments' bytes, their tables too, then for each entry +0x8A, +0x14, its heights once known and its source's start
                     and end; ours says when a table was told differently from its words
  'rcheight i v'     entry i's +0x10: with anything but the lowest float its fog is kept at two heights
  'rcpin i v w s e a b'  the same, with its +0x14, +0x08, +0x0C and the two heights
  'rcstep i'         0x00504804 alone on entry i, its +0x8A cleared first; then as 'rcfog'
  'rcfogs n k f r g b s e d a z m0 .. m3'  0x00564B90 alone: environment n from a made-up fog of shape k, +0x29 f, a color, start, end
                     and density, with the light buffers' +0x58 and +0x5C a and z, and the four numbers of the inverse projection it
                     reads, the rest made up; then as 'rcfog'
  'rcblank'          the bytes nothing writes in each environment (+5 to +7) and view (+2, +3) cleared: they hold what the heap had
  'rcgone i'         0 the lights', 1 the camera holder, 2 the filters' holder, 3 the culling singleton, 4 the first light,
                     5 the camera holder's light buffers, taken away
  'rcnull w i'       a pointer taken away: entry i's source (0), place i of the singleton's first pool's list (1), the record
                     of the filter's playing animation (2)
  'rcents n'         the lights' array at +0x90 holding its eight slots from the last on, its count n; the slots not made yet
                     ('rqent') cleared past their +0x07
  'rcwire'           the camera holder given the light buffers, as the prepare does
"""
import struct

import arm_original
import startup_area
import startup_light_calc
import startup_place_light

OPS = ('rcon', 'rcall', 'rcp', 'rcshow', 'rcinst', 'rcslot', 'rclist', 'rcrow', 'rcscene', 'rcf74', 'rcsc', 'rclink',
       'rcmode', 'rcfil', 'rcplay', 'rcentry', 'rcgone', 'rcwire', 'rcents', 'rcnull', 'rcfogof', 'rcfog', 'rcfogs', 'rcblank', 'rcheight', 'rcpin', 'rcstep', 'rcnum', 'rchand') + startup_light_calc.OPS + startup_area.OPS + startup_place_light.OPS
SINGLETON, ENGINE, LIGHT, CULLING, HOLDER, FILTERS, ASSETS = (0x0070B960, 0x00712468, 0x0070BB18, 0x0070B928, 0x0070B9E8,
                                                              0x0070BB80, 0x0070BC60)
LINK, PLAY, GAME, SCROLLS, STATICS = 0x0070FB60, 0x00708998, 0x0070B728, 0x0070BBA0, 0x005A5A6C
WRITE_FOG, FOLLOW, LOWEST, LOWEST_INIT = 0x00564B90, 0x00504804, 0xFF7FFFFF, 0x005A1414
CALC, SET_SHOWN, COLOR_NUMBER, HAND_OVER = 0x001312BC, 0x004CF478, 0x00522E00, 0x00233828
AT = arm_original.HEAP + 0x1F8000
SOURCES, PARTS, LISTS = AT, AT + 0x400, AT + 0xC00
ANSWERS = (0x0010B3E4, 0x00109494)     # mov r0, #0 or #1, then bx lr
STAND_INS = {0x003879FC: 'E'}


class DrawOps:
    def __init__(self, render):
        self.render = render
        self.log = []
        self.lights = startup_light_calc.LightOps(self)
        self.areas = startup_area.AreaOps(self)
        self.places = startup_place_light.PlaceOps(self)

    def _stand_in(self, uc, pc, size, user):
        from unicorn import arm_const as A
        self.log.append(STAND_INS[pc] + '%x' % ((uc.reg_read(A.UC_ARM_REG_R0) - startup_light_calc.OBJECTS) // 0x200))
        uc.reg_write(A.UC_ARM_REG_R0, 0)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _instance(self, which):
        o = self.render.orig
        if which == 4:
            return o.resload.instance
        s, p = o.u32(SINGLETON), o.u32(FILTERS)
        return o.u32(s + (0x2BE4, 0x2C2C, 0x2C30)[which]) if which < 3 else o.u32(o.u32(p + 0x10)) if p else 0

    def _place(self, name):
        o, off = self.render.orig, int(name[1:], 16)
        if name[0] == 'k':
            return o.u32(o.u32(LIGHT) + 0xF9C + 4 * off) + 0x71
        if name[0] == 'c':
            return o.u32(o.u32(o.u32(o.u32(o.u32(LIGHT) + 0xF9C + 4 * off) + 4) + 8)) + 0x29
        if name[0] == 'n':
            return o.u32(HOLDER) + off
        if name[0] == 'a':
            return o.u32(o.u32(o.u32(o.u32(o.u32(o.u32(FILTERS) + 0x10) + 0xC) + 0x14) + 4)) + off
        if name[0] == 'x':
            return SCROLLS + off
        p = o.u32(FILTERS)
        f = o.u32(p + 0x10) if p else 0
        if name == 'f39':
            return o.u32(f + 8) + 0x39
        if name[0] == 'g':
            return o.u32(o.u32(self._instance(3) + 0x20)) + off
        return {'s': o.u32(SINGLETON), 'h': o.u32(CULLING), 'l': o.u32(LIGHT), 'f': f, 'p': p, 'e': o.u32(ENGINE)}[name[0]] + off

    def _line(self):
        o, w = self.render.orig, self.render._words
        h = lambda *v: ','.join('%x' % x for x in v)
        s, b, u = o.u32(SINGLETON), o.u8, o.u32
        out = ''.join(';' + e for e in self.log)
        self.log = []
        anim = o.resload.anim
        f = u(u(FILTERS) + 0x10) if u(FILTERS) else 0
        out += '/' + (anim.animator_line(u(f + 0xC)) if f and u(f + 0xC) else '')
        out += '/' + h(u(s + 0x28CC), b(s + 0x29E5), b(s + 0x2C1B), b(u(s + 0x28EC) + 0x8C)) + ',' + w(s + 0x29E8, 3) + ',' + w(s + 0x29F4, 1)
        index = lambda p: (p - s - 0x70) // 8 if p else 0xFFFFFFFF
        out += '/' + h(u(s + 0x5C))
        for i in range(u(s + 0x5C)):
            p = u(u(s + 0x64) + 4 * i)
            out += ',' + h(index(p), u(p), b(p + 4))
        free = u(s + 0x68)
        for _ in range(5):
            out += ',' + h(index(free))
            free = u(free)
        instances = [m for m in map(self._instance, range(5)) if m]
        for m in instances:
            out += ',' + h(index(u(m + 0x4C)))
        out += ',' + h(u(s + 0x1870))
        for i in range(u(s + 0x1870)):
            out += ',' + h(u(u(s + 0x1878) + 4 * i))
        c = u(CULLING)
        if c:
            out += '/' + h(b(c + 0xB848), b(c + 0xB8C4), b(c + 0xB8C5), u(c + 0xB8C8), b(c + 0xB904)) + ',' + w(c + 0xB84C, 30)
            for k in range(2):
                a = c + 0x10 + 0x5C1C * k
                out += '/' + h(*[b(a + i) for i in (0x78, 0x79, 0x7C, 0x7D, 0x1604, 0x1605, 0x1608, 0x1609)], u(a + 0x5C18))
                for i in range(u(a + 0x80)):
                    out += ',' + h(u(u(a + 0x88) + 0x70 * i + 0x4C))
                if b(a + 0x79) == 0 or u(a + 0x5C18):
                    out += ',' + w(a, 30) + ',' + w(a + 0x158C, 30)
            for m in instances:
                if u(m + 0x13C) < 0x80000000:
                    out += '/' + o.resload.cull.holder(m, u(m + 0x13C))
        for m in instances:
            out += '/' + o.resload.cull.state(m) + '/' + o.resload.pose.placed(m)
        g = u(LIGHT)
        if g:
            out += '/' + h(*[b(g + i) for i in (0xFA6, 0xFA9, 0xFAA, 0xFAB)], u(g + 0xF78)) + ',' + w(g + 0xF88, 1)
            v = u(g + 0x50)
            out += ',' + h(b(v), b(v + 1)) + ',' + w(v + 4, 26)
            rows = u(u(g + 0x74))
            for i in range(51):
                e, q = u(g + 0x10) + 0x278 * i, g + 0x284 + 0x38 * i
                on = sum(b(rows + (i << 8) + 0x20 * k + 0x1C) << k for k in range(8))
                out += ',' + h(b(q + 0x15), b(q + 0x16), on, b(e), u(e + 0x168), u(e + 0x16C), u(e + 0x234))
            n = u(HOLDER)
            if n:
                out += '/' + w(n + 0x14, 16)
                for i in range(4):
                    out += ',' + h(*[b(u(g + 0x18) + 0x218 * i + k) for k in range(5)])
                for i in range(u(n + 0x54)):
                    e = u(u(n + 0x5C) + 4 * i)
                    out += ',' + h(u(e + 0x7C), b(e + 0x88), b(e + 0x89), b(e + 0x8A)) + ',' + w(u(e + 4) + 0x38, 1)
        if u(FILTERS):
            f = u(u(FILTERS) + 0x10)
            m = u(f)
            out += '/' + h(u(f + 0x10), u(f + 0x18), u(f + 0x1C), b(f + 0x34), b(f + 0x35), u(u(f + 8) + 0x39)) + ',' + w(f + 0x20, 1) + ',' + w(f + 0x28, 3)
            out += ',' + h(u(m + 0x164), b(m + 0x30)) + ',' + w(m + 0x74, 3) + ',' + w(m + 0x80, 12)
            states = u(m + 0x20)
            for i in range(u(states + 4)):
                e = u(states) + 0x154 * i
                out += ',' + h(struct.unpack('<H', o.o.read(e, 2))[0]) + ',' + w(e + 0xF8, 2) + ',' + w(e + 0x110, 2)
        return out

    def _fogs(self):
        o = self.render.orig
        envs = o.u32(o.u32(LIGHT) + 0x18)
        line = lambda e: ','.join(['%x' % o.u8(e + k) for k in range(5)] + ['%x' % v for v in struct.unpack('<132I', o.o.read(e + 8, 0x210))])
        out, n = '/'.join(line(envs + 0x218 * i) for i in range(4)), o.u32(HOLDER)
        for i in range(o.u32(n + 0x54)):
            e = o.u32(o.u32(n + 0x5C) + 4 * i)
            source = o.u32(e + 4)
            out += '|%x,' % o.u8(e + 0x8A) + self.render._words(e + 0x14, 1)
            if o.u32(e + 0x14) in (0, 0x80000000):
                out += ',' + self.render._words(e + 0x8C, 2)
            out += ',' + self.render._words(source + 0x30, 2) if source else ''
        return out

    def op(self, kind, words):
        o = self.render.orig
        put, u = o.put, o.u32
        if kind in startup_light_calc.OPS:
            return self.lights.op(kind, words)
        if kind in startup_area.OPS:
            return self.areas.op(kind, words)
        if kind in startup_place_light.OPS:
            return self.places.op(kind, words)
        x = [int(v, 16) for v in words] if kind != 'rcp' else []
        s, g, n = u(SINGLETON), u(LIGHT), u(HOLDER)
        if kind == 'rcon':
            from unicorn import UC_HOOK_CODE
            o.call(STATICS, [])
            o.call(LOWEST_INIT, [])
            for a in STAND_INS:
                o.until.add(a)   # answered below, not a stop
                o.uc.hook_add(UC_HOOK_CODE, self._stand_in, None, a, a)
        elif kind == 'rcall':
            o.call(CALC, [s, x[0]])
            return self._line()
        elif kind == 'rcnum':
            return '%x' % o.call(COLOR_NUMBER, [g])
        elif kind == 'rchand':
            o.call(HAND_OVER, [u(CULLING)])
            return self._line()
        elif kind == 'rcp':
            o.o.write(self._place(words[0]), int(words[2], 16).to_bytes(4, 'little')[:int(words[1], 16)])
        elif kind == 'rcshow':
            o.call(SET_SHOWN, [self._instance(x[0]), x[1]])
        elif kind == 'rcinst':
            m = self._instance(x[0])
            put(m + 0x13C, x[1])
            put(m + 0x164, x[2])
            put(m + 0x154, x[3])
            if x[1] < 0x80000000:
                o.resload.cull.unset(x[1])
        elif kind == 'rcslot':
            p = u(self._instance(x[0]) + 0x4C)
            put(p, 0)
            o.o.write(p + 4, bytes([x[1]]))
            put(self._instance(x[0]) + 0x4C, 0)
        elif kind == 'rclist':
            m, head = self._instance(x[0]), s + 0x288C
            node, last = u(u(m + 0x64) + 4 * x[1]) + 4, u(head)
            put(node, last)
            put(node + 4, head)
            put(last + 4, node)
            put(head, node)
            put(head + 8, u(head + 8) + 1)
        elif kind == 'rcrow':
            o.o.write(u(u(g + 0x74)) + (x[0] << 8) + 0x20 * x[1] + 0x1C, b'\1')
        elif kind == 'rcscene':
            put(u(ENGINE) + 0x28, PARTS if x[0] else 0)
        elif kind == 'rcf74':
            put(PARTS + 0x100 + 8, PARTS + 0x140 if x[0] >= 2 else 0)
            put(PARTS + 0x144, x[1])
            put(g + 0xF74, PARTS + 0x100 if x[0] else 0)
        elif kind == 'rcsc':
            light = u(g + 0xF9C)
            a, b = LISTS, LISTS + 0x60
            o.o.write(a, bytes(0xC0))
            o.o.write(b, struct.pack('<4I', 1, 0, b + 0xC, u(u(u(light) + 8) + 4)))
            q = g + 0x284 + 0x38 * x[0]
            put(q, (0, u(light), u(light + 4), a, b)[x[1]])
            o.o.write(q + 0x14, bytes([x[2]]))
            o.o.write(q + 0x16, bytes([x[3], x[4]]))
            o.o.write(q + 8, struct.pack('<3I', *x[5:8]))
            o.o.write(q + 0x18, struct.pack('<4I', *x[8:12]))
        elif kind == 'rclink':
            x += [0, 0]
            put(PARTS + 0x200 + 0x14, 0 if x[0] == 2 else PARTS + 0x240)
            put(PARTS + 0x200 + 0x28, 0 if x[0] == 3 else PARTS + 0x2C0)
            put(PARTS + 0x2C4, x[1])
            o.o.write(PARTS + 0x242 + 0x40, struct.pack('<H', x[2] & 0xFFFF))
            put(LINK, PARTS + 0x200 if x[0] else 0)
        elif kind == 'rcmode':
            put(PARTS + 0x318, 0 if x[0] == 2 else PARTS + 0x340)
            put(PARTS + 0x340 + 0x10C, x[1])
            put(PLAY, PARTS + 0x300 if x[0] else 0)
            vtable = PARTS + 0x480
            put(vtable + 8, ANSWERS[x[2] == 3])
            put(PARTS + 0x4C0, vtable)
            put(PARTS + 0x500 + 0x44, PARTS + 0x4C0 if x[2] >= 2 else 0)
            put(GAME, PARTS + 0x500 if x[2] else 0)
        elif kind == 'rcfil':
            put(u(FILTERS) + x[0], u(u(FILTERS) + 0x10) if x[1] else 0)
        elif kind == 'rcplay':
            a = u(u(u(FILTERS) + 0x10) + 0xC)
            put(u(a + 0x14) + 4, u(u(a + 8) + 4 * x[0]))
        elif kind == 'rcentry':
            i = x[0]
            e, source = n + 0x68 + 0x94 * i, SOURCES + 0x40 * i
            o.o.write(e, bytes(0x94))
            put(e + 4, source)
            put(e + 0x10, LOWEST)
            o.o.write(e + 0x70, bytes([x[1]]))
            o.o.write(e + 0x78, struct.pack('<4I', *x[2:6]))
            o.o.write(e + 0x88, bytes(x[6:9]))
            o.o.write(source + 0x29, bytes([x[9]]))
            o.o.write(source + 0x2C, bytes(x[10:13]))
            put(source + 0x38, x[13])
            put(u(n + 0x5C) + 4 * i, e)
            put(n + 0x54, i + 1)
        elif kind == 'rcfogof':
            o.o.write(SOURCES + 0x40 * x[0] + 0x28, bytes([x[1]]))
            o.o.write(SOURCES + 0x40 * x[0] + 0x30, struct.pack('<2I', *x[2:4]))
        elif kind in ('rcheight', 'rcpin'):
            e = u(u(n + 0x5C) + 4 * x[0])
            put(e + 0x10, x[1])
            if kind == 'rcpin':
                put(e + 0x14, x[2])
                o.o.write(e + 8, struct.pack('<2I', *x[3:5]))
                o.o.write(e + 0x8C, struct.pack('<2I', *x[5:7]))
        elif kind == 'rcstep':
            e = u(u(n + 0x5C) + 4 * x[0])
            o.o.write(e + 0x8A, b'\0')
            o.call(FOLLOW, [e])
            return self._fogs()
        elif kind == 'rcfog':
            return self._fogs()
        elif kind == 'rcblank':
            for i in range(4):
                o.o.write(u(g + 0x18) + 0x218 * i + 5, bytes(3))
            for i in range(u(g + 0x54)):
                o.o.write(u(g + 0x50) + 0x6C * i + 2, bytes(2))
        elif kind == 'rcfogs':
            source, inverse = PARTS + 0x600, PARTS + 0x640
            o.o.write(source, bytes(0x28) + bytes([x[1], x[2], 0, 0, *x[3:6], 0]) + struct.pack('<3I', *x[6:9]))
            m = [struct.unpack('<I', struct.pack('<f', i - 7.5))[0] for i in range(16)]
            m[10], m[11], m[14], m[15] = x[11:15]
            o.o.write(inverse, struct.pack('<16I', *m))
            kept = o.o.read(g + 0x10 + 0x58, 8)
            o.o.write(g + 0x10 + 0x58, struct.pack('<2I', *x[9:11]))
            o.call(WRITE_FOG, [source, g + 0x10, x[0], inverse])
            o.o.write(g + 0x10 + 0x58, kept)
            return self._fogs()
        elif kind == 'rcgone':
            put((LIGHT, HOLDER, FILTERS, CULLING, g + 0xF9C, n + 0x10)[x[0]], 0)
        elif kind == 'rcnull':
            if x[0] == 2:
                put(u(u(u(u(u(FILTERS) + 0x10) + 0xC) + 0x14) + 4), 0)
            else:
                put(u(s + 0x64) + 4 * x[1] if x[0] else n + 0x68 + 0x94 * x[1] + 4, 0)
        elif kind == 'rcents':
            o.o.write(u(g + 0x98), struct.pack('<8I', *[g + 0xA4 + 0x38 * (7 - i) for i in range(8)]))
            put(g + 0x90, x[0])
            for i in range(8):
                if i not in self.lights.entries:
                    o.o.write(g + 0xA4 + 0x38 * i + 8, bytes(0x30))
        elif kind == 'rcwire':
            put(n + 0x10, g + 0x10)
        return '-'
