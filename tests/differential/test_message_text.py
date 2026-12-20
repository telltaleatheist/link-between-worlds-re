"""A message as the text a box shows (src/platform/assets/message_text, tests/assets/message_text_tests.cpp): made-up messages only.

Not a differential test: nothing here runs the original. Each registered test names one function in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/assets/message_text.h', 'src/platform/assets/message_text.cpp', 'src/platform/assets/message.h',
          'src/platform/assets/message.cpp', 'tests/assets/message_text_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('message_text_tests.exe' if sys.platform == 'win32' else 'message_text_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('message_text_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('msgtext_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), 'mt_' + name], capture_output=True, text=True, timeout=120)
        done = [l for l in r.stdout.splitlines() if l.startswith('message_text_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[3]) - 1
    return _run


for _n in ['plain', 'tags', 'colors']:
    _t(_n)
