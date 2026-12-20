"""The sound library's arithmetic (src/platform/audio/seq_math): the pitch to rate conversion (USA 004139B0), the decibel gain table
(00413ADC), the pan curves (004138A8, 00413BA4) and the mix matrix (00414038), the low frequency oscillator (0056F090, 0041D698), the
exact tick clock (0041B66C) and a track's push to its channels (00417200, with the byte sweeps in it), each run as the original code in
Unicorn and as our function on the same inputs, compared bit for bit (a number that is not a number only has to be one on both
sides). The tables come from the player's own code.bin, never from the repo. Sweeps cover the edges (zero, one, the limits of a
byte, out of range) and random inputs with a fixed seed."""
import random
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT
SRC = ['src/platform/audio/seq_math.h', 'src/platform/audio/seq_math.cpp', 'tests/assets/seq_math_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/game_sine.h',
       'src/crt/arm_float.h', 'src/crt/arm_arith.h']
ME = ['tests/differential/test_seq_math.py']
_exe = []

MODE_ADDR = 0x7A3AA8 + 1
CURVE_TABLE = 0x7A3578
CURVE_FUNCS = [0x41376C, 0x413708, 0x413768, 0x4136EC, 0x4136CC]
RNG = 0x7164D8


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('seq_math_cli.exe' if sys.platform == 'win32' else 'seq_math_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-ffp-contract=off', '-fno-fast-math', '-Wall', str(ROOT / SRC[2]), str(ROOT / SRC[1]), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('seq_math_cli did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def fl(b):
    return struct.unpack('<f', struct.pack('<I', b))[0]


def same(a, b):
    """Two float bit patterns are the same number, or both not a number."""
    if a == b:
        return True
    return (a & 0x7F800000) == 0x7F800000 and (a & 0x7FFFFF) and (b & 0x7F800000) == 0x7F800000 and (b & 0x7FFFFF)


def ours(cmd, lines):
    text = ''.join(lines)
    r = subprocess.run([str(exe()), cmd, str(arm_original.code_bin_path())], input=text, capture_output=True, text=True, timeout=300)
    if r.returncode:
        raise RuntimeError('seq_math_cli %s failed (%d): %s' % (cmd, r.returncode, r.stderr[-500:]))
    return [line.split() for line in r.stdout.splitlines()]


def special_floats():
    v = [0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, -2.0, 1e-9, -1e-9, 3.0, 100.0, -100.0, 1e30, -1e30, float('inf'), float('-inf'), float('nan')]
    return v


# ---- pitch --------------------------------------------------------------------------------------------------------------------------

@test('seq_pitch_ratio', sources=SRC + ME)
def pitch(c):
    o = arm_original.original()
    rng = random.Random(3)
    xs = list(range(-9000, 9000, 5)) + [-3073, -3072, -3071, -1, 0, 1, 255, 256, 3071, 3072, 3073, 6143, 6144, -6144, -6145, 1 << 20, -(1 << 20),
                                        (1 << 22) - 1, -(1 << 22)]
    xs += [rng.randrange(-(1 << 22), 1 << 22) for _ in range(800)]
    got = ours('pitch', ['%x\n' % (x & 0xFFFFFFFF) for x in xs])
    c.check(len(got) == len(xs), 'ours answered %d of %d' % (len(got), len(xs)))
    for x, g in zip(xs, got):
        want = o.call(0x4139B0, [x & 0xFFFFFFFF])[2]
        c.check(int(g[0], 16) == want, 'pitch %d: original %08x ours %s' % (x, want, g[0]))


@test('seq_pitch_tables', sources=SRC + ME)
def pitch_tables(c):
    # the two tables the original multiplies by (0x6BB440, 0x6BB470) are what our generated ones give, every entry
    o = arm_original.original()
    semi = struct.unpack('<12I', o.read(0x6BB440, 48))
    fine = struct.unpack('<256I', o.read(0x6BB470, 1024))
    got = ours('pitch', ['%x\n' % x for x in [256 * i for i in range(12)] + list(range(256))])
    for i in range(12):
        c.check(int(got[i][0], 16) == semi[i], 'semitone %d: original %08x ours %s' % (i, semi[i], got[i][0]))
    for j in range(256):
        c.check(int(got[12 + j][0], 16) == fine[j], 'fine %d: original %08x ours %s' % (j, fine[j], got[12 + j][0]))


# ---- decibels -----------------------------------------------------------------------------------------------------------------------

@test('seq_db_gain', sources=SRC + ME)
def db_gain(c):
    o = arm_original.original()
    rng = random.Random(4)
    xs = special_floats() + [i / 10.0 for i in range(-950, 70)] + [i / 20.0 for i in range(-1900, 140, 3)] + [-90.4, -90.39, -90.41, 6.0, 6.01, 5.99, 0.05, -0.05]
    xs += [rng.uniform(-100, 10) for _ in range(600)]
    got = ours('db', ['%08x\n' % bits(x) for x in xs])
    c.check(len(got) == len(xs), 'ours answered %d of %d' % (len(got), len(xs)))
    for x, g in zip(xs, got):
        want = o.call(0x413ADC, [], [bits(x)])[2]
        c.check(same(int(g[0], 16), want), 'db %r: original %08x ours %s' % (x, want, g[0]))


# ---- pan curves ---------------------------------------------------------------------------------------------------------------------

CURVES = [(0, 0, 0), (0, 1, 0), (0, 1, 1), (1, 0, 0), (1, 1, 0), (1, 1, 1), (2, 0, 0), (2, 1, 0), (2, 1, 1)]


def pan_values(rng):
    v = special_floats() + [i / 256.0 * 2 - 1 for i in range(0, 257)] + [i / 64.0 - 1.5 for i in range(0, 200, 3)] + [1.0000001, -1.0000001, 0.9999999]
    v += [rng.uniform(-1.3, 2.4) for _ in range(300)]
    return v


@test('seq_pan_curves', sources=SRC + ME)
def pan_curves(c):
    o = arm_original.original()
    rng = random.Random(5)
    vals = pan_values(rng)
    cases = []
    for b in range(9):
        for mode in (0, 1, 2):
            for b23 in (0, 1):
                for x in vals[::3] if mode != 1 or b23 else vals:
                    cases.append((b, b23, mode, x))
    got = ours('pan', ['%x %x %x %08x\n' % (b, b23, mode, bits(x)) for b, b23, mode, x in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    buf = o.alloc(8)
    for (b, b23, mode, x), g in zip(cases, got):
        s, n, w = CURVES[b]
        o.write(buf, bytes([s, n, w, b23]))
        o.write(MODE_ADDR, bytes([mode]))
        want = o.call(0x4138A8, [buf], [bits(x)])[2]
        c.check(same(int(g[0], 16), want), 'pan curve %d byte23 %d mode %d pan %r: original %08x ours %s' % (b, b23, mode, x, want, g[0]))


@test('seq_rear_curves', sources=SRC + ME)
def rear_curves(c):
    o = arm_original.original()
    rng = random.Random(6)
    vals = special_floats() + [i / 128.0 for i in range(-20, 280)] + [rng.uniform(-0.5, 2.5) for _ in range(300)]
    cases = [(b, x) for b in range(9) for x in vals]
    got = ours('rear', ['%x 0 %08x\n' % (b, bits(x)) for b, x in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    buf = o.alloc(8)
    for (b, x), g in zip(cases, got):
        s, n, w = CURVES[b]
        o.write(buf, bytes([s, n, w, 0]))
        want = o.call(0x413BA4, [buf], [bits(x)])[2]
        c.check(same(int(g[0], 16), want), 'rear curve %d at %r: original %08x ours %s' % (b, x, want, g[0]))


@test('seq_mix_matrix', sources=SRC + ME)
def mix_matrix(c):
    o = arm_original.original()
    rng = random.Random(7)
    vals = special_floats() + [rng.uniform(-1.5, 2.5) for _ in range(50)] + [i / 8.0 - 1 for i in range(0, 17)]
    sends = special_floats() + [rng.uniform(-0.5, 1.5) for _ in range(30)]
    cases = []
    for _ in range(4000):
        cases.append((rng.choice([0, 1, 1, 2, 2, 3]), rng.choice([0, 1, 1, 2]), rng.randrange(10), rng.randrange(2), rng.randrange(3), rng.randrange(3),
                      rng.choice(vals), rng.choice(vals), rng.choice(sends), rng.choice(sends), rng.choice(sends)))
    got = ours('mix', ['%x %x %x %x %x %x %08x %08x %08x %08x %08x\n' % (ch, st, cb, b23, mode, idx, bits(p), bits(sp), bits(m), bits(a), bits(b))
                       for ch, st, cb, b23, mode, idx, p, sp, m, a, b in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    obj = o.alloc(0x60)
    out = o.alloc(64)
    for case, g in zip(cases, got):
        ch, st, cb, b23, mode, idx, p, sp, m, a, b = case
        o.write(obj, b'\x00' * 0x60)
        o.write(obj + 8, struct.pack('<i', ch))
        o.write(obj + 0x23, bytes([b23]))
        o.write(obj + 0x2C, bytes([st, cb]))
        o.write(obj + 0x30, struct.pack('<2f', p, sp) if True else b'')
        o.write(obj + 0x44, struct.pack('<3f', m, a, b))
        o.write(MODE_ADDR, bytes([mode]))
        o.write(out, b'\x00' * 48)
        o.call(0x414038, [obj, idx, out])
        want = struct.unpack('<12I', o.read(out, 48))
        ok = all(same(int(g[i], 16), want[i]) for i in range(12))
        c.check(ok, 'mix %r: original %s ours %s' % (case, ' '.join('%08x' % w for w in want), ' '.join(g)))


# ---- the LFO ------------------------------------------------------------------------------------------------------------------------

def lfo_cases(rng, n, steps):
    cases = []
    for _ in range(n):
        depth = rng.choice([0.0, 1.0, 0.0078125 * rng.randrange(1, 128), rng.uniform(-2, 2)])
        speed = rng.choice([0.0, 6.25, 0.390625 * rng.randrange(0, 256), rng.uniform(-1, 30)])
        delay = rng.choice([0, 0, 5, 50, rng.randrange(0, 2000)])
        rng_ = rng.choice([0, 1, 1, 2, 127, 255])
        curve = rng.randrange(0, 7)
        phase = rng.choice([0, 0, 1, 64, 127, 200])
        counter = rng.choice([0, 0, delay, delay + 1, rng.randrange(0, 2500)])
        acc = rng.choice([0.0, 0.25, 0.5, 0.75, 0.999, rng.uniform(0, 1)])
        cached = rng.choice([1.0, 0.0, rng.uniform(0, 1)])
        started = rng.randrange(2)
        wrapped = rng.randrange(2)
        extra = rng.choice([5, 5, 5, 1, 0, 17, 1000, 100000]) if steps else rng.choice([0x12345678, 0, 0xFFFFFFFF, rng.getrandbits(32)])
        cases.append((depth, speed, delay, rng_, curve, phase, counter, acc, cached, started, wrapped, extra))
    return cases


def write_lfo(o, ptr, cs):
    depth, speed, delay, rng_, curve, phase, counter, acc, cached, started, wrapped = cs[:11]
    o.write(ptr, b'\x00' * 0x20)
    o.write(ptr, struct.pack('<2fI', depth, speed, delay))
    o.write(ptr + 0xC, bytes([rng_, curve, phase, 0]))
    o.write(ptr + 0x10, struct.pack('<I2f', counter, acc, cached))
    o.write(ptr + 0x1C, bytes([started, wrapped]))
    for i, f in enumerate(CURVE_FUNCS):
        o.write(CURVE_TABLE + 4 * i, struct.pack('<I', f))
    o.write(CURVE_TABLE + 20, struct.pack('<4I', 0, 0, 0, 0))


def hexline(cs):
    out = []
    for i, v in enumerate(cs):
        if i in (0, 1, 7, 8):
            out.append('%08x' % bits(v))
        else:
            out.append('%x' % (v & 0xFFFFFFFF))
    return ' '.join(out) + '\n'


@test('seq_lfo_step', sources=SRC + ME)
def lfo_step(c):
    o = arm_original.original()
    rng = random.Random(8)
    cases = lfo_cases(rng, 3000, True)
    got = ours('lfo_step', [hexline(cs) for cs in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    ptr = o.alloc(0x40)
    for cs, g in zip(cases, got):
        write_lfo(o, ptr, cs)
        o.call(0x41D698, [ptr, cs[11]])
        raw = o.read(ptr, 0x20)
        counter, acc, cached = struct.unpack_from('<I2I', raw, 0x10)
        started, wrapped = raw[0x1C], raw[0x1D]
        want = [counter, acc, cached, started, wrapped]
        have = [int(g[0], 16), int(g[1], 16), int(g[2], 16), int(g[3]), int(g[4])]
        ok = have[0] == want[0] and same(have[1], want[1]) and have[2] == want[2] and have[3] == want[3] and have[4] == want[4]
        c.check(ok, 'lfo step %r: original %s ours %s' % (cs, ['%x' % w for w in want], g))


@test('seq_lfo_value', sources=SRC + ME)
def lfo_value(c):
    o = arm_original.original()
    rng = random.Random(9)
    cases = lfo_cases(rng, 3000, False)
    got = ours('lfo_value', [hexline(cs) for cs in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    ptr = o.alloc(0x40)
    for cs, g in zip(cases, got):
        write_lfo(o, ptr, cs)
        o.write(RNG, struct.pack('<I', cs[11]))
        want = o.call(0x56F090, [ptr])[2]
        cached = struct.unpack('<I', o.read(ptr + 0x18, 4))[0]
        state = struct.unpack('<I', o.read(RNG, 4))[0]
        ok = same(int(g[0], 16), want) and int(g[1], 16) == cached and int(g[2], 16) == state
        c.check(ok, 'lfo value %r: original %08x cached %08x rng %08x ours %s' % (cs, want, cached, state, g))


# ---- the clock ----------------------------------------------------------------------------------------------------------------------

@test('seq_tick_clock', sources=SRC + ME)
def tick_clock(c):
    o = arm_original.original()
    rng = random.Random(10)
    cases = []
    for _ in range(600):
        cases.append((rng.choice([48, 48, 1, 24, 96, 255, rng.randrange(0, 256)]), rng.choice([120, 120, 60, 240, 1, 1023, rng.randrange(0, 1100)]),
                      rng.choice([1.0, 1.0, 0.5, 2.0, 0.25, 4.0, rng.uniform(0.05, 5.0)]), rng.choice([0.0, 0.0, 0.3, 0.99, 1.0, 1.5, rng.uniform(0, 2)])))
    got = ours('clock', ['%x %x %08x %08x\n' % (tb, tempo, bits(ratio), bits(carry)) for tb, tempo, ratio, carry in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    # stand-ins for the two per-track calls (the channel tick and the track tick) so a frame's ticks can be counted: they return
    # at once, the track tick with zero (not finished)
    saved = {a: o.read(a, 8) for a in (0x417614, 0x416FB4)}
    o.write(0x417614, struct.pack('<I', 0xE12FFF1E))
    o.write(0x416FB4, struct.pack('<2I', 0xE3A00000, 0xE12FFF1E))
    try:
        player = o.alloc(0x200)
        track = o.alloc(0x40)
        for (tb, tempo, ratio, carry), g in zip(cases, got):
            o.write(player, b'\x00' * 0x200)
            o.write(track, b'\x00' * 0x40)
            o.write(track + 5, bytes([1]))
            o.write(player + 0x75, bytes([tb]))
            o.write(player + 0x76, struct.pack('<H', tempo))
            o.write(player + 0x64, struct.pack('<f', ratio))
            o.write(player + 0x68, struct.pack('<f', carry))
            o.write(player + 0x90, struct.pack('<I', track))
            o.call(0x41B66C, [player])
            ticks = struct.unpack('<I', o.read(player + 0xF0, 4))[0]
            cbits = struct.unpack('<I', o.read(player + 0x68, 4))[0]
            ok = ticks == int(g[0]) and same(cbits, int(g[1], 16))
            c.check(ok, 'clock timebase %d tempo %d ratio %r carry %r: original %d ticks carry %08x ours %s' % (tb, tempo, ratio, carry, ticks, cbits, g))
    finally:
        for a, b in saved.items():
            o.write(a, b)


# ---- a track's push, with the sweeps -------------------------------------------------------------------------------------------------

def sweeps(rng, signed):
    s = rng.randrange(256)
    t = rng.randrange(256)
    d = rng.choice([0, 1, 5, 10, 100, 1000, 32767, -1, -5, rng.randrange(-32768, 32768)])
    e = rng.choice([0, 0, 1, 4, 5, 9, 10, 99, 100, 101, 999, 1000, 32767, -1, rng.randrange(0, 33000)])
    return [s, t, d, e & 0xFFFF if e >= 0 else e & 0xFFFF]


def sweep_ok(d, e):
    # the sweeps the game forms: the elapsed time never negative, the duration whatever the command gave
    return True


@test('seq_track_push', sources=SRC + ME)
def track_push(c):
    o = arm_original.original()
    rng = random.Random(11)
    fl_ = [1.0, 0.0, 0.5, -0.5, 2.0, 1.5, rng.uniform(0, 1), rng.uniform(-1, 1), 0.0078125]
    cases = []
    for _ in range(3000):
        row = []
        row += [bits(rng.choice(fl_)) for _ in range(5)]
        for _k in range(5):
            row += sweeps(rng, _k >= 2)
        row += [rng.choice([2, 0, 12, 127, 255]), rng.choice([0x7F, 0, 1, 64, 255]), rng.choice([0, 0, 1, 127, 255]), rng.choice([0, 0, 1, 127, 255])]
        row += [bits(rng.choice(fl_)), bits(rng.choice(fl_)), rng.choice([0, 1, 2, 0xFF, 0x7F, 0x80])]
        row += [bits(rng.choice(fl_)) for _ in range(8)]
        row += [bits(rng.choice(fl_)), bits(rng.choice(fl_)), rng.choice([0xFF, 0xFF, 0, 1, 2, 0x7F])]
        row += sweeps(rng, False)
        cases.append(row)
    got = ours('push', [' '.join('%x' % (v & 0xFFFFFFFF) for v in row) + '\n' for row in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    track, player, chan = o.alloc(0x200), o.alloc(0x100), o.alloc(0x200)
    for row, g in zip(cases, got):
        o.write(track, b'\x00' * 0x200)
        o.write(player, b'\x00' * 0x100)
        o.write(chan, b'\x00' * 0x200)
        o.write(track + 5, bytes([1]))
        o.write(track + 0x12C, struct.pack('<2I', player, chan))
        o.write(track + 8, struct.pack('<2f', fl(row[0]), fl(row[1])))
        o.write(track + 0x10, struct.pack('<2f', fl(row[2]), fl(row[3])))
        o.write(track + 0x18, struct.pack('<f', fl(row[4])))

        # the five byte sweeps (start, target, duration, elapsed) at +0x8C +0x92 +0x98 +0x9E +0xA4, and the player's at +0x78
        # the other four sweeps sit at +0x92 +0x98 +0x9E +0xA4 with the same layout (two bytes, then two 16-bit counts at +2 and +4)
        for base, vals in ((0x8C, row[5:9]), (0x92, row[9:13]), (0x98, row[13:17]), (0x9E, row[17:21]), (0xA4, row[21:25])):
            o.write(track + base, bytes([vals[0] & 0xFF, vals[1] & 0xFF]) + struct.pack('<hh', *[(v if v < 32768 else v - 65536) for v in (vals[2] & 0xFFFF, vals[3] & 0xFFFF)]))
        o.write(track + 0xF1, bytes([row[25] & 0xFF]))
        o.write(track + 0xFF, bytes([row[26] & 0xFF, row[27] & 0xFF, row[28] & 0xFF]))
        o.write(track + 0xFE, bytes([row[31] & 0xFF]))
        o.write(track + 0x104, struct.pack('<2f', fl(row[29]), fl(row[30])))
        o.write(player + 0x14, struct.pack('<2f', fl(row[32]), fl(row[33])))
        o.write(player + 0x1C, struct.pack('<4f', fl(row[34]), fl(row[35]), fl(row[36]), fl(row[37])))
        o.write(player + 0x2C, bytes([row[42] & 0xFF]))
        o.write(player + 0x30, struct.pack('<f', fl(row[38])))
        o.write(player + 0x38, struct.pack('<2f', fl(row[40]), fl(row[41])))
        o.write(player + 0x60, struct.pack('<f', fl(row[39])))
        o.write(player + 0x78, bytes([row[43] & 0xFF, row[44] & 0xFF]) + struct.pack('<hh', *[(v if v < 32768 else v - 65536) for v in (row[45] & 0xFFFF, row[46] & 0xFFFF)]))
        o.call(0x417200, [track])
        want = [struct.unpack('<I', o.read(chan + a, 4))[0] for a in (0x138, 0x15C, 0x13C, 0x140, 0x144, 0x148, 0x14C, 0x150, 0x154, 0x158)]
        want.append(o.read(chan + 0x136, 1)[0])
        ok = all(same(int(g[i], 16), want[i]) for i in range(10)) and int(g[10], 16) == want[10]
        c.check(ok, 'track push %r: original %s ours %s' % (row, ' '.join('%08x' % w for w in want), ' '.join(g)))


# ---- portamento ---------------------------------------------------------------------------------------------------------------------

@test('seq_portamento', sources=SRC + ME)
def portamento(c):
    # Two pieces inside the game's channel update (0x41CE60) are entered by a stub that sets the channel register and returns at the
    # end of each piece: the pitch offset (0x41CF80 to 0x41CFC0) and the elapsed-time step (0x41D0B0 to 0x41D0C8).
    o = arm_original.original()
    rng = random.Random(12)
    cases = []
    for _ in range(2000):
        total = rng.choice([0, 1, 5, 10, 100, 1000, rng.randrange(0, 5000), -5])
        elapsed = rng.choice([0, 0, 1, 4, 5, total, total - 1, total + 1, total - 5, total - 6, rng.randrange(0, 5000)])
        offset = rng.choice([0.0, 1.0, -1.0, 12.0, -7.5, rng.uniform(-24, 24)])
        cases.append((offset, total, elapsed))
    got = ours('porta', ['%08x %x %x 1 5\n' % (bits(off), tot & 0xFFFFFFFF, el & 0xFFFFFFFF) for off, tot, el in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    saved = {a: o.read(a, 4) for a in (0x41CFC0, 0x41D0C8)}
    o.write(0x41CFC0, struct.pack('<I', 0xE12FFF1E))
    o.write(0x41D0C8, struct.pack('<I', 0xE12FFF1E))
    pitch_stub = o.stub([0xE1A04000, 0xE51FF004, 0x0041CF80], 0)
    step_stub = o.stub([0xE1A04000, 0xE2800F59, 0xE51FF004, 0x0041D0B0], 1)
    ch = o.alloc(0x200)
    try:
        for (off, tot, el), g in zip(cases, got):
            o.write(ch, b'\x00' * 0x200)
            o.write(ch + 0x160, struct.pack('<f', off))
            o.write(ch + 0x164, struct.pack('<ii', el, tot))
            now = o.call(pitch_stub, [ch], [0])[2]
            o.call(step_stub, [ch])
            after = struct.unpack('<i', o.read(ch + 0x164, 4))[0]
            ok = same(int(g[0], 16), now) and int(g[1], 16) == (after & 0xFFFFFFFF)
            c.check(ok, 'porta offset %r total %d elapsed %d: original %08x then %d, ours %s' % (off, tot, el, now, after, g))
    finally:
        for a, b in saved.items():
            o.write(a, b)


# ---- a sound's track to its voices ----------------------------------------------------------------------------------------------------

def same0(a, b):
    """Bit patterns that are the same number: a zero of either sign equals a zero (the game's setters skip a store of an equal value),
    and a number that is not a number only has to be one on both sides."""
    return same(a, b) or ((a & 0x7FFFFFFF) == 0 and (b & 0x7FFFFFFF) == 0)


@test('seq_sound_voice', sources=SRC + ME)
def sound_voice(c):
    # The whole of 0x41A728 runs in Unicorn: the player and the track are built in memory, and the setters it calls
    # (0x414F54, 0x414EF4, 0x413ECC, 0x414428, 0x413F7C, 0x414F18, 0x414C18, 0x414404) store into the voices, which are read back.
    o = arm_original.original()
    rng = random.Random(13)
    fl_ = [1.0, 0.0, 0.5, -0.5, 2.0, -1.0, 0.25, rng.uniform(0, 1), rng.uniform(-1, 1), 0.0078125, float('nan'), -0.0]
    cases = []
    for _ in range(1500):
        row = [bits(rng.choice(fl_)) for _ in range(5)]                                   # volume pitch pan span f24
        row += [bits(rng.choice(fl_)), bits(rng.choice(fl_)), bits(rng.choice([1.0, 0.5, rng.uniform(0, 2)]))]   # lowpass send_main pitch2
        row += [rng.choice([0xFF, 0xFF, 0, 1, 2, 0x7F])]                                  # biquad (-1: the track's)
        row += [rng.choice([0x7F, 0, 1, 64, 255]), rng.choice([0, 0, 1, 127, 255]), rng.choice([0, 0, 1, 127, 255])]
        row += [bits(rng.choice(fl_)), bits(rng.choice(fl_))]                             # the player's sends
        row += [rng.choice([1, 2, 1, 2, 0])]                                              # the track's voices (at most two: pointers at +4 and +8)
        row += [rng.choice([127, 0, 1, 64, 90, 255, rng.randrange(256)]), rng.choice([64, 64, 0, 1, 2, 63, 65, 127, 255]), rng.choice([0, 0, 1, 63, 64, 65, 127, 255])]
        row += [rng.choice([127, 0, 1, 64, 255]), rng.choice([0, 0, 1, 127, 255]), rng.choice([0, 0, 1, 127, 255]), rng.choice([0, 0, 1, 64, 255])]
        row += [rng.choice([0, 0, 1, 2, 0xFF]), rng.choice([0, 0, 1, 127, 255, 200])]
        row += [bits(rng.choice(fl_)), bits(rng.choice(fl_)), bits(rng.choice(fl_))]
        cases.append(row)
    lines, index = [], []
    for n, row in enumerate(cases):
        for k in range(row[14]):
            lines.append(' '.join('%x' % (v & 0xFFFFFFFF) for v in row) + ' %x\n' % k)
            index.append((n, k))
    got = ours('voice', lines)
    c.check(len(got) == len(lines), 'ours answered %d of %d' % (len(got), len(lines)))
    mine = {key: g for key, g in zip(index, got)}
    player, track = o.alloc(0x200), o.alloc(0x100)
    holds = [o.alloc(0x100) for _ in range(4)]
    voices = [o.alloc(0x100) for _ in range(4)]
    for n, row in enumerate(cases):
        for b in [player, track] + holds + voices:
            o.write(b, b'\x00' * 0x100)
        o.write(player + 0x14, struct.pack('<5f', *[fl(v) for v in row[0:5]]))
        o.write(player + 0x28, struct.pack('<f', fl(row[5])))
        o.write(player + 0x30, struct.pack('<f', fl(row[6])))
        o.write(player + 0xF4, struct.pack('<f', fl(row[7])))
        o.write(player + 0x2C, bytes([row[8] & 0xFF]))
        o.write(player + 0xF8, bytes([row[9] & 0xFF, row[10] & 0xFF, row[11] & 0xFF]))
        o.write(player + 0x38, struct.pack('<2f', fl(row[12]), fl(row[13])))
        o.write(track, bytes([1]))
        for k in range(2):
            o.write(holds[k] + 0x30, struct.pack('<I', voices[k]))
            o.write(track + 4 + 4 * k, struct.pack('<I', holds[k]))
        o.write(track + 0xC, bytes(x & 0xFF for x in row[14:24]))
        o.write(track + 0x18, struct.pack('<3f', fl(row[24]), fl(row[25]), fl(row[26])))
        o.call(0x41A728, [player, track])
        for k in range(row[14]):
            v = lambda a: struct.unpack('<I', o.read(voices[k] + a, 4))[0]
            want = [v(0x24), v(0x28), v(0x30), v(0x34), v(0x38), v(0x3C), v(0x44), v(0x48), v(0x4C)]
            want_bq = o.read(voices[k] + 0x22, 1)[0]
            g = mine[(n, k)]
            have = [int(x, 16) for x in g[:9]]
            pan_set = int(g[10])
            ok = same0(have[0], want[0]) and same0(have[1], want[1]) and same0(have[3], want[3]) and same0(have[4], want[4]) and same0(have[5], want[5]) \
                and same0(have[6], want[6]) and same0(have[7], want[7]) and same0(have[8], want[8]) and int(g[9], 16) == want_bq
            ok = ok and (same0(have[2], want[2]) if pan_set else want[2] == 0)
            c.check(ok, 'sound voice %r channel %d: original %s %02x ours %s' % (row, k, ' '.join('%08x' % w for w in want), want_bq, ' '.join(g)))


# ---- a voice's filters --------------------------------------------------------------------------------------------------------------
def lowpass_values(rng):
    vals = [0.0, -0.0, 1.0, 0.5, 0.9, -1.0, 2.0, float('nan'), float('inf'), 1e-30, 0.1356, 0.8999999, 0.13554]
    for b in (0x3E0ADE7F, 0x3F666666, 0x3F800000):
        for d in (-2, -1, 0, 1, 2):
            vals.append(fl(b + d))
    s1 = fl(0x3E0ADE7F)
    for k in range(0, 24):   # the steps of the cut-off table: just below, at and just above each
        edge = s1 + k / 29.99999
        for d in (-3, -1, 0, 1, 3):
            vals.append(fl(bits(edge) + d))
        edge = s1 + k / 30.0
        for d in (-1, 0, 1):
            vals.append(fl(bits(edge) + d))
    vals += [rng.uniform(-0.2, 1.2) for _ in range(500)]
    return [bits(v) for v in vals]


@test('seq_lowpass_hz', sources=SRC + ME)
def lowpass_hz(c):
    # 0x413810: the voice's value to the one-pole filter's cut-off in Hz
    o = arm_original.original()
    rng = random.Random(21)
    xs = lowpass_values(rng)
    got = ours('lphz', ['%x\n' % x for x in xs])
    c.check(len(got) == len(xs), 'ours answered %d of %d' % (len(got), len(xs)))
    for x, g in zip(xs, got):
        r0, _, _, _ = o.call(0x413810, [], [x])
        c.check(int(g[0], 16) == r0, 'lowpass value %08x: original %d ours %s' % (x, r0, g[0]))


@test('seq_cos_turn', sources=SRC + ME)
def cos_turn(c):
    # 0x3E2230: the SDK's cosine by a table of 256 steps a turn, the angle wrapped at 65536 (a number that is not a number loops
    # in the game, so none is drawn)
    o = arm_original.original()
    rng = random.Random(24)
    xs = [0.0, -0.0, 0.5, 1.0, 64.0, 127.9, 128.0, 255.99, 256.0, 257.5, 65535.0, 65536.0, 65536.5, 131072.0, 200000.25, -3.5, -300.0]
    xs += [rng.uniform(-300, 300) for _ in range(300)] + [rng.uniform(0, 140) for _ in range(300)] + [rng.uniform(60000, 300000) for _ in range(100)]
    got = ours('costurn', ['%x\n' % bits(x) for x in xs])
    c.check(len(got) == len(xs), 'ours answered %d of %d' % (len(got), len(xs)))
    for x, g in zip(xs, got):
        r0, _, s0, _ = o.call(0x3E2230, [], [bits(x)])
        c.check(same(int(g[0], 16), s0), 'cos of %r: original %08x ours %s' % (x, s0, g[0]))


@test('seq_mono_filter', sources=SRC + ME)
def mono_filter(c):
    # 0x3DE458: the cut-off in Hz to the one-pole coefficients the DSP is given (b0 at +8, a1 at +0xA of the voice)
    o = arm_original.original()
    rng = random.Random(22)
    hzs = list(range(0, 16001, 37)) + [0x50, 0x3E80, 0x3E81, 0xFFFF, 1, 2, 100, 8000] + [rng.randrange(0, 20000) for _ in range(300)]
    got = ours('monofilt', ['%x\n' % h for h in hzs])
    c.check(len(got) == len(hzs), 'ours answered %d of %d' % (len(got), len(hzs)))
    voice, block = o.alloc(0x100), o.alloc(0x100)
    for h, g in zip(hzs, got):
        o.write(voice, b'\x00' * 0x100)
        o.write(block, b'\x00' * 0x100)
        o.write(voice + 0x68, struct.pack('<I', block))
        o.call(0x3DE458, [voice, h])
        b0, a1 = struct.unpack('<HH', o.read(voice + 8, 4))
        c.check(int(g[0], 16) == b0 and int(g[1], 16) == a1, 'cut-off %d Hz: original %04x %04x ours %s %s' % (h, b0, a1, g[0], g[1]))


@test('seq_voice_filter', sources=SRC + ME)
def voice_filter(c):
    # 0x414730 for the two filter flags: the voice's value (+0x38), lowpass (+0x3C) and biquad type (+0x22) to what the DSP is given
    # (the SDK's voice object at +7 flags, +8 the one-pole pair, +0xC the five biquad numbers). The five preset objects are built the
    # way the game's start-up does (0x4180xx fills the table at 0x7A3AA8 + 0x74, the objects' tables are in the data).
    o = arm_original.original()
    rng = random.Random(23)
    table = 0x7A3AA8 + 0x74
    vtables = [0x6F05E8, 0x6F05D4, 0x6F065C, 0x6F06AC, 0x6F06C0]
    for t in range(1, 6):
        obj = 0x7164A4 + 4 * (t - 1)
        o.write(obj, struct.pack('<I', vtables[t - 1]))
        o.write(table + 4 * t, struct.pack('<I', obj))
    values = lowpass_values(rng)
    lows = [bits(v) for v in (0.0, -0.0, 1.0, 0.5, -1.0, 2.0, float('nan'), 1e-30, 0.001, 0.25, 0.75, 0.999)] + [bits(rng.uniform(-0.1, 1.1)) for _ in range(150)]
    cases = []
    for _ in range(3000):
        cases.append((rng.choice(values), rng.choice(lows), rng.choice([0, 1, 2, 3, 4, 5, 1, 2, 3, 6, 7, 127, 0, 5])))
    got = ours('vfilter', ['%x %x %x\n' % cs for cs in cases])
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    group, voice, block = o.alloc(0x100), o.alloc(0x100), o.alloc(0x100)
    for cs, g in zip(cases, got):
        for b in (group, voice, block):
            o.write(b, b'\x00' * 0x100)
        o.write(voice + 0x68, struct.pack('<I', block))
        o.write(group, struct.pack('<I', voice))
        o.write(group + 8, struct.pack('<I', 1))
        o.write(group + 0x15, bytes([1]))
        o.write(group + 0x20, struct.pack('<H', 0x30))
        o.write(group + 0x22, bytes([cs[2]]))
        o.write(group + 0x38, struct.pack('<I', cs[0]))
        o.write(group + 0x3C, struct.pack('<I', cs[1]))
        o.call(0x414730, [group])
        flags = o.read(voice + 7, 1)[0]
        mono, bq = flags & 1, (flags >> 1) & 1
        b0, a1 = struct.unpack('<HH', o.read(voice + 8, 4))
        coefs = struct.unpack('<5H', o.read(voice + 0xC, 10))
        want = [mono, b0 if mono else 0, a1 if mono else 0, bq] + (list(coefs) if bq else [0] * 5)
        have = [int(g[0]), int(g[1], 16), int(g[2], 16), int(g[3])] + [int(x, 16) for x in g[4:9]]
        c.check(have == want, 'filter value %08x lowpass %08x type %d: original %s ours %s' % (cs[0], cs[1], cs[2], want, have))
