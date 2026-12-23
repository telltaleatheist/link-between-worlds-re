"""The X and Y buttons of the Items page (docs/game-menus.md, "The X and Y buttons"), on the original's side; item_slot_ops.h
is ours. One op, 'ritsl' and a verb; numbers are hex, floats their bits. Slots are numbered as they were made. The menus, Link
and the layouts are those of 'ritem' and 'ranim' (startup_item_cell.py).

  new y part         a slot in the task's heap on holder 0's part, Y's when y is 1 (0x00423F68)
  flags v            the events' object made if there is none, and its flag 0x383 (the item short cut) set to v
  ui w / ui none     the object at 0x007142C8, with its wheel of items when w is 1; 'none': no object
  answer a b c       what the wheel's may-open, the base page's allowing and the frame's being touched answer
  page a b           the page's bytes +0xD0 and +0x30C
  top n k            the slot's node (+0x10) the menu on top when k is 1, else another
  pad trig hold      the buttons of the top menu's wrapper just pressed and held
  put n s x          its node's state s and the one it is told to take x
  in n f c           its input object's flags f and frames touched c; f ffffffff: it has none
  pane n             its input object with no pane
  noicon n           its picture with no pane
  item n v           its item (+0xE4)
  field n at v       its byte at f7, its halfword at f4, its float at f0 (the bits)
  icon n item        0x0031B6A0 on its picture
  to n s / exec n s c   its machine to state s; its state s's frame handler, with its machine in state c
  call n s           its slot at vtable offset s
  steps n c          c frames of it
  anim n i s l f     animation i of its layout: speed, whether it goes round, frame
  log n              its machine given a logger with nothing to tell
  rootless n         its layout with no root pane

What a slot calls of windows that are not ported, and its sounds, answer with the answers and are noted. Each answer is the
notes, what the call gave and where all it can have changed stands.
"""
import struct

import arm_original
import startup_item_cell as cell

OPS = ('ritsl',)
AT = arm_original.HEAP + 0x1C0000   # clear of the other modules' areas
UI, WHEEL, PAGE, OTHER = (AT + a for a in (0, 0x400, 0x800, 0xC00))
UI_PTR, EVENTS_PTR = 0x007142C8, 0x0070B728
MAKE, TO, MAKE_EVENTS, SET_FLAG, SET_ITEM = 0x00423F68, 0x0066BFFC, 0x004CD6EC, 0x004CDF40, 0x0031B6A0
SIZE, COUNT, MACHINE, ICON = 0xF8, 15, 0x38, 0x60
FLAG = 0x383
# Each call noted: its address, its letter and how many of r1 and r2 it takes.
HOOKS = {0x0045F6B0: ('h', 2), 0x0045F6F8: ('t', 1), 0x00576874: ('m', 0), 0x0058DE90: ('a', 0), 0x0051B220: ('f', 0),
         0x0051B6D0: ('c', 0), 0x0058DC40: ('q', 0), 0x0051B2AC: ('s', 0), 0x00533078: ('n', 0)}


class ItemSlotOps(cell.ItemCellOps):
    def __init__(self, render):
        super().__init__(render)
        self.slots, self.answers, self.notes, self.hooked = [], {'m': 0, 'a': 0, 'q': 0}, '', False

    def _hook(self):
        from unicorn import UC_HOOK_CODE
        if self.hooked:
            return
        self.hooked = True
        for at in HOOKS:
            self.o.uc.hook_add(UC_HOOK_CODE, self._noted, None, at, at)

    def _noted(self, uc, pc, size, user):
        from unicorn import arm_const as A
        kind, n = HOOKS[pc]
        r = [uc.reg_read(a) for a in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2)]
        if kind == 'n':
            name = self.o.cstr(self.o.u32(r[1] + 4))
            self.notes += ';n%x,%s' % (self.slots.index(r[0]), name)
        elif kind == 's':
            x, y = struct.unpack('<2I', self.o.o.read(r[1], 8))
            self.notes += ';s%x,%x,%x,%x' % (r[0] == UI, x, y, r[2])
        else:
            self.notes += ';%s%x' % (kind, r[0] == (WHEEL if kind in 'htm' else UI)) + ''.join(',%x' % v for v in r[1:1 + n])
        if kind in self.answers:
            uc.reg_write(A.UC_ARM_REG_R0, self.answers[kind])
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _slot(self, n, covered):
        u = self.o.u32
        covered.append((n, n + SIZE))
        out = ';n%x,%x,%x,%x,%x,%x,%x' % (self.b(n + 0xC), self.b(n + 0xD), self.b(n + 0xE), self.b(n + 0xF), u(n + 0x18), u(n + 0x1C),
                                          u(n + 0x10) != 0)
        out += self._machine(n + MACHINE, covered) + self._icon(n + ICON, covered)
        out += ''.join(self._play(n + a, covered) for a in (0xB0, 0xBC, 0xC8, 0xD4))
        out += ',%x,%x,%x,%x,%x,%x,%x' % (u(n + 0x5C) == PAGE, u(n + 0xE0), self.b(n + 0xE4), u(n + 0xF0), self.h(n + 0xF4),
                                          self.b(n + 0xF6), self.b(n + 0xF7))
        out += ',%x,%x' % (u(n + 0xE8), u(n + 0xEC))
        i = u(n + 0x14)
        out += self.r.touch_button._input(i, covered) if i else ';-'
        h = u(n + 0x1C)
        if h and u(h) and u(u(h) + 0x10):
            root = u(u(h) + 0x10)
            out += ';r%x,%x,%x' % (u(root + 0x54), u(root + 0x64), self.b(root + 0x44))
        return out

    def _state(self):
        text, covered = self.r.touch_button._state()   # the layouts, their animations and texts
        out = ''.join(self._slot(n, covered) for n in self.slots)
        out += ';w%x' % self.h(WHEEL + 0x122)
        covered.append((WHEEL + 0x122, WHEEL + 0x124))
        return out + text, covered

    def _new(self, w):
        import startup_render as sr
        o = self.o
        self.r.run_inits()

        def make():
            o.o.write(cell.TEXT, struct.pack('<2I', cell.SAFE_STRING, cell.TEXT + 8) + bytes.fromhex(w[2]) + b'\0')
            return o.call(MAKE, [o.call(cell.NEW, [SIZE]), self.r.anim.holders[0], cell.TEXT, PAGE, int(w[1], 16)], budget=sr.PREPARE_BUDGET)
        n, made = self.r._in_heap(make)
        mine = []
        out = cell.tables(o, n + MACHINE, COUNT, mine)
        self.r.anim.holders += [o.u32(n + 0x1C), o.u32(n + ICON + 0x2C)]
        self.slots.append(n)
        text, covered = self._state()
        own = {n, o.u32(n + 0x14), o.u32(n + MACHINE + 0xC) - 8, o.u32(n + MACHINE + 0x18), o.u32(n + MACHINE + 0x20)}
        own_blocks = [(a, a + size) for a, size in made if a in own]
        covered += [(i, i + 1) for i in self.r.watch.written if not any(a <= i < z for a, z in own_blocks)]
        self.r.touch_button._stray('new slot', covered + mine)
        return '%x' % n + out + text

    def op(self, w):
        o, u, verb = self.o, self.o.u32, w[0]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        self._hook()
        self.notes = ''
        if verb == 'new':
            made = self._new(w)
            return self.notes + made, [], False
        if verb == 'flags':
            def flag():
                if not u(EVENTS_PTR):
                    o.call(MAKE_EVENTS, [0])
                o.call(SET_FLAG, [u(EVENTS_PTR), FLAG, x(1)])
            self.r._in_heap(flag)
            return '-', [], False
        if verb == 'ui':
            o.o.write(UI, bytes(0x400)), o.o.write(WHEEL, bytes(0x200))
            o.put(UI_PTR, 0 if w[1] == 'none' else UI)
            if w[1] == '1':
                o.put(UI + 0xE8, WHEEL)
            return '-', [], False
        if verb == 'answer':
            self.answers = {'m': x(1), 'a': x(2), 'q': x(3)}
            return '-', [], False
        if verb == 'page':
            o.o.write(PAGE + 0xD0, bytes([x(1)])), o.o.write(PAGE + 0x30C, bytes([x(2)]))
            return '-', [], False
        if verb == 'pad':
            base = cell.INPUT + 0x10 + 0x190 * (self.r.item_cell.wrapper & 3) + 0x10
            o.put(base, x(1)), o.put(base + 0x10C, x(2))
            return '-', [], False
        n = self.slots[x(1)]
        h = u(n + 0x1C)
        if verb == 'top':
            o.put(n + 0x10, cell.NODE if x(2) else OTHER)
            o.o.write(OTHER + 0x70, bytes([self.r.item_cell.wrapper]))
            return '-', [], False
        if verb == 'put':
            o.o.write(n + 0xD, bytes([x(2), x(3)]))
            return '-', [], False
        if verb == 'log':
            o.o.write(cell.VALUE, bytes(0x40))
            o.put(n + MACHINE + 0x10, cell.VALUE)
            return '-', [], False
        if verb == 'noicon':   # its picture with no pane
            o.put(n + ICON + 0x48, 0)
            return '-', [], False
        if verb == 'pane':
            o.put(u(n + 0x14) + 4, 0)
            return '-', [], False
        if verb == 'in':
            if x(2) == 0xFFFFFFFF:
                o.put(n + 0x14, 0)
            else:
                o.o.write(u(n + 0x14) + 0x16, struct.pack('<H', x(2)))
                o.put(u(n + 0x14) + 8, x(3))
            return '-', [], False
        if verb == 'item':
            o.o.write(n + 0xE4, bytes([x(2) & 0xFF]))
            return '-', [], False
        if verb == 'field':
            if x(2) == 0xF0:
                o.put(n + 0xF0, x(3))
            else:
                o.o.write(n + x(2), struct.pack('<H', x(3)) if x(2) == 0xF4 else bytes([x(3) & 0xFF]))
            return '-', [], False
        if verb == 'anim':
            a = u(h + 0xC) + 0x38 * x(2)
            o.put(a + 0x1C, x(3)), o.o.write(a + 0x28, bytes([x(4)])), o.put(a + 0x14, x(5))
            return '-', [], False
        if verb == 'rootless':
            o.put(u(h) + 0x10, 0)
            return '-', [], False
        log = ['']

        def act():
            if verb == 'to':
                o.call(TO, [n + MACHINE, x(2)])
            elif verb == 'exec':
                o.o.write(n + MACHINE + 4, bytes([x(3) & 0xFF]))
                o.call(u(u(n + MACHINE + 0x1C) + 8 * x(2)), [n])
            elif verb == 'call':
                o.call(u(u(n) + x(2)), [n])
            elif verb == 'steps':
                for _ in range(x(2)):
                    o.call(u(u(n) + 0xC), [n])
                    o.call(u(u(n) + 8), [n])
                    log[0] += self.notes + self._state()[0]
                    self.notes = ''
            elif verb == 'icon':
                o.call(SET_ITEM, [n + ICON, x(2), 0])
        self.r._in_heap(act)
        text, covered = self._state()
        self.r.touch_button._stray('slot ' + verb, covered)
        return log[0] + self.notes + text, [], False
