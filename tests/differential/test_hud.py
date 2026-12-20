"""Our HUD's model (src/platform/ui/hud, tests/ui/hud_tests.cpp, shared/hud.toml): the file's values and errors, heart pieces from quarters, the rupee
digits and their cap, the gauge's fill, and where each element lands at two screen sizes.

Not a differential test: nothing here runs the original or reads a game file. Each registered test names one function in the C++ program."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/ui/hud.h', 'src/platform/ui/hud.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'shared/hud.toml', 'tests/ui/hud_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('hud_tests.exe' if sys.platform == 'win32' else 'hud_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT), '-I' + str(ROOT / 'src/platform/input')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('hud_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test(name, sources=MODULE)
    def _run(c, name=name):
        env = dict(os.environ, ALBW_NO_USER_FOLDERS='1')
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120, env=env, cwd=str(ROOT))
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['toml', 'hearts', 'rupees', 'gauge', 'rects', 'shipped']:
    _t('hud_' + _n)
