"""Which reaction a hit gives an enemy, and which way (src/game/enemies/enemy_react.cpp), on the original's side of startup_run.py;
tests/objects/enemy_react_ops.cpp runs ours. The enemy is enemy_made_read.py's ('en make'). One op, 'er' and a verb; numbers are hex, a float
its bits.

  on                its own from here on: Link at 0 0 0, a view with no planes, the lights with one of them, and what is called of what
                    B7, B11, B15 and B16 port noted in the log and answered by the test
  plain a           what is at the address a is not answered any more: 0x002AF530 and 0x002AC2D4 then run, the others stop
  set o.n.v ...     its n bytes at o; 'react o.n.v ...' the same of its reactions
  link x y z a      where Link is and which way he looks; 'link none|nowhere|wayless' there is no such object, or it has no place or no angle
  view n x*4*n      the planes of the first view; 'view none' no render singleton
  light n|none|out  the light's effect; no first light; no lights
  hit w l e d m x*3 y*3 z   what its +0x43C holds: the weapon, the list, the element, the damage, the word at +0x38, the place, the way it went, its +0x00
  other ...         the same of a second one that isn't its own; 'unhit' its own is gone
  calm              it has no reactions
  turns w           the weapon of the hit is w once the guard has been shown; '-' it stays
  strikes e         the element of the blow once it is taken
  surfaces a b      what its first and its second shape are made of; '-' there is no such shape
  ask i ...         0x004FB4FC for each: 'weapon.element.damage.word38.life.most.before.59c.5a0.mode.848.894.895.4b5.state'
  way i ...         0x004FA174 for each: 'reaction.list.weapon.part.place*3.from*3.way*3.link*3.angle'
  waywith 0|1 i     the same for one with no record of a hit (0) or its own
  wait w e a b      0x004FBA3C with a and b its +0x786 and +0x788
  coming w a x y z  0x004F9880
  flash s x y z     0x0014FF58
  seen x y z r      0x0051E6D0
  take h|o f m a    0x004FC244 with its own hit or the other
  own               0x004FBF58

'ask' and 'way' answer for each: what it gave, what was called in order with what each was given, and the counters that changed. Every verb from there on
compares that, the light, and every byte of the enemy and of its parts."""
import struct

import arm_original
from enemy_made_read import BUDGET

OPS = ('er',)
AT = arm_original.HEAP + 0x3FE200   # after enemy_draw_read.py's
LINK, PLACE, ANGLE, OTHER, FROM, WHERE, WAY, LIGHT, INSTANCES, VIEW, LIGHTS_AT, SPAN = (
    AT + a for a in (0, 0x40, 0x50, 0x60, 0xB0, 0xC0, 0xD0, 0x100, 0x180, 0x300, 0x380, 0x400))
REFLECT, WAY_OF, REACTION, WAIT, OWN, TAKE, FLASH, SEEN = 0x004F9880, 0x004FA174, 0x004FB4FC, 0x004FBA3C, 0x004FBF58, 0x004FC244, 0x0014FF58, 0x0051E6D0
GUARDED, STOP_EFFECTS, TAKEN, BLOW, STOP_HURTING, SOUND = 0x002AF530, 0x002AC2D4, 0x004F5390, 0x002AFA70, 0x004FAD90, 0x0014DBF4
MAKE_LIGHT = 0x0026FCE8
LINK_PTR, VIEW_PTR, LIGHT_PTR = 0x0070FB60, 0x0070B960, 0x0070BB18
VIEWS, FIRST_LIGHT = 0x28F0, 0xF9C   # where the singletons have what is read of them
COUNTERS, COUNTER_BYTES = 0x658, 0xF0
KEPT = b''.join(struct.pack('<3I', 0x70 + i, 0x90 + i, 0x3F000000 + i) for i in range(20))   # the counters before each of 'ask'


class EnemyReactOps:
    def __init__(self, orig):
        self.orig, self.hooked, self.on = orig, False, False
        self._new()

    def _new(self):
        self.log, self.answered, self.turns, self.strikes = [], {GUARDED, STOP_EFFECTS, TAKEN, BLOW, STOP_HURTING, SOUND}, None, 0

    @property
    def me(self):
        return self.orig.enemy_made.enemy

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _whose(self, at):
        return 'h' if at == self.orig.u32(self.me + 0x43C) else 'o' if at == OTHER else '?'

    def _blow(self, at):
        b = bytes(self.orig.o.read(at, 0x44))
        return b[:0x2B].hex() + '.' + b[0x2C:].hex()

    # --- what is called ---
    def _called(self, uc, pc, size, user):
        if not self.on:
            return
        o, w, me = self.orig, self._words, self.me
        r = [o.reg(i) for i in range(4)]
        if pc == STOP_EFFECTS and r[0] == 0:
            return
        if pc in (GUARDED, STOP_EFFECTS) and pc not in self.answered:
            return
        if pc not in self.answered:
            return o._not_ported(uc, pc, size, user)
        counts = w(me + COUNTERS, 6)
        if pc == GUARDED:
            self.log.append('g%d,%s,%x' % (r[0] == me, w(r[1], 3), r[2]))
            if self.turns is not None:
                o.o.write(r[1] - 0x14 + 0x21, bytes([self.turns]))
        elif pc == STOP_EFFECTS:
            self.log.append('e%d,%s' % (r[0] == o.u32(me + 0x510), counts))
        elif pc == TAKEN:
            s0 = uc.reg_read(o.A.UC_ARM_REG_S0)
            self.log.append('t%s,%x,%s,%s,%x,%x' % (self._blow(r[0]), s0, self._whose(r[1]), w(r[2], 3), r[3] & 0xFF, o.stack(0)))
            o.o.write(r[0] + 0x25, bytes([self.strikes]))
            o.o.write(r[0], struct.pack('<3f', 7, 8, 9))
        elif pc == BLOW:
            self.log.append('b%d,%s,%x,%x,%s' % (r[0] == o.u32(me + 0x510), self._blow(r[1]), r[2], r[3], counts))
        elif pc == STOP_HURTING:
            self.log.append('h%d,%s' % (r[0] == me, counts))
        else:
            self.log.append('s%d,%s,%s,%x,%s' % (r[0] == me, o.cstr(o.u32(r[1] + 4)), w(r[2], 3), r[3], counts))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _hook(self):
        """At the first operation: the tests that never come here run as if this were not there."""
        if not self.hooked:
            from unicorn import UC_HOOK_CODE
            o = self.orig
            self.hooked = True
            for at in (GUARDED, STOP_EFFECTS, TAKEN, BLOW, STOP_HURTING, SOUND):
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._called, None, at, at))
            o.uc.ctl_flush_tb()

    # --- the operation ---
    def _call(self, at, *args, floats=()):
        o = self.orig
        return o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))

    def _after(self, answer):
        log, self.log = self.log, []
        read = self.orig.o.read
        light = '%s,%s,%s' % (read(LIGHT + 8, 1).hex(), read(LIGHT + 0x10, 2).hex(), self._words(LIGHT + 0x40, 4))
        return self.orig.life._state('%s;%s;%s' % (answer, ' '.join(log), light))

    def _hit(self, at, w):
        x = [int(v, 16) for v in w]
        write = self.orig.o.write
        write(at, struct.pack('<I', x[11]))
        write(at + 0x14, struct.pack('<3I', *x[5:8]))
        write(at + 0x20, bytes([x[1], x[0]]))
        write(at + 0x23, bytes([x[2]]) + struct.pack('<3I', *x[8:11]) + struct.pack('<H', x[3]))
        write(at + 0x38, struct.pack('<I', x[4]))

    def _asked(self, item):
        o, me = self.orig, self.me
        weapon, element, damage, word, life, most, before, how, bits, mode, m848, m894, m895, which, state = (int(v, 16) for v in item.split('.'))
        write, put, hit = o.o.write, o.put, o.u32(me + 0x43C)
        write(hit + 0x21, bytes([weapon]))
        write(hit + 0x23, bytes([element]))
        write(hit + 0x30, struct.pack('<H', damage))
        put(hit + 0x38, word)
        write(me + 0x508, struct.pack('<3H', life, most, before))
        put(me + 0x59C, how)
        put(me + 0x5A0, bits)
        write(me + 0x7FC, bytes([mode]))
        write(me + 0x848, bytes([m848]))
        write(me + 0x894, bytes([m894, m895]))
        write(me + 0x4B5, bytes([which]))
        if o.u32(me + 0x510):
            write(o.u32(me + 0x510) + 4, bytes([state]))
        write(me + COUNTERS, KEPT)
        self.log = []
        got = o.call(REACTION, [me, hit, 1], budget=BUDGET)
        now = bytes(o.o.read(me + COUNTERS, COUNTER_BYTES))
        counts = ['%x:%s' % (i, self._words(me + COUNTERS + 12 * i, 3)) for i in range(20) if now[12 * i:12 * i + 12] != KEPT[12 * i:12 * i + 12]]
        log, self.log = self.log, []
        return '%x[%s][%s]' % (got, ' '.join(log), ' '.join(counts))

    def _way(self, item, hit):
        o = self.orig
        v = [int(k, 16) for k in item.split('.')]
        write = o.o.write
        write(WHERE, struct.pack('<3I', *v[4:7]))
        write(FROM, struct.pack('<3I', *v[7:10]))
        if hit:
            write(hit + 0x24, struct.pack('<3I', *v[10:13]))
        write(PLACE, struct.pack('<3I', *v[13:16]))
        o.put(ANGLE, v[16])
        o.call(WAY_OF, [WHERE, hit, v[0], v[1], FROM, v[2], v[3]], budget=BUDGET)
        return ','.join('%x' % o.uc.reg_read(r) for r in (o.A.UC_ARM_REG_S0, o.A.UC_ARM_REG_S1, o.A.UC_ARM_REG_S2))

    def op(self, kind, rest):
        o = self.orig
        u, put, write, me = o.u32, o.put, o.o.write, self.me
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if verb == 'on':
            self._hook()
            self._new()
            self.on = True
            o.until.add(STOP_HURTING)   # answered here, not the stop enemy_made_read.py has there
            write(AT, bytes(SPAN - AT))
            put(LINK + 0x1C, PLACE)
            put(LINK + 0x24, ANGLE)
            put(LINK_PTR, LINK)
            put(VIEW_PTR, VIEW - VIEWS)
            self._call(MAKE_LIGHT, LIGHT)
            for i in range(2):   # the light and its copy, each with the third as its source
                items = u(LIGHT + 4 * i)
                put(items, 1)
                put(u(items + 8), INSTANCES + 0x70 * i)
                put(INSTANCES + 0x70 * i + 0x6C, INSTANCES + 0x70 * 2)
            put(LIGHTS_AT, LIGHT)
            put(LIGHT_PTR, LIGHTS_AT - FIRST_LIGHT)
        elif verb == 'plain':
            self.answered.discard(x(0))
            o.until.discard(x(0))
        elif verb in ('set', 'react'):
            base = me if verb == 'set' else u(me + 0x510)
            for item in w:
                at, n, v = (int(k, 16) for k in item.split('.'))
                write(base + at, struct.pack('<I', v)[:n])
        elif verb == 'link':
            if len(w) > 1:
                write(PLACE, struct.pack('<4I', x(0), x(1), x(2), 0))
                put(ANGLE, x(3))
            else:
                put({'none': LINK_PTR, 'nowhere': LINK + 0x1C, 'wayless': LINK + 0x24}[w[0]], 0)
        elif verb == 'view':
            if w[0] == 'none':
                put(VIEW_PTR, 0)
            else:
                write(VIEW + 0x18, struct.pack('<%dI' % (len(w) - 1), *(int(v, 16) for v in w[1:])))
                write(VIEW + 0x79, bytes([x(0)]))
        elif verb == 'light':
            if w[0] in ('none', 'out'):
                put(LIGHTS_AT if w[0] == 'none' else LIGHT_PTR, 0)
            else:
                write(LIGHT + 8, bytes([x(0)]))
        elif verb == 'hit':
            self._hit(u(me + 0x43C), w)
        elif verb == 'other':
            self._hit(OTHER, w)
        elif verb == 'unhit':
            put(me + 0x43C, 0)
        elif verb == 'calm':
            put(me + 0x510, 0)
        elif verb == 'turns':
            self.turns = None if w[0] == '-' else x(0)
        elif verb == 'strikes':
            self.strikes = x(0)
        elif verb == 'surfaces':
            for at, v in zip((0x430, 0x434), w):
                if v == '-':
                    put(me + at, 0)
                else:
                    write(u(me + at) + 0x28, struct.pack('<H', int(v, 16)))
        elif verb == 'ask':
            put(u(me + 0x43C), 1)
            return self._after(' '.join(self._asked(i) for i in w))
        elif verb == 'way':
            return self._after(' '.join(self._way(i, u(me + 0x43C)) for i in w))
        elif verb == 'waywith':
            return self._after(self._way(w[1], u(me + 0x43C) if x(0) else 0))
        elif verb == 'wait':
            write(me + COUNTERS, KEPT)
            write(me + 0x786, struct.pack('<2H', x(2), x(3)))
            self._call(WAIT, me, x(0), x(1))
            return self._after('-')
        elif verb == 'coming':
            write(WHERE, struct.pack('<3I', x(2), x(3), x(4)))
            self._call(REFLECT, x(0), me, WHERE, x(1))
            return self._after('-')
        elif verb == 'flash':
            write(WHERE, struct.pack('<3I', x(1), x(2), x(3)))
            self._call(FLASH, WHERE, x(0))
            return self._after('-')
        elif verb == 'seen':
            write(WHERE, struct.pack('<3I', x(0), x(1), x(2)))
            return self._after('%x' % self._call(SEEN, u(VIEW_PTR), WHERE, floats=(x(3),)))
        elif verb == 'take':
            write(me + COUNTERS, KEPT)
            self._call(TAKE, me, u(me + 0x43C) if w[0] == 'h' else OTHER, x(1), x(2), x(3))
            return self._after('-')
        elif verb == 'own':
            write(me + COUNTERS, KEPT)
            self._call(OWN, me)
            return self._after('-')
        else:
            raise ValueError(verb)
        return nothing
