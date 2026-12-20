"""The page state table (src/platform/ui/page_states, tests/ui/page_states_tests.cpp, shared/page_states.toml): the table's text, its conditions,
the group an animation is bound to and resting an animation on a frame, with layouts and animations made by hand.

Not a differential test: nothing here runs the original or reads a game file. Each registered test names one function in the C++ program."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/ui/page_states.h', 'src/platform/ui/page_states.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'src/platform/assets/layout.h', 'src/platform/assets/layout.cpp', 'src/platform/assets/layout_anim.h', 'src/platform/assets/layout_anim.cpp',
          'shared/page_states.toml', 'tests/ui/page_states_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('page_states_tests.exe' if sys.platform == 'win32' else 'page_states_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT), '-I' + str(ROOT / 'src/platform/input')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('page_states_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('pagestates_' + name[3:], sources=MODULE)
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


for _n in ['parse', 'errors', 'when', 'group', 'hold', 'shipped']:
    _t('ps_' + _n)
