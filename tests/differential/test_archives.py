"""The archive readers (Yaz0, SARC) and paths into archives through GameFiles (src/platform/fs, tests/fs/archive_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/fs/archive_tests.cpp, built into one
program with the module's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', 'src/platform/fs/folders.h', 'src/platform/fs/folders.cpp',
          'src/platform/fs/game_files.h', 'src/platform/fs/game_files.cpp', 'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp',
          'src/platform/fs/sarc.h', 'src/platform/fs/sarc.cpp', 'src/platform/fs/mods_config.h',
          'src/platform/fs/mods_config.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'tests/fs/image_builder.h', 'tests/fs/archive_tests.cpp']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('archive_tests.exe' if sys.platform == 'win32' else 'archive_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), '-std=c++14', '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('archive_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
    env.pop('ALBW_WRITE_DIR', None)
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('archive_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('archives_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['yaz0_streams', 'yaz0_refused', 'sarc_reads_both_byte_orders', 'sarc_hash_collision', 'sarc_non_ascii_names',
           'sarc_hostile', 'game_files_open_inside_archives', 'game_files_mods_replace_archives']:
    _t(_n)
