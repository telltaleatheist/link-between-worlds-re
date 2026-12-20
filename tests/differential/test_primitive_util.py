"""Differential test of the primitive renderer's tables (src/game/graphics/primitive_util.cpp, docs/render-task.md): the
vertex constructor (0x00499094), the quad and cube made once into their tables (0x004989EC, 0x00498700, with their
guards), and the circle, sphere and cylinder (0x004988D4, 0x00498B18, 0x00498E5C) for the counts the renderer gives
(0x004970E8) and others: none, one, negative ones, and more from a fixed seed, each with and without its vertices and
indices. Both sides write into areas filled with 0xCD with room before and after; every byte of them, the guards and
the two tables are compared bit for bit."""
import importlib.util
import os
import random
import struct
import subprocess
import sys

import arm_original
import native
from check import test


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
ROOT = native.ROOT
SRC = ['tests/differential/test_primitive_util.py', 'tests/leaf/leaf_run.py', 'tests/assets/primitive_util_cli.cpp',
       'tests/native/quiet_faults.h', 'src/game/graphics/primitive_util.h', 'src/game/graphics/primitive_util.cpp',
       'src/game/common/mem_copy.h', 'src/game/common/mem_copy.cpp', 'src/crt/arm_int.h', 'src/crt/arm_mathf.h',
       'src/crt/arm_mathf_tables.h', 'src/crt/arm_float.h', 'src/crt/arm_mul_fz.h']
CTOR, QUAD, CUBE, CIRCLE, SPHERE, CYLINDER = 0x00499094, 0x004989EC, 0x00498700, 0x004988D4, 0x00498B18, 0x00498E5C
FUNCTIONS = [(0x00499094, 52), (0x004989EC, 300), (0x00498700, 468), (0x004988D4, 280), (0x00498B18, 836),
             (0x00498E5C, 568)]
GUARDS, QUAD_TABLE, CUBE_TABLE = 0x0070BD28, 0x0074F8B8, 0x0074F948
V = 0x24   # a vertex
# The calls to the C library's guard (0x00498A0C, 0x00498720) are blx with an immediate, whose top four bits are 0xF:
# no condition, though the coverage reads them as one.
WAIVE = [(0x00498A0C, 'held'), (0x00498720, 'held')]


def _span(op, a, b):
    """The vertices (first, end) and index entries (first, end) a step writes, as the original's code computes them."""
    def s32(x):
        return (x + 0x80000000) % 0x100000000 - 0x80000000
    if op == 0:
        return (0, 1), (0, 0)
    if op == 1:
        return (0, 4), (0, 6)
    if op == 2:
        return (0, 8), (0, 36)
    if op == 3:
        return ((0, a + 1) if a > 0 else (a, a + 1)), ((0, 3 * a) if a > 0 else (0, 0))
    if op == 4:
        n = s32(a * b)
        vs = [n, n + 1] + ([0, n - 1] if a > 0 and b > 0 else [])
        idx = []
        if a > 0:
            idx += [0, 3 * a - 1]
            if b - 1 > 0:
                idx += [3 * a + 6 * a * (b - 2) + 6 * a - 1]
            last = 3 * a + 6 * a * (b - 1)
            idx += [last, last + 3 * a - 1]
        return (min(vs), max(vs) + 1), ((min(idx), max(idx) + 1) if idx else (0, 0))
    if op == 5:
        if a > 0:
            return (0, 2 * a + 2), (0, 12 * a)
        return (min(a, 2 * a + 1), max(a, 2 * a + 1) + 1), (0, 0)
    return (0, 0), (0, 0)


def _cases():
    rng = random.Random(0x4988D4)
    cases = []
    flags = [(1, 1), (1, 0), (0, 1), (0, 0)]
    # the constructor; the quad and cube made once, then copied again, with each pointer or none; guards set
    cases.append([(0, 0, 0, 1, 0)])
    for op in (1, 2):
        g = op - 1
        for v, i in flags:
            cases.append([(op, 0, 0, v, i), (op, 0, 0, 1, 1)])
        cases.append([(6, g, 2, 0, 0), (op, 0, 0, 1, 1)])     # a word with its low bit clear that is not 0: not taken
        cases.append([(6, g, 3, 0, 0), (op, 0, 0, 1, 1)])     # its low bit set: the table is never made
        cases.append([(op, 0, 0, 1, 1), (6, g, 0, 0, 0), (op, 0, 0, 1, 1)])   # made again
    cases.append([(1, 0, 0, 1, 1), (2, 0, 0, 1, 1)])
    # the renderer's counts (0x004970E8), then none, one, negative and drawn ones
    for v, i in flags:
        cases += [[(3, 0x10, 0, v, i)], [(3, 0x20, 0, v, i)], [(4, 8, 4, v, i)], [(4, 0x10, 8, v, i)],
                  [(5, 0x10, 0, v, i)], [(5, 0x20, 0, v, i)]]
    for v, i in flags:
        for n in (-3, -2, -1, 0, 1, 2, 3, 5, 7):
            cases += [[(3, n, 0, v, i)], [(5, n, 0, v, i)]]
        for s, st in ((0, 0), (0, 3), (3, 0), (1, 1), (1, 2), (2, 1), (2, 2), (3, 5), (5, 3), (-1, 2), (2, -1),
                      (-2, -2), (-1, 0), (0, -1), (4, -1), (7, 1), (1, 7)):
            cases.append([(4, s, st, v, i)])
    for _ in range(400):
        op = rng.choice([3, 4, 5])
        v, i = rng.choice(flags[:1] * 3 + flags)
        if op == 4:
            cases.append([(4, rng.randrange(-2, 24), rng.randrange(-2, 14), v, i)])
        else:
            cases.append([(op, rng.randrange(-3, 80), 0, v, i)])
    return cases


def _layout(steps):
    """Each area's size and where the tables go in it: room for every write, and a vertex and 8 entries more on each
    side."""
    vlo, vhi, ilo, ihi = 0, 1, 0, 1
    for op, a, b, v, i in steps:
        (vs, ve), (is_, ie) = _span(op, a, b)
        if v:
            vlo, vhi = min(vlo, vs), max(vhi, ve)
        if i and ie > is_:
            ilo, ihi = min(ilo, is_), max(ihi, ie)
    vat, iat = (1 - vlo) * V, (8 - ilo) * 2
    return (vhi - vlo + 2) * V, vat, (ihi - ilo + 16) * 2, iat


def _line(steps):
    vb, vat, ib, iat = _layout(steps)
    parts = ['%x' % x for x in (vb, vat, ib, iat, len(steps))]
    for step in steps:
        parts += ['%x' % (x & 0xFFFFFFFF) for x in step]
    return ' '.join(parts)


def _ours(cases):
    out = native.build_dir()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ('primitive_util_cli.exe' if sys.platform == 'win32' else 'primitive_util_cli')
    cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-Wall', '-I' + str(ROOT / 'src'),
           str(ROOT / 'tests/assets/primitive_util_cli.cpp'), str(ROOT / 'src/game/graphics/primitive_util.cpp'),
           str(ROOT / 'src/game/common/mem_copy.cpp'), '-o', str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('primitive_util_cli did not build:\n' + r.stderr[-2000:])
    lines = ''.join(_line(steps) + '\n' for steps in cases)
    r = subprocess.run([str(exe)], input=lines, capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('primitive_util_cli failed (%d): %s' % (r.returncode, r.stderr[-500:]))
    return [l.split() for l in r.stdout.splitlines()]


def _original(c, cases):
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_CPSR
    o = arm_original.original()
    code = arm_original.code_bin_path().read_bytes()
    seen = {}
    lits = set()
    for a, n in FUNCTIONS:
        lits |= leaf_run.literal_words(a, a + n)[0]

    def hook(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        if w >> 28 != 14:
            f = uc_.reg_read(UC_ARM_REG_CPSR)
            e[1 if leaf_run._cond(w >> 28, bool(f >> 31 & 1), bool(f >> 30 & 1), bool(f >> 29 & 1), bool(f >> 28 & 1)) else 2] += 1
    hooks = [o.uc.hook_add(UC_HOOK_CODE, hook, None, a, a + n - 1) for a, n in FUNCTIONS]
    want = []
    try:
        for steps in cases:
            vb, vat, ib, iat = _layout(steps)
            o.reset_heap()
            pv, pi = o.alloc(vb + 8), o.alloc(ib + 8)
            o.write(pv, b'\xCD' * vb)
            o.write(pi, b'\xCD' * ib)
            o.write(GUARDS, bytes(8))
            o.write(QUAD_TABLE, bytes(0x90))
            o.write(CUBE_TABLE, bytes(0x120))
            for op, a, b, v, i in steps:
                pa, pb = (pv + vat) if v else 0, (pi + iat) if i else 0
                if op == 0:
                    o.call(CTOR, [pa])
                elif op in (1, 2):
                    o.call(QUAD if op == 1 else CUBE, [pa, pb])
                elif op == 3:
                    o.call(CIRCLE, [pa, pb, a & 0xFFFFFFFF])
                elif op == 4:
                    o.call(SPHERE, [pa, pb, a & 0xFFFFFFFF, b & 0xFFFFFFFF])
                elif op == 5:
                    o.call(CYLINDER, [pa, pb, a & 0xFFFFFFFF])
                elif op == 6:
                    o.write(GUARDS + 4 * a, struct.pack('<I', b))
            want.append([o.read(pv, vb).hex(), o.read(pi, ib).hex(),
                         (o.read(GUARDS, 8) + o.read(QUAD_TABLE, 0x90) + o.read(CUBE_TABLE, 0x120)).hex()])
    finally:
        for h in hooks:
            o.uc.hook_del(h)
    missing = []
    for a, n in FUNCTIONS:
        for pc in range(a, a + n, 4):
            if pc in lits:
                continue
            e = seen.get(pc)
            if not e:
                if (pc, 'run') not in WAIVE:
                    missing.append('%08X never ran' % pc)
                continue
            if struct.unpack_from('<I', code, pc - 0x100000)[0] >> 28 != 14:
                if not e[1] and (pc, 'held') not in WAIVE:
                    missing.append('%08X condition never held' % pc)
                if not e[2] and (pc, 'failed') not in WAIVE:
                    missing.append('%08X condition never failed' % pc)
    c.check(not missing, 'primitive_util: not covered: %s' % '; '.join(missing[:24]))
    return want


@test('primitive_util', sources=SRC)
def primitive_util(c):
    cases = _cases()
    want = _original(c, cases)
    got = _ours(cases)
    c.check(len(got) == len(cases), 'primitive_util: ours answered %d of %d' % (len(got), len(cases)))
    names = ['vertices', 'indices', 'guards and tables']
    for k, (steps, w, g) in enumerate(zip(cases, want, got)):
        why = ''
        if len(w) != len(g):
            why = ' %d parts against the original\'s %d;' % (len(g), len(w))
        else:
            for part, (x, y) in enumerate(zip(w, g)):
                if x != y:
                    d = next((j for j in range(min(len(x), len(y))) if x[j] != y[j]), min(len(x), len(y)))
                    why += ' %s differ at byte 0x%x of 0x%x/0x%x (original %s, ours %s);' % (
                        names[part], d // 2, len(x) // 2, len(y) // 2, x[d & ~7:][:16], y[d & ~7:][:16])
        c.check(not why, 'primitive_util case %d (%s):%s' % (k, ' '.join('%d/%d/%d/%d%d' % s for s in steps), why))
