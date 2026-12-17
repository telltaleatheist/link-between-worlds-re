"""The helpers of src/crt/arm_arith.h against the instructions armcc emitted (docs/arm-arithmetic.md, "What armcc emitted").

The original side is a stub of the instruction sequence as the game's code has it, run in Unicorn at the game's FPSCR; the
native side is the helper, built with the flags upstream's sources get (tests/arith/arith_run.py). Results compare as exact
words."""
import importlib.util
import os
import random
import struct

import arm_original
from check import float_inputs, same_float, test


def _load(name):   # the helper lives in tests/arith (not a harness folder): a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'arith', name + '.py')
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


ar = _load('arith_run')
SRC = ['tests/differential/test_arith_helpers.py'] + ar.SRC
BX_LR, MOV_R0_S0, MOV_R1_S1 = 0xE12FFF1E, 0xEE100A10, 0xEE101A90
MOV_R0_0 = 0xE3A00000


def mov_r0_1(cond):
    return (cond << 28) | 0x03A00001


def word_inputs(count, seed):
    rng = random.Random(seed)
    out = [0, 1, 2, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0xFFFFFFFE, 0x12345678, 0xDEADBEEF]
    out += [rng.getrandbits(32) for _ in range(count)]
    return out


@test('arith_shift_reg', sources=SRC)
def shift_reg(c):
    """LSL, LSR, ASR by a register (0x00114630 lsllo, 0x0010EDEC, 0x00116238): every amount 0..300 and random words."""
    o, L = arm_original.original(), ar.lib()
    rng = random.Random(93)
    amounts = list(range(0, 301)) + [rng.getrandbits(32) for _ in range(200)] + [0x100, 0x120, 0xFFFFFF20, 0xFFFFFFFF]
    for kind, word in enumerate((0xE1A00110, 0xE1A00130, 0xE1A00150)):     # mov r0, r0, lsl/lsr/asr r1
        addr = o.stub([word, BX_LR], slot=kind)
        for x in word_inputs(12, kind):
            for n in amounts:
                want = o.call(addr, ints=[x, n])[0]
                got = L.arith_shift(kind, x, n)
                c.check(got == want, 'shift %d x %08x by %08x: original %08x ours %08x' % (kind, x, n, want, got))


NARROW = [   # (vcvt word, then the narrowing as a register op), as the game's code has it
    (0xEEBD0AC0, 0xE6BF0070, 'vcvt.s32.f32 then sxth (0x0014A12C)'),
    (0xEEBC0AC0, 0xE6FF0070, 'vcvt.u32.f32 then uxth (0x00137370)'),
    (0xEEBD0AC0, 0xE20000FF, 'vcvt.s32.f32 then strb (0x0016D518), the byte'),
    (0xEEBC0AC0, 0xE20000FF, 'vcvt.u32.f32 then strb (0x001D2E94), the byte'),
    (0xEEBD0AC0, 0xE6FF0070, 'vcvt.s32.f32 then strh (0x0018B934), the halfword'),
    (0xEEBC0AC0, 0xE6FF0070, 'vcvt.u32.f32 then strh (0x0017E060), the halfword'),
]


@test('arith_f32_narrow', sources=SRC)
def f32_narrow(c):
    o, L = arm_original.original(), ar.lib()
    for kind, (cvt, narrow, what) in enumerate(NARROW):
        addr = o.stub([cvt, MOV_R0_S0, narrow, BX_LR], slot=8 + kind)
        extra = [struct.unpack('<I', struct.pack('<f', v))[0] for v in (32767.0, 32768.0, -32768.0, -32769.0, 65535.0,
                                                                        65536.0, 127.9, 128.0, -128.5, 255.5, 256.0, -0.5)]
        for x in float_inputs(3000, 930 + kind) + extra:
            want = o.call(addr, floats=[x])[0]
            got = L.arith_narrow(kind, x)
            c.check(got == want, '%s of %08x: original %08x ours %08x' % (what, x, want, got))


COND_NAMES = ('eq', 'ne', 'hs', 'lo', 'mi', 'pl', 'vs', 'vc', 'hi', 'ls', 'ge', 'lt', 'gt', 'le')


@test('arith_fcmp_cond', sources=SRC)
def fcmp_cond(c):
    """vcmpe.f32 s0, s1; vmrs APSR_nzcv, fpscr; mov r0, #0; mov<cond> r0, #1: every condition the game's code reads after a
    vcmpe (0x0012112C gt, 0x00121090 lt, 0x00127C3C hi, ...), on pairs of special values and random ones."""
    o, L = arm_original.original(), ar.lib()
    xs = float_inputs(60, 931)
    rng = random.Random(932)
    pairs = [(a, b) for a in xs[:40] for b in xs[:40]] + [(rng.choice(xs), rng.choice(xs)) for _ in range(1500)]
    for cond in range(14):
        addr = o.stub([0xEEB40AE0, 0xEEF1FA10, MOV_R0_0, mov_r0_1(cond), BX_LR], slot=16 + cond)
        for a, b in pairs:
            want = o.call(addr, floats=[a, b])[0]
            got = L.arith_fcmp(cond, a, b)
            c.check(got == want, 'vcmpe %08x, %08x then %s: original %d ours %d' % (a, b, COND_NAMES[cond], want, got))
            got = L.arith_fcmp_flags(cond, a, b)        # albw::arm_fcmp's flags, for C++ ports
            c.check(got == want, 'vcmpe %08x, %08x then ArmFlags.%s: original %d ours %d' % (a, b, COND_NAMES[cond], want, got))


@test('arith_bits_cmp', sources=SRC)
def bits_cmp(c):
    """The constant compares armcc made integer compares of the bit patterns (0x0028F1FC: cmp then movgt, signed; 0x005211A0:
    cmp then movhi, unsigned): vmov r0, s0; vmov r1, s1; cmp r0, r1; mov r0, #0; mov<cond> r0, #1."""
    o, L = arm_original.original(), ar.lib()
    xs = float_inputs(60, 933)
    pairs = [(a, b) for a in xs for b in xs[:40]]
    for k, cond in enumerate((8, 2, 3, 9, 12, 10, 11, 13)):
        addr = o.stub([MOV_R0_S0, MOV_R1_S1, 0xE1500001, MOV_R0_0, mov_r0_1(cond), BX_LR], slot=32 + k)
        for a, b in pairs:
            want = o.call(addr, floats=[a, b])[0]
            got = L.arith_bits_cmp(cond, a, b)
            c.check(got == want, 'bits %08x, %08x then %s: original %d ours %d' % (a, b, COND_NAMES[cond], want, got))


# Reciprocals armcc put in the literal pool for a division by a constant: (divisor, the literal's bits, where).
RECIPROCALS = [(60.0, 0x3C888889, '0x00523A5C, the literal of 0x00523A1C'), (60.0, 0x3C888889, '0x00523C00, of 0x00523BD0')]


@test('arith_mul_recip', sources=SRC)
def mul_recip(c):
    """A division by a constant as armcc's fast mode compiled it (0x00523A3C: vmul.f32 s0, s0, s1 with the reciprocal's
    literal): the helper's rounded reciprocal is the literal armcc used, and its product is vmul's."""
    o, L = arm_original.original(), ar.lib()
    addr = o.stub([0xEE200A20, MOV_R0_S0, BX_LR], slot=48)        # vmul.f32 s0, s0, s1
    for divisor, literal, where in RECIPROCALS:
        d = struct.unpack('<I', struct.pack('<f', divisor))[0]
        got = L.arith_recip(d)
        c.check(got == literal, '1/%g: the literal at %s is %08x, the helper rounds to %08x' % (divisor, where, literal, got))
        for x in float_inputs(3000, 934):
            want = o.call(addr, floats=[x, literal])[2]
            got = L.arith_mul_recip(x, d)
            c.check(same_float(got, want), 'x %08x / %g: original vmul %08x ours %08x' % (x, divisor, want, got))


MAC = [(0xEE000A81, 'vmla.f32 s0, s1, s2 (0x0051D070)'), (0xEE000AC1, 'vmls.f32 s0, s1, s2'),
       (0xEE100A81, 'vnmls.f32 s0, s1, s2')]


@test('arith_vfp_mac', sources=SRC)
def vfp_mac(c):
    """The multiply-accumulate family, two roundings (product, then sum), against the instructions: special values and random
    ones, plus products that land near the accumulator, where a fused form would round differently."""
    o, L = arm_original.original(), ar.lib()
    xs = float_inputs(200, 935)
    rng = random.Random(936)
    triples = [(rng.choice(xs), rng.choice(xs), rng.choice(xs)) for _ in range(3000)]
    for _ in range(1000):
        n, m = rng.uniform(-8, 8), rng.uniform(-8, 8)
        p = struct.unpack('<f', struct.pack('<f', n * m))[0]
        d = -p * (1 + rng.uniform(-1e-6, 1e-6))
        triples.append(tuple(struct.unpack('<I', struct.pack('<f', v))[0] for v in (d, n, m)))
    for kind, (word, what) in enumerate(MAC):
        addr = o.stub([word, MOV_R0_S0, BX_LR], slot=50 + kind)
        for d, n, m in triples:
            want = o.call(addr, floats=[d, n, m])[0]
            got = L.arith_vfp_mac(kind, d, n, m)
            c.check(same_float(got, want), '%s with s0 %08x s1 %08x s2 %08x: original %08x ours %08x' % (what, d, n, m, want, got))
