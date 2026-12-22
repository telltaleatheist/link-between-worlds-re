"""The game's camera in the CPU renderer (src/platform/gfx/cpu_render/game_camera, tests/gfx/game_camera_tests.cpp): hand-worked values, not a differential test
(the builders under it are, in test_projection_math.py)."""
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/gfx/cpu_render/game_camera.h', 'src/platform/gfx/cpu_render/game_camera.cpp', 'src/game/engine/projection_math.h',
          'src/game/engine/projection_math.cpp', 'src/game/engine/camera_math.h', 'src/game/engine/camera_math.cpp', 'src/game/engine/vec_math.h', 'src/game/engine/vec_math.cpp', 'src/crt/arm_mul_fz.h', 'src/game/engine/mtx_math.h',
          'src/game/engine/mtx_math.cpp', 'src/game/engine/viewport_math.h', 'src/game/engine/viewport_math.cpp', 'src/crt/arm_arith.h', 'tests/gfx/game_camera_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('game_camera_tests.exe' if sys.platform == 'win32' else 'game_camera_tests')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-ffp-contract=off', '-Wall', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'src/platform/gfx/combiner')] + \
              [str(ROOT / s) for s in ('src/platform/gfx/cpu_render/game_camera.cpp', 'src/game/engine/projection_math.cpp', 'src/game/engine/camera_math.cpp', 'src/game/engine/vec_math.cpp', 'src/game/engine/mtx_math.cpp', 'src/game/engine/viewport_math.cpp', 'tests/gfx/game_camera_tests.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('game_camera_tests did not build:\n' + r.stderr[-2500:])
        _exe.append(path)
    return _exe[0]


def _t(name):
    @test('gcamera_' + name, sources=MODULE)
    def _run(c, name=name):
        r = subprocess.run([str(exe()), name], capture_output=True, text=True, timeout=60)
        done = [l for l in r.stdout.splitlines() if ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stdout[-300:] + r.stderr[-300:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            c.total += int(done[0].split()[0]) - 1


for _n in ('camera', 'rotate', 'viewport'):
    _t(_n)
