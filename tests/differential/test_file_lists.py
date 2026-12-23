"""The command lists in the model files as they are told to our renderer (src/platform/gfx/record/file_lists.h; docs/draw-record.md, "The lists in the
model files"): each is compared with its own words, on files made from nothing and on every model file of the player's dump (ALBW_DUMP).

Not a differential test: nothing here runs the original. That the game's own loader has them told, at the places it puts a file's parts, is
startup_lists_told's (test_lists_told.py)."""
import os
import re
import subprocess
import sys

import native
from check import test

sys.path.insert(0, str(native.ROOT / 'tests' / 'objects'))
import build_cache  # noqa: E402

ROOT = native.ROOT
# The setup kit's 3DS reader (extern/re-setup-kit), which src/platform/fs/romfs.cpp calls.
KIT = ROOT / 'extern' / 're-setup-kit'
KIT_SOURCES = ['extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/include/rekit/hash.h',
               'extern/re-setup-kit/src/hash.cpp']
READER = ['src/platform/assets/bch_settings.h', 'src/platform/assets/bch_lists.h', 'src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_view.h',
          'src/platform/assets/bch_view.cpp', 'src/platform/assets/bch_model.h', 'src/platform/assets/bch.h', 'src/platform/assets/texture_info.h',
          'src/platform/gfx/combiner/combiner.h', 'src/platform/gfx/combiner/combiner.cpp', 'src/platform/ctr/le_bytes.h',
          'src/platform/gfx/record/file_lists.h', 'src/platform/gfx/record/file_lists.cpp', 'src/platform/gfx/record/draw_record.h',
          'src/platform/gfx/record/draw_record.cpp']
MODULE = READER + ['src/platform/fs/romfs.h', 'src/platform/fs/romfs.cpp', 'src/platform/fs/yaz0.h', 'src/platform/fs/yaz0.cpp', 'src/platform/fs/sarc.h',
                   'src/platform/fs/sarc.cpp', *KIT_SOURCES, 'src/game/engine/viewport_math.h', 'src/game/engine/viewport_math.cpp',
                   'tests/gfx/file_lists_tests.cpp', 'tests/gfx/file_words.h', 'tests/gfx/words_check.h', 'tests/native/quiet_faults.h']


def _exe():
    flags = [native.std_flag(), '-O2', '-Wall', '-fno-fast-math', '-ffp-model=strict', '-I' + str(ROOT), '-I' + str(ROOT / 'src'), '-I' + str(KIT / 'include'),
             '-I' + str(KIT / 'third_party')]
    out = 'file_lists_tests' + ('.exe' if sys.platform == 'win32' else '')
    return build_cache.cached_build(native.build_dir(), out, native.compiler(), [(str(ROOT / s), flags) for s in MODULE if s.endswith('.cpp')], [native.std_flag()])[0]


def _run(c, name):
    r = subprocess.run([str(_exe()), name], capture_output=True, text=True, timeout=1200, env=dict(os.environ))
    lines = r.stdout.splitlines()
    done = [re.fullmatch(r'(\d+) checks, (\d+) failed', l) for l in lines[-1:]]
    c.check(bool(done and done[0]), 'the program did not finish (exit %s): %s' % (r.returncode, r.stderr[-200:]))
    for l in lines:
        if l.startswith('FAILED'):
            c.check(False, l)
    if done and done[0]:
        n, failed = int(done[0][1]), int(done[0][2])
        c.check(n > 0 and not failed, '%d of %d checks failed' % (failed, n))
        c.total += n - 1     # the check above counted once; add the program's own checks
    return lines


def _t(name):
    @test('file_lists_' + name, sources=MODULE)
    def _test(c):
        _run(c, name)


for _n in ['made', 'moved', 'refused']:
    _t(_n)


@test('file_lists_dump', sources=MODULE)
def dump(c):
    if not os.environ.get('ALBW_DUMP'):
        c.check(False, 'ALBW_DUMP names no dump')
        return
    lines = _run(c, 'dump')
    for l in lines:
        print('  ' + l)
    # every list is told but those the game writes itself once it has found their textures
    not_told = [l for l in lines if l.startswith('not told')]
    c.check(len(not_told) == 1 and not_told[0].startswith('not told, textures: textures: written by the game'), 'lists not told: %r' % not_told)
