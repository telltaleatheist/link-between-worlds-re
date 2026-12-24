"""Where Link last stood well (src/game/player/player_good_place.cpp; 0x0034097C) on the original's side of startup_run.py;
tests/objects/link_good_place_ops.cpp runs ours. The Link is link_made_read.py's, the actors link_touch_read.py's. One op, 'lgp' and a verb;
numbers are hex, floats their bits. A name is `m` and an offset in his +0x604 (link_move_read.py's FIELDS), one of FIELDS or one of
link_frame_read.py's.

  on                    from here on the balls that hold him (0x00341D28), the lines (0x004A8030) and a moved ball (0x004A7620) are answered
  put [name v]*         fields
  was n                 he is in the state n, of the kind 2 or 6, with an action of its kind
  number n              the number of the room he is in (0x00581D60)
  quiet                 no answer left, and the lines answered again
  balls [name v]*       what the next of 0x00341D28 changes; without any it changes nothing
  line met T*, ball met T*   the next one's answer, and what its listener is told first, each a T: way*3 place*3 +0x1C +0x20 +0x24 number.
                        Without any it answers 0 and tells nothing
  real                  the lines go through the world's collision
  gone name             one of GONE null

  edge                  0x0034097C, as his step calls it
  keep x y z all any    0x00341A34; by: the same as his machine calls it
  fits x y z g          0x003418E0
  none, stays           0x0053FC7C, 0x0053FF58

The last six compare what link_made_read.py does, with what was called, in order, each with what it is given and with his place and his
speed then, and what the listeners said."""
import struct

import arm_original
from link_frame_read import FIELDS as FRAME, WORLD_PTR
from link_move_read import FIELDS as MOVES

OPS = ('lgp',)
AT = arm_original.HEAP + 0x3F9000   # apart from the other modules' areas
INPUT, TELLER, CONTACTS, ROOM = AT, AT + 0x20, AT + 0x100, 60
EDGE, KEEP, FITS, NONE, STAYS = 0x0034097C, 0x00341A34, 0x003418E0, 0x0053FC7C, 0x0053FF58
CALLS = {0x00341D28: 'balls', 0x004A8030: 'line', 0x004A7620: 'ball'}
MAP, STATES, WORLD, CONTACT_TABLE = 0x0070C8E0, 0x007111A8, 0x00709D28, 0x006F0F80
MAKE_SWORD = 0x006542BC   # the machine's builder of the sword's action
BASE, VTABLES = 0x002D5C70, {2: 0x006E0754, 6: 0x006E3038}   # what every action begins as, and the two kinds that are asked
FIELDS = {'frames': (0x614, 0x44, 4), 'keeps': (0x614, 0xD0, 1), 'a160': ('action', 0x160, 4), 'a144': ('action', 0x144, 4)}
FIELDS.update({'last' + c: (0, 0x368 + 4 * i, 4) for i, c in enumerate('xyz')})
GONE = {'him': (0x604, 0x24), 'machine': (0, 0x614), 'place': (0x604, 0x3C), 'last': (0x604, 0x40), 'speed': (0x604, 0x44), 'pair': (0x604, 0x60),
        'action': (0x614, 0x48), 'moves': (0, 0x604)}
# r0: a listener; r1: contacts, of 0x3C bytes; r2: how many; r3: what is answered. What it says of each is kept at the contact's last byte
TELL = struct.pack('<18I', 0xE92D40F8, 0xE1A04000, 0xE1A05001, 0xE1A06002, 0xE1A07003, 0xE3560000, 0x0A000008, 0xE1A00004, 0xE1A01005, 0xE5942000, 0xE5922000,
                   0xE12FFF32, 0xE5C5003B, 0xE285503C, 0xE2466001, 0xEAFFFFF4, 0xE1A00007, 0xE8BD80F8)
BUDGET = 100_000_000


class LinkGoodPlaceOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on = orig, False
        for at in CALLS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    @property
    def him(self):
        return self.orig.link_made.player

    def _part(self, off):
        u = self.orig.u32
        return self.him if not off else u(u(self.him + 0x614) + 0x48) if off == 'action' else u(self.him + off)

    def _put(self, name, v):
        if name in FIELDS:
            part, off, size = FIELDS[name]
        elif name == 'm7c' or name not in FRAME:   # his machine has one of that name too
            part, off = 0x604, int(name[1:], 16)
            size = MOVES[off]
        else:
            part, off, size = FRAME[name]
        self.orig.o.write(self._part(part) + off, struct.pack('<I', v)[:size])

    def _answer(self, uc, pc, size, user):
        if not self.on or self.told is None:
            return
        o, u = self.orig, self.orig.u32
        q, name = o.reg(1), CALLS[pc]
        three = lambda at: ','.join('%x' % u(at + 4 * i) for i in range(3))
        s = lambda i: uc.reg_read(getattr(o.A, 'UC_ARM_REG_S%d' % i))
        if name == 'balls':
            assert o.reg(0) == self._part(0x604)
            said = '%x,%x' % (q, o.reg(2))
        else:
            assert o.reg(0) == u(WORLD)
            byte = lambda at: o.o.read(q + at, 1)[0]
            said = '%x,%x,%x,%x,%x,%x,%s,%s,%x,%x,%x,%x' % (u(q), u(q + 8), u(q + 0xC), u(q + 0x10) & 0xFFFF, u(q + 0x14), u(q + 0x18), three(u(q + 0x1C)), three(u(q + 0x20)),
                                                            u(q + 0x24), byte(0x28), byte(0x29), o.reg(2))
            if name == 'ball':
                said += ',%x,%s,%x,%x' % (u(q + 0x2C), three(q + 0x30), s(0), s(1))
        self.log.append('%s:%s:%s,%s' % (name, said, three(self.him + 0x3D0), three(self.him + 0x3DC)))
        if name == 'line' and self.real:
            return
        answers = self.says[name]
        said = answers.pop(0) if answers else [0]
        back = uc.reg_read(o.A.UC_ARM_REG_LR)
        if name == 'balls':
            for k, v in zip(said[::2], said[1::2]):
                self._put(k, int(v, 16))
            uc.reg_write(o.A.UC_ARM_REG_PC, back)
            return
        met, tells = said[0], [said[i:i + 10] for i in range(1, len(said), 10)]
        at = CONTACTS + 0x3C * self.told
        self.told += len(tells)
        assert self.told <= ROOM
        o.o.write(at, b''.join(struct.pack('<8IH2x2I16x', CONTACT_TABLE, *t[:7], t[7], *t[8:]) for t in tells))
        for i, v in enumerate((u(q + 4), at, len(tells), met)):
            uc.reg_write(getattr(o.A, 'UC_ARM_REG_R%d' % i), v)
        uc.reg_write(o.A.UC_ARM_REG_PC, TELLER)

    def _run(self, at, *args, mask=0xFFFFFFFF):
        o = self.orig
        self.log, self.told = [], 0
        got = o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET)) & mask
        said = ''.join('%x' % o.o.read(CONTACTS + 0x3C * i + 0x3B, 1)[0] for i in range(self.told))
        self.told, o.links.log, o.link_made.log = None, [], []
        return o.link_made._after('%x|%s|%s' % (got, ' '.join(self.log), said))

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        if verb == 'on':
            self.on, self.says, self.real, self.told = True, {n: [] for n in CALLS.values()}, False, None
            write(AT, bytes(0x100 + 0x3C * ROOM))
            write(TELLER, TELL)
            o.uc.ctl_flush_tb()
        elif verb == 'put':
            for name, v in zip(w[::2], w[1::2]):
                self._put(name, int(v, 16))
        elif verb == 'was':
            m = self._part(0x614)
            write(m + 0x42, struct.pack('<H', x(0)))
            kind, action = o.u8(STATES + 16 * x(0)), self._part('action')
            if kind == 2:   # the sword's, made whole, and once: its target joins the heap
                if u(action) != VTABLES[2]:
                    write(action, bytes(0x1CC))
                    o.course._in_heap(lambda: o.call(MAKE_SWORD, [m]))
            else:
                write(action, bytes(0x1CC))
                o.call(BASE, [action, m + 0x4C])
                put(action, VTABLES[kind])
        elif verb == 'number':
            stage = u(u(MAP) + 0x38)
            put(stage + 0x183C + 0x50C * struct.unpack('<H', o.o.read(stage + 0x15B40, 2))[0] + 0x3C0, x(0))
        elif verb == 'quiet':
            self.says, self.real = {n: [] for n in CALLS.values()}, False
        elif verb == 'balls':
            self.says['balls'].append(w)
        elif verb in ('line', 'ball'):
            self.says[verb].append([int(v, 16) for v in w])
        elif verb == 'real':
            self.real = True
        elif verb == 'gone':
            if w[0] in ('world', 'map'):
                put(WORLD_PTR if w[0] == 'world' else MAP, 0)
            else:
                part, off = GONE[w[0]]
                put(self._part(part) + off, 0)
        elif verb == 'edge':
            return self._run(EDGE, self._part(0x604), mask=0)
        elif verb in ('keep', 'by', 'fits'):
            write(INPUT, struct.pack('<3I', x(0), x(1), x(2)))
            return self._run(FITS if verb == 'fits' else KEEP, self._part(0x604), INPUT, *map(lambda v: int(v, 16), w[3:]), mask=0 if verb == 'by' else 0xFF)
        elif verb in ('none', 'stays'):
            return self._run(NONE if verb == 'none' else STAYS, self._part(0x614), mask=0xFF)
        else:
            raise ValueError(verb)
        return '-', [], False
