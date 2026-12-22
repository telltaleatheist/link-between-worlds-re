"""Play Coins (src/platform/system/play_coins, tests/system/play_coins_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/system/play_coins_tests.cpp, built into one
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
MODULE = ['src/platform/system/play_coins.h', 'src/platform/system/play_coins.cpp', 'src/platform/system/game_coins.h',
          'src/platform/system/game_coins.cpp', 'src/game/sdk/game_coin_library.h', 'src/platform/fs/save_store.h',
          'src/platform/fs/save_store.cpp', 'src/platform/clock/game_clock.h', 'src/platform/clock/game_clock.cpp',
          'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp', 'tests/system/play_coins_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('play_coins_tests.exe' if sys.platform == 'win32' else 'play_coins_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('play_coins_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='playcoins_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch)
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('play_coins_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('playcoins_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['play_earn', 'play_cap', 'play_first_run', 'play_spend', 'play_persist', 'play_layout', 'play_config', 'play_library']:
    _t(_n)
