"""A 3D sound's start priority (docs/sound.md, "A 3D sound's start priority"): the 3D actor's start (0x00408628, with
0x004088D0, 0x00407970, 0x0040D9A0, 0x00408F94 and 0x00408BD8) runs as the original in Unicorn and as ours
(tests/audio/sound_3d_cli.cpp) on the same cases, and each prints the same line.

On the original's side the archive's reads (0x005697E0, 0x00569884) and command 0x0A (0x0040D5F4) are answered and
recorded at their entries. nw::snd's set-up (0x0040A7EC) is entered as far as the priority: its frame is laid out as its
prologue would, and the original's own 0x0040A8D4 to 0x0040A908 runs (the hold, the ambient priority through the manager
and the engine, the sum and `usat #7`), then it returns 0. The engine is the game's own (its slot +0x10 is 0x002569FC,
run on both sides), with an owner, one listener and the game's view (0x00708998) as the case has them, and the sound
system's user parameter (0x00588174) answered with the case's; its arguments and what it was handed are recorded at its
entry. The priority it gives is the listener's distance's (0x00409940). Ours computes the priority with
GameSoundLibrary::startPriority, the library's own code. Needs ALBW_CODE_BIN only."""
import random
import struct
import subprocess
import sys

from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A

import arm_original
import native
import startup_run
from check import test

ROOT = native.ROOT
AUDIO = ['src/platform/audio/game_sound_library.cpp', 'src/platform/audio/csar.cpp', 'src/platform/audio/ctr_wave.cpp',
         'src/platform/audio/mixer/adpcm.cpp', 'src/platform/audio/mixer/mixer.cpp',
         'src/platform/audio/mixer/effects.cpp', 'src/platform/fs/romfs.cpp', 'src/platform/audio/sound_player.cpp',
         'src/platform/audio/sequencer.cpp', 'src/platform/audio/seq_math.cpp', 'src/platform/audio/ctr_seq.cpp',
         'src/platform/audio/ctr_bank.cpp']
KIT = ['extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
BUILT = ['tests/audio/sound_3d_cli.cpp'] + AUDIO + KIT + startup_run.GAME
SRC = BUILT + ['src/platform/audio/game_sound_library.h', 'src/platform/audio/sound_limits.h',
               'src/game/sound/sound_library.h', 'src/game/sound/sound_parts.h', 'src/game/sound/sound_system.h',
               'tests/differential/test_sound_3d.py']
START_3D, INFO_3D, USER, CMD_0A = 0x00408628, 0x005697E0, 0x00569884, 0x0040D5F4
SETUP, SETUP_PRIORITY, SETUP_PRIORITY_END = 0x0040A7EC, 0x0040A8D4, 0x0040A90C
MANAGER_SLOT_C, ENGINE_SLOT_C = 0x00408F94, 0x00408BD8
FIELDS = ['hold', 'base', 'id', 'm81', 'm54', 'mgr', 'engine', 'player', 'found', 'flags', 'ratio', 'curve', 'm09',
          'user', 'view', 'a2', 'own', 'mm1c', 'near', 'unit', 'after', 'before', 'm64']
GAME_ENGINE, VT_GAME, VIEW, USER_PARAM = 0x002569FC, 0x006D68A0, 0x00708998, 0x00588174
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_3d_cli.exe' if sys.platform == 'win32' else 'sound_3d_cli')
        cmd = [native.compiler(), '-std=c++20', '-O1', '-Wall', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'src/platform/audio'),
               '-I' + str(ROOT / 'tests' / 'objects'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'include'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'third_party')] + \
              [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_3d_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def f32(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def case(**kw):
    c = dict(hold=0, base=0x40, id=0x01000010, m81=1, m54=1, mgr=1, engine=1, player=1, found=1, flags=0x1F,
             ratio=f32(0.5), curve=1, m09=0, user=0xFFFFFFFF, view=1, a2=1, own=0, mm1c=0x20, near=f32(1.0),
             unit=f32(1.0), after=0, before=0, m64=0,
             pos=[f32(v) for v in (1.5, -2.0, 300.25, 0.125, 0.0, -0.5)], lpos=[0, 0, 0])
    c.update(kw)
    return c


def line(c):
    return ' '.join('%x' % (c[k] & 0xFFFFFFFF) for k in FIELDS) + ' ' + ' '.join('%x' % p for p in c['pos'] + c['lpos'])


class Original:
    """The 3D actor, its manager and engine, an archive player and a handle in the original's memory."""

    def __init__(self):
        self.o = o = arm_original.original()
        o.reset_heap()
        self.actor = o.alloc(0x90)
        self.player = o.alloc(0x10)
        self.archive = o.alloc(0x10)
        self.manager = o.alloc(0x40)
        self.mvt = o.alloc(0x20)
        self.engine = o.alloc(0x4C)
        self.owner = o.alloc(0xA4)
        self.listener = o.alloc(0x6C)
        self.handle = o.alloc(4)
        self.hold = o.alloc(4)
        self.sound = o.alloc(0x10)
        o.write(self.mvt, struct.pack('<8I', 0, 0, 0, MANAGER_SLOT_C, 0, 0, 0, 0))
        o.write(self.manager, struct.pack('<I', self.mvt))
        o.write(self.player + 4, struct.pack('<I', self.archive))
        uc = o.uc
        self.hooks = [uc.hook_add(UC_HOOK_CODE, fn, begin=a, end=a) for a, fn in
                      [(INFO_3D, self._info), (USER, self._user), (CMD_0A, self._cmd), (SETUP, self._setup),
                       (SETUP_PRIORITY_END, self._setup_end), (GAME_ENGINE, self._engine),
                       (USER_PARAM, self._user)]]
        uc.ctl_flush_tb()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()

    def r(self, reg):
        return self.o.uc.reg_read(reg)

    def ret(self, r0):
        uc = self.o.uc
        uc.reg_write(A.UC_ARM_REG_R0, r0)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _info(self, uc, addr, size, _):
        c = self.c
        if c['found']:
            self.o.write(self.r(A.UC_ARM_REG_R2), struct.pack('<IIBB', c['flags'], c['ratio'], c['curve'], c['m09']))
        self.ret(1 if c['found'] else 0)

    def _user(self, uc, addr, size, _):
        self.ret(self.c['user'])

    def _cmd(self, uc, addr, size, _):
        self.sent = (self.r(A.UC_ARM_REG_R0), self.r(A.UC_ARM_REG_R1) & 0xFF)
        self.ret(0)

    def _setup(self, uc, addr, size, _):
        # The set-up's prologue (push of r0-r11 and lr, then 0xA4 more: 0xC8 in all) laid out, so the priority's
        # code finds the handle, id and hold where it reads them; the caller's registers kept for the return.
        o = self.o
        sp = self.r(A.UC_ARM_REG_SP)
        self.saved = [self.r(A.UC_ARM_REG_R4 + i) for i in range(8)] + [sp, self.r(A.UC_ARM_REG_LR)]
        amb = self.r(A.UC_ARM_REG_R3)
        self.amb = struct.unpack('<5I', o.read(amb, 20)) if amb else None
        self.arg = o.read(self.amb[3], 0x2A).hex() if amb else None
        frame = sp - 0xC8
        o.write(frame + 0x94, struct.pack('<4I', *[self.r(A.UC_ARM_REG_R0 + i) for i in range(4)]))
        o.write(frame + 0x48, struct.pack('<I', self.c['base'] & 0xFFFFFFFF))
        uc.reg_write(A.UC_ARM_REG_R7, amb)
        uc.reg_write(A.UC_ARM_REG_SP, frame)
        uc.reg_write(A.UC_ARM_REG_PC, SETUP_PRIORITY)
        self.reached = True

    def _setup_end(self, uc, addr, size, _):
        self.result = (self.r(A.UC_ARM_REG_SB), self.r(A.UC_ARM_REG_R5), self.r(A.UC_ARM_REG_FP))
        if self.c['after']:
            self.o.write(self.handle, struct.pack('<I', self.sound))
        for i, v in enumerate(self.saved[:8]):
            uc.reg_write(A.UC_ARM_REG_R4 + i, v)
        uc.reg_write(A.UC_ARM_REG_SP, self.saved[8])
        uc.reg_write(A.UC_ARM_REG_R0, 0)
        uc.reg_write(A.UC_ARM_REG_PC, self.saved[9])

    def _engine(self, uc, addr, size, _):
        sp = self.r(A.UC_ARM_REG_SP)
        flags, out = struct.unpack('<II', self.o.read(sp, 8))
        self.seen = (self.r(A.UC_ARM_REG_R1), self.r(A.UC_ARM_REG_R2), self.r(A.UC_ARM_REG_R3), flags,
                     self.o.read(out, 0x28).hex())

    def run(self, c):
        o = self.o
        self.c, self.sent, self.reached, self.amb, self.seen, self.result = c, None, False, None, None, None
        actor = bytearray(0x90)
        struct.pack_into('<I', actor, 4, self.archive)   # the actor's archive player: read and passed on only
        actor[0x54] = c['m54']
        struct.pack_into('<III', actor, 0x5C, self.manager if c['mgr'] else 0, self.player if c['player'] else 0,
                         c['m64'])
        struct.pack_into('<6I', actor, 0x68, *c['pos'])
        actor[0x81] = c['m81']
        o.write(self.actor, actor)
        o.write(self.manager + 0x18, struct.pack('<I', self.engine if c['engine'] else 0))
        # The game's engine (0x00109D78's layout), its owner, and the manager's one listener (0x0010C5EC's).
        w = lambda at, vals: o.write(at, struct.pack('<%dI' % len(vals), *[v & 0xFFFFFFFF for v in vals]))
        o.write(self.engine, b'\0' * 0x4C)
        w(self.engine, [VT_GAME, 0, 0, 0, 0, self.owner, self.owner + 0x80, f32(0.0), f32(0.25), f32(0.25)])
        o.write(self.engine + 0x48, bytes([c['own']]))
        o.write(self.owner, b'\0' * 0xA4)
        o.write(self.owner + 0xA2, bytes([c['a2']]))
        w(self.owner + 0x80, [f32(0.0), f32(-1.0), f32(0.0)])
        w(self.listener, [f32(1), 0, 0, 0, 0, f32(1), 0, 0, 0, 0, f32(1), 0] + c['lpos'] + [0, 0, 0] +
          [f32(6.0), c['near'], c['unit'], 0, f32(0.5), f32(1.0), 1, self.manager + 0x10, self.manager + 0x10])
        w(self.manager + 0xC, [1, self.listener + 0x64, self.listener + 0x64])
        w(self.manager + 0x1C, [c['mm1c'], f32(0.9), 0, 3])
        w(VIEW, [0x00700000 if c['view'] else 0])
        o.write(self.handle, struct.pack('<I', self.sound if c['before'] else 0))
        o.write(self.hold, struct.pack('<I', c['hold']))
        r = o.call(START_3D, [self.actor, self.handle, c['id'], 0, self.hold])[0] & 0xFF
        text = 'r=%x' % r
        if self.reached:
            amb = self.amb
            text += ' amb=%d' % (1 if amb else 0)
            if amb:
                name = lambda v, want, n: n if v == want else ('0' if v == 0 else '?')
                text += ' m=%s a=%s al=%s sz=%x arg=%s' % (
                    name(amb[0], self.manager, 'M'), name(amb[1], self.actor + 0x58, 'A'),
                    name(amb[2], self.manager + 4, 'M4'), amb[4], self.arg)
            text += ' eng=%d' % (1 if self.seen else 0)
            if self.seen:
                mgr, arg, i, flags, init = self.seen
                text += ' ef=%x eid=%x emgr=%s earg=%s init=%s' % (
                    flags, i, 'M' if mgr == self.manager else '?', 'same' if amb and arg == amb[3] else 'other', init)
            text += ' hb=%x am=%x pr=%x' % self.result
        if self.sent:
            text += ' c0a=%s:%x' % ('S' if self.sent[0] == self.sound else '?', self.sent[1])
        return text


def ours(cases):
    r = subprocess.run([str(exe())], input=''.join(line(c) + '\n' for c in cases), capture_output=True, text=True,
                       timeout=120)
    out = r.stdout.splitlines()
    if r.returncode:
        out.append('exit %d: %s' % (r.returncode, r.stderr.strip()[-200:]))
    return out


def cases():
    """Each branch by hand, then random ones (a fixed seed)."""
    named = {
        'not a 3D actor set up': case(m81=0),
        'not set up, a sound held: nothing sent': case(m81=0, before=1),
        'not an actor set up, a sound held: 0x10 and command 0x0A with 3': case(m54=0, before=1),
        'the priorities add': case(base=0x40, mm1c=-0x40, pos=[f32(v) for v in (0, 0, 3.0, 0, 0, 0)]),
        'held one less': case(hold=1, base=0x40, mm1c=-0x40, pos=[f32(v) for v in (0, 0, 3.0, 0, 0, 0)]),
        'a held 0 is -1 before the ambient part': case(hold=1, base=0, mm1c=-0x10, curve=2, pos=[f32(v) for v in (0, 0, 1.5, 0, 0, 0)]),
        'past 127: 127': case(base=0x7F, mm1c=-0x40),
        'below 0: 0': case(base=0, mm1c=0x40),
        'a wrapped sum is below 0': case(base=5, mm1c=0x80000001, curve=2, ratio=f32(2.0), pos=[f32(v) for v in (0, 0, 2.0, 0, 0, 0)]),
        'a large base from the start info': case(base=200, mm1c=0x100, curve=2, pos=[f32(v) for v in (0, 0, 1.4, 0, 0, 0)]),
        'flags bit 1 clear: 0x1000000': case(flags=0x1D, mm1c=-0x10),
        'flags bit 1 set: 0x1000002': case(flags=0x02, mm1c=-0x10),
        'no 3D information: the defaults, the user parameter still read': case(found=0, user=0x1234, mm1c=-0x30),
        'curve 0 is 1': case(curve=0), 'curve 2 stays': case(curve=2), 'curve 3 is 1': case(curve=3),
        'curve 0xFF is 1': case(curve=0xFF),
        'the last byte and the ratio': case(m09=0x5A, ratio=f32(0.75), m64=0xDEADBEEF),
        'no archive player: no reads': case(player=0, mm1c=-0x30),
        'no manager: no ambient part': case(mgr=0, base=0x50),
        'a manager with no engine: 0': case(engine=0, base=0x50),
        'no game view: the engine gives nothing': case(view=0, base=0x30, mm1c=-0x40),
        'the owner\'s +0xA2 clear: the engine gives nothing': case(a2=0, base=0x30, mm1c=-0x40),
        'the engine\'s own place (+0x48)': case(own=1, base=0x30, mm1c=-0x40, lpos=[f32(v) for v in (0, 4.0, 0)]),
        'inside the listener\'s near distance: no priority taken': case(base=0x30, near=f32(500.0)),
        'a NaN place': case(base=0x30, pos=[0x7FC00000, 0, 0, 0, 0, 0]),
        'a sound attached: command 0x0A with 3': case(after=1, mm1c=-0x30),
    }
    rnd = random.Random(238)
    for n in range(60):
        named['random %d' % n] = case(
            hold=rnd.randint(0, 1), base=rnd.choice([0, 1, 0x40, 0x7F, 0x80, 0xFF, 0x100, rnd.randint(0, 0x200)]),
            id=rnd.choice([0x01000000 + rnd.randint(0, 3000), 0xFFFFFFFF]), m54=rnd.choice([1, 1, 1, 0]),
            mgr=rnd.choice([1, 1, 0]), engine=rnd.choice([1, 1, 0]), player=rnd.choice([1, 1, 0]),
            found=rnd.randint(0, 1), flags=rnd.getrandbits(32), ratio=f32(rnd.uniform(-2, 2)),
            curve=rnd.randint(0, 4), m09=rnd.getrandbits(8), user=rnd.getrandbits(32),
            view=rnd.choice([1, 1, 1, 0]), a2=rnd.choice([1, 1, 1, 0]), own=rnd.choice([0, 1, 0x80]),
            mm1c=rnd.choice([0x20, -0x20, 0, 0x7FFFFFFF, -0x80000000, rnd.randint(-300, 300)]),
            near=f32(rnd.choice([0.0, 1.0, 100.0, 2000.0])), unit=f32(rnd.choice([1.0, 50.0, 500.0])),
            lpos=[f32(rnd.uniform(-1000, 1000)) for _ in range(3)],
            after=rnd.randint(0, 1), before=rnd.randint(0, 1), m64=rnd.getrandbits(32),
            pos=[f32(rnd.uniform(-1000, 1000)) for _ in range(6)])
    return named


@test('sound_3d_start', sources=SRC)
def start_3d(c):
    named = cases()
    mine = ours(list(named.values()))
    c.check(len(mine) == len(named), 'ours answered %d of %d cases: %s' % (len(mine), len(named), mine[-1:]))
    orig = Original()
    try:
        for (name, k), m in zip(named.items(), mine):
            got = orig.run(k)
            c.check(got == m, '%s: original %s, ours %s' % (name, got, m))
    finally:
        orig.close()
    top = [l for l in mine if ' pr=7f' in l]
    bottom = [l for l in mine if ' pr=0' in l]
    c.check(len(top) >= 2 and len(bottom) >= 2, '%d cases reach 127 and %d reach 0' % (len(top), len(bottom)))
