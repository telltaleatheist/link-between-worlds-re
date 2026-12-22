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
"""
import struct

import arm_original

OPS = ('fdblock', 'fdset', 'fdput', 'fddraw', 'fdlayer', 'fdclear', 'fdfill', 'fdout', 'fdcopy')
FRAMEWORK, MGR, CURSOR = 0x00714FA8, 0x0079CAB8, 0x00715480
SELECT_BLOCK, SLOT, LAYER, CLEAR, FILL, COPY, CALL_TREE = \
    0x005FF418, 0x00323180, 0x00496358, 0x003CB588, 0x003CB5F0, 0x004964F8, 0x00490B60
COLOR = arm_original.HEAP + 0x1D0000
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
