"""run_tests.py's arguments (ALBW-220): --help prints the usage, an unknown argument and a run with no ALBW_TEST are
refused, and --list still answers. Not a differential test: it starts the runner in a subprocess and never with --all,
so nothing else runs."""
import os
import subprocess
import sys

import native
from check import test

RUNNER = native.ROOT / 'tests' / 'differential' / 'run_tests.py'
SRC = ['tests/differential/test_runner_args.py', 'tests/differential/run_tests.py']


def run(*args, env_test=None):
    env = dict(os.environ)
    env.pop('ALBW_TEST', None)
    if env_test is not None:
        env['ALBW_TEST'] = env_test
    try:   # a runner that wrongly starts the tests is stopped, not waited for
        return subprocess.run([sys.executable, str(RUNNER), *args], capture_output=True, text=True, env=env, timeout=120)
    except subprocess.TimeoutExpired as e:
        out = e.stdout.decode(errors='replace') if isinstance(e.stdout, bytes) else e.stdout or ''
        return subprocess.CompletedProcess(e.cmd, -9, out, 'timed out: it ran tests')


@test('runner_args', sources=SRC)
def _runner_args(c):
    r = run('--help')
    c.check(r.returncode == 0 and 'ALBW_TEST' in r.stdout and '--all' in r.stdout and '--list' in r.stdout
            and 'ok ' not in r.stdout, '--help prints the usage and runs nothing: %r' % r.stdout[-300:])
    r = run('--bogus')
    c.check(r.returncode == 2 and 'unrecognized arguments: --bogus' in r.stderr and 'ok ' not in r.stdout,
            'an unknown argument is refused: %r' % r.stderr[-200:])
    r = run()
    c.check(r.returncode == 2 and 'no ALBW_TEST' in r.stderr and r.stdout == '',
            'no ALBW_TEST and no --all: refused, nothing run: %r %r' % (r.stdout[-200:], r.stderr[-200:]))
    r = run('--list')
    c.check(r.returncode == 0 and '"runner_args"' in r.stdout, '--list still answers, with this test in it')
    r = run(env_test='no_such_test')
    c.check(r.returncode == 2 and 'not a test: no_such_test' in r.stderr, 'ALBW_TEST is still read: %r' % r.stderr[-200:])
