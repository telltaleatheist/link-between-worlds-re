"""The differential tests of sead::ExpHeap (docs/native-objects.md, "Memory"): each case is a sequence of operations on heaps,
run on the original's heaps in Unicorn and on ours (tests/objects/heap_cli.cpp), with the answer and the state of every heap
compared after each operation: its start and size, and its free and used lists (each block's header address, size and
offset, in list order). The heaps' other memory is not compared: the original leaves stale headers in it, which nothing reads.

A sequence is a dict: 'cb' (0: no heap manager; 1: a manager with no callback for failed allocations; 2: one with a callback,
whose calls are compared), 'ops' (tuples, below) and 'what'. Heaps are numbered in the order they are made; blocks are named
by their place among the heap's live blocks, oldest first (k modulo their count), so a sequence can be drawn without knowing
which allocations succeed. An operation on a heap or block that doesn't exist answers '-' on both sides.

  ('R', address, size, lock)        0x0010CC7C create at an address: answers the heap's start or 0
  ('C', size, parent, dir, lock)    0x0010B954 create in a parent (-1: the thread's current heap): the start or 0
  ('M', h, mode)  ('F', h, flag)    set a heap's allocMode (+0x74) or flag (+0x70)
  ('T', h)                          the thread's current heap (-1: none)
  ('a', h, size, alignment)         0x0049CBE4 tryAlloc: the data's 3DS address or 0
  ('f', h, k)                       0x0049C840 free (k -1: a null pointer)
  ('b', h, k, d)                    0x0049C208 resizeBack to the block's size less d (0 when d is more): the data's address
                                    or 0. A larger size would have the original write a header over its neighbors', which
                                    ours cannot follow
  ('r', h, k, d)                    0x0049C334 resizeFront to the block's offset and size less d; d -1: to 0. Answers '-'
                                    (no call) when d is more, or when -1 would shrink it by under a header: see
                                    resize_front_size
  ('x', h)                          0x0049CB68 freeAll (only on a heap no other heap was made in: the original would run
                                    the child's disposers, which are not ported)
  ('g', h) ('m', h, alignment) ('i', h, address) ('j', h)
                                    0x00580270 getFreeSize, 0x0058035C getMaxAllocatableSize, 0x0058073C isInclude,
                                    0x0049C924 adjust

The heaps' locks (0x0010C0B8, 0x0010EEE0) are made to return at once in the emulator, and the calls are counted: every
operation must unlock as often as it locks.
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'differential'))
import arm_original  # noqa: E402
import native  # noqa: E402
import objects_run  # noqa: E402

ROOT = native.ROOT
CLI_SOURCES = ['tests/objects/heap_cli.cpp', 'src/game/sead/exp_heap.cpp', 'src/game/sead/heap.cpp',
               'src/game/sead/list.cpp']
SOURCES = CLI_SOURCES + ['tests/objects/heap_run.py', 'tests/objects/objects_run.py', 'src/game/sead/exp_heap.h',
                         'src/game/sead/heap.h', 'src/game/sead/list.h', 'src/game/sead/critical_section.h',
                         'src/crt/arm_int.h']

BASE = arm_original.HEAP
MGR = BASE + 0x000                   # the stand-in HeapMgr (its +0x04 is the callback)
CB_OBJ = BASE + 0x040                # the callback object; its vtable's slot 0 is a stub
CB_VT = BASE + 0x050
THREAD_MGR_OBJ = BASE + 0x080        # a sead::ThreadMgr whose TLS slot index (+0x24) is 0
TLS = BASE + 0x100                   # the thread-local block: slot 0 is the thread
THREAD = BASE + 0x200                # the sead::Thread (+0x68 the current heap)
NAME = BASE + 0x300                  # a SafeString {vtable, chars}
NAME_CHARS = BASE + 0x310
HEAPS_FROM = BASE + 0x10000          # the heaps' memory
HEAPS_END = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000

HEAP_MGR_PTR = 0x00715210
THREAD_MGR_PTR = 0x00715430
LOCK, UNLOCK = 0x0010C0B8, 0x0010EEE0
BX_LR = 0xE12FFF1E
F = dict(create_at=0x0010CC7C, create=0x0010B954, alloc=0x0049CBE4, free=0x0049C840, resize_back=0x0049C208,
         resize_front=0x0049C334, free_all=0x0049CB68, free_size=0x00580270, max_size=0x0058035C,
         include=0x0058073C, adjust=0x0049C924)
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('heap_cli.exe' if sys.platform == 'win32' else 'heap_cli')
        cmd = [native.compiler(), '-std=c++14', '-O2', '-Wall', '-Wextra', '-fno-fast-math', '-ffp-model=strict',
               '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in CLI_SOURCES] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('heap_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def line(seq):
    return 'cb=%d ' % seq['cb'] + ' '.join(op[0] + ':'.join(str(v) for v in op[1:]) for op in seq['ops']) + '\n'


def resize_front_size(have, d):
    """The size a resizeFront asks for, or None. Shrunk by under a header (0x10), the original moves the data's start but
    keeps its size, so the block runs into the next header and later allocations write over it; the tests ask for that
    only as a sequence's last operation (d 4, 8 or 0xC)."""
    if d == -1:
        return 0 if have == 0 or have >= 0x10 else None
    return have - d if d <= have else None


class _Original:
    """One sequence on the original's heaps."""

    def __init__(self, o, cb_calls):
        self.o = o
        self.heaps = []        # each heap object's 3DS address
        self.live = []         # per heap: the live blocks' data addresses, oldest first
        self.cb_calls = cb_calls

    def u32(self, a):
        return self.o.read_u32(a)

    def state(self):
        out = []
        for obj in self.heaps:
            lists = []
            for head in (0x78, 0x88):
                end, node, prev, items = obj + head, self.u32(obj + head + 4), obj + head, []
                while node != end and len(items) < 20000:
                    if self.u32(node) != prev:
                        items.append('badprev')
                    items.append('%x,%x,%x' % (node, self.u32(node + 8), self.u32(node + 0xC)))
                    prev, node = node, self.u32(node + 4)
                lists.append('/'.join(items))
            out.append('%x:%x:%x:%x:F%s:U%s' % (self.u32(obj + 0x1C), self.u32(obj + 0x20), self.u32(obj + 0x80),
                                                self.u32(obj + 0x90), lists[0], lists[1]))
        return ' | '.join(out)

    def block(self, h, k):
        if h >= len(self.heaps) or not self.live[h]:
            return None
        return k % len(self.live[h])

    def call(self, name, args):
        return self.o.call(F[name], args)[0]

    def op(self, op):
        kind, a = op[0], op[1:]
        if kind == 'R':
            obj = self.call('create_at', [a[0], a[1], NAME, a[2]])
            if not obj:
                return '0'
            self.heaps.append(obj)
            self.live.append([])
            return '%x' % self.u32(obj + 0x1C)
        if kind == 'C':
            size, parent, d, lock = a
            if parent >= len(self.heaps):
                return '-'
            obj = self.call('create', [size, NAME, self.heaps[parent] if parent >= 0 else 0, d & 0xFFFFFFFF, lock])
            if not obj:
                return '0'
            self.heaps.append(obj)
            self.live.append([])
            return '%x' % self.u32(obj + 0x1C)
        if kind == 'T':
            self.o.write(THREAD + 0x68, struct.pack('<I', self.heaps[a[0]] if 0 <= a[0] < len(self.heaps) else 0))
            return '.'
        h = a[0]
        if h >= len(self.heaps):
            return '-'
        obj = self.heaps[h]
        if kind == 'M':
            self.o.write(obj + 0x74, bytes([a[1]]))
            return '.'
        if kind == 'F':
            self.o.write(obj + 0x70, struct.pack('<I', a[1]))
            return '.'
        if kind == 'a':
            r = self.call('alloc', [obj, a[1], a[2] & 0xFFFFFFFF])
            if r:
                self.live[h].append(r)
            return '%x' % r
        if kind == 'f':
            if a[1] < 0:
                self.call('free', [obj, 0])
                return '.'
            i = self.block(h, a[1])
            if i is None:
                return '-'
            self.call('free', [obj, self.live[h].pop(i)])
            return '.'
        if kind in 'br':
            i = self.block(h, a[1])
            if i is None:
                return '-'
            data = self.live[h][i]
            word = self.u32(data - 4)
            header = word - 1 if word & 1 else data - 0x10      # as 0x0049C840 finds it
            size, offset = self.u32(header + 8), self.u32(header + 0xC)
            new = max(size - a[2], 0) if kind == 'b' else resize_front_size(offset + size, a[2])
            if new is None:
                return '-'
            r = self.call('resize_back' if kind == 'b' else 'resize_front', [obj, data, new])
            if r:
                self.live[h][i] = r
            return '%x' % r
        if kind == 'x':
            self.call('free_all', [obj])
            self.live[h] = []
            return '.'
        if kind == 'g':
            return '%x' % self.call('free_size', [obj])
        if kind == 'm':
            return '%x' % self.call('max_size', [obj, a[1] & 0xFFFFFFFF])
        if kind == 'i':
            return '%x' % self.call('include', [obj, a[1]])
        if kind == 'j':
            return '%x' % self.call('adjust', [obj])
        raise RuntimeError('an operation the tests do not know: %r' % (op,))

    def callbacks(self):
        words = []
        for heap, req, ralign, size, align in self.cb_calls:
            words.append('c%d,%x,%x,%x,%x' % (self.heaps.index(heap) if heap in self.heaps else -1, req, ralign, size,
                                              align))
        del self.cb_calls[:]
        return words


def run(c, name, seqs, functions, waive=()):
    """functions: [(address, size)] whose coverage the sequences must give."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    o = arm_original.original()
    uc = o.uc
    code = arm_original.code_bin_path().read_bytes()
    cb_stub = o.stub([BX_LR], slot=0)
    patched = {a: o.read(a, 4) for a in (LOCK, UNLOCK)}
    for a in patched:
        o.write(a, struct.pack('<I', BX_LR))
    saved = {a: o.read(a, 4) for a in (HEAP_MGR_PTR, THREAD_MGR_PTR)}
    cb_calls, locks = [], [0, 0]

    def on_cb(uc_, pc, sz, user):
        arg = uc_.reg_read(A.UC_ARM_REG_R1)
        cb_calls.append(struct.unpack('<5I', o.read(arg, 20)))

    def on_lock(uc_, pc, sz, user):
        locks[0 if pc == LOCK else 1] += 1

    seen = {}

    def on_code(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc != 14:
            cpsr = uc_.reg_read(A.UC_ARM_REG_CPSR)
            if objects_run._cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1),
                                 bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1

    hooks = [uc.hook_add(UC_HOOK_CODE, on_cb, None, cb_stub, cb_stub),
             uc.hook_add(UC_HOOK_CODE, on_lock, None, LOCK, LOCK),
             uc.hook_add(UC_HOOK_CODE, on_lock, None, UNLOCK, UNLOCK)]
    hooks += [uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in functions]
    uc.ctl_flush_tb()     # code translated before the hooks (and the lock patches) would not see them
    want = []
    try:
        for seq in seqs:
            o.write(BASE, bytes(HEAPS_END - BASE))
            o.write(CB_VT, struct.pack('<I', cb_stub))
            o.write(CB_OBJ, struct.pack('<I', CB_VT))
            o.write(THREAD_MGR_OBJ + 0x24, struct.pack('<I', 0))
            o.write(TLS, struct.pack('<I', THREAD))
            o.write(NAME, struct.pack('<II', 0x006F5988, NAME_CHARS))
            o.write(NAME_CHARS, b'TestHeap\0')
            o.write(THREAD_MGR_PTR, struct.pack('<I', THREAD_MGR_OBJ))
            uc.reg_write(A.UC_ARM_REG_C13_C0_3, TLS)
            run_ = _Original(o, cb_calls)
            answers = []
            for op in seq['ops']:
                # A heap is made with no heap manager: with one, the original's disposer code would look for the
                # heap holding the new heap (not ported). The manager is put in for every other operation.
                o.write(HEAP_MGR_PTR, struct.pack('<I', MGR if seq['cb'] and op[0] not in 'RC' else 0))
                o.write(MGR + 4, struct.pack('<I', CB_OBJ if seq['cb'] == 2 else 0))
                locks[0] = locks[1] = 0
                r = run_.op(op)
                if locks[0] != locks[1]:
                    r += '!locks %d/%d' % tuple(locks)
                answers.append(' '.join([r] + run_.callbacks()) + ' | ' + run_.state())
            want.append(answers)
    finally:
        for h in hooks:
            uc.hook_del(h)
        for a, v in patched.items():
            o.write(a, v)
        for a, v in saved.items():
            o.write(a, v)
        uc.ctl_flush_tb()
    r = subprocess.run([str(build_cli())], input=''.join(line(s) for s in seqs), capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError('heap_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    got = r.stdout.splitlines()
    c.check(len(got) == len(seqs), '%s: ours answered %d of %d' % (name, len(got), len(seqs)))
    for i, (seq, w, g) in enumerate(zip(seqs, want, got)):
        g = g.split(' ; ')
        why = ''
        for j, (wo, go) in enumerate(zip(w, g)):
            if wo != go:
                why = 'op %d %r: original %s; ours %s' % (j, seq['ops'][j], wo[:600], go[:600])
                break
        if not why and len(w) != len(g):
            why = 'ours answered %d of %d operations' % (len(g), len(w))
        c.check(not why, '%s sequence %d (%s): %s' % (name, i, seq.get('what', ''), why))
    waived = set(waive)
    missing = []
    for a, n in functions:
        lits = objects_run._literal_words(code, a, a + n)
        for pc in range(a, a + n, 4):
            if pc in lits:
                continue
            e = seen.get(pc)
            w = struct.unpack_from('<I', code, pc - 0x100000)[0]
            if not e:
                if (pc, 'run') not in waived:
                    missing.append('%08X never ran' % pc)
                continue
            if (w >> 28) != 14:
                if not e[1] and (pc, 'held') not in waived:
                    missing.append('%08X condition never held' % pc)
                if not e[2] and (pc, 'failed') not in waived:
                    missing.append('%08X condition never failed' % pc)
    c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing[:16])))
