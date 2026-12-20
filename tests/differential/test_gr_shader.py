"""Differential test of the 3DS SDK's shader set-up (src/game/sdk/gr_shader.cpp, docs/shader.md): 0x003CA380 and the
four functions it calls (0x003CA554, 0x003CA75C, 0x003CB3DC, 0x003CB134) on the shader binaries in the player's dump
(the default .bch's and the loose ones in RegionBoot.szs, and the geometry shader's .bsm), read at run time, and on
binaries made from them in memory: their shaders listed again in other orders and numbers, and bytes of their tables
changed, so every branch is reached. Each case runs as the original's machine code in Unicorn and as ours
(tests/assets/gr_shader_cli.cpp) on the same bytes; the object's 0x104 bytes and the whole work buffer are compared,
the object's pointers as offsets into the binary or the work buffer."""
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
SRC = ['tests/differential/test_gr_shader.py', 'tests/leaf/leaf_run.py', 'tests/assets/gr_shader_cli.cpp',
       'tests/native/quiet_faults.h', 'src/game/sdk/gr_shader.h', 'src/game/sdk/gr_shader.cpp',
       'src/game/common/not_ported.h', 'src/game/common/not_ported.cpp', 'tools/szs_reader.py']
SET_UP = 0x003CA380
FUNCTIONS = [(0x003CA380, 468), (0x003CA554, 520), (0x003CA75C, 2520), (0x003CB3DC, 380), (0x003CB134, 428)]
OBJECT = 0x104
WORK_POINTERS = (0x98, 0xAC, 0xB0, 0xB4, 0xB8, 0xC0, 0xC4, 0xC8)

WAIVE = (
    # The two jump tables' entries (0x003CAAA4 and 0x003CAC68), loaded into pc by index: data, not code.
    [(a, 'run') for a in range(0x003CAAA4, 0x003CAAC8, 4)] + [(a, 'run') for a in range(0x003CAC68, 0x003CAC90, 4)] +
    # The geometry shaders' loop (0x003CA4D4) runs only inside the vertex shaders' loop, which needs a shader: the
    # count it reads first is never 0.
    [(0x003CA4DC, 'held')])


def _u32(b, at):
    return struct.unpack_from('<I', b, at)[0]


def _shader_binaries():
    """Every shader binary (DVLB) in RegionBoot.szs's entries and the geometry shader's .bsm: each from its magic to
    the next one or the entry's end."""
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
    n = b[4]
    return [_u32(b, 8 + 4 * i) for i in range(n)]


def _relist(b, order, count_word=None):
    """The binary with its shader list replaced by `order` (indices of its own shaders, repeats allowed): the DVLP and
    everything after it moved along, the offsets with it."""
    old = _dvles(b)
    n = len(order)
    shift = 4 * (n - len(old))
    head = b'DVLB' + struct.pack('<I', n if count_word is None else count_word)
    head += b''.join(struct.pack('<I', old[i] + shift) for i in order)
    return bytearray(head + b[8 + 4 * len(old):])


def _work_words(b):
    """The words setUp lays out in its work buffer (0x003CA554), plus a few past them."""
    offs = _dvles(b)
    dvlp = 8 + 4 * len(offs)
    words = _u32(b, dvlp + 0x14) + 3 * len(offs) + 1
    geometry = sum(1 for o in offs if b[o + 6])
    for o in offs:
        t, rows = o + _u32(b, o + 0x18), _u32(b, o + 0x1C)
        words += sum({1: 2, 2: 6}.get(struct.unpack_from('<H', b, t + 0x14 * r)[0], 0) for r in range(rows))
    pairs = (len(offs) - geometry) * (geometry + 1)
    words += 2 * pairs + 0x32 * pairs
    return words + 8


def _mutate(rng, b):
    """Bytes of the shaders' tables changed: the stage (+6, swapped), the geometry shader's bytes +7 and +0x14 to +0x17, the
    constants' kinds, registers and values, the outputs' types, registers and masks, a shader with no outputs, a
    binary with no operand descriptors."""
    if rng.random() < 0.05:
        struct.pack_into('<I', b, 8 + 4 * len(_dvles(b)) + 0x14, 0)
    for o in set(_dvles(b)):
        if rng.random() < 0.15:
            b[o + 6] ^= 1   # 0 or 1 only: the original adds the byte up as the number of geometry shaders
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
    return b


def _choices(b):
    """The vertex shaders with no geometry shader and with each one, as the game's loader would ask."""
    offs = _dvles(b)
    vertex = [i for i, o in enumerate(offs) if not b[o + 6]]
    geometry = [i for i, o in enumerate(offs) if b[o + 6]]
    return [(v, g) for v in vertex for g in [-1] + geometry]


def _cases():
    rng = random.Random(0x3CA380)
    bins = _shader_binaries()
    cases = []

    def add(b, v, g, zero=False):
        n = 4 * _work_words(b)
        cases.append((bytes(b), v, g, bytes(rng.randrange(256) for _ in range(OBJECT)),
                      bytes(n) if zero else bytes(rng.randrange(256) for _ in range(n))))
    # the dump's binaries as they are, each choice
    for b in bins:
        for v, g in _choices(b):
            add(b, v, g)
    # their shaders listed again (from none to 32, odd and even, the geometry shader among the vertex shaders), the
    # count word's high bytes set, bytes changed
    for k in range(700):
        src = rng.choice(bins[:1] * 3 + bins)
        n = len(_dvles(src))
        size = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, rng.randrange(1, 33)])
        word = size | (rng.choice([0, 0, rng.randrange(1, 0x1000000)]) << 8)
        b = _relist(src, [rng.randrange(n) for _ in range(size)], word)
        if rng.random() < 0.8:
            _mutate(rng, b)
        ch = _choices(b)
        geometry = sum(1 for o in _dvles(b) if b[o + 6])
        # past 256 pairs the lengths not written are the work buffer's own words: 0 there keeps every table in it
        zero = (size - geometry) * (geometry + 1) > 0x100
        if ch:
            for v, g in rng.sample(ch, min(len(ch), 3)):
                add(b, v, g, zero)
        elif rng.random() < 0.3:
            add(b, 0, -1)
    return cases


def _ours(cases):
    out = native.build_dir()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ('gr_shader_cli.exe' if sys.platform == 'win32' else 'gr_shader_cli')
    cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-Wall', '-I' + str(ROOT / 'src'),
           str(ROOT / 'tests/assets/gr_shader_cli.cpp'), str(ROOT / 'src/game/sdk/gr_shader.cpp'),
           str(ROOT / 'src/game/common/not_ported.cpp'), '-o', str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('gr_shader_cli did not build:\n' + r.stderr[-2000:])
    lines = ''.join('%x %x %s %s %s\n' % (v, g & 0xFFFFFFFF, obj.hex(), work.hex(), b.hex())
                    for b, v, g, obj, work in cases)
    r = subprocess.run([str(exe)], input=lines, capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('gr_shader_cli failed (%d): %s' % (r.returncode, r.stderr[-500:]))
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
        for b, v, g, obj, work in cases:
            o.reset_heap()
            po, pb, pw = o.alloc(OBJECT), o.alloc(len(b) + 16), o.alloc(len(work) + 16)
            o.write(po, obj)
            o.write(pb, b)
            o.write(pw, work)
            o.call(SET_UP, [po, pb, v, g & 0xFFFFFFFF, pw])
            ob = bytearray(o.read(po, OBJECT))
            for i in range(ob[0x0C]):
                struct.pack_into('<I', ob, 0x10 + 4 * i, (_u32(ob, 0x10 + 4 * i) - pb) & 0xFFFFFFFF)
            struct.pack_into('<I', ob, 0x90, (_u32(ob, 0x90) - pb) & 0xFFFFFFFF)
            for at in WORK_POINTERS:
                struct.pack_into('<I', ob, at, (_u32(ob, at) - pw) & 0xFFFFFFFF)
            want.append((bytes(ob), o.read(pw, len(work))))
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
    c.check(not missing, 'gr_shader_setup: not covered: %s' % '; '.join(missing[:16]))
    return want


@test('gr_shader_setup', sources=SRC)
def shader_setup(c):
    cases = _cases()
    want = _original(c, cases)
    got = _ours(cases)
    c.check(len(got) == len(cases), 'gr_shader_setup: ours answered %d of %d' % (len(got), len(cases)))
    for k, ((b, v, g, _, _), (wo, ww), gl) in enumerate(zip(cases, want, got)):
        go, gw = bytes.fromhex(gl[0]), bytes.fromhex(gl[1])
        why = ''
        if go != wo:
            diff = [i for i in range(OBJECT) if go[i] != wo[i]]
            why += ' object differs from +0x%X (original %s, ours %s);' % (diff[0], wo[diff[0] & ~3:][:8].hex(),
                                                                         go[diff[0] & ~3:][:8].hex())
        if gw != ww:
            diff = [i for i in range(len(ww)) if gw[i] != ww[i]]
            why += ' work differs at word %d of %d (original %s, ours %s);' % (diff[0] // 4, len(ww) // 4,
                                                                             ww[diff[0] & ~3:][:16].hex(),
                                                                             gw[diff[0] & ~3:][:16].hex())
        c.check(not why, 'gr_shader_setup case %d (%d shaders, vertex %d, geometry %d):%s' % (k, b[4], v, g, why))
