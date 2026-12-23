"""Damaged BYAML files (docs/assets.md, "A damaged file"; tests/assets/damaged_byaml_tests.cpp): the game's reader
(src/game/common/byaml_iter.cpp) answers "not found" where a read would leave the file. Not a differential test: the
original reads on in the heap there. The files are made up, and the program is built under the address and
undefined-behavior sanitizers."""
import os
import subprocess
import sys

import native
from check import test
from test_sound import SANITIZER_OPTIONS, _sanitizers

MODULE = ['src/game/common/byaml_iter.h', 'src/game/common/byaml_iter.cpp', 'tests/assets/damaged_byaml_tests.cpp',
          'tests/native/quiet_faults.h', 'tests/differential/test_sound.py']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('damaged_byaml_tests.exe' if sys.platform == 'win32' else 'damaged_byaml_tests')
        r = subprocess.run([native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(native.ROOT),
                            '-I' + str(native.ROOT / 'src')] + _sanitizers() +
                           [str(native.ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)],
                           capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('damaged_byaml_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('byaml_damaged_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, cwd=str(native.build_dir()), timeout=300,
                           env=dict(os.environ, ASAN_OPTIONS=SANITIZER_OPTIONS, UBSAN_OPTIONS=SANITIZER_OPTIONS))
        done = [l for l in r.stdout.splitlines() if l.startswith('damaged_byaml_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-600:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[1]) - 1
    return _run


for _n in ('guards', 'cut', 'sweep'):
    _t(_n)
