"""What layouts and texts tell our renderer (docs/draw-record.md), against expectations written by hand: how each draw is mixed, its textures and
its two colors, and what each piece came from and where its corners are. The other layout tests compare the settings with the GPU's commands
(tests/objects/told_ops.h); what a piece came from is in no command, so only this test sees it.

The layouts are the player's own, with the places, sizes and settings the expectations name written over the file's ('rpat'). Ours alone runs.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import arm_original  # noqa: E402
import startup_run  # noqa: E402
import test_layout_pictures as pictures  # noqa: E402
import test_layout_windows as windows  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_layout_build import F32, GAME, block, blocks, lay, layout_file, u16, u32  # noqa: E402
from test_layout_draw import FLAGS, GAME_BASE, MOVE, ORIGIN, SCALE  # noqa: E402
from test_layout_pictures import ALPHA_OF, COLORS, PLAIN_SRT, SIZE, made, material  # noqa: E402
from test_layout_text_draw import BOX  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_told.py', 'test_layout_pictures.py', 'test_layout_windows.py', 'test_layout_text_draw.py',
                                          'test_layout_draw.py', 'test_layout_build.py', 'test_layout_setup.py', 'test_text_box.py',
                                          'test_game_ui_setup.py')]
MIDDLE = b'\0'         # placed by its middle, from its parent's middle
FRAME_SIZES = 0x5C    # a window block's: left, right, top, bottom

# In the words of 'rltold': over what is there by its alpha (add, add, source alpha, one minus source alpha, and again); the gauge's textures 1
# (128x32 in ETC1 with alpha) and 0 (8x8 in 4-bit light); colors as they are.
OVER = 'draw blend 0.0.6.7.6.7'
COLOR_TEXTURE = ' tex0 128x32.13'
PLAIN = ' white 255.255.255.255 black 0.0.0.0'


def at(x, y, width, height, **more):
    return {MOVE: F32(x) + F32(y) + F32(0.0), SIZE: F32(width) + F32(height), ORIGIN: MIDDLE, ALPHA_OF: b'\xff', **more}


def picture_cases():
    """(what, ops, what is told)"""
    two = {'maps': (1, 0), 'srts': (PLAIN_SRT,) * 2, 'kinds': (0, 0)}
    return [
        ('a picture 40 wide and 30 high, its colors its material\'s',
         made(material(colors=(0x00102030, 0xFF405060)), panes=(at(10.0, 20.0, 40.0, 30.0),)),
         OVER + COLOR_TEXTURE + ' white 96.80.64.255 black 48.32.16.0;pane0.0 at 0+6 (-10,35) (30,5) alpha 255'),
        ('two alike, drawn together, the second twice as large and turned over sideways',
         made(material(), material(), panes=(at(0.0, 0.0, 8.0, 4.0), {**at(100.0, 50.0, 8.0, 4.0), SCALE: F32(-2.0) + F32(2.0)})),
         OVER + COLOR_TEXTURE + PLAIN + ';pane0.0 at 0+6 (-4,2) (4,-2) alpha 255;pane1.0 at 6+6 (108,54) (92,46) alpha 255'),
        ('blends: its own kind, an alpha test at half, and a logic operation',
         made(material(blend=(1, 4, 5, 0)), material(test=(4, 0.5)), material(blend=(0, 0, 0, 16)), panes=(at(0.0, 0.0, 8.0, 4.0),)),
         '|'.join(head + ';pane%d.0 at 0+6 (-4,2) (4,-2) alpha 255' % n for n, head in enumerate((
             OVER + COLOR_TEXTURE + PLAIN, OVER + ' test 3.128' + COLOR_TEXTURE + PLAIN, 'draw logic 15' + COLOR_TEXTURE + PLAIN)))),
        ('one texture, then two',
         made(material(), material(stages=((1, 1),), **two), panes=(at(0.0, 0.0, 8.0, 4.0),)),
         '|'.join(OVER + COLOR_TEXTURE + more + PLAIN + ';pane%d.0 at 0+6 (-4,2) (4,-2) alpha 255' % n
                  for n, more in enumerate(('', ' tex1 8x8.10')))),
        ('a color at each corner, and an alpha of 51 in 255: a fifth of each corner\'s own',
         made(material(), panes=({**at(0.0, 0.0, 8.0, 4.0), COLORS: bytes((10, 20, 30, 255, 40, 50, 60, 200, 70, 80, 90, 100, 1, 2, 3, 5)),
                                  ALPHA_OF: b'\x33'},)),
         OVER + COLOR_TEXTURE + PLAIN + ';pane0.0 at 0+6 (-4,2) (4,-2) colors 10.20.30.51,40.50.60.40,70.80.90.20,1.2.3.1'),
    ]


def moved_by_parents(b, pane):
    """How far the panes that hold `pane` move it, in a file where none is turned or scaled."""
    holding, last = [], None
    for kind, where in blocks(b):
        if where == pane:
            return [sum(struct.unpack_from('<f', b, p + MOVE + 4 * i)[0] for p in holding) for i in (0, 1)]
        if kind == 'pas1':
            holding.append(last)
        elif kind == 'pae1':
            holding.pop()
        elif kind in ('pan1', 'pic1', 'txt1', 'wnd1', 'bnd1', 'prt1'):
            last = where


def window_case():
    """A window 100 wide and 60 high, its frames 8, 12, 16 and 20 thick: the top without the right corner, the right without the bottom one, the
    left without the top one, the bottom without the left one, and the content."""
    ops = windows.made(windows.window(4, 0, pane={**at(0.0, 0.0, 100.0, 60.0), FRAME_SIZES: struct.pack('<4H', 8, 12, 16, 20)}))
    b = layout_file(GAME, windows.PAUSE)
    window = [a for k, a in blocks(b) if k == 'wnd1' and b[a + windows.COUNT] == 4][0]
    right, up = moved_by_parents(b, window)
    corners = [((-50, 30), (38, 14)), ((38, 30), (50, -10)), ((-50, 14), (-42, -30)), ((-42, -10), (50, -30)), ((-42, 14), (38, -10))]
    return 'a window\'s four frames and its content', ops, [
        ';pane0.%d at 0+6 (%g,%g) (%g,%g) alpha 255' % (n, x0 + right, y0 + up, x1 + right, y1 + up) for n, ((x0, y0), (x1, y1)) in enumerate(corners)]


def ours(ops, what):
    ops = ['main'] + list(ops) + ['rltold']
    r = startup_run.ours(str(startup_run.build_cli()), startup_run.header(NORMAL), ops, what)
    lines = r.stdout.splitlines()
    if ';told:' in r.stdout:   # the settings aren't the commands' (told_ops.h)
        return r.stdout[r.stdout.index(';told:'):][:300]
    return lines[-1].split(' | ')[0] if len(lines) == len(ops) else 'exit %d after %d ops: %s' % (r.returncode, len(lines), r.stderr[-300:])


def seen_pictures(b):
    """How many of a layout file's pictures are drawn: those that show and aren't clear, in panes that all show."""
    shows, count = [True], 0
    last = True
    for kind, where in blocks(b):
        if kind == 'pas1':
            shows.append(last)
        elif kind == 'pae1':
            shows.pop()
        elif kind in ('pan1', 'pic1', 'txt1', 'wnd1', 'bnd1', 'prt1'):
            last = shows[-1] and bool(b[where + FLAGS] & 1)
            count += kind == 'pic1' and last and b[where + ALPHA_OF] > 0
    return count


@test('startup_layout_told', sources=startup_run.SOURCES + ME)
def layout_told(c):
    startup_run.LITS[0] = startup_run.literals_line(arm_original.code_bin_path().read_bytes())
    for what, ops, want in picture_cases():
        got = ours(ops, what)
        c.check(got == want, '%s: told\n%s, not\n%s' % (what, got, want))

    what, ops, want = window_case()
    got = [d[d.find(';'):] for d in ours(ops, what).split('|')]
    c.check(got == want, '%s: told %r, not %r' % (what, got, want))

    # The gauge as the file has it: a piece for each picture that shows, each another pane.
    got = ours(pictures.real(GAME, pictures.GAUGE), 'the gauge')
    pieces = [p.split(' ')[0] for d in got.split('|') for p in d.split(';')[1:]]
    want = ['pane%d.0' % i for i in range(seen_pictures(layout_file(GAME, pictures.GAUGE)))]
    c.check(pieces == want and len(want) > 1, 'the gauge\'s pictures: %r, not %r' % (pieces, want))

    # A text box: its letters in the order of its text, once for the shadow and once for the text itself, in its material's two colors.
    b = layout_file(GAME, BOX)
    box, mats = block(GAME, BOX, 'txt1'), block(GAME, BOX, 'mat1')
    mat = mats + u32(b, mats + 0xC + 4 * u16(b, box + 0x58))
    text = b[box + u32(b, box + 0x64):box + u32(b, box + 0x64) + u16(b, box + 0x56)].decode('utf-16le').rstrip('\0')
    black, white = ('.'.join(str(v) for v in b[mat + 0x1C + 4 * i:mat + 0x20 + 4 * i]) for i in (0, 1))
    letters = len(text.replace('\n', ''))
    draws = [d.split(';') for d in ours(GAME_BASE + [lay(GAME, BOX), 'rldraw'], 'a text box').split('|')]
    texts = [d for d in draws if d[1:] and d[1].startswith('text')]
    c.check(letters > 1 and len(texts) == 2, 'the text of %d letters drawn %d times' % (letters, len(texts)))
    if len(texts) != 2:
        return
    for d in texts:
        c.check([p.split(' ')[0].partition('.')[2] for p in d[1:]] == [str(i) for i in range(letters)],
                'the letters told: %r, of %d' % ([p.split(' ')[0] for p in d[1:]], letters))
        c.check([p.split(' ')[2] for p in d[1:]] == ['%d+6' % (6 * i) for i in range(letters)], 'the letters\' vertices: %r' % (d[1:],))
        c.check(len({p.split('.')[0] for p in d[1:]} | {texts[0][1].split('.')[0]}) == 1, 'the letters are of more than one text: %r' % (d[1:],))
        c.check(d[0].startswith(OVER), 'a text mixed as %s' % d[0])
    c.check(texts[-1][0].endswith(' white %s black %s' % (white, black.rpartition('.')[0] + '.0')),
            'a text in the colors %s, its material\'s %s and %s' % (texts[-1][0], white, black))
