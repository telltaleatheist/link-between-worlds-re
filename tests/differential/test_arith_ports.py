"""Hand ports of upstream's functions whose arithmetic clang builds differently from armcc (docs/arm-arithmetic.md, "What armcc
emitted"): a register shift, a float cut to 16 bits, a division made a reciprocal multiply, a sum armcc reordered. Each runs as the
original code in Unicorn and as ours (tests/assets/leaf_cli.cpp) on the same registers and bytes, compared bit for bit, with cases
drawn where the plain C reading and armcc's code part, and every instruction and both outcomes of every condition reached
(tests/leaf/leaf_run.py)."""
import importlib.util
import os
import random
import struct


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import float_inputs, test

ARITH = ['src/crt/arm_arith.h']
BITS = ['src/game/common/bit_count.h', 'src/game/common/bit_count.cpp'] + ARITH
MOTION = ['src/game/engine/step_motion.h', 'src/game/engine/step_motion.cpp']
TIMES = ['src/game/player/frame_times.h', 'src/game/player/frame_times.cpp'] + ARITH
ME = ['tests/differential/test_arith_ports.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h']

INT_EDGES = [0, 1, 2, 3, 0x1F, 0x20, 0x21, 0x3F, 0x7F, 0x80, 0xFF, 0x100, 0x101, 0x120, 0xFFFF, 0x7FFFFFFF, 0x80000000,
             0xFFFFFFFF, 0xFFFFFFE0, 0x55555555, 0xAAAAAAAA]


def f32(bits):
    return struct.unpack('<f', struct.pack('<I', bits & 0xFFFFFFFF))[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def round_f32(x):
    return f32(bits(x))


RECIP_60 = f32(0x3C888889)      # the literal at 0x00523A5C and 0x00523C00


def recip_parts(n, rng):
    """Frame counts whose whole seconds differ between (f32)v / 60 and (f32)v * f32(1/60) (each rounded to a float), the
    cases the reciprocal is there for; found by search, from a fixed seed."""
    out = []
    while len(out) < n:
        v = rng.getrandbits(rng.choice([12, 20, 26, 32]))
        fv = round_f32(float(v))
        if int(round_f32(fv / 60.0)) != int(round_f32(fv * RECIP_60)):
            out.append(v)
    return out


@test('arith_count_bits_through', sources=BITS + ME)
def count_bits(c):
    rng = random.Random(931)
    shifts = list(range(0, 70)) + [0xFF, 0x100, 0x101, 0x11F, 0x120, 0xFFFFFFFF, 0xFFFFFFE0, 0x80000000, 0x80000020]
    cases = [{'ints': [rng.choice(INT_EDGES + [rng.getrandbits(32)]), n]} for n in shifts for _ in range(6)]
    cases += [{'ints': [rng.getrandbits(32), rng.getrandbits(32)]} for _ in range(300)]
    leaf_run.run(c, 0x48ACAC, 'count_bits_through', BITS, cases, regs=('r0',), size=88)


@test('arith_start_speed_to_reach', sources=MOTION + ME)
def start_speed(c):
    rng = random.Random(932)
    fl = float_inputs(120, 933)
    counts = list(range(0, 40)) + [63, 64, 100, 101, 255, 256, 999, 1000, 1001, 4095, 4096]
    cases = []
    for n in counts:
        for _ in range(8):
            cases.append({'ints': [n], 'floats': [rng.choice(fl), rng.choice(fl), rng.choice(fl)]})
        for _ in range(8):      # ordinary values, where only the order of the sums can tell the two apart
            cases.append({'ints': [n], 'floats': [bits(rng.uniform(-4, 4)), bits(rng.uniform(-500, 500)), bits(rng.uniform(-500, 500))]})
    leaf_run.run(c, 0x4F8184, 'start_speed_to_reach', MOTION, cases, regs=('s0',), size=96)


def frames_buf(at, v, size):
    b = bytearray(size)
    struct.pack_into('<I', b, at, v & 0xFFFFFFFF)
    return bytes(b)


FRAME_EDGES = [0, 1, 59, 60, 61, 3599, 3600, 3601, 215999, 216000, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000,
               0xFFFFFFFF, 0xFFFFFF80, 0x00FFFFFF, 0x01000000, 0x01000001, 19660, 19661, 1179647, 1179648]


@test('arith_frame_count_hundredths', sources=TIMES + ME)
def hundredths(c):
    rng = random.Random(934)
    vals = FRAME_EDGES + [rng.getrandbits(rng.choice([8, 16, 20, 24, 32])) for _ in range(400)]
    # around where frames x 100 / 60 leaves the 16 bits (19,660.8 frames) and wraps them again
    vals += [k * 19661 + d for k in range(1, 40) for d in (-1, 0, 1)]
    cases = [{'ints': [0], 'bufs': [frames_buf(0x2D8, v, 0x2DC)], 'ptr_regs': [0]} for v in vals]
    leaf_run.run(c, 0x523894, 'frame_count_hundredths', TIMES, cases, regs=('r0',), size=80)


@test('arith_frame_record_seconds', sources=TIMES + ME)
def record_seconds(c):
    rng = random.Random(935)
    vals = FRAME_EDGES + recip_parts(120, rng) + [rng.getrandbits(32) for _ in range(100)]
    cases = []
    for v in vals:
        i = rng.randrange(0, 9)
        cases.append({'ints': [0, i], 'bufs': [frames_buf(0x10 + 4 * i, v, 0x40)], 'ptr_regs': [0]})
    for i in [9, 10, 11, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]:     # out of the table: the count is 0
        cases.append({'ints': [0, i], 'bufs': [bytes(rng.getrandbits(8) for _ in range(0x40))], 'ptr_regs': [0]})
    leaf_run.run(c, 0x523A1C, 'frame_record_seconds', TIMES, cases, regs=('r0',), size=72)


@test('arith_frame_count_seconds', sources=TIMES + ME)
def count_seconds(c):
    rng = random.Random(936)
    vals = FRAME_EDGES + recip_parts(120, rng) + [rng.getrandbits(32) for _ in range(100)]
    cases = [{'ints': [0], 'bufs': [frames_buf(0x2D8, v, 0x2DC)], 'ptr_regs': [0]} for v in vals]
    leaf_run.run(c, 0x523BD0, 'frame_count_seconds', TIMES, cases, regs=('r0',), size=56)
