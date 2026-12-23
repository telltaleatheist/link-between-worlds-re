"""The one settings file (src/platform/settings) read by the input and clock modules.

Not a differential test: nothing here runs the original. The tests are in tests/settings/settings_tests.cpp, built into one
program with the module's sources and run headless. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/settings/settings.h', 'src/platform/settings/settings.cpp', 'src/platform/clock/game_clock.h',
          'src/platform/clock/game_clock.cpp', 'src/platform/gfx/renderer/video_config.h', 'src/platform/gfx/renderer/video_config.cpp', 'src/platform/audio/audio_config.h',
          'src/platform/audio/audio_config.cpp', 'src/platform/fs/mods_config.h', 'src/platform/fs/mods_config.cpp', 'src/platform/system/console_settings.h', 'src/platform/system/console_settings.cpp', 'src/game/sdk/system_settings.h', 'src/platform/system/play_coins.h', 'src/platform/system/play_coins.cpp', 'src/platform/system/shadow_links.h', 'src/platform/system/shadow_links.cpp', 'src/platform/system/streetpass_box.h', 'src/platform/system/streetpass_box.cpp', 'src/game/streetpass/bounty_rule.h', 'src/game/streetpass/bounty_rule.cpp', 'src/platform/text/string_table.h', 'src/platform/text/string_table.cpp', 'src/platform/fs/save_store.h', 'src/platform/fs/save_store.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
          'src/platform/input/input_config.h', 'src/platform/input/input_config.cpp', 'src/platform/input/hid_pad.h',
          'tests/settings/settings_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('settings_tests.exe' if sys.platform == 'win32' else 'settings_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('settings_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy')
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=120)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('settings_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in failed:
        c.check(False, l)
    if done:
        n = int(done[0].split()[1])
        c.total += n - 1     # the check above counted once; add the program's own checks
    return r


def _t(name):
    @test('settings_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['default_file_has_every_module', 'unowned_tables_reported_once', 'each_module_reads_only_its_own_tables',
           'one_bad_value_costs_only_that_key', 'file_made_once_and_never_overwritten', 'non_ascii_folder']:
    _t(_n)
