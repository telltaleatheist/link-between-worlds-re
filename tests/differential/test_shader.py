"""The vertex shader reference (src/platform/gfx/shader, tests/gfx/shader_tests.cpp): hand-worked values.

Not a differential test: nothing here runs the original. Each registered test names one function in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/gfx/shader/shader.h', 'src/platform/gfx/shader/shader_float24.cpp', 'src/platform/gfx/shader/shader_binary.cpp', 'src/platform/gfx/shader/shader_run.cpp',
          'src/platform/gfx/shader/shader_disasm.cpp', 'tests/gfx/shader_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('shader_tests.exe' if sys.platform == 'win32' else 'shader_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('shader_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('shader_' + name[3:], sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120)
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['float24', 'arith', 'swizzle_mask', 'special', 'compare', 'address', 'if', 'call', 'loop', 'limits', 'modes', 'reader', 'disasm']:
    _t('sh_' + _n)
