"""Hand ports of upstream's functions whose arithmetic clang builds differently from armcc (ALBW-98; docs/arm-arithmetic.md, "What
armcc emitted"; shared/hand_ported.tsv): shifts by a register and floats cut to 16 bits, and one that clears a flag of a
game global (ALBW-103). Each runs as the original code in Unicorn
and as ours (tests/assets/leaf_cli.cpp) on the same registers and bytes, compared bit for bit, with cases drawn at each pattern's
edge (shift amounts of 32 and up, and of 256 and up, where only the low byte counts; seconds that leave 16 bits), and every
instruction and both outcomes of every condition reached (tests/leaf/leaf_run.py)."""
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
TIMES = ['src/game/player/frame_times.h', 'src/game/player/frame_times.cpp'] + ARITH
FLAGS = ['src/game/common/bit_flags.h', 'src/game/common/bit_flags.cpp'] + ARITH
GLOBAL_FLAGS = FLAGS + ['src/game/globals/globals.h', 'src/game/globals/globals.cpp']
REPEAT = ['src/game/input/button_repeat.h', 'src/game/input/button_repeat.cpp'] + ARITH
SLOTS = ['src/game/enemies/point_slots.h', 'src/game/enemies/point_slots.cpp'] + ARITH
ME = ['tests/differential/test_hand_ports.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h']

# shift amounts: every one up to 300, where the shift leaves the word (32) and where only the low byte counts (256), and words
# whose low byte is small
AMOUNTS = list(range(0, 301)) + [0x3FF, 0x400, 0x401, 0x420, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFF00,
                                 0xFFFFFF01, 0xFFFFFF1F, 0xFFFFFF20, 0xFFFFFFFE, 0xFFFFFFFF]


def rbytes(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def with_word(buf, at, v):
    b = bytearray(buf)
    struct.pack_into('<I', b, at, v & 0xFFFFFFFF)
    return bytes(b)


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def frames_values(rng, n):
    """Frame counts at the edges of the 16-bit seconds (32,768 s = 1,966,080 frames, and its multiples) and of whole seconds and
    minutes, then random ones of every width."""
    out = [0, 1, 59, 60, 61, 3599, 3600, 3601, 215999, 216000, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x00FFFFFF, 0x01000000,
           0x01000001, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF]
    for k in range(1, 6):
        out += [k * 1966080 + d for d in (-61, -60, -1, 0, 1, 59, 60)]
    out += [rng.getrandbits(rng.choice([8, 12, 16, 20, 24, 28, 32])) for _ in range(n)]
    return out


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


RECIP_60 = struct.unpack('<f', struct.pack('<I', 0x3C888889))[0]     # the literal at 0x00523A14


def minute_parts(n, rng):
    """Frame counts whose whole minutes differ between (u32)(f32)v / 60 and (u32)((f32)v x f32(1/60)) (each rounded to a float),
    then / 60: the cases the reciprocal is there for. Searched near whole minutes (multiples of 3,600 frames), from a fixed seed."""
    out = []
    while len(out) < n:
        k = rng.getrandbits(rng.choice([8, 12, 16, 20]))
        v = (k * 3600 + rng.randrange(-4, 5)) & 0xFFFFFFFF
        fv = f32(float(v))
        if int(f32(fv / 60.0)) // 60 != int(f32(fv * RECIP_60)) // 60:
            out.append(v)
    return out


def one_word_cases(rng, at, size, n=300):
    return [{'ints': [0], 'bufs': [with_word(rbytes(rng, size), at, v)], 'ptr_regs': [0]} for v in frames_values(rng, n)]


@test('hand_frame_whole_seconds', sources=TIMES + ME)
def whole_seconds(c):
    """0x005237A8, 0x00523934 (+0x2D8), 0x00523910 (+0x10), 0x00523860 (+0x2DC, 0xFFFFFFFF none): frames x (1/60), vcvt.s32.f32
    then sxth."""
    rng = random.Random(980)
    for addr, name, at, size in ((0x5237A8, 'frame_count_whole_seconds', 0x2D8, 36),
                                 (0x523934, 'frame_count_whole_seconds_again', 0x2D8, 36),
                                 (0x523910, 'frame_record0_whole_seconds', 0x10, 36),
                                 (0x523860, 'second_count_whole_seconds', 0x2DC, 52)):
        leaf_run.run(c, addr, name, TIMES, one_word_cases(rng, at, 0x2E0), regs=('r0',), size=size)


@test('hand_frame_record_minutes', sources=TIMES + ME)
def record_minutes(c):
    """0x005239DC: the i-th frame count's whole minutes, (u32)(frames x the reciprocal of 60) / 60, and 0 out of the table."""
    rng = random.Random(981)
    cases = []
    for v in frames_values(rng, 300) + minute_parts(60, rng):
        i = rng.randrange(0, 9)
        cases.append({'ints': [0, i], 'bufs': [with_word(rbytes(rng, 0x40), 0x10 + 4 * i, v)], 'ptr_regs': [0]})
    for i in [9, 10, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]:
        cases.append({'ints': [0, i], 'bufs': [rbytes(rng, 0x40)], 'ptr_regs': [0]})
    leaf_run.run(c, 0x5239DC, 'frame_record_minutes', TIMES, cases, regs=('r0',), size=64)


@test('hand_frame_record_flags', sources=TIMES + ME)
def record_flags(c):
    """0x00171888 (store and mark), 0x00523774 (marked?), 0x0017247C (set a flag of +0x35), 0x00523ABC (flag of +0x35?): every shift
    amount up to 300 and the wide ones, over random flag bytes."""
    rng = random.Random(982)
    set_cases = [{'ints': [0, n, rng.getrandbits(32)], 'bufs': [rbytes(rng, 0x40)], 'ptr_regs': [0]} for n in AMOUNTS]
    leaf_run.run(c, 0x171888, 'set_frame_record', TIMES, set_cases, regs=(), size=64)
    flag_cases = [{'ints': [0, n], 'bufs': [rbytes(rng, 0x40)], 'ptr_regs': [0]} for n in AMOUNTS for _ in range(2)]
    leaf_run.run(c, 0x17247C, 'set_record_flag', TIMES, flag_cases, regs=(), size=28)
    # n - 8 of 0x100 is a shift by 0 (bit 0 of +0x36): n 0x108 and its kin
    ask = [{'ints': [0, n], 'bufs': [rbytes(rng, 0x40)], 'ptr_regs': [0]} for n in AMOUNTS + [0x107, 0x108, 0x109, 0x127, 0x128]
           for _ in range(2)]
    ask += [{'ints': [0, n], 'bufs': [bytes(0x40)], 'ptr_regs': [0]} for n in (0, 7, 8, 15)]
    leaf_run.run(c, 0x523774, 'frame_record_marked', TIMES, ask, regs=('r0',), size=52)
    ask = [{'ints': [0, n], 'bufs': [rbytes(rng, 0x40)], 'ptr_regs': [0]} for n in AMOUNTS for _ in range(2)]
    ask += [{'ints': [0, n], 'bufs': [bytes(0x40)], 'ptr_regs': [0]} for n in (0, 7)]
    leaf_run.run(c, 0x523ABC, 'record_flag', TIMES, ask, regs=('r0',), size=20)


@test('hand_flag_of_96', sources=FLAGS + ME)
def flag_of_96(c):
    """0x00259CC4: every flag 0-63, -1 (all), and the values that leave the set, over random words."""
    rng = random.Random(983)
    vals = list(range(-3, 100)) + [0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFC0, 0xFFFFFFFE, 0x100, 0x120]
    cases = [{'ints': [0, v & 0xFFFFFFFF], 'bufs': [rbytes(rng, 0x68)], 'ptr_regs': [0]} for v in vals for _ in range(2)]
    # the source's branch for flags of 64 and up: bit is 0-63 there, so the signed compare is always less
    waive = [(0x259CD8, 'failed'), (0x259CDC, 'run'), (0x259CE0, 'run'), (0x259CE4, 'run'), (0x259CE8, 'run')]
    leaf_run.run(c, 0x259CC4, 'set_flag_of_96', FLAGS, cases, regs=(), size=100, waive=waive)


@test('hand_flag_sets', sources=FLAGS + ME)
def flag_sets(c):
    """0x0052A05C, 0x0052A1B4, 0x00584A80 (a bit of a 256-bit set; past it, the words after it) and 0x0054D758 (the mask bit an
    item's 16-bit value names)."""
    rng = random.Random(984)
    for addr, name, at in ((0x52A05C, 'flag_on_at_11c', 0x11C), (0x52A1B4, 'flag_on_at_13c', 0x13C), (0x584A80, 'flag_on_at_48', 0x48)):
        idx = list(range(0, 300)) + [rng.randrange(0, 0x800) for _ in range(100)] + [0x7FF, 0x7E0, 0x7DF]
        cases = [{'ints': [0, i], 'bufs': [rbytes(rng, at + 0x100)], 'ptr_regs': [0]} for i in idx]
        cases += [{'ints': [0, i], 'bufs': [bytes(at + 0x100)], 'ptr_regs': [0]} for i in (0, 31, 32)]
        leaf_run.run(c, addr, name, FLAGS, cases, regs=('r0',), size=32)
    idx = list(range(0, 70)) + [0xFF, 0x100, 0x11F, 0x120, 0xFFE0, 0xFFFF] + [rng.getrandbits(16) for _ in range(100)]
    cases = []
    for i in idx:
        item = bytearray(rbytes(rng, 0x24))
        struct.pack_into('<H', item, 0x20, i)
        cases.append({'ints': [0, 0], 'bufs': [rbytes(rng, 12), bytes(item)], 'ptr_regs': [0, 1]})
        cases.append({'ints': [0, 0], 'bufs': [with_word(bytes(12), 8, 1 << (i & 31)), bytes(item)], 'ptr_regs': [0, 1]})
    leaf_run.run(c, 0x54D758, 'mask_bit_clear', FLAGS, cases, regs=('r0',), size=32)


@test('hand_flag_of_16', sources=GLOBAL_FLAGS + ME)
def flag_of_16(c):
    """0x003CD95C: turns off flag n of the sixteen in the global 0x0071612C, for every n up to 300 and the values where only the
    low byte of the shift counts, over random and full flag words; the global is compared after the call, and the result must
    be the argument."""
    rng = random.Random(985)
    saved = []

    def pre(o, cs):
        if not saved:
            saved.append(o.read(0x71612C, 2))
        o.write(0x71612C, struct.pack('<H', cs['ints'][1] & 0xFFFF))

    def post(o, cs, out):
        out['r1'] = struct.unpack('<H', o.read(0x71612C, 2))[0]
        out['r0'] = 1 if out['r0'] == out['in'][0] else 0
        o.write(0x71612C, saved[0])

    cases = []
    for n in AMOUNTS:
        for g in (0xFFFF, 0, rng.getrandbits(16), 1 << (n & 15)):
            cases.append({'ints': [0, g], 'bufs': [struct.pack('<I', n & 0xFFFFFFFF)], 'ptr_regs': [0]})
    leaf_run.run(c, 0x3CD95C, 'clear_flag_0071612C', GLOBAL_FLAGS, cases, regs=('r0', 'r1'), size=52, pre=pre, post=post)


@test('hand_button_repeat', sources=REPEAT + ME)
def button_repeat(c):
    """0x0048F4A4: counts of none, up to the 32 the tables hold, past 32 (no bit matches) and past 256 (the shift's amount wraps
    and the bytes past the tables are written, as the original does)."""
    rng = random.Random(985)
    counts = [0, 1, 2, 31, 32, 33, 64, 255, 256, 257, 270, 288, 300, -1, -300, 0x80000000]
    cases = []
    for n in counts:
        for mask in (0, 1, 0x80000000, 0xFFFFFFFF, 0x55555555, rng.getrandbits(32), rng.getrandbits(32)):
            buf = with_word(rbytes(rng, 0x300), 0xF8, n)
            cases.append({'ints': [0, mask, rng.getrandbits(8), rng.getrandbits(8)], 'bufs': [buf], 'ptr_regs': [0]})
    leaf_run.run(c, 0x48F4A4, 'set_button_repeat', REPEAT, cases, regs=(), size=64)


@test('hand_point_slot', sources=SLOTS + ME)
def point_slot(c):
    """0x004F8864: both slots, flag bits of index 0-300 and the wide ones (from 8 outside the byte, from 32 none, from 256 again),
    and a position that sits in the slot being written (read after the value is stored)."""
    rng = random.Random(986)
    fl = float_inputs(60, 987)
    cases = []
    for n in AMOUNTS:
        cases.append({'ints': [0, 0, n], 'floats': [rng.choice(fl)], 'bufs': [rbytes(rng, 0x770), rbytes(rng, 12)], 'ptr_regs': [0, 1]})
    for n in (0, 1, 2, 3):
        for off in (0x748, 0x74C, 0x758, 0x75C, 0x744):
            cases.append({'ints': [0, 0, n], 'floats': [bits(rng.uniform(-9, 9))], 'bufs': [rbytes(rng, 0x770), b''],
                          'ptr_regs': [0, 1], 'alias': {1: (0, off)}})
    leaf_run.run(c, 0x4F8864, 'set_point_slot', SLOTS, cases, regs=(), size=52)
