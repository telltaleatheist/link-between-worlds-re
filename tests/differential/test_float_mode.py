"""The program's float modes (src/platform/system/float_mode.h): the game's threads flush denormals as the 3DS's VFP did,
platform threads (SDL's audio device callback, on the dummy driver) keep the host's default (docs/arm-arithmetic.md, "Our
program's threads").

Not a differential test: nothing here runs the original. The tests are in tests/system/float_mode_tests.cpp, built into one
program with the audio output's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/system/float_mode.h', 'src/crt/arm_float.h', 'src/platform/audio/audio_config.h',
          'src/platform/audio/audio_config.cpp', 'src/platform/audio/frame_queue.h', 'src/platform/audio/frame_queue.cpp',
          'src/platform/audio/audio_output.h', 'src/platform/audio/audio_output.cpp', 'src/platform/clock/game_clock.h',
          'src/platform/clock/game_clock.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'tests/system/float_mode_tests.cpp', 'tests/native/quiet_faults.h', 'tests/differential/test_float_mode.py']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('float_mode_tests.exe' if sys.platform == 'win32' else 'float_mode_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O2', '-Wall', '-pthread', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('float_mode_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('float_mode_' + name, sources=MODULE)
    def _run(c, name=name):
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')   # nothing ever plays out loud
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
        done = [l for l in r.stdout.splitlines() if l.startswith('float_mode_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[1]) - 1
    return _run


for _n in ['game_thread', 'platform_thread', 'audio_device_thread']:
    _t(_n)
