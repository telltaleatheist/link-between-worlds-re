"""The BCH material reader (src/platform/assets/bch_material, tests/assets/material_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/assets/material_tests.cpp, built into one
program with the module's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/assets/texture_info.h', 'src/platform/assets/texture_info.cpp', 'src/platform/assets/bch.h', 'src/platform/assets/bch.cpp',
          'src/platform/assets/bch_view.h', 'src/platform/assets/bch_view.cpp', 'src/platform/assets/bch_material.h',
          'src/platform/assets/bch_settings.h', 'src/platform/assets/bch_lists.h', 'src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_model.h',
          'src/platform/assets/bch_material.cpp', 'src/platform/gfx/combiner/combiner.h', 'src/platform/gfx/combiner/combiner.cpp',
          'src/platform/gfx/texture/texture.h', 'src/platform/gfx/texture/texture.cpp', 'tests/assets/material_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('material_tests.exe' if sys.platform == 'win32' else 'material_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src/platform/assets'), '-I' + str(ROOT / 'src/platform/gfx/combiner'), '-I' + str(ROOT / 'src/platform/gfx/texture')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('material_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
    env.pop('ALBW_WRITE_DIR', None)
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('material_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('materials_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['full_material', 'registers', 'defaults', 'names', 'hostile']:
    _t(_n)
