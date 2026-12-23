"""The game's sound files (src/platform/audio: ctr_wave, csar, sound_player): CWAV, CSTM, CWAR, the sound archive and the by-name player.
Not a differential test: nothing here runs the original. Every file in tests/audio/sound_tests.cpp is made up by its builders from the
layouts in docs/sound.md, and every expected sample was worked out by hand from the DSP-ADPCM rule (docs/audio.md), never from the
readers. No game bytes. Built into one program with the module's sources, under the address and undefined-behavior sanitizers, and
run headless; no audio device is opened."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/audio/ctr_wave.h', 'src/platform/audio/ctr_wave.cpp', 'src/platform/audio/csar.h', 'src/platform/audio/csar.cpp',
          'src/platform/audio/sound_player.h', 'src/platform/audio/sound_player.cpp', 'src/platform/audio/ctr_bank.h', 'src/platform/audio/ctr_bank.cpp',
          'src/platform/audio/ctr_seq.h', 'src/platform/audio/ctr_seq.cpp', 'src/platform/audio/sequencer.h', 'src/platform/audio/sequencer.cpp', 'src/platform/audio/seq_math.h', 'src/platform/audio/seq_math.cpp', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
          'src/crt/game_sine.h',
          'src/platform/audio/mixer/adpcm.h', 'src/platform/audio/mixer/adpcm.cpp', 'src/platform/audio/mixer/effects.h',
          'src/platform/audio/mixer/effects.cpp', 'src/platform/audio/mixer/mixer.h', 'src/platform/audio/mixer/mixer.cpp',
          'src/platform/audio/frame_queue.h', 'src/platform/audio/frame_queue.cpp', 'tests/audio/sound_tests.cpp', 'tests/native/quiet_faults.h',
          'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/game/common/game_tables.cpp', 'src/game/common/not_ported.h', 'src/game/common/not_ported.cpp', 'tests/objects/game_tables_env.h']
_exe = []


# A sanitizer finding ends the program with the quiet-fault code and its report on stderr, never abort(): on macOS abort_on_error is on by default,
# and an abort writes a crash report and can show a dialog (docs/native-objects.md, "Stops and their exit codes").
SANITIZER_OPTIONS = 'abort_on_error=0:exitcode=93'


def _sanitizers():
    """ASan and UBSan, or UBSan alone on a host where ASan cannot start (the Raspberry Pi 5's kernel has a 39-bit address
    space and clang's ASan runtime asks for memory above it): found by building and running an empty program with ASan."""
    if sys.platform == 'win32':
        return []
    d = native.build_dir()
    d.mkdir(parents=True, exist_ok=True)
    src, exe = d / 'asan_probe.cpp', d / 'asan_probe'
    src.write_text('int main() { return 0; }\n')
    built = subprocess.run([native.compiler(), '-fsanitize=address', str(src), '-o', str(exe)], capture_output=True)
    works = built.returncode == 0 and subprocess.run([str(exe)], capture_output=True).returncode == 0
    return ['-fsanitize=' + ('address,undefined' if works else 'undefined'), '-fno-sanitize-recover=undefined']


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sound_tests.exe' if sys.platform == 'win32' else 'sound_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        sanitize = _sanitizers()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'src/platform/audio'),
               '-I' + str(ROOT / 'src/platform/audio/mixer'), '-ffp-contract=off'] + sanitize + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sound_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
               ASAN_OPTIONS=SANITIZER_OPTIONS, UBSAN_OPTIONS=SANITIZER_OPTIONS)   # nothing plays out loud
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=300)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('sound_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, (r.stderr or r.stdout)[-300:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1
    return r


def _t(name):
    @test('sound_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['cwav_pcm', 'cwav_adpcm', 'cwav_refusals', 'cstm_blocks', 'cstm_loop_and_pcm', 'cstm_refusals', 'cwar', 'csar_tables',
           'wave_sound_resolution', 'csar_refusals', 'player_stream_routing', 'player_stream_tracks', 'player_stream_effects', 'player_sequence', 'player_sequence_params', 'player_sequence_priority', 'player_wave_and_finish', 'player_unaligned_loop', 'player_loop_context', 'hostile']:
    _t(_n)
