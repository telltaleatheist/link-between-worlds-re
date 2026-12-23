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
    'src/platform/gfx/cpu_render/raster.h', 'src/platform/gfx/cpu_render/raster.cpp', 'src/platform/input/toml_lite.h', 'src/platform/input/toml_lite.cpp',
    'tests/gfx/renderer_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('renderer_tests.exe' if sys.platform == 'win32' else 'renderer_tests')
        flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-ffp-contract=off', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + flags + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('renderer_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('renderer_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120,
                           # Apple's own checks of what Metal is asked: a mistake ends the program
                           env=dict(os.environ, ALBW_WRITE_DIR=str(native.build_dir()), MTL_DEBUG_LAYER='1'))
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['config', 'png', 'no_graphics'] + (['gpu_scene', 'gpu_clear', 'gpu_copy', 'gpu_shown', 'gpu_window', 'gpu_buffers', 'gpu_broken_shader']
                                              if os.environ.get('ALBW_GPU_TESTS') == '1' else []):
    _t(_n)


@test('renderer_shaders_built', sources=['tools/build_shaders.py', 'src/platform/gfx/renderer/built_shaders.cpp', 'src/platform/gfx/renderer/shaders/plain.hlsl'])
def shaders_built(c):
    """The built shaders were made from the sources as they are."""
    r = subprocess.run([sys.executable, str(ROOT / 'tools/build_shaders.py'), '--check'], capture_output=True, text=True)
    c.check(r.returncode == 0, r.stdout + r.stderr[-300:])
