"""A place's light made ready and dropped (place_light.cpp, scene_env.cpp), after startup_area.py's 'rynew'; place_light_ops.h
is our side. Used with startup_area.py's 'ry' ops and startup_light_calc.py's 'rq' ones. Every value is a hexadecimal word;
an environment is 0 to 2 the file's kinds, 10 to 19 the first pool's, 20 to 29 the second's.

What sets the scene (nothing compared):
  'rjmap'              the object at 0x0070C8E0 with the player's Mapdata read into it (0x004AB7F0); every environment reset
  'rjnomap k'          no such object (k 0), or its kind 0 with no rows (1)
  'rjon'               the stack's leftovers that a cleared row keeps read as 0 from here on, as ours are
  'rjp name off n v'   n bytes at an offset: v<i> environment i, l the lights, e<i> the lights' entry i (8 and 9 the two at +0xEFC),
                       a the asset singleton, h the filters' holder, n the fogs' holder, g<k> light k, d<i> entry i's object at +0x20,
                       p<i> the one at +0x24, i<k> list k
  'rjitem set'         a list of lights taken from the free ones into the array at +0x7C, filled (its flag bit 0), and the color set
                       `set`'s (ff none); 'rjitem null': a null in the array
  'rjnums i v ..'      environment i's numbers
  'rjtext i s text'    environment i's string s: 0 its name, 1 to 3 "ch0" on, 4 to 6 "bg0" on, 7 and 8 its fogs, b "dlgt"
  'rjfile hex'         SceneEnv.byaml's bytes are these from now on
  'rjuse k i'          environment i the one of kind k in use (ff none)
  'rjheld a b c'       the items in the three places of the Player's +0x694 (startup_area.py's 'rylink' makes him)
  'rjroom n'           the number of the room the world is in (its kind: 'ryroom')
  'rjheap n'           the "LightHeap" in use filled but for n bytes
  'rjshown i'          the entry shown (ff none; 8 and 9 the two)
  'rjdemo d'           a demo running, or none
  'rjlink k b'         Link's object: none (0), with no +0x14 (1), or with b at its +0xC0 (2)
  'rjgone w'           taken away: 0 the lights, 1 the fogs' holder, 2 the filters' holder, 3 the filters' heap, 4 the "LightHeap" to
                       come, 5 the file's kind 1 environment out of use, 6 the lights' free entries, 7 the engine singleton, 8 the fogs'
                       free entries, 9 the resource root, a a null among the fogs, b the first fog's file, c a light,
                       d the 'any' device's leave to be asked
  'rjfull n'           the heap the files are loaded in has n bytes left
  'rjrow k n [name]'   the name of that row of Mapdata, or none

What calls (compared: 'rycall''s line, then what is below):
  'rjset'              0x00271494
  'rjkind k n'         0x002722F8 for the room n of the kind k
  'rjstage k n'        0x0027170C
  'rjleave w'          0x00271360 (w 2), or 0x002738C0 with w
  'rjarea a'           0x0016A91C
  'rjfog number name'  0x0050419C ('=': the very text of the first fog's file; '-': 0x005044B8)
  'rjload name'        0x0016B2E4: a file or none
  'rjdev i path'       0x001E0B94: the 'any' device, a record's, or none
  'rjgive e k v ..'    0x001B78E0 on entry e: set k, the lights of +0xF6C, the color
  'rjenv i j'          0x00272128 with environment i's name and environment j for the one like it (ff none)
  'rjfade k'           0x0026FB30
  'rjdull e name'      0x001B7070 on entry e with the light file, each light in it of a kind the game leaves out
  'rjsets a'           0x00270E38 for the area a
  'rjnear k a name'    0x0016B110: set k of the area a given the file's lights ('=': the very text of the first list's file)
  'rjlight e k w'      0x001B7660 on entry e: set k, the lights of +0xF6C (w 0), +0xF70 (1) or of item w - 10
  'rjstep e n'         0x001B74C0 on entry e, n times
  'rjdark e [1]'       0x0039A96C on entry e's object at +0x20, the light singleton gone (1); 'rjread e': 0x0039ADF0
  'rjhas k'            0x00556A44: whether Link has the item k in one of the three places
Link in another room, on the stage of startup_light_calc.py's 'rqmap':
  'rjrooms u ..'       its rooms are these: each one's "UNQ", with no area; 'rjfar v': the render singleton's byte +0x2C1F
  'rjgo u n'           0x002724E0 for the room of that "UNQ" and number
  'rjplaces' 'rjstart u'  0x00272E30, and 0x00272FA4 for that "UNQ", by themselves
  'rjturn n a'         0x0016B444 for the room n and the area a
"""
import struct

import arm_original
import startup_area
import startup_light_calc

OPS = ('rjmap', 'rjnomap', 'rjon', 'rjp', 'rjitem', 'rjnums', 'rjtext', 'rjfile', 'rjshown', 'rjdemo', 'rjlink', 'rjgone', 'rjfull', 'rjrow', 'rjload', 'rjset', 'rjkind', 'rjstage', 'rjleave',
       'rjarea', 'rjfog', 'rjdev', 'rjgive', 'rjenv', 'rjfade', 'rjuse', 'rjheld', 'rjroom', 'rjheap', 'rjdull', 'rjsets', 'rjnear', 'rjlight', 'rjstep', 'rjdark', 'rjread', 'rjhas',
       'rjrooms', 'rjfar', 'rjgo', 'rjplaces', 'rjstart', 'rjturn')
LIGHT, ASSETS, FILTERS, HOLDER, MAP, ENGINE, ROOT, DEMO, LINK = (0x0070BB18, 0x0070BC60, 0x0070BB80, 0x0070B9E8, 0x0070C8E0, 0x00712468, 0x00712538,
                                                                 0x0070A210, 0x0070FB60)
RENDER = 0x0070B960
MAKE_KIND, READ_MAPDATA, RESET, MAKE_LIST, NEW, SAFE_STRING = (0x001BC1BC, 0x004AB7F0, 0x001B8B1C, 0x00270DFC, 0x0010CF28, 0x006F5988)
ROW, CURRENT_HEAP = 0x00582260, 0x1FA8
STATE_CALL = 0x0016B1D4
AT = 0x2D050000   # this module's own memory
MAP_AT, ROOM, NAME, LINK_AT, PART14 = AT, AT + 0x8000, AT + 0x8100, AT + 0x8200, AT + 0x8300
FILE = AT + 0xA000
# sead's colors, vectors and empty text, the fogs' lowest number, the names in a dark place's entry
STATICS = (0x005A3A28, 0x005A1414, 0x005C4138)
BUDGET = 400_000_000
STRINGS = (0x04, 0x50, 0x9C, 0xE8, 0x134, 0x180, 0x1CC, 0x218, 0x264, 0x2B0, 0x2FC)   # an environment's
OWN_STRING = 0x588
CALLS = {'rjset': 0x00271494, 'rjkind': 0x002722F8, 'rjstage': 0x0027170C, 'rjarea': 0x0016A91C, 'rjdev': 0x001E0B94, 'rjgive': 0x001B78E0,
         'rjenv': 0x00272128, 'rjfade': 0x0026FB30}


class PlaceOps:
    def __init__(self, draw):
        self.draw, self.render = draw, draw.render
        self.seen, self.used = {}, set()

    def _env(self, i):
        o = self.render.orig
        a = o.u32(ASSETS)
        return o.u32(a + 0x10 + 4 * i) if i < 0x10 else a + (0x28 if i < 0x20 else 0x3D80) + 0x620 * (i & 0xF)

    def _entry(self, i):
        g = self.render.orig.u32(LIGHT)
        return g + 0xA4 + 0x38 * i if i < 8 else g + 0xEFC + 0x38 * (i - 8)

    def _light_list(self, l):
        o, w = self.render.orig, self.render._words
        u = o.u32
        return '%x,%x,%x' % (u(l), o.u8(l + 0x50), u(l + 0x4C)) + ''.join('/' + w(u(u(l + 8) + 4 * i), 28) for i in range(u(l)))

    def _places(self, p):
        """The object at +0x24 of an entry, or at +0x20 its base."""
        o, w = self.render.orig, self.render._words
        return '%x,%x,' % (o.u8(p + 0xA0) | o.u8(p + 0xA1) << 8, o.u8(p + 0xA2)) + w(p + 0x58, 18) + ';' + w(p + 4, 1) + ',' + w(p + 0x10, o.u32(p + 4))

    def _text(self, at):
        o, out = self.render.orig, b''
        while o.u8(at + len(out)):
            out += bytes([o.u8(at + len(out))])
        return out.decode('latin-1')

    def _entry_text(self, i):
        o, e = self.render.orig, self._entry(i)
        g, u = o.u32(LIGHT), o.u32
        sets = ['%x' % ((s - g - 0x284) // 0x38) if s else 'n' for s in (u(e + 8 + 4 * k) for k in range(6))]
        return '%08x,%s,%s,%s' % (u(e + 4), ','.join(sets), self.render._words(e + 0x20, 5), o.o.read(e + 0x34, 2).hex())

    def _free(self, head, base, size):
        o, out = self.render.orig, []
        while head:
            out.append('%x' % ((head - base) // size))
            head = o.u32(head)
        return ','.join(out)

    def _items(self):
        o, w = self.render.orig, self.render._words
        u, b = o.u32, o.u8
        out = []
        g = u(LIGHT)
        if g:
            out.append(('gl', ','.join('%x' % b(g + k) for k in (0xF94, 0xFA7, 0xFA8, 0xFA9, 0xFAA)) + ',' + w(g + 0xF78, 1)))
            for k in range(2):
                l = u(g + 0xF6C + 4 * k)
                if l:
                    out.append(('gf%x' % k, '%x,%x,%x,%x' % (l, u(l), b(l + 0x50), u(l + 0x4C))))
                    out += [('gf%x.%x' % (k, i), w(u(u(l + 8) + 4 * i), 28)) for i in range(u(l))]
            block = u(g + 0x8C)
            n = u(g + 0x7C)
            items = [u(u(g + 0x84) + 4 * i) for i in range(0 if n >> 31 else n)]
            out.append(('gi', ','.join('%x.%x' % ((i - block) // 0x54, b(i + 0x50)) if i else 'n' for i in items) + ';' +
                        self._free(u(g + 0x88), block, 0x54)))
            out += [('gj%x' % ((i - block) // 0x54), self._light_list(i)) for i in items if i]
            entries = [u(u(g + 0x98) + 4 * i) for i in range(u(g + 0x90))]
            numbers = [(e - g - 0xA4) // 0x38 for e in entries if e]
            self.used |= set(numbers)
            out.append(('ge', ','.join('%x' % i for i in numbers) + ';' + self._free(u(g + 0x9C), g + 0xA4, 0x38)))
            out += [('ge%x' % i, self._entry_text(i)) for i in sorted(self.used) + [8, 9]]
            for i in sorted(self.used):
                dark, near = u(self._entry(i) + 0x20), u(self._entry(i) + 0x24)
                if near:
                    out.append(('gp%x' % i, self._places(near)))
                if dark:
                    out.append(('gq%x' % i, self._places(dark) + ';' + w(dark + 0x154, 5) + ',' + o.o.read(dark + 0x14C, 5).hex()))
                    out += [('gq%x.%x' % (i, k), self._light_list(dark + at)) for k, at in enumerate((0xA4, 0xF8))]
            out += [('gs%x' % i, w(g + 0x284 + 0x38 * i, 2)) for i in range(51)]
            out += [('gd%x' % i, w(g + 0xDAC + 0x38 * i, 14)) for i in range(6)]
            for k in range(2):
                h = u(g + 0xF8C + 4 * k)
                if h:
                    out.append(('gh%x' % k, '%x' % o.call(u(u(h) + 0x38), [h])))
        a = u(ASSETS)
        out.append(('sa', w(a + 0x1C, 1) + ',' + w(a + 0x3D74, 1) + ',' + w(a + 0x7CAC, 4) + ',' + w(a + 0x3D68, 3) + ',' + w(a + 0x7CD8, 1)))
        for i in list(range(3)) + list(range(0x10, 0x1A)) + list(range(0x20, 0x2A)):
            e = self._env(i)
            text = '|'.join(self._text(u(e + s + 4)) for s in STRINGS) + ';' + w(e + 0x348, 14) + ';' + w(e + 0x380, 1) + ',' + w(e + 0x3A0, 38) + ';' + w(
                e + 0x568, 3) + ';' + o.o.read(e + 0x574, 0x11).hex()
            if i >= 2:
                text += ';' + self._text(u(e + 0x588 + 4))
            if i >= 0x10:
                n = u(e + 0x5D4)
                text += ';%x,' % n + o.o.read(e + 0x5E0, 2 * n).hex()
            out.append(('sv%x' % i, text))
        n = u(HOLDER)
        if n:
            place = lambda p: '%x' % ((p - n - 0x68) // 0x94) if p else 'n'
            fogs = [u(u(n + 0x5C) + 4 * i) for i in range(u(n + 0x54))]
            out.append(('nf', ','.join(map(place, fogs)) + ';' + self._free(u(n + 0x60), n + 0x68, 0x94) + ';' + place(u(n + 0x658))))
            for e in fogs:
                if not e or not u(e):
                    continue
                s = u(e + 4)
                out.append(('nf' + place(e), w(e, 6) + ',' + w(e + 0x1C, 12) + ',' + w(e + 0x4C, 9) + ',%x,' % b(e + 0x70) + w(e + 0x74, 5) + ',' +
                            o.o.read(e + 0x88, 3).hex() + ';' + o.o.read(s + 0x28, 0x14).hex()))
        p = u(FILTERS)
        if p:
            h = u(p + 0x58)
            out.append(('ph', '%x,%x' % (b(p + 0x5C), b(p + 0x5D)) + (',%x' % o.call(u(u(h) + 0x38), [h]) if h else '')))
        return out

    def _rooms(self):
        """Each room's area, the areas that are on, the one shown and what else the lights keep of the room."""
        o = self.render.orig
        u, a, g = o.u32, o.u32(ASSETS), o.u32(LIGHT)
        stage = u(u(MAP) + 0x38) if u(MAP) else 0
        out = ','.join('%x' % o.u8(stage + 0x183C + 0x50C * i + 0x3FC) for i in range(u(stage + 0x15B3C))) if stage else '-'
        out += ';' + o.o.read(a + 0x7CC4, 2 * u(a + 0x7CB8)).hex()
        out += ';%x,%x' % (u(g + 0xF78), o.u8(g + 0xFA5)) if g else ';-'
        return out + (';%x' % o.u8(u(RENDER) + 0x2C1F) if u(RENDER) else ';-')

    def _line(self):
        out = self.draw.areas._line() if self.render.orig.u32(LIGHT) else ''.join(';' + e for e in self.draw.log)
        self.draw.log = []
        for name, text in self._items():
            if self.seen.get(name) != text:
                self.seen[name] = text
                out += ' ' + name + '=' + text
        return out

    def _clear_state(self, uc, pc, size, user):
        """The bytes 0x003CBCDC leaves unset: the stack's leftovers (docs/fixes.md), cleared, as ours are 0."""
        self.render.orig.o.write(self.render.orig.reg(0), bytes(0x1B0))

    def _name(self, text):
        self.render.orig.o.write(NAME, struct.pack('<2I', SAFE_STRING, NAME + 8) + text.encode() + b'\0')
        return NAME

    def _place(self, name, off):
        u, i = self.render.orig.u32, int(name[1:] or '0', 16)
        g = u(LIGHT)
        return {'v': lambda: self._env(i), 'l': lambda: g, 'e': lambda: self._entry(i), 'a': lambda: u(ASSETS), 'h': lambda: u(FILTERS),
                'n': lambda: u(HOLDER), 'd': lambda: u(self._entry(i) + 0x20), 'p': lambda: u(self._entry(i) + 0x24), 'g': lambda: u(g + 0xF9C + 4 * i),
                'i': lambda: u(u(g + 0x84) + 4 * i)}[name[0]]() + off

    def op(self, kind, words):
        o, r = self.render.orig, self.render
        put, u, write = o.put, o.u32, o.o.write
        x = [int(v, 16) if len(v) <= 8 and all(c in '0123456789abcdef' for c in v) else v for v in words]
        g, a = u(LIGHT), u(ASSETS)
        call = lambda pc, args: r._in_heap(lambda: o.call(pc, args, budget=BUDGET))[0]
        if kind == 'rjmap':
            o.map(AT, 0x10000)
            write(AT, bytes(0x10000))
            self.seen, self.used = {}, set()
            for k in range(0x40):
                o.call(MAKE_KIND, [MAP_AT + 0x44 + 0x16C * k])
            put(MAP, MAP_AT)
            for initializer in STATICS:
                o.call(initializer, [])
            r._in_heap(lambda: o.call(READ_MAPDATA, [MAP_AT], budget=BUDGET))
            for i in list(range(3)) + list(range(0x10, 0x1A)) + list(range(0x20, 0x2A)):
                e = self._env(i)
                if i:
                    o.call(RESET, [e])
                    write(e + 0x581, b'\0')
            self._line()
        elif kind == 'rjnomap':
            if x[0]:
                put(MAP_AT + 0x44 + 0xEC, 0)
            else:
                put(MAP, 0)
        elif kind == 'rjon':
            from unicorn import UC_HOOK_CODE
            o.uc.hook_add(UC_HOOK_CODE, self._clear_state, None, STATE_CALL, STATE_CALL)
            o.uc.ctl_flush_tb()
        elif kind == 'rjp':
            write(self._place(words[0], x[1]), x[3].to_bytes(4, 'little')[:x[2]])
        elif kind == 'rjitem':
            n = u(g + 0x7C)
            item = 0
            if x[0] != 'null':
                item = u(g + 0x88)
                put(g + 0x88, u(item))
                o.call(MAKE_LIST, [item])
                write(item + 0x50, b'\3')
                if x[0] != 0xFF:
                    put(g + 0x284 + 0x38 * x[0], item)
            put(u(g + 0x84) + 4 * n, item)
            put(g + 0x7C, n + 1)
        elif kind == 'rjnums':
            e = self._env(x[0])
            put(e + 0x5D4, len(x) - 1)
            write(e + 0x5E0, struct.pack('<%dH' % (len(x) - 1), *x[1:]))
        elif kind == 'rjtext':
            write(u(self._env(x[0]) + (OWN_STRING if x[1] == 0xB else STRINGS[x[1]]) + 4), (words[2] if len(words) > 2 else '').encode() + b'\0')
        elif kind == 'rjfile':
            write(FILE, bytes.fromhex(words[0]))
            put(u(a + 0x7CA8) + 0x14, FILE)
        elif kind == 'rjuse':
            put(a + 0x3D68 + 4 * x[0], 0 if x[1] == 0xFF else self._env(x[1]))
        elif kind == 'rjheld':
            for i in range(3):
                write(startup_area.PLAYER + 0x694 + 12 * i + 5, bytes([x[i]]))
        elif kind == 'rjroom':
            put(startup_area.ROOM_AT + 0x1C, x[0])
        elif kind == 'rjheap':
            heap = u(g + 0xF8C + 4 * o.u8(g + 0xF94))
            room = o.call(u(u(heap) + 0x3C), [heap, 4])
            o.call(NEW, [room - x[0], heap, 4])
        elif kind == 'rjshown':
            put(g + 0xF74, 0 if x[0] == 0xFF else self._entry(x[0]))
        elif kind == 'rjdemo':
            put(DEMO, LINK_AT if x[0] else 0)
        elif kind == 'rjlink':
            put(LINK_AT + 0x14, PART14 if x[0] == 2 else 0)
            write(PART14 + 0xC0, bytes([x[1]]))
            put(LINK, LINK_AT if x[0] else 0)
        elif kind == 'rjgone':
            n = u(HOLDER)
            put({0: lambda: LIGHT, 1: lambda: HOLDER, 2: lambda: FILTERS, 3: lambda: u(FILTERS) + 0x58, 4: lambda: g + 0xF8C + 4 * (1 - o.u8(g + 0xF94)),
                 5: lambda: a + 0x14, 6: lambda: g + 0x9C, 7: lambda: ENGINE, 8: lambda: n + 0x60, 9: lambda: ROOT, 0xA: lambda: u(n + 0x5C),
                 0xB: lambda: u(u(n + 0x5C)), 0xC: lambda: g + 0xF9C, 0xD: lambda: u(u(ROOT) + 0x1FD0) + 0x4C,
                 0xE: lambda: u(g + 0x98), 0xF: lambda: g + 0x88, 0x10: lambda: ASSETS}[x[0]](), 0)
        elif kind == 'rjfull':
            heap = u(u(ROOT) + CURRENT_HEAP)
            room = o.call(u(u(heap) + 0x3C), [heap, 4])
            o.call(NEW, [room - x[0], heap, 4])
        elif kind == 'rjrow':
            write(NAME + 0x40, (words[2] if len(words) > 2 else '').encode() + b'\0')
            put(o.call(ROW, [MAP_AT, x[0], x[1]]) + 8, NAME + 0x40)
        elif kind == 'rjfog':
            n = u(HOLDER)
            if words[0] == '-':
                call(0x005044B8, [n])
                return self._line()
            name = u(u(u(n + 0x5C))) + 0x24 if words[1] == '=' else self._name(words[1])
            return '%x' % call(0x0050419C, [n, x[0], name]) + self._line()
        elif kind == 'rjnear':
            write(NAME + 0x80, struct.pack('<4I', 0x3E800000, 0x3F000000, 0x3F400000, 0x3F800000))
            name = u(u(u(g + 0x84)) + 0x4C) + 0x24 if words[2] == '=' else self._name(words[2])
            return '%x' % (call(0x0016B110, [g, x[0], x[1], name, NAME + 0x80]) & 0xFF) + self._line()
        elif kind == 'rjlight':
            write(NAME + 0x80, struct.pack('<4I', 0x3E800000, 0x3F000000, 0x3F400000, 0x3F800000))
            lights = u(u(g + 0x84) + 4 * (x[2] - 0x10)) if x[2] >= 0x10 else u(g + 0xF6C + 4 * x[2])
            call(0x001B7660, [self._entry(x[0]), x[1], lights, NAME + 0x80, u(g + 0xF8C + 4 * o.u8(g + 0xF94))])
            return self._line()
        elif kind == 'rjstep':
            for _ in range(x[1]):
                call(0x001B74C0, [self._entry(x[0])])
            return self._line()
        elif kind in ('rjdark', 'rjread'):
            at = u(self._entry(x[0]) + 0x20)
            if len(x) > 1:
                put(LIGHT, 0)
            call(0x0039A96C if kind == 'rjdark' else 0x0039ADF0, [at])
            return self._line()
        elif kind == 'rjsets':
            call(0x00270E38, [a, x[0]])
            return self._line()
        elif kind == 'rjhas':
            return '%x' % call(0x00556A44, [u(LINK), x[0]]) + self._line()
        elif kind == 'rjrooms':
            stage = u(u(MAP) + 0x38)
            put(stage + 0x15B3C, len(x))
            for i, v in enumerate(x):
                write(stage + 0x183C + 0x50C * i + 0x70, struct.pack('<H', v))
                write(stage + 0x183C + 0x50C * i + 0x3FC, b'\xFF')
        elif kind == 'rjfar':
            write(u(RENDER) + 0x2C1F, bytes([x[0]]))
        elif kind in ('rjgo', 'rjplaces', 'rjstart', 'rjturn'):
            if kind == 'rjstart':
                write(a + 0x7CB0, struct.pack('<H', x[0]))
            signed = lambda v: v | 0xFFFF0000 if v & 0x8000 else v
            pc, args = {'rjgo': lambda: (0x002724E0, [a, signed(x[0]), x[1]]), 'rjplaces': lambda: (0x00272E30, [a]), 'rjstart': lambda: (0x00272FA4, [a]),
                        'rjturn': lambda: (0x0016B444, [g] + x)}[kind]()
            call(pc, args)
            return self._rooms() + self._line()
        elif kind == 'rjdull':
            file = call(0x0016B2E4, [g, self._name(words[1])])
            contents = u(u(file + 0xC4) + 0x30)
            for i in range(u(contents + 0x40) & 0xFFFF):
                light = u(u(contents + 0x3C) + 4 * i)
                write(light + 0x28, bytes([o.u8(light + 0x28) & ~8]))
            call(0x001B7070, [self._entry(x[0]), file, u(g + 0xF8C + 4 * o.u8(g + 0xF94))])
            return self._line()
        elif kind == 'rjload':
            return ('1' if call(0x0016B2E4, [g, self._name(words[0])]) else '0') + self._line()
        elif kind == 'rjleave':
            call(0x00271360 if x[0] == 2 else 0x002738C0, [a, x[0]])
            return self._line()
        else:
            like = 0
            if kind in ('rjkind', 'rjstage'):
                write(ROOM, struct.pack('<B3xI', x[0], x[1]))
            if kind == 'rjgive':
                write(NAME, struct.pack('<4I', *x[2:6]))
            if kind == 'rjenv':
                like = 0 if x[1] == 0xFF else self._env(x[1])
            args = {'rjset': lambda: [a], 'rjkind': lambda: [a, ROOM], 'rjstage': lambda: [a, ROOM], 'rjarea': lambda: [g, x[0]],
                    'rjdev': lambda: [u(ROOT), self._name(words[1]), x[0]], 'rjgive': lambda: [self._entry(x[0]), x[1], u(g + 0xF6C), NAME],
                    'rjenv': lambda: [a, self._env(x[0]) + 4, like, 1], 'rjfade': lambda: [u(g + 0xF9C + 4 * x[0])]}[kind]()
            got = call(CALLS[kind], args)
            root = u(ROOT)
            answer = ''
            if kind == 'rjarea':
                answer = '%x' % got
            elif kind == 'rjdev':
                records = [u(root + 0x1FD4 + 4 * i) for i in range(7)]
                answer = 'n' if not got else 'a' if got == u(root + 0x1FD0) else 'r%x' % records.index(got - 0xE4)
            elif kind == 'rjenv':
                answer = '%x' % ((got - a - 0x28) // 0x620)
            return answer + self._line()
        return '-'
