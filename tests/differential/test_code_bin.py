"""code.bin from inside the player's dump (src/platform/fs/code_bin, sha1; tests/fs/code_bin_tests.cpp): the ExeFS .code of a made-up image, compressed or
not, checked against a hash, and every refusal. Not a differential test: nothing here runs the original. Each registered test names one function in the
program built from the module's sources; its `FAILED file:line: what` lines become the failing checks."""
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
MODULE = ['src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', *KIT_SOURCES, 'src/platform/fs/code_bin.h', 'src/platform/fs/code_bin.cpp', 'src/platform/fs/sha1.h',
          'src/platform/fs/sha1.cpp', 'tests/fs/code_bin_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('code_bin_tests.exe' if sys.platform == 'win32' else 'code_bin_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', *KIT_FLAGS, '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('code_bin_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('code_bin_' + name, sources=MODULE)
    def _run(c, name=name):
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
        env.pop('ALBW_WRITE_DIR', None)
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
        done = [l for l in r.stdout.splitlines() if l.startswith('code_bin_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[3]) - 1
    return _run


for _n in ['sha1', 'ok', 'compressed', 'refusals']:
    _t(_n)
