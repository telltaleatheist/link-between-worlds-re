"""The game's message windows, and its rows of hearts, drawn from what its code told (docs/renderer.md, "The game's drawing"). Each is drawn three ways, by code that shares
nothing but the player's files: our renderer on the graphics card; a CPU reference that runs the game's own shader (tests/gfx/frame_reference.h);
and the layout renderer, which knows nothing of the game's drawing (docs/layout-raster.md). Not a differential test: nothing here runs the
original, whose commands the draw record's own tests compare (docs/draw-record.md).

Only the tests with gpu in their names use the graphics card, and they are registered only with ALBW_GPU_TESTS=1. ALBW_PICTURES names a folder to keep the
pictures in: they have the player's own game in them."""
import os
import re
import subprocess
import sys

import arm_original
import build_cache
import native
import startup_run
import test_frame_draw as fd
import test_message_window as mw
import test_play_screen_draw as ps
from check import test
from test_game_ui_setup import NORMAL

ROOT = native.ROOT
GFX = 'src/platform/gfx/'
PICTURE = ['tests/objects/picture_ops.cpp', 'tests/gfx/frame_reference.cpp'] + \
    [GFX + s for s in ('renderer/renderer.cpp', 'renderer/built_shaders.cpp', 'renderer/screen_buffers.cpp', 'renderer/frame_drawer.cpp',
                       'renderer/video_config.cpp', 'cpu_render/raster.cpp', 'texture/texture.cpp', 'shader/shader_float24.cpp',
                       'shader/shader_binary.cpp', 'shader/shader_run.cpp', 'shader/shader_disasm.cpp')] + \
    ['src/platform/input/toml_lite.cpp', 'src/platform/ui/layout_raster.cpp', 'src/platform/assets/layout.cpp', 'src/platform/assets/layout_anim.cpp',
     'src/platform/assets/font.cpp', 'src/platform/assets/font_layout.cpp', 'src/platform/assets/lim.cpp', 'src/platform/assets/texture_info.cpp',
     'src/platform/fs/game_files.cpp', 'src/platform/fs/yaz0.cpp', 'src/platform/fs/sarc.cpp']
HEADERS = ['tests/gfx/frame_reference.h', GFX + 'renderer/renderer.h', GFX + 'renderer/built_shaders.h', GFX + 'renderer/screen_buffers.h',
           GFX + 'renderer/frame_drawer.h', GFX + 'renderer/video_config.h', GFX + 'cpu_render/raster.h', GFX + 'combiner/combiner.h',
           GFX + 'texture/texture.h', GFX + 'shader/shader.h', 'src/platform/input/toml_lite.h', 'src/platform/ui/layout_raster.h',
           'src/platform/assets/layout.h', 'src/platform/assets/layout_anim.h', 'src/platform/assets/font.h', 'src/platform/assets/font_layout.h',
           'src/platform/assets/lim.h', 'src/platform/assets/texture_info.h', 'src/platform/assets/message_text.h', 'src/platform/fs/game_files.h',
           'src/platform/fs/yaz0.h', 'src/platform/fs/sarc.h', 'src/crt/game_sine.h']
SOURCES = startup_run.SOURCES + PICTURE + HEADERS + ['tests/differential/test_first_picture.py', 'tests/differential/test_frame_draw.py',
                                                     'tests/differential/test_message_window.py', 'tests/differential/test_game_ui_setup.py',
                                                     'tests/differential/test_layout_anim.py'] + \
    [s for s in ps.ME if s not in startup_run.SOURCES]
UI = [{'rtask 200000': 'rtask 800000', 'rgui': 'rgui 0 1'}.get(o, o) for o in mw.UI]   # the interface's drawer set up
WORDS = 'Our first picture:\n1, 2 and 3.'
# The system's window, and two of a dialogue's (one with the speaker's name): what makes each, and how many letters it shows.
WINDOWS = {'system': (['rzwin'], 24), 'normal': (['rarc 8 1', 'rzwin 0'], 48), 'k1': (['rarc 8 1', 'rzwin 1'], 48)}
# How far two pictures of 96,000 pixels may be apart, in steps of 255: they work in different precision (docs/renderer.md, "How close").
MOST, OVER2 = 8, 480


def build():
    """The start-up's test program with our renderer and the two CPU drawings in it, beside startup_cli in the build folder."""
    sdl = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
    includes = [f for f in sdl if f.startswith(('-I', '-D'))]
    base = [native.std_flag(), '-O2', '-Wall', '-fno-fast-math', '-ffp-contract=off', '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'tests' / 'objects'),
            '-I' + str(ROOT / 'extern/re-setup-kit/include'), '-I' + str(ROOT / 'extern/re-setup-kit/third_party')] + includes
    game = base + ['-ffp-model=strict']
    units = [(str(ROOT / s), game) for s in startup_run.CLI_SOURCES] + [(str(ROOT / s), base) for s in startup_run.ROM_SOURCES + PICTURE]
    name = 'picture_tests.exe' if sys.platform == 'win32' else 'picture_tests'
    path, _ = build_cache.cached_build(native.build_dir(), name, native.compiler(), units, [native.std_flag()] + [f for f in sdl if f not in includes])
    return path


def said(gpu, cases):
    """What picture_ops.cpp says of each case's drawings: its name, its ops, and how many of the last ones draw."""
    startup_run.LITS[0] = startup_run.literals_line(arm_original.code_bin_path().read_bytes())
    exe = build()
    env = {'SDL_AUDIO_DRIVER': 'dummy', 'ALBW_GPU_TESTS': '1' if gpu else '0'}
    if not gpu:
        env['SDL_VIDEO_DRIVER'] = 'dummy'
    kept = {k: os.environ.get(k) for k in ('SDL_AUDIO_DRIVER', 'ALBW_GPU_TESTS', 'SDL_VIDEO_DRIVER')}
    try:
        os.environ.update(env)
        if gpu:
            os.environ.pop('SDL_VIDEO_DRIVER', None)   # SDL's dummy one has no graphics card
        for name, ops, draws in cases:
            r = startup_run.ours(exe, startup_run.header(NORMAL), ops, name)
            lines = r.stdout.splitlines()
            yield lines[-draws:] if r.returncode == 0 and len(lines) == len(ops) else [''] * draws, r.stderr[-300:]
    finally:
        for k, v in kept.items():
            if v is None:
                os.environ.pop(k, None)
            else:
                os.environ[k] = v


def window(name, before=()):
    """The ops that draw one of WINDOWS."""
    return ['main'] + UI + WINDOWS[name][0] + [*before, 'rgx 1', 'mpause 0', 'fdblock 0', 'fdlayer 6', 'fdfresh', 'fdclean', fd.view(fd.TOP), 'rzplace 0',
                                               'fdpicture %s %s' % (name, ' '.join('%x' % ord(ch) for ch in WORDS))]


def windows(gpu):
    for (name, (_, letters)), (lines, err) in zip(WINDOWS.items(), said(gpu, [(name, window(name), 1) for name in WINDOWS])):
        yield name, letters, lines[0], err


# The play screen's hearts: Link's life and what it can be, in quarters.
HEARTS = {'hearts10': (0x16, 0x28), 'hearts11': (0x2A, 0x2C), 'hearts20': (0x36, 0x50)}


def hearts(gpu):
    frame = ['rgx 1', 'mpause 0', 'fdblock 0', 'fdlayer 6', 'fdfresh', 'fdclean', fd.view(fd.TOP)]
    for (name, life), (lines, err) in zip(HEARTS.items(), said(gpu, [(n, ['main'] + ps.shown(*l) + frame + ['fdscreen ' + n], 1) for n, l in HEARTS.items()])):
        yield name, life[1] // 4, lines[0], err


def heartsDrawn(c, name, places, line, err):
    m = re.search(r'draws (\d+) pixels (\d+);', line)
    c.check(m and int(m[2]) >= 100 * places and 'the reference has no' not in line, '%s: the reference: %s %s' % (name, line[:300], err))
    m = re.search(r"the layout's panes (\d+) letters \d+ skipped 0;", line)
    c.check(m and int(m[1]) >= places, "%s: the layout's own drawing: %s" % (name, line[:300]))


def nearly(c, line, what, name):
    """The hearts are small and all edge, so more of their pixels are a little apart (up to 8), and one where the alpha test cuts a heart in two can be
    on its other side. A heart that is missing or in another place is a hundred pixels far apart."""
    m = re.search(re.escape(what) + r' apart (\d+)/(\d+)/(\d+)/(\d+)', line)
    c.check(m and int(m[3]) <= 700 and int(m[4]) <= 8, '%s: %s: %s' % (name, what, m[0] if m else 'no comparison: ' + line[:300]))


# Covers over a window: which of the set's faders, how far its fade is (a cover is opaque from halfway on), its color, and how strong that makes it.
# The first's color is black, which it has of its own.
FADES = {'quarter': (0xE, 0.25, (0, 0, 0), 0.5), 'almost': (0xE, 0.4375, (0, 0, 0), 0.875), 'color': (6, 0.3, (0.9, 0.5, 0.25), 0.6), 'all': (6, 0.5, (0.2, 0.4, 0.6), 1.0)}

# Pictures the GPU took of the window's screen, shown again over black: one a screen or two, for which eye and how strong.
CAPTURES = {'captured': (0, 0, 1.0), 'captured-weak': (0, 1, 0.5), 'captured-two': (1, 1, 1.0)}


def fades(gpu):
    ops = window('system', ['fset', 'primheap 80000', 'primsing 1', 'primprep 1 b', 'ranim froom 180000'])   # with room for four pictures taken
    ops += ['fdfade %x c %s' % (FADES['color'][0], ' '.join('%x' % fd.bits(v) for v in (*FADES[n][2], 1.0))) if last else
            'fdfaded %s %x %s' % (n, FADES[n][0], ' '.join('%x' % fd.bits(v) for v in (FADES[n][1], *FADES[n][2], FADES[n][3])))
            for n in FADES for last in (1, 0)] + ['fdshapes shapes']
    ops += ['fdcaptured %s %x %x %x' % (n, mode, eye, fd.bits(alpha)) for n, (mode, eye, alpha) in CAPTURES.items()]
    (lines, err), = said(gpu, [('fades', ops, 2 * len(FADES) + 1 + len(CAPTURES))])
    for n, line in zip([*FADES, 'shapes', *CAPTURES], lines[1:2 * len(FADES):2] + lines[2 * len(FADES):]):
        yield n, line, err


def close(c, line, what, name):
    m = re.search(re.escape(what) + r' apart (\d+)/(\d+)/(\d+)/(\d+)', line)
    c.check(m and int(m[1]) <= MOST and int(m[3]) <= OVER2, '%s: %s: %s' % (name, what, m[0] if m else 'no comparison: ' + line[:300]))


def varied(c, line, name):
    others = [(int(p), int(far)) for p, far in re.findall(r'varied left out 0 pixels (\d+) apart \d+/\d+/\d+/(\d+)', line)]
    c.check(len(others) == 20, '%s: %d of 20 varied pictures' % (name, len(others)))
    c.check(all(p > 1000 for p, _ in others), '%s: a varied picture with next to nothing drawn: %s' % (name, others))
    c.check(all(far <= 700 for _, far in others) and sum(far > 100 for _, far in others) <= 2, '%s: varied pictures apart: %s' % (name, others))


def drawn(c, name, letters, line, err):
    m = re.search(r'draws (\d+) pixels (\d+);', line)
    c.check(m and int(m[1]) >= 10 and int(m[2]) >= 60000, '%s: the reference drew too little, or nothing: %s %s' % (name, line[:200], err))
    c.check('the reference has no' not in line, '%s: %s' % (name, line[:300]))
    c.check(' letters %d skipped 0;' % letters in line, "%s: the layout's own drawing: %s" % (name, line[:300]))


@test('picture_windows', sources=SOURCES)
def picture_windows(c):
    """What the game's code told, drawn by its own shader, is the window its layout file says."""
    for name, letters, line, err in windows(False):
        drawn(c, name, letters, line, err)
        close(c, line, 'the reference and the layout', name)


@test('picture_hearts', sources=SOURCES)
def picture_hearts(c):
    """The rows of hearts as the game's code told them, most drawn by the first of each kind, are the ones the layout's file says, each drawn alone."""
    for name, places, line, err in hearts(False):
        heartsDrawn(c, name, places, line, err)
        nearly(c, line, 'the reference and the layout', name)


@test('picture_fades', sources=SOURCES)
def picture_fades(c):
    """A window under the cover of a fade, some of the way, almost and all of it, drawn by the game's own shader, is the window with the cover's
    color over each of its pixels; and one whose picture was taken, laid over black, is that window again, as strong as it was laid. Shapes with a
    picture and with two colors are drawn too."""
    for name, line, err in fades(False):
        m = re.search(r'draws (\d+) pixels (\d+)', line)
        c.check(m and int(m[2]) >= (80000 if name == 'shapes' else 96000) and 'the reference has no' not in line, '%s: the reference: %s %s' % (name, line[:300], err))
        if name == 'shapes':   # there is nothing to compare these with but our renderer's
            continue
        m = re.search(r'the cover and the one before apart (\d+)/(\d+)/', line)
        c.check(m and int(m[1]) <= 1, '%s: %s' % (name, m[0] if m else 'no comparison: ' + line[:300]))


if os.environ.get('ALBW_GPU_TESTS') == '1':
    @test('picture_gpu_fades', sources=SOURCES)
    def picture_gpu_fades(c):
        """Our renderer's picture of each of those is the reference's."""
        for name, line, err in fades(True):
            m = re.search(r'; ours draws (\d+) left out 0;', line)
            c.check(m and int(m[1]) >= 10, '%s: ours: %s %s' % (name, line[:400], err))
            if name == 'shapes':   # the ball's edge, where a sixteenth of a pixel tells
                m = re.search(r'ours and the reference apart \d+/\d+/(\d+)/(\d+)', line)
                c.check(m and int(m[1]) <= OVER2 and int(m[2]) <= 12, '%s: %s' % (name, m[0] if m else 'no comparison: ' + line[:300]))
            else:
                close(c, line, 'ours and the reference', name)
            varied(c, line, name)

    @test('picture_gpu_hearts', sources=SOURCES)
    def picture_gpu_hearts(c):
        """Our renderer's picture of the hearts is the reference's."""
        for name, places, line, err in hearts(True):
            heartsDrawn(c, name, places, line, err)
            m = re.search(r'; ours draws (\d+) left out 0;', line)
            c.check(m and int(m[1]) >= 1, '%s: ours: %s %s' % (name, line[:400], err))
            nearly(c, line, 'ours and the reference', name)

    @test('picture_gpu_windows', sources=SOURCES)
    def picture_gpu_windows(c):
        """Our renderer's picture is the reference's; and with every rule of every draw changed at random, 20 times, it still is but for the pixels
        whose place, depth or alpha rounds to the other side of a rule."""
        for name, letters, line, err in windows(True):
            drawn(c, name, letters, line, err)
            m = re.search(r'; ours draws (\d+) left out 0;', line)
            c.check(m and int(m[1]) >= 10, '%s: ours: %s %s' % (name, line[:400], err))
            close(c, line, 'ours and the reference', name)
            varied(c, line, name)
