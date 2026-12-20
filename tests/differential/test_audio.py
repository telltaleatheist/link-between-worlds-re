"""Sound out (src/platform/audio): the DSP cadence, the buffer policy, volume and mute, the [audio] table and the SDL stream on the dummy driver.

Not a differential test: nothing here runs the original. The tests are in tests/audio/audio_tests.cpp, built into one
program with the module's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/audio/audio_config.h', 'src/platform/audio/audio_config.cpp', 'src/platform/audio/frame_queue.h',
          'src/platform/audio/frame_queue.cpp', 'src/platform/audio/audio_output.h', 'src/platform/audio/audio_output.cpp',
          'src/platform/clock/game_clock.h', 'src/platform/clock/game_clock.cpp', 'src/platform/input/toml_lite.h',
          'src/platform/input/toml_lite.cpp', 'tests/audio/audio_tests.cpp', 'tests/native/quiet_faults.h',
          'src/platform/system/float_mode.h', 'src/crt/arm_float.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('audio_tests.exe' if sys.platform == 'win32' else 'audio_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('audio_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')   # nothing ever plays out loud
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('audio_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('audio_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['cadence_exact', 'stall_owes_only_capped_steps', 'queue_underrun_and_priming', 'queue_overflow_drops_oldest_whole_frames',
           'volume_and_mute', 'config', 'no_device_never_blocks_and_counts', 'dummy_device_plays_and_submit_never_blocks']:
    _t(_n)
