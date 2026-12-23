"""The file select's other buttons (docs/file-select.md, "The other buttons"), as verbs of 'rtitle' (startup_title.py);
file_choice_ops.h is our side. k is a button of the list: its six choices 0 to 5, start 6, back 7.

  cto k s            button k's machine to state s (0x00656CA4)
  cchange k a b how  the same from state a to b on a machine made up: with an n, b has no enter handler; with an x, a has an
                     exit handler, noted with its argument; with an l, a logger is set
  cin k f n          its input's flags f and frames touched n; f ffffffff: it has none
  cbyte k a v        its byte at a (8c, a8, a choice's a9) set to v
  cwait k v          its Decide plays no animation (v 1), one past its last (2), or its own (0)
  cbare k            with no layout
  ccall k s          its slot at vtable offset s
  cexec k s c        its state s's frame handler, with its machine in state c
  cquiet k           its machine given a logger with nothing to tell
  csteps k n         in place, n frames of it: its own and its animations'
  cwalk k a n f      from state a (n frames in, with the input's flags f) to every state, each until its animations end
  cnew k part how    the constructor of kind k (0 a choice, 1 start, 2 back) alone on the list's part named so; with a c, the
                     name is the constant the original compares it with
  csound k how p r   0x00532F70 for the name SE_S_X and button k: as it is (how 0), no button (1), one with no layout holder (2),
                     a holder with no layout (3), a layout with no root pane (4); p: the plain name too; r: with a record; the
                     answer, and the sound's two numbers
  cothers i n        file button i's list of others made the first n of what the three files' buttons show
  cfam               for each file's button, whether its others are in, and whether what it shows is under a node; then the list's nodes
  calso a h          a sound SE_S_X begun with a record, its entry's +0x109 a, its handle with a sound (h 1) or none; then the
                     record told that it is SE_S_Y as well (0x0025B738), as is a record with no entry
  cnosystem          no sound system
  cattach k          its input object put over its layout (0x0012CBA4)
  cunder n r l       node n (a button's k, 8 to a for a file's, b to d for what that one shows) ranked r with the level l, then put under the list
  cout n             0x004B9528: it taken out again; 9f: no node
  clink n p x        its input object's links to the one before (p) and after (x) set to itself or none
"""
import struct
import zlib

import startup_file_button

CHANGE, ADD, REMOVE, OWN_SOUND, ALSO, ATTACH = 0x00656CA4, 0x004B948C, 0x004B9528, 0x00532F70, 0x0025B738, 0x0012CBA4
MAKERS, SIZE = (0x00482360, 0x00482800, 0x00481F98), 0xAC
NODES = (0x006F3B54, 0x006F3B98, 0x006F3B10)   # their vtables
CONSTANT = 0x00482660                          # "L_SetName_00"
NAME = 0x201E8000 + 0x2200                     # a SafeString and its text
RECORD = NAME + 0x80
SAFE_STRING, SOUND_NAME = 0x006F5988, b'SE_S_X\0'
SOUND_SYSTEM = 0x00711F50
STATES = 3


class FileChoiceOps(startup_file_button.FileButtonOps):
    def choice(self, k):
        return self.o.u32(self.o.u32(self.screens() + 0x24) + 0x1C4 + 4 * k)

    def node(self, n):
        return 0 if n == 0x9F else self.choice(n) if n < 8 else self.button(n - 8) if n < 0xB else self.o.u32(self.button(n - 0xB) + 0xFC)

    def _text(self, b):
        o, t = self.o, self.t
        u, i = o.u32, o.u32(b + 0x14)
        out = ';c' + ''.join(',%x' % v for v in (u(b + 0x68), t.b(b + 0x6C), t.b(b + 0x6D), t.b(b + 0xC), t.b(b + 0xD), t.b(b + 0xE),
                                                 u(b + 0x18), t.b(b + 0x8C), t.b(b + 0xA8)))
        if u(b) == NODES[0]:
            out += ',%x,%x' % (t.b(b + 0xA9), t.b(b + 0xAA))
        if i:
            out += ',%x,%x' % (t.h(i + 0x16), u(i + 8))
        out += ''.join(t._play(b + a) for a in (0x38, 0x44, 0x50, 0x5C, 0x90, 0x9C))
        return out + (',%x' % zlib.crc32(self._anims(u(b + 0x1C)).encode()) if u(b + 0x1C) else '')

    def _panes(self, b):
        if not self.o.u32(b + 0x1C):
            return ''
        anim = self.t.r.anim
        was, anim.holders = anim.holders, [self.o.u32(b + 0x1C)]
        out = anim._state()[0]
        anim.holders = was
        return self._crc(out)

    def _frame(self, b):
        self.slot(b, 0xC)
        self.slot(b, 8)

    def _moving(self, b):
        return any(self._playing(b + a) for a in (0x20, 0x2C, 0x38, 0x44, 0x50, 0x5C))

    def _walk_choice(self, b, start, frames, flags):
        n = self.o.u32(b + 0x14)
        for to in range(STATES):
            self._in_place(b)
            self.call(CHANGE, [b + 0x68, start])
            self.o.o.write(n + 0x16, struct.pack('<H', flags))
            for _ in range(frames):
                self._frame(b)
            self.t.log += self._text(b)
            self.call(CHANGE, [b + 0x68, to])
            self.t.log += self._text(b)
            for i in range(200):
                if i >= 3 and not self._moving(b):
                    break
                self._frame(b)
                self.t.log += self._text(b)
            self.t.log += self._panes(b)

    def _family(self):
        """The nodes under the list and their input objects, in order, with the lists' counts."""
        u, files = self.o.u32, self.o.u32(self.screens() + 0x24)
        names = {self.node(n): n for n in range(0xE)}
        inputs = {u(a + 0x14): n for a, n in names.items() if u(a + 0x14)}
        for head, off, who in ((files + 0x48, 4, names), (files + 0x58, 0x18, inputs)):
            self.t.log += ';%x' % (u(head + 8) & 0xFFFFFFFF)
            at = u(head + 4)
            while at != head:
                self.t.log += ',%x' % who[at - off]
                at = u(at + 4)

    def _name(self, text, at=0):
        self.o.o.write(NAME, struct.pack('<2I', SAFE_STRING, at or NAME + 8) + text)
        return NAME

    def _sound(self, k, how, plain, record):
        o, u, b = self.o, self.o.u32, self.choice(k)
        h = u(b + 0x1C)
        where, was = {2: (b + 0x1C, h), 3: (h, u(h)), 4: (u(h) + 0x10, u(u(h) + 0x10))}.get(how, (0, 0))
        if where:
            o.put(where, 0)
        if record:
            o.o.write(RECORD, bytes(0x60))
            o.call(0x0010A464, [RECORD])
        got = self.call(OWN_SOUND, [0 if how == 1 else b, self._name(SOUND_NAME), RECORD if record else 0, plain])
        if where:
            o.put(where, was)
        self.t.log += ';%x' % (got & 0xFF)
        if record:
            e = u(RECORD + 0x10)
            self.t.log += ',%x,%x,%x' % (u(e + 0xE0), u(e + 0xE4), self.t.b(e + 0x10F)) if e else ',-'
            o.call(0x0025B84C, [RECORD])

    def op(self, verb, w):
        """Whether the verb is one of these; what it says is added to the title's log."""
        o, u, t = self.o, self.o.u32, self.t
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        if verb == 'cothers':
            b = self.button(x(0))
            o.put(b + 0x38, x(1))
            for i in range(3):
                o.put(b + 0x44 + 4 * i, self.node(0xB + i))
            return True
        if verb == 'cnosystem':
            o.put(SOUND_SYSTEM, 0)
            return True
        if verb == 'cfam':
            t.log += ''.join(';%x,%x' % (t.b(self.button(i) + 0xC4), u(self.node(0xB + i) + 0x10) != 0) for i in range(3))
            self._family()
            return True
        if verb in ('cunder', 'cout', 'clink'):
            n, files = self.node(x(0)), u(self.screens() + 0x24)
            if verb == 'cunder':
                t.byte(n + 0xF, x(1))
                if u(n + 0x14):
                    t.byte(u(n + 0x14) + 0x14, x(2))
                t._run(lambda: self.call(ADD, [files, n]))
            elif verb == 'cout':
                t._run(lambda: self.call(REMOVE, [files, n]))
                t.log += ';%x' % (u(n + 0x10) != 0)
            else:
                i = u(n + 0x14) + 0x18
                o.put(i, i if x(1) else 0)
                o.put(i + 4, i if x(2) else 0)
                return True
            self._family()
            return True
        if verb == 'csound':
            t._run(lambda: self._sound(*(x(i) for i in range(4))))
            return True
        if verb == 'calso':
            def also():
                o.o.write(RECORD, bytes(0x60))
                o.call(0x0010A464, [RECORD])
                self.call(ALSO, [RECORD, self._name(b'SE_S_Y\0')])
                self.call(OWN_SOUND, [0, self._name(SOUND_NAME), RECORD, 1])
                e = u(RECORD + 0x10)
                handle = u(e + 0x24)
                was = u(handle)
                t.byte(e + 0x109, x(0))
                o.put(handle, e if x(1) else 0)   # only whether there is one is read
                self.call(ALSO, [RECORD, self._name(b'SE_S_Y\0')])
                o.put(handle, was)
                t.byte(e + 0x109, 1)
                t.log += ';%x,%x,%x' % (u(e + 0xE0), u(e + 0xE4), t.b(e + 0x10F))
                o.call(0x0025B84C, [RECORD])
            t._run(also)
            return True
        if verb == 'cnew':
            files, text = u(self.screens() + 0x24), bytes.fromhex(w[1]) + b'\0'
            constant = CONSTANT if len(w) > 2 else 0

            def make():
                block = self.call(0x0010BAB4, [SIZE])
                return self.call(MAKERS[x(0)], [block, u(files + 0x1C), self._name(text, constant)])
            b, _ = t._run(make)
            t.log += self._text(b) + self._panes(b)
            return True
        if verb[0] != 'c' or verb[1:] not in ('to', 'change', 'in', 'byte', 'wait', 'bare', 'call', 'exec', 'quiet', 'steps', 'walk', 'attach'):
            return False
        b = self.choice(x(0))
        m = b + 0x68
        if verb == 'cto':
            t._run(lambda: self.call(CHANGE, [m, x(1)]))
        elif verb == 'cchange':
            how = w[3] if len(w) > 3 else ''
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
        elif verb == 'cin':
            if x(1) == 0xFFFFFFFF:
                o.put(b + 0x14, 0)
            else:
                o.o.write(u(b + 0x14) + 0x16, struct.pack('<H', x(1)))
                o.put(u(b + 0x14) + 8, x(2))
            return True
        elif verb == 'cbyte':
            t.byte(b + x(1), x(2))
            return True
        elif verb == 'cwait':
            o.o.write(b + 0x5E, struct.pack('<H', (3, 0xFFFF, 0x40)[x(1)]))
            return True
        elif verb == 'cbare':
            o.put(b + 0x1C, 0)
            return True
        elif verb == 'cquiet':
            o.put(m + 0x10, t.logger)
            return True
        elif verb == 'cattach':
            t._run(lambda: self.call(ATTACH, [b]))
        elif verb == 'ccall':
            t._run(lambda: self.slot(b, x(1)))
        elif verb == 'cexec':
            t.byte(m + 4, x(2))
            t._run(lambda: self.call(u(u(m + 0x1C) + 8 * x(1)), [b]))
        elif verb == 'csteps':
            self._in_place(b)

            def steps():
                for _ in range(x(1)):
                    self._frame(b)
                    t.log += self._text(b)
            t._run(steps)
        else:
            t._run(lambda: self._walk_choice(b, x(1), x(2), x(3)))
            return True
        t.log += self._text(b) + self._panes(b)
        return True
