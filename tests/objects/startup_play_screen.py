"""The play screen (src/game/common/play_screen.h, heart_row.h; docs/game-menus.md, "The play screen"): the original's side of
tests/objects/play_screen_ops.h. 'rpl' and a verb; numbers are hex, floats their bits.

  names                the static initializers of the filling heart's animations' names (0x005B90D8) and of the words of the A button
                       (0x005EE8B4), as the 3DS runs them before main
  link l m f o e       Link's Player with that life, most life, first keys, other keys and larger gauge; none; nobody: no Player
  events [v]           the events' object made, or its flag of the gauge set to v; none
  guide s n            the interface's object, its item guide with that state and next; bare: with none; none
  room k n             the room Link is in; none
  make                 the screen's constructor (+0x16C, which it doesn't write, set to 0 after it)
  energy v [b]         Link's energy (the part at his +0x5F8: its +0x10 the float v, its +0x38 b); 600 and 0 after 'link'
  can k                what Link can do where he stands (his state machine's +0x20); 0 after 'link'
  g what [n]           on the gauge that is in (the first with none in, or the one of 'pick'): one of GAUGE
  pick i               'g' and 'gput' go to gauge i from now on (9: the one in again)
  p what [n]           one of PROMPT on the prompt
  tb n c...            slot +0x5C of the prompt's text box with n characters and a 0 after them
  gput name v, pput name v     a field of the gauge's (GFIELDS), of the prompt's (PFIELDS)
  ganim i at v, panim i at v   'anim' on the gauge's layout, on the prompt's
  event how            the events taking any (on); the gauge of 'g': its event asked for (ask), made the one that runs (run), its end noted (note)
  do name [a]          one of DO
  row name [a b c]     one of ROW, on the row of hearts
  fill name [a b c]    one of FILL, on the heart that fills
  flash i name         one of the flash's slots or its 0x004A50E8 with the screen's layout or (setnone) its own taken away before
  batch name [i]       'first', 'add' or 'clear' on the row's first batch with heart i's part (ff: none; 100: the root pane of the
                       first still heart's layout; 200: the first picture of the screen's)
  batch new n          the row's second batch made anew, with room for n
  rooms                0x0026E6DC on every part of the game's own in the screen's layout
  bare i               the same on heart i's part, said to have no children
  still i v            0x004A523C on still heart i: its root pane shown or hidden
  beat v               0x00231488 on the filling heart's beat: its speed
  quiet [g|p]          the filling heart's machine (the gauge's, the prompt's) given a logger with nothing to tell
  lose what [i]        a pointer taken away: LOSE
  put name v           a field set: FIELDS
  anim i at v          the screen's animation i: its word at that offset (14 its frame, 1c its speed, 20 its frame count) or byte (35 it plays)
  steps n              n frames: its step, then its layouts' (slots +0x0C and +0x08), each with where all stands and a checksum of
                       every pane; the interface's lists of the layouts that moved are emptied before each
  adopt i j            part j made the last child of the last pane right under heart i's part
  orphan i k           the k-th pane of heart i's part, the part itself 0, taken out of its parent
  lead i               heart i's part put in the first batch as its first, nothing else changed
  measure n            0x002325F8 on the first batch with its number of others n: how many it measured
  each v m s t u       0x00503388 on the first batch and its first's first picture, the drawer with v rectangles waiting, m matrix rows (s sent)
                       and t texture rows (u sent): the bytes of commands, the counts after; the commands
  layout               the screen's layout is what 'rldraw' draws next
  pane i k name v      a field (PANE) of the k-th pane of heart i's part, the part itself 0; colors: a picture's four corners v, v + 1, ...
  matrix i how alpha   heart i's part's slot +0x40 alone, with the parents' alpha given; how: 1 its scale adjusted, 2 the hidden computed
                       too, 4 those of alpha 0 too, 8 its parents' alpha passed down, 10 with no parent, 20 forced
  shown i r s n m      0x0067F578 on heart i's part with a ring of r bytes that starts at s and has n in it, and room for m answers
  other i k n          0x0023256C on the first batch: its other i, pane k, with n of them measured: the answer and the matrix
                       (i from 300 on, here, in 'pane' to 'shown' and in 'batch': the game's own part of that number, the last first, in the
                       screen's layout)
  see                  where all stands, and a checksum for each pane

Each answers with the calls noted, then where all stands. Every byte the original writes in the task's heap is in one of the
objects that covers, or in a layout or animation of theirs.
"""
import struct
import zlib

import arm_original
import block_compare

OPS = ('rpl',)
AT = arm_original.HEAP + 0x1F9000   # clear of the other modules' areas
LINK, PLAYER, UI, GUIDE, TRAPS, NOTER, QUIET = AT, AT + 0x100, AT + 0xC00, AT + 0x1000, AT + 0x1100, AT + 0x1200, AT + 0x1500
UI_OBJECT = 0x0070B800
LINK_PTR, UI_PTR, EVENTS_PTR, ROOM_PTR, ROOM = 0x0070FB60, 0x007142C8, 0x0070B728, 0x00709DF8, AT + 0x1300
NEW, MAKE_NODE, MAKE_EVENT, MAKE_EVENTS, SET_FLAG, FREE_SIZE = 0x0010BAB4, 0x00232540, 0x00502768, 0x004CD6EC, 0x004CDF40, 0x00580270
MAKE, SIZE, NAMES, GAUGE_FLAG = 0x00440404, 0x180, 0x005B90D8, 0xEC
WORDS = 0x005EE8B4
ENDED = TRAPS
MACHINE, ENERGY, TEXT = AT + 0xA00, AT + 0xB00, AT + 0x1800   # Link's state machine, the part with his energy, and a text of 'tb'
# 'g' and 'p': a function, a slot, or a state asked for
GAUGE = {'show': 0x0031C064, 'set': 0x0031C3A4, 'in': 'slot 14', 'frame': 'slot 28', 'to': 0x006653E8, 'told': 0x0031C6F4,
         'enter0': 0x0031C588, 'exec0': 0x0031C754, 'enter1': 0x0031C5E8, 'exec1': 0x0031C464, 'enter2': 0x0031C634, 'exec2': 0x0031C4B0,
         'enter3': 0x0031C590, 'exec3': 0x0031C0B8, 'enter4': 0x0031C740, 'exec4': 0x0031C5E4, 'exit4': 0x0031C72C, 'exec5': 0x0031C58C}
PROMPT = {'in': 'slot 14', 'frame': 'slot 28', 'aside': 0x00199500, 'back': 0x001994AC, 'word': 0x0019929C, 'to': 0x00659E20,
          'enter0': 0x00199434, 'exec0': 0x00199260, 'enter1': 0x00199438, 'exec1': 0x001993BC, 'enter2': 0x001993E4, 'exec2': 0x00199088,
          'enter3': 0x00199488, 'exec3': 0x0019940C}
GFIELDS = {'now': (0xE0, 4), 'before': (0xE4, 4), 'follows': (0xE8, 1), 'cautioning': (0xE9, 1), 'powers': (0xEA, 1), 'wait': (0xEC, 4),
           'frames': (0xF0, 4), 'state': (0x54, 1)}
PFIELDS = {'kind': (0x78, 1), 'flags': (0x79, 1), 'change': (0x5E, 2), 'state': (0x24, 1)}
GAME_PARTS, PICTURE = 0x006D77FC, 0x006F00EC   # the vtables of the game's own part and of a picture
BUDGET = 60_000_000
# What is called on the screen: a slot of its own, or a function
DO = {'back': 0x001B6C2C, 'leave': 0x0012C718, 'arrive': 0x001B6A48, 'finish': 0x001B6B38, 'hide': 'slot 34', 'in': 'slot 14', 'shown': 'slot 28',
      'setup': 0x0043F904, 'keys': 0x0043FC74, 'room': 0x0043FB44, 'place': 0x0043FC58, 'hearts': 0x00440358, 'fails': 0x0043FBE8,
      'bring': 0x0044036C, 'point': 0x004400A4, 'start': 0x00440124, 'away': 0x0044015C, 'power': 0x004401C8}
ROW = {'setall': 0x0038A674, 'follow': 0x0038A2D4, 'arrive': 0x00389F74, 'flash': 0x0038A4C8, 'goto': 0x0038A858, 'place': 0x0038A8EC, 'placeown': 'slot 40',
       'reads': 0x0055B294, 'move': 0x0038A928, 'update': 'slot 8', 'step': 'slot c', 'in': 'slot 14', 'ended': 'slot 18', 'shown': 'slot 28', 'out': 'slot 2c',
       'hide': 'slot 34', 'life': 'slot 38', 'most': 'slot 3c'}
FILL = {'reset': 0x004A4860, 'beat': 0x004A4980, 'in': 'slot 14', 'ended': 'slot 18', 'begin': 'slot 24', 'shown': 'slot 28', 'hide': 'slot 34', 'sound': 'slot 3c',
        'to': 0x0066F7C8}
FLASH = {'in': 'slot 14', 'hide': 'slot 34', 'setup': 0x004A50E8}
PANE = {'flags': 0x44, 'alpha': 0x45, 'origin': 0x47, 'tx': 0x1C, 'ty': 0x20, 'tz': 0x24, 'rx': 0x28, 'ry': 0x2C, 'rz': 0x30, 'sx': 0x34, 'sy': 0x38, 'colors': 0xA8, 'by': 0xC0, 'for': 0xC1}
WALK = AT + 0x1600
LOSE = {'hearts': 0x74, 'gauge': 0x16C, 'prompt': 0x170, 'position': 0x178}
FIELDS = {'flags': ('S', 0x177, 1), 'power': ('S', 0x17C, 1), 'other': ('S', 0x175, 1), 'first': ('S', 0x176, 1), 'state': ('S', 0xD, 1), 'next': ('S', 0xE, 1),
          'at': ('H', 0x78, 4), 'to': ('H', 0x7C, 4), 'most': ('H', 0x188, 4), 'life': ('H', 0x18C, 4), 'speed': ('H', 0x190, 4), 'hflags': ('H', 0x194, 1),
          'reads': ('H', 0x195, 1), 'moves': ('H', 0x17E, 2), 'quarters': ('F', 0x9C, 1), 'fflags': ('F', 0x9D, 1), 'bindex': ('F', 0x6A, 2), 'sstate': ('T', 0xD, 1), 'snext': ('T', 0xE, 1), 'hbits': ('H', 0x18, 4), 'fbits': ('F', 0x18, 4), 'sbits': ('T', 0x18, 4),
          'room': ('B', 8, 4), 'measured': ('B', 0x14, 4), 'kindex': ('K', 0x2A, 2), 'fspeed': ('F', 0x98, 4), 'fstate': ('F', 0xD, 1),
          'fnext': ('F', 0xE, 1), 'machine': ('F', 0x3C, 1), 'follows': ('G', 0xE8, 1), 'hstate': ('H', 0xD, 1), 'hnext': ('H', 0xE, 1)}


class PlayScreenOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.screen, self.log, self.hooked, self.picked = 0, '', False, 9

    def _b(self, a):
        return self.o.o.read(a, 1)[0]

    def _byte(self, a, v):
        self.o.o.write(a, bytes([v & 0xFF]))

    def note(self, at, *args):
        self.log += ';%x' % at + ''.join(',%x' % (int(a) & 0xFFFFFFFF) for a in args)

    def _which(self, g):
        u = self.o.u32
        return next((i for i in range(2) if self.screen and g and u(self.screen + 0x164 + 4 * i) == g), 9)

    def _gauge(self):
        u, s = self.o.u32, self.screen
        if self.picked != 9:
            return u(s + 0x164 + 4 * self.picked)
        return u(s + 0x16C) or u(s + 0x164)

    def _noted(self, uc, pc, size, user):
        from unicorn import arm_const as A
        self.note(1)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _hook(self):
        """What the events call as one ends notes itself."""
        from unicorn import UC_HOOK_CODE
        o = self.o
        if self.hooked:
            return
        self.hooked = True
        o.put(ENDED, 0xE12FFF1E)
        o.until.add(ENDED)
        o.put(NOTER, NOTER + 8), o.put(NOTER + 8, ENDED)
        o.uc.hook_add(UC_HOOK_CODE, self._noted, None, ENDED, ENDED)

    # --- where all stands ---
    def _node(self, n):
        return ',%x.%x.%x.%x' % (self._b(n + 0xC), self._b(n + 0xD), self._b(n + 0xE), self.o.u32(n + 0x18))

    def _play(self, p, holder):
        w = [self.o.u32(p + 4 * i) for i in range(3)]
        return ',%x.%x.%x.%x' % (w[0] & 0xFFFF, w[0] >> 16, w[1], w[2] == holder if w[2] else 2)

    def _anims(self, h, covered):
        o = self.o
        if not h:
            return ',-'
        n, at = o.u32(h + 8), o.u32(h + 0xC)
        data = o.o.read(at, 0x38 * n)
        covered += [(h, h + 0x74), (at, at + 0x38 * n)]
        out = '%x' % self._b(h + 0x70)
        for i in range(n):
            t, frame, was, speed, end, turns = struct.unpack_from('<I5I', data, 0x38 * i + 0x10)
            out += ',%x,%x,%x,%x,%x,%x,%x,%x' % (frame, was, speed, end, turns, data[0x38 * i + 0x28], data[0x38 * i + 0x34], data[0x38 * i + 0x35])
            out += ',%x' % struct.unpack_from('<I', data, 0x38 * i + 0x30)
            if t:
                covered.append((t, t + 0x24))
                out += ',%x,%x' % (o.u32(t + 0x10), self._b(t + 0x14))
        return ',%x' % zlib.crc32(out.encode())

    def _batch(self, b, parts, covered):
        o, u = self.o, self.o.u32
        if not b:
            return ';-'
        covered += [(b, b + 0x1C), (u(b + 0xC), u(b + 0xC) + 4 * u(b + 8))]
        n = u(b + 4)
        index = lambda p: parts.index(p) if p in parts else 0xFF
        return ';%x,%x,%x,%x' % (index(u(b)) if u(b) else 0xFE, n, u(b + 0x10), u(b + 0x14)) + ''.join('.%x' % index(u(u(b + 0xC) + 4 * i)) for i in range(n))

    def state(self, whole=False):
        o, u, s, covered = self.o, self.o.u32, self.screen, []
        if not s:
            return ';none', covered
        covered.append((s, s + SIZE))
        main = u(s + 0x1C)
        out = ';s' + self._node(s) + ''.join(self._play(s + at, main) for at in (0x20, 0x2C, 0x110, 0x11C, 0x128, 0x134, 0x140, 0x14C))
        out += ',%x,%x' % (u(s + 0x50), u(s + 0x158)) + ''.join(',%x' % self._b(s + a) for a in range(0x174, 0x178)) + ',%x' % self._b(s + 0x17C)
        g = u(s + 0x16C)
        out += ',%x' % (self._which(g) if g else 0xF) + self._anims(main, covered)
        panes = self.r._panes(u(main))
        order = {p: i for i, p in enumerate(panes)}
        out += ',%x' % order.get(u(s + 0x178), 0xFFFF)
        for i in range(2):
            g = u(s + 0x164 + 4 * i) if i < u(s + 0x158) else 0
            if g:
                out += self._gaugeState(g, covered)
        p = u(s + 0x170)
        if p:
            out += self._promptState(p, covered)
        for i in range(5):
            k = u(s + 0xFC + 4 * i)
            if k:
                covered.append((k, k + 0x44))
                h = u(k + 0x1C)
                out += ';k' + self._node(k) + self._play(k + 0x28, h) + self._play(k + 0x34, h)
                out += ',%x,%x,%x' % (self._b(k + 0x40), order.get(u(k + 0x20), 0xFFFF), order.get(u(k + 0x24), 0xFFFF)) + self._anims(h, covered)
        for i in range(3):
            e = s + 0x78 + 0x2C * i
            out += ';e' + self._node(e) + self._play(e + 0x20, u(e + 0x1C)) + self._anims(u(e + 0x28), covered)
        h = u(s + 0x74)
        if h:
            covered.append((h, h + 0x198))
            f, stills = u(h + 0x74), [u(h + 0x28 + 4 * i) for i in range(u(h + 0x1C))]
            out += ';h' + self._node(h) + self._play(h + 0x17C, main) + ''.join(',%x' % u(h + a) for a in (0x1C, 0x78, 0x7C, 0x188, 0x18C, 0x190))
            out += ',%x,%x,%x' % (self._b(h + 0x194), self._b(h + 0x195), u(h + 0x88) == s + 0x78) + ',%x' % zlib.crc32(o.o.read(h + 0x8C, 0xF0))
            parts = [u(k + 0x20) for k in stills]
            for k in stills:
                covered.append((k, k + 0x34))
                out += ';%x' % self._b(k + 0x30) + self._node(k) + self._play(k + 0x24, u(k + 0x1C)) + self._anims(u(k + 0x1C), covered)
                part = u(k + 0x20)
                covered += [(part + 0xB0, part + 0xC2), (u(part + 0xBC), u(part + 0xBC) + u(part + 0xB8))]
                out += ',%x,%x,%x,%x,%x' % (order[part], (u(h + 0x80), u(h + 0x84)).index(u(part + 0xB0)) if u(part + 0xB0) else 2, u(part + 0xB8),
                                            self._b(part + 0xC0), self._b(part + 0xC1))
            covered.append((f, f + 0xA0))
            fh = u(f + 0x1C)
            out += ';f' + self._node(f) + ''.join(self._play(f + at, fh) for at in (0x20, 0x2C, 0x5C, 0x68, 0x74, 0x80, 0x8C))
            out += ',%x,%x,%x' % (u(f + 0x98), self._b(f + 0x9C), self._b(f + 0x9D)) + ',%x,%x,%x' % (u(f + 0x38), self._b(f + 0x3C), self._b(f + 0x3D)) + self._anims(fh, covered)
            out += self._batch(u(h + 0x80), parts, covered) + self._batch(u(h + 0x84), parts, covered)
        own = [p for p in panes if u(p) == GAME_PARTS]
        batches = [0] + ([u(h + 0x80), u(h + 0x84)] if h else [])
        text = ''
        for p in own:
            covered += [(p + 0xB0, p + 0xC2), (u(p + 0xBC), u(p + 0xBC) + u(p + 0xB8))]
            b = u(p + 0xB0)
            text += '%x,%x,%x,%x;' % (batches.index(b) if b in batches else 9, u(p + 0xB8), self._b(p + 0xC0), self._b(p + 0xC1))
        out += ';%x,%x' % (len(own), zlib.crc32(text.encode()))
        log = self.r.anim._layout(u(main), covered).split(';')
        covered += [(p, p + 0xB0) for p in panes]
        out += ';' + ''.join('%x.' % (zlib.crc32(t.encode()) & 0xFFFF) for t in log) if whole else ';%x' % zlib.crc32(';'.join(log).encode())
        for at in self._lists():
            out += ',%x' % u(at) + ''.join('.%x' % (u(at + 0xC + 4 * i) == main) for i in range(min(u(at), 4)))
            covered.append((at, at + 0x28C))
        ring = u(u(0x00711F50) + 0x40) if u(0x00711F50) else 0
        if ring:
            out += ';r' + ''.join(',%x' % u(ring + 0x68 + 4 * i) for i in range(4))
            covered.append((ring, ring + 0x88))
        return out, covered

    def _layout(self, h, covered):
        u = self.o.u32
        if not h or not u(u(h) + 0x10):
            return ''
        covered += [(p, p + 0xB0) for p in self.r._panes(u(h))]
        return ',%x' % zlib.crc32(self.r.anim._layout(u(h), covered).encode())

    def _machine(self, m, covered):
        u = self.o.u32
        states = self._b(m + 6)
        for at, n in ((u(m + 0x18), 16 * states), (u(m + 0x20), 8 * states), (u(m + 0xC), 0x24 * u(m + 8))):
            covered.append((at, at + n))
        return ',%x,%x,%x' % (u(m), self._b(m + 4), self._b(m + 5))

    def _gaugeState(self, g, covered):
        o, u = self.o, self.o.u32
        covered.append((g, g + 0x130))
        h = u(g + 0x1C)
        out = ';g' + self._node(g) + ''.join(self._play(g + at, h) for at in range(0x74, 0xE0, 0xC))
        out += ',%x,%x,%x,%x,%x,%x,%x' % (u(g + 0xE0), u(g + 0xE4), self._b(g + 0xE8), self._b(g + 0xE9), self._b(g + 0xEA), u(g + 0xEC), u(g + 0xF0))
        out += self._machine(g + 0x50, covered) + ',%x' % self._b(g + 0xF4 + 0x38)
        out += ',%x' % (u(g + 0x10) == self.screen) + self._anims(h, covered) + self._layout(h, covered)
        events = u(EVENTS_PTR)
        if events:
            out += ',%x,%x,%x' % (u(events + 0x44) == g + 0x20, any(u(g + 0x20 + a) for a in (0x20, 0x24, 0x28, 0x2C)), u(events + 0x40))
            covered.append((events, events + 0xCC))
        return out

    def _promptState(self, p, covered):
        o, u = self.o, self.o.u32
        covered.append((p, p + 0x7C))
        h = u(p + 0x1C)
        out = ';p' + self._node(p) + ',%x,%x' % (self._b(p + 0x78), self._b(p + 0x79)) + self._machine(p + 0x20, covered)
        out += ''.join(self._play(p + at, h) for at in range(0x44, 0x74, 0xC)) + self._anims(h, covered) + self._layout(h, covered)
        t = u(p + 0x74)
        if not t:
            return out + ',-'
        covered.append((t, t + 0x14C))
        if u(t + 0xF8):   # its material, which the prompt's animations move
            out += ',%x' % zlib.crc32(self.r.anim._materials(u(t + 0xF8), covered).encode())
        room, length, text = o.o.read(t + 0xCC, 2), o.o.read(t + 0xCE, 2), u(t + 0xA4)
        room, length = struct.unpack('<H', room)[0], struct.unpack('<H', length)[0]
        if text:
            covered.append((text, text + 2 * room))
        out += ',%x,%x,%x' % (room, length, self._b(t + 0xF4)) + ',%x.%x' % (u(t + 0xB8), u(t + 0xBC))
        out += ',' + (o.o.read(text, 2 * min(length + 1, room)).hex() if text else '-')
        buffer = u(t + 0xFC)
        if buffer:
            covered.append((buffer, buffer + 8))
            out += ',%x' % self._b(buffer + 6)
        return out

    # --- the work ---
    def call(self, at, args, floats=()):
        if isinstance(at, str):
            at = self.o.u32(self.o.u32(args[0]) + int(at.split()[1], 16))
        return self.o.call(at, args, floats=floats, budget=BUDGET)

    def _lists(self):
        """The interface's two lists of the layouts that moved, which a frame's drawing leaves empty."""
        return [self.o.u32(UI_OBJECT) + 0xF1C + 0x28C * i for i in range(2)]

    def _steps(self, n):
        for i in range(n):
            for at in self._lists():
                self.o.put(at, 0)
            self.call('slot c', [self.screen])
            self.call('slot 8', [self.screen])
            if i < n - 1:
                self.log += self.state()[0]

    def _make(self, w):
        at = self.o.call(NEW, [SIZE])
        self.making = at
        self.call(MAKE, [at])
        self.screen = at
        self.o.put(at + 0x16C, 0)

    def _part(self, i):
        """Heart i's part; from 0x300 on the screen's own parts, the tree's last first."""
        u = self.o.u32
        if i >= 0x300:
            return [p for p in self.r._panes(u(u(self.screen + 0x1C))) if u(p) == GAME_PARTS][i - 0x300]
        return u(u(u(self.screen + 0x74) + 0x28 + 4 * i) + 0x20)

    def _inPart(self, i):
        """That part and the panes under it, the last of a pane's children first."""
        u, part = self.o.u32, self._part(i)
        panes, out = self.r._panes(u(u(self.screen + 0x1C))), []
        for p in panes[panes.index(part):]:
            up = p
            while up and up != part:
                up = u(up + 0xC)
            if not up:
                break
            out.append(p)
        return out

    def _text(self, s):
        at = AT + 0x1400
        self.o.o.write(at, struct.pack('<2I', 0x006F5988, at + 8) + s.encode() + b'\0')
        return at

    def op(self, w):
        o, u, verb = self.o, self.o.u32, w[0]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        s = self.screen
        h = u(s + 0x74) if s else 0
        f = u(h + 0x74) if h else 0
        self.log, got = '', 0
        signed = lambda v: v & 0xFFFFFFFF
        run = lambda c: self.r.first._stopping(lambda: self.r._in_heap(c)[0])

        def answer(v, whole=False):
            text, covered = self.state(whole)
            if verb != 'make' and 'setup' not in w[:3]:   # what makes a layout and an animation is startup_layout_build's and startup_layout_anim's
                self._stray(verb, covered)
            heap = '%x' % o.call(FREE_SIZE, [self.r.heap])
            return '%x' % (v or 0) + self.log + text + ';' + heap

        if verb == 'names':
            self._hook()
            o.call(NAMES, [])
            o.call(WORDS, [])
            return '-'
        if verb == 'link':
            o.o.write(LINK, bytes(0xC00))
            if w[1] == 'none':
                o.put(LINK_PTR, 0)
                return '-'
            o.put(LINK_PTR, LINK)
            if w[1] != 'nobody':
                o.put(LINK + 0x10, PLAYER)
                o.o.write(PLAYER + 0x598, bytes([x(1), x(2)]))
                o.o.write(PLAYER + 0x430, bytes([x(4), x(3)]))
                o.put(PLAYER + 0x434 + 4 * 0x26, x(5))
                o.o.write(MACHINE, bytes(0x100)), o.o.write(ENERGY, bytes(0x3C))
                o.put(LINK + 0x14, MACHINE)
                o.put(PLAYER + 0x5F8, ENERGY)
                o.put(ENERGY + 0x10, 0x44160000)
            return '-'
        if verb == 'events':
            if len(w) < 2:
                self.r._in_heap(lambda: o.call(MAKE_EVENTS, [0]))
            elif w[1] == 'none':
                o.put(EVENTS_PTR, 0)
            else:
                o.call(SET_FLAG, [u(EVENTS_PTR), GAUGE_FLAG, x(1)])
            return '-'
        if verb == 'guide':
            o.o.write(UI, bytes(0x400)), o.o.write(GUIDE, bytes(0x20))
            o.put(UI_PTR, 0 if w[1] == 'none' else UI)
            if w[1] not in ('none', 'bare'):
                self._byte(GUIDE + 0xD, x(1)), self._byte(GUIDE + 0xE, x(2))
                o.put(UI + 0xF8, GUIDE)
            return '-'
        if verb == 'room':
            o.o.write(ROOM, bytes(0x80))
            o.put(ROOM_PTR, 0 if w[1] == 'none' else ROOM)
            if w[1] != 'none':
                self._byte(ROOM + 0x18, x(1)), o.put(ROOM + 0x1C, x(2))
            return '-'
        if verb == 'energy':
            o.put(ENERGY + 0x10, x(1)), self._byte(ENERGY + 0x38, x(2))
            return '-'
        if verb == 'can':
            self._byte(MACHINE + 0x20, x(1))
            return '-'
        if verb == 'pick':
            self.picked = x(1)
            return '-'
        if verb in ('gput', 'pput'):
            off, size = (GFIELDS if verb == 'gput' else PFIELDS)[w[1]]
            o.o.write((self._gauge() if verb == 'gput' else u(s + 0x170)) + off, (x(2) & (1 << 8 * size) - 1).to_bytes(size, 'little'))
            return '-'
        if verb in ('ganim', 'panim'):
            h = u((self._gauge() if verb == 'ganim' else u(s + 0x170)) + 0x1C)
            at = u(h + 0xC) + 0x38 * x(1) + x(2)
            o.o.write(at, x(3).to_bytes(4, 'little')[:1 if x(2) == 0x35 else 4])
            return '-'
        if verb in ('g', 'p'):
            node = self._gauge() if verb == 'g' else u(s + 0x170)
            name = w[1]
            at = (GAUGE if verb == 'g' else PROMPT)[name]
            args = [node + (0x50 if verb == 'g' else 0x20) if name == 'to' else node]
            if name in ('to', 'show', 'exit4'):
                args.append(x(2))
            run(lambda: self.call(at, args))
            return answer(0)
        if verb == 'tb':
            t, n = u(u(s + 0x170) + 0x74), x(1)
            o.o.write(TEXT, struct.pack('<%dH' % (len(w) - 2), *(x(i) for i in range(2, len(w)))) + bytes(2))
            run(lambda: self.call('slot 5c', [t, TEXT, 0]))
            return answer(0)
        if verb == 'put':
            kind, off, size = FIELDS[w[1]]
            o.o.write({'S': s, 'H': h, 'F': f, 'G': u(s + 0x16C), 'T': u(h + 0x28), 'B': u(h + 0x80), 'K': u(s + 0xFC)}[kind] + off, (x(2) & (1 << 8 * size) - 1).to_bytes(size, 'little'))
            return '-'
        if verb == 'anim':
            at = u(u(s + 0x1C) + 0xC) + 0x38 * x(1) + x(2)
            o.o.write(at, x(3).to_bytes(4, 'little')[:1 if x(2) == 0x35 else 4])
            return '-'
        if verb == 'lose':
            if w[1] in LOSE:
                o.put(s + LOSE[w[1]], 0)
            elif w[1] == 'flashes':
                o.put(h + 0x88, 0)
            elif w[1] == 'sound':
                o.put(0x00711F50, 0)
            elif w[1] == 'ring':
                o.put(u(0x00711F50) + 0x40, 0)
            elif w[1] == 'stills':
                o.put(h + 0x1C, 0)
            elif w[1] == 'gauges':
                o.put(s + 0x158, 0)
            elif w[1] == 'beat':
                o.put(f + 0x70, 0)
            elif w[1] == 'batch':
                o.put(h + 0x80 + 4 * x(2), 0)
            elif w[1] == 'away':
                o.put(u(h + 0x80) + 0x18, 0)
            elif w[1] == 'first':
                o.put(u(h + 0x80), 0)
            elif w[1] == 'bytes':
                part = u(u(h + 0x28 + 4 * x(2)) + 0x20)
                o.put(part + 0xB8, 0), o.put(part + 0xBC, 0)
            elif w[1] == 'under':
                o.put(h + 0x10, 0)
            elif w[1] == 'moves':
                o.put(h + 0x184, 0)
            elif w[1] == 'flash':
                o.put(s + 0x78 + 0x2C * x(2) + 0x1C, 0)
            elif w[1] in ('tauto', 'ttext', 'tfont', 'troom'):   # the prompt's text box: not scaled, or without one of these
                off, size = {'tauto': (0x148, 1), 'ttext': (0xA4, 4), 'tfont': (0xB4, 4), 'troom': (0xCC, 2)}[w[1]]
                o.o.write(u(u(s + 0x170) + 0x74) + off, bytes(size))
            elif w[1] == 'text':
                o.put(u(s + 0x170) + 0x74, 0)
            elif w[1] == 'machine':
                o.put(LINK + 0x14, 0)
            elif w[1] == 'part':
                o.put(PLAYER + 0x5F8, 0)
            elif w[1] == 'gholder':
                o.put(self._gauge() + 0x1C, 0)
            elif w[1] == 'groot':
                o.put(u(u(self._gauge() + 0x1C)) + 0x10, 0)
            elif w[1] == 'gbar':
                o.put(u(u(self._gauge() + 0x1C) + 0xC) + 0x38 + 0x10, 0)
            elif w[1] == 'root':
                node = f if w[2] == 'fill' else u(h + 0x28 + 4 * x(3)) if w[2] == 'still' else s + 0x78 + 0x2C * x(2)
                lay = u(u(node + 0x1C))
                o.put(lay + 0x10, 0)
            elif w[1] == 'holder':
                o.put(u(h + 0x28 + 4 * x(2)) + 0x1C, 0)
            else:
                raise ValueError(w)
            return '-'
        if verb == 'event':
            g, events = self._gauge(), u(EVENTS_PTR)
            if w[1] == 'on':   # the engine takes events
                self._byte(events + 0x10, 1)
                return '-'
            if w[1] == 'ask':
                self._byte(events + 0x10, 1)
                return '%x' % (run(lambda: o.call(0x004CDDEC, [events, g + 0x20])) & 0xFF)
            if w[1] == 'run':
                o.put(events + 0x44, g + 0x20)
            elif w[1] == 'note':
                o.put(g + 0x20 + 0x18, NOTER)
            elif w[1] == 'endnone':
                return '%x' % (run(lambda: o.call(0x004CD6A4, [events, 0])) & 0xFF)
            return '-'
        if verb == 'make':
            run(lambda: self._make(w))
            return answer(0, True)
        if verb == 'see':
            return answer(0, True)
        if verb == 'steps':
            run(lambda: self._steps(x(1)))
            return answer(0)
        if verb == 'do':
            if w[1] in ('asked', 'unasked'):   # 'fails', by the interface's object, with its screen and without
                o.put(UI + 0xE4, s if w[1] == 'asked' else 0)
                run(lambda: self.call(0x00519D38, [UI]))
                o.put(UI + 0xE4, 0)
                return answer(0)
            got = run(lambda: self.call(DO[w[1]], [s]))
            return answer(got & 0xFF if w[1] in ('arrive', 'finish') else 0)
        if verb == 'row':
            what, args = w[1], [h, signed(x(2))]
            if what == 'move':
                args = [h, u(s + 0x1C) if x(2) else 0, x(3)]
            got = run(lambda: self.call(ROW[what], args))
            return answer(got & 0xFFFFFFFF if what in ('life', 'most') else got & 0xFF if what in ('ended', 'reads') else 0)
        if verb == 'fill':
            what, floats, args = w[1], (), [f] + [x(i) for i in range(2, len(w))]
            if what == 'beat':
                args, floats = args[:2], (x(3),)
            elif what == 'to':
                args[0] = f + 0x38
            got = run(lambda: self.call(FILL[what], args, floats))
            return answer(got & 0xFF if what == 'ended' else 0)
        if verb == 'flash':
            e = s + 0x78 + 0x2C * x(1)
            args = [e, u(s + 0x1C), self._text(w[3])] if w[2] == 'setup' else [e]
            run(lambda: self.call(FLASH[w[2]], args))
            return answer(0)
        if verb == 'batch' and w[1] == 'new':
            def new():
                at = o.call(NEW, [0x1C])
                self.call(0x00232818, [at, signed(x(2))])
                o.put(h + 0x84, at)
            run(new)
            return answer(0)
        if verb == 'rooms':
            own = [p for p in self.r._panes(u(u(s + 0x1C))) if u(p) == GAME_PARTS]
            run(lambda: [self.call(0x0026E6DC, [p]) for p in own])
            return answer(0)
        if verb == 'bare':
            part = u(u(h + 0x28 + 4 * x(1)) + 0x20)
            o.put(part + 0x10, 0)
            run(lambda: self.call(0x0026E6DC, [part]))
            return answer(0)
        if verb == 'batch':
            b, i = u(h + 0x80), x(2)
            root = u(u(u(u(h + 0x28) + 0x1C)) + 0x10)
            part = 0 if i == 0xFF else root if i == 0x100 else next(p for p in self.r._panes(u(u(s + 0x1C))) if u(p) == PICTURE) if i == 0x200 else self._part(i)
            at = {'first': 0x002327BC, 'add': 0x002326C0, 'clear': 0x00232750}[w[1]]
            run(lambda: self.call(at, [b, part][:1 if w[1] == 'clear' else 2]))
            return answer(0)
        if verb == 'layout':
            self.r.built_layout = u(u(s + 0x1C))
            return '-'
        if verb == 'adopt':
            to, p = self._inPart(x(1))[1], self._part(x(2))
            o.call(0x003FF904, [u(p + 0xC), p])
            o.call(0x003FF898, [to, p])
            return '-'
        if verb == 'orphan':
            p = self._inPart(x(1))[x(2)]
            o.call(0x003FF904, [u(p + 0xC), p])
            return '-'
        if verb == 'lead':
            o.put(u(h + 0x80), self._part(x(1)))
            return '-'
        if verb == 'measure':
            b = u(h + 0x80)
            kept = u(b + 4)
            o.put(b + 4, x(1))
            run(lambda: self.call(0x002325F8, [b]))
            o.put(b + 4, kept)
            return '%x' % u(b + 0x10)
        if verb == 'each':
            b, d, info = u(h + 0x80), u(UI_OBJECT) + 0x20, u(UI_OBJECT) + 0x6B4
            panes = self.r._panes(u(u(s + 0x1C)))
            picture = next(p for p in panes[panes.index(u(b)):] if u(p) == PICTURE)

            def each():
                buf = o.call(0x0010BA78, [0x4000])
                o.o.write(buf, bytes(0x4000))
                o.o.write(d + 0x30, bytes(x(i) for i in range(1, 6)))
                return (o.call(0x00503388, [d, buf, picture, b, 0, info]) - buf) & 0xFFFFFFFF
            got, made = self.r._in_heap(each)
            o.bl = block_compare.blocks_line(o.o, self.r.watch, made)
            return '%x' % got + ''.join(',%x' % n for n in o.o.read(d + 0x30, 5))
        if verb == 'pane':
            p = self._inPart(x(1))[x(2)]
            for i in range(4 if w[3] == 'colors' else 1):
                value = (x(4) + i & 0xFFFFFFFF).to_bytes(4, 'little')
                o.o.write(p + PANE[w[3]] + 4 * i, value[:1 if PANE[w[3]] in (0x44, 0x45, 0x47, 0xC0, 0xC1) else 4])
            return '-'
        if verb == 'matrix':
            panes, how, info = self._inPart(x(1)), x(2), u(UI_OBJECT) + 0x6B4
            part = panes[0]
            parent = u(part + 0xC)
            o.call(0x0040001C, [WALK, info])
            o.put(WALK + 0x10, x(3))
            o.o.write(WALK + 8, struct.pack('<2f', 1.5, 0.75))
            o.o.write(WALK + 0x14, bytes([how & 1, how >> 1 & 1, how >> 2 & 1, how >> 3 & 1]))
            if how & 0x10:
                o.put(part + 0xC, 0)
            run(lambda: self.call('slot 40', [part, WALK, how >> 5 & 1]))
            o.put(part + 0xC, parent)
            out = ''.join(';%x,%x' % (self._b(p + 0x44), self._b(p + 0x46)) + ''.join(',%x' % u(p + 0x48 + 4 * i) for i in range(12)) for p in panes)
            return out + ';%x:' % u(part + 0xB4) + o.o.read(u(part + 0xBC), u(part + 0xB4)).hex()
        if verb == 'shown':
            ring, out = WALK + 0x10, WALK + 0x80
            o.o.write(WALK, struct.pack('<IIII', ring, *(x(i) for i in range(2, 5))) + bytes(5 + i for i in range(0x40)) + struct.pack('<2I', out, 0xFFFFFFFF))
            o.o.write(out, struct.pack('<3I', 0, x(5), out + 0x10) + bytes(0x44))
            run(lambda: self.call(0x0067F578, [WALK, self._inPart(x(1))[0]]))
            return '%x,%x,%x;' % (u(WALK + 8), u(WALK + 0xC), u(out)) + o.o.read(ring, 0x40).hex() + ';' + o.o.read(out + 0x10, 0x40).hex()
        if verb == 'other':
            b = u(h + 0x80)
            o.o.write(WALK, struct.pack('<12f', *(i + 0.5 for i in range(12))))
            kept = u(b + 0x10)
            o.put(b + 0x10, x(3))
            got = run(lambda: self.call(0x0023256C, [b, WALK, x(1), x(2)]))
            o.put(b + 0x10, kept)
            return '%x' % (got & 0xFF) + ''.join(',%x' % u(WALK + 4 * i) for i in range(12))
        if verb == 'still':
            run(lambda: self.call(0x004A523C, [u(h + 0x28 + 4 * x(1)), x(2)]))
            return answer(0)
        if verb == 'beat':
            run(lambda: self.call(0x00231488, [f + 0x68], (x(1),)))
            return answer(0)
        if verb == 'quiet':   # 0x00352210 returns at once
            o.o.write(QUIET, bytes(0x40))
            o.put({'g': self._gauge() + 0x60, 'p': u(s + 0x170) + 0x30}[w[1]] if len(w) > 1 else f + 0x48, QUIET)
            return '-'
        raise ValueError(verb)

    def _stray(self, verb, covered):
        o, r = self.o, self.r
        stray = [i for i in r.watch.written if not any(a <= i < b for a, b in covered)]
        used = block_compare.used_blocks(o.u32, r.heap) if stray else []
        for i in stray:
            for a, n in used:
                if a <= i < a + n:
                    raise AssertionError('pl %s: the original wrote %08x (+%x of a block of %x, first word %08x), which the state does '
                                         'not cover' % (verb, i, i - a, n, o.u32(a)))
