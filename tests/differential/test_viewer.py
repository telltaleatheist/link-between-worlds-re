"""The viewer program (src/apps/viewer, tests/viewer): the touch screen's pages, focus, music and the headless mode, on dumps made up in the test.

Not a differential test: nothing here runs the original. The tests are in tests/viewer/viewer_tests.cpp, built into one program with every module the
viewer uses and run with the dummy video and audio drivers: no window, no sound device. Each registered test names one function in that program; its
`FAILED file:line: what` lines become the failing checks."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
_DIRS = ['src/apps/viewer', 'src/platform/assets', 'src/platform/audio', 'src/platform/audio/mixer', 'src/platform/clock', 'src/platform/fs',
         'src/platform/gfx/combiner', 'src/platform/gfx/cpu_render', 'src/platform/gfx/lighting', 'src/platform/gfx/record', 'src/platform/gfx/renderer', 'src/platform/gfx/shader', 'src/platform/gfx/texture', 'src/platform/input', 'src/platform/settings', 'src/platform/system',
         'src/platform/text', 'src/platform/ui', 'src/game/streetpass', 'tests/viewer']
# the program's own main
_SKIP = {'src/apps/viewer/main.cpp'}
_ENGINE = ['src/game/engine/texcoord_math', 'src/game/engine/projection_math', 'src/game/engine/camera_math', 'src/game/engine/mtx_math', 'src/game/engine/viewport_math']
_EXTRA = ['tests/fs/image_builder.h', 'tests/native/quiet_faults.h', 'tests/audio/sound_tests.cpp', 'tests/assets/message_tests.cpp', 'tests/assets/model_tests.cpp',
          'src/crt/game_sine.h', 'src/crt/arm_arith.h', 'src/crt/arm_float.h', 'src/crt/arm_mul_fz.h',
          'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/game/common/game_tables.cpp', 'src/game/common/entry_actor.h', 'src/game/common/entry_actor.cpp', 'src/game/common/room_exit.h', 'src/game/common/room_exit.cpp', 'src/game/common/not_ported.h', 'src/game/common/not_ported.cpp', 'tests/objects/game_tables_env.h'] + [e + ext for e in _ENGINE for ext in ('.h', '.cpp')]


def _game():
    """The game's own code the viewer runs for the room's music (src/apps/viewer/game_side.h): the start-up library's
    sources, as CMakeLists.txt lists them for albw_startup."""
    text = (ROOT / 'CMakeLists.txt').read_text()
    start = text.index('add_library(albw_startup STATIC')
    block = text[start:text.index(')', start)]
    return [w for w in block.split()[2:] if w.endswith('.cpp')]


GAME = _game()
# what the viewer's program reads of the game's: those sources and their headers
_GAME_READ = GAME + [h for h in (s[:-4] + '.h' for s in GAME) if (ROOT / h).exists()] + ['CMakeLists.txt']


def _files():
    out = []
    for d in _DIRS:
        for p in sorted((ROOT / d).iterdir()):
            rel = p.relative_to(ROOT).as_posix()
            if p.suffix in ('.h', '.cpp') and rel not in _SKIP:
                out.append(rel)
    return out + _EXTRA


# The setup kit's 3DS reader (extern/re-setup-kit), which src/platform/fs/romfs.cpp and code_bin.cpp call.
KIT_SOURCES = ['extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/include/rekit/hash.h',
               'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
KIT_FLAGS = ['-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'include'), '-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'third_party')]
MODULE = _files() + KIT_SOURCES
# the library's sources: every .cpp of the modules (the other tests' files in the folders are not built; viewer_tests' own three are)
_SOURCES = [s for s in MODULE if s.endswith('.cpp') and not s.startswith('tests/audio/') and not s.startswith('tests/assets/') and not s.startswith('src/platform/gfx/texture/texture_')]
_SOURCES += [s for s in GAME if s not in _SOURCES]
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('viewer_tests.exe' if sys.platform == 'win32' else 'viewer_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        incs = ['-I' + str(ROOT), '-I' + str(ROOT / 'src')] + ['-I' + str(ROOT / d) for d in _DIRS if d.startswith('src/')]
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-ffp-contract=off'] + KIT_FLAGS + incs + [str(ROOT / s) for s in _SOURCES] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('viewer_tests did not build:\n' + r.stderr[-2500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    # one program for every viewer test, and it compiles the game's start-up sources (_SOURCES): each test is reached by them
    @test('viewer_' + name, sources=MODULE + _GAME_READ)
    def _run(c, name=name):
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
        env.pop('ALBW_WRITE_DIR', None)
        r = subprocess.run([str(exe()), 'vw_' + name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=300)
        done = [l for l in r.stdout.splitlines() if l.startswith('viewer_tests:')]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[3]) - 1
    return _run


for _n in ['pages', 'focus', 'refusals', 'music', 'headless', 'args', 'text', 'menu', 'sticks', 'hud', 'scene_choose', 'scene_cache', 'scene_geometry', 'scene_fallback', 'scene_loader', 'scene_viewer', 'map_model', 'map_loader', 'map_viewer', 'map_doors', 'dump_only', 'room_music', 'game_files', 'stage_files', 'map_marks']:
    _t(_n)
