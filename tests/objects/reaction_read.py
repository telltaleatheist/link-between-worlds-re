"""What the reactions share (src/game/enemies/reactions_shared.cpp) on the original's side of startup_run.py;
tests/objects/reaction_ops.cpp runs ours. They are asked of the enemy that enemy_made_read.py made: 'en x' and a verb; numbers are hex.

What they ask of code that is not ported, or of the sound and effect systems, is answered by both sides' fakes, which say what
they were given. Every verb compares its answer, those calls, and every byte of the enemy and its reactions."""
import struct

import arm_original

AT = arm_original.HEAP + 0x3FC000   # apart from the other modules' areas
LINK_OBJECT, LINK_AT, ENGINE, LIGHTS_AT, PLACE, WAY, HIT, OUT = (AT + a for a in (0, 0x40, 0x80, 0x100, 0x140, 0x150, 0x160, 0x1C0))
ENTRIES, SETS = AT + 0x200, AT + 0x400
LIGHTS = LIGHTS_AT - 0xF9C
LIGHT_TAG = 0x1234
LINK_WORD, ENGINE_WORD, LIGHT_WORD = 0x0070FB60, 0x00712468, 0x0070BB18
END_SET = 0x003F7FA0
TINTS_INIT = 0x005CCEDC
STATES = 33
BUDGET = 2_000_000_000


class ReactionOps:
    def __init__(self, made):
        self.made, self.orig, self.on, self.hooked = made, made.orig, False, False
        self.fakes = {0x00392E48: self._water, 0x005811E8: self._alive, 0x00352128: self._keep, 0x004A2D1C: self._put,
                      0x004A2F38: self._put_at, 0x001507D8: self._sound, 0x0014DBF4: self._blow_sound, 0x004F5390: self._take,
                      0x0026F4EC: self._flash, 0x0014FF58: self._rebound, 0x002AD0E4: self._fall, 0x002AFA70: self._take_blow,
                      0x004FB2F0: lambda: self._say('noh'), 0x004FBCC0: lambda: self._say('again'), 0x004FC07C: self._once,
                      0x004F7CE4: lambda: self._say('pose'), 0x004F95A0: self._colored, 0x004FB0D8: self._speed, END_SET: self._end_set}

    def _hook(self):
        """The fakes put on, at the first verb: a test without one runs as if there were none."""
        from unicorn import UC_HOOK_CODE
        self.hooked = True
        for at in self.fakes:
            self.orig.hooks.append(self.orig.uc.hook_add(UC_HOOK_CODE, self._fake, None, at, at))
        self.orig.uc.ctl_flush_tb()

    # --- the fakes ---
    def _fake(self, uc, pc, size, user):
        if not (self.on and self.made.on):
            return
        r0 = self.fakes[pc]()
        if r0 is not None:
            uc.reg_write(self.orig.A.UC_ARM_REG_R0, r0 & 0xFFFFFFFF)
        uc.reg_write(self.orig.A.UC_ARM_REG_PC, uc.reg_read(self.orig.A.UC_ARM_REG_LR))

    def _say(self, text):
        self.made.log.append(text)

    def _words(self, at, n):
        return ''.join(',%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _s0(self):
        return self.orig.uc.reg_read(self.orig.A.UC_ARM_REG_S0)

    def _stack(self, i):
        return self.orig.u32(self.orig.uc.reg_read(self.orig.A.UC_ARM_REG_SP) + 4 * i)

    def _r(self):
        return self.orig.u32(self.made.enemy + 0x510)

    def _water(self):
        o = self.orig
        self._say('wat%s,%x%s' % (self._words(o.reg(0), 3), o.reg(3), self._words(o.reg(2), 1)))
        o.put(o.reg(2), self.answers['height'])
        return self.answers['kind']

    def _alive(self):
        i = (self.orig.reg(0) - self._r() - 0x2A8) // 8
        self._say('alive,%x' % i)
        return self.answers['alive'] >> i & 1

    def _keep(self):
        o = self.orig
        self._say('keep,%s,%x' % (o.cstr(o.reg(2)), o.reg(0) == self.made.enemy + 0x324))
        k = self.answers['keeps']
        o.put(o.reg(1), ENTRIES + 0x40 * k if k < 3 else 0)
        o.put(o.reg(1) + 4, self.answers['number'])

    def _entry_of(self, at):
        return (at - ENTRIES) // 0x40 if ENTRIES <= at < ENTRIES + 0xC0 else 0xFF

    def _put(self):
        self._say('put,%x%s' % (self._entry_of(self.orig.reg(0)), self._words(self.orig.reg(1), 12)))

    def _put_at(self):
        self._say('putat,%x%s' % (self._entry_of(self.orig.reg(0)), self._words(self.orig.reg(1), 3)))

    def _sound(self):
        o = self.orig
        self._say('snd,%s' % o.cstr(o.u32(o.reg(1) + 4)))

    def _blow_sound(self):
        o = self.orig
        self._say('blowsnd,%s,%x' % (o.cstr(o.u32(o.reg(1) + 4)), o.reg(2) == self._r() + 0xEC))

    def _take(self):
        o = self.orig
        self._say('take,%x,%x%s,%x,%x,%x' % (self._s0(), o.reg(1) == HIT, self._words(o.reg(2), 3), o.reg(3) & 0xFF, self._stack(0),
                                          o.reg(0) == self._r() + 0xA8))

    def _flash(self):
        o = self.orig
        self._say('fl,%x%s,%x' % (o.reg(1), self._words(o.reg(2), 3), o.reg(0) == LIGHT_TAG))

    def _rebound(self):
        self._say('flr,%x%s' % (self.orig.reg(1) & 0xFF, self._words(self.orig.reg(0), 3)))

    def _fall(self):
        o = self.orig
        self._say('fall,%x,%x,%x,%x' % (o.reg(1), o.reg(2), o.reg(3), self._stack(0)))
        return self.answers['fall']

    def _blow_text(self, at):
        b = bytes(self.orig.o.read(at, 0x44))
        return self._words(at, 9) + ''.join(',%x' % v for v in b[0x24:0x2B]) + self._words(at + 0x2C, 6)

    def _take_blow(self):
        o = self.orig
        self._say('tblow,%x,%x%s' % (o.reg(2), o.reg(3), self._blow_text(o.reg(1))))

    def _once(self):
        o = self.orig
        self._say('once,%x,%x,%x' % (o.reg(1), o.reg(2), o.reg(3)))

    def _colored(self):
        self._say('color,%x' % self.orig.reg(1))

    def _speed(self):
        o = self.orig
        self._say('fspeed%s,%x' % (self._words(o.reg(1), 1), o.reg(1) == self._r() + 0x40))

    def _end_set(self):
        at = self.orig.reg(0)
        self._say('endset,%x' % ((at - SETS) // 0x300))

    # --- the verbs ---
    def op(self, w):
        if not self.hooked:
            self._hook()
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        me = self.made.enemy
        r = u(me + 0x510)
        verb = w[0]
        x = lambda i: int(w[i], 16)
        call = lambda at, *args, floats=(): o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))
        ret = lambda at, *args, floats=(): '%x' % call(at, *args, floats=floats)
        if verb == 'on':
            self.on = True
            self.answers = {'kind': 4, 'height': 0, 'alive': 0, 'fall': 0, 'keeps': 0xFF, 'number': 0}
            write(AT, bytes(0x1000 + 0x300))
            put(LINK_WORD, LINK_OBJECT)
            put(LINK_OBJECT + 0x1C, LINK_AT)
            put(ENGINE_WORD, ENGINE)
            put(LIGHT_WORD, LIGHTS)
            put(LIGHTS_AT, LIGHT_TAG)
        elif verb == 'set':
            write(r + x(1), struct.pack('<I', x(3))[:x(2)])
        elif verb == 'eset':
            write(me + x(1), struct.pack('<I', x(3))[:x(2)])
        elif verb == 'gone':
            put({'link': LINK_WORD, 'engine': ENGINE_WORD, 'light': LIGHT_WORD, 'reactions': me + 0x510}[w[1]], 0)
        elif verb == 'frame':
            put(ENGINE + 0x10, x(1))
        elif verb in ('link', 'place', 'way'):
            write({'link': LINK_AT, 'place': PLACE, 'way': WAY}[verb], struct.pack('<3I', x(1), x(2), x(3)))
        elif verb == 'hit':
            write(HIT + 0x21, bytes([x(1) & 0xFF]))
        elif verb == 'water':
            self.answers.update(kind=x(1), height=x(2))
        elif verb == 'alive':
            self.answers['alive'] = x(1)
        elif verb == 'falls':
            self.answers['fall'] = x(1)
        elif verb == 'keeps':
            self.answers.update(keeps=x(1), number=x(2))
        elif verb == 'entry':
            at, s = ENTRIES + 0x40 * x(1), SETS + 0x300 * x(1)
            put(at + 0x1C, x(2))
            put(at + 0x3C, x(3))
            put(at + 0x20, s if x(4) else 0)
            put(at + 0x24, x(5))
            put(s + 0xC, x(6))
            put(s + 4, x(7))
            write(s + 0x280, b'\0')
        elif verb == 'handle':
            put(r + 0x2A8 + 8 * x(1), ENTRIES + 0x40 * x(2) if x(2) < 3 else 0)
            put(r + 0x2AC + 8 * x(1), x(3))
        elif verb == 'entries':
            return ''.join('%x,%x,' % (u(ENTRIES + 0x40 * k + 0x3C), o.u8(SETS + 0x300 * k + 0x280)) for k in range(3))
        elif verb == 'calm':
            for i in range(1, STATES):
                write(u(r + 0x18) + 8 * i, bytes(8))
                write(u(r + 0x20) + 8 * i, bytes(8))
        elif verb == 'like':
            write(u(r + 0x1C) + 8 * x(1), bytes(o.o.read(u(r + 0x1C) + 8 * x(2), 8)))
        elif verb == 'water?':
            put(OUT, 0xBF800000)
            got = call(0x002AB248, PLACE, OUT if x(2) else 0, x(1))
            return '%x,%x' % (got, u(OUT))
        elif verb == 'held':
            write(OUT, struct.pack('<H', x(1)))
            return ret(0x002AB2D8, OUT, x(2))
        elif verb == 'stunframe':
            call(0x002AB3E0, r)
        elif verb == 'endstun':
            call(0x002ABDB0, r, x(1))
        elif verb == 'start':
            return '%x' % (call(0x002ABDE8, r, x(1), HIT if x(2) else 0, WAY, x(3), x(4), x(5)) & 0xFF)
        elif verb == 'dmg':
            call(0x002ABEC8, me, r + 0xEC)
        elif verb == 'stop':
            call(0x002AC2D4, r)
        elif verb == 'wall':
            call(0x002AC858, r, floats=(x(1),))
        elif verb == 'inwater':
            return '%x' % (call(0x002ACC68, PLACE) & 0xFF)
        elif verb == 'showblow':
            call(0x002ACC88, r + 0xEC)
        elif verb == 'frameend':
            call(0x002ACD14, r, x(1), x(2))
        elif verb == 'dfc':
            return ret(0x002ACDFC)
        elif verb == 'e00':
            return ret(0x002ACE00)
        elif verb == 'stun':
            call(0x002AD550, r, x(1), x(2))
        elif verb == 'tellend':
            call(0x002AD658, r, x(1), 0, x(2), x(3), x(4))
        elif verb == 'life':
            call(0x002ADE0C, r, x(1))
        elif verb == 'tellstart':
            call(0x002ADFE4, r, x(1), x(2), x(3), x(4))
        elif verb == 'showhit':
            call(0x002AE594, me, r + 0xEC)
        elif verb == 'showhitat':
            call(0x002AE620, me, r + 0xEC, PLACE if x(1) else 0)
        elif verb == 'guard':
            call(0x002AE72C, me, PLACE)
        elif verb == 'begin':
            call(0x002AE780, r)
        elif verb == 'mark':
            call(0x002AED24, r)
        elif verb == 'set1e2':
            call(0x002AED68, me, x(1))
        elif verb == 'guarded':
            call(0x002AF530, me, PLACE, x(1))
        elif verb == 'set18c':
            call(0x002AF5FC, me, x(1), x(2))
        elif verb == 'color':   # which of the two, and its four bytes, as the static initializer writes them
            call(TINTS_INIT)
            got = call((0x002AF82C, 0x002AF830, 0x002AF83C, 0x002AF840)[x(1)])
            return '%s,%s' % ({0x0070AEE8: '0', 0x0070AEEC: '1'}.get(got, '?'), bytes(o.o.read(got, 4)).hex())
        elif verb == 'set2a4':
            call(0x002AFEC4, me, x(1), x(2))
        elif verb == 'asblow':
            call(0x002B05F0, r, x(1), x(2))
        elif verb == 'part':
            call(0x002B06B8, r, x(3), x(4), x(5), x(6), x(7), x(8), floats=(x(1), x(2)))
        elif verb == 'set1f4':
            call(0x002B1440, me, x(1), x(2), x(3))
        elif verb == 'looks':
            return ret(0x002B1470, r)
        elif verb in ('cut', 'cut2'):
            call(0x002B1514 if verb == 'cut' else 0x002B1510, me, PLACE, floats=(x(1),))
        elif verb == 'endblow':
            call(0x002B1644, r, x(1), x(2))
        elif verb == 'set158':
            call(0x002B1FB4, me, x(1), x(2))
        elif verb == 'set249':
            call(0x002B1FDC, me, x(1))
        elif verb == 'own249':
            call(0x002B1FE4, r, x(1))
        elif verb == 'set159':
            call(0x002B1FF4, me, x(1))
        elif verb == 'two':
            return ret(0x002B200C)
        elif verb == 'run':
            return '%x' % (call(0x002B2018, r) & 0xFF)
        elif verb == 'heightfor':
            o.call(0x0058A77C, [me, x(1)], budget=BUDGET)
            return '%x' % self._s0()
        else:
            raise ValueError(verb)
        return '-'
