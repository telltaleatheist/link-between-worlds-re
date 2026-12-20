"""tests/differential/run_capped.py, the memory cap every test runs under, on made-up children.

Not a differential test: nothing here runs the original or reads a game file. Each case starts run_capped over a short
Python child: one that leaves the cap's process group (as REA does with Ghidra's JVM) and grows past the cap, one that
leaves a process behind in a session of its own and exits, and one that only prints and exits, to show its output and
exit code come through unchanged (the reason tools/test_ledger.py leaves run_capped out of the fingerprints).
"""
import os
import subprocess
import sys
import tempfile
import time

import native
from check import test

ROOT = native.ROOT
CAPPED = str(ROOT / 'tests' / 'differential' / 'run_capped.py')
SRC = ['tests/differential/test_run_capped.py', 'tests/differential/run_capped.py']

# A process in a session of its own that holds `mb` MB, writes its pid to `pidfile`, and waits.
HOLDER = ("import os, sys, time\n"
          "b = bytearray(int(sys.argv[1]) << 20)\n"
          "for i in range(0, len(b), 4096): b[i] = 1\n"
          "open(sys.argv[2], 'w').write(str(os.getpid()))\n"
          "time.sleep(60)\n")


def alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    out = subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()
    return bool(out) and not out.startswith('Z')


def wait_for(path, secs=20):
    end = time.time() + secs
    while time.time() < end and not (os.path.isfile(path) and open(path).read().strip()):
        time.sleep(0.1)
    return int(open(path).read()) if os.path.isfile(path) and open(path).read().strip() else None


def capped(mem_gb, child, secs=60):
    return subprocess.run([sys.executable, CAPPED, '--mem-gb', str(mem_gb), '--secs', str(secs), '--', sys.executable, '-c', child],
                          capture_output=True, text=True, timeout=secs + 30)


def reap(pid):
    if pid and alive(pid):
        os.kill(pid, 9)


@test('run_capped_family', sources=SRC)
def _family(c):
    with tempfile.TemporaryDirectory() as tmp:
        holder = os.path.join(tmp, 'holder.py')
        open(holder, 'w').write(HOLDER)

        # 1. Over the cap from another session: counted, killed, exit 125.
        pidfile = os.path.join(tmp, 'p1')
        child = ("import subprocess, sys\n"
                 "subprocess.Popen([sys.executable, %r, '400', %r], start_new_session=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).wait()\n" % (holder, pidfile))
        r = capped(0.2, child)
        pid = wait_for(pidfile, 1)
        try:
            c.check(r.returncode == 125, 'a child in a session of its own still counts toward the cap: exit %d\n%s' % (r.returncode, r.stderr[-300:]))
            c.check(pid is None or not alive(pid), 'and it is killed with the rest')
        finally:
            reap(pid)

        # 2. Left behind: the child starts a holder in its own session (not holding the output pipes, so nothing waits for it)
        # and exits; the holder goes when the child ends.
        pidfile = os.path.join(tmp, 'p2')
        child = ("import subprocess, sys, time, os\n"
                 "subprocess.Popen([sys.executable, %r, '20', %r], start_new_session=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)\n"
                 "while not os.path.isfile(%r): time.sleep(0.05)\n"
                 "time.sleep(1.5)\n" % (holder, pidfile, pidfile))
        r = capped(2, child)
        pid = wait_for(pidfile, 1)
        try:
            time.sleep(0.3)
            c.check(r.returncode == 0, 'the child exits 0 and so does the cap: %d' % r.returncode)
            c.check(pid is not None and not alive(pid), 'what it left in a session of its own is killed when it ends')
        finally:
            reap(pid)

        # 3. Pass-through: output, environment and exit code as the child gave them; the cap's own lines are on stderr.
        child = "import os, sys\nprint('ok alpha'); print('FAIL beta'); print(os.environ.get('CAP_PROBE')); sys.exit(3)\n"
        r = subprocess.run([sys.executable, CAPPED, '--mem-gb', '2', '--secs', '60', '--', sys.executable, '-c', child],
                           capture_output=True, text=True, timeout=90, env=dict(os.environ, CAP_PROBE='kept'))
        c.check(r.stdout == 'ok alpha\nFAIL beta\nkept\n', 'stdout and the environment come through unchanged: %r' % r.stdout)
        c.check(r.returncode == 3, 'and the exit code: %d' % r.returncode)
        c.check(all(l.startswith('run_capped:') for l in r.stderr.splitlines()), 'the cap writes only run_capped: lines: %r' % r.stderr)
