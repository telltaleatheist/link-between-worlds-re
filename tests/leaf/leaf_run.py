"""The shared part of the leaf-function tests (src/game): run a list of cases through the original's function in Unicorn and through
ours (tests/assets/leaf_cli.cpp), compare, and measure how much of the original function the cases reach.

A case is a dict: ints (r0..r3; a buffer's pointer is written in by the runner), stack (the original's arguments past
r0..r3; ours takes them as its entry says), floats (bit patterns, s0..s7), bufs (a list of
bytes, in the order of `ptr_regs`, a list of the register index each buffer's address goes to). Compared after the call: the
registers named in `regs` (r0..r3, s0) and the buffers (as floats when `fbuf` is true: a NaN only has to be a NaN).

Coverage: a Unicorn code hook over the function records which instructions ran, and, for every instruction with a condition,
whether the condition held and whether it failed. The cases must reach every instruction and both outcomes of every condition,
except what the test lists in `waive` (address, 'taken' or 'not taken' or 'run'), each with a reason in the test.

Globals: a function that reads or writes the game's globals by name takes `pre(o, case)`, called before each original call
to write them into the emulator's memory, and `post(o, case, out)`, called after it to put what they hold into `out` (the
registers compared) and restore them; ours sets and reports the same globals in its CLI entry. `out['in']` holds the four
argument registers as the original got them (a buffer's emulator address among them), for a post that checks a returned pointer.
"""
import os
import struct
import subprocess
import sys

import arm_original
import check
import native
from check import Checks, same_float

ROOT = native.ROOT
CLI_SRC = ['tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h']
# what leaf_cli compiles: every test that lists this file is fingerprinted over all of it (check.build)
BUILT = check.build('tests/leaf/leaf_run.py',
                    ['tests/assets/leaf_cli.cpp'] + native.game_sources() + ['src/platform/audio/seq_math.cpp', 'src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_view.cpp',
                     'src/platform/gfx/combiner/combiner.cpp', 'src/platform/gfx/record/file_lists.cpp'])
_exe = []


def build_cli(extra_sources):
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('leaf_cli.exe' if sys.platform == 'win32' else 'leaf_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-ffp-model=strict', '-Wno-unused-but-set-variable', '-Wall', '-I' + str(ROOT / 'src'),
               ] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('leaf_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def hexbuf(b):
    return '-' if not b else bytes(b).hex()


def ours(extra_sources, name, cases):
    lines = []
    for cs in cases:
        ints = list(cs.get('ints', [])) + [0] * 4
        fl = list(cs.get('floats', [])) + [0] * 8
        bufs = list(cs.get('bufs', [])) + [b''] * 4
        alias = cs.get('alias', {})
        for k, r in enumerate(cs.get('ptr_regs', [])):
            a = alias.get(k, k)
            j, off = a if isinstance(a, tuple) else (a, 0)
            ints[r] = 0x100 + j + (off << 12)   # ours: which buffer this register points at, and how far in (the CLI's P(reg))
        lines.append('%s %s %s %s\n' % (name, ' '.join('%x' % (x & 0xFFFFFFFF) for x in ints[:4]), ' '.join('%x' % (x & 0xFFFFFFFF) for x in fl[:8]),
                                        ' '.join(hexbuf(b) for b in bufs[:4])))
    r = subprocess.run([str(build_cli(extra_sources)), str(arm_original.code_bin_path())], input=''.join(lines), capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('leaf_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    return [l.split() for l in r.stdout.splitlines()]


# the condition codes, from the flags (N Z C V): index = the instruction's top nibble
def _cond(cc, n, z, c, v):
    return [z, not z, c, not c, n, not n, v, not v, c and not z, (not c) or z, n == v, n != v, (not z) and n == v, z or n != v, True, False][cc]


def literal_words(lo, hi):
    """The addresses inside [lo, hi) that the function reads as data (pc-relative loads), found by decoding."""
    sys.path.insert(0, str(ROOT / 'tools'))
    import leaf_candidates
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    code = arm_original.code_bin_path().read_bytes()
    return {x for x in leaf_candidates.literal_words(md, code, lo, hi) if lo <= x < hi}, code


def run(c, spec, spec_name, extra_sources, cases, regs=('r0',), fbuf=False, waive=(), size=None, max_instructions=2_000_000,
        pre=None, post=None):
    """spec: the original's address. `size`: the function's size in bytes (the inventory's)."""
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_CPSR
    o = arm_original.original()
    addr = spec
    lits, code = literal_words(addr, addr + size)
    seen = {}      # pc -> [ran, cond held, cond failed]
    uc = o.uc

    def hook(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc != 14:
            cpsr = uc_.reg_read(UC_ARM_REG_CPSR)
            if _cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1), bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1
    h = uc.hook_add(UC_HOOK_CODE, hook, None, addr, addr + size - 1)
    want = []
    try:
        for cs in cases:
            o.reset_heap()
            ints = list(cs.get('ints', [])) + [0] * 4
            ptrs = [None] * len(cs.get('ptr_regs', []))
            alias = cs.get('alias', {})
            for k, r in enumerate(cs.get('ptr_regs', [])):
                if k in alias:
                    continue
                b = cs['bufs'][k]
                p = o.alloc(len(b) + 16)
                o.write(p, b)
                ints[r] = p
                ptrs[k] = (p, len(b))
            for k, a in alias.items():       # a register that points at another buffer's memory (an output that is also an input), maybe further in
                j, off = a if isinstance(a, tuple) else (a, 0)
                ints[cs['ptr_regs'][k]] = ints[cs['ptr_regs'][j]] + off
            if pre:
                pre(o, cs)
            r0, r1, s0, _ = o.call(addr, ints[:4] + list(cs.get('stack', [])), cs.get('floats', []), max_instructions)
            out = {'r0': r0, 'r1': r1, 'r2': uc.reg_read(arm_original.A.UC_ARM_REG_R2), 'r3': uc.reg_read(arm_original.A.UC_ARM_REG_R3), 's0': s0}
            if post:
                out['in'] = ints[:4]
                post(o, cs, out)
            want.append((out, [None if pn is None else o.read(*pn) for pn in ptrs]))
    finally:
        uc.hook_del(h)
    got = ours(extra_sources, spec_name, cases)
    c.check(len(got) == len(cases), '%s: ours answered %d of %d' % (spec_name, len(got), len(cases)))
    for cs, (w, wbufs), g in zip(cases, want, got):
        res = {'r0': int(g[0], 16), 'r1': int(g[1], 16), 'r2': int(g[2], 16), 'r3': int(g[3], 16), 's0': int(g[4], 16)}
        ok = True
        why = ''
        for r in regs:
            same = same_float(res[r], w[r]) if r == 's0' else res[r] == w[r]
            if not same:
                ok = False
                why += ' %s original %08x ours %08x;' % (r, w[r], res[r])
        for k, wb in enumerate(wbufs):
            if wb is None:
                continue
            gb = bytes.fromhex(g[5 + k]) if g[5 + k] != '-' else b''
            if fbuf:
                same = len(gb) == len(wb) and all(same_float(struct.unpack_from('<I', gb, 4 * j)[0], struct.unpack_from('<I', wb, 4 * j)[0]) for j in range(len(wb) // 4)) \
                    and gb[len(gb) // 4 * 4:] == wb[len(wb) // 4 * 4:]
            else:
                same = gb == wb
            if not same:
                ok = False
                why += ' buffer %d original %s ours %s;' % (k, wb.hex(), gb.hex())
        c.check(ok, '%s ints %s floats %s bufs %s:%s' % (spec_name, ['%x' % x for x in cs.get('ints', [])], ['%08x' % x for x in cs.get('floats', [])],
                [b.hex() for b in cs.get('bufs', [])], why))
    # coverage
    waived = set() if os.environ.get('LEAF_NOWAIVE') else set(waive)   # LEAF_NOWAIVE=1 shows what the waivers hide
    missing = []
    for pc in range(addr, addr + size, 4):
        if pc in lits:
            continue
        e = seen.get(pc)
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        if not e:
            if (pc, 'run') not in waived:
                missing.append('%08X never ran' % pc)
            continue
        if (w >> 28) != 14:
            if not e[1] and (pc, 'held') not in waived:
                missing.append('%08X condition never held' % pc)
            if not e[2] and (pc, 'failed') not in waived:
                missing.append('%08X condition never failed' % pc)
    c.check(not missing, '%s: not covered: %s' % (spec_name, '; '.join(missing[:12])))
