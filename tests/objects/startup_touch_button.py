"""The buttons of the main game's menus and what stands beside them (docs/game-menus.md, "The touch button" and "The fissures'
marks"), on the original's side; touch_button_ops.h is ours. One op, 'rtb' and a verb; numbers are hex, floats their bits. Buttons
are numbered as they were made, holders as 'ranim hold' and 'new 1' made them, nodes as 'ranim node' did.

  new k [h part]     a button made in the task's heap: 0 the plain one (0x002BF520), 1 one on holder h's part (0x0028BE38), 2 the one
                     turned on and off (0x002BFBF0); its tables, names and input object too. The slots of 0 and 2 from +0x40 on, empty
                     in the game, note their call from then on, and animPlaying answers as 'busy' says
  busy v
  over b h           button b given holder h, its input object put over it (0x002C00C0, 0x002C00D4)
  bare b             with no layout
  in b f n           its input's flags f and frames touched n; f ffffffff: it has none
  field b at v       its byte at 5c to 5f, its shortcut (6c), or its animation's mode (60), index (62) or
                     layout (68: holder v)
  to b s             its machine to state s (0x00662B58, 0x00662C9C)
  exec b s c         its state s's frame handler, with its machine in state c
  log b              its machine given a logger with nothing to tell
  call b s           its slot at vtable offset s
  do b at [v]        the function at that address, given it and v
  speed b v          0x00231488 with its animation
  put b s            in place, or in state s of a node
  steps b n          n frames of it: its own and its animations'
  finger b on first  0x002BFF00 with a point on its pane (on 1), off it (2) or no touch (0)
  pad b now held     0x002C020C with a pad that has those buttons just pressed and held
  dmap a b how       0x002BF358 on a dungeon map with four floors' buttons and the arrows a and b; how: 1 without its third floor's button,
                     2 with no input object for its second's, 3 without a, 4 without b
  pin h f p how      0x002C0044 on a pin with holder h, its input's flags f and its large picture (p 1) or none; how 1: no input object
  others p           a node with others (0x0014D0F4), under the node p
  oadd n / orem n / oin v   0x0014CFF0 and 0x0014D02C with node n; its +0xC4 set to v
  mnew n m           the fissures' marks as their constructor leaves them, with n meshes in the first set and m in the second
  madd x y k / mclear / mbuild / mstep   0x002C0CF4, 0x002C0AEC, 0x002C0B34, 0x002C0938
  mset what v        phase, blend, symbol (its register), nofree, count (how many there are said to be), gone (mesh v taken away)
  mquads i n         mesh i said to have n marks
  marray i r         mesh i's register r read from an array (0x00112D70)
  mconst i r n v..   0x00112EA0 on mesh i: register r, n values, four given

Each answers with the calls noted, what the call gave and where all it can have changed stands; and every byte the original wrote in the
task's heap or in a made-up object is in what that covers.
"""
import struct
import zlib

import arm_original
import block_compare

OPS = ('rtb',)
AT = arm_original.HEAP + 0x1B0000   # clear of the other modules' areas
VTABLES, TEXT, PAD, POINT, MAP, PIN = (AT + a for a in (0, 0x100, 0x200, 0x400, 0x500, 0x1000))
MARKS, MESHES = AT + 0x2000, AT + 0x5000
MARKS_SIZE, MESH_SIZE, MARK_SIZE, NUM_MARKS = 0x2A0C, 0x15E8, 0x54, 116
STUB_SLOT, BX_LR = 50, 0xE12FFF1E
MAKERS = (0x002BF520, 0x0028BE38, 0x002BFBF0)
SIZES = (0x60, 0x70, 0x60)
SLOTS = {0: (0x40, 6), 2: (0x40, 10)}   # the empty slots, the last one animPlaying
CHANGE = (0x00662B58, 0x00662B58, 0x00662C9C)
NEW, SAFE_STRING, LOGGER = 0x0010BAB4, 0x006F5988, AT + 0x480
FINGER, SHORTCUT, SET_SPEED = 0x002BFF00, 0x002C020C, 0x00231488
REFUSE, STAND_L = 0x002BF358, 0x002C0044
OTHERS, ADD_OTHER, REMOVE_OTHER = 0x0014D0F4, 0x0014CFF0, 0x0014D02C
ORIGIN, VERTEX, LOAD_ARRAY, COLOR_SYMBOL = 0x005CDA9C, 0x003CD328, 0x003CD2EC, 0x2784
MADD, MCLEAR, MBUILD, MSTEP, CONSTANT, ARRAY = 0x002C0CF4, 0x002C0AEC, 0x002C0B34, 0x002C0938, 0x00112EA0, 0x00112D70


def crc(text):
    return ';%x' % zlib.crc32(text if isinstance(text, bytes) else text.encode())


class TouchButtonOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.buttons, self.busy, self.notes, self.stub, self.owner = [], 0, '', 0, 0

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def h(self, a):
        return struct.unpack('<H', self.o.o.read(a, 2))[0]

    def byte(self, a, v):
        self.o.o.write(a, bytes([v & 0xFF]))

    # --- the noted slots ---
    def _stubs(self):
        from unicorn import UC_HOOK_CODE
        from unicorn import arm_const as A
        o = self.o

        def noted(uc, pc, size, user):
            n = (pc - self.stub) // 4
            kind = next(k for b, k in self.buttons if b == uc.reg_read(A.UC_ARM_REG_R0))
            self.notes += ';s%x' % (0x40 + 4 * n)
            if n == SLOTS[kind][1] - 1:
                uc.reg_write(A.UC_ARM_REG_R0, self.busy)
        self.stub = o.o.stub([BX_LR] * 10, slot=STUB_SLOT)
        o.uc.hook_add(UC_HOOK_CODE, noted, None, self.stub, self.stub + 0x24)

    def _note_slots(self, b, kind):
        if not self.stub:
            self._stubs()
        at, vtable = VTABLES + 0x40 * kind, self.o.u32(b)
        self.o.o.write(at, self.o.o.read(vtable, 0x80 if kind else 0x40 + 0x18))
        for i in range(SLOTS[kind][1]):
            self.o.put(at + 0x40 + 4 * i, self.stub + 4 * i)
        self.o.put(b, at)

    # --- where things stand ---
    def _words(self, at, n):
        return ''.join(',%x' % self.o.u32(at + 4 * i) for i in range(n))

    def _input(self, i, covered):
        o = self.o
        covered += [(i, i + 0x15), (i + 0x16, i + 0x20)]
        return ';i%x,%x,%x,%x,%x,%x,%x,%x,%x' % (o.u32(i), o.u32(i + 4), o.u32(i + 8), o.u32(i + 0xC), o.u32(i + 0x10), self.b(i + 0x14), self.h(i + 0x16),
                                                 o.u32(i + 0x18) != 0, o.u32(i + 0x1C) != 0)

    def _button(self, b, kind, covered):
        o, u = self.o, self.o.u32
        anim = self.r.anim
        covered += [(b, b + SIZES[kind])]
        out = ';b%x,%x,%x,%x,%x,%x' % (self.b(b + 0xC), self.b(b + 0xD), self.b(b + 0xE), self.b(b + 0xF), u(b + 0x18), u(b + 0x1C))
        out += anim._play(b + 0x20, covered) + anim._play(b + 0x2C, covered)
        out += ';m%x,%x,%x,%x,%x' % (u(b + 0x38), self.b(b + 0x3C), self.b(b + 0x3D), self.b(b + 0x3E), u(b + 0x40))
        out += ',%x' % (u(b + 0x4C) == b) + ''.join(',%x' % self.b(b + a) for a in (0x5C, 0x5D, 0x5E, 0x5F))
        if kind == 1:
            out += anim._play(b + 0x60, covered) + ',%x' % u(b + 0x6C)
        return out + (self._input(u(b + 0x14), covered) if u(b + 0x14) else ';-')

    def _states(self, b, covered):
        """The machine's tables and names, right after it is made."""
        o, u = self.o, self.o.u32
        names, enter, exits = u(b + 0x44), u(b + 0x50), u(b + 0x58)
        out = ';t%x,%x,%x,%x' % (names, enter, u(b + 0x54), exits) + self._words(enter, 16) + self._words(exits, 8)
        for i in range(4):
            at = names + 0x24 * i
            out += ',' + self.o.cstr(u(at + 4))
            covered.append((at, at + 0x24))
        covered += [(names - 8, names), (enter, enter + 0x40), (exits, exits + 0x20)]
        return out

    def _state(self):
        text, covered = self.r.anim._state()
        o, u = self.o, self.o.u32
        import startup_render as sr
        for h in dict.fromkeys(self.r.anim.holders):   # the texts too, which an animation colors: 'ranim' leaves them out
            for p in self.r._panes(u(h)) if u(h) and u(u(h) + 0x10) else ():
                if u(p) in (sr.GAME_TEXT_BOX_VTABLE, sr.TEXT_BOX_VTABLE):
                    text += ';x%x,%x,%x' % (u(p + 0xAC), u(p + 0xB0), self.b(p + 0xF4))
                    covered += [(p + 0xAC, p + 0xB4), (p + 0xF4, p + 0xF5)]
                    if u(p + 0xF8):
                        text += self.r.anim._materials(u(p + 0xF8), covered)
        out = ''.join(self._button(b, k, covered) for b, k in self.buttons)
        return out + crc(text), covered

    def _stray(self, verb, covered):
        r, o = self.r, self.o
        last = o.u32(r.heap + 0x40) if r.heap else 0   # the heap's last disposer: a sound's own on the stack is put after it and taken off again
        covered = covered + [(last + 4, last + 8)] + [(h + 0x6F, h + 0x70) for h in r.anim.holders]   # and a name's end, written as it is read
        stray = [i for i in r.watch.written if not any(a <= i < b for a, b in covered)]
        used = block_compare.used_blocks(o.u32, r.heap) if stray else []
        for i in stray:
            for a, n in used:
                if a <= i < a + n:
                    raise AssertionError('rtb %s: the original wrote %08x (+%x of a block of %x, first word %08x), which the state '
                                         'does not cover' % (verb, i, i - a, n, o.u32(a)))

    def _watched(self, verb, regions, call, covers):
        """`call` on made-up objects; every byte of `regions` it changed is in what `covers` gives afterwards."""
        was = [bytes(self.o.o.read(a, n)) for a, n in regions]
        got, _ = self.r._in_heap(call)
        covered = covers()
        for (a, n), old in zip(regions, was):
            new = bytes(self.o.o.read(a, n))
            if new != old:
                for i in range(n):
                    if new[i] != old[i] and not any(x <= a + i < y for x, y in covered):
                        raise AssertionError('rtb %s: the original wrote +%x of the object at %08x, which the state does not cover' % (verb, i, a))
        self._stray(verb, covered)
        return got

    # --- the work ---
    def _new(self, w):
        import startup_render as sr
        o, kind = self.o, int(w[1], 16)
        self.r.run_inits()

        def make():
            block = o.call(NEW, [SIZES[kind]])
            if kind != 1:
                return o.call(MAKERS[kind], [block])
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + bytes.fromhex(w[3]) + b'\0')
            return o.call(MAKERS[kind], [block, self.r.anim.holders[int(w[2], 16)], TEXT], budget=sr.PREPARE_BUDGET)
        b, made = self.r._in_heap(make)
        mine = []
        out = self._states(b, mine)
        if kind != 1:
            self._note_slots(b, kind)
        else:
            self.r.anim.holders.append(o.u32(b + 0x1C))
        self.buttons.append((b, kind))
        text, covered = self._state()
        own = {b, o.u32(b + 0x14), o.u32(b + 0x44) - 8, o.u32(b + 0x50), o.u32(b + 0x58)}
        if kind == 1:   # binding its animations writes in their own blocks and in the layout's list of them: 'ranim' has those
            own_blocks = [(a, a + n) for a, n in made if a in own]
            covered += [(i, i + 1) for i in self.r.watch.written if not any(a <= i < z for a, z in own_blocks)]
        self._stray('new', covered + mine)
        return '%x' % b + out + text

    def _map(self, w):
        """The dungeon map: its floors' buttons 0x100 apart after it, each one's input object at its end."""
        o, x = self.o, [int(v, 16) for v in w[1:]]
        floors, inputs = [MAP + 0x500 + 0x100 * i for i in range(4)], [MAP + 0x5E0 + 0x100 * i for i in range(4)]
        o.o.write(MAP, bytes(0x900))
        for i in range(4):
            o.put(MAP + 0x108 + 4 * i, 0 if x[2] == 1 and i == 2 else floors[i])
            o.put(floors[i] + 0x14, 0 if x[2] == 2 and i == 1 else inputs[i])
            o.o.write(inputs[i] + 0x16, struct.pack('<H', 0xFFFF >> i))
        for i in range(2):
            o.put(MAP + 0x11C + 4 * i, 0 if x[2] == 3 + i else self.buttons[x[i]][0])

        def covers():
            return self._state()[1] + [(MAP + 0x44C, MAP + 0x44D)] + [(a + 0xB5, a + 0xB6) for a in floors] + [(a + 0x16, a + 0x18) for a in inputs]
        self._watched('dmap', [(MAP, 0x900)], lambda: o.call(REFUSE, [MAP]), covers)
        return '%x' % self.b(MAP + 0x44C) + ''.join(',%x,%x' % (self.b(a + 0xB5), self.h(i + 0x16)) for a, i in zip(floors, inputs)) + self._state()[0]

    def _pin(self, w):
        o, x = self.o, [int(v, 16) for v in w[1:]]
        holder, i = self.r.anim.holders[x[0]], PIN + 0x100
        o.o.write(PIN, bytes(0x120))
        o.put(PIN + 0x14, 0 if x[3] else i)
        o.put(PIN + 0x1C, holder)
        o.o.write(PIN + 0x38, struct.pack('<hhfI', 2, 1, 0.0, holder))
        o.o.write(i, struct.pack('<IIIIIbxH', 0, 1, 5, 0, 0, 0, x[1]))
        pane = o.u32(o.u32(holder) + 0x10) if x[2] else 0
        o.put(PIN + 0xA0, pane)
        covers = lambda: self._state()[1] + [(PIN + 0x38, PIN + 0x44), (i + 4, i + 0xC), (i + 0x16, i + 0x18)]
        self._watched('pin', [(PIN, 0x120)], lambda: o.call(STAND_L, [PIN]), covers)
        return self.r.anim._play(PIN + 0x38, []) + ',%x,%x,%x' % (o.u32(i + 4) == pane, o.u32(i + 8), self.h(i + 0x16)) + self._state()[0]

    # --- a node's others ---
    def _others(self, verb, w):
        o, u, nodes = self.o, self.o.u32, self.r.anim.nodes
        x = int(w[1], 16)
        if verb == 'others':
            self.owner, _ = self.r._in_heap(lambda: o.call(OTHERS, [o.call(NEW, [0xC8])]))
            o.put(self.owner + 0x10, nodes[x] if x < len(nodes) else 0)
        elif verb == 'oin':
            self.byte(self.owner + 0xC4, x)
        n, lists = self.owner, [a for a in nodes if u(a) == 0x006EB32C]

        def covers():
            return self._state()[1] + [(n + 0x38, n + 0x3C), (n + 0x44, n + 0xC4)] + [(a + 0x48, a + 0x54) for a in lists]
        if verb in ('oadd', 'orem'):
            self._watched(verb, [], lambda: o.call(ADD_OTHER if verb == 'oadd' else REMOVE_OTHER, [n, nodes[x]]), covers)
        name = lambda a: nodes.index(a) if a in nodes else 0xFF
        count = u(n + 0x38)
        out = '%x' % self.b(n + 0xC4) + ';%x' % count + ''.join(',%x' % name(u(n + 0x44 + 4 * i)) for i in range(count))
        for a in lists:
            out += ';l%x' % u(a + 0x50)
            at = u(a + 0x4C)
            while at != a + 0x48:
                out += ',%x' % name(at - 4)
                at = u(at + 4)
        return out + ''.join(',%x' % (name(u(a + 0x10)) if u(a + 0x10) else 0xEE) for a in nodes)

    # --- the fissures' marks ---
    def _mesh(self, i):
        return MESHES + MESH_SIZE * i

    def _marks_new(self, w):
        o = self.o
        o.call(ORIGIN, [])
        o.o.write(MARKS, bytes(MARKS_SIZE))
        for s in range(2):
            n = int(w[1 + s], 16)
            o.o.write(MARKS + 0x1C + 0x14 * s, struct.pack('<5I', n, 2, MARKS + 0x28 + 0x14 * s, *(self._mesh(2 * s + k) if k < n else 0 for k in range(2))))
        for i in range(4):
            o.o.write(self._mesh(i), bytes(MESH_SIZE))
            o.call(VERTEX, [self._mesh(i) + 0xE48])
            for k in range(12):
                o.call(LOAD_ARRAY, [self._mesh(i) + 0xE48 + 0x160 + 0x70 * k])
        used = MARKS + 0x44
        o.o.write(used, struct.pack('<6I', used, used, 0, MARKS + 0x5C, 0, NUM_MARKS))
        for i in range(NUM_MARKS):
            o.put(MARKS + 0x5C + MARK_SIZE * i, MARKS + 0x5C + MARK_SIZE * (i + 1) if i + 1 < NUM_MARKS else 0)
        o.o.write(MARKS + COLOR_SYMBOL, struct.pack('<4BI', 0, 1, 2, 0xFF, 0))
        o.o.write(MARKS + 0x28DC, struct.pack('<8f', *[1.0] * 8))
        o.o.write(MARKS + 0x2A00, struct.pack('<ffI', 0.0, 1.0, 0))

    def _marks_state(self):
        o, u = self.o, self.o.u32
        out, head = '%x,%x' % (u(MARKS + 0x2A08), u(MARKS + 0x4C)), MARKS + 0x44
        at, n = u(head + 4), 0
        while at != head and n < 200:
            m = at - 0x4C
            out += ';%x' % ((m - MARKS - 0x5C) // MARK_SIZE) + self._words(m, 19)
            at, n = u(at + 4), n + 1
        out += ';f'
        at, n = u(head + 0xC), 0
        while at and n < 200:
            out += ',%x' % ((at - MARKS - 0x5C) // MARK_SIZE)
            at, n = u(at), n + 1
        out += ';c' + self._words(MARKS + 0x28DC, 8) + self._words(MARKS + 0x2A00, 2)
        for i in range(4):
            m, v = self._mesh(i), self._mesh(i) + 0xE48
            out += ';q%x,%x' % (u(m + 0x15DC), u(m + 0x15E4)) + crc(bytes(o.o.read(m, 0x828))) + crc(bytes(o.o.read(v, 0x6A0)))
            for r in range(12):
                c = v + 0x6A0 + 0x14 * r
                out += ',%x' % self.b(c) + (self._words(c + 4, 4) if self.b(c) or r == 2 else '')
        return out

    def _marks(self, verb, w):
        o, x = self.o, [int(v, 16) for v in w[1:] if all(c in '0123456789abcdef' for c in v)]
        if verb == 'mnew':
            self._marks_new(w)
            return self._marks_state()
        if verb == 'mset':
            at = {'phase': 0x2A00, 'blend': 0x2A04, 'count': 0x4C, 'nofree': 0x50}.get(w[1])
            v = int(w[2], 16)
            if w[1] == 'symbol':
                self.byte(MARKS + COLOR_SYMBOL + 2, v)
            elif w[1] == 'gone':
                o.put(MARKS + 0x28 + 0x14 * (v >> 1) + 4 * (v & 1), 0)
            else:
                o.put(MARKS + at, v)
            return '-'
        if verb == 'mquads':
            o.put(self._mesh(x[0]) + 0x15E4, x[1])
            return '-'

        def act():
            if verb == 'madd':
                o.o.write(POINT, struct.pack('<2I', x[0], x[1]))
                o.call(MADD, [MARKS, POINT, x[2]])
            elif verb in ('marray', 'mconst'):
                o.o.write(TEXT, struct.pack('<4BI', 0, 1, x[1], 0xFF, 0))
                if verb == 'marray':
                    o.call(ARRAY, [self._mesh(x[0]) + 0xE48, TEXT, 0x20000000, 11])
                else:
                    o.o.write(POINT, struct.pack('<4I', *x[3:7]))
                    o.call(CONSTANT, [self._mesh(x[0]) + 0xE48, TEXT, x[2], POINT])
            else:
                o.call({'mclear': MCLEAR, 'mbuild': MBUILD, 'mstep': MSTEP}[verb], [MARKS])
        past = [(MESHES, MESHES + 4 * MESH_SIZE)] if verb == 'mconst' and x[1] >= 12 else []   # past the object: ours stops
        covers = lambda: past + [(MARKS + 0x44, MARKS + 0x54), (MARKS + 0x5C, MARKS + 0x5C + MARK_SIZE * NUM_MARKS), (MARKS + 0x28DC, MARKS + 0x28FC),
                          (MARKS + 0x2A00, MARKS + 0x2A0C)] + [
            (self._mesh(i) + a, self._mesh(i) + b) for i in range(4) for a, b in ((0, 0x828), (0xE48, 0x15D8), (0x15DC, 0x15E0), (0x15E4, 0x15E8))]
        self._watched(verb, [(MARKS, MARKS_SIZE), (MESHES, 4 * MESH_SIZE)], act, covers)
        return self._marks_state()

    def op(self, w):
        o, u, verb = self.o, self.o.u32, w[0]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        self.notes = ''
        if verb == 'new':
            return self._new(w), [], False
        if verb == 'busy':
            self.busy = x(1)
            return '-', [], False
        if verb in ('others', 'oadd', 'orem', 'oin'):
            return self._others(verb, w), [], False
        if verb == 'dmap':
            return self._map(w), [], False
        if verb == 'pin':
            return self._pin(w), [], False
        if verb[0] == 'm':
            return self._marks(verb, w), [], False
        b, kind = self.buttons[x(1)]
        i, m, log = u(b + 0x14), b + 0x38, ['']
        if verb in ('bare', 'in', 'field', 'log', 'put'):
            if verb == 'bare':
                o.put(b + 0x1C, 0)
            elif verb == 'log':
                o.o.write(LOGGER, bytes(0x40))
                o.put(b + 0x48, LOGGER)
            elif verb == 'put':
                s = x(2) if len(w) > 2 else 3
                o.o.write(b + 0xD, bytes([s, s]))
            elif verb == 'field':
                if x(2) in (0x60, 0x62):
                    o.o.write(b + x(2), struct.pack('<H', x(3)))
                elif x(2) in (0x68, 0x6C):
                    o.put(b + x(2), x(3) if x(2) == 0x6C else self.r.anim.holders[x(3)])
                else:
                    self.byte(b + x(2), x(3))
            elif x(2) == 0xFFFFFFFF:
                o.put(b + 0x14, 0)
            else:
                o.o.write(i + 0x16, struct.pack('<H', x(2)))
                o.put(i + 8, x(3))
            return '-', [], False

        def act():
            if verb == 'over':
                h = self.r.anim.holders[x(2)]
                o.put(b + 0x1C, h)
                o.call(*((0x002C00C0, [b]) if kind == 0 else (0x002C00D4, [i, b, h])))
            elif verb == 'to':
                o.call(CHANGE[kind], [m, x(2)])
            elif verb == 'exec':
                self.byte(m + 4, x(3))
                o.call(u(u(b + 0x54) + 8 * x(2)), [b])
            elif verb == 'call':
                got = o.call(u(u(b) + x(2)), [b])
                return got if x(2) == 0x54 else 0
            elif verb == 'do':
                o.call(x(2), [b, x(3)])
            elif verb == 'speed':
                o.call(SET_SPEED, [b + 0x60], floats=[x(2)])
            elif verb == 'steps':
                for _ in range(x(2)):
                    o.call(u(u(b) + 0xC), [b])
                    o.call(u(u(b) + 8), [b])
                    log[0] += self.notes + self._state()[0]
                    self.notes = ''
            elif verb == 'finger':
                pane = u(i + 4)
                at = [u(pane + 0x54), u(pane + 0x64)] if x(2) == 1 and pane else [0x461C4000] * 2   # its middle, or 10000 each way
                o.o.write(POINT, struct.pack('<2I', *at))
                return o.call(FINGER, [i, x(2) != 0, x(3), POINT]) & 0xFF
            elif verb == 'pad':
                o.o.write(PAD, bytes(0x180))
                o.put(PAD, x(2)), o.put(PAD + 0x10C, x(3))
                return o.call(SHORTCUT, [i, PAD]) & 0xFF
            return 0
        got, _ = self.r._in_heap(act)
        text, covered = self._state()
        self._stray(verb, covered)
        return '%x' % (got or 0) + log[0] + self.notes + text, [], False
