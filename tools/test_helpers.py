"""Which of the tests' helpers count for a start-up test (docs/testing.md, "Counting by what a run ran" and "A helper module's set-up"):
tests/objects, read as text and taken apart. tools/test_answers.py uses it for the tests' fingerprints, tools/merge_check.py to name a
module that would count for every test. Nothing here runs the original."""
import ast
import base64
import bisect
import collections
import copy
import hashlib
import json
import re
import struct
import zlib
from pathlib import Path

RUNNERS = {'startup': 'tests/objects/startup_run.py', 'leaf': 'tests/leaf/leaf_run.py'}
START = RUNNERS['startup']
OBJECTS = 'tests/objects/'
C_FILES = ('.h', '.hpp', '.hh', '.inc', '.c', '.cc', '.cpp', '.cxx', '.mm', '.m')


def sha(data):
    return hashlib.sha256(data if isinstance(data, bytes) else data.encode()).hexdigest()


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
                        'max', 'min', 'join', 'split', 'format', 'items', 'keys', 'values', 'encode', 'fromhex', 'str', 'reversed', 'map', 'slice', 'unpack'}
READS = {'Path', 'resolve', 'read_text', 'findall'}   # a file read as a module is imported: `record` notes it, and it counts with the module
CHANGES = {'append', 'extend', 'add', 'update', 'setdefault'}   # what fills a container
FRESH = (ast.List, ast.Dict, ast.Set, ast.ListComp, ast.DictComp, ast.SetComp)
SPECIAL = {'__new__', '__del__', '__setattr__', '__getattr__', '__getattribute__', '__init_subclass__'}   # these run without being called
AFRESH = ('reset', 'close')   # what startup_run.py and the op modules call on each object they made, used or not

# The op modules that count for every start-up test all the same, each with its reason. tools/merge_check.py and `status` name any other.
COUNT_FOR_ALL = {
    'startup_render': 'fresh() in startup_run.py calls its prepare_statics for every case, and the lists of heaps know two of its vtables',
    'startup_make': 'startup_run.py makes its tasks for the thread operations, and its stops know its TASK_SLOTS',
    'read_ahead': 'the state after an operation says what the reader ahead is reading (resource_root in startup_run.py)',
}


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


Part = collections.namedtuple('Part', 'inside when what dump names watch form who hook', defaults=[None])
# A part of a file that counts or not by itself: inside another (its index, or None), when = 'always', 'named' (one of the names
# `what` is read by something counted) or 'kind' (one of the ops `what` is given); watch: (class, function) for a function.
# form = 'function', 'test' (a function @test registers), 'class' (its members are parts), 'whole' (a class that is one part), 'import'
# or 'code'; who: a function's or a class's name, as __qualname__ has it. hook: (addresses, dump, names) of a statement that does nothing
# but put code hooks on (Hooks), else None.

# Code that may read names it does not spell out: such a file is not taken apart. startup_run.py's own use of them (the snapshots,
# which keep whatever there is) is known.
UNFOLLOWED = re.compile(rb'__doc__|__dict__|\b(?:globals|locals|vars|dir|eval|exec)\(')


BY = 2   # the rule `followed` names what counts by; a row of the ledger without a number is from before it had one


class Hooks:
    """The statements at the top level of an op module's constructor that do nothing but put code hooks on:

        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, A, B))
        for at in LIST:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    A hook changes nothing for a run that never came to its addresses, so for a known run such a statement counts as the hooks it
    came to. The addresses must be numbers, constants of the file or sums of those; every other statement counts as it is written."""

    Put = collections.namedtuple('Put', 'at names')   # [(begin, end)], the constants they are worked out from

    def __init__(self, tree, init, properties):
        self.properties = properties
        self.init = init
        nodes = list(ast.walk(init))
        self.args = {a.arg for a in init.args.args}
        self.local = collections.Counter([n.id for n in nodes if isinstance(n, ast.Name) and not isinstance(n.ctx, ast.Load)] +
                                         [a.arg for n in nodes if isinstance(n, ast.arguments) for a in ast.walk(n) if isinstance(a, ast.arg)] +
                                         [n.name for n in nodes if isinstance(n, (ast.FunctionDef, ast.ClassDef, ast.ExceptHandler)) and n is not init])
        imported = collections.Counter((a.asname or a.name, isinstance(n, ast.ImportFrom) and n.module in ('unicorn', 'arm_original') and a.asname in (None, a.name))
                                       for n in ast.walk(tree) if isinstance(n, (ast.Import, ast.ImportFrom)) for a in n.names)
        self.imported = {n for n, _ in imported}
        # the names the file gives once, outside its functions, and that nothing in it gives again
        top, every = {}, collections.Counter()
        for n in ast.walk(tree):
            if isinstance(n, (ast.Global, ast.Nonlocal)):
                every.update(n.names)
            elif isinstance(n, (ast.FunctionDef, ast.ClassDef, ast.ExceptHandler)):
                every[n.name] += 1
        todo = list(tree.body)
        while todo:
            n = todo.pop()
            if isinstance(n, ast.Name) and not isinstance(n.ctx, ast.Load):
                every[n.id] += 1
            if not isinstance(n, (ast.FunctionDef, ast.ClassDef, ast.Lambda)):
                todo += ast.iter_child_nodes(n)
        for n in tree.body:
            if isinstance(n, ast.Assign) and len(n.targets) == 1:
                t = n.targets[0]
                pairs = zip(t.elts, n.value.elts) if isinstance(t, ast.Tuple) and isinstance(n.value, ast.Tuple) and len(t.elts) == len(n.value.elts) else [(t, n.value)]
                top.update({a.id: v for a, v in pairs if isinstance(a, ast.Name)})
        self.top = {x: v for x, v in top.items() if every[x] == 1 and x not in self.imported}
        self.code = 'UC_HOOK_CODE' in self.imported and '*' not in self.imported and not imported['UC_HOOK_CODE', False] and not every['UC_HOOK_CODE'] and not self.local['UC_HOOK_CODE']

    def _value(self, n, used, own=None):
        """A number or a tuple of what the file gives, or None. own: {the loop's variable: its value}."""
        if isinstance(n, ast.Constant):
            return n.value if type(n.value) is int else None
        if isinstance(n, ast.Name):
            if own and n.id in own:
                return own[n.id]
            if n.id in self.local or n.id not in self.top or n.id in used and used[n.id] is None:
                return None
            used[n.id] = None   # while it is worked out: a name given by itself has no value
            v = self._value(self.top[n.id], used)
            used[n.id] = v
            return v
        if isinstance(n, ast.Tuple):
            vs = [self._value(x, used, own) for x in n.elts]
            return None if any(v is None for v in vs) else tuple(vs)
        if isinstance(n, ast.BinOp) and isinstance(n.op, (ast.Add, ast.Sub)):
            a, b = self._value(n.left, used, own), self._value(n.right, used, own)
            if type(a) is type(b) is int:
                return a + b if isinstance(n.op, ast.Add) else a - b
            return a + b if type(a) is type(b) is tuple and isinstance(n.op, ast.Add) else None
        return None

    def of(self, n):
        """(Put, the statement's call without the addresses) of such a statement, else None."""
        var, values, used = None, [None], {}
        if isinstance(n, ast.For):
            if n.orelse or len(n.body) != 1 or not isinstance(n.target, ast.Name) or self._outlives(n.target.id):
                return None
            var, values, n = n.target.id, self._value(n.iter, used), n.body[0]
            if type(values) is not tuple or any(type(v) is not int for v in values):
                return None
        c = self._put(n)
        if not c:
            return None
        at = []
        for v in values:
            a, b = (self._value(x, used, var and {var: v}) for x in c.args[3:])
            if type(a) is not int or type(b) is not int or not 0 <= a <= b < 1 << 32:
                return None
            at.append((a, b))
        call = copy.copy(n.value)
        call.args = [copy.copy(c)]
        call.args[0].args = c.args[:3]
        return self.Put(at, frozenset(used)), call

    def _put(self, n):
        """The `hook_add` of `orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, <a method of self or orig>, None, A, B))`."""
        append = n.value if isinstance(n, ast.Expr) and isinstance(n.value, ast.Call) else None
        c = append.args[0] if append and len(append.args) == 1 and not append.keywords else None
        if not (isinstance(c, ast.Call) and len(c.args) == 5 and not c.keywords and self.code):
            return None
        orig = append.func.value.value.id if ast.unparse(append.func).endswith('.hooks.append') and isinstance(append.func.value.value, ast.Name) else None
        call = c.args[1]
        if orig == 'self' or orig not in self.args or ast.unparse(c.func) != orig + '.uc.hook_add' or ast.unparse(c.args[0]) != 'UC_HOOK_CODE' or \
                not (isinstance(c.args[2], ast.Constant) and c.args[2].value is None) or _of_module(call) not in ('self', orig):
            return None
        # neither is something else by then, and reading what is named runs no code
        return None if self.local[orig] != 1 or self.local['self'] != 1 or {orig, 'self'} & self.imported or {call.attr, 'hooks', 'uc'} & self.properties else c

    def _outlives(self, var):
        """Whether a loop's variable is read in the constructor where no loop over it has just given it."""
        inside = {id(x) for n in ast.walk(self.init) if isinstance(n, ast.For) and isinstance(n.target, ast.Name) and n.target.id == var
                  for y in n.body for x in ast.walk(y)}
        return any(isinstance(x, ast.Name) and x.id == var and isinstance(x.ctx, ast.Load) and id(x) not in inside for x in ast.walk(self.init)) or \
            var in self.args or any(isinstance(x, (ast.Global, ast.Nonlocal)) and var in x.names for x in ast.walk(self.init))


def in_harness(f):
    return f.startswith('tests/native/') or f.startswith('tests/differential/') and not f.startswith('tests/differential/test_')


class Helpers:
    """tests/objects as the start-up tests use it: startup_run.py and the op modules (each has an OPS table). A test's inputs
    give some ops, and only what those can reach counts for it, part by part:

    - in an op() method, a branch `if kind == 'x'` or `if kind in (...)` counts for a test that gives such an op, with the tuple when it is
      asked for by a name that is given once (_table);
    - a function, a constant or a member set to a plain value counts when anything counted names it;
    - an op module whose import and whose object only set their own names and members (a quiet one, class Still) counts when one
      of its ops is given or something counted names it, with the lines that merely name it: the object made from it, its
      dispatch (`if kind in M.OPS: return self.x.op(...)`), and a call that only sets the object's own members again
      (`self.x.reset()`);
    - one that besides puts something in another one's table or object (`orig.life.more.append(...)`) counts when that one does, too;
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
        files = [START] + [OBJECTS + m + '.py' for m in self.ops]
        for f in files:   # and all they import of tests/objects
            files += [x for n in ast.walk(self.tree(f)) if isinstance(n, ast.Import) for a in n.names for x in [OBJECTS + a.name + '.py'] if x not in files and self.read(x) is not None]
        self.properties = {n.name for f in files for n in ast.walk(self.tree(f)) if isinstance(n, ast.FunctionDef) and any(ast.unparse(d) == 'property' for d in n.decorator_list)}
        self.methods = {n.name for f in [START] + [OBJECTS + m + '.py' for m in self.ops] for c in self.tree(f).body if isinstance(c, ast.ClassDef)
                        for n in c.body if isinstance(n, ast.FunctionDef)}
        self.set_outside = None
        self.alone = {}   # an op module -> its functions that run as it is imported, as its object is made, or in a call set apart
        self.adds_to = {}   # an op module -> the others that its import or its constructor puts something in
        nodes = [n for f in [START] + [OBJECTS + m + '.py' for m in self.ops] for n in ast.walk(self.tree(f))]
        sets = collections.Counter(n.attr for n in nodes if isinstance(n, ast.Attribute) and isinstance(n.ctx, ast.Store))
        self.objects = {n.targets[0].attr: _of_module(n.value.func) for n in nodes if isinstance(n, ast.Assign) and isinstance(n.value, ast.Call) and
                        _of_module(n.value.func) in self.ops and _of_module(n.targets[0]) == 'self' and sets[n.targets[0].attr] == 1}
        # self.objects: a member's name -> the op module whose object it is, wherever it is read
        self.loud = {}    # one that is not quiet -> why
        self.quiet = {m for m in self.ops if self._quiet(m) or self._quiet(m, True) and self._told(m)}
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
        self.reached = {}   # file -> what it does to others' names and hooks (_reaches)

    def tree(self, f):
        if f not in self.trees:
            self.trees[f] = without_docs(ast.parse(self.read(f)))
        return self.trees[f]

    def _quiet(self, m, hooks=False):
        """hooks: also when its constructors put code hooks on the emulator."""
        try:
            still = Still(self, OBJECTS + m + '.py', hooks).module()
            self.alone[m], self.adds_to[m] = still.ran, still.adds_to
            self.loud.pop(m, None)
        except NotStill as e:
            self.alone[m], self.adds_to[m], self.loud[m] = set(), set(), str(e)
        return m not in self.loud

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

    def _told(self, m):
        """Whether it is known where a module's constructors put their hooks."""
        if m not in self.hooks:
            self.alone[m], self.adds_to[m], self.loud[m] = set(), set(), 'where its constructor puts its hooks can\'t be told'
        return m in self.hooks

    def for_all(self):
        """{op module: why} of those that count for a test that uses none: one that only runs main."""
        got, _, _, _ = self.counted([], {'main'}, {START + ':run', '@startup_run', '.run'})
        return {m: self.loud.get(m) or 'something every test runs names it' for m in sorted(got)}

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
        made, sets, calls = {}, collections.Counter(), {}   # calls: a member -> what can be called on it and changes only itself
        for n in ast.walk(self.tree(f)):
            if isinstance(n, ast.Assign) and len(n.targets) == 1 and _of_module(n.targets[0]) == 'self' and isinstance(n.value, ast.Call):
                m = _of_module(n.value.func)
                if m in self.quiet and not n.value.keywords and all(map(_plain, n.value.args)):
                    made[n.targets[0].attr] = m
                    calls[n.targets[0].attr] = {x for x in AFRESH if '%s.%s' % (n.value.func.attr, x) in self.alone[m]}
            if isinstance(n, ast.Attribute) and isinstance(n.ctx, ast.Store):
                sets[n.attr] += 1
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
                    me.order.append((f + ': made', made[t.attr]))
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

            def visit_FunctionDef(self, n):
                """`self.x.reset()` is set apart with its place: how many of the statements left come before it."""
                body = []
                for x in n.body:
                    c = x.value if isinstance(x, ast.Expr) else None
                    to = c.func.value if isinstance(c, ast.Call) and isinstance(c.func, ast.Attribute) and not c.args and not c.keywords else None
                    if _of_module(to) == 'self' and sets[to.attr] == 1 and c.func.attr in calls.get(to.attr, ()):
                        me.lines[made[to.attr]].append((f, '%s %d %s' % (n.name, len(body), ast.dump(x)), _names(x, f)))
                        me.order.append((f + ': ' + n.name, made[to.attr]))
                    else:
                        x = self.visit(x)
                        body += [x] if x else []
                n.body = body or [ast.Pass()]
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

    def _kinds(self, test, m, f):
        """The ops a branch's test asks for, or None."""
        if isinstance(test, ast.BoolOp) and isinstance(test.op, ast.And):
            return self._kinds(test.values[0], m, f)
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
            if isinstance(c, ast.Name):
                return self._table(c.id, f)
        return None

    def _table(self, name, f):
        """The ops in a tuple of texts that the file gives a name once, outside its functions, and that nothing can give another value; else
        None. The branch that asks for it names it, so the tuple counts with the branch."""
        if self.set_outside is None:   # what the helpers set in, or may look for by its name in, another object or module
            nodes = [n for g in [START] + [OBJECTS + x + '.py' for x in self.ops] for n in ast.walk(self.tree(g))]
            self.set_outside = {n.attr for n in nodes if isinstance(n, ast.Attribute) and not isinstance(n.ctx, ast.Load)} | \
                {n.value for n in nodes if isinstance(n, ast.Constant) and isinstance(n.value, str)}
        given, tuples = 0, []
        for n in ast.walk(self.tree(f)):
            if isinstance(n, ast.ImportFrom) and any(a.name == '*' for a in n.names):
                return None
            given += name == n.id if isinstance(n, ast.Name) and not isinstance(n.ctx, ast.Load) else \
                name == n.arg if isinstance(n, ast.arg) else name == (n.asname or n.name).split('.')[0] if isinstance(n, ast.alias) else \
                name in n.names if isinstance(n, (ast.Global, ast.Nonlocal)) else \
                name in (getattr(n, 'name', None), getattr(n, 'rest', None))   # a function, a class, a caught error, a `case`
        for n in self.tree(f).body:
            if isinstance(n, ast.Assign) and len(n.targets) == 1 and isinstance(n.targets[0], ast.Name) and n.targets[0].id == name:
                tuples.append(n.value)
        if given != 1 or len(tuples) != 1 or name in self.set_outside or not isinstance(tuples[0], ast.Tuple) or \
                not all(isinstance(e, ast.Constant) and isinstance(e.value, str) for e in tuples[0].elts):
            return None
        return frozenset(e.value for e in tuples[0].elts)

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
            hooks = m and cls and fn.name == '__init__' and not UNFOLLOWED.search(self.read(f))
            statements(fn.body, me, is_op, cls, Hooks(self.tree(f), fn, self.properties) if hooks else None)

        def statements(body, inside, is_op, cls, hooks=None):
            for n in body:
                kinds = self._kinds(n.test, m, f) if is_op and isinstance(n, ast.If) else None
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
                    put = hooks and hooks.of(n)
                    if put:
                        at, call = put
                        parts[-1] = parts[-1]._replace(hook=(at, ast.dump(call), _names(call, f)))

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

    def counted(self, files, words, names=()):
        """What counts for a test: (its op modules, {file: its parts that count}, the names read, the ops given). files: its
        other Python, which counts whole; words: the ops in its inputs; names: what else it reads."""
        names, kinds = set(names), set(words)
        for f in files:
            n, k = self._of_whole(f)
            names |= n
            kinds |= k | _texts(n) & self.every_kind
        got, live = set(), {f: set() for f in self.parts}
        more = True
        while more:
            more = False
            for m, o in self.ops.items():
                if m not in got and (m not in self.quiet or o & kinds or '@' + m in names or self.attrs[m] & names or self.adds_to[m] & got):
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
        unused = [[f, *p.watch] for f, ps in self.parts.items() for i, p in enumerate(ps) if p.watch and i not in live[f] and
                  p.who not in self.alone.get(Path(f).stem, ())]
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

    def _reaches(self, f):
        """What a file may do from outside to what a hook statement stands for (Hooks): (the members it sets, whether it may set one it does
        not spell out, or uses the original's list of hooks otherwise than to append to it, go through it or ask whether it is empty)."""
        if f not in self.reached:
            sets, odd, known = set(), False, set()
            for n in ast.walk(self.tree(f)):   # what holds a use comes before the use
                if isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and n.func.attr == 'append':
                    known.add(id(n.func.value))
                elif isinstance(n, ast.Call):
                    known.add(id(n.func))   # a method of that name
                    if f == START and getattr(n.func, 'id', getattr(n.func, 'attr', None)) in ('set', 'put_back'):   # its snapshots
                        known |= {id(x) for x in n.args}
                elif isinstance(n, ast.For):
                    known.add(id(n.iter))
                elif isinstance(n, ast.UnaryOp) and isinstance(n.op, ast.Not):
                    known.add(id(n.operand))
                if isinstance(n, ast.Attribute):
                    odd = odd or n.attr == 'hooks' and id(n) not in known and (ast.unparse(n.value) != 'self' or f == START and isinstance(n.ctx, ast.Load)) or \
                        n.attr == '__dict__' and f != START and ast.unparse(n.value) != 'self'
                    if not isinstance(n.ctx, ast.Load):
                        sets.add(n.attr)
                elif isinstance(n, ast.Call):
                    name = getattr(n.func, 'id', getattr(n.func, 'attr', None))
                    if name == 'setattr' and len(n.args) == 3 and isinstance(n.args[1], ast.Constant):
                        sets.add(n.args[1].value)
                    elif f != START:   # its snapshots put back what was there
                        odd = odd or name == 'vars' or name == 'setattr' and ast.unparse(n.args[0]) != 'self'
                    odd = odd or name in ('getattr', 'setattr') and ast.unparse(n.args[0]) != 'self' and getattr(n.args[1], 'value', None) == 'hooks'
            self.reached[f] = sets, odd
        return self.reached[f]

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

    def followed(self, files, words, ran, whole, by=BY):
        """What counts for a test whose last run is known: (as text, its op modules), or None when it cannot be told. files: all
        its Python; ran: {'functions': {file: [name]}, 'ops': [...], 'passed': ranges}, as Follow, the recorder and Passed
        noted them; whole(file): a whole file's hash.

        A function counts when it ran, as the test did or as the modules were imported. One that did not run counts only by being
        there (and by its decorators and defaults, when they do something), once something that counts names it: the run came by
        without it, so what is in it changes nothing. All else counts as in `counted`: a value or an import when it is named,
        any other statement outside the functions always. A module whose constructor puts hooks on counts once the run came to one
        of their addresses ('passed'), and a statement there that does nothing but put them on for the addresses the run came to (Hooks).

        by: the rule a result was named by; the first had no such statements."""
        by = by if 'passed' in ran else 1
        passed = unpack_ranges(ran['passed']) if self.hooks or by > 1 else []
        hooked = {m for m, at in self.hooks.items() if any(came_to(passed, *x) for x in at)}
        functions = collections.defaultdict(set, {f: set(n) for f, n in ran['functions'].items()})
        if any(self.read(f) is None for f in functions):
            return None
        parts = {f: self._parts_of(f) for f in sorted(set(files) | set(functions)) if self.read(f) is not None}
        # A function of an op module that ran and is no longer there: nothing if the module does not count (had it counted then, the hash
        # of then would have it), else it cannot be told
        gone = {f: {n for n in functions[f] if self._that_ran(ps, [n]) is None} if f in self.parts and f != START else set() for f, ps in parts.items()}
        did = {f: self._that_ran(ps, functions[f] - gone[f]) if not in_harness(f) else set(range(len(ps))) for f, ps in parts.items() if ps is not None}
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
        reached = [self._reaches(f) for f in parts] if by > 1 else []
        apart = {}   # (file, part) -> the text and the names of a hook statement, for the addresses the run came to
        for f, ps in parts.items() if reached and not any(odd for _, odd in reached) else ():
            for i, p in enumerate(ps or ()):
                if p.hook and not any(p.hook[0].names & sets for sets, _ in reached):
                    came = [x for x in p.hook[0].at if came_to(passed, *x)]
                    apart[f, i] = ('hooks %s %s' % (came, p.hook[1]), p.hook[2]) if came else None
        got, live, there = set(), {f: set() for f in parts}, {f: set() for f in parts}
        more = True
        while more:
            more = False
            for m, o in self.ops.items():
                f = OBJECTS + m + '.py'
                if m not in got and f in parts and (m not in self.quiet or m in hooked or o & kinds or '@' + m in names or self.attrs[m] & names or self.adds_to[m] & got or
                                                    any(not n.endswith('.__init__') and n not in self.alone[m] | gone[f] for n in functions[f])):
                    got.add(m)
                    more = True
                    for _, _, n in self.lines[m]:
                        names |= n
            for f, ps in parts.items():
                if ps is None or f in self.parts and f != START and Path(f).stem not in got:
                    continue
                known = {'@' + Path(f).stem, '"' + Path(f).stem} & names   # what a module holds is only reached through it, or in it
                for i, p in enumerate(ps):
                    if i in live[f] or p.inside is not None and p.inside not in live[f] or apart.get((f, i), p) is None:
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
                    if (f, i) in apart:
                        p = p._replace(names=apart[f, i][1])
                    names |= p.names
                    kinds |= _texts(p.names) & self.every_kind
                    if f in gives:
                        kinds |= {n.split()[0] for n in _texts(p.names) if n.split()}
            if ANY_MEMBER in names and not {'.' + n for n in _texts(names)} <= names:
                names |= {'.' + n for n in _texts(names)}
                more = True
        if any(gone[OBJECTS + m + '.py'] for m in got):
            return None
        out = []
        for f, ps in parts.items():
            m = Path(f).stem if f in self.parts and f != START else None
            if ps is None or in_harness(f):
                out.append([f, whole(f)])
            elif not m or m in got:
                text = [apart[f, i][0] if (f, i) in apart else ps[i].dump if i in live[f] or self._does(ps[i]) else 'there: ' + ps[i].who
                        for i in sorted(live[f] | there[f])]
                out.append([f, sha(json.dumps([text, [sorted(self.ops[m] & kinds), [[g, d] for g, d, _ in self.lines[m]]] if m else []]))])
        nothing = sha(json.dumps([[], []]))   # a file of which nothing counts might as well not be there
        return json.dumps([x for x in out if x[1] != nothing] + [['order', [o for o in self.order if o[1] in got]]]), got

    @staticmethod
    def _does(p):
        """Whether a function's decorators or defaults do something when it is defined (@test only registers it)."""
        return p.form == 'function' and ('Call(' in p.dump or not p.dump.endswith('decorator_list=[])'))


def loud_helpers(read, modules, ops=None, hooks=None):
    """[(op module, why)]: those that count for every start-up test and are not in COUNT_FOR_ALL, and those in it that need not be.
    modules: the names of the files in tests/objects. ops, hooks: as recorded; without them, as the files have them, a constructor's hooks
    taken to be at addresses that can be told."""
    if ops is None:
        ops = {}
        for m in modules:
            values = [n.value for n in ast.parse(read(OBJECTS + m + '.py')).body if isinstance(n, ast.Assign) and ast.unparse(n.targets[0]) == 'OPS']
            if values and OBJECTS + m + '.py' != START:
                ops[m] = [x.value for v in values for x in ast.walk(v) if isinstance(x, ast.Constant) and isinstance(x.value, str)]
        hooks = {m: [] for m in Helpers(read, ops, parts=False).hooking()}
    found = Helpers(read, ops, hooks=hooks).for_all()
    return sorted((m, why) for m, why in found.items() if m not in COUNT_FOR_ALL) + [
        (m, 'it is in COUNT_FOR_ALL and no longer counts for every test: take it off') for m in sorted(COUNT_FOR_ALL) if m in ops and m not in found]


class NotStill(Exception):
    """What code does beyond the module or the object it belongs to."""


class Still:
    """Whether an op module's import, and making an object of it, change nothing but the module's own names and the object's own
    members: then a test that uses neither cannot tell whether they are there. Every statement and every call must be of a kind known
    here, a function or class of tests/objects by what is in it; anything else raises NotStill, with the line. With `hooks` its
    constructors may put code hooks on the emulator too.

    An object nobody uses has only the members its constructor and AFRESH's methods gave it. So a loop over one that they only ever
    set to something empty does nothing, nor does an `if` on it."""

    def __init__(self, helpers, f, hooks=False, making=()):
        self.helpers, self.f, self.hooks, self.making = helpers, f, hooks, making   # making: the classes an object is being made of
        self.adds_to = set()   # the other op modules whose tables or objects it puts something in: it then counts for their tests too
        self.ran = set()   # the file's functions gone through, as __qualname__ has them
        self.of_base = set()   # the methods of a class's bases that making one runs
        self.body = helpers.tree(f).body
        self.classes = {n.name: n for n in self.body if isinstance(n, ast.ClassDef)}
        self.importing = False
        self.cls, self.methods, self.set, self.empty, self.made, self.own = None, {}, set(), set(), {}, set()
        names, fresh, functions = self._scope(self.body)
        elsewhere = {x for n in ast.walk(helpers.tree(f)) if isinstance(n, ast.Global) for x in n.names}   # a function gives these something else
        self.scopes = [(names, fresh - elsewhere, {n: x for n, x in functions.items() if n not in elsewhere})]

    def no(self, n, why=''):
        n = ast.Name(n) if isinstance(n, str) else n
        raise NotStill('line %s: %s%s' % (getattr(n, 'lineno', '?'), ' '.join(ast.unparse(n).split())[:100], why and ' (%s)' % why))

    @staticmethod
    def _scope(body, args=()):
        """(the names set there, those that only ever hold a container made there, the functions there)."""
        nodes = [x for n in body if not isinstance(n, (ast.FunctionDef, ast.ClassDef)) for x in ast.walk(n)]
        values = collections.defaultdict(list)
        for n in nodes:
            if isinstance(n, ast.Assign) and len(n.targets) == 1 and isinstance(n.targets[0], ast.Name):
                values[n.targets[0].id].append(n.value)
        names = collections.Counter(n.id for n in nodes if isinstance(n, ast.Name) and not isinstance(n.ctx, ast.Load))
        names.update({x + (a.asname or a.name).split('.')[0]: 1 for a in nodes if isinstance(a, ast.alias) for x in ('', 'import ')})
        names.update(args)
        fresh = {x for x, vs in values.items() if names[x] == len(vs) and all(map(Still._container, vs))}
        defined = [n.name for n in body if isinstance(n, ast.FunctionDef)]
        functions = {n.name: n for n in body if isinstance(n, ast.FunctionDef) and defined.count(n.name) == 1 and not names[n.name]}
        functions.update({x: vs[0] for x, vs in values.items() if names[x] == 1 and isinstance(vs[0], ast.Lambda)})
        return set(names) | set(defined), fresh, functions

    @staticmethod
    def _container(v):
        return isinstance(v, FRESH) or isinstance(v, ast.Call) and isinstance(v.func, ast.Name) and v.func.id in ('dict', 'list', 'set')

    def _known(self, name, which):
        """What a name is: whether a module imported here (which = 0) or a container made here (1), or its function (2)."""
        for scope in reversed(self.scopes):
            if name in scope[0]:
                return 'import ' + name in scope[0] if which == 0 else name in scope[1] if which == 1 else scope[2].get(name)
        return None

    def module(self):
        self.importing = True
        for n in self.body:
            self.statement(n)
        self.importing = False
        for c in self.classes.values():
            self.one_class(c)
        return self

    def one_class(self, c):
        """Making an object of a class; its AFRESH methods too. One of those that is not still is left out of `ran`, and no call of
        it is set apart."""
        methods = {n.name: n for n in c.body if isinstance(n, ast.FunctionDef)}
        if c.keywords or c.decorator_list or (self.f, c.name) in self.making or SPECIAL & set(methods):
            self.no(c.name, 'a class with a decorator or a special method, or made inside itself')
        if c.bases:   # then making one is making the base's, when nothing of that is put over here but a constructor that calls the base's
            ran = self.another(ast.Call(c.bases[0], [], [])) if len(c.bases) == 1 else self.no(c.name, 'more than one base')
            self.of_base |= {'__init__', *[n.split('.')[1] for n in ran if '.' in n]}
            if self.of_base - {'__init__'} & set(methods):   # the base's constructor would run this one
                self.no(c.name, 'it puts a method over its base\'s')
            if '__init__' in methods:   # what the base sets its members to is not looked at: none is known to be empty
                self.cls, self.methods, self.set, self.empty, self.made, self.own = c, methods, set(), set(), {}, set()
                self.making += (self.f, c.name),
                self.function(methods['__init__'], c.name + '.__init__')
                self.making, self.cls, self.methods = self.making[:-1], None, {}
            return
        self.cls, self.methods = c, methods
        self.making += (self.f, c.name),
        self._members()
        if '__init__' in self.methods:
            self.function(self.methods['__init__'], c.name + '.__init__')
        hooks, self.hooks = self.hooks, False
        for n in AFRESH:
            was, depth = set(self.ran), len(self.scopes)
            try:
                if n in self.methods:
                    self.function(self.methods[n], c.name + '.' + n)
            except NotStill:
                self.ran = was
                del self.scopes[depth:]
            self.hooks = False
        self.hooks, self.making, self.cls, self.methods = hooks, self.making[:-1], None, {}

    def _members(self):
        """self.empty: the members that the methods an unused object can run only ever set to something empty; self.made: those they
        only ever set to what a call gives, with the calls; self.own: those they only ever set to a container made there."""
        seen, todo = set(), ['__init__', *AFRESH]
        while todo:
            name = todo.pop()
            if name in self.methods and name not in seen:
                seen.add(name)
                todo += [n.func.attr for n in ast.walk(self.methods[name]) if isinstance(n, ast.Call) and _of_module(n.func) == 'self']
        nodes = [n for m in seen for n in ast.walk(self.methods[m])]
        values, sets = collections.defaultdict(list), collections.Counter(n.attr for n in nodes if isinstance(n, ast.Attribute) and not isinstance(n.ctx, ast.Load))
        for n in nodes:
            for t in n.targets if isinstance(n, ast.Assign) else ():
                both = isinstance(t, ast.Tuple) and isinstance(n.value, ast.Tuple) and len(t.elts) == len(n.value.elts)
                for x, v in zip(t.elts, n.value.elts) if both else [(t, n.value)]:
                    if _of_module(x) == 'self':
                        values[x.attr].append(v)
        self.set = set(sets)
        values = {a: vs for a, vs in values.items() if len(vs) == sets[a]}
        self.empty = {a for a, vs in values.items() if all(ast.unparse(v) in ('[]', '{}', '()', '0', 'None', 'False', "''") for v in vs)}
        self.made = {a: vs for a, vs in values.items() if all(isinstance(v, ast.Call) for v in vs)}
        self.own = {a for a, vs in values.items() if all(map(self._container, vs))}

    def _nothing(self, n):
        """Whether an expression is empty or false for an object nobody uses."""
        if isinstance(n, ast.BinOp) and isinstance(n.op, ast.Add):
            return self._nothing(n.left) and self._nothing(n.right)
        if isinstance(n, ast.Call) and not n.keywords:
            if isinstance(n.func, ast.Attribute) and n.func.attr in ('items', 'keys', 'values') and not n.args:
                return self._nothing(n.func.value)
            if isinstance(n.func, ast.Name) and n.func.id == 'getattr' and len(n.args) == 3:
                o, a, other = map(ast.unparse, n.args)
                return o == 'self' and a.strip('\'"') in self.empty and other in ('[]', '{}', '()')
        return self.cls is not None and _of_module(n) == 'self' and n.attr in self.empty

    def function(self, fn, name=None):
        """What calling a function does. name: how `ran` has it (None: it is inside another)."""
        if name:
            if name in self.ran:
                return
            self.ran.add(name)
        elif fn in [s[3] for s in self.scopes[1:]]:   # it calls itself
            return
        args = [a.arg for a in ast.walk(fn.args) if isinstance(a, ast.arg)]
        if 'self' in args and (not name or '.' not in name or fn.decorator_list):
            self.no(fn.name, 'its self is something else')
        body = fn.body if isinstance(fn, ast.FunctionDef) else [ast.Return(fn.body)]
        self.scopes.append((*self._scope(body, args), fn))
        importing, self.importing = self.importing, False
        for n in body:
            self.statement(n)
        self.scopes.pop()
        self.importing = importing

    def statement(self, n):
        if isinstance(n, (ast.Import, ast.ImportFrom)) and n.names[0].name != '*' or isinstance(n, (ast.Pass, ast.Global)):
            return
        if isinstance(n, ast.FunctionDef):
            if any(ast.unparse(d) not in ('staticmethod', 'classmethod', 'property', 'contextlib.contextmanager') for d in n.decorator_list):
                self.no(n.name, 'a decorator')
            for x in n.args.defaults + [x for x in n.args.kw_defaults if x]:
                self.value(x)
        elif isinstance(n, ast.ClassDef):
            for x in n.body:
                self.statement(x)
        elif isinstance(n, (ast.Assign, ast.AugAssign, ast.AnnAssign)):
            for t in n.targets if isinstance(n, ast.Assign) else [n.target]:
                self.target(t, n)
            if isinstance(n, ast.AugAssign) and not (isinstance(n.target, ast.Name) and self._known(n.target.id, 1)) and \
                    not (isinstance(n.value, ast.Constant) and isinstance(n.value.value, (int, float))):
                self.no(n, 'it may fill a list or a table of another\'s')
            self.value(n.value)
        elif isinstance(n, (ast.Expr, ast.Return)):
            self.value(n.value)
        elif isinstance(n, (ast.For, ast.If)):
            head = n.iter if isinstance(n, ast.For) else n.test
            if not self._nothing(head):
                if isinstance(n, ast.For):
                    self.target(n.target, n)
                elif self.hooks and self.cls:
                    self.no(n, 'what hooks it puts on depends on something')   # `record` makes one with a stand-in, which must take the way the real one does
                self.value(head)
                for x in n.body:
                    self.statement(x)
            for x in n.orelse:
                self.statement(x)
        else:
            self.no(n)

    def target(self, t, n):
        if isinstance(t, (ast.Tuple, ast.List)):
            for x in t.elts:
                self.target(x, n)
        elif isinstance(t, ast.Subscript) and isinstance(t.value, ast.Name) and self._known(t.value.id, 1):
            self.value(t.slice)
        elif isinstance(t, ast.Subscript) and self._others(t.value):
            self.value(t.slice)
        elif not (isinstance(t, ast.Name) or self.cls and _of_module(t) == 'self'):
            self.no(n, 'it changes what is not its own')

    def _others(self, n):
        """Whether `n` is a table or a list of another op module, `M.TABLE`, or of its object, `orig.x.list`: noted, when nothing of
        that one runs unasked."""
        o = n.value if isinstance(n, ast.Attribute) else None
        m = o.id if isinstance(o, ast.Name) and self._known(o.id, 0) else self.helpers.objects.get(o.attr) if self.cls and _of_module(o) not in (None, 'self') else None
        if m not in self.helpers.ops or any(isinstance(x, ast.FunctionDef) and x.name in AFRESH for x in ast.walk(self.helpers.tree(OBJECTS + m + '.py'))):
            return False
        self.adds_to.add(m)
        return True

    def value(self, n):
        """An expression worked out. A lambda that is only named or kept does nothing yet."""
        if n is None or self._nothing(n):
            return
        if isinstance(n, ast.Lambda):
            return [self.value(x) for x in n.args.defaults + [x for x in n.args.kw_defaults if x]] and None
        if isinstance(n, (ast.Await, ast.Yield, ast.YieldFrom, ast.NamedExpr)):
            self.no(n)
        if isinstance(n, ast.Attribute) and n.attr in self.helpers.properties and not (
                isinstance(n.value, ast.Name) and self._known(n.value.id, 0) or self.cls and _of_module(n) == 'self' and n.attr in self.set):
            self.no(n, 'a property, whose code runs as it is read')
        if self.hooks and self.cls and isinstance(n, (ast.IfExp, ast.Compare, ast.BoolOp)):
            self.no(n, 'what hooks it puts on depends on something')
        if isinstance(n, ast.Call) and not (self.hooks and self.cls and Helpers._hook_call(n)):
            if self.call(n):
                return
        for x in ast.iter_child_nodes(n):
            if isinstance(x, ast.comprehension):
                for y in [x.iter, *x.ifs]:
                    self.value(y)
            elif isinstance(x, ast.keyword):
                self.value(x.value)
            elif isinstance(x, ast.expr):
                self.value(x)

    def call(self, n):
        fn = n.func
        name = fn.id if isinstance(fn, ast.Name) else getattr(fn, 'attr', None)
        mine = self._known(name, 2) if isinstance(fn, ast.Name) else None
        hooks = self.hooks
        if mine is not None:
            self.hooks = False   # `hooking` looks for hooks in the constructors only
            self.function(mine, name if any(mine is x for x in self.body) else None)
            self.hooks = hooks
        elif self._class_of(n):
            self.another(n)
        elif self.cls and _of_module(fn) == 'self' and name in self.methods and name not in self.set:
            self.hooks = False
            self.function(self.methods[name], self.cls.name + '.' + name)
            self.hooks = hooks
        elif self.cls and self.cls.bases and ast.unparse(fn) == 'super().__init__' and self.scopes[-1][-1] is self.methods['__init__'] and not n.keywords:
            for x in n.args:   # the base's was gone through by one_class
                self.value(x)
            return True
        elif name == 'getattr' and isinstance(fn, ast.Name) and self._known(name, 0) is None and len(n.args) == 2 and _of_module(n.args[0]) not in (None, 'self'):
            pass   # as an attribute read by its name
        elif self.cls and name in AFRESH and isinstance(fn, ast.Attribute) and _of_module(fn.value) == 'self' and fn.value.attr in self.made and not n.args:
            for made in self.made[fn.value.attr]:
                self.another(made, name)
        elif isinstance(fn, ast.Attribute) and name in CHANGES and (
                isinstance(fn.value, ast.Name) and self._known(fn.value.id, 1) or self.cls and _of_module(fn.value) == 'self' and fn.value.attr in self.own or
                self._others(fn.value)):
            pass
        elif name in AT_IMPORT and not (isinstance(fn, ast.Attribute) and name in self.helpers.methods) and \
                not (isinstance(fn, ast.Name) and any(name in s[0] and 'import ' + name not in s[0] for s in self.scopes)) or \
                self.importing and name in READS:
            self.hooks = False
            for x in (n.args[:1] if name == 'map' else []) + [k.value for k in n.keywords if k.arg == 'key']:   # a function that runs now
                its = self._known(x.id, 2) if isinstance(x, ast.Name) else x if isinstance(x, ast.Lambda) else None
                if its is not None:
                    self.function(its, x.id if isinstance(x, ast.Name) and any(its is y for y in self.body) else None)
                elif (x.id if isinstance(x, ast.Name) else getattr(x, 'attr', None)) not in AT_IMPORT:
                    self.no(n, 'it calls what it is given')
            self.hooks = hooks
        else:
            self.no(n)

    def _class_of(self, n):
        """(file, class) a call makes an object of: one of this file's, or `M.C` of a module of tests/objects. Else None."""
        if isinstance(n.func, ast.Name):
            return (self.f, self.classes[n.func.id]) if n.func.id in self.classes and not any(n.func.id in s[0] for s in self.scopes) else None
        m = _of_module(n.func)
        named = {a.asname or a.name: a.name for x in self.body if isinstance(x, ast.Import) for a in x.names}
        f = '%s%s.py' % (OBJECTS, named.get(m))
        if m not in named or self.helpers.read(f) is None or not self._known(m, 0):
            return None
        return next(((f, c) for c in self.helpers.tree(f).body if isinstance(c, ast.ClassDef) and c.name == n.func.attr), None)

    def another(self, n, method=None):
        """Making an object of a class; with `method`, a call of that one of AFRESH on it."""
        found = self._class_of(n)
        if not found:
            self.no(n)
        f, c = found
        other = Still(self.helpers, f, self.hooks and Path(f).stem in self.helpers.ops, self.making)
        try:
            other.one_class(c)
        except NotStill as e:
            self.no(n, '%s, %s' % (f, e))
        if method and '%s.%s' % (c.name, method) not in other.ran:
            self.no(n, 'its %s() changes what is not its own' % method)
        self.ran |= other.ran if f == self.f else set()
        self.adds_to |= other.adds_to
        return other.ran | {'base.' + n for n in other.of_base}
