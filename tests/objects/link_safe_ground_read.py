"""Back to safe ground (src/game/player/link_safe_ground.cpp) on the original's side of startup_run.py;
tests/objects/link_safe_ground_ops.cpp runs ours. The Link is link_made_read.py's, the sand link_touch_read.py's, his places set with
link_good_place_read.py's 'put'. One op, 'lsg' and a verb; numbers are hex, floats their bits.

  on                    from here on the lines (0x004A8030) and the moved balls (0x004A7620) are told of, and answered when there is an answer
  ball met*             the next balls' answers; with none left a ball is asked of the world's collision
  highest x y z         the stage's highest place (+0x15B68)
  hearts n, count n     his hearts left; his machine's +0x5C
  lights n d x y z      the light singleton, with n areas, each with two places for lights: at distance d from him along x y z, or with 0 neither
  gone name             one of GONE null

  back way              0x001DC4C8
  put x y z way         0x001DE378; host: the same as his machine calls it
  above                 0x00341240
  fit                   0x003425C4; which of his places it gives, by its offset in his +0x604
  sand y number         0x001DDA48 told of a place y high on what has the number
  floor x y z layers    0x002760A4
  met x y z             0x002771B4 told of a place
  tick flag             0x00377308; htick: the same as his machine calls it

The last nine compare what link_made_read.py does, with what was called, the stage's highest place and the lights' places."""
import struct

import arm_original
from link_frame_read import WORLD_PTR

OPS = ('lsg',)
AT = arm_original.HEAP + 0x3FC000   # apart from the other modules' areas
INPUT, LIGHTS, LIST, ENTRIES, THINGS = AT, AT + 0x100, AT + 0x1200, AT + 0x1240, AT + 0x1400
BACK, PUT, ABOVE, FIT, SAND, FLOOR, MET, TICK = 0x001DC4C8, 0x001DE378, 0x00341240, 0x003425C4, 0x001DDA48, 0x002760A4, 0x002771B4, 0x00377308
LINE, BALL = 0x004A8030, 0x004A7620
MAP, WORLD, ACTORS, LIGHT_PTR = 0x0070C8E0, 0x00709D28, 0x00706E20, 0x0070BB18
GONE = {'moves': (0, 0x604), 'machine': (0, 0x614), 'action': (0x614, 0x48), 'him': (0x604, 0x24)}
BUDGET = 100_000_000


class LinkSafeGroundOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.lit = orig, False, 0
        for at in (LINE, BALL):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    @property
    def him(self):
        return self.orig.link_made.player

    def _part(self, off):
        u = self.orig.u32
        return self.him if not off else u(self.him + off)

    def _answer(self, uc, pc, size, user):
        if not self.on:
            return
        o, u = self.orig, self.orig.u32
        q = o.reg(1)
        three = lambda at: ','.join('%x' % u(at + 4 * i) for i in range(3))
        s = lambda i: uc.reg_read(getattr(o.A, 'UC_ARM_REG_S%d' % i))
        byte = lambda at: o.o.read(q + at, 1)[0]
        said = '%x,%x,%x,%x,%x,%x,%s,%s,%x,%x,%x' % (u(q) != 0, u(q + 8), u(q + 0xC), u(q + 0x10) & 0xFFFF, u(q + 0x14), u(q + 0x18), three(u(q + 0x1C)), three(u(q + 0x20)),
                                                    u(q + 0x24), byte(0x28), byte(0x29))
        if pc == LINE:
            said += ',%x' % o.reg(2)
        else:
            said += ',%x,%s,%x,%x' % (u(q + 0x2C), three(q + 0x30), s(0), s(1))
        self.log.append('%s:%s:%s' % ('line' if pc == LINE else 'ball', said, three(self.him + 0x3D0)))
        if pc == BALL and self.balls:
            uc.reg_write(o.A.UC_ARM_REG_R0, self.balls.pop(0))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _stage(self):
        return self.orig.u32(self.orig.u32(MAP) + 0x38)

    def _run(self, at, *args, s0=False, mask=0xFFFFFFFF):
        o = self.orig
        u = o.u32
        self.log = []
        def call():   # s0 is read before anything else runs
            r0 = o.call(at, list(args), budget=BUDGET)
            return o.uc.reg_read(o.A.UC_ARM_REG_S0) if s0 else r0 & mask
        got = o.course._in_heap(call)
        o.links.log, o.link_made.log = [], []
        stage = self._stage() if u(MAP) else 0
        high = ','.join('%x' % u(stage + 0x15B68 + 4 * i) for i in range(3)) if stage else ''
        lit = ' '.join(','.join('%x' % u(THINGS + 0x100 * i + 0x58 + 4 * k) for k in range(3)) for i in range(self.lit))
        return o.link_made._after('%x|%s|%s|%s' % (got, ' '.join(self.log), high, lit))

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        if verb == 'on':
            self.on, self.balls, self.log = True, [], []
            write(AT, bytes(0x1800))
            o.uc.ctl_flush_tb()
        elif verb == 'ball':
            self.balls += [int(v, 16) for v in w]
        elif verb == 'highest':
            write(self._stage() + 0x15B68, struct.pack('<3I', x(0), x(1), x(2)))
        elif verb == 'hearts':
            write(self.him + 0x598, struct.pack('<B', x(0)))
        elif verb == 'count':
            put(u(self.him + 0x614) + 0x5C, x(0))
        elif verb == 'nolight':
            put(LIST + 4 * x(0), 0)
        elif verb == 'lights':
            n = x(0)
            write(LIGHTS, bytes(0x1700))
            put(LIGHT_PTR, LIGHTS)
            put(LIGHTS + 0x90, n)
            put(LIGHTS + 0x98, LIST)
            self.lit = 0
            for i in range(n):
                entry = ENTRIES + 0x40 * i
                put(LIST + 4 * i, entry)
                for k, off in enumerate((0x20, 0x24)):
                    if not x(1) >> (2 * i + k) & 1:
                        continue
                    thing = THINGS + 0x100 * self.lit
                    self.lit += 1
                    put(thing + 0x7C, x(2))
                    write(thing + 0x94, struct.pack('<3I', x(3), x(4), x(5)))
                    put(entry + off, thing)
        elif verb == 'gone':
            if w[0] in ('world', 'map', 'actors', 'lights'):
                put({'world': WORLD_PTR, 'map': MAP, 'actors': ACTORS, 'lights': LIGHT_PTR}[w[0]], 0)
            elif w[0] == 'stage':
                put(u(MAP) + 0x38, 0)
            else:
                part, off = GONE[w[0]]
                put(self._part(part) + off, 0)
        elif verb == 'back':
            return self._run(BACK, self.him, x(0), mask=0)
        elif verb in ('put', 'host'):
            write(INPUT, struct.pack('<3I', x(0), x(1), x(2)))
            return self._run(PUT, self.him, INPUT, x(3), mask=0)
        elif verb == 'above':
            return self._run(ABOVE, self._part(0x604), mask=0)
        elif verb == 'fit':
            moves = self._part(0x604)
            self.log = []
            got = o.course._in_heap(lambda: o.call(FIT, [moves], budget=BUDGET))
            o.links.log, o.link_made.log = [], []
            stage = self._stage()
            return o.link_made._after('%x|%s|%s|' % (got - moves, ' '.join(self.log), ','.join('%x' % u(stage + 0x15B68 + 4 * i) for i in range(3))))
        elif verb == 'sand':
            write(INPUT, bytes(0x3C))
            put(INPUT + 0x14, x(0))
            put(INPUT + 0x28, x(1))
            return self._run(SAND, self.him, INPUT, mask=0xFF)
        elif verb == 'floor':
            write(INPUT, struct.pack('<3I', x(0), x(1), x(2)))
            return self._run(FLOOR, u(MAP), INPUT, x(3), s0=True)
        elif verb == 'met':
            write(INPUT, bytes(0x3C))
            write(INPUT + 0x10, struct.pack('<3I', x(0), x(1), x(2)))
            return self._run(MET, self._stage(), INPUT, mask=0xFF)
        elif verb in ('tick', 'htick'):
            return self._run(TICK, u(self.him + 0x614) + 0x54, x(0), mask=0)
        else:
            raise ValueError(verb)
        return '-', [], False
