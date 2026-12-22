#!/usr/bin/env python3
"""Run a test with a memory cap and a wall-clock limit.

    python3 tests/differential/run_capped.py [--mem-gb 4] [--secs 1800] [--log FILE] [--parent PID] -- cmd args...

macOS does not enforce `ulimit -v`, so this polls the resident size (ps) of
the child's whole family twice a second and kills the family past either
limit. The family is the child's process group, every descendant by parent
pid (a child that starts a group or session of its own, as REA does with
Ghidra's JVM, is still counted), and every process seen in it before that is
still the same process (pid and start time), so one left behind by a parent
that exited is counted and killed too. With --log, the size is written every
10 s, to see where a run grows. Exit code: the child's (128 + N when signal N
killed it), or 124 on timeout, 125 over the memory cap. Ctrl+C, SIGTERM or
SIGHUP to the wrapper kill the family too, and whatever of it is left when the
child ends is killed then. With --parent, so does the end of that process, this
one's parent, however it ended (POSIX; exit 130).

It only watches and kills: the child gets this process's output, environment,
folder and arguments as they are, and this prints nothing but `run_capped:`
lines on stderr. tools/test_ledger.py leaves it out of the tests' fingerprints
for that reason; keep it so.
On Windows (2026-11-29) the child runs in a Job Object: the job's memory is
read for the cap and the peak, and closing the job kills whatever is in it.
"""
import os
import signal
import subprocess
import sys
import time


WINDOWS = os.name == 'nt'


class Job:
    """Windows: a Job Object the child is put in, killed with it when closed (KILL_ON_JOB_CLOSE)."""

    def __init__(self, child):
        import ctypes
        from ctypes import wintypes
        self.k = k = ctypes.WinDLL('kernel32', use_last_error=True)
        k.CreateJobObjectW.restype = wintypes.HANDLE
        k.OpenProcess.restype = wintypes.HANDLE
        self.h = k.CreateJobObjectW(None, None)

        class Basic(ctypes.Structure):
            _fields_ = [('a', ctypes.c_int64), ('b', ctypes.c_int64), ('flags', wintypes.DWORD), ('min', ctypes.c_size_t),
                        ('max', ctypes.c_size_t), ('active', wintypes.DWORD), ('affinity', ctypes.c_size_t),
                        ('prio', wintypes.DWORD), ('sched', wintypes.DWORD)]

        class Io(ctypes.Structure):
            _fields_ = [(n, ctypes.c_uint64) for n in ('r', 'w', 'o', 'rb', 'wb', 'ob')]

        class Extended(ctypes.Structure):
            _fields_ = [('basic', Basic), ('io', Io), ('proc_limit', ctypes.c_size_t), ('job_limit', ctypes.c_size_t),
                        ('proc_peak', ctypes.c_size_t), ('job_peak', ctypes.c_size_t)]

        self.Extended, self.ctypes = Extended, ctypes
        info = Extended()
        info.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        k.SetInformationJobObject(wintypes.HANDLE(self.h), 9, ctypes.byref(info), ctypes.sizeof(info))
        p = k.OpenProcess(0x1F0FFF, False, child.pid)  # PROCESS_ALL_ACCESS
        k.AssignProcessToJobObject(wintypes.HANDLE(self.h), wintypes.HANDLE(p))
        k.CloseHandle(wintypes.HANDLE(p))

    def kb(self):  # the job's committed memory now is not given; its peak is, and it only grows
        from ctypes import wintypes
        info = self.Extended()
        self.k.QueryInformationJobObject(wintypes.HANDLE(self.h), 9, self.ctypes.byref(info), self.ctypes.sizeof(info), None)
        return info.job_peak // 1024

    def close(self):  # once: the handle value may be reused after
        from ctypes import wintypes
        if self.h:
            self.k.CloseHandle(wintypes.HANDLE(self.h))
            self.h = None


class Family:
    """POSIX: the child's process group, its descendants, and what was seen of them before (pid and start time)."""

    def __init__(self, child):
        self.root = child.pid
        self.seen = {}   # pid -> start time; bounded by the processes the run starts

    def _ps(self):
        out = subprocess.run(['ps', '-axo', 'pid=,ppid=,pgid=,rss=,lstart='], capture_output=True, text=True,
                             env=dict(os.environ, LC_ALL='C')).stdout
        procs = {}
        for line in out.splitlines():
            f = line.split(None, 4)
            if len(f) == 5 and all(x.isdigit() for x in f[:4]):
                procs[int(f[0])] = (int(f[1]), int(f[2]), int(f[3]), f[4].strip())
        return procs

    def members(self, procs):
        """The family now: the child, its group, what was seen before and is still that process, and all their
        descendants. Each is remembered with its start time."""
        kids = {}
        for pid, (ppid, _, _, _) in procs.items():
            kids.setdefault(ppid, []).append(pid)
        todo = [self.root] + [pid for pid, (_, pgid, _, _) in procs.items() if pgid == self.root]
        todo += [pid for pid, start in self.seen.items() if pid in procs and procs[pid][3] == start]
        mine = set()
        while todo:   # each pid once
            p = todo.pop()
            if p not in mine:
                mine.add(p)
                todo.extend(kids.get(p, []))
        mine = {p for p in mine if p in procs and p != os.getpid()}
        for p in mine:
            self.seen[p] = procs[p][3]
        return mine

    def kb(self):  # the job's committed memory now is not given; its peak is, and it only grows
        from ctypes import wintypes
        info = self.Extended()
        self.k.QueryInformationJobObject(wintypes.HANDLE(self.h), 9, self.ctypes.byref(info), self.ctypes.sizeof(info), None)
        return info.job_peak // 1024

    def close(self):  # once: the handle value may be reused after
        from ctypes import wintypes
        if self.h:
            self.k.CloseHandle(wintypes.HANDLE(self.h))
            self.h = None


class Family:
    """POSIX: the child's process group, its descendants, and what was seen of them before (pid and start time)."""

    def __init__(self, child):
        self.root = child.pid
        self.seen = {}   # pid -> start time; bounded by the processes the run starts

    def _ps(self):
        out = subprocess.run(['ps', '-axo', 'pid=,ppid=,pgid=,rss=,lstart='], capture_output=True, text=True,
                             env=dict(os.environ, LC_ALL='C')).stdout
        procs = {}
        for line in out.splitlines():
            f = line.split(None, 4)
            if len(f) == 5 and all(x.isdigit() for x in f[:4]):
                procs[int(f[0])] = (int(f[1]), int(f[2]), int(f[3]), f[4].strip())
        return procs

    def members(self, procs):
        kids = {}
        for pid, (ppid, _, _, _) in procs.items():
            kids.setdefault(ppid, []).append(pid)
        mine = {pid for pid, (_, pgid, _, _) in procs.items() if pgid == self.root}
        mine |= {pid for pid, start in self.seen.items() if pid in procs and procs[pid][3] == start}
        todo = [self.root] + list(mine)
        while todo:
            p = todo.pop()
            if p in procs and p not in mine or p == self.root:
                mine.add(p)
            for k in kids.get(p, []):
                if k not in mine:
                    mine.add(k)
                    todo.append(k)
        mine = {p for p in mine if p in procs and p != os.getpid()}
        for p in mine:
            self.seen[p] = procs[p][3]
        return mine

    def kb(self):
        procs = self._ps()
        return sum(procs[p][2] for p in self.members(procs))

    def kill(self):
        try:
            os.killpg(self.root, signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass
        for p in self.members(self._ps()):
            try:
                os.kill(p, signal.SIGKILL)
            except (ProcessLookupError, PermissionError):
                pass


def stop(signum, frame):
    raise KeyboardInterrupt


def main():
    argv = sys.argv[1:]
    mem_gb, secs, log, parent = 4.0, 1800.0, None, None
    while argv and argv[0] != '--':
        flag, val = argv[0], argv[1]
        argv = argv[2:]
        if flag == '--mem-gb':
            mem_gb = float(val)
        elif flag == '--secs':
            secs = float(val)
        elif flag == '--log':
            log = open(val, 'a')
        elif flag == '--parent' and not WINDOWS:
            parent = int(val)
    cmd = argv[1:]
    for sig in (signal.SIGTERM, getattr(signal, 'SIGHUP', None)):
        if sig is not None:
            signal.signal(sig, stop)
    child = subprocess.Popen(cmd) if WINDOWS else subprocess.Popen(cmd, start_new_session=True)
    job = Job(child) if WINDOWS else Family(child)
    started = time.time()
    try:
        code, t0, peak = watch(child, mem_gb, secs, log, job, parent)
    except KeyboardInterrupt:
        code, t0, peak = 130, started, 0
        print('run_capped: interrupted, killing the test', file=sys.stderr, flush=True)
    finally:
        if WINDOWS:
            job.close()
        else:
            job.kill()
        child.wait()
    if code < 0:
        code = 128 - code
    print(f'run_capped: exit {code}, {time.time() - t0:.0f} s, peak {peak / 1048576:.2f} GB', file=sys.stderr)
    return code


def watch(child, mem_gb, secs, log, job=None, parent=None):
    t0 = last_log = time.time()
    peak = 0
    code = None
    while code is None:
        time.sleep(0.5)
        code = child.poll()
        if code is not None:
            break
        if parent is not None and os.getppid() != parent:   # nobody reads this any more: nothing is printed
            job.kill()
            child.wait()
            return 130, t0, peak
        try:
            kb = job.kb()
        except OSError:
            continue
        peak = max(peak, kb)
        now = time.time()
        if log and now - last_log >= 10:
            print(f'{now - t0:7.0f}s rss {kb / 1048576:.2f} GB', file=log, flush=True)
            last_log = now
        why = 125 if kb > mem_gb * 1048576 else 124 if now - t0 > secs else None
        if why:
            print(f'run_capped: killed ({"memory" if why == 125 else "time"}: {kb / 1048576:.2f} GB, '
                  f'{now - t0:.0f} s)', file=sys.stderr, flush=True)
            if WINDOWS:
                job.close()
            else:
                job.kill()
            child.wait()
            code = why
    return code, t0, peak


if __name__ == '__main__':
    sys.exit(main())
