"""The files a test's fingerprint covers: the files it lists, and every repo file they reach through a quoted
#include or a Python import, followed to the end (docs/testing.md, "What a fingerprint covers").

A quoted include is looked for beside the file that includes it, then in each folder of SEARCH, the include paths the
test builds use. One found nowhere is left out here; the runner's guard (tests/differential/run_tests.py) asks the
compiler what each build really read and fails a test whose build read a repo file its fingerprint does not cover,
so a folder missing from SEARCH shows as a failing test, not as a false pass.

A Python import (import a, from a import b, from . import c, anywhere in the file, read with ast) is looked for beside
the file that imports it, then in each folder of PY_SEARCH, the folders the tests and their helpers put on sys.path
(ALBW-211). A name found in none (the standard library, unicorn) is not a repo file and is left out. A module loaded
by path (importlib.util.spec_from_file_location) is not seen: the test lists that file itself.
"""
import ast
import posixpath
import re

SEARCH = ('', 'src', 'src/crt', 'src/platform/audio', 'src/platform/assets', 'src/platform/gfx/texture',
          'src/platform/gfx/combiner', 'tests/native', 'tests/objects', 'tests/link', 'tests/assets',
          'extern/re-setup-kit/include', 'extern/re-setup-kit/third_party')
_INCLUDE = re.compile(rb'^[ \t]*#[ \t]*include[ \t]*"([^"\n]+)"', re.M)
_TEXT = ('.h', '.hpp', '.hh', '.inc', '.c', '.cc', '.cpp', '.cxx', '.mm', '.m')
PY_SEARCH = ('tools', 'tests/differential', 'tests/objects', 'tests/leaf', 'tests/upstream', 'tests/link', 'tests/arith')


_PARSED = {}   # (folder, content) -> _imports' answer: every test reaches the same helpers


def _imports(data, here):
    """The repo-relative candidate paths of each module a Python file imports: [[path, ...], ...], first found wins."""
    key = (here, data)
    if key not in _PARSED:
        _PARSED[key] = _parse_imports(data, here)
    return _PARSED[key]


def _parse_imports(data, here):
    try:
        tree = ast.parse(data)
    except (SyntaxError, ValueError):
        return []
    out = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            names, bases = [a.name for a in node.names], (here,) + PY_SEARCH
        elif isinstance(node, ast.ImportFrom):
            if node.level:
                base = here
                for _ in range(node.level - 1):
                    base = posixpath.dirname(base)
                bases = (base,)
            else:
                bases = (here,) + PY_SEARCH
            mod = node.module or ''
            names = ([mod] if mod else []) + ['%s.%s' % (mod, a.name) if mod else a.name for a in node.names if a.name != '*']
        else:
            continue
        for name in names:
            rel = name.replace('.', '/')
            out.append([p for base in bases for p in (posixpath.join(base, rel + '.py'),
                                                      posixpath.join(base, rel, '__init__.py'))])
    return out


def _norm(p):
    p = posixpath.normpath(p)
    return None if p.startswith('../') or p == '..' else p


def closure(read, files):
    """The repo-relative paths of `files` and of everything they include, sorted. `read(path)` gives a file's bytes,
    or None when there is no such file."""
    seen, todo, cache = set(), [_norm(f) for f in files], {}

    def get(p):
        if p not in cache:
            cache[p] = read(p)
        return cache[p]

    while todo:
        f = todo.pop()
        if f is None or f in seen:
            continue
        seen.add(f)
        if f.endswith('.py'):
            data = get(f)
            for candidates in (_imports(data, posixpath.dirname(f)) if data else ()):
                p = next((c for c in map(_norm, candidates) if c and get(c) is not None), None)
                if p:
                    todo.append(p)
            continue
        if not f.endswith(_TEXT):
            continue
        data = get(f)
        if not data:
            continue
        here = posixpath.dirname(f)
        for inc in _INCLUDE.findall(data):
            inc = inc.decode('utf-8', 'replace')
            for base in (here,) + SEARCH:
                p = _norm(posixpath.join(base, inc))
                if p and get(p) is not None:
                    todo.append(p)
                    break
    return sorted(seen)
