"""An enemy moved, put on the ground and kept out of walls (src/game/enemies/enemy_move.cpp, src/game/actor/placed_move.cpp) on the original's
side of startup_run.py; tests/objects/enemy_move_ops.cpp runs ours. It is enemy_made_read.py's enemy, among collision_read.py's colliders and
collision_hits.py's targets. One op, 'em' and a verb; numbers are hex, floats their bits.

  on               who it tells of the ground (its +0x3EC) and of others (+0x448) are the test's from here on;  own: they are its own again
  put [off v]*     fields, by their offset (FIELDS)
  says [a s b w l c]*   what is answered when it is told of the ground or a wall, round and round: whether that counts; bits to set in its +0x5A0;
                   its +0x398; over water, over lava; its three colors, a byte each. Without any it answers 1 and notes by itself how steep it is
  hears [a v m]*   the same when it is told of others: whether it counts, its +0x4CC and its +0x588 from then on
  reacts n x y z   which state of its reactions runs, and how far that moves it
  takes r          its own reaction: that of its profile, or none (ff)
  shape 0|1 x y z r   where its first or second hitting shape is, a ball, and how wide
  gone reactions|shape|effects|profile|hit   a pointer of its null
  move | stand | ease   0x004F48F0, 0x004F5588, 0x004F7D3C
  frame n          n times: where it is is where it was, then the first two
  ball k r m x y z    one of the four of BALLS for a ball r wide, its middle at x y z over it, with the mask m; its answer and the push
  out s m f r p    0x0014FA44 for its first or second hitting shape, on the lists m, telling the test's two listeners (f 0: only the last), with
                   the reaction r of its profile or none (ff), and a place to push (p 1) or none
  below y          0x005211A0 with it so high
  other i t k g [v]*   in the actors' table's place i from here on while something of it runs, with the number i << 22 | 15: an actor of the type t of
                   OTHER_TYPES, of the kind k (ffff: with no profile), gone (g 1) or not, with the values v of that type's FIELDS_OF
                   A hook's: its state, the frames in it, +0x55D, +0x55E, its angle, and whether the state 1 has a start (1) and each state an end (2). A
                   ball of fire's: +0x4EC, +0x50C, the three of +0x52C, +0x53A, +0x2E0, where it is, its record's +0x44 and whether it has effects
  asks r           the reaction by which it takes a hit (+0x4B0): that of its profile, or none (ff)
  taken r k v      how the reaction r of its profile takes hits of the kind k
  record w [v]*    what hit it (w 0) or what may (1): its 18 words
  pillar n         what is made for a pillar of fire: nothing (0), or a clip of the kind 360 in its place
  touch w [k e p n]*   w 0: 0x004F8254, 1: 0x004F7E8C, 2: 0x004F7784 with a record and the reaction of 'asks', 3: that without its record; 10 more: the
                   record is cleared before each. Told of a touch for each four: the kind of hit (100: of nothing that hits), its element, which part of it, and whose
                   it is; then what is noted, and of the others all that this changes
  least a b        the two numbers of 0x00706E38 past which a face names its ground and its wall
  face w [a s o k x y z p n]*   w 0: its own 0x004F4A68, 1: every actor's 0x001507A8, 2 and 3: 0x005895C4 without and with its last argument, told of
                   a face for each nine: its +0x5A0, +0x39C and +0x398 before, then the face's kind, its normal, its +0x1C and whose it is. What it notes
                   is put back to nothing before each and told after it

Each but 'on' to 'gone' answers with what was told, in order, and where it was then; what was played, and the ground its
effects were told; then every byte of it and of its parts, with the heap."""
import struct

import actor_make
import arm_original
import stage_read
from enemy_made_read import LINK, SOUNDS

OPS = ('em',)
AT = arm_original.HEAP + 0x3FB800   # after enemy_made_read.py's
TABLE, CODE, GROUND, OTHERS, FIRST, PUSH, MIDDLE = (AT + a for a in (0, 0x20, 0x40, 0x48, 0x50, 0x60, 0x70))
MOVE, STAND, EASE, OUT, BELOW, OTHER_FOUND, UPDATE = 0x004F48F0, 0x004F5588, 0x004F7D3C, 0x0014FA44, 0x005211A0, 0x004F7BB8, 0x004356B4
BALLS = 0x0014EEC8, 0x0014F5A8, 0x0014FFEC, 0x001503F4
# How many bytes the fields that can be set have; four where it isn't said
FIELDS = {**{off: 1 for off in (0x391, 0x392, 0x393, 0x394, 0x395, 0x396, 0x397, 0x38D, 0x38E, 0x656, 0x657, 0x768, 0x76C, 0x7FC, 0x849, 0x89E, 0x8B4, 0x3CE, 0x848, 0x8B6, 0x4B4, 0x4B5, 0x852)}, 0x54: 2}
HEARS_GROUND, NOTES_GROUND, IS_GROUND, LEAST = 0x004F4A68, 0x001507A8, 0x005895C4, 0x00706E38
# The other actors it may stand on: the original's own check of their class (a plain one's says no), and what each type's values are
OTHER_TYPES = ('plain', 'sand', 'floor', 'belt', 'icicle', 'hook', 'fire')
IS_A = {'sand': 0x0053729C, 'floor': 0x0055136C}
TABLES = {'icicle': (0x006EF214, 0x006EF268), 'hook': (0x006CD7E4, 0), 'fire': (0x006CD728, 0)}   # these have their own table, and their part's
FIELDS_OF = {'plain': (), 'sand': (0x3D0, 0x3D4, 0x3D8), 'floor': (), 'belt': (0x46C, 0x470, 0x474, 0x42C, 0x47E), 'icicle': (),
             'hook': (0x4A0, 0x49C, 0x55D, 0x55E, 0x3E8), 'fire': (0x4EC, 0x50C, 0x52C, 0x530, 0x534, 0x53A, 0x2E0, 0x3D0, 0x3D4, 0x3D8, 0x48)}
SMALL = (0x42C, 0x47E, 0x4A0, 0x55D, 0x55E, 0x4EC, 0x53A)   # these are bytes
# The others, the last too small for a hook or a ball of fire; their tables and profiles; a hook's states, and what these call
OTHER, OTHER_SIZE, FACE, NOTHING = arm_original.HEAP + 0x3FA000, 0x560, AT + 0x80, AT + 0x24
OTHER_TABLES, OTHER_PROFILES, STATES, STARTS, ENDS = AT + 0x200, AT + 0x300, AT + 0x380, AT + 0x34, AT + 0x38
START_EFFECT, FIRE_LINK = 0x004A1B9C, AT + 0x5A0
MAY_BE_HIT, NOTE_HIT, PART_HIT, CLEAR_RECORD = 0x004F8254, 0x004F7E8C, 0x004F7784, 0x0034CA24
PART, PART_RECORD, HIT = AT + 0x480, AT + 0x500, AT + 0x560
PILLAR, CLIP_MAKER = 0x2E, 0x00605758
BX_LR = 0xE12FFF1E
BUDGET = 2_000_000_000


class EnemyMoveOps:
    def __init__(self, orig):
        self.orig, self.hooked, self.says, self.hears, self.told, self.heard, self.log = orig, False, [], [], 0, 0, []
        self.linked, self.own, self.others, self.types = True, False, {}, {}

    def _hook(self):
        """At the first operation: the tests that never come here run as if this were not there."""
        if not self.hooked:
            from unicorn import UC_HOOK_CODE
            o = self.orig
            self.hooked = True
            for at, what in ((CODE, self._met), (OTHER_FOUND, self._stop), (STARTS, self._state_change), (ENDS, self._state_change), (START_EFFECT, self._effect)):
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, what, None, at, at))

    def _state_change(self, uc, pc, size, user):
        """A hook's state starts, or ends as another is to."""
        self.log.append('starts' if pc == STARTS else 'ends%x' % self.orig.reg(1))

    def _effect(self, uc, pc, size, user):
        """An effect of a ball of fire's, by its name."""
        o = self.orig
        if o.reg(1) == FIRE_LINK:
            self.log.append('effect:' + o.cstr(o.reg(2)))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _stop(self, uc, pc, size, user):
        self.orig._not_ported(uc, pc, size, user)

    def _met(self, uc, pc, size, user):
        """The slot +0x00 of who listens: (itself, what it is told)."""
        o = self.orig
        u, read, me = o.u32, o.o.read, o.enemy_made.enemy
        who, a = o.reg(0), o.reg(1)
        words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        name = {GROUND: 'g', OTHERS: 'o', FIRST: 'f'}[who]
        self.log.append('%s<%s;%s;%s;%s;%x;%x;%s;%s;%x>' % (
            name, words(a + 4, 3), words(a + 0x10, 3), words(a + 0x1C, 1), '%x' % (u(a + 0x20) & 0xFFFF), u(a + 0x24), u(a + 0x28),
            '-' if who == GROUND else '%x' % o.life._profile(u(a + 0x34)) + '.' + words(a + 0x3C, 3), words(me + 0x3D0, 3), u(me + 0x5A0)))
        if who == GROUND:
            if self.says:
                answer, bits, over, water, lava, colors = self.says[self.told % len(self.says)]
                self.told += 1
                o.put(me + 0x5A0, u(me + 0x5A0) | bits)
                o.put(me + 0x398, over)
                o.o.write(me + 0x38D, bytes([water, lava]))
                o.o.write(me + 0x392, struct.pack('<I', colors)[:3])
            else:
                up, = struct.unpack('<f', read(a + 8, 4))
                o.put(me + 0x5A0, u(me + 0x5A0) | (0x100 if up >= 0.5 else 0x400))
                answer = 1
        elif self.hears:
            answer, share, lists = self.hears[self.heard % len(self.hears)]
            self.heard += 1
            o.put(me + 0x4CC, share)
            o.put(me + 0x588, lists)
        else:
            answer = 1
        o.ret(answer)

    def _after(self, answer):
        o = self.orig
        log, self.log = self.log, []
        played, o.enemy_made.log = o.enemy_made.log, []
        self._link(False)
        return o.life._state('%s;%s;%s;%x,%x;%s' % (answer, ' '.join(log), ' '.join(played), o.u32(LINK + 0x24), o.u32(SOUNDS + 0x1C), o.enemy_made._model()))

    def _link(self, on):
        """While something of it runs: the test's two listeners, and its effects' two links, enemy_made_read.py's, which notes what is played."""
        o = self.orig
        me = o.enemy_made.enemy
        theirs = on and not self.own
        o.put(me + 0x3EC, GROUND if theirs else me + 0x554)
        o.put(me + 0x448, OTHERS if theirs else me + 0x544)
        for i, at in self.others.items():
            o.put(o.u32(o.life.world + 0x3DBC0) + 4 * i, at if on else 0)
        on = on and self.linked
        o.put(me + 0x344, LINK if on else 0)
        o.put(me + 0x348, SOUNDS if on else 0)
        if on:
            o.put(LINK + 0x24, 0xFFFFFFFF)
            o.put(SOUNDS + 0x1C, 0xFFFFFFFF)

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        me = o.enemy_made.enemy
        nothing, answer = ('-', [], False), '-'
        call = lambda at, *args, floats=(): o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))
        groups = lambda n: [[int(v, 16) for v in w[i:i + n]] for i in range(0, len(w), n)]
        if verb == 'on':
            self._hook()
            self.says, self.hears, self.told, self.heard, self.log = [], [], 0, 0, []
            put(TABLE, CODE)
            put(CODE, BX_LR)
            o.uc.ctl_flush_tb()
            for at in (GROUND, OTHERS, FIRST):
                put(at, TABLE)
            self.linked, self.own, self.others, self.types = True, False, {}, {}
            put(LEAST, 0)
            put(LEAST + 4, 0)
            return nothing
        if verb == 'other':
            i, name = x(0), OTHER_TYPES[x(1)]
            at, table = OTHER + OTHER_SIZE * (i - 2), OTHER_TABLES + 0x20 * x(1)
            assert 2 <= i < 5 and i < u(o.life.world + 0x3DBBC)
            put(NOTHING, 0xE3A00000)   # mov r0, #0; bx lr
            put(NOTHING + 4, BX_LR)
            put(table, IS_A.get(name, NOTHING))
            write(at, bytes(OTHER_SIZE if i < 4 else 0x500))
            if name in TABLES:
                table, part = TABLES[name]
                put(at + 0x320, part)
            put(at, table)
            put(at + 0x3F8, at + 0x3F8)   # its sounds: none
            put(at + 0x3FC, at + 0x3F8)
            put(at + 0x2CC, i << 22 | 0x15)
            write(at + 0x2D7, bytes([x(3)]))
            if x(2) != 0xFFFF:
                put(at + 0x2D0, OTHER_PROFILES + 0x20 * i)
                put(OTHER_PROFILES + 0x20 * i + 8, x(2))
            for off, v in zip(FIELDS_OF[name], w[4:]):
                write(at + off, struct.pack('<I', int(v, 16))[:1 if off in SMALL else 4])
            if name == 'icicle':
                put(at + 0x344, LINK)
                put(at + 0x348, SOUNDS)
                write(at + 0x35F, b'\1\1')   # both are to be played
            if name == 'fire' and len(w) > 15 and x(15):
                put(at + 0x344, FIRE_LINK)
            if name == 'hook':   # its machine: whose it is, and its states' starts and ends, of which those that are none are null
                put(STARTS, BX_LR)
                put(ENDS, BX_LR)
                write(STATES, bytes(0xC0))
                has = x(9)
                if has & 1:
                    put(STATES + 8, STARTS)
                for k in range(8 if has & 2 else 0):
                    put(STATES + 0x80 + 8 * k, ENDS)
                put(at + 0x4B0, at)
                put(at + 0x4B4, STATES)
                put(at + 0x4B8, STATES + 0x40)
                put(at + 0x4BC, STATES + 0x80)
            o.uc.ctl_flush_tb()
            self.others[i], self.types[i] = at, x(1)
            return nothing
        if verb == 'asks':
            put(me + 0x4B0, u(me + 0x2D0) + 0xE8 + 0x38 * x(0) if x(0) < 4 else 0)
            return nothing
        if verb == 'taken':
            write(u(me + 0x2D0) + 0xE8 + 0x38 * x(0) + 0xE + 2 * x(1), struct.pack('<H', x(2)))
            return nothing
        if verb == 'record':
            write(me + 0x7B4 if x(0) else u(me + 0x43C), struct.pack('<18I', *(int(v, 16) for v in w[1:])))
            return nothing
        if verb == 'pillar':
            put(NOTHING, 0xE3A00000)
            put(NOTHING + 4, BX_LR)
            o.uc.ctl_flush_tb()
            actor_make.ANSWERED.add(NOTHING)
            put(u(stage_read.PROFILES + 4 * PILLAR) + 4, CLIP_MAKER if x(0) else NOTHING)
            return nothing
        if verb == 'least':
            put(LEAST, x(0))
            put(LEAST + 4, x(1))
            return nothing
        if verb == 'put':
            for i in range(0, len(w), 2):
                write(me + x(i), struct.pack('<I', x(i + 1))[:FIELDS.get(x(i), 4)])
            return nothing
        if verb == 'says':
            self.says, self.told = groups(6), 0
            return nothing
        if verb == 'hears':
            self.hears, self.heard = groups(3), 0
            return nothing
        if verb == 'reacts':
            at = u(me + 0x510)
            write(at + 4, bytes([x(0)]))
            write(at + 0x3C, struct.pack('<3I', x(1), x(2), x(3)))
            return nothing
        if verb == 'takes':
            put(me + 0x3A0, u(me + 0x2D0) + 0xE8 + 0x38 * x(0) if x(0) < 4 else 0)
            return nothing
        if verb == 'shape':
            at = u(me + (0x430, 0x434)[x(0)])
            write(at + 4, struct.pack('<3I', x(1), x(2), x(3)))
            put(at + 0x58, x(4))
            call(UPDATE, at)
            return nothing
        if verb == 'gone':
            if w[0] == 'effects':
                self.linked = False
            else:
                put(me + {'reactions': 0x510, 'shape': 0x430, 'profile': 0x2D0, 'hit': 0x43C}[w[0]], 0)
            return nothing
        if verb == 'own':
            self.own = True
            return nothing
        self._link(True)
        if verb in ('move', 'stand', 'ease'):
            call({'move': MOVE, 'stand': STAND, 'ease': EASE}[verb], me)
        elif verb == 'frame':
            for _ in range(x(0)):
                write(me + 0x368, bytes(o.o.read(me + 0x3D0, 12)))
                call(MOVE, me)
                call(STAND, me)
        elif verb == 'ball':
            write(PUSH, struct.pack('<3f', 0.0, 0.0, 0.0))
            write(MIDDLE, struct.pack('<3I', x(3), x(4), x(5)))
            met = call(BALLS[x(0)], me, PUSH, MIDDLE, x(2), floats=(x(1),))
            answer = '%x,%s' % (met & 0xFF, bytes(o.o.read(PUSH, 12)).hex())
        elif verb == 'out':
            write(PUSH, struct.pack('<3f', 1.0, 2.0, 3.0))
            reaction = u(me + 0x2D0) + 0xE8 + 0x38 * x(3) if x(3) < 4 else 0
            met = call(OUT, me, PUSH if x(4) else 0, u(me + (0x430, 0x434)[x(0)]), OTHERS, x(1), FIRST if x(2) else 0, reaction)
            answer = '%x,%s' % (met & 0xFF, bytes(o.o.read(PUSH, 12)).hex())
        elif verb == 'touch':
            which, w = x(0), w[1:]
            table = u(o.life.world + 0x3DBC0)
            there = {i: u(table + 4 * i) for i in range(u(o.life.world + 0x3DBBC))}
            record = {0: me + 0x7B4, 1: u(me + 0x43C), 2: PART_RECORD, 3: 0}[which & 0xF]
            write(PART, bytes(0x5C))
            put(PART + 0x34, record)
            put(PART + 0x4C, u(me + 0x4B0))
            for kind, element, part, number in groups(4):
                if which & 0x10 or which == 2:
                    if record:
                        o.call(CLEAR_RECORD, [record], budget=BUDGET)
                write(HIT, struct.pack('<4B3f2Hf', 2, kind & 0xFF, 1, element, 1.0, 2.0, 3.0, 7, 0x55, 2.5))
                write(FACE, struct.pack('<8f7I3f', 0.0, 0.5, 0.25, -1.0, 4.0, 5.0, 6.0, 0.125, 9, 0, number, 0 if kind == 0x100 else HIT, part, 0, 0, 7.0, 8.0, 9.0))
                got = call((MAY_BE_HIT, NOTE_HIT, PART_HIT, PART_HIT)[which & 0xF], me if which & 0xF < 2 else PART, FACE)
                words = lambda at, n: '.'.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
                told = [words(record, 18) if record else '-', words(me + 0x70C, 3), words(me + 0x79C, 3), '%x' % o.u8(me + 0x4B5)]
                for i, at in sorted(self.others.items()):
                    b = lambda off: o.u8(at + off)
                    name = OTHER_TYPES[self.types[i]]
                    told.append('%x' % b(0x2D7) + ('.%s.%x.%x.%x.%x' % (words(at + 0x3DC, 3), u(at + 0x49C), b(0x4A0), b(0x4A1), b(0x55D)) if name == 'hook' else '.%x.%x' % (b(0x4F3), b(0x539)) if name == 'fire' else '.%x' % (u(at + 0x3F0) != 0) if name == 'icicle' else ''))
                self.log.append('%x<%s>' % (got, ';'.join(told)))
            for i, at in there.items():   # what was made stays
                now = u(table + 4 * i)
                if now and now != at:
                    o.life.made.append(now)
        elif verb == 'face':
            which, w = x(0), w[1:]
            for told, seen, over, kind, a, b, c, along, number in groups(9):
                put(me + 0x5A0, told)
                put(me + 0x39C, seen)
                put(me + 0x398, over)
                for at, size in ((0x38C, 12), (0x89E, 1), (0x590, 12), (0x7A8, 12), (0x770, 12)):
                    write(me + at, bytes(size))
                write(FACE, struct.pack('<I6fI2I', 0, 0, 0, 0, 1.0, 2.0, 3.0, along, kind, 0) + struct.pack('<4I', number, 0, 0, 0))
                write(FACE + 4, struct.pack('<3I', a, b, c))
                if which < 2:
                    got = o.call((HEARS_GROUND, NOTES_GROUND)[which], [me, FACE], budget=BUDGET)
                else:
                    got = o.call(IS_GROUND, [FACE + 0x20, FACE + 4, which - 2], budget=BUDGET) & 0xFF
                noted = [bytes(o.o.read(me + at, size)).hex() for at, size in ((0x38C, 12), (0x89E, 1), (0x590, 12), (0x7A8, 12), (0x770, 12))]
                self.log.append('%x.%x.%x.%x.%s.%x' % (got, u(me + 0x5A0), u(me + 0x39C), u(me + 0x398), '.'.join(noted), u(LINK + 0x24)))
        elif verb == 'below':
            put(me + 0x3D4, x(0))
            answer = '%x' % call(BELOW, me)
        else:
            raise ValueError(verb)
        return self._after(answer)
