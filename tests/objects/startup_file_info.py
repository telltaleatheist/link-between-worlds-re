"""The file select's top screen, which shows what a file holds (docs/file-select.md, "What the top screen shows of a file"), as
verbs of 'rtitle' (startup_title.py); file_info_ops.h is our side. 0x001788EC, which has no port, is answered: it notes the number
it is given and the message, and writes that number, then the message's number, as the text. m is a machine: 0 the file's change,
1 the plate's in and out, 2 the notice's.

  iunanswer          0x001788EC is a stop again
  ishow f            told that file f is under the finger (0x0045E4AC)
  igone              told that the file is gone (0x0045E5C4)
  ifill f            what it shows read from file f (0x0045DCB0)
  ito m s            machine m to state s (0x0066D78C)
  ichange m a b how  the same from state a to b on a machine made up: with an n, b has no enter handler; with an x, a has an
                     exit handler, noted with its argument; with an l, a logger is set
  iexec m s n        its state s's frame handler, n frames in
  icall s            its slot at vtable offset s
  iplace s t         its state as a node and the one it is told
  isteps n           n frames of it: its own and its animations'
  iwalk m a n        from state a (n frames in) to every state, each until its animations end
  iscroll s w        how far the notice has moved and how wide its text is (floats' bits)
  iquiet             its three machines given a logger with nothing to tell
  ilose k            without: 0 the screens' top screen, 1 the text writer, 2 to 4 the number's, rupees' and place's boxes, 5 the
                     notice's box, 6 to 8 the pane that scrolls, the second text, the second picture; 9 the message manager;
                     a the place's box's display buffer; b, c the sword's and the shield's pane (a name of another)
  irect b p w h text the rectangle 0x00569310 gives the notice's box with the bits b, the position p, the size w by h and a text
                     (16-bit characters, hex), whatever the box is; with p 100 or more no font, 200 or more no tag processor
  iset k p n a text  0x0012F464 on box k (2 to 4): n characters of the text from the p'th put at p; a: with "AutoScale"
  iplain n text      0x00583794: a text (hex) copied into room for n characters; n -1: no buffer; no text: null
  iplaces f file     for every label of the message file named so (hex), in the file's order: file f's place name it, and read
  inolabel file text the label (hex) taken out of the message file named so
  ipath text         0x005823E0 for a path (hex), a message found or not
  ilong how          0x005823E0 for a path of 0x40010 characters (p), or one after a file's name (s); 0x00583794 with room for that many:
                     a text of just as many (e), or of more (t)
  isetup m n         0x0066D8D0 on machine m, for n states
  ihold i f          0x002316CC with the frame f (a float's bits) on a play of animation i; i 10000 or more: no layout
  imove i f          0x0023194C with the frame f, the same
"""
import struct
import zlib

import startup_file_button

MAKER, SIZE, NODE = 0x0045E644, 0x16C, 0x006F20C0
NAMES = 0x005EF5EC   # the static initializer that makes its names (0x00713A48 on)
SHOW, GONE, FILL, CHANGE, WRITE = 0x0045E4AC, 0x0045E5C4, 0x0045DCB0, 0x0066D78C, 0x001788EC
RECT, PLAIN, BY_PATH, HOLD, MOVE = 0x00569310, 0x00583794, 0x005823E0, 0x002316CC, 0x0023194C
NOT_PORTED = [WRITE]
SET_UP, FIND_PANE = 0x0066D8D0, 0x005229AC
LONG, LONG_AT = 0x40010, 0x50000000   # mapped for the call only
MACHINES, STATES = (0x74, 0x98, 0xBC), (3, 4, 4)
PLAYS = (0xE0, 0x110, 0x128, 0x134)
MESSAGES, SAVE, FIND_TEXTS = 0x0070D7D0, 0x00711DE8, 0x00582328
SPOT = 0x201E8000 + 0x2800   # the test's own: a string's two words, a buffer's three, a play, a rectangle; then a text
TEXT = SPOT + 0x80
SAFE_STRING, WIDE_STRING = 0x006F5988, 0x006F689C


class FileInfoOps(startup_file_button.FileButtonOps):
    def info(self):
        return self.o.u32(self.screens() + 0x1C)

    def write(self, r):
        """0x001788EC answered: a text of its own put in the writer's buffer."""
        o, t = self.o, self.t
        w, u = r[0], o.u32
        number, index = t.h(w + 0x60), u(w + 0x1C)
        t.note(WRITE, w == u(self.info() + 0x140), number, index, u(w + 0x18), zlib.crc32(o.o.read(u(w + 0x10), 2 * (u(w + 0x18) // 2))))
        text = ('%d:%x' % (number, index & 0xFF)).encode('utf-16-le')
        o.o.write(u(w + 0xC), text + b'\0\0')
        o.put(w + 8, u(w + 0xC))
        o.o.write(w + 0x20, struct.pack('<H', len(text)))
        o.o.write(w + 0x32, struct.pack('<H', 7))   # what the caller clears
        t.byte(w + 0x3D, 5)

    # --- where things stand ---
    def _box(self, b):
        o, t, u = self.o, self.t, self.o.u32
        if not b:
            return '/-'
        n, text, shown = t.h(b + 0xCE), u(b + 0xA4), u(b + 0xFC)
        return '/%x,%x,%x,%x,%x,%s' % (t.b(b + 0x44), t.b(b + 0xF4), u(b + 0xB8), n, t.b(shown + 6) if shown else 2,
                                      bytes(o.o.read(text, 2 * n + 2)).hex() if text else '')

    def _text(self):
        o, t, u = self.o, self.t, self.o.u32
        n = self.info()
        if not n:
            return ';i-'
        out = ';i' + ''.join(',%x' % v for v in [
            *(v for m in MACHINES for v in (u(n + m), t.b(n + m + 4), t.b(n + m + 5))), t.b(n + 0xC), t.b(n + 0xD), t.b(n + 0xE), u(n + 0x18),
            t.b(n + 0x168), u(n + 0x160), u(n + 0x164), t.b(u(n + 0x1C) + 0x70)])
        out += ''.join(t._play(n + p) for p in PLAYS)
        for p in (0x150, 0x158, 0x15C):
            p = u(n + p)
            out += ''.join(',%x' % v for v in (u(p + 0x1C), u(p + 0x20), u(p + 0x24), t.b(p + 0x44))) if p else ',-'
        w = u(n + 0x140)
        if w:
            out += '/%x,%x,%x' % (t.h(w + 0x32), t.b(w + 0x3D), t.h(w + 0x60))
        out += ''.join(self._box(u(n + b)) for b in (0x144, 0x148, 0x14C))
        return out + ',%x' % zlib.crc32(self._anims(u(n + 0x1C)).encode())

    def _panes(self):
        anim = self.t.r.anim
        was, anim.holders = anim.holders, [self.o.u32(self.info() + 0x1C)]
        out = anim._state()[0]
        anim.holders = was
        return self._crc(out)

    # --- the work ---
    def _frame(self):
        n = self.info()
        self.slot(n, 0xC)
        self.slot(n, 8)

    def _moving(self):
        return any(self._playing(self.info() + p) for p in PLAYS)

    def _walk(self, m, start, frames):
        n = self.info()
        self.o.o.write(n + 0xD, bytes([3, 3]))
        for to in range(STATES[m]):
            self.call(CHANGE, [n + MACHINES[m], start])
            for _ in range(frames):
                self._frame()
            self.t.log += self._text()
            self.call(CHANGE, [n + MACHINES[m], to])
            for i in range(200):
                if i >= 6 and not self._moving():
                    break
                self._frame()
                self.t.log += self._text()
            self.t.log += self._panes()

    def _labels(self, name):
        """Each label of the message file loaded as `name`, and where it is, as its LBL1 section has them."""
        o = self.o
        texts = self.call(FIND_TEXTS, [o.u32(MESSAGES), self._string(name)])
        data = o.u32(texts) if texts else 0
        at = data + 0x20
        while data and bytes(o.o.read(at, 4)) != b'LBL1':
            at += 0x10 + (o.u32(at + 4) + 15 & ~15)
        labels = []
        for i in range(o.u32(at + 0x10) if data else 0):
            count, off = o.u32(at + 0x14 + 8 * i), o.u32(at + 0x18 + 8 * i)
            q = at + 0x10 + off
            for _ in range(count):
                n = self.t.b(q)
                labels.append((bytes(o.o.read(q + 1, n)), q + 1))
                q += 5 + n
        return labels

    def _string(self, text):
        o = self.o
        o.o.write(TEXT, text + b'\0\0')
        o.o.write(SPOT, struct.pack('<2I', SAFE_STRING, TEXT))
        return SPOT

    def _play_at(self, i):
        o = self.o
        o.o.write(SPOT, struct.pack('<hhfI', 0, i & 0xFFFF if i < 0x8000 else (i & 0xFFFF) - (0x10000 if i & 0x8000 else 0), 0.0,
                                    0 if i >= 0x10000 else o.u32(self.info() + 0x1C)))
        return SPOT

    def op(self, verb, w):
        o, u, t = self.o, self.o.u32, self.t
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        n = self.info() if self.screens() else 0
        shown = True
        if verb == 'iunanswer':
            o.until.discard(WRITE)
            shown = False
        elif verb == 'ishow':
            t._run(lambda: self.call(SHOW, [self.screens(), x(0)]))
        elif verb == 'igone':
            t._run(lambda: self.call(GONE, [self.screens()]))
        elif verb == 'ifill':
            t.byte(n + 0x168, x(0))
            t._run(lambda: self.call(FILL, [n]))
        elif verb == 'ito':
            t._run(lambda: self.call(CHANGE, [n + MACHINES[x(0)], x(1)]))
        elif verb == 'ichange':
            how, m = w[3] if len(w) > 3 else '', n + MACHINES[x(0)]
            enter, leave = u(m + 0x18) + 8 * x(2), u(m + 0x20) + 8 * x(1)
            was = o.o.read(enter, 8)
            t.byte(m + 4, x(1))
            o.put(m + 0x10, t.logger if 'l' in how else 0)
            if 'n' in how:
                o.o.write(enter, bytes(8))
            if 'x' in how:
                o.o.write(leave, struct.pack('<2I', t.left, 0))
            t._run(lambda: self.call(CHANGE, [m, x(2)]))
            o.o.write(enter, was)
            if 'x' in how:
                o.o.write(leave, bytes(8))
        elif verb == 'iexec':
            m = n + MACHINES[x(0)]
            o.put(m, x(2))
            t._run(lambda: self.call(u(u(m + 0x1C) + 8 * x(1)), [n]))
        elif verb == 'icall':
            t._run(lambda: self.slot(n, x(0)))
        elif verb == 'iplace':
            o.o.write(n + 0xD, bytes([x(0), x(1)]))
        elif verb == 'isteps':
            def steps():
                for _ in range(x(0)):
                    self._frame()
                    t.log += self._text()
            t._run(steps)
        elif verb == 'iwalk':
            t._run(lambda: self._walk(x(0), x(1), x(2)))
        elif verb == 'iscroll':
            o.put(n + 0x160, x(0)), o.put(n + 0x164, x(1))
        elif verb == 'iquiet':
            for m in MACHINES:
                o.put(n + m + 0x10, t.logger)
        elif verb == 'ilose':
            shown = False
            k = x(0)
            if k in (0xB, 0xC):
                p = self.call(FIND_PANE, [u(n + 0x1C), self._string((b'P_Sword_00', b'P_Shield_00')[k - 0xB])])
                t.byte(p + 0x80, ord('X'))
            elif k == 9:
                o.put(MESSAGES, 0)
            elif k == 0xA:
                o.put(u(n + 0x14C) + 0xFC, 0)
            else:
                o.put(self.screens() + 0x1C if k == 0 else n + (0, 0x140, 0x144, 0x148, 0x14C, 0x154, 0x150, 0x158, 0x15C)[k], 0)
        elif verb == 'irect':
            shown = False
            b, text = u(n + 0x154), bytes.fromhex(w[4]) if len(w) > 4 else b''
            was = o.o.read(b, 0x14C)
            o.o.write(TEXT, text + b'\0\0')
            t.byte(b + 0xF4, x(0)), t.byte(b + 0xD0, x(1) & 0xF), o.put(b + 0x3C, x(2)), o.put(b + 0x40, x(3)), o.put(b + 0xA4, TEXT)
            t.byte(b + 0x47, x(1) >> 4 & 0xF)
            o.o.write(b + 0xCE, struct.pack('<H', len(text) // 2))
            if x(1) & 0x100:
                o.put(b + 0xB4, 0)
            if x(1) & 0x200:
                o.put(b + 0xC8, 0)
            t._run(lambda: self.call(RECT, [SPOT + 0x40, b]))
            t.log += ';r' + ''.join(',%x' % (v if (v & 0x7FFFFFFF) <= 0x7F800000 else 0x7FC00000) for v in struct.unpack('<4I', o.o.read(SPOT + 0x40, 16)))
            o.o.write(b, bytes(was))
        elif verb == 'iset':
            b = u(n + (0x144, 0x148, 0x14C)[x(0) - 2])
            text = bytes.fromhex(w[4]) if len(w) > 4 else b''
            o.o.write(TEXT, text + b'\0\0')
            t.byte(b + 0x148, x(3))
            if u(b + 0xFC):
                t.byte(u(b + 0xFC) + 6, 1)
            got, _ = t._run(lambda: self.slot_with(b, 0x60, [TEXT, x(1), x(2)]))
            t.log += ';%x' % (got & 0xFFFF)
        elif verb == 'iplain':
            shown = False
            room, text = x(0), bytes.fromhex(w[1]) if len(w) > 1 else None
            at = TEXT + 0x400
            o.o.write(at, b'\xA5' * 0x80)
            o.o.write(SPOT, struct.pack('<4I', TEXT if text is not None else 0, 0, len(text or b''), 0))
            o.o.write(TEXT, (text or b'') + b'\0\0')
            o.o.write(SPOT + 0x20, struct.pack('<3I', WIDE_STRING, at, room if room < 0x80 else 0))
            got, _ = t._run(lambda: self.call(PLAIN, [SPOT, 0 if room == 0xFFFFFFFF else SPOT + 0x20]))
            t.log += ';%x,%s' % (got, bytes(o.o.read(at, 0x80)).hex())
        elif verb == 'iplaces':
            name = bytes.fromhex(w[1])
            labels = self._labels(name)
            t.log += ';%x' % len(labels)
            t.byte(n + 0x168, x(0))

            def places():
                for label, _ in labels:
                    o.o.write(u(SAVE) + 0x9CC + 0x1604 * x(0) + 0xC, name + b'/' + label + b'\0')
                    self.call(FILL, [n])
                    t.log += self._box(u(n + 0x14C))
            t._run(places)
        elif verb == 'inolabel':
            shown = False
            for label, at in self._labels(bytes.fromhex(w[0])):
                if label == bytes.fromhex(w[1]):
                    t.byte(at, ord('X'))
                    t.log += ';out'
        elif verb == 'ipath':
            shown = False
            o.o.write(SPOT + 0x20, struct.pack('<4I', 0, 0, 0, 0xFFFFFFFF))
            s = self._string(bytes.fromhex(w[0]) if w else b'')
            got, _ = t._run(lambda: self.call(BY_PATH, [u(MESSAGES), SPOT + 0x20, s]))
            text, file, length, index = struct.unpack('<4I', o.o.read(SPOT + 0x20, 16))
            t.log += ';%x,%x,%x,%x,%x' % (got & 0xFF, file, length, index, zlib.crc32(o.o.read(text, length)) if text else 0)
        elif verb == 'ilong':
            shown = False
            o.uc.mem_map(LONG_AT, 0x200000)
            wide_text = b'A\0' * (LONG if w[0] == 'e' else LONG + 0x10) + b'\0\0'
            text = {'p': b'x' * LONG + b'\0', 's': b'LocationName/' + b'x' * LONG + b'\0'}.get(w[0], wide_text)
            out = LONG_AT + 0x100000
            o.o.write(LONG_AT, text)
            o.o.write(out, b'\xA5' * (2 * LONG + 0x10))
            o.o.write(SPOT, struct.pack('<4I', SAFE_STRING if w[0] in 'ps' else LONG_AT, LONG_AT if w[0] in 'ps' else 0, 0, 0))
            o.o.write(SPOT + 0x20, struct.pack('<4I', *((0, 0, 0, 0xFFFFFFFF) if w[0] in 'ps' else (WIDE_STRING, out, LONG, 0))))
            args = (BY_PATH, [u(MESSAGES), SPOT + 0x20, SPOT]) if w[0] in 'ps' else (PLAIN, [SPOT, SPOT + 0x20])
            got, _ = t._run(lambda: o.call(*args, budget=40_000_000))
            t.log += ';%x,%x' % (got, zlib.crc32(o.o.read(out, 2 * LONG + 0x10)) if w[0] not in 'ps' else o.u32(SPOT + 0x20))
            o.uc.mem_unmap(LONG_AT, 0x200000)
        elif verb == 'isetup':
            shown = False
            m, k = n + MACHINES[x(0)], x(1)
            o.o.write(SPOT, bytes([k]))
            t._run(lambda: self.call(SET_UP, [m, n, SPOT]))
            t.log += ';%x,%x,%x,%x,%x' % (t.b(m + 6), u(m + 0x14) == n, u(m + 8), u(m + 0x1C) - u(m + 0x18),
                                         sum(o.u32(u(m + at) + 8 * i) != 0 for at, c in ((0x18, 2 * k), (0x20, k)) for i in range(c)))
            t.log += ''.join(',%x' % (u(m + at) != 0) for at in (0xC, 0x18, 0x20))
        elif verb in ('ihold', 'imove'):
            p = self._play_at(x(0))
            if verb == 'ihold':
                t._run(lambda: o.call(HOLD, [p], (x(1),)))
            else:
                t._run(lambda: self.call(MOVE, [p, x(1)]))
        else:
            return False
        if shown:
            t.log += self._text() + (self._panes() if self.info() and verb not in ('isteps', 'iwalk') else '')
        return True

    def slot_with(self, n, s, args):
        return self.call(self.o.u32(self.o.u32(n) + s), [n] + args)
