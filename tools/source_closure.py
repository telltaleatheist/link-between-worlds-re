"""The files a test's fingerprint covers: the files it lists, and every repo file they reach through a quoted
#include, followed to the end (docs/testing.md, "What a fingerprint covers").

A quoted include is looked for beside the file that includes it, then in each folder of SEARCH, the include paths the
test builds use. One found nowhere is left out here; the runner's guard (tests/differential/run_tests.py) asks the
compiler what each build really read and fails a test whose build read a repo file its fingerprint does not cover,
so a folder missing from SEARCH shows as a failing test, not as a false pass.
"""
import posixpath
import re

SEARCH = ('', 'src', 'src/crt', 'src/platform/audio', 'src/platform/assets', 'src/platform/gfx/texture',
          'src/platform/gfx/combiner', 'tests/native', 'tests/objects', 'tests/link', 'tests/assets',
          'extern/re-setup-kit/include', 'extern/re-setup-kit/third_party')
_INCLUDE = re.compile(rb'^[ \t]*#[ \t]*include[ \t]*"([^"\n]+)"', re.M)
_TEXT = ('.h', '.hpp', '.hh', '.inc', '.c', '.cc', '.cpp', '.cxx', '.mm', '.m')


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
