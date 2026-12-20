"""The processor-side reverb and delay (src/game/sound/cpu_effects.h; never called, preserved): nn::snd's and nw::snd's
constructors, parameter functions and the reverbs' filter update, run as the original code in Unicorn on effects in the
3DS layout and as ours (tests/audio/cpu_effects_cli.cpp) on our classes read from the same bytes, every byte of the effect,
the parameters and the work buffer compared after, with the answer and the C library's errno. Coverage: every instruction
and both outcomes of every condition of each function (tests/leaf/leaf_run.py). The constructors' untouched bytes are
checked on the original alone (constructed over 0xA5 bytes)."""
import importlib.util
import os
import random
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT
ERRNO = 0x007A9140
INIT_0694, INIT_3A98 = 0x005B9764, 0x005B9780
SRC = ['tests/audio/cpu_effects_cli.cpp', 'src/game/sound/cpu_effects.cpp', 'src/game/common/not_ported.cpp']
SOURCES = SRC + ['src/game/sound/cpu_effects.h', 'src/game/sound/sound_effects.h', 'src/game/common/not_ported.h',
                 'src/crt/arm_float.h', 'src/crt/arm_arith.h', 'src/crt/arm_mathf.h', 'src/crt/arm_mathf_tables.h', 'tests/native/quiet_faults.h',
                 'tests/leaf/leaf_run.py', 'tests/differential/test_cpu_effects.py']
_exe = []


def _load_leaf_run():   # a copy of its own, so that its answer function can be ours without touching the leaf tests'
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run_cpu_effects', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('cpu_effects_cli.exe' if sys.platform == 'win32' else 'cpu_effects_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math',
               '-ffp-model=strict', '-Wall', '-Wextra', '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in SRC] + \
              ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('cpu_effects_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def _ours(extra_sources, name, cases):
    lines = []
    for cs in cases:
        bufs = list(cs['bufs']) + [b''] * 4
        lines.append('%s 0 0 0 0 0 0 0 0 0 0 0 0 %s\n' % (name, ' '.join(leaf_run.hexbuf(b) for b in bufs[:4])))
    r = subprocess.run([str(exe())], input=''.join(lines), capture_output=True, text=True, timeout=600)
    if r.returncode:
        raise RuntimeError('cpu_effects_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    return [l.split() for l in r.stdout.splitlines()]


leaf_run.ours = _ours


def up16(x):
    return (x + 15) // 16 * 16


def bases(lens):
    """Where leaf_run.py puts each buffer (alloc(len + 16), aligned to 16, from HEAP up)."""
    out, at = [], arm_original.HEAP
    for n in lens:
        at = up16(at)
        out.append(at)
        at += n + 16
    return out


def pre(o, cs):
    o.write(ERRNO, b'\0' * 4)
    o.write(0x007A0694, b'\0' * 12)
    o.write(0x007A3A98, b'\0' * 12)
    o.call(INIT_0694)
    o.call(INIT_3A98)


def post(o, cs, out):
    out['r2'] = struct.unpack('<I', o.read(ERRNO, 4))[0]


# (3DS size, core offset, vtable)
CLASSES = {'snd_reverb': (0x108, 4), 'nw_reverb': (0x110, 0xC), 'snd_delay': (0x58, 4), 'nw_delay': (0x60, 0xC)}
FUNCS = {   # entry: (address, inventory size)
    'snd_reverb_new': (0x003E099C, 340), 'nw_reverb_new': (0x0040D2DC, 356),
    'snd_delay_new': (0x003E00A8, 156), 'nw_delay_new': (0x0040CA14, 168),
    'snd_reverb_set': (0x003E0828, 372), 'nw_reverb_set': (0x0040D150, 396),
    'snd_delay_set': (0x003DFF78, 304), 'nw_delay_set': (0x0040C8EC, 296),
    'snd_reverb_update': (0x003E0500, 500), 'nw_reverb_update': (0x0040CE44, 464),
}
# The bytes each constructor leaves (ours sets them to 0): offset ranges [a, b).
LEFT = {
    'snd_reverb': [(0x25, 0x28), (0x2C, 0x30), (0xF0, 0xF8), (0x105, 0x108)],
    'nw_reverb': [(0x2E, 0x30), (0x34, 0x38), (0xF8, 0x100), (0x10C, 0x10D), (0x10F, 0x110)],
    'snd_delay': [(0x11, 0x14), (0x3C, 0x40), (0x50, 0x55), (0x57, 0x58)],
    'nw_delay': [(0x19, 0x1C), (0x44, 0x48), (0x58, 0x5D), (0x5F, 0x60)],
}
# The delays' constructors test the channel count before their second loop; it was set to 4 just before, so the test
# never finds it 0.
CTOR_WAIVE = {'snd_delay': [(0x003E0118, 'failed'), (0x003E011C, 'held')],
              'nw_delay': [(0x0040CA90, 'failed'), (0x0040CA94, 'held')]}
LEVELS = [0x00000000, 0x80000000, 0x3F800000, 0x3F800001, 0x3F7FFFFF, 0xBF800000, 0x7FC00000, 0xFFC00000, 0x7F800000,
          0xFF800000, 0x00000001, 0x80000001, 0x3F733333, 0x3F733334, 0x3F000000, 0x3E99999A, 0xBF000000]
TIMES = [0, 1, 2, 4, 5, 6, 24, 25, 60, 100, 1200, 4000, 0x418937, 0x418938, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]
SIZES = [0, 1, 0xA0, 0x820, 0xBE0, 0xE60, 0x1000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFF60]


def junk(rng, n):
    return bytearray(rng.getrandbits(8) for _ in range(n))


def level(rng, valid=0.75):
    if rng.random() < valid:
        return struct.unpack('<I', struct.pack('<f', rng.random()))[0] if rng.random() < 0.5 else \
            rng.choice([0, 0x80000000, 0x3F800000, 0x3F733333, 0x3F733334, 0x3F7FFFFF, 0x3F000000, 0x00000001])
    return rng.choice(LEVELS)


def time(rng):
    return rng.choice(TIMES) if rng.random() < 0.6 else rng.randrange(0, 3000)


def put(b, off, fmt, *v):
    struct.pack_into(fmt, b, off, *v)


# --- reverbs ---
REC = 0x34   # the parameters (0x24 bytes), then at 0x28 a table of filter sizes
WORK = 0x40


def reverb_record(rng, rec_at, obj_at, core):
    r = junk(rng, REC)
    put(r, 0, '<III', time(rng), time(rng) if rng.random() < 0.5 else rng.choice([0, 1, 1200, 0xFFFFFFFF]), time(rng))
    put(r, 0xC, '<II', level(rng, 0.85), level(rng, 0.85))
    put(r, 0x18, '<II', level(rng, 0.85), level(rng, 0.85))
    r[0x20] = rng.choice([0, 1, 1, 2])
    r[0x21] = rng.choice([0, 1, 1, 2])
    which = rng.choice(['none', 'none', 'table', 'table', 'table', '0694', '3a98', 'self'])
    sizes = {'none': 0, 'table': rec_at + 0x28, '0694': 0x007A0694, '3a98': 0x007A3A98,
             'self': obj_at + core + 0x2C}[which]
    put(r, 0x14, '<I', sizes)
    for k in range(3):
        put(r, 0x28 + 4 * k, '<I', rng.choice(SIZES) if rng.random() < 0.3 else rng.randrange(1, 0x1000))
    return r, which


def reverb_object(rng, cls, obj_at, work_at, for_update=False):
    size, core = CLASSES[cls]
    b = junk(rng, size)
    buf = work_at if rng.random() < 0.85 else 0
    put(b, core + 0x24, '<II', buf, rng.choice([0, 1, 3, 4, 5, 0x20, WORK]) if buf else 0)
    for k in range(3):
        put(b, core + 0x2C + 4 * k, '<I', rng.choice(SIZES) if rng.random() < 0.4 else rng.randrange(0, 0x1000))
    put(b, core + 0xEC, '<II', rng.choice(TIMES), rng.choice(TIMES))
    for k in range(3):
        put(b, core + 0xF4 + 4 * k, '<I', rng.choice(SIZES))
    if for_update:   # the parameters the update reads
        put(b, core, '<III', time(rng), rng.choice([0, 1, 5, 1200, 4000, 0xFFFFFFFF, rng.randrange(0, 5000)]), time(rng))
        put(b, core + 0xC, '<II', level(rng, 0.6), level(rng, 0.6))
        put(b, core + 0x18, '<II', level(rng, 0.6), level(rng, 0.6))
    flag = rng.choice([0, 1, 1, 2])
    if cls == 'nw_reverb':
        b[0x2C] = rng.choice([0, 1])
        b[0x2D] = flag
        b[0x10C] = rng.choice([0, 1, 2])
        b[0x10E] = rng.choice([0, 1, 1, 2])
    else:
        b[0x24] = flag
        b[0x104] = rng.choice([0, 1, 1, 0xFF, 2])
    return b


def limits_fit(rng, b, core, rec):
    """Often the limits just at or just under the parameters, so each limit's refusal is met both ways."""
    if rng.random() < 0.5:
        e, _, p = struct.unpack_from('<III', rec, 0)
        put(b, core + 0xEC, '<II', max(0, e - rng.choice([0, 0, 1])) if e else 0, max(0, p - rng.choice([0, 0, 1])) if p else 0)
        for k in range(3):
            s = struct.unpack_from('<I', rec, 0x28 + 4 * k)[0]
            put(b, core + 0xF4 + 4 * k, '<I', (s - rng.choice([0, 0, 0, 1])) & 0xFFFFFFFF)


def flush():
    """Code translated before leaf_run.py adds its coverage hook (the 0xA5 check, pre's calls) runs without it."""
    arm_original.original().uc.ctl_flush_tb()


def run_entry(c, entry, cases, regs, waive=()):
    addr, size = FUNCS[entry]
    flush()
    leaf_run.run(c, addr, entry, [], cases, regs=regs, waive=waive, size=size, pre=pre, post=post)


def reverb_cases(rng, cls, n, update=False):
    size, core = CLASSES[cls]
    obj_at, rec_at, work_at = bases([size, REC, WORK])
    cases = []
    for _ in range(n):
        b = reverb_object(rng, cls, obj_at, work_at, update)
        r, _ = reverb_record(rng, rec_at, obj_at, core)
        limits_fit(rng, b, core, r)
        cases.append({'bufs': [bytes(b), bytes(r), bytes(junk(rng, WORK))], 'ptr_regs': [0, 1, 2]})
    return cases


def ctor_cases(rng, cls, n):
    size, _ = CLASSES[cls]
    cases = []
    for _ in range(n):
        b = junk(rng, size)
        for lo, hi in LEFT[cls]:
            b[lo:hi] = bytes(hi - lo)
        cases.append({'bufs': [bytes(b), bytes(junk(rng, 0x10)), bytes(junk(rng, 0x10))], 'ptr_regs': [0, 1, 2]})
    return cases


def left_check(c, cls):
    """The original's constructor over 0xA5 bytes: the bytes still 0xA5 are exactly LEFT (none it writes is 0xA5)."""
    size, _ = CLASSES[cls]
    o = arm_original.original()
    o.reset_heap()
    pre(o, None)
    at = o.alloc(size)
    o.write(at, b'\xA5' * size)
    o.call(FUNCS[cls + '_new'][0], [at])
    got = o.read(at, size)
    left = sorted(i for i in range(size) if got[i] == 0xA5)
    want = sorted(i for lo, hi in LEFT[cls] for i in range(lo, hi))
    c.check(left == want, '%s: the constructor leaves %s, ours sets %s' % (cls, [hex(i) for i in left], [hex(i) for i in want]))


@test('cpu_effects_constructors', sources=SOURCES)
def constructors(c):
    """0x003E099C, 0x0040D2DC, 0x003E00A8 and 0x0040CA14 over effects of junk (zero where the constructor leaves the
    bytes), and the start-up tables 0x005B9764 and 0x005B9780 they copy."""
    rng = random.Random(1390)
    for cls in CLASSES:
        left_check(c, cls)
        run_entry(c, cls + '_new', ctor_cases(rng, cls, 6), regs=(), waive=CTOR_WAIVE.get(cls, ()))
    for entry, addr, at in (('table_0694', INIT_0694, 0x007A0694), ('table_3a98', INIT_3A98, 0x007A3A98)):
        def table_post(o, cs, out, at=at):
            out['r0'], out['r1'], out['r3'] = struct.unpack('<III', o.read(at, 12))
            out['r2'] = 0

        def table_pre(o, cs, at=at):
            o.write(at, b'\0' * 12)
        flush()
        leaf_run.run(c, addr, entry, [], [{'bufs': [b'\0' * 16], 'ptr_regs': [3]}], regs=('r0', 'r1', 'r3'), size=28,
                     pre=table_pre, post=table_post)


@test('cpu_effects_reverb_parameters', sources=SOURCES)
def reverb_parameters(c):
    """0x003E0828 and 0x0040D150: every level at and past its bounds (NaNs, infinities, -0, denormals), filter sizes
    absent, the effect's own, a start-up table or given (zeros among them), each limit met and passed, with and
    without a work buffer (the update run then)."""
    rng = random.Random(1391)
    for cls in ('snd_reverb', 'nw_reverb'):
        run_entry(c, cls + '_set', reverb_cases(rng, cls, 700), regs=('r0', 'r2'))


@test('cpu_effects_reverb_update', sources=SOURCES)
def reverb_update(c):
    """0x003E0500 and 0x0040CE44 alone: times around the 4.888 ms floor and past 2^32 / 1000, a fused time of 0 (a
    division by 0), filter sizes negative and large, every damping bound, each high-pass byte, the clear of 0 to 64
    bytes."""
    rng = random.Random(1392)
    for cls in ('snd_reverb', 'nw_reverb'):
        run_entry(c, cls + '_update', reverb_cases(rng, cls, 300, update=True), regs=('r2',))


DREC = 0x10


def delay_cases(rng, cls, n):
    size, core = CLASSES[cls]
    cases = []
    for _ in range(n):
        b = junk(rng, size)
        r = junk(rng, DREC)
        ms = time(rng)
        put(r, 0, '<III', ms, level(rng), level(rng))
        r[0xC] = rng.choice([0, 1, 1, 2])
        b[core + 0x50] = rng.choice([0, 1, 2])
        b[core + 0x52] = rng.choice([0, 1, 1, 2])
        put(b, core + 0x4C, '<I', (ms - rng.choice([0, 0, 1])) & 0xFFFFFFFF if rng.random() < 0.5 else rng.choice(TIMES))
        cases.append({'bufs': [bytes(b), bytes(r), bytes(junk(rng, 0x10))], 'ptr_regs': [0, 1, 2]})
    return cases


@test('cpu_effects_delay_parameters', sources=SOURCES)
def delay_parameters(c):
    """0x003DFF78 and 0x0040C8EC: the levels at and past their bounds, delays to a frame count of 0 and past
    2^32 / 1000, the limit met and passed, four channels allowed or not, with and without a work buffer."""
    rng = random.Random(1393)
    for cls in ('snd_delay', 'nw_delay'):
        run_entry(c, cls + '_set', delay_cases(rng, cls, 500), regs=('r0', 'r2'))
