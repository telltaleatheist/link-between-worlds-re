"""The record of a draw (src/platform/gfx/record; docs/draw-record.md): what the game's drawing tells our renderer in plain settings.

Not a differential test: nothing here runs the original. `record_*` are the recorder's own (tests/gfx/record_tests.cpp). `record_told_*` run the
game's builders of GPU lists on made-up settings, read the words they write into registers and compare every one of those with what the same
functions told (tests/gfx/told_tests.cpp, words_check.h); that the words are the original's is render_pica_commands' and the like."""
import subprocess
import sys

import native
from check import test

sys.path.insert(0, str(native.ROOT / 'tests' / 'objects'))
import build_cache  # noqa: E402
import startup_run  # noqa: E402

ROOT = native.ROOT
RECORD = ['src/platform/gfx/record/draw_record.h', 'src/platform/gfx/record/draw_record.cpp', 'tests/native/quiet_faults.h']
RECORDER = RECORD + ['tests/gfx/record_tests.cpp']
BUILDERS = ['src/game/graphics/state_commands.cpp', 'src/game/graphics/viewport.cpp', 'src/game/graphics/display.cpp', 'src/game/engine/viewport_math.cpp',
            'src/game/sdk/gr_render_parts.cpp', 'src/game/sdk/gr_shader.cpp', 'src/game/sdk/gr_shader_full.cpp', 'src/game/sdk/gr_texture.cpp',
            'src/game/sdk/gr_vertex.cpp', 'src/game/graphics/mesh_lights.cpp', 'src/game/graphics/mesh_uniforms.cpp']
# display.cpp calls into the rest of the start-up, so the program is that library's sources with the recorder and the tests
TOLD = startup_run.GAME + RECORD + BUILDERS + ['tests/gfx/told_tests.cpp', 'tests/gfx/words_check.h']


def _exe(name, sources):
    flags = [native.std_flag(), '-O2', '-Wall', '-fno-fast-math', '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src')]
    out = name + ('.exe' if sys.platform == 'win32' else '')
    return build_cache.cached_build(native.build_dir(), out, native.compiler(), [(str(ROOT / s), flags) for s in sources], [native.std_flag()])[0]


def _recorder():
    return _exe('record_tests', [s for s in RECORDER if s.endswith('.cpp')])


def _told():
    return _exe('told_tests', [s for s in dict.fromkeys(TOLD) if s.endswith('.cpp')])


def _t(name, function, exe, sources):
    @test(name, sources=sources)
    def _run(c):
        r = subprocess.run([str(exe()), function], capture_output=True, text=True, timeout=300)
        done = [l for l in r.stdout.splitlines() if l.endswith(' failed') and ' checks, ' in l]
        c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
        for l in r.stdout.splitlines():
            if l.startswith('FAILED'):
                c.check(False, l)
        if done:
            n, failed = int(done[0].split()[0]), int(done[0].split()[2])
            c.check(n > 0 and not failed, '%d of %d checks failed' % (failed, n))
            c.total += n - 1     # the check above counted once; add the program's own checks
    return _run


for _n in ['settings', 'outside', 'stay', 'lists', 'order', 'sources', 'threads', 'changes', 'freed']:
    _t('record_' + _n, _n, _recorder, RECORDER)
for _n in ['state', 'fixed', 'combiner', 'textures', 'vertices', 'shaders', 'screens', 'tables', 'lights', 'fog', 'unknown', 'caught']:
    _t('record_told_' + _n, _n, _told, TOLD)
