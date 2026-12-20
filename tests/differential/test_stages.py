"""The BYAML reader and the stage reader (src/platform/assets/byaml, stage; tests/assets/byaml_tests.cpp) on files made up in the test: every node type in both
byte orders, hostile bytes, and a made-up stage and course. Not a differential test: nothing here runs the original. Each registered test names one function
in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/assets/byaml.h', 'src/platform/assets/byaml.cpp', 'src/platform/assets/stage.h', 'src/platform/assets/stage.cpp',
          'tests/assets/byaml_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('byaml_tests.exe' if sys.platform == 'win32' else 'byaml_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('byaml_tests did not build:\n' + r.stderr[-2500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('stages_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120)
        done = [l for l in r.stdout.splitlines() if l.startswith('byaml_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[3]) - 1
    return _run


for _n in ['by_all_types', 'by_v1', 'by_roots', 'by_hostile', 'by_limits', 'st_reads', 'st_refuses', 'st_course']:
    _t(_n)
