"""003E2298: the cross product of two 3-float vectors (a vector operation on floats).

The original's three results come from VMUL then VMLS (a rounded product, then a subtract: not fused); the source is
built with contraction off for the same two roundings."""
import ctypes
import random
import struct

import arm_original
import native
from check import SPECIAL_F32, float_inputs, same_float, test

ADDR = 0x003E2298
SRC = native.UP + '/src/work8/lead/matched_1020/003E2298.cpp'


def vec(rng, pool):
    return [rng.choice(pool) for _ in range(3)]


@test('cross_003E2298', sources=[SRC, 'src/crt/arm_float.h'])
def cross(c):
    o = arm_original.original()
    lib = native.load()
    rng = random.Random(1)
    pool = float_inputs(300, 2)
    cases = [(vec(rng, SPECIAL_F32), vec(rng, SPECIAL_F32)) for _ in range(600)]
    cases += [(vec(rng, pool), vec(rng, pool)) for _ in range(1400)]
    # ordinary values too: small whole numbers and fractions
    cases += [([struct.unpack('<I', struct.pack('<f', rng.uniform(-100, 100)))[0] for _ in range(3)],
               [struct.unpack('<I', struct.pack('<f', rng.uniform(-100, 100)))[0] for _ in range(3)])
              for _ in range(400)]
    for a, b in cases:
        o.reset_heap()
        pa, pb, po = o.alloc(12), o.alloc(12), o.alloc(12)
        o.write(pa, struct.pack('<3I', *a))
        o.write(pb, struct.pack('<3I', *b))
        o.write(po, b'\xAA' * 12)
        o.call(ADDR, [po, pa, pb])
        want = struct.unpack('<3I', o.read(po, 12))
        fa = (ctypes.c_float * 3).from_buffer_copy(struct.pack('<3I', *a))
        fb = (ctypes.c_float * 3).from_buffer_copy(struct.pack('<3I', *b))
        fo = (ctypes.c_float * 3)()
        lib.albw_t_cross(fo, fa, fb)
        got = struct.unpack('<3I', bytes(fo))
        c.check(all(same_float(g, w) for g, w in zip(got, want)),
                'cross(%s, %s): original %s, ours %s' % (
                    ['%08X' % x for x in a], ['%08X' % x for x in b],
                    ['%08X' % x for x in want], ['%08X' % x for x in got]))
