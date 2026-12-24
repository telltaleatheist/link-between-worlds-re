"""The owner of the game's windows and its lasting windows (src/game/common/play_ui.h; docs/game-menus.md, "The owner of the
windows"): the original's side of tests/objects/play_ui_ops.h. 'rown' and a verb; numbers are hex.

  names            the static initializers of the names, run
  make             the owner made (0x0051AA64) in the current heap: every field of it, and no other byte of it written
  again            asked for once more: the one there is stays
  m25 v            the engine's +0x25
  c5 v             the byte +0xC5 the answered Game over is made with
  rows n           the parts the answered 0x004B92E4 puts in the rupee count's list at rest
  windows          0x005191F4: the answered makers and their arguments with the heap's room at each, then everything made
  text             0x0044F34C alone in the current heap (the windows' own is answered), put at the owner's +0x110
  count            0x001E38D4 alone in the current heap, put at the owner's +0x130
  see              the owner and everything made
  step, hides      0x0051C3C8; 0x0058DDB0 and its answer
  node w s n [b]   the window w's state and next (b: the state before): play, dim, dimb, text, slot1, slot2, duel
  win1 none|v      the first slot's window: none, or one with v at +0x88; win2 none|v and duel none|there the same
  set name v       FIELDS
  race k a b       the race object's +0x70, +0x2E2 and +0x2E3; race none
  room k           the room's kind; room none
  lose what        a pointer of the owner's taken away: LOSE
  word i           0x0044F2BC
  shown            the common text's slot +0x28
  dim w how v      the dimming screen w (dim, dimb): in, out or hide, its +0x71 set to v before
  kind             0x001E3294
  rstep            0x001E3704 alone
  row i s n w      part i's state, next and what slot +0x44 answers
  list l i...      the rupee count's list l (idle, showing) made these parts (ff: none)
  rflags v         the rupee count's +0x74
  rstate v         the rupee count's machine put in that state, without its entry
"""
import struct

import arm_original

OPS = ('rown',)
AT = arm_original.HEAP + 0x1FD000   # clear of the other modules' areas
RACE, ROOM, ROWS, VTABLE, TRAPS, WIN1, WIN2, DUELWIN, WINVT = AT, AT + 0x400, AT + 0x500, AT + 0x700, AT + 0x800, AT + 0x900, AT + 0xA00, AT + 0xB00, AT + 0xC00
OWNER_PTR, DISPOSER_PTR, RACE_PTR, ROOM_PTR, ENGINE_PTR, UI_PTR, MENUS_PTR, HEAPMGR = 0x007142C8, 0x007142CC, 0x0070D858, 0x00709DF8, 0x00712468, 0x0070B800, 0x0070B850, 0x00715210
BASE_PAGE, PAUSE, OVER, WIPE, ROW_MAKER, NODE = 0x0043E278, 0x00442EAC, 0x0046C0FC, 0x00462CB0, 0x004B92E4, 0x004B9A10
COMMON_TEXT, ALLOC = 0x0044F34C, 0x0010BAB4
FREE_SIZE = 0x00580270
SIZE = 0x344
# (offset, size) of every field of the owner its two constructors write, the vtables and the disposer apart
FIELDS_WRITTEN = [(0x18, 4), (0x1C, 4), (0x20, 4), (0x24, 2), (0x26, 2), (0x28, 2), (0x2A, 2), (0x2C, 2), (0x30, 4), (0x34, 4), (0x38, 4), (0x3C, 4), (0x40, 4), (0x44, 4),
                  (0x4C, 4), (0x50, 4), (0x54, 4), (0x58, 2), (0x5C, 4), (0x60, 4), (0x68, 4), (0x6C, 4), (0x70, 4), (0x74, 2), (0x78, 4), (0x7C, 4), (0x80, 4), (0x84, 4),
                  (0x88, 4), (0x8C, 4), (0xA0, 4), (0xB0, 4)] + [(a, 4) for a in range(0xD4, 0x134, 4)] + [
                  (0x134, 1), (0x136, 0x200), (0x338, 4), (0x33C, 1), (0x33D, 1), (0x33E, 2), (0x340, 1)]
CONSTANT = [(0x00, 0x006EF588), (0x14, 0x006E3268), (0x48, 0x006DAB00), (0x64, 0x006DAB00)]
# The made windows: the owner's field
WINDOWS = {'page': 0x80, 'dim': 0x84, 'dimb': 0x88, 'play': 0xE4, 'pause': 0xEC, 'over': 0xF0, 'wipe': 0xF4, 'text': 0x110}
NODES = ('page', 'dim', 'dimb', 'play', 'pause', 'over', 'wipe', 'count', 'text')   # a list's members by these
SET = {'m114': (0x114, 4), 'm118': (0x118, 4), 'm33e': (0x33E, 2)}
LOSE = {'play': 0xE4, 'dim': 0x84, 'over': 0xF0, 'duel': 0x12C, 'count': 0x130, 'text': 0x110, 'page': 0x80, 'slot1': 0x20, 'slot2': 0x54}
BUDGET = 80_000_000


class PlayUiOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.log, self.hooked, self.c5, self.rows, self.made, self.text = '', False, 0, 0, False, False

    def _b(self, a):
        return self.o.o.read(a, 1)[0]

    def _byte(self, a, v):
        self.o.o.write(a, bytes([v & 0xFF]))

    def _room(self):
        return self.o.call(FREE_SIZE, [self.r.heap])

    def _hook(self):
        from unicorn import UC_HOOK_CODE, arm_const as A
        o = self.o
        if self.hooked:
            return
        self.hooked = True

        def back(uc, value=None):
            if value is not None:
                uc.reg_write(A.UC_ARM_REG_R0, value)
            uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

        def note(uc, at, *args):
            self.log += ';%x' % at + ''.join(',%x' % (a & 0xFFFFFFFF) for a in args)

        def maker(uc, pc, size, user):   # the node's own constructor run in its place
            block = uc.reg_read(A.UC_ARM_REG_R0)
            owner = o.u32(OWNER_PTR)
            note(uc, pc, uc.reg_read(A.UC_ARM_REG_R1) - owner if pc == BASE_PAGE else 0)
            if pc == OVER:
                self._byte(block + 0xC5, self.c5)
            uc.reg_write(A.UC_ARM_REG_R1, 0)
            uc.reg_write(A.UC_ARM_REG_PC, NODE)

        def words(uc, pc, size, user):   # answered while the windows are made; 'text' makes the real one
            if self.text:
                return
            note(uc, pc, 0)
            uc.reg_write(A.UC_ARM_REG_R1, 0)
            uc.reg_write(A.UC_ARM_REG_PC, NODE)

        def rows(uc, pc, size, user):
            count = uc.reg_read(A.UC_ARM_REG_R0)
            if not count:   # no room for the rupee count: its own code runs, and faults
                return
            note(uc, ROW_MAKER, 0)
            for i in range(self.rows):
                o.put(o.u32(count + 0x3C) + 4 * i, ROWS + 0x40 * i)
            o.put(count + 0x34, self.rows)
            back(uc)

        def trap(uc, pc, size, user):
            row = (uc.reg_read(A.UC_ARM_REG_R0) - ROWS) // 0x40
            which = (pc - TRAPS) // 4
            note(uc, 0x40 + 4 * which, row)
            back(uc, self._b(ROWS + 0x40 * row + 0x30) if which else None)

        for at in (BASE_PAGE, PAUSE, OVER, WIPE):
            o.uc.hook_add(UC_HOOK_CODE, maker, None, at, at)
        o.uc.hook_add(UC_HOOK_CODE, words, None, COMMON_TEXT, COMMON_TEXT)
        o.uc.hook_add(UC_HOOK_CODE, rows, None, ROW_MAKER, ROW_MAKER)
        o.put(TRAPS, 0xE12FFF1E), o.put(TRAPS + 4, 0xE12FFF1E)
        o.until.update((TRAPS, TRAPS + 4))
        o.uc.hook_add(UC_HOOK_CODE, trap, None, TRAPS, TRAPS + 4)
        o.uc.ctl_flush_tb()

    # --- where all stands ---
    def _node(self, n):
        return ':%x.%x.%x.%x.%x.%x.%x' % (self._b(n + 0xC), self._b(n + 0xD), self._b(n + 0xE), self._b(n + 0xF), self.o.u32(n + 0x18), self.o.u32(n + 0x68), self._b(n + 0x70)) if n else ':-'

    def _layout(self, n):
        """A window with a layout: its two animations of the base, its layout's animations and panes."""
        o, u = self.o, self.o.u32
        holder = u(n + 0x1C)
        out = ''
        for p in (n + 0x20, n + 0x2C):
            w = [u(p + 4 * i) for i in range(3)]
            out += ',%x.%x.%x.%x' % (w[0] & 0xFFFF, w[0] >> 16, w[1], w[2] == holder if w[2] else 2)
        anims, at = u(holder + 8), u(holder + 0xC)
        out += ',%x,%x' % (self._b(holder + 0x70), anims)
        for i in range(anims):
            a = at + 0x38 * i
            out += ',%x,%x,%x,%x' % (u(a + 0x14), u(a + 0x1C), self._b(a + 0x34), self._b(a + 0x35))
        return out

    def _named(self, a):
        owner = self.o.u32(OWNER_PTR)
        for k, name in enumerate(NODES):
            at = self.o.u32(self.o.u32(owner + 0x130) + 0x30) if name == 'count' and self.o.u32(owner + 0x130) else self.o.u32(owner + WINDOWS[name]) if name in WINDOWS else 0
            if at == a and at:
                return name
        return '?' if a else '-'

    def _list(self, at):
        u = self.o.u32
        n, ptrs = u(at), u(at + 8)
        return '%x/%x[' % (n, u(at + 4)) + ','.join('%x' % ((u(ptrs + 4 * i) - ROWS) // 0x40 if u(ptrs + 4 * i) else 0xFF) for i in range(n)) + ']'

    def state(self):
        o, u = self.o, self.o.u32
        owner = u(OWNER_PTR)
        if not owner:
            return ';none'
        out = ';o'
        for at, size in FIELDS_WRITTEN:
            data = o.o.read(owner + at, size)
            v = int.from_bytes(data, 'little')
            if size > 4:
                out += ',' + data.hex()
            elif at == 0x18:
                out += ',%x' % (v - owner if v else 0)
            elif at in (0x1C, 0x20, 0x54, 0x70, 0x80, 0x84, 0x88, 0xE4, 0xEC, 0xF0, 0xF4, 0x110, 0x114, 0x118, 0x12C, 0x130):
                out += ',%x' % (v != 0)
            else:
                out += ',%x' % v
        if self.made:
            count = u(owner + 0x130)
            out += ';w' + ''.join('|' + name + self._node(u(owner + WINDOWS[name])) for name in ('page', 'pause', 'over', 'wipe'))
            over = u(owner + 0xF0)
            out += ',%x' % (self._b(over + 0xC5) if over else 0)
            for name in ('dim', 'dimb', 'text'):
                n = u(owner + WINDOWS[name])
                out += '|' + name + self._node(n)
                if n and u(n + 0x1C):
                    out += self._layout(n)
                    if name == 'dim':
                        out += ',%x' % self._b(n + 0x71)
                    if name == 'text':
                        out += ''.join(',%x' % (self._b(u(n + 0x74 + 4 * i) + 0x44) if u(n + 0x74 + 4 * i) else 0x100) for i in range(5))
            play = u(owner + 0xE4)
            out += '|play' + self._node(play)
            duel = u(owner + 0x12C)
            if duel:
                out += '|duel' + ''.join(',%x' % self._b(duel + 0x10 + i) for i in range(4)) + ''.join(',%x' % u(duel + 0x14 + 4 * i) for i in range(13) if i != 5) + ',%x' % (u(duel + 0x28) != 0)
            if count:
                out += '|count,%x,%x,%x,%x' % (u(count) & 0xFFFF, u(count) >> 16, u(count + 4), u(count + 8))
                m = count + 0xC
                out += ',%x,%x,%x,%x,%x' % (u(m), self._b(m + 4), self._b(m + 5), self._b(m + 6), u(m + 8))
                out += ''.join(',' + o.o.read(u(u(m + 0xC) + 0x24 * i + 4), 16).split(b'\0')[0].decode() for i in range(3))
                for table, n in ((u(m + 0x18), 3), (u(m + 0x1C), 3)):
                    out += ''.join(',%x.%x' % (u(table + 8 * i), u(table + 8 * i + 4)) for i in range(n))
                out += ''.join(',%x.%x' % (u(u(m + 0x20) + 8 * i), u(u(m + 0x20) + 8 * i + 4)) for i in range(3))
                out += ',%x' % (u(m + 0x14) == count)
                node = u(count + 0x30)
                out += ';i' + self._list(count + 0x34) + ';s' + self._list(count + 0x50) + ',%x,%x,%x' % (u(count + 0x6C), u(count + 0x70), self._b(count + 0x74))
                out += self._node(node) + self._layout_of(node)
            interface = u(UI_PTR)
            out += ';ui' + ','.join(self._named(u(u(interface + 0xE18) + 4 * i)) for i in range(u(interface + 0xE10)))
            menus = u(MENUS_PTR)
            out += ';menus%x:' % u(menus + 0x18) + ','.join(self._named(u(u(menus + 0x20) + 4 * i)) for i in range(u(menus + 0x18)))
        out += ';rows' + ''.join(',%x.%x' % (self._b(ROWS + 0x40 * i + 0xD), self._b(ROWS + 0x40 * i + 0xE)) for i in range(self.rows))
        return out

    def _layout_of(self, node):
        u = self.o.u32
        holder = u(node + 0x1C)
        out = ',%x,%x' % (self._b(holder + 0x70), u(holder + 8))
        panes = self.r._panes(u(holder))
        out += ',%x' % sum(self._b(p + 0x44) & 1 for p in panes)
        return out

    def _window(self, name):
        u, owner = self.o.u32, self.o.u32(OWNER_PTR)
        if name == 'slot1':
            return u(owner + 0x20)
        if name == 'slot2':
            return u(owner + 0x54)
        if name == 'duel':
            return u(u(owner + 0x12C) + 0x28)
        return u(owner + WINDOWS[name])

    def op(self, w):
        o, u, verb = self.o, self.o.u32, w[0]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        self._hook()
        self.log = ''
        run = lambda c: self.r.first._stopping(lambda: self.r._in_heap(c)[0])
        call = lambda at, *a: run(lambda: o.call(at, list(a), budget=BUDGET))
        owner = u(OWNER_PTR)
        got = 0

        def answer(v=0, more=''):
            return '%x' % v + self.log + self.state() + more + ';%x' % self._room()

        if verb == 'names':   # the static initializers of the layouts' and panes' names (the last three the file select's), as the 3DS runs them before main
            for at in (0x005B90D8, 0x005EE8B4, 0x005CB2B8, 0x005ED378, 0x005B8FF0, 0x0058FC28, 0x005ED528, 0x005EF5EC):
                o.call(at, [])
            return '-'
        if verb == 'make':
            o.put(OWNER_PTR, 0), o.put(DISPOSER_PTR, 0)
            call(0x0051AA64, 0)
            owner = u(OWNER_PTR)
            covered = [(owner + a, owner + a + n) for a, n in FIELDS_WRITTEN] + [(owner + a, owner + a + 4) for a, _ in CONSTANT] + [(owner + 4, owner + 0x14)]
            stray = [i - owner for i in self.r.watch.written if owner <= i < owner + SIZE and not any(a <= i < b for a, b in covered)]
            if stray:
                raise AssertionError('rown make: the original wrote the owner at %x, which the state does not cover' % stray[0])
            for at, value in CONSTANT:
                if u(owner + at) != value:
                    raise AssertionError('rown make: +%x is %08x' % (at, u(owner + at)))
            if u(DISPOSER_PTR) != owner + 4:
                raise AssertionError('rown make: the disposer is at %08x' % u(DISPOSER_PTR))
            return answer()
        if verb == 'again':
            call(0x0051AA64, 0)
            if u(OWNER_PTR) != owner:
                raise AssertionError('rown again: another owner')
            return answer()
        if verb == 'none':
            o.put(OWNER_PTR, 0)
            return '-'
        if verb == 'm25':
            self._byte(u(ENGINE_PTR) + 0x25, x(1))
            return '-'
        if verb == 'c5':
            self.c5 = x(1)
            return '-'
        if verb == 'rows':
            self.rows = x(1)
            o.o.write(ROWS, bytes(0x200)), o.o.write(VTABLE, bytes(0x80))
            o.put(VTABLE + 0x40, TRAPS), o.put(VTABLE + 0x44, TRAPS + 4)
            for i in range(4):
                o.put(ROWS + 0x40 * i, VTABLE)
            return '-'
        if verb == 'windows':
            self.made = True
            current = lambda: o.call(0x0010DB90, [u(HEAPMGR)])
            seen = []
            run(lambda: (seen.append(current()), o.call(0x005191F4, [owner], budget=BUDGET), seen.append(current())))
            return answer(more=';%x' % (seen[0] == seen[1]))
        if verb == 'text':
            self.text = True
            def make():
                block = o.call(ALLOC, [0x88])
                o.put(owner + WINDOWS['text'], block)
                o.call(COMMON_TEXT, [block], budget=BUDGET)
            run(make)
            self.text = False
            return answer()
        if verb == 'count':
            def build():
                block = o.call(ALLOC, [0x78])
                o.put(owner + 0x130, block)
                o.call(0x001E38D4, [block], budget=BUDGET)
            run(build)
            return answer()
        if verb == 'see':
            return answer()
        if verb in ('step', 'hides'):
            got = call(0x0051C3C8 if verb == 'step' else 0x0058DDB0, owner)
            more = ''
            if verb == 'step' and u(ENGINE_PTR):
                more = ';m18b%x' % self._b(u(u(ENGINE_PTR) + 0x1C) + 0x18B)
            return answer(got & 0xFF if verb == 'hides' else 0, more)
        if verb == 'node':
            n = self._window(w[1])
            self._byte(n + 0xD, x(2)), self._byte(n + 0xE, x(3)), self._byte(n + 0xC, x(4))
            return '-'
        if verb in ('win1', 'win2', 'duel'):
            at, where = {'win1': (WIN1, owner + 0x20), 'win2': (WIN2, owner + 0x54), 'duel': (DUELWIN, None)}[verb]
            if where is None:
                where = u(owner + 0x12C) + 0x28
            o.o.write(at, bytes(0x90))
            self._byte(at + 0x88, x(1) if w[1] not in ('none', 'there') else 0)
            o.put(where, 0 if w[1] == 'none' else at)
            return '-'
        if verb == 'set':
            off, size = SET[w[1]]
            o.o.write(owner + off, (x(2) & (1 << 8 * size) - 1).to_bytes(size, 'little'))
            return '-'
        if verb == 'race':
            o.o.write(RACE, bytes(0x300))
            o.put(RACE_PTR, 0 if w[1] == 'none' else RACE)
            if w[1] != 'none':
                self._byte(RACE + 0x70, x(1)), self._byte(RACE + 0x2E2, x(2)), self._byte(RACE + 0x2E3, x(3))
            return '-'
        if verb == 'room':
            o.o.write(ROOM, bytes(0x80))
            o.put(ROOM_PTR, 0 if w[1] == 'none' else ROOM)
            if w[1] != 'none':
                self._byte(ROOM + 0x18, x(1))
            return '-'
        if verb == 'lose':
            if w[1] == 'engine':
                o.put(ENGINE_PTR, 0)
            elif w[1] == 'menus':
                o.put(MENUS_PTR, 0)
            else:
                o.put(owner + LOSE[w[1]], 0)
            return '-'
        if verb == 'word':
            call(0x0044F2BC, u(owner + 0x110), x(1))
            return answer()
        if verb == 'shown':
            n = u(owner + 0x110)
            call(u(u(n) + 0x28), n)
            return answer()
        if verb == 'dim':
            n = u(owner + WINDOWS[w[1]])
            if w[1] == 'dim':
                self._byte(n + 0x71, x(3))
            call(u(u(n) + {'in': 0x14, 'out': 0x2C, 'hide': 0x34}[w[2]]), n)
            return answer()
        if verb == 'kind':
            call(0x001E3294, u(owner + 0x130))
            return answer()
        if verb == 'rstep':
            call(0x001E3704, u(owner + 0x130))
            return answer()
        if verb == 'row':
            at = ROWS + 0x40 * x(1)
            self._byte(at + 0xD, x(2)), self._byte(at + 0xE, x(3)), self._byte(at + 0x30, x(4))
            return '-'
        if verb == 'list':
            at = u(owner + 0x130) + {'idle': 0x34, 'showing': 0x50}[w[1]]
            for i in range(2, len(w)):
                o.put(u(at + 8) + 4 * (i - 2), 0 if x(i) == 0xFF else ROWS + 0x40 * x(i))
            o.put(at, len(w) - 2)
            return '-'
        if verb == 'rflags':
            self._byte(u(owner + 0x130) + 0x74, x(1))
            return '-'
        if verb == 'rstate':
            self._byte(u(owner + 0x130) + 0x10, x(1))
            return '-'
        raise ValueError(verb)
