"""Link's footsteps (src/game/sound/link_steps, docs/link.md, "As he stands and walks"): 0x004EB78C (with 0x00688F58
and 0x004EBC10 run) and 0x004EBC10 alone, as the original's own code and as ours. The sound archive's lookups
(0x0057F260, 0x0056D3E4, 0x0056CAD4) are answered by the case on both sides, and 0x004EA868, which starts the sound, is
recorded. So are his voice (0x004EAF8C), what he throws (0x004EB418) and his sword put away (0x004EBA34, src/game/sound/link_sounds), up to the
actor's 0x0014E500 and 0x00150A84. The names of the ground (0x004B070C) are the original's table, read by running it."""
import pathlib
import random
import struct
import subprocess
import sys

from unicorn import UC_HOOK_CODE
import unicorn.arm_const as A

import arm_original
import native
from check import test

BUILT = ['tests/link/link_steps_cli.cpp', 'src/game/sound/link_steps.cpp', 'src/game/sound/link_sounds.cpp', 'src/game/sead/safe_string.cpp',
         'src/game/sead/random.cpp', 'src/game/common/not_ported.cpp']
SRC = BUILT + ['tests/differential/test_link_steps.py', 'src/game/sound/link_steps.h', 'src/game/sound/link_sounds.h', 'src/game/sound/sound_system.h',
               'src/game/app/game_input.h', 'src/game/common/world_objects.h', 'src/game/common/object_0070a500.h',
               'src/game/player/player.h']

LINK, OTHER = 0x1000, 0x2000   # what stands for the two actors: nothing of them is read

ROOT = pathlib.Path(__file__).resolve().parents[2]
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('link_steps_cli.exe' if sys.platform == 'win32' else 'link_steps_cli')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-fwrapv', '-ffp-contract=off', '-fno-fast-math',
               '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('link_steps_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def text_at(o, a):
    return bytes(o.read(a, 80)).split(b'\0')[0].decode('latin1')


class Original:
    """The sound system, the game's random numbers and Link's ground as the two functions read them."""

    def __init__(self):
        self.o = o = arm_original.original()
        o.reset_heap()
        self.out, self.items, self.labels = [], {}, {}
        self.sound, part24, game, link, moves, self.record = (o.alloc(n, 8) for n in (0x100, 0x200, 0x700, 0x100, 0x400, 0x80))
        for a, n in ((self.sound, 0x100), (part24, 0x200), (game, 0x700), (link, 0x100), (moves, 0x400)):
            o.write(a, bytes(n))
        o.write(self.sound + 0x24, struct.pack('<I', part24))
        o.write(link + 0x18, struct.pack('<I', moves))
        o.write(0x007124F0, struct.pack('<I', game))
        o.write(0x0070FB60, struct.pack('<I', link))
        o.write(0x00711F50, struct.pack('<I', self.sound))
        self.random, self.kind = game + 0x660, moves + 0x33C
        self.hooks = []
        for at, run in ((0x0057F260, lambda uc: None), (0x0056D3E4, self._id), (0x0056CAD4, self._label),
                        (0x004EA868, self._start), (0x0014E500, self._played('follows')), (0x00150A84, self._played('plays'))):
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._answer, user_data=run, begin=at, end=at))
        o.uc.ctl_flush_tb()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()

    def _answer(self, uc, address, size, run):
        r = run(uc)
        if r is not None:
            uc.reg_write(A.UC_ARM_REG_R0, r)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _id(self, uc):
        name = text_at(self.o, uc.reg_read(A.UC_ARM_REG_R1))
        self.out.append('id ' + name)
        return self.items.get(name, 0xFFFFFFFF)

    def _label(self, uc):
        i = uc.reg_read(A.UC_ARM_REG_R1)
        self.out.append('label %X' % i)
        a = self.o.alloc(80, 8)
        self.o.write(a, self.labels.get(i, '').encode('latin1') + b'\0')
        return a

    def _start(self, uc):
        record = uc.reg_read(A.UC_ARM_REG_R1)
        self.out.append('start %s %d %d %X' % (text_at(self.o, self.o.read_u32(record + 4)), uc.reg_read(A.UC_ARM_REG_R2) != 0, uc.reg_read(A.UC_ARM_REG_R3) != 0,
                                            uc.reg_read(A.UC_ARM_REG_S0)))

    def _played(self, how):   # (actor, name, record)
        def note(uc):
            who, name, record = (uc.reg_read(r) for r in (A.UC_ARM_REG_R0, A.UC_ARM_REG_R1, A.UC_ARM_REG_R2))
            self.out.append('%s %s %s %d' % (how, {LINK: 'link', OTHER: 'other'}.get(who, who), text_at(self.o, self.o.read_u32(name + 4)), record != 0))
        return note

    def run(self, line):
        o = self.o
        w = line.split()
        if w[0] == 'item':
            self.items[w[1]] = int(w[2], 16)
        elif w[0] == 'label':
            self.labels[int(w[1], 16)] = w[2] if len(w) > 2 else ''
        elif w[0] in ('speak', 'throw', 'away'):
            o.write(self.sound + 0x58, struct.pack('<I', LINK if int(w[1], 16) else 0))
            if w[0] == 'away':
                o.write(self.sound + 0x80, bytes([int(w[2], 16)]))
                o.call(0x004EBA34, [self.sound])
                return
            o.write(self.random, struct.pack('<4I', *(int(x, 16) for x in w[4:8])))
            o.write(self.sound + 0x6C, struct.pack('<I', int(w[8], 16)))
            if w[0] == 'speak':
                text, string = o.alloc(80, 8), o.alloc(8, 8)
                o.write(text, w[3].encode('latin1') + b'\0')
                o.write(string, struct.pack('<II', 0x006F5988, text))
                o.call(0x004EAF8C, [self.sound, string, self.record if int(w[2], 16) else 0])
            else:
                o.call(0x004EB418, [self.sound, OTHER if int(w[2], 16) else 0, int(w[3], 16)])
            self.out.append('last %X random %X %X %X %X' % ((o.read_u32(self.sound + 0x6C),) + struct.unpack('<4I', o.read(self.random, 16))))
        elif w[0] in ('ground', 'step'):
            o.write(self.sound + 0x58, struct.pack('<I', 0x1000 if int(w[1], 16) else 0))
            o.write(self.kind, bytes([int(w[2], 16)]))
            if w[0] == 'ground':
                text, record = o.alloc(80, 8), o.alloc(0x50, 8)
                o.write(text, w[3].encode('latin1') + b'\0')
                string = o.alloc(8, 8)
                o.write(string, struct.pack('<II', 0x006F5988, text))
                o.call(0x00688F58, [record, string])
                r = o.call(0x004EBC10, [self.sound, record])[0]
                self.out.append('R %X %s' % (r, text_at(o, o.read_u32(record + 4))))
            else:
                o.write(self.random, struct.pack('<4I', *(int(x, 16) for x in w[3:7])))
                o.write(self.sound + 0x70, struct.pack('<I', int(w[7], 16)))
                o.call(0x004EB78C, [self.sound], [int(w[8], 16)])
                self.out.append('last %X random %X %X %X %X' % ((o.read_u32(self.sound + 0x70),) +
                                                             struct.unpack('<4I', o.read(self.random, 16))))


def ground_names():
    o = arm_original.original()
    return [text_at(o, o.call(0x004B070C, [k])[0]) for k in range(25)]


def run_case(c, label, lines):
    lines = ['name %X %s' % (k, n) for k, n in enumerate(ground_names())] + lines
    theirs = Original()
    try:
        for line in lines:
            theirs.run(line)
    finally:
        theirs.close()
    r = subprocess.run([str(exe())], input='\n'.join(lines) + '\n', capture_output=True, text=True, timeout=60)
    c.check(r.returncode == 0, '%s: ours stopped (exit %d): %s' % (label, r.returncode, r.stderr[-300:]))
    ours = r.stdout.splitlines()
    c.check(len(theirs.out) > 0, '%s: the original printed nothing' % label)
    c.check(len(ours) == len(theirs.out), '%s: ours %d lines, the original %d' % (label, len(ours), len(theirs.out)))
    for i, (a, b) in enumerate(zip(ours, theirs.out)):
        c.check(a == b, '%s line %d: ours %s, the original %s' % (label, i, a, b))


@test('link_steps_ground', sources=SRC)
def by_ground(c):
    """0x004EBC10: Link gone; every kind of ground of the table, with a sound of the ground's name in the archive or
    none; a name long enough that the ground's is cut off, and one that fills the record."""
    names = ground_names()
    lines = ['ground 0 1 SE_A']
    for kind, ground in enumerate(names):
        lines += ['item SE_PL_JUMP_%s %X' % (ground, 0x01000000 + kind), 'ground 1 %X SE_PL_JUMP' % kind,
                  'ground 1 %X SE_PL_LAND' % kind]
    case_long = ['X' * n for n in (57, 58, 59, 61, 62, 63, 70)]
    for name in case_long:
        full = ('%s_%s' % (name[:63], names[4]))[:63]
        lines += ['ground 1 4 %s' % name, 'item %s 5' % full, 'ground 1 4 %s' % name]
    run_case(c, 'by the ground', lines)


@test('link_steps_step', sources=SRC)
def footstep(c):
    """0x004EB78C: Link gone; with and without a version of the step for the ground; the random draw taken again while
    it gives the step before (drawn states, the last step each of the three, another and none)."""
    rnd = random.Random(4785)
    names = ground_names()
    lines = ['item SE_PL_FOOTSTEP 100', 'item SE_PL_FOOTSTEP_Sand 200', 'item SE_PL_FOOTSTEP_Water 300']
    for first, ground in ((0x100, ''), (0x200, '_Sand'), (0x300, '_Water')):
        for i in range(3):
            lines.append('label %X SE_PL_FOOTSTEP%s%d' % (first + i, ground, i))
    lines.append('step 0 1 1 2 3 4 FFFFFFFF 3F800000')
    for _ in range(300):
        kind = rnd.choice([0, 1, 6, 12, 24])
        first = {'Sand': 0x200, 'Water': 0x300}.get(names[kind], 0x100)
        state = [rnd.getrandbits(32) for _ in range(4)]
        last = rnd.choice([first, first + 1, first + 2, first, first + 1, first + 2, first + 3, 0xFFFFFFFF])
        lines.append('step 1 %X %X %X %X %X %X %X' % ((kind,) + tuple(state) + (last, rnd.getrandbits(32))))
    run_case(c, 'footsteps', lines)


@test('link_steps_voice', sources=SRC)
def voice(c):
    """0x004EAF8C, 0x004EB418 and 0x004EBA34: Link there and gone, for himself and for another actor, with a record and without; a voice with
    versions, whose draw is taken again while it gives the one before, and one with none; names cut off at 31 letters."""
    rnd = random.Random(514)
    lines = ['item SE_PV_THROW_S 100', 'item SE_PV_THROW_S_1 101', 'item SE_PV_ONE 200']
    lines += ['label %X SE_PV_THROW_S_%d' % (0x100 + i, i) for i in range(3)]
    long = ['Y' * n for n in (28, 29, 30, 31, 32, 40)]
    lines += ['item %s %X' % (name, 0x300 + i) for i, name in enumerate(long)]
    # of the names with "_1" after them, two are in the archive as they are cut
    lines += ['item %s 401' % ('Y' * 29 + '_1'), 'label 301 cut_0', 'label 302 cut_1', 'label 303 cut_2']
    state = lambda: ' '.join('%X' % rnd.getrandbits(32) for _ in range(4))
    for name in ('SE_PV_THROW_S', 'SE_PV_ONE', 'SE_PV_NONE', *long):
        for link in (1, 0):
            for record in (0, 1):
                lines.append('speak %d %d %s %s FFFFFFFF' % (link, record, name, state()))
    for last in [0x100, 0x101, 0x102] * 20 + [0, 0x103]:
        lines.append('speak 1 0 SE_PV_THROW_S %s %X' % (state(), last))
    lines += ['throw %d %d %d %s 100' % (link, by, speaks, state()) for link in (1, 0) for by in (1, 0) for speaks in (1, 0, 2)]
    lines += ['away %d %X' % (link, b) for link in (1, 0) for b in (0, 1, 0x80)]
    run_case(c, 'his voice', lines)
