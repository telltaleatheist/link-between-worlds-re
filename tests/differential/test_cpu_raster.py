"""The CPU renderer's rasterizer (src/platform/gfx/cpu_render/raster, tests/gfx/cpu_raster_tests.cpp): made-up triangles, hand-worked pixels.

Not a differential test: nothing here runs the original. Each registered test names one function in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/gfx/cpu_render/raster.h', 'src/platform/gfx/cpu_render/raster.cpp', 'tests/gfx/cpu_raster_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('cpu_raster_tests.exe' if sys.platform == 'win32' else 'cpu_raster_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('cpu_raster_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('craster_' + name[3:], sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120)
        done = [l for l in r.stdout.splitlines() if ' checks, ' in l and l.endswith(' failed')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['fixed', 'fill_square', 'fill_fans', 'edges', 'clip', 'cull', 'depth', 'perspective']:
    _t('cr_' + _n)
