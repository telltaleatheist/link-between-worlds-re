"""The input module (src/platform/input): the 3DS pad state from SDL3 gamepads and the keyboard.

Not a differential test: nothing here runs the original. The tests are in tests/input/input_tests.cpp, built into one
program with the module's sources and run headless (SDL's dummy video and audio drivers, SDL's virtual joystick for a
made-up pad; no window, no sound, no real controller is opened). Each registered test names one function in that
program; the program's `FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/input/hid_pad.h', 'src/platform/input/input_config.h', 'src/platform/input/input_config.cpp',
          'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp', 'src/platform/input/pad_input.h',
          'src/platform/input/pad_input.cpp', 'src/platform/input/stick_repeat.h', 'src/platform/input/stick_repeat.cpp', 'src/platform/input/game_input_library.h',
          'src/platform/input/game_input_library.cpp', 'src/game/sdk/input_library.h', 'tests/input/input_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('input_tests.exe' if sys.platform == 'win32' else 'input_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('input_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('input_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('input_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['bit_layout', 'cpad_directions', 'keyboard_buttons_and_edges', 'keyboard_circle_pad', 'stick_scaling_and_dead_zone',
           'gamepad_buttons_by_position', 'gamepad_circle_pad', 'hot_plug_and_several_pads', 'config', 'both_sticks', 'stick_repeat',
           'game_library', 'events_never_fill']:
    _t(_n)
