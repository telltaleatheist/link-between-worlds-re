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
SRC = BUILT + ['src/platform/audio/game_sound_library.h', 'src/platform/audio/csar.h', 'src/game/sound/sound_library.h',
               'src/platform/audio/sound_player.h', 'src/platform/audio/sequencer.h', 'src/platform/audio/seq_math.h',
               'src/platform/audio/ctr_seq.h', 'src/platform/audio/ctr_bank.h', 'src/platform/audio/ctr_wave.h',
               'src/platform/audio/mixer/mixer.h',
               'tests/differential/test_game_sound_library.py', 'tests/objects/game_tables_env.h',
               'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('game_sound_library_tests.exe' if sys.platform == 'win32' else 'game_sound_library_tests')
        cmd = [native.compiler(), '-std=c++20', '-O1', '-Wall', '-Wno-unused-parameter', '-fno-fast-math',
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
           'gamesound_play', 'gamesound_finish', 'gamesound_handle']:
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
