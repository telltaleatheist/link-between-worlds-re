#!/usr/bin/env python3
"""Run the differential tests: the original ARM code in Unicorn against our sources built for the host.

    ALBW_TEST=name1,name2 python3 tests/differential/run_tests.py
    python3 tests/differential/run_tests.py --list | --all | --help

ALBW_TEST names the tests to run (comma-separated, whole names). Each prints `ok <name>` or `FAIL <name>` (then the
failing checks). --list prints the tests and the repo sources each reaches (check.sources_of), as JSON; the ledger
follows their includes (tools/source_closure.py). With no ALBW_TEST it runs nothing
and refuses, unless --all asks for every test (hours of machine time). An unknown argument is refused. Run through
tools/test_ledger.py, which skips what passed on unchanged code and names the tests in ALBW_TEST. Needs the Python
package `unicorn` and a code.bin (tests/differential/arm_original.py).

The guard: while a test runs, every compiler command it starts through subprocess.run is asked again with -MM for
the files it reads, and each repo file among them that the test's fingerprint does not cover (its sources and their
includes, as the ledger follows them) fails the test. So a build that compiles or includes more than its test lists
fails at once instead of passing on code its fingerprint never saw. A build cached from an earlier test in the same
run is not asked again. It also fails a test one of whose Python files makes Unicorn's own emulator: the original runs
in arm_original.Emulator (docs/testing.md, "Hooks and limits").
"""
import argparse
import importlib
import json
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(ROOT / 'tools'))

import check  # noqa: E402
import native  # noqa: E402
import source_closure  # noqa: E402

_run = subprocess.run
_guard = {'allowed': None, 'stray': set()}
_SOURCE = ('.c', '.cc', '.cpp', '.cxx', '.m', '.mm')


def _read(rel):
    p = ROOT / rel
    return p.read_bytes() if p.is_file() else None


def _repo_rel(path):
    try:
        rel = Path(path).resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return None
    return None if rel.startswith('build/') else rel


def _in_harness(rel):
    """A file the ledger fingerprints for every test (its harness hash: tests/differential/ but for the test modules
    and run_capped.py, and tests/native/; tools/test_ledger.py's HARNESS_DIRS), or one of the harness's own library
    (native.SOURCES, built once by whichever test first asks for it; only the tests that call those functions read
    their results, and those tests list them)."""
    if rel.startswith('tests/native/') or rel in _common():
        return True
    return (rel.startswith('tests/differential/') and not Path(rel).name.startswith('test_')
            and rel != 'tests/differential/run_capped.py')


_common_files = []


def _common():
    if not _common_files:
        _common_files.append(set(source_closure.closure(_read, [s for s, _ in native.SOURCES])))
    return _common_files[0]


def _reads(cmd):
    """The files a compiler command reads, as the compiler lists them (-MM), or None when it cannot say."""
    keep, skip = [], False
    for a in cmd[1:]:
        if skip:
            skip = False
            continue
        if a in ('-o', '-MF', '-MT', '-framework'):
            skip = True
            continue
        if a in ('-c', '-shared', '-pthread') or a.startswith(('-l', '-L', '-Wl,', '-fsanitize', '-M')):
            continue
        keep.append(a)
    if not any(a.endswith(_SOURCE) for a in keep):
        return None
    r = _run([cmd[0], '-MM', '-w'] + keep, capture_output=True, text=True)
    if r.returncode:
        return None
    return [w for w in r.stdout.replace('\\\n', ' ').split() if not w.endswith(':')]


def _guarded_run(cmd, *args, **kw):
    if _guard['allowed'] is not None and isinstance(cmd, (list, tuple)) and cmd and cmd[0] == native.compiler():
        for f in _reads([str(a) for a in cmd]) or ():
            rel = _repo_rel(f)
            if rel and rel not in _guard['allowed'] and not _in_harness(rel):
                _guard['stray'].add(rel)
    return _run(cmd, *args, **kw)

MODULES = sorted(p.stem for p in HERE.glob('test_*.py'))   # every test module beside this file


def load():
    for m in MODULES:
        importlib.import_module(m)


def main(argv=None):
    ap = argparse.ArgumentParser(prog='run_tests.py', description='Run the differential tests named by ALBW_TEST '
                                 '(comma-separated, whole names). Run them through tools/test_ledger.py.')
    ap.add_argument('--list', action='store_true', help='print the tests and the sources each reaches, as JSON')
    ap.add_argument('--all', action='store_true', help='run every test when ALBW_TEST is unset (hours of machine time)')
    args = ap.parse_args(argv)   # --help prints this and exits; an unknown argument is refused (exit 2)
    want = [t for t in os.environ.get('ALBW_TEST', '').split(',') if t]
    if not args.list and not want and not args.all:
        print('run_tests: no ALBW_TEST: name the tests, or give --all to run every one (the ledger names them itself)',
              file=sys.stderr)
        return 2
    load()
    if args.list:
        print(json.dumps({n: {'module': mod + '.py',
                              'sources': [s for s in check.sources_of(n) if s != 'tests/differential/' + mod + '.py']}
                          for n, (fn, src, mod) in sorted(check.TESTS.items())}))
        return 0
    unknown = [t for t in want if t not in check.TESTS]
    if unknown:
        print('run_tests: not a test: ' + ', '.join(unknown), file=sys.stderr)
        return 2
    failed = 0
    subprocess.run = _guarded_run
    for name, (fn, src, mod) in sorted(check.TESTS.items()):
        if want and name not in want:
            continue
        c = check.Checks()
        t0 = time.time()
        _guard['allowed'] = set(source_closure.closure(_read, check.sources_of(name)))
        _guard['stray'] = set()
        try:
            fn(c)
        except Exception as e:  # a crash is a failure with its reason, not a silent stop
            c.check(False, 'raised %s: %s' % (type(e).__name__, e))
        for rel in sorted(_guard['stray']):
            c.check(False, 'its build reads %s, which its fingerprint does not cover: list it in the test\'s sources'
                           ' (or the build\'s, check.build)' % rel)
        for rel in sorted(f for f in _guard['allowed'] if f.endswith('.py')):
            for how in check.past_emulator(rel, (_read(rel) or b'').decode('utf-8', 'replace')):
                c.check(False, '%s: %r: the original runs in arm_original.Emulator only (docs/testing.md, "Hooks and '
                               'limits")' % (rel, how))
        _guard['allowed'] = None
        for line in c.lines:
            print('   ' + line)
        print('%s %s' % ('ok  ' if not c.failed else 'FAIL', name), flush=True)
        print('     %d checks, %d failed, %.1f s' % (c.total, c.failed, time.time() - t0), flush=True)
        failed += bool(c.failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
