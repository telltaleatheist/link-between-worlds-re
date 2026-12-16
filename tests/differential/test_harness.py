"""The harness itself: the floating-point mode the original starts in is the one the game's threads run in.

With FPSCR 0x03000000 a denormal input is read as zero (flush-to-zero) and an invalid operation gives the default
NaN (0x7FC00000); with FPSCR 0 the denormal is used and a NaN input is passed through. 003E2298 (the cross
product) shows both. docs/arm-arithmetic.md."""
import struct

import arm_original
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
