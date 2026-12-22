"""The harness itself: the floating-point mode the original starts in is the one the game's threads run in.

With FPSCR 0x03000000 a denormal input is read as zero (flush-to-zero) and an invalid operation gives the default
NaN (0x7FC00000); with FPSCR 0 the denormal is used and a NaN input is passed through. 003E2298 (the cross
product) shows both. And the host's side does its arithmetic with the same mode on. docs/arm-arithmetic.md."""
import random
import struct

import arm_original
import native
from check import test

ADDR = 0x003E2298


def cross(o, a, b):
    o.reset_heap()
    pa, pb, po = o.alloc(12), o.alloc(12), o.alloc(12)
    o.write(pa, struct.pack('<3I', *a))
    o.write(pb, struct.pack('<3I', *b))
    o.call(ADDR, [po, pa, pb])
    return struct.unpack('<3I', o.read(po, 12))


@test('arm_fpscr_mode', sources=['tests/native/harness.cpp'])
def fpscr_mode(c):
    o = arm_original.original()
    start = o.fpscr
    one, den, nan = 0x3F800000, 0x00000001, 0x7FC12345
    c.check(start == 0x03000000, 'the harness starts at FPSCR 0x03000000, not %#x' % start)
    # y of the result is a.z*b.x - a.x*b.z. a = (0,0,den), b = (1,0,0): den*1 - 0 = den, or 0 when flushed.
    flushed = cross(o, [0, 0, den], [one, 0, 0])
    c.check(flushed[1] == 0, 'a denormal input is read as zero: %s' % (flushed,))
    # a NaN input with default-NaN mode on: the result is 0x7FC00000, not the input's payload.
    r = cross(o, [nan, 0, 0], [one, one, one])
    c.check(r[1] == 0x7FC00000 or r[2] == 0x7FC00000, 'a NaN result is the default NaN: %s' % ['%08X' % x for x in r])
    o.fpscr = 0
    try:
        plain = cross(o, [0, 0, den], [one, 0, 0])
        c.check(plain[1] == den, 'with FPSCR 0 the denormal is kept (that is the difference): %s' % (plain,))
        r = cross(o, [nan, 0, 0], [one, one, one])
        c.check(any(x & 0x7FFFFF == 0x412345 for x in r),
                'with FPSCR 0 the NaN input passes through: %s' % ['%08X' % x for x in r])
    finally:
        o.fpscr = start


@test('harness_products', sources=['tests/native/harness.cpp', 'src/crt/arm_float.h'])
def products(c):
    """tests/native/harness.cpp's multiplies happen between its two mode switches: a product that is a denormal in the
    ordinary mode is 0, as the VFP gives. None is where x86-64 flushes otherwise than the VFP (test_flush_edge.py)."""
    o, lib = arm_original.original(), native.load()
    single = o.stub([0xEE200A20, 0xEE100A10, 0xE12FFF1E], slot=42)   # vmul.f32 s0, s0, s1; vmov r0, s0; bx lr
    double = o.stub([0xEE200B01, 0xEC510B10, 0xE12FFF1E], slot=43)   # vmul.f64 d0, d0, d1; vmov r0, r1, d0; bx lr
    rng = random.Random(298)
    singles = [(0x00800000, 0x3F000000), (0x00800000, 0x3F7FFFFF), (0x80800000, 0x3F000000), (0x00000001, 0x7F000000), (0x3FC00000, 0x40200000)]
    doubles = [(1 << 52, 0x3FE << 52), (1 << 52, (0x3FF << 52) - 1), (1 << 63 | 1 << 52, 0x3FE << 52), (1, 0x7FE << 52), (0x3FF8 << 48, 0x4004 << 48)]
    for _ in range(200):   # results of 2^-126 (2^-1022) down to 2^-20 of it, and ordinary ones
        for wide, bits, bias, pairs in ((0, 23, 127, singles), (1, 52, 1023, doubles)):
            e = rng.randrange(1, bias)
            down = rng.choice((rng.randrange(3, 20), -rng.randrange(1, 20)))
            f = bias + 1 - e - down
            if f > 0:
                pairs.append((e << bits | rng.getrandbits(bits), f << bits | rng.getrandbits(bits)))
    small = 0
    for a, b in singles:
        want, got = o.call(single, floats=[a, b])[0], lib.albw_t_fmul(a, b)
        small += want & 0x7FFFFFFF == 0
        c.check(got == want, '%08X * %08X: VFP %08X, host %08X' % (a, b, want, got))
    for a, b in doubles:
        r = o.call(double, floats=[a & 0xFFFFFFFF, a >> 32, b & 0xFFFFFFFF, b >> 32])
        want, got = r[1] << 32 | r[0], lib.albw_t_dmul(a, b)
        small += want & (1 << 63) - 1 == 0
        c.check(got == want, '%016X * %016X: VFP %016X, host %016X' % (a, b, want, got))
    c.check(small > 100, 'only %d products too small to be normal' % small)
