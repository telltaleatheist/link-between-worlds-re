"""The meshes drawn (docs/bch.md, "A mesh's drawing") on the original's side of startup_run.py; mesh_draw_ops.h is our side.
Every value is a hexadecimal word, a float its bits. Each draws at the cursor of the first recorded list, begun with
startup_frame_draw.py's 'fdkeep 0 1 0' and ended with 'fdkeep 0 4 0'.

  'mdthings'           before the first 'mditem' of a case: what drawing a made-up thing does
  'mditem i hi lo layer yes'   the made-up thing i to draw: its key, its layer, and whether it says it was drawn. Drawing it is
                       noted with the pass and what the render singleton keeps, which it then changes, and writes one pair of words
  'mdfill w i ...'     those things, in that order, in the array at +0x1870 (w 0) or +0x207C (1), or the list w - 2 at +0x288C
  'mdwalk k'           0x001309A4 with the kind k
  'mdlast x'           the last mesh drawn: - none, i<k> a thing, m<k> the last instance's mesh k, o<k> the one before's
  'mdother'            the last instance is from now on the one before
  'mdruns h m n w ...' the last instance's slot in the render holder's half h: mesh m's runs, n of them, their words
  'mdnolist m x'       mesh m's list of commands taken away: x o its opening one, c its closing one, a group's number, or
                       of its material p the parameters' one, t the textures', s its shader's three; x k u of its
                       texture k the one for unit u
  'mdview v..'         the view the meshes are drawn with (12 floats), and the lights' buffers given to the render singleton
  'mdkeep off v'       what the render singleton keeps of the last mesh: a word at +0x14 or +0x28, a halfword at +0x18, +0x1A or
                       +0x2E, a byte at +0x2C or +0x2D
  'mdstate i off v'    material state i's word at +0x08, halfword at +0x22 or byte at +0xE4; or 0 at +0x13C, +0x144 or +0x14C,
                       a texture's list of commands taken away
  'mdblock w i off n v'   n bytes of the lights' block: light row i (w 0), environment i (w 1) or the lights' table (w 2)
  'mdplace i at n'     row i's commands in both of the table's lists: from byte `at`, n bytes
  'mdlinks m on x..'   mesh m's list of what is attached to it: whether it is looked at, then things attached: a number, with n
                       one that has nothing to call, with u one that takes itself out as it is called; each call is noted
  'mdgeometry m v'     the number of the geometry shader in mesh m's shader record
  'mdtable m i v'      the first byte of mesh m's lighting table i
  'mdsame m i j'       mesh m's lighting table i made its table j
  'mdmarks v'          the word at 0x0070BB6C
  'mdtested m v'       mesh m's byte at +0xB1 (type 0's meshes)
  'mdsurface k'        the instance whose material a faded mesh's depth is written with: none (0), the one before the last (1), or that
                       one with no meshes from now on (2)
  'mdlists a b'        the render singleton's lists at +0x2BE8 and +0x2BF0: that many words from the lights' block's start and from
                       0x80 on, or none
  'mdtexture i m k u'  the i-th texture to attach ('mdlinks' has it as t<i>): texture k of mesh m's material (-: none), for unit u
  'mdcall i k'         how the i-th texture is called: its delegate with no object (0), no function (1), a plain one (2), or its slot +0x00, whose
                       answer nothing reads (3)
  'mdfilter c v..'     the picture's filter's own attachment ('mdlinks' has it as f), each of its six colors taken where c has its
                       bit
  'mdgone x [m]'       made null: 0 the lights' singleton, 1 the lights' buffers, 2 their table, 3 mesh m's links, 4 the view
  'mddraw m k'         the last instance's mesh m's slot +0x08 in the pass k: its answer, what the render singleton then keeps,
                       and the flags of the mesh's material state
  'mdgive m s'         0x001708A0 on it, its shader too with s; no answer of its own, else as 'mddraw'
  'mdmark m a b'       mesh m's halfwords at +0xA4 and +0xA6
  'mdshape m'          0x00170558 on it
  'mdfog i v'          environment i's fog with a table made from the number v
  'mdmadeup b'         ours alone: from here on (b 1) things are made that the game can't have, and what our renderer is told isn't compared
  'mdtables m i'       0x00565A10 for mesh m's material and light row i, the stack below it cleared
  'mdrow i'            0x003FC2F8 for material state i
'mddraw' and the ones after it, and 'mdwalk', answer with the last mesh drawn, the cursor and what was written since it began.
"""
import struct

import arm_original

OPS = ('mdthings', 'mditem', 'mdfill', 'mdwalk', 'mdlast', 'mdother', 'mdruns', 'mdnolist', 'mddraw', 'mdshape',
       'mdview', 'mdkeep', 'mdstate', 'mdblock', 'mdplace', 'mdlinks', 'mdgeometry', 'mdgone', 'mdtables', 'mdrow', 'mdgive', 'mdmark', 'mdtable', 'mdmarks', 'mdsame', 'mdtested',
       'mdsurface', 'mdlists', 'mdtexture', 'mdcall', 'mdfilter', 'mdmadeup', 'mdfog')
RENDER, HOLDER, LIGHTS = 0x0070B960, 0x0070B928, 0x0070BB18
AT = arm_original.HEAP + 0x1E3000   # the things' vtable, then the things
SLOT_DRAWN, SLOT_TYPE = 28, 29      # arm_original's stub slots
VIEW, ATTACHED = AT + 0x5000, AT + 0x5100   # 'mdview', and what 'mdlinks' attaches (0x40 bytes each)
STATE = 0x154
TEXTURES = AT + 0x5800   # 'mdtexture': 0x60 bytes each
FILTER = AT + 0x5C00
BX_LR, NO = 0xE12FFF1E, 0xE3A00000   # mov r0, #0


def call_giving_tables(o, fn, ints):
    """A call that may reach 0x00565A10, with the stack below that cleared as it starts: for a table the material doesn't have it takes a
    bit from there (docs/fixes.md)."""
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_SP
    hook = o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: o.o.write(uc.reg_read(UC_ARM_REG_SP) - 0x400, bytes(0x400)), None, 0x00565A10, 0x00565A10)
    try:
        return o.call(fn, ints)
    finally:
        o.uc.hook_del(hook)


class MeshDrawOps:
    def __init__(self, orig):
        self.o, self.yes, self.other, self.attach, self.leaves = orig, {}, 0, None, set()

    @staticmethod
    def _item(i):
        return AT + 0x40 + 0x100 * i

    def _name(self, p):
        """Which mesh or thing is at `p`."""
        u, now = self.o.u32, self.o.resload.instance
        if not p:
            return '-'
        if AT <= p < AT + 0x4000:
            return 'i%x' % ((p - AT) // 0x100)
        for name, inst in (('m', now), ('o', self.other)):
            for first, at in ((0, 0x5C), (0x80, 0x68)):
                for k in range(u(inst + at) if inst else 0):
                    if u(u(inst + at + 8) + 4 * k) == p:
                        return '%s%x' % (name, first + k)
        return '?'

    def _place(self):
        """The vtable of the made-up things."""
        from unicorn import UC_HOOK_CODE
        from unicorn.arm_const import UC_ARM_REG_R0
        o = self.o

        def drawn(uc, pc, size, user):
            i, c, rs = (o.reg(0) - AT) // 0x100, o.reg(2), o.u32(RENDER)
            o.calls.append('item:%x,%x,%x,%s,%s' % (i, o.reg(1), o.u32(rs + 0x14), o.o.read(rs + 0x18, 4).hex(), self._name(o.u32(rs + 0x1C))))
            o.put(rs + 0x14, 0x100 + i)
            o.o.write(rs + 0x18, struct.pack('<2H', i, 0x10 + i))
            o.o.write(o.u32(c), struct.pack('<2I', 0x500 + i, 0x000F0000 + i))
            o.put(c, o.u32(c) + 8)
            uc.reg_write(UC_ARM_REG_R0, self.yes[i])
        stub = o.o.stub([BX_LR], slot=SLOT_DRAWN)
        o.uc.hook_add(UC_HOOK_CODE, drawn, None, stub, stub)
        o.put(AT, o.o.stub([NO, BX_LR], slot=SLOT_TYPE))
        o.put(AT + 8, stub)

    def _state(self, i):
        o = self.o
        return o.u32(o.u32(o.resload.instance + 0x20)) + STATE * i

    def _attach(self, links, on, things):
        """Mesh links holding these things, each with a call of its own at the second word of the made-up things' stub."""
        from unicorn import UC_HOOK_CODE
        o = self.o
        if self.attach is None:
            def called(uc, pc, size, user):
                k, d = (o.reg(0) - ATTACHED) // 0x40, o.reg(1)
                c, state = o.u32(d), o.u32(d + 4)
                o.calls.append('attached:%x,%x,%x' % (k, o.u32(c) - o.u32(c + 4), (state - self._state(0)) // STATE))
                o.o.write(o.u32(c), struct.pack('<2I', 0x700 + k, 0x000F0000 + k))
                o.put(c, o.u32(c) + 8)
                if k in self.leaves:
                    o.o.write(ATTACHED + 0x40 * k + 0x10, bytes(8))
            self.attach = o.o.stub([BX_LR, BX_LR], slot=SLOT_DRAWN) + 4
            o.uc.hook_add(UC_HOOK_CODE, called, None, self.attach, self.attach)
        self.leaves = {int(t[:-1], 16) for t in things if t[-1] == 'u'}
        at = [links + 4]
        for t in things:
            if t == 'f':
                at.append(FILTER + 0x10)
                continue
            if t[0] == 't':
                at.append(TEXTURES + 0x60 * int(t[1:], 16) + 0x10)
                continue
            k = int(t.rstrip('nu'), 16)
            p = ATTACHED + 0x40 * k
            o.o.write(p, bytes(0x40))
            o.put(p + 0x18, p)
            o.put(p + 0x20, 0 if t[-1] == 'n' else p + 0x28)   # what it calls: an object whose vtable is its next word
            o.put(p + 0x28, p + 0x2C)
            o.put(p + 0x2C, self.attach)
            at.append(p + 0x10)
        for a, b in zip(at, at[1:] + at[:1]):
            o.put(a + 4, b)
            o.put(b, a)
        o.put(links + 0xC, len(things))
        o.o.write(links + 0x10, bytes([on]))

    def _fill(self, w, items):
        o, u = self.o, self.o.u32
        rs = u(RENDER)
        if w < 2:
            pool = rs + (0x1870, 0x207C)[w]
            o.put(pool, len(items))
            for k, i in enumerate(items):
                o.put(u(pool + 8) + 4 * k, self._item(i))
            return
        head = rs + 0x288C + 0xC * (w - 2)
        at = [head] + [self._item(i) + 4 + 0x10 * (w - 2) for i in items]
        for k, a in enumerate(at):
            o.put(a, at[k - 1])
            o.put(a + 4, at[(k + 1) % len(at)])
        for i, a in zip(items, at[1:]):
            o.put(a + 8, self._item(i))
        o.put(head + 8, len(items))

    def _mesh(self, k, inst=None):
        """The last instance's mesh k, or another's: of its list at +0x5C, or from 80 on of the one at +0x68."""
        u, inst = self.o.u32, inst or self.o.resload.instance
        return u(u(inst + 0x64) + 4 * k) if k < 0x80 else u(u(inst + 0x70) + 4 * (k - 0x80))

    def _written(self):
        o, u = self.o, self.o.u32
        rs = u(RENDER)
        c = struct.unpack('<5I', o.o.read(u(rs + 0x40) + 0x10, 0x14))
        return '%s;%s;%s' % (self._name(u(rs + 0x1C)), ','.join('%x' % w for w in c), o.o.read(c[1], c[0] - c[1]).hex())

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        out, rs = '-', u(RENDER)
        x = lambda k: int(words[k], 16)
        if kind == 'mdthings':
            self._place()
        elif kind == 'mditem':
            at = self._item(x(0))
            o.o.write(at, bytes(0x8C))
            o.put(at, AT)
            o.o.write(at + 0x78, struct.pack('<2I', x(2), x(1)))
            o.o.write(at + 0x87, bytes([x(3)]))
            self.yes[x(0)] = x(4)
        elif kind == 'mdfill':
            self._fill(x(0), [int(w, 16) for w in words[1:]])
        elif kind == 'mdlast':
            w = words[0]
            if w == '-':
                p = 0
            elif w[0] == 'i':
                p = self._item(int(w[1:], 16))
            else:
                p = self._mesh(int(w[1:], 16), None if w[0] == 'm' else self.other)
            o.put(rs + 0x1C, p)
        elif kind == 'mdother':
            self.other = o.resload.instance
        elif kind == 'mdruns':
            half = u(HOLDER) + 0x10 + 0x5C1C * x(0)
            slot = u(o.resload.instance + 0x13C)
            r = u(u(half + 0x88) + 0x70 * (slot if u(half + 0x80) > slot else 0)) + 12 * x(1)
            o.o.write(r + 8, bytes([x(2)]))
            o.o.write(u(r), struct.pack('<%dI' % (len(words) - 3), *[int(w, 16) for w in words[3:]]))
        elif kind == 'mdnolist':
            if words[1] == 's':
                o.o.write(u(u(u(self._mesh(x(0)) + 0x94)) + 8) + 8, bytes(24))
                return '-', [], False
            record, material = u(self._mesh(x(0)) + 0x90), u(self._mesh(x(0)) + 0x94)
            if words[1] == 'x':
                o.put(u(material + 4 + 4 * x(2)) + 8 * x(3), 0)
                return '-', [], False
            o.put({'o': record + 8, 'c': record + 0x18, 'p': u(material) + 0xC8, 't': material + 0x10}.get(words[1]) or u(record + 0x10) + 0x34 * x(1) + 0x2C, 0)
        elif kind == 'mdwalk':
            o.call(0x001309A4, [rs, u(rs + 0x40) + 0x10, u(rs + 0x28D0), x(0)])
            out = self._written()
        elif kind == 'mdview':
            o.o.write(VIEW, struct.pack('<12I', *[int(w, 16) for w in words]))
            o.put(rs + 0x20, VIEW)
            o.put(rs + 0x24, u(LIGHTS) + 0x10)
        elif kind == 'mdkeep':
            n = {0x14: 4, 0x28: 4, 0x2C: 1, 0x2D: 1}.get(x(0), 2)
            o.o.write(rs + x(0), x(1).to_bytes(n, 'little'))
        elif kind == 'mdstate':
            o.o.write(self._state(x(0)) + x(1), x(2).to_bytes({0x22: 2, 0xE4: 1}.get(x(1), 4), 'little'))
        elif kind == 'mdblock':
            b = u(LIGHTS) + 0x10
            at = (lambda: u(b) + 0x278 * x(1), lambda: u(b + 8) + 0x218 * x(1), lambda: u(b + 0x64))[x(0)]()
            o.o.write(at + x(2), x(4).to_bytes(4, 'little')[:x(3)])
        elif kind == 'mdfog':
            v, steps = x(1), []
            for _ in range(128):
                v = (v * 1103515245 + 12345) & 0xFFFFFFFF
                steps.append(v >> 8)
            o.o.write(u(u(LIGHTS) + 0x18) + 0x218 * x(0) + 8, struct.pack('<132I', 0, 0xF00E6, steps[0], 0x07FF00E8, *steps[1:], 0))
        elif kind == 'mdmadeup':
            pass
        elif kind == 'mdplace':
            table = u(u(LIGHTS) + 0x10 + 0x64)
            for k in range(2):
                o.o.write(u(table + 8 + 0x20 * k) + 4 * x(0), struct.pack('<2H', x(1), x(2)))
        elif kind == 'mdlinks':
            self._attach(u(self._mesh(x(0)) + 0xA8), x(1), words[2:])
        elif kind == 'mdgeometry':
            o.o.write(u(u(u(self._mesh(x(0)) + 0x94)) + 8) + 0x22, struct.pack('<H', x(1)))
        elif kind == 'mdtable':
            o.o.write(u(u(u(self._mesh(x(0)) + 0x94)) + 0x8C + 4 * x(1)), bytes([x(2)]))
        elif kind == 'mdsame':
            tables = u(u(self._mesh(x(0)) + 0x94)) + 0x8C
            o.put(tables + 4 * x(1), u(tables + 4 * x(2)))
        elif kind == 'mdmarks':
            o.put(0x0070BB6C, x(0))
        elif kind == 'mdtested':
            o.o.write(self._mesh(x(0)) + 0xB1, bytes([x(1)]))
        elif kind == 'mdsurface':
            o.put(rs + 0x2BE4, self.other if x(0) else 0)
            if x(0) == 2:
                o.put(self.other + 0x5C, 0)
        elif kind == 'mdlists':
            block = u(u(LIGHTS) + 0x74)
            for at, start, n in ((0x2BE8, 0, x(0)), (0x2BF0, 0x80, x(1))):
                o.o.write(rs + at, struct.pack('<2I', block + start if n else 0, n))
        elif kind == 'mdtexture':
            p = TEXTURES + 0x60 * x(0)
            o.o.write(p, bytes(0x60))
            o.put(p, 0x006E16C8)
            o.put(p + 0x18, p)
            o.put(p + 0x20, p + 0x24)
            o.o.write(p + 0x24, struct.pack('<4I', 0x006F7B6C, p, 8, 1))   # its slot +0x08, called virtually
            texture = 0 if words[2] == '-' else u(u(self._mesh(x(1)) + 0x94) + 4 + 4 * x(2))
            o.o.write(p + 0x3C, struct.pack('<2I', texture, x(3)))
        elif kind == 'mdcall':
            p = TEXTURES + 0x60 * x(0)
            o.o.write(p + 0x24, struct.pack('<4I', 0x006F7B6C, p if x(1) else 0, *[(8, 1), (0, 0), (0x00330018, 0), (0, 1)][x(1)]))
        elif kind == 'mdfilter':
            o.o.write(FILTER, bytes(0x60))
            o.put(FILTER, 0x006E62C8)
            o.put(FILTER + 0x18, FILTER)
            o.put(FILTER + 0x20, FILTER + 0x24)
            o.o.write(FILTER + 0x24, struct.pack('<4I', 0x006F7B6C, FILTER, 8, 1))
            o.o.write(FILTER + 0x39, b''.join(struct.pack('<IB', x(1 + k), x(0) >> k & 1) for k in range(6)))
        elif kind == 'mdgone':
            o.put((lambda: LIGHTS, lambda: rs + 0x24, lambda: u(LIGHTS) + 0x74, lambda: self._mesh(x(1)) + 0xA8, lambda: rs + 0x20)[x(0)](), 0)
        elif kind == 'mdtables':
            o.o.write(arm_original.STACK_TOP - 0x400, bytes(0x400))
            o.call(0x00565A10, [u(self._mesh(x(0)) + 0x94), u(rs + 0x40) + 0x10, u(u(LIGHTS) + 0x10) + 0x278 * x(1) + 4])
            out = self._written()
        elif kind == 'mdrow':
            o.call(0x003FC2F8, [u(rs + 0x40) + 0x10, self._state(x(0)), u(u(LIGHTS) + 0x74)])
            out = self._written()
        elif kind == 'mdmark':
            o.o.write(self._mesh(x(0)) + 0xA4, struct.pack('<2H', x(1), x(2)))
        elif kind in ('mddraw', 'mdgive'):
            m = self._mesh(x(0))
            cursor = u(rs + 0x40) + 0x10 if rs else 0
            yes = call_giving_tables(o, *((u(u(m) + 8), [m, x(1), cursor]) if kind == 'mddraw' else (0x001708A0, [m, cursor, x(1)])))
            yes = yes if kind == 'mddraw' else 0
            kept = '%x,%s,%x,%s' % (u(rs + 0x14), o.o.read(rs + 0x18, 4).hex(), u(rs + 0x28), o.o.read(rs + 0x2C, 4).hex())
            flags = o.o.read(self._state(struct.unpack('<H', o.o.read(u(m + 0x90), 2))[0]), 2).hex()
            out = '%x;%s;%s;' % (yes, kept, flags) + self._written()
        elif kind == 'mdshape':
            cursor = u(rs + 0x40) + 0x10 if rs else 0
            o.call(0x00170558, [self._mesh(x(0)), cursor])
            out = self._written()
        return out, [], False
