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


# The sead heaps' entry points through their vtables (slots +0x14 adjust, +0x18 alloc, +0x1C free, +0x20 and +0x24
# resize, +0x28 free all), with the size of the heap object: while one runs, what it writes outside its own object is
# its bookkeeping (an ExpHeap's block headers and free list), not the game's (docs/testing.md, "What the watch marks").
# Not covered: a heap's making and destroying (ExpHeap 0x0010CC7C and the like, FrameHeap's), which no op runs inside a
# watch over memory it reuses.
HEAP_ENTRIES = [
    # sead::ExpHeap (vtable 0x006F7584, 0x98 bytes)
    (0x0049C924, 0x98), (0x0049CBE4, 0x98), (0x0049C840, 0x98), (0x0049C334, 0x98), (0x0049C208, 0x98),
    (0x0049CB68, 0x98),
    # sead::FrameHeap (vtable 0x006F7D40, 0x7C bytes): it keeps no record in its memory, so these write only its object
    (0x004A0C3C, 0x7C), (0x004A0E58, 0x7C), (0x004A0C38, 0x7C), (0x004A0C30, 0x7C), (0x004A0C28, 0x7C),
    (0x004A0DC8, 0x7C),
]


def _ends_with_emulation(uc):
    """The watches whose heap calls end when `uc`'s emulation does: this emulator's own emu_start (the instance's, not
    the class's) wrapped while one is running to clear them, and given back when the last stops (_watch_ended)."""
    watches = getattr(uc, '_heap_watches', None)
    if watches is None:
        watches = uc._heap_watches = set()
        run = uc.emu_start

        def emu_start(*a, **k):
            try:
                return run(*a, **k)
            finally:
                for w in watches:
                    w.frames = []
        uc.emu_start = emu_start
    return watches


def _watch_ended(uc, watch):
    watches = getattr(uc, '_heap_watches', None)
    if watches is None:
        return
    watches.discard(watch)
    if not watches:
        del uc.emu_start   # the class's again
        del uc._heap_watches


class BlockWatch:
    """The bytes the original writes inside the ranges, between start() and stop(). A write a heap makes while it runs
    (HEAP_ENTRIES), outside its own object, clears the byte's mark: memory the heap wrote over is not the game's
    unless the game writes it again (docs/testing.md, "What the watch marks"). `skip_heap` and `heap_writes_clear` are
    turned off only by the breaks that show they matter."""

    def __init__(self, uc, ranges, skip_heap=True, heap_writes_clear=True):
        self.uc, self.ranges, self.hooks = uc, list(ranges), []
        self.written = WrittenSet(self.ranges)
        self.skip_heap, self.heap_writes_clear = skip_heap, heap_writes_clear
        self.frames = []   # the heap calls running: (return address, sp at the entry, the heap object, its size)
        self._returns = set()

    def start(self):
        from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
        from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_SP
        uc = self.uc
        self.frames, self._returns = [], set()

        def on_write(uc, access, address, size, value, k):
            if self.frames:
                _, _, heap, n = self.frames[-1]
                if not heap <= address < heap + n:
                    if self.heap_writes_clear:
                        self.written.difference_update(range(address, address + size))
                    return
            self.written.mark(k, address, size)

        self.hooks = [uc.hook_add(UC_HOOK_MEM_WRITE, on_write, k, a, a + n - 1)
                      for k, (a, n) in enumerate(self.ranges)]
        if not self.skip_heap:
            return

        def back(uc, address, size, user):
            sp = uc.reg_read(UC_ARM_REG_SP)
            while self.frames and self.frames[-1][0] == address and sp >= self.frames[-1][1]:
                self.frames.pop()

        def enter(uc, address, size, n):
            ret = uc.reg_read(UC_ARM_REG_LR) & ~1
            self.frames.append((ret, uc.reg_read(UC_ARM_REG_SP), uc.reg_read(UC_ARM_REG_R0), n))
            if ret not in self._returns:   # a hook at the return, the code there translated again so it takes it
                self._returns.add(ret)
                self.hooks.append(uc.hook_add(UC_HOOK_CODE, back, None, ret, ret))
                uc.ctl_remove_cache(ret, ret + 4)

        for at, n in HEAP_ENTRIES:
            self.hooks.append(uc.hook_add(UC_HOOK_CODE, enter, n, at, at))

        # A call the harness makes ends with no code run at its return address, so its heap calls (a function it calls
        # that ends in one keeps the harness's return address) end when the emulation does.
        _ends_with_emulation(uc).add(self)

    def stop(self):
        for h in self.hooks:
            self.uc.hook_del(h)
        self.hooks = []
        self.frames = []
        _watch_ended(self.uc, self)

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
