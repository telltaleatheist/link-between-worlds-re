"""Differential tests of the render singleton's leaf functions (src/game/graphics/state_commands.cpp, render_cameras.cpp):
the GPU command builders 0x003CD000, 0x00561EB4, 0x00562280 and 0x00562488 over two made-up state blocks that point at
each other, the depth map's (0x00562060) and the whole block's (0x00561C34), and the lights' (0x00561F74, 0x00561FF0, 0x00562530, 0x00562430, 0x00561E28, 0x00563918, 0x003CD350,
0x003CBC1C), and the cameras' matrices (slot +0x10 of the look-at camera, 0x0057DAC0, and of the direct one, 0x0057D9FC).
Each is run as the original's machine code in Unicorn and as ours on the same bytes, every instruction and both outcomes
of every condition reached (tests/leaf/leaf_run.py)."""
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

HEAP = 0x20000000   # arm_original.HEAP: the first buffer's place, where the blocks' pointers point
COMMON = ['tests/differential/test_render_commands.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp',
          'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h']
PICA_SRC = COMMON + ['src/game/graphics/state_commands.h', 'src/game/graphics/state_commands.cpp',
                     'src/game/graphics/display.h', 'src/game/graphics/display.cpp']
LIGHT_PICA_SRC = PICA_SRC + ['src/game/sdk/gr_render_parts.h']
CAMERA_SRC = COMMON + ['src/game/graphics/render_cameras.h', 'src/game/graphics/render_cameras.cpp',
                       'src/game/engine/vec_math.h', 'src/game/engine/vec_math.cpp', 'src/game/engine/camera_math.h',
                       'src/game/engine/camera_math.cpp', 'src/crt/arm_mathf.h']


def _end_offset(reg):
    """The end pointer the original answers, as an offset from the output buffer (register `reg`), as ours gives it."""
    def post(o, cs, out):
        out['r0'] = (out['r0'] - out['in'][reg]) & 0xFFFFFFFF
    return post


def _blocks(rng):
    """Two state blocks of random bytes, the fields the builders test drawn from the values that matter, and each
    block's pointers (+0x0C, +0x58, +0x7C) at one of the two."""
    b = bytearray(rng.randrange(256) for _ in range(0x100))
    for o in (0, 0x80):
        b[o + 0] = rng.choice([0, 0, 1, 0x80])
        for f in (3, 4):
            b[o + f] = rng.choice([0, 1, 4, 5, 8, 9, 0xE, 0xF, rng.randrange(256)])
        for f in (5, 6):
            b[o + f] = rng.choice([0, 0, 0, 1, rng.randrange(256)])
        b[o + 0x10] = rng.choice([0, 1])
        b[o + 0x11] = rng.choice([0, 3, 4, 5, 1, 2, 6, rng.randrange(256)])
        b[o + 0x18] = rng.choice([0, 0, 0, 1])
        for f in (0x38, 0x39, 0x54, 0x55):
            b[o + f] = rng.choice([0, 1, 0xFF])
        b[o + 0x50] = rng.choice([0, 0xF, 0xF, rng.randrange(16), rng.randrange(256)])
        for f in (0x0C, 0x58, 0x7C):
            struct.pack_into('<I', b, o + f, HEAP + rng.choice([0, 0x80]))
    return bytes(b)


@test('render_pica_commands', sources=PICA_SRC)
def pica_commands(c):
    rng = random.Random(0x561EB4)
    out = lambda n: bytes(rng.randrange(256) for _ in range(n))
    fixed = [{'ints': [0, flag, value, 0], 'ptr_regs': [0], 'bufs': [out(0x160)]}
             for flag in (0, 1, 2, 0x80000000) for value in (0, 3, 0xFF, 0x00FFFFFF, 0xFFFFFFFF)]
    leaf_run.run(c, 0x003CD000, 'pica_fixed', [], fixed, regs=('r0',), size=240, post=_end_offset(0))
    for name, addr, size, at in (('pica_blend', 0x00561EB4, 192, 0), ('pica_mask', 0x00562280, 432, 0x7C),
                                 ('pica_depth', 0x00562488, 168, 0x54)):
        cases = []
        for _ in range(1500):
            which = rng.choice([0, 0x80])
            cases.append({'ints': [0, 0, rng.choice([0, 1, 0x100]), 0], 'ptr_regs': [4, 1, 0],
                          'bufs': [_blocks(rng), out(0x80), b''], 'alias': {2: (0, which + at)}})
        leaf_run.run(c, addr, name, [], cases, regs=('r0',), size=size, post=_end_offset(1))


def _float(rng):
    """A float's bits for the depth range: the values its compares and conversion turn on, or any bits."""
    return rng.choice([0x00000000, 0x80000000, 0x3F800000, 0xBF800000, 0x3F000000, 0x33800000, 0x33000000,
                       0x38800000, 0x387FFFFF, 0x00000001, 0x477FE000, 0x47800000, 0x7F800000, 0xFF800000,
                       0x7FC00000, rng.getrandbits(32), rng.getrandbits(32)])


def _light_blocks(rng):
    """_blocks with the other parts' fields drawn from the values that matter and their pointers (+0x14, +0x2C,
    +0x34, +0x4C, +0x60) at one of the two."""
    b = bytearray(_blocks(rng))
    for o in (0, 0x80):
        b[o + 0x10] = rng.choice([0, 1, 0x80])
        b[o + 0x18] = rng.choice([0, 1, 1, 0x80])
        b[o + 0x19] = rng.choice([0, 1, 0xFF])
        for f in (0x1C, 0x24, 0x28):
            struct.pack_into('<I', b, o + f, _float(rng))
        b[o + 0x30] = rng.choice([0, 1, 0x80])
        b[o + 0x38] = rng.choice([0, 1, 0x80])
        for f in (0x5C, 0x5D, 0x5E):
            b[o + f] = rng.choice([0, 1, 1, 2, rng.randrange(256)])
        for f in (0x14, 0x2C, 0x34, 0x4C, 0x60):
            struct.pack_into('<I', b, o + f, HEAP + rng.choice([0, 0x80]))
    return bytes(b)


@test('render_light_pica_commands', sources=LIGHT_PICA_SRC)
def light_pica_commands(c):
    rng = random.Random(0x003F9B70)
    out = lambda n: bytes(rng.randrange(256) for _ in range(n))
    for name, addr, size, at in (('pica_cull', 0x00561F74, 124, 0x5C), ('pica_logic', 0x00561FF0, 112, 0x10),
                                 ('pica_alpha', 0x00562430, 88, 0x30), ('pica_stencil', 0x00561E28, 140, 0x38),
                                 ('pica_depth_range', 0x00562530, 400, 0x18)):
        cases = []
        for _ in range(1500):
            which = rng.choice([0, 0x80])
            cases.append({'ints': [0, 0, rng.choice([0, 1, 0x100]), rng.choice([0, 1, 0x100])], 'ptr_regs': [4, 1, 0],
                          'bufs': [_light_blocks(rng), out(0x80), b''], 'alias': {2: (0, which + at)}})
        leaf_run.run(c, addr, name, [], cases, regs=('r0',), size=size, post=_end_offset(1))
    comb = [{'ints': [0, 0, 0, 0], 'ptr_regs': [0, 1], 'bufs': [out(0x94), out(0xB0)]} for _ in range(400)]
    leaf_run.run(c, 0x00563918, 'pica_combiner', [], comb, regs=('r0',), size=324, post=_end_offset(1))
    for name, addr, size in (('pica_light_head', 0x003CD350, 56), ('pica_light_enable', 0x003CBC1C, 88)):
        cases = [{'ints': [0, flag, 0, 0], 'ptr_regs': [0], 'bufs': [out(0x40)]} for flag in (0, 1, 2, 0x100, 0x80000000)]
        leaf_run.run(c, addr, name, [], cases, regs=('r0',), size=size, post=_end_offset(0))


def _vec(rng):
    return [rng.choice([rng.uniform(-100, 100), rng.uniform(-1, 1), 0.0, 1.0, -1.0]) for _ in range(3)]


def _camera(eye, target, up, rng):
    b = bytearray(rng.randrange(256) for _ in range(0x58))
    struct.pack_into('<9f', b, 0x34, *(eye + target + up))
    return bytes(b)


def _map_blocks(rng):
    """_light_blocks with the depth map's fields drawn from the values that matter: its scale (+0x64) 0.0 or not, the
    offset's flag (+0x68), the floats +0x6C, +0x70, +0x74, and the bits (+0x78) 24, others below 32, or past it."""
    b = bytearray(_light_blocks(rng))
    for o in (0, 0x80):
        struct.pack_into('<I', b, o + 0x64, rng.choice([0, 0, 0x80000000, _float(rng)]))
        b[o + 0x68] = rng.choice([0, 1, 0x80])
        for f in (0x6C, 0x70, 0x74):
            struct.pack_into('<I', b, o + f, _float(rng))
        b[o + 0x78] = rng.choice([0x18, 0x18, 0, 1, 16, 31, 32, 33, 0xFF, rng.randrange(256)])
    return bytes(b)


# a scale (+0x64) of -0.0 equals 0.0 and takes the other path, so the scale negated is never a zero here
WAIVE_DEPTH_MAP = [(0x0056218C, 'held')]


@test('render_state_block_commands', sources=LIGHT_PICA_SRC + ['src/crt/arm_mul_fz.h'])
def state_block_commands(c):
    rng = random.Random(0x00561C34)
    out = lambda n: bytes(rng.randrange(256) for _ in range(n))
    for name, addr, size, at in (('pica_depth_map', 0x00562060, 544, 0x64), ('pica_state_block', 0x00561C34, 500, 0)):
        cases = []
        for _ in range(2000):
            which = rng.choice([0, 0x80])
            cases.append({'ints': [0, 0, rng.choice([0, 1, 0x100]), 0], 'ptr_regs': [4, 1, 0],
                          'bufs': [_map_blocks(rng), out(0x100), b''], 'alias': {2: (0, which + at)}})
        leaf_run.run(c, addr, name, [], cases, regs=('r0',), size=size, post=_end_offset(1),
                     waive=WAIVE_DEPTH_MAP if addr == 0x00562060 else ())


@test('render_camera_matrix', sources=CAMERA_SRC)
def camera_matrix(c):
    rng = random.Random(0x57DAC0)
    nan = struct.unpack('<f', struct.pack('<I', 0x7FC00000))[0]
    cases = []
    for k in range(1200):
        eye, target, up = _vec(rng), _vec(rng), _vec(rng)
        if k % 8 == 0:
            target = list(eye)                       # equal: nothing written
        elif k % 8 == 1:
            n = rng.randrange(1, 3)                  # equal in the first one or two
            target[:n] = eye[:n]
        elif k % 8 == 2:
            up = [eye[i] - target[i] for i in range(3)]   # up along the view: a zero cross product
        elif k % 8 == 3:
            (eye if rng.random() < 0.5 else up)[rng.randrange(3)] = nan
        out = bytes(rng.randrange(256) for _ in range(48))
        cases.append({'ints': [0, 0, 0, 0], 'ptr_regs': [0, 1], 'bufs': [_camera(eye, target, up, rng), out]})
    leaf_run.run(c, 0x0057DAC0, 'look_at_matrix', [], cases, regs=(), size=320)
    direct = []
    for _ in range(20):
        b = bytearray(rng.randrange(256) for _ in range(0x64))
        direct.append({'ints': [0, 0, 0, 0], 'ptr_regs': [0, 1], 'bufs': [bytes(b), bytes(rng.randrange(256) for _ in range(48))]})
    leaf_run.run(c, 0x0057D9FC, 'direct_camera_matrix', [], direct, regs=(), size=16)
