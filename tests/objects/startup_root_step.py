"""The root task's step each frame (0x004EC9F8: the engine singleton's 0x0014AC44 and the sound system's 0x004E9A68;
docs/startup-world.md, "The root task's step", and docs/sound.md, "The pause"); root_step_ops.h is our side. Every value
is a hexadecimal word.

  'rkput what v ...'  a field set: trig what the input's fourth wrapper says was just pressed (its hold is 'rzput hold');
                      s10 the word that keeps the soft reset off (0x00712588's +0x10); e25 the engine's +0x25; busy the
                      Save thread's state; home a b the HOME button's sign's state and next one; pool +0x3C's +0x34;
                      players the archive player's count; buses how many aux buses; count a n how many a list says it has,
                      whatever is in it: a 0 the tracked sounds in use, 1 the actors' sound objects in use, 2 the first
                      of those's sounds, 3 the second music machine's first list
  'rknull what'       a pointer taken away: engine, sound, save, input, small (0x00712588), screens (0x0070B800), thread
                      (the engine's Save thread), home, link (0x0070FB60), race, players, buses, bus0, bus1, owner0,
                      frame0 (bus 0's owner's framework part), engine3d (+0x34's +0x18), listener (its +0x10), first and
                      second (its two Floats6), handle (the first tracked sound's)
  'rkrace k lo hi n s'
                      the object at 0x0070D858 made by its constructor (0x00172828): race k with +0x2C0 hi:lo and +0x2C8 n; with
                      s, a stand-in for what each race runs as it ends, noted as 'race:<which>,<how>'
  'rkstep w'          a step: 0 the engine's, 1 the sound system's, 2 the root task's; the state after it
  'rkrend h'          the race ended as h (0x00172018)
  'rkmove r'          bus 0's running holders moved to its waiting list (0x0048C990), with r each giving its buffer back
"""
import struct

import startup_soundcmd as snd

OPS = ('rkput', 'rknull', 'rkrace', 'rkstep', 'rkmove', 'rkrend')
ENGINE, SMALL, SAVE, INPUT, SCREENS = 0x00712468, 0x00712588, 0x00711DE8, 0x007124F0, 0x0070B800
ENGINE_STEP, SOUND_STEP, ROOT_STEP, MOVE, MAKE_RACE, END_RACE = \
    0x0014AC44, 0x004E9A68, 0x004EC9F8, 0x0048C990, 0x00172828, 0x00172018
BUFFER = 0x08        # a holder's work buffer
SLOT_RACE = 23   # the stub for the races' ends (arm_original's stub slots)
RACE_VTABLES = snd.AT + 0x1FC0
FIELDS = (0x2C8, 0x2B4, 0x2D8, 0x2DC)


class RootStepOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def sound_state(self):
        o, u, b = self.o, self.o.u32, self.b
        s = u(snd.SOUND_PTR)
        if not s:
            return '-'
        h = lambda *v: ','.join('%x' % x for x in v)
        out = h(u(s + 0x60), b(s + 0x81))
        if u(s + 0x24):
            out += ';p' + h(b(u(s + 0x24) + 0x148))
        if u(s + 0x3C):
            out += ';t' + h(b(u(s + 0x3C) + 0x34)) + ''.join(',%x' % b(e + 0x10C)
                                                                   for e in o.scmd.members(u(s + 0x3C) + 0x24))
        part30, m1 = u(s + 0x30), u(s + 0x50)
        holders = [u(m1 + 0x68), u(m1 + 0x70)]
        if part30 and u(part30 + 0x18):
            for i in range(2):
                bus = u(u(part30 + 0x18) + 4 * i)
                if not bus:
                    continue
                out += ';b' + h(b(bus + 0x3C))
                for head in (0xC, 0x1C, 0x2C):
                    out += ',%x:' % u(bus + head + 8) + ''.join('%x' % holders.index(x) for x in self._nodes(bus + head))
        out += ';' + ''.join('%x' % bool(x and u(x + BUFFER)) for x in holders)
        part34 = u(s + 0x34)
        if part34:
            out += ';d' + h(b(part34 + 0xA0))
            if u(part34 + 0x18):
                out += h(b(u(part34 + 0x18) + 0x48))
            if u(part34 + 0x10):
                out += ''.join(',%x' % u(u(part34 + 0x10) + 0x48 + 4 * i) for i in range(6))
        return out

    def _nodes(self, head):
        """The holders of a bus's list, by their nodes (+0x10)."""
        u, n, out = self.o.u32, self.o.u32(head + 4), []
        while n != head and n and len(out) < 8:
            out.append(n - 0x10)
            n = u(n + 4)
        return out

    def race_state(self):
        u, p = self.o.u32, self.o.u32(snd.RACE_PTR)
        if not p:
            return '-'
        return ','.join('%x' % v for v in [self.b(p + 0x70), u(p + 0x2C0), u(p + 0x2C4), self.b(p + 0x2D4)] +
                        [u(p + a) for a in FIELDS])

    def state(self):
        e = self.o.u32(ENGINE)
        return '%s|%s|%s' % ('%x' % self.o.u32(e + 0x10) if e else '-', self.sound_state(), self.race_state())

    def _null(self, what):
        o, u, s = self.o, self.o.u32, self.o.u32(snd.SOUND_PTR)
        globals_ = {'engine': ENGINE, 'sound': snd.SOUND_PTR, 'save': SAVE, 'input': INPUT, 'small': SMALL,
                    'screens': SCREENS, 'link': snd.LINK_PTR, 'race': snd.RACE_PTR}
        if what in globals_:
            return globals_[what]
        if what == 'thread':
            return u(ENGINE) + 0x112C
        if what == 'home':
            return u(SCREENS) + 0x1844
        if what == 'players':
            return u(s + 0x24) + 0x20
        if what == 'handle':
            return o.scmd.members(u(s + 0x3C) + 0x24)[0] + 0x24
        bus = lambda i: u(u(u(s + 0x30) + 0x18) + 4 * i)
        if what == 'buses':
            return u(s + 0x30) + 0x18
        if what in ('bus0', 'bus1'):
            return u(u(s + 0x30) + 0x18) + 4 * int(what[3])
        if what == 'owner0':
            return bus(0) + 4
        if what == 'frame0':
            return u(bus(0) + 4) + 0x14
        return u(s + 0x34) + {'engine3d': 0x18, 'listener': 0x10, 'first': 0x1C, 'second': 0x20}[what]

    def _race_end(self, uc, pc, size, user):   # (the delegate, how)
        o = self.o
        o.calls.append('race:%x,%x' % ((o.reg(0) - snd.RACE - 0x224) // 0x10, o.reg(1)))

    def op(self, kind, words):
        o, u = self.o, self.o.u32
        x = [int(w, 16) for w in words] if kind not in ('rkput', 'rknull') else []
        none = ([], False)
        if kind == 'rkput':
            v = [int(w, 16) for w in words[1:]]
            byte = lambda at, value: o.o.write(at, bytes([value & 0xFF]))
            what = words[0]
            if what == 'trig':
                o.put(u(INPUT) + 0x4D0, v[0])
            elif what == 's10':
                o.put(u(SMALL) + 0x10, v[0])
            elif what == 'e25':
                byte(u(ENGINE) + 0x25, v[0])
            elif what == 'busy':
                o.put(u(u(ENGINE) + 0x112C) + 0xB0, v[0])
            elif what == 'home':
                node = u(u(SCREENS) + 0x1844)
                byte(node + 0xD, v[0])
                byte(node + 0xE, v[1])
            elif what == 'pool':
                byte(u(u(snd.SOUND_PTR) + 0x3C) + 0x34, v[0])
            elif what == 'players':
                o.put(u(u(snd.SOUND_PTR) + 0x24) + 0x1C, v[0])
            elif what == 'buses':
                o.put(u(u(snd.SOUND_PTR) + 0x30) + 0x10, v[0])
            elif what == 'count':
                s = u(snd.SOUND_PTR)
                lists = [lambda: u(s + 0x3C) + 0x24, lambda: u(s + 0x38) + 0x24,
                         lambda: o.scmd.members(u(s + 0x38) + 0x24)[0] + 0x28, lambda: u(s + 0x4C) + 0x14]
                o.put(lists[v[0]]() + 8, v[1])
            else:
                raise ValueError(what)
            return ('-',) + none
        if kind == 'rknull':
            o.put(self._null(words[0]), 0)
            return ('-',) + none
        if kind == 'rkrace':
            o.o.write(snd.RACE, bytes(0x2F8))
            o.call(MAKE_RACE, [snd.RACE])
            o.o.write(snd.RACE + 0x70, bytes([x[0] & 0xFF]))
            for off, v in zip((0x2C0, 0x2C4, 0x2C8), x[1:4]):
                o.put(snd.RACE + off, v)
            o.put(snd.RACE + 0x2B4, 6)
            o.put(snd.RACE_PTR, snd.RACE)
            if x[4]:
                from unicorn import UC_HOOK_CODE
                stub = o.o.stub([snd.BX_LR], slot=SLOT_RACE)
                o.uc.hook_add(UC_HOOK_CODE, self._race_end, None, stub, stub)
                o.put(RACE_VTABLES, stub)
                for i in range(9):
                    o.put(snd.RACE + 0x224 + 0x10 * i, RACE_VTABLES)
            return ('-',) + none
        if kind == 'rkstep':
            o.scmd._library_all()
            if x[0] == 1:
                o.call(SOUND_STEP, [u(snd.SOUND_PTR)])
                return (self.state(),) + none
            self.r.first._stopping(lambda: o.call(ROOT_STEP, [0]) if x[0] == 2 else o.call(ENGINE_STEP, [u(ENGINE)]))
            return (self.state() + '|' + self.r.first.state(),) + none
        if kind == 'rkrend':
            o.call(END_RACE, [u(snd.RACE_PTR), x[0]])
            return (self.state(),) + none
        if kind == 'rkmove':
            bus = u(u(u(u(snd.SOUND_PTR) + 0x30) + 0x18))
            o.call(MOVE, [bus, bus + 0xC, bus + 0x1C, x[0]])
            return (self.state(),) + none
        raise ValueError(kind)
