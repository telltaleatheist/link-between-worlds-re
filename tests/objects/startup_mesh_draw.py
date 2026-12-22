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
  'mdnolist m x'       mesh m's list of commands taken away: x o its opening one, c its closing one, or a group's number
  'mddraw m k'         the last instance's mesh m's slot +0x08 in the pass k: its answer
  'mdshape m'          0x00170558 on it
The last three and 'mdwalk' answer with the last mesh drawn, the cursor and what was written since it began.
"""
import struct

import arm_original

OPS = ('mdthings', 'mditem', 'mdfill', 'mdwalk', 'mdlast', 'mdother', 'mdruns', 'mdnolist', 'mddraw', 'mdshape')
RENDER, HOLDER = 0x0070B960, 0x0070B928
AT = arm_original.HEAP + 0x1E3000   # the things' vtable, then the things
SLOT_DRAWN, SLOT_TYPE = 28, 29      # arm_original's stub slots
BX_LR, NO = 0xE12FFF1E, 0xE3A00000   # mov r0, #0


class MeshDrawOps:
    def __init__(self, orig):
        self.o, self.yes, self.other = orig, {}, 0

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
            for k in range(u(inst + 0x5C) if inst else 0):
                if u(u(inst + 0x64) + 4 * k) == p:
                    return '%s%x' % (name, k)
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

    def _mesh(self, k):
        u, inst = self.o.u32, self.o.resload.instance
        return u(u(inst + 0x64) + 4 * k)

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
                inst = o.resload.instance if w[0] == 'm' else self.other
                p = u(u(inst + 0x64) + 4 * int(w[1:], 16))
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
            record = u(self._mesh(x(0)) + 0x90)
            o.put({'o': record + 8, 'c': record + 0x18}.get(words[1]) or u(record + 0x10) + 0x34 * x(1) + 0x2C, 0)
        elif kind == 'mdwalk':
            o.call(0x001309A4, [rs, u(rs + 0x40) + 0x10, u(rs + 0x28D0), x(0)])
            out = self._written()
        elif kind == 'mddraw':
            m = self._mesh(x(0))
            out = '%x' % o.call(u(u(m) + 8), [m, x(1), u(rs + 0x40) + 0x10]) + ';' + self._written()
        elif kind == 'mdshape':
            cursor = u(rs + 0x40) + 0x10 if rs else 0
            o.call(0x00170558, [self._mesh(x(0)), cursor])
            out = self._written()
        return out, [], False
