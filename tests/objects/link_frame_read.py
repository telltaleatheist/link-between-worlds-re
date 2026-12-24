"""Link's own frame (src/game/player/player_frame.cpp; 0x001DE420) on the original's side of startup_run.py; tests/objects/link_frame_ops.cpp
runs ours. He is made by link_made_read.py's 'lk make'. One op, 'lf' and a verb; numbers are hex, floats their bits.

  on                  from here on what his frame calls and isn't ported is answered, with his machine's frame (0x002927A0, 0x002904F8);
                      the statics of 0x005E32F8 and 0x005C88D4 are made; no sound is left to be started, and his ring takes none
  put [name v]*       fields of his and of his parts (FIELDS)
  gone name           one of GONE null
  button i 0|1        the button slot i has no Link, or has
  stick x y           the stick
  corners a b         the two angles off the level, on a wall, from which the stick counts for nothing (0x00710DB4), and for less (0x00710DB8)
  yaw v               the camera's
  head x y z          where his head's joint is
  event n|2|4|o       the event that runs: none, two of his machine's, or another
  flag i v            a flag of the events'
  room k n            the world's room
  held c n [b]        an actor of the class c (CLASSES), or '-' none, in the second place of the actors' table while his frame runs, with
                      the number n and +0x4F1 b
  run i|n v           his +0x6DC: the i-th of the effects' entries or none, and v
  entry i v f s g     that entry's +0x1C, +0x3C, its set (links_read.py's 'lnemit', or 'n') and +0x24
  say kind v          0x0053F5E0's answer
  say wall v*         0x0052E454's, one after the other; the last stays
  say place v x y z   0x0053F758's, and what it writes
  say way x y z       what 0x004D891C writes
  calc                0x001DE420
  whole               from here on only his machine's frame (0x002927A0, 0x002904F8) and what is shown of him (0x001DC9C8) are answered, and what his step asks
  walks k|0           his machine's frame, answered, makes him go where the stick says, the way it says, k a frame at most
  play n              what the world does of a frame, n times: may he move (0x0014DDEC), and 0x001DE420 if he may; how often he did
  ask r1 r2           0x001DCE44
  ahead r1            0x0052E620
  slot i              0x001DDAF0: which

'calc', 'play', 'ask' and 'ahead' compare what link_made_read.py does, with what was asked, in order; and the entries' words."""
import struct

import arm_original
import links_read
from link_made_read import EVENTS, INPUT, LINKS, PAD, SOUND

OPS = ('lf',)
AT = arm_original.HEAP + 0x3B4000   # past link_made_read.py's
CAMERA, VIEW, ACTOR, OTHER = AT, AT + 0x100, AT + 0x400, AT + 0xB00
FRAME, ASK, AHEAD, SLOT = 0x001DE420, 0x001DCE44, 0x0052E620, 0x001DDAF0
STEPPED = 0x001DE6B4   # in his frame, after his step
MAY, WAY = 0x0014DDEC, 0x004D80A4
MOVE, SHOW, PLACE, HOLD, BLOCKED, KIND, LAST = 0x00342C24, 0x001DC9C8, 0x0053F758, 0x004D891C, 0x0052E454, 0x0053F5E0, 0x002904F8
STATICS, TAKE_ENTRY, HEAD, SET_FLAG = (0x005E32F8, 0x005C88D4), 0x002DEB34, 0x0053ECB4, 0x004CDF40
CAMERA_PTR, ACTORS_PTR, WORLD_PTR = 0x00708998, 0x00706E20, 0x00709DF8
CLASSES = {'a': 0x006ED844, 'm': 0x006C7D70, 'h': 0x006C73C0}   # way_in_over.py's: an actor, one of 0x006F64F4, one of 0x007260D0
# name: (where he has the part, or 0 for himself; the offset; the size)
FIELDS = {'quiet': (0, 0x6BB, 1), 'way': (0, 0x3E8, 4), 'held': (0, 0x620, 4), 'free': (0, 0x5B0, 4), 'tofree': (0, 0x5A8, 4),
          'wallnow': (0, 0x5AD, 1), 'wallx': (0, 0x5B4, 4), 'wallz': (0, 0x5BC, 4), 'hearts': (0, 0x598, 1), 'most': (0, 0x599, 1),
          'looks': (0, 0x6BF, 1), 'taken': (0, 0x6C2, 1), 'calm': (0, 0x6C3, 1), 'nowall': (0, 0x6C5, 1), 'nowall2': (0, 0x6C7, 1), 'pull': (0, 0x718, 4),
          'item26': (0, 0x40C + 0x28 + 4 * 0x26, 4),
          'left': (0x5F8, 0x10, 4), 'use': (0x5F8, 0x14, 4), 'warned': (0x5F8, 0x18, 4), 'wait': (0x5F8, 0x1C, 4), 'filling': (0x5F8, 0x20, 4),
          'fillto': (0x5F8, 0x28, 4), 'fillnow': (0x5F8, 0x2C, 4), 'big': (0x5F8, 0x38, 1), 'used': (0x5F8, 0x39, 1),
          'dead': (0x5FC, 0x18, 4), 'slow': (0x5FC, 0x1C, 4), 'slowof': (0x5FC, 0x20, 4), 'far': (0x5FC, 0x24, 4), 'side': (0x5FC, 0x28, 4),
          'stickway': (0x5FC, 0x2C, 4), 'addx': (0x5FC, 0x30, 4), 'addy': (0x5FC, 0x34, 4),
          'ground': (0x604, 0x324, 1), 'groundis': (0x604, 0x328, 4), 'groundkind': (0x604, 0x33C, 1), 'weight': (0x604, 0x15C, 4),
          'stood': (0x604, 0x168, 1),
          'state': (0x614, 0x42, 2), 'm20': (0x614, 0x20, 1), 'm7c': (0x614, 0x7C, 1), 'mcd': (0x614, 0xCD, 1),
          'request': ('action', 4, 2), 'frames': (0x614, 0x44, 4), 'keeps': (0x614, 0xD0, 1), 'found': (0x5F4, 0x3BAE, 1), 'foundword': (0x5F4, 0x3BA4, 4), 'nohow': (0x618, 0x30, 4), 'isplace': (0x618, 0x2C, 1)}
for _i, _c in enumerate('xyz'):
    FIELDS.update({'at' + _c: (0, 0x3D0 + 4 * _i, 4), 'speed' + _c: (0, 0x3DC + 4 * _i, 4), 'look' + _c: (0, 0x70C + 4 * _i, 4),
                   'pair' + _c: (0, 0x59C + 4 * _i, 4), 'wallat' + _c: (0x5F4, 0x3B40 + 4 * _i, 4), 'wallway' + _c: (0x5F4, 0x3B64 + 4 * _i, 4),
                   'place' + _c: (0x618, 0x14 + 4 * _i, 4)})
for _i in range(3):
    FIELDS.update({'b%d%s' % (_i, _n): (0, 0x694 + 0xC * _i + _a, 1) for _n, _a in (('n', 4), ('has', 5), ('ask', 6), ('a', 8), ('b', 9))})
GONE = {'machine': 0x614, 'gauge': 0x5F8, 'stick': 0x5FC, 'moves': 0x604, 'hits': 0x608, 'place': 0x618, 'contacts': 0x5F4, 'model': 0x600,
        'effects': 0x344}
BUDGET = 100_000_000


class LinkFrameOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.steps, self.inside, self.whole, self.walks = orig, False, False, False, False, None   # `steps`: his step runs (link_step_read.py), and `inside` it
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stepped, None, STEPPED, STEPPED))
        for at in (MOVE, SHOW, PLACE, HOLD, BLOCKED, KIND, LAST):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    def _answer(self, uc, pc, size, user):
        if not self.on or self.inside or (self.whole and pc not in (SHOW, LAST)):
            return
        if self.steps and pc == MOVE:
            self.inside = True
            return
        o = self.orig
        r = [o.reg(i) for i in range(4)]
        s = [uc.reg_read(getattr(o.A, 'UC_ARM_REG_S%d' % i)) for i in range(2)]
        three = lambda at: ','.join('%x' % o.u32(at + 4 * i) for i in range(3))
        said, back = '%x,%x' % (pc, r[0]), 0
        if pc == MOVE:
            said += ',%x,%x' % (r[1], r[2])
        elif pc == PLACE:
            said += ',%x' % r[1]
            back = self.place[0]
            o.o.write(r[1], struct.pack('<3I', *self.place[1:]))
        elif pc == HOLD:
            said = '%x,%s,%s,%x,%x,%x' % (pc, three(r[1]), three(r[2]), *s, r[3])
            o.o.write(r[0], struct.pack('<3I', *self.way))
        elif pc == BLOCKED:
            said += ',%s,%x,%x' % (three(r[1]), s[0], r[2])
            back = self.walls[0]
            self.walls = self.walls[1:] or self.walls
        elif pc == KIND:
            back = self.kind
        o.links.log.append(said)
        uc.reg_write(o.A.UC_ARM_REG_R0, back)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _stepped(self, uc, pc, size, user):
        self.inside = False

    def walk(self, uc):
        """In place of his machine's frame: the way the stick says, by the game's own function, written where the machine says where he is to go."""
        o, him = self.orig, self.orig.link_made.player
        far, way = struct.unpack('<f', o.o.read(o.u32(him + 0x5FC) + 0x24, 4))[0], o.u32(o.u32(him + 0x5FC) + 0x2C)
        if far == 0:
            return
        o.put(him + 0x3E8, way)
        for k, v in (('R0', him + 0x59C), ('R1', way), ('S0', struct.unpack('<I', struct.pack('<f', far * self.walks))[0]), ('PC', WAY)):
            uc.reg_write(getattr(o.A, 'UC_ARM_REG_' + k), v)

    def put(self, name, v):
        o, him = self.orig, self.orig.link_made.player
        part, off, size = FIELDS[name]
        o.o.write((o.u32(o.u32(him + 0x614) + 0x48) if part == 'action' else o.u32(him + part) if part else him) + off, struct.pack('<I', v)[:size])

    def entry(self, i):
        o = self.orig
        return o.u32(o.u32(o.u32(links_read.SINGLETON) + 0x10) + 0x14) + 0x40 * i

    def _run(self, at, *args, n=1):
        o = self.orig
        o.links.log = o.link_made.log = []
        actors = o.u32(ACTORS_PTR)
        place = actors and o.u32(actors + 0x3DBC0) + 4
        kept = place and o.u32(place)
        if place and self.held:
            o.put(place, ACTOR)
        moved = 0
        for _ in range(n):
            if at == MAY:
                may = o.course._in_heap(lambda: o.call(MAY, list(args), budget=BUDGET))
                moved += may
                if not may:
                    continue
            got = o.course._in_heap(lambda: o.call(FRAME if at == MAY else at, list(args), budget=BUDGET))
        if at == MAY:
            got = moved
        if place:
            o.put(place, kept)
        entries = ' '.join('%x,%x,%x' % (o.u32(self.entry(i) + 0x18) != 0, o.u32(self.entry(i) + 0x1C), o.u32(self.entry(i) + 0x3C)) for i in range(4))
        answer = o.link_made._after('%x;%s' % (got if at != FRAME else 0, entries))
        o.links.log = []
        return answer

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        him = o.link_made.player
        nothing = ('-', [], False)
        if verb == 'on':
            self.steps, self.inside, self.whole, self.walks = False, False, False, None
            self.on, self.held, self.kind, self.walls, self.place, self.way = True, False, 0, [0], [0] * 4, [0] * 3
            for at in STATICS:
                o.call(at, [], budget=BUDGET)
            while o.call(TAKE_ENTRY, [u(SOUND)]):
                pass
            write(u(u(SOUND) + 0x40) + 0x84, bytes(2))
            write(CAMERA, bytes(0x100))
            write(VIEW, bytes(0x300))
            put(CAMERA_PTR, CAMERA)
            put(CAMERA + 0x18, VIEW)
        elif verb == 'put':
            for name, v in zip(w[::2], w[1::2]):
                self.put(name, int(v, 16))
        elif verb == 'gone':
            if w[0] in GONE:
                put(him + GONE[w[0]], 0)
            else:
                put({'events': EVENTS, 'world': WORLD_PTR, 'sound': SOUND, 'camera': CAMERA_PTR, 'view': CAMERA + 0x18, 'actors': ACTORS_PTR,
                     'input': (u(him + 0x5FC) or him) + 0x14, 'part': (u(him + 0x618) or him) + 0x10, 'action': (u(him + 0x614) or him) + 0x48}[w[0]], 0)
        elif verb == 'button':
            put(him + 0x694 + 0xC * x(0), him if x(1) else 0)
        elif verb == 'stick':
            write(PAD + 0x340 + 0x118, struct.pack('<2I', x(0), x(1)))
        elif verb == 'corners':
            write(0x00710DB4, struct.pack('<2I', x(0), x(1)))
        elif verb == 'yaw':
            put(VIEW + 0x1A8, x(0))
        elif verb == 'head':
            at = o.call(HEAD, [u(him + 0x600)], budget=BUDGET)
            for i in range(3):
                put(at + 0xC + 0x10 * i, x(i))
        elif verb == 'event':
            put(u(EVENTS) + 0x44, {'n': lambda: 0, 'o': lambda: OTHER}[w[0]]() if w[0] in 'no' else u(u(him + 0x614) + 0x60 + 4 * x(0)))
        elif verb == 'flag':
            o.call(SET_FLAG, [u(EVENTS), x(0), x(1)], budget=BUDGET)
        elif verb == 'room':
            put(u(WORLD_PTR) + 0x18, x(0))
            put(u(WORLD_PTR) + 0x1C, x(1))
        elif verb == 'held':
            self.held = w[0] != '-'
            write(ACTOR, bytes(0x700))
            if self.held:
                put(ACTOR, CLASSES[w[0]])
                put(ACTOR + 0x2CC, x(1))
                write(ACTOR + 0x4F1, bytes([x(2)]))
        elif verb == 'run':
            put(him + 0x6DC, 0 if w[0] == 'n' else self.entry(x(0)))
            put(him + 0x6E0, x(1))
        elif verb == 'entry':
            e = self.entry(x(0))
            put(e + 0x1C, x(1))
            put(e + 0x3C, x(2))
            put(e + 0x20, 0 if w[3] == 'n' else links_read.SETS + 0x10 * x(3))
            put(e + 0x24, x(4))
        elif verb == 'say':
            v = [int(a, 16) for a in w[1:]]
            if w[0] == 'kind':
                self.kind = v[0]
            else:
                setattr(self, {'wall': 'walls', 'place': 'place', 'way': 'way'}[w[0]], v)
        elif verb == 'calc':
            return self._run(FRAME, him)
        elif verb == 'whole':
            self.whole = True
        elif verb == 'walks':
            self.walks = struct.unpack('<f', struct.pack('<I', x(0)))[0] if x(0) else None
        elif verb == 'play':
            return self._run(MAY, him, n=x(0))
        elif verb == 'ask':
            return self._run(ASK, him, x(0), x(1))
        elif verb == 'ahead':
            return self._run(AHEAD, him, x(0))
        elif verb == 'slot':
            got = o.call(SLOT, [him, x(0)], budget=BUDGET)
            return '%x' % ((got - him - 0x694) // 0xC if got else 0xFF), [], False
        else:
            raise ValueError(verb)
        return nothing
