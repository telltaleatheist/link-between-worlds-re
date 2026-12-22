"""The StreetPass mailbox (src/platform/system/streetpass_box, tests/system/streetpass_box_tests.cpp).

Two kinds of test. The `streetpass_*` ones run the C++ program (scratch write folder from ALBW_WRITE_DIR, made under the build
folder); each names one function in it, and its `FAILED file:line: what` lines become the failing checks. The `streetpass_vs_original`
test is differential: 0x00560A68, the game's body check, runs from code.bin in Unicorn with its second argument 0 (so it skips the
name filter, 0x00539210, which needs the game's text object and is not self-contained), and our port (the program's --check
mode) judges the same bodies; the verdicts must be equal."""
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

import arm_original
import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/system/streetpass_box.h', 'src/platform/system/streetpass_box.cpp', 'src/platform/fs/save_store.h',
          'src/platform/fs/save_store.cpp', 'tests/system/streetpass_box_tests.cpp', 'tests/native/quiet_faults.h',
          'src/platform/system/streetpass_service.h', 'src/platform/system/streetpass_service.cpp', 'src/game/sdk/cec.h']
_exe = []
ADDR = 0x00560A68


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('streetpass_box_tests.exe' if sys.platform == 'win32' else 'streetpass_box_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('streetpass_box_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='streetpass_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch)
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('streetpass_box_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1
    return r


def _t(name):
    @test('streetpass_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['sp_body', 'sp_refuse', 'sp_order', 'sp_persist', 'sp_send', 'sp_clear', 'sp_clear_steps', 'sp_service']:
    _t(_n)


def crc(b):
    return zlib.crc32(bytes(b)) & 0xFFFFFFFF


def body(word, name=b'', ver=3, flag=0, sum_ok=True):
    b = bytearray(0x3C)
    struct.pack_into('<I', b, 0, word)
    b[4:4 + len(name)] = name
    b[0x32] = flag
    struct.pack_into('<H', b, 0x34, ver)
    c = crc(b[:0x38])
    struct.pack_into('<I', b, 0x38, c if sum_ok else c ^ 0x10)
    return bytes(b)


@test('streetpass_vs_original', sources=MODULE)
def vs_original(c):
    o = arm_original.original()
    rng = random.Random(52)
    bodies = []
    def pick(good, edge):
        return rng.choice(good) if rng.random() < 0.85 else rng.choice(edge)
    for _ in range(4000):
        # mostly inside the ranges, with the edges and the outside drawn on purpose
        w = (pick(list(range(3, 21)), [0, 1, 2, 21, 22, 31]) |
             pick([0, 1, 2], [3]) << 7 | pick([0, 1, 2], [3]) << 9 |
             pick([0, 1, 2], [3]) << 11 | pick([0, 1, 2], [3]) << 13 |
             pick(list(range(0, 12)) + [0, 1], [12, 13, 27, 28, 29, 31]) << 15 |
             pick(list(range(0, 12)) + [0, 1], [12, 13, 27, 28, 29, 31]) << 20 |
             rng.randrange(2) << 25 | pick(list(range(0, 51)), [51, 52, 63]) << 26)
        bodies.append(body(w, b'A\0b\0', ver=pick([3], [2, 4, 0x103]), flag=pick([0], [1, 255]),
                           sum_ok=rng.random() < 0.9))
    for _ in range(300):
        bodies.append(bytes(rng.randrange(256) for _ in range(0x3C)))
    ours = subprocess.run([str(exe()), '--check'], input='\n'.join(b.hex() for b in bodies) + '\n', capture_output=True,
                          text=True, timeout=120).stdout.split()
    c.check(len(ours) == len(bodies), 'our port answered %d of %d bodies' % (len(ours), len(bodies)))
    seen = {0: 0, 1: 0, 2: 0}
    for b, mine in zip(bodies, ours):
        o.reset_heap()
        base = o.alloc(0x40, align=16)
        o.write(base, b)
        r0, _, _, _ = o.call(ADDR, [base, 0])
        seen[r0] = seen.get(r0, 0) + 1
        c.check(r0 == int(mine), 'body %s: original %d, ours %s' % (b[:8].hex(), r0, mine))
    c.check(seen[0] > 100 and seen[1] > 100 and seen[2] > 10, 'the draw reaches every verdict: %s' % seen)
