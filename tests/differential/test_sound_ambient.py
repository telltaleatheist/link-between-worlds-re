"""A 3D sound frame by frame (docs/sound.md, "A 3D sound each frame"): the set-up's copy of the 3D parameters
(0x0040D818, with the allocator 0x0058E99C), then each frame the listener and the sound's actor moved, nw::snd's
per-sound update (0x0040DB4C) and the command 8 it sends (0x0040D65C), run as the original in Unicorn and as ours
(tests/audio/sound_ambient_cli.cpp) on the same runs. After each frame the sound's 3D part (+0x1C to +0x60: what it
keeps, its copy of the 3D parameters, the AmbientParam and its actor's three values) and the command's +0x14 to +0x38
are compared bit for bit.

On the original's side the engine, its owner, the manager with its ring of listeners and the pool at its +0x08
(0x0041D79C), the actor (vtables 0x006F0268 and 0x006F028C) and the sound are laid out in the test heap. The sound's
vtable answers as a started sound in the pause state 0 (slot +0x14 ready, +0x20 an object with nothing set, +0x28 the
ramps' step left out) and its slot +0x30 is 0x0040D65C; the sound thread's command calls (0x00412BB4, 0x00412A3C,
0x00412C68) are answered by the test, and the command of kind 8 is read. Ours has no pool: a sound always has room
for its copy, as the game's pool has a slot for every sound (docs/sound.md). Runs are drawn from a fixed seed: each
engine and none, the set-up with and without each part, an argument of another size, the listener and the actor
moving, the actor's own volume, pitch and pan, ramps on their way, the sound's own parameters, its sound player's
(+0x40 to +0x54: as the constructor leaves them, as Link flat on a wall or the Hint Glasses set them, and drawn), a
biquad filter of the sound's own, its player's and the 3D part's, NaN in places; every
instruction and both ways of every condition of the copy, the allocator, the actor's update, the update's 3D part
(0x0040DD34 to 0x0040DE8C) and 0x0040D65C run but those waived. Needs ALBW_CODE_BIN only."""
import random
import struct
import subprocess
import sys
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'objects'))
import arm_original  # noqa: E402
import native  # noqa: E402
import objects_run  # noqa: E402  (the condition test and the literal finder)
import startup_run  # noqa: E402
import test_sound_3d_update as t3d  # noqa: E402
from check import test  # noqa: E402

ROOT = native.ROOT
BUILT = ['tests/audio/sound_ambient_cli.cpp'] + startup_run.GAME
SRC = BUILT + ['tests/native/quiet_faults.h', 'src/game/sound/sound_parts.h','src/game/sound/sound_library.h', 'src/game/sound/sound_system.h',
               'src/platform/audio/sound_ambient.h', 'src/platform/audio/sound_command.h',
               'src/crt/arm_mathf.h', 'src/crt/arm_mathf_tables.h', 'src/crt/arm_mul_fz.h', 'src/crt/arm_arith.h',
               'src/crt/arm_float.h', 'tests/objects/game_tables_env.h', 'tests/differential/test_sound_3d_update.py',
               'tests/differential/test_sound_ambient.py']
UPDATE, SET_INFO, POOL_INIT, SET_POSITION, COMMAND8 = 0x0040DB4C, 0x0040D818, 0x0041D79C, 0x00408794, 0x0040D65C
CMD_OWNER, CMD_ALLOC, CMD_SEND = 0x00412BB4, 0x00412A3C, 0x00412C68
VT_ACTOR, VT_ACTOR2 = 0x006F0268, 0x006F028C
BX_LR = 0xE12FFF1E
FUNCS = {0x0040D818: 76, 0x0058E99C: 84, 0x0058F414: 40, 0x0040D65C: 428,
         0x0040DD34: 0x0040DE90 - 0x0040DD34}   # docs/port-inventory.tsv; the update's 3D part
_exe = []
f32 = t3d.f32
NAN = t3d.NAN


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_ambient_cli.exe' if sys.platform == 'win32' else 'sound_ambient_cli')
        cmd = [native.compiler(), '-std=c++20', '-O1', '-Wall', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'tests' / 'objects')] + \
              [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_ambient_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def returns(value):
    """ldr r0, [pc]; bx lr; the value (the MPCore is ARMv6K: no movw or movt)."""
    return [0xE59F0000, BX_LR, value]


def ramp(rng, done=None):
    """A MoveValue: origin, target, frames, count."""
    if done is None:
        done = rng.random() < 0.5
    frames = rng.choice([0, 1, 5, 30])
    count = frames if done else rng.randint(0, max(frames - 1, 0))
    return [f32(rng.uniform(0, 1.2)), f32(rng.uniform(0, 1.2)), frames, count]


def run_words(r):
    w = [0, r['kind'], r['view'], r['a2']] + r['angles'] + [r['m1C'], r['m20'], r['m24'], r['m40'], r['m44'],
                                                            r['m48']] + r['at80'] + \
        [r['count'], r['mm1C'], r['mm20'], r['mm24'], r['mm28'], len(r['listeners'])]
    for l in r['listeners']:
        w += l['m00'] + [l['m48'], l['m4C'], l['m50'], l['m54'], l['m58'], l['m5C']]
    w += [r['am64']] + r['am68'] + [r['am80'], r['has'], r['argSize']] + r['pos'] + r['step'] + \
        [r['aflags'], r['am1C'], r['auser'], r['ratio'], r['curve'], r['id'], r['soundActor']]
    return ' '.join('%x' % (v & 0xFFFFFFFF) for v in w)


def frame_words(r, fr):
    w = [1] + (fr['listener'] if r['listeners'] else []) + fr['at'] + [fr['user']] + fr['actor'] + \
        [fr['playerVolume']] + fr['volume'] + fr['fade'] + fr['pause'] + fr['own'] + fr['player'] + fr['biquad']
    return ' '.join('%x' % (v & 0xFFFFFFFF) for v in w)


class Original:
    def __init__(self):
        self.o = o = arm_original.original()
        o.write(arm_original.DATA, o.data_as_loaded)
        self.user = 0
        self.cmd = None
        self.owner_obj = 0
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, self._user, begin=t3d.USER_PARAM, end=t3d.USER_PARAM),
                      o.uc.hook_add(UC_HOOK_CODE, self._cmd_owner, begin=CMD_OWNER, end=CMD_OWNER),
                      o.uc.hook_add(UC_HOOK_CODE, self._cmd_alloc, begin=CMD_ALLOC, end=CMD_ALLOC),
                      o.uc.hook_add(UC_HOOK_CODE, self._cmd_send, begin=CMD_SEND, end=CMD_SEND)]
        o.uc.ctl_flush_tb()

    def _ret(self, uc, r0=None):
        if r0 is not None:
            uc.reg_write(A.UC_ARM_REG_R0, r0)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _user(self, uc, addr, size, _):
        self._ret(uc, self.user)

    def _cmd_owner(self, uc, addr, size, _):
        self._ret(uc, self.owner_obj)

    def _cmd_alloc(self, uc, addr, size, _):
        buf = self.o.alloc(0x40)
        self.o.write(buf, b'\0' * 0x40)
        self._ret(uc, buf)

    def _cmd_send(self, uc, addr, size, _):
        cmd = uc.reg_read(A.UC_ARM_REG_R1)
        if self.o.read(cmd + 4, 1)[0] == 8:
            self.cmd = self.o.read(cmd + 0x14, 0x28)
        self._ret(uc)

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()

    def w32(self, at, vals):
        self.o.write(at, struct.pack('<%dI' % len(vals), *[v & 0xFFFFFFFF for v in vals]))

    def start(self, r):
        o, w32 = self.o, self.w32
        o.reset_heap()
        owner = o.alloc(0xA4)
        o.write(owner, b'\0' * 0xA4)
        o.write(owner + 0xA2, bytes([r['a2']]))
        w32(owner + 0x80, r['at80'])
        e = o.alloc(0x4C)
        o.write(e, b'\0' * 0x4C)
        w32(e, [t3d.VT_GAME if r['kind'] == 1 else t3d.VT_PLAIN] + r['angles'])
        if r['kind'] == 1:
            w32(e + 0x14, [owner, owner + 0x80, r['m1C'], r['m20'], r['m24']])
            w32(e + 0x40, [r['m40'], r['m44']])
            o.write(e + 0x48, bytes([r['m48']]))
        m = o.alloc(0x3C)
        ls = [o.alloc(0x6C) for _ in r['listeners']]
        ring = m + 0x10
        chain = [ring] + [l + 0x64 for l in ls] + [ring]
        w32(m, [t3d.VT_MANAGER, t3d.VT_MANAGER2, 0, r['count'], chain[1], chain[-2], 0 if r['kind'] == 2 else e,
                r['mm1C'], r['mm20'], r['mm24'], r['mm28'], 0, 0, 0, 0])
        for i, (l, d) in enumerate(zip(ls, r['listeners'])):
            w32(l, d['m00'] + [d['m48'], d['m4C'], d['m50'], d['m54'], d['m58'], d['m5C'], 1])
            w32(l + 0x64, [chain[i + 2], chain[i]])
        slots = 4
        work = o.alloc(0x2C * slots + 4)
        o.call(POOL_INIT, [m + 8, work, 0x2C * slots, 0x2C])
        actor = o.alloc(0x84)
        o.write(actor, b'\0' * 0x84)
        w32(actor, [VT_ACTOR])
        w32(actor + 0x58, [VT_ACTOR2, m, 0, r['am64']] + r['am68'])
        o.write(actor + 0x80, bytes([r['am80'], 1, 1]))
        # The sound as 0x0040D440 leaves it, started in the pause state 0.
        snd = o.alloc(0x110)
        o.write(snd, b'\0' * 0x110)
        retblob = o.alloc(0x20)
        o.write(retblob, b'\0' * 0x20)
        vt = o.alloc(0x40)
        ready = o.stub([0xE3A00001, BX_LR], 0)                     # mov r0, #1; bx lr
        blob = o.stub(returns(retblob), 1)
        ret = o.stub([BX_LR], 2)
        w32(vt, [ret] * 16)
        w32(vt + 0x14, [ready])
        w32(vt + 0x20, [blob])
        w32(vt + 0x30, [COMMAND8])
        player = o.alloc(0x5C)
        o.write(player, b'\0' * 0x5C)
        w32(snd, [vt])
        w32(snd + 0x10, [player, actor if r['soundActor'] else 0])
        w32(snd + 0x30, [f32(1.0), f32(1.0), 0, 0, 0, 0, 0, 0xFFFFFFFF, 0, 0, f32(1.0), f32(1.0), 0])
        w32(snd + 0x84, [f32(1.0), f32(1.0), 0, 0])
        o.write(snd + 0x95, bytes([1]))
        o.write(snd + 0x9A, bytes([0xFF]))
        o.write(snd + 0x9C, bytes([1]))
        w32(snd + 0xAC, [r['id']])
        w32(snd + 0xC4, [f32(1.0), 0, f32(1.0), 0, 0, 0, 0, 0, 0])
        self.owner_obj = o.alloc(0x188)
        o.write(self.owner_obj, b'\0' * 0x188)
        a = o.alloc(0x2C)
        w32(a, r['pos'] + r['step'] + [r['aflags'], r['am1C'], r['auser'], r['ratio'], r['curve']])
        info = o.alloc(0x14)
        has = r['has']
        w32(info, [m if has & 1 else 0, actor + 0x58 if has & 2 else 0, m + 4 if has & 4 else 0, a, r['argSize']])
        w32(t3d.VIEW, [0x00700000 if r['view'] else 0])
        o.call(SET_INFO, [snd, info])
        self.m, self.ls, self.actor, self.snd = m, ls, actor, snd

    def frame(self, r, fr):
        o, w32, snd = self.o, self.w32, self.snd
        if self.ls:
            w32(self.ls[0] + 0x30, fr['listener'])
        p = o.alloc(12)
        w32(p, fr['at'])
        o.call(SET_POSITION, [self.actor, p])
        self.user = fr['user'] & 0xFFFFFFFF
        w32(self.actor + 0x48, fr['actor'])
        player = o.read_u32(snd + 0x10)
        w32(player + 0x3C, [fr['playerVolume']] + fr['player'])
        o.write(snd + 0x9A, bytes([fr['biquad'][0] & 0xFF]))
        w32(snd + 0xD4, fr['biquad'][1:])
        w32(snd + 0x64, fr['fade'])
        w32(snd + 0x74, fr['pause'])
        w32(snd + 0xB4, fr['volume'])
        w32(snd + 0xD0, [fr['own'][0]])
        w32(snd + 0xD8, fr['own'][1:5])
        w32(snd + 0xC8, fr['own'][5:])
        self.cmd = None
        o.call(UPDATE, [snd])
        if self.cmd is None:
            raise RuntimeError('the update sent no command 8')
        rd = lambda at, n: list(struct.unpack('<%dI' % n, o.read(at, 4 * n)))
        k = rd(snd + 0x1C, 5)
        out = [(1 if k[0] else 0) | (2 if k[1] else 0) | (4 if k[2] else 0) | (8 if k[3] else 0), k[4]]
        if k[3]:
            arg = rd(k[3], 11)
            arg[10] &= 0xFFFF
            out += arg
        out += rd(snd + 0x30, 13)
        out += list(struct.unpack('<10I', self.cmd))
        return ' '.join('%08x' % v for v in out)


class Coverage(t3d.Coverage):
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


def runs():
    rng = random.Random(259)
    out = []

    def fl(lo, hi):
        return f32(rng.uniform(lo, hi))

    def place():
        return [fl(-30, 30), fl(-10, 10), fl(-30, 30)]

    for i in range(320):
        kind = rng.choice([0, 1, 1, 1, 2])
        listeners = [t3d.listener(pos=(rng.uniform(-20, 20), rng.uniform(-5, 5), rng.uniform(-20, 20)),
                                  matrix=t3d.rotation_y(rng.uniform(-3.2, 3.2)) if rng.random() < 0.5 else None,
                                  near=rng.choice([6.0, 0.5, 30.0]), least=rng.choice([1.0, 0.0, 5.0]),
                                  unit=rng.choice([1.0, 10.0]))
                     for _ in range(rng.choice([1, 1, 1, 2] + ([0] if kind == 0 else [])))]
        has = 7 if rng.random() < 0.8 else rng.choice([5, 4, 6])
        r = dict(kind=kind, view=0 if rng.random() < 0.05 else 1, a2=1,
                 angles=[f32(v) for v in (0.785398185, 0.523598790, 2.09439516, 0.0)],
                 m1C=fl(-5, 15), m20=rng.choice([fl(0, 1), f32(0.29641333)]), m24=rng.choice([fl(0, 1), 0]),
                 m40=0, m44=fl(0, 1), m48=rng.choice([0, 1, 1]), at80=[f32(v) for v in (0.0, -1.0, 0.0)],
                 count=1, mm1C=0x20, mm20=rng.choice([f32(0.9), fl(0, 1)]),
                 mm24=rng.choice([0, f32(340.0), f32(20.0)]), mm28=rng.randint(0, 4), listeners=listeners,
                 am64=rng.getrandbits(32), am68=place() + [0, 0, 0], am80=rng.choice([0, 1]), has=has,
                 argSize=0x2C if rng.random() < 0.95 else rng.choice([0x28, 0x30, 0]),
                 pos=place(), step=[0, 0, 0], aflags=rng.choice([0x3F, 0x1F, 0x01, 0x05, 0x10, 0x00]),
                 am1C=rng.getrandbits(32), auser=rng.getrandbits(32), ratio=rng.choice([f32(0.5), fl(0, 1)]),
                 curve=rng.choice([1, 2]) | (rng.choice([0, 0, 32]) << 8), id=0x01000000 + rng.randrange(400),
                 soundActor=0 if rng.random() < 0.1 else 1)
        frames = []
        at = r['am68'][:3]
        lpos = listeners[0]['m00'][12:15] if listeners else [0, 0, 0]
        for k in range(rng.choice([1, 4, 10, 16])):
            if rng.random() < 0.7:   # the actor walks
                at = [f32(t3d_struct_f(v) + rng.uniform(-2, 2)) for v in at]
            if rng.random() < 0.5:   # the listener walks
                lpos = [f32(t3d_struct_f(v) + rng.uniform(-2, 2)) for v in lpos]
            speed = [fl(-2, 2), 0, fl(-2, 2)] if rng.random() < 0.3 else [0, 0, 0]
            own = [0, 0, 0, 0, 0, 0, f32(1.0)] if rng.random() < 0.6 else [fl(-1, 1), fl(-1, 0.5), fl(0, 1), fl(0, 1), fl(-1, 1),
                                                                          fl(-1, 1), fl(0.5, 2)]
            actor = [f32(1.0), f32(1.0), 0] if rng.random() < 0.7 else [fl(0, 1.5), fl(0.5, 2), fl(-1, 1)]
            fr = dict(listener=lpos + speed, at=list(at), user=rng.choice([0, 0, 0x40000000, 5 << 18]),
                      actor=actor, playerVolume=rng.choice([f32(1.0), fl(0, 1.5)]),
                      volume=ramp(rng), fade=ramp(rng), pause=ramp(rng, True), own=own)
            if rng.random() < 0.02:   # NaN somewhere
                key = rng.choice(['at', 'actor', 'own'])
                fr[key] = list(fr[key])
                fr[key][rng.randrange(len(fr[key]))] = NAN
            frames.append(fr)
        out.append((r, frames))
    # The sound player's settings and the sound's own biquad (+0x9A, +0xD4), from a seed of their own.
    rng = random.Random(418)   # fl's too, from here on
    states = [[0, -1, 0, 0, 0, 0], [0, 2, f32(0.7), f32(-0.1), f32(1.0), f32(1.0)],   # 0x00407FA4's; 0x00293F60's in a wall
              [f32(-0.5), 2, 0, f32(-0.0), f32(1.0), 0], [0, 2, 0, 0, 0, 0]]   # with the Hint Glasses; 0x0029536C's
    for _, frames in out:
        player = states[0]
        for fr in frames:
            if rng.random() < 0.4:
                player = rng.choice(states) if rng.random() < 0.6 else \
                    [fl(-1, 1), rng.choice([-1, 0, 1, 2, 3, 4, 5]), fl(0, 1), fl(-1, 1), fl(-1, 1), fl(-1, 1)]
                if rng.random() < 0.05:
                    player = list(player)
                    player[rng.choice([0, 2, 3, 4, 5])] = NAN
            fr['player'] = player
            fr['biquad'] = [rng.choice([0, 1, 2, 5]), fl(0, 1)] if rng.random() < 0.1 else [-1, fl(0, 1)]
    return out


def t3d_struct_f(w):
    return struct.unpack('<f', struct.pack('<I', w & 0xFFFFFFFF))[0]


WAIVE = [
    ('a pool with no slot left: the game\'s pool has one for every sound (docs/sound.md), and ours has none to run '
     'out', [(0x0058E9C0, 'held'), (0x0058E9C4, 'held')]),
    ('the update\'s count (+0xA4) is past 0 whenever the update reaches its 3D part (docs/sound.md)',
     [(0x0040DD9C, 'held')]),
    ('+0x9E is 2 only after a mute in state 1, and nothing in nw::snd stores 1 or 3 there: 0x0040D4A0 and 0x00111160 '
     'store 0, 0x0040E000 0 from 3 and 0x0040E014 2 from 1 (docs/sound.md)',
     [(0x0040D688, 'held'), (0x0040D68C, 'held')]),
]


@test('sound_ambient', sources=SRC)
def sound_ambient(c):
    rs = runs()
    orig = Original()
    cover = Coverage(orig.o)
    theirs, lines = [], []
    try:
        for r, frames in rs:
            orig.start(r)
            lines.append(run_words(r))
            for fr in frames:
                theirs.append(orig.frame(r, fr))
                lines.append(frame_words(r, fr))
    finally:
        orig.close()
    cover.check(c, WAIVE)
    p = subprocess.run([str(exe())], input=''.join(l + '\n' for l in lines), capture_output=True, text=True,
                       timeout=900)
    c.check(p.returncode == 0, 'sound_ambient_cli stopped with %d: %s' % (p.returncode, p.stderr[-800:]))
    ours = p.stdout.splitlines()
    c.check(len(ours) == len(theirs), 'ours answered %d of %d frames' % (len(ours), len(theirs)))
    bad = [(i, t, u) for i, (t, u) in enumerate(zip(theirs, ours)) if t != u]
    for i, t, u in bad[:8]:
        c.check(False, 'frame %d: the original %s, ours %s' % (i, t, u))
    c.check(not bad, '%d of %d frames differ' % (len(bad), len(theirs)))
