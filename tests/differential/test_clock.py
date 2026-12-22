"""The game's clock (src/platform/clock): 1/60 s steps owed from a fake host clock, the refresh hook, the tick.

Not a differential test: nothing here runs the original. The tests are in tests/clock/clock_tests.cpp, built into one
program with the module's sources and run with a fake clock (the tests hand begin_frame the times a display would give;
no real clock, window or sound). Each registered test names one function in that program; its `FAILED file:line: what`
lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/clock/game_clock.h', 'src/platform/clock/game_clock.cpp', 'src/platform/clock/step_wait.h',
          'src/platform/clock/step_wait.cpp', 'src/platform/input/toml_lite.h',
          'src/platform/input/toml_lite.cpp', 'tests/clock/clock_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('clock_tests.exe' if sys.platform == 'win32' else 'clock_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('clock_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ)
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('clock_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('clock_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['steps_per_second_at_any_refresh', 'zero_one_or_two_steps_per_frame', 'stall_is_capped',
           'tick_follows_game_time', 'refresh_hook_once_per_step', 'step_wait', 'config']:
    _t(_n)
