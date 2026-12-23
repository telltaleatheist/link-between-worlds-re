"""How Link stands and moves, and him as a painting (src/game/player/player_move.cpp, flat_link.cpp) on the original's side of
startup_run.py; tests/objects/link_move_ops.cpp runs ours. It is made in the task's heap ('rtask') after link_body_read.py's 'lb make',
for a Player of the test's own who has that model. One op, 'lw' and a verb; numbers are hex, a float its bits.

  on               a Player with that model, something he touches and something at his +0x5FC, and a world
  him a v ...      the word at +a of the Player
  world k n a b    the room the world is in: its kind, its number, its +0x08 and its +0x0A
  file path i      the third boot record's archive has its file number i at that path too, in the place of the path's own or of the next one;
                   i `-`: it has none; `bare` after i: that file has no models from here on; `empty`: no bytes
  untyped          0x007266F8 0: the record of the painting's class not made yet (ours has none)
  gone x           a pointer null: the Player's model, the model's picture, the made one's own model (his) or the world
  make             0x003441F0 on 0x53C bytes of that heap
  put a v ...      the field (FIELDS) at +a of what was made
  speed v          his model's +0x104
  forget           0x003402A8
  still            0x00341328
  enter            0x00340704
  ground n         0x0038AF14 on what he stood on in the step before (0), or stands on now (1)
  ask at [k x y z] the question at +at (194, 1A4, 1B4) put through its delegate: about nothing, or about a contact whose +0x20 is k and
                   whose way is x y z
  drop             its destructor, 0x003446B0

But for the first five and 'ask', each compares every byte of the object and of the flat Link, the two words it changes in his model
and in the picture, and the heap; 'make' both of the flat Link's instances with their meshes, joints, bits and materials' states, the
picture's words in the painting's file and the three animators whole, too, and that the original left exactly LEFT and FLAT_LEFT as the
heap had it (the heap's free memory is made 0 before)."""
import struct

import arm_original
import block_compare
import startup_resload
import szs_reader

OPS = ('lw',)
AT = arm_original.HEAP + 0x3F2000
PLAYER, CONTACTS, PART5FC, WORLD_AT, CONTACT = AT, AT + 0x800, AT + 0x900, AT + 0xA00, AT + 0xA40
WORLD, ROOT = 0x00709DF8, 0x00712538
MAKE, FORGET, STILL, ENTER, CLEAR, INVOKE, DROP, NEW = 0x003441F0, 0x003402A8, 0x00341328, 0x00340704, 0x0038AF14, 0x00685BAC, 0x003446B0, 0x0010BAB4
SIZE, FLAT_SIZE = 0x53C, 0x104
BUDGET = 2_000_000_000


def _fields():
    """Every number of the object that is not where something else is: {its place: its size}."""
    out = {}

    def add(at, size, n=1):
        for i in range(n):
            out[at + size * i] = size
    for at in (0x30, 0x54, 0x58, 0x5C, 0x64, 0x1E4, 0x1F4, 0x4CC, 0x4D0, 0x4F0, 0x4F4, 0x4F8, 0x4FC, 0x500, 0x530, 0x538):
        add(at, 4)
    for at in (0x158, 0x170, 0x1D4, 0x1E8, 0x4C0, 0x4D8, 0x4E4, 0x504, 0x510, 0x51C):
        add(at, 4, 3)
    add(0x17C, 4, 2)
    for at in (0x68, 0x90, 0xB8, 0xE0, 0x108, 0x130):
        add(at, 4, 6)
        add(at + 0x18, 1)
        add(at + 0x1C, 4)
        add(at + 0x20, 2)
        add(at + 0x22, 1)
        add(at + 0x24, 1)
    add(0x164, 1, 11)
    add(0x1E0, 1)
    add(0x200, 4, 0x40)
    for at in (0x300, 0x324):
        add(at, 1, 2)
        add(at + 4, 4, 5)
        add(at + 0x18, 1)
        add(at + 0x1C, 4)
        add(at + 0x20, 1)
    for at in (0x348, 0x400):
        add(at, 4, 30)
        add(at + 0x78, 1, 12)
        add(at + 0x84, 4, 12)
        add(at + 0xB4, 1)
    add(0x4B8, 1, 5)
    add(0x4D4, 1)
    add(0x528, 1, 7)
    add(0x534, 1)
    return out


FIELDS = _fields()


def _spans(*pairs):
    return {a for start, end in pairs for a in range(start, end)}


# What the constructor leaves as the heap had it. Members: what he touches (no count says any are there), +0x4D8 before it is copied
# and cleared, and +0x504; the rest is between members.
LEFT = _spans(*((p + a, p + b) for p in (0x68, 0x90, 0xB8, 0xE0, 0x108, 0x130) for a, b in ((0x19, 0x1C), (0x23, 0x24), (0x25, 0x28))),
              (0x16F, 0x170), (0x1E1, 0x1E4), (0x326, 0x328), (0x33D, 0x340), (0x345, 0x348), (0x348, 0x3CC), (0x3FD, 0x400),
              (0x4BD, 0x4C0), (0x4D5, 0x4D8), (0x504, 0x510), (0x52F, 0x530), (0x535, 0x538), (0x319, 0x31C))
FLAT_LEFT = _spans((0x06, 0x08), (0x25, 0x28), *((0x28 + 0x28 * i + 0xC, 0x28 + 0x28 * i + 0x28) for i in range(4)), (0xCA, 0xCC), (0x100, 0x101),
                   (0x102, 0x104))


class LinkMoveOps:
    def __init__(self, orig, device, device_size):
        self.orig, self.made = orig, 0
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])

    def _state(self):
        o, m = self.orig, self.made
        u = o.u32
        pieces = [(m, SIZE)] + ([(u(m + 0x28), FLAT_SIZE)] if u(m + 0x28) else [])
        o.bl = ' '.join('B%x:%s:%s' % (at, bytes(o.o.read(at, n)).hex(), '1' * n) for at, n in sorted(pieces))
        model = u(m + 0x38)
        view = u(model + 0x30) if model else 0
        return '%x,%s' % (u(model + 0x104), '%x' % u(view + 0x168) if view else '-') if model else '-', [o.render.heap], False

    def _flat(self):
        o = self.orig
        u, b, body, f = o.u32, o.u8, o.link_body, self.orig.u32(self.made + 0x28)
        if not f:
            return '-'
        out = ''
        for at in (8, 0x10):
            i = u(f + at)
            out += body._instance(i)
            for k in range(u(i + 0x5C)):
                d = u(u(i + 0x64) + 4 * k)
                out += ',%x:%x' % (b(d + 0x88), b(d + 0x89))
            out += ';'
        p = u(f + 8)
        out += '%x,%x:%x' % (u(p + 0x1E8), u(p + 0x1EC), u(u(p + 0x1EC))) + ',' + ','.join('%x' % u(p + 0x1F0 + 4 * i) for i in range(12))
        return out + ''.join(';' + body._animator(u(f + at)) for at in (0xC, 0x14, 0x18))

    def _make(self):
        o = self.orig
        mgr = o.u32(o.render.hm)
        o.world._clear_free(o.render.heap)
        prev = o.call(0x0010983C, [mgr, o.render.heap])
        self.watch.clear()
        self.watch.start()
        try:
            self.made = o.call(NEW, [SIZE])
            o.call(MAKE, [self.made, PLAYER], budget=BUDGET)
        finally:
            self.watch.stop()
            o.call(0x0010983C, [mgr, prev])
        answer, heaps, stopped = self._state()
        left = 'left'
        for at, size, want in ((self.made, SIZE, LEFT), (o.u32(self.made + 0x28), FLAT_SIZE, FLAT_LEFT)):
            got = {i for i in range(size) if at + i not in self.watch.written} if at else want
            if got != want:
                left += ' not ' + ','.join('%x' % i for i in sorted(got ^ want))
        return answer + ';' + self._flat() + ';' + left, heaps, stopped

    def op(self, kind, rest):
        o, m = self.orig, self.made
        put, write = o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        if verb == 'on':
            write(AT, bytes(0xB00))
            for at, v in ((0x5B0, 0x3F800000), (0x5F4, CONTACTS), (0x5FC, PART5FC), (0x600, o.link_body.link)):
                put(PLAYER + at, v)
            put(WORLD, WORLD_AT)
        elif verb == 'him':
            for i in range(0, len(w), 2):
                put(PLAYER + x(i), x(i + 1))
        elif verb == 'speed':
            put(o.u32(m + 0x38) + 0x104, x(0))
        elif verb == 'world':
            write(WORLD_AT + 0x18, struct.pack('<BxxxIHBx', x(0), x(1), x(2), x(3)))
        elif verb == 'file':
            at, n = o.u32(o.u32(ROOT) + startup_resload.RECORDS + 8) + 0x10, szs_reader.sarc_hash(w[0])
            first, count = o.u32(at + 0x38), o.u32(at + 0x34)
            hashes = [o.u32(first + 0x10 * i) for i in range(count)]
            i = next(i for i in range(count) if hashes[i] >= n)
            write(first + 0x10 * i, struct.pack('<2I', n + 1, 0) if w[1] == '-' else
                  struct.pack('<2I', n, 0) + (bytes(8) if w[2:] == ['empty'] else bytes(o.o.read(first + 0x10 * x(1) + 8, 8))))
            if w[2:] == ['bare']:
                bch = o.u32(at + 0x3C) + o.u32(first + 0x10 * i + 8)
                write(bch + o.u32(bch + 8) + 4, bytes(2))
        elif verb == 'untyped':
            write(0x007266F8, bytes(4))
        elif verb == 'gone':
            put({'model': PLAYER + 0x600, 'picture': o.link_body.link + 0x30, 'his': m + 0x38, 'world': WORLD}[w[0]], 0)
        elif verb == 'make':
            return self._make()
        elif verb == 'put':
            for i in range(0, len(w), 2):
                write(m + x(i), struct.pack('<I', x(i + 1))[:FIELDS[x(i)]])
            return self._state()
        elif verb in ('forget', 'still', 'enter'):
            o.call({'forget': FORGET, 'still': STILL, 'enter': ENTER}[verb], [m], budget=BUDGET)
            return self._state()
        elif verb == 'ground':
            o.call(CLEAR, [m + (0x324 if x(0) else 0x300)], budget=BUDGET)
            return self._state()
        elif verb == 'ask':
            if w[1:]:
                write(CONTACT, struct.pack('<4I', 0, x(2), x(3), x(4)))
                write(CONTACT + 0x20, struct.pack('<H', x(1)))
            return '%x' % o.call(INVOKE, [m + x(0), CONTACT if w[1:] else 0], budget=BUDGET), [], False
        elif verb == 'drop':
            o.call(DROP, [m])
            return '-', [o.render.heap], False
        else:
            raise ValueError(verb)
        return '-', [], False
