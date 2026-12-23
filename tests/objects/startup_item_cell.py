"""A cell of the Items page, the picture dragged from it and the picture of an item both hold (docs/game-menus.md, "Items"), on the
original's side; item_cell_ops.h is ours. One op, 'ritem' and a verb; numbers are hex, floats their bits. Nodes are numbered as
they were made, holders as 'ranim hold' and 'new' made them.

  inits              the static initializer that writes the pictures' masks (0x005ED8FC)
  new k h part       a node in the task's heap on holder h's part: 0 a cell (0x00422298), 1 the dragged picture (0x00422CC4)
  menus n w          a stack of n menus with wrapper w's on top; 'menus none': no singleton
  finger x y flags   where the panel was last touched, and the top menu's wrapper's pointer flags
  link who           the object the rest asks about Link: 'none', 'nobody' (with no Link) or 'ok'
  level i v / bottle i v   Link's level of item i; what bottle i holds
  put n s x          its node's state s and the one it is told to take x
  rename h old new   the pane of that name in holder h's layout named anew
  log n              its machine given a logger with nothing to tell
  field n at v       the node's byte at `at` (a cell's e0 to e3, the picture's b4), or its float (the picture's ac, b0)
  in n f c           its input object's flags f and frames touched c; f ffffffff: it has none
  to n s / exec n s c   its machine to state s; its state s's frame handler, with its machine in state c
  call n s           its slot at vtable offset s
  steps n c          c frames of it
  icon n item keep   0x0031B6A0 with its picture; on n v: 0x0031BEC0; show n v: 0x0031B348; setup n h part: 0x0031B220
  number item        0x0031BC9C
  drop n             its picture destroyed (0x0031C00C)
  last n / next n m  its root drawn last among its parent's; m's root drawn just after it
  anim n i s l f     animation i of n's layout: speed, whether it goes round, frame
  latedrop n v on    put on or off and destroyed, its node with an object whose word at +0x68 is v
  iput n s x         its picture's node put in states s and x
  nopane n / noicon n   its picture with no pane, or no layout
  move n x y         its root put there; loose n: its root taken as in no pane; bare n / rootless n: no layout, no root pane
  swap a b           0x00421E00 on cells a and b
  chase v t r a b    0x0068C794 on a number of its own; step v t s: 0x00688C34

Each answers with what the call gave and where all it can have changed stands.
"""
import struct

import arm_original

OPS = ('ritem',)
AT = arm_original.HEAP + 0x1A0000   # clear of the other modules' areas
TEXT, VALUE, MENUS, PTRS, NODE, INPUT, LINK, PLAYER = (AT + a for a in (0, 0x80, 0x100, 0x200, 0x300, 0x1000, 0x2000, 0x2100))
MENUS_PTR, INPUT_PTR, LINK_PTR = 0x0070B850, 0x007124F0, 0x0070FB60
NEW, SAFE_STRING, INIT = 0x0010BAB4, 0x006F5988, 0x005ED8FC
APPEND, INSERT, REMOVE = 0x003FF898, 0x003FF8D0, 0x003FF904
MAKERS, SIZES = (0x00422298, 0x00422CC4), (0xE4, 0xB8)
ICON = (0x78, 0x44)   # where each has its picture of an item
MACHINE = (0x38, 0x20)
CHANGE = (0x0066BE5C, 0x0066BF2C)
SET_ITEM, SET_ON, SHOW, SET_UP, NUMBER, DROP, SWAP, APPROACH, STEP = (0x0031B6A0, 0x0031BEC0, 0x0031B348, 0x0031B220, 0x0031BC9C, 0x0031C00C,
                                                                  0x00421E00, 0x0068C794, 0x00688C34)


def tables(o, m, count, covered):
    """The tables and names of the machine at `m`, of `count` states."""
    u = o.u32
    names, enter, execute, exits = u(m + 0xC), u(m + 0x18), u(m + 0x1C), u(m + 0x20)
    out = ';t%x,%x,%x,%x' % (names, enter, execute, exits)
    out += ''.join(',%x' % u(enter + 4 * i) for i in range(4 * count)) + ''.join(',%x' % (u(exits + 4 * i) != 0) for i in range(2 * count))
    for i in range(count):
        at = names + 0x24 * i
        out += ',' + o.cstr(u(at + 4))
        covered.append((at, at + 0x24))
    covered += [(names - 8, names), (enter, enter + 16 * count), (exits, exits + 8 * count)]
    return out


class ItemCellOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.nodes, self.wrapper = [], 0

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def h(self, a):
        return struct.unpack('<H', self.o.o.read(a, 2))[0]

    def _play(self, at, covered):
        return self.r.anim._play(at, covered)

    def _machine(self, m, covered):
        u = self.o.u32
        covered.append((m, m + 0x24))
        return ';m%x,%x,%x,%x,%x,%x' % (u(m), self.b(m + 4), self.b(m + 5), self.b(m + 6), u(m + 8), u(m + 0x14))

    def _tables(self, n, kind, covered):
        return tables(self.o, n + MACHINE[kind], 5, covered)

    def _icon(self, i, covered):
        u = self.o.u32
        covered.append((i, i + 0x50))
        out = ';c%x,%x,%x,%x' % (u(i + 0x1C) >> 24, u(i + 0x28), u(i + 0x2C), u(i + 0x20))
        out += self._play(i + 0x30, covered) + self._play(i + 0x3C, covered)
        return out + ',%x,%x' % (u(i + 0x48), u(i + 0x4C))

    def _node(self, n, kind, covered):
        u = self.o.u32
        covered.append((n, n + SIZES[kind]))
        out = ';n%x,%x,%x,%x,%x,%x' % (self.b(n + 0xC), self.b(n + 0xD), self.b(n + 0xE), self.b(n + 0xF), u(n + 0x18), u(n + 0x1C))
        out += self._machine(n + MACHINE[kind], covered) + self._icon(n + ICON[kind], covered)
        if kind == 0:
            out += self._play(n + 0x20, covered) + self._play(n + 0x2C, covered) + self._play(n + 0xC8, covered) + self._play(n + 0xD4, covered)
            out += ',' + self.o.cstr(n + 0x68) + ''.join(',%x' % self.b(n + a) for a in (0xE0, 0xE1, 0xE2, 0xE3))
            i = u(n + 0x14)
            out += self.r.touch_button._input(i, covered) if i else ';-'
        else:
            out += self._play(n + 0x94, covered) + self._play(n + 0xA0, covered) + ',%x' % self.b(n + 0xB4)
        h = u(n + 0x1C)
        if h and u(h) and u(u(h) + 0x10):
            root = u(u(h) + 0x10)
            out += ';r%x,%x,%x,%x,%x' % (u(root + 0xC), u(root + 0x1C), u(root + 0x20), u(root + 0x24), self.b(root + 0x44))
        return out

    def _state(self):
        text, covered = self.r.touch_button._state()   # the layouts, their animations and texts
        return ''.join(self._node(n, k, covered) for n, k in self.nodes) + text, covered

    def _new(self, w):
        import startup_render as sr
        o, kind = self.o, int(w[1], 16)
        self.r.run_inits()

        def make():
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + bytes.fromhex(w[3]) + b'\0')
            return o.call(MAKERS[kind], [o.call(NEW, [SIZES[kind]]), self.r.anim.holders[int(w[2], 16)], TEXT], budget=sr.PREPARE_BUDGET)
        n, made = self.r._in_heap(make)
        mine = []
        out = self._tables(n, kind, mine)
        if kind == 1:   # the target is not written: left as the heap had it, and set by the test
            o.put(n + 0xAC, 0), o.put(n + 0xB0, 0)
        self.r.anim.holders += [o.u32(n + 0x1C), o.u32(n + ICON[kind] + 0x2C)]
        self.nodes.append((n, kind))
        text, covered = self._state()
        own = {n, o.u32(n + 0x14) if kind == 0 else n, o.u32(n + MACHINE[kind] + 0xC) - 8, o.u32(n + MACHINE[kind] + 0x18),
               o.u32(n + MACHINE[kind] + 0x20)}
        own_blocks = [(a, a + size) for a, size in made if a in own]
        covered += [(i, i + 1) for i in self.r.watch.written if not any(a <= i < z for a, z in own_blocks)]
        self.r.touch_button._stray('new item', covered + mine)
        return '%x' % n + out + text

    def op(self, w):
        o, u, verb = self.o, self.o.u32, w[0]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        if verb == 'inits':
            o.call(INIT, [])
            return '-', [], False
        if verb == 'new':
            return self._new(w), [], False
        if verb == 'rename':   # the holder's pane of that name, given another
            h = u(self.r.anim.holders[x(1)])
            found = next(p for p in self.r._panes(h) if o.cstr(p + 0x80) == bytes.fromhex(w[2]).decode())
            o.o.write(found + 0x80, bytes.fromhex(w[3]) + b'\0')
            return '-', [], False
        if verb == 'menus':
            if w[1] == 'none':
                o.put(MENUS_PTR, 0)
                return '-', [], False
            self.wrapper = x(2)
            o.o.write(MENUS, bytes(0x300))
            o.o.write(INPUT, bytes(0x700))
            o.put(MENUS_PTR, MENUS)
            o.put(INPUT_PTR, INPUT)
            o.put(MENUS + 0x18, x(1))
            o.put(MENUS + 0x20, PTRS)
            for i in range(x(1)):
                o.put(PTRS + 4 * i, NODE)
            o.o.write(NODE + 0x70, bytes([x(2)]))
            return '-', [], False
        if verb == 'finger':
            o.put(MENUS + 0x10, x(1)), o.put(MENUS + 0x14, x(2))
            o.put(INPUT + 0x10 + 0x190 * (self.wrapper & 3) + 0x1C, x(3))
            return '-', [], False
        if verb == 'link':
            o.o.write(LINK, bytes(0x900))
            o.put(LINK_PTR, 0 if w[1] == 'none' else LINK)
            if w[1] == 'ok':
                o.put(LINK + 0x10, PLAYER)
            return '-', [], False
        if verb in ('level', 'bottle'):
            o.put(PLAYER + 0x40C + (0x28 if verb == 'level' else 0xDC) + 4 * x(1), x(2))
            return '-', [], False
        if verb == 'number':
            got, _ = self.r._in_heap(lambda: o.call(NUMBER, [x(1)]))
            return '%x' % got, [], False
        if verb in ('chase', 'step'):
            o.put(VALUE, x(1))
            floats = [x(i) for i in range(2, len(w))]
            got = o.o.call(APPROACH if verb == 'chase' else STEP, [VALUE], floats)[0]
            return '%x,%x' % (got & 0xFF, u(VALUE)), [], False
        n, kind = self.nodes[x(1)]
        icon = n + ICON[kind]
        h = u(n + 0x1C)
        if verb == 'log':
            o.o.write(VALUE, bytes(0x40))
            o.put(n + MACHINE[kind] + 0x10, VALUE)
            return '-', [], False
        if verb == 'put':
            o.o.write(n + 0xD, bytes([x(2), x(3)]))
            return '-', [], False
        if verb == 'iput':   # the states of the picture's own node
            o.o.write(icon + 0x10 + 0xD, bytes([x(2), x(3)]))
            return '-', [], False
        if verb in ('last', 'next'):
            root = u(u(h) + 0x10)
            parent = u(root + 0xC)

            def relink():
                if verb == 'last':
                    o.call(REMOVE, [parent, root])
                    o.call(APPEND, [parent, root])
                    return
                other = u(u(u(self.nodes[x(2)][0] + 0x1C)) + 0x10)
                o.call(REMOVE, [u(other + 0xC), other])
                after = u(root + 4)
                if after != parent + 0x14:
                    o.call(INSERT, [parent, after - 4, other])
                else:
                    o.call(APPEND, [parent, other])
            self.r._in_heap(relink)
            return '-', [], False
        if verb in ('nopane', 'noicon'):
            o.put(icon + (0x48 if verb == 'nopane' else 0x2C), 0)
            return '-', [], False
        if verb == 'anim':   # one of the layout's animations: its speed, whether it goes round, and its frame
            a = u(h + 0xC) + 0x38 * x(2)
            o.put(a + 0x1C, x(3)), o.o.write(a + 0x28, bytes([x(4)])), o.put(a + 0x14, x(5))
            return '-', [], False
        if verb in ('field', 'in', 'move', 'loose', 'bare', 'rootless'):
            root = u(u(h) + 0x10) if h and u(h) else 0
            if verb == 'field':
                if x(2) in (0xAC, 0xB0):
                    o.put(n + x(2), x(3))
                else:
                    o.o.write(n + x(2), bytes([x(3) & 0xFF]))
            elif verb == 'move':
                o.put(root + 0x1C, x(2)), o.put(root + 0x20, x(3))
            elif verb == 'loose':
                o.put(root + 0xC, 0)
            elif verb == 'bare':
                o.put(n + 0x1C, 0)
            elif verb == 'rootless':
                o.put(u(h) + 0x10, 0)
            elif x(2) == 0xFFFFFFFF:
                o.put(n + 0x14, 0)
            else:
                o.o.write(u(n + 0x14) + 0x16, struct.pack('<H', x(2)))
                o.put(u(n + 0x14) + 8, x(3))
            return '-', [], False
        log = ['']

        def act():
            if verb == 'to':
                o.call(CHANGE[kind], [n + MACHINE[kind], x(2)])
            elif verb == 'exec':
                o.o.write(n + MACHINE[kind] + 4, bytes([x(3) & 0xFF]))
                o.call(u(u(n + MACHINE[kind] + 0x1C) + 8 * x(2)), [n])
            elif verb == 'call':
                o.call(u(u(n) + x(2)), [n])
            elif verb == 'steps':
                for _ in range(x(2)):
                    o.call(u(u(n) + 0xC), [n])
                    o.call(u(u(n) + 8), [n])
                    log[0] += self._state()[0]
            elif verb == 'icon':
                o.call(SET_ITEM, [icon, x(2), x(3)])
            elif verb == 'on':
                o.call(SET_ON, [icon, x(2)])
            elif verb == 'show':
                o.call(SHOW, [icon, x(2)])
            elif verb == 'setup':
                o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + bytes.fromhex(w[3]) + b'\0')
                o.call(SET_UP, [icon, self.r.anim.holders[x(2)], TEXT])
            elif verb == 'drop':
                o.call(DROP, [icon])
            elif verb == 'latedrop':   # listed and taken away while the node has an object with this word at +0x68
                o.o.write(AT + 0x3000, bytes(0x100))
                o.put(AT + 0x3000 + 0x68, x(2)), o.put(icon + 0x20, AT + 0x3000)
                o.call(SET_ON, [icon, x(3)])
                o.call(DROP, [icon])
                o.put(icon + 0x20, 0)
            elif verb == 'swap':
                o.call(SWAP, [n, self.nodes[x(2)][0]])
        self.r._in_heap(act)
        text, covered = self._state()
        if verb not in ('drop', 'latedrop', 'swap'):
            self.r.touch_button._stray('item ' + verb, covered)
        return log[0] + text, [], False
