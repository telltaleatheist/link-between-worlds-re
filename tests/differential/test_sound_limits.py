"""How many sounds may play at once, and which gives way (src/platform/audio/sound_limits.h, docs/sound.md, "Priority
and the limits"): nw::snd's sound player and actor player run as the original in Unicorn, on their own linked lists,
and as ours (tests/audio/sound_limits_cli.cpp) through the same moves: 0x00407C04, 0x00407B44 with 0x00112274,
0x00407C6C, 0x00412814, 0x004128D8, 0x00412744 and 0x00412868; and the frame that puts the lists in order again,
0x0040BE08 with 0x00407D4C and 0x00407DD8, and the start's choice from a pool, 0x0040A9EC. A sound's shutdown (its virtual +0x10) takes it off both
players on each side, and the order of the sounds shut down is compared, with every list and count after each move.
Needs ALBW_CODE_BIN only."""
import random
import struct
import subprocess
import sys

from unicorn import UC_HOOK_CODE

import arm_original
import native
from check import test

ROOT = native.ROOT
BUILT = ['tests/audio/sound_limits_cli.cpp', 'src/game/common/not_ported.cpp']
SRC = BUILT + ['src/platform/audio/sound_limits.h', 'src/game/common/not_ported.h',
               'tests/differential/test_sound_limits.py']
CAN, ADD, SET = 0x00407C04, 0x00407B44, 0x00407C6C
A_CAN, A_LOW, A_ADD, A_SET = 0x00412814, 0x004128D8, 0x00412744, 0x00412868
FRAME, UPDATE, SOUND_UPDATE = 0x0040BE08, 0x00407D4C, 0x0040DB4C
COMMANDS = (0x00412BB4, 0x00412E2C, 0x00412C8C)   # the frame's end: the sound commands sent to the sound thread
TAKE, TAKEN, NONE_LEFT = 0x0040A9EC, 0x0040AAD8, 0x0040AE70   # the start's choice from the sequences' pool, and its two ends
POOLS = (0x20, 0x6C, 0xB8)
SOUND_SIZE = 0x120
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_limits_cli.exe' if sys.platform == 'win32' else 'sound_limits_cli')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT / 'src')] + \
              [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_limits_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def ours(script):
    """Our answers, with "fault" where ours stops as the original faults (exit 91)."""
    r = subprocess.run([str(exe())], input='\n'.join(script) + '\n', capture_output=True, text=True, timeout=60)
    lines = r.stdout.splitlines()
    if r.returncode == 91:
        lines.append('fault')
    elif r.returncode:
        lines.append('exit %d: %s' % (r.returncode, r.stderr.strip()[-200:]))
    return lines


class Original:
    """One sound player (0x5C bytes) and one actor player (0x10) in the original's memory, and the sounds."""

    def __init__(self):
        self.o = o = arm_original.original()
        o.reset_heap()
        self.player = o.alloc(2 * 0x5C)
        o.write(self.player, bytes(2 * 0x5C))
        self.actor = o.alloc(0x10)
        self.vtable = o.alloc(0x20)
        self.shut_fn = o.stub([0xE12FFF1E], slot=0)   # bx lr; the hook below does the shutdown
        o.write(self.vtable, struct.pack('<8I', *([self.shut_fn] * 8)))
        self.w(self.vtable + 0xC, o.stub([0xE12FFF1E], slot=1))   # a sound from the pool made ready: nothing here
        # an archive player with the sound player and one more, empty, and its pools
        self.archive = o.alloc(0x110)
        o.write(self.archive, bytes(0x110))
        w = self.w
        w(self.player, 0)
        self._empty(self.player + 4)
        w(self.player + 0xC, 0)
        self._empty(self.player + 0x10)
        w(self.player + 0x30, 1)            # as the constructor 0x00407FA4 leaves them
        w(self.player + 0x34, 0x7FFFFFFF)
        o.write(self.player + 0x58, b'\0')
        w(self.actor, 0)
        self._empty(self.actor + 4)
        w(self.actor + 0xC, 0)
        for p in (self.player, self.player + 0x5C):
            for at in (4, 0x10, 0x1C, 0x28):   # its sounds, its list by priority, its heaps free and in use
                self._empty(p + at)
        w(self.archive + 0x18, 2)
        w(self.archive + 0x1C, self.player)
        for at in POOLS:
            self._empty(self.archive + at + 0xC)
            self._empty(self.archive + at + 0x18)
        self.pool_of, self.pending, self.ends = {}, {}, set()   # by address
        self.sounds = {}      # id -> address
        self.ids = {}
        self.shut = []
        self.hook = o.uc.hook_add(UC_HOOK_CODE, self._shutdown, begin=self.shut_fn, end=self.shut_fn)
        self.hooks = [self.hook] + [o.uc.hook_add(UC_HOOK_CODE, f, begin=at, end=at) for f, at in (
            (self._update, SOUND_UPDATE), (self._skip, COMMANDS[0]), (self._skip, COMMANDS[1]), (self._skip, COMMANDS[2]), (self._take, TAKE),
            (self._took, TAKEN), (self._took, NONE_LEFT))]
        o.uc.ctl_flush_tb()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)

    def _skip(self, uc, *_):
        uc.reg_write(arm_original.A.UC_ARM_REG_PC, uc.reg_read(arm_original.A.UC_ARM_REG_LR))

    def _update(self, uc, address, size, user):
        """A sound's update, for what this test needs of it: its priority changes, or it ends."""
        s = uc.reg_read(arm_original.A.UC_ARM_REG_R0)
        if s in self.pending:
            self._prio(s, *self.pending.pop(s))
        if s in self.ends:
            self._shutdown(uc, address, size, user)
        else:
            self._skip(uc)

    def _prio(self, s, base, ambient):
        self.o.write(s + 0x99, bytes([base & 0xFF]))
        self.w(s + 0x50, ambient)

    def _take(self, uc, *_):
        """The start's registers and stack as it reaches the pool, once only (the loop goes back past it)."""
        A = arm_original.A
        base, ambient = self.start
        sp = uc.reg_read(A.UC_ARM_REG_SP)
        self.w(sp + 0x60, base + ambient)
        self.w(sp + 0x9C, 0)
        for reg, v in ((A.UC_ARM_REG_R4, self.archive), (A.UC_ARM_REG_R5, ambient), (A.UC_ARM_REG_R7, 0),
                       (A.UC_ARM_REG_R9, base)):
            uc.reg_write(reg, v & 0xFFFFFFFF)

    def _took(self, uc, *_):
        A = arm_original.A
        uc.reg_write(A.UC_ARM_REG_R0, uc.reg_read(A.UC_ARM_REG_R7))
        uc.reg_write(A.UC_ARM_REG_PC, arm_original.RETURN)

    def _link_last(self, node, count_at):
        end = count_at + 4
        last = self.r(end + 4)
        self.w(node, end)
        self.w(node + 4, last)
        self.w(last, node)
        self.w(end + 4, node)
        self.w(count_at, self.r(count_at) + 1)

    def _new(self, i):
        s = self.o.alloc(SOUND_SIZE)
        self.o.write(s, bytes(SOUND_SIZE))
        self.w(s, self.vtable)
        self.sounds[i], self.ids[s] = s, i
        return s

    def w(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    def r(self, a):
        return self.o.read_u32(a)

    def _empty(self, node):
        self.w(node, node)
        self.w(node + 4, node)

    def _unlink(self, node, count_at):
        nxt, prev = self.r(node), self.r(node + 4)
        self.w(prev, nxt)
        self.w(nxt + 4, prev)
        self.w(count_at, self.r(count_at) - 1)

    def _shutdown(self, uc, address, size, user):
        A = arm_original.A
        s = uc.reg_read(A.UC_ARM_REG_R0)
        self.shut.append(self.ids[s])
        p = self.r(s + 0x10)
        if p:
            self._unlink(s + 0xFC, p)
            self._unlink(s + 0x104, p + 0xC)
            self.w(s + 0x10, 0)
        a = self.r(s + 0x18)
        if a:
            self._unlink(s + 0x10C, a)
            self.w(s + 0x18, 0)
        if s in self.pool_of:
            at = self.archive + self.pool_of.pop(s)
            self._unlink(s + 0xF4, at + 8)
            self._link_last(s + 0xF4, at + 0x14)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def walk(self, sentinel, offset):
        out, n = [], self.r(sentinel)
        while n != sentinel and len(out) < 100:
            out.append(self.ids.get(n - offset, '?'))
            n = self.r(n)
        return out

    def run(self, script):
        lines = []
        for line in script:
            w = line.split()
            cmd, args = w[0], [int(x) for x in w[1:]]
            if cmd == 'flag':
                self.o.write(self.player + 0x58, bytes([args[0]]))
                continue
            if cmd == 'araw':
                self.w(self.actor + 0xC, args[0])
                continue
            if cmd == 'most':
                self.w(self.player + 0x34, args[0])
                continue
            if cmd == 'sound':
                i, base, ambient = args
                self._prio(self._new(i), base, ambient)
                continue
            if cmd == 'prio':
                self._prio(self.sounds[args[0]], *args[1:])
                continue
            if cmd == 'next':
                self.pending[self.sounds[args[0]]] = args[1:]
                continue
            if cmd == 'end':
                self.ends.add(self.sounds[args[0]])
                continue
            if cmd == 'free':
                for n in range(args[1]):
                    self._link_last(self._new('free') + 0xF4, self.archive + POOLS[args[0]] + 0x14)
                continue
            self.shut = []
            a = args[0] if args else 0
            try:
                if cmd == 'pset':
                    self.o.call(SET, [self.player, a])
                    r = 0
                elif cmd == 'padd':
                    r = self.o.call(ADD, [self.player, self.sounds[a]])[0]
                elif cmd == 'pcan':
                    r = self.o.call(CAN, [self.player, a])[0]
                elif cmd == 'aset':
                    self.o.call(A_SET, [self.actor, a])
                    r = 0
                elif cmd == 'aadd':
                    r = self.o.call(A_ADD, [self.actor, self.sounds[a]])[0]
                elif cmd == 'acan':
                    r = self.o.call(A_CAN, [self.actor, a])[0]
                elif cmd == 'alow':
                    s = self.o.call(A_LOW, [self.actor])[0]
                    r = self.ids[s] if s else -1
                elif cmd == 'frame':
                    self.o.call(FRAME, [self.archive])
                    r = 0
                elif cmd == 'pput':
                    s = self.sounds[args[1]]
                    self.pool_of[s] = POOLS[a]
                    self._link_last(s + 0xF4, self.archive + POOLS[a] + 8)
                    r = 0
                elif cmd == 'take':
                    self.start = args[1:]
                    s = self.o.call(TAKE, [])[0]
                    if s:
                        self.pool_of[s] = POOLS[0]
                        self.sounds[a], self.ids[s] = s, a
                    r = int(s != 0)
            except RuntimeError:
                lines.append('fault')
                return lines
            p, act = self.player, self.actor
            lines += ['r %d' % r, ('x ' + ' '.join(str(i) for i in self.shut)).rstrip(),
                      's %d %d %d %d | %s | %s | %s' % (
                          self.r(p), self.r(p + 0xC), struct.unpack('<i', self.o.read(p + 0x30, 4))[0], self.r(act),
                          ' '.join(str(i) for i in self.walk(p + 4, 0xFC)),
                          ' '.join(str(i) for i in self.walk(p + 0x10, 0x104)),
                          ' '.join(str(i) for i in self.walk(act + 4, 0x10C)))]
            if cmd in ('frame', 'pput', 'take'):
                lines.append('p ' + ' '.join('| ' + ' '.join(str(i) for i in self.walk(self.archive + at + 0xC, 0xF4))
                                             for at in POOLS))
        return lines


def norm(lines):
    return [' '.join(l.split()) for l in lines]


def compare(c, label, script):
    orig = Original()
    try:
        theirs = norm(orig.run(script))
    finally:
        orig.close()
    mine = norm(ours(script))
    if theirs != mine:
        at = next((i for i, (a, b) in enumerate(zip(theirs, mine)) if a != b), min(len(theirs), len(mine)))
        c.check(False, '%s: line %d differs: original %r, ours %r' % (
            label, at, theirs[at] if at < len(theirs) else None, mine[at] if at < len(mine) else None))
    else:
        c.check(True, label)
    return theirs


def sounds(prios):
    return ['sound %d %d %d' % (i, b, a) for i, (b, a) in enumerate(prios)]


# Every branch by hand: the sounds' priorities as (base, ambient), clamped to 0..127 when summed.
PLAYER_CASES = {
    'no room at all': sounds([(64, 0)]) + ['pset 0', 'pcan 64', 'padd 0', 'pcan 127'],
    'room, then full': sounds([(10, 0), (20, 0), (30, 0), (20, 0)]) + [
        'pset 3', 'padd 0', 'padd 1', 'padd 2', 'pcan 9', 'pcan 10', 'pcan 11', 'padd 3'],
    'full: lower refused, equal gives way': sounds([(40, 0), (50, 0), (39, 0), (40, 0), (60, 0)]) + [
        'pset 2', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'padd 4'],
    'flag: equal refused, higher gives way': ['flag 1'] + sounds([(40, 0), (50, 0), (40, 0), (41, 0), (41, 0)]) + [
        'pset 2', 'padd 0', 'padd 1', 'pcan 40', 'pcan 41', 'padd 2', 'padd 3', 'padd 4'],
    'equal priorities in order': sounds([(30, 0), (30, 0), (20, 0), (30, 0), (40, 0)]) + [
        'pset 9', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'padd 4'],
    'equal priorities in order, flag': ['flag 1'] + sounds([(30, 0), (30, 0), (20, 0), (30, 0), (40, 0)]) + [
        'pset 9', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'padd 4'],
    'ambient and the clamp': sounds([(200, -100), (0, -5), (100, 50), (255, 0), (10, 117), (5, 0x7FFFFFFF)]) + [
        'pset 9', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'padd 4', 'padd 5', 'pcan -1', 'pcan 200'],
    'playable held to the most and to 0': sounds([(10, 0), (20, 0), (5, 0), (30, 0)]) + [
        'most 3', 'pset 7', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'pset 1', 'pset -4', 'pcan 127', 'most 9',
        'pset 2', 'padd 3'],
    'shrunk: the lowest go first': sounds([(10, 0), (5, 0), (10, 0), (5, 0), (7, 0)]) + [
        'pset 5', 'padd 0', 'padd 1', 'padd 2', 'padd 3', 'padd 4', 'pset 2'],
}

ACTOR_CASES = {
    'no room at all': sounds([(64, 0)]) + ['aset 0', 'acan 64', 'aadd 0', 'alow'],
    'room, then full': sounds([(10, 0), (20, 0), (30, 0), (9, 0), (10, 0)]) + [
        'aset 3', 'alow', 'aadd 0', 'aadd 1', 'aadd 2', 'alow', 'acan 9', 'acan 10', 'aadd 3', 'aadd 4'],
    'the first of equals is the lowest': sounds([(20, 0), (10, 0), (10, 0), (10, 0), (15, 0)]) + [
        'aset 4', 'aadd 0', 'aadd 1', 'aadd 2', 'aadd 3', 'alow', 'aadd 4', 'alow', 'aset 1'],
    # the limit word written with no shutdown: a negative limit (compared signed), and 0 with sounds still held
    'a negative limit': sounds([(64, 0), (10, 0)]) + ['araw -1', 'acan 64', 'aadd 0', 'acan 0', 'araw 1', 'aadd 1',
                                                      'araw -1', 'acan 127', 'aadd 0'],
    'limit 0 with sounds held': sounds([(10, 0), (50, 0)]) + ['aset 2', 'aadd 0', 'araw 0', 'acan 127', 'aadd 1'],
    'ambient and the clamp': sounds([(200, -100), (0, -5), (100, 50), (255, 0), (10, 117)]) + [
        'aset 9', 'aadd 0', 'aadd 1', 'aadd 2', 'aadd 3', 'aadd 4', 'alow', 'aset 2', 'acan 127', 'acan -3'],
    'limit raised then cut': sounds([(1, 0), (2, 0), (3, 0)]) + [
        'aset 1', 'aadd 2', 'aadd 1', 'aadd 0', 'aset 3', 'aadd 1', 'aadd 0', 'aset 0', 'acan 127'],
    # the limit cut below 0 with every sound gone: 0x00412868 shuts down through a null sound (0x004128C0)
    'a limit past its sounds': sounds([(5, 0)]) + ['aset 2', 'aadd 0', 'aset -1'],
}

BOTH = {
    'a sound on both, shut by either': sounds([(10, 0), (20, 0), (30, 0), (15, 0), (25, 0)]) + [
        'pset 2', 'aset 2', 'padd 0', 'aadd 0', 'padd 1', 'aadd 1', 'aadd 2', 'padd 3', 'pcan 0', 'acan 0',
        'padd 4', 'aadd 4'],
}


@test('sound_limits_player', sources=SRC)
def player(c):
    for label, script in PLAYER_CASES.items():
        compare(c, label, script)


@test('sound_limits_actor', sources=SRC)
def actor(c):
    for label, script in ACTOR_CASES.items():
        out = compare(c, label, script)
        if label == 'a limit past its sounds':
            c.check(out and out[-1] == 'fault', 'the original faults there: %r' % out[-1:])
    for label, script in BOTH.items():
        compare(c, label, script)


@test('sound_limits_drawn', sources=SRC)
def drawn(c):
    """Moves drawn at random (a fixed seed) on both players at once, the flag either way."""
    rnd = random.Random(218)
    for n in range(40):
        script = ['flag %d' % (n & 1), 'most %d' % rnd.choice([0x7FFFFFFF, 4, 2])]
        k = 0
        for _ in range(60):
            m = rnd.random()
            if m < 0.35:
                script.append('sound %d %d %d' % (k, rnd.choice([0, 1, 30, 31, 64, 127, 128, 255, rnd.randrange(256)]),
                                                  rnd.choice([0, 0, 0, -1, 1, -64, 64, rnd.randrange(-200, 200)])))
                first = rnd.choice(['padd', 'aadd', 'padd'])
                script.append('%s %d' % (first, k))
                if first == 'padd' and rnd.random() < 0.5:
                    script.append('aadd %d' % k)
                k += 1
            elif m < 0.5:
                script.append('pset %d' % rnd.choice([0, 1, 2, 3, 5, 8, -2]))
            elif m < 0.6:
                script.append('aset %d' % rnd.choice([0, 1, 2, 3, 6]))
            elif m < 0.8:
                script.append('pcan %d' % rnd.choice([0, 30, 31, 64, 127, rnd.randrange(-5, 140)]))
            elif m < 0.95:
                script.append('acan %d' % rnd.choice([0, 30, 31, 64, 127, rnd.randrange(-5, 140)]))
            else:
                script.append('alow')
        compare(c, 'drawn %d' % n, script)


def on_all(prios, pool=0):
    """The sounds on the sound player and in a pool's list, both in this order."""
    n = len(prios)
    return sounds(prios) + ['pset %d' % n] + [m for i in range(n) for m in ('padd %d' % i, 'pput %d %d' % (pool, i))]


FRAME_CASES = {
    'none': ['frame'],
    'one, whatever its priority': on_all([(64, 0)]) + ['frame', 'next 0 0 -5', 'frame', 'next 0 255 9', 'frame'],
    'one falls below the rest': on_all([(40, 0), (50, 0), (60, 0)]) + ['next 2 60 -40', 'frame', 'frame'],
    'one rises above the rest': on_all([(40, 0), (50, 0), (60, 0)]) + ['next 0 40 50', 'frame'],
    'ties stay as they were': on_all([(40, 0), (50, 0), (60, 0), (70, 0), (80, 0)]) + [
        'next 3 40 0', 'next 1 40 0', 'next 4 40 0', 'frame', 'next 0 60 0', 'frame'],
    'past 0 and past 127': on_all([(10, 0), (20, 0), (30, 0), (40, 0), (50, 0), (60, 0)]) + [
        'next 5 5 -200', 'next 3 0 -1', 'next 1 0 0', 'next 0 255 1', 'next 2 127 0', 'next 4 100 28', 'frame'],
    'a sum that wraps': on_all([(10, 0), (20, 0), (30, 0)]) + ['next 0 255 2147483647', 'next 2 1 2147483647', 'frame'],
    'turned round': on_all([(10 * i, 0) for i in range(1, 9)]) + ['next %d %d 0' % (i, 90 - 10 * i) for i in range(8)] + ['frame'],
    'sounds that end in their update': on_all([(10, 0), (20, 0), (30, 0), (40, 0)]) + [
        'end 1', 'next 3 5 0', 'frame', 'end 3', 'end 0', 'end 2', 'frame', 'frame'],
    'each pool by itself': sounds([(10, 0), (20, 0), (30, 0), (40, 0), (50, 0), (60, 0), (70, 0), (80, 0), (90, 0)]) + [
        'pput %d %d' % (i % 3, i) for i in range(9)] + ['prio 6 0 0', 'prio 7 0 0', 'prio 8 0 0', 'frame', 'prio 3 0 0', 'frame'],
    # who gives way after: the far one, not the first started
    'a full player after a frame': on_all([(64, 0), (64, 0), (64, 0)]) + sounds([(64, 0)] * 6)[3:] + [
        'next 1 64 -30', 'frame', 'padd 3', 'next 2 64 5', 'next 0 64 5', 'frame', 'padd 4', 'padd 5'],
    'a full player with no frame between': on_all([(64, 0), (64, 0), (64, 0)]) + sounds([(64, 0)] * 4)[3:] + ['prio 1 64 -30', 'padd 3'],
    'a full pool after a frame': ['free 0 3', 'take 0 64 0', 'take 1 64 0', 'take 2 64 0', 'prio 2 64 -30', 'take 3 63 0', 'frame',
                                  'take 4 63 0', 'take 5 63 0', 'prio 0 64 10', 'frame', 'take 6 64 0', 'take 7 20 0'],
    # a start's priority past a byte: checked as 127, kept as 30, so the pool has it last until the frame
    'a priority past a byte in the pool': ['free 0 3', 'take 0 64 0', 'take 1 64 0', 'take 2 286 0', 'frame', 'take 3 64 0'],
}


@test('sound_limits_frame', sources=SRC)
def frame(c):
    """The lists by priority put in order again each frame (0x0040BE08), then who gives way on a full player and pool."""
    for label, script in FRAME_CASES.items():
        out = compare(c, label, script)
        c.check('fault' not in out, '%s: the original ran to its end' % label)
    rnd = random.Random(342)
    draw = lambda: (rnd.choice([0, 1, 30, 31, 64, 127, 128, 255]), rnd.choice([0, 0, -1, 1, -40, 40, -300, 300]))
    for n in range(40):
        script = ['pset 5', 'free 0 4']
        k, there = 0, []
        for _ in range(50):
            m = rnd.random()
            if m < 0.4:
                script += ['take %d %d %d' % (100 + k, *draw()), 'sound %d %d %d' % (k, *draw()), 'padd %d' % k]
                there.append(k)
                k += 1
            elif m < 0.7 and there:
                script.append('next %d %d %d' % (rnd.choice(there), *draw()))
            else:
                script.append('frame')
        compare(c, 'drawn %d' % n, script)
