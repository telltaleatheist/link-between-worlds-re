"""Our side of a start-up case that never ends (tests/objects/startup_run.py, ours): it is stopped, and the failure names
the case and the op it was in. The programs here loop on purpose, in place of the test program."""
import os
import sys
import tempfile
import time
from pathlib import Path

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

# Answers the first N ops, then loops.
LOOPS = """#!%s
import sys
sys.stdin.read()
for i in range(%d):
    print('answer', i, flush=True)
while True:
    pass
"""


@test('startup_hang', sources=['tests/objects/startup_run.py'])
def _hang(c):
    ops = ['main', 'one', 'two']
    limit = startup_run.OURS_SECS
    startup_run.OURS_SECS = 3
    try:
        with tempfile.TemporaryDirectory() as tmp:
            for n, where in ((0, "in op 0 'main'"), (2, "in op 2 'two'"), (3, 'after its last op')):
                exe = Path(tmp) / ('loops%d' % n)
                exe.write_text(LOOPS % (sys.executable, n))
                exe.chmod(0o755)
                t0 = time.time()
                try:
                    startup_run.ours(str(exe), '', ops, 'a test case 7')
                    said = 'it ended'
                except startup_run.OursHangs as e:
                    said = str(e)
                c.check(said == 'a test case 7: our side did not end in 3 s and was stopped, ' + where,
                        'a program that loops after %d ops: %s' % (n, said))
                c.check(time.time() - t0 < 60, 'it was stopped after %.0f s' % (time.time() - t0))
            exe = Path(tmp) / 'ends'
            exe.write_text('#!/bin/sh\ncat\nexit 4\n')
            exe.chmod(0o755)
            r = startup_run.ours(str(exe), 'h\n', ops, 'a test')
            c.check((r.returncode, r.stdout) == (4, 'h\nmain\none\ntwo\n'), 'a program that ends gives its exit code'
                    ' and output: %r' % ((r.returncode, r.stdout),))
    finally:
        startup_run.OURS_SECS = limit
