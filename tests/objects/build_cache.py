"""A test program built once per change of what it is built from, not once per test process.

cached_build(out, name, units, link) compiles each unit (a source and its flags) to an object and links them into
out/name. Beside it, out/name.manifest records the key it was built under and the files it was built from: every
source, and every header the compiler listed as it compiled (-MD), so a header no one lists by hand is still covered.
The key is a hash of the compiler (its path and its --version line), every unit's source and flags, the link flags,
and each of those files' path and contents, with where its includes could be found (_Files). A later call recomputes the
key over the files the manifest names: the same key reuses the program; any difference (a header edited, a flag changed,
a file gone, a header that now comes before another) builds it again.

A build runs in a private folder under `out` and is renamed into place, the program first, then its manifest, so no
caller runs a half-written program or reads a manifest for another one. A lock file (out/name.lock) is held from the
check to the rename, so test processes that start together build a key once: the first builds, the others wait and
find it built.

A build compiles only what changed: each object is kept in a store that all checkouts share (_Store, docs/testing.md), and
over all builds on the machine at most COMPILERS compilers run at once (_slot).

The programs live in the build folder: never committed, and deleting it only costs one build. The tests' own
fingerprints are not changed by it: a test whose sources change still reruns, and its run builds again.

The key is hashed after the build, when the compiler has listed the headers. A file edited while the build ran would
then be recorded with its new contents against a program built from the old: so when any input was modified after
the build started (or in the two seconds before), the program is put in place with no manifest, and the next call
builds again.
"""
import hashlib
import json
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

if sys.platform == 'win32':
    import msvcrt
else:
    import fcntl

FORMAT = 2   # the manifest's layout: a manifest of another layout is a miss
ROOT = str(Path(__file__).resolve().parents[2])   # the checkout: a path in it is the same file for the store in every checkout
COMPILERS = 12   # at once on the machine; ALBW_COMPILERS changes it
STORE_GB = 10    # the store's limit, the oldest use out first; ALBW_TEST_OBJECTS_GB changes it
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


def key_of(compiler, units, link, inputs, dirs, files=None):
    """The build's key: the compiler, the units and link flags, and each input's path, contents and where its includes could
    be found (None when an input is gone, which never matches a built key). dirs: every folder a unit's includes are looked for in."""
    files = files or _Files()
    h = hashlib.sha256()
    h.update(json.dumps([FORMAT, compiler, _compiler_line(compiler), [[str(s), list(f)] for s, f in units],
                         list(link), dirs]).encode())
    for p in sorted(inputs):
        d = files.digest(p, dirs)
        if d is None:
            return None
        h.update(p.encode() + b'\0' + d)
    return h.hexdigest()


class _Files:
    """What a compiler can have learned from the files it read, as they are now: their contents, and for each name one of them may
    include or ask for (__has_include), in which of the folders it is looked for there is such a file. So a header that newly comes
    before another, or appears where one was missed, changes the digest of every file that names it. One object serves one build."""
    INCLUDE = re.compile(rb'^[ \t]*(?:#|%:)[ \t]*(?:include|include_next|import|embed)\b([^\n]*)', re.M)
    ASKED = re.compile(rb'__has_(?:include|include_next|embed)[ \t]*\(([^\n]*)')
    DEFINED = re.compile(rb'^[ \t]*#[ \t]*define[ \t]+__has_[^\n]*', re.M)   # libc's own stand-in where the compiler has none
    NAME = re.compile(rb'[ \t]*(?:"([^"\n]+)"|<([^>\n]+)>)')
    # what a listed file does not show: a name made by a macro, a comment before the word, a file an assembler reads, the time
    ODD = re.compile(rb'^[ \t]*(?:#|%:)[ \t]*/\*|\.incbin|\b__(?:DATE|TIME|TIMESTAMP)__', re.M)
    OWN_PATH = re.compile(rb'\b(?:__FILE__|__BASE_FILE__|__builtin_FILE|source_location)\b')

    def __init__(self):
        self.read, self.there, self.digests, self.folders = {}, {}, {}, {}

    def of(self, p):
        """(the contents' hash, the names it may include, whether it does what a listing cannot show, whether it asks for its own
        path), or None when it is gone."""
        if p not in self.read:
            try:
                data = Path(p).read_bytes()
            except OSError:
                self.read[p] = None
                return None
            text = self.DEFINED.sub(b'', data.replace(b'\\\r\n', b'').replace(b'\\\n', b''))
            names, odd = set(), bool(self.ODD.search(text))
            for rest in self.INCLUDE.findall(text) + self.ASKED.findall(text):
                m = self.NAME.match(rest)
                if m:
                    names.add(os.fsdecode(m[1] or m[2]))
                else:
                    odd = True
            self.read[p] = hashlib.sha256(data).digest(), sorted(names), odd, bool(self.OWN_PATH.search(text))
        return self.read[p]

    def places(self, p, dirs):
        """Every path the names in p are looked for at. dirs: folders, a framework folder with a / at its end."""
        for name in self.of(p)[1]:
            yield os.path.join(os.path.dirname(p), name)
            for d in dirs:
                if not d.endswith('/'):
                    yield os.path.join(d, name)
                elif '/' in name:
                    yield d + name.replace('/', '.framework/Headers/', 1)

    def _is_there(self, p):
        if p not in self.there:
            self.there[p] = b'1' if os.path.isfile(p) else b'0'
        return self.there[p]

    def digest(self, p, dirs):
        key = p, tuple(dirs)
        if key not in self.digests:
            f = self.of(p)
            self.digests[key] = f and hashlib.sha256(f[0] + b''.join(map(self._is_there, self.places(p, dirs)))).digest()
        return self.digests[key]


    def looked_changed(self, paths, dirs, since):
        """Whether something was made, removed or renamed since then in a folder where an include of these files is looked for: a header
        may have come after the compiler looked."""
        seen = set()
        for p in paths:
            key = p, tuple(dirs)
            if key not in self.folders:
                self.folders[key] = {os.path.dirname(x) for x in self.places(p, dirs)}
            for d in self.folders[key]:
                while d not in seen:
                    seen.add(d)
                    try:
                        if os.stat(d).st_mtime_ns >= since - 50_000_000:
                            return True
                        break
                    except OSError:
                        d = os.path.dirname(d)
        return False


_searched = {}


def _search_dirs(compiler, src, flags):
    """The folders a unit's includes are looked for in, in order: those its flags give, there or not, then the compiler's own (what it
    says with -v), a framework folder with a / at its end."""
    given, i = [], 0
    while i < len(flags):
        for f in ('-iquote', '-isystem', '-idirafter', '-I', '-F'):
            if flags[i].startswith(f):
                i += flags[i] == f
                given.append((flags[i][len(f):] if flags[i].startswith(f) else flags[i]).rstrip('/') + ('/' if f == '-F' else ''))
                break
        i += 1
    lang = [] if '-x' in flags else ['-x', 'c' if str(src).endswith('.c') else 'c++']
    asked = (compiler, *lang, *[f for f in flags if not (f.startswith('-D') and len(f) > 2)])
    if asked not in _searched:
        r = subprocess.run([*asked, '-E', '-v', os.devnull], capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
        said = r.stderr.partition('search starts here:')[2].partition('End of search list')[0].splitlines()
        own = [d.strip() for d in said if d.startswith(' ')]
        _searched[asked] = [d[:-len(' (framework directory)')].rstrip('/') + '/' if d.endswith(' (framework directory)') else d.rstrip('/')
                            for d in own] if r.returncode == 0 and own else None
    own = _searched[asked]
    return None if own is None else given + [d for d in own if d not in given]


class _Store:
    """Compiled objects, kept by everything that decides them, for every build and checkout on the machine.

    A unit's folder is named by the compiler (its whole --version text, its file), the variables that change what it does, the unit's
    flags, its path and its contents. In it is a list for each set of headers a compile of it has read, and an object for each state
    of such a set (_Files.digest of each file). The checkout's own folder is written <root> in all of these. An object that holds that folder's path, or
    whose files ask for their own (__FILE__), is named by the checkout too. What cannot be judged from the listed files is compiled
    each time (_Files.ODD, a flag not known here). Every file is written beside and renamed, and holds its own checksum, which is
    checked as it is read. Whatever goes wrong here costs a compile, never a build."""
    ENV = ('CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH', 'SDKROOT', 'MACOSX_DEPLOYMENT_TARGET', 'CCC_OVERRIDE_OPTIONS', 'COMPILER_PATH',
           'DEVELOPER_DIR', 'TOOLCHAINS', 'GCC_EXEC_PREFIX', 'CCC_ADD_ARGS', 'CL', '_CL_')
    WITH_VALUE = ('-include', '-iquote', '-isystem', '-idirafter', '-I', '-F', '-D', '-U', '-x', '-arch', '-target')
    KNOWN = re.compile(r'-(?:std=[\w+]+|O\w*|W[\w=+-]*|w|pedantic|pthread|stdlib=[\w+]+|m[\w=.+-]+|-target=[\w.-]+|'
                       r'f(?!plugin|profile|coverage|test-coverage|modules|save|time|debug|crash|dep|cs-)[\w=,+-]*|'
                       r'[DU].*|(?:I|F|isystem|iquote|idirafter)/.*)$', re.S)
    SAYS_ONLY = re.compile(r'-(?:ferror-limit|fmax-errors)=\d+$')   # how much a compile that fails says

    def __init__(self, folder, compiler, start, files):
        self.folder, self.compiler, self.start, self.files = Path(folder), compiler, start, files
        self.took, self.made = 0, 0
        said = subprocess.run([compiler, '--version'], capture_output=True, text=True).stdout
        self.about = [1, sys.platform, said, {k: os.environ[k] for k in self.ENV if k in os.environ}]
        installed = re.search(r'^InstalledDir: (.*)$', said, re.M)
        for p in [shutil.which(compiler)] + [os.path.join(installed[1], n) for n in ('clang', 'clang++') if installed]:
            if p and os.path.isfile(p):
                st = os.stat(p)
                self.about.append([p, st.st_size, st.st_mtime_ns])

    @staticmethod
    def _short(p):
        return '<root>' + p[len(ROOT):] if p == ROOT or p.startswith(ROOT + os.sep) else p

    @staticmethod
    def _long(p):
        return ROOT + p[len('<root>'):] if p.startswith('<root>') else p

    def unit(self, src, flags):
        """(its folder in the store, the folders its includes are looked for in), or None when it must be compiled."""
        out, i, src = [], 0, str(src)
        while i < len(flags):
            f, i = flags[i], i + 1
            value = None
            if f in self.WITH_VALUE:
                if i == len(flags):
                    return None
                value, i = flags[i], i + 1
            elif not self.KNOWN.match(f):
                return None
            path = f in ('-include', '-iquote', '-isystem', '-idirafter', '-I', '-F')
            if path and not os.path.isabs(value):
                return None
            if self.SAYS_ONLY.match(f):
                continue
            m = re.match(r'(-(?:isystem|iquote|idirafter|I|F))(/.*)$', f, re.S)
            out += [m[1] + self._short(m[2])] if m else [f] if value is None else [f, self._short(value) if path else value]
        source = self.files.of(src)
        dirs = _search_dirs(self.compiler, src, flags)
        if not os.path.isabs(src) or source is None or dirs is None or any(not os.path.isabs(d) for d in dirs):
            return None
        name = hashlib.sha256(json.dumps([self.about, out, self._short(src), source[0].hex(), [self._short(d) for d in dirs]]).encode()).hexdigest()
        return self.folder / name[:2] / name, dirs

    def _object(self, unit, listed):
        """The name of the object for a list's files as they are now, or None."""
        h = hashlib.sha256(unit[0].name.encode())
        if listed['rooted']:
            h.update(ROOT.encode())
        for short in listed['files']:
            p = self._long(short)
            d = self.files.digest(p, unit[1])
            if d is None or self.files.of(p)[2]:
                return None
            h.update(short.encode() + b'\0' + d)
        return unit[0] / (h.hexdigest() + '.o')

    @staticmethod
    def _load(path):
        """A file's contents, or None when it is not there or not whole."""
        try:
            data = path.read_bytes()
        except OSError:
            return None
        head = hashlib.sha256(path.name.encode() + data[64:]).hexdigest().encode()
        if data[:64] != head:
            path.unlink(missing_ok=True)
            return None
        os.utime(path)   # used now
        return data[64:]

    @staticmethod
    def _keep(path, data):
        path.parent.mkdir(parents=True, exist_ok=True)
        f, tmp = tempfile.mkstemp(dir=str(path.parent), suffix='.tmp')
        try:
            with os.fdopen(f, 'wb') as f:
                f.write(hashlib.sha256(path.name.encode() + data).hexdigest().encode() + data)
            os.replace(tmp, path)
        except BaseException:
            os.unlink(tmp)
            raise

    def take(self, unit, obj):
        """The files the unit is made from, its object written to `obj`, or None when the store has none for them as they are."""
        try:
            for at in unit[0].glob('*.list'):
                text = self._load(at)
                name = text and self._object(unit, json.loads(text))
                data = name and self._load(name)
                if data:
                    obj.write_bytes(data)
                    self.took += 1
                    return [self._long(f) for f in json.loads(text)['files']]
        except OSError:
            pass
        return None

    def put(self, unit, src, deps, obj):
        """Keeps what was just compiled, unless a file it read, or a folder it looked in, changed since the build began."""
        try:
            files = list(dict.fromkeys([str(src), *deps]))
            if any(not os.path.isabs(p) or self.files.of(p) is None for p in files) or _changed_since(files, self.start, self.start + SETTLE_NS):
                return
            data = obj.read_bytes()
            rooted = ROOT.encode() in data or any(self.files.of(p)[3] for p in files if p.startswith(ROOT + os.sep))
            listed = {'rooted': rooted, 'files': [self._short(p) for p in files]}
            name = self._object(unit, listed)
            if name is None or self.files.looked_changed(files, unit[1], self.start + SETTLE_NS):
                return
            text = json.dumps(listed).encode()
            self._keep(name, data)
            self._keep(unit[0] / (hashlib.sha256(text).hexdigest() + '.list'), text)
            self.made += 1
        except OSError:
            pass

    def trim(self):
        """The oldest used out when the store is over its limit, down to nine tenths of it; one build at a time does this."""
        limit = float(os.environ.get('ALBW_TEST_OBJECTS_GB') or STORE_GB) * 1e9
        lock = _try_slot(self.folder / 'trim.lock')
        if not lock:
            return
        with lock:
            kept = []
            for top, _, names in os.walk(self.folder):
                for n in names:
                    try:
                        st = os.stat(os.path.join(top, n))
                        kept.append((st.st_mtime_ns, st.st_size, os.path.join(top, n)))
                    except OSError:
                        pass
            size = sum(n for _, n, _ in kept)
            if size <= limit:
                return
            for _, n, p in sorted(kept):
                if size <= limit * 0.9:
                    break
                if not p.endswith('trim.lock'):
                    Path(p).unlink(missing_ok=True)
                    size -= n
                    try:
                        os.rmdir(os.path.dirname(p))   # when that was the last
                    except OSError:
                        pass


def _store_folder(out):
    """Where the objects are kept: ALBW_TEST_OBJECTS ('off': nowhere), else beside the ledger that the checkouts share, else in the
    build folder."""
    at, ledger = os.environ.get('ALBW_TEST_OBJECTS'), os.environ.get('ALBW_TEST_LEDGER')
    return None if at == 'off' else Path(at) if at else Path(ledger + '.objects') if ledger else Path(out) / 'objects'


def _try_slot(path):
    f = open(path, 'ab')
    if sys.platform != 'win32':
        try:
            fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            f.close()
            return None
    return f


class _Asking:
    """One thread of a build asks for a place at a time: many asking is work of its own. In a class, as the start-up tests copy this
    module's globals with the test side's state (startup_run.py, _Snapshot), and a lock has no copy."""
    lock = threading.Lock()


def _slot():
    """One of the machine's places for a compiler, waited for: an open file whose lock ends with the last process that has it, so the
    compiler is given it too. Windows has no limit."""
    folder = Path(os.environ.get('ALBW_COMPILER_SLOTS') or ('/tmp/albw-compilers-%d' % os.getuid() if sys.platform != 'win32' else tempfile.gettempdir()))
    folder.mkdir(parents=True, exist_ok=True)
    places = list(range(max(1, int(os.environ.get('ALBW_COMPILERS') or COMPILERS))))
    with _Asking.lock:
        while True:
            random.shuffle(places)
            for i in places:
                f = _try_slot(folder / ('%02d' % i))
                if f:
                    return f
            time.sleep(random.uniform(0.02, 0.1))


def _compiler_run(cmd, before=None):
    """A compiler's run in one of the machine's places. before: tried once there is one; what it gives is given back instead."""
    with _slot() as slot:
        got = before and before()
        kw = {'pass_fds': (slot.fileno(),)} if sys.platform != 'win32' else {}
        return got or subprocess.run(cmd, capture_output=True, text=True, **kw)


def _tell_guard(files):
    """tests/differential/run_tests.py sees the files a compiler's command reads, and fails a test that does not count one; for an
    object from the store there is no command, so it is told."""
    run = getattr(subprocess.run, '__globals__', {})
    guard = run.get('_guard')
    if isinstance(guard, dict) and guard.get('allowed') is not None:
        for f in files:
            rel = run['_repo_rel'](f)
            if rel and rel not in guard['allowed'] and not run['_in_harness'](rel):
                guard['stray'].add(rel)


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


def _changed_since(inputs, start, touched=None):
    """Whether an input was modified at or after `start` (or is gone): the build may have read it before the change,
    so its key, hashed after the build, cannot vouch for the program. touched: with this, also whether anything about it
    changed since then, its time set back say (50 ms are a coarse clock's)."""
    for p in inputs:
        try:
            st = os.stat(p)
            if st.st_mtime_ns >= start or touched and st.st_ctime_ns >= touched - 50_000_000 and sys.platform != 'win32':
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
    return exe if key_of(compiler, units, link, m['inputs'], m['dirs']) == m['key'] else None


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
        start, files = time.time_ns() - SETTLE_NS, _Files()
        folder = _store_folder(out)
        store = folder and _Store(folder, compiler, start, files)
        dirs = list(dict.fromkeys(d for s, f in units for d in _search_dirs(compiler, s, f) or ()))
        work = Path(tempfile.mkdtemp(prefix=name + '-', dir=str(out)))
        try:
            def one(k):
                src, flags = units[k]
                obj, dep = work / ('%d.o' % k), work / ('%d.d' % k)
                unit = store and store.unit(src, flags)
                take = (lambda: store.take(unit, obj)) if unit else None
                # looked for once more when there is a place to compile it: another build may have just made it
                got = take and take() or _compiler_run([compiler, *flags, '-MD', '-MF', str(dep), '-c', str(src), '-o', str(obj)], take)
                if isinstance(got, list):
                    _tell_guard(got)
                    return str(obj), got
                if got.returncode:
                    raise RuntimeError('%s did not build:\n%s' % (src, got.stderr[-2000:]))
                deps = _deps(dep.read_text())
                if unit:
                    store.put(unit, src, deps, obj)
                return str(obj), deps
            with ThreadPoolExecutor(jobs or min(8, os.cpu_count() or 1)) as pool:
                done = list(pool.map(one, range(len(units))))
            built = work / name
            r = _compiler_run([compiler, *[o for o, _ in done], *link, '-o', str(built)])
            if r.returncode:
                raise RuntimeError('%s did not link:\n%s' % (name, r.stderr[-2000:]))
            inputs = sorted({str(Path(p).resolve()) for p in {str(p) for _, deps in done for p in deps} | {str(s) for s, _ in units}})
            key = key_of(compiler, units, link, inputs, dirs, files)
            manifest = work / (name + '.manifest')
            manifest.write_text(json.dumps({'format': FORMAT, 'key': key, 'inputs': inputs, 'dirs': dirs}, indent=0))
            os.replace(built, exe)
            if key is None or _changed_since(inputs, start, start + SETTLE_NS) or files.looked_changed(inputs, dirs, start + SETTLE_NS):
                # an input changed while it built: the program may hold its old contents, so no manifest vouches for
                # it, and the next call builds again
                (out / (name + '.manifest')).unlink(missing_ok=True)
            else:
                os.replace(manifest, out / (name + '.manifest'))
            if store and store.made:
                store.trim()
        finally:
            shutil.rmtree(work, ignore_errors=True)
        return exe, True
