"""The self-tests of tools/test_answers.py, run by `test_ledger.py selftest`: a small project of the same layout, with a
C++ program that is really built and asked, two op modules, and a runner that compares it with a Python "original"."""
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import test_helpers

HERE = Path(__file__).resolve().parent
COPIED = ('tools/test_ledger.py', 'tools/test_answers.py', 'tools/test_helpers.py', 'tools/filled_memory.py', 'tools/blocks_passed.c', 'tools/cxx_standard.py', 'tools/source_closure.py', 'tools/test_jobs.py',
          'tests/differential/run_capped.py', 'tests/differential/run_tests.py', 'tests/differential/check.py',
          'tests/objects/build_cache.py')

FILES = {
    'CMakeLists.txt': 'set(CMAKE_CXX_STANDARD 17)\n',
    'tests/native/none.txt': '\n',
    'tests/differential/native.py': '''import os, shutil, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import cxx_standard
STANDARD = cxx_standard.of_repo(ROOT)
SOURCES = []


def compiler():
    return shutil.which(os.environ.get('CXX') or 'c++')


def std_flag():
    return '-std=c++17'


def build_dir():
    return Path(os.environ.get('ALBW_TEST_BUILD') or ROOT / 'build/difftests')


def build(base, sources, headers=()):
    lib = build_dir() / (base + '.%d.lib' % os.getpid())
    lib.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([compiler(), '-shared', '-fPIC', *sources[0][1], sources[0][0], '-o', str(lib)], check=True)
    return lib
''',
    # an emulator that runs what it is told to: blocks, with the hooks on them
    'tests/differential/arm_original.py': '''import ctypes
import os
from pathlib import Path
UC_HOOK_CODE, UC_HOOK_BLOCK = 4, 8


class uclib:
    @staticmethod
    def uc_hook_add(uc, handle, kind, call, data, begin, end):
        uc.append(ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_uint32, ctypes.c_void_p)(call.value))
        return 0


class Emulator:
    def __init__(self):
        self._uch, self.on = [], []

    def hook_add(self, kind, call, data=None, begin=1, end=0):
        self.on.append((call, begin, end))

    def run(self, begin, size):
        for call in self._uch:
            call(None, begin, size, None)
        for call, a, b in self.on:
            if a > b or a < begin + size and b >= begin:
                call(self, begin, size, None)


def code_bin_path():
    return Path(os.environ['ALBW_CODE_BIN'])
''',
    # the original's side, and the runner
    'tests/objects/startup_run.py': '''"""The runner."""
import subprocess
import arm_original
import build_cache
import native
from native import ROOT
import startup_near
import startup_far
import startup_hook
import startup_code
import startup_loops
import startup_stops
_exe = []
LITS = ['']
CLI_SOURCES = ['tests/objects/cli.cpp', 'src/game/near.cpp', 'src/game/far.cpp']
ROM_SOURCES = []
NOT_PORTED = [0x00100000, 0x00200000, 0x0041000C]


def build_cli():
    if not _exe:
        units = [(str(ROOT / s), [native.std_flag(), '-I' + str(ROOT / 'src')]) for s in CLI_SOURCES]
        _exe.append(build_cache.cached_build(native.build_dir(), 'startup_cli', native.compiler(), units, [])[0])
    return _exe[0]


class _Original:
    def __init__(self):
        self.hooks = []
        self.start = 0x00500000
        self.uc = arm_original.Emulator()
        self.near = startup_near.NearOps(self)
        self.far = startup_far.FarOps(self)
        self.hook = startup_hook.HookOps(self)
        self.code = startup_code.CodeOps(self)
        self.loops = startup_loops.LoopsOps(self, 4)
        self.stops = startup_stops.StopsOps(self)

    def begin(self):
        self.start += 0
        self.loops.reset()
        self.start -= 0

    def op(self, kind, rest):
        if kind in startup_near.OPS:
            return self.near.op(kind, rest)
        if kind in startup_far.OPS:
            return self.far.op(kind, rest)
        if kind in startup_hook.OPS:
            return self.hook.op(kind, rest)
        if kind in startup_code.OPS:
            return self.code.op(kind, rest)
        if kind in startup_loops.OPS:
            return self.loops.op(kind, rest)
        if kind in startup_stops.OPS:
            return self.stops.op(kind, rest)
        return 0


def header(answers):
    return 'answers %d\\n' % len(answers)


def ours(ops):
    r = subprocess.run([str(build_cli())], input=header([]) + ''.join(o + '\\n' for o in ops), capture_output=True, text=True)
    return r.stdout.split()


def run(c, name, cases, waive=(), functions=None, dead=(), start=()):
    for answers, ops in cases:
        o = _Original()
        o.begin()
        theirs = []
        for x in ops:
            kind, _, rest = x.partition(' ')
            theirs.append(o.op(kind, int(rest)))
            if theirs[-1] in NOT_PORTED:
                break
        done = ops[:len(theirs)]
        got = ours(['main'] + done)
        c.check(got == [str(t) for t in theirs], '%s: %s against %s' % (name, got, theirs))
    return len(cases)
''',
    'tests/objects/startup_near.py': '''OPS = {'near', 'stop'}
TABLE = {}


class NearOps:
    """The near ops."""

    def __init__(self, o):
        self.o, self.more = o, []

    def op(self, kind, rest):
        self.o.uc.run(0x00400000 if kind == 'near' else 0x000FFFF8, 16)
        return rest + 1 if kind == 'near' else 0x00100000
''',
    'tests/objects/startup_far.py': '''import startup_side
OPS = {'far', 'shape', 'unset'}
SHAPES = ('shape', 'shapes')
TEN = 10
EIGHT = 8


class FarOps:
    def __init__(self, o):
        self.o = o
        self.size = EIGHT

    def ten(self, n):
        return n * TEN

    def shape(self):
        return self.size + startup_side.nothing()

    def op(self, kind, rest):
        self.o.uc.run(0x00410000, 16)
        if kind == 'far':
            return self.ten(rest)
        if kind in SHAPES:
            return self.shape()
        return 0
''',
    # a helper with no ops
    'tests/objects/startup_side.py': '''import functools
TABLE = {'a': 1}
ONE, TWO = 1, 2


def _made(n):
    return n


MADE = _made(0)


def nothing(n=ONE):
    return n - TABLE['a'] if n < 99 else unused(n)


def unused(n):
    return n


def kept(fn):
    @functools.wraps(fn)
    def call(*a):
        return fn(*a) + 0
    return call


@kept
def wrapped(n):
    return n


CALLS = {'same': lambda n: n}


class Base:
    def value(self, n):
        return self.part(n)

    def part(self, n):
        return n


class Sub(Base):
    def other(self):
        return 3
''',
    'tests/objects/startup_hook.py': '''import startup_side
OPS = {'hook', 'hook2'}


class HookOps:
    def __init__(self, o):
        o.hooks.append(self)
        self.seen, self.o = 0, o

    def both(self, n):
        return startup_side.Sub().value(startup_side.wrapped(startup_side.CALLS['same'](n)))

    def op(self, kind, rest):
        self.o.uc.run(0x00420000, 4)
        if kind == 'hook':
            return self.both(rest)
        return self.both(rest) + 1
''',
    # a helper whose constructor hooks code that no test comes to
    'tests/objects/startup_code.py': '''OPS = {'code'}
AT = 0x00500000
FIRST, LAST = 0x00510000, 0x00510FFF


class CodeOps:
    def __init__(self, o):
        from arm_original import UC_HOOK_CODE
        self.o, self.seen = o, 0
        for at in (AT, AT + 8):
            o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._seen, None, at, at))
        o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._seen, None, FIRST, LAST))

    def _seen(self, uc, pc, size, user):
        self.seen += 1

    def op(self, kind, rest):
        return self.seen
''',
    # one that stops, and answers, what no test comes to: its test runs four words from 0x00440000 on
    'tests/objects/startup_stops.py': '''OPS = {'stops'}
STOPS = (0x00100010, 0x00100020)
ONE = 0x00100030


class StopsOps:
    def __init__(self, orig):
        from arm_original import UC_HOOK_CODE
        self.orig, self.seen = orig, 0
        for at in STOPS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stop, None, at, at))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, ONE, ONE))

    def _stop(self, uc, pc, size, user):
        self.seen += 1

    def _answer(self, uc, pc, size, user):
        self.seen += 2

    def op(self, kind, rest):
        self.orig.uc.run(0x00440000, 16)
        return rest
''',
    # one that works out its tables as it is imported and sets itself up in more than one way, all its own
    'tests/objects/names.txt': '1 2\n',
    'tests/objects/watch.py': '''class Watch:
    def __init__(self, o, ranges):
        self.o, self.ranges = o, list(ranges)
''',
    'tests/objects/startup_loops.py': '''import pathlib
import startup_side
import watch
OPS = {'loops'}
NAMES = [int(x) for x in (pathlib.Path(__file__).resolve().parent / 'names.txt').read_text().split()]
FIELDS = {'a': 1}
for _i, _c in enumerate('xyz'):
    FIELDS.update({_c: _i})
FIELDS['b'] = 2


def _spans(*pairs):
    out = set()

    def add(a, b):
        out.update(range(a, b))
    for a, b in pairs:
        add(a, b)
    return out


LEFT = _spans((0, 2), (4, 6))


class LoopsOps:
    def __init__(self, o, n):
        self.o, self.n = o, n
        self.watch = watch.Watch(o.uc, [(n, 4)])
        self.reset()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.hooks = []

    def reset(self):
        self.hooks = []
        self.seen = 0

    def op(self, kind, rest):
        self.o.uc.run(0x00430000, 4)
        return rest + self.seen + len(LEFT) + FIELDS['z'] + len(NAMES)
''',
    'tests/objects/cli.cpp': '''#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include "game/near.h"
#include "game/far.h"
int main() {
    char word[64]; int n;
    while (scanf("%63s", word) == 1) {
        if (!strcmp(word, "main")) continue;
        if (scanf("%d", &n) != 1) return 1;
        if (!strcmp(word, "answers")) continue;
        if (!strcmp(word, "near")) printf("%d\\n", near_(n));
        else if (!strcmp(word, "far")) printf("%d\\n", far_(n));
        else if (!strcmp(word, "shape")) { printf("%d\\n", (int)sizeof(Shape)); }
        else if (!strcmp(word, "stop")) { printf("%d\\n", 0x00100000); fflush(stdout); fprintf(stderr, "0x%08X is not ported yet", 0x00100000); return 90; }
        else if (!strcmp(word, "hook") || !strcmp(word, "stops")) printf("%d\\n", n);
        else if (!strcmp(word, "loops")) printf("%d\\n", n + 8);
        SPARE
    }
    return 0;
}
''',
    'src/game/near.h': 'inline int step() { return 1; }\nint near_(int);\n#define SPARE\n',
    'src/game/near.cpp': '#include "near.h"\nint near_(int n) { return n + step(); }\n',
    'src/game/far.h': 'struct Shape { int a, b; };\nint far_(int);\n',
    'src/game/far.cpp': '#include "far.h"\nstatic const int kTable[4] = {0, 10, 20, 30};\nint far_(int n) { return kTable[n & 3]; }\n',
    # the leaf runner
    'tests/leaf/leaf_run.py': '''import subprocess
import arm_original
import native
from native import ROOT
_exe = []
BUILT = ['tests/leaf/leaf_cli.cpp', 'src/game/far.cpp']


def build_cli(extra):
    if not _exe:
        path = native.build_dir() / 'leaf_cli'
        path.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([native.compiler(), native.std_flag(), '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)], check=True)
        _exe.append(path)
    return _exe[0]


def ours(extra, name, cases):
    r = subprocess.run([str(build_cli(extra)), str(arm_original.code_bin_path())], input=''.join('%s %d\\n' % (name, x) for x in cases),
                       capture_output=True, text=True)
    return [int(x) for x in r.stdout.split()]


def run(c, spec, spec_name, extra_sources, cases, theirs=None):
    c.check(ours(extra_sources, spec_name, cases) == [theirs(x) for x in cases], spec_name)
''',
    'tests/leaf/leaf_cli.cpp': '#include <cstdio>\n#include "game/far.h"\nint main() { char w[64]; int n; while (scanf("%63s %d", w, &n) == 2) printf("%d\\n", far_(n)); }\n',
    'tests/differential/test_toy.py': '''import os
import random
import sys
from pathlib import Path
RNG = random.Random(1)
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / d) for d in ('objects', 'leaf')]
from check import test
import leaf_run
import startup_run
S = ['tests/objects/startup_run.py', 'tests/objects/build_cache.py', 'src/game/near.h', 'src/game/far.h'] + startup_run.CLI_SOURCES
''',
}

# a copy of the leaf runner that asks a program of the test module's own
OTHER = '''import importlib.util
import native
spec = importlib.util.spec_from_file_location('other_run', leaf_run.__file__)
other_run = importlib.util.module_from_spec(spec)
spec.loader.exec_module(other_run)
_build_cli = other_run.build_cli


def build_cli(extra):
    path = _build_cli(extra)
    return path if path.stem == 'other_cli' else path.rename(path.with_name('other_cli'))


other_run.build_cli = build_cli
'''
TESTS = '''

@test('%(name)s', sources=%(sources)s)
def %(name)s(c):
    %(body)s
'''
BODIES = {
    't_near': "startup_run.run(c, 'a run', [((), ['near 1', 'near 2'])])",
    't_far': "startup_run.run(c, 'a run', [((), ['far 1', 'far 2']), ((), ['shape 0'])])",
    't_ten': "startup_run.run(c, 'a run', [((), ['far 3'])])",
    't_hook': "startup_run.run(c, 'a run', [((), ['hook 5'])])",
    't_loops': "startup_run.run(c, 'a run', [((), ['loops 5'])])",
    't_stops': "startup_run.run(c, 'a run', [((), ['stops 5'])])",
    't_stopped': "startup_run.run(c, 'a run', [((), ['near 1', 'stop 0', 'near 5'])])",
    't_leaf': "leaf_run.run(c, 0, 'far', [], [1, 2], theirs=lambda x: x * 10)",
    't_leaf2': "leaf_run.run(c, 0, 'far', [], [2, 3], theirs=lambda x: x * 10)",
    't_other': "other_run.run(c, 0, 'far', [], [1, 2], theirs=lambda x: x * 10)",
    't_plain': "c.check((startup_run.ROOT / 'src/game/near.cpp').is_file(), 'there')",
    't_looks': "n = startup_run.run(c, 'a run', [((), ['near 1'])])\n    if n > 0:\n        startup_run.run(c, 'a run', [((), ['near 3'])])",
    't_counts': "startup_run.run(c, 'a run', [((), ['near 1'])])\n    startup_run.run(c, 'a run', [((), ['near %d' % c.total])])",
    't_draws': "startup_run.run(c, 'a run', [((), ['near %d' % RNG.randrange(1000)])])",
    't_again': "startup_run.run(c, 'a run', [((), ['near %d' % RNG.randrange(1000)])])",
    't_starts': "startup_run.run(c, 'a run', [((), ['near 1'])])\n    c.check(startup_run.ours(['near 1']) == ['2'], 'own')",
    't_swallows': "try:\n        startup_run.ours(['near 1'])\n    except BaseException:\n        pass\n    startup_run.run(c, 'a run', [((), ['near 1'])])",
}


def hooks_selftest(check):
    """Which hook statements of a constructor count, by the names Helpers gives a run that passed 0x00440000 to 0x0044000F."""
    stops, text = 'tests/objects/startup_stops.py', FILES['tests/objects/startup_stops.py']
    start = 'tests/objects/startup_run.py'
    ran = {'functions': {start: ['_Original.__init__', '_Original.op', 'run'], stops: ['StopsOps.__init__', 'StopsOps.op']}, 'ops': ['stops'],
           'passed': test_helpers.pack_ranges([0x00440000 >> 2, 0x00440010 >> 2])}

    def name(new, by=test_helpers.BY, ran=ran, more={}):
        files = dict(FILES, **{stops: new}, **more)
        ops = {m: [m[8:]] for m in ('startup_near', 'startup_far', 'startup_hook', 'startup_code', 'startup_loops', 'startup_stops')}
        read = lambda f: files[f].encode() if f in files else None
        helpers = test_helpers.Helpers(read, ops, follow=True, hooks={'startup_stops': [], 'startup_code': []} if 'passed' in ran else None)
        found = helpers.followed({f for f in files if f.startswith('tests/objects/') and f.endswith('.py')} | set(more), {'stops'}, ran,
                                 lambda f: test_helpers.sha(files[f]), by)
        return found and found[0]

    def put(a, b, source=text):
        assert a in source, a
        return source.replace(a, b)
    loop = '        for at in STOPS:\n            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stop, None, at, at))\n'
    one = '        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, ONE, ONE))\n'
    assert loop in text and one in text
    is_ = name(text)
    none = name(put(loop, '', put(one, '')))
    check('hooks: those no run came to count as if they were not there', is_ == none and is_)
    for what, new in (
            ('an address in the list, added', put('0x00100020)', '0x00100020, 0x00100040)')), ('one taken out', put(', 0x00100020)', ',)')),
            ('the whole statement taken out', put(one, '')), ('another address', put('ONE = 0x00100030', 'ONE = 0x00100034')),
            ('a list put together', put('in STOPS', 'in STOPS + (ONE, 0x00100050)')),
            ('constants made from others', put('ONE = 0x00100030', 'TWO = 0x00100000\nONE = TWO + 0x34')),
            ('two given at once', put('ONE = 0x00100030', 'ONE, TWO = 0x00100034, 0x00100038')),
            ('a method of the runner', put('self._stop, None', 'orig._not_ported, None')),
            ('a second loop with the same variable', put(loop, loop + loop.replace('STOPS', '(ONE, 0x00100060)'))),
            # the edges of the block it passed
            ('the word before the block', put('ONE = 0x00100030', 'ONE = 0x0043FFFC')), ('the word after it', put('ONE = 0x00100030', 'ONE = 0x00440010')),
            ('a range that ends just before it', put('None, ONE, ONE', 'None, ONE, 0x0043FFFF')), ('one that begins just after it', put('None, ONE, ONE', 'None, 0x00440010, 0x00450000'))):
        check('hooks: not come to: ' + what, name(new) == is_)
    came = {what: name(new) for what, new in (
        ('the block\'s first word', put('ONE = 0x00100030', 'ONE = 0x00440000')), ('its last', put('ONE = 0x00100030', 'ONE = 0x0044000C')),
        ('its last byte', put('ONE = 0x00100030', 'ONE = 0x0044000F')),
        ('a range that ends in its first word', put('None, ONE, ONE', 'None, ONE, 0x00440000')),
        ('one that begins in its last', put('None, ONE, ONE', 'None, 0x0044000C, 0x00450000')), ('one all round it', put('None, ONE, ONE', 'None, ONE, 0x00450000')),
        ('an address in the list', put('0x00100020)', '0x00100020, 0x00440004)')))}
    for what, n in came.items():
        check('hooks: come to: ' + what, n != is_)
    check('hooks: each address come to has a name of its own', len(set(came.values())) == len(came))
    there = put('ONE = 0x00100030', 'ONE = 0x00440000')
    check('hooks: one come to counts with what it calls', name(there) != name(put('self._answer, None', 'self._stop, None', there)))
    beside = put('0x00100020)', '0x00440004)')
    check('hooks: the others of a list with one come to do not count', name(beside) == name(put('0x00100010, ', '0x00100010, 0x00100040, ', beside)) == name(put('0x00100010, ', '', beside).replace('4)', '4,)', 1)))
    # every shape that goes on counting as it is written: a change that comes nowhere near the run gives another name
    for what, new, a, b in (
            ('a hook on every address', put('None, ONE, ONE', 'None, 1, 0'), 'None, 1, 0', 'None, 2, 0'),
            ('one that begins past its end', put('None, ONE, ONE', 'None, 0x00500004, 0x00500000'), '0x00500004', '0x00500008'),
            ('one on blocks', put('from arm_original import UC_HOOK_CODE', 'from arm_original import UC_HOOK_CODE, UC_HOOK_BLOCK', put('UC_HOOK_CODE, self._answer', 'UC_HOOK_BLOCK, self._answer')), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a call for what it calls', put('self._answer, None', 'self._made(1), None'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a method of something else', put('self._answer, None', 'orig.loops.op, None'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a function without a name', put('self._answer, None', 'lambda *a: 0, None'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('something handed to it', put('self._answer, None', 'self._answer, self'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a constant given twice', put('ONE = 0x00100030', 'ONE = 0x00100030\nif OPS:\n    ONE = 0x00440000'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one a function gives again', text + '\n\ndef other():\n    global ONE\n    ONE = 0x00440000\n', 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one added to', put('ONE = 0x00100030', 'ONE = 0x00100030\nONE += 4'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one that a name of the constructor hides', put('        self.orig, self.seen = orig, 0\n', '        self.orig, self.seen = orig, 0\n        ONE = orig.start\n'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one that is imported', put('ONE = 0x00100030', 'import startup_side as ONE\nTWO = 1'), 'None, ONE, ONE', 'None, ONE, ONE + 4'),
            ('one an import gives again', put('ONE = 0x00100030', 'ONE = 0x00100030\nfrom startup_side import ONE'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one of another module', put('None, ONE, ONE', 'None, startup_side.ONE, startup_side.ONE'), 'startup_side.ONE, startup_side.ONE', 'startup_side.TWO, startup_side.TWO'),
            ('a list that can change', put('STOPS = (0x00100010, 0x00100020)', 'STOPS = [0x00100010, 0x00100020]'), '0x00100020]', '0x00100024]'),
            ('a list worked out by a call', put('in STOPS', 'in sorted(STOPS)'), '0x00100020)', '0x00100024)'),
            ('a loop that does more', put(loop, loop + '            self.seen += 0\n'), '0x00100020)', '0x00100024)'),
            ('a loop with an else', put(loop, loop + '        else:\n            self.seen = 0\n'), '0x00100020)', '0x00100024)'),
            ('a loop whose variable is read later', put(loop, loop + '        self.last = at\n'), '0x00100020)', '0x00100024)'),
            ('one read in the next loop\'s list', put(loop, loop + '        for at in (at, 0):\n            self.seen = at\n'), '0x00100020)', '0x00100024)'),
            ('a statement under an if', put(one, '        if orig:\n    ' + one), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one whose handle is kept', put(one, '        self.h = orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, ONE, ONE)\n'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('one put on another\'s emulator', put(one, one.replace('orig.uc.hook_add', 'self.uc.hook_add')), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a runner that is something else by then', put('        self.orig, self.seen = orig, 0\n', '        self.orig, self.seen = orig, 0\n        orig = self.orig\n'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a UC_HOOK_CODE of its own', put('        from arm_original import UC_HOOK_CODE\n', '        UC_HOOK_CODE = 4\n'), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a method that is a property', put('    def _answer(', '    @property\n    def _answer('), 'ONE = 0x00100030', 'ONE = 0x00100034'),
            ('a file that takes names it does not spell out', text + '\n\ndef other():\n    return globals()\n', 'ONE = 0x00100030', 'ONE = 0x00100034')):
        check('hooks: counts as it is written: ' + what, name(new) != name(put(a, b, new)) and name(new))
    # what another file does to it
    def with_side(line):
        return lambda new: name(new, more={'tests/objects/startup_side.py': FILES['tests/objects/startup_side.py'] + '\n\ndef reach(x, o):\n    ' + line + '\n'})
    moved = put('ONE = 0x00100030', 'ONE = 0x00100034')
    check('hooks: and so does it when nothing else is done there', with_side('return x')(text) == with_side('return x')(moved))
    for what, line in (('goes through the hooks', 'for h in o.hooks: x(h)'), ('asks whether there are any', 'return not o.hooks'), ('adds one', 'o.hooks.append(x)'),
                       ('has a list of its own', 'self = x; self.hooks = []; return self.hooks[0]'), ('calls something of that name', 'return x.hooks(o)')):
        check('hooks: counts by its addresses when a file ' + what, with_side(line)(text) == with_side(line)(moved))
    for what, line in (('sets the constant', 'x.ONE = 0x00440000'), ('sets it by its name', "setattr(x, 'ONE', 0x00440000)"), ('sets a member by a name worked out', 'setattr(x, o, 1)'),
                       ('takes a hook by its position', 'return o.hooks[-1]'), ('counts the hooks', 'return len(o.hooks)'), ('takes one off the list', 'o.hooks.pop()'),
                       ('gives the list another name', 'h = o.hooks; return h[0]'), ('hands the list back', 'return o.hooks'), ('puts the list in a tuple', 'return (x, o.hooks)'),
                       ('gives the list by its name', "return getattr(o, 'hooks')"), ('makes a list of the hooks', 'return [h for h in o.hooks]'), ('puts another list there', 'o.hooks = x'),
                       ('changes a module\'s names', 'x.__dict__.update(ONE=0x00440000)')):
        check('hooks: counts as it is written when a file ' + what, with_side(line)(text) != with_side(line)(moved))
    for what, line, same in (('keeps the hooks and puts them back', 'x.put_back(self.hooks); return set(self.hooks)', True), ('takes one of its hooks', 'return self.hooks[0]', False)):
        runner = {start: FILES[start] + '\n\ndef snapshot(self, x):\n    ' + line + '\n'}
        check('hooks: the runner itself %s' % what, (name(text, more=runner) == name(moved, more=runner)) == same)
    # what a run passed is not known, or the row is from before
    unknown = {k: v for k, v in ran.items() if k != 'passed'}
    check('hooks: all count when what the run passed is not known', name(text, ran=unknown) != name(moved, ran=unknown))
    check('hooks: and for a pass named by the first rule', name(text, by=1) != name(moved, by=1))


def selftest(tmp, check):
    hooks_selftest(check)
    if not shutil.which(os.environ.get('CXX') or 'c++'):
        print('     (no C++ compiler: the answers rule is not checked)')
        return
    root = tmp / 'answers'
    for f, text in FILES.items():
        (root / f).parent.mkdir(parents=True, exist_ok=True)
        (root / f).write_text(text)
    for f in COPIED:
        (root / f).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(HERE.parent / f, root / f)
    toy = root / 'tests/differential/test_toy.py'
    head = FILES['tests/differential/test_toy.py']
    leaf, other = toy.with_name('test_toy_leaf.py'), toy.with_name('test_toy_other.py')
    texts = {toy: head.replace('import leaf_run\n', ''), leaf: head.replace('import startup_run\n', '').partition('S = [')[0]}
    texts[other] = texts[leaf] + OTHER
    listed = {'t_leaf': "['tests/leaf/leaf_run.py', 'src/game/far.h'] + leaf_run.BUILT", 't_plain': "['src/game/near.cpp']"}
    listed['t_leaf2'] = listed['t_leaf']
    listed['t_other'] = listed['t_leaf'] + ' + ' + listed['t_plain']
    for n, b in BODIES.items():
        texts[{'t_leaf': leaf, 't_leaf2': leaf, 't_other': other}.get(n, toy)] += TESTS % {'name': n, 'body': b, 'sources': listed.get(n, 'S')}
    for f, text in texts.items():
        f.write_text(text)
    code, dump = tmp / 'answers.bin', tmp / 'answers.3ds'
    code.write_bytes(b'code')
    dump.write_bytes(b'dump')
    ledger = tmp / 'answers.jsonl'
    env = dict(os.environ, ALBW_TEST_LEDGER=str(ledger), ALBW_CODE_BIN=str(code), ALBW_DUMP=str(dump), ALBW_TEST_PYTHON=sys.executable,
               PYTHONDONTWRITEBYTECODE='1')
    env.pop('ALBW_TEST_BUILD', None)
    me = [sys.executable, str(root / 'tools/test_ledger.py')]
    said = []

    def tool(*a, **more):
        r = subprocess.run(me + list(a), capture_output=True, text=True, cwd=str(root), env=dict(env, **more))
        said[:] = [r.stdout + r.stderr]
        return r

    def due(**more):
        """{test: why} of those not passed on this code."""
        r = tool('status', **more)
        out = {}
        for l in r.stdout.splitlines():
            name, _, rest = l.strip().partition(': ')
            if name in BODIES and not rest.startswith('passed'):
                out[name] = rest
        return out

    def names(**more):
        return set(due(**more))

    def edit(f, a, b):
        text = (root / f).read_text()
        assert a in text, (f, a)

        def write(new):   # as if a while ago: a program whose files changed in the last two seconds is built again
            (root / f).write_text(new)
            then = time.time() - 60
            os.utime(root / f, (then, then))
        write(text.replace(a, b))
        return lambda: write(text)

    def rows():
        return [json.loads(l) for l in ledger.read_text().splitlines()]
    every, files = set(BODIES), {'t_plain', 't_other', 't_looks', 't_counts', 't_starts', 't_swallows'}   # files: those that keep the rule of their files
    r = tool('run', '--reason', 'all of it')
    check('answers: every toy test passes', r.returncode == 0 and '%d of %d recorded' % (len(every), len(every)) in r.stdout, said[0])
    check('answers: and is then passed', names() == set(), said[0])
    kept = {r['test'] for r in rows() if 'theirs' in r}
    check('answers: a test that looks at what the runner returned, at its checks so far, or asks by itself (seen though it takes the '
          'error) keeps the rule of its files, with the reason', kept == every - files, kept)
    back = edit('src/game/near.cpp', '#include', '// another word\n#include')
    why = due()
    check('answers: a change that alters no answer reruns only the tests that count by their files', set(why) == files and
          'no recorded inputs: it uses what the runner returned' in why['t_looks'] and 'looks at the checks' in why['t_counts'] and 'changes the runner' in why['t_other'] and
          'starts a program' in why['t_starts'] and 'starts a program' in why['t_swallows'], said[0])
    back()
    check('answers: the code put back is passed again, without building', names() == set() and 'building' not in said[0], said[0])
    near, far = {'t_near', 't_stopped', 't_draws', 't_again'}, {'t_far', 't_ten'}
    started = near | far | {'t_hook', 't_loops', 't_stops'}
    for what, f, a, b, want in (
            ('function', 'src/game/near.cpp', 'n + step()', 'n + step() + 1', near),
            ('inline function', 'src/game/near.h', 'return 1', 'return 2', near),
            ('table', 'src/game/far.cpp', '20, 30', '21, 30', {'t_far', 't_leaf', 't_leaf2'}),
            ('struct\'s layout', 'src/game/far.h', 'int a, b;', 'int a, b, c;', {'t_far'}),
            ('macro', 'src/game/near.h', '#define SPARE', '#define SPARE if (n == 2) puts("x");', {'t_near', 't_far'}),
            ('list of includes, with no answer changed,', 'src/game/far.cpp', '#include "far.h"', '#include "far.h"\n#include "near.h"', set())):
        back = edit(f, a, b)
        why = due()
        check('answers: a changed %s reruns the tests whose answers it changes' % what, set(why) - files == want and
              all('its answer changed' in why[t] for t in want), said[0])
        back()
    back = edit('src/game/near.cpp', 'return n', 'return n n')
    check('answers: a program that does not build makes them due and says so', every - {'t_leaf', 't_leaf2'} <= names() and 'did not build' in said[0], said[0])
    back()
    # the original's side
    for what, f, a, b, want in (
            ('an op module only reruns the tests that name its ops', 'tests/objects/startup_near.py', 'rest + 1', '1 + rest', near),
            ('a comment or a docstring reruns none of them', 'tests/objects/startup_near.py', '"""The near ops."""', '"""Others."""   # more', set()),
            ('what an op module\'s object does beyond setting its own members reruns all', 'tests/objects/startup_hook.py', 'o.hooks.append(self)', 'o.hooks.extend([self])', started),
            ('the runner reruns all', 'tests/objects/startup_run.py', 'done = ops', 'done = list(ops)', started),
            ('how an op module is made reruns the tests that use it', 'tests/objects/startup_run.py', 'NearOps(self)', 'NearOps(o=self)', started),
            ('an op module\'s dispatch reruns the tests that use it', 'tests/objects/startup_run.py', 'self.far.op(kind, rest)', 'self.far.op(kind, 0 or rest)', far),
            ('a function only one op uses reruns the tests that give it', 'tests/objects/startup_far.py', 'return self.size', 'return 0 + self.size', {'t_far'}),
            ('a constant only one op uses reruns the tests that give it', 'tests/objects/startup_far.py', 'EIGHT = 8', 'EIGHT = 4 * 2', {'t_far'}),
            ('one op\'s branch reruns the tests that give it', 'tests/objects/startup_far.py', 'return self.shape()', 'return self.shape() + 0', {'t_far'}),
            ('a new op, with a function, a constant and a member of its own, reruns none', 'tests/objects/startup_far.py',
             "'unset'}\nSHAPES = ('shape', 'shapes')\nTEN = 10\nEIGHT = 8\n\n\nclass FarOps:\n    def __init__(self, o):\n        self.o = o\n",
             "'unset', 'fresh'}\nSHAPES = ('shape', 'shapes')\nTEN = 10\nEIGHT = 8\nNEW = 3\n\n\nclass FarOps:\n    def fresh(self):\n        self.new += NEW\n        return self.new\n\n"
             "    def __init__(self, o):\n        self.o = o\n        self.new = 0\n", set()),
            ('the list of sources reruns none', 'tests/objects/startup_run.py', "'src/game/near.cpp', 'src/game/far.cpp'", "'src/game/far.cpp', 'src/game/near.cpp'", set())):
        back = edit(f, a, b)
        why = due()
        check('answers: a change to ' + what, set(why) - files == want and all('the original\'s side changed' in why[t] for t in want), said[0])
        back()
    # what a run ran, of helpers and of the test modules
    side, code, late = 'tests/objects/startup_side.py', 'tests/objects/startup_code.py', root / 'tests/objects/startup_more.py'
    late.write_text('import startup_side\nnothing = 5\n\n\ndef more():\n    return nothing\n')   # a name another module has too
    far_file = 'tests/objects/startup_far.py'
    toy_file, loops = 'tests/differential/test_toy.py', 'tests/objects/startup_loops.py'
    for what, f, a, b, want in (
            ('a branch for a table of ops reruns the tests that give one', far_file, 'return self.shape()', 'return self.shape() + 0', {'t_far'}),
            ('an op taken out of the table reruns the tests that gave it', far_file, "('shape', 'shapes')", "('shapes',)", {'t_far'}),
            ('one no test gives, taken out, reruns those of the others in it', far_file, "('shape', 'shapes')", "('shape',)", {'t_far'}),
            ('an op put in it reruns the tests that give it', far_file, "('shape', 'shapes')", "('shape', 'shapes', 'far')", far),
            ('a table a function can give another value counts for the tests that give none of its ops, too', far_file, 'TEN = 10\n',
             "TEN = 10\n\n\ndef other():\n    global SHAPES\n    SHAPES = ('far',)\n\n\n", {'t_ten'}),
            ('one looked for by its name, too', far_file, '        self.size = EIGHT\n', "        self.size = EIGHT\n        self.name = 'SHAPES'\n", {'t_ten'}),
            ('one that is a list, too', far_file, "('shape', 'shapes')", "['shape', 'shapes']", far),
            ('a helper\'s function reruns the tests that run it', side, "return n - TABLE['a']", "return 0 + n - TABLE['a']", {'t_far'}),
            ('one that is only named, and never runs, reruns none', side, 'def unused(n):\n    return n', 'def unused(n):\n    return n + 1', set()),
            ('a table reruns the tests that read it', side, "{'a': 1}", "{'a': 1, 'b': 2}", {'t_far'}),
            ('a default value reruns the tests that run its function', side, 'ONE, TWO = 1, 2', 'ONE, TWO = 0 + 1, 2', {'t_far'}),
            ('a value set beside it reruns none', side, 'ONE, TWO = 1, 2', 'ONE, TWO = 1, 3', set()),
            ('a function that runs as its module is imported reruns all', side, 'def _made(n):\n    return n', 'def _made(n):\n    return 0 + n', started),
            ('a function under a decorator reruns the tests that run it', side, 'def wrapped(n):\n    return n', 'def wrapped(n):\n    return 0 + n', {'t_hook'}),
            ('a decorator, which runs at import, reruns all', side, 'fn(*a) + 0', 'fn(*a) - 0', started),
            ('a function without a name, kept in a table, reruns the tests that run it', side, 'lambda n: n', 'lambda n: 0 + n', {'t_hook'}),
            ('a class with a base: a method put over the base\'s reruns the tests that call it', side, 'def other(self):\n        return 3',
             'def part(self, n):\n        return n', {'t_hook'}),
            ('a constructor\'s hook at an address no run came to reruns none', code, 'AT = 0x00500000', 'AT = 0x00600000', set()),
            ('one more such hook reruns none', code, '(AT, AT + 8)', '(AT, AT + 8, AT + 16)', set()),
            ('what such a hook does reruns none', code, 'self.seen += 1', 'self.seen += 2', set()),
            ('a constructor\'s hook, put inside a block some runs came to, reruns those', code, 'AT = 0x00500000', 'AT = 0x00400004', near),
            ('one on a range reruns the tests that came to any of it', code, 'FIRST, LAST = 0x00510000, 0x00510FFF', 'FIRST, LAST = 0x0040FF00, 0x00410000', far),
            ('one on every address reruns all', code, 'FIRST, LAST = 0x00510000, 0x00510FFF', 'FIRST, LAST = 1, 0', started),
            ('one whose address can\'t be told reruns all', code, '(AT, AT + 8)', '(AT, o.start)', started),
            ('one put on by a function the constructor calls reruns all', code, 'FIRST, LAST))\n', 'FIRST, LAST))\n        self.more(o)\n\n    def more(self, o):\n        o.uc.hook_add(4, self._seen, None, 8, 8)\n', started),
            ('one that a constructor puts on only sometimes reruns all', code, '        for at in (AT, AT + 8):\n', '        for at in (AT, AT + 8) if o.start is None else ():\n', started),
            ('one no test runs reruns none', side, 'return 3', 'return 4', set()),
            ('a loop that fills a module\'s own table reruns the tests that use the module', loops, '{_c: _i}', '{_c: _i, _c + _c: _i}', {'t_loops'}),
            ('a line set there by its key, too', loops, "FIELDS['b'] = 2", "FIELDS['b'] = 3", {'t_loops'}),
            ('a function of its own that runs at import, too', loops, 'range(a, b)', 'range(a, 0 + b)', {'t_loops'}),
            ('a file it reads at import, too', 'tests/objects/names.txt', '1 2', '1  2', {'t_loops'}),
            ('its constructor, too', loops, 'self.o, self.n = o, n', 'self.o, self.n = o, n + 0', {'t_loops'}),
            ('what its constructor calls on itself, too', loops, 'self.seen = 0', 'self.seen = 0 * 1', {'t_loops'}),
            ('what it is made with, too', 'tests/objects/startup_run.py', 'LoopsOps(self, 4)', 'LoopsOps(self, 5)', {'t_loops'}),
            ('where the runner sets it up again, too', 'tests/objects/startup_run.py', '        self.loops.reset()\n        self.start -= 0\n',
             '        self.start -= 0\n        self.loops.reset()\n', {'t_loops'}),
            ('that call taken out, too', 'tests/objects/startup_run.py', '        self.loops.reset()\n', '', {'t_loops'}),
            ('a constructor that puts something in another op module\'s object reruns the tests of both', loops, 'self.o, self.n = o, n',
             'self.o, self.n = o, n\n        o.near.more.append(self)', near | {'t_loops'}),
            ('an import that puts something in another op module\'s table, too', loops, "FIELDS['b'] = 2", "import startup_near\nstartup_near.TABLE['b'] = 2", near | {'t_loops'}),
            ('a constructor that fills a table it made itself, too', loops, 'self.o, self.n = o, n', 'self.o, self.n = o, n\n        self.own = {1: 2}\n        self.own.update({2: 3})', {'t_loops'}),
            ('one that reads by a name it puts together, too', loops, 'self.o, self.n = o, n', "self.o, self.n = o, n\n        self.k = getattr(o.uc, 'r' + 'un')", {'t_loops'}),
            ('a base whose constructor its own calls, too', loops, 'class LoopsOps:\n    def __init__(self, o, n):\n',
             'class Under:\n    def __init__(self, o):\n        self.under = [o]\n\n\nclass LoopsOps(Under):\n    def __init__(self, o, n):\n        super().__init__(o)\n', {'t_loops'}),
            ('a base of another module by another name, too', loops, 'class LoopsOps:\n    def __init__(self, o, n):\n',
             'import watch as seen\n\n\nclass LoopsOps(seen.Watch):\n    def __init__(self, o, n):\n        super().__init__(o.uc, [])\n', {'t_loops'}),
            ('and a base whose constructor changes the runner reruns all', loops, 'class LoopsOps:\n    def __init__(self, o, n):\n',
             'class Under:\n    def __init__(self, o):\n        o.start = o.start\n\n\nclass LoopsOps(Under):\n    def __init__(self, o, n):\n        super().__init__(o)\n', started),
            ('one that runs a method the class puts over its own, too', loops, 'class LoopsOps:\n    def __init__(self, o, n):\n',
             'class Under:\n    def __init__(self, o):\n        self.reset()\n\n    def reset(self):\n        self.under = 1\n\n\nclass LoopsOps(Under):\n    def __init__(self, o, n):\n        super().__init__(o)\n', started),
            ('one that fills a table it was given, too', loops, 'self.o, self.n = o, n', 'self.o, self.n = o, n\n        self.own = startup_side.TABLE\n        self.own.update({2: 3})', started),
            ('one that reads a property, too', loops, '        self.reset()\n\n', '        self.reset()\n        self.half\n\n    @property\n    def half(self):\n        self.o.start = 8\n        return 4\n\n', started),
            ('and an import that changes another module\'s table reruns all', loops, "FIELDS['b'] = 2", "startup_side.TABLE['b'] = 2", started),
            ('one that changes it by another name, too', loops, "FIELDS['b'] = 2", "T = startup_side.TABLE\nT.update({'b': 2})", started),
            ('one that adds to it by another name, too', loops, "FIELDS['b'] = 2", "T = startup_side.TABLE\nT |= {'b': 2}", started),
            ('one that a function fills once it was given another\'s, too', loops, 'LEFT = _spans((0, 2), (4, 6))',
             'LEFT = _spans((0, 2), (4, 6))\nT = {}\n\n\ndef _other():\n    global T\n    T = startup_side.TABLE\n\n\n_other()\nT.update({1: 2})', started),
            ('one that calls what is not known, too', loops, 'LEFT = _spans((0, 2), (4, 6))', 'LEFT = _spans((0, 2), (4, 6))\nstartup_side.nothing()', started),
            ('one that hands on what is not known, too', loops, "FIELDS['b'] = 2", 'MORE = list(map(startup_side.unused, (1, 2)))', started),
            ('a constructor that changes the emulator\'s side, too', loops, 'self.o, self.n = o, n', 'self.o, self.n = o, n\n        o.start = 0x00500000', started),
            ('one that does so in what it calls on itself, too', loops, 'self.seen = 0', 'self.seen = 0\n        self.o.start = 0x00500000', started),
            ('one that does so through a class of a helper, too', 'tests/objects/watch.py', 'list(ranges)', 'list(ranges)\n        o.on = o.on', started),
            ('one that depends on another\'s member, too', loops, '        self.reset()\n\n', '        self.reset()\n        while o.start is None:\n            pass\n\n', started),
            ('a loop over a member that is no longer always empty, in what the runner calls, too', loops, 'self.hooks = []\n        self.seen = 0',
             'self.close()\n        self.hooks = [self.n]\n        self.seen = 0', started),
            ('while the same loop over one that is always empty reruns the tests that use it', loops, 'self.hooks = []\n        self.seen = 0',
             'self.close()\n        self.hooks = []\n        self.seen = 0', {'t_loops'}),
            ('a new function in a helper reruns none', side, 'def unused(n):', 'def unused2(n):\n    return 7\n\n\ndef unused(n):', set()),
            ('a new helper, imported by another, reruns none', side, 'import functools\n', 'import functools\nimport startup_more\n', set()),
            ('a new test in a module reruns no other', toy_file, "@test('t_near'", "@test('t_newer', sources=S)\ndef t_newer(c):\n    c.check(True, '')\n\n\n@test('t_near'", set()),
            ('a test\'s own code reruns it and no other', toy_file, "startup_run.run(c, 'a run', [((), ['far 3'])])", "startup_run.run(c, 'a  run', [((), ['far 3'])])", {'t_ten'}),
            ('its cases, too', toy_file, "['far 3']", "['far 3', 'far 2']", {'t_ten'})):
        back = edit(f, a, b)
        why = due()
        check('answers: a change to ' + what, set(why) - files == want and all('the original\'s side changed, in what it ran' in why[t] for t in want), said[0])
        back()
    back = edit(loops, '_spans(', '_ranges(')
    check('answers: a function that ran as a module was imported, given another name, reruns the tests that use the module', names() - files == {'t_loops'}, said[0])
    back()
    # a new op module, with all that adding one takes
    (root / 'tests/objects/startup_dummy.py').write_text('''OPS = {'dummy'}


class DummyOps:
    def __init__(self, o):
        self.o = o

    def op(self, kind, rest):
        return rest
''')
    runner, undo = 'tests/objects/startup_run.py', []
    for a, b in (('import startup_near\n', 'import startup_near\nimport startup_dummy\n'),
                 ('        self.near = ', '        self.dummy = startup_dummy.DummyOps(self)\n        self.near = '),
                 ('        if kind in startup_near.OPS:', '        if kind in startup_dummy.OPS:\n            return self.dummy.op(kind, rest)\n        if kind in startup_near.OPS:')):
        undo.append(edit(runner, a, b))
    check('answers: a new op module, with its import, its object and its dispatch, reruns none', names() - files == set(), said[0])
    back = edit('tests/objects/startup_dummy.py', 'self.o = o', 'self.o = o\n        o.start += 0')
    check('answers: one whose constructor changes the emulator\'s side reruns all, and status names it with the line', names() - files == started and
          'HELPER startup_dummy counts for every start-up test' in said[0] and 'line 7: o.start += 0' in said[0], said[0])
    back()
    check('answers: status names the toy module that puts itself in the runner\'s list, and no quiet one', 'HELPER startup_hook ' in said[0] and
          said[0].count('HELPER') == 2, said[0])
    for back in reversed(undo):
        back()
    # another rule for what counts: the passes made by the old one
    was = {'ALBW_TEST_LEDGER': str(tmp / 'answers-rule.jsonl')}
    shutil.copytree(root / 'tools', tmp / 'answers-new' / 'tools')
    old_rule = edit('tools/test_helpers.py', "['order', [", "['orders', [")
    tool('run', '--tests', ','.join(sorted(started | {'t_leaf'})), '--reason', 'by another rule', **was)
    stale = edit('tests/objects/startup_near.py', 'rest + 1', '1 + rest')   # what did not pass there is not carried
    new_answers = tmp / 'answers-new/tools/test_answers.py'
    text = new_answers.read_text()
    new_answers.write_text(text.replace('rows.append([kind, name, got[0]])', "rows.append([kind, name, got[0]] + [1] * (t == 't_loops'))"))
    dry = subprocess.run([sys.executable, str(tmp / 'answers-new/tools/test_ledger.py'), 'carry-rule', '--at', str(root), '--reason', 'the rule', '--dry-run'],
                         capture_output=True, text=True, env=dict(env, **was)).stdout
    new_answers.write_text(text)
    check('carry-rule: a pass whose answers are others when the new rule asks is not carried', 't_loops: not carried: our program answers otherwise' in dry and
          dry.count('answers otherwise') == 1 + dry.count('1 our program answers otherwise') and '%d carried' % len(far | {'t_hook', 't_stops', 't_leaf'}) in dry, dry)
    carried = subprocess.run([sys.executable, str(tmp / 'answers-new/tools/test_ledger.py'), 'carry-rule', '--at', str(root), '--reason', 'the rule'],
                             capture_output=True, text=True, env=dict(env, **was)).stdout
    stale()
    old_rule()
    check('carry-rule: a pass by another rule\'s name for what counts is one by this rule\'s, and only a pass', names(**was) & (started | {'t_leaf'}) == near and
          '%d carried' % len(far | {'t_hook', 't_loops', 't_stops', 't_leaf'}) in carried and '%d no pass there' % (len(near) + 1) in carried, carried + said[0])
    back = edit(loops, 'self.seen = 0', 'self.seen = 0 * 1')
    check('carry-rule: and a change since then makes the tests that use it due', names(**was) & (started | {'t_leaf'}) == near | {'t_loops'}, said[0])
    back()
    lists = {r['test']: r.get('ran') for r in rows() if 'theirs' in r}
    check('answers: a test that ran after another in its process has no list of what it ran', lists['t_leaf'] and not lists['t_leaf2'] and
          all(lists[t] for t in started), lists)
    held = ledger.with_name(ledger.name + '.answers') / 'ran'
    held.rename(held.with_name('away'))
    back = edit(side, 'def unused(n):\n    return n', 'def unused(n):\n    return n + 1')
    why = due()
    check('answers: without its list a test counts by its files, and status says so', set(why) - files == started and
          all('no list of what it ran' in why[t] for t in started), said[0])
    back()
    held.with_name('away').rename(held)
    back = edit(side, 'def unused(n):\n    return n', 'def unused(n):\n    return vars()["n"]')
    check('answers: a helper that reads names it does not spell out counts whole', names() - files >= started, said[0])
    back()
    first = edit('tests/objects/startup_near.py', "OPS = {'near', 'stop'}", "import startup_far\nOPS = {'near', 'stop'}")
    edit('tests/objects/startup_near.py', 'rest + 1', 'rest * startup_far.TEN // startup_far.TEN + 1')
    tool('run', '--tests', 't_near,t_far,t_stopped', '--reason', 'an op module that uses another')
    also = edit('tests/objects/startup_far.py', 'TEN = 10', 'TEN = 5 * 2')
    check('answers: an op module another one names counts with it', names() - files == near | far, said[0])
    also()
    first()
    whole = edit('tests/objects/startup_far.py', "        if kind == 'far':", "        kind = str(kind)\n        if kind == 'far':")
    tool('run', '--tests', 't_far,t_ten', '--reason', 'an op() that works its op out')
    also = edit('tests/objects/startup_far.py', 'return self.shape()', 'return self.shape() + 0')
    check('answers: an op() that sets its op to something worked out counts whole', names() - files >= {'t_far', 't_ten'}, said[0])
    also()
    whole()
    for what, f, a, b, t in (
            ('function', 'startup_far.py', 'return self.ten(rest)', "return getattr(FarOps, 't' + 'en')(self, rest)", 't_ten'),
            ('op', 'startup_near.py', 'rest + 1', "self.o.op('fa' + 'r', rest) // 10 + 1", 't_near')):
        back = edit('tests/objects/' + f, a, b)
        r = tool('run', '--tests', t)
        check('answers: a test that runs a%s its fingerprint leaves out fails and names it' % (' ' + what if what[0] != 'o' else 'n ' + what),
              r.returncode == 1 and 'what its fingerprint leaves out' in r.stdout and (': ten' if t == 't_ten' else ': the op far') in r.stdout, said[0])
        back()
    # stops
    stops, runner = '[0x00100000, 0x00200000, 0x0041000C]', 'tests/objects/startup_run.py'
    for what, new, want, why_ in (
            ('a stop taken out of NOT_PORTED reruns the tests that stop there', '[0x00200000, 0x0041000C]', {'t_stopped'}, 'its answer changed'),
            ('one no test came to reruns none', '[0x00100000, 0x0041000C]', set(), ''),
            ('one some runs came to and went past reruns those', '[0x00100000, 0x00200000]', far, 'a stop was taken out of NOT_PORTED: 0x0041000C'),
            ('a stop added where no run came reruns none', stops[:-1] + ', 0x00300000]', set(), ''),
            ('one added in a block some runs came to reruns those, and says which', stops[:-1] + ', 0x00400008]', near, 'a stop was added to NOT_PORTED: 0x00400008')):
        back = edit(runner, stops, new)
        why = due()
        check('answers: ' + what, set(why) - files == want and all(why_ in why[t] for t in want), said[0])
        back()
    # the stops and the hooks of a helper that the test uses
    helper = 'tests/objects/startup_stops.py'
    changes = (
        ('a stop added where its run did not come leaves a test passed', '0x00100020)', '0x00100020, 0x00100040)', set()),
        ('one taken out there, too', ', 0x00100020)', ',)', set()),
        ('a stop added where its run came reruns it', '0x00100020)', '0x00100020, 0x00440008)', {'t_stops'}))
    for what, a, b, want in changes:
        back = edit(helper, a, b)
        check('answers: ' + what, names() - files == want, said[0])
        back()
    first = edit(helper, 'STOPS = (0x00100010, 0x00100020)', 'STOPS = (0x00100010, 0x0044000C)')
    with_it = {'ALBW_TEST_LEDGER': str(tmp / 'answers-with-it.jsonl')}   # the passes made without it would stand again
    tool('run', '--tests', 't_stops', '--reason', 'with a hook it comes to', **with_it)
    check('answers: and is then passed with it', 't_stops' not in names(**with_it), said[0])
    also = edit(helper, '(0x00100010, 0x0044000C)', '(0x00100010,)')
    check('answers: a stop taken out where its run came reruns it', 't_stops' in names(**with_it), said[0])
    also()
    also = edit(helper, '(0x00100010, 0x0044000C)', '(0x0044000C,)')
    check('answers: and one taken out beside it, where it did not come, leaves it passed', 't_stops' not in names(**with_it), said[0])
    also()
    first()
    # passes named by the first rule: they stand by it, and what it counted still makes them due
    from_before = {'ALBW_TEST_LEDGER': str(tmp / 'answers-before.jsonl')}
    back = edit('tools/test_helpers.py', 'BY = 2 ', 'BY = 1 ')
    tool('run', '--tests', ','.join(sorted(started)), '--reason', 'by the first rule', **from_before)
    back()
    before = Path(from_before['ALBW_TEST_LEDGER'])
    before.write_text(''.join(json.dumps({k: v for k, v in json.loads(l).items() if k != 'by'}) + '\n' for l in before.read_text().splitlines()))
    check('answers: a pass from before the rule had a number stands', names(**from_before) & started == set(), said[0])
    back = edit(helper, *changes[0][1:3])
    check('answers: and is judged by the rule of then', names(**from_before) & started == {'t_stops'}, said[0])
    back()
    # a list from before runs noted what they passed
    old = edit('tools/test_answers.py', ', passed=pack_ranges(passed.ranges())', '')
    without = {'ALBW_TEST_LEDGER': str(tmp / 'answers-without.jsonl')}
    tool('run', '--tests', ','.join(sorted(started)), '--reason', 'lists without addresses', **without)
    old()
    check('answers: with a list that has no addresses a test is passed as before', names(**without) & started == set(), said[0])
    for what, f, a, b, want in (
            ('a function no test ran reruns none', side, 'def unused(n):\n    return n', 'def unused(n):\n    return n + 1', set()),
            ('a constructor\'s hook reruns all', code, 'AT = 0x00500000', 'AT = 0x00600000', started),
            ('a stop added reruns all', runner, stops, stops[:-1] + ', 0x00300000]', started)):
        back = edit(f, a, b)
        check('answers: and then ' + what, names(**without) & started == want, said[0])
        back()
    # what else an answer can depend on
    check('answers: a variable of ours that is set reruns them', every - files <= names(ALBW_SOMETHING='1'), said[0])
    dump.write_bytes(b'dumb')
    check('answers: another dump reruns the tests of the program that reads it', near | far <= names() and 't_leaf' not in names(), said[0])
    dump.write_bytes(b'dump')
    check('answers: the first dump put back is passed again', names() == set(), said[0])
    back = edit('tests/objects/startup_run.py', "[native.std_flag(), '-I'", "[native.std_flag(), '-O1', '-I'")
    check('answers: another compiler flag reruns them', near | far <= names(), said[0])
    back()
    toy_back = edit('tests/differential/test_toy.py', "'near 2'", "'near 3'")
    check('answers: changed inputs rerun the test', 't_near' in names(), said[0])
    toy_back()
    # a file the program leaves
    leaves = 'FILE *f = fopen("left.txt", "w"); fputs("%s", f); fclose(f);\n    return 0;'
    back = edit('tests/objects/cli.cpp', 'return 0;', leaves % 'one')
    tool('run', '--tests', 't_near', '--reason', 'it leaves a file')
    ok = 't_near' not in names()
    edit('tests/objects/cli.cpp', '"one"', '"two"')
    check('answers: what a program leaves in its folder is part of its answer', ok and 't_near' in names(), said[0])
    back()
    # an answer that differs from one time to the next
    back = edit('tests/objects/cli.cpp', 'printf("%d\\n", (int)sizeof(Shape))', 'printf("%d\\n", (int)sizeof(Shape) + (int)getpid())')
    why = due()
    check('answers: an unsteady answer is due and told loudly', 'unsteady answer' in why.get('t_far', '') and
          'UNSTEADY t_far' in said[0] and 't_near' not in why, said[0])
    back()
    # the runner's own check: a test that asks other things when it really runs
    back = edit('tests/differential/test_toy.py', "['far 1', 'far 2']", "['far 1'] + (['far 2'] if 'Checks' == type(c).__name__ else ['far 3'])")
    r = tool('run', '--tests', 't_far')
    check('answers: a test that really asks something else than was recorded fails', r.returncode == 1 and 'something else than was recorded' in r.stdout, said[0])
    back()
    back = edit('tests/objects/cli.cpp', '(int)sizeof(Shape));', '(int)sizeof(Shape)); if (getenv("PYTHONDONTWRITEBYTECODE")) fputs("odd", stderr);')
    r = tool('run', '--tests', 't_far', '--force', '--reason', 'its own run')
    check('answers: an answer that differs in the test\'s own run is told loudly', 'UNSTEADY t_far' in r.stdout, said[0])
    back()
    # numbers from a generator that tests share
    r = tool('run', '--tests', 't_again', '--force', '--reason', 'alone')
    check('answers: a test that draws from a generator others share is given the same numbers alone as after them', r.returncode == 0 and '1 of 1 recorded' in r.stdout, said[0])
    # the kept answers have a limit
    kept = ledger.with_name(ledger.name + '.answers')
    for i in range(70):
        p = kept / ('startup-%024d.json' % i)
        p.write_text('{}')
        os.utime(p, (i, i))
    back = edit('src/game/near.cpp', '#include', '// once more\n#include')
    names()
    left = sorted(p.name for p in kept.glob('*-*.json'))
    check('answers: only the last used programs\' answers are kept', len(left) == 60 and 'startup-%024d.json' % 0 not in left and
          'startup-%024d.json' % 69 in left, left)
    back()
    # the change of rule
    old = tmp / 'answers-old.jsonl'
    r = tool('status', ALBW_TEST_LEDGER=str(old))
    sys.path.insert(0, str(HERE))
    import test_ledger
    was = dict(os.environ)
    try:
        os.environ.update({k: v for k, v in env.items() if k.startswith('ALBW_')})
        fps = test_ledger.fingerprints(root, test_ledger.list_tests(root))
    finally:
        os.environ.clear()
        os.environ.update(was)
    old.write_text(''.join(json.dumps({'test': t, 'repo': 'x', 'fingerprint': fps[t], 'result': 'FAIL' if t == 't_far' else 'ok', 'time': 'x',
                                       'commit': 'x'}) + '\n' for t in BODIES if t != 't_stopped'))
    for c in (['init', '-q'], ['-c', 'user.name=x', '-c', 'user.email=x@x', 'commit', '-q', '--allow-empty', '-m', 'x']):
        subprocess.run(['git', '-C', str(root)] + c, check=True, capture_output=True)
    n = len(old.read_text().splitlines())
    r = tool('carry-answers', '--reason', 'the rule', '--dry-run', ALBW_TEST_LEDGER=str(old))
    check('carry-answers: a dry run counts and writes nothing', '7 carried' in r.stdout and '2 its numbers depended' in r.stdout and len(old.read_text().splitlines()) == n, said[0])
    r = tool('carry-answers', ALBW_TEST_LEDGER=str(old))
    check('carry-answers: needs a reason', r.returncode == 2, said[0])
    other = tmp / 'answers-tool'
    shutil.copytree(root / 'tools', other / 'tools')
    subprocess.run([sys.executable, str(other / 'tools/test_ledger.py'), 'carry-answers', '--at', str(root), '--reason', 'the rule'],
                   capture_output=True, env=dict(env, ALBW_TEST_LEDGER=str(old)))
    check('carry-answers: only a pass is carried, and by another checkout\'s tool as by its own', names(ALBW_TEST_LEDGER=str(old)) == {'t_far', 't_stopped', 't_draws', 't_again'}, said[0])
