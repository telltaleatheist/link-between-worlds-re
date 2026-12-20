#!/usr/bin/env python3
"""Run the differential tests: the original ARM code in Unicorn against our sources built for the host.

    ALBW_TEST=name1,name2 python3 tests/differential/run_tests.py
    python3 tests/differential/run_tests.py --list | --all | --help

ALBW_TEST names the tests to run (comma-separated, whole names). Each prints `ok <name>` or `FAIL <name>` (then the
failing checks). --list prints the tests and the repo sources each reaches, as JSON. With no ALBW_TEST it runs nothing
and refuses, unless --all asks for every test (hours of machine time). An unknown argument is refused. Run through
tools/test_ledger.py, which skips what passed on unchanged code and passes --all itself. Needs the Python package
`unicorn` and a code.bin (tests/differential/arm_original.py).
"""
import argparse
import importlib
import json
import os
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import check  # noqa: E402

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
        print('run_tests: no ALBW_TEST: name the tests, or give --all to run every one (the ledger does that itself)',
              file=sys.stderr)
        return 2
    load()
    if args.list:
        print(json.dumps({n: {'module': mod + '.py', 'sources': list(src)}
                          for n, (fn, src, mod) in sorted(check.TESTS.items())}))
        return 0
    unknown = [t for t in want if t not in check.TESTS]
    if unknown:
        print('run_tests: not a test: ' + ', '.join(unknown), file=sys.stderr)
        return 2
    failed = 0
    for name, (fn, src, mod) in sorted(check.TESTS.items()):
        if want and name not in want:
            continue
        c = check.Checks()
        t0 = time.time()
        try:
            fn(c)
        except Exception as e:  # a crash is a failure with its reason, not a silent stop
            c.check(False, 'raised %s: %s' % (type(e).__name__, e))
        for line in c.lines:
            print('   ' + line)
        print('%s %s' % ('ok  ' if not c.failed else 'FAIL', name), flush=True)
        print('     %d checks, %d failed, %.1f s' % (c.total, c.failed, time.time() - t0), flush=True)
        failed += bool(c.failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
