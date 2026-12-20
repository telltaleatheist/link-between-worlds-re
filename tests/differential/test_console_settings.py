"""The console's settings (src/platform/system/console_settings, tests/system/console_settings_tests.cpp).

Not a differential test: nothing here runs the original, and nothing is read or written on disk. The tests are in
tests/system/console_settings_tests.cpp, built into one program with the module's sources. Each registered test names one
function in that program; its `FAILED file:line: what` lines become the failing checks."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/system/console_settings.h', 'src/platform/system/console_settings.cpp',
          'src/game/sdk/system_settings.h', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'tests/system/console_settings_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('console_settings_tests.exe' if sys.platform == 'win32' else 'console_settings_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('console_settings_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('console_settings_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test(name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['console_defaults', 'console_config', 'console_names']:
    _t(_n)
