"""The pictures drawn beforehand (docs/startup-world.md, "The picture under the world") on the original's side of startup_run.py;
eye_views_ops.h is our side. Every value is a hexadecimal word. View 0 and 1 are the render singleton's two; the test's own are 2 to 7.

  'eymake' 'eydrop'     0x0012F914 and 0x0012F62C; the first may free the test's own views, so they are forgotten
  'eyput what v ..'     node o v (the screen capture's node's byte at +0xD or +0xE), vram k n (bank A with bit 0 and B with bit 1 left with n
                        bytes), or a pointer taken away: nonode, ui, nocap (the heap for captures), gx, root (the resource root), actors;
                        or list, the singleton's list of instances emptied
  'eyheap w n'          a heap of n bytes in the game's own for captures, from now on the one for captures
                        (w 0), the current one (1) or the resource root's (2); n 0: none, for the last two
  'eyactors'            the object at 0x00706E20 with eight empty places
  'eyactor i k gone'    an actor of kind k in place i, its number i << 22 | 1, gone or not
  'eyinst i w n f'      a made-up instance last in the singleton's list, flags f: 0 none at its node, 1 of no world pair, 2 of one with number n
  'eynew i e'           a view made in the current heap: one that follows (0x0030022C), or with e 1 an eye's
  'eyset i w h m a c d' 0x002FF8A4 on it (ff: none): size, pointers, four bytes a pixel, from the heap for captures or none, depth at d
  'eypoke i o v'        its byte at +0x18C to +0x18E or its flags; or made null: +0x98, its viewport's commands (18), its picture (3c)
  'eyadd i' 'eyremove i'   0x002FF5BC and 0x002C32C8 (ff: none)
  'eyagain k i'         another node of view i last in the holder's list
  'eyrepeats n k'       0x0049F500 on that list, its count set to n and, with k 1, that of node 0 before it lost, with 2 after it
  'eyclear i b' 'eydraw i g' 'eystep i'   its slots +0x10 (the block, and whether its picture is all 0xFF) and +0x14 (at the cursor of
                        the g'th recorded list), and 0x002FFDE8
  'eylook'              nothing

Each answers with the holder's list, the instances' flags, the views' heap, every heap, and the blocks
each view is made of.
"""
import struct

import block_compare

OPS = ('eymake', 'eydrop', 'eyput', 'eyheap', 'eyactors', 'eyactor', 'eyinst', 'eynew', 'eyset', 'eypoke', 'eyadd', 'eyremove', 'eyagain',
       'eyrepeats', 'eyclear', 'eydraw', 'eystep', 'eylook')
RENDER, HOLDER, UI, TASK_RENDER, GX, ROOT, ACTORS = 0x0070B960, 0x0070BBD8, 0x0070B800, 0x00712F70, 0x0070BB50, 0x00712538, 0x00706E20
AT, SIZE = 0x2C800000, 0x42000   # this module's own memory
OBJECT, TABLE, ACTOR, INSTANCE, NODE, AGAIN = AT, AT + 0x3F000, AT + 0x3F100, AT + 0x41000, AT + 0x41C00, AT + 0x41D00
VTABLES = {0x15F: 0x006C8924, 0x160: 0x006EE554, 0x161: 0x006EC148}   # MapVRSimple's, MapVRHera's and MapVRSky's
OTHER = 0x006D6DA8   # AreaChangeClip's, for any other kind
MAKE, DROP, NEW, SET_UP, ADD, REMOVE, STEP = 0x0012F914, 0x0012F62C, 0x0030022C, 0x002FF8A4, 0x002FF5BC, 0x002C32C8, 0x002FFDE8
REPEATS, EYE_VTABLE = 0x0049F500, 0x006EAA48
VALUES = 0x005E0A84   # the static initializer of the turn and the offset a view begins with


class EyeViewsOps:
    def __init__(self, orig, name, heap_mgr, device, device_size):
        self.o, self.name, self.heap_mgr = orig, name, heap_mgr
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])
        self.made, self.ready, self.room, self.rs = {}, False, 0, 0

    def _view(self, i):
        u = self.o.u32
        return u(u(RENDER) + 0x2C20 + 4 * i) if i < 2 and u(RENDER) else self.made.get(i, 0)

    def _pieces(self):
        u, out = self.o.u32, []
        for i in range(8):
            v = self._view(i)
            if not v:
                continue
            out.append((v, 0x190))
            for at, size in ((0x28, 4 * 0x32), (0x34, 4 * 0x18), (0x38, 0x64), (0x98, 0x4C), (0x180, 0)):
                if u(v + at):
                    out.append((u(v + at), size))
            if u(v + 0x98) and u(u(v + 0x98) + 0x18):
                out.append((u(u(v + 0x98) + 0x18), 4 * u(u(v + 0x98) + 0x1C)))
        return out

    def _state(self):
        o, u = self.o, self.o.u32
        out, h = '[', u(HOLDER)
        if h:
            n = u(h + 0x14)
            while n != h + 0x10:
                for i in range(8):
                    v = self._view(i)
                    if v and u(n + 8) == v:
                        out += '%x%s' % (i, '' if n == v + 0x10 else 'r')
                n = u(n + 4)
            out += ']%x' % u(h + 0x18)
        out += ''.join(',%x' % u(INSTANCE + 0x180 * i + 0x164) for i in range(8))
        return out + (';%x' % u(u(RENDER) + 0x2C28) if u(RENDER) else ';-')

    def _put(self, what, v):
        o, u = self.o, self.o.u32
        if what == 'node':
            o.o.write(u(u(UI) + 0x1434) + v[0], bytes([v[1]]))
        elif what == 'list':
            head = u(RENDER) + 0x50
            o.put(head, head), o.put(head + 4, head), o.put(head + 8, 0)
        elif what == 'vram':
            for k in (0, 1):
                if v[0] >> k & 1:
                    r = u(u(GX) + 0x20 + 4 * k)
                    o.put(r + 8, u(r) + u(r + 4) - v[1])
        else:
            o.put({'nonode': lambda: u(UI) + 0x1434, 'ui': lambda: UI, 'nocap': lambda: u(TASK_RENDER) + 0x1C0, 'gx': lambda: GX,
                   'root': lambda: ROOT, 'actors': lambda: ACTORS}[what](), 0)

    def _call(self, at, args):
        self.watch.start()
        try:
            return self.o.call(at, args, budget=20_000_000)
        finally:
            self.watch.stop()

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        v = [int(w, 16) for w in (words[1:] if kind == 'eyput' else words)]
        self.rs = u(RENDER) or self.rs
        rs, out = self.rs, '-'
        if not self.ready:
            o.map(AT, SIZE)
            o.o.write(AT, bytes(SIZE))
            o.call(VALUES, [])
            self.ready = True
        if kind == 'eymake':
            self.watch.clear()
            self.made = {}
            out = '%x' % self._call(MAKE, [rs])
        elif kind == 'eydrop':
            self._call(DROP, [rs, 1])
        elif kind == 'eyput':
            self._put(words[0], v)
        elif kind == 'eyheap':
            self.room = self.room or u(u(TASK_RENDER) + 0x1C0)
            made = o.call(0x0010B954, [v[1], self.name, self.room, 1, 0])
            if v[0] == 0:
                o.put(u(TASK_RENDER) + 0x1C0, made)
            elif v[0] == 1:
                o.call(0x0010983C, [u(self.heap_mgr), made if v[1] else 0])
            else:
                o.put(u(ROOT) + 0x1FA8, made if v[1] else 0)
            out = '%x' % made
        elif kind == 'eyactors':
            o.put(OBJECT + 0x3DBC0, TABLE), o.put(OBJECT + 0x3DBC4, TABLE + 0x20), o.put(OBJECT + 0x3DBC8, TABLE + 0x20)
            o.put(ACTORS, OBJECT)
        elif kind == 'eyactor':
            a = ACTOR + 0x300 * v[0]
            o.put(a, VTABLES.get(v[1], OTHER)), o.put(a + 0x2CC, v[0] << 22 | 1)
            o.o.write(a + 0x2D7, bytes([v[2]]))
            o.put(TABLE + 4 * v[0], a)
        elif kind == 'eyinst':
            i, n, head = INSTANCE + 0x180 * v[0], NODE + 0x10 * v[0], rs + 0x50
            o.put(i + 0x170, 0), o.put(i + 0x174, v[2]), o.put(i + 0x54, i + 0x170 if v[1] == 2 else 0), o.put(i + 0x164, v[3])
            self._push(head, n, i if v[1] else 0)
        elif kind == 'eynew':
            at = o.call(0x0010BAB4, [0x190])
            self.made[v[0]] = at
            self._call(NEW, [at])
            if v[1]:   # as 0x0012F914 does it
                o.put(at, EYE_VTABLE), o.put(at + 0x188, u(at + 0x188) | 0x60000000)
                o.o.write(at + 0x18C, bytes([1, 0, 0]))
                self.watch.written.update(range(at + 0x18C, at + 0x18F))
        elif kind == 'eyset':
            self._call(SET_UP, [0 if v[0] == 0xFF else self._view(v[0])] + v[1:5] + [u(u(TASK_RENDER) + 0x1C0) if v[5] else 0, v[6]])
        elif kind == 'eypoke':
            at = self._view(v[0])
            if v[1] == 0x18:
                o.put(u(at + 0x98) + 0x18, 0)
            elif v[1] in (0x98, 0x3C):
                o.put(at + v[1], 0)
            elif v[1] == 0x188:
                o.put(at + 0x188, v[2])
            else:
                o.o.write(at + v[1], bytes([v[2]]))
        elif kind == 'eyadd':
            self._call(ADD, [0 if v[0] == 0xFF else self._view(v[0])])
        elif kind == 'eyremove':
            self._call(REMOVE, [u(HOLDER), 0 if v[0] == 0xFF else self._view(v[0])])
        elif kind == 'eyagain':
            self._push(u(HOLDER) + 0x10, AGAIN + 0x10 * v[0], self._view(v[1]))
        elif kind == 'eyrepeats':
            o.put(u(HOLDER) + 0x18, v[0])
            if v[1]:
                o.put(AGAIN + (0 if v[1] == 1 else 4), 0)
            self._call(REPEATS, [u(HOLDER) + 0x10, -8 & 0xFFFFFFFF, 0x00689C48])
        elif kind == 'eyclear':
            at = self._view(v[0])
            picture = (u(at + 0x3C), u(at + 0x84)) if u(at + 0x3C) and not u(at + 0x188) & 0x10000000 else None
            before = picture and o.o.read(*picture)
            self._call(u(u(at) + 0x10), [at, v[1]])
            out = o.frame_draw.answer()
            if picture:
                after = o.o.read(*picture)
                out += ';full' if after == b'\xff' * picture[1] else ';as it was' if after == before else ';other'
        elif kind == 'eydraw':
            self._call(u(u(self._view(v[0])) + 0x14), [self._view(v[0]), u(rs + 0x40 + 4 * v[1]) + 0x10])
            out = o.frame_draw.kept(v[1])
        elif kind == 'eystep':
            self._call(STEP, [self._view(v[0])])
        o.bl = block_compare.blocks_line(o.o, self.watch, self._pieces())
        return out + ';' + self._state(), [o.roots()[0]], False

    def _push(self, head, node, data):
        o, last = self.o, self.o.u32(head)
        o.o.write(node, struct.pack('<4I', last, head, data, 0))
        o.put(last + 4, node), o.put(head, node), o.put(head + 8, o.u32(head + 8) + 1)
