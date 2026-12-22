"""The game's sound library on the PC (src/platform/audio/game_sound_library, tests/audio/game_sound_library_tests.cpp) on
the player's own sound archive (ALBW_DUMP, read only; nothing from it is kept) and the game's tables (ALBW_CODE_BIN):
every answer the sound start-up asks for, checked against the archive (gamesound_open, _players, _heap, _effects,
_system); an open from memory stopping the program (gamesound_kind2); and gamesound_info, which runs nw::snd's own
reads of a sound's info as the original code in Unicorn on the archive's info block (0x0056CC94, whose +4 is what
0x005883B0 answers; 0x0056CDA0, what 0x00588174 answers; 0x0056CE68 with 1, the user word 0x00588194 reads; and
0x0056B928 on the entry 0x0056AF9C finds, the byte the start sends as command 0x0B) for every sound and for ids that
are not sounds, against the library's soundPlayerId, soundUserParam and soundUserWord and the archive reader's byte.
Fails without a dump."""
import os
import struct
import subprocess
import sys

import arm_original
import native
import startup_run
from check import test

ROOT = native.ROOT
INFO, USER_PARAM, USER_WORD, ENTRY, BYTE11 = 0x0056CC94, 0x0056CDA0, 0x0056CE68, 0x0056AF9C, 0x0056B928
KIT = ['extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/src/hash.cpp']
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
           'gamesound_play', 'gamesound_finish', 'gamesound_handle', 'gamesound_frame', 'gamesound_limits', 'gamesound_3d']:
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
