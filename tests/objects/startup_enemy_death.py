"""An enemy dies and leaves something (docs/enemies.md, "Dying" and "What is left"), on made-up actors, models and the
objects they read; enemy_death_ops.h is our side. Numbers are hexadecimal.

  'edset key=v,...'  everything made anew, all zero but what is named: seed (the generator's four words), kind (the
                     room's), flag=id,v (a flag of the save), life=now,most, link=room,number (the stage's room Link is
                     in), rows=stage,count,fill (the map's state rows), race (its flags); of the actor: pos (bits),
                     angle, arg0, serial, room, actor (its kind), drops (its reaction's), spawn (what making an actor
                     answers: 0 none, 1 another, 2 a rupee); of the enemy: m5a0, m4dc, leaves, m854, m858, m894, count,
                     model=i,present,how,flags,w0,w1... (two words a material)
  'edcall f ...'     one of CALLS; its answer, the calls it made in order (the makers' records whole), and after it the
                     enemy's words, the generator, the models' flags and materials, the state rows and the rupee

The calls to 0x004C43E0, 0x004C4AF4, 0x00150A84 and 0x0010DBBC are noted and answered on both sides.
"""
import struct

import arm_original

OPS = ('edset', 'edcall')
AREA = arm_original.HEAP + 0x9A000
INPUT, SAVE, LINK, PLAYER, WORLD, MAP, RACE = (AREA + 0x1000 * i for i in range(7))
ACTOR, RUPEE, OTHER, MODELS, SETS = AREA + 0x7000, AREA + 0x8000, AREA + 0x8600, AREA + 0x8C00, AREA + 0x9800
STATES, ROWS, REACTION, PROFILES, STACK_PLACE = AREA + 0x9900, AREA + 0xB000, AREA + 0xB800, AREA + 0xC000, AREA + 0x14000
VTABLES, CHECK, STAGE = AREA + 0x14100, AREA + 0x14200, AREA + 0x15000
SIZE = STAGE + 0x16000 - AREA
MODEL_SIZE, STATE_SIZE, MODEL_STATES = 0x180, 0x154, 3
SINGLETONS = {0x007124F0: INPUT, 0x0070B728: SAVE, 0x0070FB60: LINK, 0x00709DF8: WORLD, 0x0070C8E0: MAP,
              0x0070D858: RACE}
# the static initializers that set the makers' kinds, the tilted angle, the two tints and the effects' names
INITIALIZERS = (0x005B7FAC, 0x005B84B8, 0x005CCEDC, 0x005C2900)
SET_FLAG, ENEMY_VTABLE_320, TYPE_OBJECT, TYPE_GUARD = 0x004CDF40, 0x006EDB84, 0x00726080, 0x0072607C
QUEUE, SPAWN, SOUND, EFFECT, PROFILE_OF = 0x004C43E0, 0x004C4AF4, 0x00150A84, 0x0010DBBC, 0x0019B04C
CALLS = {'die': 0x004F8660, 'dying': 0x004F499C, 'effect': 0x004F9728, 'untint': 0x004FD0B4, 'uncolor': 0x004FD130,
         'tint': 0x004FD268, 'color': 0x004FD348, 'leave': 0x0014EC00, 'react': 0x0014FD6C, 'mark': 0x00547514,
         'pick': 0x0055C01C, 'apart': 0x004F059C, 'heart': 0x004E87D4, 'rupee': 0x001D6FD0, 'fairy': 0x004E74E8,
         'leaving': 0x004F8638, 'again': 0x004F864C, 'first': 0x002AF82C, 'second': 0x002AF83C,
         'jar': 0x00288224, 'bee': 0x004CBB0C, 'part': 0x001CD204, 'bit': 0x004AB6A8}


class EnemyDeathOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.active = orig, False
        self.log, self.spawned, self.rows, self.models = [], 0, 0, {}
        for a, hook in ((QUEUE, self._queue), (SPAWN, self._spawn), (SOUND, self._sound), (EFFECT, self._effect),
                        (PROFILE_OF, self._profile)):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, hook, None, a, a))

    # --- what both sides answer in the original's place ---
    def _back(self, r0=0):
        A = self.orig.A
        self.orig.uc.reg_write(A.UC_ARM_REG_R0, r0 & 0xFFFFFFFF)
        self.orig.uc.reg_write(A.UC_ARM_REG_PC, self.orig.uc.reg_read(A.UC_ARM_REG_LR))

    def _record(self, at):
        o = self.orig
        u = o.u32
        half = lambda a: struct.unpack('<H', o.o.read(at + a, 2))[0]
        byte = lambda a: o.o.read(at + a, 1)[0]
        profile = u(at)
        out = ['%x' % (u(profile + 8) if profile else 0xFFFFFFFF)]
        out += ['%x' % u(at + a + 4 * i) for i in range(3) for a in (4, 0x10, 0x1C)]
        out += ['%x' % half(a) for a in (0x28, 0x2A, 0x2C, 0x2E)]
        out += ['%x' % byte(0x30), '%x' % byte(0x31), '%x' % half(0x32), '%x' % half(0x34), '%x' % byte(0x36),
                '%x' % byte(0x37), '%x' % half(0x38), '%x' % half(0x3A), '%x' % byte(0x3C), '%x' % byte(0x3D)]
        out += ['%x' % half(a) for a in (0x3E, 0x40, 0x42)]
        out += ['%x' % u(at + a) for a in (0x44, 0x48, 0x4C)]
        out += ['%x' % half(a) for a in (0x50, 0x52, 0x54, 0x56)]
        out += ['%x' % byte(0x58), '%x' % byte(0x59), '%x' % u(at + 0x2C0)]
        return ','.join(out)

    def _queue(self, uc, pc, size, user):
        if self.active:
            self.log.append('queue ' + self._record(self.orig.reg(1)))
            self._back()

    def _spawn(self, uc, pc, size, user):
        if self.active:
            how = self.orig.reg(2)
            self.log.append(('spawn ' if how == 0 else 'spawn(%x) ' % how) + self._record(self.orig.reg(1)))
            self._back((0, OTHER, RUPEE)[self.spawned])

    def _sound(self, uc, pc, size, user):
        if self.active:
            o = self.orig
            name = o.cstr(o.u32(o.reg(1) + 4))
            ok = o.reg(0) == ACTOR and o.reg(2) == 0
            self.log.append('sound ' + (name if ok else '%s(%x,%x)' % (name, o.reg(0), o.reg(2))))
            self._back(1)

    def _effect(self, uc, pc, size, user):
        if self.active:
            o = self.orig
            name = o.cstr(o.u32(o.reg(1) + 4))
            ok = (o.reg(0) == ACTOR + 0x324 and o.reg(2) == 2 and
                  o.uc.reg_read(o.A.UC_ARM_REG_S0) == 0)
            self.log.append('effect ' + (name if ok else '%s(%x,%x)' % (name, o.reg(0), o.reg(2))))
            self._back()

    def _profile(self, uc, pc, size, user):
        if self.active:
            kind = self.orig.reg(0)
            at = PROFILES + 0x20 * (kind & 0x3FF)
            self.orig.put(at + 8, kind)
            self._back(at)

    # --- the state ---
    def _set(self, rest):
        o = self.orig
        put, write = o.put, o.o.write
        write(AREA, bytes(SIZE))
        for a in INITIALIZERS:
            o.call(a, [], budget=10_000)
        for a, block in SINGLETONS.items():
            put(a, block)
        put(LINK + 0x10, PLAYER)
        put(MAP + 0x38, STAGE)
        put(ACTOR + 0x2D0, PROFILES + 0x7FE0)
        put(ACTOR + 0x320, ENEMY_VTABLE_320)
        put(TYPE_GUARD, 0)
        put(TYPE_OBJECT, 0)
        # ldr r0, [pc, #0xC]; cmp r1, r0; moveq r0, #1; movne r0, #0; bx lr; .word the type asked for
        write(CHECK, struct.pack('<6I', 0xE59F000C, 0xE1510000, 0x03A00001, 0x13A00000, 0xE12FFF1E, TYPE_OBJECT))
        write(CHECK + 0x20, struct.pack('<2I', 0xE3A00000, 0xE12FFF1E))   # mov r0, #0; bx lr
        put(VTABLES, CHECK)
        put(VTABLES + 0x10, CHECK + 0x20)
        o.uc.ctl_flush_tb()
        put(RUPEE, VTABLES)
        put(OTHER, VTABLES + 0x10)
        write(RUPEE + 0x425, b'\xaa\xaa')
        for a in (0x3DC, 0x3E0, 0x3E4, 0x530, 0x534, 0x538, 0x544):
            put(RUPEE + a, 0x11111111)
        self.spawned, self.rows, self.models = 0, 0, {}
        for item in rest.split():
            key, _, values = item.partition('=')
            v = [int(x, 16) for x in values.split(',')]
            byte = lambda at, value: write(at, bytes([value & 0xFF]))
            half = lambda at, value: write(at, struct.pack('<H', value & 0xFFFF))
            if key == 'seed':
                for i in range(4):
                    put(INPUT + 0x660 + 4 * i, v[i])
            elif key == 'kind':
                byte(WORLD + 0x18, v[0])
            elif key == 'flag':
                o.call(SET_FLAG, [SAVE, v[0], v[1]], budget=10_000)
            elif key == 'life':
                byte(PLAYER + 0x598, v[0])
                byte(PLAYER + 0x599, v[1])
            elif key == 'link':
                half(STAGE + 0x15B40, v[0])
                if v[0] < 0x40:
                    put(STAGE + 0x183C + 0x50C * v[0] + 0x3C0, v[1])
            elif key == 'rows':
                put(MAP + 0x5B50, v[0])
                put(MAP + 0x769C, v[1])
                put(MAP + 0x76A0, ROWS)
                self.rows = v[1]
                write(ROWS, struct.pack('<I', v[2]) * (14 * v[1]))
            elif key == 'race':
                put(RACE + 0x2B4, v[0])
            elif key == 'pos':
                for i in range(3):
                    put(ACTOR + 0x3D0 + 4 * i, v[i])
            elif key == 'angle':
                put(ACTOR + 0x3E8, v[0])
            elif key == 'arg0':
                half(ACTOR + 0x2C, v[0])
            elif key == 'serial':
                half(ACTOR + 0x5A, v[0])
            elif key == 'room':
                half(ACTOR + 0x54, v[0])
            elif key == 'actor':
                put(PROFILES + 0x7FE0 + 8, v[0])
            elif key == 'drops':
                half(REACTION + 0xC, v[0])
                put(ACTOR + 0x3A0, REACTION)
            elif key == 'spawn':
                self.spawned = v[0]
            elif key == 'm5a0':
                put(ACTOR + 0x5A0, v[0])
            elif key == 'm4dc':
                byte(ACTOR + 0x4DC, v[0])
            elif key == 'leaves':
                byte(ACTOR + 0x780, v[0])
            elif key == 'm854':
                put(ACTOR + 0x854, v[0])
            elif key == 'm858':
                byte(ACTOR + 0x858, v[0])
            elif key == 'm894':
                byte(ACTOR + 0x894, v[0])
            elif key == 'count':
                byte(ACTOR + 0x650, v[0])
            else:
                i, present, how, flags = v[:4]
                model, states, block = MODELS + MODEL_SIZE * i, SETS + 0x10 * i, STATES + STATE_SIZE * MODEL_STATES * i
                n = (len(v) - 4) // 2
                put(ACTOR + 0x5A8 + 0xC * i, model if present else 0)
                byte(ACTOR + 0x5A8 + 0xC * i + 4, how)
                put(model + 0x20, states)
                put(model + 0x164, flags)
                put(states, block)
                put(states + 4, n)
                for k in range(n):
                    put(block + STATE_SIZE * k + 0x24, v[4 + 2 * k])
                    put(block + STATE_SIZE * k + 0x28, v[5 + 2 * k])
                if present:
                    self.models[i] = n

    def _state(self):
        o = self.orig
        u, read = o.u32, o.o.read
        out = ' m5a0=%x m4dc=%x gone=%x leaves=%x rand=' % (u(ACTOR + 0x5A0), *(read(ACTOR + a, 1)[0] for a in (0x4DC, 0x2D7, 0x780)))
        out += ''.join('%x,' % u(INPUT + 0x660 + 4 * i) for i in range(4))
        for i in sorted(self.models):
            out += ' model%x=%x' % (i, u(MODELS + MODEL_SIZE * i + 0x164))
            for k in range(self.models[i]):
                at = STATES + STATE_SIZE * (MODEL_STATES * i + k)
                out += ',%x,%x' % (u(at + 0x24), u(at + 0x28))
        out += ' rows=' + ''.join('%x,' % u(ROWS + 4 * i) for i in range(14 * self.rows))
        out += ' rupee=%x,%x' % tuple(read(RUPEE + 0x425, 2))
        for i in range(3):
            out += ',%x,%x' % (u(RUPEE + 0x3DC + 4 * i), u(RUPEE + 0x530 + 4 * i))
        return out + ',%x' % u(RUPEE + 0x544)

    def _call(self, rest):
        o = self.orig
        what, *args = rest.split()
        v = [int(a, 16) for a in args]
        self.log = []

        def place(at, values):
            o.o.write(at, struct.pack('<3I', *values))
            return at

        a, b = STACK_PLACE, STACK_PLACE + 0x10
        f = CALLS[what]
        if what == 'die':
            ints = [ACTOR] + v
        elif what in ('leaving', 'again'):
            ints = [ACTOR, v[0]]
        elif what in ('first', 'second'):
            ints = []
        elif what == 'dying':
            ints = [ACTOR, v[0]]
        elif what == 'effect':
            ints = [ACTOR, v[0], v[1]]
        elif what in ('untint', 'tint'):
            ints = [ACTOR]
        elif what == 'uncolor':
            ints = [ACTOR + 0x5A8, v[0]]
        elif what == 'color':
            o.o.write(a, bytes(v[:4]))
            ints = [ACTOR + 0x5A8, a, v[4]]
        elif what == 'leave':
            ints = [ACTOR, place(a, v[:3]), v[3], v[4]]
        elif what == 'react':
            ints = [ACTOR, place(a, v[:3]), v[3]]
        elif what == 'mark':
            ints = [ACTOR + 4]
        elif what == 'pick':
            o.o.write(a, struct.pack('<13H', *v))
            ints = [a]
        elif what == 'bit':
            ints = [MAP, v[0], v[1]]
        elif what == 'apart':
            ints = [v[0]]
        elif what == 'heart':
            ints = [place(a, v[:3]), v[3]]
        elif what == 'rupee':
            ints = [place(a, v[2:5]), v[0], v[1], place(b, v[5:8]), v[8]]
        elif what == 'fairy':
            o.put(b, v[3])
            ints = [place(a, v[:3]), b, v[4], v[5]]
        elif what == 'jar':
            ints = [place(a, v[:3]), v[3], v[4]]
        elif what == 'bee':
            ints = [place(a, v[:3]), v[3], v[4], v[5]]
        else:
            ints = [place(a, v[1:4]), v[0], v[4], v[5]]
        self.active = True
        try:
            r0 = o.call(f, ints, budget=200_000)
        finally:
            self.active = False
        ret = r0 & 0xFFFFFFFF if what in ('die', 'pick', 'apart', 'rupee') else o.u32(r0) if what in ('first', 'second') else 0
        return '%x;%s;%s' % (ret, ''.join(' ' + line for line in self.log), self._state())

    def op(self, kind, rest):
        if kind == 'edset':
            self._set(rest)
            return '-', [], False
        return self._call(rest), [], False
