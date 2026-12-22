"""sead::ExpHeap, the game's heap (src/game/sead/exp_heap.cpp): long drawn sequences of operations on the original's heaps in
Unicorn and on ours, the answer and every heap's free and used lists compared after each one (tests/objects/heap_run.py)."""
import importlib.util
import os
import random


def _load(name):   # the helpers live in tests/objects (not a harness folder): they are sources of these tests only
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')
    import sys
    if here not in sys.path:
        sys.path.insert(0, here)
    spec = importlib.util.spec_from_file_location(name, os.path.join(here, name + '.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


heap_run = _load('heap_run')
from check import test

ME = ['tests/differential/test_exp_heap.py']
ALIGNMENTS = [4, 4, 4, 0, 1, 2, 8, 16, 32, 64, 128, 0x200, -4, -4, -8, -16, -32, -64, -128, 3, 6, 12, -12, -1, -2,
              -0x80000000, 0x40000000]

# Instructions no sequence can reach, each with its reason.
NULL_HEADER = 'a header the original would write at address 0'
NEVER_NULL = 'a node of a list is never null'
NOT_OURS = 'a pointer outside the heap: our free and resizes take only the heap\'s own blocks (FIX (A), heap.cpp)'
RECORD = 'the original looks for the block in the used list; ours comes with its record and is always there'


def root(rng, at=None):
    size = rng.choice([0xA8, 0xA9, 0xAC, 0xB8, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x3000, 0x8000,
                       rng.randrange(0xAC, 0x4000)])
    return ('R', at if at is not None else heap_run.HEAPS_FROM + 4 * rng.randrange(0, 64), size, rng.randrange(2))


def alloc_size(rng, free_hint):
    pick = rng.random()
    if pick < 0.35:
        return rng.randrange(0, 0x40)
    if pick < 0.65:
        return rng.randrange(0, 0x200)
    if pick < 0.85:
        return max(0, free_hint + rng.randrange(-0x40, 0x40))
    return rng.choice([0, 1, 2, 3, 4, 5, 0xC, 0x10, 0x11, 0x14, 0xFFFFFFFF, 0xFFFFFFFC, 0x80000000, 0x10000])


@test('exp_heap_alloc_free', sources=heap_run.SOURCES + ME)
def alloc_free(c):
    """0x0049CBE4 tryAlloc from both ends, unaligned and aligned, by first fit, smallest and largest, in heaps laid out from
    their start and from their end; 0x0049C840 free, with the merging of free neighbors (0x0010F0A8, 0x0010F130); 0x0049CB68
    freeAll; the size queries and isInclude; failures told to the heap manager's callback; the heaps' locks on and off and
    the disposing flag that stops free."""
    rng = random.Random(1101)
    seqs = []
    for k in range(70):
        ops = [root(rng)]
        size = ops[0][2]
        h = 0
        child = rng.random() < 0.55
        if child:
            ops.append(('C', rng.choice([0, size // 2, size // 2, size // 4]), 0, rng.choice([1, -1]), rng.randrange(2)))
            h = 1
        ops.append(('M', h, rng.choice([0, 0, 1, 2, 3])))
        for i in range(rng.randrange(60, 200)):
            r = rng.random()
            if r < 0.45:
                ops.append(('a', h, alloc_size(rng, size // rng.choice([1, 2, 4, 8])), rng.choice(ALIGNMENTS)))
            elif r < 0.73:
                ops.append(('f', h, rng.randrange(0, 50) if rng.random() < 0.97 else -1))
            elif r < 0.76:
                ops.append(('x', h))
            elif r < 0.80:
                ops.append(('g', h))
            elif r < 0.85:
                ops.append(('m', h, rng.choice(ALIGNMENTS)))
            elif r < 0.89:
                start = heap_run.HEAPS_FROM
                ops.append(('i', h, rng.choice([start - 1, start, start + 0x97, start + 0x98, start + 0x99,
                                                start + size - 0x99, start + size - 0x98, start + size - 1,
                                                start + size, start + rng.randrange(0, size + 0x100), 0, 0xFFFFFFFF])))
            elif r < 0.92:
                ops.append(('M', h, rng.choice([0, 1, 2, 3])))
            elif r < 0.93:
                ops.append(('F', h, rng.choice([4, 5, 0, 1])))
            elif r < 0.95:
                # the disposing flag (bit 1) stops free; the original sets it only inside freeAll, so it is put back
                lock = rng.randrange(2)
                ops += [('F', h, 6 | lock), ('f', h, rng.randrange(0, 50)), ('F', h, 4 | lock)]
            elif child and r < 0.97:
                ops.append(('a', 0, alloc_size(rng, 0x40), rng.choice(ALIGNMENTS)))
            elif child:
                ops.append(('f', 0, rng.randrange(0, 50)))
            else:
                ops.append(('g', h))
        seqs.append({'cb': rng.choice([0, 1, 2, 2]), 'ops': ops,
                     'what': 'root 0x%X%s, %d operations' % (size, ', a child' if child else '', len(ops))})
    # a made-up list node with no neighbor before it, after it or either: taken out, and another put before it
    seqs.append({'cb': 0, 'ops': [('e', put, links) for put in (0, 1) for links in range(4)], 'what': 'list nodes'})
    heap_run.run(c, 'alloc_free', seqs,
                 [(0x49CBE4, 640), (0x5804EC, 156), (0x580588, 204), (0x580654, 224), (0x49C4BC, 256),
                  (0x49C5BC, 360), (0x49C724, 264), (0x10F0A8, 136), (0x10F130, 172), (0x49C840, 228),
                  (0x49CB68, 124), (0x10CBE8, 148), (0x580270, 120), (0x58035C, 400), (0x58073C, 64),
                  (0x10F1DC, 28), (0x10F1F8, 48), (0x49F5FC, 56)],
                 waive=[(0x49CD58, 'held'),                                       # NULL_HEADER
                        (0x49C574, 'held'), (0x49C69C, 'held'), (0x49C788, 'held'),
                        (0x10CC2C, 'held'), (0x10CC70, 'held'),
                        (0x49C5E8, 'failed'), (0x49C5EC, 'failed'), (0x49C5F0, 'held'),   # NEVER_NULL
                        (0x580678, 'failed'), (0x58067C, 'failed'), (0x580680, 'held'),
                        (0x580420, 'failed'), (0x580424, 'failed'), (0x580428, 'held'),
                        # 0x0058035C's own search from the end asks for the largest block: its other modes never run
                        (0x580444, 'held'), (0x580454, 'held'), (0x58045C, 'failed'),
                        (0x10F1D4, 'failed'),   # the merge runs just after a block went in: the list is never empty
                        (0x58043C, 'held'),     # every free block holds 4 bytes or more here (exp_heap_resize makes less)
                        (0x49C868, 'held'), (0x49C8AC, 'held')]                    # NOT_OURS, RECORD
                 + [(a, 'run') for a in list(range(0x49C8F8, 0x49C918, 4)) + list(range(0x580460, 0x58047C, 4))])


def live_resizes(rng, h, ops, n):
    for i in range(n):
        r = rng.random()
        k = rng.randrange(0, 50)
        if r < 0.3:
            ops.append(('a', h, alloc_size(rng, 0x100), rng.choice(ALIGNMENTS)))
        elif r < 0.45:
            ops.append(('f', h, k))
        elif r < 0.65:
            # smaller by under a header, by more, to nothing, or the same
            ops.append(('b', h, k, rng.choice([0, 4, 8, 0xC, 0x10, 0x14, 0x20, rng.randrange(0, 0x200), 0x7FFFFFFF])))
        elif r < 0.85:
            ops.append(('r', h, k, rng.choice([0, 0x10, 0x14, 0x20, rng.randrange(4, 0x80) * 4, -1])))
        elif r < 0.92:
            ops.append(('j', h))
        else:
            ops.append(('g', h))


@test('exp_heap_resize', sources=heap_run.SOURCES + ME)
def resize(c):
    """0x0049C334 resizeFront and 0x0049C208 resizeBack on live blocks of heaps of both directions (shrinking by less than a
    header, by more, to nothing; not growing, where the original writes a header over its neighbors' and ours cannot follow;
    resizeFront by under a header, which leaves the block running into the next header, only last);
    0x0049C924 adjust of heaps made in a parent
    from either end, which sorts the used list (0x0049F434 with 0x0049C82C) and gives the free far end back to the parent."""
    rng = random.Random(1102)
    seqs = []
    for k in range(60):
        ops = [root(rng, heap_run.HEAPS_FROM + 0x1000)]
        ops[0] = ('R', ops[0][1], rng.choice([0x2000, 0x4000, 0x8000]), ops[0][3])
        h = 0
        if k % 6:
            ops.append(('C', rng.choice([0x400, 0x800, 0x1000, 0x1800]), 0, rng.choice([1, -1]), rng.randrange(2)))
            h = 1
        ops.append(('M', h, rng.choice([0, 1, 2])))
        live_resizes(rng, h, ops, rng.randrange(40, 120))
        if rng.random() < 0.5:
            # Smaller by under a header from the front: the original moves the data's start but keeps its size, so the
            # block now runs into the next header, and later allocations would write over it. Last, then.
            ops.append(('r', h, rng.randrange(0, 50), rng.choice([4, 8, 0xC])))
        seqs.append({'cb': rng.choice([0, 2]), 'ops': ops, 'what': '%d operations%s' % (len(ops), ' in a child' if h else '')})
    # adjust with the free list's, the used list's or both lists' own ends null under a count above 0 (a state nothing
    # makes), in a child laid out from its start and one from its end, with one block in use
    for direction in (1, -1):
        for lists in (1, 3, 2):
            seqs.append({'cb': 0, 'ops': [('R', heap_run.HEAPS_FROM, 0x2000, 0), ('C', 0x400, 0, direction, 0),
                                          ('a', 1, 0x40, 4), ('k', 1, lists)],
                         'what': 'adjust with null list ends, direction %d, lists %d' % (direction, lists)})
    heap_run.run(c, 'resize', seqs,
                 [(0x49C208, 300), (0x49C334, 392), (0x49C924, 468), (0x49F434, 204), (0x49C82C, 20)],
                 waive=[(0x49C2F4, 'held'), (0x49C434, 'held'),                                     # NULL_HEADER
                        (0x49C9FC, 'held'),     # no free block: 0 is never above the last used block, so adjust is out
                        (0x49C22C, 'held'), (0x49C358, 'held'),                                     # NOT_OURS
                        (0x49C274, 'held'), (0x49C3A0, 'held')]                                     # RECORD
                 + [(a, 'run') for a in list(range(0x49C2CC, 0x49C2E0, 4)) + list(range(0x49C41C, 0x49C430, 4))]
                 + [(0x49F450, 'failed'), (0x49F454, 'held'), (0x49F458, 'failed'), (0x49F460, 'failed'),
                    (0x49F464, 'held'), (0x49F4B8, 'failed'), (0x49F4BC, 'failed'), (0x49F4C8, 'failed'),
                    (0x49F4CC, 'failed'), (0x49F4EC, 'failed')]
                 # the parent's resize of the child's own block cannot fail (RECORD, NOT_OURS)
                 + [(0x49CA3C, 'failed'), (0x49CA40, 'held'), (0x49CACC, 'failed'), (0x49CAD0, 'failed'),
                    (0x49CAD4, 'held')])


@test('exp_heap_create', sources=heap_run.SOURCES + ME)
def create(c):
    """0x0010CC7C, a heap at an address, and 0x0010B954, a heap in a parent: sizes around the smallest a heap can be (0xA8 of
    object and header), unaligned sizes, size 0 (all the parent can give, 0x0058035C), parents too full, the thread's
    current heap as the parent or none at all, both directions, heaps in heaps; then a few allocations in each."""
    rng = random.Random(1103)
    seqs = []
    for k in range(80):
        ops = [('R', heap_run.HEAPS_FROM + 4 * rng.randrange(0, 16),
                rng.choice([0, 4, 0xA4, 0xA5, 0xA8, 0xA9, 0xAB, 0xAC, 0xAD, 0x200, 0x1000, 0x4000, 0x8001]),
                rng.randrange(2))]
        ops.append(('T', rng.choice([0, 0, -1])))
        for i in range(rng.randrange(1, 5)):
            parent = rng.choice([0, 0, -1, i])
            ops.append(('C', rng.choice([0, 0, 4, 0xA8, 0xA9, 0xAC, 0xAD, 0x100, 0x400, 0x1000, 0x10000,
                                         rng.randrange(0, 0x2000)]), parent, rng.choice([1, -1]), rng.randrange(2)))
            if rng.random() < 0.3:
                ops.append(('T', rng.choice([-1, 0, i + 1])))
        for i in range(rng.randrange(4, 16)):
            h = rng.randrange(0, 6)
            ops.append(rng.choice([('a', h, alloc_size(rng, 0x80), rng.choice(ALIGNMENTS)), ('g', h), ('f', h, 0)]))
        seqs.append({'cb': 0, 'ops': ops, 'what': '%d operations' % len(ops)})
    heap_run.run(c, 'create', seqs, [(0x10CC7C, 144), (0x10B954, 268)],
                 waive=[(0x10CCC8, 'held'),                         # a heap at address 0: the original would crash
                        (0x10B9FC, 'held'), (0x10BA00, 'held')])    # a heap object at address 0


def offset(rng):
    return rng.choice([0, 4, 0x97, 0x98, 0x99, 0xA8, 0x100, 0x400, 0xFFC, 0x1000, 0x3FFF, rng.randrange(0, 0x8000), -4,
                       -0x100])


@test('exp_heap_tree', sources=heap_run.SOURCES + ME)
def tree(c):
    """The heap tree: heaps made at an address (0x0010CC7C), in a parent (0x0010B954) and in a block of another heap, each
    joining its parent's children (0x0010DF58) and, with its lock (0x0010EEE8), its parent's or holder's disposers
    (0x0010DA7C, 0x0010DEF0); the tests' own disposers made with every option and with none (0x0010CE7C), destroyed on their
    own (0x004A1520, 0x0049AFE4); heaps destroyed (0x0049CAF8, 0x0049CE64, 0x0049B0E4, 0x0049B194, 0x0049116C) and emptied
    (0x0049CB68), which destroys everything belonging to them, and disposers destroyed by address range (0x0049B044);
    findContainHeap from a heap (0x0010EF18) and from the manager (0x0010E2A4), with and without a thread manager, a thread
    and a current heap, through the root and independent heaps; the root heaps made by HeapMgr::initialize in the device
    memory (0x0010D978, 0x0010E0B8) and in arenas (0x0010D8FC), past the 4 the manager keeps."""
    rng = random.Random(1121)
    seqs = []
    for k in range(110):
        ops = []
        region = [0]

        def fresh():
            region[0] += 1
            return heap_run.HEAPS_FROM + 0x10000 * region[0] + 4 * rng.randrange(0, 16)
        made = 0
        device = rng.random() < 0.5
        late = rng.random() < 0.3       # after the arenas: the manager's four places may be taken
        if device and not late:
            ops.append(('I', rng.choice([0xAC, 0x400, 0x2000, 0x8000])))
            made += 1
        for i in range(rng.randrange(0, 6) if rng.random() < 0.4 else 0):
            ops.append(('A', fresh(), rng.choice([0xAC, 0x400, 0x2000, 0x8000])))
            made += 1
        if device and late:
            ops.append(('I', rng.choice([0xAC, 0x400, 0x2000, 0x8000])))
            made += 1
        for i in range(rng.randrange(1, 3)):
            ops.append(('R', fresh(), rng.choice([0x1000, 0x4000, 0x8000]), rng.randrange(2)))
            made += 1
        for i in range(rng.randrange(40, 120)):
            h = rng.randrange(0, made + 1)
            r = rng.random()
            if r < 0.12:
                ops.append(('C', rng.choice([0, 0x200, 0x400, 0x800, 0x1000]), rng.choice([h, h, -1]), rng.choice([1, -1]),
                            rng.randrange(2)))
                made += 1
            elif r < 0.30:
                ops.append(('a', h, rng.choice([0x10, 0x40, 0x100, 0x200, 0x400, 0x800]), rng.choice([4, 4, 8, -4])))
            elif r < 0.36:
                ops.append(('Q', h, rng.randrange(50), rng.choice([0xAC, 0x100, 0x200, 0x400]), rng.randrange(2)))
                made += 1
            elif r < 0.44:
                ops.append(('N', h, rng.randrange(50), rng.randrange(3), rng.choice([-1, 0, 1, 2, 3, 3, 4])))
            elif r < 0.47:
                ops.append(('n', rng.randrange(0, 12)))
            elif r < 0.52:
                ops.append(('T', rng.choice([-1, h, h])))
            elif r < 0.56:
                ops.append(('D', h))
            elif r < 0.59:
                ops.append(('x', h))
            elif r < 0.61:
                ops.append(('X', h, rng.choice([-1, rng.randrange(8)]), rng.choice([-1, rng.randrange(8)])))
            elif r < 0.64:
                # two heaps made in one, then a range from the later: the earlier is below it
                ops += [('C', 0x200, h, 1, 0), ('C', 0x200, h, 1, 0), ('X', h, 1, rng.choice([-1, 0, 2]))]
                made += 2
            elif r < 0.71:
                ops.append(('H', h, rng.randrange(-1, made + 1), offset(rng)))
            elif r < 0.79:
                ops.append(('h', rng.randrange(-1, made + 1), offset(rng), rng.choice([0, 0, 0, 1, 2])))
            elif r < 0.81:
                ops.append(('P', h))
            elif r < 0.84:
                ops.append(('F', h, rng.choice([4, 5])))
            elif r < 0.88:
                ops.append(('f', h, rng.randrange(50)))
            elif r < 0.91:
                ops.append(('j', h))
            elif r < 0.93:
                ops.append(('A', fresh(), rng.choice([0xAC, 0x400, 0x1000])))
                made += 1
            else:
                ops.append(('g', h))
        seqs.append({'cb': rng.choice([0, 1, 2]), 'ops': ops, 'what': '%d operations' % len(ops)})
    # a disposer made with no heap manager at all, by either constructor
    seqs.append({'cb': 0, 'ops': [('R', heap_run.HEAPS_FROM + 0x10000, 0x4000, 0), ('a', 0, 0x40, 4), ('a', 0, 0x40, 4),
                                  ('N', 0, 0, 0, -1), ('N', 0, 0, 0, 1), ('D', 0)], 'what': 'no heap manager'})
    heap_run.run(c, 'tree', seqs,
                 [(0x10DA7C, 168), (0x10CE7C, 84), (0x4A1520, 72), (0x10DEF0, 104), (0x49AFE4, 96), (0x49B044, 160),
                  (0x49B0E4, 176), (0x49B194, 40), (0x49CE64, 48), (0x49CAF8, 112), (0x10EEE8, 48), (0x49116C, 16),
                  (0x10DF58, 352), (0x10EF18, 196), (0x10E2A4, 268), (0x10D8FC, 124), (0x10D978, 172), (0x10E0B8, 40),
                  (0x10CD0C, 172)],
                 waive=[(0x4A1540, 'held'),     # a disposer destroyed twice: undefined in C++ (docs/native-objects.md)
                        (0x49B08C, 'held'),     # a disposer in a heap's list always has its heap
                        (0x49CB40, 'held')])    # ExpHeap's isFreeable (0x005801FC) always gives 1
