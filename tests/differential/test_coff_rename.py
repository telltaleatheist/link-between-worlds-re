"""tests/upstream/coff_rename.py: renaming and localizing the symbols of a COFF object with no object tool, as the upstream tests need on
Windows, where llvm-objcopy refuses both. A small source is built for the Windows Itanium target (any host's clang can; no headers
are needed), rewritten, and its symbol table read back."""
import importlib.util
import os
import subprocess
import tempfile
from pathlib import Path

import native
from check import test


def _load(name):   # the helper lives in tests/upstream (not a harness folder): a source of this test only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'upstream', name + '.py')
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


cr = _load('coff_rename')
SOURCE = '''
int a_helper_with_a_long_name(int x) { return x + 1; }
int a_global_constant = 3;
static int private_one(int x) { return x * 3; }
inline int shared_inline(int x) { return x * 2; }
extern int other_function(int);
int the_function(int v) { return a_helper_with_a_long_name(v) + other_function(v) + a_global_constant + private_one(v) + shared_inline(v); }
int g(int v) { return v; }
'''
CLASS_EXTERNAL, CLASS_STATIC = 2, 3


def build(tmp):
    src, obj = Path(tmp) / 'o.cpp', Path(tmp) / 'o.obj'
    src.write_text(SOURCE)
    r = subprocess.run([native.compiler(), '--target=x86_64-pc-windows-itanium', '-O1', '-x', 'c++', '-c', str(src), '-o', str(obj)],
                       capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('the COFF object did not build:\n' + r.stderr[-1500:])
    return obj


@test('coff_rename', sources=['tests/differential/test_coff_rename.py', 'tests/upstream/coff_rename.py'])
def run(c):
    with tempfile.TemporaryDirectory() as tmp:
        obj = build(tmp)
        before = {n: (cls, sec) for n, cls, sec in cr.symbols(obj)}
        c.check(before.get('_Z12the_functioni', (0, 0))[0] == CLASS_EXTERNAL and before['_Z12the_functioni'][1] > 0, 'the function is an external definition')
        c.check(before.get('_Z14other_functioni', (0, 1))[1] == 0, 'the call out is an undefined symbol')
        keep = {'_Z12the_functioni'}
        cr.rewrite(obj, keep, {'_Z12the_functioni': 'albw_up_00100E50', '_Z14other_functioni': 'albw_up_00100F68', '_Z1gi': 'h'})
        after = {n: (cls, sec) for n, cls, sec in cr.symbols(obj)}
        c.check(after.get('albw_up_00100E50', (0, 0)) == (CLASS_EXTERNAL, before['_Z12the_functioni'][1]), 'the function has its new name and is still external')
        c.check('_Z12the_functioni' not in after and '_Z14other_functioni' not in after and '_Z1gi' not in after, 'no old name is left')
        c.check(after.get('albw_up_00100F68', (0, 1))[1] == 0, 'the undefined call is renamed and still undefined')
        c.check(after.get('h', (0, 0))[0] == CLASS_STATIC, 'a new name of 8 characters or fewer is written in place, and the definition, not kept, is static')
        for name in ('_Z25a_helper_with_a_long_namei', 'a_global_constant'):
            c.check(after.get(name, (0, 0))[0] == CLASS_STATIC, '%s is a definition that was not kept, so it is static now' % name)
        c.check(all(cls != CLASS_EXTERNAL or sec == 0 or n == 'albw_up_00100E50' for n, (cls, sec) in after.items()),
                'the only external definition left is the kept function')
        # a second pass over the same object (names now short and long mixed) leaves it readable
        cr.rewrite(obj, {'albw_up_00100E50'}, {})
        c.check({n for n, _, _ in cr.symbols(obj)} == set(after), 'a second rewrite with nothing to rename changes no name')
