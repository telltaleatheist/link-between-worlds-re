"""The faders' ops (docs/render-task.md, "A fader's calc"), run after startup_render.py's 'rtask'. The tasks they make are
FaderNone (its factory 0x0068828C, its slots sead's own or empty), numbered in the order made; '-' is none. Every call of
such a task's slots is logged: p and d its pauses with the argument, x its exit, a and b its attaches, e and f its
detaches, n the event it is told of (+0x38) with its kind, s the step it is told of (+0x5C).

  'fk p k'           a task made at once (0x0049D4A8) under task p, task k's holder (+0xF8) in the argument's +0x70
  'fs i a b c d e f g'   task i's state (+0x6C), +0x1D4, +0x1D8, +0x1DC, +0x1E0, +0x1E8 and +0x1E9 set
  'fo i a b'         task i's +0x70 and +0xF4 set to tasks a and b
  'ff i v', 'f60 i v'   task i's +0x30, and its state byte in the manager (+0x60)
  'fc i'             task i's calc (0x0048DD08)
  'fr i k'           a task asked for (0x0049DBDC) with task i as the argument's fader and task k's holder in its +0x70
  'fb'               the manager's beforeCalc (0x0049D1E8)
  'fst i s'          0x0049DA04: task i to state s
  'fdrop'            the pool's first request (main's, for the root task) put back among its free ones
  'fhand k how'      task k's holder told no one (how 0), or its handler clears the slot's flag (1) or list (2) first
  'fslot k f l'      task k's holder's flag set to f, and its list cleared when l is 0
  'fempty'           the pool's free requests lost
  'fcl i'            task i's calc with the manager's lock held by another thread: whether the lock is as it was, first
  'fpool n'          the count of the pool's requests set to n
  'fset r'           the fader set made (0x0014A250) and filled from its table; with no r, FaderNone in place of the three
                     faders with layouts, which need the game's interface set up ('rgui 0 1')
  'ftake i'          the set's task i numbered with the made ones; its own slots' calls are not logged
  'fsbusy i v'       its task i's +0x1E9 set to v; 'fsnone i': that place emptied; 'fslist n': its list's count
  'fg k'             task k's slot +0x60 (0x0048DBB0): its step counted, a frame's worth
  'fsslot i 58'      the set's task i's slot +0x58; 'fsslot i 5c v': its slot +0x5C with the word v. Its step
  'fsslot i 18'      its slot +0x18 with 1; 'fscap i s': its capture's slot s, of a mosaic; 'fnull k': whether the null
                     fader's slot +0x50 gives a node for k
  'frun k n'         n frames of task k: its step counted (slot +0x60), its calc (0x0048DD08), and the two loading icons
                     stepped as the game UI's frame does (0x0012E878): each frame that changed the task's state or an icon's
  'ftrees'           the render task's first node, then the nodes the tasks' slots attach to
  'fcall a'          the function a of the game UI for its icon (0x0051E548, 0x0051E57C, 0x0012E85C, 0x0012E7BC), or the
                     icon's own 0x0012C790
  'ficon w s n'      the loading icon of the set's first fader (w l) or of the game UI (w u): its state set to s and its next to n;
                     '-': gone; without them as it is. Both
  'fsgo i v'         0x0014A354 for task i, the framework's +0x168 set to v first: what it gives, that word and every
                     task's three steps

'fk', 'fc', 'fr', 'fb' and 'fst' answer with every task's words, holder and nodes ('x': gone), the pool's requests with
their events' slots, and the manager's lists.
"""
import struct

import startup_scene

OPS = ('fk', 'fs', 'fo', 'ff', 'f60', 'fc', 'fr', 'fb', 'fst', 'fdrop', 'fhand', 'fslot', 'fempty', 'fcl', 'fpool', 'fset', 'ftake', 'fsbusy', 'fsnone', 'fslist', 'fsgo', 'fg', 'fsslot', 'ficon', 'fscap', 'fnull', 'frun', 'fcall', 'ftrees')
FRAMEWORK_SCENE = 0x168
FACTORY_NONE, FADER_TABLE = 0x0068828C, 0x00796774
CREATE, REQUEST, BEFORE, STATE, CALC = 0x0049D4A8, 0x0049DBDC, 0x0049D1E8, 0x0049DA04, 0x0048DD08
MAKE_SET, FADERS, START = 0x0014A250, 0x00712450, 0x0014A354
TOLD = 0x0048D934
SET_ARG, ERASE = 0x0049FA78, 0x0010F1F8
STAND_INS = (0, 2, 3)
BUDGET = 20_000_000
# FaderNone's slots: the function, its letter, and the argument logged (none, r1, or the word or byte r1 points at)
SLOTS = {0x0048E0B0: ('p', 'r'), 0x0025D858: ('d', 'r'), 0x0049FA68: ('x', ''), 0x0048D960: ('a', ''),
         0x0025D84C: ('b', ''), 0x0048D9C8: ('e', ''), 0x0025D850: ('f', ''), 0x0049FA70: ('n', 'b'),
         0x0048D8C8: ('s', 'w'), 0x0048DD04: ('t', '')}
RENDER_TASK = 0x00712F70
UI, ICON, VISIBLE = 0x0070B800, 0x1848, 0x0051E300


class FadeOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.made, self.dead, self.hooks, self.touch, self.quiet = [], [], [], {}, set()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.made, self.dead, self.hooks, self.touch, self.quiet = [], [], [], {}, set()

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.o

        def called(uc, pc, size, user):
            t, a = o.reg(0), o.reg(1)
            i = self.index(t)
            if i in ('-', '?') or t in self.quiet:
                return
            letter, how = SLOTS[pc]
            v = {'': '', 'r': '%x' % a}.get(how)
            if how == 'b':
                v = '%x' % o.o.read(a + 4, 1)[0]
            elif how == 'w':
                v = '%x' % o.u32(a)
            o.calls.append('F%s:%s%s' % (i, letter, v))
            if letter == 'x':
                self.dead[int(i, 16)] = True
        def told(uc, pc, size, user):
            t = o.reg(0)
            how = self.touch.get(t)
            if how == 1:
                o.o.write(t + 0xF8 + 0x38, bytes(1))
            elif how == 2:
                o.put(t + 0xF8 + 0x1C, 0)
        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, told, None, TOLD, TOLD))
        for a in SLOTS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, called, None, a, a))

    def index(self, p):
        if not p:
            return '-'
        for i in range(len(self.made) - 1, -1, -1):
            if self.made[i] == p:
                return '%x' % i
        return '?'

    def at(self, w):
        return 0 if w == '-' else self.made[int(w, 16)]

    def _made(self, t):
        if t and self.index(t) == '?' or t and self.dead[int(self.index(t), 16)]:
            self.made.append(t)
            self.dead.append(False)

    def _arg(self, parent, fader, linked):
        o, a = self.o, startup_scene.CTX + 0x40
        o.call(SET_ARG, [a])
        o.o.write(a, bytes([2]))
        o.put(a + 4, FACTORY_NONE)
        o.o.write(a + 8, struct.pack('<2I', self.r.heap, 0x1000))
        for i in range(1, 4):
            o.o.write(a + 8 + 0x14 * i + 0x12, bytes([1]))
        o.put(a + 0x5C, parent)
        o.put(a + 0x64, fader)
        o.put(a + 0x70, linked + 0xF8 if linked else 0)
        return a

    def state(self):
        u, o = self.o.u32, self.o.o
        tm = self.r._tm()
        pool = u(tm + 0x8C)
        buf, cap = u(pool + 0x10), u(pool + 0x14)
        events = {buf + 0x9C * i + 0x88: '%x' % i for i in range(cap)}
        events[0] = '-'
        out = ''
        for i, t in enumerate(self.made):
            if self.dead[i]:
                out += ';x'
                continue
            b = lambda at: '%x' % o.read(t + at, 1)[0]
            above = u(t + 0x10)
            f = ['%x' % u(t + 0x30), b(0x60), self.index(u(above + 0x10) if above else 0), b(0x6C), self.index(u(t + 0x70)),
                 self.index(u(t + 0xF4))] + ['%x' % u(t + at) for at in (0x1D4, 0x1D8, 0x1DC, 0x1E0, 0x1E4)]
            f += [b(0x1E8), b(0x1E9), b(0xF8 + 0x38), events.get(u(t + 0xF8 + 0x1C), '?'), b(0x74),
                  self.index(u(t + 0x74 + 0x64)), self.r._node(t + 0x134), self.r._node(t + 0x184)]
            out += ';' + ','.join(f)
        free, r = 0, u(pool + 0xC)
        while r:
            free, r = free + 1, u(r)
        out += ';P%x,%x' % (u(pool + 8), free)
        n = u(pool + 4)
        while n != pool:
            r = n - 0x94
            out += ',%x:%s:%x' % ((r - buf) // 0x9C, self.index(u(r)), u(r + 0x90))
            n = u(n + 4)
        return out + ';L%x,%x,%x;' % tuple(u(tm + at) for at in (0x34, 0x4C, 0x70)) + self.r._node(tm + 0x130)

    def op(self, kind, words):
        o, tm = self.o, self.r._tm()
        if not self.hooks:
            self._install()
        x = lambda i: int(words[i], 16)
        if kind == 'fk':
            # the task is known by its address before its slots run: the factory's result, seen at the state's change
            from unicorn import UC_HOOK_CODE
            h = o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: self._made(o.reg(1)), None, STATE, STATE)
            try:
                got = o.call(CREATE, [tm, self._arg(self.at(words[0]), 0, self.at(words[1]))], budget=BUDGET)
            finally:
                o.uc.hook_del(h)
            return '%x' % got + self.state()
        if kind == 'fs':
            t = self.at(words[0])
            o.o.write(t + 0x6C, bytes([x(1)]))
            o.o.write(t + 0x1D4, struct.pack('<4I', x(2), x(3), x(4), x(5)))
            o.o.write(t + 0x1E8, bytes([x(6), x(7)]))
            return '-'
        if kind == 'fo':
            t = self.at(words[0])
            o.put(t + 0x70, self.at(words[1]))
            o.put(t + 0xF4, self.at(words[2]))
            return '-'
        if kind == 'ff':
            o.put(self.at(words[0]) + 0x30, x(1))
            return '-'
        if kind == 'f60':
            o.o.write(self.at(words[0]) + 0x60, bytes([x(1)]))
            return '-'
        if kind == 'fc':
            o.call(CALC, [self.at(words[0])], budget=BUDGET)
            return self.state()
        if kind == 'fg':
            t = self.at(words[0])
            o.call(o.u32(o.u32(t) + 0x60), [t], budget=BUDGET)
            return self.state()
        if kind == 'fr':
            return '%x' % o.call(REQUEST, [tm, self._arg(0, self.at(words[0]), self.at(words[1]))], budget=BUDGET) + self.state()
        if kind == 'fb':
            o.call(BEFORE, [tm], budget=BUDGET)
            pool = o.u32(tm + 0x8C)
            if o.u32(pool + 8):
                self._made(o.u32(o.u32(pool + 4) - 0x94))
            return self.state()
        if kind == 'fst':
            return '%x' % (o.call(STATE, [tm, self.at(words[0]), x(1)], budget=BUDGET) & 0xFF) + self.state()
        if kind == 'fdrop':
            pool = o.u32(tm + 0x8C)
            n = o.u32(pool + 4)
            o.call(ERASE, [n])
            o.put(pool + 8, o.u32(pool + 8) - 1)
            o.put(n - 0x94, o.u32(pool + 0xC))
            o.put(pool + 0xC, n - 0x94)
            return '-'
        if kind == 'fhand':
            t = self.at(words[0])
            if x(1):
                self.touch[t] = x(1)
            else:
                o.put(t + 0xF8 + 0x20, 0)
            return '-'
        if kind == 'fslot':
            t = self.at(words[0])
            o.o.write(t + 0xF8 + 0x38, bytes([x(1)]))
            if not x(2):
                o.put(t + 0xF8 + 0x1C, 0)
            return '-'
        if kind == 'fempty':
            o.put(o.u32(tm + 0x8C) + 0xC, 0)
            return '-'
        if kind == 'fcl':
            lock, held = tm + 4 + 0x10, struct.pack('<iIi', -1, 0x1000, 0)
            before = bytes(o.o.read(lock, 12))
            o.o.write(lock, held)
            o.call(CALC, [self.at(words[0])], budget=BUDGET)
            same = bytes(o.o.read(lock, 12)) == held
            o.o.write(lock, before)
            return '%x' % same + self.state()
        if kind == 'fpool':
            o.put(o.u32(tm + 0x8C) + 8, x(0))
            return '-'
        if kind == 'fset':
            real = words and x(0)

            def make():
                s = o.call(MAKE_SET, [0], budget=BUDGET)
                for i in range(15):
                    factory = FACTORY_NONE if i in STAND_INS and not real else o.u32(FADER_TABLE + 8 * i + 4)
                    o.o.write(startup_scene.MAKE, struct.pack('<6I', self.r.heap, 0, 0, 0, 0, 0))
                    o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, tm, 0x1234))
                    o.put(s + 0x10 + 4 * i, o.call(factory, [startup_scene.CTX], budget=BUDGET))
                return s
            s, _ = self.r._in_heap(make)
            return ','.join('%x' % o.u32(s + 0x10 + 4 * i) for i in range(15))
        if kind == 'frun':
            t, out, last = self.at(words[0]), '', ''
            icons = o.u32(o.u32(o.u32(FADERS) + 0x10) + 0x1EC), o.u32(o.u32(UI) + ICON)
            for i in range(x(1)):
                o.call(o.u32(o.u32(t) + 0x60), [t], budget=BUDGET)
                o.call(CALC, [t], budget=BUDGET)
                now = ''
                for n in icons:
                    if n:
                        if o.call(VISIBLE, [n]):
                            o.call(o.u32(o.u32(n) + 0xC), [n], budget=BUDGET)
                        o.call(o.u32(o.u32(n) + 8), [n], budget=BUDGET)
                    now += '%x,%x,%x;' % (*o.o.read(n + 0xD, 2), o.u32(n + 0x18)) if n else '-;'
                now += '%x' % o.o.read(t + 0x1E9, 1)[0]
                if now != last:
                    out += '%x:%s ' % (i, now)
                last = now
            return out + self.state()
        if kind == 'fcall':
            f, ui = x(0), o.u32(UI)
            got = o.call(f, [o.u32(ui + ICON) if f == 0x0012C790 else ui], budget=BUDGET)
            return '%x' % (got if f in (0x0051E548, 0x0051E57C) else 0)
        if kind == 'ftrees':
            return self.r._node(o.u32(RENDER_TASK) + 0x6C) + ';' + self.r._trees()
        if kind == 'fnull':
            t = o.u32(tm + 0x28)
            return '%x' % (o.call(o.u32(o.u32(t) + 0x50), [t, x(0)]) != 0)
        s = o.u32(FADERS)
        if kind == 'fscap':
            c = o.u32(o.u32(s + 0x10 + 4 * x(0)) + 0x1EC)
            o.call(o.u32(o.u32(c) + x(1)), [c, 0, 0, 0], budget=BUDGET)
            return '-'
        if kind == 'ftake':
            t = o.u32(s + 0x10 + 4 * x(0))
            self.quiet.add(t)
            self._made(t)
            return '-'
        if kind == 'fsbusy':
            o.o.write(o.u32(s + 0x10 + 4 * x(0)) + 0x1E9, bytes([x(1)]))
            return '-'
        if kind == 'fsslot':
            t, a = o.u32(s + 0x10 + 4 * x(0)), []
            if words[1] == '18':
                a = [1]
            if words[1] == '5c':
                o.put(startup_scene.CTX, x(2))
                a = [startup_scene.CTX]
            o.call(o.u32(o.u32(t) + x(1)), [t] + a, budget=BUDGET)
            return '%x' % o.u32(t + 0x1D4)
        if kind == 'ficon':
            at = o.u32(UI) + ICON if words[0] == 'u' else o.u32(s + 0x10) + 0x1EC
            if words[1:] == ['-']:
                o.put(at, 0)
            n = o.u32(at)
            if n and len(words) > 2:
                o.o.write(n + 0xD, bytes([x(1), x(2)]))
            return '%x,%x' % tuple(o.o.read(n + 0xD, 2)) if n else '-'
        if kind == 'fsnone':
            o.put(s + 0x10 + 4 * x(0), 0)
            return '-'
        if kind == 'fslist':
            o.put(s + 0x54, x(0))
            return '-'
        if kind == 'fsgo':
            fw = o.u32(tm + 0x20)
            o.put(fw + FRAMEWORK_SCENE, x(1))
            out = '%x' % o.call(START, [s, x(0)], budget=BUDGET) + ',%x' % o.u32(fw + FRAMEWORK_SCENE)
            for i in range(15):
                t = o.u32(s + 0x10 + 4 * i)
                out += ';' + ','.join('%x' % o.u32(t + at) for at in (0x1D8, 0x1DC, 0x1E0))
                if o.u32(t) == 0x006E8994:   # LoadingFader's machine at +0x210: its state and the one before
                    out += ',%x,%x' % (o.o.read(t + 0x214, 1)[0], o.o.read(t + 0x215, 1)[0])
            return out
        raise ValueError(kind)
