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
then on only those count of the original's side, with the values they read (Follow, Helpers.followed). And it notes which of
the original's code ran (Passed): a stop or a helper's hook at an address the run never came to counts for nothing.
"""
import ast
import base64
import bisect
import collections
import concurrent.futures
import copy
import hashlib
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

try:
    import fcntl   # Windows has none: two runs writing one cache file at once may then lose answers, and ask again
except ImportError:
    fcntl = None

import cxx_standard
from filled_memory import FILLED
import source_closure

RUNNERS = {'startup': 'tests/objects/startup_run.py', 'leaf': 'tests/leaf/leaf_run.py'}
START = RUNNERS['startup']
OBJECTS = 'tests/objects/'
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
C_FILES = ('.h', '.hpp', '.hh', '.inc', '.c', '.cc', '.cpp', '.cxx', '.mm', '.m')
KEPT_PROGRAMS = 60         # the answers of this many programs are kept, the last used
KEPT_LISTS = 3000          # and this many lists of what a test ran
ASK_SECS = 600             # startup_run.OURS_SECS: a case that takes longer fails its test
ASK_AGAIN = 4              # how often an answer that changed is asked for again, to see whether it is steady
RECORD_INSTRUCTIONS = 60_000_000   # of the original, for one test's inputs: past it the test is not recorded
# Variables that say where things are, or how a run is made: what they lead to counts by itself (code.bin, the dump), or
# no answer can depend on it. Any other ALBW_ or LEAF_ variable that is set counts.
PLACES = {'ALBW_CODE_BIN', 'ALBW_DUMP', 'ALBW_WRITE_DIR', 'ALBW_TEST', 'ALBW_TEST_BUILD', 'ALBW_TEST_LEDGER', 'ALBW_TEST_PYTHON',
          'ALBW_TEST_MACHINE_JOBS', 'ALBW_ANSWER_JOBS', 'ALBW_RECORDED', 'ALBW_NO_USER_FOLDERS', 'ALBW_REKIT_DIR'}


def sha(data):
    return hashlib.sha256(data if isinstance(data, bytes) else data.encode()).hexdigest()


def counted_env():
    return {k: v for k, v in sorted(os.environ.items()) if k.startswith(('ALBW_', 'LEAF_')) and k not in PLACES}


# --- which of the original's code a run passed ---

def pack_ranges(ranges):
    """[first word, the one after the last, ...] in order, as a list keeps them."""
    return base64.b64encode(zlib.compress(struct.pack('<%dI' % len(ranges), *[b - a for a, b in zip([0] + ranges, ranges)]), 9)).decode()


def unpack_ranges(text):
    out, at = [], 0
    for (n,) in struct.iter_unpack('<I', zlib.decompress(base64.b64decode(text))):
        at += n
        out.append(at)
    return out


def came_to(ranges, begin, end=None):
    """Whether a run that passed `ranges` ran an instruction at begin to end, as a hook takes them (begin past end: any)."""
    end = begin if end is None else end
    if begin > end:
        return bool(ranges)
    i = bisect.bisect_right(ranges, begin >> 2)
    return i % 2 == 1 or i < len(ranges) and ranges[i] <= end >> 2


# --- the original's side: the Python that can run for a test ---

HARMLESS = {'dict', 'set', 'list', 'bytes', 'bytearray', 'tuple', 'len', 'range', 'Counter', 'deque', 'defaultdict'}
AT_IMPORT = HARMLESS | {'frozenset', 'Struct', 'calcsize', 'pack', 'compile', 'namedtuple', 'sorted', 'zip', 'enumerate', 'sum', 'int', 'float',
                        'max', 'min', 'join', 'split', 'format', 'items', 'keys', 'values', 'encode', 'fromhex', 'str', 'reversed', 'map'}


def without_docs(tree):
    """No docstring left (ast.dump leaves comments and line numbers out by itself)."""
    for n in ast.walk(tree):
        b = getattr(n, 'body', None)
        if isinstance(n, (ast.Module, ast.ClassDef, ast.FunctionDef, ast.AsyncFunctionDef)) and b and isinstance(b[0], ast.Expr) \
                and isinstance(b[0].value, ast.Constant) and isinstance(b[0].value.value, str):
            n.body = b[1:] or [ast.Pass()]
    return tree


def _plain(n):
    """An argument that does nothing as it is worked out: a name, a member, a constant."""
    return isinstance(n, (ast.Name, ast.Constant)) or isinstance(n, ast.Attribute) and _plain(n.value)


def _of_module(n, name=None):
    """M for `M.name`, else None."""
    return n.value.id if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name) and name in (None, n.attr) else None


ANY_MEMBER = 'any member'


def _names(tree, f, cls=None):
    """What code of the file `f` reads, each kind with its own mark: 'f:x' a name, '@x' the same or an import (for modules),
    '.x' a member of any object or something imported by its name, '"x' a text. A getattr of a name worked out makes every
    text a member (ANY_MEMBER); one of the emulator's registers (`A`, unicorn's constants) does not. In a class with no
    base (`cls`, when the tree is a part of one), `self.x` is that class's own: 'f:cls.x'."""
    out = set()
    todo = [(tree, cls)]
    while todo:
        n, cls = todo.pop()
        if isinstance(n, ast.ClassDef):
            cls = None if n.bases or n.keywords else n.name
        todo += [(x, cls) for x in ast.iter_child_nodes(n)]
        if isinstance(n, ast.AugAssign) and isinstance(n.target, (ast.Name, ast.Attribute)):
            t = n.target
            out.add('%s:%s' % (f, t.id) if isinstance(t, ast.Name) else '%s:%s.%s' % (f, cls, t.attr) if cls and _of_module(t) == 'self' else '.' + t.attr)
        elif isinstance(n, ast.Name) and isinstance(n.ctx, ast.Load):
            out |= {'%s:%s' % (f, n.id), '@' + n.id}
        elif isinstance(n, ast.Attribute) and isinstance(n.ctx, ast.Load):
            out.add('%s:%s.%s' % (f, cls, n.attr) if cls and _of_module(n) == 'self' else '.' + n.attr)
        elif isinstance(n, ast.Constant) and isinstance(n.value, str):
            out.add('"' + n.value)
        elif isinstance(n, ast.Import):
            out |= {'@' + a.name.split('.')[0] for a in n.names}
        elif isinstance(n, ast.ImportFrom):
            out |= {'@' + (n.module or '')} | {x + a.name for a in n.names for x in '@.'}
        if isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id in ('getattr', 'hasattr') and len(n.args) > 1:
            if isinstance(n.args[1], ast.Constant):
                out.add('.%s' % n.args[1].value)
            elif not (isinstance(n.args[0], ast.Name) and n.args[0].id == 'A'):
                out.add(ANY_MEMBER)
    return out


def _texts(names):
    return {n[1:] for n in names if n.startswith('"')}


def _gives_ops(tree):
    """Whether code gives an op by a text of its own (not only the `kind` it was given): then a text's first word may be one."""
    return any(isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and n.func.attr == 'op' and n.args and
               not (isinstance(n.args[0], ast.Name) and n.args[0].id == 'kind') for n in ast.walk(tree))


def _pure(v):
    """A value whose working out does nothing else."""
    return not any(isinstance(n, (ast.Await, ast.Yield, ast.YieldFrom, ast.NamedExpr)) or isinstance(n, ast.Call) and
                   (n.func.id if isinstance(n.func, ast.Name) else getattr(n.func, 'attr', None)) not in AT_IMPORT for n in ast.walk(v))


Part = collections.namedtuple('Part', 'inside when what dump names watch form who')
# A part of a file that counts or not by itself: inside another (its index, or None), when = 'always', 'named' (one of the names
# `what` is read by something counted) or 'kind' (one of the ops `what` is given); watch: (class, function) for a function.
# form = 'function', 'test' (a function @test registers), 'class' (its members are parts), 'whole' (a class that is one part), 'import'
# or 'code'; who: a function's or a class's name, as __qualname__ has it.

# Code that may read names it does not spell out: such a file is not taken apart. startup_run.py's own use of them (the snapshots,
# which keep whatever there is) is known.
UNFOLLOWED = re.compile(rb'__doc__|__dict__|\b(?:globals|locals|vars|dir|eval|exec)\(')


def in_harness(f):
    return f.startswith('tests/native/') or f.startswith('tests/differential/') and not f.startswith('tests/differential/test_')


class Helpers:
    """tests/objects as the start-up tests use it: startup_run.py and the op modules (each has an OPS table). A test's inputs
    give some ops, and only what those can reach counts for it, part by part:

    - in an op() method, a branch `if kind == 'x'` or `if kind in (...)` counts for a test that gives such an op;
    - a function, a constant or a member set to a plain value counts when anything counted names it;
    - an op module whose import and whose object only set their own names and members (a quiet one) counts when one of its
      ops is given or something counted names it, with the lines that merely name it: the object made from it and its
      dispatch (`if kind in M.OPS: return self.x.op(...)`);
    - everything else counts for every start-up test.

    A member counts whatever object it is read from. What this leaves out is watched when the test really runs (checked)."""

    def __init__(self, read, ops, follow=False, hooks=None, parts=True):
        """parts: whether the files are taken apart at all. follow: for `followed`: a class with a base is taken apart too, and a member may then be any class's. hooks: {op module:
        [[begin, end]]}, where the constructors that do nothing else put theirs: then those modules are quiet too, for a run that
        came to none of these."""
        self.follow, self.hooks = follow, hooks or {}
        self.read, self.ops = read, {m: set(o) for m, o in ops.items() if read(OBJECTS + m + '.py') is not None}
        self.trees = {}
        self.classes = collections.defaultdict(list)
        for m in self.ops:
            for c in self.tree(OBJECTS + m + '.py').body:
                if isinstance(c, ast.ClassDef):
                    self.classes[c.name].append(c)
        self.quiet = {m for m in self.ops if self._quiet(m) or m in self.hooks and self._quiet(m, True)}
        if not parts:
            return
        self.attrs = collections.defaultdict(set)     # an op module -> how an object made from it is read
        self.order = []                               # the dispatches set apart: (file, op module), in order
        self.lines = collections.defaultdict(list)    # an op module -> the lines set apart for it, in order: (file, dump, names)
        self.parts = {}
        for m in [None] + sorted(self.ops):
            f = OBJECTS + m + '.py' if m else START
            self.parts[f] = self._parts(self._apart(f), m, f)
        self.gives = {f for f in self.parts if _gives_ops(self.tree(f))}
        self.every_kind = set().union(*self.ops.values(), *[p.what for ps in self.parts.values() for p in ps if p.when == 'kind'])
        self.whole = {}
        self.givers = {}
        self.others = {}   # for `followed`: the parts of the other Python files

    def tree(self, f):
        if f not in self.trees:
            self.trees[f] = without_docs(ast.parse(self.read(f)))
        return self.trees[f]

    def _quiet(self, m, hooks=False):
        """hooks: also when its constructors put code hooks on the emulator."""
        body = self.tree(OBJECTS + m + '.py').body
        for n in body:
            if isinstance(n, ast.Assign):
                calls = [x.func for x in ast.walk(n.value) if isinstance(x, ast.Call)]
                if not all(isinstance(t, (ast.Name, ast.Tuple)) for t in n.targets) or \
                        any((f.id if isinstance(f, ast.Name) else getattr(f, 'attr', None)) not in AT_IMPORT for f in calls):
                    return False
            elif not isinstance(n, (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef, ast.Pass)) or \
                    getattr(n, 'decorator_list', None):
                return False
        return all(self._quiet_class(c, (), hooks) for c in body if isinstance(c, ast.ClassDef))

    def _quiet_class(self, c, above, hooks=False):
        if c.bases or c.keywords or c.decorator_list or c.name in above:
            return False
        init = next((n for n in c.body if isinstance(n, ast.FunctionDef) and n.name == '__init__'), None)
        for n in ast.walk(init) if init else ():
            if hooks and self._hook_call(n):
                continue
            if hooks and isinstance(n, (ast.If, ast.IfExp, ast.Compare, ast.BoolOp, ast.While, ast.Try, ast.With)):
                return False   # `record` makes one with a stand-in for the emulator, which must take the way the real one does
            if isinstance(n, ast.Call):
                name = n.func.id if isinstance(n.func, ast.Name) else getattr(n.func, 'attr', None)
                made = self.classes.get(name)
                if name not in (AT_IMPORT if hooks else HARMLESS) and not (made and all(self._quiet_class(x, above + (c.name,), hooks) for x in made)):
                    return False
            elif isinstance(n, (ast.Assign, ast.AugAssign, ast.AnnAssign, ast.Delete)):
                targets = n.targets if isinstance(n, (ast.Assign, ast.Delete)) else [n.target]
                for t in [x for t in targets for x in (t.elts if isinstance(t, ast.Tuple) else [t])]:
                    if not (isinstance(t, ast.Name) or _of_module(t) == 'self'):
                        return False
        return True

    @staticmethod
    def _hook_call(n):
        """`o.uc.hook_add(...)`, or `o.hooks.append(o.uc.hook_add(...))`."""
        if not (isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and _plain(n.func) and not n.keywords):
            return False
        return n.func.attr == 'hook_add' or n.func.attr == 'append' and getattr(n.func.value, 'attr', None) == 'hooks' and \
            len(n.args) == 1 and Helpers._hook_call(n.args[0])

    def _puts_hooks(self, c):
        """Whether making an object of a class puts hooks on, by itself or through one it makes."""
        init = next((n for n in c.body if isinstance(n, ast.FunctionDef) and n.name == '__init__'), None)
        calls = [n.func for n in ast.walk(init) if isinstance(n, ast.Call)] if init else []
        return any(getattr(f, 'attr', None) == 'hook_add' or
                   any(self._puts_hooks(x) for x in self.classes.get(f.id if isinstance(f, ast.Name) else getattr(f, 'attr', None), ())) for f in calls)

    def hooking(self):
        """{op module: [its classes that put hooks on as an object is made]}, of the modules that do nothing else then."""
        return {m: [c.name for c in self.tree(OBJECTS + m + '.py').body if isinstance(c, ast.ClassDef) and self._puts_hooks(c)]
                for m in self.ops if m not in self.quiet and self._quiet(m, True)}

    def _source_list(self, v, known):
        """A list of repo files a build compiles or a test names: our side's, which the answers count."""
        if isinstance(v, (ast.List, ast.Tuple)):
            return all(isinstance(e, ast.Constant) and isinstance(e.value, str) and '/' in e.value and
                       e.value.endswith(C_FILES + ('.py',)) for e in v.elts) and bool(v.elts)
        if isinstance(v, ast.BinOp) and isinstance(v.op, ast.Add):
            return self._source_list(v.left, known) and self._source_list(v.right, known)
        return isinstance(v, ast.Name) and v.id in known

    def _apart(self, f):
        me, known = self, set()
        # The objects first: a dispatch is only set apart when it goes to the object made from the same module.
        made = {}
        for n in ast.walk(self.tree(f)):
            if isinstance(n, ast.Assign) and len(n.targets) == 1 and _of_module(n.targets[0]) == 'self' and isinstance(n.value, ast.Call):
                m = _of_module(n.value.func)
                if m in self.quiet and not n.value.keywords and all(map(_plain, n.value.args)):
                    made[n.targets[0].attr] = m
        for c in self.tree(f).body:
            for n in ast.walk(c) if made and isinstance(c, ast.ClassDef) else ():
                if isinstance(n, ast.Assign) and _of_module(n.targets[0]) == 'self' and n.targets[0].attr in made:
                    a = n.targets[0].attr
                    self.attrs[made[a]] |= {'.' + a, '%s:%s.%s' % (f, c.name, a)}

        class Apart(ast.NodeTransformer):
            def visit_Import(self, n):
                if len(n.names) == 1 and n.names[0].name in me.quiet and not n.names[0].asname:
                    return None
                return n

            def visit_Assign(self, n):
                t = n.targets[0]
                if len(n.targets) == 1 and _of_module(t) == 'self' and isinstance(n.value, ast.Call) and made.get(t.attr) and \
                        made[t.attr] == _of_module(n.value.func) and all(map(_plain, n.value.args)) and not n.value.keywords:
                    me.lines[made[t.attr]].append((f, ast.dump(n), _names(n, f)))
                    return None
                if len(n.targets) == 1 and isinstance(t, ast.Name) and n in top:
                    if f == START and t.id == 'NOT_PORTED':   # counted by Rule: each address by itself
                        return None
                    if me._source_list(n.value, known):
                        known.add(t.id)
                        return None
                    if t.id == 'OPS' and not me._ops_read_whole(f):   # what a test gives of it counts, in `counted`
                        return None
                return n

            def visit_If(self, n):
                c = n.test
                m = _of_module(c.comparators[0], 'OPS') if isinstance(c, ast.Compare) and len(c.ops) == 1 and \
                    isinstance(c.ops[0], ast.In) and isinstance(c.left, ast.Name) else None
                if m in me.quiet and len(n.body) == 1 and isinstance(n.body[0], ast.Return) and not n.orelse:
                    v = n.body[0].value
                    first = v.elts[0] if isinstance(v, ast.Tuple) and v.elts else v
                    to = first.func if isinstance(first, ast.Call) else None
                    if isinstance(to, ast.Attribute) and to.attr == 'op' and _of_module(to.value) == 'self' and made.get(to.value.attr) == m:
                        me.lines[m].append((f, ast.dump(n), _names(n.body[0], f)))
                        me.order.append((f, m))
                        return None
                return self.generic_visit(n)
        tree = copy.deepcopy(self.tree(f))
        top = tree.body
        return Apart().visit(tree)

    def _ops_read_whole(self, f):
        """Whether a file uses an OPS table otherwise than to ask whether an op is in it, or to make its own from it."""
        asked = set()
        for n in ast.walk(self.tree(f)):
            if isinstance(n, ast.Compare) and all(isinstance(o, (ast.In, ast.NotIn)) for o in n.ops):
                asked |= {id(c) for c in n.comparators}
            elif isinstance(n, ast.Assign) and isinstance(n.targets[0], ast.Name) and n.targets[0].id == 'OPS':
                asked |= {id(c) for c in ast.walk(n.value)}
        return any(isinstance(n.ctx, ast.Load) and id(n) not in asked for n in ast.walk(self.tree(f))
                   if isinstance(n, ast.Name) and n.id == 'OPS' or isinstance(n, ast.Attribute) and n.attr == 'OPS')

    def _kinds(self, test, m):
        """The ops a branch's test asks for, or None."""
        if isinstance(test, ast.BoolOp) and isinstance(test.op, ast.And):
            return self._kinds(test.values[0], m)
        if not (isinstance(test, ast.Compare) and len(test.ops) == 1 and isinstance(test.left, ast.Name) and test.left.id == 'kind'):
            return None
        c = test.comparators[0]
        if isinstance(test.ops[0], ast.Eq) and isinstance(c, ast.Constant) and isinstance(c.value, str):
            return frozenset([c.value])
        if isinstance(test.ops[0], ast.In):
            if isinstance(c, (ast.Tuple, ast.List, ast.Set)) and all(isinstance(e, ast.Constant) and isinstance(e.value, str) for e in c.elts):
                return frozenset(e.value for e in c.elts)
            if isinstance(c, ast.Name) and c.id == 'OPS' and m:
                return frozenset(self.ops[m])
            if _of_module(c, 'OPS') in self.ops:
                return frozenset(self.ops[_of_module(c, 'OPS')])
        return None

    @staticmethod
    def _knows_kind(fn):
        """Whether `kind` is, all through an op(), the op it was given: a parameter, or a line's first word; or a text it is set to."""
        given = [a.arg for a in fn.args.args][1:2] == ['kind']
        for n in ast.walk(fn):
            if isinstance(n, ast.Name) and n.id == 'kind' and not isinstance(n.ctx, ast.Load):
                sets = [a for a in ast.walk(fn) if isinstance(a, ast.Assign) and any(n is x for t in a.targets for x in ast.walk(t))]
                if len(sets) != 1 or len(sets[0].targets) != 1:
                    return False
                t, v = sets[0].targets[0], sets[0].value
                if isinstance(t, ast.Tuple) and t.elts[0] is n and isinstance(v, ast.Call) and isinstance(v.func, ast.Attribute) and \
                        v.func.attr == 'partition' and sets[0] in fn.body and not given:
                    given = True
                    continue
                v = v.elts[0] if isinstance(t, ast.Tuple) and isinstance(v, ast.Tuple) and t.elts[0] is n else v
                if not (isinstance(v, ast.Constant) and isinstance(v.value, str)):
                    return False
        return given

    def _parts(self, tree, m, f):
        """A file's parts, in order. m: its op module's name (None: startup_run.py)."""
        parts = []

        def add(inside, when, what, dumped, named=None, watch=None, cls=None, form='code', who=None):
            cls = None if self.follow else cls
            parts.append(Part(inside, when, frozenset(what), dumped if isinstance(dumped, str) else ast.dump(dumped),
                              _names(dumped, f, cls) if named is None else named, watch, form, who))
            return len(parts) - 1

        def own(names, cls):   # how a definition is read: by its name in its file, and as a member
            return ['.' + n for n in names] + ['%s:%s' % (f, n) for n in names] + ['%s:%s.%s' % (f, cls, n) for n in names if cls]

        def function(fn, inside, cls):
            is_op = fn.name == 'op' and cls and self._knows_kind(fn)
            decorated = any(not (isinstance(d, ast.Name) and d.id in ('staticmethod', 'classmethod', 'property')) for d in fn.decorator_list)
            head = copy.copy(fn)
            head.body = []
            registers = [ast.dump(d.func) for d in fn.decorator_list if isinstance(d, ast.Call)] == ["Name(id='test', ctx=Load())"] and \
                len(fn.decorator_list) == 1 and re.search(rb'^from check import (?:\w+, )*test\b', self.read(f), re.M)
            is_it = {'form': 'test' if registers else 'function', 'who': '%s.%s' % (cls, fn.name) if cls else fn.name}
            if is_op and m:
                me = add(inside, 'kind', self.ops[m], head, watch=(cls, 'op'), **is_it)
            elif decorated and not registers or fn.name.startswith('__'):
                me = add(inside, 'always', (), head, **is_it)
            else:
                me = add(inside, 'named', own([fn.name], cls), head, watch=(cls, fn.name), **is_it)
            statements(fn.body, me, is_op, cls)

        def statements(body, inside, is_op, cls):
            for n in body:
                kinds = self._kinds(n.test, m) if is_op and isinstance(n, ast.If) else None
                if kinds is not None:
                    branch = ast.If(test=n.test, body=n.body, orelse=[])
                    c = None if self.follow else cls
                    named = _names(ast.Module(body=n.body, type_ignores=[]), f, c) | (_names(n.test, f, c) - {'"' + k for k in kinds})
                    add(inside, 'kind', kinds, ('else ' if n.orelse else '') + ast.dump(branch), named)
                    statements(n.orelse, inside, is_op, cls)
                elif isinstance(n, ast.Assign) and len(n.targets) == 1 and _of_module(n.targets[0]) == 'self' and _pure(n.value):
                    add(inside, 'named', own([n.targets[0].attr], cls), n, cls=cls)
                else:
                    add(inside, 'always', (), n, cls=cls)

        def one_by_one(body):   # `a, b = 1, 2` as two values
            for n in body:
                t, v = (n.targets[0], n.value) if isinstance(n, ast.Assign) and len(n.targets) == 1 else (None, None)
                if self.follow and isinstance(t, ast.Tuple) and isinstance(v, ast.Tuple) and len(t.elts) == len(v.elts) and _pure(v) and \
                        all(isinstance(x, ast.Name) for x in t.elts) and not any(isinstance(x, ast.Starred) for x in v.elts):
                    yield from (ast.Assign(targets=[a], value=b) for a, b in zip(t.elts, v.elts))
                else:
                    yield n

        def members(body, inside, cls):
            for n in one_by_one(body):
                if isinstance(n, ast.FunctionDef):
                    function(n, inside, cls)
                elif isinstance(n, ast.ClassDef) and not cls and not (n.bases and not self.follow or n.keywords or n.decorator_list):
                    bases = set().union(*[_names(b, f) for b in n.bases])
                    text = 'class %s%s' % (n.name, ''.join(' ' + ast.dump(b) for b in n.bases))
                    members(n.body, add(inside, 'named', own([n.name], None), text, bases, form='class', who=n.name), n.name)
                elif isinstance(n, ast.ClassDef) and not n.decorator_list and not n.keywords:
                    add(inside, 'named', own([n.name], None), n, form='whole', who='%s.%s' % (cls, n.name) if cls else n.name)
                elif isinstance(n, (ast.Import, ast.ImportFrom)):
                    add(inside, 'always', own([(a.asname or a.name).split('.')[0] for a in n.names], cls), n,
                        form='code' if n.names[0].name == '*' else 'import')
                elif isinstance(n, ast.Assign) and _pure(n.value) and all(
                        isinstance(x, (ast.Name, ast.Tuple, ast.Store)) for t in n.targets for x in ast.walk(t)):
                    add(inside, 'named', own([x.id for t in n.targets for x in ast.walk(t) if isinstance(x, ast.Name)], cls), n)
                else:
                    add(inside, 'always', (), n)
        members(tree.body, None, None)
        return parts

    def _of_whole(self, f):
        """The names in a file that counts whole, and the ops it may give itself."""
        if f not in self.whole:
            names = _names(self.tree(f), f)
            self.whole[f] = names, {n.split()[0] for n in _texts(names) if n.split()} if _gives_ops(self.tree(f)) else set()
        return self.whole[f]

    def counted(self, files, words):
        """What counts for a test: (its op modules, {file: its parts that count}, the names read, the ops given). files: its
        other Python, which counts whole; words: the ops in its inputs."""
        names, kinds = set(), set(words)
        for f in files:
            n, k = self._of_whole(f)
            names |= n
            kinds |= k | _texts(n) & self.every_kind
        got, live = set(), {f: set() for f in self.parts}
        more = True
        while more:
            more = False
            for m, o in self.ops.items():
                if m not in got and (m not in self.quiet or o & kinds or '@' + m in names or self.attrs[m] & names):
                    got.add(m)
                    more = True
                    for _, _, n in self.lines[m]:
                        names |= n
            for f, parts in self.parts.items():
                if f != START and Path(f).stem not in got:
                    continue
                for i, p in enumerate(parts):
                    if i in live[f] or p.inside is not None and p.inside not in live[f]:
                        continue
                    if p.when == 'always' or p.when == 'named' and p.what & names or p.when == 'kind' and p.what & kinds:
                        live[f].add(i)
                        more = True
                        names |= p.names
                        kinds |= _texts(p.names) & self.every_kind
                        if f in self.gives:
                            kinds |= {n.split()[0] for n in _texts(p.names) if n.split()}
            if ANY_MEMBER in names and not {'.' + n for n in _texts(names)} <= names:
                names |= {'.' + n for n in _texts(names)}
                more = True
        return got, live, names, kinds

    def of(self, files, words):
        """(what of the helpers counts for a test, as text; its op modules; what must not run for it: [[file, class, function]] and
        the ops it may give)."""
        got, live, names, kinds = self.counted(files, words)
        out = []
        for f, parts in self.parts.items():
            m = None if f == START else Path(f).stem
            if m and m not in got:
                continue
            out.append([f, [parts[i].dump for i in sorted(live[f])], sorted(self.ops[m] & kinds) if m else [],
                        [[g, d] for g, d, _ in self.lines[m]] if m else []])
        # two op modules may have an op by one name: the first dispatch takes it
        out.append(['order', [o for o in self.order if o[1] in got]])
        unused = [[f, *p.watch] for f, ps in self.parts.items() for i, p in enumerate(ps) if p.watch and i not in live[f]]
        return json.dumps(out), got, unused, sorted(kinds & self.every_kind)

    # --- the same, narrowed to what a run of the test ran ---
    def _parts_of(self, f):
        """The parts of any Python file, or None for one that counts whole."""
        if f in self.parts:
            return self.parts[f]
        if f not in self.others:
            self.others[f] = None
            if in_harness(f) or not UNFOLLOWED.search(self.read(f)):
                known, body = set(), []
                for n in self.tree(f).body:
                    if isinstance(n, ast.Assign) and len(n.targets) == 1 and isinstance(n.targets[0], ast.Name) and \
                            f in RUNNERS.values() and self._source_list(n.value, known):   # what a test module lists, it may read itself
                        known.add(n.targets[0].id)
                    else:
                        body.append(n)
                self.others[f] = self._parts(ast.Module(body=body, type_ignores=[]), None, f)
        return self.others[f]

    def _gives(self, f):
        if f not in self.givers:
            self.givers[f] = _gives_ops(self.tree(f))
        return self.givers[f]

    @staticmethod
    def _that_ran(parts, names):
        """The parts that are, or hold, the functions of these names, or None when one is made in a way this does not follow."""
        out = set()
        for name in names:
            hit = {i for i, p in enumerate(parts) if p.who == name and p.form in ('function', 'test') or
                   p.form == 'whole' and name.startswith(p.who + '.') or
                   name.endswith('<lambda>') and 'Lambda(' in p.dump and (p.form != 'code' or p.inside is None or parts[p.inside].form == 'class')}
            if not hit:
                return None
            out |= hit
        return out

    def followed(self, files, words, ran, whole):
        """What counts for a test whose last run is known: (as text, its op modules), or None when it cannot be told. files: all
        its Python; ran: {'functions': {file: [name]}, 'ops': [...], 'passed': ranges}, as Follow, the recorder and Passed
        noted them; whole(file): a whole file's hash.

        A function counts when it ran, as the test did or as the modules were imported. One that did not run counts only by being
        there (and by its decorators and defaults, when they do something), once something that counts names it: the run came by
        without it, so what is in it changes nothing. All else counts as in `counted`: a value or an import when it is named,
        any other statement outside the functions always. A module whose constructor puts hooks on counts once the run came to one
        of their addresses ('passed')."""
        passed = unpack_ranges(ran['passed']) if self.hooks else []
        hooked = {m for m, at in self.hooks.items() if any(came_to(passed, *x) for x in at)}
        functions = collections.defaultdict(set, {f: set(n) for f, n in ran['functions'].items()})
        if any(self.read(f) is None for f in functions):
            return None
        parts = {f: self._parts_of(f) for f in sorted(set(files) | set(functions)) if self.read(f) is not None}
        did = {f: self._that_ran(ps, functions[f]) if not in_harness(f) else set(range(len(ps))) for f, ps in parts.items() if ps is not None}
        parts.update({f: None for f, d in did.items() if d is None})
        names, kinds = set(), set(words) | set(ran['ops'])
        for f in [f for f, ps in parts.items() if ps is None]:
            if f in self.parts:
                return None
            n, k = self._of_whole(f)
            names |= n
            kinds |= k | _texts(n) & self.every_kind
        gives = self.gives | {f for f, ps in parts.items() if ps is not None and f not in self.parts and self._gives(f)}
        busy = {(f, p.inside) for f, ps in parts.items() for p in ps or () if p.when == 'always' and p.form == 'code' and
                p.inside is not None and ps[p.inside].form == 'class'}   # the classes that do something as they are made
        got, live, there = set(), {f: set() for f in parts}, {f: set() for f in parts}
        more = True
        while more:
            more = False
            for m, o in self.ops.items():
                f = OBJECTS + m + '.py'
                if m not in got and f in parts and (m not in self.quiet or m in hooked or o & kinds or '@' + m in names or self.attrs[m] & names or
                                                    any(not n.endswith('.__init__') for n in functions[f])):
                    got.add(m)
                    more = True
                    for _, _, n in self.lines[m]:
                        names |= n
            for f, ps in parts.items():
                if ps is None or f in self.parts and f != START and Path(f).stem not in got:
                    continue
                known = {'@' + Path(f).stem, '"' + Path(f).stem} & names   # what a module holds is only reached through it, or in it
                for i, p in enumerate(ps):
                    if i in live[f] or p.inside is not None and p.inside not in live[f]:
                        continue
                    read = p.what & names if known or p.inside is not None else {x for x in p.what & names if x[0] != '.'}
                    counts = p.when == 'always' or p.when == 'named' and read or p.when == 'kind' and p.what & kinds or i in did[f]
                    if p.form in ('function', 'test') and i not in did[f]:
                        if counts and i not in there[f]:
                            there[f].add(i)
                            more = True
                            names |= p.names if self._does(p) else set()
                        continue
                    if p.form == 'class':
                        counts = counts or (f, i) in busy or any(n.startswith(p.who + '.') for n in functions[f])
                    elif p.form == 'import':
                        counts = read
                    if not counts:
                        continue
                    live[f].add(i)
                    more = True
                    names |= p.names
                    kinds |= _texts(p.names) & self.every_kind
                    if f in gives:
                        kinds |= {n.split()[0] for n in _texts(p.names) if n.split()}
            if ANY_MEMBER in names and not {'.' + n for n in _texts(names)} <= names:
                names |= {'.' + n for n in _texts(names)}
                more = True
        out = []
        for f, ps in parts.items():
            m = Path(f).stem if f in self.parts and f != START else None
            if ps is None or in_harness(f):
                out.append([f, whole(f)])
            elif not m or m in got:
                text = [ps[i].dump if i in live[f] or self._does(ps[i]) else 'there: ' + ps[i].who for i in sorted(live[f] | there[f])]
                out.append([f, sha(json.dumps([text, [sorted(self.ops[m] & kinds), [[g, d] for g, d, _ in self.lines[m]]] if m else []]))])
        nothing = sha(json.dumps([[], []]))   # a file of which nothing counts might as well not be there
        return json.dumps([x for x in out if x[1] != nothing] + [['order', [o for o in self.order if o[1] in got]]]), got

    @staticmethod
    def _does(p):
        """Whether a function's decorators or defaults do something when it is defined (@test only registers it)."""
        return p.form == 'function' and ('Call(' in p.dump or not p.dump.endswith('decorator_list=[])'))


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

    def followed(self, files, rec, ran):
        """The same, of the functions one run of it ran (Helpers.followed), or None."""
        if not self.helpers:
            return None
        python = {f for f in files if f.endswith('.py')}
        hooks = 'passed' in ran   # a list from before runs noted what they passed: a constructor's hooks count
        if hooks not in self.followers:
            self.followers[hooks] = Helpers(self.read, self.record['ops'], follow=True, hooks=self.record['hooks'] if hooks else None)
        found = self.followers[hooks].followed(python, set(rec['words']), ran, self._whole)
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
            self.reads[rel] = p.read_bytes() if p.is_file() else None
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
        hold them, whole), the compiler and the C++ standard, the processor, the variables that count, code.bin and the dump."""
        files = sorted(self.programs[kind]) + [RUNNERS[kind]] + list(BUILDERS)
        try:
            std = cxx_standard.of_text(self._read('CMakeLists.txt'))
        except ValueError:
            std = 'none'
        parts = [FORMAT, kind, platform.system(), platform.machine(), os.environ.get('CXX', ''), self.version, str(std), counted_env(),
                 self.code, self._dump() if kind == 'startup' else '', [(f, sha(self._read(f) or b'<missing>')) for f in files]]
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

    def followed(self, t, ran):
        """The original's side of a test, of what one run of it ran, or None when that cannot be told."""
        if not self.side:
            self.side = Theirs(self._read, self.record, self.programs)
        rec = self.recorded[t]
        text = self.side.followed(self.files_of(t, self._read), rec, ran)
        return text and sha(json.dumps([FORMAT, counted_env(), self._dump() if any(k == 'startup' for k, _ in rec['inputs']) else '', text]))[:20]

    def ran(self, t):
        """What the checked runner noted of a test's run, with what ran of its files as they were imported, or None."""
        try:
            ran = json.loads((self.folder / ('ran-%s.json' % t)).read_text())
        except (OSError, ValueError):
            return None
        for f in set(self.files_of(t, self._read)) & set(self.record['imported']):
            ran['functions'][f] = sorted(set(ran['functions'].get(f, ())) | set(self.record['imported'][f]))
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
                c.check(not now['ran'], 'it ran what its fingerprint leaves out (tools/test_answers.py, Helpers): %s' % ', '.join(sorted(now['ran'])[:8]))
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
                if rel and not in_harness(rel) and rel != 'tools/test_answers.py':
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
