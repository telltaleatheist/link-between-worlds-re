"""The runtime layout reader (src/platform/assets/layout, tests/assets/layout_tests.cpp) and directional focus navigation
(src/platform/ui/focus_nav, tests/ui/focus_nav_tests.cpp).

Not differential tests: nothing here runs the original or reads a game file. Each program is built from the module's sources and the
test file (standard library only, so it builds on Windows too); each registered test names one function in a program, and its
`FAILED file:line: what` lines become the failing checks."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
PROGRAMS = {
    'layout_tests': ['src/platform/assets/layout.h', 'src/platform/assets/layout.cpp', 'tests/assets/layout_tests.cpp', 'tests/native/quiet_faults.h'],
    'focus_nav_tests': ['src/platform/ui/focus_nav.h', 'src/platform/ui/focus_nav.cpp', 'tests/ui/focus_nav_tests.cpp', 'tests/native/quiet_faults.h'],
    'layout_anim_tests': ['src/platform/assets/layout.h', 'src/platform/assets/layout.cpp', 'src/platform/assets/layout_anim.h',
                          'src/platform/assets/layout_anim.cpp', 'src/platform/ui/focus_nav.h', 'src/platform/ui/focus_nav.cpp',
                          'src/platform/ui/page_targets.h', 'src/platform/ui/page_targets.cpp', 'tests/assets/layout_anim_tests.cpp', 'tests/native/quiet_faults.h'],
}
_exe = {}


def exe(program):
    if program not in _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / (program + ('.exe' if sys.platform == 'win32' else ''))
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in PROGRAMS[program] if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(program + ' did not build:\n' + r.stderr[-1500:])
        _exe[program] = path
    return _exe[program]


def run(c, program, name):
    r = subprocess.run([str(exe(program)), name], capture_output=True, text=True, timeout=300)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith(program + ':')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1


def _t(test_name, program, fn):
    @test(test_name, sources=PROGRAMS[program])
    def _run(c):
        run(c, program, fn)
    return _run


for _n in ['lr_tree', 'lr_rects', 'lr_rotation', 'lr_parts', 'lr_hostile']:
    _t('layoutrt_' + _n, 'layout_tests', _n)
for _n in ['fn_grid', 'fn_row', 'fn_gap_hidden', 'fn_cone_score', 'fn_wrap']:
    _t('focusnav_' + _n, 'focus_nav_tests', _n)
for _n in ['ar_curves', 'ar_frame', 'ar_parse', 'ar_apply', 'ar_open', 'ar_hostile']:
    _t('animrt_' + _n, 'layout_anim_tests', _n)
