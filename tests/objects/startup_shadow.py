"""The shadows (docs/render-task.md, "The shadows drawn") on the original's side of startup_run.py; shadow_ops.h is our side. The
shadow shapes are made first ('rshw').

  'mhmake i s'        shadow i made with shape s (0x002C3980)
  'mhfree i'          shadow i destroyed (0x002C3B08)
  'mhset i off v'     a byte of shadow i, or its halfword at +0xA4
  'mhat i f..'        where shadow i is: its rotation (9 floats), its position and its scale
  'mhview b n f..'    the first view the shadows are looked for in: whether its box counts and how many planes do, then the box
                      (6 floats) and the planes (4 each)
  'mhin f..'          0x0051E740 on a box (6 floats)
  'mhseen i n'        0x002C35A4 on shadow i, n times: each answer
  'mhone i k'         0x002C3870 on shadow i with shape k's model
  'mhstate f'         the flags of the state the shadows' first two draws take their material from
  'mhuse r v..'       the shapes' +0x150 (r), and the four draws' +0x95
  'mhpass d k'        0x0058D680 on draw d in pass k
  'mhdraw d k'        0x00518694 on draw d in pass k: its answer, what the render singleton then keeps, and what was written
  'mhkind d v'        which of the two lists draw d is of (+0x96)
  'mhoff i n'         shadow i taken out of its list, as one that is hidden is, the list's count then n
  'mhgeometry n'      the number of the shader's geometry shader (ffff: none)
  'mhnolist'          the first two draws' shader's three lists of commands taken away
  'mhshape k i'       shape k's model made shape i's, or none (-)
'mhmake', 'mhseen' and 'mhone' answer with the shadow's bytes and both lists too, 'mhfree' with the lists.
"""
import struct

import arm_original

OPS = ('mhmake', 'mhfree', 'mhset', 'mhat', 'mhview', 'mhin', 'mhseen', 'mhone', 'mhstate', 'mhuse', 'mhpass', 'mhdraw', 'mhshape', 'mhkind', 'mhoff', 'mhnolist', 'mhgeometry')
AT = arm_original.HEAP + 0x1E9800   # the shadows, 0x100 apart
SHAPES, RENDER = 0x0070BCD0, 0x0070B960


class ShadowOps:
    def __init__(self, orig):
        self.o, self.hooked = orig, False

    def _shadow(self, i):
        return self.o.o.read(AT + 0x100 * i + 0x18, 0xA8 - 0x18).hex() + self._lists()

    def _lists(self):
        o, shapes, out = self.o, self.o.u32(SHAPES), ''
        for k in range(2):
            head = shapes + 0x118 + 0x10 * k
            names, n = [], o.u32(head + 4)
            while n != head:
                names.append('%x' % ((n - AT) // 0x100))
                n = o.u32(n + 4)
            out += '/%x:%s' % (o.u32(head + 8), ','.join(names))
        return out

    def _tables(self):
        """What 0x00565A10 finds on its stack for a lighting table that isn't there (docs/fixes.md): zeros."""
        from unicorn import UC_HOOK_CODE
        from unicorn.arm_const import UC_ARM_REG_SP
        if not self.hooked:
            self.hooked = True
            uc = self.o.o.uc
            uc.hook_add(UC_HOOK_CODE, lambda *_: uc.mem_write(uc.reg_read(UC_ARM_REG_SP) + 4, bytes(6)), None, 0x00565A28, 0x00565A28)

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        out, shapes, rs = '-', u(SHAPES), u(RENDER)
        x = lambda k: int(words[k], 16)
        at = AT + 0x100 * x(0) if kind in ('mhmake', 'mhfree', 'mhset', 'mhat', 'mhseen', 'mhone', 'mhoff') else 0
        floats = lambda k: b''.join(struct.pack('<I', int(w, 16)) for w in words[k:])
        if kind == 'mhmake':
            o.o.write(at, b'\xAA' * 0xA8)
            o.call(0x002C3980, [at, x(1)])
            o.o.write(at + 0x19, bytes(3))   # left as the heap had them
            out = self._shadow(x(0))
        elif kind == 'mhfree':
            o.call(0x002C3B08, [at])
            out = self._lists()
        elif kind == 'mhset':
            o.o.write(at + x(1), x(2).to_bytes(2 if x(1) == 0xA4 else 1, 'little'))
        elif kind == 'mhat':
            o.o.write(at + 0x64, floats(1))
        elif kind == 'mhview':
            o.o.write(rs + 0x28F0, floats(2))
            o.o.write(rs + 0x2968, bytes([x(0), x(1)]))
        elif kind == 'mhin':
            box = arm_original.STACK_TOP - 0x40
            o.o.write(box, floats(0))
            out = '%x' % o.call(0x0051E740, [rs, box])
        elif kind == 'mhseen':
            out = ''.join('%x' % o.call(0x002C35A4, [at]) for _ in range(x(1))) + ';' + self._shadow(x(0))
        elif kind == 'mhone':
            uniforms = u(u(u(shapes + 0x30) + 0xB0))
            o.call(0x002C3870, [at, u(rs + 0x40) + 0x10, uniforms, u(shapes + 0x10 + 4 * x(1))])
            out = self._shadow(x(0)) + ';' + o.mesh_draw._written()
        elif kind == 'mhstate':
            for model in (0x30, 0x34):
                o.o.write(u(u(u(shapes + model) + 0x24)), struct.pack('<H', x(0)))
        elif kind == 'mhuse':
            o.o.write(shapes + 0x150, bytes([x(0)]))
            for k in range(4):
                o.o.write(u(shapes + 0x140 + 4 * k) + 0x95, bytes([x(1 + k)]))
        elif kind == 'mhkind':
            o.o.write(u(shapes + 0x140 + 4 * x(0)) + 0x96, bytes([x(1)]))
        elif kind == 'mhoff':
            o.call(0x0010F1F8, [at + 0x10])
            o.put(shapes + 0x120, x(1))
        elif kind == 'mhgeometry':
            for model in (0x30, 0x34):
                o.o.write(u(u(u(u(u(shapes + model) + 8) + 0x34)) + 8) + 0x22, struct.pack('<H', x(0)))
        elif kind == 'mhnolist':
            for model in (0x30, 0x34):
                o.o.write(u(u(u(u(u(shapes + model) + 8) + 0x34)) + 8) + 8, bytes(24))
        elif kind == 'mhshape':
            o.put(shapes + 0x10 + 4 * x(0), 0 if words[1] == '-' else u(shapes + 0x10 + 4 * x(1)))
        elif kind == 'mhpass':
            out = '%x' % o.call(0x0058D680, [u(shapes + 0x140 + 4 * x(0)), x(1)])
        elif kind == 'mhdraw':
            self._tables()
            yes = o.call(0x00518694, [u(shapes + 0x140 + 4 * x(0)), x(1), u(rs + 0x40) + 0x10])
            out = '%x;%x,%s,%x,%s;' % (yes, u(rs + 0x14), o.o.read(rs + 0x18, 4).hex(), u(rs + 0x28), o.o.read(rs + 0x2C, 4).hex())
            out += o.mesh_draw._written()
        return out, [], False
