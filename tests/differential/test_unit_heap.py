"""sead::UnitHeap (src/game/sead/unit_heap.cpp): long drawn sequences of operations on the original's heaps in Unicorn and
on ours, the answer and every heap's words, free units, children and disposers compared after each one
(tests/objects/heap_run.py, its operation 'U')."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
if os.path.join(_HERE, '..', 'objects') not in sys.path:
    sys.path.insert(0, os.path.join(_HERE, '..', 'objects'))
import heap_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_unit_heap.py']
FUNCTIONS = [(0x004A0038, 336), (0x004A034C, 264), (0x004A0454, 284), (0x004A0188, 140), (0x004A028C, 192), (0x004A021C, 112),
             (0x004A0214, 8), (0x004A0570, 48), (0x004A0030, 8), (0x004A0028, 8), (0x005809EC, 8), (0x005809FC, 20), (0x00580A18, 32),
             (0x005809E4, 8)]
WAIVE = [
    # a unit heap's block is its parent's (0x004A00E0): destroy's check for none never holds
    (0x004A024C, 'held'),
]
ALIGNMENTS = [4, 4, 4, 8, 0x20, 1, 2, 0, -4, -8, 3, 0xC, -0x18, 0x40, 0x1000, -0x80000000, 0x40000000]


def ops_on(rng, h, n, unit):
    ops = []
    for _ in range(n):
        g = h if rng.random() < 0.85 else rng.randrange(0, 6)
        pick = rng.random()
        if pick < 0.45:
            ops.append(('a', g, rng.choice([unit, unit, unit - 1, 0, 1, unit + 1, unit + 4, rng.randrange(0, unit + 8), 0xFFFFFFFF]) & 0xFFFFFFFF,
                        rng.choice(ALIGNMENTS)))
        elif pick < 0.47:
            ops.append(('l', g, rng.randrange(0, 4), rng.randrange(0, 4)))
        elif pick < 0.6:
            ops.append(('f', g, rng.randrange(-1, 5)))
        elif pick < 0.64:
            ops.append((rng.choice('br'), g, rng.randrange(0, 4), rng.choice([0, 4, 0x10])))
        elif pick < 0.7:
            ops.append((rng.choice('gj'), g))
        elif pick < 0.75:
            ops.append(('m', g, rng.choice(ALIGNMENTS)))
        elif pick < 0.82:
            ops.append(('i', g, heap_run.HEAPS_FROM + rng.choice([0, 0x8C, 0x90, 0xA0, 0x134, 0x138, 0x400, rng.randrange(0, 0x3000)])))
        elif pick < 0.85:
            ops.append(('x', g))
        elif pick < 0.89:
            ops.append(('N', g, rng.randrange(0, 4), rng.choice([0, 1]), rng.choice([-1, 0, 1, 2])))
        elif pick < 0.93:   # the actors' own: a frame heap as large as a unit gives
            ops.append(('Z', 0, g, rng.choice([1, -1]), 0))
        elif pick < 0.96:
            ops.append(('H', 0, g, rng.choice([0, 0x8C, 0x100, -4])))
        else:
            ops.append(('F', g, rng.choice([4, 5, 6, 7])))
    return ops


@test('unit_heap', sources=heap_run.SOURCES + ME)
def unit_heap(c):
    """0x004A0038 create in a parent (units and counts from 0 up, alignments of either sign and none, parents too full, the
    current heap or none, its lock on and off), 0x004A0454 tryAlloc (sizes about the unit's, alignments it has and has not, no
    unit left), 0x004A0188 free (null, of another heap, while disposing), 0x004A028C freeAll with the disposers and heaps in it,
    0x004A021C destroy, and the queries; failures told to the heap manager's callback, with no manager or no callback."""
    rng = random.Random(3370)
    seqs = []
    for k in range(80):
        unit = rng.choice([4, 8, 0x14, 0x40, 0x84, 0x100, 0x401, 1])
        ops = [('R', heap_run.HEAPS_FROM + 4 * rng.randrange(0, 16), rng.choice([0x400, 0x1000, 0x3000, 0x8000]), rng.randrange(2)),
               ('T', rng.choice([0, 0, -1]))]
        for i in range(rng.randrange(1, 4)):
            ops.append(('U', rng.choice([unit, unit, unit, 0]) if i else unit, rng.choice([0, 0, -1, i]), rng.choice([1, 2, 3, 5, 12, 0]) if i else rng.choice([1, 2, 5]),
                        rng.choice(ALIGNMENTS) if i else rng.choice([4, 4, 1, 8, 0x20, -8, 0x80]), rng.randrange(2)))
        # a size that wraps past 32 bits is left out: the original writes its free list outside the block it got
        ops = [op for op in ops if op[0] != 'U' or op[3] * (op[1] + abs(op[4])) + abs(op[4]) < 1 << 31]
        ops += ops_on(rng, 1, rng.randrange(10, 30), unit)
        if rng.random() < 0.6:
            ops.append(('D', rng.randrange(1, 4)))
            ops += ops_on(rng, rng.randrange(0, 4), rng.randrange(2, 8), unit)
        seqs.append({'cb': k % 3, 'ops': ops, 'what': '%d operations' % len(ops)})
    # every unit out and back in another order, then all at once; a unit's address asked beside every other
    for cb in (0, 1, 2):
        ops = [('R', heap_run.HEAPS_FROM, 0x4000, 0), ('U', 0x40, 0, 6, 0x20, cb & 1)] + [('a', 1, 0x40, 0x20)] * 7
        ops += [('a', 0, 0x10, 4), ('l', 1, 0, 0), ('g', 1), ('m', 1, 4), ('f', 1, 3), ('f', 1, 0), ('f', 1, 2), ('a', 1, 1, 4), ('a', 1, 0, 1), ('x', 1), ('a', 1, 4, 4), ('g', 1),
                ('f', 0, 0), ('F', 1, 6), ('f', 1, 0), ('g', 1), ('D', 1)]
        ops += [('i', 1, heap_run.HEAPS_FROM + a) for a in range(0, 0x300, 0x1C)]
        seqs.append({'cb': cb, 'ops': ops, 'what': 'all out and back'})
    # laid out again, its first unit moved past its object or not
    for lock in (0, 1):
        ops = [('R', heap_run.HEAPS_FROM, 0x4000, 0), ('U', 0x40, 0, 5, 4, lock)]
        for alignment in (4, 8, 0x40, 0x10, 4, 0x400):
            ops += [('L', 1, alignment, past) for past in (0, 1, 0)]
        seqs.append({'cb': 1, 'ops': ops + [('a', 1, 4, 4), ('L', 1, 4, 0)], 'what': 'laid out again'})
    # in a frame heap, which takes no block back; no parent and no current heap
    seqs.append({'cb': 1, 'ops': [('R', heap_run.HEAPS_FROM, 0x4000, 0), ('Z', 0x1000, 0, 1, 0), ('U', 0x40, 1, 6, 4, 0), ('D', 2), ('g', 1)], 'what': 'in a frame heap'})
    seqs.append({'cb': 0, 'ops': [('T', -1), ('U', 0x40, -1, 2, 4, 0)], 'what': 'no heap'})
    heap_run.run(c, 'unit_heap', seqs, FUNCTIONS, waive=WAIVE)
