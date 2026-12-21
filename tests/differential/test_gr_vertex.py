"""Differential tests of the 3DS SDK's vertex attribute object (src/game/sdk/gr_vertex.cpp): an attribute enabled as an
array (0x00112D70, which disables it first through 0x001138EC) and an attribute disabled (0x001138EC), on objects of
drawn bytes: the twelve flags, arrays free or taken and reading drawn registers, constants set or not; then the
commands made from such an object (0x00113388) and the draw commands (0x001132E8), ours with VRAM's flag clear and
set (the base they read is fixed before the flag is: docs/gfx-memory.md). Each is run as the original's machine code
in Unicorn and as ours on the same bytes, every instruction and both outcomes of every condition reached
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
from check import test

SRC = ['tests/differential/test_gr_vertex.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp',
       'tests/native/quiet_faults.h', 'src/game/sdk/gr_vertex.h', 'src/game/sdk/gr_vertex.cpp']
SIZE = 0x790
FLAGS, ARRAYS, CONSTS = 0x154, 0x160, 0x6A0

WAIVE_ENABLE = [
    # The sizes by type (0x00112D90, 16 words) are the jump table 0x00112D88 loads its target from: data, not code.
    (a, 'run') for a in range(0x00112D90, 0x00112DD0, 4)] + [
    # With every array taken the search ends with none, and the original writes through null (0x00112E50); ours stops
    # there (FIX (A)), which a case of this test cannot run.
    (0x00112E40, 'failed')]
WAIVE_DISABLE = [
    # Once an element is found in an array, the array's address is read again: it was not 0 when the search took that
    # array, so it never is.
    (0x00113970, 'failed'), (0x00113974, 'held')]


def _object(rng, free):
    """A vertex attribute object of drawn bytes; `free` arrays (at least) with no address."""
    b = bytearray(rng.randrange(256) for _ in range(SIZE))
    for r in range(12):
        b[FLAGS + r] = rng.choice([0, 1, 1, rng.randrange(256)])
    empty = set(rng.sample(range(12), free)) if free else set()
    for i in range(12):
        a = ARRAYS + 0x70 * i
        busy = i not in empty and rng.random() < 0.7
        struct.pack_into('<I', b, a, rng.choice([0x100, rng.getrandbits(32) | 1]) if busy else 0)
        regs = [-1] * 12
        for k in range(rng.choice([0, 1, 1, 2, 3, 12])):
            regs[rng.randrange(12)] = rng.choice([rng.randrange(12), rng.randrange(12), rng.getrandbits(32) - 2**31])
        struct.pack_into('<12i', b, a + 0x40, *regs)
    for r in range(12):
        b[CONSTS + 0x14 * r] = rng.choice([0, 0, 1, rng.randrange(256)])
    return b


def _clear_past(b, reg):
    """A register past the twelve is only drawn with its flag (a byte further in) clear: ours stops where the original
    reads its constant past the object (FIX (A))."""
    if reg >= 12:
        b[FLAGS + reg] = 0


@test('gr_vertex_attributes', sources=SRC)
def vertex_attributes(c):
    rng = random.Random(0x112D70)
    cases = []
    for k in range(1500):
        reg = rng.choice([rng.randrange(12)] * 6 + [rng.randrange(12, 0x100)])
        b = _object(rng, rng.choice([1, 1, 2, 12]))
        _clear_past(b, reg)
        symbol = bytes([rng.randrange(256), rng.randrange(256), reg, rng.randrange(256)]) + \
            struct.pack('<I', rng.getrandbits(32))
        kind = rng.choice(list(range(16)) * 3 + [16, 0xFF, 0x105, rng.getrandbits(32)])
        cases.append({'ints': [0, 0, rng.choice([0, 0x100, rng.getrandbits(32)]), kind], 'ptr_regs': [0, 1],
                      'bufs': [bytes(b), symbol]})
    leaf_run.run(c, 0x00112D70, 'gr_enable_array', [], cases, regs=(), size=304, waive=WAIVE_ENABLE)
    cases = []
    for k in range(1500):
        reg = rng.choice([rng.randrange(12)] * 8 + [rng.randrange(12, 0x100)])
        b = _object(rng, rng.choice([0, 1, 6, 12]))
        if reg < 12 and rng.random() < 0.6:   # an array reading the register, alone or with others
            i = rng.randrange(12)
            a = ARRAYS + 0x70 * i
            struct.pack_into('<I', b, a, rng.getrandbits(32) | 1)
            regs = [-1] * 12 if rng.random() < 0.5 else list(struct.unpack_from('<12i', b, a + 0x40))
            regs[rng.randrange(12)] = reg
            struct.pack_into('<12i', b, a + 0x40, *regs)
            b[FLAGS + reg] = rng.choice([1, rng.randrange(1, 256)])
        _clear_past(b, reg)
        cases.append({'ints': [0, reg, 0, 0], 'ptr_regs': [0], 'bufs': [bytes(b)]})
    leaf_run.run(c, 0x001138EC, 'gr_disable', [], cases, regs=(), size=268, waive=WAIVE_DISABLE)


CMD_SRC = SRC + ['src/game/sdk/gx.h', 'src/game/graphics/display.h']
ATTRIBUTE_BASE = 0x007149BC
# 0x005A3960's value of 0x007149BC: VRAM bank A's physical start in 8-byte units with the VRAM flag 0, as it is when
# the initializer runs; ours is given either flag (r3), which must not change it
BASE = (0x1F000000 - 0x07000000) >> 3
WAIVE_COMMANDS = [
    # the element types' jump table (0x00113464 to 0x00113498): data, not code
    (a, 'run') for a in range(0x00113464, 0x0011349C, 4)]


def _base(o, case):
    o.write(ATTRIBUTE_BASE, struct.pack('<I', BASE))


def _end(reg):
    def post(o, case, out):
        out['r0'] = (out['r0'] - out['in'][reg]) & 0xFFFFFFFF
        o.write(ATTRIBUTE_BASE, bytes(4))
    return post


def _float(rng):
    """A float's bits: zero of either sign, exponents below 64 (a signed zero in 24 bits), the usual ones, ones past
    191 (into the sign bit), infinities and NaNs."""
    sign = rng.getrandbits(1) << 31
    kind = rng.randrange(6)
    if kind == 0:
        return sign
    exp = [rng.randrange(1, 64), rng.randrange(64, 192), rng.randrange(192, 255), 255, rng.randrange(1, 255)][kind - 1]
    return sign | exp << 23 | rng.getrandbits(23)


def _attributes(rng):
    """A vertex attribute object of drawn bytes, its arrays and constants as the commands read them."""
    b = bytearray(rng.randrange(256) for _ in range(SIZE))
    for i in range(12):
        a = ARRAYS + 0x70 * i
        struct.pack_into('<I', b, a, 0 if rng.random() < 0.4 else rng.choice([0x18000000, rng.getrandbits(32) | 1]))
        stop = rng.choice([0, 1, 1, 2, 3, rng.randrange(13), 12])
        for k in range(12):
            b[a + 4 + k] = rng.choice(list(range(16)) * 2 + [16, rng.randrange(256)])
            size = 0 if k >= stop else rng.choice([1, 2, 3, 4, 6, 8, 12, 16, rng.randrange(1, 64)])
            struct.pack_into('<I', b, a + 0x10 + 4 * k, size)
            struct.pack_into('<i', b, a + 0x40 + 4 * k, rng.choice([-1, -1, rng.randrange(16), rng.randrange(16),
                                                                    rng.randrange(-2**31, 2**31)]))
    for r in range(12):
        c = CONSTS + 0x14 * r
        b[c] = rng.choice([0, 0, 0, 1, rng.randrange(256)])
        for v in range(4):
            struct.pack_into('<I', b, c + 4 + 4 * v, _float(rng))
    return b


@test('gr_vertex_commands', sources=CMD_SRC)
def vertex_commands(c):
    rng = random.Random(0x113388)
    cases = []
    for k in range(1500):
        b = _attributes(rng)
        if rng.random() < 0.3:   # the type 2 instance's object: arrays 0, 4 and 1 of one element each, no constants
            b = bytearray(SIZE)
            for i, (reg, kind) in enumerate([(0, 11), (4, 7), (1, 11)]):
                a = ARRAYS + 0x70 * i
                struct.pack_into('<I', b, a, 0x18000000 + 0x1000 * i)
                b[a + 4] = kind
                struct.pack_into('<I', b, a + 0x10, [1, 1, 2, 4, 2, 2, 4, 8, 3, 3, 6, 12, 4, 4, 8, 16][kind])
                struct.pack_into('<12i', b, a + 0x40, *([reg] + [-1] * 11))
        out = bytes(rng.randrange(256) for _ in range(0x400))
        cases.append({'ints': [0, 0, 0, rng.randrange(2)], 'ptr_regs': [0, 1], 'bufs': [bytes(b), out]})
    leaf_run.run(c, 0x00113388, 'gr_enable_commands', [], cases, regs=('r0',), size=1324, waive=WAIVE_COMMANDS,
                 pre=_base, post=_end(1))
    cases = []
    for k in range(200):
        rec = struct.pack('<II', rng.choice([0x18000000, rng.getrandbits(32)]), rng.getrandbits(32)) + \
            bytes([rng.choice([0, 0, 1, rng.randrange(256)])]) + bytes(rng.randrange(256) for _ in range(3))
        out = bytes(rng.randrange(256) for _ in range(0x60))
        cases.append({'ints': [rng.getrandbits(32), 0, 0, rng.randrange(2)], 'ptr_regs': [1, 2], 'bufs': [out, rec]})
    leaf_run.run(c, 0x001132E8, 'gr_draw_commands', [], cases, regs=('r0',), size=160, pre=_base, post=_end(1))
