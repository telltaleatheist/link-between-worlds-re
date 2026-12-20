"""How many sounds may play at once, and which gives way (src/platform/audio/sound_limits.h, docs/sound.md, "Priority
and the limits"): nw::snd's sound player and actor player run as the original in Unicorn, on their own linked lists,
and as ours (tests/audio/sound_limits_cli.cpp) through the same moves: 0x00407C04, 0x00407B44 with 0x00112274,
0x00407C6C, 0x00412814, 0x004128D8, 0x00412744 and 0x00412868. A sound's shutdown (its virtual +0x10) takes it off both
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
        self.player = o.alloc(0x60)
        self.actor = o.alloc(0x10)
        self.vtable = o.alloc(0x20)
        self.shut_fn = o.stub([0xE12FFF1E], slot=0)   # bx lr; the hook below does the shutdown
        o.write(self.vtable, struct.pack('<8I', *([self.shut_fn] * 8)))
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
        self.sounds = {}      # id -> address
        self.ids = {}
        self.shut = []
        self.hook = o.uc.hook_add(UC_HOOK_CODE, self._shutdown, begin=self.shut_fn, end=self.shut_fn)
        o.uc.ctl_flush_tb()

    def close(self):
        self.o.uc.hook_del(self.hook)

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
                s = self.o.alloc(SOUND_SIZE)
                self.o.write(s, bytes(SOUND_SIZE))
                self.w(s, self.vtable)
                self.w(s + 0x50, ambient)
                self.o.write(s + 0x99, bytes([base & 0xFF]))
                self.sounds[i], self.ids[s] = s, i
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
