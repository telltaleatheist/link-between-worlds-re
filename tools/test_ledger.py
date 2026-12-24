#!/usr/bin/env python3
"""The test ledger: a test that passed is not run again on the same code.

    tools/test_ledger.py run [--tests a,b,...] [--force] [--reason TEXT] [--jobs N] [--mem-gb N] [--secs N]
    tools/test_ledger.py status [--tests a,b,...]
    tools/test_ledger.py selftest

The differential tests (tests/differential/run_tests.py) run through it. Each test's fingerprint is the content of
everything it reaches: the harness (tests/differential/ except the tests' own modules, tests/native/), the test's own
module, the repo sources it lists (@test(..., sources=[...]), with the whole list of any build it names, check.build),
every repo file those reach through a quoted #include or a Python import (tools/source_closure.py; the harness's own
Python imports, such as tools/upstream_root.py, count for every test), the C++ standard CMakeLists.txt sets
(tools/cxx_standard.py: every build uses it), the host compiler's and Unicorn's versions, and the code.bin it runs
against (its SHA-1: the original is the other side of every comparison). A change to one test's module
or sources marks only that test "not run on this code"; a change to the harness marks them all.

The tests on our two shared programs (startup_run.run and leaf_run.run) count otherwise: by the Python that can run for
them and by what our program answers on their inputs, in place of the C++ it is built from (tools/test_answers.py,
docs/testing.md). A run notes which Python functions it ran ("ran" in its row names the list), and then only those count,
with what they read ("followed"). It notes too which of the original's code ran, and a stop added to or taken out of
NOT_PORTED counts only for the tests whose original came to it. `status` says why one of them is due.

`run` skips each requested test (all of them, without --tests) whose last result on this fingerprint is a pass, runs
the rest side by side (tools/test_jobs.py: --jobs at once), each job under tests/differential/run_capped.py (ALBW_TEST
names its tests), and adds one line to the ledger for each `ok` or `FAIL` the runner prints. A test that failed, or never ran on this code, runs. --force runs them all
and marks its lines "forced", with the --reason it requires. Two runs need a --reason too, logged on their lines: one
without --tests (the whole suite) and one the ledger estimates at 30 minutes or more (the sum of each test's last
recorded time, from any code; a test with no time recorded counts as none).

The ledger is one JSON line a result: test, repo, fingerprint, result, time, commit, secs, the run's id ("run") and how
many tests it set out to run ("of"), "reason" when one was given, and "forced" when forced. Each line is written the
moment its test ends, so a run that is stopped keeps what it finished: a pass stands on its own line. A run that ends
adds one line without a test, its end marker ("run", "ended", "recorded", "of", "exit"); `status` names the runs behind
the results it shows that have none. The ledger is $ALBW_TEST_LEDGER (one file shared by every checkout and worktree on
the machine, so a test passed in one is not run again in another), else build/test-ledger.jsonl in the repo. Every `run` and `status` prints
`ledger: <path>` first, so a wrong file shows at once. `run` without $ALBW_TEST_LEDGER is refused unless --local-ledger says
the repo's own file is meant (a private ledger makes every test look unrun, and they get run again for nothing).
`run` and `status` are refused too in a checkout whose submodules are not checked out or not at their pinned commits
(`git submodule status`), with the command that fixes it: builds that reach them fail before comparing anything, and
the missing files change the fingerprints.

Adapted from the MechCommander rebuild's ledger (the same rules; Python tests instead of a Ninja build).
"""
import argparse
import collections
import datetime
import hashlib
import importlib.util
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

try:
    import fcntl  # the lock between worktrees writing at once; Windows has none
except ImportError:
    fcntl = None

TOOL_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import cxx_standard  # noqa: E402
import source_closure  # noqa: E402
import test_answers  # noqa: E402
import test_jobs  # noqa: E402
RUNNER = 'tests/differential/run_tests.py'
HARNESS_DIRS = ('tests/differential', 'tests/native')
# Harness files that are not in any fingerprint. run_capped.py only watches a run and kills it: the runner gets the
# ledger's output, environment, folder and arguments unchanged, and run_capped prints nothing but `run_capped:` lines,
# which test_jobs.RESULT_LINE never reads. So a change to it can make a run fail (killed, or a non-zero exit) but never make a
# failing test read `ok`; it does not reach what a test checks, and changing it does not send every test back to
# "not run". A change that breaks those conditions (filtering the output, setting the environment) puts it back here.
NOT_FINGERPRINTED = {'tests/differential/run_capped.py'}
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
    """{test: {module, sources}} as the runner reports it. The runner lists without ALBW_DUMP, so a test module that
    reads the player's dump while it is imported fails here on every machine, not only on one without the dump: the
    listing, and so every fingerprint, is the same with the dump or without it."""
    env = dict(os.environ)
    env.pop('ALBW_DUMP', None)
    r = subprocess.run([python_for(root), str(root / RUNNER), '--list'], capture_output=True, text=True, cwd=str(root),
                       env=env)
    if r.returncode:
        die('the runner could not list its tests (is the `unicorn` Python package installed? does a test module read '
            'the dump while it is imported? it must read it when the test runs): '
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


class WorkTree:
    """The files a fingerprint reads, from the checkout as it is."""

    def __init__(self, root):
        self.root, self.other = root, {}

    def harness(self):
        """{path: bytes} of every file in the harness folders (no __pycache__, no dot files)."""
        out = {}
        for d in HARNESS_DIRS:
            for p in (self.root / d).rglob('*'):
                if p.is_file() and '__pycache__' not in p.parts and not p.name.startswith('.'):
                    out[p.relative_to(self.root).as_posix()] = p.read_bytes()
        return out

    def read(self, rel):
        p = self.root / rel
        return self.counted(rel, p.read_bytes() if p.is_file() else None)

    def counted(self, rel, data):
        """test_answers.counted, with a note of each file that counts by other contents: its own blob."""
        out = test_answers.counted(self.root, rel, data)
        if out is not data:
            self.other[rel] = test_answers.blob(data)
        return out

    def close(self):
        pass


class CommitTree(WorkTree):
    """The same files as a commit has them, read through git; a path inside a submodule is read from the submodule's
    own repository at the commit the superproject pins (None when that commit or file is not there). Reads go
    through one `git cat-file --batch` per repository and are kept by path, since tests share most of their sources."""

    def __init__(self, root, commit):
        super().__init__(root)
        self.commit = commit
        mods = subprocess.run(['git', '-C', str(root), 'config', '--blob', '%s:.gitmodules' % commit, '--get-regexp', r'\.path$'],
                              capture_output=True, text=True).stdout
        self.pins = {}
        for line in mods.splitlines():
            if ' ' in line:
                sub = line.split(None, 1)[1].strip()
                self.pins[sub] = subprocess.run(['git', '-C', str(root), 'rev-parse', '%s:%s' % (commit, sub)],
                                                capture_output=True, text=True).stdout.strip()
        self.cats, self.cache = {}, {}

    def _blob(self, repo, spec):
        cat = self.cats.get(repo)
        if cat is None:
            cat = self.cats[repo] = subprocess.Popen(['git', '-C', str(repo), 'cat-file', '--batch'],
                                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        cat.stdin.write(spec.encode() + b'\n')
        cat.stdin.flush()
        head = cat.stdout.readline().split()
        if len(head) != 3 or head[1] != b'blob':
            return None
        data = cat.stdout.read(int(head[2]))
        cat.stdout.read(1)
        return data

    def close(self):
        for cat in self.cats.values():
            cat.stdin.close()
            cat.wait()
        self.cats = {}

    def harness(self):
        out = {}
        names = subprocess.run(['git', '-C', str(self.root), 'ls-tree', '-r', '--name-only', self.commit, '--', *HARNESS_DIRS],
                               capture_output=True, text=True).stdout.splitlines()
        for rel in names:
            if '__pycache__' not in rel.split('/') and not rel.rsplit('/', 1)[-1].startswith('.'):
                out[rel] = self.read(rel)
        return out

    def read(self, rel):
        if rel not in self.cache:
            sub = next((m for m in self.pins if rel.startswith(m + '/')), None)
            if sub is None:
                self.cache[rel] = self.counted(rel, self._blob(self.root, '%s:%s' % (self.commit, rel)))
            else:
                pinned = self.pins[sub]
                self.cache[rel] = self._blob(self.root / sub, '%s:%s' % (pinned, rel[len(sub) + 1:])) if pinned else None
        return self.cache[rel]


def harness_hash(files, test_modules, leave_out=NOT_FINGERPRINTED):
    """The shared part: every file of the harness folders except the tests' own modules and leave_out (by default
    NOT_FINGERPRINTED), the ledger left out."""
    h = hashlib.sha256()
    # The order the hash has always used: folder by folder in HARNESS_DIRS order, then as paths (not as strings).
    def order(item):
        rel = item[0]
        return (next((i for i, d in enumerate(HARNESS_DIRS) if rel.startswith(d + '/')), len(HARNESS_DIRS)), Path(rel))
    for rel, data in sorted(files.harness().items(), key=order):
        if rel.rsplit('/', 1)[-1] not in test_modules and rel not in leave_out:
            h.update(('%s\t%s\n' % (rel, sha(data))).encode())
    return h.hexdigest()


def harness_imports(files, test_modules):
    """The shared part's second half: every repo file the harness's Python files import, to the end, that is not
    itself in the harness folders (ALBW-211: tools/upstream_root.py through native.py, tools/source_closure.py
    through run_tests.py). A change to one reaches every test, as a change to the harness does."""
    harness = files.harness()
    start = [rel for rel in harness if rel.endswith('.py') and rel.rsplit('/', 1)[-1] not in test_modules]
    h = hashlib.sha256()
    for rel in source_closure.closure(files.read, start):
        if rel not in harness:
            data = files.read(rel)
            h.update(('%s\t%s\n' % (rel, sha(data) if data is not None else '<missing>')).encode())
    return h.hexdigest()


def test_files(t):
    return [(Path(HARNESS_DIRS[0]) / t['module']).as_posix()] + [Path(f).as_posix() for f in sorted(t['sources'])]


def standard_of(files):
    """The C++ standard line of a fingerprint, from CMakeLists.txt as `files` has it ('none' when it sets none)."""
    try:
        return 'c++ standard %d\n' % cxx_standard.of_text(files.read('CMakeLists.txt'))
    except ValueError:
        return 'c++ standard none\n'


def shared_part(root, tests, files, leave_out=NOT_FINGERPRINTED):
    """What every test's fingerprint begins with."""
    common = hashlib.sha256()
    common.update(tool_versions(root).encode())
    common.update(('code.bin %s\n' % code_bin_sha1(root)).encode())
    common.update(harness_hash(files, {t['module'] for t in tests.values()}, leave_out).encode())
    common.update(harness_imports(files, {t['module'] for t in tests.values()}).encode())
    common.update(standard_of(files).encode())
    return common


def fingerprints(root, tests, files=None, leave_out=NOT_FINGERPRINTED):
    """{test: its fingerprint by its files}. Judge has those of the tests that count by our program's answers."""
    files = files or WorkTree(root)
    cache = {}

    def read(rel):
        if rel not in cache:
            cache[rel] = files.read(rel)
        return cache[rel]

    common = shared_part(root, tests, files, leave_out)
    out = {}
    for name, t in tests.items():
        h = hashlib.sha256(common.digest())
        for f in source_closure.closure(read, test_files(t)):
            data = read(f)
            h.update(('%s\t%s\n' % (f, sha(data) if data is not None else '<missing>')).encode())
            if f in files.other and t['module'] == 'test_' + Path(f).name:   # its own test counts by the file as it is
                h.update(files.other[f].encode())
        out[name] = h.hexdigest()[:20]
    return out


class Judge:
    """The fingerprints of the requested tests on this checkout, and the last result each has on them. A test that counts by
    our program's answers (test_answers.Rule) has two sides, `theirs` (with the shared part) and `ours`; its rows keep both,
    so status can say which one changed, and the original's stops as they were (NOT_PORTED), so one added or taken out makes it
    due when its run came there."""

    def __init__(self, root, tests, requested, rows, say=print, ask=None):
        """ask: the tests whose answers are wanted whatever the ledger has; else only those with a pass for the same `theirs`."""
        self.rows = {}
        for r in rows:
            if 'test' in r:
                self.rows.setdefault(r['test'], []).append(r)
        self.stop_sets = {r['stops']: set(r['addresses']) for r in rows if 'addresses' in r}
        self.fps, self.why, self.extra = fingerprints(root, tests), {}, {}
        self.rule = rule = test_answers.Rule(
            root, {t: tests[t] for t in requested}, lambda t, read: source_closure.closure(read, test_files(tests[t])),
            python_for(root), tool_versions(root), code_bin_sha1(root),
            ledger_path(root).with_name(ledger_path(root).name + '.answers'), say)
        try:
            self._answers(root, tests, rule, set(requested if ask is True else ask or ()))
        except BaseException:
            rule.close()
            raise

    def _answers(self, root, tests, rule, wanted):
        self.why.update({t: why for t, why in rule.why.items()})
        if not rule.recorded:
            return
        self.stops = set(rule.stops)
        self.stops_id = test_answers.sha(json.dumps(sorted(self.stops)))[:16]
        common = shared_part(root, tests, WorkTree(root)).hexdigest()
        self.theirs = {t: test_answers.sha(common + x)[:20] for t, x in rule.theirs().items()}
        passed = {t: [r for r in self.rows.get(t, ()) if r['result'] == 'ok' and 'theirs' in r] for t in rule.recorded}
        self.common, self.told, self.passed = common, {}, {}
        same = {t: [r for r in passed[t] if self.same_theirs(t, r)] for t in rule.recorded}
        answered = rule.ask([t for t in rule.recorded if t in wanted or same[t]])
        for t in rule.recorded:
            if not same[t]:
                self.why[t] = 'no pass yet that counts by answers' if not passed[t] else 'the original\'s side changed' + (
                    ', in what it ran' if self.told.get((t, passed[t][-1].get('ran'), passed[t][-1].get('by', 1))) else ' (its last pass has no list of what it ran, so its files count)')
            if not answered.get(t):   # not asked (it is due whatever our program says), or our program did not build
                self._give(t, None)
                if t in answered:
                    self.why[t] = 'our program gave no answers'
                continue
            rule.known_unsteady(t)
            self._give(t, rule.ours(t))
            if same[t] and not self.last(t):
                rows = [r for r in same[t] if r['ours'] == self.extra[t]['ours']]
                if rows:
                    new = self.stops_against(rows[-1])
                    self.why[t] = 'a stop was %s NOT_PORTED: ' % ('added to' if new[0] in self.stops else 'taken out of') + ', '.join('0x%08X' % a for a in new[:4])
                elif rule.check_steady(t, same[t][-1].get('programs')):
                    self.why[t] = 'its answer changed'
                else:
                    self._give(t, rule.ours(t))
                    self.why[t] = 'unsteady answer'

    def theirs_with(self, tree, common):
        """The original's side of the tests that count by answers, with the files and the shared part of another commit."""
        if not self.extra:
            return {}
        cache = {}

        def read(rel):
            if rel not in cache:
                cache[rel] = tree.read(rel)
            return cache[rel]
        return {t: test_answers.sha(common.hexdigest() + x)[:20] for t, x in self.rule.theirs(read).items()}

    def _give(self, t, ours):
        theirs = self.theirs[t]
        self.fps[t] = test_answers.sha('%s %s' % (theirs, ours or 'none %s' % os.urandom(8).hex()))[:20]
        self.extra[t] = {'theirs': theirs, 'ours': ours, 'stops': self.stops_id,
                         'programs': {k: self.rule.keys[k] for k in sorted({k for k, _ in self.rule.recorded[t]['inputs']})}}

    def followed(self, t, ran, by=test_answers.BY):
        """The original's side with only what a run of the test ran (`ran`, or the name of a kept list), or None. by: the number of
        the rule that names it: a row keeps its own (none: 1), so a pass from before a change of the rule is judged as it was."""
        ran = self.rule.kept_ran(ran) if isinstance(ran, str) else ran
        side = ran and self.rule.followed(t, ran, by)
        return side and test_answers.sha(self.common + side)[:20]

    def same_theirs(self, t, r):
        """Whether a row's result was on the original's side as it is now: every file as it was, or all that its run ran."""
        if r.get('theirs') == self.theirs[t]:
            return True
        if not r.get('ran') or not r.get('followed'):
            return False
        key = t, r['ran'], r.get('by', 1)
        if key not in self.told:
            self.told[key] = self.followed(*key)
        return self.told[key] == r['followed']

    def ran_row(self, t):
        """What a result's row says of what the run ran."""
        ran = self.rule.ran(t) if t in self.extra else None
        side = ran and self.followed(t, ran)
        return {'ran': self.rule.keep_ran(ran), 'followed': side, 'by': test_answers.BY} if side else {}

    def last(self, t, theirs=None):
        """The last result on this code, or None; with `theirs`, on code with that original's side and our answers here."""
        rows = [r for r in self.rows.get(t, ()) if (r.get('fingerprint') == self.fps[t] or
                                                    t in self.extra and self.extra[t]['ours'] and r.get('ours') == self.extra[t]['ours'] and self.same_theirs(t, r)
                                                    if theirs is None else r.get('theirs') == theirs and r['ours'] == self.extra[t]['ours'])]
        if 'startup' in self.extra.get(t, {}).get('programs', ()):   # the original may stop where it ran on, or run on where it stopped
            rows = [r for r in rows if not self.stops_against(r)]
        return rows[-1] if rows else None

    def stops_against(self, r):
        """The stops added or taken out since a row's run that make it due, those added first: the ones its original came to, or,
        when what it passed is not known, every one added (our program's answers name the ones it stopped at)."""
        was = self.stop_sets.get(r.get('stops'), set())
        added, gone = sorted(self.stops - was), sorted(was - self.stops)
        if not added and not gone:
            return []
        if r.get('ran') not in self.passed:
            ran = r.get('ran') and self.rule.kept_ran(r['ran'])
            self.passed[r.get('ran')] = test_answers.unpack_ranges(ran['passed']) if ran and 'passed' in ran else None
        passed = self.passed[r.get('ran')]
        return added if passed is None else [a for a in added + gone if test_answers.came_to(passed, a)]

    def stops_row(self, rows):
        """The row that names the stops the results refer to, when the ledger lacks it."""
        return [] if not self.extra or any(r.get('stops') == self.stops_id and 'addresses' in r for r in rows) else \
            [{'stops': self.stops_id, 'addresses': sorted(self.stops)}]

    def tell_loud(self, say=print):
        for m, why in self.rule.loud:
            say('HELPER %s counts for every start-up test, used or not: %s (docs/testing.md, "A helper module\'s set-up")' % (m, why))

    def tell_unsteady(self, say=print):
        for t, inputs in sorted(self.rule.unsteady.items()):
            say('UNSTEADY %s: our program answers the same input differently from one time to the next (input%s %s): it has a fault, '
                'whatever the test says' % (t, 's' * (len(inputs) > 1), ', '.join(map(str, inputs[:8]))))


def git(root, *args):
    r = subprocess.run(['git', '-C', str(root), *args], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else ''


SUBMODULES_FIX = 'git -c protocol.file.allow=always submodule update --init --recursive'


def check_submodules(root):
    """Refuse a run or a status in a checkout whose submodules are not checked out ('-' in `git submodule status`), not
    at the commit the checkout pins ('+') or in a merge conflict ('U'): the builds that reach them fail without comparing
    anything, and the missing or other files change the fingerprints, so the results would be recorded under
    fingerprints that never recur (Dispatch note #918). A folder that is not a git checkout has nothing to check."""
    out = git(root, 'submodule', 'status', '--recursive')
    what = {'-': 'not checked out', '+': 'not at the commit this checkout pins', 'U': 'in a merge conflict'}
    bad = ['%s (%s)' % (line[1:].split()[1], what[line[0]]) for line in out.splitlines() if line[:1] in what]
    if bad:
        die('submodules not ready in %s: %s. Run this there first (-c lets git clone them from the local copies):\n  %s'
            % (root, ', '.join(bad), SUBMODULES_FIX))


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


def last_secs(rows, repo):
    """{test: its last recorded time in this repo, on any code}."""
    return {r['test']: r['secs'] for r in rows if r.get('repo') == repo and 'test' in r and 'secs' in r}


def last_results(rows, test, fp):
    last = None
    for r in rows:
        if r.get('test') == test and r.get('fingerprint') == fp:
            last = r
    return last


def unended_runs(rows, wanted):
    """The runs that recorded a result under one of `wanted` (test, fingerprint) and have no end marker, as
    [(run, results recorded, how many it set out to run, commit, last time)]. Rows from before runs had ids have none."""
    ended = {r['run'] for r in rows if 'run' in r and 'ended' in r}
    left = {}
    for r in rows:
        if 'run' in r and 'test' in r and r['run'] not in ended:
            left.setdefault(r['run'], []).append(r)
    return [(run, len(rs), rs[-1]['of'], rs[-1]['commit'], rs[-1]['time']) for run, rs in left.items()
            if any((r['test'], r['fingerprint']) in wanted for r in rs)]


def prepare(args, root, rows, ask=None):
    tests = list_tests(root)
    requested = [t for t in (args.tests.split(',') if args.tests else sorted(tests)) if t]
    unknown = [t for t in requested if t not in tests]
    if unknown:
        die('not a test: %s (the whole name, as @test() gives it)' % ', '.join(unknown))
    return tests, Judge(root, tests, requested, rows, ask=ask), requested


def announce(root):
    where = 'ALBW_TEST_LEDGER' if os.environ.get('ALBW_TEST_LEDGER') else 'the repo\'s own file; ALBW_TEST_LEDGER is not set'
    print('ledger: %s (%s)' % (ledger_path(root), where))
    if not os.environ.get('ALBW_TEST_LEDGER'):
        print('warning: ALBW_TEST_LEDGER is not set; tests that passed in the shared ledger look unrun here (Dispatch note #828)')


def cmd_status(args, root):
    announce(root)
    check_submodules(root)
    rows = read_ledger(ledger_path(root))
    tests, judge, requested = prepare(args, root, rows)
    judge.rule.close()
    fps = judge.fps
    for t in requested:
        r = judge.last(t)
        if r and r['result'] == 'ok':
            print('  %s: passed on this code %s (fingerprint %s)%s' % (t, r['time'], fps[t],
                  ' (carried from %s)' % r.get('from', '?') if r.get('carried') else ''))
        elif r:
            print('  %s: FAILED on this code %s' % (t, r['time']))
        else:
            print('  %s: not run on this code (%s)' % (t, judge.why.get(t) or 'fingerprint ' + fps[t]))
    for run, n, of, commit, when in unended_runs(rows, {(t, fps[t]) for t in requested}):
        print('run %s at %s has no end marker (stopped, or still going): %d of its %d tests recorded, the last %s'
              % (run, commit, n, of, when))
    judge.tell_loud()
    judge.tell_unsteady()
    return 0


def utc_now():
    return datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)


def local_now():
    return datetime.datetime.now().astimezone().isoformat(timespec='seconds')


def cmd_run(args, root):
    if not os.environ.get('ALBW_TEST_LEDGER') and not args.local_ledger:
        die('ALBW_TEST_LEDGER is not set, so this would use the repo\'s own ledger (%s) and run tests the shared one already '
            'has passed (Dispatch note #828 says where the shared file is). Set ALBW_TEST_LEDGER to it, or pass --local-ledger '
            'if the private one is meant.'
            % ledger_path(root))
    announce(root)
    check_submodules(root)
    reason = (args.reason or '').strip()
    if args.force and not reason:
        die('--force needs --reason "why these run again on code they passed on" (it goes in the ledger)')
    if not args.tests and not reason:
        die('no --tests: the whole suite runs only with --reason "why all of it" (it goes in the ledger); '
            'pick --tests by what changed')
    path = ledger_path(root)
    rows_before = read_ledger(path)
    tests, judge, requested = prepare(args, root, rows_before, ask=True)
    try:
        return run_due(args, root, reason, path, rows_before, tests, judge, requested)
    finally:
        judge.rule.close()


def run_due(args, root, reason, path, rows_before, tests, judge, requested):
    fps = judge.fps
    repo = repo_name(root, args.repo)
    to_run = []
    for t in requested:
        r = judge.last(t)
        if r and r['result'] == 'ok' and not args.force:
            print('%s: passed on this code %s, not run' % (t, r['time']))
        else:
            to_run.append(t)
    if not to_run:
        judge.tell_unsteady()
        print('test_ledger: all %d passed on this code; nothing run' % len(requested))
        return 0
    secs = last_secs(rows_before, repo)
    est = sum(secs.get(t, 0) for t in to_run)
    if est >= LONG_RUN_SECS and not reason:
        die('%d to run, about %.0f min from their last times: a run of 30 min or more needs --reason "why" '
            '(it goes in the ledger)' % (len(to_run), est / 60))
    env = dict(os.environ)
    env.pop('ALBW_TEST', None)
    env.setdefault('SDL_VIDEO_DRIVER', 'dummy')
    env.setdefault('SDL_AUDIO_DRIVER', 'dummy')
    if args.force:
        print('test_ledger: --force: %d run whatever the ledger says; logged as forced: %s' % (len(to_run), reason))
    jobs = test_jobs.split(WorkTree(root).read, tests, to_run, secs)
    commit = git(root, 'rev-parse', '--short=12', 'HEAD')
    run_id = '%s-%d' % (utc_now().strftime('%Y%m%dT%H%M%SZ'), os.getpid())
    seen, unsteady = {}, []
    append_ledger(path, judge.stops_row(rows_before))
    runner = RUNNER
    if any(t in judge.extra for t in to_run):   # the runner, with what each such test asks compared with its record
        runner = 'tools/test_answers.py'
        env['ALBW_RECORDED'] = str(judge.rule.expected(to_run))

    def record(t, result, took):
        row = {'test': t, 'repo': repo, 'fingerprint': fps[t], 'result': result, 'time': local_now(), 'commit': commit,
               'secs': took, 'run': run_id, 'of': len(to_run), **judge.extra.get(t, {}), **judge.ran_row(t)}
        if reason:
            row['reason'] = reason
        if args.force:
            row['forced'] = True
        append_ledger(path, [row])
        seen[t] = result

    def emit(text):
        unsteady.extend(l for l in text.splitlines() if l.startswith('UNSTEADY '))
        sys.stdout.write(text)
        sys.stdout.flush()
    emit('test_ledger: %d tests in %d jobs, %d at once, about %.0f min of test time\n'
         % (len(to_run), len(jobs), min(args.jobs, len(jobs)), est / 60))
    run = test_jobs.Run(root, run_id, jobs, args.jobs,
                        test_jobs.capped_command(root, python_for(root), runner, args.mem_gb, args.secs)
                        + (['checked', str(root)] if runner != RUNNER else []), env,
                        path.with_name(path.name + '.slots'), record, emit)
    test_jobs.stop_on_signals()
    started = time.monotonic()
    try:
        run.go()
    except KeyboardInterrupt:
        print('test_ledger: stopped: %d of %d recorded in %s' % (len(seen), len(to_run), path))
        return 130
    wall = time.monotonic() - started
    missing = [t for t in to_run if t not in seen]
    append_ledger(path, [{'run': run_id, 'repo': repo, 'commit': commit, 'ended': local_now(), 'recorded': len(seen),
                          'of': len(to_run), 'exit': run.code, 'jobs': args.jobs, 'wall': round(wall, 1)}])
    failed = [t for t, r in seen.items() if r != 'ok']
    trouble = list(run.trouble)
    if len(seen) + len(missing) != len(to_run):
        trouble.append('%d recorded and %d missing are not the %d asked for' % (len(seen), len(missing), len(to_run)))
    for line in trouble:
        print('test_ledger: ' + line)
    judge.tell_unsteady()
    for line in sorted(set(unsteady)):
        print(line)
    print('test_ledger: %d of %d recorded in %s; %d failed%s%s; %.1f min, largest job %.2f GB' % (
        len(seen), len(to_run), path, len(failed),
        '; not reported (their job stopped): ' + ', '.join(missing) if missing else '',
        '; a job exited %d' % run.code if run.code else '', wall / 60, run.peak))
    return 1 if failed or missing or trouble or run.code else 0


# carry: the move of passes across a harness change that cannot alter what a test computes (first for ALBW-201, when
# run_capped.py left the fingerprints; then ALBW-220, run_tests.py's arguments). A harness file changes every
# fingerprint while nothing a test checks may have. This is not a way to skip reruns: it refuses unless the harness
# differs between the two commits only in the files allowed (run_capped.py, which NOT_FINGERPRINTED names, and each
# --allow), and per test unless its module and every source read the same at both. Carry is a judgment on the diff:
# the lead runs it (docs/testing.md). Tool versions and
# code.bin are the machine's now on both sides, so a pass recorded under others is simply not found. Only a pass is
# carried (never a FAIL, never a test with no result), each carried row is marked `carried` with --reason, the commit
# it came from and the allowed files that differed, and status shows it as carried. The pass at the base is looked up
# under the fingerprint the ledger's code at the base makes (fingerprints_at: ALBW-211 changed what a fingerprint
# covers), and as that code made it before ALBW-201 (run_capped.py in the hash). Each test is refused if any file its
# fingerprint covers now, newly covered ones included, reads differently at the base.
LEDGER_CODE = ('test_ledger', 'source_closure', 'cxx_standard', 'test_answers', 'test_helpers', 'filled_memory')   # the files that make a fingerprint


def fingerprints_at(root, tests, old_tree):
    """(fingerprints, legacy fingerprints or None) of `tests` at old_tree's commit, made by the ledger's code as that
    commit had it (LEDGER_CODE). A pass recorded then was fingerprinted by those rules: a later change to what a
    fingerprint covers (ALBW-211: Python imports) would never find it if today's code made the old fingerprints."""
    tmp = Path(tempfile.mkdtemp(prefix='albw-ledger-at-'))
    saved = {n: sys.modules.pop(n) for n in LEDGER_CODE if n in sys.modules}
    path = list(sys.path)
    try:
        for n in LEDGER_CODE:
            data = old_tree.read('tools/%s.py' % n)
            if data is None and n in ('test_answers', 'test_helpers', 'filled_memory'):   # from before this file was
                continue
            if data is None:
                die('carry refused: %s has no tools/%s.py to fingerprint its passes with' % (old_tree.commit, n))
            (tmp / (n + '.py')).write_bytes(data)
        sys.path.insert(0, str(tmp))
        spec = importlib.util.spec_from_file_location('test_ledger_at_base', tmp / 'test_ledger.py')
        then = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(then)
        try:
            fps = then.fingerprints(root, tests, old_tree)
        except TypeError:
            die('carry refused: the ledger at %s cannot fingerprint another commit' % old_tree.commit)
        try:
            legacy = then.fingerprints(root, tests, old_tree, leave_out=set())
        except TypeError:   # before ALBW-201's leave_out
            legacy = None
        return fps, legacy
    finally:
        for n in LEDGER_CODE:
            sys.modules.pop(n, None)
        sys.modules.update(saved)
        sys.path[:] = path
        shutil.rmtree(tmp, ignore_errors=True)


def carry(root, base, reason, repo, dry_run=False, allow=()):
    if not reason:
        die('carry needs --reason (it goes on every carried row)')
    old_tree, new_tree = CommitTree(root, base), WorkTree(root)
    tests = list_tests(root)
    modules = {t['module'] for t in tests.values()}
    old_h = {k: v for k, v in old_tree.harness().items() if k.rsplit('/', 1)[-1] not in modules}
    new_h = {k: v for k, v in new_tree.harness().items() if k.rsplit('/', 1)[-1] not in modules}
    differ = sorted(k for k in set(old_h) | set(new_h) if old_h.get(k) != new_h.get(k))
    for tree, h in ((old_tree, old_h), (new_tree, new_h)):   # what the harness imports counts as the harness here too
        for rel in source_closure.closure(tree.read, [k for k in h if k.endswith('.py')]):
            if rel not in h and rel not in differ and old_tree.read(rel) != new_tree.read(rel):
                differ.append(rel)
    differ.sort()
    allowed = set(NOT_FINGERPRINTED) | {Path(a).as_posix() for a in allow}
    if not differ or not set(differ) <= allowed:
        die('carry refused: the harness must differ from %s only in %s, and it differs in: %s'
            % (base, ', '.join(sorted(allowed)), ', '.join(differ) or 'nothing'))
    old_fps, legacy_fps = fingerprints_at(root, tests, old_tree)
    rows = read_ledger(ledger_path(root))
    judge = Judge(root, tests, sorted(tests), rows, ask=[
        t for t in tests if (last_results(rows, t, old_fps[t]) or {}).get('result') == 'ok'])
    judge.rule.close()
    new_fps = judge.fps
    theirs_then = judge.theirs_with(old_tree, shared_part(root, tests, old_tree))
    commit = git(root, 'rev-parse', '--short=12', 'HEAD')
    now = local_now()
    out, counts = [], collections.Counter()
    for name in sorted(tests):
        changed = [f for f in source_closure.closure(new_tree.read, test_files(tests[name])) if old_tree.read(f) != new_tree.read(f)]
        if changed:
            counts['refused'] += 1
            print('  %s: refused, changed since %s: %s' % (name, base, ', '.join(changed)))
            continue
        if (judge.last(name) or {}).get('result') == 'ok':
            counts['already passed'] += 1
            continue
        r = last_results(rows, name, old_fps[name]) or (legacy_fps and last_results(rows, name, legacy_fps[name])) \
            or (name in theirs_then and judge.last(name, theirs_then[name]))
        if not r or r.get('result') != 'ok':
            counts['no pass to carry'] += 1
            print('  %s: not carried: %s on %s' % (name, 'FAILED' if r else 'no result', base))
            continue
        if name in judge.extra and not judge.extra[name]['ours']:
            counts['our program gave no answers'] += 1
            continue
        out.append({'test': name, 'repo': repo, 'fingerprint': new_fps[name], 'result': 'ok', 'time': now, 'commit': commit,
                    'carried': True, 'from': base, 'from_fingerprint': r['fingerprint'], 'reason': reason, 'allowed': differ,
                    **judge.extra.get(name, {}), **({'ran': r['ran'], 'followed': judge.followed(name, r['ran']), 'by': test_answers.BY} if name in judge.extra and r.get('ran') else {})})
        counts['carried'] += 1
    old_tree.close()
    if not dry_run:
        append_ledger(ledger_path(root), judge.stops_row(rows) + out)
    print('test_ledger: carry from %s%s: %s' % (base, ' (dry run: nothing written)' if dry_run else '',
                                               ', '.join('%d %s' % (n, k) for k, n in sorted(counts.items()))))
    return 0


def carry_answers(root, reason, repo, dry_run=False):
    """The passes this very checkout has by its files, as passes by its answers: for the change of rule (the lead runs it, once
    for each commit whose passes are worth it). The code is the same, so nothing is judged; a test that failed since, or
    whose answers are not the same when asked once more, or that drew its numbers after other tests, gets none."""
    if not reason:
        die('carry-answers needs --reason (it goes on every carried row)')
    rows, tests = read_ledger(ledger_path(root)), list_tests(root)
    by_files = fingerprints(root, tests)
    passed = {t: last_results(rows, t, by_files[t]) for t in tests}
    passed = {t: r for t, r in passed.items() if r and r['result'] == 'ok'}
    judge = Judge(root, tests, sorted(tests), rows, ask=passed)
    try:
        counts, out = collections.Counter(), []
        commit, now = git(root, 'rev-parse', '--short=12', 'HEAD'), local_now()
        for t in sorted(judge.extra):
            why = 'no pass by its files' if t not in passed else 'our program gave no answers' if not judge.extra[t]['ours'] else \
                'already passed' if judge.last(t) else 'its numbers depended on the tests that ran before it' if judge.rule.recorded[t]['shares'] else \
                None if judge.rule.check_steady(t, None, 1) else 'unsteady answer'
            counts[why or 'carried'] += 1
            if why:
                print('  %s: not carried: %s' % (t, why))
                continue
            out.append({'test': t, 'repo': repo, 'fingerprint': judge.fps[t], 'result': 'ok', 'time': now, 'commit': commit,
                        'carried': True, 'from': passed[t].get('commit'), 'from_fingerprint': by_files[t], 'reason': reason, **judge.extra[t]})
    finally:
        judge.rule.close()
    if not dry_run:
        append_ledger(ledger_path(root), judge.stops_row(rows) + out)
    judge.tell_unsteady()
    print('test_ledger: carry-answers at %s%s: %s; %d count by their files as before' % (
        commit, ' (dry run: nothing written)' if dry_run else '', ', '.join('%d %s' % (n, k) for k, n in sorted(counts.items())),
        len(tests) - len(judge.extra)))
    return 0


def carry_rule(root, reason, repo, dry_run=False):
    """The passes a checkout has by its own tools' rule, as passes by this one's: for a change of what counts for a test that counts by
    answers (the lead runs it, on a checkout of the commit whose passes are worth it). A pass is carried only when our program gives this
    tool the answers it passed with: the two may ask in another way (what new memory is filled with, say). The code, the lists of what each test ran and our
    answers are that checkout's on both sides, so only the name of what counts is made anew: whether a later commit changed any of it is
    then for `status` there to say, as for a pass of its own."""
    if not reason:
        die('carry-rule needs --reason (it goes on every carried row)')
    rows, tests = read_ledger(ledger_path(root)), list_tests(root)
    saved, path = {n: sys.modules.pop(n) for n in LEDGER_CODE if n in sys.modules}, list(sys.path)
    try:   # the ledger as that checkout has it
        sys.path.insert(0, str(root / 'tools'))
        spec = importlib.util.spec_from_file_location('test_ledger_of_checkout', root / 'tools/test_ledger.py')
        then = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(then)
    finally:
        for n in LEDGER_CODE:
            sys.modules.pop(n, None)
        sys.modules.update(saved)
        sys.path[:] = path
    old = then.Judge(root, tests, sorted(tests), rows)
    old.rule.close()
    passed = {t: r for t, r in ((t, old.last(t)) for t in old.extra) if r and r['result'] == 'ok'}
    judge = Judge(root, tests, sorted(tests), rows, ask=passed)
    judge.rule.close()
    counts, out = collections.Counter(), []
    commit, now = git(root, 'rev-parse', '--short=12', 'HEAD'), local_now()
    for t in sorted(judge.extra):
        r = passed.get(t)
        side = r and r.get('ran') and judge.followed(t, r['ran'])
        why = 'no pass there' if not r else 'our program gave no answers' if not judge.extra[t]['ours'] else \
            'already passed' if judge.last(t) and (judge.last(t).get('followed') == side or not side) else \
            'our program answers otherwise when this rule asks' if judge.extra[t]['ours'] != r['ours'] else \
            'what it ran cannot be followed' if r.get('ran') and not side else None
        counts[why or 'carried'] += 1
        if why:
            print('  %s: not carried: %s' % (t, why)) if why != 'already passed' else None
            continue
        out.append({'test': t, 'repo': repo, 'fingerprint': judge.fps[t], 'result': 'ok', 'time': now, 'commit': commit, 'carried': True,
                    'from': r.get('commit'), 'from_fingerprint': r['fingerprint'], 'reason': reason, **judge.extra[t],
                    **({'ran': r['ran'], 'followed': side, 'by': test_answers.BY} if side else {})})
    if not dry_run:
        append_ledger(ledger_path(root), judge.stops_row(rows) + out)
    print('test_ledger: carry-rule at %s%s: %s' % (commit, ' (dry run: nothing written)' if dry_run else '',
                                                  ', '.join('%d %s' % (n, k) for k, n in sorted(counts.items()))))
    return 0


# The self-test: a small project with the same layout, two tests, a runner that prints the same lines.
SELF_RUNNER = r'''import json, os, sys, time
from pathlib import Path
root = Path(__file__).resolve().parents[2]
TESTS = {'alpha': ('test_a.py', ['src/a.txt']), 'beta': ('test_b.py', ['src/b.txt']), 'delta': ('test_d.py', ['src/d.cpp']),
         'epsilon': ('test_e.py', ['tests/leaf/e_run.py'])}
if '--list' in sys.argv:
    if 'ALBW_DUMP' in os.environ:   # as a test module that reads the dump at import when it is given one
        sys.exit('read the dump while listing')
    print(json.dumps({n: {'module': m, 'sources': s} for n, (m, s) in TESTS.items()}))
    sys.exit(0)
want = [t for t in os.environ.get('ALBW_TEST', '').split(',') if t]
if not want and '--all' not in sys.argv:
    sys.exit(2)
bad = 0
for n, (m, s) in sorted(TESTS.items()):
    if want and n not in want:
        continue
    ok = (root / s[0]).read_text().strip() != 'broken'
    log = root / 'order.log'
    with open(log, 'a') as f:
        f.write('+%s %d\n' % (n, os.getpid()))
    if (root / ('die_' + n)).exists():   # a job that ends with no result
        os._exit(0)
    if (root / 'slow').exists():
        print('   %s one' % n, flush=True)
        time.sleep(0.4)
        print('   %s two' % n, flush=True)
    while (root / ('hold_' + n)).exists():   # a test that does not end while its file is there
        time.sleep(0.05)
    print('%s %s' % ('ok  ' if ok else 'FAIL', n), flush=True)
    print('     1 checks, 0 failed, 0.0 s', flush=True)
    with open(log, 'a') as f:
        f.write('-%s %d\n' % (n, os.getpid()))
    bad += not ok
sys.exit(1 if bad else 0)
'''


def stopped_run_selftest(root, ledger, me, quiet, check):
    """A run killed while its second test goes on: the first test's pass is kept, and status says the run left it."""
    for n in ('a', 'b'):
        (root / 'src' / (n + '.txt')).write_text('stopped run\n')
    hold = root / 'hold_beta'
    hold.write_text('')
    before = len(read_ledger(ledger))
    p = subprocess.Popen(me + ['run', '--tests', 'alpha,beta', '--reason', 'to be stopped', '--repo', 'another-name'],
                         cwd=quiet['cwd'], env=quiet['env'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        limit = time.monotonic() + 10
        while len(read_ledger(ledger)) == before and p.poll() is None and time.monotonic() < limit:
            time.sleep(0.05)
        p.kill()
        p.wait()
    finally:
        hold.unlink()   # what the killed run left behind ends by itself
    new = read_ledger(ledger)[before:]
    check('a run killed in its second test has recorded the first, and no end', [r.get('test') for r in new] == ['alpha'], new)
    out = subprocess.run(me + ['status', '--tests', 'alpha,beta'], **quiet).stdout
    check('status then has the first test passed and the other not run', 'alpha: passed' in out and 'beta: not run' in out, out)
    check('status says how many of its tests the stopped run left', 'no end marker' in out and '1 of its 2 tests recorded' in out, out)
    r = subprocess.run(me + ['run', '--tests', 'alpha,beta', '--reason', 'the rest'], **quiet)
    new = read_ledger(ledger)[before + 1:]
    check('the next run runs only the rest, and ends with its marker', r.returncode == 0 and len(new) == 2 and
          new[0].get('test') == 'beta' and new[1].get('run') == new[0]['run'] and 'ended' in new[1]
          and (new[1]['recorded'], new[1]['of'], new[1]['exit']) == (1, 1, 0), r.stdout + str(new))
    out = subprocess.run(me + ['status', '--tests', 'beta'], **quiet).stdout
    check('status names no run that ended', 'beta: passed' in out and 'no end marker' not in out, out)


def _gone(pid):
    try:
        os.kill(pid, 0)
        return False
    except ProcessLookupError:
        return True


def _wait(until, secs=15):
    limit = time.monotonic() + secs
    while not until() and time.monotonic() < limit:
        time.sleep(0.05)
    return until()


def jobs_selftest(root, ledger, me, quiet, check):
    """Side by side (tools/test_jobs.py): the split, a job that dies, a stop partway, the machine limit, the output."""
    order = root / 'order.log'
    before = {f: (root / f).read_text() for f in ('src/a.txt', 'src/b.txt', 'src/d.cpp', 'tests/leaf/e_run.py')}

    def fresh(text):   # every test unrun again
        for f, was in before.items():
            (root / f).write_text(was + ('// %s\n' if f.endswith('.cpp') else '# %s\n') % text)
        if order.is_file():
            order.unlink()

    def run(*a, **env):
        return subprocess.run(me + ['run', '--reason', 'jobs'] + list(a), **dict(quiet, env=dict(quiet['env'], **env)))

    def log():
        return order.read_text().splitlines() if order.is_file() else []
    tests = {t: {'module': m, 'sources': s} for t, m, s in (
        ('one', 'm1.py', ['h1.py']), ('two', 'm2.py', ['h1.py', 'h2.py']), ('three', 'm3.py', ['h2.py']),
        ('four', 'm4.py', []), ('five', 'm4.py', []), ('six', 'm5.py', ['c.py', 'h1.py']), ('seven', 'm5.py', ['c.py', 'h1.py']))}
    text = {'h1.py': b'native.compiler()', 'h2.py': b'native.compiler()', 'c.py': b'cached_build(x)'}
    jobs = test_jobs.split(text.get, tests, list(tests), {'four': 9, 'seven': 5})
    check('tests that share a build are one job, also through a third; a cached build\'s go alone; the longest first',
          [j.tests for j in jobs] == [['four', 'five'], ['seven'], ['one', 'two', 'three'], ['six']], jobs)
    for what, bad in (('dropped', [['one']]), ('doubled', [['one', 'two'], ['two']]), ('added', [['one', 'two', 'six']])):
        try:
            test_jobs.check_split([test_jobs.Job(ts, 0) for ts in bad], ['one', 'two'])
            caught = False
        except RuntimeError:
            caught = True
        check('a split with a test %s is refused' % what, caught)
    everyone = 'alpha,beta,delta,epsilon'
    fresh('slow')
    (root / 'slow').write_text('')
    r = run('--tests', everyone)
    (root / 'slow').unlink()
    out = r.stdout.splitlines()
    together = all(out[i:i + 4] == ['   %s one' % n, '   %s two' % n, 'ok   ' + n, '     1 checks, 0 failed, 0.0 s']
                   for n in everyone.split(',') for i in [out.index('   %s one' % n) if '   %s one' % n in out else 0])
    first_end = next((i for i, l in enumerate(log()) if l[0] == '-'), 0)
    check('four tests run side by side, each one\'s lines together', r.returncode == 0 and '4 of 4 recorded' in r.stdout and
          together and first_end > 1, r.stdout + str(log()))
    fresh('die')
    (root / 'die_beta').write_text('')
    r = run('--tests', everyone)
    (root / 'die_beta').unlink()
    check('a job that dies without a result fails the run and is named, though it exits 0', r.returncode == 1 and
          '3 of 4 recorded' in r.stdout and 'without a result for: beta' in r.stdout and
          'not reported (their job stopped): beta' in r.stdout, r.stdout)
    if not test_jobs.fcntl:
        print('     (no machine-wide limit and no parent watch on this system: not checked)')
        return
    fresh('limit')
    (root / 'slow').write_text('')
    r = run('--tests', everyone, ALBW_TEST_MACHINE_JOBS='1')
    (root / 'slow').unlink()
    check('the machine limit holds: with 1 no two jobs overlap', r.returncode == 0 and len(log()) == 8 and
          all(a[0] == '+' and b[0] == '-' and a[1:] == b[1:] for a, b in zip(log()[::2], log()[1::2])), r.stdout + str(log()))
    for how, sig in (('stopped', 'SIGTERM'), ('killed outright', 'SIGKILL')):
        fresh(how)
        holds = [root / 'hold_beta', root / 'hold_delta']
        for h in holds:
            h.write_text('')
        p = subprocess.Popen(me + ['run', '--reason', 'jobs', '--tests', 'alpha,beta,delta'], cwd=quiet['cwd'],
                             env=dict(quiet['env'], ALBW_TEST_MACHINE_JOBS='3'), stdout=subprocess.PIPE, text=True)
        try:
            _wait(lambda: len(log()) == 4)
            pids = [int(l.split()[1]) for l in log() if l.split()[0] in ('+beta', '+delta')]
            p.send_signal(getattr(signal, sig))
            p.communicate(timeout=30)
            over = _wait(lambda: all(map(_gone, pids)))
            check('a run %s partway takes its jobs\' processes with it' % how, len(pids) == 2 and over, (pids, log()))
        finally:
            for h in holds:
                h.unlink()
        r = subprocess.run(me + ['status', '--tests', 'alpha,beta,delta'], **quiet)
        check('and keeps what had ended', 'alpha: passed' in r.stdout and 'beta: not run' in r.stdout and
              'delta: not run' in r.stdout and '1 of its 3 tests recorded' in r.stdout, r.stdout)
        r = run('--tests', 'alpha,beta,delta', ALBW_TEST_MACHINE_JOBS='1')
        check('its places in the machine limit are free again, and the rest runs', r.returncode == 0 and
              '2 of 2 recorded' in r.stdout and not list((root / 'build/difftests/jobs').iterdir()), r.stdout)


# A job for share_selftest: it builds 'old' as a cached program does (the program, then its manifest) unless it was
# handed one, says so, and stays until it is let go.
SHARE_JOB = r'''import os, sys, time
from pathlib import Path
out, go = Path(os.environ['ALBW_TEST_BUILD']), Path(sys.argv[1])
had = (out / 'prog.manifest').read_text() if (out / 'prog.manifest').is_file() else 'nothing'
(out / 'prog').write_text('old')
(out / 'prog.manifest').write_text('old')
Path(sys.argv[2]).write_text(had)
while not go.exists():
    time.sleep(0.02)
print('ok   one')
'''


def share_selftest(tmp, check):
    """The programs jobs hand on: a program built by hand while a job that holds an older one runs is still there when
    the job ends, and the next run's job gets the finished job's program."""
    root = tmp / 'share'
    base, go, had = root / 'build', root / 'go', root / 'had'
    base.mkdir(parents=True)

    def start():
        had.unlink(missing_ok=True)
        r = test_jobs.Run(root, 'r', [test_jobs.Job(['one'], 0)], 1, [sys.executable, '-c', SHARE_JOB, str(go), str(had)],
                          dict(os.environ, ALBW_TEST_BUILD=str(base)), root / 'slots', lambda *a: None, lambda text: None)
        t = threading.Thread(target=r.go)
        t.start()
        started = _wait(had.is_file)
        return r, t, started

    def hand():
        return [(base / n).read_text() if (base / n).is_file() else 'nothing' for n in ('prog', 'prog.manifest')]
    r, t, started = start()
    try:
        (base / 'prog').write_text('new')
        (base / 'prog.manifest').write_text('new')
    finally:
        go.write_text('')
        t.join(30)
    check('a program built by hand while a job holding an older one runs is still there when the job ends',
          started and not r.trouble and hand() == ['new', 'new'], (started, r.trouble, hand()))
    for n in ('prog', 'prog.manifest'):
        (base / n).unlink()
    r, t, started = start()
    t.join(30)
    check('a finished job\'s program is handed to the next run\'s job, and not to the hand runs\' folder',
          started and had.read_text() == 'old' and hand() == ['nothing', 'nothing'],
          (started, had.is_file() and had.read_text(), hand()))
    if test_jobs.fcntl:   # a build under way: its new program in place, its manifest still the old one's
        source, target = root / 'source', root / 'target'
        for d in (source, target):
            d.mkdir()
        (source / 'prog').write_text('new')
        (source / 'prog.manifest').write_text('old')
        lock = test_jobs._try_lock(source / 'prog.lock')
        test_jobs._share(source, target)
        during = sorted(p.name for p in target.iterdir())
        lock.close()
        test_jobs._share(source, target)
        after = sorted(p.name for p in target.iterdir())
        check('a program is not copied while it is being built, and is after',
              during == [] and after == ['prog', 'prog.manifest'], (during, after))


def includes_selftest(root, run, lines, check):
    """ALBW-231: a test is fingerprinted over what its sources include, to the end, and over the C++ standard."""
    r = run('run', '--tests', 'delta')
    n = len(lines())
    r = run('run', '--tests', 'delta')
    check('delta passed and is not run again', r.returncode == 0 and len(lines()) == n and 'nothing run' in r.stdout,
          r.stdout + r.stderr)
    (root / 'src/unrelated.h').write_text('// 2\n')
    r = run('run', '--tests', 'delta')
    check('a header nothing of delta\'s includes reruns nothing', len(lines()) == n and 'nothing run' in r.stdout, r.stdout)
    (root / 'src/inc/e.h').write_text('// 2\n')
    r = run('status', '--tests', 'delta')
    check('a change to a header only reached through another header sends delta back to "not run"',
          'delta: not run' in r.stdout, r.stdout)
    run('run', '--tests', 'delta')
    (root / 'CMakeLists.txt').write_text('set(CMAKE_CXX_STANDARD 17)\n')
    r = run('status', '--tests', 'alpha,delta')
    check('setting the C++ standard sends every test back to "not run"',
          'delta: not run' in r.stdout and 'alpha: not run' in r.stdout, r.stdout)
    run('run', '--tests', 'delta')
    (root / 'CMakeLists.txt').write_text('# the standard\nset(CMAKE_CXX_STANDARD 17)\n')
    r = run('status', '--tests', 'delta')
    check('a CMakeLists change that keeps the standard reruns nothing', 'delta: passed' in r.stdout, r.stdout)
    (root / 'CMakeLists.txt').write_text('set(CMAKE_CXX_STANDARD 20)\n')
    r = run('status', '--tests', 'delta')
    check('a change of standard sends delta back to "not run"', 'delta: not run' in r.stdout, r.stdout)


def imports_selftest(root, run, check):
    """ALBW-211: a test is fingerprinted over the repo Python its module and sources import, to the end, and every
    test over what the harness's Python imports."""
    run('run', '--tests', 'alpha,epsilon', '--reason', 'selftest: alpha has an hour recorded')
    r = run('status', '--tests', 'alpha,epsilon')
    check('alpha and epsilon passed', 'alpha: passed' in r.stdout and 'epsilon: passed' in r.stdout, r.stdout)
    (root / 'tools/e_tool.py').write_text('import e_deep\n\n\ndef literal_words():\n    return 2\n')
    r = run('status', '--tests', 'alpha,epsilon')
    check('a change to a tool that only a listed helper imports sends that test back to "not run", and no other',
          'epsilon: not run' in r.stdout and 'alpha: passed' in r.stdout, r.stdout)
    run('run', '--tests', 'epsilon')
    (root / 'tools/e_deep.py').write_text('# 2\n')
    r = run('status', '--tests', 'alpha,epsilon')
    check('so does one reached through that tool\'s own import', 'epsilon: not run' in r.stdout and 'alpha: passed' in r.stdout,
          r.stdout)
    run('run', '--tests', 'epsilon')
    (root / 'tools/unused_tool.py').write_text('# 2\n')
    r = run('status', '--tests', 'alpha,epsilon')
    check('a tool nothing imports reruns nothing', 'epsilon: passed' in r.stdout and 'alpha: passed' in r.stdout, r.stdout)
    (root / 'tools/h_tool.py').write_text('# 2\n')
    r = run('status', '--tests', 'alpha,epsilon')
    check('a tool the harness imports sends every test back to "not run"',
          'epsilon: not run' in r.stdout and 'alpha: not run' in r.stdout, r.stdout)


def guard_selftest(check):
    """ALBW-231: a build's list reaches every test that names it (check.build), and the runner's guard fails a test
    whose build reads a repo file its fingerprint does not cover."""
    diff = str(TOOL_ROOT / 'tests' / 'differential')
    sys.path.insert(0, diff)
    try:
        import check as registry
        import run_tests
        import source_closure as sc
        saved_t, saved_b = dict(registry.TESTS), dict(registry.BUILDS)
        try:
            registry.BUILDS.clear()
            registry.TESTS.clear()
            registry.test('names_it', sources=['tests/leaf/holder.py'])(lambda c: None)
            registry.test('does_not', sources=['src/other.cpp'])(lambda c: None)
            registry.build('tests/leaf/holder.py', ['src/game/whole.cpp'])
            check('a test that names a build\'s file reaches the build\'s whole list',
                  'src/game/whole.cpp' in registry.sources_of('names_it') and
                  'src/game/whole.cpp' not in registry.sources_of('does_not'), registry.sources_of('names_it'))
        finally:
            registry.TESTS.clear(), registry.TESTS.update(saved_t)
            registry.BUILDS.clear(), registry.BUILDS.update(saved_b)
        src = 'src/game/engine/viewport_math.cpp'
        cmd = [run_tests.native.compiler(), '-std=c++%d' % cxx_standard.of_repo(TOOL_ROOT), '-fsyntax-only',
               '-I' + str(TOOL_ROOT / 'src'), str(TOOL_ROOT / src)]

        def strays(allowed):
            run_tests._guard['allowed'], run_tests._guard['stray'] = set(allowed), set()
            try:
                run_tests._guarded_run(cmd, capture_output=True)
            finally:
                run_tests._guard['allowed'] = None
            return run_tests._guard['stray']
        covered = sc.closure(run_tests._read, [src])
        check('the guard finds nothing stray when the fingerprint covers the build (the closure agrees with the compiler)',
              strays(covered) == set(), strays(covered))
        left = [f for f in covered if f.endswith('.h')][:1]
        got = strays(set(covered) - set(left))
        check('the guard names a header the fingerprint leaves out', bool(left) and got == set(left), (left, got))
        got = strays(set(covered) - {src})
        check('the guard names a compiled file the fingerprint leaves out', got == {src}, got)
        # a harness file (the harness hash covers it for every test) is never stray, though no test lists it
        hcmd = [run_tests.native.compiler(), '-std=c++%d' % cxx_standard.of_repo(TOOL_ROOT), '-fsyntax-only',
                str(TOOL_ROOT / 'tests/native/harness.cpp')]
        run_tests._guard['allowed'], run_tests._guard['stray'] = set(sc.closure(run_tests._read, ['src/crt/arm_float.h'])), set()
        try:
            run_tests._guarded_run(hcmd, capture_output=True)
        finally:
            run_tests._guard['allowed'] = None
        check('the guard leaves out a harness file (tests/native/), which every fingerprint covers',
              run_tests._guard['stray'] == set(), run_tests._guard['stray'])
        check('a test module and run_capped.py are not harness to the guard',
              not run_tests._in_harness('tests/differential/test_x.py') and
              not run_tests._in_harness('tests/differential/run_capped.py') and
              run_tests._in_harness('tests/differential/harness_x.cpp'), '')
        check('the harness\'s own library (native.SOURCES) is harness to the guard',
              all(run_tests._in_harness(f) for f, _ in run_tests.native.SOURCES), run_tests.native.SOURCES)
    finally:
        sys.path.remove(diff)


def carry_selftest(tmp, check):
    """carry on a small git project: commit A, then B differing only in run_capped.py; a source changed, or another
    harness file changed, is refused."""
    root = tmp / 'proj2'
    for d in ('tests/differential', 'tests/native', 'src', 'tools'):
        (root / d).mkdir(parents=True)
    here = Path(__file__).resolve()
    shutil.copy(here.parent.parent / 'tests/differential/run_capped.py', root / 'tests/differential/run_capped.py')
    for helper in ('test_ledger.py', 'cxx_standard.py', 'source_closure.py', 'test_jobs.py', 'test_answers.py', 'test_helpers.py', 'filled_memory.py'):
        shutil.copy(here.parent / helper, root / 'tools' / helper)
    (root / RUNNER).write_text(SELF_RUNNER)
    for n in ('test_a.py', 'test_b.py', 'test_d.py'):
        (root / 'tests/differential' / n).write_text('# test\n')
    (root / 'src/a.txt').write_text('1\n')
    (root / 'src/b.txt').write_text('1\n')
    (root / 'tests/native/h.cpp').write_text('// harness\n')
    fake = tmp / 'code2.bin'
    fake.write_bytes(b'original')
    ledger = tmp / 'ledger2.jsonl'
    env = dict(os.environ, ALBW_TEST_LEDGER=str(ledger), ALBW_CODE_BIN=str(fake), GIT_CONFIG_GLOBAL=os.devnull,
               GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@t', GIT_COMMITTER_NAME='t', GIT_COMMITTER_EMAIL='t@t')

    def g(*a):
        return subprocess.run(['git', '-C', str(root), *a], capture_output=True, text=True, env=env).stdout.strip()

    def commit(msg):
        g('add', '-A')
        g('commit', '-q', '-m', msg)
        return g('rev-parse', 'HEAD')

    g('init', '-q')
    a = commit('A')
    me = [sys.executable, str(root / 'tools/test_ledger.py')]

    def run(*args):
        return subprocess.run(me + list(args), capture_output=True, text=True, cwd=str(root), env=env)

    # The passes A had, as the code before ALBW-201 fingerprinted them (run_capped.py in the harness hash): alpha
    # passed, beta failed.
    tests = {'alpha': {'module': 'test_a.py', 'sources': ['src/a.txt']}, 'beta': {'module': 'test_b.py', 'sources': ['src/b.txt']},
             'delta': {'module': 'test_d.py', 'sources': ['src/d.cpp']}}
    saved = os.environ.get('ALBW_CODE_BIN')
    os.environ['ALBW_CODE_BIN'] = str(fake)
    try:
        old = fingerprints(root, tests, leave_out=set())
    finally:
        if saved is None:
            del os.environ['ALBW_CODE_BIN']
        else:
            os.environ['ALBW_CODE_BIN'] = saved
    append_ledger(ledger, [{'test': 'alpha', 'repo': 'proj2', 'fingerprint': old['alpha'], 'result': 'ok', 'time': 'x', 'commit': a},
                           {'test': 'beta', 'repo': 'proj2', 'fingerprint': old['beta'], 'result': 'FAIL', 'time': 'x', 'commit': a}])
    with open(root / 'tests/differential/run_capped.py', 'a') as f:
        f.write('# changed\n')
    commit('B: run_capped only')
    r = run('carry', '--from', a)
    check('carry needs a --reason', r.returncode == 2 and '--reason' in r.stderr, r.stderr)
    r = run('carry', '--from', a, '--reason', 'selftest', '--dry-run')
    check('a dry run writes nothing', r.returncode == 0 and 'dry run' in r.stdout and '"carried"' not in ledger.read_text(), r.stdout)
    r = run('carry', '--from', a, '--reason', 'selftest')
    rows = [json.loads(l) for l in ledger.read_text().splitlines()]
    carried = [x for x in rows if x.get('carried')]
    check('carry moves a pass across a run_capped.py change, marked carried with its reason and commit',
          r.returncode == 0 and len(carried) == 1 and carried[0]['test'] == 'alpha' and carried[0]['from'] == a
          and carried[0]['reason'] == 'selftest' and carried[0]['result'] == 'ok', r.stdout + r.stderr)
    check('carry never carries a FAIL', 'beta: not carried: FAILED' in r.stdout and not any(x['test'] == 'beta' for x in carried), r.stdout)
    r = run('status')
    check('status shows a carried pass as carried', 'alpha: passed on this code' in r.stdout and '(carried from %s)' % a in r.stdout, r.stdout)
    r = run('carry', '--from', a, '--reason', 'selftest again')
    check('a test already passed is not carried twice', len([l for l in ledger.read_text().splitlines() if '"carried"' in l]) == 1, r.stdout)
    ledger.write_text('')
    r = run('carry', '--from', a, '--reason', 'selftest')
    check('a test with no result is not carried', 'alpha: not carried: no result' in r.stdout and not ledger.read_text().strip(), r.stdout)
    append_ledger(ledger, [{'test': 'alpha', 'repo': 'proj2', 'fingerprint': old['alpha'], 'result': 'ok', 'time': 'x', 'commit': a}])
    (root / 'src/a.txt').write_text('2\n')
    commit('C: a source')
    r = run('carry', '--from', a, '--reason', 'selftest')
    check('a test whose source changed is refused, by name', 'alpha: refused, changed since' in r.stdout and 'src/a.txt' in r.stdout
          and '"carried"' not in ledger.read_text(), r.stdout + r.stderr)
    (root / 'tests/native/h.cpp').write_text('// harness 2\n')
    commit('D: another harness file')
    r = run('carry', '--from', a, '--reason', 'selftest')
    check('carry refuses outright when another harness file changed', r.returncode == 2 and 'tests/native/h.cpp' in r.stderr, r.stderr)
    # --allow (ALBW-220): beta passes at D under today's fingerprint; E changes only tests/native/h.cpp
    d = g('rev-parse', 'HEAD')
    os.environ['ALBW_CODE_BIN'] = str(fake)
    try:
        at_d = fingerprints(root, tests)
    finally:
        if saved is None:
            del os.environ['ALBW_CODE_BIN']
        else:
            os.environ['ALBW_CODE_BIN'] = saved
    ledger.write_text('')
    append_ledger(ledger, [{'test': 'beta', 'repo': 'proj2', 'fingerprint': at_d['beta'], 'result': 'ok', 'time': 'x', 'commit': d}])
    (root / 'tests/native/h.cpp').write_text('// harness 3\n')
    commit('E: one harness file')
    r = run('carry', '--from', d, '--reason', 'selftest', '--allow', 'tests/native/other.cpp')
    check('--allow of another file does not let this one through', r.returncode == 2 and 'tests/native/h.cpp' in r.stderr
          and '"carried"' not in ledger.read_text(), r.stderr)
    r = run('carry', '--from', d, '--reason', 'selftest', '--allow', 'tests/native/h.cpp')
    carried = [json.loads(l) for l in ledger.read_text().splitlines() if '"carried"' in l]
    check('--allow carries a pass across that file, the row naming it', r.returncode == 0 and len(carried) == 1
          and carried[0]['test'] == 'beta' and carried[0]['allowed'] == ['tests/native/h.cpp'], r.stdout + r.stderr)
    r = run('carry', '--from', g('rev-parse', 'HEAD'), '--reason', 'selftest', '--allow', 'tests/native/h.cpp')
    check('carry refuses when the harness did not change at all', r.returncode == 2 and 'nothing' in r.stderr, r.stderr)
    # ALBW-211: beta passes at E; F changes what a fingerprint covers (a new rule in the ledger's own code) and one
    # harness file. The pass at E was made by E's rules, so carry must look it up under them.
    e = g('rev-parse', 'HEAD')
    os.environ['ALBW_CODE_BIN'] = str(fake)
    try:
        at_e = fingerprints(root, tests)
    finally:
        if saved is None:
            del os.environ['ALBW_CODE_BIN']
        else:
            os.environ['ALBW_CODE_BIN'] = saved
    ledger.write_text('')
    append_ledger(ledger, [{'test': 'beta', 'repo': 'proj2', 'fingerprint': at_e['beta'], 'result': 'ok', 'time': 'x', 'commit': e}])
    code = (root / 'tools/test_ledger.py').read_text()
    rule = "    common.update(standard_of(files).encode())\n"
    (root / 'tools/test_ledger.py').write_text(code.replace(rule, rule + "    common.update(b'a new rule\\n')\n", 1))
    (root / 'tests/native/h.cpp').write_text('// harness 4\n')
    commit('F: a new fingerprint rule')
    r = run('carry', '--from', e, '--reason', 'selftest', '--allow', 'tests/native/h.cpp')
    carried = [json.loads(l) for l in ledger.read_text().splitlines() if '"carried"' in l]
    check('carry finds a pass made under the base\'s fingerprint rules, after the rules changed',
          r.returncode == 0 and len(carried) == 1 and carried[0]['test'] == 'beta', r.stdout + r.stderr)


def submodule_selftest(tmp, check):
    """A project with a submodule: a worktree made without it is refused for run and status, naming the submodule and
    the command; once it is checked out both go ahead; at another commit than the pinned one, refused again."""
    env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@t',
               GIT_COMMITTER_NAME='t', GIT_COMMITTER_EMAIL='t@t', ALBW_TEST_LEDGER=str(tmp / 'ledger3.jsonl'),
               ALBW_CODE_BIN=str(tmp / 'code.bin'))

    def g(where, *a):
        return subprocess.run(['git', '-C', str(where), '-c', 'protocol.file.allow=always', *a], capture_output=True,
                              text=True, env=env)
    sub = tmp / 'subsrc'
    sub.mkdir()
    g(sub, 'init', '-q')
    (sub / 'f.txt').write_text('1\n')
    g(sub, 'add', 'f.txt')
    g(sub, 'commit', '-q', '-m', 'one')
    root = tmp / 'proj3'
    for d in ('tests/differential', 'tests/native', 'src', 'tools'):
        (root / d).mkdir(parents=True)
    here = Path(__file__).resolve()
    shutil.copy(here.parent.parent / 'tests/differential/run_capped.py', root / 'tests/differential/run_capped.py')
    for helper in ('test_ledger.py', 'cxx_standard.py', 'source_closure.py', 'test_jobs.py', 'test_answers.py', 'test_helpers.py', 'filled_memory.py'):
        shutil.copy(here.parent / helper, root / 'tools' / helper)
    (root / RUNNER).write_text(SELF_RUNNER)
    for n in ('test_a.py', 'test_b.py', 'test_d.py'):
        (root / 'tests/differential' / n).write_text('# test\n')
    for n in ('a.txt', 'b.txt'):
        (root / 'src' / n).write_text('1\n')
    (root / 'tests/native/h.cpp').write_text('// harness\n')
    g(root, 'init', '-q')
    g(root, 'submodule', 'add', '-q', str(sub), 'extern/s')
    g(root, 'add', '-A')
    g(root, 'commit', '-q', '-m', 'with a submodule')
    wt = tmp / 'proj3wt'
    g(root, 'worktree', 'add', '-q', '--detach', str(wt))
    me = [sys.executable, str(wt / 'tools/test_ledger.py')]

    def run(*a):
        return subprocess.run(me + list(a), capture_output=True, text=True, cwd=str(wt), env=env)
    for cmd in (['run', '--tests', 'alpha'], ['status']):
        r = run(*cmd)
        check('%s in a checkout without its submodule is refused, naming it and the command' % cmd[0],
              r.returncode == 2 and 'extern/s (not checked out)' in r.stderr and SUBMODULES_FIX in r.stderr, r.stderr)
    g(wt, 'submodule', 'update', '-q', '--init')
    r = run('status')
    check('status goes ahead once the submodule is checked out', r.returncode == 0 and 'alpha: ' in r.stdout,
          r.stdout + r.stderr)
    r = run('run', '--tests', 'alpha')
    check('a run goes ahead once the submodule is checked out', r.returncode == 0, r.stdout + r.stderr)
    (sub / 'f.txt').write_text('2\n')
    g(sub, 'commit', '-q', '-am', 'two')
    g(wt / 'extern/s', 'pull', '-q', 'origin', 'HEAD')
    for cmd in (['run', '--tests', 'alpha'], ['status']):
        r = run(*cmd)
        check('%s with the submodule at another commit than the pinned one is refused' % cmd[0],
              r.returncode == 2 and 'extern/s (not at the commit this checkout pins)' in r.stderr, r.stderr)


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
        for n in ('test_a.py', 'test_b.py', 'test_d.py', 'test_e.py'):
            (root / 'tests/differential' / n).write_text('# test\n')
        (root / 'src/a.txt').write_text('1\n')
        (root / 'src/b.txt').write_text('1\n')
        (root / 'tests/leaf').mkdir()
        (root / 'tools').mkdir()
        (root / 'tests/leaf/e_run.py').write_text('import os\n\n\ndef words():\n    from e_tool import literal_words\n    return literal_words()\n')
        (root / 'tools/e_tool.py').write_text('import e_deep\n\n\ndef literal_words():\n    return 1\n')
        (root / 'tools/e_deep.py').write_text('# 1\n')
        (root / 'tools/unused_tool.py').write_text('# 1\n')
        (root / 'tests/differential/helper.py').write_text('import sys\nimport h_tool\n')
        (root / 'tools/h_tool.py').write_text('# 1\n')
        (root / 'src/inc').mkdir()
        (root / 'src/d.cpp').write_text('#include "inc/d.h"\n')
        (root / 'src/inc/d.h').write_text('#include "e.h"\n')
        (root / 'src/inc/e.h').write_text('// 1\n')
        (root / 'src/unrelated.h').write_text('// 1\n')
        (root / 'tests/native/h.cpp').write_text('// harness\n')
        fake = tmp / 'code.bin'
        fake.write_bytes(b'original')
        env = dict(os.environ, ALBW_TEST_LEDGER=str(tmp / 'ledger.jsonl'), ALBW_CODE_BIN=str(fake))
        quiet = dict(capture_output=True, text=True, cwd=str(root), env=env)
        # the ledger finds the project from its own place: copy it in
        for helper in ('test_ledger.py', 'cxx_standard.py', 'source_closure.py', 'test_jobs.py', 'test_answers.py', 'test_helpers.py', 'filled_memory.py'):
            shutil.copy(Path(__file__).resolve().parent / helper, root / 'tools' / helper)
        me = [sys.executable, str(root / 'tools/test_ledger.py')]

        def run(*a):
            return subprocess.run(me + list(a), **quiet)

        def lines():
            p = tmp / 'ledger.jsonl'
            return [l for l in p.read_text().splitlines() if 'test' in json.loads(l)] if p.is_file() else []
        bare = dict(env); bare.pop('ALBW_TEST_LEDGER')
        r = subprocess.run(me + ['run', '--tests', 'alpha'], **dict(quiet, env=bare))
        check('a run without ALBW_TEST_LEDGER is refused and names the private file', r.returncode == 2 and
              'ALBW_TEST_LEDGER' in r.stderr and 'test-ledger.jsonl' in r.stderr and not (root / 'build/test-ledger.jsonl').exists(), r.stderr)
        r = subprocess.run(me + ['run', '--tests', 'alpha', '--local-ledger'], **dict(quiet, env=bare))
        check('--local-ledger runs on the repo\'s own file and says so', r.returncode == 0 and
              'ledger: ' in r.stdout and 'not set' in r.stdout and (root / 'build/test-ledger.jsonl').is_file(), r.stdout + r.stderr)
        r = subprocess.run(me + ['status'], **dict(quiet, env=dict(env, ALBW_DUMP=str(tmp / 'dump.3ds'))))
        check('the tests are listed without the dump, given or not (a module reading it at import fails every listing)',
              r.returncode == 0 and 'alpha: not run' in r.stdout, r.stdout + r.stderr)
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
        with open(root / 'tests/differential/run_capped.py', 'a') as f:
            f.write('# a change to the cap wrapper\n')
        r = run('run', '--tests', 'alpha,beta')
        check('a change to run_capped.py reruns nothing (it only watches and kills)',
              r.returncode == 0 and len(lines()) == 2 and 'nothing run' in r.stdout, r.stdout)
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
        stopped_run_selftest(root, tmp / 'ledger.jsonl', me, quiet, check)
        jobs_selftest(root, tmp / 'ledger.jsonl', me, quiet, check)
        includes_selftest(root, run, lines, check)
        imports_selftest(root, run, check)
        share_selftest(tmp, check)
        carry_selftest(tmp, check)
        guard_selftest(check)
        submodule_selftest(tmp, check)
        import test_answers_selftest
        test_answers_selftest.selftest(tmp, check)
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
            p.add_argument('--jobs', type=int, default=test_jobs.DEFAULT_JOBS,
                           help='how many jobs at once (default %d; %d over every run on the machine)'
                                % (test_jobs.DEFAULT_JOBS, test_jobs.MACHINE_JOBS))
            p.add_argument('--mem-gb', type=float, default=4, help='the memory cap of each job')
            p.add_argument('--secs', type=float, default=1800)
    p = sub.add_parser('carry', help='carry passes across a harness change that cannot alter what a test computes (the lead runs it)')
    p.add_argument('--from', dest='base', required=True, help='the commit whose passes are carried')
    p.add_argument('--allow', action='append', default=[], metavar='PATH',
                   help='a harness file that may differ (repeatable; run_capped.py always may)')
    p.add_argument('--reason', help='written on every carried row (required)')
    p.add_argument('--repo', help='the repo name for the ledger (default: the checkout\'s folder)')
    p.add_argument('--dry-run', action='store_true', help='say what would be carried, write nothing')
    for name, what in (('carry-answers', 'give the passes a checkout has by its files to the same tests by its answers (the lead runs it)'),
                       ('carry-rule', 'give the passes a checkout has by its own tools\' rule the names this one\'s has for them (the lead runs it)')):
        p = sub.add_parser(name, help=what)
        p.add_argument('--at', type=Path, default=TOOL_ROOT, help='the checkout (default: this one)')
        p.add_argument('--reason', help='written on every carried row (required)')
        p.add_argument('--repo', help='the repo name for the ledger (default: the checkout\'s folder)')
        p.add_argument('--dry-run', action='store_true', help='say what would be carried, write nothing')
    sub.add_parser('selftest')
    args = ap.parse_args()
    if args.cmd == 'run' and args.jobs < 1:
        die('--jobs is at least 1')
    if args.cmd == 'selftest':
        return selftest()
    if args.cmd in ('carry-answers', 'carry-rule'):
        root = args.at.resolve()
        announce(root)
        check_submodules(root)
        return (carry_answers if args.cmd == 'carry-answers' else carry_rule)(root, (args.reason or '').strip(), repo_name(root, args.repo), args.dry_run)
    if args.cmd == 'carry':
        announce(TOOL_ROOT)
        base = git(TOOL_ROOT, 'rev-parse', '--verify', args.base + '^{commit}') or die('not a commit: %s' % args.base)
        return carry(TOOL_ROOT, base, (args.reason or '').strip(), repo_name(TOOL_ROOT, args.repo), args.dry_run, args.allow)
    return cmd_run(args, TOOL_ROOT) if args.cmd == 'run' else cmd_status(args, TOOL_ROOT)


if __name__ == '__main__':
    sys.exit(main())
