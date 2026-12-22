"""Runs a list of tests side by side for tools/test_ledger.py: the split into jobs, the machine-wide limit, and the
jobs themselves (docs/testing.md, "Side by side").

A job is one runner process (tests/differential/run_tests.py) under its own run_capped.py, with a build folder of its
own, so no two jobs ever write the same program. The split only decides how often a program is built.
"""
import collections
import os
import queue
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path

try:
    import fcntl   # Windows has none: no machine-wide limit there
except ImportError:
    fcntl = None

DEFAULT_JOBS = 6
MACHINE_JOBS = 12   # over every run on the machine that shares a ledger; ALBW_TEST_MACHINE_JOBS changes it
RESULT_LINE = re.compile(r'^(ok|FAIL)\s+(\S+)\s*$')
COUNT_LINE = re.compile(r'^\s+\d+ checks, ')   # what the runner prints after a result, the last line of a test's
PEAK_LINE = re.compile(r'^run_capped: exit .* peak ([\d.]+) GB')

Job = collections.namedtuple('Job', 'tests secs')


def split(read, tests, to_run, secs):
    """to_run as jobs, the longest first. Tests that declare the same file holding a compile command share that build,
    so they go in one job, and so do tests that share one with either; a test that declares none goes with its module's.
    A test that declares a cached build (tests/objects/build_cache.py) goes alone: its program is copied from job to
    job (_share), so it is not built again."""
    holds, keys, parent = {}, {}, {}

    def find(k):
        while parent.setdefault(k, k) != k:
            k = parent[k]
        return k
    for t in to_run:
        module = 'tests/differential/' + tests[t]['module']
        declared = [module] + [s for s in tests[t]['sources'] if s.endswith('.py')]
        for f in declared:
            if f not in holds:
                text = read(f) or b''
                holds[f] = 'cached' if b'cached_build(' in text else 'plain' if b'native.compiler()' in text else None
        if any(holds[f] == 'cached' for f in declared):
            keys[t] = ('test', t)
            continue
        mine = [f for f in declared if holds[f]] or [module]
        for f in mine[1:]:
            parent[find(f)] = find(mine[0])
        keys[t] = ('build', mine[0])
    groups = collections.OrderedDict()
    for t in to_run:
        kind, k = keys[t]
        groups.setdefault((kind, find(k) if kind == 'build' else k), []).append(t)
    jobs = [Job(ts, sum(secs.get(t, 0) for t in ts)) for ts in groups.values()]
    check_split(jobs, to_run)
    return sorted(jobs, key=lambda j: -j.secs)


def check_split(jobs, to_run):
    """Every requested test in exactly one job, and nothing else."""
    if collections.Counter(t for j in jobs for t in j.tests) != collections.Counter(dict.fromkeys(to_run, 1)):
        raise RuntimeError('the split into jobs does not hold each requested test exactly once')


def machine_jobs():
    return max(1, int(os.environ.get('ALBW_TEST_MACHINE_JOBS') or MACHINE_JOBS))


def _try_lock(path):
    """The open file holding an exclusive lock on path, or None when another process holds it. The kernel drops the
    lock when the last process that has the file open is gone, however it ended."""
    f = open(path, 'a')
    try:
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return f
    except OSError:
        f.close()
        return None


def _sweep(folder):
    """Remove the job folders of runs that are gone (their lock is free)."""
    if not fcntl or not folder.is_dir():
        return
    for d in folder.iterdir():
        lock = _try_lock(d / 'lock') if (d / 'lock').is_file() else None
        if lock:
            shutil.rmtree(d, ignore_errors=True)
            lock.close()


def _share(source, target):
    """Copy each cached program (a manifest and its program) from one build folder to another that lacks it. The cache
    checks the manifest's key against the files before it uses a program; here the manifest is read again after the
    copy, so a program replaced meanwhile is not paired with the old one's manifest. One being built (its lock taken,
    tests/objects/build_cache.py) is left out: its program is put in place before its manifest."""
    for m in source.glob('*.manifest'):
        name = m.name[:-len('.manifest')]
        lock = None
        try:
            if fcntl:
                lock = _try_lock(source / (name + '.lock'))
                if not lock:
                    continue
            key = m.read_bytes()
            if (target / m.name).is_file() and (target / m.name).read_bytes() == key:
                continue
            shutil.copy2(source / name, target / (name + '.copy'))
            if m.read_bytes() != key:
                os.unlink(target / (name + '.copy'))
                continue
            if (target / m.name).exists():
                os.unlink(target / m.name)
            os.replace(target / (name + '.copy'), target / name)
            (target / (m.name + '.copy')).write_bytes(key)
            os.replace(target / (m.name + '.copy'), target / m.name)
        except OSError:
            continue   # gone or being replaced: the job builds its own
        finally:
            if lock:
                lock.close()


class Run:
    """Runs the jobs, at most `limit` at once and at most machine_jobs() on the machine. record(test, result, secs) is
    called the moment a test ends; emit(text) gets each test's lines together."""

    def __init__(self, root, run_id, jobs, limit, command, env, slots, record, emit):
        self.root, self.jobs, self.limit, self.command, self.env = root, jobs, limit, command, env
        self.slots, self.record, self.emit = slots, record, emit
        self.base = Path(env.get('ALBW_TEST_BUILD') or root / 'build' / 'difftests')
        self.folder = self.base / 'jobs' / run_id
        # The programs jobs built, kept for later jobs and runs. Never copied into self.base: a run by hand starts its
        # program there by path, and must find the one it built.
        self.shared = self.base / 'shared'
        self.lock = threading.Lock()   # the lists below, the ledger and the output
        self.stopping = False
        self.running = {}              # job number -> (process, build folder)
        self.trouble = []              # what went wrong besides a failed test
        self.code, self.peak, self.waited = 0, 0.0, False

    def _slot(self):
        if not fcntl:
            return None
        self.slots.mkdir(parents=True, exist_ok=True)
        while not self.stopping:
            for i in range(machine_jobs()):
                f = _try_lock(self.slots / ('%02d' % i))
                if f:
                    return f
            with self.lock:
                if not self.waited:
                    self.waited = True
                    self.emit('test_ledger: %d jobs already run on this machine; waiting for one to end\n' % machine_jobs())
            time.sleep(0.5)
        return None

    def _job(self, number, job):
        slot = self._slot()
        folder = self.folder / ('%03d' % number)
        try:
            folder.mkdir(parents=True)
            with self.lock:
                if self.stopping:
                    return
                for source in [self.base, self.shared] + [d for _, d in self.running.values()]:
                    _share(source, folder)
                env = dict(self.env, ALBW_TEST=','.join(job.tests), ALBW_TEST_BUILD=str(folder))
                # The job keeps the slot's file open too: the slot stays taken until its processes are gone.
                proc = subprocess.Popen(self.command, env=env, cwd=str(self.root), stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, text=True, errors='replace', bufsize=1,
                                        **({'pass_fds': (slot.fileno(),)} if slot else {}))
                self.running[number] = (proc, folder)
            self._read(number, job, proc)
        finally:
            with self.lock:
                self.running.pop(number, None)
                if folder.is_dir():
                    self.shared.mkdir(parents=True, exist_ok=True)
                    _share(folder, self.shared)
            shutil.rmtree(folder, ignore_errors=True)
            if slot:
                slot.close()

    def _read(self, number, job, proc):
        left, lines, ended, mark = set(job.tests), [], False, time.monotonic()

        def flush():
            if lines:
                self.emit(''.join(lines))
                lines.clear()
        for line in proc.stdout:
            if ended and not COUNT_LINE.match(line):
                with self.lock:
                    flush()
                ended = False
            lines.append(line)
            m = RESULT_LINE.match(line.rstrip('\n'))
            peak = PEAK_LINE.match(line)
            with self.lock:
                if m:
                    now = time.monotonic()
                    if m.group(2) in left:   # recorded before anything else, so a run stopped later keeps it
                        left.remove(m.group(2))
                        self.record(m.group(2), m.group(1), round(now - mark, 2))
                    else:
                        self.trouble.append('job %d gave a result it was not asked for: %s' % (number, m.group(2)))
                    ended, mark = True, now
                elif ended:
                    flush()
                    ended = False
                if peak:
                    self.peak = max(self.peak, float(peak.group(1)))
        code = proc.wait()
        with self.lock:
            flush()
            if code:
                self.code = self.code or code
            if left and not self.stopping:
                self.trouble.append('job %d ended (exit %d) without a result for: %s' % (number, code, ', '.join(sorted(left))))

    def go(self):
        """Run them all. Stopped (Ctrl+C, SIGTERM, SIGHUP), it stops every job's processes first; killed outright, each
        job's run_capped sees its parent gone and does it (--parent)."""
        _sweep(self.base / 'jobs')
        self.folder.mkdir(parents=True)
        own = _try_lock(self.folder / 'lock') if fcntl else None
        todo, done = queue.Queue(), queue.Queue()
        for item in enumerate(self.jobs, 1):
            todo.put(item)

        def work():
            try:
                while not self.stopping:
                    try:
                        number, job = todo.get_nowait()
                    except queue.Empty:
                        break
                    self._job(number, job)
                done.put(None)
            except BaseException as e:   # the main thread stops the run and raises it
                done.put(e)
        workers = [threading.Thread(target=work, daemon=True) for _ in range(min(self.limit, len(self.jobs)))]
        try:
            for w in workers:
                w.start()
            for _ in workers:
                error = done.get()
                if error:
                    raise error
        finally:
            with self.lock:
                self.stopping = True
                procs = [p for p, _ in self.running.values()]
            for p in procs:
                p.terminate()   # run_capped kills its job's whole family on SIGTERM
            for w in workers:
                if w.ident:
                    w.join(30)
            shutil.rmtree(self.folder, ignore_errors=True)
            if own:
                own.close()


def stop_on_signals():
    """SIGTERM and SIGHUP end a run as Ctrl+C does (one that is ignored, as under nohup, stays ignored)."""
    def stop(signum, frame):
        raise KeyboardInterrupt
    for name in ('SIGTERM', 'SIGHUP'):
        sig = getattr(signal, name, None)
        if sig is not None and signal.getsignal(sig) != signal.SIG_IGN:
            signal.signal(sig, stop)


def capped_command(root, python, runner, mem_gb, secs):
    return [sys.executable, str(root / 'tests/differential/run_capped.py'), '--mem-gb', str(mem_gb), '--secs', str(secs),
            '--parent', str(os.getpid()), '--', python, str(root / runner)]
