"""The layout animations' op in the start-up tests (docs/startup-world.md, "Layouts' animations"): the original's side of
tests/objects/layout_anim_ops.h. 'ranim' and a verb; numbers are hex, floats their bits, texts their bytes in hex, holders
and nodes numbered as they were made.

  curve keys n f...      the curve reader (0x003FF720) of n keys, by itself, at each frame
  hold layout anim...    a layout holder loaded with a layout of the archives read, an animation bound to each place (- none)
  ui                     the interface object's own: the HOME button's node, the loading icon's and the capture's, then the
                         first two's holders; theirs: the nodes of the fader set's faders that have one, and their holders
  values h i f...        the holder's transform i alone set to each frame and its panes set (slot +0x24 of the layout)
  past h i f...          the same, where the original writes past what is compared
  room h i word          the materials the holder's transform i animates said to have those parts (+0x74), where no file has them
  lost h i n             its texture n's image taken away
  animate h              the holder's layout's panes set, as its transforms stand
  play h i from speed / stop h i / stopall h / update h / step h
  hset h at v            a holder's word: 0 its layout taken away, 4 its parent (0 none, else its number from 1), 10, 70 flags
  aset h i at v          an animation's: 20 its frame count, 28 its loop byte, 10 its transform's frame
  node kind              a node made: 0 to 2 of 0x004B9A10 (vtables 0x006EB32C, 0x006F4070, 0x006F4328), 3 of 0x00232540,
                         4 of 0x001B6E04, 5 of 0x0012C9C4; 6 the faders' loading icon and 7 their circle
                         wipe by their constructors, its holder next
  nset n at v            a node's byte or word; a holder is its number from 1
  under n m              node m put in node n's list of nodes; list n: in the interface object's (0x0012ED04)
  lplay n at what speed  what a node plays at +at: 0 played, 1 held at its end, 2 stopped, 3 ended?, 4 playing?
  call n slot            one of the node's virtual functions
  under7f8 n             0x0012C7F8 on it, the same code as slot +0x0C (0x004B99AC)
  find h r name          each window of h's layout asked for its material of that name (slot +0x30), r: its children too
  strip h k              each window's content's material (k 0) or first frame's (1) taken away, or all its frames (2)
  sound r name           0x00587F74 with that sound, given to the first machine's record or (r 0) none
  frame / late           the interface object's two steps (0x0012E878, 0x0012ED94)
  full l v               its list l of moved layouts said to be full, or emptied
  moved l h              holder h put in list l; empty: the interface object's list of nodes said to have none
  capture n s a b c d    node n's screen capture put in state s; with more, given a log of two parts, each with four lines:
                         +0x20 (a) and +0x24 (b) none when 0, and bytes +0x3B and +0x3C c and d
  link has j x y z       the object at 0x0070FB60 (bit 0 of has, else none), with a place at +0x1C (1) and +0x10 (2), its model
                         (3), the model's instance (4) and that one's skeleton (5) with its matrices (6), whose
                         joint j is at x, y, z too
  tset n x y             wipe n's picture: its first texture moved by x and y, with its rows said to be made
  turn k                 the k'th last node, a faders' loading icon: each of its three pictures shown if hidden, else hidden
  cset n at v            node n's screen capture's count (4c), or its byte at 81 or 82
  make n g m i           node n's screen capture made ready (its slot +0x00) with that byte, mode and i: its pictures too
  froom size             the render task given a heap for its captures (+0x1C0), made in the test's
  ring at n              the render task's queue of captures cleared, then said to start at that place and to have n
  leave a b v            0x0014B1D4 on the render task, its four words v
  pause v                the engine's +0x22

Each answers with what the call gave and the state of the holders, their panes and materials, the nodes and the two lists;
and every byte the call wrote in the task's heap is in what that covers.
"""
import struct

import arm_original
import block_compare

OPS = ('ranim',)
CURVE, ANIMATE = 0x003FF720, 0x24
PLAY, STOP, STOP_ALL, UPDATE, STEP = 0x001672F8, 0x00168260, 0x001683EC, 0x001670E0, 0x001682A8
NODES = {0: (0x74, 0x006EB32C), 1: (0x80, 0x006F4070), 2: (0x88, 0x006F4328)}
MADE = {6: (0x8C, 0x0043BDF4), 7: (0x98, 0x00462CB0)}   # by their own constructors, which load their layouts
SMALL = {3: (0x20, 0x00232540), 4: (0x38, 0x001B6E04), 5: (0x1C, 0x0012C9C4)}
HELD, LOGO, LOAD_ICON, CAPTURE = 0x006F4070, 0x006F4328, 0x006F19E8, 0x006D7798
FADER_ICON, WIPE = 0x006F162C, 0x006F24C8
HAS_LAYOUTS_ANIMS = (FADER_ICON, WIPE, 0x006EB32C, HELD, LOGO, LOAD_ICON, CAPTURE, 0x006F137C, 0x006CEEA8)
WITH_NODES = (0x006E0AA8, 0x006E9F50, 0x006E80B0)   # the fader tasks with a node of the interface's
LISTED = 0x0012ED04
SOUND_SYSTEM = 0x00711F50
FRAME, LATE = 0x0012E878, 0x0012ED94
LISTS = 0xF1C
LINK, LINK_PTR = arm_original.HEAP + 0x1F8000, 0x0070FB60   # clear of the other modules' areas
TASK_RENDER, FREE_SIZE, MAKE_HEAP, LEAVE_OUT = 0x00712F70, 0x00580270, 0x0010B954, 0x0014B1D4


def text(s):
    return s.encode().hex()


class AnimOps:
    def __init__(self, render):
        global sr
        import startup_render as sr   # it imports this module
        self.r = render
        self.reset()

    def reset(self):
        self.holders, self.nodes, self.pixels = [], [], {0}

    def _materials(self, m, covered):
        o = self.r.orig
        words = lambda at, n: ''.join(',%x' % o.u32(at + 4 * i) for i in range(n))
        cap, mem = o.u32(m + 0x74), o.u32(m + 0x7C)
        out = ';m%x' % o.o.read(m + 0x9E, 1)[0] + words(m + 0x6C, 2)
        covered += [(m + 0x6C, m + 0x74), (m + 0x9E, m + 0x9F)]
        for i in range(cap & 3):
            at = mem + 0x20 * i
            # its word at +8: no one writes the bits above 17, so they are what the heap had there
            out += words(at, 2) + ',%x' % (o.u32(at + 8) & 0x3FFFF) + words(at + 0xC, 4)
            if o.u8(at + 9) < 12 or o.u8(at + 9) in (18, 19):
                out += words(at + 0x1C, 1)
            covered.append((at, at + 0x20))
        for k, (at, n) in enumerate(self._places(cap)):
            # an animated alpha test's first word: the function's byte, and what a register held above it (0x003FED34)
            out += ',%x' % o.u8(mem + at) + words(mem + at + 4, 1) if k == 1 and n else words(mem + at, n)
            covered.append((mem + at, mem + at + 4 * n))
        return out

    @staticmethod
    def _places(cap):
        """Where a material's block has its transforms, alpha test, indirect transform and font shadow, and their words."""
        b = lambda at, mask: cap >> at & mask
        srt = b(0, 3) * 0x20
        alpha = srt + b(2, 3) * 0x14 + b(4, 3) * 8
        indirect = alpha + b(9, 1) * 8 + b(10, 3) * 4
        shadow = indirect + b(12, 1) * 0xC + b(6, 7) * 4 + b(13, 7) * 0x14
        return (srt, 5 * b(2, 3)), (alpha, 2 * b(9, 1)), (indirect, 3 * b(12, 1)), (shadow, 2 * b(16, 1))

    def _layout(self, lay, covered):
        o, out = self.r.orig, ''
        words = lambda at, n: ''.join(',%x' % o.u32(at + 4 * i) for i in range(n))
        for p in self.r._panes(lay):
            out += ';p' + ','.join('%x' % o.u8(p + a) for a in (0x44, 0x45, 0x46))
            out += words(p + 0x1C, 10) + words(p + 0x48, 12)
            covered += [(p + 0x1C, p + 0x78)]
            if o.u32(p) == sr.PICTURE_VTABLE:
                out += words(p + 0xA8, 4)
                covered.append((p + 0xA8, p + 0xB8))
            found = self.r._materials(p)
            if o.u32(p) == sr.WINDOW_VTABLE:
                out += words(p + 0xB4, 4)
                covered.append((p + 0xB4, p + 0xC4))
            for m in found:
                out += self._materials(m, covered)
        return out

    def _play(self, at, covered):
        o = self.r.orig
        covered.append((at, at + 12))
        return '/%x,%x,%x,%x' % (o.u32(at) & 0xFFFF, o.u32(at) >> 16, o.u32(at + 4), o.u32(at + 8))

    def _state(self):
        o, out, covered = self.r.orig, '', []
        for h in self.holders:
            covered += [(h, h + 8), (h + 0x10, h + 0x14), (h + 0x70, h + 0x71)]
            out += '|h%x,%x,%x' % (o.u8(h + 0x70), o.u32(h + 4), o.u32(h + 0x10))
            for i in range(o.u32(h + 8)):
                a = o.u32(h + 0xC) + 0x38 * i
                t = o.u32(a + 0x10)
                covered += [(a + 0x14, a + 0x36), (t + 0x10, t + 0x15)]
                out += ';a%x,%x,%x,%x,%x' % (t, o.u32(a + 0x24), o.u8(a + 0x28), o.u8(a + 0x34), o.u8(a + 0x35))
                out += ''.join(',%x' % o.u32(a + w) for w in (0x14, 0x18, 0x1C, 0x20, 0x30))
                if t:
                    out += ',%x,%x' % (o.u32(t + 0x10), o.u8(t + 0x14))
            if o.u32(h) and o.u32(o.u32(h) + 0x10):
                out += self._layout(o.u32(h), covered)
        for n in self.nodes:
            covered += [(n + 4, n + 0x1C)]
            out += '|n%x,%x,%x,%x' % (o.u8(n + 0xC), o.u8(n + 0xD), o.u8(n + 0xE), o.u32(n + 0x18))
            kind = o.u32(n)
            if kind in HAS_LAYOUTS_ANIMS:
                out += self._play(n + 0x20, covered) + self._play(n + 0x2C, covered)
            if kind in (HELD, LOGO, LOAD_ICON, FADER_ICON):
                out += self._play(n + 0x74, covered)
            if kind == WIPE:
                out += ''.join(',%x' % o.u32(n + a) for a in (0x74, 0x78, 0x7C, 0x84, 0x88, 0x8C))
                out += ''.join(',%x' % o.u8(n + a) for a in (0x80, 0x81, 0x82)) + ',%x,%x' % (o.u32(n + 0x90), o.u32(n + 0x94))
                covered.append((n + 0x74, n + 0x98))
                if o.u32(sr.SINGLETON):
                    cameras = o.u32(o.u32(sr.SINGLETON) + 0x28D0)
                    out += ':' + self.r.calc._set_line(0)
                    covered += [(cameras + 0x68, cameras + 0x120), (cameras + 0x1F4, cameras + 0x2C8)]
            if kind == LOGO:
                out += '/%x,%x' % (o.u32(n + 0x80), o.u8(n + 0x84))
                covered.append((n + 0x80, n + 0x85))
            if kind == CAPTURE:
                out += self._capture(n, covered)
        ui = o.u32(sr.GAME_UI)
        if ui:
            for at in (ui + LISTS, ui + LISTS + 0x28C):
                n = o.u32(at)
                out += '|l%x' % n + ''.join(',%x' % o.u32(o.u32(at + 8) + 4 * i) for i in range(min(n, 8)))
                covered.append((at, at + 0x28C))
            covered.append((ui + 0xE10, ui + 0xF1C))
        return out, covered

    def _capture(self, n, covered):
        """The capture's node and capture, its log's lines, its pictures, and what the render task has of captures."""
        o, c, task = self.r.orig, self.r.orig.u32(n + 0x74), self.r.orig.u32(TASK_RENDER)
        out = '/%x,%x' % (o.u32(c + 0x4C), o.u8(c + 0x50))
        covered += [(n + 0x74, n + 0x90), (c + 4, c + 8), (c + 0x4C, c + 0x52), (c + 0x70, c + 0x83)]
        if o.u32(c + 0x5C):
            for at in self.lines:
                out += ''.join(',%x' % o.u32(at + 4 * i) for i in range(12))
                covered.append((at, at + 0x30))
        heap = o.u32(c + 4)
        out += ''.join(',%x' % v for v in [o.u32(n + a) for a in (0x7C, 0x80, 0x84, 0x88)] + [o.u8(n + 0x8C), o.u8(n + 0x8E),
                       heap, o.u8(c + 0x80), o.u8(c + 0x81), o.u8(c + 0x82)])
        pixels = self.pixels
        for i in range(4):
            # with one picture a screen the second is what an earlier capture left
            p = o.u32(c + 0x70 + 4 * i) if o.u8(c + 0x80) or not i & 1 else 0
            out += ':%x' % p
            if p:
                out += ',%x,%x,%x' % tuple(o.u32(p + a) for a in (0, 4, 8))
                pixels.add(o.u32(p + 8))
                covered.append((p, p + 12))
        if not task:
            return out
        out += ':' + ','.join('%x' % o.u32(task + a) for a in (0x1CC, 0x1D0, 0x214, 0x218, 0x21C, 0x220))
        covered.append((task + 0x1CC, task + 0x224))
        for i in range(3):
            r = [o.u32(task + 0x1D4 + 0x14 * i + 4 * k) for k in range(5)]
            # with one picture a screen the second's word, and always the byte +0xF, are what a register held
            out += ':%x,%x,%x,%x,%x' % (r[0], r[1] if r[1] in pixels else 0, r[2], r[3] & 0xFFFFFF, r[4])
        room = o.u32(task + 0x1C0)
        if room:   # what is in it is told by the two heaps' sizes and by the pictures
            covered.append((room, room + 0x98 + o.u32(room + 0x20)))
        for h in (room, heap):
            out += ':%x,%x' % (o.u32(h + 0x20), o.call(FREE_SIZE, [h])) if h else ':0'
        return out

    def _holder(self, v):
        return self.holders[v - 1] if v else 0

    def op(self, w):
        r, o = self.r, self.r.orig
        x = lambda i: int(w[i], 16)
        verb = w[0]
        if verb == 'curve':
            keys = bytes.fromhex(w[1])
            o.o.write(sr.ENV_NAME, keys)
            out = ''
            for i in range(3, len(w)):
                got = o.o.call(CURVE, [sr.ENV_NAME, x(2)], [x(i)])[2]
                out += ',%x' % got
            return out, [], False
        ui = o.u32(sr.GAME_UI)
        written = []   # what the test itself puts

        def put(at, v, size=4):
            o.o.write(at, (v & 0xFFFFFFFF).to_bytes(4, 'little')[:size])
            written.append((at, at + size))

        def hold():
            names = [bytes.fromhex(t) if t != '-' else None for t in w[1:]]
            for i, n in enumerate(names):
                if n is not None:
                    at = sr.ENV_NAME + 0x80 * i
                    o.o.write(at, struct.pack('<II', 0x006F5988, at + 8) + n + b'\0')
            h = o.call(sr.NEW, [0x74])
            o.call(sr.MAKE_HOLDER_74, [h])
            o.call(sr.LOAD_LAYOUT, [h, sr.ENV_NAME, 0], budget=sr.PREPARE_BUDGET)
            o.call(sr.ALLOC_ANIMS, [h, len(names) - 1])
            for i, n in enumerate(names[1:]):
                if n is not None:
                    o.call(sr.BIND_ANIM, [h, i, sr.ENV_NAME + 0x80 * (i + 1), 0], budget=sr.PREPARE_BUDGET)
            return h

        def node():
            k = x(1)
            if k in MADE:
                at = o.call(sr.NEW, [MADE[k][0]])
                o.call(MADE[k][1], [at], budget=sr.PREPARE_BUDGET)
                return at
            if k in SMALL:
                at = o.call(sr.NEW, [SMALL[k][0]])
                o.call(SMALL[k][1], [at])
                return at
            size, vtable = NODES[k]
            at = o.call(sr.NEW, [size])
            o.call(0x004B9A10, [at, 0])
            o.put(at, vtable)
            if k:
                o.o.write(at + 0x74, struct.pack('<hhfI', 0, -1, 0.0, 0) + b'\0' * (size - 0x80))
            return at

        if verb == 'hold':
            r.run_inits()   # the pane kinds' type information the load walks
            got, _ = r._in_heap(hold)
            self.holders.append(got)
            return '%x' % got + self._state()[0], [], False
        if verb == 'node':
            got, _ = r._in_heap(node)
            self.nodes.append(got)
            if x(1) in MADE:
                self.holders.append(o.u32(got + 0x1C))
            if x(1) == 7:   # what the wipe's constructor does not write
                o.o.write(got + 0x84, bytes(0x10))
            return '%x' % got + self._state()[0], [], False
        if verb == 'ui':
            self.nodes += [o.u32(ui + 0x1844), o.u32(ui + 0x1848), o.u32(ui + 0x1434)]
            self.holders += [o.u32(n + 0x1C) for n in self.nodes[-3:-1]]
            # what neither constructor writes, as ours has it: the capture's pictures and bytes, its node's, and the queue
            o.o.write(o.u32(self.nodes[-1] + 0x74) + 0x70, bytes(0x12))
            o.o.write(self.nodes[-1] + 0x8C, bytes(1))
            if o.u32(TASK_RENDER):
                o.o.write(o.u32(TASK_RENDER) + 0x1D4, bytes(0x3C))
            return '0' + self._state()[0], [], False
        if verb == 'theirs':
            for i in range(15):
                task = o.u32(o.u32(0x00712450) + 0x10 + 4 * i)
                if o.u32(task) in WITH_NODES:
                    self.nodes.append(o.u32(task + 0x1EC))
                    self.holders.append(o.u32(self.nodes[-1] + 0x1C))
                    if o.u32(task) == 0x006E9F50:   # what the wipe's constructor does not write
                        o.o.write(self.nodes[-1] + 0x84, bytes(0x10))
            return '0' + self._state()[0], [], False
        if verb in ('values', 'past'):
            h, out = self.holders[x(1)], ''
            lay, anims = o.u32(h), o.u32(h + 0xC)
            for i in range(o.u32(h + 8)):
                o.o.write(o.u32(anims + 0x38 * i + 0x10) + 0x14, bytes([i == x(2)]))
            covered = []
            for i in range(3, len(w)):
                o.put(o.u32(anims + 0x38 * x(2) + 0x10) + 0x10, x(i))
                r._in_heap(lambda: o.call(o.u32(o.u32(lay) + ANIMATE), [lay], budget=sr.PREPARE_BUDGET))
                covered = []
                out += self._layout(lay, covered)
                if verb == 'values':
                    self._stray(verb, covered)
            return out, [], False

        def act():
            if verb == 'play':
                o.call(PLAY, [self.holders[x(1)], x(2)], floats=[x(3), x(4)])
            elif verb == 'stop':
                o.call(STOP, [self.holders[x(1)], x(2)])
            elif verb == 'animate':
                lay = o.u32(self.holders[x(1)])
                o.call(o.u32(o.u32(lay) + ANIMATE), [lay], budget=sr.PREPARE_BUDGET)
            elif verb == 'stopall':
                o.call(STOP_ALL, [self.holders[x(1)]])
            elif verb == 'update':
                return o.call(UPDATE, [self.holders[x(1)]], budget=sr.PREPARE_BUDGET) & 0xFF
            elif verb == 'step':
                o.call(STEP, [self.holders[x(1)]])
            elif verb == 'hset':
                h, at = self.holders[x(1)], x(2)
                put(h + at, self._holder(x(3)) if at == 4 else x(3), 1 if at == 0x70 else 4)
            elif verb == 'aset':
                a, at = o.u32(self.holders[x(1)] + 0xC) + 0x38 * x(2), x(3)
                if at == 0x10:
                    put(o.u32(a + 0x10) + 0x10, x(4))
                else:
                    put(a + at, x(4), 1 if at == 0x28 else 4)
            elif verb == 'room':
                t = o.u32(o.u32(self.holders[x(1)] + 0xC) + 0x38 * x(2) + 0x10)
                for i in range(o.u32(t + 0x20) & 0xFFFF):
                    link = o.u32(t + 0x1C) + 8 * i
                    if o.u8(o.u32(link + 4) + 0x1D):
                        m = o.u32(link)
                        for k in range(o.u32(m + 0x74) & 3):   # the bits its maps' making leaves unset: it may count as another part
                            at = o.u32(m + 0x7C) + 0x20 * k + 8
                            put(at, o.u32(at) & 0x3FFFF)
                        put(m + 0x74, x(3))
            elif verb == 'lost':
                t = o.u32(o.u32(self.holders[x(1)] + 0xC) + 0x38 * x(2) + 0x10)
                put(o.u32(o.u32(t + 0x18) + 4 * x(3)) + 0x10, 0)
            elif verb == 'nset':
                n, at, v = self.nodes[x(1)], x(2), x(3)
                if at in (0x1C, 0x28, 0x34) or at == 0x7C and o.u32(n) != CAPTURE:
                    v = self._holder(v)
                logo = o.u32(n) == LOGO and at == 0x84
                small = o.u32(n) == WIPE and 0x80 <= at < 0x84
                put(n + at, v, 1 if at < 0x10 or at == 0x8E or logo or small else 2 if at in (0x20, 0x22, 0x2C, 0x2E, 0x74, 0x76) else 4)
            elif verb == 'under':
                n, link = self.nodes[x(1)] + 0x48, self.nodes[x(2)] + 4
                last = o.u32(n)   # the list's end: +0 the last, +4 the first, as 0x004B9A10 leaves them
                put(link, last)
                put(link + 4, n)
                put(last + 4, link)
                put(n, link)
                put(n + 8, o.u32(n + 8) + 1)
            elif verb == 'list':
                o.call(LISTED, [ui, self.nodes[x(1)]])
            elif verb == 'lplay':
                at, what = self.nodes[x(1)] + x(2), x(3)
                if what == 0:
                    o.call(0x002317C0, [at], floats=[x(4)])
                else:
                    got = o.call({1: 0x00231524, 2: 0x00231448, 3: 0x00532BA0, 4: 0x00532C78}[what], [at])
                    return got & 0xFF if what > 2 else 0
            elif verb == 'call':
                n, slot = self.nodes[x(1)], x(2)
                got = o.call(o.u32(o.u32(n) + slot), [n], budget=sr.PREPARE_BUDGET)
                return got & 0xFF if slot in (0x18, 0x20, 0x30) else 0
            elif verb == 'under7f8':
                o.call(0x0012C7F8, [self.nodes[x(1)]], budget=sr.PREPARE_BUDGET)
            elif verb in ('frame', 'late'):
                o.call(FRAME if verb == 'frame' else LATE, [ui], budget=sr.PREPARE_BUDGET)
            elif verb == 'full':
                at = ui + LISTS + 0x28C * x(1)
                n = o.u32(at + 4) if x(2) else 0
                put(at, n)
                o.o.write(o.u32(at + 8), bytes(4 * n))
            elif verb == 'moved':
                at = ui + LISTS + 0x28C * x(1)
                put(o.u32(at + 8) + 4 * o.u32(at), self.holders[x(2)])
                put(at, o.u32(at) + 1)
            elif verb == 'sound':
                system = o.u32(SOUND_SYSTEM)
                o.o.write(sr.ENV_NAME, struct.pack('<II', 0x006F5988, sr.ENV_NAME + 8) + bytes.fromhex(w[2]) + b'\0')
                return o.call(0x00587F74, [system, sr.ENV_NAME, o.u32(system + 0x50) + 0x78 if x(1) else 0]) & 0xFF
            elif verb == 'find':
                out = []
                for p in r._panes(o.u32(self.holders[x(1)])):
                    o.o.write(sr.ENV_NAME, bytes.fromhex(w[3]).ljust(0x1C, b'\0'))
                    if o.u32(p) == sr.WINDOW_VTABLE:
                        out.append('%x' % o.call(o.u32(sr.WINDOW_VTABLE + 0x30), [p, sr.ENV_NAME, x(2)]))
                self.found = ','.join(out)
            elif verb == 'strip':
                for p in r._panes(o.u32(self.holders[x(1)])):
                    if o.u32(p) == sr.WINDOW_VTABLE:
                        put((p + 0xD4, o.u32(p + 0xD0) + 4, p + 0xCD)[x(2)], 0, 1 if x(2) == 2 else 4)
            elif verb == 'empty':
                put(ui + 0xE10, 0)
            elif verb == 'capture':
                c = o.u32(self.nodes[x(1)] + 0x74)
                put(c + 0x50, x(2), 1)
                log = o.call(sr.NEW, [0x40]) if len(w) > 3 else 0
                if log:
                    put(log, 0)
                    o.o.write(log, b'\0' * 0x40)
                    parts = o.call(sr.NEW, [0x40])
                    self.lines = [o.call(sr.NEW, [0x30]) for _ in range(2)]
                    for at in self.lines:
                        o.o.write(at, bytes(0x30))
                    o.o.write(parts, bytes(0x40))
                    put(parts + 0x38, self.lines[0]), put(parts + 0x24, self.lines[1])
                    put(log + 0x20, x(3) and parts), put(log + 0x24, x(4) and parts)
                    put(log + 0x38, x(5) << 24), put(log + 0x3C, x(6))
                put(c + 0x5C, log)
            elif verb == 'link':
                has, at = x(1), LINK
                parts = [at + 0x90 * i for i in range(5)]   # the object, its place, its model, that one's instance and skeleton
                body, joints = at + 0x300, at + 0xA00
                o.o.write(at, bytes(0xB00))
                o.o.write(joints, struct.pack('<36f', *range(36)))
                o.o.write(parts[1], struct.pack('<3I', x(3), x(4), x(5)))
                for i in range(3):
                    o.put(joints + 0x30 * x(2) + 0x10 * i + 0xC, x(3 + i))
                o.put(parts[0] + 0x1C, has & 2 and parts[1]), o.put(parts[0] + 0x10, has & 4 and body)
                o.put(body + 0x600, has & 8 and parts[2])
                o.put(parts[2] + 0x10, has & 0x10 and parts[3])
                o.put(parts[2] + 0x80, x(2))
                o.put(parts[3] + 0x24, has & 0x20 and parts[4])
                o.put(parts[4] + 0x14, has & 0x40 and joints)
                o.put(LINK_PTR, has & 1 and parts[0])
            elif verb == 'tset':
                m = self.r._materials(o.u32(self.nodes[x(1)] + 0x94))[0]
                at = o.u32(m + 0x7C) + self._places(o.u32(m + 0x74))[0][0]
                put(at, x(2)), put(at + 4, x(3)), put(m + 0x9E, o.u8(m + 0x9E) | 4, 1)
            elif verb == 'turn':
                for at in (0x80, 0x84, 0x88):
                    pane = o.u32(self.nodes[-x(1)] + at)
                    put(pane + 0x44, o.u8(pane + 0x44) ^ 1, 1)
            elif verb == 'cset':
                put(o.u32(self.nodes[x(1)] + 0x74) + x(2), x(3), 4 if x(2) == 0x4C else 1)
            elif verb == 'make':
                c = o.u32(self.nodes[x(1)] + 0x74)
                return o.call(o.u32(o.u32(c)), [c, x(2), x(3), x(4)])
            elif verb == 'froom':
                room = o.call(MAKE_HEAP, [x(1), r.name, r.heap, 1, 0])
                put(o.u32(TASK_RENDER) + 0x1C0, room)
            elif verb == 'ring':
                put(o.u32(TASK_RENDER) + 0x1CC, x(1)), put(o.u32(TASK_RENDER) + 0x1D0, x(2))
                o.o.write(o.u32(TASK_RENDER) + 0x1D4, bytes(0x3C))
                written.append((o.u32(TASK_RENDER) + 0x1D4, o.u32(TASK_RENDER) + 0x210))
            elif verb == 'leave':
                for at in (0x214, 0x218, 0x21C, 0x220):
                    put(o.u32(TASK_RENDER) + at, x(3))
                o.call(LEAVE_OUT, [o.u32(TASK_RENDER), x(1), x(2)])
            elif verb == 'pause':
                o.o.write(o.u32(sr.ENGINE) + 0x22, bytes([x(1)]))
            return 0

        self.found = ''
        got, _ = r._in_heap(act)
        out, covered = self._state()
        if verb != 'froom':   # the test's own heap is put in the lists of the one it is made in
            self._stray(verb, covered + written)
        return '%x' % (got or 0) + self.found + out, [], False

    def _stray(self, verb, covered):
        o, r = self.r.orig, self.r
        stray = [i for i in r.watch.written if not any(a <= i < b for a, b in covered)]
        used = block_compare.used_blocks(o.u32, r.heap) if stray else []
        for i in stray:
            for a, n in used:
                if a <= i < a + n:
                    raise AssertionError('ranim %s: the original wrote %08x (+%x of a block of %x, first word %08x), which '
                                         'the state does not cover' % (verb, i, i - a, n, o.u32(a)))
