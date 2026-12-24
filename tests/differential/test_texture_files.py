"""The texture file readers: BFLIM footers, CTPK packs, BCH texture lists (src/platform/assets, tests/assets/texture_files_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/assets/texture_files_tests.cpp, built into one
program with the module's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
# The setup kit's 3DS reader (extern/re-setup-kit), which src/platform/fs/romfs.cpp and code_bin.cpp call.
KIT_SOURCES = ['extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/include/rekit/hash.h',
               'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
KIT_FLAGS = ['-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'include'), '-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'third_party')]
MODULE = ['src/platform/assets/texture_info.h', 'src/platform/assets/texture_info.cpp', 'src/platform/assets/lim.h',
          'src/platform/assets/lim.cpp', 'src/platform/assets/ctpk.h', 'src/platform/assets/ctpk.cpp', 'src/platform/assets/bch.h',
          'src/platform/assets/bch.cpp', 'src/platform/assets/bch_view.h', 'src/platform/assets/bch_view.cpp', 'src/platform/gfx/texture/texture.h', 'src/platform/gfx/texture/texture.cpp',
          'src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', *KIT_SOURCES, 'src/platform/fs/folders.h', 'src/platform/fs/folders.cpp',
          'src/platform/fs/game_files.h', 'src/platform/fs/game_files.cpp', 'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp',
          'src/platform/fs/sarc.h', 'src/platform/fs/sarc.cpp', 'src/platform/fs/mods_config.h', 'src/platform/fs/mods_config.cpp',
          'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp', 'tests/assets/texture_files_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('texture_files_tests.exe' if sys.platform == 'win32' else 'texture_files_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', *KIT_FLAGS, '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('texture_files_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
    env.pop('ALBW_WRITE_DIR', None)
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('texture_files_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('texfiles_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['lim_formats', 'lim_refused', 'ctpk_reads', 'ctpk_refused', 'bch_reads', 'bch_refused', 'bch_guards', 'guards', 'texture_info']:
    _t(_n)
