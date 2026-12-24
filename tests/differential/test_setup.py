"""The program's side of the setup kit's setup (src/app/game_copy, src/app/start_options; docs/setup.md): tests/app/setup_tests.cpp.

Not a differential test: nothing here runs the original. The tests are built into one program with the kit's own sources and run
in a scratch folder under the build folder, the kit's places and the home folder pointed there too. Each registered test names
one function in that program."""
import os
import shutil
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
KIT = 'extern/re-setup-kit/'
# The kit's core with the 3DS reader, as its CMakeLists.txt gathers rekit_core and rekit_3ds, and the setup without a screen; cue_sound
# is the disc module's, but the core calls it.
_NOT_CORE = {'modules_all', 'cue', 'cue_audio', 'cue_stream', 'disc', 'disc_source', 'nrg', 'installshield'}
KIT_CPP = [KIT + 'src/' + p.name for p in sorted((ROOT / KIT / 'src').glob('*.cpp')) if p.stem not in _NOT_CORE] + \
          [KIT + 'src/sdl/' + s + '.cpp' for s in ('setup_ops', 'setup_serve')]
KIT_C = [KIT + 'third_party/' + s for s in ('miniz/miniz_tinfl.c', 'monocypher/monocypher.c', 'monocypher/monocypher-ed25519.c')]
MODULE = ['src/app/game_copy.h', 'src/app/game_copy.cpp', 'src/app/start_options.h', 'src/app/start_options.cpp', 'src/platform/fs/code_bin.cpp',
          'src/platform/fs/sha1.cpp', 'src/platform/text/string_table.cpp', 'tests/app/setup_tests.cpp', 'tests/native/quiet_faults.h']
# setup_tests.cpp includes it: read, not built
NAMES = ['tests/fs/kit_names.cpp']
_exe = []


def _run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('setup_tests did not build:\n' + r.stderr[-2500:])


def exe():
    if not _exe:
        out = native.build_dir() / 'setup_tests_build'
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('setup_tests.exe' if sys.platform == 'win32' else 'setup_tests')
        pkg = lambda *a: subprocess.run(['pkg-config', *a], capture_output=True, text=True, check=True).stdout.split()
        brew = '/opt/homebrew/opt/libarchive'
        archive = ['-I' + brew + '/include', '-L' + brew + '/lib', '-larchive'] if os.path.isdir(brew) else pkg('--cflags', '--libs', 'libarchive')
        incs = ['-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / KIT / 'include'), '-I' + str(ROOT / KIT / 'third_party'), '-I' + str(ROOT / KIT / 'src')]
        _run([native.compiler(), '-std=c++20', '-O1', '-DREKIT_HAVE_LIBARCHIVE=1', '-DREKIT_TEST_BUILD', '-DREKIT_KIT_VERSION="test"', *incs] +
             [str(ROOT / s) for s in [m for m in MODULE if m.endswith('.cpp')] + KIT_CPP] + ['-Wno-deprecated', '-x', 'c++'] + [str(ROOT / s) for s in KIT_C] + ['-x', 'none'] + pkg('--cflags', '--libs', 'sdl3') + archive + ['-o', str(path)])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('setup_' + name, sources=MODULE + NAMES + KIT_CPP + KIT_C)
    def _run_one(c, name=name):
        program = exe()
        scratch = tempfile.mkdtemp(prefix='setup_', dir=str(native.build_dir()))
        try:
            env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1', RE_KIT_TEST='1',
                       HOME=scratch, TMPDIR=scratch, REKIT_PLACES=os.path.join(scratch, 'none'))
            env.pop('ALBW_WRITE_DIR', None)
            r = subprocess.run([str(program), name, os.path.join(scratch, 'run')], capture_output=True, text=True, env=env, cwd=scratch, timeout=120)
        finally:
            shutil.rmtree(scratch, ignore_errors=True)
        done = [l for l in r.stdout.splitlines() if l.startswith('setup_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[3]) - 1
    return _run_one


for _n in ['options', 'dumps', 'kit_names', 'in_place', 'zip', 'search']:
    _t(_n)
