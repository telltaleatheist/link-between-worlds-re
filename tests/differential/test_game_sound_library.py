"""The game's sound library on the PC (src/platform/audio/game_sound_library, tests/audio/game_sound_library_tests.cpp) on
the player's own sound archive (ALBW_DUMP, read only; nothing from it is kept) and the game's tables (ALBW_CODE_BIN):
every answer the sound start-up asks for, checked against the archive (gamesound_open, _players, _heap, _effects,
_system); an open from memory stopping the program (gamesound_kind2); and gamesound_info, which runs nw::snd's own
reads of a sound's info as the original code in Unicorn on the archive's info block (0x0056CC94, whose +4 is what
0x005883B0 answers; 0x0056CDA0, what 0x00588174 answers; 0x0056CE68 with 1, the user word 0x00588194 reads; and
0x0056B928 on the entry 0x0056AF9C finds, the byte the start sends as command 0x0B) for every sound and for ids that
are not sounds, against the library's soundPlayerId, soundUserParam and soundUserWord and the archive reader's byte.
gamesound_player_settings follows a sound player's settings (+0x3C to +0x54) to the voices of the sounds on it.
gamesound_limits checks the starts' answers and who gives way on the dump's players, and runs stops, pauses and starts
on full players and pools through nw::snd's own code beside ours.
Fails without a dump."""
import os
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
INFO, USER_PARAM, USER_WORD, ENTRY, BYTE11 = 0x0056CC94, 0x0056CDA0, 0x0056CE68, 0x0056AF9C, 0x0056B928
KIT = ['extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
AUDIO = ['src/platform/audio/game_sound_library.cpp', 'src/platform/audio/csar.cpp', 'src/platform/audio/ctr_wave.cpp',
         'src/platform/audio/mixer/adpcm.cpp', 'src/platform/audio/mixer/mixer.cpp',
         'src/platform/audio/mixer/effects.cpp', 'src/platform/fs/romfs.cpp', 'src/platform/audio/sound_player.cpp',
         'src/platform/audio/sequencer.cpp', 'src/platform/audio/seq_math.cpp', 'src/platform/audio/ctr_seq.cpp',
         'src/platform/audio/ctr_bank.cpp']
BUILT = ['tests/audio/game_sound_library_tests.cpp'] + AUDIO + KIT + startup_run.GAME
SRC = BUILT + ['src/platform/audio/game_sound_library.h', 'src/platform/audio/sound_limits.h', 'src/platform/audio/csar.h',
               'src/game/sound/sound_library.h',
               'src/platform/audio/sound_player.h', 'src/platform/audio/sequencer.h', 'src/platform/audio/seq_math.h',
               'src/platform/audio/ctr_seq.h', 'src/platform/audio/ctr_bank.h', 'src/platform/audio/ctr_wave.h',
               'src/platform/audio/mixer/mixer.h', 'src/platform/audio/sound_command.h',
               'src/platform/audio/sound_ambient.h', 'tests/differential/test_game_sound_library.py', 'tests/objects/game_tables_env.h',
               'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('game_sound_library_tests.exe' if sys.platform == 'win32' else 'game_sound_library_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'src/platform/audio'),
               '-I' + str(ROOT / 'tests' / 'objects'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'include'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'third_party')] + \
              [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('game_sound_library_tests did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def _env(c):
    if not os.environ.get('ALBW_DUMP') or not os.environ.get('ALBW_CODE_BIN'):
        c.check(False, 'ALBW_DUMP and ALBW_CODE_BIN are needed: the player\'s dump and its code.bin')
        return None
    return dict(os.environ)


def _t(name):
    @test(name, sources=SRC)
    def _run(c, name=name):
        env = _env(c)
        if env is None:
            return
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, timeout=600)
        done = [l for l in r.stdout.splitlines() if l.startswith('game_sound_library_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s %s' % (r.returncode, r.stdout[-300:],
                                                                             r.stderr[-300:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[1]) - 1
    return _run


for _n in ['gamesound_open', 'gamesound_players', 'gamesound_heap', 'gamesound_effects', 'gamesound_system',
           'gamesound_play', 'gamesound_finish', 'gamesound_handle', 'gamesound_frame', 'gamesound_3d']:
    _t(_n)


@test('gamesound_kind2', sources=SRC)
def kind2(c):
    """An open from memory (kind 2, 0x00495B14): the game opens by path, so the library stops there, naming it."""
    env = _env(c)
    if env is None:
        return
    r = subprocess.run([str(exe()), 'kind2'], capture_output=True, text=True, env=env, timeout=600)
    c.check(r.returncode == 90 and '0x00495B14' in r.stderr, 'stopped as not ported at 0x00495B14 (exit %d: %s)' %
            (r.returncode, r.stderr.strip()[-200:]))


@test('gamesound_info', sources=SRC)
def info(c):
    env = _env(c)
    if env is None:
        return
    r = subprocess.run([str(exe()), 'info'], capture_output=True, text=True, env=env, timeout=600)
    if r.returncode:
        c.check(False, 'the info block: exit %d, %s' % (r.returncode, r.stdout[-200:]))
        return
    body = bytes.fromhex(r.stdout.strip())
    table = struct.unpack_from('<I', body, 4)[0]          # the first reference: the sound table
    count = struct.unpack_from('<I', body, table)[0]
    c.check(count > 0, 'the archive has %d sounds' % count)
    ids = [0x01000000 + i for i in range(count)] + \
        [0x01000000 + count, 0x01000000 + count + 1, 0x01FFFFFF, 0x02000000, 0x06000000, 0x04000000, 0, 0xFFFFFFFF]
    r = subprocess.run([str(exe()), 'sounds'], input=''.join('%x\n' % i for i in ids), capture_output=True, text=True,
                       env=env, timeout=600)
    if r.returncode:
        c.check(False, 'our answers: exit %d, %s' % (r.returncode, r.stderr[-200:]))
        return
    ours = [tuple(int(x, 16) for x in l.split()) for l in r.stdout.splitlines()]
    c.check(len(ours) == len(ids), 'ours answered %d of %d ids' % (len(ours), len(ids)))

    o = arm_original.original()
    heap = arm_original.HEAP
    at, reader, out = heap + 0x1000, heap + 0x100, heap + 0x200
    c.check(0x1000 + len(body) < arm_original.HEAP_SIZE - 0x2000, 'the info block (%d bytes) fits' % len(body))
    o.write(at, body)
    o.write(reader + 0x3C, struct.pack('<I', at))   # the archive's file reader: its info block at +0x3C
    wrong, users, words, bytes11 = [], 0, 0, 0
    for i, mine in zip(ids, ours):
        o.write(out, bytes(0x18))
        found = o.call(INFO, [reader, i, out])[0]
        player = struct.unpack('<I', o.read(out + 4, 4))[0] if found else 0xFFFFFFFF   # 0x005883B0's answer
        user = o.call(USER_PARAM, [reader, i])[0]
        users += user not in (0, 0xFFFFFFFF)
        o.write(out, bytes(4))                     # 0x00588194 reads its word from a 0 it set
        o.call(USER_WORD, [reader, i, 1, out])
        word = struct.unpack('<I', o.read(out, 4))[0]
        words += word != 0
        entry = o.call(ENTRY, [at, i])[0]
        b11 = o.call(BYTE11, [entry])[0] & 0xFF if entry else 0   # a start only reaches it with an entry
        bytes11 += b11 != 0
        if (player, user, word, b11) != mine:
            wrong.append('%08x: original %08x %08x %08x %x, ours %08x %08x %08x %x' % ((i, player, user, word, b11) + mine))
    c.check(not wrong, '%d of %d ids differ: %s' % (len(wrong), len(ids), '; '.join(wrong[:10])))
    c.check(users > 0, '%d sounds have a user parameter (so the read past the mask is reached)' % users)
    c.check(words > 0, '%d sounds have a second user parameter' % words)
    c.check(bytes11 > 0, '%d sounds have the optional value 0x11 set' % bytes11)


PLAYER_ENTRY, PLAYER_INFO = 0x0056CD24, 0x0056D38C


@test('gamesound_limit_info', sources=SRC)
def limit_info(c):
    """What the limits read from the archive (docs/sound.md, "Priority and the limits"), as nw::snd reads it in Unicorn
    on the archive's info block against our reader: each sound's priority and actor player (0x0056CC94's +0xC and +8,
    through 0x0056B9D0 and 0x0056B998), each player's playable count and heap size (0x0056CD24), and the archive player
    info's seven halfwords (0x0056D38C)."""
    env = _env(c)
    if env is None:
        return
    r = subprocess.run([str(exe()), 'info'], capture_output=True, text=True, env=env, timeout=600)
    r2 = subprocess.run([str(exe()), 'limitinfo'], capture_output=True, text=True, env=env, timeout=600)
    if r.returncode or r2.returncode:
        c.check(False, 'the info block or our reads: exit %d, %d' % (r.returncode, r2.returncode))
        return
    body = bytes.fromhex(r.stdout.strip())
    ours = [l.split() for l in r2.stdout.splitlines()]
    o = arm_original.original()
    heap = arm_original.HEAP
    at, reader, out = heap + 0x1000, heap + 0x100, heap + 0x200
    o.write(at, body)
    o.write(reader + 0x3C, struct.pack('<I', at))
    wrong, priorities, actors = [], set(), set()
    sounds = [l for l in ours if l[0] == 'S']
    players = [l for l in ours if l[0] == 'P']
    infos = [l for l in ours if l[0] == 'I']
    c.check(len(sounds) > 0 and len(players) > 0 and len(infos) == 1,
            'ours: %d sounds, %d players, %d infos' % (len(sounds), len(players), len(infos)))
    for _, i, prio, actor in sounds:
        o.write(out, bytes(0x18))
        found = o.call(INFO, [reader, 0x01000000 + int(i, 16), out])[0]
        got = (struct.unpack('<I', o.read(out + 0xC, 4))[0], struct.unpack('<I', o.read(out + 8, 4))[0])
        priorities.add(got[0])
        actors.add(got[1])
        if not found or got != (int(prio, 16), int(actor, 16)):
            wrong.append('sound %s: original %s, ours %s %s' % (i, got, prio, actor))
    for _, i, playable, heap_size in players:
        o.write(out, bytes(8))
        found = o.call(PLAYER_ENTRY, [reader, 0x04000000 + int(i, 16), out])[0]
        got = struct.unpack('<II', o.read(out, 8))
        if not found or got != (int(playable, 16), int(heap_size, 16)):
            wrong.append('player %s: original %s, ours %s %s' % (i, got, playable, heap_size))
    o.write(out, bytes(0x1C))
    found = o.call(PLAYER_INFO, [reader, out])[0]
    got = struct.unpack('<7I', o.read(out, 0x1C))
    if not found or list(got) != [int(v, 16) for v in infos[0][1:]]:
        wrong.append('archive player info: original %s, ours %s' % (got, infos[0][1:]))
    c.check(not wrong, '%d differ: %s' % (len(wrong), '; '.join(wrong[:10])))
    c.check(len(priorities) > 1, 'the sounds have %d priorities: %s' % (len(priorities), sorted(priorities)[:12]))
    c.check(len(actors) > 0, 'the sounds use actor players %s' % sorted(actors))


D3_INFO = 0x0056CD54


@test('gamesound_3d_info', sources=SRC)
def d3_info(c):
    """A sound's 3D information (docs/sound.md, "A 3D sound's start priority"), as nw::snd copies it in Unicorn
    (0x0056CD54: the entry 0x0056AF9C finds, its optional value 8 through 0x0056B970, 10 bytes) on the archive's info
    block, against our sound3DInfo, and soundUserParamOf against 0x0056CDA0, for every sound and for ids that are not
    sounds."""
    env = _env(c)
    if env is None:
        return
    r = subprocess.run([str(exe()), 'info'], capture_output=True, text=True, env=env, timeout=600)
    if r.returncode:
        c.check(False, 'the info block: exit %d, %s' % (r.returncode, r.stdout[-200:]))
        return
    body = bytes.fromhex(r.stdout.strip())
    table = struct.unpack_from('<I', body, 4)[0]
    count = struct.unpack_from('<I', body, table)[0]
    ids = [0x01000000 + i for i in range(count)] + \
        [0x01000000 + count, 0x01FFFFFF, 0x02000000, 0x04000000, 0, 0xFFFFFFFF]
    r = subprocess.run([str(exe()), '3dinfo'], input=''.join('%x\n' % i for i in ids), capture_output=True, text=True,
                       env=env, timeout=600)
    if r.returncode:
        c.check(False, 'our answers: exit %d, %s' % (r.returncode, r.stderr[-200:]))
        return
    ours = [tuple(int(x, 16) for x in l.split()) for l in r.stdout.splitlines()]
    c.check(len(ours) == len(ids), 'ours answered %d of %d ids' % (len(ours), len(ids)))
    o = arm_original.original()
    heap = arm_original.HEAP
    at, reader, out = heap + 0x1000, heap + 0x100, heap + 0x200
    o.write(at, body)
    o.write(reader + 0x3C, struct.pack('<I', at))
    wrong, found_n, curves, flags = [], 0, set(), set()
    for i, mine in zip(ids, ours):
        o.write(out, bytes(12))
        found = o.call(D3_INFO, [reader, i, out])[0]
        fl, ratio = struct.unpack('<II', o.read(out, 8))
        curve, m09 = o.read(out + 8, 2)
        user = o.call(USER_PARAM, [reader, i])[0]
        if found:
            found_n += 1
            curves.add(curve)
            flags.add(fl)
            got = (1, fl, ratio, curve, m09, user)
        else:
            got = (0,) + mine[1:5] + (user,)   # nothing copied: ours leaves its defaults, which nothing reads
        if got != mine:
            wrong.append('%08x: original %s, ours %s' % (i, ' '.join('%x' % v for v in got),
                                                          ' '.join('%x' % v for v in mine)))
    c.check(not wrong, '%d of %d ids differ: %s' % (len(wrong), len(ids), '; '.join(wrong[:10])))
    c.check(found_n > 0, '%d sounds have 3D information (curves %s, flags %s)'
            % (found_n, sorted(curves), sorted('%x' % f for f in flags)[:8]))


f32 = arm_original.f32_bits
NAN = 0x7FC00000
# A sound player's volume and its +0x40 to +0x54 as its constructor leaves them, and as 0x00293F60 and 0x0029536C set
# them (startup_world_sound compares those calls): Link flat on a wall, the Hint Glasses on, and back to neither.
PLAIN = [f32(1.0), 0, 0xFFFFFFFF, 0, 0, 0, 0]
WALL = [f32(0.8), 0, 2, f32(0.7), f32(-0.1), f32(1.0), f32(1.0)]
GLASSES = [f32(0.7), f32(-0.5), 2, 0, f32(-0.0), f32(1.0), 0]
NEITHER = [f32(1.0), 0, 2, 0, 0, 0, 0]


class Voices:
    """nw::snd's side of it in Unicorn: sound players, sounds and their voices laid out in memory. An update steps a
    sound's ramps (0x0040D8C8), makes its command 8 (0x0040D65C), has the sound thread's part copy that into the sound
    (0x0040FC8C to 0x0040FD04) and the sound give it to each track's voices (0x0041A728); then each voice's gains are
    0x00414038's and its filters what 0x00414730 gives the DSP, which it does only for a value that changed."""
    CMD_OWNER, CMD_ALLOC, CMD_SEND, COPY, COPY_END = 0x00412BB4, 0x00412A3C, 0x00412C68, 0x0040FC8C, 0x0040FD04
    RESORT = 0x0011224C   # a stop moves its sound in the player's list by priority: no lists here

    def __init__(self):
        self.o = o = arm_original.original()
        o.write(arm_original.DATA, o.data_as_loaded)
        o.reset_heap()
        for t, vt in enumerate((0x6F05E8, 0x6F05D4, 0x6F065C, 0x6F06AC, 0x6F06C0)):   # the five biquad kinds, as the start-up makes them
            self.w32(0x7164A4 + 4 * t, [vt])
            self.w32(0x7A3B1C + 4 * (t + 1), [0x7164A4 + 4 * t])
        o.write(0x7A3AA9, bytes([1]))   # the output mode: stereo
        self.owner, self.cmd, self.sink = self.room(0x188), self.room(0x40), self.room(0x40)
        self.players, self.sounds, self.back = {}, [], 0
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, fn, None, at, at) for at, fn in (
            (self.CMD_OWNER, lambda uc, *a: self.ret(self.owner)), (self.CMD_ALLOC, lambda uc, *a: self.ret(self.cmd)),
            (self.CMD_SEND, lambda uc, *a: self.ret()), (self.RESORT, lambda uc, *a: self.ret()), (self.COPY, self.enter),
            (self.COPY_END, lambda uc, *a: uc.reg_write(A.UC_ARM_REG_PC, self.back)))]

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)

    def room(self, n):
        at = self.o.alloc(n)
        self.o.write(at, bytes(n))
        return at

    def w32(self, at, words):
        self.o.write(at, struct.pack('<%dI' % len(words), *[w & 0xFFFFFFFF for w in words]))

    def ret(self, r0=None):
        uc = self.o.uc
        if r0 is not None:
            uc.reg_write(A.UC_ARM_REG_R0, r0)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def enter(self, uc, *a):   # the command in r5, as the thread's loop has it
        self.back = uc.reg_read(A.UC_ARM_REG_LR)
        uc.reg_write(A.UC_ARM_REG_R5, self.cmd)

    def player(self, i):
        if i not in self.players:
            self.players[i] = self.room(0x5C)
            self.o.call(0x00407FA4, [self.players[i]])
        return self.players[i]

    def settings(self, i, w):
        p = self.player(i)
        self.o.call(0x00407F88, [p], [w[0]])
        self.w32(p + 0x40, [w[1]])
        self.o.call(0x00407B38, [p, w[2]], [w[3]])
        self.w32(p + 0x4C, [w[4]])
        self.o.call(0x00407EF8, [p, 0], [w[5]])
        self.o.call(0x00407EF8, [p, 1], [w[6]])

    def start(self, said):
        """A sound from the line our side answered its start with, as 0x0040D440 leaves one and started."""
        one = f32(1.0)
        index, volume, main, a, b = said[:5]
        snd, inner, vt = self.room(0x110), self.room(0x200), self.room(0x40)
        o = self.o
        n = 2 * len(self.sounds)
        ret = o.stub([0xE12FFF1E], n)
        self.w32(vt, [ret] * 16)
        self.w32(vt + 0x20, [o.stub([0xE59F0000, 0xE12FFF1E, inner], n + 1)])
        self.w32(snd, [vt])
        self.w32(snd + 0x10, [self.player(index)])
        self.w32(snd + 0x30, [one, one, 0, 0, 0, 0, 0, 0xFFFFFFFF, 0, 0, one, one, 0])
        for at in (0x64, 0x74, 0x84, 0xB4):
            self.w32(snd + at, [one, one, 0, 0])
        o.write(snd + 0x95, b'\1')
        o.write(snd + 0x9A, b'\xff')
        self.w32(snd + 0xC4, [one, 0, one, 0, 0, 0, 0, 0, 0])
        self.w32(inner + 0xF4, [one])
        o.write(inner + 0xF8, bytes([main, a, b]))
        voices, tracks = [], []
        for k in range(5, len(said), 11):
            *track, place = said[k:k + 11]
            if place == 0:
                tracks.append(self.room(0x40))
                o.write(tracks[-1], b'\1')
                o.write(tracks[-1] + 0xC, bytes(track))
                self.w32(tracks[-1] + 0x18, [one, 0, 0])
            hold, voice, dsp, block = self.room(0x40), self.room(0x80), self.room(0x80), self.room(0x100)
            self.w32(tracks[-1] + 4 + 4 * place, [hold])
            self.w32(hold + 0x30, [voice])
            self.w32(dsp + 0x68, [block])
            self.w32(voice, [dsp])
            self.w32(voice + 8, [1])
            o.write(voice + 0x15, b'\1')
            o.write(voice + 0x20, struct.pack('<H', 0x30))
            voices.append((voice, dsp))
        self.sounds.append(dict(player=index, snd=snd, inner=inner, tracks=tracks, voices=voices, scale=volume / 127.0, stopping=False))

    def own(self, k, w):
        snd = self.sounds[k]['snd']
        for at, v in zip((0x0040DB44, 0x0040D5E4, 0x0040D5EC), w):
            self.o.call(at, [snd], [v])
        self.o.call(0x0040E1B0, [snd, 0], [w[3]])
        self.o.call(0x0040E1B0, [snd, 1], [w[4]])
        self.o.call(0x0040D8C0, [snd], [w[5]])

    def update(self):
        out = []
        for s in self.sounds:
            out.append(None if s is None else self.one(s))
        for k, s in enumerate(self.sounds):   # 0x0040DE90: a stop's fade at its end
            if s and s['stopping'] and self.o.read_u32(s['snd'] + 0x70) >= self.o.read_u32(s['snd'] + 0x6C):
                self.sounds[k] = out[k] = None
        return out

    def one(self, s):
        o, snd = self.o, s['snd']
        o.call(0x0040D8C8, [snd])
        o.call(0x0040D65C, [snd])
        o.call(self.COPY)
        for t in s['tracks']:
            o.call(0x0041A728, [s['inner'], t])
        out, at = [], self.sink
        for voice, dsp in s['voices']:
            o.call(0x00414038, [voice, 0, at])
            gains = struct.unpack('<12f', o.read(at, 48))
            volume = arm_original.bits_f32(o.read_u32(voice + 0x24))
            flags = struct.unpack('<H', o.read(voice + 0x20, 2))[0]
            o.write(voice + 0x20, struct.pack('<H', flags & 0x30))   # the filters' alone: no volume or pitch to a DSP
            o.call(0x00414730, [voice])
            on = o.read(dsp + 7, 1)[0]
            pole = struct.unpack('<2H', o.read(dsp + 8, 4)) if on & 1 else (0, 0)
            five = struct.unpack('<5H', o.read(dsp + 0xC, 10)) if on & 2 else (0,) * 5
            out.append(([s['scale'] * volume * g for g in gains], [on & 1, *pole, on >> 1 & 1, *five]))
        return out


def settings_script():
    """The lines for both sides: sound 0 a stream on its own player, 1 the same stream on another, 2 a wave."""
    rng = random.Random(418)
    hx = lambda *w: ' '.join('%x' % (v & 0xFFFFFFFF) for v in w)
    out = ['s 1 ffffffff', 's 1 %s', 's 2 ffffffff', 'u']   # %s: a player neither of the others is on
    put = lambda who, w: out.append('p %s %s' % (who, hx(*w)))
    # into the wall in the middle of a song, out again; the glasses on and off; from one straight to the other
    for w in (WALL, NEITHER, GLASSES, NEITHER, WALL, GLASSES, PLAIN):
        put('A', w)
        out.extend(['u', 'u'])
    # in the middle of a fade, there and back
    out.append('v 0 %s' % hx(f32(0.25), 10))
    for i in range(12):
        if i in (3, 8):
            put('A', WALL if i == 3 else NEITHER)
        out.append('u')
    out.append('v 0 %s' % hx(f32(1.0), 0))
    # sounds with values of their own, on a player with and without any
    own = [f32(0.25), f32(-0.25), f32(-0.2), f32(0.5), f32(0.125), f32(0.25)]
    for who in (0, 1):
        out.append('o %x %s' % (who, hx(*own)))
    for w in (PLAIN, WALL, GLASSES):
        put('A', w)
        put('B', GLASSES if w is WALL else PLAIN)
        out.append('u')
    # the edges each value is held to, and past them; every kind of filter and none; no number
    edge = [f32(v) for v in (0.0, -0.0, 1.0, -1.0, -2.0, 0.5, -0.5, 2.0, 1e-30, -1e-30, -0.1, -0.9, -0.8644)] + \
        [f32(1.0) - 1, f32(1.0) + 1, f32(-1.0) - 1, f32(-1.0) + 1, f32(0.9) - 0x100, NAN]
    for i in range(400):
        pick = lambda: rng.choice(edge) if rng.random() < 0.6 else f32(rng.uniform(-1.2, 1.2))
        volume = f32(rng.uniform(0.0, 1.5)) if rng.random() < 0.8 else rng.choice([0, f32(-0.5), f32(-0.0)])
        put(rng.choice('AABW'), [volume, pick(), rng.choice([-1, 0, 1, 2, 3, 4, 5, 6]), pick(), pick(), pick(), pick()])
        if rng.random() < 0.3:
            out.append('o %x %s' % (rng.choice([0, 1, 2]), hx(*[pick() for _ in range(6)])))
        out.append('u')
    # a sound that leaves its player: its stop over 4 frames in the wall, the others and the next one there as they were
    put('A', WALL)
    put('B', PLAIN)
    out += ['u', 'x 0 4'] + ['u'] * 6 + ['s 1 ffffffff', 'u', 'u']
    put('A', NEITHER)
    out += ['u', 'x 2 0', 'u', 'q B', 'u', 'q A', 'u']   # each player's sounds alone: sound 1 is on B by its start info
    return out


@test('gamesound_player_settings', sources=SRC)
def player_settings(c):
    """What a sound player's settings do to the voices of the sounds on it (docs/sound.md, "What a sound player does to
    its sounds"), after each update: the filters' numbers exactly, the gains to a millionth, ours multiplying the
    volumes in another order."""
    env = _env(c)
    if env is None:
        return
    script = settings_script()
    ask = subprocess.run([str(exe()), 'settings'], input='s 1 ffffffff\ns 2 ffffffff\n', capture_output=True, text=True,
                         env=env, timeout=600)
    first = [int(l.split()[0], 16) for l in ask.stdout.splitlines()]
    if len(first) != 2:
        c.check(False, 'the sounds did not start: exit %d %s' % (ask.returncode, ask.stderr[-200:]))
        return
    names = {'A': first[0], 'W': first[1], 'B': next(i for i in range(8) if i not in first)}
    lines = []
    for l in script:
        w = l.split()
        if w[0] in 'pq':
            w[1] = '%x' % names[w[1]]
        lines.append(' '.join(w) % names['B'] if '%s' in l else ' '.join(w))
    r = subprocess.run([str(exe()), 'settings'], input=''.join(l + '\n' for l in lines), capture_output=True, text=True,
                       env=env, timeout=600)
    c.check(r.returncode == 0, 'ours stopped with %d: %s' % (r.returncode, r.stderr[-300:]))
    answers = iter(r.stdout.splitlines())
    orig = Voices()
    wrong, seen = [], {'open': 0, 'mono': 0, 'biquad': 0, 'gone': 0}
    try:
        for n, l in enumerate(lines):
            what, *w = l.split()
            w = [int(x, 16) for x in w]
            if what == 's':
                orig.start([int(x, 16) for x in next(answers, '0 0 0 0 0').split()])
            elif what == 'p':
                orig.settings(w[0], w[1:])
            elif what == 'o':
                orig.own(w[0], w[1:])
            elif what == 'v':
                orig.o.call(0x0040E1BC, [orig.sounds[w[0]]['snd'], w[2]], [w[1]])
            elif what == 'x' and w[1]:
                orig.o.call(0x001110BC, [orig.sounds[w[0]]['snd'], w[1]])
                orig.sounds[w[0]]['stopping'] = True
            elif what == 'x':
                orig.sounds[w[0]] = None
            elif what == 'q':
                orig.sounds = [None if s and s['player'] == w[0] else s for s in orig.sounds]
            else:
                want, got = orig.update(), next(answers, '').split()
                c.check(len(want) == len(got), 'line %d: %d sounds, ours %d' % (n, len(want), len(got)))
                for k, (a, b) in enumerate(zip(want, got)):
                    if a is None or b == '-':
                        seen['gone'] += a is None
                        if a is not None or b != '-':
                            wrong.append('line %d sound %d: one side has ended' % (n, k))
                        continue
                    voices = [v.split(',') for v in b.split(';') if v]
                    if len(voices) != len(a):
                        wrong.append('line %d sound %d: %d voices, ours %d' % (n, k, len(a), len(voices)))
                    for (gains, filters), v in zip(a, voices):
                        nums = [arm_original.bits_f32(int(x, 16)) for x in v[:13]]
                        mine = [nums[0] * g for g in nums[1:]]
                        flt = [int(x, 16) for x in v[13:]]
                        seen['mono' if filters[0] else 'open'] += 1
                        seen['biquad'] += filters[3]
                        # a gain that is no number: ours keeps such a voice silent (docs/fixes.md)
                        near = all(abs(x - y) <= 1e-6 * max(abs(x), 1e-3) or (x != x and y == 0) for x, y in zip(gains, mine))
                        if flt != filters or not near:
                            wrong.append('line %d (%s) sound %d: original %s %s, ours %s %s' % (n, lines[n - 1], k, gains, filters, mine, flt))
    finally:
        orig.close()
    c.check(not wrong, '%d differ: %s' % (len(wrong), '; '.join(wrong[:4])))
    c.check(all(seen.values()), 'every case is met: %s' % seen)
    c.check(next(answers, None) is None, 'ours answers no more')


# The original's side of gamesound_limits: the dump's players 1, 6 and 11 (2, 1 and 16 sounds) and its pools.
PLAYERS = {1: 2, 6: 1, 11: 16}
POOL_AT = (0x20, 0xB8, 0x6C)                  # sequences, streams, waves (the archive player's)
FREE = (48, 4, 32)
RESORT_IN_POOL = (0x0041DE44, 0x0040EE8C, 0x004103A8)   # each kind's virtual +0x24
MANAGER_AT = (0x118, 0x29E4, 0x118)           # where it keeps its pool
CHOOSE = (0x0040A9EC, 0x0040AB38, 0x0040AC84)   # the start's choice from the pool of its kind, up to the add's answer
ADDED, REFUSED = 0x0040AD90, 0x0040AE70
CAN, INIT, STOP, PAUSE, START, HOLD, FRAME = (0x00407C04, 0x0040D440, 0x001110BC, 0x0040DA3C, 0x0040D80C, 0x0040D9C8,
                                              0x0040BE08)
SOUND = 0x2A00                                # room for a stream's pool pointer


class Stops:
    """nw::snd's starts (from the pool's choice on), stops, pauses and frames on its own lists. A sound's shutdown (its
    virtual +0x10) takes it off its player and back to its pool's free list; its command 8 and what the update sends the
    sound thread are not run, but for the voices' pause (command 7)."""

    def __init__(self):
        self.o = o = arm_original.original()
        o.write(arm_original.DATA, o.data_as_loaded)
        o.reset_heap()
        self.cmd, self.owner = self.room(0x40), self.room(0x188)
        self.shut_fn = o.stub([0xE12FFF1E], 0)   # bx lr, hooked
        ret, one = o.stub([0xE12FFF1E], 1), o.stub([0xE3A00001, 0xE12FFF1E], 2)   # mov r0, #1
        self.vtables, self.inners, self.voices_paused, self.sounds, self.ids = [], {}, {}, [], {}
        self.players = self.room(0x5C * 12)
        self.archive = self.room(0x200)
        self.w32(self.archive + 0x18, [12, self.players])
        for i in range(12):
            o.call(0x00407FA4, [self.players + 0x5C * i])
            o.call(0x00407C6C, [self.players + 0x5C * i, PLAYERS.get(i, 1)])
        for k, at in enumerate(POOL_AT):
            for head in (at + 0xC, at + 0x18):   # in use, free (their counts before them)
                self.w32(self.archive + head, [self.archive + head] * 2)
            vt = self.room(0x40)
            self.w32(vt, [ret] * 16)
            for slot, fn in ((0xC, INIT), (0x10, self.shut_fn), (0x14, one), (0x24, RESORT_IN_POOL[k]), (0x28, 0x0040D8C8)):
                self.w32(vt + slot, [fn])
            self.vtables.append(vt)
            for _ in range(FREE[k]):
                s, inner = self.room(SOUND), self.room(0x40)
                self.w32(s, [vt])
                self.w32(s + MANAGER_AT[k], [self.archive + at])
                self.inners[s] = inner
                self.link_last(s + 0xF4, at + 0x18)
        # virtual +0x20, the sound's part on the sound thread: each sound's own
        get = o.stub([0xE59009F0, 0xE12FFF1E], 3)   # ldr r0, [r0, #0x9F0]
        for s, inner in self.inners.items():
            self.w32(s + 0x9F0, [inner])
        for vt in self.vtables:
            self.w32(vt + 0x20, [get])
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, fn, None, at, at) for at, fn in (
            (self.shut_fn, self.shutdown), (0x00412BB4, lambda uc, *a: self.ret(self.owner)),
            (0x00412A3C, lambda uc, *a: self.ret(self.cmd)), (0x00412C68, self.send), (0x00412E2C, self.skip),
            (0x00412C8C, self.skip), (0x0010A8D4, self.skip), (ADDED, self.added), (REFUSED, self.refused))]
        self.hooks += [o.uc.hook_add(UC_HOOK_CODE, self.choose, None, at, at) for at in CHOOSE]
        self.pending = None
        o.uc.ctl_flush_tb()

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)

    def room(self, n):
        at = self.o.alloc(n)
        self.o.write(at, bytes(n))
        return at

    def w32(self, at, words):
        self.o.write(at, struct.pack('<%dI' % len(words), *[w & 0xFFFFFFFF for w in words]))

    def r(self, at):
        return self.o.read_u32(at)

    def ret(self, r0):
        self.o.uc.reg_write(A.UC_ARM_REG_R0, r0)
        self.skip(self.o.uc)

    def skip(self, uc, *_):
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def send(self, uc, *_):
        kind, inner, on = self.o.read(self.cmd + 4, 1)[0], self.r(self.cmd + 0x10), self.o.read(self.cmd + 0x14, 1)[0]
        if kind == 7:
            self.voices_paused[inner] = on
        self.skip(uc)

    def link_last(self, node, head):
        end = self.archive + head
        last = self.r(end + 4)
        self.w32(node, [end, last])
        self.w32(last, [node])
        self.w32(end + 4, [node])
        self.w32(end - 4, [self.r(end - 4) + 1])

    def unlink(self, node, count_at):
        nxt, prev = self.r(node), self.r(node + 4)
        self.w32(prev, [nxt])
        self.w32(nxt + 4, [prev])
        self.w32(count_at, [self.r(count_at) - 1])
        self.w32(node, [0, 0])

    def shutdown(self, uc, *_):
        s = uc.reg_read(A.UC_ARM_REG_R0)
        k = self.vtables.index(self.r(s))
        p = self.r(s + 0x10)
        if p:
            self.unlink(s + 0xFC, p)
            self.unlink(s + 0x104, p + 0xC)
            self.w32(s + 0x10, [0])
        self.unlink(s + 0xF4, self.archive + POOL_AT[k] + 8)
        self.link_last(s + 0xF4, POOL_AT[k] + 0x18)
        self.sounds[self.ids.pop(s)] = None
        self.skip(uc)

    def added(self, uc, *_):
        self.took = (0 if uc.reg_read(A.UC_ARM_REG_R0) else 0xFF, uc.reg_read(A.UC_ARM_REG_R7))
        uc.reg_write(A.UC_ARM_REG_PC, arm_original.RETURN)

    def refused(self, uc, *_):
        self.took = (0xD, 0)
        uc.reg_write(A.UC_ARM_REG_PC, arm_original.RETURN)

    def choose(self, uc, *_):
        """The start's registers and stack as it reaches the pool, once (its loop goes back past here)."""
        if not self.pending:
            return
        p, base, ambient = self.pending
        self.pending = None
        sp = uc.reg_read(A.UC_ARM_REG_SP)
        self.w32(sp + 0x5C, [p])              # the sound player, for the add
        self.w32(sp + 0x60, [base + ambient])
        self.w32(sp + 0x9C, [0])              # the sound's id
        for reg, v in ((A.UC_ARM_REG_R4, self.archive), (A.UC_ARM_REG_R5, ambient), (A.UC_ARM_REG_R6, 0),
                       (A.UC_ARM_REG_R7, 0), (A.UC_ARM_REG_R9, base)):
            uc.reg_write(reg, v & 0xFFFFFFFF)

    def start(self, kind, player, base, ambient, begin):
        """0x0040A7EC from the sound player's room (0x00407C04; the actor player 0 has no limit to speak of) on."""
        p, total = self.players + 0x5C * player, base + ambient
        self.sounds.append(None)
        if not self.o.call(CAN, [p, min(max(total, 0), 127)])[0]:
            return 1
        self.pending, self.took = (p, base, ambient), None
        self.o.call(CHOOSE[kind], [])
        code, s = self.took
        if code == 0:
            self.sounds[-1], self.ids[s] = s, len(self.sounds) - 1
            self.voices_paused.pop(self.inners[s], None)
            if begin:
                self.o.call(START, [s])
        return code

    def walk(self, sentinel, offset):
        out, n = [], self.r(sentinel)
        while n != sentinel and len(out) < 100:
            out.append(str(self.ids.get(n - offset, '?')))
            n = self.r(n)
        return out

    def run(self, line):
        what, *w = line.split()
        a, b, c, d = ([int(x) for x in w] + [0] * 4)[:4]
        had = set(self.ids.values())
        answer = None
        if what in 'sq':
            answer = self.start(a, b, c, (0, 20, -20)[d], what == 's')
            if answer == 0:
                had.add(len(self.sounds) - 1)
        elif what == 'u':
            self.o.call(FRAME, [self.archive])
        elif what == 'n':
            for s in list(self.sounds):
                if s:
                    self.o.call(STOP, [s, 0])
        elif self.sounds[a]:
            s = self.sounds[a]
            if what == 'x':
                self.o.call(STOP, [s, b])
            elif what == 'a':
                self.o.call(PAUSE, [s, b, c])
            elif what == 'h':
                self.o.call(HOLD, [s, b])
        out = [] if answer is None else ['r %d' % answer]
        out.append(' '.join(['x'] + [str(i) for i in sorted(had - set(self.ids.values()))]))
        for i in PLAYERS:
            p = self.players + 0x5C * i
            out.append(' '.join(['| %d:' % i] + self.walk(p + 4, 0xFC) + [';'] + self.walk(p + 0x10, 0x104)))
        for at in POOL_AT:
            out.append(' '.join(['| pool'] + self.walk(self.archive + at + 0xC, 0xF4)))
        out.append('|')
        for i, s in enumerate(self.sounds):
            if s:
                held = min(max(self.o.read(s + 0x99, 1)[0] + struct.unpack('<i', self.o.read(s + 0x50, 4))[0], 0), 127)
                state = self.o.read(s + 0x9D, 1)[0]
                # a sequence has no voices until it runs, and nothing runs it here
                voiced = self.vtables.index(self.r(s)) and self.o.read(s + 0x95, 1)[0]
                out.append('%d:%d:%d:%d' % (i, held, state, bool(voiced and self.voices_paused.get(self.inners[s]))))
        return ' '.join(out)


def stop_script():
    """The lines for both sides. Sounds are numbered by the starts, so each scene names its own by `n`, the next."""
    out, n = [], [0]

    def new(*w):
        out.append(' '.join(str(x) for x in w))
        n[0] += w[0] in 'sq'
        return n[0] - 1

    def start(kind=2, player=11, base=64, ambient=0, how='s'):
        return new(how, kind, player, base, ambient)

    def stop(s, frames=30):
        new('x', s, frames)

    def frames(k=1):
        for _ in range(k):
            new('u')

    # a full player of two, its second fading: then one of a lower, the same, a higher priority and of 0
    for later in (30, 64, 90, 0):
        new('n')
        a, b = start(player=1), start(player=1)
        stop(b)
        frames()
        start(player=1, base=later)
        frames(40)
    # two fading, stopped in either order, and the first of them stopped again, which puts it behind the other
    for first, again in ((0, False), (1, False), (0, True), (1, True)):
        new('n')
        two = [start(player=1), start(player=1)]
        stop(two[first])
        stop(two[1 - first])
        if again:
            frames(5)
            stop(two[first])
        frames()
        start(player=1, base=10)
        frames(40)
    # one fading stopped again: the rest of its fade, over the new count
    for second in (30, 100, 1, 0):
        new('n')
        a, b = start(player=1), start(player=6)
        stop(a, 20)
        stop(b, 20)
        frames(10)
        stop(a, second)
        frames(60)
    # the ambient priority on top of the fading sound's 0: more, and less, than the newcomer's
    for ambient, later in ((1, 19), (1, 20), (1, 21), (2, 0), (2, 1)):
        new('n')
        a, b = start(player=1, base=10, ambient=ambient), start(player=1, base=15)
        frames()
        stop(a)
        frames()
        start(player=1, base=later)
        frames(2)
        new('n')
        a, b = start(player=1, base=64, ambient=ambient), start(player=1, base=64)
        stop(b)
        stop(a)
        start(player=1, base=later)
        frames()
    # the pools: the streams' four full with one and two fading, then a lower one; and the order in each kind's pool
    new('n')
    four = [start(kind=1) for _ in range(4)]
    stop(four[2])
    frames()
    start(kind=1, base=10)
    start(kind=1, base=5)
    for i in (1, 3):
        stop(four[i])
    start(kind=1, base=0)
    frames(40)
    for kind in (0, 1, 2):
        new('n')
        three = [start(kind=kind) for _ in range(3)]
        start(kind=kind, base=0, ambient=1)
        stop(three[1])
        stop(three[2])
        stop(three[1])
        frames()
    # a full pool of waves, its last fading
    new('n')
    waves = [start() for _ in range(16)] + [start(player=1) for _ in range(2)] + [start(player=6)]
    waves += [start() for _ in range(2)]
    frames()
    stop(waves[0], 0)
    stop(waves[9])
    start(base=1)
    frames(40)
    # held: a stop's fade is not cut at the hold's end
    new('n')
    a = start()
    new('h', a, 1)
    frames()
    new('h', a, 1)
    stop(a, 10)
    frames(14)
    # paused: ended at once. Pausing: never paused. Resuming before the update: its voices stay paused while it fades
    for kind in (1, 2):
        new('n')
        a = start(kind=kind)
        frames()
        new('a', a, 1, 1)
        frames(2)
        stop(a)
        frames()
        b = start(kind=kind)
        frames()
        new('a', b, 1, 10)
        frames(3)
        stop(b)
        frames(40)
        c = start(kind=kind)
        frames()
        new('a', c, 1, 2)
        frames(4)
        new('a', c, 0, 10)
        stop(c)
        frames(40)
        d = start(kind=kind)
        frames()
        new('a', d, 1, 2)
        frames(4)
        new('a', d, 0, 10)
        frames(3)
        stop(d)
        frames(40)
    # prepared only, stopped with a fade: ended at once; started but not yet updated: it fades; no fade: at once
    new('n')
    start(player=6)
    start(player=6, base=63)                    # nothing fading: a lower one refused
    new('n')
    a = start(how='q', player=6)
    stop(a)
    b = start(player=6)
    stop(b)
    frames(40)
    c = start(player=6)
    frames()
    stop(c, 0)
    return out


@test('gamesound_limits', sources=SRC)
def limits(c):
    """The starts' answers and who gives way, on the dump's players (ours alone), then stops with a fade and what they
    do to who gives way (docs/sound.md, "Priority and the limits"): after each line of a script, the sounds ended, the
    players' and pools' lists and each sound's priority and pause, ours and nw::snd's."""
    env = _env(c)
    if env is None:
        return
    r = subprocess.run([str(exe()), 'gamesound_limits'], capture_output=True, text=True, env=env, timeout=600)
    c.check(r.returncode == 0 and 'game_sound_library_tests:' in r.stdout,
            'ours: exit %s: %s' % (r.returncode, (r.stdout[-1500:] + r.stderr[-300:])))
    script = stop_script()
    r = subprocess.run([str(exe()), 'stops'], input=''.join(l + '\n' for l in script), capture_output=True, text=True,
                       env=env, timeout=600)
    c.check(r.returncode == 0, 'ours stopped with %d: %s' % (r.returncode, r.stderr[-300:]))
    mine = [' '.join(l.split()) for l in r.stdout.splitlines()]
    orig = Stops()
    try:
        theirs = [' '.join(orig.run(l).split()) for l in script]
    finally:
        orig.close()
    wrong = [n for n, (a, b) in enumerate(zip(theirs, mine)) if a != b]
    c.check(not wrong and len(theirs) == len(mine), '%d of %d lines differ (ours %d); the first, line %s (%s): original '
            '%r, ours %r' % (len(wrong), len(theirs), len(mine), wrong[:1], script[wrong[0]] if wrong else '',
                             theirs[wrong[0]] if wrong else '', mine[wrong[0]] if wrong else ''))
    answers = {l.split()[1] for l in theirs if l.startswith('r ')}
    c.check(answers == {'0', '1', '13'}, 'the starts met: %s' % sorted(answers))
