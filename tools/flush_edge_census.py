#!/usr/bin/env python3
"""Every float multiply, divide and narrowing in the game's code, and whether it can land where x86-64 flushes differently.

    python3 tools/flush_edge_census.py [--sites] [--decisions] [file.cpp ...]

SSE's flush-to-zero decides after rounding and the 3DS's VFP before it, so a product whose exact size is under FLT_MIN by
2^-151 or less is FLT_MIN on x86-64 and 0 on the 3DS (docs/arm-arithmetic.md, "Flush to zero after rounding", has the
proofs). Each source is compiled to LLVM's intermediate code with clang, no optimization but the locals made values, and each
operation is one site by its position in the source; a call of albw_vfp_mla, _mls or _nmls is the multiply inside it. The
classes:

  divide     a quotient of two floats is never that close under a power of two
  square     nor is the square of a float
  constant   one operand is a constant whose product with no float is (1 and over, a power of two, and many others)
  range      the operands' sizes, worked out from integers, constants and tables, cannot give so small a product
  helper     the operation inside albw_f32_mul_fz or albw_f32_from_f64, which decide as the VFP does
  open       none of these: it depends on what the caller passes

--sites lists each open site; --decisions follows each open result through sums, products, calls and returns (not through
memory) and lists those that reach a compare that is not with a nonzero constant, a divisor or a read of the float's bits.
Without files: all of src/game, src/crt and src/app, and the sequencer's in src/platform/audio. Needs clang++ and opt of
one LLVM (LLVM_BIN, else Homebrew's llvm, else the path)."""
import argparse
import collections
import concurrent.futures
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import cxx_standard  # noqa: E402

FOLDERS = ('src/game', 'src/crt', 'src/app')
SEQUENCER = ('src/platform/audio/seq_math.cpp', 'src/platform/audio/sequencer.cpp')
INCLUDES = ('src', 'src/crt', 'src/platform/fs', 'src/platform/input', 'src/platform/settings', 'src/platform/audio',
            'src/platform/audio/mixer', 'src/platform/clock', 'src/platform/system', 'src/platform/text')
CLASSES = ('divide', 'square', 'constant', 'range', 'helper', 'open')
HELPERS = ('albw_f32_mul_fz', 'albw_f32_from_f64')
# Functions whose result is their argument, or grows with it: followed to this call's result, not into every caller's.
THROUGH = re.compile(r'f32_canon|f32_mul_fz|4sqrt|4fabs|3vfpEf|held_at_one|3ftzE|^llvm\.(fabs|sqrt|copysign)')
BITS = re.compile(r'f32_bits|bitsOf|floatBits|wordOf')
TO_INT = re.compile(r'to_[su](8|16|32|64)|f2u64|ceilS32')
VFP = re.compile(r'\s+(%\S+) = (?:tail )?call (?:noundef )?float @\w*?albw_vfp_(mla|mls|nmls)\w*'
                 r'\(float (?:noundef )?(\S+), float (?:noundef )?(\S+), float (?:noundef )?(\S+)\)')


def constant(text):
    """The number an operand spells (LLVM writes a float as a decimal or as its double's bits), or None."""
    if text.startswith('0x'):
        return struct.unpack('>d', bytes.fromhex(text[2:].rjust(16, '0')))[0]
    try:
        return float(text)
    except ValueError:
        return None


def edge_partner(c):
    """A 24-bit significand whose product with the float c falls under a power of two by 2^-25 of it or less, or None.
    With |c| of 1 or more there is none that counts: the other operand would be under FLT_MIN, which reads as 0."""
    c = abs(c)
    if not 0 < c < 1:
        return None
    m = int(math.frexp(c)[0] * 2**24)
    lo = max(-(-(2**47 - 2**22) // m), 2**23)
    hi = min((2**47 - 1) // m, 2**24 - 1)
    return lo if lo <= hi else None


# A value's size: a multiple of 2^step; when it is not 0, 2^low or more; 2^high or less.
UNKNOWN = {'float': (-149, -126, 128), 'double': (-1074, -1022, 1024)}
SMALLEST = {'float': -126, 'double': -1022}


def size_of(v):
    v = abs(v)
    if v == 0:
        return (2000, 2000, -2000)   # never a nonzero value
    if not math.isfinite(v):
        return UNKNOWN['double']
    n, d = v.as_integer_ratio()
    step = (n & -n).bit_length() - 1 - (d.bit_length() - 1)
    return (step, math.frexp(v)[1] - 1, math.frexp(v)[1])


def join(sizes):
    return (min(s[0] for s in sizes), min(s[1] for s in sizes), max(s[2] for s in sizes))


class Function:
    def __init__(self, lines, module):
        self.module = module
        self.name = re.search(r'@"?([^"(]+)"?\(', lines[0])[1]
        self.internal = ' internal ' in lines[0]
        self.params = re.findall(r'(%[\w.]+)(?:,|\))', lines[0].split('(', 1)[1])
        self.body, self.raw, self.epoch, self.sizes = {}, {}, {}, {}
        self.uses = collections.defaultdict(list)
        epoch = 0   # moves on where memory may have changed, so two loads with the same address and epoch are one value
        for line in self.expand(lines):
            if re.match(r'\S+:', line):
                epoch += 1
            m = re.match(r'\s+(%\S+) = (.*)$', line)
            text = re.sub(r', !\w+(\.\w+)* !\d+', '', m[2] if m else line.strip())
            if m:
                self.body[m[1]], self.raw[m[1]], self.epoch[m[1]] = text, line, epoch
            for used in set(re.findall(r'%[\w.$"-]+', text)):
                self.uses[used].append((m[1] if m else None, text))
            if re.match(r'(store|call|invoke|tail call|cmpxchg|atomicrmw)', text) and '@llvm.' not in text:
                epoch += 1

    @staticmethod
    def expand(lines):
        """A call of a multiply-accumulate helper as the multiply and the add it is."""
        for i, line in enumerate(lines):
            m = VFP.match(line)
            if not m:
                yield line
                continue
            r, kind, d, a, b = m.groups()
            at = re.search(r'!dbg !\d+', line)[0]
            yield '  %%product%d = fmul float %s, %s, %s' % (i, a, b, at)
            op, x, y = {'mla': ('fadd', d, '%%product%d' % i), 'mls': ('fsub', d, '%%product%d' % i),
                        'nmls': ('fsub', '%%product%d' % i, d)}[kind]
            yield '  %s = %s float %s, %s, %s' % (r, op, x, y, at)

    def same(self, v, depth=0):
        """A key two names share only when they hold the same value."""
        b = self.body.get(v)
        if b is None or depth > 8:
            return v
        if b.startswith('load ') and 'volatile' not in b and 'atomic' not in b:
            return ('load', self.same(re.search(r'ptr ([^\s,]+)', b)[1], depth + 1), self.epoch[v])
        if b.startswith(('getelementptr', 'fmul', 'fadd', 'fsub', 'fneg')):
            return tuple(self.same(x.rstrip(','), depth + 1) if x[0] == '%' else x for x in b.split())
        return v

    def size(self, v, kind, stack=()):
        c = constant(v)
        if c is not None:
            return size_of(c)
        if v not in self.body or v in stack:
            return UNKNOWN[kind]
        if v not in self.sizes:
            self.sizes[v] = self.work_out(v, kind, stack + (v,))
        return self.sizes[v]

    def work_out(self, v, kind, stack):
        b = self.body[v]
        m = re.match(r'(fmul|fdiv|fadd|fsub) (\w+) (\S+), (\S+)$', b)
        if m:
            a, c = self.size(m[3], kind, stack), self.size(m[4], kind, stack)
            if m[1] == 'fmul':
                r = (a[0] + c[0], a[1] + c[1], a[2] + c[2])
            elif m[1] == 'fdiv':
                low = a[1] - c[2]
                r = (low - (24 if kind == 'float' else 53), low, a[2] - c[1])
            else:   # a sum is a multiple of the smaller step, before and after rounding
                step = min(a[0], c[0])
                r = (step, step, max(a[2], c[2]) + 1)
            u = UNKNOWN[kind]
            return (max(r[0], u[0]), max(r[0], r[1], u[1]), min(r[2], u[2]))
        m = re.match(r'[su]itofp (?:nneg )?i(\d+) (\S+) to', b)
        if m:
            wide = re.match(r'[zs]ext (?:nneg )?i(\d+)', self.body.get(m[2], ''))
            return (0, 0, int(wide[1] if wide else m[1]))
        m = re.match(r'(?:fneg|freeze) \w+ (\S+)$', b) or re.search(r'@llvm\.fabs\.f\d+\(\w+ (?:noundef )?(\S+)\)', b)
        if m:
            return self.size(m[1], kind, stack)
        m = re.match(r'fpext float (\S+) to', b)
        if m:
            return self.size(m[1], 'float', stack)
        m = re.match(r'select i1 \S+, \w+ (\S+), \w+ (\S+)$', b)
        if m:
            return join([self.size(m[1], kind, stack), self.size(m[2], kind, stack)])
        if b.startswith('phi '):
            return join([self.size(x, kind, stack) for x in re.findall(r'\[ (\S+),', b)])
        m = re.match(r'load \w+, ptr ([^\s,]+)', b)
        if m:
            p = m[1]
            while self.body.get(p, '').startswith('getelementptr'):
                p = re.search(r'ptr ([^\s,]+),', self.body[p])[1]
            return self.module.tables.get(p, UNKNOWN[kind])
        return UNKNOWN[kind]

    def classify(self, op, kind, a, b):
        if self.helper():
            return 'helper'
        if op == 'fdiv':
            return 'divide'
        if op == 'fptrunc':
            return 'range' if self.size(a, 'double')[1] >= SMALLEST['float'] else 'open'
        for c in (constant(a), constant(b)):
            if c is not None and kind == 'float' and edge_partner(c) is None:
                return 'constant'
        if self.same(a) == self.same(b):
            return 'square'
        return 'range' if self.size(a, kind)[1] + self.size(b, kind)[1] >= SMALLEST[kind] else 'open'

    def helper(self):
        return any(h in self.name for h in HELPERS)


class Module:
    def __init__(self, text):
        lines = text.split('\n')
        self.meta, self.tables, self.functions, body = {}, {}, [], None
        for line in lines:
            m = re.match(r'!(\d+) = (?:distinct )?!(\w+)\((.*)\)', line)
            if m:
                self.meta[m[1]] = (m[2], m[3])
            m = re.match(r'(@\S+) = .*constant .*\[\d+ x float\] \[(.*)\]', line)
            if m:
                values = [constant(x) for x in re.findall(r'float ([^\s,\]]+)', m[2])]
                if values and None not in values:
                    self.tables[m[1]] = join([size_of(x) for x in values])
        for line in lines:
            if line.startswith('define'):
                body = []
            if body is not None:
                body.append(line)
                if line == '}':
                    self.functions.append(Function(body, self))
                    body = None

    def where(self, line):
        """(file, line, column) in the source of an instruction."""
        at = re.search(r'!dbg !(\d+)', line)
        if not at:
            return ('?', 0, 0)
        text = self.meta[at[1]][1]
        row, col = re.search(r'line: (\d+)', text), re.search(r'column: (\d+)', text)
        scope = re.search(r'scope: !(\d+)', text)[1]
        while self.meta[scope][0] != 'DIFile':
            scope = re.search(r'(?:file|scope): !(\d+)', re.sub(r'^.*(file: !\d+)', r'\1', self.meta[scope][1]))[1]
        name = re.search(r'filename: "([^"]*)"', self.meta[scope][1])[1]
        full = os.path.normpath(os.path.join(str(ROOT), name))
        return (os.path.relpath(full, ROOT) if full.startswith(str(ROOT)) else full, int(row[1]), int(col[1]) if col else 0)


def llvm(name):
    for folder in (os.environ.get('LLVM_BIN'), '/opt/homebrew/opt/llvm/bin'):
        if folder and os.path.exists(os.path.join(folder, name)):
            return os.path.join(folder, name)
    found = shutil.which(name)
    if not found:
        sys.exit('flush_edge_census: no %s (set LLVM_BIN to the bin folder of an LLVM)' % name)
    return found


def compile_one(source, out):
    include = [x for d in INCLUDES for x in ('-I', str(ROOT / d))] + ['-I', str(ROOT / 'extern/re-setup-kit/include')]
    if os.path.isdir('/opt/homebrew/include'):
        include += ['-isystem', '/opt/homebrew/include']   # SDL3
    std = 20 if source.startswith('src/app/') else cxx_standard.of_repo(ROOT)
    for cmd in ([llvm('clang++'), '-std=gnu++%d' % std, '-O1', '-Xclang', '-disable-llvm-passes', '-fwrapv',
                 '-ffp-contract=off', '-gline-tables-only', '-gcolumn-info', '-w', '-S', '-emit-llvm', *include,
                 str(ROOT / source), '-o', out + '0'],
                [llvm('opt'), '-passes=function(sroa,instsimplify)', '-S', out + '0', '-o', out]):
        r = subprocess.run(cmd, capture_output=True, text=True, stdin=subprocess.DEVNULL)
        if r.returncode:
            sys.exit('flush_edge_census: %s\n%s' % (source, r.stderr[-1500:]))
    with open(out) as f:
        return Module(f.read())


def modules(sources):
    with tempfile.TemporaryDirectory() as d, concurrent.futures.ThreadPoolExecutor(2) as pool:
        return list(pool.map(lambda t: compile_one(t[1], os.path.join(d, '%d.ll' % t[0])), enumerate(sources)))


def sites(mods):
    """{(file, line, column, operation, type): [(class, function, value)]}, one entry a compiled copy."""
    out = collections.OrderedDict()
    for mod in mods:
        for f in mod.functions:
            if 'albw_vfp_' in f.name:   # its multiply is counted at each call
                continue
            for v, b in f.body.items():
                m = re.match(r'(fmul|fdiv) (\w+) (\S+), (\S+)$', b) or re.match(r'(fptrunc) (double) (\S+) to (float)$', b)
                if m:
                    where = mod.where(f.raw[v])
                    out.setdefault(where + (m[1], m[2]), []).append((f.classify(*m.groups()), f, v))
                elif re.match(r'(fmul|fdiv|fptrunc) ', b):
                    raise ValueError('not read: ' + b)
    return out


def class_of(copies):
    """A site's class: open when any compiled copy is."""
    found = {c for c, _, _ in copies}
    return max(found, key=CLASSES.index)


def call_args(text):
    out, depth, cur = [], 0, ''
    for ch in text[text.index('(', text.index('@')) + 1:]:
        if ch == ')' and depth == 0:
            break
        depth += (ch in '([{') - (ch in ')]}')
        if ch == ',' and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    return [x.split()[-1] if x.split() else '' for x in out + [cur]]


class Flow:
    """Where an open product's result goes, across functions; a store ends the search."""

    def __init__(self, mods):
        self.here, self.anywhere, self.callers = {}, {}, collections.defaultdict(list)
        for mod in mods:
            for f in mod.functions:
                self.here[id(mod), f.name] = f
                self.anywhere.setdefault(f.name, f)
                for v, b in f.body.items():
                    m = re.search(r'call .*?@"?([\w.$]+)"?\(', b)
                    if m:
                        self.callers[id(mod), m[1]].append((f, v))
                        self.callers[m[1]].append((f, v))

    def decisions(self, f0, v0):
        out, seen, work = set(), set(), [(f0, v0)]
        while work:
            f, x = work.pop()
            if (id(f), x) in seen:
                continue
            seen.add((id(f), x))
            for name, b in f.uses[x]:
                if name == x:
                    continue
                here = lambda: '%s:%d' % f.module.where(f.raw.get(name, ''))[:2]   # noqa: E731
                two = re.match(r'(\w+) (?:\w+ )?\w+ (\S+), (\S+)$', b)
                values = [constant(t) for t in two.groups()[1:]] if two else []
                big = any(t is not None and abs(t) > 1e-29 for t in values)
                if b.startswith(('fadd', 'fsub')):
                    if not big:   # a sum with an ordinary constant is the same float either way
                        work.append((f, name))
                elif b.startswith(('fmul', 'fneg', 'phi', 'select', 'fpext', 'fptrunc', 'freeze')):
                    work.append((f, name))
                elif b.startswith('fdiv'):
                    if two[3] == x:
                        out.add(('divisor', here()))
                    work.append((f, name))
                elif b.startswith('fcmp'):
                    if not any(values) and two[2] != two[3]:
                        out.add(('compare', here()))
                elif b.startswith('bitcast'):
                    out.add(('bits', here()))
                elif b.startswith('ret'):
                    work += self.callers[(id(f.module), f.name) if f.internal else f.name]
                elif 'call ' in b:
                    m = re.search(r'@"?([\w.$]+)"?\(', b)
                    if not m or TO_INT.search(m[1]):
                        continue
                    if THROUGH.search(m[1]):
                        work.append((f, name))
                    elif re.search(r'fcmp', m[1]):
                        if not any(constant(q) for q in call_args(b)):
                            out.add(('compare', here()))
                    elif BITS.search(m[1]):
                        out.add(('bits', here()))
                    else:
                        g = self.here.get((id(f.module), m[1])) or self.anywhere.get(m[1])
                        work += [(g, p) for a, p in zip(call_args(b), g.params) if a == x] if g else []
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('files', nargs='*')
    ap.add_argument('--sites', action='store_true')
    ap.add_argument('--decisions', action='store_true')
    args = ap.parse_args()
    sources = args.files or sorted(p.relative_to(ROOT).as_posix() for d in FOLDERS for p in (ROOT / d).rglob('*.cpp')) + list(SEQUENCER)
    mods = modules(sources)
    found = sites(mods)
    table = collections.defaultdict(collections.Counter)
    for where, copies in found.items():
        table[where[0]][class_of(copies)] += 1
    print('%-50s %6s  %s' % ('file', 'sites', '  '.join('%8s' % c for c in CLASSES)))
    total = collections.Counter()
    for name, row in sorted(table.items(), key=lambda t: (-sum(t[1].values()), t[0])):
        print('%-50s %6d  %s' % (name, sum(row.values()), '  '.join('%8d' % row[c] for c in CLASSES)))
        total.update(row)
    print('%-50s %6d  %s' % ('%d sources, sites in %d files' % (len(sources), len(table)), sum(total.values()),
                             '  '.join('%8d' % total[c] for c in CLASSES)))
    still_open = [(w, c) for w, c in sorted(found.items(), key=lambda t: t[0]) if class_of(c) == 'open']
    if args.sites:
        for w, _ in still_open:
            print('open %s:%d:%d %s' % w[:4])
    if args.decisions:
        flow, reach = Flow(mods), 0
        for w, copies in still_open:
            to = set().union(*(flow.decisions(f, v) for c, f, v in copies if c == 'open'))
            reach += bool(to)
            if to:
                print('%s:%d:%d reaches %s' % (w[:3] + (', '.join(sorted('%s %s' % t for t in to)),)))
        print('%d of %d open sites reach a decision' % (reach, len(still_open)))


if __name__ == '__main__':
    main()
