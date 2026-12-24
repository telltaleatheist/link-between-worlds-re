"""The test programs' build cache (tests/objects/build_cache.py), on a small program of its own in a scratch folder:
built once, reused while nothing changed, built again when a header, a flag or a source changes, left as it was when a
build fails, and built once when several processes ask for it together. `build_cache_objects`: the store of objects that all
checkouts share, each way a wrong one could be taken from it. `build_cache_compilers`: how many compilers run at once.
"""
import contextlib
import copy
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import types
from pathlib import Path

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import build_cache  # noqa: E402
import native  # noqa: E402
from check import test  # noqa: E402

SRC = ['tests/objects/build_cache.py']

MAIN = '#include <cstdio>\n#include "value.h"\nint main() { std::printf("%d\\n", VALUE + EXTRA + other()); }\n'
OTHER = 'int other() { return 0; }\n'


def _write(path, text):
    """The file written as if a while ago: one modified in the two seconds before a build counts as modified during it
    (build_cache.SETTLE_NS), and so does one made in the folder of another."""
    Path(path).write_text(text)
    t = time.time_ns() - 10 * 10**9
    os.utime(path, ns=(t, t))
    os.utime(Path(path).parent, ns=(t, t))
    time.sleep(0.06)   # past the clock's coarseness


def _value(exe):
    if not Path(exe).is_file():
        return 'no program'
    r = subprocess.run([str(exe)], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else 'exit %d' % r.returncode


# Several processes ask for the same build at once; each prints whether it built.
_CONCURRENT = '''import sys
sys.path.insert(0, sys.argv[1])
import build_cache
units = [(sys.argv[3] + '/main.cpp', ['-I' + sys.argv[3], '-DEXTRA=0']), (sys.argv[3] + '/other.cpp', [])]
print(build_cache.cached_build(sys.argv[2], 'prog', sys.argv[4], units, [])[1])
'''


@test('build_cache', sources=SRC)
def _build_cache(c):
    cxx = native.compiler()
    with tempfile.TemporaryDirectory() as tmp:
        src, out = Path(tmp) / 'src', Path(tmp) / 'out'
        src.mkdir()
        _write(src / 'main.cpp', MAIN)
        _write(src / 'other.cpp', OTHER)
        _write(src / 'value.h', '#define VALUE 1\nint other();\n')

        def units(extra='0'):
            return [(str(src / 'main.cpp'), ['-I' + str(src), '-DEXTRA=' + extra]), (str(src / 'other.cpp'), [])]

        exe, built = build_cache.cached_build(out, 'prog', cxx, units(), [])
        c.check(built and _value(exe) == '1', 'the first build: built %s, prints %s' % (built, _value(exe)))
        stamp = exe.stat().st_mtime_ns
        exe2, built = build_cache.cached_build(out, 'prog', cxx, units(), [])
        c.check(not built and exe2 == exe and exe.stat().st_mtime_ns == stamp,
                'nothing changed: reused (built %s)' % built)

        # a header no unit names, only the compiler's dependency output
        _write(src / 'value.h', '#define VALUE 2\nint other();\n')
        exe, built = build_cache.cached_build(out, 'prog', cxx, units(), [])
        c.check(built and _value(exe) == '2', 'a header edited: built %s, prints %s' % (built, _value(exe)))

        exe, built = build_cache.cached_build(out, 'prog', cxx, units('5'), [])
        c.check(built and _value(exe) == '7', 'a flag changed: built %s, prints %s' % (built, _value(exe)))
        exe, built = build_cache.cached_build(out, 'prog', cxx, units('5'), [])
        c.check(not built, 'the changed flag again: reused (built %s)' % built)

        _write(src / 'other.cpp', 'int other() { return 10; }\n')
        exe, built = build_cache.cached_build(out, 'prog', cxx, units('5'), [])
        c.check(built and _value(exe) == '17', 'a source edited: built %s, prints %s' % (built, _value(exe)))

        # a failed build raises and leaves the program and its manifest as they were
        manifest = (out / 'prog.manifest').read_text()
        _write(src / 'other.cpp', 'int other() { return }\n')
        try:
            build_cache.cached_build(out, 'prog', cxx, units('5'), [])
            raised = False
        except RuntimeError:
            raised = True
        c.check(raised and _value(exe) == '17' and (out / 'prog.manifest').read_text() == manifest,
                'a failed build: raised %s, the program prints %s' % (raised, _value(exe)))
        c.check(not [p for p in out.iterdir() if p.is_dir()], 'a failed build leaves no work folder')
        c.check(build_cache.cached(out, 'prog', cxx, units('5'), []) is None, 'a failed build: still a miss after')

        # a manifest that names a file gone is a miss
        _write(src / 'other.cpp', 'int other() { return 10; }\n')
        build_cache.cached_build(out, 'prog', cxx, units('5'), [])
        (src / 'value.h').rename(src / 'value2.h')
        c.check(build_cache.cached(out, 'prog', cxx, units('5'), []) is None, 'a header gone: a miss')
        (src / 'value2.h').rename(src / 'value.h')

        # a header edited while the build runs (after the first unit compiles): the program is put in place, built
        # from the old header, with no manifest, and the next call builds again from the new one
        real = build_cache.subprocess
        calls = []

        def run(cmd, *a, **kw):
            r = real.run(cmd, *a, **kw)
            if '-c' in cmd and not calls:
                calls.append(cmd)
                Path(src / 'value.h').write_text('#define VALUE 3\nint other();\n')   # modified now
            return r
        _write(src / 'value.h', '#define VALUE 4\nint other();\n')
        build_cache.subprocess = types.SimpleNamespace(run=run)
        try:
            exe, built = build_cache.cached_build(out, 'prog', cxx, units('5'), [], jobs=1)
        finally:
            build_cache.subprocess = real
        c.check(built and _value(exe) == '19' and not (out / 'prog.manifest').exists(),
                'a header edited during the build: built %s, prints %s, manifest %s'
                % (built, _value(exe), (out / 'prog.manifest').exists()))
        exe, built = build_cache.cached_build(out, 'prog', cxx, units('5'), [])
        c.check(built and _value(exe) == '18', 'after the edit during the build: built %s, prints %s'
                % (built, _value(exe)))

        # four processes at once, on a folder with nothing built: one builds, the others wait and reuse it
        out2 = Path(tmp) / 'out2'
        _write(src / 'value.h', '#define VALUE 2\nint other();\n')
        procs = [subprocess.Popen([sys.executable, '-c', _CONCURRENT, _OBJECTS, str(out2), str(src), cxx],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) for _ in range(4)]
        got = [p.communicate() for p in procs]
        said = sorted(o.strip() for o, _ in got)
        c.check(said == ['False', 'False', 'False', 'True'], 'four at once: %s (%s)' % (said, [e[-300:] for _, e in got]))
        c.check(_value(out2 / 'prog') == '12', 'four at once: prints %s' % _value(out2 / 'prog'))

        # the dependency file's escapes
        deps = build_cache._deps('a.o: a.cpp b\\ c.h \\\n  d$$e.h\n')
        c.check(deps == ['a.cpp', 'b c.h', 'd$e.h'], 'dependency words: %s' % deps)


# A compiler that writes down what it does: a line as each unit's compile begins and one as it ends. What it does besides, before a
# compile or after it, and what it says of itself, are in files of their own, so its own file stays the same one.
_LOGGING = '''#!/bin/sh
log="%(log)s"
[ "$1" = --version ] && cat "$log.version" 2>/dev/null
case " $* " in *" -c "*) ;; *) exec "%(cxx)s" "$@";; esac
echo "begin $$" >> "$log"
[ -f "$log.before" ] && . "$log.before"
"%(cxx)s" "$@"; r=$?
[ -f "$log.after" ] && . "$log.after"
echo "end $$" >> "$log"
exit $r
'''


@contextlib.contextmanager
def _env(**kw):
    was = dict(os.environ)
    os.environ.update(kw)
    try:
        yield
    finally:
        os.environ.clear()
        os.environ.update(was)


class _Checkouts:
    """A small project in two checkouts, and a logging compiler."""

    def __init__(self, tmp):
        self.tmp, self.log, self.cxx = tmp, tmp / 'log', tmp / 'cxx'
        self.real = shutil.which(native.compiler())
        self.compiler()
        for name in ('one', 'two'):
            for d in ('a', 'b', 'c'):
                (tmp / name / d).mkdir(parents=True)
            self.write(name, 'a/main.cpp', '#include <cstdio>\n#include "value.h"\nint other();\nconst char* where();\n'
                       'int main() { where(); std::printf("%d\\n", VALUE + EXTRA + other()); }\n')
            self.write(name, 'a/other.cpp', '#include <value.h>\n#if __has_include("maybe.h")\nint other() { return 100; }\n#else\nint other() { return 0; }\n#endif\n')
            self.write(name, 'a/where.cpp', 'const char* where() { return __FILE__; }\n')
            self.write(name, 'c/value.h', '#define VALUE 1\n')

    def compiler(self, more=''):
        _write(self.cxx, _LOGGING % {'cxx': self.real, 'log': self.log} + more)
        self.cxx.chmod(0o755)

    def also(self, before='', after='', version=''):
        for name, text in (('before', before), ('after', after), ('version', version)):
            f = Path('%s.%s' % (self.log, name))
            f.write_text(text) if text else f.unlink(missing_ok=True)

    def write(self, name, file, text):
        _write(self.tmp / name / file, text)

    def units(self, name, *flags, extra='0'):
        at = self.tmp / name
        flags = ['-I%s/b' % at, '-I%s/c' % at, '-DEXTRA=' + extra, *flags]
        return [(str(at / 'a' / f), flags) for f in ('main.cpp', 'other.cpp', 'where.cpp')]

    def build(self, name, *flags, fresh=True, **kw):
        """(what the program prints, how many units were compiled, the program) of a build in one of them, its build folder new."""
        self.log.write_text('')
        build_cache.ROOT = str(self.tmp / name)
        out = self.tmp / 'out' / name
        if fresh:
            shutil.rmtree(out, ignore_errors=True)
        exe, _ = build_cache.cached_build(out, 'prog', str(self.cxx), self.units(name, *flags, **kw), [])
        return _value(exe), self.log.read_text().count('begin'), exe


@contextlib.contextmanager
def _project():
    root = build_cache.ROOT
    with tempfile.TemporaryDirectory() as tmp, _env(ALBW_TEST_OBJECTS=str(Path(tmp).resolve() / 'store'), ALBW_COMPILER_SLOTS=tmp + '/slots'):
        try:
            yield _Checkouts(Path(tmp).resolve())
        finally:
            build_cache.ROOT = root


@test('build_cache_objects', sources=SRC)
def _objects(c):
    with _project() as p:
        def says(what, got, value, compiled):
            c.check(got[:2] == (value, compiled), '%s: prints %s and compiles %d, not %s and %d' % (what, got[0], got[1], value, compiled))
        first = p.build('one')
        says('the first build', first, '1', 3)
        kept = first[2].read_bytes()
        says('the same again in an empty build folder', p.build('one'), '1', 0)
        c.check(first[2].read_bytes() == kept, 'the program from the store is the same bytes')
        with _env(ALBW_TEST_OBJECTS='off'):
            without = p.build('one')
        says('without the store', without, '1', 3)
        c.check(without[2].read_bytes() == kept, 'the program built without the store is the same bytes')

        # another checkout: all but what asks for its own path
        got = p.build('two')
        says('another checkout', got, '1', 1)
        inputs = build_cache._manifest(str(got[2]) + '.manifest')['inputs']
        two = str(p.tmp / 'two')
        c.check(all(f in inputs for f in (two + '/a/main.cpp', two + '/a/where.cpp', two + '/c/value.h')) and not [f for f in inputs if '/one/' in f],
                'its manifest names its own files: %s' % [f for f in inputs if str(p.tmp) in f])
        c.check(two.encode() in got[2].read_bytes() and str(p.tmp / 'one').encode() not in got[2].read_bytes(), 'and __FILE__ is its own path')
        says('and again', p.build('two'), '1', 0)

        # each thing that decides an object
        says('a flag', p.build('two', extra='5'), '6', 3)
        says('a flag that only counts errors', p.build('two', '-ferror-limit=1'), '1', 0)
        p.write('two', 'c/value.h', '#define VALUE 2\n')
        time.sleep(0.1)
        says('a header', p.build('two'), '2', 2)
        says('the first checkout still has its own', p.build('one'), '1', 0)
        p.write('two', 'a/other.cpp', 'int other() { return 10; }\n')
        time.sleep(0.1)
        says('a source', p.build('two'), '12', 1)
        with _env(MACOSX_DEPLOYMENT_TARGET='26.0'):
            says('a variable the compiler reads', p.build('two'), '12', 3)
        p.also(version='another compiler\n')
        says('what the compiler says it is', p.build('two'), '12', 3)
        p.also()
        p.compiler(more='# another')
        says('the compiler\'s file', p.build('two'), '12', 3)
        p.compiler()
        # a header found first now: by the -I order, beside the file that includes it, or where one was missing
        exe = p.build('one')[2]
        p.write('one', 'b/value.h', '#define VALUE 3\n')
        time.sleep(0.1)
        c.check(build_cache.cached(exe.parent, 'prog', str(p.cxx), p.units('one'), []) is None, 'a header that comes before another: the program is not reused')
        says('a header in a folder before', p.build('one'), '3', 2)
        p.write('one', 'a/value.h', '#define VALUE 4\n')
        time.sleep(0.1)
        says('a header beside the source', p.build('one'), '4', 2)
        exe = p.build('one')[2]
        p.write('one', 'c/maybe.h', '')
        time.sleep(0.1)
        c.check(build_cache.cached(exe.parent, 'prog', str(p.cxx), p.units('one'), []) is None, 'a header asked for that was missing: the program is not reused')
        says('a header asked for that was missing', p.build('one'), '104', 1)
        for f in ('c/maybe.h', 'a/value.h', 'b/value.h'):
            (p.tmp / 'one' / f).unlink()
        time.sleep(0.1)
        says('and with them gone again', p.build('one'), '1', 0)

        # what a listing cannot show is compiled each time
        p.write('one', 'a/other.cpp', '#define WHICH <value.h>\n#include WHICH\nint other() { return 20; }\n')
        time.sleep(0.1)
        p.build('one')
        says('an include by a macro', p.build('one'), '21', 1)
        p.write('one', 'a/other.cpp', 'int other() { return sizeof(__TIME__); }\n')
        time.sleep(0.1)
        p.build('one')
        says('the time', p.build('one'), '10', 1)
        p.write('one', 'a/other.cpp', '#include <value.h>\nint other() { return 30; }\n')
        time.sleep(0.1)
        says('a flag not known', p.build('one', '-pipe'), '31', 3)
        says('and again', p.build('one', '-pipe'), '31', 3)

        # changes while it compiles: nothing kept from it
        def during(what, script, undo, value):
            p.also(before=script)
            for x in list((p.tmp / 'store').rglob('*.o')):   # the lists stay: the files are read before the compile
                x.unlink()
            exe = p.build('one')[2]
            c.check(not (exe.parent / 'prog.manifest').exists(), what + ' while it compiles: no manifest')
            p.also()
            undo()
            time.sleep(0.1)
            got = p.build('one')
            c.check(got[0] == value, '%s while it compiles: afterwards prints %s, not %s' % (what, got[0], value))
        value = p.tmp / 'one' / 'c' / 'value.h'
        during('a header changed', 'echo "#define VALUE 7" > "%s"' % value, lambda: p.write('one', 'c/value.h', '#define VALUE 1\n'), '31')
        during('a header whose time is set back', 'echo "#define VALUE 7" > "%s"; touch -t 202001010000 "%s"' % (value, value),
               lambda: p.write('one', 'c/value.h', '#define VALUE 1\n'), '31')
        early = p.tmp / 'one' / 'b' / 'value.h'
        # it comes only after the compiler looked: what was compiled is without it, and with it there it must not be taken
        p.also(after='echo "#define VALUE 8" > "%s"' % early)
        for x in list((p.tmp / 'store').rglob('*.list')):
            x.unlink()
        with _env(ALBW_COMPILERS='1'):
            p.build('one')
        p.also()
        time.sleep(0.1)
        got = p.build('one')
        c.check(got[0] == '38', 'a header that comes after the compiler looked: afterwards prints %s, not 38' % got[0])
        early.unlink()
        # and after the last compile, so none has read it; without the store, which would have looked before
        p.also(after='[ $(grep -c end "$log") = 2 ] && echo "#define VALUE 8" > "%s"' % early)
        with _env(ALBW_COMPILERS='1', ALBW_TEST_OBJECTS='off'):
            exe = p.build('one')[2]
        p.also()
        c.check(early.exists() and build_cache.cached(exe.parent, 'prog', str(p.cxx), p.units('one'), []) is None,
                'a header that comes after the last compile: the program is not reused')
        early.unlink()

        # an entry that is not whole, or not the one its name says
        time.sleep(0.1)
        p.build('one')
        objects = sorted((p.tmp / 'store').rglob('*.o'))
        for what, spoil in (('cut short', lambda x: x.write_bytes(x.read_bytes()[:-9])), ('empty', lambda x: x.write_bytes(b'')),
                            ('with a byte changed', lambda x: x.write_bytes(x.read_bytes()[:-1] + b'?'))):
            for x in (p.tmp / 'store').rglob('*.o'):
                spoil(x)
            says('objects ' + what, p.build('one'), '31', 3)
            says('objects %s, made again' % what, p.build('one'), '31', 0)
        whole = {x: x.read_bytes() for x in (p.tmp / 'store').rglob('*.o')}
        for x, y in zip(whole, reversed(list(whole))):
            x.write_bytes(whole[y])
        got = p.build('one')
        c.check(got[0] == '31' and got[1] >= 2, 'objects under each other\'s names: prints %s, compiles %d' % got[:2])
        for x in (p.tmp / 'store').rglob('*.list'):
            x.write_bytes(x.read_bytes()[:-2])
        says('lists cut short', p.build('one'), '31', 3)
        c.check(objects and not list((p.tmp / 'store').rglob('*.tmp')), 'nothing half written is left')

        # several builds at once into an empty store
        shutil.rmtree(p.tmp / 'store')
        code = ('import sys\nsys.path.insert(0, sys.argv[1])\nimport build_cache\nbuild_cache.ROOT = sys.argv[2]\n'
                'units = eval(sys.argv[5])\nbuild_cache.cached_build(sys.argv[3], "prog", sys.argv[4], units, [])\n')
        outs = [p.tmp / ('at%d' % i) for i in range(4)]
        procs = [subprocess.Popen([sys.executable, '-c', code, _OBJECTS, str(p.tmp / 'one'), str(o), str(p.cxx), repr(p.units('one'))], stderr=subprocess.PIPE, text=True)
                 for o in outs]
        said = [x.communicate()[1][-300:] for x in procs]
        c.check([_value(o / 'prog') for o in outs] == ['31'] * 4, 'four builds at once: %s' % said)
        says('after them', p.build('one'), '31', 0)

        # the store's limit: the oldest use goes first
        says('another flag', p.build('one', extra='1'), '32', 3)
        old = time.time() - 1000
        for x in (p.tmp / 'store').rglob('*.*'):
            os.utime(x, (old, old))
        says('used now', p.build('one', extra='1'), '32', 0)
        size = sum(x.stat().st_size for x in (p.tmp / 'store').rglob('*.*') if x.stat().st_mtime > old + 500)
        with _env(ALBW_TEST_OBJECTS_GB='%.9f' % (size * 1.7 / 1e9)):
            says('over the limit', p.build('one', extra='2'), '33', 3)
        says('what was used last is still there', p.build('one', extra='2'), '33', 0)
        says('what was used longest ago is not', p.build('one'), '31', 3)


@test('build_cache_compilers', sources=SRC)
def _compilers(c):
    with _project() as p:
        p.also(before='sleep 0.3')

        def most(log):
            now = high = 0
            for line in log.splitlines():
                now += 1 if line.startswith('begin') else -1
                high = max(high, now)
            return high
        code = ('import sys\nsys.path.insert(0, sys.argv[1])\nimport build_cache\n'
                'build_cache.cached_build(sys.argv[2], "prog", sys.argv[3], eval(sys.argv[4]), [])\n')

        def start(i, **env):
            return subprocess.Popen([sys.executable, '-c', code, _OBJECTS, str(p.tmp / ('at%d' % i)), str(p.cxx), repr(p.units('one', extra=str(i)))],
                                    env=dict(os.environ, ALBW_TEST_OBJECTS='off', **env))
        for limit in (2, 5):
            p.log.write_text('')
            procs = [start(i, ALBW_COMPILERS=str(limit)) for i in range(4)]
            codes = [x.wait() for x in procs]
            high = most(p.log.read_text())
            c.check(codes == [0] * 4 and high == limit, 'four builds of three units, at most %d compilers: %d at once' % (limit, high))
            for i in range(4):
                shutil.rmtree(p.tmp / ('at%d' % i))
        # a build that is killed: its compiler keeps its place until it ends, and then it is free
        p.also(before='sleep 1')
        p.log.write_text('')
        one = start(8, ALBW_COMPILERS='1')
        while 'begin' not in p.log.read_text():
            time.sleep(0.02)
        one.send_signal(signal.SIGKILL)
        one.wait()
        two = start(9, ALBW_COMPILERS='1')
        c.check(two.wait(60) == 0, 'a killed build leaves its place free')
        c.check(most(p.log.read_text()) == 1, 'and not before its compiler has ended: %s' % p.log.read_text().split())


@test('build_cache_guard', sources=SRC)
def _guard_told(c):
    import run_tests
    with _project() as p:
        p.build('one')
        was, run = dict(run_tests._guard), subprocess.run
        rel = run_tests._repo_rel
        try:
            run_tests._guard.update(allowed={'a/main.cpp'}, stray=set())
            run_tests._repo_rel = lambda f: os.path.relpath(f, p.tmp / 'one') if str(p.tmp) in str(f) else None
            subprocess.run = run_tests._guarded_run
            compiled = p.build('one')[1]
            stray = set(run_tests._guard['stray'])
        finally:
            subprocess.run, run_tests._repo_rel = run, rel
            run_tests._guard.clear()
            run_tests._guard.update(was)
        c.check(compiled == 0 and stray == {'a/other.cpp', 'a/where.cpp', 'c/value.h'}, 'the files of objects taken from the store are seen as a compile\'s: %s' % stray)
    # The start-up tests copy this module's globals with the test side's state (startup_run.py, _Snapshot): one with no copy raises
    kept = {k: v for k, v in vars(build_cache).items() if not k.startswith('__') and not isinstance(v, (types.ModuleType, types.FunctionType, type))}
    c.check(set(copy.deepcopy(kept)) == set(kept), 'the globals can be copied')
