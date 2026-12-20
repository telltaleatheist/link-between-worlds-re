"""Made-up effect files (.ptcl, "SPBD") for the effect file's set-up (0x003F8674; docs/effects.md, "The effect
file"): only the fields the set-up reads, laid out as the game's file lays them out, everything else zero. No game
data: every byte is drawn here.

  build(sets, emitters, shaders, primitives, seed, set_count, base) -> bytes

  sets        [(name, list)]: list None for no list (offset 0), else emitter numbers, None for an entry of offset 0
  emitters    [dict]: 'type' (+0x00), 'flag' (+0x548), 'tex' three textures, each ('vram', n) n bytes already tiled,
              ('rows', format, w, h) rows to tile, or ('none', word) neither, the word left at the result's place;
              'table' (+0x140 set, +0x13C the place in the header +0x24's tables), 'matc' and 'matc3' (None: a table
              with no "MATC"; (i, j): "MATC" with i at +4 and j at +8; (i, j, magic): those four bytes in its place)
  shaders     [(kind, words, i, j[, null])]: a binary of `words` words, i and j the words the renderer's places go in;
              with null true its offset made the one that puts it at address 0, for the file placed at `base`
  primitives  [dict]: 'count', 'pos' bytes, 'colors' None / ('copy', n) / ('repeat', a, b, c, d) (+0x00, +0x04,
              +0x10, +0x14), 'tex' bytes (0: none), 'idx' (True: the indices; a number: that many bytes of them), 'null' a list of 'pos', 'tex' and
              'idx': that part's offset made the one that puts it at address 0, for the file placed at `base`
  set_count   the header's count of sets (+0x08) in place of len(sets)
"""
import random
import struct


class _Arena:
    def __init__(self, size):
        self.b = bytearray(size)

    def place(self, blob, align=4):
        at = (len(self.b) + align - 1) // align * align
        self.b.extend(bytes(at - len(self.b)))
        self.b.extend(blob)
        return at

    def put(self, at, fmt, *v):
        struct.pack_into(fmt, self.b, at, *v)


def build(sets, emitters, shaders=(), primitives=(), seed=1, set_count=None, base=0):
    rnd = random.Random(seed)
    junk = lambda n: bytes(rnd.randrange(256) for _ in range(n))
    a = _Arena(0x48 + 0x1C * len(sets))
    a.put(0, '4s', b'SPBD')
    a.put(8, '<I', len(sets) if set_count is None else set_count & 0xFFFFFFFF)

    strings = a.place(b'\0' * 4)
    textures = a.place(b'\0' * 0x80, 0x80)
    tables = a.place(junk(0x40))
    matcs = a.place(junk(0x10))
    a.put(0x10, '<I', strings)
    a.put(0x14, '<I', textures)
    a.put(0x24, '<I', tables)
    a.put(0x40, '<I', matcs)

    def string(s):
        return a.place(s.encode() + b'\0', 1) - strings

    def texture(blob):
        return a.place(blob, 0x80) - textures

    def matc(spec):
        if spec is None:
            return a.place(b'TABL' + junk(0x2C)) - matcs
        i, j = spec[:2]
        body = bytearray(junk(0x30))
        body[0:4] = spec[2] if len(spec) > 2 else b'MATC'
        body[4], body[8] = i & 0xFF, j & 0xFF
        return a.place(bytes(body)) - matcs

    places = []
    for e in emitters:
        em = bytearray(0x718)
        struct.pack_into('<I', em, 0, e.get('type', 0))
        struct.pack_into('<I', em, 0x38, string('emitter%d' % len(places)))
        struct.pack_into('<I', em, 0x548, e.get('flag', 0))
        for k, t in enumerate(e.get('tex', [('none', 0)] * 3)):
            vram, voff, res, rows, roff, fmt, wh = ((0xB0, 0xB4, 0xB8, 0xA8, 0xA4, 0xA0, 0x40),
                                                    (0x12C, 0x130, 0x134, 0x124, 0x120, 0x11C, 0xBC),
                                                    (0x620, 0x624, 0x628, 0x618, 0x614, 0x610, 0x5B0))[k]
            if t[0] == 'vram':
                struct.pack_into('<iI', em, vram, t[1], texture(junk(max(t[1], 1))))
            elif t[0] == 'rows':
                _, f, w, h = t
                n = w * h * (4 if f == 2 else 3)
                struct.pack_into('<I', em, fmt, f)
                struct.pack_into('<I', em, roff, texture(junk(max(n, 1))))
                struct.pack_into('<i', em, rows, max(n, 1))
                struct.pack_into('<2H', em, wh, w, h)
            else:
                struct.pack_into('<I', em, res, t[1])
        if e.get('table'):
            struct.pack_into('<2I', em, 0x13C, e['table'], 1)
        struct.pack_into('<I', em, 0x158, matc(e.get('matc')))
        struct.pack_into('<I', em, 0x714, matc(e.get('matc3')))
        places.append(a.place(bytes(em), 0x10))

    for n, (name, lst) in enumerate(sets):
        at = 0x48 + 0x1C * n
        listed = 0
        if lst is not None:
            listed = a.place(b''.join(struct.pack('<2I', places[i] if i is not None else 0, 0) for i in lst))
        a.put(at, '<I', 0x100 + n)
        a.put(at + 8, '<I', string(name))
        a.put(at + 0x10, '<2I', len(lst or ()), listed)

    sec = a.place(bytes(0x20))
    a.put(0x1C, '<I', sec)
    a.put(sec, '<I', len(shaders))
    a.put(sec + 0x10, '<I', 0x20)
    entries = a.place(bytes(0x2C * len(shaders)))
    end = entries + 0x2C * len(shaders)
    for n, (kind, words, i, j, *null) in enumerate(shaders):
        at = entries + 0x2C * n
        a.b[at] = kind
        binary = a.place(junk(4 * words)) if words else 0
        offset = (binary - end) if words else 0
        a.put(at + 0x1C, '<4I', 4 * words, -(base + end) & 0xFFFFFFFF if null and null[0] else offset, i, j)

    sec = a.place(bytes(0x10))
    a.put(0x2C, '<I', sec)
    a.put(sec, '<I', len(primitives))
    a.put(sec + 8, '<I', 0x10)
    entries = a.place(bytes(0x50 * len(primitives)))
    end = entries + 0x50 * len(primitives)
    a.place(b'\0' * 4)   # so no part is at offset 0, which means none for the colors
    for n, p in enumerate(primitives):
        at = entries + 0x50 * n
        count = p.get('count', 3)
        w = [0] * 20
        w[2], w[3] = a.place(junk(p.get('pos', 12 * count))) - end, p.get('pos', 12 * count)
        c = p.get('colors')
        if c and c[0] == 'copy':
            w[6], w[7] = a.place(junk(c[1])) - end, c[1]
            w[4], w[5], w[0], w[1] = 1, 2, 3, 1
        elif c and c[0] == 'repeat':
            w[0], w[1], w[4], w[5] = c[1:5]
            w[6] = a.place(junk(16)) - end
        if p.get('tex'):
            w[10], w[11] = a.place(junk(p['tex'])) - end, p['tex']
        w[16] = count
        w[18] = a.place(b''.join(struct.pack('<I', rnd.randrange(1 << 32)) for _ in range(count))) - end
        idx = p.get('idx', True)
        w[19] = 2 * count if idx is True else (idx or 0)
        for part in p.get('null', ()):
            w[{'pos': 2, 'tex': 10, 'idx': 18}[part]] = -(base + end) & 0xFFFFFFFF
        a.put(at, '<20I', *w)
    return bytes(a.b)
