"""A field's neighbor read ahead and walked into (docs/world-frame.md, "The next stage"), on the original's side of
startup_run.py, after main and the run; neighbor_ops.h is ours. What sets the scene (nothing compared but the state every
operation ends with, the resource root's words and the heaps among them):

  'nheaps a b c [d]'  heaps of a, b and c bytes from slot 0's heap made slots 4, 5 and 6's (0 none), as 0x001E18A8 and
                      0x001E0C5C make them; with d, one of d bytes made slot 0's own after them
  'nside v'           +0x1FA0, which of the two stage slots is being played, set to v
  'ncur h'            the root's current heap (+0x1FA8): slot h's sub heap
  'nstop v'           the byte +0x1FF0 that stops a read in pieces
  'nbytes'            the last resource given the file 'bfile' took as its bytes, as the loader leaves it
  'nadd i'            the last resource kept in slot i, after those it has
  'nnone w'           'i' the last instance's model, 's' its states, 'h' the render holder, 'v' the root's VRAM slots,
                      'm' the render manager: made null
  'nzero w'           made 0: 'u' the counts of the two sets of states of the last .bch resource's first model, 'l' its count
                      of command lists, 'c' the last instance's count of states; 'e' the model's count of instances made 1;
                      'p' its first material's word for its parameters (+0)
  'nstale'            what a model's return from VRAM writes given other values first, in every model of the last .bch
                      resource and in the last instance when there is one: the states' flags and texture words 0, their
                      formats' byte 0xFF, the sets' numbers 5, the instance's bit 14 clear

What calls the original:

  'nread path [s] [c]'  0x001E1A88 with a request for `path` (s: in pieces; c: slot 0's heap the current one meanwhile): the
                      record, with its bytes' CRC-32
  'nput i [0]'        0x001E06AC: the record last read put in the root's table as record i ('0': none): the one it replaces,
                      which is then the last read
  'nstream path h h2 [k]'  0x001E14F8 for `path`, its heaps slot 4 to 6's or slot 0's ('r'), or none ('0'); the stop byte set
                      as its read number k (1 the first) starts: the record, and the byte after
  'nzip hex'          0x004929F0 on those bytes with no room for what they unpack to
  'nopen path mode', 'nget n o', 'nsize', 'nclose', 'nmatch', 'navail'
                      the root's 'any' file device: opened through 0x00489F28, then its slots +0x34, +0x48 and +0x30,
                      0x0057DE24 and 0x0057DDE0, on the same handle as startup_resload.py's 'copen'
  'nset n r u h'      0x0048FAF8 on the last resource: the bytes 'lbuf' made (n of them, room r, its own to free when u is 1)
  'nleave h'          the last resource's slot +0x1C with heap h (as in 'nstream')
  'nmodel k h'        0x0016E354 on the last .bch resource's model k; 'ntake h' 0x004D0804 on the last instance
  'nchange'           0x001E1D44
                      The last four compare every block and byte written, but for the root's own words (in the state),
                      and answer the current heap after.
"""
import binascii
import struct

import block_compare

OPS = ('nheaps', 'nside', 'ncur', 'nstop', 'nbytes', 'nadd', 'nnone', 'nzero', 'nstale', 'nread', 'nput', 'nstream', 'nzip',
       'nopen', 'nget', 'nsize', 'nclose', 'nmatch', 'navail', 'nset', 'nleave', 'nmodel', 'ntake', 'nchange')
READ_NEXT, REPLACE, STREAM_READ, CHANGE, UNPACK = 0x001E1A88, 0x001E06AC, 0x001E14F8, 0x001E1D44, 0x004929F0
SET_BYTES, MODEL_TAKE, INSTANCE_TAKE, TRY_OPEN = 0x0048FAF8, 0x0016E354, 0x004D0804, 0x00489F28
IS_MATCH, IS_AVAILABLE, MAKE_HEAP, ROM_READ, SET_CURRENT = 0x0057DE24, 0x0057DDE0, 0x0010B954, 0x003C9C94, 0x0010983C
SIDE, CURRENT_HEAP, STOP, VRAM_SLOTS = 0x1FA0, 0x1FA8, 0x1FF0, 0x1FB0
GX_ALLOCATOR, CURRENT_THREAD = 0x0070BB50, 0x0010E294
BUDGET = 600_000_000
AT, SIZE = 0x2A090000, 0x1000   # this module's own memory: an argument, a stream's context, a heap's name, a text
ARG, CONTEXT, NAME, HEAP_NAME, SOURCE, TEXT = AT, AT + 0x40, AT + 0x60, AT + 0x80, AT + 0xA0, AT + 0x200


class Neighbor:
    def __init__(self, orig):
        self.orig = orig
        self.reset()

    def reset(self):
        self.record = 0

    def _heap(self, w):
        if w == '0':
            return 0
        r = self.orig.resload
        return self.orig.u32(r._root() + 0x10 + 0x328 * (0 if w == 'r' else int(w)))

    def _thread(self):   # the running thread, as 0x0010983C finds it; its current heap is at +0x68
        return self.orig.call(CURRENT_THREAD, [self.orig.u32(0x00715430) + 0x24])

    def _words(self, p):
        """An archive's record: where it is, its bytes, their words, its name and its two bytes."""
        o = self.orig
        if not p:
            return '0'
        data, size, room, flags = struct.unpack('<4I', o.o.read(p + 0x24, 16))
        crc = binascii.crc32(o.o.read(data, size)) if data else 0
        return '%x,%x,%x,%x,%x,%08x,%s,%x,%x,%x,%x' % (p, data, size, room, flags, crc, o.cstr(p + 0x60), o.u8(p + 0xE0),
                                                       o.u8(p + 0xE1), o.u8(p + 0x34), o.u32(p + 0x44))

    def _request(self, path, heap, heap2):
        o, safe = self.orig, 0x006F5988
        o.o.write(TEXT, path.encode() + b'\0')
        o.o.write(ARG, struct.pack('<5I', safe, TEXT, heap, heap2, 0x20) + bytes(0x18) + struct.pack('<2I', safe, NAME) +
                  b'\7\4' + bytes(6))
        o.o.write(NAME, b'World\0')

    def _written(self, fn):
        """fn() with every write watched, then the blocks it wrote in or made: the innermost, without what the state has
        (the root, its VRAM slots and their regions, the graphics allocator, slot 6's heap) and the thread, for its
        current heap."""
        o, r = self.orig, self.orig.resload
        root = r._root()
        vram = o.u32(root + VRAM_SLOTS)
        own = {root, vram, o.u32(GX_ALLOCATOR), self._thread(), o.u32(root + 0x10 + 0x328 * 6)}
        if vram:
            own |= {o.u32(vram + 0x10 * i + at) for i in range(7) for at in (0, 4)}
        before = r._used()
        r.watch.clear()
        r.watch.start()
        try:
            got = fn()
        finally:
            r.watch.stop()
        used = r._used()
        written = sorted(r.watch.written)
        pieces = [b for b in used if b not in before or any(b[0] <= a < b[0] + b[1] for a in written)]
        pieces = [b for b in pieces if not any(c != b and b[0] <= c[0] and c[0] + c[1] <= b[0] + b[1] for c in used)]
        o.bl = block_compare.blocks_line(o.o, r.watch, [b for b in pieces if b[0] not in own])
        return got

    def op(self, kind, rest):
        o, r = self.orig, self.orig.resload
        words = rest.split()
        root = r._root()
        if not r.hooks:
            r._install()
        o.map(AT, SIZE)
        heaps = [o.root()]
        answer = '-'
        if kind == 'nheaps':
            sizes = [int(w, 16) for w in words]
            parent = o.u32(root + 0x10)
            for slot, size in zip((4, 5, 6, 0), sizes):
                o.o.write(HEAP_NAME, b'Res:Temp\0')
                o.o.write(TEXT, struct.pack('<2I', 0x006F5988, HEAP_NAME))
                at = o.call(MAKE_HEAP, [size, TEXT, parent, 1, 0]) if size else 0
                o.put(root + 0x10 + 0x328 * slot, at)
        elif kind == 'nside':
            o.put(root + SIDE, int(words[0], 16))
        elif kind == 'ncur':
            o.put(root + CURRENT_HEAP, o.u32(root + 0x10 + 0x328 * int(words[0]) + 4))
        elif kind == 'nstop':
            o.o.write(root + STOP, bytes([int(words[0], 16)]))
        elif kind == 'nbytes':
            o.o.write(r.last + 0x14, struct.pack('<2I', *r.bch_file))
        elif kind == 'nadd':
            array = root + 0x1C + 0x328 * int(words[0])
            n = o.u32(array)
            o.put(o.u32(array + 8) + 4 * n, r.last)
            o.put(array, n + 1)
        elif kind == 'nnone':
            o.put({'i': r.instance + 0x50, 's': r.instance + 0x20, 'h': 0x0070B928, 'v': root + VRAM_SLOTS,
                   'm': 0x0070BC28}[words[0]], 0)
        elif kind == 'nzero':
            w = words[0]
            if w == 'c':
                o.put(o.u32(r.instance + 0x20) + 4, 0)
            elif w == 'p':   # the model's record (+0x08), its materials (+0x34)
                o.put(o.u32(o.u32(o.u32(o.u32(r.last + 0xD0)) + 8) + 0x34), 0)
            else:
                model = o.u32(o.u32(r.last + 0xD0))
                for at in {'u': (0x10, 0x1C), 'l': (0xF8,), 'e': (0xCC,)}[w]:
                    o.put(model + at, int(w == 'e'))
        elif kind == 'nstale':
            sets = []
            for k in range(o.u32(r.last + 0xC8)):
                model = o.u32(o.u32(r.last + 0xD0) + 4 * k)
                for unit in (model + 0xC, model + 0x18):
                    o.put(unit + 8, 5)
                    sets.append(unit)
            if r.instance:
                sets.append(o.u32(r.instance + 0x20))
                o.put(r.instance + 0x164, o.u32(r.instance + 0x164) & ~0x4000)
            for at in sets:
                for i in range(o.u32(at + 4)):
                    state = o.u32(at) + 0x154 * i
                    o.o.write(state, b'\0\0\xff')
                    o.o.write(state + 0x13C, bytes(0x18))
        elif kind == 'nread':
            self._request(words[0], 0, 0)
            if 'c' in words[1:]:
                o.call(SET_CURRENT, [0, o.u32(root + 0x10)])
            got = o.call(READ_NEXT, [root, ARG, int('s' in words[1:])], budget=BUDGET)
            if 'c' in words[1:]:
                o.call(SET_CURRENT, [0, 0])
            self.record = got
            answer = self._words(got)
        elif kind == 'nput':
            old = o.call(REPLACE, [root, int(words[0], 16), 0 if len(words) > 1 else self.record])
            self.record = old
            answer = self._words(old)
        elif kind == 'nstream':
            answer = self._stream(words, root)
        elif kind == 'nzip':
            blob = bytes.fromhex(words[0])
            o.o.write(SOURCE, blob)
            o.o.write(CONTEXT, struct.pack('<IiIBBBBHH', 0, 0, 0, 0, 0, 0, 0, 0, 0x10))
            answer = '%x' % o.call(UNPACK, [CONTEXT, SOURCE, len(blob)])
        elif kind in ('nopen', 'nget', 'nsize', 'nclose', 'nmatch', 'navail'):
            answer = self._device(kind, words)
        elif kind == 'nset':
            n, room, unload = (int(w, 16) for w in words[:3])
            self._written(lambda: o.call(SET_BYTES, [r.last, r.buf, n, room, unload, self._heap(words[3])]))
            o.bl = ''
            answer = r._words(r.last)
        elif kind == 'nleave':
            self._written(lambda: o.call(o.u32(o.u32(r.last) + 0x1C), [r.last, self._heap(words[0])], budget=BUDGET))
            answer = '%x,%x,%x' % (o.u8(0x0070BC20), o.u32(0x0070BC24), o.u32(0x0070BC20 + 0x24) != 0)
        elif kind == 'nmodel':
            model = o.u32(o.u32(r.last + 0xD0) + 4 * int(words[0], 16))
            self._written(lambda: o.call(MODEL_TAKE, [model, self._heap(words[1])]))
        elif kind == 'ntake':
            self._written(lambda: o.call(INSTANCE_TAKE, [r.instance, self._heap(words[0])]))
        elif kind == 'nchange':
            self._written(lambda: o.call(CHANGE, [root], budget=BUDGET))
        if kind in ('nleave', 'nmodel', 'ntake', 'nchange'):
            answer += ',%x' % o.u32(self._thread() + 0x68)
        return answer, heaps, False

    def _stream(self, words, root):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        self._request(words[0], self._heap(words[1]), self._heap(words[2]))
        left = [int(words[3], 16) if len(words) > 3 else 0]

        def reading(uc, pc, size, user):
            left[0] -= 1
            if left[0] == 0:
                o.o.write(root + STOP, b'\1')
        hook = o.uc.hook_add(UC_HOOK_CODE, reading, None, ROM_READ, ROM_READ)
        o.uc.ctl_flush_tb()
        try:
            self.record = o.call(STREAM_READ, [root, ARG], budget=BUDGET)
        finally:
            o.uc.hook_del(hook)
        return '%s;%x' % (self._words(self.record), o.u8(root + STOP))

    def _device(self, kind, words):
        o, r = self.orig, self.orig.resload
        import startup_resload as s
        device = r._dev('any')
        slot = lambda at: o.u32(o.u32(device) + at)
        if kind == 'nopen':
            r._string(s.ARG, words[0] if words[0] != '-' else '', s.PATH)
            o.o.write(s.HANDLE, bytes(0x40))
            o.put(s.HANDLE, s.HANDLE_VT)
            got = o.call(TRY_OPEN, [device, s.HANDLE, s.ARG, int(words[1], 16), 0])
            return '|'.join(r._device(p) for p in (got, o.u32(s.HANDLE + 0x10), o.u32(s.HANDLE + 0x14)))
        if kind == 'nget':
            n = int(words[0], 16)
            o.o.write(s.RBUF, b'\xEE' * s.RBUF_SIZE)
            o.put(s.WORDS, 0xAAAAAAAA)
            return r._read_answer(o.call(slot(0x34), [device, s.WORDS if words[1] == '1' else 0, s.HANDLE, s.RBUF, n]), n)
        if kind == 'nsize':
            o.put(s.WORDS, 0xAAAAAAAA)
            return '%x|%x' % (o.call(slot(0x48), [device, s.WORDS, s.HANDLE]), o.u32(s.WORDS))
        if kind == 'navail':
            return '%x' % o.call(IS_AVAILABLE, [device])
        return '%x' % o.call(slot(0x30) if kind == 'nclose' else IS_MATCH, [device, s.HANDLE])
