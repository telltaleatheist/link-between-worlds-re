"""Reading progress from a save slot (src/platform/system/save_progress, tests/system/save_progress_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/system/save_progress_tests.cpp, built into one
program with the module's sources, the save store and the game clock, and run in a scratch write folder (ALBW_WRITE_DIR, made
under the build folder; the program refuses to run without one). Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks. No dependencies beyond the standard library, so it builds on Windows."""
import os
import shutil
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/system/save_progress.h', 'src/platform/system/save_progress.cpp', 'src/platform/system/shadow_links.h', 'src/platform/system/shadow_links.cpp', 'src/platform/system/streetpass_box.h',
          'src/platform/system/streetpass_box.cpp', 'src/game/streetpass/bounty_rule.h', 'src/game/streetpass/bounty_rule.cpp',
          'src/platform/fs/save_store.h', 'src/platform/fs/save_store.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'src/platform/text/string_table.h', 'src/platform/text/string_table.cpp', 'shared/strings.csv', 'tests/system/save_progress_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('save_progress_tests.exe' if sys.platform == 'win32' else 'save_progress_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('save_progress_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='saveprogress_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch, ALBW_ROOT=str(ROOT))
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('save_progress_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test(name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['saveprog_crc', 'saveprog_hearts', 'saveprog_items', 'saveprog_gear', 'saveprog_hostile', 'saveprog_source']:
    _t(_n)


@test('saveprog_crc_vs_original', sources=MODULE + ['tests/differential/arm_original.py'])
def _crc_vs_original(c):
    """0x004A143C in Unicorn and our save_crc32 on the same random buffers (lengths 0 to 520, plus the slot's own 0xDFC), compared exactly."""
    import random
    import arm_original
    o = arm_original.original()
    rng = random.Random(1234)
    lengths = list(range(0, 40)) + [63, 64, 65, 255, 256, 0x1FC, 0x200, 0xDFC] + [rng.randrange(0, 520) for _ in range(30)]
    for n in lengths:
        data = bytes(rng.randrange(256) for _ in range(n))
        o.reset_heap()
        p = o.alloc(max(n, 1) + 16)
        o.write(p, data)
        theirs = o.call(0x4A143C, [p, n])[0]
        r = subprocess.run([str(exe()), '--crc'], input=data, capture_output=True, timeout=60)
        ours = int(r.stdout.split()[0], 16)
        c.check(theirs == ours, 'crc of %d bytes: original %08x, ours %08x' % (n, theirs, ours))
