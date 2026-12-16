#!/usr/bin/env python3
"""The test ledger: a test that passed is not run again on the same code.

    tools/test_ledger.py run [--tests a,b,...] [--force] [--reason TEXT] [--mem-gb N] [--secs N]
    tools/test_ledger.py status [--tests a,b,...]
    tools/test_ledger.py selftest

The differential tests (tests/differential/run_tests.py) run through it. Each test's fingerprint is the content of
everything it reaches: the harness (tests/differential/ except the tests' own modules, tests/native/), the test's own
module, the repo sources it lists (@test(..., sources=[...])), the host compiler's and Unicorn's versions, and the
code.bin it runs against (its SHA-1: the original is the other side of every comparison). A change to one test's module
or sources marks only that test "not run on this code"; a change to the harness marks them all.

`run` skips each requested test (all of them, without --tests) whose last result on this fingerprint is a pass, runs
the rest in one process under tests/differential/run_capped.py (ALBW_TEST names them), and adds one line to the ledger
for each `ok` or `FAIL` the runner prints. A test that failed, or never ran on this code, runs. --force runs them all
and marks its lines "forced", with the --reason it requires. Two runs need a --reason too, logged on their lines: one
without --tests (the whole suite) and one the ledger estimates at 30 minutes or more (the sum of each test's last
recorded time, from any code; a test with no time recorded counts as none).

The ledger is one JSON line a result: test, repo, fingerprint, result, time, commit, secs, "reason" when one was given,
and "forced" when forced. It is $ALBW_TEST_LEDGER (one file shared by every checkout and worktree on the machine, so a
test passed in one is not run again in another), else build/test-ledger.jsonl in the repo. Every `run` and `status` prints
`ledger: <path>` first, so a wrong file shows at once. `run` without $ALBW_TEST_LEDGER is refused unless --local-ledger says
the repo's own file is meant (a private ledger makes every test look unrun, and they get run again for nothing).

Adapted from the MechCommander rebuild's ledger (the same rules; Python tests instead of a Ninja build).
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

try:
    import fcntl  # the lock between worktrees writing at once; Windows has none
except ImportError:
    fcntl = None

TOOL_ROOT = Path(__file__).resolve().parent.parent
RUNNER = 'tests/differential/run_tests.py'
HARNESS_DIRS = ('tests/differential', 'tests/native')
RESULT_LINE = re.compile(r'^(ok|FAIL)\s+(\S+)\s*$')
LONG_RUN_SECS = 30 * 60


def die(msg):
    print('test_ledger: ' + msg, file=sys.stderr)
    sys.exit(2)


def ledger_path(root):
    if os.environ.get('ALBW_TEST_LEDGER'):
        return Path(os.environ['ALBW_TEST_LEDGER'])
    return root / 'build' / 'test-ledger.jsonl'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def python_for(root):
    return os.environ.get('ALBW_TEST_PYTHON') or sys.executable


def list_tests(root):
    """{test: {module, sources}} as the runner reports it."""
    r = subprocess.run([python_for(root), str(root / RUNNER), '--list'], capture_output=True, text=True, cwd=str(root))
    if r.returncode:
        die('the runner could not list its tests (is the `unicorn` Python package installed?): '
            + (r.stderr.strip() or r.stdout.strip())[-400:])
    return json.loads(r.stdout.strip().splitlines()[-1])


def tool_versions(root):
    py = python_for(root)
    uni = subprocess.run([py, '-c', 'import unicorn;print(unicorn.__version__)'], capture_output=True, text=True)
    cxx = subprocess.run([os.environ.get('CXX', 'clang++'), '--version'], capture_output=True, text=True)
    return 'python %s\nunicorn %s\ncompiler %s\n' % (
        subprocess.run([py, '-c', 'import sys;print(*sys.version_info[:2], sep=".")'],
                       capture_output=True, text=True).stdout.strip(),
        uni.stdout.strip(), (cxx.stdout.splitlines() or [''])[0])


def code_bin_sha1(root):
    p = Path(os.environ.get('ALBW_CODE_BIN') or root / 'code.bin')
    if not p.is_file():
        die('no code.bin at %s: the tests run the original code (ALBW_CODE_BIN names it)' % p)
    return hashlib.sha1(p.read_bytes()).hexdigest()


def harness_hash(root, test_modules):
    """The shared part: every file of the harness folders except the tests' own modules, the ledger left out."""
    h = hashlib.sha256()
    for d in HARNESS_DIRS:
        base = root / d
        for f in sorted(p for p in base.rglob('*') if p.is_file() and '__pycache__' not in p.parts
                        and p.name not in test_modules and not p.name.startswith('.')):
            h.update(('%s\t%s\n' % (f.relative_to(root).as_posix(), sha(f.read_bytes()))).encode())
    return h.hexdigest()


def fingerprints(root, tests):
    common = hashlib.sha256()
    common.update(tool_versions(root).encode())
    common.update(('code.bin %s\n' % code_bin_sha1(root)).encode())
    common.update(harness_hash(root, {t['module'] for t in tests.values()}).encode())
    out = {}
    for name, t in tests.items():
        h = hashlib.sha256(common.digest())
        files = [Path(HARNESS_DIRS[0]) / t['module']] + [Path(s) for s in sorted(t['sources'])]
        for f in files:
            p = root / f
            h.update(('%s\t%s\n' % (f.as_posix(), sha(p.read_bytes()) if p.is_file() else '<missing>')).encode())
        out[name] = h.hexdigest()[:20]
    return out


def git(root, *args):
    r = subprocess.run(['git', '-C', str(root), *args], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else ''


def repo_name(root, given):
    return given or Path(git(root, 'rev-parse', '--show-toplevel') or root).name


def read_ledger(path):
    out = []
    if path.is_file():
        with open(path, encoding='utf-8') as f:
            for line in f:
                try:
                    out.append(json.loads(line))
                except ValueError:
                    pass
    return out


def append_ledger(path, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, 'a', encoding='utf-8') as f:
        if fcntl:
            fcntl.flock(f, fcntl.LOCK_EX)
        for r in rows:
            f.write(json.dumps(r, sort_keys=True) + '\n')
        f.flush()
        if fcntl:
            fcntl.flock(f, fcntl.LOCK_UN)


def estimate_secs(rows, repo, tests):
    """The sum of each test's last recorded time in this repo, on any code (none recorded: 0)."""
    last = {}
    for r in rows:
        if r.get('repo') == repo and 'secs' in r:
            last[r['test']] = r['secs']
    return sum(last.get(t, 0) for t in tests)


def last_results(rows, test, fp):
    last = None
    for r in rows:
        if r.get('test') == test and r.get('fingerprint') == fp:
            last = r
    return last


def prepare(args, root):
    tests = list_tests(root)
    fps = fingerprints(root, tests)
    requested = [t for t in (args.tests.split(',') if args.tests else sorted(tests)) if t]
    unknown = [t for t in requested if t not in tests]
    if unknown:
        die('not a test: %s (the whole name, as @test() gives it)' % ', '.join(unknown))
    return tests, fps, requested


def announce(root):
    where = 'ALBW_TEST_LEDGER' if os.environ.get('ALBW_TEST_LEDGER') else 'the repo\'s own file; ALBW_TEST_LEDGER is not set'
    print('ledger: %s (%s)' % (ledger_path(root), where))
    if not os.environ.get('ALBW_TEST_LEDGER'):
        print('warning: ALBW_TEST_LEDGER is not set; tests that passed in the shared ledger look unrun here (Dispatch note #828)')


def cmd_status(args, root):
    announce(root)
    tests, fps, requested = prepare(args, root)
    rows = read_ledger(ledger_path(root))
    for t in requested:
        r = last_results(rows, t, fps[t])
        if r and r['result'] == 'ok':
            print('  %s: passed on this code %s (fingerprint %s)' % (t, r['time'], fps[t]))
        elif r:
            print('  %s: FAILED on this code %s' % (t, r['time']))
        else:
            print('  %s: not run on this code (fingerprint %s)' % (t, fps[t]))
    return 0


def utc_now():
    return datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)


def cmd_run(args, root):
    if not os.environ.get('ALBW_TEST_LEDGER') and not args.local_ledger:
        die('ALBW_TEST_LEDGER is not set, so this would use the repo\'s own ledger (%s) and run tests the shared one already '
            'has passed (Dispatch note #828 says where the shared file is). Set ALBW_TEST_LEDGER to it, or pass --local-ledger '
            'if the private one is meant.'
            % ledger_path(root))
    announce(root)
    reason = (args.reason or '').strip()
    if args.force and not reason:
        die('--force needs --reason "why these run again on code they passed on" (it goes in the ledger)')
    if not args.tests and not reason:
        die('no --tests: the whole suite runs only with --reason "why all of it" (it goes in the ledger); '
            'pick --tests by what changed')
    tests, fps, requested = prepare(args, root)
    path = ledger_path(root)
    rows_before = read_ledger(path)
    repo = repo_name(root, args.repo)
    to_run = []
    for t in requested:
        r = last_results(rows_before, t, fps[t])
        if r and r['result'] == 'ok' and not args.force:
            print('%s: passed on this code %s, not run' % (t, r['time']))
        else:
            to_run.append(t)
    if not to_run:
        print('test_ledger: all %d passed on this code; nothing run' % len(requested))
        return 0
    est = estimate_secs(rows_before, repo, to_run)
    if est >= LONG_RUN_SECS and not reason:
        die('%d to run, about %.0f min from their last times: a run of 30 min or more needs --reason "why" '
            '(it goes in the ledger)' % (len(to_run), est / 60))
    env = dict(os.environ)
    env.pop('ALBW_TEST', None)
    if set(to_run) != set(tests):
        env['ALBW_TEST'] = ','.join(to_run)
    env.setdefault('SDL_VIDEO_DRIVER', 'dummy')
    env.setdefault('SDL_AUDIO_DRIVER', 'dummy')
    if args.force:
        print('test_ledger: --force: %d run whatever the ledger says; logged as forced: %s' % (len(to_run), reason))
    capped = root / 'tests' / 'differential' / 'run_capped.py'
    cmd = [sys.executable, str(capped), '--mem-gb', str(args.mem_gb), '--secs', str(args.secs), '--',
           python_for(root), str(root / RUNNER)]
    proc = subprocess.Popen(cmd, env=env, cwd=str(root), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors='replace', bufsize=1)
    seen, secs = {}, {}
    mark = time.monotonic()
    for line in proc.stdout:
        sys.stdout.write(line)
        m = RESULT_LINE.match(line.rstrip('\n'))
        if m:
            now_m = time.monotonic()
            seen[m.group(2)] = m.group(1)
            secs[m.group(2)] = round(now_m - mark, 2)
            mark = now_m
    code = proc.wait()
    now = datetime.datetime.now().astimezone().isoformat(timespec='seconds')
    commit = git(root, 'rev-parse', '--short=12', 'HEAD')
    rows = []
    for t, result in seen.items():
        if t not in fps:
            continue
        row = {'test': t, 'repo': repo, 'fingerprint': fps[t], 'result': result, 'time': now, 'commit': commit,
               'secs': secs[t]}
        if reason:
            row['reason'] = reason
        if args.force:
            row['forced'] = True
        rows.append(row)
    append_ledger(path, rows)
    missing = [t for t in to_run if t not in seen]
    failed = [t for t, r in seen.items() if r != 'ok']
    print('test_ledger: %d recorded in %s; %d failed%s%s' % (
        len(seen), path, len(failed),
        '; not reported (left out, or the run stopped): ' + ', '.join(missing) if missing else '',
        '; run_capped exit %d' % code if code else ''))
    return 1 if failed or missing or code else 0


# The self-test: a small project with the same layout, two tests, a runner that prints the same lines.
SELF_RUNNER = r'''import json, os, sys
from pathlib import Path
root = Path(__file__).resolve().parents[2]
TESTS = {'alpha': ('test_a.py', ['src/a.txt']), 'beta': ('test_b.py', ['src/b.txt'])}
if '--list' in sys.argv:
    print(json.dumps({n: {'module': m, 'sources': s} for n, (m, s) in TESTS.items()}))
    sys.exit(0)
want = [t for t in os.environ.get('ALBW_TEST', '').split(',') if t]
bad = 0
for n, (m, s) in sorted(TESTS.items()):
    if want and n not in want:
        continue
    ok = (root / s[0]).read_text().strip() != 'broken'
    print('%s %s' % ('ok  ' if ok else 'FAIL', n))
    bad += not ok
sys.exit(1 if bad else 0)
'''


def selftest():
    tmp = Path(tempfile.mkdtemp(prefix='albw-ledger-'))
    checks = []

    def check(what, ok, detail=''):
        checks.append(bool(ok))
        print('%s %s' % ('ok  ' if ok else 'FAIL', what) + ('' if ok else '\n' + str(detail)))
    try:
        root = tmp / 'proj'
        (root / 'tests/differential').mkdir(parents=True)
        (root / 'tests/native').mkdir(parents=True)
        (root / 'src').mkdir()
        shutil.copy(Path(__file__).resolve().parent.parent / 'tests/differential/run_capped.py',
                    root / 'tests/differential/run_capped.py')
        (root / RUNNER).write_text(SELF_RUNNER)
        for n in ('test_a.py', 'test_b.py'):
            (root / 'tests/differential' / n).write_text('# test\n')
        (root / 'src/a.txt').write_text('1\n')
        (root / 'src/b.txt').write_text('1\n')
        (root / 'tests/native/h.cpp').write_text('// harness\n')
        fake = tmp / 'code.bin'
        fake.write_bytes(b'original')
        env = dict(os.environ, ALBW_TEST_LEDGER=str(tmp / 'ledger.jsonl'), ALBW_CODE_BIN=str(fake))
        quiet = dict(capture_output=True, text=True, cwd=str(root), env=env)
        # the ledger finds the project from its own place: copy it in
        (root / 'tools').mkdir()
        shutil.copy(Path(__file__).resolve(), root / 'tools/test_ledger.py')
        me = [sys.executable, str(root / 'tools/test_ledger.py')]

        def run(*a):
            return subprocess.run(me + list(a), **quiet)

        def lines():
            p = tmp / 'ledger.jsonl'
            return p.read_text().splitlines() if p.is_file() else []
        bare = dict(env); bare.pop('ALBW_TEST_LEDGER')
        r = subprocess.run(me + ['run', '--tests', 'alpha'], **dict(quiet, env=bare))
        check('a run without ALBW_TEST_LEDGER is refused and names the private file', r.returncode == 2 and
              'ALBW_TEST_LEDGER' in r.stderr and 'test-ledger.jsonl' in r.stderr and not (root / 'build/test-ledger.jsonl').exists(), r.stderr)
        r = subprocess.run(me + ['run', '--tests', 'alpha', '--local-ledger'], **dict(quiet, env=bare))
        check('--local-ledger runs on the repo\'s own file and says so', r.returncode == 0 and
              'ledger: ' in r.stdout and 'not set' in r.stdout and (root / 'build/test-ledger.jsonl').is_file(), r.stdout + r.stderr)
        r = run('status', '--tests', 'alpha')
        check('status without the variable warns',
              'warning: ALBW_TEST_LEDGER is not set' in subprocess.run(me + ['status', '--tests', 'alpha'], **dict(quiet, env=bare)).stdout, '')
        check('status names the shared file', r.stdout.startswith('ledger: %s ' % (tmp / 'ledger.jsonl')) and 'ALBW_TEST_LEDGER' in r.stdout.splitlines()[0], r.stdout)
        r = run('run')
        check('a whole-suite run without --reason is refused', r.returncode == 2 and '--reason' in r.stderr, r.stderr)
        r = run('run', '--tests', 'alpha,beta')
        check('the first run runs both and records them', r.returncode == 0 and len(lines()) == 2, r.stdout + r.stderr)
        r = run('run', '--tests', 'alpha,beta')
        check('the same code is not run again', r.returncode == 0 and len(lines()) == 2 and 'nothing run' in r.stdout,
              r.stdout)
        (root / 'src/b.txt').write_text('2\n')
        r = run('run', '--tests', 'alpha,beta')
        check('a changed source reruns only the test that reaches it',
              r.returncode == 0 and len(lines()) == 3 and 'alpha: passed' in r.stdout, r.stdout + r.stderr)
        (root / 'tests/native/h.cpp').write_text('// harness 2\n')
        r = run('run', '--tests', 'alpha,beta')
        check('a changed harness file reruns every test', r.returncode == 0 and len(lines()) == 5, r.stdout)
        fake.write_bytes(b'another original')
        r = run('run', '--tests', 'alpha')
        check('a different code.bin reruns', r.returncode == 0 and len(lines()) == 6, r.stdout)
        r = run('run', '--tests', 'alpha', '--force')
        check('--force needs a --reason', r.returncode == 2 and '--reason' in r.stderr, r.stderr)
        r = run('run', '--tests', 'alpha', '--force', '--reason', 'checking the ledger')
        rows = [json.loads(l) for l in lines()]
        check('a forced run is logged as forced with its reason', r.returncode == 0 and len(rows) == 7 and
              rows[-1].get('forced') is True and rows[-1].get('reason') == 'checking the ledger', r.stdout)
        r = run('run', '--tests', 'gamma')
        check('an unknown test is refused', r.returncode == 2 and 'not a test' in r.stderr, r.stderr)
        (root / 'src/a.txt').write_text('broken\n')
        r = run('run', '--tests', 'alpha')
        check('a failing test is recorded as FAIL and the run fails', r.returncode == 1 and
              json.loads(lines()[-1])['result'] == 'FAIL', r.stdout + r.stderr)
        n = len(lines())
        r = run('run', '--tests', 'alpha')
        check('a failed test runs again', r.returncode == 1 and len(lines()) == n + 1, r.stdout)
        # a long estimate needs a reason: give alpha a recorded time of an hour
        (root / 'src/a.txt').write_text('3\n')
        append_ledger(tmp / 'ledger.jsonl', [{'test': 'alpha', 'repo': 'proj', 'fingerprint': 'old', 'result': 'ok',
                                              'secs': 3600, 'time': 'x', 'commit': 'x'}])
        r = run('run', '--tests', 'alpha', '--repo', 'proj')
        check('a run estimated at 30 minutes or more needs a --reason', r.returncode == 2 and '30 min' in r.stderr,
              r.stderr)
        run('run', '--tests', 'beta')
        r = run('status', '--tests', 'alpha,beta')
        check('status says what passed on this code and what did not', r.returncode == 0 and
              'beta: passed' in r.stdout and 'alpha: not run' in r.stdout, r.stdout)
        print('selftest: %d of %d passed' % (sum(checks), len(checks)))
        return 0 if all(checks) else 1
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    for name in ('run', 'status'):
        p = sub.add_parser(name)
        p.add_argument('--tests', help='whole test names, comma-separated (default: all)')
        p.add_argument('--repo', help='the repo name for the ledger (default: the checkout\'s folder)')
        if name == 'run':
            p.add_argument('--force', action='store_true', help='run passed tests too (logged as forced; needs --reason)')
            p.add_argument('--reason', help='why: required with --force, without --tests, and for a run estimated at '
                                            '30 min or more; written to the ledger')
            p.add_argument('--local-ledger', action='store_true',
                           help='use the repo\'s own ledger when ALBW_TEST_LEDGER is not set (otherwise the run is refused)')
            p.add_argument('--mem-gb', type=float, default=4)
            p.add_argument('--secs', type=float, default=1800)
    sub.add_parser('selftest')
    args = ap.parse_args()
    if args.cmd == 'selftest':
        return selftest()
    return cmd_run(args, TOOL_ROOT) if args.cmd == 'run' else cmd_status(args, TOOL_ROOT)


if __name__ == '__main__':
    sys.exit(main())
