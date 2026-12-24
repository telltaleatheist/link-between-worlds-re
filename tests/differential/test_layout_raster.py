"""The layout renderer (src/platform/ui/layout_raster, tests/ui/layout_raster_tests.cpp): hand-worked pixels.

Not a differential test: nothing here runs the original or reads a game file. Each registered test names one function in the C++ program."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
# The setup kit's 3DS reader (extern/re-setup-kit), which src/platform/fs/romfs.cpp and code_bin.cpp call.
KIT_SOURCES = ['extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/include/rekit/hash.h',
               'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
KIT_FLAGS = ['-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'include'), '-I' + str(native.ROOT / 'extern' / 're-setup-kit' / 'third_party')]
MODULE = ['src/platform/assets/message_text.h', 'src/platform/ui/layout_raster.h', 'src/platform/ui/layout_raster.cpp', 'src/platform/assets/layout.h', 'src/platform/assets/layout.cpp',
          'src/platform/assets/layout_anim.h', 'src/platform/assets/layout_anim.cpp',
          'src/platform/assets/font.h', 'src/platform/assets/font.cpp', 'src/platform/assets/font_layout.h', 'src/platform/assets/font_layout.cpp',
          'src/platform/assets/lim.h', 'src/platform/assets/lim.cpp', 'src/platform/assets/texture_info.h', 'src/platform/assets/texture_info.cpp',
          'src/crt/game_sine.h', 'src/platform/gfx/texture/texture.h', 'src/platform/gfx/texture/texture.cpp', 'src/platform/gfx/combiner/combiner.h',
          'src/platform/gfx/combiner/combiner.cpp', 'src/platform/gfx/shader/shader.h', 'src/platform/gfx/shader/shader_binary.cpp', 'src/platform/gfx/shader/shader_disasm.cpp',
          'src/platform/gfx/shader/shader_float24.cpp', 'src/platform/gfx/shader/shader_run.cpp',
          'src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', *KIT_SOURCES, 'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp', 'src/platform/fs/sarc.h',
          'src/platform/fs/sarc.cpp', 'tests/ui/layout_raster_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('layout_raster_tests.exe' if sys.platform == 'win32' else 'layout_raster_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', *KIT_FLAGS, '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('layout_raster_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('lraster_' + name[4:], sources=MODULE)
    def _run(c, name=name):
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', ALBW_NO_USER_FOLDERS='1')
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120, env=env)
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['solid', 'blend_default', 'gradient', 'texture_nearest', 'wrap', 'bilinear', 'visible', 'alpha_only', 'alpha_test', 'two_textures',
           'window_around_one_frame', 'window_eight_frames', 'window_shader_fit', 'window_shader_pieces', 'window_four_frames', 'window_horizontal', 'window_colors', 'rotation', 'alpha_inheritance', 'hidden', 'parts',
           'text', 'text_place', 'projection', 'distance', 'message_colors', 'text_sources', 'message_for', 'output', 'skips', 'read_materials', 'read_panes', 'bflim', 'anim_material_color', 'anim_texture_transform', 'anim_texture_pattern', 'anim_alpha_ref',
           'anim_vertex_color']:
    _t('lrs_' + _n)
