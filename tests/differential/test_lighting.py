"""The fragment lighting reference (src/platform/gfx/lighting, tests/gfx/lighting_tests.cpp): hand-worked values.

Not a differential test: nothing here runs the original. Each registered test names one function in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/gfx/lighting/lighting.h', 'src/platform/gfx/lighting/lighting.cpp', 'src/platform/gfx/combiner/combiner.h', 'tests/gfx/lighting_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('lighting_tests.exe' if sys.platform == 'win32' else 'lighting_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('lighting_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('lighting_' + name[3:], sources=MODULE)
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


for _n in ['diffuse_kinds', 'two_sided', 'table_inputs', 'lut_indexing', 'signed_in_loop', 'spot_distance', 'clamp_highlights',
           'geometric', 'bump', 'eight_lights', 'fresnel_shadow_config', 'registers']:
    _t('lt_' + _n)
