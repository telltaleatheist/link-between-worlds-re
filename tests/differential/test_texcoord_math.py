"""Differential test of the texture coordinate matrices (src/game/engine/texcoord_math.cpp): the game's whole routine 0x003FA8AC runs as the original's machine code in
Unicorn on a 0xDC-byte uniform block, and ours (tests/assets/texcoord_cli.cpp) on the same bytes; the blocks are compared byte for byte afterwards. The cases use
mappings 0, 2 and above 5 and every transform type (0, 1, 2 and others), each unit marked or left to the dirty mask, every mode. Mappings 1, 3, 4 and 5 read the
camera and are not ported; they are not run. Not measured: instruction coverage (the routine's camera branches are not reachable here)."""
import os
import random
import struct
import subprocess
import sys

import arm_original
import native
from check import test

SRC = ['tests/differential/test_texcoord_math.py', 'tests/differential/arm_original.py', 'tests/assets/texcoord_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/game_sine.h',
       'src/game/engine/texcoord_math.h', 'src/game/engine/texcoord_math.cpp']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('texcoord_cli.exe' if sys.platform == 'win32' else 'texcoord_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-ffp-model=strict', '-Wall', '-I' + str(native.ROOT / 'src'),
               str(native.ROOT / 'tests/assets/texcoord_cli.cpp'), str(native.ROOT / 'src/game/engine/texcoord_math.cpp'), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('texcoord_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def f(rng):
    r = rng.random()
    if r < 0.15:
        return rng.choice([0.0, 1.0, -1.0, 0.5, 2.0, 0.25, -0.5, 100.0])
    return rng.uniform(-4, 4) if r < 0.8 else rng.uniform(-2000, 2000)


def block(rng, mappings):
    b = bytearray(os.urandom(0)) or bytearray(0xDC)
    for i in range(0xDC):
        b[i] = rng.getrandbits(8)
    for u in range(3):
        o = 0x94 + 24 * u
        b[o] = rng.getrandbits(8)
        b[o + 1] = rng.choice([0, 1, 2, 0, 1, 2, 3, 7])
        b[o + 2] = rng.choice(mappings)
        b[o + 3] = rng.getrandbits(8)
        for k in range(5):
            struct.pack_into('<f', b, o + 4 + 4 * k, f(rng))
    return bytes(b)


@test('texcoord_math_vs_original', sources=SRC)
def texcoord(c):
    rng = random.Random(0x3FA8AC)
    o = arm_original.original()
    uc = o.uc
    # the identity matrix the routine copies for an unknown transform type: its once-only guard (0x007270F8) is already open and the global (0x007AF2D4) is set
    cases = []
    for k in range(600):
        maps = [0, 2, 6, 9, 255] if k % 2 else [0, 2]
        blk = block(rng, maps)
        dirty = rng.choice([0, 0x1000, 0x2000, 0x4000, 0x7000, rng.getrandbits(16)])
        cases.append((blk, dirty, rng.randrange(6)))
    lines = ''.join('%x %x %s\n' % (d, m, b.hex()) for b, d, m in cases)
    r = subprocess.run([str(exe())], input=lines, capture_output=True, text=True, timeout=120)
    got = [l.split() for l in r.stdout.splitlines()]
    c.check(len(got) == len(cases), 'ours answered %d of %d' % (len(got), len(cases)))
    ident = struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
    for (blk, dirty, mode), g in zip(cases, got):
        o.reset_heap()
        o.write(0x7270F8, struct.pack('<I', 1))
        o.write(0x7AF2D4, ident)
        p = o.alloc(0xE0)
        o.write(p, blk)
        fp = o.alloc(16)
        o.write(fp, struct.pack('<HBB', dirty, 0, mode))
        r7 = o.alloc(0x100)
        want_ret = o.call(0x3FA8AC, [p, fp, r7])[0]
        want = o.read(p, 0xDC)
        mine = bytes.fromhex(g[2])
        c.check(g[0] == '1', 'ours refused a case that is covered')
        c.check(mine == want, 'dirty %04x mode %d: block differs at %s' % (dirty, mode, [i for i in range(0xDC) if mine[i] != want[i]][:6]))
        c.check(int(g[1]) == (want_ret & 0xFF), 'the return value: original %d ours %s' % (want_ret & 0xFF, g[1]))
