"""Link's own step (src/game/player/player_step.cpp; 0x00342C24) on the original's side of startup_run.py; tests/objects/link_step_ops.cpp
runs ours. It is that of link_made_read.py's Link after link_frame_read.py's 'lf on'. One op, 'lst' and a verb; numbers are hex, floats
their bits. A name is `m` and an offset in his +0x604 (link_move_read.py's FIELDS), `c` and one in his +0x5F4 (CONTACTS), one of FIELDS or
one of link_frame_read.py's.

  on                    from here on what the step calls and isn't ported (CALLS) is answered; the walls' memory (0x001E8E70) is made, and his
                        things are given their models (their slot +0x08)
  put [name v]*         fields
  gone name             one of GONE null
  say call [ret v] [out x y z] [name v]*
                        what that call answers, what it writes where it is told to, and the fields it changes; one after the other, the last
                        stays; without any it answers 0 and changes nothing
                        For 'ball' (0x004A7620) `out` is how far it is pushed, and tell n*3 p*3 h k f number, any number of them, what its
                        listener is then told: a contact's way, place, +0x1C, +0x20, +0x24 and +0x28
  quiet                 every answer forgotten
  splash i|n id         his +0x6D4: the i-th of the effects' entries or none
  things a b f          so many things in the walls' memory, and faces
  nodes a b             so many nodes in the two lists of his +0x5F4
  colors v              the colors asked for of his model and of his things
  third 0|1             whether the flat Link's last two bodies have a third animator: the painted bow's
  bare v                that animation plays something else round and round, at the frame v, and has none of the number 0
  standin 0|1|2|3       with 1, ours answers the search for a wall itself, and the original's runs up to LOOKS and is answered there; with 3 the
                        same, for one that finds none; with 2 the original is stopped there, as not ported
  step how [n]          0x00342C24, n times; under 'standin' what REST lists, and under 1 what SHOWN does, is then cleared on both sides, and the rest compared
  holds v               from here on the bits of v: 1 the step runs his balls (0x00341D28) itself; 2 the line down goes through the world's collision; 4 so
                        do the balls (0x004A7620) and the faces gathered (0x004A8564), each still noted; 8 where he moves by himself (0x0034097C) his
                        balls are run, told and pushing
  from                  where he is becomes his last place (+0x368), as in his frame
  head x y z            where his head's joint is
  hold a b              0x00341D28
  joined                from here on his frame ('lf calc') runs the step itself
  light a b             0x001DE0E8
  splashin on what      0x001DDB70
  body is               0x002D2A74

'step', 'hold' and the last three compare what link_made_read.py does, with what was called, in order, each with what it is given and with his
place and his speed then; and the colors asked for, the walls' memory, the kind of ground of his effects and sounds, the entries' words,
the nodes and that animator's play."""
import struct

import arm_original
import link_frame_read
import link_move_read
from link_made_read import SOUND

OPS = ('lst',)
AT = arm_original.HEAP + 0x3BC000   # apart from the other modules' areas
STEP, HOLD, LIGHT, SPLASH, BODY, MEMORY = 0x00342C24, 0x00341D28, 0x001DE0E8, 0x001DDB70, 0x002D2A74, 0x001E8E70
STEP_END = 0x003441D8
COLLISION, CONTACT_TABLE = 0x00709D28, 0x006F0F80
TELLER, CONTACTS_AT = AT + 0x80, AT + 0x100
# r0: a listener; r1: contacts, of 0x3C bytes; r2: how many; r3: what is answered
TELL = struct.pack('<17I', 0xE92D40F8, 0xE1A04000, 0xE1A05001, 0xE1A06002, 0xE1A07003, 0xE3560000, 0x0A000007, 0xE1A00004, 0xE1A01005, 0xE5942000, 0xE5922000,
                   0xE12FFF32, 0xE285503C, 0xE2466001, 0xEAFFFFF5, 0xE1A00007, 0xE8BD80F8)
WALLS, WORLD = 0x00709C78, 0x00709D28
CALLS = {'faces': 0x004A8564, 'line': 0x004A8030, 'stand': 0x0038ADC0, 'balls': 0x00341D28, 'ball': 0x004A7620, 'edge': 0x0034097C, 'corner': 0x00341458,
         'sound': 0x004EAA74, 'search': 0x001EA96C, 'flatmove': 0x003408B4, 'flatplace': 0x00341C30, 'turn': 0x001E44C4, 'size': 0x002D3194,
         'made': 0x002D18BC, 'ahead': 0x001E9098}
LOOKS = 0x001EB358   # in the search: all is set out, and the first face is asked for next
NAMES = {at: name for name, at in CALLS.items()}
FIELDS = {'wall0': (0, 0x5AC, 1), 'wall2': (0, 0x5AE, 1), 'wall3': (0, 0x5AF, 1), 'wall14': (0, 0x5C0, 4), 'fixed': (0, 0x6C6, 1), 'clothes': (0, 0x4B0, 4),
          'previous': (0x614, 0x40, 2), 'flatkind': ('flat', 0xC8, 1), 'seen': (0x600, 0x104, 4)}
FIELDS.update({'last' + c: (0, 0x368 + 4 * i, 4) for i, c in enumerate('xyz')})
CONTACTS = {**{a: 4 for a in range(0x3B40, 0x3BA0, 4)}, 0x3BA4: 4, 0x3BA8: 4, 0x3BAC: 2, 0x3BAE: 1, 0x3BB4: 4}
GONE = {'machine': (0, 0x614), 'contacts': (0x604, 0x50), 'model': (0, 0x600), 'hismodel': (0x604, 0x38), 'instance': (0x600, 0x10), 'flat': (0x604, 0x28), 'slot': (0, 0x660),
        'effects': (0, 0x344), 'sounds': (0, 0x348), 'him': (0x604, 0x24), 'place': (0x604, 0x3C), 'last': (0x604, 0x40), 'way': (0x604, 0x48)}
# What a search writes before it looks and ours has nothing of; and where a wall found shows in what ours has: ranges of
# his +0x5F4, of himself and of his +0x604
REST = [(0x00, 0x08), (0x28, 0x2C), (0x48, 0x54), (0x60, 0x74), (0x78, 0x7C), (0x3BB0, 0x3BB4), (0x3DC2, 0x3DC5)]
SHOWN = {0x5F4: [(0x3B40, 0x3BB0)], 0: [(0x5AE, 0x5B0), (0x5B4, 0x5C0), (0x5C4, 0x5F4)], 0x604: [(0x58, 0x5C)]}
BUDGET = 100_000_000


class LinkStepOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.begun = orig, False, None
        self.kept = [getattr(orig.A, 'UC_ARM_REG_' + k) for k in ['R%d' % i for i in range(4, 12)] + ['D%d' % i for i in range(8, 16)] + ['SP', 'LR']]
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._looks, None, LOOKS, LOOKS))
        for at in CALLS.values():
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    def _him(self):
        return self.orig.link_made.player

    def _part(self, off):
        if off == 'flat':
            return self.orig.u32(self._part(0x604) + 0x28)
        return self.orig.u32(self._him() + off) if off else self._him()

    def _put(self, name, v):
        o = self.orig
        if name in FIELDS:
            part, off, size = FIELDS[name]
        elif name[0] == 'm' and name[1:] and all(c in '0123456789abcdef' for c in name[1:]) and int(name[1:], 16) in link_move_read.FIELDS and name not in link_frame_read.FIELDS:
            part, off = 0x604, int(name[1:], 16)
            size = link_move_read.FIELDS[off]
        elif name[0] == 'c' and name[1:3] == '3b':
            part, off = 0x5F4, int(name[1:], 16)
            size = CONTACTS[off]
        else:
            return o.link_frame.put(name, v)
        o.o.write(self._part(part) + off, struct.pack('<I', v)[:size])

    # --- what it calls ---
    def _looks(self, uc, pc, size, user):
        if self.begun:
            for k, v in self.begun:
                uc.reg_write(k, v)
            self.begun = None
            self._back(uc, 'search', 0)

    def _answer(self, uc, pc, size, user):
        if not self.on or (pc == HOLD and self.holds & 1) or (pc == CALLS['line'] and self.holds & 2) or (
                pc == CALLS['stand'] and not STEP < uc.reg_read(self.orig.A.UC_ARM_REG_LR) < STEP_END):   # his listener's own
            return
        o, u = self.orig, self.orig.u32
        r = [o.reg(i) for i in range(4)]
        s0 = uc.reg_read(o.A.UC_ARM_REG_S0)
        w = lambda at, n: ','.join('%x' % u(at + 4 * i) for i in range(n))
        name, him, moves, found = NAMES[pc], self._him(), self._part(0x604), self._part(0x5F4)
        half = lambda at: struct.unpack('<H', o.o.read(at, 2))[0]

        def none(at, *offs):   # what the caller leaves of a question as it was made
            assert not any(u(at + a) for a in offs) and half(at + 0x10) == 0xFFFF and o.u8(at + 0x29) == 1, 'a question of the step'
        if name == 'faces':
            q = r[1]
            none(q, 0, 4, 8, 0x18, 0x24)
            assert r[0] == u(WORLD) and r[2:] == [0xFF, 0] and o.u8(q + 0x28) == 0
            said = '%x,%x,%s,%s,%s' % (u(q + 0xC), u(q + 0x14), w(u(q + 0x1C), 3), w(u(q + 0x20), 3), w(q + 0x2C, 4))
        elif name == 'line':
            q = r[1]
            none(q, 0, 8, 0xC, 0x18, 0x24)
            assert r[0] == u(WORLD) and r[2] == 0xF and u(q + 0x14) == 0xFF
            said = '%x,%s,%s,%x' % (u(q + 4) == moves + 0x184, w(u(q + 0x1C), 3), w(u(q + 0x20), 3), o.u8(q + 0x28))
        elif name == 'ball':
            q = r[1]
            assert r[0] == u(COLLISION) and r[2] == 0xFF and half(q + 0x10) == 0xFFFF and not (u(q + 8) or u(q + 0x18))
            assert not u(q + 0x24) or self.holds & 4   # the world has written there how long the way was, when the same is asked again
            assert u(q + 4) in (0, moves + 0x14)
            said = '%s,%x,%x,%x,%s,%s,%x,%x,%s,%x,%x,%x' % (w(u(q), 3) if u(q) else '-', u(q + 4) != 0, u(q + 0xC), u(q + 0x14), w(u(q + 0x1C), 3), w(u(q + 0x20), 3), o.u8(q + 0x28), o.u8(q + 0x29),
                                                         w(q + 0x2C, 4), s0, uc.reg_read(o.A.UC_ARM_REG_S1), o.u8(moves + 0x164))
            o.links.log.append('%s:%s:%s' % (name, said, w(him + 0x3D0, 6)))
            return None if self.holds & 4 else self._ball(uc, u(q), u(q + 4))
        elif name == 'stand':
            said = '%x,%s,%x,%x,%x,%x' % (r[0] == moves + 0x324, w(r[1] + 4, 3), u(r[1] + 0x1C), half(r[1] + 0x20), u(r[1] + 0x28), r[2])
        elif name == 'sound':
            assert r[0] == u(SOUND)
            said = '%x' % r[1]
        elif name == 'search':
            q = r[1]
            assert u(q + 0x7C) == q + 0x80 and r[0] == u(moves + 0x50)
            said = '%s,%s,%s,%s,%s,%s' % (w(q, 0x1F), w(q + 0x90, 1), o.o.read(q + 0x94, 4).hex(), w(u(q + 0x98), 3) if u(q + 0x98) else '-', u(q + 0x9C) and u(q + 0x9C) - found, u(q + 0xA0) and u(q + 0xA0) - found)
        elif name == 'turn':
            assert r[0] == r[3] == him + 0x5AC
            said = w(r[2], 3)
        elif name == 'size':
            assert r[0] == u(moves + 0x28)
            said = '%x,%x,%x,%x' % (r[2], r[3], s0, half(uc.reg_read(o.A.UC_ARM_REG_SP)))
        elif name == 'ahead':
            assert r[0] == found
            said = '%x,%x' % (r[2], s0)
        elif name == 'made':
            assert r[0] == u(moves + 0x28)
            said = ''
        else:
            assert r[0] == moves
            said = '%x,%x' % (r[1], r[2]) if name == 'balls' else ''
        if name != 'search' or not self.standin:   # ours is not a call then
            o.links.log.append('%s:%s:%s' % (name, said, w(him + 0x3D0, 6)))
        if name == 'faces' and self.holds & 4:
            return
        if name == 'edge' and self.holds & 8:
            for k, v in (('R1', 1), ('R2', 1), ('PC', HOLD)):
                uc.reg_write(getattr(o.A, 'UC_ARM_REG_' + k), v)
            return
        if name == 'search' and self.standin == 2:
            from startup_run import Fault
            raise Fault('notported@%x' % pc)
        if name == 'search' and self.standin:
            self.begun = [(k, uc.reg_read(k)) for k in self.kept]   # it runs itself, up to where it looks
            return
        self._back(uc, name, r[0] if name != 'turn' and name != 'ahead' else r[1])

    def _ball(self, uc, out, listener):
        o, self.tells = self.orig, []
        self._back(uc, 'ball', out)
        if listener and self.tells:
            o.o.write(CONTACTS_AT, b''.join(struct.pack('<8IH2x2I16x', CONTACT_TABLE, *t[:7], t[7], *t[8:]) for t in self.tells))
            for i, v in enumerate((listener, CONTACTS_AT, len(self.tells), uc.reg_read(o.A.UC_ARM_REG_R0))):
                uc.reg_write(getattr(o.A, 'UC_ARM_REG_R%d' % i), v)
            uc.reg_write(o.A.UC_ARM_REG_PC, TELLER)

    def _back(self, uc, name, out):
        o, back, said = self.orig, 0, self.says.get(name)
        if said:
            back = self._do(said[0], out)
            self.says[name] = said[1:] or said
        uc.reg_write(o.A.UC_ARM_REG_R0, back)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _do(self, words, out):
        back, w = 0, list(words)
        while w:
            name = w.pop(0)
            if name == 'ret':
                back = int(w.pop(0), 16)
            elif name == 'out':
                given = struct.pack('<3I', *(int(w.pop(0), 16) for _ in range(3)))
                if out:
                    self.orig.o.write(out, given)
            elif name == 'tell':
                self.tells.append([int(w.pop(0), 16) for _ in range(10)])
            else:
                self._put(name, int(w.pop(0), 16))
        return back

    # --- what is compared ---
    def _colors(self):
        u, him = self.orig.u32, self._him()
        out = [u(u(him + 0x600) + 0x10) if u(him + 0x600) else 0] + [u(u(him + a) + 4) if u(him + a) else 0 for a in range(0x630, 0x694, 4)]
        return [u(i + 0x150) if i else 0 for i in out]

    def _third(self, v):
        for i in (2, 3):
            self.orig.put(self._part('flat') + 0x28 + 0x28 * i + 0xC, v)

    def _clear(self):
        for part, ranges in {**(SHOWN if self.standin == 1 else {}), None: REST}.items():
            for a, b in ranges:
                self.orig.o.write(self._part(0x5F4 if part is None else part) + a, bytes(b - a))

    def _run(self, at, *args, n=1):
        o, u = self.orig, self.orig.u32
        o.links.log = o.link_made.log = []
        joined, o.link_frame.steps = o.link_frame.steps, True
        for _ in range(n):
            o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        o.link_frame.steps = joined
        if self.standin:
            self._clear()
        him = self._him()
        out = '|' + ','.join('%x%x' % (o.u8(c + 1), o.u8(c + 0x15)) if c else '-' for c in self._colors())
        walls = u(WALLS)
        for i in range(2 if walls else 0):
            t = walls + 0x14 * i
            free, at_ = [], u(t + 0xC)
            while at_ and len(free) < 6:
                free.append('%x' % ((at_ - u(t + 0x10)) // 0x80))
                at_ = u(at_)
            out += '|%x:%s' % (u(t), ','.join(free))
        out += '|%x' % (u(walls + 0x28) if walls else 0)
        effects, sounds = u(him + 0x344), u(him + 0x348)
        out += '|%x,%x' % (u(effects + 0x24) if effects else 0, u(sounds + 0x1C) if sounds else 0)
        out += '|' + ','.join('%x' % u(o.link_frame.entry(i) + a) for i in range(4) for a in (0x18, 0x1C, 0x3C))
        out += '|' + ','.join('%d%d' % (u(AT + 8 * i) != 0, u(AT + 8 * i + 4) != 0) for i in range(6))
        flat = u(self._part(0x604) + 0x28)
        third = u(flat + 0x28 + 0x28 * 3 + 0xC) if flat else 0
        if third:
            p = u(third + 0x14)
            out += '|%x,%x,%x,%x,%x' % (u(p), u(p + 8), u(p + 0x10), o.u8(p + 0x1C), o.u8(p + 0x26))
            self._third(0)   # ours has the bow's there in a place of its own
            answer = o.link_made._after('0' + out)
            self._third(third)
        else:
            answer = o.link_made._after('0' + out)
        o.links.log = []
        return answer

    def op(self, kind, rest):
        o, u, put = self.orig, self.orig.u32, self.orig.put
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if verb == 'on':
            self.on, self.says, self.standin, self.holds = True, {}, 0, 0
            o.o.write(AT, bytes(0x40))
            o.o.write(TELLER, TELL)
            o.uc.ctl_flush_tb()
            o.course._in_heap(lambda: o.call(MEMORY, [], budget=BUDGET))
            for off in range(0x630, 0x694, 4):   # as a stage does
                thing = self._part(off)
                o.course._in_heap(lambda: o.call(u(u(thing) + 8), [thing], budget=BUDGET))
        elif verb == 'put':
            for name, v in zip(w[::2], w[1::2]):
                self._put(name, int(v, 16))
        elif verb == 'gone':
            if w[0] == 'walls':
                put(WALLS, 0)
            elif w[0] == 'world':
                put(link_frame_read.WORLD_PTR, 0)
            elif w[0] == 'set':
                put(self._part(0x660) + 4, 0)
            elif w[0] == 'colors':
                put(u(self._part(0x600) + 0x10) + 0x150, 0)
            else:
                part, off = GONE[w[0]]
                put(self._part(part) + off, 0)
        elif verb == 'say':
            self.says.setdefault(w[0], []).append(w[1:])
        elif verb == 'quiet':
            self.says = {}
        elif verb == 'splash':
            put(self._him() + 0x6D4, 0 if w[0] == 'n' else o.link_frame.entry(x(0)))
            put(self._him() + 0x6D8, x(1))
        elif verb == 'things':
            for i in range(2):
                t = u(WALLS) + 0x14 * i
                for _ in range(x(i)):
                    s = u(t + 0xC)
                    put(t + 0xC, u(s))
                    put(u(t + 8) + 4 * u(t), s)
                    put(t, u(t) + 1)
            put(u(WALLS) + 0x28, x(2))
        elif verb == 'nodes':
            at = AT
            for i in range(2):
                head = self._part(0x5F4) + 8 + 0x10 * i
                for _ in range(x(i)):
                    last = u(head)
                    put(at, last)
                    put(at + 4, head)
                    put(last + 4, at)
                    put(head, at)
                    put(head + 8, u(head + 8) + 1)
                    at += 8
        elif verb == 'colors':
            for c in self._colors():
                if c:
                    o.o.write(c + 1, bytes([x(0)]))
                    o.o.write(c + 0x15, bytes([x(0)]))
        elif verb == 'third':
            self._third(u(self._part('flat') + 0x14) if x(0) else 0)
        elif verb == 'bare':
            animator = u(self._part('flat') + 0x14)
            put(u(animator + 8), 0)
            put(u(animator + 0x14), 1)
            put(u(animator + 0x14) + 8, x(0))
            o.o.write(u(animator + 0x14) + 0x1C, b'\1')
        elif verb == 'standin':
            self.standin = x(0)
        elif verb == 'holds':
            self.holds = x(0)
        elif verb == 'head':
            model = self._part(0x600)
            at = u(u(u(model + 0x10) + 0x24) + 0x14) + 0x30 * u(model + 0x88)
            for i in range(3):
                put(at + 0xC + 0x10 * i, x(i))
        elif verb == 'from':
            o.o.write(self._him() + 0x368, bytes(o.o.read(self._him() + 0x3D0, 12)))
        elif verb == 'hold':
            holds, self.holds = self.holds, self.holds | 1
            answer = self._run(HOLD, self._part(0x604), x(0), x(1))
            self.holds = holds
            return answer
        elif verb == 'joined':
            o.link_frame.steps = True
        elif verb == 'step':
            return self._run(STEP, self._part(0x604), x(0), 0, n=x(1) if len(w) > 1 else 1)
        elif verb == 'light':
            return self._run(LIGHT, self._him(), x(0), x(1))
        elif verb == 'splashin':
            return self._run(SPLASH, self._him(), x(0), x(1))
        elif verb == 'body':
            return self._run(BODY, u(self._part(0x604) + 0x28), x(0))
        else:
            raise ValueError(verb)
        return nothing
