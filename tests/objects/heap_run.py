"""The differential tests of sead::ExpHeap, sead::FrameHeap, sead::UnitHeap and the heap tree (docs/native-objects.md, "Memory"): each case is a sequence of
operations on heaps, run on the original's heaps in Unicorn and on ours (tests/objects/heap_cli.cpp), with the answer and the
state of every heap compared after each operation: its start and size, its free and used lists (each block's header address,
size and offset, in list order), its children and its disposers (3DS addresses, in list order), the heaps its disposer and its
lock belong to, and its flag; then the heap manager's globals and the tests' own disposers. The heaps' other memory is not
compared: the original leaves stale headers in it, which nothing reads.

A sequence is a dict: 'cb' (0: no heap manager until one is made; 1: the manager, with no callback for failed allocations; 2:
with a callback, whose calls are compared), 'ops' (tuples, below) and 'what'. Heaps are numbered in the order they are made,
the tests' disposers likewise; blocks are named by their place among the heap's live blocks, oldest first (k modulo their
count), so a sequence can be drawn without knowing which allocations succeed. An operation on a heap, block or disposer that
doesn't exist (or is destroyed) answers '-' on both sides.

  ('R', address, size, lock)        0x0010CC7C create at an address: answers the heap's start or 0
  ('C', size, parent, dir, lock)    0x0010B954 create in a parent (-1: the thread's current heap): the start or 0
  ('Z', size, parent, dir, lock)    0x004A107C, a sead::FrameHeap made the same way. The operations below call a frame
                                    heap's own functions (FRAME), and its state shows its two ends (+0x74, +0x78) where
                                    an ExpHeap's shows its lists; its blocks have no header, so their sizes are the
                                    tests' own record of what was asked
  ('U', size, parent, count, alignment, lock)   0x004A0038, a sead::UnitHeap in a parent, likewise: its own functions
                                    (UNIT), and its state shows its words from +0x74 on and its free units' addresses
  ('l', h, g, k)                    a unit heap's free of block k of another heap, which it leaves; '-' on any other heap
  ('L', h, alignment, past)         0x004A034C on a unit heap with every unit free, else '-'
  ('Q', h, k, size, lock)           0x0010CC7C in block k of heap h, with h the current heap meanwhile (only with a heap
                                    manager, so it joins h's disposers): the start or 0. The block is never freed after
  ('N', h, k, heap, option)         a disposer of the tests' at block k of heap h, h the current heap meanwhile: 0x0010DA7C
                                    with heap h (heap 1) or none (0) and the option, or 0x0010CE7C (option -1). Heap 2: none,
                                    and no current heap either; only where the heap it would join can only be h or none
                                    (option 3, no heap manager, or h made at an address or by the manager). Answers the
                                    heap it joined. The block is never freed after
  ('n', j)                          0x004A1520, disposer j destroyed
  ('D', h)                          0x0049CAF8 destroy (not a heap in the manager's arrays)
  ('X', h, i, j)                    0x0049B044 dispose_ of [lo, hi): lo the address of h's disposer i (modulo their count, the
                                    heaps' locks left out), 0 when i < 0; hi likewise from j, else 0 (i < 0) or 0xFFFFFFFF
  ('H', h, g, o)  ('h', g, o, mode) 0x0010EF18 findContainHeap_ of heap h, 0x0010E2A4 HeapMgr::findContainHeap (mode 1: no
                                    thread manager; 2: no current thread), for heap g's start plus o (g < 0: o itself):
                                    answers the heap's number, -1 for none
  ('I', size)                       0x0010D978 HeapMgr::initialize(size), in the device memory (once a sequence)
  ('A', address, size)              0x0010D8FC HeapMgr::initialize(Arena*), an arena at the address
  ('P', h)                          heap h (made at an address) put in the manager's independent heaps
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
  ('x', h)                          0x0049CB68 freeAll; '-' (no call) for a heap under 0xA8 bytes (adjust shrinks an empty
                                    heap to its own object): the original then writes its free block's header past the
                                    heap's end, over memory it gave back, which ours cannot follow
  ('g', h) ('m', h, alignment) ('i', h, address) ('j', h)
                                    0x00580270 getFreeSize, 0x0058035C getMaxAllocatableSize, 0x0058073C isInclude,
                                    0x0049C924 adjust; '-' (no call) for a frame heap whose adjust has the original write
                                    over its object (adjust_overwrites)
  ('k', h, lists)                   adjust with the free (lists 1), used (2) or both (3) lists' own ends made null, their
                                    counts kept, and put back after: a state nothing makes. '-' (no call) for a frame
                                    heap, and for the used list with more than one block, whose sort faults
  ('e', put, links)                 0x0010F1F8 on a made-up list node with a node before it (links 1), after it (2), both
                                    (3) or none, or (put 1) 0x0010F1DC putting a fourth node before it: the four nodes'
                                    links

What an operation destroys is worked out on each side from its own heaps before it, by one rule: destroying a heap destroys
it and, emptying it (freeAll) destroys, every heap and disposer that belongs to it (as a disposer) or lives in its memory, and
so on down; dispose_ destroys those of its disposers in the range and what belongs to them. A destroyed heap that was the
current heap stops being it. On the original's side each object destroyed must read 1 at +4 (0x004A1520's mark) and each one
kept must not.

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
CLI_SOURCES = ['tests/objects/heap_cli.cpp', 'src/game/sead/exp_heap.cpp', 'src/game/sead/frame_heap.cpp', 'src/game/sead/unit_heap.cpp', 'src/game/sead/heap.cpp',
               'src/game/sead/list.cpp', 'src/game/sead/disposer.cpp', 'src/game/sdk/os_memory.cpp',
               'src/game/sead/thread.cpp', 'src/game/sead/safe_string.cpp', 'src/game/common/not_ported.cpp',
               'src/game/sdk/ctr_host.cpp', 'src/game/sdk/kernel.cpp', 'src/game/sdk/os_sync.cpp']
SOURCES = CLI_SOURCES + ['tests/objects/heap_run.py', 'tests/native/quiet_faults.h', 'tests/objects/objects_run.py', 'src/game/sead/exp_heap.h', 'src/game/sead/frame_heap.h', 'src/game/sead/unit_heap.h',
                         'src/game/sead/heap.h', 'src/game/sead/list.h', 'src/game/sead/critical_section.h',
                         'src/game/sead/disposer.h', 'src/game/sdk/os_memory.h', 'src/crt/arm_int.h',
                         'src/game/sead/thread.h', 'src/game/sead/safe_string.h', 'src/game/sead/singleton.h',
                         'src/game/common/not_ported.h', 'src/game/sdk/ctr_host.h']

BASE = arm_original.HEAP
NODES = BASE + 0x380                 # the four list nodes of 'e' operations
ARENAS = BASE + 0x400                # the arenas of 'A' operations, {start, size} each
CB_OBJ = BASE + 0x040                # the callback object; its vtable's slot 0 is a stub
CB_VT = BASE + 0x050
THREAD_MGR_OBJ = BASE + 0x080        # a sead::ThreadMgr whose TLS slot index (+0x24) is 0
TLS = BASE + 0x100                   # the thread-local block: slot 0 is the thread
THREAD = BASE + 0x200                # the sead::Thread (+0x68 the current heap)
NAME = BASE + 0x300                  # a SafeString {vtable, chars}
NAME_CHARS = BASE + 0x310
HEAPS_FROM = BASE + 0x10000          # the heaps' memory
HEAPS_END = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000

HEAP_MGR_PTR = 0x00715210            # sead::HeapMgr::sInstance
ARENA_PTR = 0x00715214               # the arena the root heap was made in
MGR = 0x00715218                     # the manager (+0x04: the callback)
DEFAULT_ARENA = 0x0079E03C
ROOTS, INDEPENDENT = 0x0079E048, 0x0079E080   # PtrArrays of 4: count, capacity, the buffer's address, the buffer
ARENA_FLAG = 0x007166B0
DEVICE_PTR = 0x00714A30              # nn::os's device memory: address, size
DEVICE, DEVICE_SIZE = 0x14000000, 0x40000     # where ours puts it (src/game/sdk/os_memory.cpp)
THREAD_MGR_PTR = 0x00715430
LOCK, UNLOCK = 0x0010C0B8, 0x0010EEE0
BX_LR = 0xE12FFF1E
F = dict(create_at=0x0010CC7C, create=0x0010B954, alloc=0x0049CBE4, free=0x0049C840, resize_back=0x0049C208,
         resize_front=0x0049C334, free_all=0x0049CB68, free_size=0x00580270, max_size=0x0058035C,
         include=0x0058073C, adjust=0x0049C924, destroy=0x0049CAF8, dispose=0x0049B044, find_in=0x0010EF18,
         find=0x0010E2A4, init_size=0x0010D978, init_arena=0x0010D8FC, disposer=0x0010DA7C, disposer0=0x0010CE7C,
         disposer_dtor=0x004A1520, insert_front=0x0010F1DC, erase=0x0010F1F8)
# A frame heap's functions, by the ExpHeap function each stands for
FRAME = dict(create=0x004A107C, alloc=0x004A0E58, free=0x004A0C38, resize_back=0x004A0C28, resize_front=0x004A0C30,
             free_all=0x004A0DC8, free_size=0x00580E64, max_size=0x00580EC4, include=0x00580F4C, adjust=0x004A0C3C,
             destroy=0x004A0D58)
# A unit heap's
UNIT = dict(create=0x004A0038, alloc=0x004A0454, free=0x004A0188, resize_back=0x004A0028, resize_front=0x004A0030,
            free_all=0x004A028C, free_size=0x005809EC, max_size=0x005809FC, include=0x00580A18, adjust=0x004A0214,
            destroy=0x004A021C)
OWN = {'Z': FRAME, 'U': UNIT}
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('heap_cli.exe' if sys.platform == 'win32' else 'heap_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter', '-fno-fast-math', '-ffp-model=strict',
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

    def __init__(self, o, cb_calls, cb):
        self.o = o
        self.heaps = []        # {'obj', 'alive', 'host', 'kind'}: each heap object's 3DS address, the heap whose memory
        self.live = []         #   it lives in, how it was made; per heap: the live blocks' data addresses, oldest first
        self.bares = []        # the tests' disposers: {'obj', 'alive', 'host'}
        self.cb_calls = cb_calls
        self.cb = cb
        self.inited = False    # a heap manager made by 'I' or 'A'
        self.device = False
        self.arenas = 0
        self.sizes = {}        # a frame or unit heap's blocks: (heap, data address) -> the size counted

    def u32(self, a):
        return self.o.read_u32(a)

    def put(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    def alive(self, h):
        return 0 <= h < len(self.heaps) and self.heaps[h]['alive']

    def index(self, obj):
        for i, e in enumerate(self.heaps):
            if e['alive'] and e['obj'] == obj:
                return '%d' % i
        return '-1' if obj == 0 else 'u'

    def nodes(self, head, off):
        end, node, prev, items = head, self.u32(head + 4), head, []
        while node != end and len(items) < 20000:
            if self.u32(node) != prev:
                items.append('badprev')
            items.append('%x' % ((node - off) & 0xFFFFFFFF))
            prev, node = node, self.u32(node + 4)
        return items

    def array(self, at):
        n = self.u32(at)
        return '%d:%s' % (n, ','.join('%x' % self.u32(self.u32(at + 8) + 4 * i) for i in range(min(n, 8))))

    def state(self):
        out = []
        for e in self.heaps:
            if not e['alive']:
                out.append('x')
                continue
            obj = e['obj']
            if e['kind'] == 'Z':
                out.append('%x:%x:Z%x,%x:K%x,%s:D%x,%s:%x:%x:%x' % (
                    self.u32(obj + 0x1C), self.u32(obj + 0x20), self.u32(obj + 0x74), self.u32(obj + 0x78),
                    self.u32(obj + 0x30), '/'.join(self.nodes(obj + 0x28, 0x38)), self.u32(obj + 0x48),
                    '/'.join(self.nodes(obj + 0x40, 8)), self.u32(obj + 4), self.u32(obj + 0x58), self.u32(obj + 0x70)))
                continue
            if e['kind'] == 'U':
                unit, units = self.u32(obj + 0x84), []
                while unit and len(units) < 20000:
                    units.append('%x' % unit)
                    unit = self.u32(unit)
                assert self.u32(obj + 0x88) == self.u32(obj + 0x78)
                out.append('%x:%x:U%x,%x,%x,%x:%s:K%x,%s:D%x,%s:%x:%x:%x' % (
                    self.u32(obj + 0x1C), self.u32(obj + 0x20), *[self.u32(obj + at) for at in (0x74, 0x78, 0x7C, 0x80)],
                    '/'.join(units), self.u32(obj + 0x30), '/'.join(self.nodes(obj + 0x28, 0x38)), self.u32(obj + 0x48),
                    '/'.join(self.nodes(obj + 0x40, 8)), self.u32(obj + 4), self.u32(obj + 0x58), self.u32(obj + 0x70)))
                continue
            lists = []
            for head in (0x78, 0x88):
                end, node, prev, items = obj + head, self.u32(obj + head + 4), obj + head, []
                while node != end and len(items) < 20000:
                    if self.u32(node) != prev:
                        items.append('badprev')
                    items.append('%x,%x,%x' % (node, self.u32(node + 8), self.u32(node + 0xC)))
                    prev, node = node, self.u32(node + 4)
                lists.append('/'.join(items))
            out.append('%x:%x:%x:%x:F%s:U%s:K%x,%s:D%x,%s:%x:%x:%x' % (
                self.u32(obj + 0x1C), self.u32(obj + 0x20), self.u32(obj + 0x80), self.u32(obj + 0x90), lists[0],
                lists[1], self.u32(obj + 0x30), '/'.join(self.nodes(obj + 0x28, 0x38)), self.u32(obj + 0x48),
                '/'.join(self.nodes(obj + 0x40, 8)), self.u32(obj + 4), self.u32(obj + 0x58), self.u32(obj + 0x70)))
        arena = self.u32(ARENA_PTR)
        g = 'G%d,%s,%d,%s,%s' % (1 if self.u32(HEAP_MGR_PTR) else 0,
                                 '%x,%x' % (self.u32(arena), self.u32(arena + 4)) if arena else '-',
                                 self.o.read(ARENA_FLAG, 1)[0], self.array(ROOTS), self.array(INDEPENDENT))
        b = 'B' + '/'.join('%x:%x' % (e['obj'], self.u32(e['obj'] + 4)) for e in self.bares if e['alive'])
        return ' | '.join(out + [g, b])

    def block(self, h, k):
        if not self.alive(h) or not self.live[h]:
            return None
        return k % len(self.live[h])

    def block_size(self, h, data):
        if self.heaps[h]['kind'] in 'ZU':
            return self.sizes[(h, data)], 0
        word = self.u32(data - 4)
        header = word - 1 if word & 1 else data - 0x10      # as 0x0049C840 finds it
        return self.u32(header + 8), self.u32(header + 0xC)

    def adjust_overwrites(self, h):
        """A frame heap laid out from its end gives back its front by its parent ExpHeap's resizeFront, to the size its
        own start and end say. When the parent's block is longer than the frame heap (the parent kept a remainder too
        small to split off), or the front given back is under a header, the original writes the parent's header over
        the frame heap's own object, which ours cannot follow: 'j' answers '-' then"""
        e = self.heaps[h]
        obj = e['obj']
        if e['kind'] != 'Z' or self.o.read(obj + 0x50, 1)[0] == 1 or self.u32(obj + 0x1C) != self.u32(obj + 0x74):
            return False
        if self.heaps[e['host']]['kind'] in 'ZU':
            return False
        front = self.u32(obj + 0x78) - self.u32(obj + 0x1C)
        return self.block_size(e['host'], self.u32(obj + 0x1C))[0] != self.u32(obj + 0x20) or 0 < front < 0x10

    def call(self, name, args):
        return self.o.call(F[name], args)[0]

    def call_on(self, h, name, args):
        """the function heap h has for `name`: its own for a frame or a unit heap"""
        return self.o.call(OWN.get(self.heaps[h]['kind'], F)[name], args)[0]

    # What an operation destroys (the rule in the docstring), from the heaps as they are before it.
    def doomed(self, heaps, bares, kill_self):
        snap = [('h', i, e) for i, e in enumerate(self.heaps) if e['alive']] + \
               [('b', i, e) for i, e in enumerate(self.bares) if e['alive']]
        disp = {(t, i): self.u32(e['obj'] + 4) for t, i, e in snap}
        # One that belongs to no heap is not destroyed, only dropped with the memory it lives in: no mark is looked for.
        self.unmarked = {(t, i) for t, i, e in snap if disp[(t, i)] == 0}
        queue = list(heaps)
        dead_h = set(heaps) if kill_self else set()
        dead_b = set(bares)
        while queue:
            k = queue.pop()
            kobj = self.heaps[k]['obj']
            for t, i, e in snap:
                if (t == 'h' and (i in dead_h or i == k)) or (t == 'b' and i in dead_b):
                    continue
                if disp[(t, i)] == kobj or e['host'] == k:
                    if t == 'h':
                        dead_h.add(i)
                        queue.append(i)
                    else:
                        dead_b.add(i)
        return dead_h, dead_b

    def bury(self, dead_h, dead_b):
        current = self.u32(THREAD + 0x68)
        bad = []
        unmarked = getattr(self, 'unmarked', set())
        for i in dead_h:
            e = self.heaps[i]
            e['alive'] = False
            self.live[i] = []
            if self.u32(e['obj'] + 4) != 1 and ('h', i) not in unmarked:
                bad.append('h%d' % i)
            if current == e['obj']:
                self.put(THREAD + 0x68, 0)
        for i in dead_b:
            self.bares[i]['alive'] = False
            if self.u32(self.bares[i]['obj'] + 4) != 1 and ('b', i) not in unmarked:
                bad.append('b%d' % i)
        self.unmarked = set()
        for e in self.heaps + self.bares:
            if e['alive'] and self.u32(e['obj'] + 4) == 1:
                bad.append('%x' % e['obj'])
        return ' !life ' + ','.join(bad) if bad else ''

    def address(self, g, o):
        return (self.u32(self.heaps[g]['obj'] + 0x1C) + o) & 0xFFFFFFFF if self.alive(g) else o & 0xFFFFFFFF

    def in_arrays(self, obj):
        for at in (ROOTS, INDEPENDENT):
            for i in range(self.u32(at)):
                if self.u32(self.u32(at + 8) + 4 * i) == obj:
                    return True
        return False

    def add_root(self, before, kind):
        n = self.u32(ROOTS)
        if n == before:
            return '.'
        obj = self.u32(self.u32(ROOTS + 8) + 4 * (n - 1))
        if not obj:
            return '0'
        self.heaps.append({'obj': obj, 'alive': True, 'host': None, 'kind': kind})
        self.live.append([])
        return '%x' % self.u32(obj + 0x1C)

    def op(self, op):
        kind, a = op[0], op[1:]
        if kind == 'R':
            obj = self.call('create_at', [a[0], a[1], NAME, a[2]])
            if not obj:
                return '0'
            self.heaps.append({'obj': obj, 'alive': True, 'host': None, 'kind': 'R'})
            self.live.append([])
            return '%x' % self.u32(obj + 0x1C)
        if kind in 'CZU':
            size, parent, *rest = a
            if parent >= len(self.heaps) or (parent >= 0 and not self.alive(parent)):
                return '-'
            inside = self.heaps[parent]['obj'] if parent >= 0 else 0
            args = [size, NAME, inside, rest[0] & 0xFFFFFFFF, rest[1]] if kind != 'U' else \
                   [size, rest[0], NAME, rest[1] & 0xFFFFFFFF, inside, rest[2]]
            obj = self.o.call(OWN.get(kind, F)['create'], args)[0]
            if not obj:
                return '0'
            host = parent if parent >= 0 else self.index(self.u32(THREAD + 0x68))
            self.heaps.append({'obj': obj, 'alive': True, 'host': int(host), 'kind': kind})
            self.live.append([])
            return '%x' % self.u32(obj + 0x1C)
        if kind == 'T':
            if 0 <= a[0] < len(self.heaps) and not self.alive(a[0]):
                return '-'
            self.put(THREAD + 0x68, self.heaps[a[0]]['obj'] if self.alive(a[0]) else 0)
            return '.'
        if kind in 'QN':
            h, k = a[0], a[1]
            i = self.block(h, k)
            if i is None or (kind == 'Q' and not self.u32(HEAP_MGR_PTR)):
                return '-'
            data = self.live[h][i]
            size, offset = self.block_size(h, data)
            if size < (a[2] if kind == 'Q' else 0x10):
                return '-'
            if kind == 'N' and a[2] == 2 and not (a[3] == 3 or not self.u32(HEAP_MGR_PTR) or
                                                  self.heaps[h]['kind'] in 'RIA'):
                return '-'
            saved = self.u32(THREAD + 0x68)
            self.put(THREAD + 0x68, 0 if kind == 'N' and a[2] == 2 else self.heaps[h]['obj'])
            if kind == 'Q':
                obj = self.call('create_at', [data, a[2], NAME, a[3]])
            elif a[3] < 0:
                obj = self.call('disposer0', [data])
            else:
                obj = self.call('disposer', [data, self.heaps[h]['obj'] if a[2] == 1 else 0, a[3]])
            self.put(THREAD + 0x68, saved)
            if kind == 'Q':
                if not obj:
                    return '0'
                self.heaps.append({'obj': obj, 'alive': True, 'host': h, 'kind': 'Q'})
                self.live.append([])
                self.live[h].pop(i)
                return '%x' % self.u32(obj + 0x1C)
            self.bares.append({'obj': data, 'alive': True, 'host': h})
            self.live[h].pop(i)
            return '%x' % self.u32(data + 4)
        if kind == 'n':
            j = a[0]
            if not (0 <= j < len(self.bares) and self.bares[j]['alive']):
                return '-'
            self.call('disposer_dtor', [self.bares[j]['obj']])
            return '.' + self.bury(set(), {j})
        if kind == 'e':
            at = [NODES + 8 * i for i in range(4)]
            links = [[0, 0] for _ in at]
            if a[1] & 1:
                links[1][0], links[0][1] = at[0], at[1]
            if a[1] & 2:
                links[1][1], links[2][0] = at[2], at[1]
            self.o.write(NODES, struct.pack('<8I', *sum(links, [])))
            self.call(*(('insert_front', [at[1], at[3]]) if a[0] else ('erase', [at[1]])))
            words = struct.unpack('<8I', self.o.read(NODES, 32))
            name = lambda w: '%d' % at.index(w) if w else '-'
            return ''.join(name(words[2 * i]) + name(words[2 * i + 1]) + '.' for i in range(4))
        if kind == 'h':
            g, o, mode = a
            if mode == 1:
                saved = (THREAD_MGR_PTR, self.u32(THREAD_MGR_PTR))
            elif mode == 2:
                saved = (TLS, self.u32(TLS))
            else:
                saved = None
            if saved:
                self.put(saved[0], 0)
            r = self.call('find', [self.u32(HEAP_MGR_PTR), self.address(g, o)])
            if saved:
                self.put(*saved)
            return self.index(r)
        if kind == 'I':
            if self.device:
                return '-'
            self.device = True
            self.put(DEVICE_PTR, DEVICE)
            self.put(DEVICE_PTR + 4, DEVICE_SIZE)
            before = self.u32(ROOTS)
            self.call('init_size', [a[0]])
            self.inited = True
            return self.add_root(before, 'I')
        if kind == 'A':
            arena = ARENAS + 8 * self.arenas
            self.arenas += 1
            self.put(arena, a[0])
            self.put(arena + 4, a[1])
            before = self.u32(ROOTS)
            self.call('init_arena', [arena])
            self.inited = True
            return self.add_root(before, 'A')
        h = a[0]
        if not self.alive(h):
            return '-'
        obj = self.heaps[h]['obj']
        if kind == 'l':
            if self.heaps[h]['kind'] != 'U' or a[1] == h or not self.alive(a[1]) or not self.live[a[1]]:
                return '-'
            self.o.call(UNIT['free'], [obj, self.live[a[1]][self.block(a[1], a[2])]])
            return '.'
        if kind == 'L':
            if self.heaps[h]['kind'] != 'U' or self.live[h] or self.u32(obj + 0x7C) != self.u32(obj + 0x80):
                return '-'
            self.o.call(0x004A034C, [obj, a[1], a[2]])
            return '.'
        if kind == 'P':
            if self.heaps[h]['kind'] not in 'RIA':
                return '-'
            n = self.u32(INDEPENDENT)
            if n < self.u32(INDEPENDENT + 4):
                self.put(self.u32(INDEPENDENT + 8) + 4 * n, obj)
                self.put(INDEPENDENT, n + 1)
            return '.'
        if kind == 'D':
            if self.in_arrays(obj):
                return '-'
            dead_h, dead_b = self.doomed([h], [], True)
            self.call_on(h, 'destroy', [obj])
            return '.' + self.bury(dead_h, dead_b)
        if kind == 'X':
            caps = {e['obj'] + 0x54 for e in self.heaps if e['alive']}
            sel = [x for x in (int(v, 16) for v in self.nodes(obj + 0x40, 8)) if x not in caps]
            if (a[1] >= 0 or a[2] >= 0) and not sel:
                return '-'
            lo = sel[a[1] % len(sel)] if a[1] >= 0 else 0
            hi = sel[a[2] % len(sel)] if a[2] >= 0 else (0 if a[1] < 0 else 0xFFFFFFFF)
            seeds_h = [i for i, e in enumerate(self.heaps) if e['alive'] and self.u32(e['obj'] + 4) == obj and
                       ((lo | hi) == 0 or lo <= e['obj'] < hi)]
            seeds_b = [i for i, e in enumerate(self.bares) if e['alive'] and self.u32(e['obj'] + 4) == obj and
                       ((lo | hi) == 0 or lo <= e['obj'] < hi)]
            dead_h, dead_b = self.doomed(seeds_h, seeds_b, True)
            self.call('dispose', [obj, lo, hi])
            return '%x,%x' % (lo, hi) + self.bury(dead_h, dead_b)
        if kind == 'H':
            return self.index(self.call('find_in', [obj, self.address(a[1], a[2])]))
        if kind == 'M':
            if self.heaps[h]['kind'] in 'ZU':
                return '-'
            self.o.write(obj + 0x74, bytes([a[1]]))
            return '.'
        if kind == 'F':
            self.put(obj + 0x70, a[1])
            return '.'
        if kind == 'a':
            r = self.call_on(h, 'alloc', [obj, a[1], a[2] & 0xFFFFFFFF])
            if r:
                self.live[h].append(r)
                if self.heaps[h]['kind'] == 'Z':
                    self.sizes[(h, r)] = (max(a[1], 4) + 3) & ~3 & 0xFFFFFFFF
                elif self.heaps[h]['kind'] == 'U':
                    self.sizes[(h, r)] = self.u32(obj + 0x74)
            return '%x' % r
        if kind == 'f':
            if a[1] < 0:
                self.call_on(h, 'free', [obj, 0])
                return '.'
            i = self.block(h, a[1])
            if i is None:
                return '-'
            self.call_on(h, 'free', [obj, self.live[h].pop(i)])
            return '.'
        if kind in 'br':
            i = self.block(h, a[1])
            if i is None:
                return '-'
            data = self.live[h][i]
            size, offset = self.block_size(h, data)
            new = max(size - a[2], 0) if kind == 'b' else resize_front_size(offset + size, a[2])
            if new is None:
                return '-'
            r = self.call_on(h, 'resize_back' if kind == 'b' else 'resize_front', [obj, data, new])
            if r:
                self.live[h][i] = r
            return '%x' % r
        if kind == 'x':
            if self.heaps[h]['kind'] not in 'ZU' and self.u32(obj + 0x20) < 0xA8:
                return '-'
            dead_h, dead_b = self.doomed([h], [], False)
            self.call_on(h, 'free_all', [obj])
            self.live[h] = []
            return '.' + self.bury(dead_h, dead_b)
        if kind == 'g':
            return '%x' % self.call_on(h, 'free_size', [obj])
        if kind == 'm':
            return '%x' % self.call_on(h, 'max_size', [obj, a[1] & 0xFFFFFFFF])
        if kind == 'i':
            return '%x' % self.call_on(h, 'include', [obj, a[1]])
        if kind == 'j':
            if self.adjust_overwrites(h):
                return '-'
            return '%x' % self.call_on(h, 'adjust', [obj])
        if kind == 'k':
            if self.heaps[h]['kind'] in 'ZU' or (a[1] & 2 and self.u32(obj + 0x90) > 1):
                return '-'
            broken = [obj + at for i, at in enumerate((0x78, 0x88)) if a[1] >> i & 1]
            kept = [self.o.read(at, 8) for at in broken]
            for at in broken:
                self.o.write(at, bytes(8))
            r = self.call('adjust', [obj])
            for at, links in zip(broken, kept):
                self.o.write(at, links)
            return '%x' % r
        raise RuntimeError('an operation the tests do not know: %r' % (op,))

    def callbacks(self):
        words = []
        for heap, req, ralign, size, align in self.cb_calls:
            words.append('c%s,%x,%x,%x,%x' % (self.index(heap), req, ralign, size, align))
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
    saved = {a: o.read(a, n) for a, n in ((HEAP_MGR_PTR, 0x20), (THREAD_MGR_PTR, 4), (DEFAULT_ARENA, 0x60),
                                          (ARENA_FLAG, 4), (DEVICE_PTR, 8))}
    try:
        uc.mem_map(DEVICE, DEVICE_SIZE)
    except Exception:          # mapped by an earlier test in this process
        pass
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
            # The heap manager's globals as the static initializer 0x005AEBDC leaves them; no device memory yet.
            o.write(HEAP_MGR_PTR, struct.pack('<8I', 0, 0, 0x006F75FC, 0, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0))
            o.write(DEFAULT_ARENA, struct.pack('<2I', 0, 0))
            o.write(ROOTS, struct.pack('<7I', 0, 4, ROOTS + 0xC, 0, 0, 0, 0))
            o.write(INDEPENDENT, struct.pack('<7I', 0, 4, INDEPENDENT + 0xC, 0, 0, 0, 0))
            o.write(ARENA_FLAG, b'\0')
            o.write(DEVICE_PTR, bytes(8))
            o.write(DEVICE, bytes(DEVICE_SIZE))
            run_ = _Original(o, cb_calls, seq['cb'])
            answers = []
            for op in seq['ops']:
                # The manager is there from the start with 'cb' 1 or 2, else once 'I' or 'A' has made it.
                o.write(HEAP_MGR_PTR, struct.pack('<I', MGR if seq['cb'] or run_.inited else 0))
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
