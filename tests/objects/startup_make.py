"""Making and killing tasks through the task manager, on the original's side (startup_run.py's Runner calls it), after
the run. Each operation names its argument's words as key=hex pairs, the rest left zero (priority 1, the index word
-1 at +0x74 as the constructors leave it):

  kind fac (0 none, n the test's NullFader maker, a 0x006887E0, r 0x0068821C) idx par (0 none, else the task number) prm
  (nf: the first task) prio cb (1: a callback that notes its task) res (1: a place for the task) lnk (1: a linked object)
  e<i>p (r: the root heap, m and s: the task manager's heaps) e<i>s e<i>r e<i>d (words) e<i>a e<i>t e<i>n (bytes) and, for 'tmake', h<i> (r, m, s as for e<i>p)
  and ix (the heap index the array holds); e<i>f (a signed difference) sets the reserve to the parent heap's room (its
  getMaxAllocatableSize with alignment 4) plus that difference.

  tcreate   0x0049D4A8        theaps  0x0049CEC8        tmake  0x0049D3D8 (0x0057D87C inside; own=1: the heaps made first)
  tkill n   0x0049D774        tdestroy n  0x0049D83C    tadj n  0x0049F838 on task n
  targ2 k f 0x0049F920        tfill   0x00588054 on the sound system      mtctr v  the method tree lock's counter set to v
"""
import struct

import arm_original

HEAP = arm_original.HEAP
ARG = HEAP + 0x600       # the staged argument (0x80 bytes)
MADE = HEAP + 0x690      # the staged array of heaps (0x18 bytes)
RESULT = HEAP + 0x6B0    # where an argument's result goes
CBWORD = HEAP + 0x6B4    # what the callback was given
PAIR = HEAP + 0x6C0      # the kind word and the factory 0x0049F920 reads
FRAMEWORK = 0x00714FA8
# Task's slots the manager calls on entering a task (attachCalc, detachCalc, pauseCalc, enter): these tests compare the
# manager's own bookkeeping, so the slots return at once on both sides (the original's patched to return, the test's task
# class's empty); startup_h_slots and startup_prepare_thread compare the slots themselves.
TASK_SLOTS = (0x0048D960, 0x0048D9C8, 0x0048E0B0, 0x0048DCD0)
SLOT_MAKER, SLOT_CB = 5, 7
OPS = ('tcreate', 'theaps', 'tmake', 'tkill', 'tdestroy', 'tadj', 'targ2', 'tfill', 'mtctr', 'mttry')
FACTORY = {'0': 0, 'a': 0x006887E0, 'r': 0x0068821C}
TASK_SIZE = 0x1EC


def bl(at, target):
    return 0xEB000000 | ((((target - (at + 8)) >> 2)) & 0x00FFFFFF)


class Make:
    def __init__(self, run):
        self.r = run
        self.maker = self.cb = 0
        self.parent = {}   # task number -> its parent's
        self.added = 0
        self.got = 0

    def stubs(self):
        o = self.r.o
        base = HEAP + arm_original.HEAP_SIZE - 0x1000 + 64 * SLOT_MAKER
        def lit(i, reg, to):   # ldr reg, [pc, ...] to the word `to`, from word i
            return 0xE59F0000 | (reg << 12) | ((to - i) * 4 - 8)
        code = [0xE92D4030,                 # push {r4, r5, lr}
                0xE1A04000,                 # mov r4, r0           the factory's argument
                0xE5941000,                 # ldr r1, [r4]         the array
                0xE5911000,                 # ldr r1, [r1]         its first heap
                lit(4, 0, 17),              # ldr r0, =0x1EC
                0xE3A02004,                 # mov r2, #4
                lit(6, 3, 18),              # ldr r3, =0x0010CF28 (out of a bl's reach from here)
                0xE12FFF33,                 # blx r3
                0xE1A05000, 0xE3500000,     # mov r5, r0; cmp r0, #0
                0x0A000004,                 # beq the pop
                0xE1A00005, 0xE1A01004,     # mov r0, r5; mov r1, r4
                lit(13, 3, 19),             # ldr r3, =0x0048E8DC
                0xE12FFF33,                 # blx r3
                0xE1A00005,                 # mov r0, r5
                0xE8BD8030,                 # pop {r4, r5, pc}
                TASK_SIZE, 0x0010CF28, 0x0048E8DC]
        self.maker = self.r.o.stub(code, SLOT_MAKER)
        self.cb = self.r.o.stub([0xE59F1004, 0xE5810000, 0xE12FFF1E, CBWORD], SLOT_CB)

    def pairs(self, rest):
        return {k: v for k, _, v in (item.partition('=') for item in rest.split())}

    def word(self, c, key, default='0'):
        return int(c.get(key, default), 16)

    def heap(self, key):
        """r: the first root heap (full once the run is done); m, s: the task manager's heaps in the two root heaps."""
        tm = self.r.u32(self.r.u32(FRAMEWORK) + 0x1C)
        return {'r': self.r.root(), 'm': self.r.u32(tm + 0x74), 's': self.r.u32(tm + 0x78)}.get(key) \
            if key in 'rms' else int(key, 16)

    def write_arg(self, c, tasks):
        r = self.r
        b = bytearray(0x80)
        b[0] = self.word(c, 'kind')
        fac = c.get('fac', '0')
        struct.pack_into('<I', b, 4, self.maker if fac == 'n' else FACTORY[fac])
        for i in range(4):
            off = 8 + 0x14 * i
            ph = c.get('e%dp' % i, '0')
            ph = self.heap(ph)
            reserve = self.word(c, 'e%dr' % i)
            if 'e%df' % i in c:   # the parent's room (its slot +0x3C, alignment 4) and the signed difference given
                room = r.call(r.u32(r.u32(ph) + 0x3C), [ph, 4])
                reserve = (room + int(c['e%df' % i], 16)) & 0xFFFFFFFF
            struct.pack_into('<4I', b, off, ph, self.word(c, 'e%ds' % i), reserve, self.word(c, 'e%dd' % i))
            b[off + 0x10] = self.word(c, 'e%da' % i)
            b[off + 0x11] = self.word(c, 'e%dt' % i)
            b[off + 0x12] = self.word(c, 'e%dn' % i)
        struct.pack_into('<I', b, 0x58, self.word(c, 'idx'))
        par = self.word(c, 'par')
        struct.pack_into('<I', b, 0x5C, tasks[par] if par else 0)
        prm = c.get('prm', '0')
        struct.pack_into('<I', b, 0x60, tasks[0] if prm == 'nf' else int(prm, 16))
        struct.pack_into('<I', b, 0x6C, RESULT if c.get('res') == '1' else 0)
        struct.pack_into('<I', b, 0x70, tasks[self.word(c, 'lnk')] + 0xF8 if 'lnk' in c else 0)
        struct.pack_into('<I', b, 0x74, 0xFFFFFFFF)
        b[0x78] = self.word(c, 'prio', '1')
        struct.pack_into('<I', b, 0x7C, self.cb if c.get('cb') == '1' else 0)
        r.o.write(ARG, bytes(b))

    def write_made(self, c):
        r = self.r
        words = []
        for i in range(4):
            h = c.get('h%d' % i, '0')
            words.append(self.heap(h))
        words += [0, 0]
        r.o.write(MADE, struct.pack('<6I', *words))
        r.put(MADE + 0x14, self.word(c, 'ix'))

    def dump_arg(self):
        u, o = self.r.u32, self.r.o
        fac = u(ARG + 4)
        parts = [o.read(ARG, 1).hex(), 'n' if fac == self.maker else '0' if fac == 0 else 'x']
        for i in range(4):
            off = ARG + 8 + 0x14 * i
            parts += [1 if u(off) else 0, u(off + 4), u(off + 8), u(off + 0xC), o.read(off + 0x10, 3).hex()]
        parts += [u(ARG + 0x58), u(ARG + 0x60), u(ARG + 0x74), o.read(ARG + 0x78, 1).hex()]
        return ' '.join(str(p) if isinstance(p, str) else '%x' % p for p in parts)

    def dump_made(self):
        u = self.r.u32
        return ' '.join('%x' % u(MADE + 4 * i) for i in range(4)) + ' ix%x' % u(MADE + 0x14)

    def subtree(self, n):
        out, todo = [], [n]
        while todo:
            t = todo.pop()
            out.append(t)
            todo += [k for k, p in self.parent.items() if p == t]
        return out

    def reset(self):
        self.parent = {}

    def op(self, kind, rest, tm, tasks):
        """Returns the answer. `tasks` is the Runner's list (first task, then the extra ones; 0 for a task gone)."""
        r = self.r
        c = self.pairs(rest) if kind not in ('tkill', 'tdestroy', 'tadj', 'targ2', 'mtctr', 'mttry') else {}
        nums = [int(w, 16) for w in rest.split()] if not c and rest else []
        self.added = self.got = 0
        # What the original leaves in the words of its locals it never sets (the heaps past the root heaps' count, which a
        # task copies) is what the stack held: it is zeroed first, as ours are zero.
        r.o.write(arm_original.STACK_TOP - 0x600, bytes(0x500))
        if kind in ('tcreate', 'theaps', 'tmake', 'tfill'):
            self.write_arg(c, tasks)
            self.write_made(c)
            r.o.write(RESULT, bytes(8))
            r.o.write(CBWORD, bytes(4))
        if kind == 'tcreate':
            got = r.call(0x0049D4A8, [tm, ARG])
            return self.new_task(c, got, tasks)
        if kind == 'theaps':
            r.call(0x0049CEC8, [tm, MADE, ARG])
            return self.dump_made()
        if kind == 'tmake':
            if c.get('own') == '1':   # its heaps made first, as 0x0049D4A8 does
                r.call(0x0049CEC8, [tm, MADE, ARG])
            got = r.call(0x0049D3D8, [tm, ARG, MADE])
            return self.new_task(c, got, tasks)
        if kind == 'tfill':
            r.call(0x00588054, [r.u32(0x00711F50), ARG])   # the sound system, as the root prepare calls it
            return self.dump_arg()
        if kind in ('tkill', 'tdestroy', 'mttry'):
            mtm = r.u32(r.u32(FRAMEWORK) + 0x20)
            lock = mtm + 0x14   # the method tree lock's os lock: counter +0, owner +4, count +8
            if kind == 'mttry':
                return '%x' % r.call(0x003CD8E8, [lock]), []
            if kind == 'tdestroy' and not (r.u32(lock) in range(1, 1 << 31) or r.u32(lock + 4)):
                r.call(0x0049D83C, [tm, tasks[nums[0]]])   # the lock is not to be had: nothing happens
                return '-', []
            gone = [t for t in self.subtree(nums[0]) if tasks[t] and r.u32(tasks[t] + 0x44 + 4 * r.u32(tasks[t] + 0x58))
                    and r.o.read(tasks[t] + 0x60, 1)[0] != 7]
            r.call(0x0049D774 if kind == 'tkill' else 0x0049D83C, [tm, tasks[nums[0]]])
            return '-', gone
        if kind == 'mtctr':
            r.put(r.u32(r.u32(FRAMEWORK) + 0x20) + 0x14, nums[0])
            return '-'
        if kind == 'tadj':
            r.call(0x0049F838, [tasks[nums[0]]])
            return '-'
        if kind == 'targ2':
            r.o.write(ARG, bytes(0x80))
            r.o.write(PAIR, struct.pack('<II', nums[0], self.maker if nums[1] == 1 else nums[1]))
            r.call(0x0049F920, [ARG, PAIR])
            return self.dump_arg()
        raise AssertionError(kind)

    def new_task(self, c, got, tasks):
        self.got = got
        if got and c.get('fac') == 'n':
            self.added = got
        return '%x cb%x r%x' % (got, self.r.u32(CBWORD), self.r.u32(RESULT))
