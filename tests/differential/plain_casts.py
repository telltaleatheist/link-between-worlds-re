#!/usr/bin/env python3
"""How many inputs a plain C++ cast of a float to a 32-bit integer gets wrong on this host (against the VFP), and how
many NaN results of the cross product (003E2298) differ in their bit pattern without albw_f32_canon, and whether a
product that is just under the smallest normal number before rounding (and rounds up to it) is flushed as the VFP does.

    python3 tests/differential/plain_casts.py

Not a test: it shows why the rule in docs/arm-arithmetic.md exists. An ARM64 host agrees with the VFP; x86-64 does not."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arm_original  # noqa: E402
import native  # noqa: E402
import test_convert as tc  # noqa: E402
from check import float_inputs  # noqa: E402


def tiny_products(o, lib):
    """The VFP and ARM64 decide a result is tiny before rounding and flush it; SSE's flush-to-zero decides after."""
    import struct
    st = o.stub([0xEE200A20, 0xEE100A10, 0xE12FFF1E], slot=20)    # vmul.f32 s0,s0,s1; vmov r0,s0; bx lr
    dt = o.stub([0xEE200B01, 0xEC510B10, 0xE12FFF1E], slot=21)    # vmul.f64 d0,d0,d1; vmov r0,r1,d0; bx lr
    # 1/60 and the one significand whose product with it falls short of FLT_MIN by 2^-151 or less, so it rounds up to it
    a, b = 0x036FFFFF, 0x3C888889
    want = o.call(st, floats=[a, b])[0]
    got = lib.albw_t_fmul(a, b)
    print('single product just under the smallest normal (rounds to it): VFP %#010x, host %#010x%s' % (
        want, got, '' if want == got else '   <- differs'))
    # the same for doubles: short of DBL_MIN by a 24th of 2^-1075
    da, db = 0x00100002DFDC1C35, 0x3FEFFFFA4048CFFC
    r = o.call(dt, floats=[da & 0xFFFFFFFF, da >> 32, db & 0xFFFFFFFF, db >> 32])
    want = r[1] << 32 | r[0]
    got = lib.albw_t_dmul(da, db)
    print('double product just under the smallest normal (rounds to it): VFP %#018x, host %#018x%s' % (
        want, got, '' if want == got else '   <- differs'))


def main():
    o = arm_original.original()
    lib = native.load()
    ins = float_inputs(2500, 5)
    for name, form in (('f32_to_s32', 0), ('f32_to_u32', 1)):
        bad = [v for v in ins if lib.albw_t_plain(form, v) & 0xFFFFFFFF != tc.run_original(o, name, v)]
        print('%s: a plain cast differs from the VFP on %d of %d inputs%s' % (
            name, len(bad), len(ins), '; first: %s' % ['%08X' % b for b in bad[:6]] if bad else ''))
    tiny_products(o, lib)
    import ctypes
    import random
    import struct
    rng = random.Random(8)
    pool = [0x7FC00000, 0xFFC00000, 0x7FC12345, 0x7F800001, 0x7F800000, 0xFF800000, 0, 0x80000000] + float_inputs(100, 9)
    bad = total = 0
    for _ in range(3000):
        a = [rng.choice(pool) for _ in range(3)]
        b = [rng.choice(pool) for _ in range(3)]
        o.reset_heap()
        pa, pb, po = o.alloc(12), o.alloc(12), o.alloc(12)
        o.write(pa, struct.pack('<3I', *a))
        o.write(pb, struct.pack('<3I', *b))
        o.call(0x003E2298, [po, pa, pb])
        want = struct.unpack('<3I', o.read(po, 12))
        fa = (ctypes.c_float * 3).from_buffer_copy(struct.pack('<3I', *a))
        fb = (ctypes.c_float * 3).from_buffer_copy(struct.pack('<3I', *b))
        fo = (ctypes.c_float * 3)()
        lib.albw_t_cross(fo, fa, fb)
        got = struct.unpack('<3I', bytes(fo))
        for w, g in zip(want, got):
            if (w & 0x7F800000) == 0x7F800000 and w & 0x7FFFFF:
                total += 1
                bad += w != g
    print('cross product NaN results whose bit pattern differs from the VFP without canon: %d of %d' % (bad, total))


if __name__ == '__main__':
    main()
