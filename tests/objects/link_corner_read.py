"""Round a corner, his head and the ground told to the sound (src/game/player/link_corner.cpp, game/common/way_math.cpp,
game/sound/ground_sound.cpp) on the original's side of startup_run.py; tests/objects/link_corner_ops.cpp runs ours. The Link of the
corner is link_made_read.py's and his move part's fields are link_touch_read.py's. One op, 'ls' and a verb; numbers are hex, a float
its bits.

  on                  the line against the world (0x004A8030) and the sound's variable (0x004102BC) are answered by the test
  put at v ...        the field at +at of his move part
  him what v ...      the Player's place, speed or pair (three words), or angle or number (one)
  lines (hit asks nx ny nz) ...   the answers to the lines asked next, in order: whether one is met and, with asks 1, a face of that
                      way told to the line's listener first
  corner              0x00341458
  line f*3 t*3 facing   0x003405D8

  between a*3 b*3     0x004D89B8
  turned f*3 t*3 p has x*3        0x004D8650 by p, with `has` about the axis x
  held f*3 t*3 p most has x*3     0x004D891C
  hook f*3 t*3 p most             the same through what Player::look calls (ours), with no axis
  acos x, sqrt x      0x00590570, 0x00601AA0, with what the C library's errno is then
  ground k            0x004EAA74
  side on             0x004EAA8C (ours: what the game's machine host does with it)

`corner` and `line` answer the lines asked, what the listener said to them, his speed, and every byte of his move part."""
import struct

import arm_original
from link_touch_read import FIELDS

OPS = ('ls',)
# Past link_touch_read.py's
AT = 0x20000000 + 0x3F8000
ANSWER, SAID, INPUT, OUTPUT, CODE = AT, AT + 0x80, AT + 0x100, AT + 0x200, AT + 0x240
LINE, SOUND, ERRNO = 0x004A8030, 0x004102BC, 0x007A9140
CORNER, PROBE, BETWEEN, TURNED, HELD = 0x00341458, 0x003405D8, 0x004D89B8, 0x004D8650, 0x004D891C
ACOS, SQRT, GROUND, SIDE = 0x00590570, 0x00601AA0, 0x004EAA74, 0x004EAA8C
HIM = {'place': 0x3D0, 'speed': 0x3DC, 'pair': 0x59C, 'angle': 0x3E8, 'number': 0x2CC}
ALL = dict(FIELDS)
ALL.update({0x16C: 1, 0x16D: 1})
NO_NUMBER = 0x7FC00000
BUDGET = 2_000_000


class LinkCornerOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.script, self.log, self.stub = orig, False, [], [], None
        for at in (LINE, SOUND):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    def _answer(self, uc, pc, size, user):
        if not self.on:
            return
        o = self.orig
        if pc == SOUND:
            self.log.append('so:%x,%x' % (o.reg(0), o.reg(1)))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
            return
        query, layers = o.reg(1), o.reg(2)
        u = o.u32
        word = lambda at: u(query + at)
        three = lambda at: ','.join('%x' % u(at + 4 * i) for i in range(3))
        byte = lambda at: o.o.read(query + at, 1)[0]
        self.log.append('ln:%x,%x,%x,%x,%x,%x,%s,%s,%x,%x,%x,%x,%s,%x' % (
            word(0), word(8), word(0xC), word(0x10) & 0xFFFF, word(0x14), word(0x18), three(word(0x1C)), three(word(0x20)), word(0x24),
            byte(0x28), byte(0x29), word(0x2C), three(query + 0x30), layers))
        hit, asks, *way = self.script.pop(0) if self.script else (0, 0, 0, 0, 0)
        if asks:
            o.o.write(ANSWER, bytes(0x3C))
            o.o.write(ANSWER + 4, struct.pack('<3I', *way))
            o.put(SAID + 0x60, hit)
            uc.reg_write(o.A.UC_ARM_REG_R0, word(4))
            uc.reg_write(o.A.UC_ARM_REG_PC, self.stub)
        else:
            uc.reg_write(o.A.UC_ARM_REG_R0, hit)
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _three(self, at, words):
        self.orig.o.write(at, struct.pack('<3I', *words))
        return at

    def _words(self, at):
        return ','.join('%x' % self.orig.u32(at + 4 * i) for i in range(3))

    def _s(self, i):
        return self.orig.uc.reg_read(getattr(self.orig.A, 'UC_ARM_REG_S%d' % i))

    def _stale(self):
        # Where the original reads a register or its stack that nothing has set (a way whose length is no number), ours takes
        # no number for the angle and no way for the turn: the original is given the same to read. A call sets s0 to s15
        # itself, so s5 to s10 go with what each call passes.
        for i in range(17, 20):
            self.orig.uc.reg_write(getattr(self.orig.A, 'UC_ARM_REG_S%d' % i), 0)
        self.orig.o.write(arm_original.STACK_TOP - 0x300, bytes(0x200))
        return [0, 0, 0, 0, 0] + [NO_NUMBER] * 6

    def _part(self):
        return self.orig.u32(self.orig.link_made.player + 0x604)

    def op(self, kind, rest):
        o = self.orig
        put, write = o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        three = lambda i: [x(i), x(i + 1), x(i + 2)]
        if verb == 'on':
            write(AT, bytes(0x300))
            # the listener in r0 told of ANSWER through its first virtual function, what it says kept, and the line's own answer given
            if self.stub is None:
                self.stub = CODE
            words = [0xE92D4010, 0xE1A04000, 0xE5902000, 0xE5922000, 0xE59F1020, 0xE12FFF32, 0xE59F101C, 0xE5912000, 0xE2822001,
                     0xE5812000, 0xE7810102, 0xE59F000C, 0xE5900000, 0xE8BD8010, ANSWER, SAID, SAID + 0x60]
            write(CODE, struct.pack('<%dI' % len(words), *words))
            o.uc.ctl_flush_tb()
            self.on, self.script, self.log = True, [], []
            return '-', [], False
        if verb == 'put':
            for i in range(0, len(w), 2):
                write(self._part() + x(i), struct.pack('<I', x(i + 1))[:ALL[x(i)]])
        elif verb == 'him':
            for i in range(1, len(w)):
                put(o.link_made.player + HIM[w[0]] + 4 * (i - 1), x(i))
        elif verb == 'lines':
            self.script = [tuple(x(i + k) for k in range(5)) for i in range(0, len(w), 5)]
        elif verb in ('corner', 'line'):
            part, self.log = self._part(), []
            write(SAID, bytes(0x80))
            put(SAID + 0x60, 0)
            got = 0
            if verb == 'corner':
                o.call(CORNER, [part], budget=BUDGET)
            else:
                got = o.call(PROBE, [part, self._three(INPUT, three(0)), self._three(INPUT + 0x10, three(3)), x(6)], budget=BUDGET) & 0xFF
            said = ','.join('%x' % o.u32(SAID + 4 + 4 * i) for i in range(o.u32(SAID)))
            pieces = [(part, 0x53C)] + ([(o.u32(part + 0x28), 0x104)] if o.u32(part + 0x28) else [])
            o.bl = ' '.join('B%x:%s:%s' % (at, bytes(o.o.read(at, n)).hex(), '1' * n) for at, n in sorted(pieces))
            return '%x;%s;%s;%s' % (got, ' '.join(self.log), said, self._words(o.link_made.player + 0x3DC)), [], False
        elif verb == 'between':
            floats = self._stale()
            o.call(BETWEEN, [self._three(INPUT, three(0)), self._three(INPUT + 0x10, three(3))], floats, budget=BUDGET)
            return '%x' % self._s(0), [], False
        elif verb in ('turned', 'held', 'hook'):
            floats = self._stale()
            start = self._three(INPUT, three(0))
            to = self._three(INPUT + 0x10, three(3))
            floats[0] = x(6)
            if verb == 'turned':
                axis = self._three(INPUT + 0x20, three(8)) if x(7) else 0
            else:
                floats[1] = x(7)
                axis = self._three(INPUT + 0x20, three(9)) if verb == 'held' and x(8) else 0
            o.call(TURNED if verb == 'turned' else HELD, [OUTPUT, start, to, axis], floats, budget=BUDGET)
            return self._words(OUTPUT), [], False
        elif verb in ('acos', 'sqrt'):
            put(ERRNO, 0)
            if verb == 'acos':
                o.call(ACOS, [], [x(0)], budget=BUDGET)
                got = self._s(0)
            else:
                got = o.call(SQRT, [x(0)], budget=BUDGET)
            return '%x,%x' % (got, o.u32(ERRNO)), [], False
        elif verb in ('ground', 'side'):
            self.log = []
            o.call(GROUND if verb == 'ground' else SIDE, [0, x(0)], budget=BUDGET)
            return ' '.join(self.log) or '-', [], False
        else:
            raise ValueError(verb)
        return '-', [], False

