"""The frame's drawing (the framework's slot +0x68, 0x00323180; docs/startup-world.md, "The frame's drawing") on the
original's side of startup_run.py, after the run; frame_draw_ops.h is our side. Every value is a hexadecimal word, a float
its bits.

  'fdblock i'            the frame's command block i made current; 2: none
  'fdset w at v'         a field of a screen's setup: w 0 the framework's own (+0xD4), 1 the top target's, 2 the bottom's
  'fdput what v ...'     mask (+0x168), nobottom (+0x189), frame (+0x124), color (the creation argument's four, +0x74),
                         places (its four from +0x60: the top's x and y, the bottom's), tree (0: no method tree manager)
  'fddraw n'             the slot whole. Each tree's draw, unless the tree is paused, writes n pairs of words
  'fdlayer n'            the slot's clear of a draw layer (0x00496358)
  'fdclear f s d r g b a'  the top target's clear (0x003CB588): flags, stencil, depth, color
  'fdfill f s'           0x003CB5F0 on the top target's setup: flags, and the list split first or not
  'fdout w'              a screen's copy out: 0 the top's (0x0049AAC8), 1 the right eye's (0x0049AE58), 2 the bottom's (0x0049AA90)
  'fdcopy x y s f'       0x004964F8 for the framework's setup: place, scale, upside down

The answer of the last six is the current block: its records and commands, byte for byte, and both targets' setups.

What a screen's drawing opens with, after 'primprep' and, for the faders, 'fset':
  'fdui'                 no game UI (0x0070B800)
  'fdnone k'             made null: 0 the renderer, 1 its implementation, 2 the display state, 3 the current target, 4 the
                         fader set, 5 the fader set's last task; 6: its list counted as one entry whatever it has
  'fdfresh'              the block's unwritten memory filled with 0xCD, so what a draw leaves unwritten shows
  'fdconst i r'          mesh i's attribute r made a constant, its commands to be made again
  'fdview x0 y0 x1 y1 p' the test's viewport and its posture
  'fdtint r g b a'       the color of the entry 'rcent' made last
  'fdopen s v'           0x0014A40C for screen s, over the viewport (v 0: none)
  'fdcovers f v'         0x0014B3D8, the flag f, over the viewport (v 0: none)
  'fdbegin', 'fdend'     the renderer's 0x00495090 and 0x00495080
  'fdquad t w*13'        0x00495130: turned or not, then the place, the size and the two colors
  'fdkind k p'           0x004979CC to kind k with picture p (0 none, 1 or 2 made up)
  'fdmesh i'             0x004968B4 for mesh i with its own indices
The answer of the last seven is the block's too, with the commands past the cursor, the renderer's state, its texture unit
and the display state's.
  'fdsrt w*9'            0x00491D78 alone for a scale, a turn and a place; the answer is the matrix
"""
import struct

import arm_original

OPS = ('fdblock', 'fdset', 'fdput', 'fddraw', 'fdlayer', 'fdclear', 'fdfill', 'fdout', 'fdcopy',
       'fdui', 'fdnone', 'fdview', 'fdtint', 'fdopen', 'fdcovers', 'fdbegin', 'fdend', 'fdquad', 'fdkind', 'fdmesh',
       'fdfresh', 'fdconst', 'fdsrt')
PRIM, DISPLAY, TARGET, UI, FADERS = 0x00715190, 0x00715160, 0x00715148, 0x0070B800, 0x00712450
VECTORS = 0x005A8AD0   # the static initializer of sead's colors and four-float vectors
MESHES = [0x32C + 0x7AC * i for i in range(7)] + [0x3920, 0x40CC]
FRAMEWORK, MGR, CURSOR = 0x00714FA8, 0x0079CAB8, 0x00715480
SELECT_BLOCK, SLOT, LAYER, CLEAR, FILL, COPY, CALL_TREE = \
    0x005FF418, 0x00323180, 0x00496358, 0x003CB588, 0x003CB5F0, 0x004964F8, 0x00490B60
COLOR = arm_original.HEAP + 0x1D0000
VIEW, ARG, TASK, STUBS, PICTURES = COLOR + 0x100, COLOR + 0x140, COLOR + 0x200, COLOR + 0x600, COLOR + 0x700
PICTURE = ((0x40, 0x20, 0x18001000, 3, 0), (0x100, 0x80, 0x18012340, 0xC, 4))   # width, height, address, format, last level
TREES = (0x110, 0x394, 0x250)
PUT = {'mask': (0x168, '<I'), 'nobottom': (0x189, '<B'), 'frame': (0x124, '<I'), 'color': (0x74, '<I'),
       'places': (0x60, '<I'), 'tree': (0x20, '<I')}
BYTES = (4, 5, 0x28, 0x38)   # the setup's fields of one byte


class FrameDrawOps:
    def __init__(self, orig):
        self.o = orig

    def setups(self):
        u = self.o.u32
        fw = u(FRAMEWORK)
        return [fw + 0xD4, u(fw + 0x11C) + 0x1C, u(fw + 0x120) + 0x1C]

    def answer(self):
        o, u = self.o, self.o.u32
        block = u(MGR + 0x9C)
        if not block:
            return '-'
        base, count = u(block + 4), u(block + 0x20)
        return '%x,%x,%x:%s:%s;%s' % (
            count, u(block + 0xC), u(block + 0x14), o.o.read(base, u(CURSOR) - base).hex(),
            o.o.read(u(block + 0x18), 28 * count).hex(), ';'.join(o.screens(s) for s in self.setups()[1:]))

    def drawn(self):
        o, u = self.o, self.o.u32
        r, d = u(PRIM), u(DISPLAY)
        p = u(r + 0x20) if r else 0
        out = self.answer()
        if p:
            at, last = u(CURSOR), u(p + 0x4878)
            over = u(p + 0x487C) - at
            out += ';%s;%x,%x,%s,%x,%x,%s,%s' % (
                o.o.read(at, over).hex() if 0 < over < 0x4000 else '-', o.u8(p + 0x324),
                (u(p + 0x328) - PICTURES) // 0x40 + 1 if u(p + 0x328) else 0,
                '%x' % MESHES.index(last - p) if last else '-', u(p + 0x487C), u(p + 0x4880),
                o.o.read(p + 0x4884, 0x70).hex(), o.o.read(r + 0x24, 0x30).hex())
            out += ',' + o.o.read(p + 0x154, 0xD).hex() + o.o.read(p + 0x164, 0xA).hex()
        return out + ';' + '%x,%x,%x,' % (o.u8(d + 0x54), o.u8(d + 0xA8), o.u8(d + 0xA9)) + o.o.read(d + 0xD4, 0x10).hex() + \
            o.o.read(d + 0xE8, 0x18).hex()

    def opening(self, kind, v):
        o, u = self.o, self.o.u32
        r = u(PRIM)
        if kind == 'fdsrt':
            o.o.write(ARG, struct.pack('<9I', *v))
            o.call(0x00491D78, [ARG + 0x40, ARG, ARG + 12, ARG + 24])
            return o.o.read(ARG + 0x40, 0x30).hex(), [], False
        if kind == 'fdui':
            o.put(UI, 0)
        elif kind == 'fdnone':
            faders = u(FADERS)
            if v[0] == 6:
                o.put(faders + 0x54, 1)
                return '-', [], False
            o.put((PRIM, r + 0x20, DISPLAY, TARGET, FADERS, faders + 0x10 + 4 * 14)[v[0]], 0)
        elif kind == 'fdfresh':
            o.o.write(u(CURSOR), b'\xCD' * (u(CURSOR + 4) - u(CURSOR)))
        elif kind == 'fdconst':
            m = u(r + 0x20) + MESHES[v[0]]
            o.put(m, 0)
            o.o.write(m + 0x6A0 + 0x14 * v[1], b'\x01')
        elif kind == 'fdview':
            o.o.write(VIEW, struct.pack('<6I', 0, *v[:5]))
        elif kind == 'fdtint':
            o.o.write(u(u(FADERS) + 0x4C) - 0x10, struct.pack('<4I', *v))
        else:
            o.call(VECTORS, [])
            o.gfx.direct = True
            if kind == 'fdopen':
                o.o.write(ARG, struct.pack('<2I', v[0], VIEW if v[1] else 0))
                o.call(0x0014A40C, [u(FADERS), ARG])
            elif kind == 'fdcovers':
                o.put(TASK + 0x1B8, VIEW if v[1] else 0)
                o.call(0x0014B3D8, [TASK, v[0]])
            elif kind == 'fdbegin':
                o.call(0x00495090, [r])
            elif kind == 'fdend':
                o.call(0x00495080, [r])
            elif kind == 'fdquad':
                o.o.write(ARG, struct.pack('<14I', *v[1:14], v[0]))
                o.call(0x00495130, [r, ARG])
            elif kind == 'fdkind':
                stubs = b''.join(struct.pack('<2I', 0xE5900004 + 4 * i, 0xE12FFF1E) for i in range(5))   # ldr r0, [r0, ..]; bx lr
                o.o.write(STUBS, struct.pack('<4I', 0, 0, 0, 0) + struct.pack('<5I', *(STUBS + 0x40 + 8 * i for i in range(5))))
                o.o.write(STUBS + 0x40, stubs)
                for i, p in enumerate(PICTURE):
                    o.o.write(PICTURES + 0x40 * i, struct.pack('<6I', STUBS, *p))
                o.call(0x004979CC, [u(r + 0x20), v[0], PICTURES + 0x40 * (v[1] - 1) if v[1] else 0])
            else:
                m = u(r + 0x20) + MESHES[v[0]]
                o.call(0x004968B4, [u(r + 0x20), m, m + 0x794])
            o.gfx.direct = False
            return self.drawn(), [], False
        return '-', [], False

    def op(self, kind, rest):
        from unicorn import UC_HOOK_CODE
        o, u = self.o, self.o.u32
        words = rest.split()
        fw = u(FRAMEWORK)
        if kind == 'fdput':
            at, form = PUT[words[0]]
            for i, w in enumerate(words[1:]):
                o.o.write(fw + at + 4 * i, struct.pack(form, int(w, 16)))
            return '-', [], False
        v = [int(w, 16) for w in words]
        if kind in OPS[9:]:
            return self.opening(kind, v)
        if kind == 'fdblock':
            o.call(SELECT_BLOCK, [u(fw + 0x128 + 4 * v[0]) if v[0] < 2 else 0])
            return '-', [], False
        if kind == 'fdset':
            o.o.write(self.setups()[v[0]] + v[1], struct.pack('<B' if v[1] in BYTES else '<I', v[2]))
            return '-', [], False
        if kind == 'fddraw':
            trees = u(fw + 0x20)

            def draw(uc, pc, size, user):
                tree = o.reg(0) - trees
                if not trees or tree not in TREES or u(trees + tree + 0x44) & 1:
                    return
                at = u(CURSOR)
                o.o.write(at, b''.join(struct.pack('<2I', tree + i, 0x000F0000 | i) for i in range(v[0])))
                o.put(CURSOR, at + 8 * v[0])
                o.calls.append('D%x' % tree)
            hook = o.uc.hook_add(UC_HOOK_CODE, draw, None, CALL_TREE, CALL_TREE)
            o.uc.ctl_flush_tb()
            try:
                o.call(SLOT, [fw])
            finally:
                o.uc.hook_del(hook)
                o.uc.ctl_flush_tb()
        elif kind == 'fdlayer':
            o.call(LAYER, [fw, v[0]])
        elif kind == 'fdclear':
            o.o.write(COLOR, struct.pack('<4I', *v[3:7]))
            o.call(CLEAR, [u(fw + 0x11C), v[0], COLOR, v[1]], [v[2]])
        elif kind == 'fdout':
            o.call((0x0049AAC8, 0x0049AE58, 0x0049AA90)[v[0]], [fw])
        elif kind == 'fdfill':
            o.call(FILL, [self.setups()[1], v[0], v[1]])
        else:
            o.call(COPY, [u(fw + 0x130), fw + 0xD4] + v)
        return self.answer(), [], False
