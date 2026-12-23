"""The DSP's voices (src/platform/audio/mixer): ADPCM, PCM, pitch and interpolation, the buffer queue and its done flags, volume and
mix levels, clipping, the voice limit, filters. Not a differential test: nothing here runs the original. Every expected value in
tests/audio/mixer_tests.cpp was worked out by hand from the published rules (docs/audio.md, "The mixer"), never from the code.
The tests are built into one program with the module's sources and run headless; no audio device is opened."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/audio/mixer/adpcm.h', 'src/platform/audio/mixer/adpcm.cpp', 'src/platform/audio/mixer/effects.h', 'src/platform/audio/mixer/effects.cpp', 'src/platform/audio/mixer/mixer.h',
          'src/platform/audio/mixer/mixer.cpp', 'src/platform/audio/frame_queue.h', 'src/platform/audio/frame_queue.cpp',
          'src/platform/audio/audio_output.h', 'src/platform/audio/audio_output.cpp', 'tests/audio/mixer_tests.cpp', 'tests/native/quiet_faults.h',
          'src/platform/system/float_mode.h', 'src/crt/arm_float.h',
          'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/game/common/game_tables.cpp', 'src/game/common/not_ported.h', 'src/game/common/not_ported.cpp', 'tests/objects/game_tables_env.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('mixer_tests.exe' if sys.platform == 'win32' else 'mixer_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'src/platform/audio'),
               '-I' + str(ROOT / 'src/platform/audio/mixer')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('mixer_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('mixer_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1
    return r


def _t(name):
    @test('mixer_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['adpcm_decode', 'adpcm_loop_context', 'pcm_pitch_one_bit_exact', 'pitch_two_and_half_each_mode',
           'queue_handoff_and_done_flags', 'volume_mix_and_clipping', 'voice_limit', 'filters', 'mixer_feeds_the_output', 'effect_parameters', 'delay_impulse',
           'reverb_impulse', 'aux_bus_delivery']:
    _t(_n)
