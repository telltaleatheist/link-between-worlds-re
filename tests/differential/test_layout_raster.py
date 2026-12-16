"""The layout renderer (src/platform/ui/layout_raster, tests/ui/layout_raster_tests.cpp): hand-worked pixels.

Not a differential test: nothing here runs the original or reads a game file. Each registered test names one function in the C++ program."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/ui/layout_raster.h', 'src/platform/ui/layout_raster.cpp', 'src/platform/assets/layout.h', 'src/platform/assets/layout.cpp',
          'src/platform/assets/layout_anim.h', 'src/platform/assets/layout_anim.cpp',
          'src/platform/assets/font.h', 'src/platform/assets/font.cpp', 'src/platform/assets/font_layout.h', 'src/platform/assets/font_layout.cpp',
          'src/platform/assets/lim.h', 'src/platform/assets/lim.cpp', 'src/platform/assets/texture_info.h', 'src/platform/assets/texture_info.cpp',
          'src/platform/gfx/texture/texture.h', 'src/platform/gfx/texture/texture.cpp', 'src/platform/gfx/combiner/combiner.h',
          'src/platform/gfx/combiner/combiner.cpp', 'tests/ui/layout_raster_tests.cpp']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('layout_raster_tests.exe' if sys.platform == 'win32' else 'layout_raster_tests')
        cmd = [native.compiler(), '-std=c++17', '-O1', '-Wall', '-D_CRT_SECURE_NO_WARNINGS', '-I' + str(ROOT)] + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('layout_raster_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('lraster_' + name[4:], sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=120)
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1
    return _run


for _n in ['solid', 'blend_default', 'gradient', 'texture_nearest', 'wrap', 'bilinear', 'visible', 'alpha_only', 'alpha_test', 'two_textures',
           'window_around_one_frame', 'window_four_frames', 'window_horizontal', 'window_colors', 'rotation', 'alpha_inheritance', 'hidden', 'parts',
           'text', 'text_sources', 'output', 'skips', 'read_materials', 'read_panes', 'bflim', 'anim_material_color', 'anim_texture_transform', 'anim_texture_pattern', 'anim_alpha_ref',
           'anim_vertex_color']:
    _t('lrs_' + _n)
