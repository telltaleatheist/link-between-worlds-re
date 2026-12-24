"""Effects started, stepped and drawn to their end (docs/effects.md, "An effect started") on the original's side of startup_run.py, after
the whole start: the game's own effect system, with the player's own effect file in it. effect_start_ops.h is our side. Every value is
hexadecimal.

  'fgfill'             every slot of the system's filled, but for what says it is free and for pointers, with 0xA5: the set-up leaves
                       them as the heap's memory was. The random numbers as the start leaves them, and half
                       the block for commands filled too, as some words of a draw's are left as they were
  'fgrand a b c d'     the effect library's random numbers (0x007A3548)
  'fgset h n g m seed [r]'   0x00111F1C: the set n of the file r (0) started in the group g with the mask m, at a matrix drawn from
                       the seed (0: nothing turned, at the origin), its handle the h-th
  'fgdraw h n [held]'  0x003F8250 up to n times, until it has no emitter alive: for each its commands and the state after
  'fgat h seed'        0x003E6DD4 with another such matrix; 'fgfade h': its +0x280; 'fgend h': 0x003F7FA0; 'fgahead h n': 0x003E6F60
  'fgpoke n i off v'   the word at `off` of the i-th emitter of the set n, in the file; 'fgpokes n i off v...': several
  'fgfile v'           the file said to have v sets; 'fgcount n v': the set n v emitters, each the first of its own; 'fgshape n k': no k-th shape for it;
                       'fgnofile r': no file at the place r
  'fgfree n'           0x328, how many emitters are free; 'fgtries e s': how many are tried for a free one, of the emitters and the sets
  'fgcursors e s'      where the two rings are; 'fgbusy e|s a b': those from a to b in use, by nobody
  'fgshapes n c'       the set n has c shapes; 'fgpart n p k': the shape p has no places, colors, texture places or (3) indices
  'fgmake h i w k'     0x0011300C: a buffer of w words for the i-th emitter of the h-th handle's set, or (k 1) for its children
  'fgguard'            the matrix at 0x007AF2A4 is yet to be made (no such thing in ours); 'fgroom': the largest block the heap has
  'fgwas i'            the emitter i was at (1, 2, 3)
  'fgheap'             the system has no heap; 'fgfull': its heap has no room left
  'fgemit h i n k r keep shared'   0x001124C8: the emitter at the place i of the h-th handle's set started again, with the data of the
                       k-th emitter of the set n of the file r

After each the state there is: the effects' random numbers, the system's counts and lists, and every member of each set, emitter, particle and
trail that is or was in use since 'fgfill', with what the shapes of the file and the buffers hold that an emitter has. It is given as a
checksum for each object; with ALBW_GO_FULL set, in full, each member with its offset.
"""
import os
import struct
import zlib

OPS = ('fgfill', 'fgrand', 'fgset', 'fgdraw', 'fgat', 'fgfade', 'fgend', 'fgahead', 'fgpoke', 'fgpokes', 'fgfile', 'fgcount', 'fgshape',
       'fgnofile', 'fgfree', 'fgtries', 'fgcursors', 'fgbusy', 'fgheap', 'fgfull', 'fgemit', 'fgshapes', 'fgpart', 'fgmake', 'fgguard', 'fgroom', 'fgwas')
HOLDER, RANDOM = 0x0070A518, 0x007A3548
SEEDED = (1, 0x6C078967, 0x714ACB41, 0x48077044)   # as a start leaves them: made there before main
NEW_IN, ROOM = 0x0010CEE0, 0x0058035C
SET, EMITTER, PARTICLE, TRAIL = 0x288, 0x2B0, 0x158, 0x5880


def _spec(text):
    """'off*n kind ...': b a byte, h a halfword, w a word, f a float; any other letter the kind of a pointer."""
    out = []
    for part in text.split():
        at, kind = part.split(':')
        at, _, n = at.partition('*')
        size = {'b': 1, 'h': 2}.get(kind, 4)
        out += [(int(at, 16) + size * i, kind) for i in range(int(n or '1', 16))]
    return sorted(out)


def _specs():
    return {
        'S': _spec('0:Y 4*3:w 10*10:E ' + ' '.join('%x*3:f %x:w %x:E' % (0x50 + 0x14 * i, 0x5C + 0x14 * i, 0x60 + 0x14 * i) for i in range(16)) +
                   ' 190*3:w 19C*31:f 260:w 264*3:f 270:w 274:O 278*2:S 280*6:b'),
        'E': _spec('0*6:w 18:S 1C:R 20:w 24*18:f 84*2:h 88*2:w 90*E:f C8:w CC*2:E D4:H D8:D DC*4:P EC*2:h_ F4*2:p FC:A 100:w 104*19:C 168*32:f '
                   '230:b 234*2:w 23C*2:B 244*4:w 254*2:W 25C*2:w 264*2:w 26C:G 270:b 272*4:b 27C*4:w 28C*7:b 294*5:w 2A8*6:b'),
        'P': _spec('0*2:w 8*16:f 60:a 64*2:f 6C:z 70*10:f B0*8:w D0*18:f 130*2:M 138:D 13C*2:P 144:E 148:T 14C*2:w 154:f'),
        'T': _spec('0:P 4*2:w C*1600:f 580C*2:w 5814:D 5818:w 581C*15:f 5870*2:T 5878*2:w'),
    }


def noise(seed, i):
    return (seed * 0x01000193 + i * 0x9E3779B1 ^ seed << 7) & 0xFFFFFFFF


def matrix(seed):
    """Twelve floats: any turn, size and skew, and a place within some hundreds."""
    if not seed:
        return struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0)
    return struct.pack('<12f', *[((noise(seed, i) >> 12) / 1048576.0 - 0.5) * (400.0 if i % 4 == 3 else 3.0) for i in range(12)])


class EffectStartOps:
    def __init__(self, render):
        self.render = render
        self.seen = {'S': set(), 'E': set(), 'P': set(), 'T': set()}
        self.specs = None

    def _u(self, at):
        return self.render.orig.u32(at)

    def _spec(self, kind):
        self.specs = self.specs or _specs()
        return self.specs[kind]

    def _look(self):
        """Where everything is now."""
        u, s = self._u, self._u(self._u(HOLDER) + 0x10)
        self.system = s
        self.base = {'S': (u(s + 0x14), SET, u(s + 0x18)), 'E': (u(s + 0x320), EMITTER, u(s + 0x448)), 'P': (u(s + 0x32C), PARTICLE, u(s + 0x44C)),
                     'T': (u(s + 0x33C), TRAIL, u(s + 0x450)), 'a': (u(s + 0x334), 0x10, u(s + 0x44C)), 'z': (u(s + 0x338), 0x18, u(s + 0x44C))}
        self.file = u(u(s + 0xC))
        self.handlers = [u(s + 0x494 + 4 * k) for k in range(3)]

    def _record(self, n):
        return self._u(self.file + 0x18) + 0x3C * n

    def _data(self, n, i):
        return self._u(self._u(self._record(n) + 4) + 8 * i + 4)

    def _handle(self, h):   # in the second frame block's second half
        return self._u(self._u(HOLDER) + 0x98) + 0x55000 + 8 * h

    def _set(self, h):
        return self._u(self._handle(h))

    def _numbers(self, what, n):
        """A list of the file's: each one's number."""
        at, count = self._u(self.file + what), self._u(self.file + what + 4)
        return next((i for i in range(count) if self._u(at + 4 * i) == n), None)

    def _name(self, kind, v, at):
        if kind == 'Y':
            return 'Y' if v == self.system else '?'
        if not v:
            return '-'
        if kind in self.base:
            base, size, n = self.base[kind]
            i, rest = divmod(v - base, size)
            return '%s%x' % (kind, i) if 0 <= i < n and not rest else '?'
        if kind == 'R':
            i, rest = divmod(v - self.base['S'][0], SET)
            return 'R%x.%x' % (i, rest)
        if kind == 'M':
            for k in ('E', 'P'):
                base, size, n = self.base[k]
                if base <= v < base + size * n:
                    return 'M%s%x.%x' % ((k,) + divmod(v - base, size))
            return '?'
        if kind == 'H':
            return 'H%x' % self.handlers.index(v) if v in self.handlers else '?'
        if kind in 'DACW':
            return '%x' % (v - self._u(self.file + 0xC))
        if kind in ('h_', 'p'):
            i = self._numbers(0x20 if kind == 'h_' else 0x28, v)
            return '?' if i is None else '%s%x' % (kind[0], i)
        if kind == 'G':
            return 'G'
        return '%x' % v

    def _one(self, kind, i, raw):
        out = []
        for at, k in self._spec(kind):
            if k == 'b':
                out.append('%x' % raw[at])
            elif k == 'h':
                out.append('%x' % struct.unpack_from('<H', raw, at)[0])
            else:
                v = struct.unpack_from('<I', raw, at)[0]
                if k == 'f' and v & 0x7FFFFFFF > 0x7F800000:
                    v = 0x7FC00000
                if k == 'B':   # its words
                    n = struct.unpack_from('<I', raw, at + 8)[0]
                    out.append('B' + self.render.orig.o.read(v, 4 * n).hex() if v else '-')
                elif k == 'C' and (at - 0x104) // 4 >= struct.unpack_from('<I', raw, 0x100)[0]:   # past those it has
                    out.append('.')
                else:
                    out.append('%x' % v if k in 'wf' else self._name(k, v, at))
        if 'ALBW_GO_FULL' in os.environ:
            out = ['%x=%s' % (at, text) for (at, _), text in zip(self._spec(kind), out)]
        if kind == 'E':
            for k in (0, 1):   # what draws them, and the buffers of its own
                v = struct.unpack_from('<I', raw, 0xF4 + 4 * k)[0]
                if v:
                    out.append(self.render.orig.o.read(v + 0x68, 0x799).hex())
        return ','.join(out)

    def name(self, kind, v):
        self._look()
        return self._name(kind, v, 0)

    def floats(self, raw):
        return ','.join('%x' % (0x7FC00000 if v & 0x7FFFFFFF > 0x7F800000 else v) for v in struct.unpack('<%dI' % (len(raw) // 4), raw))

    def state(self):
        self._look()
        o, s, u = self.render.orig.o, self.system, self._u
        full = 'ALBW_GO_FULL' in os.environ
        out = ['%x' % u(RANDOM + 4 * i) for i in range(4)] + ['%x' % u(s + a) for a in (0x328, 0x324, 0x330, 0x440, 0x444, 0x474, 0x478, 0x490)]
        lists = struct.unpack('<256I', o.read(s + 0x20, 0x300) + o.read(s + 0x340, 0x100))
        for i, v in enumerate(lists):
            if v:
                out.append('%x=%s' % (i, self._name('ESST'[i // 64], v, 0)))
        for kind, live in (('S', 4), ('E', 0xD4), ('P', 0x138), ('T', 0x5814)):
            base, size, n = self.base[kind]
            for i in range(n):
                if struct.unpack('<I', o.read(base + size * i + live, 4))[0]:
                    self.seen[kind].add(i)
            for i in sorted(self.seen[kind]):
                text = self._one(kind, i, o.read(base + size * i, size))
                out.append('%s%x:%s' % (kind, i, text if full else '%x' % zlib.crc32(text.encode())))
        return ' '.join(out)

    def _draw(self, at_set, held):
        o, holder = self.render.orig, self._u(HOLDER)
        at = self._u(holder + 0x94)
        end = o.call(0x003F8250, [self.system, at, at_set, held], budget=60_000_000)
        return '%x,%x' % ((end - at) // 4, zlib.crc32(o.o.read(at, end - at)))

    def drawn(self, at_set, times, held):
        out = ''
        for _ in range(times):
            out += self._draw(at_set, held) + ' ' + self.state() + '/'
            if not self._u(at_set + 4):
                break
        return out

    def op(self, kind, words):
        o = self.render.orig
        put, u, write = o.put, o.u32, o.o.write
        x = [w if kind == 'fgbusy' and not i else int(w, 16) for i, w in enumerate(words)]
        self._look()
        s = self.system
        out = ''
        if kind == 'fgfill':
            write(RANDOM, struct.pack('<4I', *SEEDED))
            write(u(u(HOLDER) + 0x94), b'\xA5' * 0x40000)
            for k in 'SEPT':
                base, size, n = self.base[k]
                kept = lambda at: k == 'S' and at < 0x10 or k == 'E' and (0x23C <= at < 0x254 or 0x26C <= at < 0x274) or k == 'P' and 0x60 <= at < 0x70 or k == 'T' and at == 0x5818
                for i in range(n):
                    raw = bytearray(o.o.read(base + size * i, size))
                    for at, what in self._spec(k):
                        width = 1 if what == 'b' else 2 if what == 'h' else 4
                        if not kept(at):
                            raw[at:at + width] = (b'\xA5' if what in 'bhwf' else b'\0') * width
                    write(base + size * i, bytes(raw))
                self.seen[k] = set()
        elif kind == 'fgrand':
            write(RANDOM, struct.pack('<4I', *x))
        elif kind == 'fgset':
            at = self._handle(8)
            write(at, matrix(x[4]))
            r = o.call(0x00111F1C, [s, self._handle(x[0]), at, x[1], x[5] if len(x) > 5 else 0, x[2], x[3]], budget=60_000_000)
            out = '%x,%s,%x' % (r, self._name('S', self._set(x[0]), 0), u(self._handle(x[0]) + 4))
        elif kind == 'fgdraw':
            return self.drawn(self._set(x[0]), x[1], x[2] if len(x) > 2 else 0)
        elif kind == 'fgat':
            at = self._handle(8)
            write(at, matrix(x[1]))
            o.call(0x003E6DD4, [self._set(x[0]), at])
        elif kind == 'fgfade':
            write(self._set(x[0]) + 0x280, b'\1')
        elif kind == 'fgend':
            o.call(0x003F7FA0, [self._set(x[0])])
        elif kind == 'fgahead':
            o.call(0x003E6F60, [self._set(x[0]), x[1]], budget=60_000_000)
        elif kind == 'fgpoke' or kind == 'fgpokes':
            write((self._data(x[0], x[1]) + x[2]) & 0xFFFFFFFF, struct.pack('<%dI' % (len(x) - 3), *x[3:]))
        elif kind == 'fgfile':
            put(u(self.file + 0xC) + 8, x[0])
        elif kind == 'fgcount':
            put(self._record(x[0]) + 8, x[1])
            if 0 < x[1] < 0x20:   # every one of them its first
                at = self._handle(16)
                write(at, struct.pack('<2I', 0, self._data(x[0], 0)) * x[1])
                put(self._record(x[0]) + 4, at)
        elif kind == 'fgshape':
            put(u(self._record(x[0]) + 0x30) + 4 * x[1], 0)
        elif kind == 'fgshapes':
            put(self._record(x[0]) + 0x34, x[1])
        elif kind == 'fgpart':
            put(u(u(self._record(x[0]) + 0x30) + 4 * x[1]) + (0x58, 0x5C, 0x60, 0x804)[x[2]], 0)
        elif kind == 'fgmake':
            o.call(0x0011300C, [u(self._set(x[0]) + 0x10 + 4 * x[1]) + 0x23C, x[2], x[3]])
        elif kind == 'fgguard':
            put(0x007270F4, 0)
        elif kind == 'fgwas':
            for k in range(3):
                put(u(s + 0x320) + EMITTER * x[0] + 0x24 + 16 * k + 12, struct.unpack('<I', struct.pack('<f', k + 1))[0])
        elif kind == 'fgroom':
            out = '%x' % o.call(ROOM, [u(u(s + 8) + 4), 0x80])
        elif kind == 'fgnofile':
            put(u(s + 0xC) + 4 * x[0], 0)
        elif kind == 'fgfree':
            put(s + 0x328, x[0])
        elif kind == 'fgtries':
            put(s + 0x448, x[0])
            put(s + 0x18, x[1])
        elif kind == 'fgcursors':
            put(s + 0x324, x[0])
            put(s + 0x440, x[1])
        elif kind == 'fgbusy':
            for i in range(x[1], x[2] + 1):
                if x[0] == 'e':
                    put(self.base['E'][0] + EMITTER * i + 0xD4, self.handlers[0])
                else:
                    put(self.base['S'][0] + SET * i + 4, 1)
        elif kind == 'fgheap':
            put(s + 8, 0)
        elif kind == 'fgfull':
            heap = u(u(s + 8) + 4)
            room = 0x100000
            while room >= 0x10:
                if not o.call(NEW_IN, [room, heap, 0x10]):
                    room >>= 1
        elif kind == 'fgemit':
            e = u(self._set(x[0]) + 0x10 + 4 * x[1])
            o.call(0x001124C8, [s, e, self._data(x[2], x[3]), x[4], x[2], x[6], x[5]], budget=60_000_000)
        return out + ' ' + self.state()
