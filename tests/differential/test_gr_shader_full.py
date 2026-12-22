"""Differential test of the SDK's larger shader object (src/game/sdk/gr_shader_full.cpp, docs/shader.md): its
constructor (0x003CD294), its set-up (0x003CC530) with the constants (0x003CD0F0) and outputs (0x003CC61C) it writes, the
commands that load the chosen shaders (0x00562B24, with its blocks 0x00562D5C) and the symbol search (0x00562DFC), on the
shader binaries in the player's dump (read at run time, as test_gr_shader.py reads them) and on binaries made from
them in memory: their shaders listed again, bytes of their tables changed, and their code and operand descriptors
given other lengths, so every branch is reached. The object is made in memory filled with 0xCD on both sides; each
case runs one or two set-ups as the primitive renderer does (0x004970E8), each followed by the commands and symbol
searches; the commands, the searches' answers and the object's bytes are compared, its pointers as offsets into the
binary."""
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
SRC = ['tests/differential/test_gr_shader_full.py', 'tests/leaf/leaf_run.py', 'tests/assets/gr_shader_full_cli.cpp',
       'tests/native/quiet_faults.h', 'src/game/sdk/gr_shader_full.h', 'src/game/sdk/gr_shader_full.cpp',
       'src/game/sdk/gr_shader.h', 'src/game/sdk/gr_shader.cpp', 'src/game/graphics/state_commands.h',
       'src/game/graphics/state_commands.cpp', 'src/game/engine/viewport_math.h', 'src/game/engine/viewport_math.cpp',
       'src/game/common/not_ported.h', 'src/game/common/not_ported.cpp',
       'tools/szs_reader.py']
CTOR, SET_UP, COMMANDS, SEARCH = 0x003CD294, 0x003CC530, 0x00562B24, 0x00562DFC
FUNCTIONS = [(0x003CD294, 76), (0x003CC530, 236), (0x003CD0F0, 420), (0x003CC61C, 2520), (0x00562B24, 568),
             (0x00562D5C, 160), (0x00562DFC, 360)]
SIZE = 0x128E8
HEAD = 0x368
OUT_BYTES = 0x8000
PAD = 0x1000   # zeros after each binary: room for the longer code and descriptor lists the cases give it

WAIVE = (
    # The output writer's two jump tables' entries (0x003CC964 and 0x003CCB28), loaded into pc by index: data, not code
    # (0x003CA75C's, test_gr_shader.py, at their own addresses).
    [(a, 'run') for a in range(0x003CC964, 0x003CC988, 4)] + [(a, 'run') for a in range(0x003CCB28, 0x003CCB50, 4)] +
    # A binary with no shaders: the set-up's loop (0x003CC55C) and the constants' (0x003CD104) are skipped, then the
    # output writer reads the pointer of a shader the binary does not have, which ours stops at (FIX (A), docs/fixes.md).
    [(0x003CC55C, 'held'), (0x003CD104, 'held')] +
    # The stage switches' value (0x00562CEC, 0x00562D08) is 0 only when the mode byte (+0x298) is not 3: the
    # constructor (0x003CD294) sets 3 and the set-up (0x003CC530) writes only 3 or the byte it read before.
    [(0x00562CEC, 'held'), (0x00562D08, 'held')])


def _u32(b, at):
    return struct.unpack_from('<I', b, at)[0]


def _shader_binaries():
    """Every shader binary (DVLB) in RegionBoot.szs's entries and the geometry shader's .bsm: each from its magic to
    the next one or the entry's end (as test_gr_shader.py finds them)."""
    sys.path.insert(0, str(ROOT / 'tools'))
    import szs_reader
    rf = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    found = []
    datas = [rf.read('World/Shader/primitive_renderer_ctr.bsm')]
    archive = rf.open_szs('US/RegionBoot.szs')
    datas += [bytes(archive.read(e)) for e in archive.entries]
    for d in datas:
        at, i = [], d.find(b'DVLB')
        while i >= 0:
            if i + 8 <= len(d) and 0 < _u32(d, i + 4) < 64:
                at.append(i)
            i = d.find(b'DVLB', i + 4)
        for k, i in enumerate(at):
            found.append(bytes(d[i:at[k + 1] if k + 1 < len(at) else len(d)]))
    return found


def _dvles(b):
    return [_u32(b, 8 + 4 * i) for i in range(b[4])]


def _dvlp(b):
    return 8 + 4 * len(_dvles(b))


def _relist(b, order):
    """The binary with its shader list replaced by `order` (indices of its own shaders, repeats allowed)."""
    old = _dvles(b)
    shift = 4 * (len(order) - len(old))
    head = b'DVLB' + struct.pack('<I', len(order)) + b''.join(struct.pack('<I', old[i] + shift) for i in order)
    return bytearray(head + b[8 + 4 * len(old):])


def _symbols(b, o):
    """A shader's symbols: (offset of the name in the binary, the name)."""
    names, entries, rows = o + _u32(b, o + 0x38), o + _u32(b, o + 0x30), _u32(b, o + 0x34)
    out = []
    for r in range(rows):
        at = names + _u32(b, entries + 8 * r)
        end = b.find(b'\0', at)
        if 0 <= at < len(b) and end > at:
            out.append(bytes(b[at:end]).decode('latin-1'))
    return out


def _mutate(rng, b):
    """Bytes changed: the stage of a shader (+6), the geometry shader's +0x14 and +0x16 (a pair's two more output
    words), the constants' kinds, registers and values, the outputs' types, registers and masks, the symbols' registers,
    and the code's and descriptors' lengths."""
    p = _dvlp(b)
    if rng.random() < 0.5:
        struct.pack_into('<I', b, p + 0xC, rng.choice([1, 2, 0x7F, 0x80, 0x81, 0xFF, 0x100, 0x101, 0x1FF, 0x200, 0x201,
                                                        0x2FF, 0x300, rng.randrange(1, 0x300)]))
    r = rng.random()
    if r < 0.05:
        struct.pack_into('<I', b, p + 0x14, 0)   # no operand descriptors: no commands can be made (steps_for, below)
    elif r < 0.5:
        struct.pack_into('<I', b, p + 0x14, rng.choice([1, 2, 3, 0x7F, 0x80, rng.randrange(1, 0x81)]))
    for o in set(_dvles(b)):
        if rng.random() < 0.15:
            b[o + 6] ^= 1
        if b[o + 6]:
            b[o + 7] = rng.choice([0, 1, 1, rng.randrange(256)])
            b[o + 0x14] = rng.choice([0, 1, 1, 2, 2, 3, rng.randrange(256)])
            for k in (0x15, 0x16, 0x17):
                b[o + k] = rng.choice([0, 1, 2, rng.randrange(256)])
        t, rows = o + _u32(b, o + 0x18), _u32(b, o + 0x1C)
        for r in range(rows):
            e = t + 0x14 * r
            if rng.random() < 0.4:
                struct.pack_into('<H', b, e, rng.choice([0, 0, 1, 1, 2, 2, 3, rng.randrange(0x10000)]))
            if rng.random() < 0.4:
                struct.pack_into('<H', b, e + 2, rng.choice([rng.randrange(32), rng.randrange(32, 0x100),
                                                             rng.randrange(0x10000)]))
            if rng.random() < 0.3:
                struct.pack_into('<4I', b, e + 4, *(rng.getrandbits(32) for _ in range(4)))
        if rng.random() < 0.08:
            struct.pack_into('<I', b, o + 0x2C, 0)
        t, rows = o + _u32(b, o + 0x28), _u32(b, o + 0x2C)
        for r in range(rows):
            e = t + 8 * r
            if rng.random() < 0.5:
                struct.pack_into('<H', b, e, rng.choice(list(range(11)) + [rng.randrange(0x10000)]))
            if rng.random() < 0.4:
                struct.pack_into('<H', b, e + 2, rng.choice([rng.randrange(7), rng.randrange(16), rng.randrange(0x10000)]))
            if rng.random() < 0.4:
                struct.pack_into('<H', b, e + 4, rng.choice([rng.randrange(16), 15, rng.randrange(0x10000)]))
        if rng.random() < 0.05:
            struct.pack_into('<I', b, o + 0x34, 0)   # no symbols: every search fails
        t, rows = o + _u32(b, o + 0x30), _u32(b, o + 0x34)
        for r in range(rows):
            if rng.random() < 0.5:
                e = t + 8 * r + 4
                b[e] = rng.choice([0, 0xF, 0x10, 0x6F, 0x70, 0x77, 0x78, 0x87, 0x88, 0xFF, rng.randrange(256)])
                b[e + 2] = rng.randrange(256)
    return b


def _lookups(rng, b, o, table):
    """Names to look up in a shader's table: its own, with a kind that fits or not, cut short (the next byte then a
    letter, or a '.'), and a name it does not have."""
    out = []
    names = _symbols(b, o)
    for name in rng.sample(names, min(len(names), 4)):
        out.append((table, rng.choice([1, 2, 3, 4, rng.randrange(256)]), name))
        if len(name) > 1 and rng.random() < 0.3:
            out.append((table, 2, name[:rng.randrange(1, len(name))]))
        if '.' in name:
            out.append((table, rng.choice([1, 2]), name.split('.')[0]))
    if not names or rng.random() < 0.3:
        out.append((table, 2, 'absent'))
    return out


def _cases():
    rng = random.Random(0x3CC530)
    bins = _shader_binaries()
    cases = []

    def add(b, steps):
        cases.append((bytes(b) + bytes(PAD), steps))

    def steps_for(b, pairs):
        offs = _dvles(b)
        out = []
        for v, g in pairs:
            syms = _lookups(rng, b, offs[v], 0)
            if g >= 0:
                syms += _lookups(rng, b, offs[g], 1)
            # with no operand descriptors the original's command writer copies -4 bytes (0x00562D5C): set-up only
            out.append((v, g, _u32(b, _dvlp(b) + 0x14) != 0, syms))
        return out

    # the dump's binaries as they are: the vertex shaders alone and with each geometry shader, and the renderer's two
    for b in bins:
        offs = _dvles(b)
        vertex = [i for i, o in enumerate(offs) if not b[o + 6]]
        geometry = [i for i, o in enumerate(offs) if b[o + 6]]
        for v in vertex:
            for g in [-1] + geometry:
                add(b, steps_for(b, [(v, g)]))
        if geometry and vertex:
            add(b, steps_for(b, [(vertex[0], -1), (vertex[0], geometry[0])]))
    # their shaders listed again, bytes and lengths changed
    for k in range(1000):
        src = rng.choice(bins[:1] * 3 + bins)
        n = len(_dvles(src))
        size = rng.choice([1, 2, 3, 4, rng.randrange(1, 33)])
        b = _relist(src, [rng.randrange(n) for _ in range(size)])
        if rng.random() < 0.85:
            _mutate(rng, b)
        pairs = [(rng.randrange(size), rng.choice([-1, rng.randrange(size)])) for _ in range(rng.choice([1, 1, 2]))]
        add(b, steps_for(b, pairs))
    return cases


def _line(b, steps):
    parts = [b.hex(), '%x' % len(steps)]
    for v, g, commands, syms in steps:
        parts += ['%x' % v, '%x' % (g & 0xFFFFFFFF), '%x' % int(commands), '%x' % len(syms)]
        for t, k, name in syms:
            parts += ['%x' % t, '%x' % k, name]
    return ' '.join(parts)


def _ours(cases):
    out = native.build_dir()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ('gr_shader_full_cli.exe' if sys.platform == 'win32' else 'gr_shader_full_cli')
    cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-Wall', '-I' + str(ROOT / 'src'),
           str(ROOT / 'tests/assets/gr_shader_full_cli.cpp'), str(ROOT / 'src/game/sdk/gr_shader_full.cpp'),
           str(ROOT / 'src/game/sdk/gr_shader.cpp'), str(ROOT / 'src/game/graphics/state_commands.cpp'),
           str(ROOT / 'src/game/engine/viewport_math.cpp'), str(ROOT / 'src/game/common/not_ported.cpp'), '-o', str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('gr_shader_full_cli did not build:\n' + r.stderr[-2000:])
    lines = ''.join(_line(b, steps) + '\n' for b, steps in cases)
    r = subprocess.run([str(exe)], input=lines, capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('gr_shader_full_cli failed (%d): %s' % (r.returncode, r.stderr[-500:]))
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
        for b, steps in cases:
            o.reset_heap()
            ps, pb, pout, psym = o.alloc(SIZE), o.alloc(len(b) + 16), o.alloc(OUT_BYTES), o.alloc(0x100)
            o.write(ps, b'\xCD' * SIZE)
            o.write(pb, b)
            o.call(CTOR, [ps])
            got = []
            for v, g, commands, syms in steps:
                o.call(SET_UP, [ps, pb, v, g & 0xFFFFFFFF])
                end = o.call(COMMANDS, [ps, pout])[0] if commands else pout
                got.append(o.read(pout, end - pout).hex() if end != pout else '-')
                answers = []
                for t, k, name in syms:
                    o.write(psym, struct.pack('<4BI', t, k, 0xFF, 0xFF, 0) + name.encode('latin-1') + b'\0')
                    found = o.call(SEARCH, [ps, psym, psym + 8])[0]
                    s = o.read(psym, 8)
                    p = _u32(s, 4)
                    answers.append('%x,%x,%x,%x' % (found & 0xFF, s[2], s[3], (p - pb) if p else 0xFFFFFFFF))
                got.append('/'.join(answers) if answers else '-')
            head = bytearray(o.read(ps, HEAD))
            for i in range(head[8]):
                struct.pack_into('<I', head, 0xC + 4 * i, (_u32(head, 0xC + 4 * i) - pb) & 0xFFFFFFFF)
            struct.pack_into('<I', head, 0x8C, (_u32(head, 0x8C) - pb) & 0xFFFFFFFF)
            got.append(bytes(head).hex())
            counts = o.read(ps + 0x12868, 0x80)
            for v in range(head[8]):
                n = max(_u32(counts, 4 * v), 1)
                got.append(o.read(ps + HEAD + 0x928 * v, 4 * n).hex())
            got.append(counts.hex())
            want.append(got)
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
    c.check(not missing, 'gr_shader_full: not covered: %s' % '; '.join(missing[:24]))
    return want


@test('gr_shader_full', sources=SRC)
def shader_full(c):
    cases = _cases()
    want = _original(c, cases)
    got = _ours(cases)
    c.check(len(got) == len(cases), 'gr_shader_full: ours answered %d of %d' % (len(got), len(cases)))
    for k, ((b, steps), w, g) in enumerate(zip(cases, want, got)):
        why = ''
        if len(w) != len(g):
            why = ' %d parts against the original\'s %d;' % (len(g), len(w))
        else:
            for i, (x, y) in enumerate(zip(w, g)):
                if x != y:
                    d = next((j for j in range(min(len(x), len(y))) if x[j] != y[j]), min(len(x), len(y)))
                    why += ' part %d differs at byte %d of %d/%d (original %s, ours %s);' % (
                        i, d // 2, len(x) // 2, len(y) // 2, x[d & ~7:][:16], y[d & ~7:][:16])
                    break
        c.check(not why, 'gr_shader_full case %d (%d shaders, %s):%s' % (
            k, b[4], ', '.join('%d/%d' % (v, gg) for v, gg, _, _ in steps), why))
