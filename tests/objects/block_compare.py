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


class BlockWatch:
    """The bytes the original writes inside the ranges, between start() and stop()."""

    def __init__(self, uc, ranges):
        self.uc, self.ranges, self.hooks, self.written = uc, list(ranges), [], set()

    def start(self):
        from unicorn import UC_HOOK_MEM_WRITE

        def on_write(uc, access, address, size, value, user):
            self.written.update(range(address, address + size))

        self.hooks = [self.uc.hook_add(UC_HOOK_MEM_WRITE, on_write, None, a, a + n - 1) for a, n in self.ranges]

    def stop(self):
        for h in self.hooks:
            self.uc.hook_del(h)
        self.hooks = []

    def clear(self):
        self.written = set()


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
