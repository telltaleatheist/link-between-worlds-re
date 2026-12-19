"""The original's side of the block-by-block comparison (tests/objects/block_image.h has ours): which bytes the original
writes during a call, the blocks its heaps gave out, and the line block_image.h prints, read from the original's memory.

    watch = BlockWatch(uc, [(start, size), ...])   # the ranges whose writes are recorded (heap memory, globals)
    watch.start(); ...the call...; watch.stop()
    line = blocks_line(o, watch, pieces)           # pieces: [(3DS address, size)], blocks and globals
    compare(c, what, line, ours)

A byte the original did not write during the call prints as 00 with a mark of 0, as ours does for a byte its writers
did not write, and each piece is cut after its last byte written. So the values and the marks are compared together:
a member only one side writes shows, and bytes neither side writes (padding, or the heap's memory as it was) are left
out of the comparison.
"""


class WrittenSet:
    """A set of byte addresses, with a bit per byte for the watched ranges (each bitmap made at its first write) and a
    plain set for any other address. A Python set holds an int per byte, so a call that writes megabytes (an archive
    decompressed into the heap) made it grow by gigabytes (#893). The set operations the tests use: in, add, discard,
    update, difference_update, |=, iteration, len."""

    def __init__(self, ranges):
        self.ranges = [(a, n) for a, n in ranges]
        self.maps = [None] * len(self.ranges)
        self.extra = set()

    def _where(self, a):
        for k, (at, n) in enumerate(self.ranges):
            if at <= a < at + n:
                return k, a - at
        return -1, 0

    def _span(self, start, stop, on):
        """Bits start..stop-1 set (on) or cleared, range by range; addresses outside them go to the plain set."""
        a = start
        while a < stop:
            k, off = self._where(a)
            if k < 0:
                (self.extra.add if on else self.extra.discard)(a)
                a += 1
                continue
            at, n = self.ranges[k]
            end = min(stop, at + n) - at
            m = self.maps[k]
            if m is None:
                if not on:
                    a = at + end
                    continue
                m = self.maps[k] = bytearray((n + 7) // 8)
            i = off
            while i < end and i & 7:
                m[i >> 3] = m[i >> 3] | (1 << (i & 7)) if on else m[i >> 3] & ~(1 << (i & 7))
                i += 1
            full = (end - i) >> 3
            if full:
                m[i >> 3:(i >> 3) + full] = (b'\xff' if on else b'\0') * full
                i += full << 3
            while i < end:
                m[i >> 3] = m[i >> 3] | (1 << (i & 7)) if on else m[i >> 3] & ~(1 << (i & 7))
                i += 1
            a = at + end

    def _each(self, it, on):
        if isinstance(it, range) and it.step == 1:
            self._span(it.start, it.stop, on)
        else:
            for a in it:
                self._span(a, a + 1, on)

    def mark(self, k, a, size):
        """A write of `size` bytes at `a` in range k (the write hook's fast path)."""
        at, n = self.ranges[k]
        off = a - at
        if off < 0 or off + size > n:
            self._span(a, a + size, True)
            return
        m = self.maps[k]
        if m is None:
            m = self.maps[k] = bytearray((n + 7) // 8)
        for i in range(off, off + size):
            m[i >> 3] |= 1 << (i & 7)

    def add(self, a):
        self._span(a, a + 1, True)

    def discard(self, a):
        self._span(a, a + 1, False)

    def update(self, it):
        self._each(it, True)

    def difference_update(self, it):
        self._each(it, False)

    def __ior__(self, other):
        if isinstance(other, WrittenSet) and other.ranges == self.ranges:
            for k, m in enumerate(other.maps):
                if m is not None:
                    if self.maps[k] is None:
                        self.maps[k] = bytearray(m)
                    else:
                        both = int.from_bytes(self.maps[k], 'little') | int.from_bytes(m, 'little')
                        self.maps[k] = bytearray(both.to_bytes(len(m), 'little'))
            self.extra |= other.extra
        else:
            self._each(other, True)
        return self

    def __contains__(self, a):
        k, off = self._where(a)
        if k < 0:
            return a in self.extra
        m = self.maps[k]
        return m is not None and bool(m[off >> 3] >> (off & 7) & 1)

    def __iter__(self):
        for k, m in enumerate(self.maps):
            if m is None:
                continue
            at = self.ranges[k][0]
            chunk = 4096
            for c in range(0, len(m), chunk):
                piece = m[c:c + chunk]
                if not any(piece):
                    continue
                for j, byte in enumerate(piece):
                    if byte:
                        for b in range(8):
                            if byte >> b & 1:
                                yield at + ((c + j) << 3) + b
        yield from sorted(self.extra)

    def __len__(self):
        return sum(bin(int.from_bytes(m, 'little')).count('1') for m in self.maps if m is not None) + len(self.extra)


class BlockWatch:
    """The bytes the original writes inside the ranges, between start() and stop()."""

    def __init__(self, uc, ranges):
        self.uc, self.ranges, self.hooks = uc, list(ranges), []
        self.written = WrittenSet(self.ranges)

    def start(self):
        from unicorn import UC_HOOK_MEM_WRITE

        def on_write(uc, access, address, size, value, k):
            self.written.mark(k, address, size)

        self.hooks = [self.uc.hook_add(UC_HOOK_MEM_WRITE, on_write, k, a, a + n - 1)
                      for k, (a, n) in enumerate(self.ranges)]

    def stop(self):
        for h in self.hooks:
            self.uc.hook_del(h)
        self.hooks = []

    def clear(self):
        self.written = WrittenSet(self.ranges)


def used_blocks(read_u32, heap):
    """The used blocks of an ExpHeap at 3DS address `heap`, as (data address, data size): its used list at +0x88, each
    header {prev, next, size, offset} 0x10 bytes before the data and the padding (offset 0 for 4-byte alignment)."""
    head, out = heap + 0x88, []
    node = read_u32(head + 4)
    while node != head and len(out) < 100000:
        out.append((node + 0x10 + read_u32(node + 0xC), read_u32(node + 8)))
        node = read_u32(node + 4)
    return out


def blocks_line(o, watch, pieces):
    """The line block_image.h prints, for the original: pieces [(address, size)] in address order."""
    parts = []
    for at, size in sorted(set(pieces)):
        data = o.read(at, size) if size else b''
        marks = [1 if at + i in watch.written else 0 for i in range(size)]
        end = max((i + 1 for i in range(size) if marks[i]), default=0)
        parts.append('B%x:%s:%s' % (at, data[:end].hex(), ''.join(str(m) for m in marks[:end])))
    return ' '.join(parts)


def _parse(line):
    out = {}
    for part in line.split():
        if not part.startswith('B'):
            continue
        at, data, marks = part[1:].split(':')
        out[int(at, 16)] = (bytes.fromhex(data), marks)
    return out


def compare(c, what, want, got):
    """want: the original's line; got: ours. One check, naming the first difference."""
    w, g = _parse(want), _parse(got)
    problems = []
    for at in sorted(set(w) | set(g)):
        if at not in g:
            problems.append('block %x: the original allocated or wrote it, ours has none' % at)
            continue
        if at not in w:
            problems.append('block %x: ours has it, the original allocated or wrote none' % at)
            continue
        (wd, wm), (gd, gm) = w[at], g[at]
        n = max(len(wm), len(gm))
        wm, gm = wm.ljust(n, '0'), gm.ljust(n, '0')
        wd, gd = wd.ljust(n, b'\0'), gd.ljust(n, b'\0')
        for i in range(n):
            if wm[i] != gm[i]:
                problems.append('block %x +0x%x: %s' % (at, i, 'only the original writes it' if wm[i] == '1'
                                                         else 'only ours writes it'))
                break
            if wm[i] == '1' and wd[i] != gd[i]:
                j = i - i % 4
                problems.append('block %x +0x%x: original %s, ours %s (the word at +0x%x)'
                                % (at, i, wd[j:j + 4].hex(), gd[j:j + 4].hex(), j))
                break
        if len(problems) >= 8:
            break
    c.check(not problems, '%s: %s' % (what, '; '.join(problems)))
