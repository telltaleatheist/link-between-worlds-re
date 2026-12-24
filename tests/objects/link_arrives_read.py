"""Link's models as a stage is made ready (src/game/player/link_models.cpp, flat_link.cpp) on the original's side of startup_run.py;
tests/objects/link_arrives_ops.cpp runs ours, on the whole Link link_made_read.py's 'lk make' made. One op, 'lar' and a verb; numbers are
hex.

  room k n         the place he is in
  level i v        how good his item i is
  read v           the level his items' models were read for (LinkModels +0x430)
  heap             his items' models have no heap
  make [x]         0x001DCD9C; with x, for no object
  link             0x001DCDA4 for no Link
  flat v [x]       0x00341290 with v; with x, for none
  body l v         0x002D175C for the level l, in the course's heap or in none given (v 0)
  stage            0x002D3040
  motions u        0x0028D7DC on his upper motion or his lower
  has b            which of the bodies the painting has
  places k n       0x002914B0 for each kind up to k and number up to n, those below 0 too: the marks
  mark             0x002914B0 for a machine of the test's own, as the place is
  gone x [i]       a pointer null: links, models, world, m604, flat, picture (the view how he stands gives the painting), shown (the
                   one the painting has), painting, bow, address (the painting's texture's), model, animator (his upper motion's),
                   machine, root, slot i
  view n w*        a view made up, with room for n: +i the instance i (a number) given it, *i as the first, -i taken out, c cleared; what
                   it has after each
  view x w         one of those for no view
  look             what the others compare, with nothing called

But for those of a view and 'places' each compares every byte of Link and of his parts (link_made_read.py), the two motions' animators,
each of the four bodies whole with its animators, what the picture is taken of and its clear color, what the painting's texture's address
is, and the course's, the items' and the motions' heaps."""
import arm_original
from link_made_read import BUDGET, LINKS

OPS = ('lar',)
AT = arm_original.HEAP + 0x3B8000
VIEW, LIST, MACHINE = AT, AT + 0x200, AT + 0x400
WORLD, ROOT = 0x00709DF8, 0x00712538
MAKE, OF_LINK, FLAT, BODY, STAGE, MOTIONS, MARK, CLEAR, ADD, DROP = (0x001DCD9C, 0x001DCDA4, 0x00341290, 0x002D175C, 0x002D3040, 0x0028D7DC, 0x002914B0,
                                                                   0x002FF73C, 0x002FF74C, 0x002FF7D0)
ITEM_HEAP, MOTION_HEAP = 0x1950, 0x1C78
NAMES, NAMES_INIT = 0x00796078, 0x005CFB78   # the files of the painting's bodies, and the color of its picture


class LinkArrivesOps:
    def __init__(self, orig):
        self.orig = orig

    @property
    def him(self):
        return self.orig.link_made.player

    def _flat(self):
        u, stands = self.orig.u32, self.orig.u32(self.him + 0x604)
        return u(stands + 0x28) if stands else 0

    def _state(self):
        o, body = self.orig, self.orig.link_body
        u, model = o.u32, o.u32(self.him + 0x600)
        lines = [body._animator(u(model + at)) for at in (0x4C, 0x6C)] if model else []
        flat = self._flat()
        if flat:
            for b in (flat + 0x28 + 0x28 * i for i in range(4)):
                i = u(b)
                lines.append(body._instance(i) + (',%x' % u(i + 0x15C) if i else ''))
                lines += [body._animator(u(b + a)) if i else '-' for a in (4, 8, 12)]
            painting = u(flat + 8)
            word = u(painting + 0x1E8) if painting else 0
            lines.append('%x:%x' % (word, u(word)) if word else '0')
            v = u(flat + 0x20)
            if v:
                lines.append(self._view(v) + '/' + ','.join('%x' % u(v + 0x88 + 4 * i) for i in range(4)))
        links, root = u(LINKS), u(ROOT)
        lines.append('%x' % (u(u(links + 0x10) + 0x430) & 0xFF) if links and u(links + 0x10) else '-')
        lines.append('%x' % o.call(0x0010DB90, []))   # the current heap
        heaps = [u(root + at) for at in (ITEM_HEAP, MOTION_HEAP)] if root else []
        own = u(self.him + 0x2C8)
        return ';'.join(lines), o.life._state('')[1] + [h for h in [own] + heaps if h], False

    def _view(self, v):
        u = self.orig.u32
        return '%x' % u(v + 0x178) + ''.join(',%x' % u(u(v + 0x180) + 4 * i) for i in range(u(v + 0x178))) + ':%x' % u(v + 0x184)

    def _on_view(self, v, what):
        o = self.orig
        if what == 'c':
            o.call(CLEAR, [v])
        elif what[0] == '-':
            o.call(DROP, [v, int(what[1:], 16)])
        else:
            o.call(ADD, [v, int(what[1:], 16), what[0] == '*'])

    def _gone(self, what, i):
        o = self.orig
        u, him = o.u32, self.him
        o.put({'links': lambda: LINKS, 'models': lambda: u(LINKS) + 0x10, 'world': lambda: WORLD, 'root': lambda: ROOT, 'm604': lambda: him + 0x604,
               'flat': lambda: u(him + 0x604) + 0x28, 'picture': lambda: u(him + 0x604) + 0x2C, 'shown': lambda: self._flat() + 0x20,
               'painting': lambda: self._flat() + 8, 'bow': lambda: self._flat() + 0x10, 'address': lambda: u(self._flat() + 8) + 0x1E8,
               'model': lambda: him + 0x600, 'animator': lambda: u(him + 0x600) + 0x4C, 'machine': lambda: him + 0x614,
               'slot': lambda: him + 0x630 + 4 * i}[what](), 0)

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        call = lambda at, *args: o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing = ('-', [], False)
        if not u(NAMES):   # their static initializer, as the 3DS runs it before main
            o.call(NAMES_INIT, [])
        if verb == 'room':
            write(u(WORLD) + 0x18, bytes([x(0)]))
            put(u(WORLD) + 0x1C, x(1))
            return nothing
        if verb == 'level':
            put(self.him + 0x434 + 4 * x(0), x(1))
            return nothing
        if verb == 'read':
            write(u(u(LINKS) + 0x10) + 0x430, bytes([x(0)]))
            return nothing
        if verb == 'heap':
            put(u(ROOT) + ITEM_HEAP, 0)
            return nothing
        if verb == 'has':
            write(self._flat() + 0x24, bytes([x(0)]))
            return nothing
        if verb == 'gone':
            self._gone(w[0], x(1) if w[1:] else 0)
            return nothing
        if verb == 'view':
            if w[0] == 'x':
                self._on_view(0, w[1])
                return nothing
            write(AT, bytes(0x400))
            put(VIEW + 0x17C, x(0))
            put(VIEW + 0x180, LIST)
            out = []
            for what in w[1:]:
                self._on_view(VIEW, what)
                out.append(self._view(VIEW))
            return ' '.join(out), [], False
        if verb == 'places':
            out = ''
            for k in range(-1, x(0) + 1):
                for n in range(-1, x(1) + 1):
                    write(u(WORLD) + 0x18, bytes([k & 0xFF]))
                    put(u(WORLD) + 0x1C, n & 0xFFFFFFFF)
                    write(MACHINE + 0xD0, b'\x55')
                    o.call(MARK, [MACHINE])
                    out += '%x' % o.u8(MACHINE + 0xD0)
            return out, [], False
        if verb == 'mark':
            o.call(MARK, [MACHINE])
            return '%x' % o.u8(MACHINE + 0xD0), [], False
        if verb == 'make':
            call(MAKE, 0 if w else u(LINKS))
        elif verb == 'link':
            call(OF_LINK, 0)
        elif verb == 'flat':
            call(FLAT, 0 if w[1:] else u(self.him + 0x604), x(0))
        elif verb == 'body':
            call(BODY, self._flat(), x(0), o.course.heap if x(1) else 0)
        elif verb == 'stage':
            call(STAGE, self._flat())
        elif verb == 'motions':
            call(MOTIONS, u(self.him + 0x600) + (0x3C if x(0) else 0x5C))
        elif verb != 'look':
            raise ValueError(verb)
        return self._state()
