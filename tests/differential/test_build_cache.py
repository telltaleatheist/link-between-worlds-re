"""The test programs' build cache (tests/objects/build_cache.py), on a small program of its own in a scratch folder:
built once, reused while nothing changed, built again when a header, a flag or a source changes, left as it was when a
build fails, and built once when several processes ask for it together.
"""
import os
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
    (build_cache.SETTLE_NS)."""
    Path(path).write_text(text)
    t = time.time_ns() - 10 * 10**9
    os.utime(path, ns=(t, t))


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
