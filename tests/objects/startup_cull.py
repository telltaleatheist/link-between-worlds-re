"""A model instance's frame (docs/bch.md, "What the camera sees"), after startup_resload.py's 'minst': cull_ops.h is our
side. Every value is a hexadecimal word, a float its bits. What sets the scene (nothing compared):

  'vflip a b'        the render holder's +0xB904 and +0xB848
  'vmade h a b'      its half h's +0x7C and +0x1608
  'vview h k b n x.. p..'   half h's view k (1 at +0x00, 2 at +0x158C): whether its box is used, how many planes, the box
                     (six floats) and planes (four each)
  'vslot h k i a b o [c]'   half h's array k's entry i: taken or used a, given back b, owned by the instance (o 1) or
                     nothing; array 2's +0x35 c; 'vslotn h i n' array 1's entry i's count of bytes for meshes
  'vi off v...', 'vb off v'   words or a byte of the instance (type 0's +0x178 and +0x184, its lists' counts)
  'vme l i off v'    a byte of mesh i of its list l (0 at +0x5C, 1 at +0x68)
  'vbits i v'        byte i of its bits
  'vst i off v'      material state i's +0x00, +0x1C, +0x20, +0x24 or +0x28; off 4 how many states there are
  'vco s a b c n m f w'   color slot s: +0x00 to +0x02, +0x04, +0x08, +0x0C, +0x10
  'venv l n v...'    the asset singleton's color list l: its count and its first words
  'vsteps n'         0x0070BA28, the steps of a change of color
  'vactors k'        the object at 0x00706E20 with eight empty places for actors, or none (k 0)
  'vactor i id gone drawn k r r2'   actor i in place i: +0x2CC, +0x2D7, +0x2D6, +0x2D0 (none with k 0, else its +0x22 is
                     k - 1), +0x54 and +0x56
  'vpair k id'       the instance's +0x54: none (0), one of no object (1) or of one (2), its +0x04 id
  'vlink k id'       the object at 0x0070FB60: none (0), its +0x2C null (1) or naming the word id (2)
  'vmap k'           the one at 0x0070C8E0: none (0), without a stage (1) or with one (2)
  'vstage n r'       that stage's count of rooms and the room Link is in; 'vroom i f k l' room i's +0x3F8, +0x3FC, +0x3FD
  'vlights k a b'    the one at 0x0070BB18: none (0), +0xF74 null (1), or there (2) with its +0x08's and +0x14's numbers a
                     and b ('n' none); no entries
  'vlset i k a b'    its entry i (+0x90), the last one: +0x06 k, +0x08's and +0x14's numbers
  'vskel i v*12', 'vskelf v'   the instance's skeleton's inverse i, and its byte +0x00
  'vnone k'          made null: 0 the instance's skeleton, 1 its inverses, 2 the render holder, 3 the render singleton, 4
                     the instance's colors, 5 the asset singleton, 6 its slot's bytes in both halves, 7 its bits
  'vdrawn n', 'vback v'   the render singleton's count of meshes to draw, and its +0x2C1F

  'vhand h a b'      half h's +0x7D and +0x1609; 'vtimes n a b': the holder's +0xB8C8 and the halves' +0x5C18
  'vhold k i', 'vfree k i'   the main thread takes or lets go of a lock: the holder's first (k 0) or second (1), or that of the
                     half not drawn's slot i (2)

  'vpast'            the next call may write past what is compared: a tree grown past the room made for its boxes

What calls the original (compared: what it answers and everything it can write, and any other write fails the test):
  'vcull f slot [1]'   f 0 0x002330A4, 1 0x002331F0, 2 0x002333F4, 3 0x00233450, for that slot; what it writes marked
                     first, or left as it is (1)
  'vwork'            0x00232F40, the Culling thread's work; 'vslots h l': 0x001B7E40 on half h, given the holder's lock (l 1) or
                     none; 'vsee': nothing called. Each: both halves' bytes and counts of calcs, the holder's two locks, every slot
  'vpick frame'      0x004CEF4C; 'vdraw u' 0x004D033C, the camera's view and its inverse zeros, and where it is placed (pose_ops.h)
  'vfade a f'        the instance's slot +0x18; 'vstep force' 0x0026EEE0 on its colors
  'vseen l i pass'   mesh i's slot +0x10; 'vmesh l i force' 0x001710CC; 'vput l i lock' 0x0012F880
  'vact i'           actor i's slot +0x2C; 'vlit k room' 0x00522E00, 0x00522C70 or 0x00522D28
  'vroomn n', 'vroomc'   0x00581B24 and 0x00581C5C: the room's place
"""
import struct

import arm_original

OPS = ('vflip', 'vmade', 'vview', 'vslot', 'vslotn', 'vi', 'vb', 'vme', 'vbits', 'vst', 'vco', 'venv', 'vsteps', 'vactors', 'vactor',
       'vpair', 'vlink', 'vmap', 'vstage', 'vroom', 'vlights', 'vlset', 'vskel', 'vskelf', 'vnone', 'vdrawn', 'vback', 'vcull', 'vpast',
       'vpick', 'vdraw', 'vfade', 'vstep', 'vseen', 'vput', 'vmesh', 'vact', 'vlit', 'vroomn', 'vroomc',
       'vhand', 'vtimes', 'vwork', 'vslots', 'vsee', 'vhold', 'vfree')
HOLDER, SINGLETON, ACTORS, LINK, MAP, LIGHTS, ASSETS, STEPS = (0x0070B928, 0x0070B960, 0x00706E20, 0x0070FB60, 0x0070C8E0,
                                                             0x0070BB18, 0x0070BC60, 0x0070BA28)
CULLS = (0x002330A4, 0x002331F0, 0x002333F4, 0x00233450)
PICK, DRAW, STEP, PUT, MESH = 0x004CEF4C, 0x004D033C, 0x0026EEE0, 0x0012F880, 0x001710CC
LIT, ROOM_N, ROOM_NOW, ACTOR_NUMBER = (0x00522E00, 0x00522C70, 0x00522D28), 0x00581B24, 0x00581C5C, 0x00588C58
WORK, SLOTS, LOCK, UNLOCK, LOCKS = 0x00232F40, 0x001B7E40, 0x0010C0B8, 0x0010EEE0, (0xB8CC, 0xB8E8)
HALF, ROOMS, ROOM = 0x5C1C, 0x183C, 0x50C
UNSET = 0x7F812345   # cull_ops.h's kUnset
AT, SIZE = 0x2A000000, 0x61000   # this module's own memory
WORLD, PLACES, ACTOR, INFO, OWNER, PAIR = AT, AT + 0x3E000, AT + 0x3E100, AT + 0x40000, AT + 0x40400, AT + 0x40480
LINK_AT, LINK_PART, MAP_AT, LIGHTS_AT, ENTRIES, NUMBERS = (AT + 0x40500, AT + 0x40580, AT + 0x40600, AT + 0x41000, AT + 0x42000,
                                                         AT + 0x42400)
PART, VTABLE, CAMERA, ASSETS_AT, STAGE = AT + 0x42800, AT + 0x42900, AT + 0x42A00, AT + 0x43000, AT + 0x4B000
COLORS = ((0, ASSETS_AT + 0x7AE0), (8, ASSETS_AT + 0x7B48))   # each list's place and its words


class CullOps:
    def __init__(self, resload):
        self.resload = resload
        self.ready = self.past = False

    def _set_up(self):
        o = self.resload.orig
        o.map(AT, SIZE)
        o.o.write(AT, bytes(SIZE))
        for i in range(8):
            o.put(ACTOR + 0x400 * i, VTABLE)
            o.put(LIGHTS_AT + 0x100 + 4 * i, ENTRIES + 0x38 * i)
        o.put(VTABLE + 0x2C, ACTOR_NUMBER)
        o.put(WORLD + 0x3DBC0, PLACES)
        o.put(WORLD + 0x3DBC8, PLACES + 0x20)
        o.put(LIGHTS_AT + 0x98, LIGHTS_AT + 0x100)
        for i in range(0x40):
            o.o.write(STAGE + ROOMS + ROOM * i + 0x3FC, b'\xff')
        o.o.write(STAGE + 0x15B40, b'\xff\xff')
        o.put(MAP_AT + 0x38, 0)
        self.ready = True

    def _half(self, h):
        return self.resload.orig.u32(HOLDER) + 0x10 + HALF * h

    def _entry(self, h, k, i):
        """Entry i of half h's array k, the first when past its count."""
        o, half = self.resload.orig, self._half(h)
        count, base, size = ((0x80, 0x88, 0x70), (0x160C, 0x1614, 0x38))[k - 1]
        return o.u32(half + base) + size * (i if o.u32(half + count) > i else 0)

    def _list(self, at):
        o = self.resload.orig
        n = o.u32(at)
        return [o.u32(o.u32(at + 8) + 4 * i) for i in range(n if n < 0x80000000 else 0)]

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.resload.orig.o.read(at, 4 * n)))

    def _meshes(self, inst):
        return self._list(inst + 0x5C), self._list(inst + 0x68)

    def _states(self, inst):
        o = self.resload.orig
        s = o.u32(inst + 0x20)
        return [o.u32(s) + 0x154 * i for i in range(o.u32(s + 4))]

    def state(self, inst):
        o, words = self.resload.orig, self._words
        out = '%x,%s,%x,%x,%x,%x,%x;' % (o.u32(inst + 0x58), words(inst + 0x154, 1), o.u32(inst + 0x15C), o.u32(inst + 0x164),
                                        o.u8(inst + 0x168), o.u8(inst + 0x169), o.u8(inst + 0x16A))
        names = {}
        for k, meshes in enumerate(self._meshes(inst)):
            for i, d in enumerate(meshes):
                names.setdefault(d, '%s%x' % ('ab'[k], i))
                out += '%x,%x,%x,%x,%x,%x|' % (o.u8(d + 0x9C), o.u8(d + 0x84), o.u8(d + 0x87), o.u8(d + 0x88), o.u32(d + 0x7C),
                                               o.u32(d + 0x78))
        out += ';'
        for s in self._states(inst):
            out += '%x,%x,%x,%s|' % (o.u32(s) & 0xFFFF, o.u32(s + 0x1C), o.u32(s + 0x20) & 0xFFFF, words(s + 0x24, 2))
        out += ';'
        colors = o.u32(inst + 0x150)
        for s in (colors, colors + 0x14) if colors else ():
            out += '%x,%x,%x,%x,%x,%s,%s|' % (o.u8(s), o.u8(s + 1), o.u8(s + 2), o.u32(s + 4), o.u32(s + 8), words(s + 0xC, 1),
                                              words(s + 0x10, 1))
        out += ';'
        rs = o.u32(SINGLETON)
        if rs:
            n = o.u32(rs + 0x1870)
            out += '%x:' % n + ''.join(names.get(o.u32(o.u32(rs + 0x1878) + 4 * i), '?') + ',' for i in range(min(n, 0x40)))
        return out

    def _boxes(self, e):
        """The box tables of a slot: each one's place and count of boxes."""
        o = self.resload.orig
        at = o.u32(e + 8)
        return [(o.u32(at + 8 * t), o.u32(at + 8 * t + 4)) for t in range(o.u32(e + 0xC))]

    def holder(self, inst, slot):
        o, words = self.resload.orig, self._words
        out = ''

        def owner(p):
            return '0' if not p else '1' if p == inst else '2'
        for h in range(2):
            s = self._entry(h, 2, slot)
            out += ';%x,%x,%x,%s,%s' % (o.u8(s + 0x34), o.u8(s + 0x35), o.u8(s + 0x36), owner(o.u32(s + 0x30)), words(s, 12))
            e = self._entry(h, 1, slot)
            out += '|%x,%x,%s,%s|' % (o.u8(e + 0x6C), o.u8(e + 0x6D), owner(o.u32(e + 0x4C)), words(e + 0x1C, 12))
            out += ''.join('%x,' % b for b in o.o.read(o.u32(e + 0x18), o.u32(e + 0x10)))
            for at, n in self._boxes(e):
                out += '|' + words(at, 6 * n)
            for t in range(o.u32(e + 4)):
                r = o.u32(e) + 12 * t
                used = o.u8(r + 8)
                out += '|%x:%s' % (used, words(o.u32(r), 2 * used) if used else '')
        return out

    def _slots(self):
        o = self.resload.orig
        counts = [o.u32(self._half(h) + at) for h in range(2) for at in (0x80, 0x160C)]
        return range(min(8, max(n if n < 0x80000000 else 0 for n in counts)))

    def halves(self, inst):
        o, out = self.resload.orig, ''
        for h in range(2):
            half = self._half(h)
            out += '%x,%x,%x,%x,%x;' % (o.u8(half + 0x7C), o.u8(half + 0x7D), o.u8(half + 0x1608), o.u8(half + 0x1609), o.u32(half + 0x5C18))
        out += ''.join('%d' % (o.u32(o.u32(HOLDER) + at + 0x14) != 0) for at in LOCKS)
        return out + ''.join('/' + self.holder(inst, i) for i in self._slots())

    def _lock(self, k, slot):
        o = self.resload.orig
        if k < 2:
            return o.u32(HOLDER) + LOCKS[k]
        return o.u32(self._half(1 - o.u8(o.u32(HOLDER) + 0xB848)) + 0x88) + 0x70 * slot + 0x50

    def unset(self, slot):
        o = self.resload.orig
        for h in range(2):
            o.o.write(self._entry(h, 2, slot), struct.pack('<I', UNSET) * 12)
            e = self._entry(h, 1, slot)
            o.o.write(e + 0x1C, struct.pack('<I', UNSET) * 12)
            for at, n in self._boxes(e):
                o.o.write(at, struct.pack('<I', UNSET) * (6 * n))

    def _places(self, slot):
        """What the functions may write (place, bytes): everything the compared line shows, the locks and the stack."""
        o, inst = self.resload.orig, self.resload.instance
        out = [(arm_original.STACK_TOP - arm_original.STACK_SIZE, arm_original.STACK_SIZE), (inst + 0x20, 4), (inst + 0x58, 4),
               (inst + 0x154, 4), (inst + 0x15C, 4), (inst + 0x164, 7), (o.u32(inst + 0x50), 0x104)]
        if slot == 'all':
            for i in self._slots():
                out += self._places(i)[7:]
            holder = o.u32(HOLDER)
            for h in range(2):
                out += [(self._half(h) + at, n) for at, n in ((0x7C, 2), (0x1608, 2), (0x5C18, 4))]
            return out + [(holder + at, 0x1C) for at in LOCKS]
        if slot is not None:
            for h in range(2):
                e = self._entry(h, 1, slot)
                out += [(self._entry(h, 2, slot), 0x38), (e + 0x1C, 0x54), (o.u32(e + 0x18), o.u32(e + 0x10))]
                out += [(at, 0x18 * n) for at, n in self._boxes(e)]
                for t in range(o.u32(e + 4)):
                    r = o.u32(e) + 12 * t
                    out += [(r + 8, 1), (o.u32(r), 8 * o.u32(r + 4))]
            return out
        out += self.resload.pose.places(inst)
        for d in sum(self._meshes(inst), []):
            out += [(d + 0x78, 8), (d + 0x84, 1), (d + 0x87, 2), (d + 0x9C, 1)]
        for s in self._states(inst):
            out += [(s, 2), (s + 0x1C, 6), (s + 0x24, 8)]
        model = o.u32(inst + 0x50)   # the model's own two sets, one of which 0x004CE804 may give the instance
        rs, colors = o.u32(SINGLETON), o.u32(inst + 0x150)
        for at in (0x0C, 0x18):
            states, n = o.u32(model + at), o.u32(model + at + 4)
            if states and 0 < n < 0x100:
                out.append((states, 0x154 * n))
        out += [(colors, 0x28)] if colors else []
        out += [(rs + 0x1870, 4), (o.u32(rs + 0x1878), 0x800), (rs + 0x2BAC, 0x1C)] if rs else []
        return out

    def _call(self, fn, ints, floats=(), slot=None):
        from unicorn import UC_HOOK_MEM_WRITE
        o, places, stray = self.resload.orig, self._places(slot), set()

        def written(uc, access, at, size, value, user):
            if not any(p <= at and at + size <= p + n for p, n in places):
                stray.add((uc.reg_read(o.A.UC_ARM_REG_PC), at))
        hook = o.uc.hook_add(UC_HOOK_MEM_WRITE, written)
        try:
            got = o.call(fn, [v & 0xFFFFFFFF for v in ints], floats)
        finally:
            o.uc.hook_del(hook)
        past, self.past = self.past, False
        if stray and not past:
            raise AssertionError('0x%08X writes what is not compared: %s' % (
                fn, ', '.join('%x at %x' % (a, pc) for pc, a in sorted(stray)[:8])))
        return got

    def op(self, kind, words):
        o = self.resload.orig
        if not self.ready:
            self._set_up()
        x = [0 if w == 'n' else int(w, 16) for w in words]
        inst = self.resload.instance
        put, write = o.put, o.o.write
        if kind == 'vflip':
            write(o.u32(HOLDER) + 0xB904, bytes([x[0]]))
            write(o.u32(HOLDER) + 0xB848, bytes([x[1]]))
        elif kind == 'vmade':
            write(self._half(x[0]) + 0x7C, bytes([x[1]]))
            write(self._half(x[0]) + 0x1608, bytes([x[2]]))
        elif kind == 'vview':
            v = self._half(x[0]) + (0 if x[1] == 1 else 0x158C)
            write(v + 0x78, bytes([x[2], x[3]]))
            write(v, struct.pack('<%dI' % (len(x) - 4), *x[4:]))
        elif kind == 'vslot':
            half = self._half(x[0])
            if x[1] == 1:
                e = o.u32(half + 0x88) + 0x70 * x[2]
                write(e + 0x6C, bytes(x[3:5]))
                put(e + 0x4C, inst if x[5] else 0)
            else:
                e = o.u32(half + 0x1614) + 0x38 * x[2]
                write(e + 0x34, bytes([x[3], x[6], x[4]]))
                put(e + 0x30, inst if x[5] else 0)
        elif kind == 'vslotn':
            put(o.u32(self._half(x[0]) + 0x88) + 0x70 * x[1] + 0x10, x[2])
        elif kind == 'vi':
            write(inst + x[0], struct.pack('<%dI' % (len(x) - 1), *x[1:]))
        elif kind == 'vb':
            write(inst + x[0], bytes([x[1]]))
        elif kind == 'vme':
            write(self._meshes(inst)[x[0]][x[1]] + x[2], bytes([x[3]]))
        elif kind == 'vbits':
            write(o.u32(inst + 0x28) + x[0], bytes([x[1]]))
        elif kind == 'vst' and x[1] == 4:
            put(o.u32(inst + 0x20) + 4, x[2])
        elif kind == 'vst':
            write(self._states(inst)[x[0]] + x[1], struct.pack('<H' if x[1] in (0, 0x20) else '<I', x[2]))
        elif kind == 'vco':
            write(o.u32(inst + 0x150) + 0x14 * x[0], bytes(x[1:4]))
            write(o.u32(inst + 0x150) + 0x14 * x[0] + 4, struct.pack('<4I', *x[4:8]))
        elif kind == 'venv':
            if not o.u32(ASSETS):
                put(ASSETS, ASSETS_AT)
                for at, colors in COLORS:
                    put(ASSETS_AT + 0x7AC0 + at + 4, colors)
                write(ASSETS_AT + 0x7AE0, b'\xff' * 0x98)
            at, colors = COLORS[x[0]]
            put(ASSETS_AT + 0x7AC0 + at, x[1])
            write(colors, struct.pack('<%dI' % (len(x) - 2), *x[2:]))
        elif kind == 'vsteps':
            put(STEPS, x[0])
        elif kind == 'vactors':
            write(PLACES, bytes(0x20))
            put(ACTORS, WORLD if x[0] else 0)
        elif kind == 'vactor':
            a = ACTOR + 0x400 * x[0]
            put(PLACES + 4 * x[0], a)
            put(a + 0x2CC, x[1])
            write(a + 0x2D6, bytes([x[3], x[2]]))
            write(INFO + 0x40 * x[0] + 0x22, bytes([(x[4] - 1) & 0xFF]))
            put(a + 0x2D0, INFO + 0x40 * x[0] if x[4] else 0)
            write(a + 0x54, struct.pack('<2H', x[5] & 0xFFFF, x[6] & 0xFFFF))
        elif kind == 'vpair':
            write(PAIR, struct.pack('<2I', OWNER if x[0] == 2 else 0, x[1]))
            put(inst + 0x54, PAIR if x[0] else 0)
        elif kind == 'vlink':
            put(LINK_PART, x[1])
            put(LINK_AT + 0x2C, LINK_PART if x[0] == 2 else 0)
            put(LINK, LINK_AT if x[0] else 0)
        elif kind == 'vmap':
            put(MAP_AT + 0x38, STAGE if x[0] == 2 else 0)
            put(MAP, MAP_AT if x[0] else 0)
        elif kind == 'vstage':
            put(STAGE + 0x15B3C, x[0])
            write(STAGE + 0x15B40, struct.pack('<H', x[1] & 0xFFFF))
        elif kind == 'vroom':
            room = STAGE + ROOMS + ROOM * x[0]
            put(room + 0x3F8, x[1])
            write(room + 0x3FC, bytes([x[2] & 0xFF, x[3] & 0xFF]))
        elif kind == 'vlights':
            there = x[0] == 2
            put(PART + 0x24, x[1] | 0xABCD0000 if there else 0)
            put(PART + 0x34, x[2] | 0xABCD0000 if there else 0)
            put(PART + 8, PART + 0x20 if there and words[1] != 'n' else 0)
            put(PART + 0x14, PART + 0x30 if there and words[2] != 'n' else 0)
            put(LIGHTS_AT + 0xF74, PART if there else 0)
            put(LIGHTS_AT + 0x90, 0)
            put(LIGHTS, LIGHTS_AT if x[0] else 0)
        elif kind == 'vlset':
            e = ENTRIES + 0x38 * x[0]
            write(e + 6, struct.pack('<H', x[1] & 0xFFFF))
            for k, at in ((2, 8), (3, 0x14)):
                n = NUMBERS + 0x20 * x[0] + 0x10 * (k - 2)
                put(n + 4, x[k] | 0xABCD0000)
                put(e + at, n if words[k] != 'n' else 0)
            put(LIGHTS_AT + 0x90, x[0] + 1)
        elif kind == 'vskel':
            write(o.u32(o.u32(inst + 0x24) + 0x14) + 0x30 * x[0], struct.pack('<12I', *x[1:13]))
        elif kind == 'vskelf':
            write(o.u32(inst + 0x24), bytes([x[0]]))
        elif kind == 'vnone':
            if x[0] == 6:
                for h in range(2):
                    put(self._entry(h, 1, o.u32(inst + 0x13C)) + 0x18, 0)
            else:
                put((lambda: inst + 0x24, lambda: o.u32(inst + 0x24) + 0x14, lambda: HOLDER, lambda: SINGLETON,
                     lambda: inst + 0x150, lambda: ASSETS, None, lambda: inst + 0x28)[x[0]](), 0)
        elif kind == 'vpast':
            self.past = True
        elif kind == 'vdrawn':
            put(o.u32(SINGLETON) + 0x1870, x[0])
        elif kind == 'vback':
            write(o.u32(SINGLETON) + 0x2C1F, bytes([x[0]]))
        elif kind == 'vcull':
            if len(x) < 3:
                self.unset(x[1])
            self._call(CULLS[x[0]], [o.u32(HOLDER), inst, x[1]], slot=x[1])
            return self.holder(inst, x[1])
        elif kind == 'vhand':
            write(self._half(x[0]) + 0x7D, bytes([x[1]]))
            write(self._half(x[0]) + 0x1609, bytes([x[2]]))
        elif kind == 'vtimes':
            put(o.u32(HOLDER) + 0xB8C8, x[0])
            for h in range(2):
                put(self._half(h) + 0x5C18, x[1 + h])
        elif kind in ('vhold', 'vfree'):
            o.call(LOCK if kind == 'vhold' else UNLOCK, [self._lock(*x)])
        elif kind in ('vwork', 'vslots', 'vsee'):
            if kind == 'vwork':
                self._call(WORK, [o.u32(HOLDER)], slot='all')
            elif kind == 'vslots':
                self._call(SLOTS, [self._half(x[0]), o.u32(HOLDER) + LOCKS[0] if x[1] else 0], slot='all')
            return self.halves(inst)
        elif kind == 'vact':
            a = o.u32(PLACES + 4 * x[0])
            return '%x' % self._call(o.u32(o.u32(a) + 0x2C), [a, inst])
        elif kind == 'vlit':
            return '%x' % self._call(LIT[x[0]], [o.u32(LIGHTS)] + ([x[1]] if x[0] else []))
        elif kind in ('vroomn', 'vroomc'):
            got = self._call(ROOM_N if x else ROOM_NOW, [MAP_AT] + x)
            return '%x' % ((got - STAGE - ROOMS) // ROOM) if got else '-'
        else:
            mesh = self._meshes(inst)[x[0]][x[1]] if kind in ('vseen', 'vput', 'vmesh') else 0
            got = ''
            if kind == 'vpick':
                got = '%x' % self._call(PICK, [inst, x[0]])
            elif kind == 'vdraw':
                self._call(DRAW, [inst, CAMERA, CAMERA + 0x30, x[0]])
            elif kind == 'vfade':
                self._call(o.u32(o.u32(inst) + 0x18), [inst, x[0]], [x[1]])
            elif kind == 'vstep':
                got = '%x' % self._call(STEP, [o.u32(inst + 0x150), x[0]])
            elif kind == 'vseen':
                got = '%x' % self._call(o.u32(o.u32(mesh) + 0x10), [mesh, x[2]])
            elif kind == 'vput':
                self._call(PUT, [o.u32(SINGLETON), mesh, x[2]])
            elif kind == 'vmesh':
                self._call(MESH, [mesh, x[2]])
            return got + ';' + self.state(inst) + (';' + self.resload.pose.placed(inst) if kind == 'vdraw' else '')
        return '-'
