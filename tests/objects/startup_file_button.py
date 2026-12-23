"""The file select's three file buttons and the frame around what is chosen (docs/file-select.md, "The file buttons and the
frame"), as verbs of 'rtitle' (startup_title.py); file_button_ops.h is our side. The functions they call that have no port
(0x0045E4AC, 0x0045E5C4 and 0x0047F9CC) are answered with a note. i is a file's button, 0 to 2.

  unanswer v         the v'th of those three is a stop again
  fto i s            button i's machine to state s (0x0066E58C)
  fchange i a b how  the same from state a to b on a machine made up: with an n, b has no enter handler; with an x, a has an
                     exit handler, noted with its argument; with an l, a logger is set
  fin i f n          its input's flags f and frames touched n; f ffffffff: it has none
  fcall i s          its slot at vtable offset s
  fexec i s c        its state s's frame handler, with its machine in state c
  flift v            from now on the answer of 0x0045E4AC takes the finger off the button (v 1), or doesn't
  fquiet i           its machine given a logger with nothing to tell
  fhard i v          the hard mode's mark (+0xD76) in file i's save
  fsteps i n         in place, n frames of it: its own, its animations' and its file's
  fwalk i a n        from state a (n frames in) to every state, each until its animations end
  fpane i x y w h    the pane the frame goes around: where it is and its size (floats' bits)
  fmove i            the frame put around button i (0x00450178); 3: around no pane
  noframe            the screens without their frame
  fother i n v u     0x0014CFF0 with its file's node, n others in it, +0xC4 v, under the list (u) or not
  gwalk              the frame from each state of a node to each it can be told, until it has come to rest
"""
import struct
import zlib

CHANGE, ADD_OTHER, MOVE = 0x0066E58C, 0x0014CFF0, 0x00450178
SHOW_FILE, FILE_GONE, READ_FILE = PARTS = (0x0045E4AC, 0x0045E5C4, 0x0047F9CC)
FRAME, BUTTON = 0x0045020C, 0x00474FCC
BUTTON_NODE = 0x006F327C   # its vtable
FRAME_NAMES = 0x005ED528   # the static initializer that makes the frame's names (0x00713FC8 and 0x00713FD0)
NOT_PORTED = list(PARTS) + [0x0047F9B0, 0x001B6D8C]
AROUND = 0x00713A08   # the name of the pane the frame goes around
FIND_PANE, STATES, SHOWN = 0x005229AC, 17, 3


class FileButtonOps:
    def __init__(self, title):
        self.t, self.o, self.lifts = title, title.o, False

    def screens(self):
        return self.o.u32(0x007142B0)

    def button(self, i):
        return self.o.u32(self.o.u32(self.screens() + 0x24) + 0x1E4 + 4 * i)

    def answer(self, pc, r):
        t, o = self.t, self.o
        if pc == SHOW_FILE:
            t.note(pc, r[0] == self.screens(), r[1] & 0xFF)
            if self.lifts:
                n = o.u32(self.button(r[1] & 0xFF) + 0x14)
                o.o.write(n + 0x16, struct.pack('<H', o.u32(n + 0x14) >> 16 & ~8))
        elif pc == FILE_GONE:
            t.note(pc, r[0] == self.screens())
        else:
            t.note(pc, next((i for i in range(3) if o.u32(self.button(i) + 0xFC) == r[0]), 9), r[1] & 0xFF)

    # --- where things stand ---
    def _anims(self, h):
        o, raw = self.o, self.o.o.read
        n, at = o.u32(h + 8), o.u32(h + 0xC)
        data, out = raw(at, 0x38 * n), ''
        for i in range(n):
            frame, speed = struct.unpack_from('<I4xI', data, 0x38 * i + 0x14)
            out += ',%x,%x,%x,%x' % (frame, speed, data[0x38 * i + 0x34], data[0x38 * i + 0x35])
        return out

    def _button(self, b):
        o, t = self.o, self.t
        u, c = o.u32, o.u32(b + 0xFC)
        out = ';b' + ''.join(',%x' % v for v in (u(b + 0xC8), t.b(b + 0xCC), t.b(b + 0xCD), t.b(b + 0xD), t.b(b + 0xE), u(b + 0x18),
                                                 t.b(b + 0x100), t.b(c + 0x158), u(c + 0x18)))
        out += t._play(b + 0xEC) + t._play(c + 0x20) + t._play(c + 0x5C)
        anims = self._anims(u(b + 0x1C)) + self._anims(u(c + 0x1C))
        return out + ',%x' % zlib.crc32(anims.encode())

    def _layouts(self, b):
        u, anim = self.o.u32, self.t.r.anim
        was = anim.holders
        anim.holders = [u(b + 0x1C), u(u(b + 0xFC) + 0x1C), u(u(self.screens() + 0x28) + 0x1C)]
        out = anim._state()[0]
        anim.holders = was
        return out

    @staticmethod
    def _crc(text):
        return ';%x' % zlib.crc32(text.encode())

    # --- the work ---
    def call(self, at, args):
        import startup_title
        return self.o.call(at, args, budget=startup_title.BUDGET)

    def slot(self, n, s):
        return self.call(self.o.u32(self.o.u32(n) + s), [n])

    def _step(self, b):
        self.slot(b, 0xC)
        self.slot(b, 8)
        self.slot(self.o.u32(b + 0xFC), 8)

    def _playing(self, play):
        """0x00532C78, read: the animation a play has names is running."""
        u = self.o.u32
        h, i = u(play + 8), struct.unpack('<h', self.o.o.read(play + 2, 2))[0]
        return bool(h and i >= 0 and self.t.b(u(h + 0xC) + 0x38 * (i if i < u(h + 8) else 0) + 0x35))

    def _in_place(self, b):
        self.o.o.write(b + 0xD, bytes([SHOWN, SHOWN]))

    def _walk(self, b, start, frames):
        u = self.o.u32
        self._in_place(b)
        for to in range(STATES):
            self.call(CHANGE, [b + 0xC8, start])
            for _ in range(frames):
                self._step(b)
            self.t.log += self._button(b)
            self.call(CHANGE, [b + 0xC8, to])
            self.t.log += self._button(b)
            c = u(b + 0xFC)
            for n in range(200):
                if n >= 10 and not any(self._playing(p) for p in (b + 0xEC, c + 0x5C, c + 0x20)):
                    break
                self._step(b)
                self.t.log += self._button(b)
            self.t.log += self._crc(self._layouts(b))

    def _walk_frame(self):
        u, t = self.o.u32, self.t
        f = u(self.screens() + 0x28)
        for start in range(5):
            for to in range(5):
                self.o.o.write(f + 0xD, bytes([start, to]))
                for n in range(60):
                    if n >= 3 and not (self._playing(f + 0x20) or self._playing(f + 0x2C)):
                        break
                    self.slot(f, 0xC)
                    self.slot(f, 8)
                    t.log += ';f' + ''.join(',%x' % v for v in (
                        t.b(f + 0xC), t.b(f + 0xD), t.b(f + 0xE), u(f + 0x18), zlib.crc32(self._anims(u(f + 0x1C)).encode())))
                t.log += self._crc(t.r.anim._state()[0])

    def op(self, verb, w):
        """Whether the verb is one of these; what it says is added to the title's log."""
        o, u, t = self.o, self.o.u32, self.t
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        i = x(0)
        if verb == 'unanswer':
            o.until.discard(PARTS[i])
        elif verb == 'fto':
            t._run(lambda: self.call(CHANGE, [self.button(i) + 0xC8, x(1)]))
            t.log += self._button(self.button(i))
        elif verb == 'fchange':
            how, m = w[3] if len(w) > 3 else '', self.button(i) + 0xC8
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
            t.log += self._button(self.button(i))
        elif verb == 'fin':
            n = u(self.button(i) + 0x14)
            if x(1) == 0xFFFFFFFF:
                o.put(self.button(i) + 0x14, 0)
            else:
                o.o.write(n + 0x16, struct.pack('<H', x(1)))
                o.put(n + 8, x(2))
        elif verb in ('fcall', 'fexec'):
            b = self.button(i)
            if verb == 'fexec':
                t.byte(b + 0xCC, x(2))
                t._run(lambda: self.call(u(u(b + 0xE4) + 8 * x(1)), [b]))
            else:
                t._run(lambda: self.slot(b, x(1)))
            t.log += self._button(b) + self._crc(self._layouts(b))
        elif verb == 'flift':
            self.lifts = bool(i)
        elif verb == 'fquiet':
            o.put(self.button(i) + 0xD8, t.logger)
        elif verb == 'fhard':
            t.byte(u(0x00711DE8) + 0x9CC + 0x1604 * i + 0xD76, x(1))
        elif verb == 'fsteps':
            b = self.button(i)
            self._in_place(b)

            def steps():
                for _ in range(x(1)):
                    self._step(b)
                    t.log += self._button(b)
            t._run(steps)
            t.log += self._layouts(b)
        elif verb == 'fwalk':
            t._run(lambda: self._walk(self.button(i), x(1), x(2)))
        elif verb == 'fpane':
            p = self._pane(i)
            o.put(p + 0x48 + 0xC, x(1)), o.put(p + 0x48 + 0x1C, x(2)), o.put(p + 0x3C, x(3)), o.put(p + 0x40, x(4))
        elif verb == 'fmove':
            p = self._pane(i) if i < 3 else 0
            t._run(lambda: self.call(MOVE, [self.screens(), p]))
            t.log += self._layouts(self.button(0))
        elif verb == 'noframe':
            o.put(self.screens() + 0x28, 0)
        elif verb == 'fother':
            b, files = self.button(i), u(self.screens() + 0x24)
            c = u(b + 0xFC)
            o.put(b + 0x38, x(1))
            t.byte(b + 0xC4, x(2))
            o.put(b + 0x10, files if x(3) else 0)
            t._run(lambda: self.call(ADD_OTHER, [b, c]))
            t.log += ''.join(',%x' % v for v in (u(b + 0x38), u(b + 0x44 + 4 * x(1)) == c if x(1) < 0x20 else 2, u(c + 0x10) == files,
                                                u(files + 0x50)))
        elif verb == 'gwalk':
            t._run(self._walk_frame)
        else:
            return False
        return True

    def _pane(self, i):
        return self.t._run(lambda: self.call(FIND_PANE, [self.o.u32(self.button(i) + 0x1C), AROUND]))[0]
