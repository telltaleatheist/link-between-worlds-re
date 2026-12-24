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
  gone reactions|shape|effects|profile   a pointer of its null
  move | stand | ease   0x004F48F0, 0x004F5588, 0x004F7D3C
  frame n          n times: where it is is where it was, then the first two
  ball k r m x y z    one of the four of BALLS for a ball r wide, its middle at x y z over it, with the mask m; its answer and the push
  out s m f r p    0x0014FA44 for its first or second hitting shape, on the lists m, telling the test's two listeners (f 0: only the last), with
                   the reaction r of its profile or none (ff), and a place to push (p 1) or none
  below y          0x005211A0 with it so high

Each but 'on' to 'gone' answers with what was told, in order, and where it was then; what was played, and the ground its
effects were told; then every byte of it and of its parts, with the heap."""
import struct

import arm_original
from enemy_made_read import LINK, SOUNDS

OPS = ('em',)
AT = arm_original.HEAP + 0x3FB800   # after enemy_made_read.py's
TABLE, CODE, GROUND, OTHERS, FIRST, PUSH, MIDDLE = (AT + a for a in (0, 0x20, 0x40, 0x48, 0x50, 0x60, 0x70))
MOVE, STAND, EASE, OUT, BELOW, GROUND_MET, OTHER_FOUND, UPDATE = 0x004F48F0, 0x004F5588, 0x004F7D3C, 0x0014FA44, 0x005211A0, 0x004F4A68, 0x004F7BB8, 0x004356B4
BALLS = 0x0014EEC8, 0x0014F5A8, 0x0014FFEC, 0x001503F4
# How many bytes the fields that can be set have; four where it isn't said
FIELDS = {**{off: 1 for off in (0x391, 0x392, 0x393, 0x394, 0x395, 0x396, 0x397, 0x38D, 0x38E, 0x656, 0x657, 0x768, 0x76C, 0x7FC, 0x849, 0x89E, 0x8B4)}, 0x54: 2}
BX_LR = 0xE12FFF1E
BUDGET = 2_000_000_000


class EnemyMoveOps:
    def __init__(self, orig):
        self.orig, self.hooked, self.says, self.hears, self.told, self.heard, self.log = orig, False, [], [], 0, 0, []
        self.linked, self.own = True, False

    def _hook(self):
        """At the first operation: the tests that never come here run as if this were not there."""
        if not self.hooked:
            from unicorn import UC_HOOK_CODE
            o = self.orig
            self.hooked = True
            for at, what in ((CODE, self._met), *((stop, self._stop) for stop in (GROUND_MET, OTHER_FOUND))):
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, what, None, at, at))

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
            self.linked, self.own = True, False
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
                put(me + {'reactions': 0x510, 'shape': 0x430, 'profile': 0x2D0}[w[0]], 0)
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
        elif verb == 'below':
            put(me + 0x3D4, x(0))
            answer = '%x' % call(BELOW, me)
        else:
            raise ValueError(verb)
        return self._after(answer)
