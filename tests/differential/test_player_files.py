"""What the program keeps for the player (src/app/player_files, tests/app/player_files_tests.cpp): the folder the
command line names, and the save files, Play Coins and StreetPass mailbox set for the game over an empty folder, one with
good files and one with damaged ones.

Not a differential test: nothing here runs the original. The tests are built into one program with the module's sources
and SDL3, and run in a scratch write folder (ALBW_WRITE_DIR, made under the build folder) with the per-user folder
forbidden (ALBW_NO_USER_FOLDERS). Each registered test names one function in that program."""
import os
import shutil
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/app/player_files.h', 'src/app/player_files.cpp', 'tests/app/player_files_tests.cpp',
          'tests/native/quiet_faults.h'] + \
         ['src/platform/' + s + '.cpp' for s in (
             'fs/folders', 'fs/save_store', 'fs/game_save_fs', 'input/toml_lite', 'system/play_coins',
             'system/game_coins', 'system/streetpass_box', 'system/streetpass_service')] + \
         ['src/game/' + s + '.cpp' for s in (
             'common/not_ported', 'sdk/save_fs', 'sdk/game_coin_library', 'sdk/cec')]
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('player_files_tests.exe' if sys.platform == 'win32' else 'player_files_tests')
        sdl = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + sdl + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('player_files_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='playerfiles_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch, ALBW_NO_USER_FOLDERS='1')
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    done = [l for l in r.stdout.splitlines() if l.startswith('player_files_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in r.stdout.splitlines():
        if l.startswith('FAILED'):
            c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1     # the check above counted once; add the program's own checks


def _t(name):
    @test('playerfiles_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['folders', 'empty', 'good', 'damaged']:
    _t(_n)
