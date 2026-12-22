"""The program's deliberate stops and the test programs' fault handler (docs/native-objects.md, "Stops and their exit codes"): a small
program built with tests/native/quiet_faults.h and the stops' sources ends, case by case, by notPorted, originalFaults, the game's panic,
the kernel's stop when every game thread waits for ever, a write through null, or a raised SIGBUS, SIGFPE, SIGILL or SIGABRT. Each must end with its exit code and its line on stderr, never by a
signal. On macOS no crash report may appear for it in ~/Library/Logs/DiagnosticReports."""
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import native
from check import test

ROOT = native.ROOT
STOPS = ['src/game/common/not_ported.cpp', 'src/game/sdk/ctr_host.cpp', 'src/game/sdk/kernel.cpp']
NAME = 'albw_quiet_faults_probe'
PROBE = r'''
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "quiet_faults.h"
#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/kernel.h"

#if defined(__GNUC__)
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE
#endif
static NOINLINE int deep(int n) {   // a stack overflow: every frame holds a page of its own, so the stack runs out in a few thousand calls
    volatile char pad[4096];
    pad[0] = (char)n;
    return n <= 0 ? 0 : deep(n - 1) + pad[0];
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const char* what = argc > 1 ? argv[1] : "";
    std::printf("answered before the stop\n");   // the stops flush it; the fault handler can't (stdio is not safe in a handler)
    const bool stop = !std::strcmp(what, "notPorted") || !std::strcmp(what, "originalFaults") || !std::strcmp(what, "panic") ||
                      !std::strcmp(what, "hang") || !std::strcmp(what, "noLibrary");
    if (!stop) std::fflush(stdout);
    if (!std::strcmp(what, "notPorted")) albw::notPorted(0x0049BD4C);
    if (!std::strcmp(what, "noLibrary")) albw::noLibrary(0x0040D80C, "sound library");
    if (!std::strcmp(what, "originalFaults")) albw::originalFaults(0x0010DA88, "no room for the allocator");
    if (!std::strcmp(what, "panic")) albw::sdk::panic("a thread did not start", 0xC8A06C0D);
    if (!std::strcmp(what, "hang")) {   // the only game thread waits on a word no one will signal
        static int32_t never = 0;
        albw::sdk::kernel::arbitrateAddress(&never, albw::sdk::kernel::Arbitration::WaitIfLessThan, 1);
    }
    if (!std::strcmp(what, "null")) { volatile int* p = nullptr; *p = 1; }
    if (!std::strcmp(what, "recurse")) return deep(100000000);
    if (!std::strcmp(what, "SIGBUS")) std::raise(SIGBUS);
    if (!std::strcmp(what, "SIGFPE")) std::raise(SIGFPE);
    if (!std::strcmp(what, "SIGILL")) std::raise(SIGILL);
    if (!std::strcmp(what, "SIGABRT")) std::abort();
    return 0;
}
'''
# (argument, exit code, the line on stderr)
CASES = [('notPorted', 90, "the original's function at 0x0049BD4C is not ported yet"),
         ('originalFaults', 91, 'the original faults at 0x0010DA88 here: no room for the allocator'),
         ('panic', 92, 'the game stopped: a thread did not start (result 0xC8A06C0D)'),
         ('hang', 94, 'every game thread is waiting with no timeout: the 3DS would hang here'),
         ('noLibrary', 95, "no sound library set: the game's call to 0x0040D80C has nothing to answer it"),
         ('null', 93, 'the test program faulted: SIGSEGV at 0x0000000000000000'),
         ('SIGFPE', 93, 'the test program faulted: SIGFPE'),
         ('SIGILL', 93, 'the test program faulted: SIGILL'),
         ('SIGABRT', 93, 'the test program faulted: SIGABRT')]
RECURSE = 'recurse'   # a stack overflow: SIGSEGV (SIGBUS on some systems) on a stack with no room for the handler
if hasattr(signal, 'SIGBUS'):
    CASES.append(('SIGBUS', 93, 'the test program faulted: SIGBUS'))
REPORTS = Path.home() / 'Library' / 'Logs' / 'DiagnosticReports'


def reports():
    return {p.name for p in REPORTS.glob(NAME + '*')} if sys.platform == 'darwin' and REPORTS.is_dir() else set()


@test('quiet_faults', sources=['tests/differential/test_quiet_faults.py', 'tests/native/quiet_faults.h', 'src/game/common/not_ported.h',
                               'src/game/sdk/ctr_host.h', 'src/game/sdk/kernel.h'] + STOPS)
def run(c):
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / (NAME + '.cpp')
        exe = Path(tmp) / (NAME + ('.exe' if sys.platform == 'win32' else ''))
        src.write_text(PROBE)
        r = subprocess.run([native.compiler(), native.std_flag(), '-O1', '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'tests' / 'native'), str(src)]
                           + [str(ROOT / s) for s in STOPS] + ['-o', str(exe)], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('the probe did not build:\n' + r.stderr[-2000:])
        before = reports()
        for arg, code, line in CASES:
            if arg == 'null' and sys.platform == 'win32':
                line = line.split(' at ')[0]   # Windows' signal() gives no address
            p = subprocess.run([str(exe), arg], capture_output=True, text=True, timeout=60)
            c.check(p.returncode == code, '%s: exit %d (a negative one is death by that signal), wanted %d' % (arg, p.returncode, code))
            got = p.stderr.strip().splitlines()[-1:]
            if arg == 'SIGBUS' and got:   # macOS gives a raised SIGBUS an address (0); Linux gives none
                got = [got[0].split(' at ')[0]]
            c.check(got == [line], '%s: stderr %r, wanted %r' % (arg, p.stderr.strip()[-200:], line))
            c.check(p.stdout == 'answered before the stop\n', '%s: stdout %r' % (arg, p.stdout))
        if sys.platform != 'win32':   # Windows' signal() has no alternate stack, and its stack overflow is not a signal
            p = subprocess.run([str(exe), RECURSE], capture_output=True, text=True, timeout=120)
            last = p.stderr.strip().splitlines()[-1:] or ['']
            c.check(p.returncode == 93, 'recurse: exit %d (a negative one is death by that signal), wanted 93' % p.returncode)
            c.check(last[0].startswith(('the test program faulted: SIGSEGV', 'the test program faulted: SIGBUS')), 'recurse: stderr %r' % (p.stderr.strip()[-200:],))
        if sys.platform == 'darwin':
            time.sleep(3)   # the crash reporter writes its report a moment after the process ends
            new = sorted(reports() - before)
            c.check(not new, 'crash reports written for the probe: %s' % ', '.join(new))
