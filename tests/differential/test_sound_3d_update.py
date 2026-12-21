"""The 3D engines' update of a sound's AmbientParam (docs/sound.md, "The 3D update"): the plain engine's 0x00408C50 and
the game's own 0x002569FC, each straight and through the manager's per-sound update (0x00408FD0 over 0x00408E40), with
their helpers (0x00409940, 0x00409A00, 0x00409610, 0x00409838, 0x0040C650, 0x00409A64, 0x004098FC, 0x0068B070), run as
the original in Unicorn and as ours (tests/audio/sound_3d_update_cli.cpp) on the same cases, and the AmbientParam's ten
words compared bit for bit.

On the original's side the engine, its owner (0x00256A38: +0xA2, +0x80), the manager with its ring of listeners, the
sound's 3D parameters and the AmbientParam are laid out in the test heap; the view's word (0x00708998) is set or
cleared; the sound system's user parameter (0x00588174) is answered with the case's at its entry. The float library
(powf, cosf, atan2f) and the static's guard (0x00100174) run as the original. Cases are drawn from a fixed seed at each
path's edges: every flag, the start flag, with and without the view and the owner's +0xA2, the user parameter's bits
29, 30 and 18 to 21, both curves and others, the listener inside and past its +0x4C, the sound above and below, the
line along +0x80 crossing the sound's level, beside it and in it, each pan sector and spread, the steps after the first
update, one to three listeners, the Doppler's edges, NaN in places; every instruction of these functions runs and
every condition both holds and fails but those waived. Needs ALBW_CODE_BIN only."""
import random
import struct
import subprocess
import sys
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A

import arm_original
import native
import startup_run
from check import test

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'objects'))
import objects_run  # noqa: E402  (the condition test and the literal finder)

ROOT = native.ROOT
BUILT = ['tests/audio/sound_3d_update_cli.cpp'] + startup_run.GAME
SRC = BUILT + ['src/game/sound/sound_parts.h', 'src/game/sound/sound_library.h', 'src/game/sound/sound_system.h',
               'src/crt/arm_mathf.h', 'src/crt/arm_mathf_tables.h', 'src/crt/arm_mul_fz.h', 'src/crt/arm_arith.h',
               'src/crt/arm_float.h', 'tests/objects/game_tables_env.h', 'tests/differential/test_sound_3d_update.py']
PLAIN, GAME, MANAGER = 0x00408C50, 0x002569FC, 0x00408FD0
VIEW, USER_PARAM = 0x00708998, 0x00588174
VT_PLAIN, VT_GAME, VT_MANAGER, VT_MANAGER2 = 0x006F02C0, 0x006D68A0, 0x006F02FC, 0x006F031C
FUNCS = {0x002569FC: 1760, 0x00408C50: 496, 0x00408E40: 100, 0x00408FD0: 56, 0x00409940: 192, 0x00409A00: 100,
         0x00409610: 552, 0x00409838: 196, 0x00409A64: 280, 0x004098FC: 68, 0x0040C650: 68, 0x0068B070: 4,
         0x0068B074: 192}   # docs/port-inventory.tsv
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_3d_update_cli.exe' if sys.platform == 'win32' else 'sound_3d_update_cli')
        cmd = [native.compiler(), '-std=c++20', '-O1', '-Wall', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'tests' / 'objects')] + \
              [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_3d_update_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def f32(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


NAN = 0x7FC00000
OUT_DEFAULT = [f32(1.0), f32(1.0), 0, 0, 0, 0, 0, 0, 0, 0]
IDENTITY = [f32(v) for v in (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0)]


def listener(pos=(0.0, 0.0, 0.0), matrix=None, speed=(0.0, 0.0, 0.0), near=6.0, least=1.0, unit=1.0, m58=0.5, m5C=1.0):
    return dict(m00=(matrix or IDENTITY) + [f32(v) for v in pos] + [f32(v) for v in speed], m48=f32(near),
                m4C=f32(least), m50=f32(unit), m54=0, m58=f32(m58), m5C=f32(m5C))


def case(**kw):
    c = dict(kind=1, flags=0x3F, id=0x01000010, user=0, view=1, a2=1,
             angles=[f32(v) for v in (0.785398185, 0.523598790, 2.09439516, 0.0)],
             m1C=f32(0.0), m20=f32(0.29641333), m24=f32(0.29641333), m40=0, m44=f32(0.0), m48=1,
             at80=[f32(v) for v in (0.0, -1.0, 0.0)],
             count=1, mm1C=0x20, mm20=f32(0.9), mm24=f32(0.0), mm28=3, listeners=[listener()],
             pos=[f32(v) for v in (3.0, -1.0, 8.0)], step=[0, 0, 0], aflags=0x3F, am1C=0, auser=0, ratio=f32(0.5),
             curve=1, out=list(OUT_DEFAULT))
    c.update(kw)
    return c


def words(c):
    w = [c['kind'], c['flags'], c['id'], c['user'], c['view'], c['a2']] + c['angles'] + \
        [c['m1C'], c['m20'], c['m24'], c['m40'], c['m44'], c['m48']] + c['at80'] + \
        [c['count'], c['mm1C'], c['mm20'], c['mm24'], c['mm28'], len(c['listeners'])]
    for l in c['listeners']:
        w += l['m00'] + [l['m48'], l['m4C'], l['m50'], l['m54'], l['m58'], l['m5C']]
    w += c['pos'] + c['step'] + [c['aflags'], c['am1C'], c['auser'], c['ratio'], c['curve']] + c['out']
    return ' '.join('%x' % (v & 0xFFFFFFFF) for v in w)


class Original:
    def __init__(self):
        self.o = o = arm_original.original()
        o.write(arm_original.DATA, o.data_as_loaded)   # the static's guard as loaded: the first case with +0x48 sets it
        self.user = 0
        self.hook = o.uc.hook_add(UC_HOOK_CODE, self._user, begin=USER_PARAM, end=USER_PARAM)
        o.uc.ctl_flush_tb()

    def _user(self, uc, addr, size, _):
        uc.reg_write(A.UC_ARM_REG_R0, self.user)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def close(self):
        self.o.uc.hook_del(self.hook)
        self.o.uc.ctl_flush_tb()

    def run(self, c):
        o = self.o
        o.reset_heap()
        w32 = lambda at, vals: o.write(at, struct.pack('<%dI' % len(vals), *[v & 0xFFFFFFFF for v in vals]))
        owner = o.alloc(0xA4)
        o.write(owner, b'\0' * 0xA4)
        o.write(owner + 0xA2, bytes([c['a2']]))
        w32(owner + 0x80, c['at80'])
        game = c['kind'] in (1, 2)
        e = o.alloc(0x4C)
        o.write(e, b'\0' * 0x4C)
        w32(e, [VT_GAME if game else VT_PLAIN] + c['angles'])
        if game:
            w32(e + 0x14, [owner, owner + 0x80, c['m1C'], c['m20'], c['m24']])
            w32(e + 0x40, [c['m40'], c['m44']])
            o.write(e + 0x48, bytes([c['m48']]))
        m = o.alloc(0x3C)
        ls = [o.alloc(0x6C) for _ in c['listeners']]
        nodes = [l + 0x64 for l in ls]
        ring = m + 0x10
        chain = [ring] + nodes + [ring]   # by prev: the manager, then each listener in order, then back
        w32(m, [VT_MANAGER, VT_MANAGER2, 0, c['count'], chain[1], chain[-2], 0 if c['kind'] == 4 else e, c['mm1C'],
                c['mm20'], c['mm24'], c['mm28'], 0, 0, 0, 0])
        for i, (l, d) in enumerate(zip(ls, c['listeners'])):
            w32(l, d['m00'] + [d['m48'], d['m4C'], d['m50'], d['m54'], d['m58'], d['m5C'], 1])
            w32(l + 0x64, [chain[i + 2], chain[i]])
        a = o.alloc(0x2C)
        w32(a, c['pos'] + c['step'] + [c['aflags'], c['am1C'], c['auser'], c['ratio'], c['curve']])
        out = o.alloc(0x28)
        w32(out, c['out'])
        w32(VIEW, [0x00700000 if c['view'] else 0])
        self.user = c['user'] & 0xFFFFFFFF
        if c['kind'] in (0, 1):
            o.call(PLAIN if c['kind'] == 0 else GAME, [e, m, a, c['id'], c['flags'], out])
        else:
            o.call(MANAGER, [m, a, c['id'], out])
        return ' '.join('%08x' % v for v in struct.unpack('<10I', o.read(out, 0x28)))


class Coverage:
    """Which instructions of the functions ran, and whether each condition held and failed (as test_mathf.py)."""

    def __init__(self, o):
        self.o, self.code = o, arm_original.code_bin_path().read_bytes()
        self.seen = {}
        code = self.code

        def on_code(uc, pc, sz, user):
            e = self.seen.setdefault(pc, [0, 0, 0])
            e[0] += 1
            cc = struct.unpack_from('<I', code, pc - 0x100000)[0] >> 28
            if cc < 14:
                f = uc.reg_read(A.UC_ARM_REG_CPSR) >> 28
                e[1 if objects_run._cond(cc, bool(f & 8), bool(f & 4), bool(f & 2), bool(f & 1)) else 2] += 1

        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in FUNCS.items()]
        o.uc.ctl_flush_tb()

    def check(self, c, waive):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()
        waived = {(pc, k) for reason, items in waive for pc, k in items}
        missing = []
        for a, n in FUNCS.items():
            lits = objects_run._literal_words(self.code, a, a + n)
            for pc in range(a, a + n, 4):
                if pc in lits:
                    continue
                e = self.seen.get(pc)
                if not e:
                    if (pc, 'run') not in waived:
                        missing.append('%08X never ran' % pc)
                    continue
                if struct.unpack_from('<I', self.code, pc - 0x100000)[0] >> 28 < 14:
                    if not e[1] and (pc, 'held') not in waived:
                        missing.append('%08X condition never held' % pc)
                    if not e[2] and (pc, 'failed') not in waived:
                        missing.append('%08X condition never failed' % pc)
        c.check(not missing, 'not covered: %s' % '; '.join(missing))


def rotation_y(angle):
    import math
    cs, sn = math.cos(angle), math.sin(angle)
    return [f32(v) for v in (cs, 0, sn, 0, 0, 1, 0, 0, -sn, 0, cs, 0)]


def cases():
    rng = random.Random(239)
    out = []

    def fl(lo, hi):
        return f32(rng.uniform(lo, hi))

    def some_out():
        if rng.random() < 0.4:
            return list(OUT_DEFAULT)
        return [fl(-1, 1.5), fl(0, 2), fl(-1, 1), fl(-1, 1), fl(0, 1.2), fl(0, 1), fl(0, 2), rng.randint(0, 5),
                rng.randint(-40, 10), rng.choice([0, 1])]

    def some_listener():
        return listener(pos=(rng.uniform(-30, 30), rng.uniform(-10, 10), rng.uniform(-30, 30)),
                        matrix=rotation_y(rng.uniform(-3.2, 3.2)) if rng.random() < 0.6 else None,
                        speed=(rng.uniform(-3, 3), rng.uniform(-1, 1), rng.uniform(-3, 3)) if rng.random() < 0.5
                        else (0, 0, 0),
                        near=rng.choice([6.0, 0.5, 30.0]), least=rng.choice([1.0, 0.0, 5.0, 40.0]),
                        unit=rng.choice([1.0, 10.0, 0.25]), m58=rng.choice([0.5, 2.0]), m5C=rng.choice([1.0, 0.3]))

    flag_sets = [0x3F, 0x01, 0x02, 0x03, 0x04, 0x08, 0x0C, 0x10, 0x20, 0x00, 0x1000000, 0x1000002, 0x1000003, 0x2C,
                 0x33, 0x1F, 0x37, 0x05]
    users = [0, 0x40000000, 0x20000000, 0x60000000, 0xFFFFFFFF] + [k << 18 for k in range(16)] + \
            [(k << 18) | 0x20000000 for k in (1, 6, 9)]
    for i in range(4000):
        kind = rng.choice([0, 1, 1, 1, 2, 3, 4])
        c = case(kind=kind, flags=rng.choice(flag_sets), user=rng.choice(users),
                 view=0 if rng.random() < 0.03 else 1, a2=0 if rng.random() < 0.03 else 1,
                 m1C=fl(-5, 15), m20=rng.choice([fl(0, 1), 0, f32(0.29641333)]),
                 m24=rng.choice([fl(0, 1), 0, f32(0.29641333)]), m44=fl(0, 1), m48=rng.choice([0, 1, 1, 0x80]),
                 at80=rng.choice([[f32(v) for v in (0, -1, 0)], [f32(v) for v in (0, 1, 0)],
                                  [f32(v) for v in (1, 0, 0)], [0, 0, 0],
                                  [fl(-1, 1), fl(-1, 1), fl(-1, 1)], [f32(v) for v in (0.3, -0.8, 0.5)]]),
                 count=rng.choice([1, 1, 1, 0, 2]), mm20=rng.choice([f32(0.9), f32(0.5), f32(0.6), fl(0, 1)]),
                 mm24=rng.choice([0, f32(340.0), f32(20.0), f32(3.0)]), mm28=rng.randint(0, 4),
                 listeners=[some_listener() for _ in range(rng.choice([1, 1, 1, 2, 3] + ([0] if kind in (0, 3) else [])))],
                 pos=[fl(-40, 40), fl(-12, 12), fl(-40, 40)],
                 step=[fl(-3, 3), fl(-1, 1), fl(-3, 3)] if rng.random() < 0.5 else [0, 0, 0],
                 aflags=rng.getrandbits(6), auser=0, ratio=rng.choice([f32(0.5), fl(0, 1), f32(1.0), f32(0.0)]),
                 curve=rng.choice([1, 1, 2, 2, 0, 3]) | (rng.choice([0, 0, 1, 32, 255]) << 8),
                 out=some_out())
        if rng.random() < 0.1:   # the edges' angles on each other (0x0040C650's two ends the same)
            c['angles'] = [c['angles'][0]] + rng.choice([
                [f32(0.5), f32(0.5), f32(0.1)], [0x3FC90FDB, f32(2.5), 0], [f32(0.5), 0x3FC90FDB, 0],
                [f32(0.5), 0x40490FDB, 0], [0, 0, 0]])
        if rng.random() < 0.04:   # the sound at the world's center, which no matrix turns away from it
            c['pos'] = [0, 0, 0]
        if c['listeners'] and rng.random() < 0.15:   # the sound at the listener, or straight above or below it
            l = c['listeners'][0]['m00']
            c['pos'] = [l[12], l[13] if rng.random() < 0.5 else fl(-12, 12), l[14]]
        if rng.random() < 0.03:   # NaN somewhere
            k = rng.choice(['pos', 'at80', 'step'])
            c[k] = list(c[k])
            c[k][rng.randrange(3)] = NAN
        out.append(c)
    for i in range(120):   # the game's engine's pan in each band of its spread: inside, the slope out to 1.5 times it, past
        spread = rng.uniform(0.5, 4.0)
        x = rng.choice([-1, 1]) * spread * rng.choice([rng.uniform(0, 1), rng.uniform(1, 1.5), rng.uniform(1.5, 3)])
        out.append(case(kind=1, flags=rng.choice([0x0C, 0x04, 0x3F]), m1C=0, m20=f32(1.0), m24=f32(1.0), m48=1,
                        mm20=rng.choice([f32(0.5), f32(0.6), 0x3F19999A, 0x3F19999B, f32(0.9)]),
                        pos=[f32(x), f32(-spread), f32(rng.uniform(-3, 3))], out=list(OUT_DEFAULT)))
    # The sound straight behind the listener (an angle of pi) with the back edge at pi: the only way to 0x0040C650 with
    # both its ends the same, as no angle is below -pi or between the other edges set on each other.
    for kind in (0, 1, 3):
        for pos in ((0.0, 0.0, 0.0), (0.0, 1.0, 5.0), (0.0, -2.0, 0.5)):
            out.append(case(kind=kind, flags=0x0C, m48=0, angles=[0, f32(0.5), 0x40490FDB, f32(0.25)],
                            pos=[f32(v) for v in pos], out=list(OUT_DEFAULT)))
    return out


WAIVE = [
    ('the static\'s guard (0x00100174) answers 0 only while another thread is making the static', [(0x00256B6C, 'held')]),
    ('both callers of 0x0068B070 give it a place for the distance', [(0x0068B0F8, 'held')]),
]


@test('sound_3d_update', sources=SRC)
def sound_3d_update(c):
    cs = cases()
    orig = Original()
    cover = Coverage(orig.o)
    try:
        theirs = [orig.run(k) for k in cs]
    finally:
        orig.close()
    cover.check(c, WAIVE)
    r = subprocess.run([str(exe())], input=''.join(words(k) + '\n' for k in cs), capture_output=True, text=True,
                       timeout=900)
    c.check(r.returncode == 0, 'sound_3d_update_cli stopped with %d: %s' % (r.returncode, r.stderr[-800:]))
    ours = r.stdout.splitlines()
    c.check(len(ours) == len(cs), 'ours answered %d of %d' % (len(ours), len(cs)))
    bad = [(i, t, u) for i, (t, u) in enumerate(zip(theirs, ours)) if t != u]
    for i, t, u in bad[:8]:
        c.check(False, 'case %d (%s): the original %s, ours %s' % (i, words(cs[i]), t, u))
    c.check(not bad, '%d of %d cases differ' % (len(bad), len(cs)))
