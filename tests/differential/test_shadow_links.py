"""Arriving Shadow Links (src/platform/system/shadow_links, tests/system/shadow_links_tests.cpp).

Not a differential test: nothing here runs the original. The tests are in tests/system/shadow_links_tests.cpp, built into one
program with the module's sources, the save store and the game clock, and run in a scratch write folder (ALBW_WRITE_DIR, made
under the build folder; the program refuses to run without one). Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks. No dependencies beyond the standard library, so it builds on Windows."""
import os
import shutil
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/system/shadow_links.h', 'src/platform/system/shadow_links.cpp', 'src/platform/system/streetpass_box.h',
          'src/platform/system/streetpass_box.cpp', 'src/game/streetpass/bounty_rule.h', 'src/game/streetpass/bounty_rule.cpp',
          'src/platform/fs/save_store.h', 'src/platform/fs/save_store.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'src/platform/text/string_table.h', 'src/platform/text/string_table.cpp', 'shared/strings.csv', 'tests/system/shadow_links_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('shadow_links_tests.exe' if sys.platform == 'win32' else 'shadow_links_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('shadow_links_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    native.build_dir().mkdir(parents=True, exist_ok=True)
    scratch = tempfile.mkdtemp(prefix='shadowlinks_', dir=str(native.build_dir()))
    try:
        env = dict(os.environ, ALBW_WRITE_DIR=scratch, ALBW_ROOT=str(ROOT))
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=scratch, timeout=300)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('shadow_links_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test(name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['shadow_arrival_timing', 'shadow_limit', 'shadow_bounty_by_hand', 'shadow_matching', 'shadow_validator', 'shadow_names', 'shadow_seeded', 'shadow_config', 'shadow_persist']:
    _t(_n)
