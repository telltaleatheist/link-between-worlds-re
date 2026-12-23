#!/usr/bin/env python3
"""The test programs a change touches, built from a checkout and not run: tools/merge_check.py's `test-programs` check
(docs/testing.md; ALBW-326).

    python3 tools/test_programs.py --root <checkout> --build <folder> --out <answer.json> [--jobs N] < changed files, one a line

Each test program is built by a function of the test module or helper that runs it (`exe`, `build_cli`, ...), which gives
the compiler its command through subprocess.run or tests/objects/build_cache.py. Here those functions are called with
both replaced: a command is kept instead of run, and nothing else is run either (the compiler's version and pkg-config
aside), so a program's sources and flags are read from the one place that has them. A program is touched when one of its
sources, a file they include (tools/source_closure.py) or the Python file that builds it is among the changed files;
only those are built, through build_cache.cached_build, each stopped at its first error.

The answer: "built" [[program, seconds]], "failed" [[program, what the compiler said]], and "unknown" [[file and
function, why]]: a function that builds something but gave no command here (give it its arguments in CALLS below).
"""
import argparse
import ast
import importlib
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

SOURCE = ('.c', '.cc', '.cpp', '.cxx', '.m', '.mm')
WITH_VALUE = ('-include', '-iquote', '-isystem', '-I', '-D', '-x', '-arch', '-target')
BUILDS = ('native.compiler', 'build_cache.cached_build')
FOLDERS = ('differential', 'objects', 'leaf', 'upstream', 'link', 'arith')   # tests/ folders on the modules' path
# What a function is called with when empty sequences for its arguments don't do: a list of calls, or None for a function
# that builds no file of the repository's.
CALLS = {
    'test_menus.exe': lambda m: [(p,) for p in m.PROGRAMS],
    'test_renderer.exe': lambda m: [(p,) for p in m.PROGRAMS],
    'test_record._exe': lambda m: [lambda _: m._recorder(), lambda _: m._told()],
    'test_datapath._build': lambda m: [m._finder, m._clean],   # the tests that give it its arguments
    'test_coff_rename.build': None,   # an object of the test's own text
}


def builders(root):
    """(file, module, function) of each top-level function that gives a compiler command, the helpers' before the tests':
    a test may put its own in a helper's place as it is imported."""
    files = sorted(root.glob('tests/*/*.py'), key=lambda p: (p.name.startswith('test_'), p.as_posix()))
    for p in files:
        if p.name in ('build_cache.py', 'run_tests.py', 'test_build_cache.py') or p.parent.name not in FOLDERS:
            continue
        for f in ast.parse(p.read_bytes()).body:
            if isinstance(f, ast.FunctionDef) and any(isinstance(n, ast.Call) and ast.unparse(n.func) in BUILDS
                                                      for n in ast.walk(f)):
                yield p.relative_to(root).as_posix(), p.stem, f


class Capture:
    """The compiler commands the modules' own functions give, kept as (program, compiler, units, link flags)."""

    def __init__(self, compiler, made):
        self.compiler, self.made, self.programs = compiler, made, []
        self.real = subprocess.run

    def run(self, cmd, *args, **kw):
        cmd = [str(a) for a in cmd]
        if cmd[0] == 'pkg-config' or cmd[1:] == ['--version']:
            return self.real(cmd, *args, **kw)
        if cmd[0] == self.compiler and '-c' not in cmd:
            self.command(cmd[1:])
        text = kw.get('text') or kw.get('universal_newlines')
        return subprocess.CompletedProcess(cmd, 0, '' if text else b'', '' if text else b'')

    def command(self, words):
        name, sources, flags, link, i = None, [], [], [], 0
        while i < len(words):
            w = words[i]
            if w == '-o':
                name = Path(words[i + 1]).name
                i += 1
            elif w == '-framework':
                link += words[i:i + 2]
                i += 1
            elif w in WITH_VALUE:
                flags += words[i:i + 2]
                i += 1
            elif w.endswith(SOURCE):
                sources.append(w)
            elif w == '-shared' or w.startswith(('-l', '-L', '-Wl,')) or not w.startswith('-'):
                link.append(w)
            else:   # a flag of both steps (-O2, -std, -fsanitize, -pthread)
                flags.append(w)
                link += [w] if w.startswith(('-f', '-pthread', '-m', '--target')) else []
            i += 1
        if name and sources:
            self.cached(None, name, self.compiler, [(s, flags) for s in sources], link)

    def cached(self, out, name, compiler, units, link, jobs=None):
        kept = []
        for source, flags in units:
            if self.made in Path(source).parents:   # a test's own text, gone or written over once its function ends
                to = self.made / 'kept' / ('%d-%s' % (len(self.programs), Path(source).name))
                to.parent.mkdir(exist_ok=True)
                shutil.copyfile(source, to)
                source = to
            kept.append((str(source), list(flags)))
        self.programs.append((name, compiler, kept, list(link)))
        return self.made / name, True


def known_programs(root, build):
    """([(the file that builds it, program, compiler, units, link)], [(function, why it gave no command)])"""
    import build_cache
    import native
    capture = Capture(native.compiler(), build)
    programs, unknown = [], []
    real_build = build_cache.cached_build
    subprocess.run, build_cache.cached_build = capture.run, capture.cached
    try:
        for path, module, f in builders(root):
            what, why, before = '%s.%s' % (module, f.name), 'it gave the compiler no command', len(capture.programs)
            if what in CALLS and CALLS[what] is None:
                continue
            try:
                m = importlib.import_module(module)
                call = getattr(m, f.name)
                required = len(f.args.args) - len(f.args.defaults)
                calls = CALLS[what](m) if what in CALLS else [((),) * required]
            except Exception as e:
                calls, why = [], '%s: %s' % (type(e).__name__, e)
            for one in calls:
                try:
                    one(None) if callable(one) else call(*one)
                except Exception as e:   # what follows the command has no program to load or answer to read
                    why = '%s: %s' % (type(e).__name__, e)
            if len(capture.programs) == before:
                unknown.append((what, why))
            programs += [(path,) + p for p in capture.programs[before:]]
        # The harness's own libraries, which native.build makes in steps of its own
        for name, sources in ((native.lib_name(), native.SOURCES + [(native.HARNESS, [])]),
                              (native.lib_name('albwblocks'), native.BLOCKS)):
            units = [(str(root / s), [*native.COMMON, *flags]) for s, flags in sources]
            programs.append(('tests/differential/native.py', name, native.compiler(), units, ['-shared']))
    finally:
        subprocess.run, build_cache.cached_build = capture.real, real_build
    return programs, unknown


def touched(root, changed, path, units):
    """Whether the program built by `path` from `units` reads a changed file (a changed submodule is all its files)."""
    import source_closure

    def read(rel):
        p = root / rel
        return p.read_bytes() if p.is_file() else None

    files = [s for s, _ in units] + [f[i + 1] for _, f in units for i in range(len(f)) if f[i] == '-include']
    ours = [Path(f).relative_to(root).as_posix() for f in files if root in Path(f).parents]
    if not ours:
        return False
    return any(f in changed or any(f.startswith(c + '/') for c in changed) for f in source_closure.closure(read, ours) + [path])


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--root', required=True)
    ap.add_argument('--build', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--jobs', type=int)
    a = ap.parse_args(argv)
    root, build = Path(a.root).resolve(), Path(a.build).resolve()
    changed = {line.strip() for line in sys.stdin if line.strip()}
    build.mkdir(parents=True, exist_ok=True)
    os.environ['ALBW_TEST_BUILD'] = os.environ['TMPDIR'] = str(build)
    # the checkout's own modules, not those beside this file
    sys.path[:1] = [str(root / 'tests' / d) for d in FOLDERS] + [str(root / 'tools')]
    import build_cache
    programs, unknown = known_programs(root, build)
    answer = {'built': [], 'failed': [], 'unknown': unknown}
    for path, name, compiler, units, link in programs:
        if not touched(root, changed, path, units):
            continue
        version = subprocess.run([compiler, '--version'], capture_output=True, text=True).stdout
        first = '-ferror-limit=1' if 'clang' in version else '-fmax-errors=1'
        start = time.monotonic()
        try:
            build_cache.cached_build(build, name, compiler, [(s, [*f, first]) for s, f in units], link, a.jobs)
            answer['built'].append((name, round(time.monotonic() - start)))
        except RuntimeError as e:
            answer['failed'].append((name, str(e).replace(str(root) + os.sep, '')))
    Path(a.out).write_text(json.dumps(answer))
    return 1 if answer['failed'] else 0


if __name__ == '__main__':
    sys.exit(main())
