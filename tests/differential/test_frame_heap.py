"""sead::FrameHeap (src/game/sead/frame_heap.cpp): long drawn sequences of operations on the original's heaps in Unicorn and
on ours, the answer and every heap's two ends, children and disposers compared after each one (tests/objects/heap_run.py,
its operation 'Z')."""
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

ME = ['tests/differential/test_frame_heap.py']
# An alignment of 0 is left out here: the original then counts every block from address 0 and moves the heap's start
# end there (see 'zero' below), so later blocks would lie outside the emulator's memory.
ALIGNMENTS = [4, 4, 4, 1, 2, 8, 16, 32, 0x80, 0x1000, -4, -4, -8, -16, -32, -0x80, 3, 6, -12, -0x80000000,
              0x40000000]
SIZES = [0, 0x78, 0x7B, 0x7C, 0x7D, 0x7F, 0x80, 0x84, 0x100, 0x400, 0x1000, 0x4000]
FUNCTIONS = [(0x004A107C, 452), (0x004A0E58, 548), (0x004A0C38, 4), (0x004A0C28, 8), (0x004A0C30, 8),
             (0x004A0DC8, 144), (0x004A0C3C, 284), (0x004A0D58, 112), (0x004A1240, 48), (0x00580E5C, 8),
             (0x00580E64, 72), (0x00580EAC, 16), (0x00580EBC, 8), (0x00580EC4, 128), (0x00580F4C, 68)]
WAIVE = [
    # a frame heap always has a parent (its block is the parent's): adjust's and destroy's checks for none never hold
    (0x004A0C4C, 'held'), (0x004A0C50, 'held'), (0x004A0D88, 'held'),
    # a heap object at address 0: the block's end less 0x7C never wraps to 0
    (0x004A1134, 'held'), (0x004A1138, 'held'),
]


def alloc_size(rng, free_hint):
    pick = rng.random()
    if pick < 0.4:
        return rng.randrange(0, 0x40)
    if pick < 0.65:
        return rng.randrange(0, 0x200)
    if pick < 0.85:
        return max(0, free_hint + rng.randrange(-0x20, 0x20))
    return rng.choice([0, 1, 3, 4, 5, 0x10, 0xFFFFFFFF, 0xFFFFFFFC, 0x80000000, 0x10000])


def ops_on(rng, h, n):
    """n operations on heap h (and now and then another), drawn to reach every way of each function"""
    ops = []
    for _ in range(n):
        g = h if rng.random() < 0.8 else rng.randrange(0, 6)
        pick = rng.random()
        if pick < 0.45:
            ops.append(('a', g, alloc_size(rng, 0x80), rng.choice(ALIGNMENTS)))
        elif pick < 0.5:
            ops.append(('f', g, rng.randrange(-1, 4)))
        elif pick < 0.54:
            ops.append((rng.choice('br'), g, rng.randrange(0, 4), rng.choice([0, 4, 0x10])))
        elif pick < 0.62:
            ops.append(('g', g))
        elif pick < 0.7:
            ops.append(('m', g, rng.choice(ALIGNMENTS + [0])))
        elif pick < 0.78:
            ops.append(('i', g, heap_run.HEAPS_FROM + rng.choice([0, 0x7C, 0x80, 0x100, 0x400, 0x1000, 0x2000,
                                                                     rng.randrange(0, 0x3000)])))
        elif pick < 0.84:
            ops.append(('j', g))
        elif pick < 0.88:
            ops.append(('x', g))
        elif pick < 0.92:
            ops.append(('N', g, rng.randrange(0, 4), rng.choice([0, 1]), rng.choice([-1, 0, 1, 2])))
        elif pick < 0.95:
            ops.append(('H', 0, g, rng.choice([0, 0x7C, 0x100, -4])))
        else:
            ops.append(('F', g, rng.choice([4, 5])))
    return ops


@test('frame_heap', sources=heap_run.SOURCES + ME)
def frame_heap(c):
    """0x004A107C create in a parent (sizes around the 0x7C of its object, size 0 for all the parent can give, parents too
    full, the thread's current heap or none, both directions, its lock on and off; frame heaps and ExpHeaps in each other),
    then 0x004A0E58 tryAlloc from both ends, aligned and not, past the heap's ends and wrapping past 0; free and the
    resizes, which do nothing; 0x004A0DC8 freeAll with the disposers and heaps in it; 0x004A0C3C adjust from either end,
    with something taken from the far end or not and a parent that cannot shrink the block; the size queries and isInclude;
    0x004A0D58 destroy (the dispose and 0x004A1240), its block given back or kept (a frame heap parent never takes it);
    failures told to the heap manager's callback, with no manager or no callback."""
    rng = random.Random(2560)
    seqs = []
    for k in range(90):
        size = rng.choice([0x400, 0x800, 0x1000, 0x3000, 0x8000])
        ops = [('R', heap_run.HEAPS_FROM + 4 * rng.randrange(0, 16), size, rng.randrange(2))]
        ops.append(('T', rng.choice([0, 0, -1])))
        for i in range(rng.randrange(1, 4)):
            parent = rng.choice([0, 0, -1, i])
            kind = 'Z' if rng.random() < 0.8 else 'C'
            ops.append((kind, rng.choice(SIZES + [rng.randrange(0, 0x2000)]), parent, rng.choice([1, -1]),
                        rng.randrange(2)))
            if rng.random() < 0.3:
                ops.append(('T', rng.choice([-1, 0, i + 1])))
        ops += ops_on(rng, 1, rng.randrange(6, 24))
        if rng.random() < 0.5:
            ops.append(('D', rng.randrange(1, 4)))
            ops += ops_on(rng, rng.randrange(0, 4), rng.randrange(2, 8))
        seqs.append({'cb': k % 3, 'ops': ops, 'what': '%d operations' % len(ops)})
    # adjust on a heap whose far end is untouched, from each end, in an ExpHeap and in a frame heap (which cannot shrink
    # a block); and on one that took from its far end
    for d in (1, -1):
        for parent_kind in ('R', 'Z'):
            ops = [('R', heap_run.HEAPS_FROM, 0x4000, 0)]
            if parent_kind == 'Z':
                ops.append(('Z', 0x2000, 0, 1, 0))
            h = len(ops)
            ops += [('Z', 0x800, h - 1, d, 1), ('a', h, 0x40, 4), ('j', h), ('g', h), ('a', h, 0x40, -4), ('j', h),
                    ('x', h), ('a', h, 0x40, -4 * d), ('j', h), ('D', h)]
            seqs.append({'cb': 2, 'ops': ops, 'what': 'adjust, direction %d, in %s' % (d, parent_kind)})
    # an alignment of 0, as the last operation: every block counted from address 0
    for d in (1, -1):
        seqs.append({'cb': 1, 'ops': [('R', heap_run.HEAPS_FROM, 0x1000, 0), ('Z', 0x400, 0, d, 0), ('a', 1, 0x10, 0),
                                      ('g', 1), ('a', 1, 0x10000, 0)], 'what': 'zero, direction %d' % d})
    # sizes that wrap past the end of the address space, from each end
    for d, cb, lock in ((1, 2, 0), (-1, 2, 1), (1, 1, 1), (-1, 0, 0)):
        seqs.append({'cb': cb, 'ops': [('R', heap_run.HEAPS_FROM, 0x1000, 0), ('Z', 0x400, 0, d, lock),
                                      ('a', 1, 0xFFFFFFFC, 4), ('a', 1, 0xFFFFFFFC, -4), ('a', 1, 0xFFFFFFFF, 4),
                                      ('a', 1, 0xFFFFFFF0, 8), ('a', 1, 0xFFFFFFF0, -8), ('g', 1)],
                     'what': 'wrapping sizes, direction %d' % d})
    # no parent and no current heap
    seqs.append({'cb': 0, 'ops': [('T', -1), ('Z', 0x400, -1, 1, 0)], 'what': 'no heap'})
    heap_run.run(c, 'frame_heap', seqs, FUNCTIONS, waive=WAIVE)
