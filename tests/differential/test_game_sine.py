"""The game's Euler-angle routine and its sine table (USA 003E1F40, 006A6D54), run as the original code in Unicorn and as
src/crt/game_sine.h on the same angles, compared bit for bit (the matrix words), and the generated table against the game's.

Angles are in table units (256 to a turn). The sweep covers whole units, fractions, negative angles and negative zero, the
quarter turns, the reduction past 65536 (one, several and many subtractions) and random angles. Infinity, NaN and values the
subtraction cannot reduce are not run: the original does not return for them (FIX (A) in the helper)."""
import random
import struct
import subprocess

import arm_original
import native
from check import test

ROOT = native.ROOT
ADDR = 0x003E1F40
TABLE = 0x006A6D54
SRC = ['src/crt/game_sine.h', 'tests/assets/game_sine_cli.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / 'game_sine_cli'
        cmd = [native.compiler(), native.std_flag(), '-O2', '-ffp-contract=off', '-fno-fast-math', '-Wall', str(ROOT / SRC[1]), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('game_sine_cli did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def fl(b):
    return struct.unpack('<f', struct.pack('<I', b))[0]


def original_matrix(o, a, b, c, flag):
    o.reset_heap()
    buf = o.alloc(64)
    o.write(buf, b'\x00' * 64)
    o.call(ADDR, [buf, flag], [bits(a), bits(b), bits(c)])
    return list(struct.unpack('<12I', o.read(buf, 48)))


def native_matrices(cases):
    text = ''.join('%08x %08x %08x %d\n' % (bits(a), bits(b), bits(c), f) for a, b, c, f in cases)
    r = subprocess.run([str(exe())], input=text, capture_output=True, text=True, timeout=120)
    return [[int(w, 16) for w in line.split()] for line in r.stdout.splitlines()]


def angles():
    rng = random.Random(7)
    v = [0.0, -0.0, 0.5, -0.5, 1.0, 64.0, 128.0, 192.0, 255.0, 255.999, 256.0, 257.25, -64.0, -128.75, 1e-6, -1e-6, 1e-30,
         65535.0, 65535.5, 65536.0, 65536.5, 131071.9, 131072.0, 200000.25, 1e6, 8388607.0, -65536.0, -70000.5, 3.14159, 6.28318, 40.7436638]
    v += [float(i) for i in range(0, 300)]
    v += [i / 4.0 for i in range(-1100, 1100, 7)]
    v += [rng.uniform(-300, 300) for _ in range(400)]
    v += [rng.uniform(-70000, 70000) for _ in range(150)]
    return v


@test('game_sine_table', sources=SRC + ['tests/differential/test_game_sine.py'])
def table(c):
    o = arm_original.original()
    real = struct.unpack('<1024I', o.read(TABLE, 4096))
    r = subprocess.run([str(exe()), 'table'], capture_output=True, text=True, timeout=60)
    ours = [int(w, 16) for line in r.stdout.splitlines() for w in line.split()]
    c.check(len(ours) == 1024, 'the generated table has %d words' % len(ours))
    bad = [i for i in range(min(len(ours), 1024)) if ours[i] != real[i]]
    c.check(not bad, 'generated table differs from the game\'s in %d words, first at row %d word %d' % (len(bad), bad[0] // 4 if bad else 0, bad[0] % 4 if bad else 0))


# The SHA-256 of the 4,096 bytes of the generated table (256 rows of four little-endian floats). It does not depend on the host's libm
# if this holds on every target (docs/animations.md).
TABLE_SHA256 = 'f2433a2419e313eb7d18fc5f2682c7be465840bf0f120094ab2b00c79dcca7a8'


@test('game_sine_hash', sources=SRC + ['tests/differential/test_game_sine.py'])
def table_hash(c):
    r = subprocess.run([str(exe()), 'hash'], capture_output=True, text=True, timeout=60)
    c.check(r.stdout.strip() == TABLE_SHA256, 'the generated table hashes to %s, not %s' % (r.stdout.strip(), TABLE_SHA256))


@test('game_sine_matrix', sources=SRC + ['tests/differential/test_game_sine.py'])
def matrix(c):
    o = arm_original.original()
    rng = random.Random(11)
    vals = angles()
    cases = []
    for i, a in enumerate(vals):
        cases.append((a, vals[(i * 7 + 3) % len(vals)], vals[(i * 13 + 5) % len(vals)], i & 1))
    for _ in range(600):
        cases.append((rng.choice(vals), rng.choice(vals), rng.choice(vals), rng.randrange(2)))
    got = native_matrices(cases)
    c.check(len(got) == len(cases), 'ours returned %d of %d matrices' % (len(got), len(cases)))
    for (a, b, cc, f), g in zip(cases, got):

        want = original_matrix(o, a, b, cc, f)
        if want != g:
            k = [i for i in range(12) if want[i] != g[i]][0]
            c.check(False, 'angles %r %r %r flag %d: word %d original %08x ours %08x' % (a, b, cc, f, k, want[k], g[k]))
        else:
            c.check(True, '')


QUAT = 0x003E1DC8


def original_quat(o, q, flag):
    o.reset_heap()
    buf = o.alloc(64)
    src = o.alloc(16)
    o.write(buf, b'\x00' * 64)
    o.write(src, struct.pack('<4f', *q))
    o.call(QUAT, [buf, src, flag])
    return list(struct.unpack('<12I', o.read(buf, 48)))


@test('game_quat_matrix', sources=SRC + ['tests/differential/test_game_sine.py'])
def quat(c):
    o = arm_original.original()
    rng = random.Random(5)
    cases = [((0.0, 0.0, 0.0, 1.0), 1), ((1.0, 0.0, 0.0, 0.0), 0), ((0.0, 1.0, 0.0, 0.0), 1), ((0.0, 0.0, 1.0, 0.0), 1),
             ((0.5, 0.5, 0.5, 0.5), 1), ((-0.5, 0.5, -0.5, 0.5), 0), ((2.0, 0.0, 0.0, 0.0), 1), ((1e-3, 2e-3, 3e-3, 1.0), 1),
             ((0.7071068, 0.0, 0.0, 0.7071068), 1), ((3.0, -4.0, 12.0, 5.0), 0)]
    for _ in range(500):
        cases.append((tuple(rng.uniform(-2, 2) for _ in range(4)), rng.randrange(2)))
    text = ''.join('%08x %08x %08x %08x %d\n' % (bits(q[0]), bits(q[1]), bits(q[2]), bits(q[3]), f) for q, f in cases)
    r = subprocess.run([str(exe()), 'quat'], input=text, capture_output=True, text=True, timeout=120)
    got = [[int(w, 16) for w in line.split()] for line in r.stdout.splitlines()]
    c.check(len(got) == len(cases), 'ours returned %d of %d matrices' % (len(got), len(cases)))
    for (q, f), g in zip(cases, got):
        # the inputs are rounded to floats first, as the original reads them from memory
        qf = struct.unpack('<4f', struct.pack('<4f', *q))
        want = original_quat(o, qf, f)
        if want != g:
            k = [i for i in range(12) if want[i] != g[i]][0]
            c.check(False, 'quaternion %r flag %d: word %d original %08x ours %08x' % (qf, f, k, want[k], g[k]))
        else:
            c.check(True, '')
