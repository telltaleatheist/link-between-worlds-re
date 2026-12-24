"""What a new area changes (area_change.cpp, and an animator's plays, model_animator.cpp), after 'rlight' and 'rqfill';
area_ops.h is our side. Used with startup_light_calc.py's color sets, lists, entries, environments and 'rqarea', and
startup_calc_draw.py's 'rcents'. Every value is a hexadecimal word, a float its bits; an environment is one of the pool's
(0 to 9) or one the file fills by its kind (10 to 12); a filter is one of ours (0 to 3), the holder's own (4) or one of its
two (5, 6).

What sets the scene (nothing compared):
  'rynew'              the objects below made, the pool's and the file's environments reset, the three in use the file's
  'rymake k path'      our filter k made and set up in the task's heap, for its model's instance
  'ryanim k n'         filter k given an animator of n plays for the same animations
  'ryp name off n v'   n bytes at an offset: o<i> entry i / 2's object at +0x24, or at +0x20 for an odd i; e<i> entry i; l the
                       lights; d<i> color set i's number (+0x04); a the asset singleton; g the engine
                       singleton's byte at +0x25; v<i> environment i; f<k> filter k,
                       n<k> its animator, t<k> that one's table (off the place; v 1 the animation's record taken away, 0 the
                       entry), s<k> its steps, q<k> slot off's +0x10, r<k> slot off's count of targets, p<k> play off's
                       +0x24 (8 on: the second array's), u<k> a byte of animation off >> 8's record in the file
                       w<k> slot off's count of frames, j<k> animation off's count of targets; k color list off's count
  'ryf74 i'            the entry shown (ff none)
  'ryuse k i'          the environment of kind k in use (ff none)
  'rytext c|p i name'  environment i's color set or post effect
  'ryread i list n'    environment i reset and filled from entry n of a list of the file's (0x001B8290), its kind the entry's
  'ryactors k', 'ryactor i id p m'   the actors' object, or none; actor i's number, with no +0x2D0 (p 0), one whose +0x22 is
                       m (1), or of the class whose slot +0x68 is told of the lights (2)
  'rypair k p id'      our filter k's instance's world pair (p 0 none), naming the actor id
  'rylink k x y z'     Link's object there but for what k says: 0 all there, 1 none, 2 no +0x10, 3 no model, 4 no +0x604, 5 no
                       +0x28 of that, 6 no place; and his place
  'ryhis i j id'       his model's instance, +0x604's, and +0x620
  'ryslot s p i'       his slot s at +0x630 (p 0 none) and its instance
  'ryeye k x y z'      the play camera: none (0), without a view (1), or with this eye (2)
  'ryroom k v'         the object at 0x00709DF8 (k 0 none) and its room's kind
  'ryfil off k'        the filters' holder's word: a filter, or none (ff)
  'rygone i'           0 the lights, 1 the render singleton, 2 the filters' holder, 3 the engine singleton, taken away; 4 the list
                       of the model instances emptied
  'ryfull'             the filters' heap filled

What calls (compared: everything the calls can write):
  'rycall f a b'       0 0x0016B5B8 for the area a over b frames; 1 to 4 0x0027355C, 0x00271AB8, 0x00271D94, 0x00272C20; 5
                       0x0016B8DC; 6 0x00270784 over a frames; 7 0x003879FC of object a; 8 0x002706E0 over a frames
  'ryshow path n c v'  0x0027033C over n frames, with the color v (c 1) or none; the path @: the very text of filter 5's file
  'ryplay k n q ..'    0x001696F8 of filter k's animator over n frames, +0x58 q (100: a count of -1; 200: as Link's states ask, and what it answers left out); six words for each
                       animation asked for
  'ryseen'             the same line, with nothing called
"""
import struct

import arm_original
import startup_anim
import startup_light_calc

OPS = ('rynew', 'rymake', 'ryanim', 'ryp', 'ryf74', 'ryuse', 'rytext', 'ryread', 'ryactors', 'ryactor', 'rypair', 'rylink', 'ryhis', 'ryslot',
       'ryeye', 'ryroom', 'ryfil', 'rygone', 'ryfull', 'rycall', 'ryshow', 'ryplay', 'ryseen')
LIGHT, ASSETS, FILTERS, SINGLETON, ENGINE, LINK, PLAY, ROOM, ACTORS = (0x0070BB18, 0x0070BC60, 0x0070BB80, 0x0070B960, 0x00712468,
                                                                      0x0070FB60, 0x00708998, 0x00709DF8, 0x00706E20)
RESET, NEW, MAKE_FILTER, SET_UP, MAKE_ANIMATOR, SET_ANIMATION, SET_UP_ANIMATOR = (0x001B8B1C, 0x0010BAB4, 0x0016D9C0, 0x0016CF38, 0x0016A2FC,
                                                                                  0x0016A2A4, 0x0016A02C)
CALLS = (0x0016B5B8, 0x0027355C, 0x00271AB8, 0x00271D94, 0x00272C20, 0x0016B8DC, 0x00270784, 0x003879FC, 0x002706E0)
SHOW, PLAY_ANIMATIONS, LIGHTS_NUMBER, SAFE_STRING = 0x0027033C, 0x001696F8, 0x00588C58, 0x006F5988
FILE_ROOT, LIST_BY_KEY, ENTRY_BY_INDEX, READ = 0x003C7A20, 0x00560EF8, 0x005610A8, 0x001B8290
ANSWERS = (0x0010B3E4, 0x00109494)     # mov r0, #0 or #1, then bx lr
AT, SIZE = 0x2D000000, 0x44000         # this module's own memory
(WORLD, PLACES, ACTOR, INFO, PAIRS, LINK_AT, PLAYER, MODEL, PART604, PART28, SLOTS, PLACE, CAMERA, VIEW, ROOM_AT, VTABLES, NAME, REQUEST) = (
    AT, AT + 0x3E000, AT + 0x3E100, AT + 0x40200, AT + 0x40500, AT + 0x40600, AT + 0x40700, AT + 0x40E00, AT + 0x40F00, AT + 0x41000, AT + 0x41100,
    AT + 0x41200, AT + 0x41300, AT + 0x41400, AT + 0x41700, AT + 0x41800, AT + 0x41900, AT + 0x41A00)
STRINGS = (0x04, 0x50, 0x9C, 0xE8, 0x134, 0x180, 0x1CC, 0x218, 0x264, 0x2B0, 0x2FC)   # an environment's


class AreaOps:
    def __init__(self, draw):
        self.draw, self.render = draw, draw.render
        self.made, self.ready = [0] * 4, False

    def _env(self, i):
        o = self.render.orig
        a = o.u32(ASSETS)
        return a + 0x28 + 0x620 * i if i < 0x10 else o.u32(a + 0x10 + 4 * (i - 0x10))

    def _object(self, i):
        return startup_light_calc.OBJECTS + 0x200 * i

    def _filter(self, k):
        u = self.render.orig.u32
        return self.made[k] if k < 4 else u(u(FILTERS) + 0x10 + 4 * (k - 4))

    def _instance(self, k):
        return 0 if k == 0xFF else self.render.orig.u32(self.made[k])

    def _animator(self, a):
        o, w = self.render.orig, self.render._words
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
        return out + startup_anim.told(o)

    def _filter_text(self, f):
        o, w = self.render.orig, self.render._words
        out = w(f, 14)
        if o.u32(f):
            out += ';' + o.resload.cull.state(o.u32(f))
        if o.u32(f + 0xC):
            out += ';' + self._animator(o.u32(f + 0xC))
        return out

    def _line(self):
        o, w = self.render.orig, self.render._words
        u, b = o.u32, o.u8
        lights = self.draw.lights
        out, g = lights._changed() if u(LIGHT) else '', u(LIGHT)
        if g:
            place = lambda p: 'n' if not p else '%x' % ((p - g - 0xA4) // 0x38)
            out += ' L%s,%x,%s,' % (place(u(g + 0xF74)), b(g + 0xF95), place(u(g + 0xF98))) + w(g + 0xF7C, 3)
            for i in sorted(lights.entries):
                for p in (self._object(2 * i), self._object(2 * i + 1)):
                    out += '|%x,%x,' % (b(p + 0xA0) | b(p + 0xA1) << 8, b(p + 0xA2)) + w(p + 0x58, 18)
        a = u(ASSETS)
        if a:
            out += ' A' + w(a + 0x3D68, 3) + ',' + w(a + 0x7AE0, 38)
        p = u(FILTERS)
        if p:
            out += ' H' + w(p + 0x10, 5)
            out += ''.join(' F' + self._filter_text(self._filter(k)) for k in (4, 5, 6) if self._filter(k))
        return out + ''.join(' M' + self._filter_text(f) for f in self.made if f)

    def _set_up(self):
        o = self.render.orig
        put, write = o.put, o.o.write
        o.map(AT, SIZE)
        write(AT, bytes(SIZE))
        put(WORLD + 0x3DBC0, PLACES)
        put(WORLD + 0x3DBC8, PLACES + 0x20)
        for k in range(2):
            put(VTABLES + 0x80 * k, ANSWERS[k])
            put(VTABLES + 0x80 * k + 0x2C, LIGHTS_NUMBER)
            put(VTABLES + 0x80 * k + 0x68, ANSWERS[0])
        a = o.u32(ASSETS)
        for i in range(13):
            e = self._env(i if i < 10 else i + 6)
            o.call(RESET, [e])
            write(e + 0x581, bytes([0 if i < 10 else i - 10]))
            if i >= 10:
                put(a + 0x3D68 + 4 * (i - 10), e)

    def _place(self, name, off):
        o, i = self.render.orig, int(name[1:] or '0', 16)
        u, g = o.u32, o.u32(LIGHT)
        animator = lambda: u(self._filter(i) + 0xC)
        return {'o': lambda: self._object(i) + off, 'e': lambda: g + 0xA4 + 0x38 * i + off, 'l': lambda: g + off,
                'd': lambda: g + 0x284 + 0x38 * i + 4, 'a': lambda: u(ASSETS) + off, 'v': lambda: self._env(i) + off, 'g': lambda: u(ENGINE) + 0x25,
                'f': lambda: self._filter(i) + off, 'n': lambda: animator() + off, 't': lambda: u(animator() + 8) + 4 * off,
                's': lambda: u(animator() + 0xA0) + 2 * off, 'k': lambda: u(ASSETS) + 0x7AC0 + 8 * off, 'w': lambda: u(animator() + 0x94) + 0x14 * off + 0xC,
                'j': lambda: u(u(animator() + 8) + 4 * off) + 0xC, 'q': lambda: u(animator() + 0x94) + 0x14 * off + 0x10,
                'r': lambda: u(animator() + 0x94) + 0x14 * off + 4,
                'p': lambda: u(animator() + (0x20 if off >= 8 else 0x14)) + 0x28 * (off & 7) + 0x24,
                'u': lambda: u(u(u(animator() + 8) + 4 * (off >> 8))) + (off & 0xFF)}[name[0]]()

    def _name(self, text):
        self.render.orig.o.write(NAME, struct.pack('<2I', SAFE_STRING, NAME + 8) + text.encode() + b'\0')
        return NAME

    def op(self, kind, words):
        o, r = self.render.orig, self.render
        put, u, write = o.put, o.u32, o.o.write
        x = [int(v, 16) for v in words] if kind not in ('ryp', 'rymake', 'rytext', 'ryread', 'ryshow') else []
        g, a, p = u(LIGHT), u(ASSETS), u(FILTERS)
        call = lambda pc, args, floats=(): r._in_heap(lambda: o.call(pc, args, floats=list(floats), budget=startup_light_calc.BUDGET))
        if kind == 'rynew':
            self._set_up()
        elif kind == 'rymake':
            k = int(words[0], 16)

            def make():
                f = o.call(MAKE_FILTER, [o.call(NEW, [0x38])])
                o.call(SET_UP, [f, self._name(words[1]), r.heap], budget=startup_light_calc.BUDGET)
                return f
            self.made[k] = r._in_heap(make)[0]
        elif kind == 'ryanim':
            f = self._filter(x[0])
            old = u(f + 0xC)

            def make():
                n = o.call(MAKE_ANIMATOR, [o.call(NEW, [0xA8]), u(old + 4), 0, x[1]])
                for i in range(u(old + 4)):
                    o.call(SET_ANIMATION, [n, i, u(u(old + 8) + 4 * i)])
                o.call(SET_UP_ANIMATOR, [n, 0xFFFFFFFF, 0xFFFFFFFF, u(f)], budget=startup_light_calc.BUDGET)
                return n
            put(f + 0xC, r._in_heap(make)[0])
        elif kind == 'ryp':
            off, n, v = (int(w, 16) for w in words[1:])
            at = self._place(words[0], off)
            if words[0][0] == 't' and v:
                at, v = u(at), 0
            if words[0][0] == 'n' and off == 0xA4:
                v = startup_anim.effects(o)
            write(at, v.to_bytes(4, 'little')[:n])
        elif kind == 'ryf74':
            put(g + 0xF74, 0 if x[0] == 0xFF else g + 0xA4 + 0x38 * x[0])
        elif kind == 'ryuse':
            put(a + 0x3D68 + 4 * x[0], 0 if x[1] == 0xFF else self._env(x[1]))
        elif kind == 'rytext':
            at = self._env(int(words[1], 16)) + (0x2B0 if words[0] == 'c' else 0x2FC)
            write(u(at + 4), (words[2] if len(words) > 2 else '').encode() + b'\0')
        elif kind == 'ryread':
            e, n = self._env(int(words[0], 16)), int(words[2], 16)
            root, entries, entry = REQUEST + 0x80, REQUEST + 0x88, REQUEST + 0x90
            o.call(RESET, [e])
            write(e + 0x581, b'\xff')
            o.call(FILE_ROOT, [root, u(u(a + 0x7CA8) + 0x14)])
            write(NAME, words[1].encode() + b'\0')
            if not (o.call(LIST_BY_KEY, [root, entries, NAME]) and o.call(ENTRY_BY_INDEX, [entries, entry, n])):
                raise ValueError('no entry %d of %s' % (n, words[1]))
            call(READ, [e, entry])
        elif kind == 'ryactors':
            put(ACTORS, WORLD if x[0] else 0)
        elif kind == 'ryactor':
            at = ACTOR + 0x400 * x[0]
            put(PLACES + 4 * x[0], at)
            put(at, VTABLES + 0x80 * (x[2] == 2))
            put(at + 0x2CC, x[1])
            write(INFO + 0x40 * x[0] + 0x22, bytes([x[3]]))
            put(at + 0x2D0, INFO + 0x40 * x[0] if x[2] else 0)
            put(at + 0x54, 0xFFFFFFFF)
        elif kind == 'rypair':
            put(PAIRS + 0x20 * x[0] + 4, x[2])
            put(self._instance(x[0]) + 0x54, PAIRS + 0x20 * x[0] if x[1] else 0)
        elif kind == 'rylink':
            put(LINK_AT + 0x10, 0 if x[0] == 2 else PLAYER)
            put(PLAYER + 0x600, 0 if x[0] == 3 else MODEL)
            put(PLAYER + 0x604, 0 if x[0] == 4 else PART604)
            put(PART604 + 0x28, 0 if x[0] == 5 else PART28)
            put(LINK_AT + 0x1C, 0 if x[0] == 6 else PLACE)
            write(PLACE, struct.pack('<3I', *x[1:4]))
            put(LINK, 0 if x[0] == 1 else LINK_AT)
        elif kind == 'ryhis':
            put(MODEL + 0x10, self._instance(x[0]))
            put(PART28 + 8, self._instance(x[1]))
            put(PLAYER + 0x620, x[2])
        elif kind == 'ryslot':
            put(SLOTS + 8 * x[0] + 4, self._instance(x[2]))
            put(PLAYER + 0x630 + 4 * x[0], SLOTS + 8 * x[0] if x[1] else 0)
        elif kind == 'ryeye':
            write(VIEW + 0x1B0, struct.pack('<3I', *x[1:4]))
            put(CAMERA + 0x18, 0 if x[0] == 1 else VIEW)
            put(PLAY, CAMERA if x[0] else 0)
        elif kind == 'ryroom':
            write(ROOM_AT + 0x18, bytes([x[1]]))
            put(ROOM, ROOM_AT if x[0] else 0)
        elif kind == 'ryfil':
            put(p + x[0], 0 if x[1] == 0xFF else self._filter(x[1]))
        elif kind == 'rygone':
            if x[0] == 4:
                put(u(SINGLETON) + 0x54, u(SINGLETON) + 0x50)
            else:
                put((LIGHT, SINGLETON, FILTERS, ENGINE)[x[0]], 0)
        elif kind == 'ryfull':
            heap = u(p + 0x58)
            room = lambda: o.call(u(u(heap) + 0x3C), [heap, 4])
            for size in (0x1000, 0x100, 0x10, 4):
                while room() >= size:
                    o.call(0x0010CF28, [size, heap, 4])
        elif kind == 'rycall':
            f = x[0]
            args = {0: lambda: [g, x[1]], 5: lambda: [g], 6: lambda: [p, x[1]], 8: lambda: [p, x[1]], 7: lambda: [self._object(x[1])]}.get(f, lambda: [a])()
            call(CALLS[f], args, [x[2]] if f == 0 else [])
            return self._line()
        elif kind == 'ryshow':
            n, c, v = (int(w, 16) for w in words[1:])
            put(NAME + 0x100, v)
            if words[0] == '@':
                write(NAME, struct.pack('<2I', SAFE_STRING, u(u(self._filter(5) + 4) + 0x28)))
            else:
                self._name(words[0])
            call(SHOW, [p, NAME, NAME + 0x100 if c else 0, n])
            return self._line()
        elif kind == 'ryplay':
            n = (len(x) - 3) // 6
            write(REQUEST, struct.pack('<iII', -1 if x[2] >> 8 & 1 else n, 3, REQUEST + 0xC) + struct.pack('<%dI' % len(x[3:]), *x[3:]))
            write(REQUEST + 0x54, struct.pack('<IB', x[1], x[2] & 0xFF))
            animator = u(self._filter(x[0]) + 0xC)
            got = call(PLAY_ANIMATIONS, [animator, REQUEST])[0]
            return '%s %s' % ('-' if x[2] >> 9 else '%x' % got, self._animator(animator))
        elif kind == 'ryseen':
            return self._line()
        return '-'
