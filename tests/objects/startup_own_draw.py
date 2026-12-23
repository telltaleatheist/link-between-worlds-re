"""The draws with commands or shaders of their own (docs/bch.md, "Type 2" and "The shader holder's draws") on the original's side of
startup_run.py; own_draw_ops.h is our side. Every value is a hexadecimal word, a float its bits. They draw where startup_mesh_draw.py's do.

  'mztri n'          how many triangles the last instance, a type 2 one, has
  'mzuse k'          which of its two passes is in use
  'mzat v..'         where its triangles are (12 floats)
  'mzbool v'         the word of the file its shader's switches are taken from
  'mzbare k'         pass k has no list of commands
  'mzwords'          both passes' switches and number of corners
  'mzitem i w a n'   the made-up thing i for the shader holder: the ways it is drawn (its byte at +0x12); once drawn it makes the number
                     of things in array a be n (a 3: nothing)
  'mzfill a i..'     those things in the holder's array a; - is a place with none
  'mzpass a k v'     the byte that says the array a is drawn in the pass k
  'mzout v'          the word at 0x0070BA10
  'mznolist k'       one of the holder's lists of commands taken away: 0 the state's, 1 to 3 the shaders'
  'mzgone'           no shader holder
  'mzdraw d k'       the holder's draw d (0 or 1) in the pass k: its answer, then the cursor and what was written since it began. Each thing
                     drawn is noted with the way and how much was written, and writes one pair of words
"""
import struct

import arm_original

OPS = ('mztri', 'mzuse', 'mzat', 'mzbool', 'mzbare', 'mzwords', 'mzitem', 'mzfill', 'mzpass', 'mzout', 'mznolist', 'mzgone', 'mzdraw')
AT = arm_original.HEAP + 0x1EB000   # the things' vtable, then the things, 0x40 apart
HOLDER, OUT, RENDER = 0x0070BA08, 0x0070BA10, 0x0070B960
ARRAYS, LISTS, PASSES = 0x37AF4, 0x37B48, 0x37C88
SLOT = 22   # arm_original's stub slot
DRAWS = (0x002C1E4C, 0x002C21E0)
BX_LR = 0xE12FFF1E


class OwnDrawOps:
    def __init__(self, orig):
        self.o, self.stub, self.then = orig, 0, {}

    def _place(self):
        """The things' vtable: its slots +0x08 to +0x14 each a word of the stub."""
        from unicorn import UC_HOOK_CODE
        o = self.o

        def drawn(uc, pc, size, user):
            i, c = (o.reg(0) - AT) // 0x40 - 1, o.reg(1)
            at = o.u32(c)
            way = (pc - self.stub) // 4
            o.calls.append('shown:%x,%x,%x' % (i, 8 + 4 * way, at - o.u32(c + 4)))
            o.o.write(at, struct.pack('<2I', 0x900 + 0x10 * way + i, 0x000F0000 + i))
            o.put(c, at + 8)
            a, n = self.then[i]
            if a < 3:
                o.put(o.u32(HOLDER) + ARRAYS + 0x1C * a, n)
        self.stub = o.o.stub([BX_LR] * 4, slot=SLOT)
        o.uc.hook_add(UC_HOOK_CODE, drawn, None, self.stub, self.stub + 12)
        for k in range(4):
            o.put(AT + 8 + 4 * k, self.stub + 4 * k)

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        out, inst, holder = '-', o.resload.instance, u(HOLDER)
        x = lambda k: int(words[k], 16)
        if kind == 'mztri':
            o.put(u(inst + 0x178), x(0))
        elif kind == 'mzuse':
            o.put(inst + 0x1CC, x(0))
        elif kind == 'mzat':
            o.o.write(inst + 0x1F0, struct.pack('<12I', *(x(k) for k in range(12))))
        elif kind == 'mzbool':
            o.put(u(inst + 0x1E4), x(0))
        elif kind == 'mzbare':
            o.put(inst + 0x19C + 0x28 * x(0), 0)
        elif kind == 'mzwords':
            out = ';'.join('%x,%x' % (u(u(inst + 0x194 + 0x28 * k)), u(u(inst + 0x198 + 0x28 * k))) for k in range(2))
        elif kind == 'mzitem':
            if not self.stub:
                self._place()
            at = AT + 0x40 * (x(0) + 1)
            o.put(at, AT)
            o.o.write(at + 0x12, bytes([x(1)]))
            self.then[x(0)] = (x(2), x(3))
        elif kind == 'mzfill':
            array = holder + ARRAYS + 0x1C * x(0)
            o.put(array, len(words) - 1)
            for k, w in enumerate(words[1:]):
                o.put(u(array + 8) + 4 * k, 0 if w == '-' else AT + 0x40 * (int(w, 16) + 1))
        elif kind == 'mzpass':
            o.o.write(holder + PASSES + 6 * x(0) + x(1), bytes([x(2)]))
        elif kind == 'mzout':
            o.put(OUT, x(0))
        elif kind == 'mznolist':
            o.put(holder + LISTS + 8 * x(0), 0)
        elif kind == 'mzgone':
            o.put(HOLDER, 0)
        elif kind == 'mzdraw':
            cursor = u(u(RENDER) + 0x40) + 0x10
            yes = o.call(DRAWS[x(0)], [0, x(1), cursor])
            c = struct.unpack('<5I', o.o.read(cursor, 0x14))
            out = '%x;%s;%s' % (yes, ','.join('%x' % w for w in c), o.o.read(c[1], c[0] - c[1]).hex())
        return out, [], False
