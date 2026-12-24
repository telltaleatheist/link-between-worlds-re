"""The CPU renderer's stages (src/platform/gfx/cpu_render/cpu_render, tests/gfx/cpu_render_tests.cpp): hand-worked values.

Not a differential test: nothing here runs the original. The end-to-end tests read the vertex shader from the player's dump (ALBW_DUMP) and fail
without it. Each registered test names one function in the C++ program."""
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
MODULE = ['src/platform/gfx/cpu_render/raster.h', 'src/platform/gfx/cpu_render/raster.cpp', 'src/platform/gfx/cpu_render/cpu_render.h',
          'src/platform/gfx/cpu_render/cpu_render.cpp', 'src/platform/assets/bch.h', 'src/platform/assets/bch.cpp', 'src/platform/assets/bch_view.h',
          'src/platform/assets/bch_view.cpp', 'src/platform/assets/bch_settings.h', 'src/platform/assets/bch_lists.h', 'src/platform/assets/bch_lists.cpp', 
          'src/platform/assets/bch_model.h', 'src/platform/assets/bch_model.cpp', 'src/platform/assets/bch_material.h',
          'src/platform/assets/bch_anim.h', 'src/platform/assets/texture_info.h', 'src/platform/assets/texture_info.cpp', 'src/platform/gfx/combiner/combiner.h', 'src/platform/gfx/combiner/combiner.cpp',
          'src/platform/gfx/lighting/lighting.h', 'src/platform/gfx/lighting/lighting.cpp', 'src/platform/gfx/shader/shader.h',
          'src/platform/gfx/shader/shader_binary.cpp', 'src/platform/gfx/shader/shader_float24.cpp', 'src/platform/gfx/shader/shader_run.cpp',
          'src/platform/gfx/shader/shader_disasm.cpp', 'src/platform/gfx/texture/texture.h', 'src/platform/gfx/texture/texture.cpp', 'src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', *KIT_SOURCES,
          'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp', 'src/platform/fs/sarc.h', 'src/platform/fs/sarc.cpp', 'src/game/engine/texcoord_math.h', 'src/game/engine/texcoord_math.cpp', 'src/crt/game_sine.h', 'tests/gfx/cpu_render_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('cpu_render_tests.exe' if sys.platform == 'win32' else 'cpu_render_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', *KIT_FLAGS, '-I' + str(ROOT),
               '-I' + str(ROOT / 'src/platform/gfx/combiner')] + [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('cpu_render_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('crender_' + name[3:], sources=MODULE)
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


for _n in ['sample_nearest', 'sample_linear', 'merge_alpha_depth', 'merge_stencil', 'merge_blend', 'camera', 'vertex_outputs', 'uniforms', 'fragment',
           'end_to_end', 'end_to_end_bones']:
    _t('cr_' + _n)
