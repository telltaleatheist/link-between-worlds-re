"""A test program built once per change of what it is built from, not once per test process.

cached_build(out, name, units, link) compiles each unit (a source and its flags) to an object and links them into
out/name. Beside it, out/name.manifest records the key it was built under and the files it was built from: every
source, and every header the compiler listed as it compiled (-MD), so a header no one lists by hand is still covered.
The key is a hash of the compiler (its path and its --version line), every unit's source and flags, the link flags,
and each of those files' path and contents. A later call recomputes the key over the files the manifest names: the
same key reuses the program; any difference (a header edited, a flag changed, a file gone) builds it again. A file
newly included is seen through the file that now includes it, whose contents changed.

A build runs in a private folder under `out` and is renamed into place, the program first, then its manifest, so no
caller runs a half-written program or reads a manifest for another one. A lock file (out/name.lock) is held from the
check to the rename, so test processes that start together build a key once: the first builds, the others wait and
find it built.

Everything here lives in the build folder: never committed, and deleting it only costs one build. The tests' own
fingerprints are not changed by it: a test whose sources change still reruns, and its run builds again.

The key is hashed after the build, when the compiler has listed the headers. A file edited while the build ran would
then be recorded with its new contents against a program built from the old: so when any input was modified after
the build started (or in the two seconds before), the program is put in place with no manifest, and the next call
builds again.
"""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

if sys.platform == 'win32':
    import msvcrt
else:
    import fcntl

FORMAT = 1   # the manifest's layout: a manifest of another layout is a miss
# A file modified this close before a build starts counts as modified during it: a file system's times can be coarser
# than the clock's (FAT's are 2 s).
SETTLE_NS = 2_000_000_000


class _Lock:
    """An exclusive lock on a file, held across processes until released (flock on Unix, locking on Windows)."""

    def __init__(self, path):
        self.f = open(path, 'a+b')

    def __enter__(self):
        if sys.platform == 'win32':
            self.f.seek(0)
            while True:
                try:
                    msvcrt.locking(self.f.fileno(), msvcrt.LK_LOCK, 1)
                    break
                except OSError:   # LK_LOCK gives up after about 10 s; a build takes longer, so wait again
                    continue
        else:
            fcntl.flock(self.f.fileno(), fcntl.LOCK_EX)
        return self

    def __exit__(self, *exc):
        if sys.platform == 'win32':
            self.f.seek(0)
            msvcrt.locking(self.f.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            fcntl.flock(self.f.fileno(), fcntl.LOCK_UN)
        self.f.close()


_versions = {}


def _compiler_line(compiler):
    if compiler not in _versions:
        r = subprocess.run([compiler, '--version'], capture_output=True, text=True)
        _versions[compiler] = (r.stdout.splitlines() or [''])[0]
    return _versions[compiler]


def key_of(compiler, units, link, inputs):
    """The build's key: the compiler, the units and link flags, and each input's path and contents (None when an
    input is gone, which never matches a built key)."""
    h = hashlib.sha256()
    h.update(json.dumps([FORMAT, compiler, _compiler_line(compiler), [[str(s), list(f)] for s, f in units],
                         list(link)]).encode())
    for p in sorted(inputs):
        h.update(p.encode() + b'\0')
        try:
            h.update(hashlib.sha256(Path(p).read_bytes()).digest())
        except OSError:
            return None
    return h.hexdigest()


def _deps(text):
    """The files a make-style dependency file lists (the compiler's -MD output), its target left out."""
    words, word, i = [], '', 0
    text = text.replace('\\\r\n', ' ').replace('\\\n', ' ')
    while i < len(text):
        ch = text[i]
        if ch == '\\' and i + 1 < len(text) and text[i + 1] in ' #':
            word += text[i + 1]
            i += 2
            continue
        if ch == '$' and text[i + 1:i + 2] == '$':
            word += '$'
            i += 2
            continue
        if ch.isspace():
            if word:
                words.append(word)
            word = ''
        else:
            word += ch
        i += 1
    if word:
        words.append(word)
    out, seen_target = [], False
    for w in words:
        if not seen_target:
            if w.endswith(':'):
                seen_target = True
            continue
        out.append(w)
    return out


def _changed_since(inputs, start):
    """Whether an input was modified at or after `start` (or is gone): the build may have read it before the change,
    so its key, hashed after the build, cannot vouch for the program."""
    for p in inputs:
        try:
            if os.stat(p).st_mtime_ns >= start:
                return True
        except OSError:
            return True
    return False


def _manifest(path):
    try:
        m = json.loads(Path(path).read_text())
    except (OSError, ValueError):
        return None
    return m if isinstance(m, dict) and m.get('format') == FORMAT else None


def cached(out, name, compiler, units, link):
    """out/name when the manifest beside it holds the key its files give now, else None."""
    exe, m = Path(out) / name, _manifest(Path(out) / (name + '.manifest'))
    if m is None or not exe.is_file():
        return None
    return exe if key_of(compiler, units, link, m['inputs']) == m['key'] else None


def cached_build(out, name, compiler, units, link, jobs=None):
    """(the program out/name, whether this call built it). units: [(source path, [flags])], each compiled with -c;
    link: the flags the link takes after the objects (the program's own -o is added). A failed compile or link raises
    RuntimeError with the compiler's message; nothing is put in place then."""
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    exe = out / name
    with _Lock(out / (name + '.lock')):
        if cached(out, name, compiler, units, link):
            return exe, False
        start = time.time_ns() - SETTLE_NS
        work = Path(tempfile.mkdtemp(prefix=name + '-', dir=str(out)))
        try:
            def one(k):
                src, flags = units[k]
                obj, dep = work / ('%d.o' % k), work / ('%d.d' % k)
                r = subprocess.run([compiler, *flags, '-MD', '-MF', str(dep), '-c', str(src), '-o', str(obj)],
                                   capture_output=True, text=True)
                if r.returncode:
                    raise RuntimeError('%s did not build:\n%s' % (src, r.stderr[-2000:]))
                return str(obj), _deps(dep.read_text())
            with ThreadPoolExecutor(jobs or min(8, os.cpu_count() or 1)) as pool:
                done = list(pool.map(one, range(len(units))))
            built = work / name
            r = subprocess.run([compiler, *[o for o, _ in done], *link, '-o', str(built)], capture_output=True,
                               text=True)
            if r.returncode:
                raise RuntimeError('%s did not link:\n%s' % (name, r.stderr[-2000:]))
            inputs = sorted({str(Path(p).resolve()) for _, deps in done for p in deps} |
                            {str(Path(s).resolve()) for s, _ in units})
            key = key_of(compiler, units, link, inputs)
            manifest = work / (name + '.manifest')
            manifest.write_text(json.dumps({'format': FORMAT, 'key': key, 'inputs': inputs}, indent=0))
            os.replace(built, exe)
            if _changed_since(inputs, start):
                # an input changed while it built: the program may hold its old contents, so no manifest vouches for
                # it, and the next call builds again
                (out / (name + '.manifest')).unlink(missing_ok=True)
            else:
                os.replace(manifest, out / (name + '.manifest'))
        finally:
            shutil.rmtree(work, ignore_errors=True)
        return exe, True
