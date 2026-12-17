"""Decompiled by hand from the machine code (upstream never matched 0x00394E74; ALBW-102): the fading wave and its caller, and the
initializer of the global it reads (src/game/engine/fading_wave.cpp, src/game/globals/globals.cpp). Each runs as the original code
in Unicorn and as ours (tests/assets/leaf_cli.cpp) on the same registers, bytes and globals, compared bit for bit, the globals
after the call included, with every instruction and both outcomes of every condition reached (tests/leaf/leaf_run.py)."""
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
GLOBALS = ['src/game/globals/globals.h', 'src/game/globals/globals.cpp']
WAVE = ['src/game/engine/fading_wave.h', 'src/game/engine/fading_wave.cpp', 'src/game/engine/mtx_math.h'] + GLOBALS + ARITH
ME = ['tests/differential/test_fading_wave.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'src/crt/arm_float.h']

G38, G40, G48 = 0x709A38, 0x709A40, 0x709A48
INITIALIZED = 0x27100000          # what 0x005F3414 leaves in 0x00709A38


def u32(x):
    return x & 0xFFFFFFFF


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


class Globals:
    """Writes the case's global into the emulator before the call (from r1, which the original does not read), reports it in r1
    after, and puts the original's bytes back."""
    def __init__(self, addr, size):
        self.addr, self.size, self.saved = addr, size, None

    def pre(self, o, cs):
        if self.saved is None:
            self.saved = o.read(self.addr, self.size)
        o.write(G38, struct.pack('<I', u32(cs['ints'][1])))

    def post(self, o, cs, out):
        out['r1'] = o.read_u32(G38)
        o.write(self.addr, self.saved)


def wave(rng, length, left, delay, size, speed, form):
    b = bytearray(rng.getrandbits(8) for _ in range(0x18))
    struct.pack_into('<H', b, 0, length)
    struct.pack_into('<I', b, 4, size)
    struct.pack_into('<I', b, 8, speed)
    b[0xD] = form
    struct.pack_into('<H', b, 0x10, left)
    struct.pack_into('<H', b, 0x12, delay)
    return bytes(b)


def wave_values(rng, n):
    """Waves at each edge: none left, the delay running out or not, a length of 0 or below the frames left (the elapsed count
    wraps), speeds that are negative, -0, not a number or big enough to saturate the angle, both forms."""
    fl = float_inputs(80, 1021)
    u16 = [0, 1, 2, 3, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF]
    out = []
    for _ in range(n):
        length = rng.choice(u16 + [rng.getrandbits(16), rng.randrange(0, 200)])
        left = rng.choice(u16 + [rng.getrandbits(16), rng.randrange(0, 200), length, (length + 1) & 0xFFFF])
        delay = rng.choice([0, 0, 0, 1, 2, rng.getrandbits(16)])
        speed = rng.choice(fl + [bits(rng.uniform(-4, 4)) for _ in range(4)] + [bits(1e10), bits(-1e10), 0x80000000])
        size = rng.choice(fl + [bits(rng.uniform(-100, 100)) for _ in range(4)])
        out.append(wave(rng, length, left, delay, size, speed, rng.choice([0, 0, 1, 0xFF])))
    return out


def global_values(rng):
    return rng.choice([INITIALIZED] * 6 + [0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])


@test('decomp_fading_wave_step', sources=WAVE + ME)
def fading_wave(c):
    """0x00394E74 (300 bytes; reads 0x00709A38 and the sine table at 0x006C3AB8)."""
    rng = random.Random(1020)
    g = Globals(G38, 4)
    cases = [{'ints': [0, global_values(rng)], 'bufs': [w], 'ptr_regs': [0]} for w in wave_values(rng, 2500)]
    leaf_run.run(c, 0x394E74, 'fading_wave_step', WAVE, cases, regs=('r0', 'r1'), size=300, pre=g.pre, post=g.post)


@test('decomp_two_fading_waves', sources=WAVE + ME)
def two_waves(c):
    """0x00351CB0: the two waves at +0x14 and +0x2C, each finished one clearing its bit of the byte at +0x10."""
    rng = random.Random(1022)
    g = Globals(G38, 4)
    ws = wave_values(rng, 1200)
    cases = []
    for k in range(600):
        b = bytearray(rng.getrandbits(8) for _ in range(0x44))
        b[0x14:0x2C] = ws[2 * k]
        b[0x2C:0x44] = ws[2 * k + 1]
        cases.append({'ints': [0, global_values(rng)], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    leaf_run.run(c, 0x351CB0, 'step_two_fading_waves', WAVE, cases, regs=('r1',), size=72, pre=g.pre, post=g.post)


@test('decomp_globals_005F3414', sources=GLOBALS + ME)
def init_globals(c):
    """0x005F3414: the three globals, seeded with other values first, as it leaves them."""
    rng = random.Random(1023)
    saved = []

    def pre(o, cs):
        if not saved:
            saved.append(o.read(G38, 0x18))
        s38, s40, s48 = cs['ints'][1:4]
        o.write(G38, struct.pack('<I', s38))
        o.write(G40, struct.pack('<II', s40, u32(~s40)))
        o.write(G48, struct.pack('<II', s48, u32(~s48)))

    def post(o, cs, out):
        out.update(r0=o.read_u32(G38), r1=o.read_u32(G40), r2=o.read_u32(G40 + 4), r3=o.read_u32(G48), s0=o.read_u32(G48 + 4))
        o.write(G38, saved[0])

    cases = [{'ints': [0, rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32)]} for _ in range(20)]
    cases.append({'ints': [0, 0, 0, 0]})
    leaf_run.run(c, 0x5F3414, 'init_globals_005F3414', GLOBALS, cases, regs=('r0', 'r1', 'r2', 'r3', 's0'), size=60, pre=pre, post=post)
