"""Damaged message files (docs/messages.md, "A damaged file"; tests/assets/damaged_message_tests.cpp): LibMessageStudio's
readers (src/game/message/lms.cpp) stop at the read that would leave the file. Not a differential test: the original reads
on in the heap there. The files are made up, and the program is built under the address and undefined-behavior sanitizers."""
import os
import subprocess
import sys

import native
from check import test
from test_sound import SANITIZER_OPTIONS, _sanitizers

MODULE = ['src/game/message/lms.h', 'src/game/message/lms.cpp', 'src/game/common/record_leaves.h',
          'src/game/common/record_leaves.cpp', 'src/game/common/field_access.h', 'src/game/common/not_ported.h',
          'tests/assets/damaged_message_tests.cpp', 'tests/native/quiet_faults.h', 'tests/differential/test_sound.py']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('damaged_message_tests.exe' if sys.platform == 'win32' else 'damaged_message_tests')
        r = subprocess.run([native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(native.ROOT),
                            '-I' + str(native.ROOT / 'src')] + _sanitizers() +
                           [str(native.ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)],
                           capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('damaged_message_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('damaged_messages_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, cwd=str(native.build_dir()), timeout=300,
                           env=dict(os.environ, ASAN_OPTIONS=SANITIZER_OPTIONS, UBSAN_OPTIONS=SANITIZER_OPTIONS))
        done = [l for l in r.stdout.splitlines() if l.startswith('damaged_message_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-600:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[1]) - 1
    return _run


for _n in ('stops', 'sweep'):
    _t(_n)
