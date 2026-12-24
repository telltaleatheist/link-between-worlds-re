"""Our renderer's base (src/platform/gfx/renderer, tests/gfx/renderer_tests.cpp; docs/renderer.md). Not a differential test: nothing here runs
the original. The gpu_ tests draw on this computer's graphics card and are registered only with ALBW_GPU_TESTS=1, so that a run without it
never uses the card."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/gfx/renderer/' + s for s in ('renderer.h', 'renderer.cpp', 'built_shaders.h', 'built_shaders.cpp', 'screen_buffers.h', 'screen_buffers.cpp',
                                                     'video_config.h', 'video_config.cpp')] + [
    'src/platform/gfx/texture/texture.h', 'src/platform/gfx/combiner/combiner.h', 'src/platform/gfx/record/draw_record.h',
    'src/platform/gfx/cpu_render/raster.h', 'src/platform/gfx/cpu_render/raster.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
    'tests/gfx/renderer_tests.cpp', 'tests/native/quiet_faults.h']
# Our shaders' arithmetic run as C++ (tests/gfx/layout_shader_tests.cpp): the shaders' own source files are among its headers.
SHADERS = ['src/platform/gfx/renderer/shaders/' + s for s in ('layout_vertex.hlsli', 'shape_vertex.hlsli', 'combiner.hlsli', 'record.hlsl', 'plain.hlsl')]
SHADER_MODULE = SHADERS[:3] + ['src/platform/gfx/shader/' + s for s in ('shader.h', 'shader_float24.cpp', 'shader_binary.cpp', 'shader_run.cpp', 'shader_disasm.cpp')] + [
    'src/platform/gfx/combiner/combiner.h', 'src/platform/gfx/combiner/combiner.cpp', 'src/platform/gfx/record/draw_record.h',
    'src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', 'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp', 'src/platform/fs/sarc.h', 'src/platform/fs/sarc.cpp',
    'extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/include/rekit/hash.h', 'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp',
    'tests/gfx/hlsl_for_cpp.h', 'tests/gfx/layout_shader_tests.cpp', 'tests/native/quiet_faults.h']
KIT_FLAGS = ['-I' + str(ROOT / 'extern/re-setup-kit/include'), '-I' + str(ROOT / 'extern/re-setup-kit/third_party')]
_exe = {}


def _sdl():
    return subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()


PROGRAMS = {'renderer_tests': (MODULE, _sdl), 'layout_shader_tests': (SHADER_MODULE, lambda: KIT_FLAGS)}


def exe(name):
    if name not in _exe:
        module, flags = PROGRAMS[name]
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / (name + ('.exe' if sys.platform == 'win32' else ''))
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-ffp-contract=off', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in module if s.endswith('.cpp')] + flags() + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(name + ' did not build:\n' + r.stderr[-1500:])
        _exe[name] = path
    return _exe[name]


def _count(c, r):
    done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in r.stdout.splitlines():
        if l.startswith('FAILED'):
            c.check(False, l)
    if done:
        c.total += int(done[0].split()[0]) - 1


def _t(name):
    @test('renderer_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe('renderer_tests')), name], capture_output=True, text=True, timeout=120,
                           # Apple's own checks of what Metal is asked: a mistake ends the program
                           env=dict(os.environ, ALBW_WRITE_DIR=str(native.build_dir()), MTL_DEBUG_LAYER='1'))
        _count(c, r)
    return _run


for _n in ['config', 'png', 'no_graphics'] + (['gpu_scene', 'gpu_clear', 'gpu_copy', 'gpu_shown', 'gpu_window', 'gpu_buffers', 'gpu_forget', 'gpu_broken_shader']
                                              if os.environ.get('ALBW_GPU_TESTS') == '1' else []):
    _t(_n)


@test('renderer_layout_shader', sources=SHADER_MODULE)
def layout_shader(c):
    """Our vertex shader for layouts and texts gives what the game's does, for made-up numbers of every kind it takes."""
    _count(c, subprocess.run([str(exe('layout_shader_tests')), 'layout_shader'], capture_output=True, text=True, timeout=300))


@test('renderer_shape_shader', sources=SHADER_MODULE)
def shape_shader(c):
    """Our vertex shader for plain shapes gives what the game's does, for made-up numbers."""
    _count(c, subprocess.run([str(exe('layout_shader_tests')), 'shape_shader'], capture_output=True, text=True, timeout=300))


@test('renderer_combiner_shader', sources=SHADER_MODULE)
def combiner_shader(c):
    """Our pixel shader's combiner gives what the reference does, whole number for whole number."""
    _count(c, subprocess.run([str(exe('layout_shader_tests')), 'combiner_shader'], capture_output=True, text=True, timeout=300))


@test('renderer_shaders_built', sources=['tools/build_shaders.py', 'src/platform/gfx/renderer/built_shaders.cpp', *SHADERS])
def shaders_built(c):
    """The built shaders were made from the sources as they are."""
    r = subprocess.run([sys.executable, str(ROOT / 'tools/build_shaders.py'), '--check'], capture_output=True, text=True)
    c.check(r.returncode == 0, r.stdout + r.stderr[-300:])
