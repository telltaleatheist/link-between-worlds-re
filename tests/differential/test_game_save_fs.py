"""The game's save archive on a PC (src/platform/fs/game_save_fs, tests/fs/game_save_fs_tests.cpp): the result codes
the Save thread's states test, the store's commit behind the game's writes, a failed commit leaving the previous save
whole, and the Save thread's own states (src/game/app/save_thread.cpp) making a new save over good files, or deleting all
save data when the player asks, each old file kept; and that no failure of ours makes the game format.

Not a differential test: nothing here runs the original (startup_save_thread compares the states themselves). The
tests are built into one program with the module's sources and run in a scratch write folder (ALBW_WRITE_DIR, made
under the build folder; the program refuses to run without one). Each registered test names one function in that
program; its `FAILED file:line: what` lines become the failing checks."""
import os
import shutil
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/fs/game_save_fs.h', 'src/platform/fs/game_save_fs.cpp', 'src/game/sdk/save_fs.h',
          'src/platform/fs/save_store.h', 'src/platform/fs/save_store.cpp', 'tests/fs/game_save_fs_tests.cpp',
          'tests/native/quiet_faults.h']
# The Save thread with the save data, and what their classes stand on.
GAME = ['src/game/' + s + '.cpp' for s in (
    'app/save_thread', 'app/save_data', 'app/game_threads', 'common/crc_table', 'common/mem_copy', 'common/not_ported', 'sdk/save_fs',
    'sdk/ctr_host', 'sdk/kernel', 'sdk/os_sync', 'sdk/os_memory', 'sdk/game_coin_library', 'sead/thread', 'sead/heap',
    'sead/exp_heap', 'sead/random', 'sead/disposer', 'sead/list', 'sead/safe_string', 'sead/ptr_array')]
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('game_save_fs_tests.exe' if sys.platform == 'win32' else 'game_save_fs_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              ['-I' + str(ROOT / 'src'), '-fno-fast-math', '-pthread'] + \
              [str(ROOT / s) for s in MODULE + GAME if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('game_save_fs_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='gamesavefs_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch)
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('game_save_fs_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test(name, sources=MODULE + GAME)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['gamefs_codes', 'gamefs_save', 'gamefs_failed_commit', 'gamefs_wipe_damaged', 'gamefs_wipe_missing',
           'gamefs_delete_all', 'gamefs_delete_crash', 'gamefs_no_format', 'gamefs_wipe_crash']:
    _t(_n)
