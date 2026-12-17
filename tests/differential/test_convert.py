"""The float-to-int, int-to-float and float width conversions of src/crt/arm_float.h against the VFP.

The original side is the VFP instruction itself, the exact encodings the game's code uses (each is looked for in code.bin
first, with its register fields and condition masked), run in Unicorn at FPSCR 0x03000000 in a three-instruction stub:
the conversion, a move of the result to r0 (r0:r1 for a double) and a return. The native side is the helper (or, for an
integer to float cast, the plain C cast, which the helper header says needs none).
Results compare as exact bit patterns, NaNs included."""
import random
import struct

import arm_original
import native
from check import SPECIAL_F32, float_inputs, test

# name: (the VFP word with s0/d0 registers, input kind, result kind, native form)
BX_LR = 0xE12FFF1E
MOV_R0_S0 = 0xEE100A10
MOV_S0_R0 = 0xEE000A10
MOV_R0R1_D0 = 0xEC510B10
FORMS = {
    'f32_to_s32': (0xEEBD0AC0, 'f32', 'i32', 0, 'vcvt.s32.f32'),
    'f32_to_u32': (0xEEBC0AC0, 'f32', 'i32', 1, 'vcvt.u32.f32'),
    'f64_to_s32': (0xEEBD0BC0, 'f64', 'i32', 2, 'vcvt.s32.f64'),
    'f64_to_u32': (0xEEBC0BC0, 'f64', 'i32', 3, 'vcvt.u32.f64'),
    's32_to_f32': (0xEEB80AC0, 'i32', 'f32', 4, 'vcvt.f32.s32'),
    'u32_to_f32': (0xEEB80A40, 'i32', 'f32', 5, 'vcvt.f32.u32'),
    's32_to_f64': (0xEEB80BC0, 'i32', 'f64', 6, 'vcvt.f64.s32'),
    'f32_to_f64': (0xEEB70AC0, 'f32', 'f64', 7, 'vcvt.f64.f32'),
    'f64_to_f32': (0xEEB70BC0, 'f64', 'f32', 8, 'vcvt.f32.f64'),
}
# cond (31:28), D (22), Vd (15:12), M (5), Vm (3:0) vary between uses
REG_MASK = 0x0FBF0FD0
_found = {}


def used_in_code_bin(word):
    """How many words of code.bin's text are this VFP instruction (any condition and registers)."""
    if not _found:
        data = arm_original.original().read(arm_original.TEXT, arm_original.TEXT_SIZE)
        for (w,) in struct.iter_unpack('<I', data):
            if ((w >> 24) & 0xF) == 0xE:
                _found[w & REG_MASK] = _found.get(w & REG_MASK, 0) + 1
    return _found.get(word & REG_MASK, 0)


def stub_for(o, name):
    word, kin, kout, _, _ = FORMS[name]
    if kin == 'i32':
        body = [MOV_S0_R0, word]
    else:
        body = [word]
    body += [MOV_R0R1_D0 if kout == 'f64' else MOV_R0_S0, BX_LR]
    return o.stub(body, slot=list(FORMS).index(name))


def run_original(o, name, value):
    addr = stub_for(o, name)
    kin = FORMS[name][1]
    if kin == 'f32':
        r = o.call(addr, floats=[value])
    elif kin == 'f64':
        r = o.call(addr, floats=[value & 0xFFFFFFFF, value >> 32])
    else:
        r = o.call(addr, ints=[value])
    r0, r1 = r[0], r[1]
    return (r1 << 32 | r0) if FORMS[name][2] == 'f64' else r0


def f64_inputs(count, seed):
    rng = random.Random(seed)
    sp = [0, 1 << 63, 1, (1 << 63) | 1, 0x000FFFFFFFFFFFFF, 0x0010000000000000, 0x3FF0000000000000, 0xBFF0000000000000,
          0x3FE0000000000000, 0xBFE0000000000000, 0x3FEFFFFFFFFFFFFF, 0xBFEFFFFFFFFFFFFF,
          0x41DFFFFFFFC00000, 0x41E0000000000000, 0xC1E0000000000000, 0xC1E0000000200000, 0xC1E0000000400000,
          0x41EFFFFFFFE00000, 0x41F0000000000000, 0x41EFFFFFFFFFFFFF, 0x7FEFFFFFFFFFFFFF, 0xFFEFFFFFFFFFFFFF,
          0x7FF0000000000000, 0xFFF0000000000000, 0x7FF8000000000000, 0xFFF8000000000000, 0x7FF0000000000001,
          0x7FF8000000001234,
          # around the single's limits: FLT_MIN, just below it, in the single's denormal range, FLT_MAX, the
          # boundary that rounds to infinity
          0x3810000000000000, 0x380FFFFFFFFFFFFF, 0x380FFFFFE0000000, 0x37F0000000000000, 0x36A0000000000000,
          0x369FFFFFFFFFFFFF, 0x47EFFFFFE0000000, 0x47EFFFFFDFFFFFFF, 0x47EFFFFFFFFFFFFF, 0x47F0000000000000,
          0xB810000000000000, 0xB80FFFFFFFFFFFFF]
    out = list(sp)
    for _ in range(count):
        r = rng.random()
        if r < 0.4:
            out.append(rng.getrandbits(64))
        elif r < 0.7:
            out.append(rng.choice(sp) ^ (1 << rng.randrange(0, 64)))
        else:  # ordinary magnitudes, signs and fractions around the int limits
            e = rng.choice([30, 31, 32, 33, 0, 5, 20, -1, -30])
            out.append(struct.unpack('<Q', struct.pack('<d', rng.choice([-1, 1]) * rng.random() * 2.0 ** e))[0])
    return out


def i32_inputs(count, seed):
    rng = random.Random(seed)
    sp = [0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x80000001, 0x00FFFFFF, 0x01000000, 0x01000001, 0x01000003,
          0x7FFFFF80, 0x7FFFFFC0, 0x7FFFFFC1, 0xFFFFFF80, 0xFFFFFFC0, 0xFFFFFFC1, 0xFEFFFFFF, 0xFF000001]
    return sp + [rng.getrandbits(32) for _ in range(count)] + \
        [rng.choice(sp) ^ (1 << rng.randrange(32)) for _ in range(count // 2)]


def inputs(kind, seed):
    return {'f32': lambda: float_inputs(2500, seed), 'f64': lambda: f64_inputs(2500, seed),
            'i32': lambda: i32_inputs(2000, seed)}[kind]()


def compare(c, names, seed):
    o = arm_original.original()
    lib = native.load()
    for name in names:
        word, kin, kout, form, mnemonic = FORMS[name]
        c.check(used_in_code_bin(word) > 0, '%s (%s) is an instruction code.bin uses' % (name, mnemonic))
        for v in inputs(kin, seed):
            want = run_original(o, name, v)
            got = lib.albw_t_conv(form, v)
            if kout == 'i32' or kout == 'f32':
                got &= 0xFFFFFFFF
            c.check(got == want, '%s(%#x): VFP %#x, ours %#x' % (name, v, want, got))


@test('conv_float_to_int', sources=['src/crt/arm_float.h'])
def float_to_int(c):
    compare(c, ['f32_to_s32', 'f32_to_u32', 'f64_to_s32', 'f64_to_u32'], 5)


@test('conv_int_to_float', sources=['src/crt/arm_float.h'])
def int_to_float(c):
    compare(c, ['s32_to_f32', 'u32_to_f32', 's32_to_f64'], 6)


@test('conv_float_widths', sources=['src/crt/arm_float.h'])
def float_widths(c):
    compare(c, ['f32_to_f64', 'f64_to_f32'], 7)


@test('nan_default', sources=['src/crt/arm_float.h', native.UP + '/src/work8/lead/matched_1020/003E2298.cpp'])
def nan_default(c):
    """A NaN the VFP makes (an invalid operation, or a NaN operand) is always 0x7FC00000. The cross product with
    albw_f32_canon on its results gives that pattern, bit for bit, on every host."""
    o = arm_original.original()
    lib = native.load()
    import ctypes
    rng = random.Random(8)
    nans = [0x7FC00000, 0xFFC00000, 0x7FC12345, 0xFFC54321, 0x7F800001, 0xFFBFFFFF, 0x7F800000, 0xFF800000, 0, 0x80000000]
    pool = nans + float_inputs(100, 9)
    seen_nan = 0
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
        lib.albw_t_cross_canon(fo, fa, fb)
        got = struct.unpack('<3I', bytes(fo))
        seen_nan += sum(1 for w in want if (w & 0x7F800000) == 0x7F800000 and w & 0x7FFFFF)
        c.check(got == want, 'cross(%s, %s): VFP %s, ours %s' % (
            ['%08X' % x for x in a], ['%08X' % x for x in b], ['%08X' % x for x in want], ['%08X' % x for x in got]))
        c.check(all(w == 0x7FC00000 for w in want if (w & 0x7F800000) == 0x7F800000 and w & 0x7FFFFF),
                'a VFP NaN result is not 0x7FC00000: %s' % ['%08X' % x for x in want])
    c.check(seen_nan > 500, 'the inputs make NaN results (%d)' % seen_nan)
