"""The game's own messages' window as it runs (docs/first-scene.md, "The message itself" and "The window"), after startup_first.py's 'rzwin' or
the scene the game makes; tests/objects/window_ops.h has ours. Every value is hexadecimal, a float its bits.

  'rwinit'            the original's static initializer of the messages' labels (0x005D0708), which the 3DS runs before main
  'rwsee'             the window as it is (see()): its machines, its writer and the four under it with a checksum of each text, its text
                      box, its icon, its buttons, its animations, the open menus, the sound system's words and the save's
  'rwf l t h p [n]'   n frames (1): the texts laid out first as a draw does (l 1; 0x00405810 for each box whose text is new), the
                      window's wrapper with t pressed (the first frame only), h held and the panel's flags p, then the interface's part of
                      the frame (0x004AB57C); rwsee's words after each
  'rwmsg w label [u...]'   a message found by its label in the file "Common", or as file/label ('-': none, as a message nobody found) and given to
                      the window as a new one (w n, 0x00441278), as the next one (c, 0x0044121C), to its writer (t, 0x001788DC) or
                      to the first under it (i); with units, their text instead of its own ('XN' is N times the letter X, a capital), the
                      memory it is in ending there; 'f' first: with no file
  'rwdo w [a]'        back: brought in (0x001B6C24); leave (0x0012C718); hurry, write, shown and full: the writer's 0x00178B54, 0x0017A190,
                      0x00524708 and 0x005246D8; next and page: its 0x00429FCC and 0x00179664; piece a: its 0x001787B4; clear: 0x00440F00; icon a: the save's icon in for a turns
                      (0x004734C4), iconend 0x00473518; talk a k: 0x004EC690, talkend 0x004EC8E8, talkn 0x0025B8E0 with a letter's sound;
                      ask: 0x004C4218, ask 0 with no Save thread; low: 0x0029733C; place a: 0x00487AFC; input a: the window's input object put in its list (1, 0x004B9660) or
                      taken out (0, 0x004B96A0); top a: 0x005228A4 with none (0) or the window; touch a: 0x00522828 the same;
                      text i j: button i given the text j (0x00425C38; 4: none); open and change i, close, sicon and siconend: the messages' own
                      (OPEN, CHANGE, 0x002DF678, 0x002DF63C, 0x002DF6D8)
                      step: its slot +0x28, what it does each frame while it shows
                      chosen: 0x0057CBC8; log a: a log with nothing to tell given to the window's machines (1) or taken (0)
                      lost w [a]: one of those with no message file there
                      push i: 0x0016656C with the window (0) or its button i - 1
  'rwput name v'      a word of theirs set (FIELDS)
  'rwuse k'           the messages' window made one of kind k by its constructor (0x00488234), or, with B, the window without its buttons
                      by its own (0x00441330), of the plain kind's layout; the messages' holder made first when there is none, and the
                      window put in the interface's list. What it has not is left out of rwsee's words

What a message's words come from (set_words()):
  'rwname u...'       the current save slot's name; '-': no slot is current
  'rwuser f u...'     the console's user name, and the byte that marks it
  'rwlang n'          the console's language
  'rwplay a'          the StreetPass manager in play, with nothing in it (1), or none (0)
  'rwlink l u... / u...'  that manager's Shadow Link: its byte +7, its name and its user name; 'rwlink -': none
  'rwdone a b'        its two words of bits
  'rwrec v'           the word its record at +0x5B0 holds; '-': no record
  'rwgive u...'       the text the caller gives, its bytes its length; '-': none
  'rwgone w'          a singleton's pointer put to null: engine, save or messages
  'rwhide f'          the start-up's message file f taken from its name: found, and no file there
  'rwfile hex'        a message file read (0x00490988) from these bytes, for 'rwall' and 'rwmsg' with '@n', its message n
  'rwall a n'         messages a to a + n - 1 of that file written to their ends by the writer alone, a letter every frame, each
                      page waited at taken as A takes it (0x00429FCC): for each, its number, its pages, its frames and a checksum of
                      the writer's words (the four under it with them at its start and end) after every frame
"""
import struct
import zlib

import arm_original

OPS = ('rwuse', 'rwinit', 'rwsee', 'rwf', 'rwmsg', 'rwdo', 'rwput', 'rwname', 'rwuser', 'rwlang', 'rwplay', 'rwlink', 'rwdone', 'rwrec', 'rwgive',
       'rwgone', 'rwhide', 'rwfile', 'rwall')
ENGINE, PLAY = 0x00712468, 0x00709F30
FIND_NODE = 0x0069149C   # a message file's node in the manager's tree, by its name; its value at +0x18
MSG_MAKE, MSG_READ, TEXT_AT, TEXT_LENGTH = 0x004AF390, 0x00490988, 0x00582858, 0x00582888
BEGIN, WRITE, NEXT_PAGE = 0x001788DC, 0x0017A190, 0x00429FCC
# The made-up manager in play, its Shadow Link and its record; and the file read, above the texts made up.
PLAYED, LINK, RECORD = arm_original.HEAP + 0x1E0000, arm_original.HEAP + 0x1E0800, arm_original.HEAP + 0x1E0900
GIVEN, FILE, FILE_ROOM = arm_original.HEAP + 0x1E0A00, arm_original.HEAP + 0x240000, 0x140000
FRAMES = 4000   # more than any message takes; one still being written then fails the run
# Set by a test that counts what 'rwall' writes: called with each message's number of pages and of frames. A function, so
# that the run's snapshots (startup_run.py) leave what it counts alone.
REPORT = None
WINDOW, STACK, SAVE, INPUT, SOUND, UI, MESSAGES = 0x00714248, 0x0070B850, 0x00711DE8, 0x007124F0, 0x00711F50, 0x0070B800, 0x0070D7D0
REGISTER, NEW, MAKE_HOLDER, MAKE_KIND, MAKE_BASE = 0x004B9958, 0x0010BAB4, 0x002DF790, 0x00488234, 0x00441330
LEVELS = {0x006F3090: 2, 0x006F4138: 1, 0x006F1758: 0}   # the window's vtable: the system's own, another kind's, the one without buttons
SAFE_STRING, FIND, LAY_OUT, FRAME = 0x006F5988, 0x005826A4, 0x00405810, 0x004AB57C
AT, MADE = arm_original.HEAP + 0x6F400, arm_original.HEAP + 0x200000   # arguments; the texts made up
OPEN = {2: 0x002DF710, 0: 0x002DFA3C}
CHANGE = {3: 0x002DF80C, 5: 0x002DF884, 2: 0x002DF94C, 4: 0x002DF9C4, 1: 0x002DFABC}
DO = {'leave': 0x0012C718, 'clear': 0x00440F00}
WRITER = {'write': 0x0017A190, 'shown': 0x00524708, 'full': 0x005246D8}
BUDGET = 20_000_000
# name: (the object, the offset, the bytes); W the window, T its writer, I the writer under it, B0 a button, S the sound system, R its ring, M the stack, V the save's
# data,
# A the animation the save's icon plays
FIELDS = {'least': ('W', 0xE0, 2), 'whole': ('W', 0xE2, 1), 'gone': ('W', 0xE3, 1), 'large': ('W', 0x84, 1), 'count': ('W', 0x89, 1), 'at': ('W', 0x8A, 1),
          'box': ('W', 0x78, 4), 'icon': ('W', 0xDC, 4), 'shown': ('W', 0x138, 4), 'base': ('W', 0x90, 1), 'frames': ('W', 0x8C, 4), 'state': ('W', 0xE8, 1),
          'sicon': ('W', 0x160, 1), 'turns': ('W', 0x161, 1), 'sindex': ('W', 0x156, 2), 'loop': ('W', 0x10A, 2), 'two': ('W', 0x116, 2), 'pen': ('W', 0x80, 4), 'space': ('W', 0x7C, 4),
          'node': ('W', 0xD, 1), 'next': ('W', 0xE, 1), 'pad': ('W', 0x70, 1),
          'end': ('T', 0x28, 1), 'last': ('T', 0x29, 1), 'begun': ('T', 0x2A, 1), 'page': ('T', 0x2B, 1), 'letter': ('T', 0x2D, 1), 'choices': ('T', 0x2F, 1),
          'bytes': ('T', 0x30, 2), 'most': ('T', 0x34, 2), 'left': ('T', 0x36, 2), 'stay': ('T', 0x38, 2), 'id': ('T', 0x3A, 2), 'action': ('T', 0x3E, 1),
          'fit': ('T', 0x3F, 1), 'plate': ('T', 0x41, 1), 'each': ('T', 0x24, 2), 'since': ('T', 0x26, 2), 'where': ('T', 0x22, 2), 'length': ('T', 0x20, 2), 'text': ('T', 8, 4),
          'room': ('T', 4, 2), 'm70': ('T', 0x70, 4), 'n0': ('T', 0x60, 2), 'n3': ('T', 0x66, 2), 'cancel': ('I', 0x40, 1), 'inner': ('I', 0x2E, 1),
          'bcan': ('B', 0x79, 1), 'bstate': ('B', 0x3C, 1), 'bplay': ('B', 0x5E, 2), 'btext': ('B', 0x74, 4), 'yes': ('B', 0x78, 1),
          'frame': ('A', 0x14, 4), 'was': ('A', 0x18, 4), 'speed': ('A', 0x1C, 4), 'end_': ('A', 0x20, 4), 'round': ('A', 0x24, 4), 'loops': ('A', 0x28, 1),
          'plays': ('A', 0x35, 1), 'open': ('M', 0x18, 4), 'thread': ('V', 0x10, 4), 'letters': ('R', 0x86, 1), 's74': ('S', 0x74, 2), 's76': ('S', 0x76, 2), 's7c': ('S', 0x7C, 1), 's80': ('S', 0x80, 1)}


class WindowOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.next = MADE
        self.file = 0

    @property
    def level(self):
        return LEVELS[self.o.u32(self._window())]

    def _b(self, a):
        return self.o.o.read(a, 1)[0]

    def _h(self, a):
        return struct.unpack('<H', self.o.o.read(a, 2))[0]

    def _window(self):
        return self.o.u32(self.o.u32(WINDOW) + 0x14)

    def _boxes(self, w):
        u = self.o.u32
        return [b for b in [u(w + 0x78)] + [u(u(w + 0x13C + 4 * i) + 0x74) for i in range(4 if self.level else 0)] if b]

    def _text(self, t):
        u, b, h, read = self.o.u32, self._b, self._h, self.o.o.read
        inner = b(t + 0x2E)
        room = h(t + 0x20) if inner else h(t + 4) if h(t + 6) else 0
        v = [h(t + 6), h(t + 0x20), h(t + 0x22), h(t + 0x24), h(t + 0x26)] + list(read(t + 0x28, 8)) + [h(t + 0x30 + 2 * i) for i in range(6)] + \
            list(read(t + 0x3C, 6)) + [u(t + 0x68) != 0, u(t + 0x6C), u(t + 0x70), u(t + 0x74), u(t) != 0, u(t + 8) != 0, u(t + 0x18), u(t + 0x1C),
                                       zlib.crc32(read(u(t + 0xC), room)) if room else 0]
        return ','.join('%x' % x for x in v)

    def _box(self, x):
        u, b, h = self.o.u32, self._b, self._h
        if not x:
            return '-'
        n = h(x + 0xCE)
        return ','.join('%x' % v for v in (n, b(x + 0xF4), u(x + 0xC0), u(x + 0x104), u(x + 0x108), u(x + 0xB8), u(x + 0xBC), b(u(x + 0xFC) + 6),
                                           u(x + 0x128) != 0, zlib.crc32(self.o.o.read(u(x + 0xA4), 2 * n)) if n else 0))

    def _play(self, p):
        return '%x.%x.%x' % (self._h(p), self._h(p + 2), self.o.u32(p + 8) != 0)

    def _anims(self, holder):
        u = self.o.u32
        out = []
        for i in range(u(holder + 8)):
            a = u(holder + 0xC) + 0x38 * i
            out.append('%x.%x.%x.%x.%x' % (u(a + 0x14), u(a + 0x18), u(a + 0x1C), u(a + 0x24), self._b(a + 0x35)))
        return ' '.join(out)

    def _input(self, i):
        u = self.o.u32
        return '%x.%x.%x.%x' % (u(i + 8), u(i + 0xC), self._h(i + 0x16), u(i + 0x18) != 0 or u(i + 0x1C) != 0) if i else '-'

    def _node(self, n):
        return '%x.%x.%x.%x' % (self._b(n + 0xC), self._b(n + 0xD), self._b(n + 0xE), self.o.u32(n + 0x18))

    def _machine(self, m):
        return '%x.%x.%x' % (self.o.u32(m), self._b(m + 4), self._b(m + 5))

    def see(self):
        u, b, h = self.o.u32, self._b, self._h
        w, s, menus = self._window(), u(SOUND), u(STACK)
        level = self.level
        t, icon, shown = u(w + 0x74), u(w + 0xDC), u(w + 0x138) if level else 0
        out = [self._node(w), self._machine(w + 0x8C), self._machine(w + 0xE4) if level else '-',
               ','.join('%x' % v for v in (b(w + 0x84), b(w + 0x88), b(w + 0x89), b(w + 0x8A), h(w + 0xE0), b(w + 0xE2), b(w + 0xE3),
                                           (shown - w - 0x108) // 0xC if shown else 0xFF) + ((b(w + 0x160), b(w + 0x161)) if level > 1 else ())),
               ' '.join([self._play(w + 0x108 + 0xC * i) for i in range(4 if level else 0)] + ([self._play(w + 0x154)] if level > 1 else [])), self._input(u(w + 0x14)), '%x' % u(w + 0x60),
               self._text(t)]
        out += [self._text(u(t + 0x50 + 4 * i)) for i in range(4)] + [self._box(u(w + 0x78)), self._anims(u(w + 0x1C))]
        out.append('-' if not icon else ' '.join((self._node(icon), self._input(u(icon + 0x14)), self._play(icon + 0x38), self._anims(u(icon + 0x1C)))))
        for i in range(4 if level else 0):
            n = u(w + 0x13C + 4 * i)
            out.append(' '.join((self._node(n), self._machine(n + 0x38), self._play(n + 0x5C), self._play(n + 0x68), '%x.%x' % (b(n + 0x78), b(n + 0x79)),
                                 self._input(u(n + 0x14)), self._box(u(n + 0x74)), self._anims(u(n + 0x1C)))))
        n = u(menus + 0x18)
        out.append('%x,%x,%x,%x' % (n, bool(n) and u(u(menus + 0x20) + 4 * n - 4) == w, b(menus + 0xA4), b(menus + 0xA5)))
        save = u(SAVE)
        ramp = u(u(u(s + 0x4C) + 0x16C) + 4) if s else 0   # the second machine's second node: how loud the music is
        out.append('%x,%x,' % (h(s + 0x74), h(s + 0x76)) + self.o.o.read(s + 0x78, 12).hex() + ','.join([''] + ['%x' % u(ramp + 4 * i) for i in range(1, 5)]) if s else '-')
        out.append('%x,' % u(save + 0x9C0) + self.o.o.read(save + 0x9B8, 4).hex() if save else '-')
        return ';'.join(out)

    def _frame(self, lay, t, held, panel):
        o, u, w = self.o, self.o.u32, self._window()
        if lay:
            for x in self._boxes(w):
                if not self._b(u(x + 0xFC) + 6):
                    o.call(LAY_OUT, [x, u(UI) + 0x77C], budget=BUDGET)
        pad = u(INPUT) + 0x20 + 0x190 * self._b(w + 0x70)
        o.put(pad, t)
        o.put(pad + 0xC, panel)
        o.put(pad + 0x10C, held)
        o.o.write(AT, bytes(0x100))
        o.call(FRAME, [AT], budget=BUDGET)
        return self.see()

    def _room(self, n):
        """`n` bytes no message before has had: the writer keeps where its text is."""
        at = self.next
        self.next += n + 7 & ~7
        return at

    def _use(self, k):
        o = self.o
        if not o.u32(WINDOW):
            o.call(MAKE_HOLDER, [0])
        if k == 'B':
            texts = ('Cm_MessageWindowNomalT', 'T_3lines_00', '')
            for i, t in enumerate(texts):
                o.o.write(AT + 8 * i, struct.pack('<2I', SAFE_STRING, AT + 0x20 + 0x40 * i))
                o.o.write(AT + 0x20 + 0x40 * i, t.encode() + b'\0')
            w = o.call(NEW, [0xE4])
            o.call(MAKE_BASE, [w, AT, AT + 8, AT + 0x10], budget=BUDGET)
        else:
            w = o.call(NEW, [0x154])
            o.call(MAKE_KIND, [w, int(k, 16)], budget=BUDGET)
        o.put(o.u32(WINDOW) + 0x14, w)
        o.call(REGISTER, [w, 2])

    def _found(self, words):
        """The four words of a message as 0x005826A4 gives them, in memory of their own."""
        o, file = self.o, True
        if words[0].startswith('@'):
            return self._from_file(int(words[0][1:], 16))
        if words[0] == 'f':
            words, file = words[1:], False
        found = self._room(0x10)
        o.o.write(found, struct.pack('<4I', 0, 0, 0, 0xFFFFFFFF))
        if words[0] != '-':
            for i, text in enumerate(t.encode() for t in (['Common'] + words[0].split('/'))[-2:]):
                o.o.write(AT + 8 * i, struct.pack('<2I', SAFE_STRING, AT + 0x20 + 0x40 * i))
                o.o.write(AT + 0x20 + 0x40 * i, text + b'\0')
            o.call(FIND, [o.u32(MESSAGES), found, AT, AT + 8], budget=BUDGET)
        if len(words) > 1:
            text = b''.join(units(words[1:]))
            at = self._room(len(text) + 2)
            o.o.write(at, text + b'\0\0')
            o.put(found, at)
            o.put(found + 8, len(text))
        if not file:
            o.put(found + 4, 0)
        return found

    def _do(self, words):
        o, u, w = self.o, self.o.u32, self._window()
        if words[0] == 'lost':
            files = u(MESSAGES) + 0x38
            root = u(files)
            o.put(files, 0)
            self._do(words[1:])
            o.put(files, root)
            return '-'
        what, a = words[0], [int(v, 16) for v in words[1:]]
        call = lambda at, args: '%x' % (o.call(at, args, budget=BUDGET) & 0xFFFFFFFF)
        if what in DO:
            call(DO[what], [w])
        elif what == 'back':
            o.put(AT + 0x144, w)   # the entry before it takes an object that has the node there
            call(0x001B6C24, [AT])
        elif what == 'hurry':
            return call(0x00178B54, [w + 0x74])
        elif what == 'chosen':
            return '%x' % (o.call(0x0057CBC8, [w]) & 0xFF)
        elif what == 'log':
            o.o.write(AT + 0x180, bytes(0x40))
            for m in (0x8C, 0xE4) if self.level else (0x8C,):
                o.put(w + m + 0x10, AT + 0x180 if a[0] else 0)
        elif what in WRITER:
            got = o.call(WRITER[what], [u(w + 0x74)], budget=BUDGET)
            return '-' if what == 'write' else '%x' % (got & 0xFFFF)
        elif what == 'next':
            return '%x' % (o.call(NEXT_PAGE, [u(w + 0x74)], budget=BUDGET) & 0xFF)
        elif what == 'page':
            call(0x00179664, [u(w + 0x74)])
        elif what == 'piece':
            call(0x001787B4, [u(w + 0x74), a[0]])
        elif what == 'icon':
            call(0x004734C4, [w, a[0]])
        elif what == 'iconend':
            call(0x00473518, [w])
        elif what == 'talk':
            call(0x004EC690, [u(SOUND), a[0], a[1]])
        elif what == 'talkend':
            call(0x004EC8E8, [u(SOUND)])
        elif what == 'talkn':
            o.o.write(AT, struct.pack('<2I', SAFE_STRING, AT + 0x20))
            o.o.write(AT + 0x20, b'SE_S_TALK_CHAR\0')
            call(0x0025B8E0, [u(SOUND), AT])
        elif what == 'step':
            call(u(u(w) + 0x28), [w])
        elif what == 'low':
            call(0x0029733C, [u(u(SOUND) + 0x4C)])
        elif what == 'ask':
            thread = u(u(SAVE) + 0x10)
            if a:   # with no Save thread
                o.put(u(SAVE) + 0x10, 0)
            got = o.call(0x004C4218, [u(SAVE)], budget=BUDGET) & 0xFF
            o.put(u(SAVE) + 0x10, thread)
            return '%x' % got
        elif what == 'input':
            call(0x004B9660 if a[0] else 0x004B96A0, [w, u(w + 0x14)])
        elif what in ('top', 'touch'):
            return '%x' % (o.call(0x005228A4 if what == 'top' else 0x00522828, [u(STACK), w if a[0] else 0]) & 0xFF)
        elif what == 'push':
            call(0x0016656C, [u(STACK), u(w + 0x138 + 4 * a[0]) if a[0] else w])
        elif what == 'text':
            call(0x00425C38, [u(w + 0x13C + 4 * a[0]), u(u(w + 0x74) + 0x50 + 4 * a[1]) if a[1] < 4 else 0])
        elif what in ('open', 'change', 'close', 'sicon', 'siconend'):
            at = {'open': OPEN, 'change': CHANGE}[what][a[0]] if a else {'close': 0x002DF678, 'sicon': 0x002DF63C, 'siconend': 0x002DF6D8}[what]
            call(at, [u(WINDOW)])
        else:
            raise ValueError(what)
        return '-'

    def _put(self, name, v):
        o, u, w = self.o, self.o.u32, self._window()
        kind, off, size = FIELDS[name]
        t = u(w + 0x74)
        anim = u(u(w + 0x1C) + 0xC) + 0x38 * self._h(w + 0x156) if kind == 'A' else 0
        at = {'A': anim, 'M': u(STACK), 'V': u(SAVE), 'W': w, 'T': t, 'I': u(t + 0x50), 'B': u(w + 0x13C) if self.level else 0, 'S': u(SOUND), 'R': u(u(SOUND) + 0x40)}[kind] + off
        if name == 'shown' and v:
            v = w + 0x108 + 0xC * v
        o.o.write(at, (v & (1 << 8 * size) - 1).to_bytes(size, 'little'))
        return '-'

    def _from_file(self, i):
        o = self.o
        found = self._room(0x10)
        text, length = o.call(TEXT_AT, [self.file, i]), o.call(TEXT_LENGTH, [self.file, i])
        o.o.write(found, struct.pack('<4I', text, self.file, length, i))
        return found

    def _units(self, words):
        return b''.join(units(words))

    def _read_file(self, data):
        o = self.o
        assert len(data) <= FILE_ROOM
        o.o.write(FILE, data)
        block = o.call(NEW, [0x10])
        self.file = o.call(MSG_MAKE, [block])
        o.put(self.file, FILE)                                             # +0x00: the file's bytes
        o.call(MSG_READ, [self.file + 4, FILE, 0], budget=BUDGET)          # the library's message and its count

    def _set(self, kind, words):
        o, u = self.o, self.o.u32
        if kind == 'rwname':
            save = u(SAVE)
            if words == ['-']:
                o.put(save + 0x14, 0)
            else:
                o.o.write(u(save + 0x14) + 0xD60, self._units(words) + b'\0\0')
        elif kind == 'rwuser':
            at = u(ENGINE) + 0x1098
            o.o.write(at, (self._units(words[1:]) + bytes(24))[:24])
            if int(words[0], 16):
                o.o.write(at + 0x16, bytes([int(words[0], 16)]))
        elif kind == 'rwlang':
            o.o.write(u(ENGINE) + 0x2D, bytes([int(words[0], 16)]))
        elif kind == 'rwplay':
            o.o.write(PLAYED, bytes(0x600))
            o.put(PLAY, PLAYED if int(words[0], 16) else 0)
        elif kind == 'rwlink':
            o.o.write(LINK, bytes(0x40))
            if words == ['-']:
                o.put(PLAYED + 0x51C, 0)
            else:
                cut = words.index('/')
                o.o.write(LINK + 7, bytes([int(words[0], 16)]))
                o.o.write(LINK + 0x10, self._units(words[1:cut]))
                o.o.write(LINK + 0x28, self._units(words[cut + 1:]))
                o.put(PLAYED + 0x51C, LINK)
        elif kind == 'rwdone':
            o.put(PLAYED + 0x56C, int(words[0], 16))
            o.put(PLAYED + 0x570, int(words[1], 16))
        elif kind == 'rwrec':
            if words == ['-']:
                o.put(PLAYED + 0x5B0, 0)
            else:
                o.put(RECORD + 0x10, int(words[0], 16))
                o.put(PLAYED + 0x5B0, RECORD)
        elif kind == 'rwgive':
            t = u(self._window() + 0x74)
            data = b'' if words == ['-'] else self._units(words)
            o.o.write(GIVEN, data + b'\0\0')
            o.put(t + 0x68, 0 if words == ['-'] else GIVEN)
            o.put(t + 0x70, len(data))
        elif kind == 'rwhide':
            tree = u(MESSAGES) + 0x38
            o.o.write(AT, struct.pack('<2I', SAFE_STRING, AT + 0x20))
            o.o.write(AT + 0x20, words[0].encode() + b'\0')
            o.put(o.call(FIND_NODE, [tree, u(tree), AT]) + 0x18, 0)
        elif kind == 'rwgone':
            o.put({'engine': ENGINE, 'save': SAVE, 'messages': MESSAGES}[words[0]], 0)
        return '-'

    def _state(self, t, all_five):
        u = self.o.u32
        out = self._text(t)
        if all_five:
            out += ''.join(';' + self._text(u(t + 0x50 + 4 * i)) for i in range(4))
        return out.encode()

    def _all(self, first, n):
        o, u = self.o, self.o.u32
        t = u(self._window() + 0x74)
        b = lambda off: o.o.read(t + off, 1)[0]
        h = lambda off: self._h(t + off)
        out = []
        for i in range(first, first + n):
            self.next = MADE   # no message's text is kept past it
            o.call(BEGIN, [t, self._from_file(i)], budget=BUDGET)
            o.o.write(t + 0x24, bytes(2))
            crc, frames, pages = zlib.crc32(self._state(t, True)), 0, 1
            while frames < FRAMES and not (b(0x28) and not h(0x36)):
                o.call(WRITE, [t], budget=BUDGET)
                frames += 1
                crc = zlib.crc32(self._state(t, False), crc)
                if b(0x2B) and not h(0x38) and not b(0x28):
                    o.call(NEXT_PAGE, [t], budget=BUDGET)
                    pages += 1
                    crc = zlib.crc32(self._state(t, False), crc)
            crc = zlib.crc32(self._state(t, True), crc)
            if frames >= FRAMES:
                raise ValueError('message %d was not written to its end' % i)
            if REPORT:
                REPORT(pages, frames)
            out.append('%x.%x.%x.%08x' % (i, pages, frames, crc))
        return ' '.join(out)

    def op(self, kind, words):
        first = self.r.first
        if kind == 'rwinit':
            self.o.call(0x005D0708, [])
            return '-'
        if kind == 'rwuse':
            self.r._in_heap(lambda: self._use(words[0]))
            return self.see()
        if kind == 'rwsee':
            return self.see()
        if kind == 'rwf':
            x = [int(v, 16) for v in words]
            return '|'.join(first._stopping(lambda i=i: self._frame(x[0], 0 if i else x[1], x[2], x[3])) for i in range(x[4] if len(x) > 4 else 1))
        if kind == 'rwput':
            return self._put(words[0], int(words[1], 16))
        if kind == 'rwfile':
            return first._stopping(lambda: self._read_file(bytes.fromhex(words[0]))) or '-'
        if kind == 'rwall':
            return first._stopping(lambda: self._all(int(words[0], 16), int(words[1], 16)))
        if kind in OPS[7:]:
            return self._set(kind, words)
        if kind == 'rwdo':
            return first._stopping(lambda: self._do(words)) + ';' + self.see()

        def message():
            w, found = self._window(), self._found(words[1:])
            t = self.o.u32(w + 0x74)
            at, to = {'n': (0x00441278, w), 'c': (0x0044121C, w), 't': (0x001788DC, t), 'i': (0x001788DC, self.o.u32(t + 0x50))}[words[0]]
            got = self.o.call(at, [to, found], budget=BUDGET)
            return '%x' % (got & 0xFF) if words[0] in 'ti' else '-'
        return first._stopping(message) + ';' + self.see()


def units(words):
    for w in words:
        if w[0].isupper():
            yield struct.pack('<H', ord(w[0])) * int(w[1:] or '1', 16)
        else:
            yield struct.pack('<H', int(w, 16))
