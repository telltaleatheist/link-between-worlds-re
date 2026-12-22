"""Where x86-64 flushes a tiny product differently from the 3DS, and which of our operations can get there
(docs/arm-arithmetic.md, "Flush to zero after rounding").

flush_edge_host runs the host's own multiply and divide over every significand at that edge, against integers;
flush_edge_vfp compares the VFP's (Unicorn) with the helper and the divide on pairs drawn there; flush_edge_census checks the
classes tools/flush_edge_census.py gives on tests/arith/flush_edge_sites.cpp, whose lines name them."""
import collections
import hashlib
import importlib.util
import random
import re
import struct
import subprocess

import arm_original
import native
from check import float_inputs, test

ROOT = native.ROOT
CLI = 'tests/arith/flush_edge_cli.cpp'
CLI_SRC = [CLI, 'src/crt/arm_mul_fz.h', 'src/crt/arm_float.h']
FIXTURE = 'tests/arith/flush_edge_sites.cpp'
CENSUS = 'tools/flush_edge_census.py'


def _census():
    spec = importlib.util.spec_from_file_location('flush_edge_census', str(ROOT / CENSUS))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def _cli(*args, stdin=None):
    flags = ['-O2', native.std_flag(), '-ffp-contract=off', '-Wall', '-Werror']
    h = hashlib.sha256((native.compiler_version() + ' '.join(flags)).encode())
    for p in CLI_SRC:
        h.update((ROOT / p).read_bytes())
    exe = native.build_dir() / 'flush_edge' / h.hexdigest()[:16] / 'flush_edge_cli'
    if not exe.exists():
        exe.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([native.compiler(), *flags, str(ROOT / CLI), '-o', str(exe)], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('flush_edge_cli did not build:\n' + r.stderr[-2000:])
    r = subprocess.run([str(exe), *args], capture_output=True, text=True, input=stdin)
    return r.returncode, r.stdout.strip().split('\n')


def _bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


@test('flush_edge_host', sources=['tests/differential/test_flush_edge.py', CENSUS, 'tools/cxx_standard.py'] + CLI_SRC)
def host(c):
    for mode in ('products', 'quotients', 'squares'):
        code, lines = _cli(mode)
        c.check(code == 0, '%s: %s' % (mode, lines))
    rng = random.Random(129)
    constants = [_bits(x) for x in (1 / 60, 0.1, 0.5, 0.3, 0.9, 1.0, 60.0, 1 / 32768, 1 / 127, -0.7)] + [0x3F7FFFFF, 0x3F000001]
    constants += [(rng.randrange(100, 127) << 23) | rng.getrandbits(23) for _ in range(28)]
    partner = _census().edge_partner
    code, lines = _cli('constants', *('%08X' % b for b in constants))
    seen = collections.Counter()
    for b, line in zip(constants, lines):
        m = re.match(r'constant (\w+) gap (\d+) ran_as_expected (\d)$', line)
        reach = partner(struct.unpack('<f', struct.pack('<I', b))[0]) is not None
        seen[reach] += 1
        c.check(m and int(m[1], 16) == b and m[3] == '1', line)
        c.check(m and (int(m[2]) > 0) == reach, '%s: the census says %s' % (line, 'it can' if reach else 'it cannot'))
    c.check(code == 0 and len(lines) == len(constants), 'constants: exit %d, %d lines' % (code, len(lines)))
    c.check(min(seen[True], seen[False]) >= 5, 'too few constants of one kind: %s' % seen)


@test('flush_edge_vfp', sources=['tests/differential/test_flush_edge.py'] + CLI_SRC)
def vfp(c):
    o = arm_original.original()
    mul = o.stub([0xEE200A20, 0xEE100A10, 0xE12FFF1E], slot=40)   # vmul.f32 s0, s0, s1; vmov r0, s0; bx lr
    div = o.stub([0xEE800A20, 0xEE100A10, 0xE12FFF1E], slot=41)   # vdiv.f32 s0, s0, s1; vmov r0, s0; bx lr
    rng = random.Random(130)
    pairs, at_edge = [], 0
    for _ in range(3000):
        m1 = rng.randrange((1 << 23) + 1, 1 << 24)
        m2 = min(max(((1 << 47) - 1) // m1 + rng.randrange(-1, 2), 1 << 23), (1 << 24) - 1)
        e = rng.randrange(1, 127)
        pairs.append((rng.getrandbits(1) << 31 | e << 23 | (m1 & 0x7FFFFF), rng.getrandbits(1) << 31 | (127 - e) << 23 | (m2 & 0x7FFFFF)))
        at_edge += 0 < (1 << 47) - m1 * m2 <= 1 << 22
        e = rng.randrange(1, 129)
        pairs.append((e << 23 | (m1 - 1 & 0x7FFFFF), (e + 126) << 23 | (m1 & 0x7FFFFF)))   # the quotient just under FLT_MIN
    pairs += [(e << 23, (128 - e - half) << 23) for e in range(1, 128) for half in (0, 1)]          # FLT_MIN exactly, and half
    ordinary = [b for b in float_inputs(120, 131) if (b & 0x7F800000) != 0x7F800000]
    pairs += [(rng.choice(ordinary), rng.choice(ordinary)) for _ in range(2000)]
    c.check(at_edge > 100, 'only %d products where SSE and the VFP part' % at_edge)
    _, lines = _cli('eval', stdin=''.join('%08X %08X\n' % p for p in pairs))
    c.check(len(lines) == len(pairs), '%d answers to %d pairs' % (len(lines), len(pairs)))
    for (a, b), line in zip(pairs, lines):
        _, helper, quotient = (int(w, 16) for w in line.split())
        want = o.call(mul, floats=[a, b])[0]
        c.check(helper == want, '%08X * %08X: VFP %08X, albw_f32_mul_fz %08X' % (a, b, want, helper))
        if b & 0x7F800000:                                         # not over 0: 0 / 0 is a NaN
            want = o.call(div, floats=[a, b])[0]
            c.check(quotient == want, '%08X / %08X: VFP %08X, host %08X' % (a, b, want, quotient))


@test('flush_edge_census', sources=['tests/differential/test_flush_edge.py', CENSUS, FIXTURE, 'tools/cxx_standard.py',
                                    'src/crt/arm_arith.h', 'src/crt/arm_mul_fz.h', 'src/crt/arm_float.h'])
def census(c):
    m = _census()
    mods = m.modules([FIXTURE])
    flow, got, decides = m.Flow(mods), collections.defaultdict(list), set()
    for (name, row, col, _, _), copies in sorted(m.sites(mods).items(), key=lambda t: t[0]):
        if name == FIXTURE:
            got[row].append(m.class_of(copies))
            if any(flow.decisions(f, v) for k, f, v in copies if k == 'open'):
                decides.add(row)
    for row, line in enumerate((ROOT / FIXTURE).read_text().split('\n'), 1):
        said = line.split('//')[1].split() if '//' in line and not line.startswith('//') else []
        want = [w for w in said if w != 'decides']
        c.check(sorted(got[row]) == sorted(want), 'line %d is %s, not %s: %s' % (row, got[row], want, line.strip()))
        c.check((row in decides) == ('decides' in said), 'line %d %s a decision: %s' % (
            row, 'reaches' if row in decides else 'does not reach', line.strip()))
