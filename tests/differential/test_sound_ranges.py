"""A sound's parameter ranges (src/game/sound/sound_ranges.cpp, docs/sound.md "Parameter ranges"): the four evaluators
(0x001114C0, 0x00111610, 0x00111764, 0x001118F8) with sead::Random's draw (0x00111A64), and the table lookup by name
(0x00110B44) with the C library's strcmp (0x0010FBAC) and the generator seeded from the system tick (0x0010FD28), run
as the original code in Unicorn and as ours (tests/audio/sound_ranges_cli.cpp) on the same made-up entries and
generator states, from a fixed seed. Compared: the result (floats as bits, a NaN only has to be one), both generators'
states after, the entry found and the tick the next read gives. Every instruction of the five functions and both ways
of every condition are reached."""
import importlib.util
import os
import random
import struct
import subprocess
import sys

import arm_original
import native
import check
from check import SPECIAL_F32, same_float, test

ROOT = native.ROOT
EVALUATORS = {0x30: 0x001114C0, 0x28: 0x00111610, 0x20: 0x00111764, 0x38: 0x001118F8}
SIZES = {0x001114C0: 0x150, 0x00111610: 0x154, 0x00111764: 0x154, 0x001118F8: 0xFC, 0x00110B44: 0x1B8,
         0x00111A64: 0x3C}
FIND, GET_U32, TICK = 0x00110B44, 0x00111A64, 0x0010DA24
DEFAULT = 0x0079D770
TICK_STEP = 0x10000   # ctr_host.h's stand-in: from TICK_STEP, up by TICK_STEP at each read
CLI = 'tests/audio/sound_ranges_cli.cpp'
ME = ['tests/differential/test_sound_ranges.py', 'tests/leaf/leaf_run.py', CLI, 'tests/native/quiet_faults.h',
      'src/crt/arm_float.h', 'src/game/sound/sound_ranges.h', 'src/game/sound/sound_ranges.cpp',
      'src/game/sead/random.h', 'src/game/sead/random.cpp', 'src/game/sdk/ctr_host.h', 'src/game/sdk/ctr_host.cpp']


def _load_leaf_run():   # the coverage helpers live in tests/leaf (not a harness folder): a source of this test only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
_exe = []
# what sound_ranges_cli compiles: this module's tests are fingerprinted over all of it (check.build)
BUILT = check.build('tests/differential/test_sound_ranges.py', [CLI] + native.game_sources() + ['src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_view.cpp',
                     'src/platform/gfx/combiner/combiner.cpp', 'src/platform/gfx/record/file_lists.cpp'] +
                    ['src/platform/audio/seq_math.cpp'])


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_ranges_cli.exe' if sys.platform == 'win32' else 'sound_ranges_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-Wall',
               '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_ranges_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def ours(lines):
    r = subprocess.run([str(exe())], input=''.join(l + '\n' for l in lines), capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError('sound_ranges_cli failed (%d): %s' % (r.returncode, r.stderr[-500:]))
    return r.stdout.splitlines()


class Coverage:
    """Which instructions of the functions ran and which ways their conditions went (as leaf_run.py counts them)."""

    def __init__(self, o, functions):
        from unicorn import UC_HOOK_CODE
        self.o, self.functions, self.seen, self.lits = o, functions, {}, set()
        for a in functions:
            lits, self.code = leaf_run.literal_words(a, a + SIZES[a])
            self.lits |= lits
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, self._hook, None, a, a + SIZES[a] - 1) for a in functions]

    def _hook(self, uc, pc, size, user):
        from unicorn.arm_const import UC_ARM_REG_CPSR
        w = struct.unpack_from('<I', self.code, pc - 0x100000)[0]
        e = self.seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc != 14:
            f = uc.reg_read(UC_ARM_REG_CPSR)
            e[1 if leaf_run._cond(cc, bool(f >> 31 & 1), bool(f >> 30 & 1), bool(f >> 29 & 1), bool(f >> 28 & 1))
              else 2] += 1

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)

    def missing(self, waive=()):
        out = []
        for a in self.functions:
            for pc in range(a, a + SIZES[a], 4):
                if pc in self.lits:
                    continue
                e = self.seen.get(pc)
                if not e:
                    if (pc, 'run') not in waive:
                        out.append('%08X never ran' % pc)
                    continue
                if struct.unpack_from('<I', self.code, pc - 0x100000)[0] >> 28 != 14:
                    if not e[1] and (pc, 'held') not in waive:
                        out.append('%08X condition never held' % pc)
                    if not e[2] and (pc, 'failed') not in waive:
                        out.append('%08X condition never failed' % pc)
        return out


# --- the evaluators ---

def _floats(rng):
    pool = SPECIAL_F32 + [0x3F800000, 0x40000000, 0x3DCCCCCD, 0xC1200000, 0x42C80000]
    return rng.choice(pool) if rng.random() < 0.4 else struct.unpack('<I', struct.pack('<f', rng.uniform(-100, 100)))[0]


def _short(rng):
    return rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, 0x8001, 100, 0xFF9C]) if rng.random() < 0.5 else rng.randrange(0x10000)


def draw_cases(rng):
    """(fn, mode, given, random state, default state, a fields, b fields)"""
    cases = []
    for fn in EVALUATORS:
        for mode in (0, 1, 2, 3, 4, 0xFF):
            for k in range(40 if mode in (1, 2, 3) else 3):
                a = [rng.randrange(1 << 32), rng.randrange(1 << 32)] + [_floats(rng) for _ in range(6)] + \
                    [_short(rng), _short(rng), rng.randrange(2)]
                b = [_floats(rng) for _ in range(6)] + [_short(rng), _short(rng)]
                if k % 4 == 1:   # each maximum 0, so no draw
                    a[3] = a[5] = a[7] = b[1] = b[3] = b[5] = 0
                    a[9] = b[7] = 0
                elif k % 4 == 2:   # -0 maxima on one side, the other drawn
                    a[3] = a[5] = a[7] = 0x80000000
                    a[9] = 0
                elif k % 4 == 3:
                    b[1] = b[3] = b[5] = 0x80000000
                    b[7] = 0
                state = [rng.randrange(1 << 32) for _ in range(4)]
                dstate = [rng.randrange(1 << 32) for _ in range(4)]
                cases.append((fn, mode, k % 3 != 0, state, dstate, a, b))
    return cases


def run_draw(o, case):
    fn, mode, given, state, dstate, a, b = case
    o.reset_heap()
    pair, ea, eb, rnd = o.alloc(0x14), o.alloc(0x44), o.alloc(0x44), o.alloc(0x10)
    o.write(ea, bytes(0x44))
    o.write(eb, bytes(0x44))
    o.write(ea + 0xC, struct.pack('<2I', a[0], 0) + struct.pack('<I', a[1]))
    o.write(ea + 0x20, struct.pack('<6I', *a[2:8]) + struct.pack('<2H', a[8], a[9]))
    o.write(ea + 0x42, bytes([a[10]]))
    o.write(eb + 0x1C, struct.pack('<6I', *b[:6]) + struct.pack('<2H', b[6], b[7]))
    o.write(pair, struct.pack('<4I', 0x1234, ea, eb, 0x5678) + bytes([mode]))
    o.write(rnd, struct.pack('<4I', *state))
    o.write(DEFAULT, struct.pack('<4I', *dstate))
    r0, _, s0, _ = o.call(EVALUATORS[fn], [pair, rnd if given else 0])
    return [s0 if fn != 0x38 else r0] + list(struct.unpack('<4I', o.read(rnd, 16))) + \
        list(struct.unpack('<4I', o.read(DEFAULT, 16)))


def draw_line(case):
    fn, mode, given, state, dstate, a, b = case
    return 'draw %x %x %x %s %s %s %s' % (fn, mode, int(given), ' '.join('%x' % x for x in state),
                                          ' '.join('%x' % x for x in dstate), ' '.join('%x' % x for x in a),
                                          ' '.join('%x' % x for x in b))


# --- the lookup ---

def _name(rng):
    letters = b'ABCSEabcz_0' + bytes([0x80, 0xC3, 0xFF])
    return bytes(rng.choice(letters) for _ in range(rng.randrange(1, 7)))


def find_cases(rng):
    """(query, key0, key1, count, names [(m00, text, first, last)], entries [(m0C, m14, w42)])"""
    cases = []
    for k in range(260):
        n = rng.choice([0, 1, 2, 3, 5, 8, 13])
        texts = sorted(set(_name(rng) for _ in range(n)))
        n = len(texts)
        entries, names = [], []
        for t in texts:
            first = len(entries)
            count = rng.choice([0, 1, 1, 2, 3, 5])
            style = rng.randrange(6)
            for _ in range(count):
                if style == 0:      # weights, all marked
                    e = (rng.randrange(1, 50), rng.randrange(4), 1)
                elif style == 1:    # weights, some marked
                    e = (rng.randrange(0, 50), rng.randrange(4), rng.randrange(2))
                elif style == 2:    # weights whose sum is 0 or below: the keys decide
                    e = (rng.choice([0, 0x80000000, 0xFFFFFFFF, 0x7FFFFFFF]), rng.randrange(4), rng.randrange(2))
                else:               # keys, with the wildcard
                    e = (rng.choice([0, 1, 2, 0xFFFF, 0xFFFF]), rng.choice([0, 1, 2, 0xFFFF, 0xFFFF]), 0)
                entries.append(e)
            last = len(entries) - 1
            if count == 0 and rng.random() < 0.5:   # first past last by more than one
                first, last = first + 2, first
            names.append((rng.randrange(1 << 32), t, first, last))
        if not entries:
            entries = [(0, 0, 0)]
        r = rng.random()
        if texts and r < 0.75:
            query = rng.choice(texts)
        elif texts and r < 0.85:
            query = rng.choice(texts) + b'A'
        else:
            query = _name(rng)
        count = n if rng.random() < 0.9 else rng.choice([0, 0xFFFFFFFF, 0xFFFFFFFB, max(n - 1, 0)])
        cases.append((query, rng.choice([0, 1, 2, 0xFFFF, 7]), rng.choice([0, 1, 2, 0xFFFF, 7]), count, names, entries))
    # Weights summing past 2^31 (marked) and an even mix of every key form.
    cases.append((b'A', 0, 0, 1, [(0, b'A', 0, 1)], [(0x7FFFFFFF, 0, 1), (5, 0, 1)]))
    cases.append((b'A', 1, 2, 1, [(0, b'A', 0, 5)],
                  [(0xFFFF, 0xFFFF, 0), (0xFFFF, 2, 0), (1, 0xFFFF, 0), (0xFFFF, 3, 0), (3, 0xFFFF, 0), (1, 2, 0)]))
    # An unmarked weight below 0 counted in the pick's running sum, which then never reaches the draw: none found.
    cases.append((b'A', 0, 0, 1, [(0, b'A', 0, 1)], [(0xFFFFFFEC, 0, 0), (10, 0, 1)]))
    cases.append((b'A', 0, 0, 1, [(0, b'A', 0, 2)], [(0xFFFFFFEC, 0, 0), (10, 0, 1), (30, 0, 0)]))
    return cases


def run_find(o, case, tick):
    query, key0, key1, count, names, entries = case
    o.reset_heap()
    header, table = o.alloc(0x10), o.alloc(0x14)
    recs = o.alloc(12 * max(len(names), 1))
    ents = o.alloc(0x44 * len(entries))
    q = o.alloc(len(query) + 1)
    o.write(q, query + b'\0')
    o.write(header, struct.pack('<4I', 0, 0, 0, count))
    for i, (m00, t, first, last) in enumerate(names):
        p = o.alloc(len(t) + 1)
        o.write(p, t + b'\0')
        o.write(recs + 12 * i, struct.pack('<2I2h', m00, p, first, last))
    for i, (m0c, m14, w) in enumerate(entries):
        o.write(ents + 0x44 * i, bytes(0x44))
        o.write(ents + 0x44 * i + 0xC, struct.pack('<I', m0c))
        o.write(ents + 0x44 * i + 0x14, struct.pack('<I', m14))
        o.write(ents + 0x44 * i + 0x42, bytes([w]))
    o.write(table, struct.pack('<5I', header, 0, recs, 0, ents))
    tick[0] = 0
    r0, _, _, _ = o.call(FIND, [table, q, key0, key1])
    index = -1 if r0 == 0 else (r0 - ents) // 0x44
    return '%d %x' % (index, tick[0] + TICK_STEP)


def find_line(case):
    query, key0, key1, count, names, entries = case
    parts = ['find', query.hex() or '-', '%x' % key0, '%x' % key1, '%x' % count, '%x' % len(names)]
    for m00, t, first, last in names:
        parts += ['%x' % m00, t.hex() or '-', '%x' % (first & 0xFFFF), '%x' % (last & 0xFFFF)]
    parts.append('%x' % len(entries))
    for e in entries:
        parts += ['%x' % x for x in e]
    return ' '.join(parts)


def _hook_tick(o, tick):
    """0x0010DA24 answered as ctr_host.h's stand-in answers: the tick into [r0], counting up by TICK_STEP."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A

    def on_tick(uc, pc, size, user):
        tick[0] += TICK_STEP
        out = uc.reg_read(A.UC_ARM_REG_R0)
        uc.mem_write(out, struct.pack('<Q', tick[0]))
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))
    return o.uc.hook_add(UC_HOOK_CODE, on_tick, None, TICK, TICK)


# The pick reads the name's first and last again after the draw (0x00110C20): the same record, which gave a total
# above 0 only with first <= last, so the second test always holds.
WAIVE = [(0x00110C30, 'failed'), (0x00110C34, 'held')]


@test('sound_ranges', sources=ME)
def ranges(c):
    """The evaluators and the lookup, each case on both sides."""
    o = arm_original.original()
    o.write(arm_original.DATA, o.data_as_loaded[:arm_original.DATA_SIZE])
    rng = random.Random(0x133)
    draws, finds = draw_cases(rng), find_cases(rng)
    tick = [0]
    cover = Coverage(o, [EVALUATORS[f] for f in EVALUATORS] + [FIND, GET_U32])
    th = _hook_tick(o, tick)
    try:
        want_d = [run_draw(o, cs) for cs in draws]
        want_f = [run_find(o, cs, tick) for cs in finds]
    finally:
        cover.close()
        o.uc.hook_del(th)
    got = ours([draw_line(cs) for cs in draws] + [find_line(cs) for cs in finds])
    c.check(len(got) == len(draws) + len(finds), 'ours answered %d of %d' % (len(got), len(draws) + len(finds)))
    for cs, w, g in zip(draws, want_d, got):
        g = [int(x, 16) for x in g.split()]
        same = len(g) == 9 and (same_float(g[0], w[0]) if cs[0] != 0x38 else g[0] == w[0]) and g[1:] == w[1:]
        c.check(same, '%s: original %s ours %s' % (draw_line(cs), ['%x' % x for x in w], ['%x' % x for x in g]))
    for cs, w, g in zip(finds, want_f, got[len(draws):]):
        c.check(g == w, '%s: original %s ours %s' % (find_line(cs), w, g))
    missing = cover.missing(WAIVE)
    c.check(not missing, 'not covered: %s' % '; '.join(missing[:12]))
