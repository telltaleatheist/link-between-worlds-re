"""What Link's sword does as it touches something (src/game/player/sword_hit.cpp) on the original's side of startup_run.py;
tests/objects/sword_hit_ops.cpp runs ours. The Link is link_made_read.py's, the effects links_read.py's. One op, 'sw' and a verb; numbers are hex,
floats their bits.

  make                 the sword's action: the original's by its constructor (0x0032079C); and the lights' singleton, its first light made
                       (0x0026FCE8), with one light and one copy of its own
  put [name v]*        FIELDS of his, of his machine and of the action
  pair c|d i|n id      the effect the action keeps at +0x19C or +0x1A4: the pool's i-th entry, or none, by the number id; it and its set are not
                       ending yet
  actor c n            an actor of the class c ('a' any, 'm' one that has sounds), or '-' none, in the second place of the actors' table while a verb
                       below runs, with the number n
  gone what            'singleton' (the lights'), 'light' (its first), 'effects'
  met n f k a*3 p*3    0x0031EBA0 told of a shape of the actor n ('h': himself), with the mark f and the flags k, at a, met at p
  hits s n f k p*3     0x0014FF9C, s the word at +0x11C
  rebound s k p*3 [i]  0x0014E9A0 at the actor in the table, or himself when there is none
  shape x*3 w h        what the sword cuts with: where, how wide and how high
  ask n f k r x*3      0x004EDD4C: a ball of the actor n's, r wide, there, asks the sword's target, which tells the action

The last four compare what link_made_read.py does, with the answer, what the action's fields are, the actor's own, and the light."""
import struct

import arm_original
import links_read

OPS = ('sw',)
AT = arm_original.HEAP + 0x3BA000   # past links_read.py's sets
ACTION, ANSWER, PLACE, QUERY, BALL, PUSH, LIGHT, INSTANCES, HELD, LIGHTS = (AT + a for a in (0, 0x200, 0x260, 0x280, 0x300, 0x380, 0x400, 0x500, 0x700, 0x1000))
MAKE, MAKE_LIGHT, TOUCHES, HITS, REBOUND, TOUCHED_BY = 0x0032079C, 0x0026FCE8, 0x0031EBA0, 0x0014FF9C, 0x0014E9A0, 0x004EDD4C
LIGHT_PTR, ACTORS_PTR, EFFECTS_PTR, BALL_VTABLE = 0x0070BB18, 0x00706E20, 0x0070A500, 0x006F0EAC
BALL_TYPE = 6
CLASSES = {'a': 0x006ED844, 'm': 0x006C7D70}
# name: (what has it, the offset, the size)
FIELDS = {'state': ('machine', 0x42, 2), 'way': ('him', 0x3E8, 4), 'mark': ('him', 0x393, 1), 'pause': ('him', 0x395, 1), 'on': ('moves', 0x338, 4),
          'part': ('action', 0x11C, 4), 'm156': ('action', 0x156, 1), 'request': ('action', 4, 2), 'effect': ('light', 8, 1),
          **{'at' + c: ('him', 0x3D0 + 4 * i, 4) for i, c in enumerate('xyz')}}
BUDGET = 100_000_000


class SwordHitOps:
    def __init__(self, orig):
        self.orig, self.held = orig, 0

    @property
    def him(self):
        return self.orig.link_made.player

    def _of(self, what):
        u = self.orig.u32
        return {'him': lambda: self.him, 'machine': lambda: u(self.him + 0x614), 'moves': lambda: u(self.him + 0x604), 'action': lambda: ACTION, 'light': lambda: LIGHT}[what]()

    def _make(self):
        o = self.orig
        write, put = o.o.write, o.put
        write(AT, bytes(0x2000))
        o.course._in_heap(lambda: o.call(MAKE, [ACTION, self._of('machine') + 0x4C], budget=BUDGET))
        o.course._in_heap(lambda: o.call(MAKE_LIGHT, [LIGHT], budget=BUDGET))
        for i in range(2):   # the light and its copy, each with the third as its source
            items = o.u32(LIGHT + 4 * i)
            put(items, 1)
            put(o.u32(items + 8), INSTANCES + 0x70 * i)
            put(INSTANCES + 0x70 * i + 0x6C, INSTANCES + 0x70 * 2)
        put(LIGHTS + 0xF9C, LIGHT)
        put(LIGHT_PTR, LIGHTS)

    def _number(self, w):
        return self.orig.u32(self.him + 0x2CC) if w == 'h' else int(w, 16)

    def _run(self, at, *args):
        o = self.orig
        u, read = o.u32, o.o.read
        actors = u(ACTORS_PTR)
        place = u(actors + 0x3DBC0) + 4
        kept = u(place)
        if self.held:
            o.put(place, HELD)
        o.links.log, o.link_made.log = [], []
        got = o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET)) & 0xFFFFFFFF
        if at in (HITS, REBOUND):   # which answer nothing
            got = 0
        o.put(place, kept)
        o.link_made.log = o.links.log
        words = lambda a, n: ','.join('%x' % v for v in struct.unpack('<%dI' % n, read(a, 4 * n)))
        first = u(u(o.u32(EFFECTS_PTR) + 0x10) + 0x14) if o.u32(EFFECTS_PTR) else 0
        pair = lambda a: '%s,%x' % ('%x' % ((u(a) - first) // 0x40) if u(a) else 'n', u(a + 4) if u(a) else 0)
        answer = '%x|%x,%s,%s,%s|%x,%x|%x|%s;%s;%s;%s' % (
            got, read(ACTION + 0x156, 1)[0], '%x' % struct.unpack('<H', read(ACTION + 4, 2)), pair(ACTION + 0x19C), pair(ACTION + 0x1A4), read(self.him + 0x393, 1)[0], read(self.him + 0x395, 1)[0],
            read(HELD + 0x395, 1)[0], read(LIGHT + 8, 1).hex(), words(LIGHT + 0xC, 1), read(LIGHT + 0x10, 2).hex() + ',' + words(LIGHT + 0x40, 4) + ',' + read(LIGHT + 0x70, 4).hex(),
            words(INSTANCES + 0x70, 27))
        answer = o.link_made._after(answer + ';' + self._effects())
        o.links.log = []
        return answer

    def _effects(self):
        """The first four effects of the pool that are someone's, the made-up sets of emitters, and what the common effects are for."""
        o = self.orig
        u, read = o.u32, o.o.read
        if not u(EFFECTS_PTR):
            return '-'
        first, link, out = u(u(u(EFFECTS_PTR) + 0x10) + 0x14), u(u(u(EFFECTS_PTR) + 0x2C) + 0x24), []
        for e in range(first, first + 0x100, 0x40):
            out.append('%x,%x,%x' % (u(e + 0x1C), read(e + 0x3C, 1)[0], (u(e + 0x20) - links_read.SETS) // links_read.SET_SIZE) if u(e + 0x18) and u(e + 0x20) else 'n')
        for s in range(links_read.SETS, links_read.SETS + 4 * links_read.SET_SIZE, links_read.SET_SIZE):
            out.append('%x,' % read(s + 0x280, 1)[0] + ','.join('%x' % v for v in struct.unpack('<12I', read(s + 0x19C, 0x30))))
        return '/'.join(out) + '/%x,%x' % (u(link + 0x24), u(link + 0x28))

    def _answer(self, number, mark, kind, at, place):
        o = self.orig
        o.o.write(ANSWER, bytes(0x4C))
        o.o.write(ANSWER + 0x10, struct.pack('<3I', *place))
        o.o.write(ANSWER + 0x20, struct.pack('<H2x2I', kind, mark, number))
        o.o.write(ANSWER + 0x3C, struct.pack('<3I', *at))

    def op(self, kind, rest):
        o = self.orig
        put, write = o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        three = lambda i: [x(i), x(i + 1), x(i + 2)]
        if verb == 'make':
            self.held = 0
            self._make()
        elif verb == 'put':
            for name, v in zip(w[::2], w[1::2]):
                of, off, size = FIELDS[name]
                write(self._of(of) + off, struct.pack('<I', self._number(v))[:size])
        elif verb == 'pair':
            entry = 0 if w[1] == 'n' else o.u32(o.u32(o.u32(EFFECTS_PTR) + 0x10) + 0x14) + 0x40 * x(1)
            write(ACTION + (0x19C if w[0] == 'c' else 0x1A4), struct.pack('<2I', entry, x(2)))
            if entry:
                put(entry + 0x3C, 4)
                if o.u32(entry + 0x20):
                    write(o.u32(entry + 0x20) + 0x280, bytes(1))
        elif verb == 'actor':
            write(HELD, bytes(0x700))
            self.held = w[0] != '-'
            if self.held:
                put(HELD, CLASSES[w[0]])
                put(HELD + 0x2CC, x(1))
                write(HELD + 0x3F8, struct.pack('<4I', HELD + 0x3F8, HELD + 0x3F8, 0, 0x20))   # its list of sound objects
        elif verb == 'gone':
            put({'singleton': LIGHT_PTR, 'light': LIGHTS + 0xF9C, 'effects': EFFECTS_PTR}[w[0]], 0)
        elif verb == 'met':
            self._answer(self._number(w[0]), x(1), x(2), three(3), three(6))
            return self._run(TOUCHES, ACTION, ANSWER)
        elif verb == 'hits':
            self._answer(self._number(w[1]), x(2), x(3), (0, 0, 0), three(4))
            return self._run(HITS, ANSWER, x(0))
        elif verb == 'rebound':
            self._answer(0, 0, x(1), (0, 0, 0), three(2))
            return self._run(REBOUND, HELD if self.held else self.him, ANSWER, x(0))
        elif verb == 'shape':
            write(ACTION + 0x7C, struct.pack('<9I', *three(0) * 3))
            write(ACTION + 0xD0, struct.pack('<3I', x(3), x(4), x(3)))
            o.call(o.u32(o.u32(ACTION + 0x78) + 0x10), [ACTION + 0x78])
        elif verb == 'ask':
            write(BALL, bytes(0x5C))
            put(BALL, BALL_VTABLE)
            write(BALL + 4, struct.pack('<9I', *three(4) * 3))
            write(BALL + 0x28, struct.pack('<H2xI', x(2), x(1)))
            write(BALL + 0x54, struct.pack('<H', BALL_TYPE))
            put(BALL + 0x58, x(3))
            o.call(o.u32(o.u32(BALL) + 0x10), [BALL])
            write(PLACE, struct.pack('<3I', *three(4)))
            write(QUERY, struct.pack('<4IH2x4I', PLACE, 0, 0, self._number(w[0]), 0xFFFF, 0xFF, 0, BALL, 0))
            write(PUSH, bytes(0x18))
            return self._run(TOUCHED_BY, ACTION + 0xE4, PUSH, QUERY)
        else:
            raise ValueError(verb)
        return '-', [], False
