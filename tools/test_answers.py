"""The answers rule of tools/test_ledger.py (docs/testing.md, "Tests that count by our program's answers").

Most of the test time goes to tests that ask one of two shared programs of ours (startup_cli, leaf_cli), each built from
nearly all of src/game. Such a test compares two sides:

- the original's: the Python that runs code.bin in the emulator, and compares;
- ours: what our program answers (exit code, output, errors, any file it leaves) on the test's own inputs.

With both sides as they were when it passed, the comparison cannot come out otherwise. So its fingerprint is a hash of the
Python that can run for it and of our program's answers, not of the C++ those were built from. The inputs are recorded by
calling the test's function with the runner (startup_run.run, leaf_run.run) replaced by a recorder. A test this cannot be
done for keeps the rule every other test has: any change to a file it lists or includes counts.

Run by the tests' Python: `record` writes the inputs, `build` builds a program, `checked` is the test runner with each
recorded test's fingerprint checked against what it really does. That runner also notes which functions each test ran: from
then on only those count of the original's side, with the values they read (Follow, and Helpers.followed in test_helpers.py). And it notes which of
the original's code ran (Passed): a stop or a helper's hook at an address the run never came to counts for nothing.
"""
import ast
import collections
import concurrent.futures
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

try:
    import fcntl   # Windows has none: two runs writing one cache file at once may then lose answers, and ask again
except ImportError:
    fcntl = None

import cxx_standard
from filled_memory import FILLED
import source_closure
from test_helpers import BY, C_FILES, OBJECTS, RUNNERS, START, Helpers, came_to, in_harness, loud_helpers, pack_ranges, sha, unpack_ranges, without_docs  # noqa: F401 (test_ledger.py asks for two here)

BUILDERS = ('tests/objects/build_cache.py', 'tests/differential/native.py')   # with the runner's own file: every flag
# Tests that ask through the runners and still count by their files: recording each would find that out by itself (or could
# not tell), but only after some time.
OWN_PROGRAM = 'it starts a program or a library of ours itself'
OWN_WAY = 'it asks our program in a way of its own'
OWN_RUNNER = 'it changes the runner it asks through, so it may ask another program'
TODAYS_RULE = {
    'cpu_effects_constructors': OWN_RUNNER, 'cpu_effects_delay_parameters': OWN_RUNNER,
    'cpu_effects_reverb_parameters': OWN_RUNNER, 'cpu_effects_reverb_update': OWN_RUNNER, 'gr_shader_full': OWN_PROGRAM, 'gr_shader_setup': OWN_PROGRAM,
    'hand_hermite_segment_68c7e0': OWN_PROGRAM, 'hand_normalize_vector_into_68a458': OWN_PROGRAM,
    'hand_sample_curve_689f5c': OWN_PROGRAM, 'mem_copy_faults': OWN_PROGRAM, 'primitive_util': OWN_PROGRAM,
    'sound_ranges': OWN_PROGRAM, 'startup_first_frames': 'its inputs come from a long run of the original',
    'startup_hang': OWN_PROGRAM, 'projection_math': OWN_RUNNER, 'shadow_bounty_vs_original': OWN_RUNNER,
    'shadow_item_value_vs_original': OWN_RUNNER, 'viewport_math': OWN_RUNNER,
    'startup_text_search': 'its inputs depend on the tests that ran before it in its process',
}
FORMAT = 'answers 1'
KEPT_PROGRAMS = 60         # the answers of this many programs are kept, the last used
KEPT_LISTS = 3000          # and this many lists of what a test ran
ASK_SECS = 600             # startup_run.OURS_SECS: a case that takes longer fails its test
ASK_AGAIN = 4              # how often an answer that changed is asked for again, to see whether it is steady
RECORD_INSTRUCTIONS = 60_000_000   # of the original, for one test's inputs: past it the test is not recorded
# Variables that say where things are, or how a run is made: what they lead to counts by itself (code.bin, the dump), or
# no answer can depend on it. Any other ALBW_ or LEAF_ variable that is set counts.
PLACES = {'ALBW_CODE_BIN', 'ALBW_DUMP', 'ALBW_WRITE_DIR', 'ALBW_TEST', 'ALBW_TEST_BUILD', 'ALBW_TEST_LEDGER', 'ALBW_TEST_PYTHON',
          'ALBW_TEST_MACHINE_JOBS', 'ALBW_ANSWER_JOBS', 'ALBW_RECORDED', 'ALBW_NO_USER_FOLDERS', 'ALBW_REKIT_DIR',
          'ALBW_TEST_OBJECTS', 'ALBW_TEST_OBJECTS_GB', 'ALBW_COMPILERS', 'ALBW_COMPILER_SLOTS'}
# A file whose contents (a git blob) count as another's, which were there before: a builder that makes the same program of the same files,
# in another way. Who changes the file again shows that again and puts the new blob here; until then every test that uses it is due. Its own test
# counts by the file as it is (test_ledger.fingerprints).
SAME_WORK = {
    # objects kept between builds, and a limit on compilers: build_cache_objects compares the programs byte for byte
    'tests/objects/build_cache.py': ('64c68dfd4ee93d7a0b85cac648d4d0a50b28de58', '3913f53c2794c7b3b2d306f47cc4166538ef3ea0'),
}


def blob(data):
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()


_blobs = {}


def counted(root, rel, data):
    """The contents a file counts by: its own, or those SAME_WORK names, when the repository has them."""
    now, was = SAME_WORK.get(rel, ('', ''))
    if data is None or blob(data) != now:
        return data
    if was not in _blobs:
        r = subprocess.run(['git', '-C', str(root), 'cat-file', 'blob', was], capture_output=True)
        _blobs[was] = r.stdout if r.returncode == 0 and blob(r.stdout) == was else None
    return data if _blobs[was] is None else _blobs[was]


def functions_of(data):
    """The names of a file's functions, as a run's list has them."""
    out, todo = set(), [(n, '') for n in ast.parse(data).body]
    while todo:
        n, inside = todo.pop()
        if isinstance(n, (ast.FunctionDef, ast.ClassDef)):
            out.add(inside + n.name)
            todo += [(x, inside + n.name + '.') for x in n.body] if isinstance(n, ast.ClassDef) else []
    return out


def counted_env():
    return {k: v for k, v in sorted(os.environ.items()) if k.startswith(('ALBW_', 'LEAF_')) and k not in PLACES}


class Theirs:
    """The original's side of each test, hashed, from the files `read` gives."""

    def __init__(self, read, record, programs):
        self.read, self.record, self.programs = read, record, programs   # programs: kind -> the files it is built from
        self.helpers = Helpers(read, record['ops']) if read(START) is not None and record['ops'] else None
        self.whole, self.followers = {}, {}

    def _whole(self, f):
        if f not in self.whole:
            data = self.read(f)
            if data is None:
                self.whole[f] = '<missing>'
            elif f.endswith('.py') and b'__doc__' not in data:
                self.whole[f] = sha(ast.dump(without_docs(ast.parse(data))))
            else:
                self.whole[f] = sha(data)
        return self.whole[f]

    def of(self, files, rec):
        """files: every file the test lists or reaches (today's rule); rec: its record. The hash of what of it counts."""
        self.unused, self.kinds = [], []   # what the test must not use when it runs: helper functions, and any op but these
        ours = set().union(*[self.programs[k] for k in {k for k, _ in rec['inputs']}])
        out = []
        counted, apart = {f for f in files if f.endswith('.py')}, set()
        if self.helpers and START in counted:
            modules = {OBJECTS + m + '.py': m for m in self.helpers.ops}
            apart = set(modules) | {START}
            text, got, self.unused, self.kinds = self.helpers.of(sorted(f for f in counted if f not in apart), set(rec['words']))
            counted = {f for f in counted if modules.get(f) in got or f not in modules}
            out.append((START, sha(text)))
        # What the Python that counts reads as it is imported, or as the test runs. The C++ standard has its own part.
        opened = set(rec['opened']) | {o for f, o in self.record['at_import'] if (f in counted or not f) and f != 'tools/cxx_standard.py'}
        for f in sorted(set(files) | opened):
            if f not in apart and not (f.endswith(C_FILES) and f in ours and f not in opened):
                out.append((f, self._whole(f)))
        return sha(json.dumps(sorted(out)))

    def followed(self, files, rec, ran, by):
        """The same, of the functions one run of it ran (Helpers.followed), or None."""
        if not self.helpers:
            return None
        python = {f for f in files if f.endswith('.py')}
        hooks = 'passed' in ran   # a list from before runs noted what they passed: a constructor's hooks count
        if hooks not in self.followers:
            self.followers[hooks] = Helpers(self.read, self.record['ops'], follow=True, hooks=self.record['hooks'] if hooks else None)
        found = self.followers[hooks].followed(python, set(rec['words']), ran, self._whole, by)
        if not found:
            return None
        text, got = found
        ours = set().union(*[self.programs[k] for k in {k for k, _ in rec['inputs']}])
        counted = {f for f in python | set(ran['functions']) if f == START or f not in self.helpers.parts or Path(f).stem in got}
        opened = set(rec['opened']) | {o for f, o in self.record['at_import'] if (f in counted or not f) and f != 'tools/cxx_standard.py'}
        return sha(json.dumps([text] + [(f, self._whole(f)) for f in sorted(set(files) - python | opened)
                                        if not (f.endswith(C_FILES) and f in ours and f not in opened)]))


# --- the rule, as the ledger uses it ---

class Rule:
    """The answers rule on the checkout at `root`: which tests it holds for, their two sides and why one is due."""

    def __init__(self, root, tests, files_of, python, version, code, cache, say=print):
        """files_of(test, read): today's files; version: the compiler's line and the like; code: code.bin's SHA-1; cache: the folder the
        answers are kept in."""
        self.root, self.tests, self.files_of, self.python = root, tests, files_of, python
        self.version, self.code, self.cache, self.say = version, code, cache, say
        self.build = Path(os.environ.get('ALBW_TEST_BUILD') or root / 'build' / 'difftests') / 'shared'
        self.side = None        # for `followed`: this checkout's, with its files taken apart
        self.unsteady = {}      # test -> [the number of an input]
        self.answers, self.dirty = {}, set()
        candidates = [t for t in tests if set(tests[t]['sources']) & set(RUNNERS.values())]
        self.why = {t: 'no recorded inputs: ' + TODAYS_RULE[t] for t in candidates if t in TODAYS_RULE}
        self.record, self.folder = None, None
        self.recorded = {}
        self.loud = []          # [(op module, why it counts for every start-up test)], but those known to
        self.leaves_out = {}    # test -> [helper functions its fingerprint does not count, the ops it may give]
        if not candidates or not all((root / f).is_file() for f in BUILDERS):
            return
        self.folder = Path(tempfile.mkdtemp(prefix='inputs-', dir=self._made(root / 'build')))
        asked = [t for t in candidates if t not in TODAYS_RULE]
        r = self._tool('record', str(self.folder), input=json.dumps(asked))
        try:
            self.record = json.loads((self.folder / 'record.json').read_text())
        except (OSError, ValueError):
            self.why.update({t: 'no recorded inputs: recording did not end' for t in asked})
            say('test_ledger: the inputs were not recorded, so the start-up and leaf tests count by their files: '
                + (r.stderr or r.stdout).strip()[-600:])
            return
        for t in asked:
            rec = self.record['tests'].get(t) or {'why': 'recording did not reach it'}
            if rec.get('why'):
                self.why[t] = 'no recorded inputs: ' + rec['why']
            else:
                self.recorded[t] = rec
        self.reads = {}
        self.programs = {k: set(source_closure.closure(self._read, u)) for k, u in self.record['units'].items()}
        self.keys = {k: self._program_key(k) for k in self.programs}
        self.stops = sorted(self.record['stops'])
        self.theirs_now = self._sides(self._read)
        self.loud = loud_helpers(self._read, (), self.record['ops'], self.record['hooks']) if self.record['ops'] and self._read(START) else []

    @staticmethod
    def _made(d):
        d.mkdir(parents=True, exist_ok=True)
        return d

    def close(self):
        self._save()
        if self.folder:
            shutil.rmtree(self.folder, ignore_errors=True)

    def _read(self, rel):
        if rel not in self.reads:
            p = self.root / rel
            self.reads[rel] = counted(self.root, rel, p.read_bytes() if p.is_file() else None)
        return self.reads[rel]

    def _tool(self, what, *args, **kw):
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1', SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
                   ALBW_TEST_BUILD=str(self._made(self.folder / 'build' if args[-1:] == ('leaf',) else self.build)))
        env.pop('ALBW_TEST', None)
        return subprocess.run([sys.executable, str(self.root / 'tests/differential/run_capped.py'), '--mem-gb', '6', '--secs', '3600',
                               '--parent', str(os.getpid()), '--', self.python, str(Path(__file__).resolve()), what, str(self.root), *args],
                              capture_output=True, text=True, cwd=str(self.root), env=env, **kw)

    def _program_key(self, kind):
        """What a program's answers can depend on besides the input: every file it is built from, the flags (the files that
        hold them, whole), the compiler and the C++ standard, the processor, what new memory is filled with, the variables that count, code.bin and the dump."""
        files = sorted(self.programs[kind]) + [RUNNERS[kind]] + list(BUILDERS)
        try:
            std = cxx_standard.of_text(self._read('CMakeLists.txt'))
        except ValueError:
            std = 'none'
        parts = [FORMAT, kind, platform.system(), platform.machine(), os.environ.get('CXX', ''), self.version, str(std), counted_env(),
                 self.code, [self._dump(), FILLED] if kind == 'startup' else '', [(f, sha(self._read(f) or b'<missing>')) for f in files]]
        return sha(json.dumps(parts))[:24]

    def _dump(self):
        """The dump's SHA-1, worked out once for a file that has not been touched since."""
        if hasattr(self, 'dump'):
            return self.dump
        path = os.environ.get('ALBW_DUMP')
        if not path or not os.path.isfile(path):
            self.dump = 'none'
            return self.dump
        st, known = os.stat(path), self._made(self.cache) / 'dump.json'
        is_it = [os.path.abspath(path), st.st_size, st.st_mtime_ns, st.st_ino]
        try:
            was = json.loads(known.read_text())
        except (OSError, ValueError):
            was = None
        if not was or was[0] != is_it:
            h = hashlib.sha1()
            with open(path, 'rb') as f:
                for part in iter(lambda: f.read(1 << 24), b''):
                    h.update(part)
            was = [is_it, h.hexdigest()]
            known.write_text(json.dumps(was))
        self.dump = was[1]
        return self.dump

    def _sides(self, read):
        side = Theirs(read, self.record, self.programs)
        common = json.dumps([FORMAT, counted_env()])
        dump = lambda rec: self._dump() if any(k == 'startup' for k, _ in rec['inputs']) else ''
        self.every_op = sorted(side.helpers.every_kind) if side.helpers else []
        out = {}
        for t, rec in self.recorded.items():
            out[t] = sha(common + dump(rec) + side.of(self.files_of(t, read), rec))[:20]
            if read == self._read:
                self.leaves_out[t] = [side.unused, side.kinds]
        return out

    def theirs(self, read=None):
        """{test: the original's side}, of this checkout, or with the files as `read` gives them (a commit's)."""
        return self._sides(read) if read else self.theirs_now

    def followed(self, t, ran, by):
        """The original's side of a test, of what one run of it ran, or None when that cannot be told. by: the rule's number (test_helpers.BY)."""
        if not self.side:
            self.side = Theirs(self._read, self.record, self.programs)
        rec = self.recorded[t]
        text = self.side.followed(self.files_of(t, self._read), rec, ran, by)
        return text and sha(json.dumps([FORMAT, counted_env(), self._dump() if any(k == 'startup' for k, _ in rec['inputs']) else '', text]))[:20]

    def ran(self, t):
        """What the checked runner noted of a test's run, with what ran of its files as they were imported, or None."""
        try:
            ran = json.loads((self.folder / ('ran-%s.json' % t)).read_text())
        except (OSError, ValueError):
            return None
        for f in set(self.files_of(t, self._read)) & set(self.record['imported']):
            ran['functions'][f] = sorted(set(ran['functions'].get(f, ())) | set(self.record['imported'][f]))
        for f in set(SAME_WORK) & set(ran['functions']):   # by the contents it counts by
            ran['functions'][f] = sorted(set(ran['functions'][f]) & functions_of(self._read(f)))
        return ran

    def keep_ran(self, ran):
        """Keeps a list beside the answers, by its contents: its name."""
        text = json.dumps(ran, sort_keys=True)
        name = sha(text)[:20]
        f = self._made(self.cache / 'ran') / (name + '.json')
        if not f.is_file():
            new = f.with_suffix('.%d' % os.getpid())
            new.write_text(text)
            os.replace(new, f)
            for p in sorted(f.parent.glob('*.json'), key=lambda p: p.stat().st_mtime)[:-KEPT_LISTS]:
                p.unlink(missing_ok=True)
        return name

    def kept_ran(self, name):
        f = self.cache / 'ran' / (name + '.json')
        try:
            os.utime(f)
            return json.loads(f.read_text())
        except (OSError, ValueError):
            return None

    # --- our side ---
    def _file(self, kind):
        return self.cache / ('%s-%s.json' % (kind, self.keys[kind]))

    def _load(self, kind):
        if kind not in self.answers:
            try:
                self.answers[kind] = json.loads(self._file(kind).read_text())
                os.utime(self._file(kind))
            except (OSError, ValueError):
                self.answers[kind] = {}
        return self.answers[kind]

    def _save(self):
        for kind in self.dirty:
            f = self._file(kind)
            with open(self._made(self.cache) / 'lock', 'a') as lock:
                if fcntl:
                    fcntl.flock(lock, fcntl.LOCK_EX)
                try:
                    self.answers[kind] = dict(json.loads(f.read_text()), **self.answers[kind])
                except (OSError, ValueError):
                    pass
                new = f.with_suffix('.new')
                new.write_text(json.dumps(self.answers[kind]))
                os.replace(new, f)
                old = sorted(self.cache.glob('*-*.json'), key=lambda p: p.stat().st_mtime)
                for p in old[:-KEPT_PROGRAMS]:
                    p.unlink()
        self.dirty = set()

    def _exe(self, kind):
        """The program, built as the tests build it (startup_run.build_cli, leaf_run.build_cli)."""
        if kind not in self.__dict__.setdefault('exes', {}):
            self.say('test_ledger: building %s_cli to ask it what the tests ask' % kind)
            r = self._tool('build', kind)
            m = re.search(r'^built (.+)$', r.stdout, re.M)
            if r.returncode or not m:
                self.exes[kind] = None
                self.say('test_ledger: %s_cli did not build, so its tests are due:\n%s' % (kind, (r.stderr or r.stdout).strip()[-1500:]))
            else:
                self.exes[kind] = m.group(1)
                missed = [f for f in re.findall(r'^read (.+)$', r.stdout, re.M) if f not in self.programs[kind]]
                if missed:   # as the runner's guard: a file the key does not see
                    self.exes[kind] = None
                    self.say('test_ledger: %s_cli is built from files its tests do not list, so they are due: %s' % (kind, ', '.join(missed)))
        return self.exes[kind]

    def _ask(self, kind, name):
        exe = self._exe(kind)
        if not exe:
            return None
        with tempfile.TemporaryDirectory(prefix='ask-', dir=str(self.folder)) as d:
            env = {k: os.environ[k] for k in ('PATH', 'SYSTEMROOT', 'LANG', 'LC_ALL') if k in os.environ}
            env.update(counted_env(), HOME=d, TMPDIR=d, ALBW_WRITE_DIR=d, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')
            env.update({k: os.path.abspath(os.environ[k]) for k in ('ALBW_CODE_BIN', 'ALBW_DUMP') if os.environ.get(k)})
            if kind == 'startup':   # as the runner runs it
                env.update(FILLED)
            cmd = [exe] + ([env.get('ALBW_CODE_BIN') or str(self.root / 'code.bin')] if kind == 'leaf' else [])
            try:
                with open(self.folder / name, 'rb') as f:
                    r = subprocess.run(cmd, stdin=f, capture_output=True, cwd=d, env=env, timeout=ASK_SECS)
            except subprocess.TimeoutExpired:
                return ['no answer in %d s' % ASK_SECS, []]
            return answer(r.returncode, r.stdout, r.stderr, d)

    def ask(self, wanted):
        """Every answer these tests need, from the kept ones or our program: False for a test without all of them."""
        need = collections.OrderedDict()
        for t in wanted:
            for kind, name in self.recorded[t]['inputs']:
                if name not in self._load(kind):
                    need[(kind, name)] = 1
        if need:
            for kind in {k for k, _ in need}:
                self._exe(kind)
            jobs = int(os.environ.get('ALBW_ANSWER_JOBS') or 2)
            self.say('test_ledger: asking our program %d inputs, %d at once' % (len(need), jobs))
            with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
                for i, ((kind, name), got) in enumerate(zip(need, pool.map(lambda x: self._ask(*x), need)), 1):
                    if got:
                        self.answers[kind][name] = got
                        self.dirty.add(kind)
                    if i % 500 == 0:   # a stopped one keeps what it asked
                        self._save()
            self._save()
        return {t: all(n in self._load(k) for k, n in self.recorded[t]['inputs']) for t in wanted}

    def ours(self, t):
        """Our side of a test asked before: every input with its answer, and which of the original's stops it stopped at (the
        original stopped there too when the test passed)."""
        rows, stops = [], set()
        for kind, name in self.recorded[t]['inputs']:
            got = self._load(kind)[name]
            rows.append([kind, name, got[0]])
            stops |= set(got[1])
        return sha(json.dumps([rows, sorted(stops & set(self.stops))]))[:20]

    def check_steady(self, t, before, times=ASK_AGAIN):
        """Whether our program gives a test's inputs the same answers again: asked for one whose answers changed. An answer
        that is not steady is a fault in our program (memory nobody set, say). The most frequent is kept. before: the keys of the
        programs it passed with, whose answers may still be kept: then only what they answered otherwise is asked again."""
        bad, old = [], {}
        for kind, key in (before or {}).items():
            try:
                old[kind] = json.loads((self.cache / ('%s-%s.json' % (kind, key))).read_text())
            except (OSError, ValueError):
                pass
        for i, (kind, name) in enumerate(self.recorded[t]['inputs']):
            kept = self._load(kind)[name]
            if len(kept) > 2:
                bad.append(i)
                continue
            if old.get(kind, {}).get(name, [None])[0] == kept[0]:
                continue
            got = [kept] + [a for a in (self._ask(kind, name) for _ in range(times)) if a]
            if any(a[0] != kept[0] for a in got):
                often = collections.Counter(a[0] for a in got).most_common(1)[0][0]
                self.answers[kind][name] = next(a for a in got if a[0] == often)[:2] + ['unsteady']
                self.dirty.add(kind)
                bad.append(i)
        if bad:
            self.unsteady[t] = bad
        return not bad

    def known_unsteady(self, t):
        for i, (kind, name) in enumerate(self.recorded[t]['inputs']):
            if len(self._load(kind).get(name, ())) > 2:
                self.unsteady.setdefault(t, []).append(i)

    def expected(self, tests):
        """For the checked runner: each test's inputs and answers, as a file in the inputs' folder."""
        out = {t: [[k, n, (self._load(k).get(n) or [None])[0]] for k, n in self.recorded[t]['inputs']] for t in tests if t in self.recorded}
        (self.folder / 'expected.json').write_text(json.dumps({'asked': out, 'left_out': {t: self.leaves_out[t] for t in out}, 'ops': self.every_op}))
        return self.folder


def answer(code, out, err, folder=None):
    """[a hash of all a program answered, the addresses its errors name]. A file it left counts, by name and contents."""
    h = hashlib.sha256(b'%d\0%d\0' % (code, len(out)) + out + b'\0' + err)
    for p in sorted(Path(folder).rglob('*')) if folder else ():
        h.update(('\0%s\0' % p.relative_to(folder).as_posix()).encode() + (p.read_bytes() if p.is_file() else b'/'))
    return [h.hexdigest()[:20], sorted({int(x, 16) for x in re.findall(rb'0x([0-9A-Fa-f]{8})\b', err)})]


# --- run by the tests' Python ---

class NotRecorded(BaseException):
    """What a recorder's stand-ins raise: not an Exception, so few handlers take it; one raised counts even if it is taken."""
    raised = []

    def __init__(self, why):
        super().__init__(why)
        self.raised.append(why)


class _Nothing:
    """What the recorder's runner returns: a test that looks at it goes on from our program's answers."""

    def _no(self, *a, **k):
        raise NotRecorded('it uses what the runner returned')
    __getattr__ = __bool__ = __eq__ = __iter__ = __len__ = __getitem__ = __call__ = __str__ = __repr__ = __hash__ = _no
    __lt__ = __gt__ = __le__ = __ge__ = __ne__ = __contains__ = __int__ = __index__ = __add__ = __radd__ = __enter__ = _no


class _Checks:
    def check(self, ok, what):
        return ok

    def __getattr__(self, name):
        raise NotRecorded('it looks at the checks so far (%s)' % name)


class _Stand(_Nothing):
    """What `record` gives a constructor for the emulator's side: it notes the code hooks put on, and refuses to be looked at."""

    def __init__(self, at):
        self.__dict__['at'] = at

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        return {'hook_add': self._hook_add, 'append': lambda x: None}.get(name) or _Stand(self.at)

    def _hook_add(self, kind, call, data=None, begin=1, end=0):
        import arm_original
        if kind != arm_original.UC_HOOK_CODE or type(begin) is not int or type(end) is not int:
            raise NotRecorded('another kind of hook')
        self.at.append([begin, end])


def constructor_hooks(helpers):
    """{op module: [[begin, end]]}: where the constructors of the modules that do nothing else put their hooks. One whose
    addresses can't be told is not in it."""
    out = {}
    for m, classes in helpers.hooking().items():
        at = []
        try:
            for name in classes:
                make = getattr(sys.modules[m], name)
                make(*[_Stand(at) for _ in range(make.__init__.__code__.co_argcount - 1)])
        except (Exception, NotRecorded):
            continue
        out[m] = sorted(at)
    return out


def _paths(root):
    """The checkout's own modules, also when this file is another's (carry-answers --at): what a module reads counts for it."""
    here = Path(__file__).resolve().parent
    sys.path[:] = [p for p in sys.path if Path(p or '.').resolve() != here]
    for m in [n for n, x in sys.modules.items() if n != '__main__' and Path(getattr(x, '__file__', None) or '/').resolve().parent == here]:
        del sys.modules[m]
    sys.path[:0] = [str(root / d) for d in ('tests/differential', 'tests/objects', 'tests/leaf', 'tools')]


def _same_file(m, path):
    try:
        return os.path.samefile(getattr(m, '__file__', None) or '', path)
    except OSError:
        return False


def _runners(root):
    """Every loaded copy of the two runners (test modules load leaf_run by its path)."""
    seen = {}
    for m in list(sys.modules.values()):
        for v in [m] + [x for x in list(getattr(m, '__dict__', {}).values()) if type(x) is type(sys)]:
            for kind, rel in RUNNERS.items():
                if id(v) not in seen and str(getattr(v, '__file__', None)).endswith(rel.rsplit('/', 1)[-1]) and _same_file(v, root / rel):
                    seen[id(v)] = (kind, v)
    return list(seen.values())


def _generators():
    """Every random generator that tests share (a module's own, and random's), as (generator, its state now). Put back
    before each test, a test's inputs are the same whatever ran before it in its process."""
    import random
    seen = {id(random._inst): random._inst}
    for m in list(sys.modules.values()):
        seen.update((id(x), x) for x in list(getattr(m, '__dict__', {}).values()) if isinstance(x, random.Random))
    return [(x, x.getstate()) for x in seen.values() if not isinstance(x, random.SystemRandom)]


def _rewind(generators):
    for x, state in generators:
        x.setstate(state)


def _changed(m):
    """Whether a test module put a function of its own in this copy of a runner: its `build_cli`, say, for another program."""
    path = os.path.realpath(m.__file__)
    for n in ast.parse(Path(path).read_text()).body:
        if isinstance(n, ast.FunctionDef):
            code = getattr(getattr(m, n.name, None), '__code__', None)
            if code is None or os.path.realpath(code.co_filename) != path:
                return True
    return False


def record(root, folder, asked):
    _paths(root)
    now, at_import = {'test': None, 'inputs': [], 'opened': set(), 'left': 0, 'words': set()}, []
    top = str(root.resolve()) + os.sep

    def opened(event, args):   # a repo file a test reads by itself is part of what it computes from
        if event == 'open' and isinstance(args[0], str):
            p = os.path.realpath(args[0])
            if p.startswith(top):
                rel = p[len(top):].replace(os.sep, '/')
                if not rel.startswith(('build/', '.git')) and rel != 'code.bin' and not rel.endswith(('.py', '.pyc')):
                    if now['test']:
                        now['opened'].add(rel)
                    else:   # while the modules are imported: the file whose code opens it answers for it
                        f = sys._getframe(1)
                        while f and not (os.path.realpath(f.f_code.co_filename).startswith(top) and f.f_code.co_filename != __file__):
                            f = f.f_back
                        at_import.append((os.path.realpath(f.f_code.co_filename)[len(top):].replace(os.sep, '/') if f else '', rel))
        elif event == 'ctypes.dlopen' and isinstance(args[0], str) and now['test'] and str(native.build_dir()) in args[0] and 'albwblocks' not in args[0]:
            raise NotRecorded(OWN_PROGRAM)
    sys.addaudithook(opened)
    import arm_original
    import check
    import native
    called = {}   # the functions that run as the modules are imported: what they make is part of every test that lists them
    sys.setprofile(lambda frame, event, _: called.setdefault(id(frame.f_code), frame.f_code) if event == 'call' else None)
    for m in sorted(p.stem for p in (root / 'tests/differential').glob('test_*.py')):
        __import__(m)
    sys.setprofile(None)
    imported = collections.defaultdict(set)
    for code in called.values():
        f, name = os.path.realpath(code.co_filename), code.co_qualname.split('.<locals>')[0]
        if f.startswith(top) and code.co_flags & 1 and not name.endswith(('comp>', '<genexpr>')):   # 1: a function's, not a class's or a module's
            imported[f[len(top):].replace(os.sep, '/')].add(name)
    if hasattr(arm_original, '_count_block'):
        arm_original._count_block()   # built before anything is refused: the emulator's own limit
    ops, words, stops, units = {}, set(), [], {}
    runners = _runners(root)
    for kind, m in runners:
        if kind == 'startup':
            units[kind] = list(m.CLI_SOURCES + m.ROM_SOURCES)
            stops = sorted(set(m.NOT_PORTED))
            if hasattr(m, 'literals_line'):
                m.LITS[0] = m.literals_line(arm_original.code_bin_path().read_bytes())
        else:
            units[kind] = list(m.BUILT)
    for m in list(sys.modules.values()):
        if hasattr(m, 'OPS') and Path(getattr(m, '__file__', None) or '/').resolve().parent == (root / OBJECTS).resolve():
            ops[m.__name__] = sorted(m.OPS)
            words |= set(m.OPS)

    def refuse(*a, **k):
        raise NotRecorded(OWN_PROGRAM)

    def own_runner(*a, **k):
        raise NotRecorded(OWN_RUNNER)

    def keep(kind, text):
        data = text.encode()
        name = sha(data)[:32]
        if not (folder / name).is_file():
            (folder / name).write_bytes(data)
        now['inputs'].append([kind, name])

    def plain(x):
        if isinstance(x, dict):
            return all(plain(k) and plain(v) for k, v in x.items())
        if isinstance(x, (list, tuple, set, frozenset, range)):
            return all(map(plain, x))
        return x is None or isinstance(x, (str, bytes, int, float))

    def startup_run(m):
        def run(c, name, cases, waive=(), functions=None, dead=(), start=()):
            if not isinstance(cases, (list, tuple)) or not plain(cases) or not plain(start):
                raise NotRecorded('a case is not plain data')
            for case in cases:
                given = list(case[1])
                text = m.header(case[0]) + ''.join(o + '\n' for o in ([] if given and given[0].startswith('S') else ['main']) + given)
                for o in given + [o for b in ([start] if start and isinstance(start[0], str) else start) for o in b]:
                    now['words'] |= (words & set(o.split())) | set(o.split() if o.startswith('rzq ') else o.split()[:1])
                now['words'] |= {'main'}
                keep('startup', text)
            return _Nothing()
        return run

    def leaf_run(m):
        real = m.ours

        def run(c, spec, spec_name, extra_sources, cases, *a, **k):
            cases = list(cases)
            if not plain(cases):
                raise NotRecorded('a case is not plain data')

            class Sent(Exception):
                pass

            def send(cmd, input=None, **kw):
                if not isinstance(input, str):
                    raise NotRecorded(OWN_WAY)
                keep('leaf', input)
                raise Sent()
            was = m.build_cli
            m.build_cli, subprocess.run = (lambda extra: 'leaf_cli'), send
            try:
                real(extra_sources, spec_name, cases)
            except Sent:
                pass
            finally:
                m.build_cli, subprocess.run = was, refuse
            return _Nothing()
        return run
    for kind, m in runners:
        m.run = own_runner if _changed(m) else startup_run(m) if kind == 'startup' else leaf_run(m)
    if hasattr(arm_original, 'Emulator') and hasattr(arm_original, 'UcAArch32'):
        start = arm_original.UcAArch32.emu_start   # Emulator's own calls it, with the run's limit in _run.left

        def emu_start(self, *a, **k):
            limit = self._run.left
            given = self._run.left = min(limit, now['left'])
            try:
                return start(self, *a, **k)
            finally:
                now['left'] -= given - max(self._run.left, 0)
                if self._run.over and given < limit or now['left'] <= 0:
                    raise NotRecorded('its inputs take too many of the original\'s instructions')
        arm_original.UcAArch32.emu_start = emu_start
    subprocess.run = subprocess.Popen = refuse
    out, generators = {}, _generators()
    for t in asked:
        _rewind(generators)
        now.update(test=t, inputs=[], opened=set(), left=RECORD_INSTRUCTIONS, words=set())
        NotRecorded.raised.clear()
        why = None
        try:
            check.TESTS[t][0](_Checks())
        except NotRecorded:
            pass
        except (Exception, SystemExit) as e:
            why = 'recording it raised %s: %s' % (type(e).__name__, str(e)[:120])
        if NotRecorded.raised:
            why = NotRecorded.raised[0]
        if not why and not now['inputs']:
            why = 'it asks our program nothing through the runners'
        now['test'] = None
        shares = any(x.getstate() != state for x, state in generators)   # draws from a generator that others draw from too
        out[t] = {'why': why} if why else {'shares': shares, 'inputs': now['inputs'], 'opened': sorted(now['opened']), 'words': sorted(now['words'])}
    read = lambda f: (root / f).read_bytes() if (root / f).is_file() else None
    hooks = constructor_hooks(Helpers(read, ops, parts=False)) if ops and read(START) is not None else {}
    (folder / 'record.json').write_text(json.dumps({'ops': ops, 'hooks': hooks, 'stops': stops, 'units': units, 'at_import': sorted(set(at_import)),
                                                    'imported': {f: sorted(n) for f, n in sorted(imported.items()) if not in_harness(f)}, 'tests': out}))


def build(root, kind):
    """Builds a program as the tests do, and prints the repo files it was built from as the compiler lists them."""
    _paths(root)
    import run_tests
    read, real = set(), subprocess.run

    def run(cmd, *a, **k):
        if isinstance(cmd, list) and '-o' in cmd:
            read.update(run_tests._reads([str(x) for x in cmd]) or ())
        return real(cmd, *a, **k)
    if kind == 'startup':
        import startup_run as m
        path = m.build_cli()
        manifest = Path(str(path) + '.manifest')
        for _ in range(3):   # a file was changed as it was built, or just before (build_cache.py keeps no list then)
            if manifest.is_file():
                break
            time.sleep(3)
            m._exe.clear()
            path = m.build_cli()
        read.update(json.loads(manifest.read_text())['inputs'])
    else:
        import leaf_run as m
        subprocess.run = run
        path = m.build_cli(None)
    top = str(root.resolve()) + os.sep
    for p in sorted(os.path.realpath(p) for p in read):
        if p.startswith(top):
            print('read ' + p[len(top):].replace(os.sep, '/'))
    print('built %s' % path)


def checked(root):
    """tests/differential/run_tests.py, with two checks of a recorded test's fingerprint: a test that asks our program
    something else than was recorded fails, and so does one that runs a helper's function or op its fingerprint leaves out."""
    folder = Path(os.environ['ALBW_RECORDED'])
    given = json.loads((folder / 'expected.json').read_text())
    expected, left_out = given['asked'], given['left_out']
    _paths(root)
    passed = Passed()
    now = {'test': None, 'asked': [], 'ran': set(), 'ops': set()}
    watching, generators, before = [], [], []   # before: the tests run before this one in this process
    real = subprocess.run

    def run(cmd, *a, **k):
        r = real(cmd, *a, **k)
        exe = Path(str(cmd[0])).stem if isinstance(cmd, (list, tuple)) and cmd else ''
        if now['test'] and exe in ('startup_cli', 'leaf_cli') and isinstance(k.get('input'), str):
            code = lambda x: x.encode() if isinstance(x, str) else x or b''
            now['asked'].append((exe[:-4], k['input'].encode(), answer(r.returncode, code(r.stdout), code(r.stderr))[0]))
        return r
    subprocess.run = run
    import functools
    import check
    register = check.test

    def test(name, sources=()):
        def wrap(fn):
            @functools.wraps(fn)
            def watched(c):
                if not watching:   # every module is loaded by the first test
                    watching.append(Follow(root))
                    watch(root, left_out, given['ops'], now)
                    generators.extend(_generators())
                if name not in expected:
                    before.append(name)
                    return fn(c)
                _rewind(generators)
                now.update(test=name, asked=[], ran=set(), ops=set())
                try:
                    fn(c)
                finally:
                    now['test'] = None
                    before.append(name)
                if len(before) == 1:   # what a later test found done by an earlier one is not in its own list: it gets none
                    (folder / ('ran-%s.json' % name)).write_text(json.dumps(dict(watching[0].ran(), ops=sorted(now['ops']), passed=pack_ranges(passed.ranges()))))
                c.check(not now['ran'], 'it ran what its fingerprint leaves out (tools/test_helpers.py, Helpers): %s' % ', '.join(sorted(now['ran'])[:8]))
                if not c.failed:
                    compare(c, name, now['asked'], expected[name], folder)
            register(name, sources)(watched)
            return fn
        return wrap
    check.test = test
    import run_tests
    return run_tests.main([])


class Passed:
    """Notes which of the original's code runs in any emulator made from now on: a hook of its own on every block, in C. A
    block counts whole once it is entered, so also one that stops at a hook in it: that hook's address is among them."""

    def __init__(self):
        import ctypes
        import arm_original
        import native
        self.lib = ctypes.CDLL(str(native.build('albwpassed', [(str(Path(__file__).resolve().with_name('blocks_passed.c')), ['-x', 'c'])], ())))
        note = ctypes.cast(self.lib.albw_block_passed, ctypes.c_void_p)
        start = arm_original.Emulator.__init__

        def made(uc, *a, **k):
            start(uc, *a, **k)
            status = arm_original.uclib.uc_hook_add(uc._uch, ctypes.byref(ctypes.c_size_t()), arm_original.UC_HOOK_BLOCK, note, None,
                                                    ctypes.c_uint64(1), ctypes.c_uint64(0))
            if status:
                raise RuntimeError('the emulator took no hook that notes what runs (%d)' % status)
        arm_original.Emulator.__init__ = made

    def ranges(self):
        import ctypes
        n = self.lib.albw_ranges_passed(None, 0)
        out = (ctypes.c_uint32 * n)()
        self.lib.albw_ranges_passed(out, n)
        return list(out)


class Follow:
    """Notes which functions of the repo's Python run from now on, those the harness has left out (a change to it counts for every
    test). Each gets a first call that notes it and puts its own code back, so only a function's first call costs anything. A
    function made inside another counts as that one. Every function there is is found through the garbage collector, so one kept in
    a table, wrapped by a decorator or in a second copy of its module is seen too."""

    def __init__(self, root):
        import gc
        self.top, self.noted = str(root.resolve()) + os.sep, set()
        self.paths = {}
        self.modules = set(self._modules())
        for fn in gc.get_objects():
            if type(fn) is type(_paths):
                rel = self._rel(fn.__code__.co_filename)
                if rel and not in_harness(rel) and rel not in ('tools/test_answers.py', 'tools/test_helpers.py'):
                    self._arm(fn, (rel, fn.__code__.co_qualname.split('.<locals>')[0]))

    def _rel(self, path):
        if path not in self.paths:
            real = os.path.realpath(path)
            rel = real[len(self.top):].replace(os.sep, '/')
            self.paths[path] = rel if real.startswith(self.top) and real.endswith('.py') and not rel.startswith('build/') else None
        return self.paths[path]

    def _modules(self):
        return {self._rel(f) for f in [getattr(m, '__file__', None) for m in list(sys.modules.values())] if f} - {None}

    def _arm(self, fn, name):
        code = fn.__code__

        def first(*a, **k):
            self.noted.add(name)
            fn.__code__ = code
            return fn(*a, **k)
        call = (lambda *a, **k: 'first'.call(*a, **k)).__code__   # an object with it takes the text's place: the code runs with the function's own globals
        holder = type('First', (), {'call': staticmethod(first)})()
        fn.__code__ = call.replace(co_consts=tuple(holder if x == 'first' else x for x in call.co_consts), co_freevars=code.co_freevars,
                                   co_filename=code.co_filename, co_name=code.co_name, co_qualname=code.co_qualname, co_firstlineno=code.co_firstlineno)

    def ran(self):
        """{'functions': {file: [name]}}; a module first imported as the test ran counts whole (no part has the name '')."""
        out = {f: [''] for f in sorted(self._modules() - self.modules) if not in_harness(f)}
        for f, name in sorted(self.noted):
            out.setdefault(f, []).append(name)
        return {'functions': out}


def watch(root, left_out, every, now):
    """Notes in now['ran'] each function or op that runs for a test whose fingerprint leaves it out."""
    import functools
    every = set(every)
    of_test = {t: ({tuple(x) for x in unused}, set(kinds)) for t, (unused, kinds) in left_out.items()}
    wanted = set().union(*[u for u, _ in of_test.values()])

    def noted(key, fn):
        @functools.wraps(fn)
        def call(*a, **k):
            unused, kinds = of_test.get(now['test'], ((), every))
            if key in unused:
                now['ran'].add('%s: %s' % (key[0], key[2]))
            if key[2] == 'op' and len(a) > 1 and isinstance(a[1], str) and a[1].split():
                kind = a[1].split()[0]
                now['ops'].add(kind)
                if kind in every and kind not in kinds:
                    now['ran'].add('%s: the op %s' % (key[0], kind))
            return fn(*a, **k)
        return call
    here = str(root.resolve()) + os.sep
    modules = [m for m in list(sys.modules.values()) if os.path.realpath(getattr(m, '__file__', None) or '').startswith(here)]
    files = {f for f, _, _ in wanted} | {START}
    for m in modules:
        f = os.path.realpath(m.__file__)[len(here):].replace(os.sep, '/')
        if f not in files:
            continue
        places = [(None, m)] + [(c.__name__, c) for c in list(vars(m).values()) if isinstance(c, type) and c.__module__ == m.__name__]
        for cls, place in places:
            for n, x in list(vars(place).items()):
                key = (f, cls, n)
                if key not in wanted and not (cls and n == 'op'):
                    continue
                if isinstance(x, (staticmethod, classmethod)):
                    setattr(place, n, type(x)(noted(key, x.__func__)))
                elif isinstance(x, property):
                    setattr(place, n, property(noted(key, x.fget), x.fset, x.fdel))
                elif callable(x):
                    new = noted(key, x)
                    setattr(place, n, new)
                    for other in modules if cls is None else ():   # `from m import f`
                        for k, v in list(vars(other).items()):
                            if v is x:
                                setattr(other, k, new)
    return True


def compare(c, name, asked, expected, folder):
    same = len(asked) == len(expected) and all(
        k == kind and ((folder / n).read_bytes() == text or k == 'startup' and (folder / n).read_bytes().startswith(text)) for (k, text, _), (kind, n, _) in zip(asked, expected))
    c.check(same, 'it asked our program something else than was recorded, so its fingerprint does not see all it does: give it '
                  'a reason in TODAYS_RULE (tools/test_answers.py)')
    for i, ((_, text, got), (_, n, was)) in enumerate(zip(asked, expected) if same else ()):
        if was and got != was and (folder / n).stat().st_size == len(text):
            print('UNSTEADY %s: our program answered input %d otherwise than when it was asked before the test: it has a fault' % (name, i))


def main(argv):
    what, root = argv[0], Path(argv[1]).resolve()
    if what == 'record':
        record(root, Path(argv[2]), json.loads(sys.stdin.read()))
    elif what == 'build':
        build(root, argv[2])
    elif what == 'checked':
        return checked(root)
    return 0


if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.exit(main(sys.argv[1:]))
